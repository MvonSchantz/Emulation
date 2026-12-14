#include "pch.h"
#include "framework.h"
#include "XAudio2Internal.h"

#include <windows.h>

namespace
{
    void BuildStagedBlock(const struct XAudio2PcmFormat* ptFormat, const void* pvBytes, uint32_t cbBytes,
                          std::vector<uint8_t>& rgStaged)
    {
        rgStaged.assign(cbBytes, 0);

        if (ptFormat->BitsPerSample == 8)
        {
            const int8_t* pbSigned = (const int8_t*)pvBytes;

            for (uint32_t dwIndex = 0; dwIndex < cbBytes; dwIndex++)
            {
                rgStaged[dwIndex] = (uint8_t)((int32_t)pbSigned[dwIndex] + 128);
            }
            return;
        }

        const uint8_t* pbBytes = (const uint8_t*)pvBytes;

        for (uint32_t dwIndex = 0; dwIndex + 1 < cbBytes; dwIndex += 2)
        {
            rgStaged[dwIndex] = pbBytes[dwIndex + 1];
            rgStaged[dwIndex + 1] = pbBytes[dwIndex];
        }
    }

    UINT32 EngineLoopCount(uint32_t dwLoopCount)
    {
        if (dwLoopCount > XAUDIO2_MAX_LOOP_COUNT)
        {
            return XAUDIO2_LOOP_INFINITE;
        }

        return dwLoopCount;
    }

    void FillVoiceBuffer(XAudio2SubmittedBlock& recBlock, uint32_t dwFrameBytes, uint32_t cbOffset,
                         XAUDIO2_BUFFER* ptBuffer)
    {
        *ptBuffer = XAUDIO2_BUFFER{};

        ptBuffer->Flags = (recBlock.bEndOfStream != 0) ? XAUDIO2_END_OF_STREAM : 0;
        ptBuffer->AudioBytes = recBlock.cbBytes - cbOffset;
        ptBuffer->pAudioData = (const BYTE*)recBlock.pvSubmit + cbOffset;
        ptBuffer->pContext = &recBlock;

        if (cbOffset != 0)
        {
            return;
        }

        ptBuffer->PlayBegin = recBlock.cbPlayBeginBytes / dwFrameBytes;
        ptBuffer->PlayLength = recBlock.cbPlayLengthBytes / dwFrameBytes;
        ptBuffer->LoopBegin = recBlock.cbLoopBeginBytes / dwFrameBytes;
        ptBuffer->LoopLength = recBlock.cbLoopLengthBytes / dwFrameBytes;
        ptBuffer->LoopCount = EngineLoopCount(recBlock.dwLoopCount);

        if (ptBuffer->LoopCount == XAUDIO2_NO_LOOP_REGION)
        {
            ptBuffer->LoopBegin = 0;
            ptBuffer->LoopLength = 0;
        }
    }

    int IsStreamOnDevice(XAudio2DeviceImplementation* pImplementation, XAudio2Stream* pStream)
    {
        if (pStream == nullptr || pImplementation == nullptr)
        {
            return 0;
        }

        for (size_t iIndex = 0; iIndex < pImplementation->rgStreams.size(); iIndex++)
        {
            if (pImplementation->rgStreams[iIndex] == pStream)
            {
                return 1;
            }
        }

        return 0;
    }

    int IsPoolSample(XAudio2DeviceImplementation* pDeviceImplementation, XAudio2Stream* pStream)
    {
        if (pDeviceImplementation->bOpen == 0 || IsStreamOnDevice(pDeviceImplementation, pStream) == 0)
        {
            return 0;
        }

        return pStream->bPooled;
    }
}

XAudio2Stream::XAudio2Stream(XAudio2DeviceImplementation* pDevice, const struct XAudio2StreamDesc* ptDesc)
{
    this->pDevice = pDevice;
    pVoice = nullptr;
    Callback.pStream = this;

    Format = ptDesc->Format;
    fVolume = (ptDesc->Volume > XAUDIO2_MAX_VOLUME_LEVEL) ? XAUDIO2_MAX_VOLUME_LEVEL : ptDesc->Volume;
    fVolume = (fVolume < XAUDIO2_VOLUME_MIN) ? XAUDIO2_VOLUME_MIN : fVolume;
    fPan = (ptDesc->Pan > XAUDIO2_PAN_RIGHT) ? XAUDIO2_PAN_RIGHT : ptDesc->Pan;
    fPan = (fPan < XAUDIO2_PAN_LEFT) ? XAUDIO2_PAN_LEFT : fPan;
    fMaxRatio = (ptDesc->MaxFrequencyRatio != 0.0f) ? ptDesc->MaxFrequencyRatio : XAUDIO2_DEFAULT_FREQ_RATIO;
    if (fMaxRatio > XAUDIO2_MAX_FREQ_RATIO)
    {
        fMaxRatio = XAUDIO2_MAX_FREQ_RATIO;
    }
    if (fMaxRatio < XAUDIO2_MIN_FREQ_RATIO)
    {
        fMaxRatio = XAUDIO2_MIN_FREQ_RATIO;
    }
    fOpenedMaxRatio = 0.0f;
    bOpenedResampleFilter = 0;

    fRatio = (ptDesc->FrequencyRatio != 0.0f) ? ptDesc->FrequencyRatio : XAUDIO2_UNITY_RATIO;
    if (fRatio > fMaxRatio)
    {
        fRatio = fMaxRatio;
    }
    if (fRatio < XAUDIO2_MIN_FREQ_RATIO)
    {
        fRatio = XAUDIO2_MIN_FREQ_RATIO;
    }
    dwLatencyMs = ptDesc->LatencyMs;
    bResampleFilter = (ptDesc->bResampleFilter != 0) ? 1 : 0;

    if (ptDesc->rgMatrix != nullptr && pDevice->dwChannels != 0 && Format.Channels != 0)
    {
        const size_t cEntries = (size_t)Format.Channels * (size_t)pDevice->dwChannels;
        const float* rgSource = ptDesc->rgMatrix;

        rgCustomMatrix.assign(rgSource, rgSource + cEntries);
    }

    ullConsumedBytes = 0;
    ullPlayedBytes = 0;
    ullStartSamplesPlayed = 0;
    ullBlocksReleased = 0;
    ullWatermark = 0;
    dConsumedCarry = 0.0;
    bPlaying = 0;
    bTailsPlaying = 0;
    bEnded = 0;
    bCallbacksSuspended = 0;

    bPooled = 0;
    bSampleReleased = 1;
}

XAudio2Stream::~XAudio2Stream()
{
    CloseVoiceUnlocked();
}

int XAudio2Stream::OpenVoiceLocked()
{
    fOpenedMaxRatio = fMaxRatio;
    bOpenedResampleFilter = bResampleFilter;

    if (pDevice->bHeadless != 0)
    {
        return 1;
    }
    if (pDevice->pEngine == nullptr)
    {
        return 0;
    }

    WAVEFORMATEX recFormat{};
    recFormat.wFormatTag = WAVE_FORMAT_PCM;
    recFormat.nChannels = (WORD)Format.Channels;
    recFormat.nSamplesPerSec = Format.SampleRate;
    recFormat.wBitsPerSample = (WORD)Format.BitsPerSample;
    recFormat.nBlockAlign = (WORD)(Format.Channels * Format.BitsPerSample / 8);
    recFormat.nAvgBytesPerSec = Format.SampleRate * recFormat.nBlockAlign;
    recFormat.cbSize = 0;

    UINT32 dwFlags = (bResampleFilter != 0) ? XAUDIO2_VOICE_USEFILTER : 0;

    pVoice = nullptr;
    if (FAILED(pDevice->pEngine->CreateSourceVoice(&pVoice, &recFormat, dwFlags, fMaxRatio, &Callback, nullptr,
                                                   nullptr)) || pVoice == nullptr)
    {
        pVoice = nullptr;
        return 0;
    }

    ApplyVolumeLocked();
    ApplyPanLocked();
    ApplyRatioLocked();

    if (bResampleFilter != 0)
    {
        XAUDIO2_FILTER_PARAMETERS recFilter{};

        recFilter.Type = LowPassFilter;
        recFilter.Frequency = XAudio2CutoffFrequencyToRadians((float)Format.SampleRate / 2.0f, Format.SampleRate);
        recFilter.OneOverQ = XAUDIO2_DEFAULT_FILTER_ONEOVERQ;
        pVoice->SetFilterParameters(&recFilter, XAUDIO2_COMMIT_NOW);
    }

    return 1;
}

void XAudio2Stream::CloseVoiceUnlocked()
{
    if (pVoice != nullptr)
    {
        pVoice->DestroyVoice();
        pVoice = nullptr;
    }
}

void XAudio2Stream::SuspendCallbacksLocked()
{
    bCallbacksSuspended = 1;
}

void XAudio2Stream::ResumeCallbacksLocked()
{
    bCallbacksSuspended = 0;
}

void XAudio2Stream::ApplyVolumeLocked()
{
    if (pVoice != nullptr)
    {
        pVoice->SetVolume(fVolume, XAUDIO2_COMMIT_NOW);
    }
}

void XAudio2Stream::ApplyPanLocked()
{
    if (pVoice == nullptr || pDevice->pMasterVoice == nullptr || pDevice->dwChannels == 0)
    {
        return;
    }

    std::vector<float> rgMatrix;
    if (!rgCustomMatrix.empty())
    {
        const size_t cTargetEntries = (size_t)Format.Channels * (size_t)pDevice->dwChannels;
        const size_t cCopyEntries = (rgCustomMatrix.size() < cTargetEntries) ? rgCustomMatrix.size() : cTargetEntries;

        rgMatrix.assign(cTargetEntries, 0.0f);
        for (size_t iEntry = 0; iEntry < cCopyEntries; iEntry++)
        {
            rgMatrix[iEntry] = rgCustomMatrix[iEntry];
        }
    }
    else
    {
        pDevice->BuildPanMatrixLocked(Format.Channels, fPan, rgMatrix);
    }

    pVoice->SetOutputMatrix(pDevice->pMasterVoice, Format.Channels, pDevice->dwChannels, rgMatrix.data(), XAUDIO2_COMMIT_NOW);

#if defined(_DEBUG)




#endif
}

void XAudio2Stream::ApplyRatioLocked()
{
    if (pVoice != nullptr)
    {
        pVoice->SetFrequencyRatio(fRatio, XAUDIO2_COMMIT_NOW);
    }
}

uint32_t XAudio2Stream::FrameBytes() const
{
    return Format.Channels * Format.BitsPerSample / 8;
}

uint64_t XAudio2Stream::PlayedBytesLocked() const
{
    if (pDevice->bHeadless != 0 || pVoice == nullptr)
    {
        return ullPlayedBytes;
    }

    XAUDIO2_VOICE_STATE recState{};
    pVoice->GetState(&recState, 0);

    uint64_t ullPlayedSamples = (recState.SamplesPlayed > ullStartSamplesPlayed)
                                    ? recState.SamplesPlayed - ullStartSamplesPlayed
                                    : 0;

    uint64_t ullEngineBytes = ullPlayedSamples * FrameBytes();

    return (ullEngineBytes > ullPlayedBytes) ? ullEngineBytes : ullPlayedBytes;
}

void XAudio2Stream::ConsumeSimulatedLocked(uint32_t iMilliseconds)
{
    if (bPlaying == 0 && bTailsPlaying == 0)
    {
        return;
    }

    double dRate = (double)Format.SampleRate * (double)FrameBytes() * (double)fRatio / 1000.0;

    dConsumedCarry += dRate * (double)iMilliseconds;

    uint64_t ullAvailable = (uint64_t)dConsumedCarry;
    dConsumedCarry -= (double)ullAvailable;

    while (ullAvailable > 0 && !rgBlocks.empty())
    {
        XAudio2SubmittedBlock& recBlock = rgBlocks.front();

        uint32_t cbRegionEnd;
        if (recBlock.dwRegionPassesDone == 0)
        {
            cbRegionEnd = (recBlock.cbPlayLengthBytes != 0) ? recBlock.cbPlayBeginBytes + recBlock.cbPlayLengthBytes
                                                            : recBlock.cbBytes;
        }
        else
        {
            cbRegionEnd = (recBlock.cbLoopLengthBytes != 0) ? recBlock.cbLoopBeginBytes + recBlock.cbLoopLengthBytes
                                                            : recBlock.cbBytes;
        }

        uint64_t ullRoom = (uint64_t)(cbRegionEnd - recBlock.cbPositionBytes);
        uint64_t ullTake = (ullRoom < ullAvailable) ? ullRoom : ullAvailable;

        recBlock.cbPositionBytes += (uint32_t)ullTake;
        ullPlayedBytes += ullTake;
        ullAvailable -= ullTake;

        if (recBlock.cbPositionBytes < cbRegionEnd)
        {
            break;
        }

        recBlock.dwRegionPassesDone++;

        if (recBlock.dwLoopCount != XAUDIO2_LOOP_INFINITE
            && recBlock.dwRegionPassesDone >= recBlock.dwLoopCount + 1)
        {
            ullConsumedBytes += recBlock.cbBytes;
            ullBlocksReleased++;
            pDevice->AppendEventLocked(this, XAudio2Event_BlockReleased, recBlock.ullToken, ullConsumedBytes, 0);

            int bEndOfStream = recBlock.bEndOfStream;
            rgBlocks.pop_front();

            CheckWatermarkLocked();

            if (bEndOfStream != 0)
            {
                bPlaying = 0;
                bTailsPlaying = 0;
                bEnded = 1;
                pDevice->AppendEventLocked(this, XAudio2Event_StreamEnded, 0, ullConsumedBytes, 0);
            }
            continue;
        }

        recBlock.cbPositionBytes = recBlock.cbLoopBeginBytes;
        pDevice->AppendEventLocked(this, XAudio2Event_LoopEnded, recBlock.ullToken, ullConsumedBytes, 0);
    }
}

int XAudio2Stream::QueueBlockLocked(const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc)
{
    uint32_t dwFrameBytes = FrameBytes();

    if (cbBytes == 0 || (cbBytes % dwFrameBytes) != 0)
    {
        return 0;
    }
    if (rgBlocks.size() >= XAUDIO2_MAX_QUEUED_BUFFERS)
    {
        return 0;
    }

    XAudio2SubmittedBlock recBlock{};

    recBlock.ullToken = ptDesc->Token;
    recBlock.cbBytes = cbBytes;
    recBlock.cbPlayBeginBytes = ptDesc->PlayBeginSamples * dwFrameBytes;
    recBlock.cbPlayLengthBytes = ptDesc->PlayLengthSamples * dwFrameBytes;
    recBlock.cbLoopBeginBytes = ptDesc->LoopBeginSamples * dwFrameBytes;
    recBlock.cbLoopLengthBytes = ptDesc->LoopLengthSamples * dwFrameBytes;
    recBlock.dwLoopCount = ptDesc->LoopCount;
    recBlock.cbPositionBytes = recBlock.cbPlayBeginBytes;
    recBlock.dwRegionPassesDone = 0;
    recBlock.bEndOfStream = (ptDesc->bEndOfStream != 0) ? 1 : 0;
    recBlock.pvSubmit = pvBytes;

    if (recBlock.cbPlayBeginBytes >= cbBytes && recBlock.cbPlayBeginBytes > 0)
    {
        return 0;
    }
    if (recBlock.cbPlayLengthBytes != 0 && recBlock.cbPlayBeginBytes + recBlock.cbPlayLengthBytes > cbBytes)
    {
        return 0;
    }
    if (recBlock.cbLoopBeginBytes >= cbBytes)
    {
        return 0;
    }
    if (recBlock.cbLoopLengthBytes != 0 && recBlock.cbLoopBeginBytes + recBlock.cbLoopLengthBytes > cbBytes)
    {
        return 0;
    }

    if (XAudio2Device::IsFormatNative(&Format) == 0)
    {
        BuildStagedBlock(&Format, pvBytes, cbBytes, recBlock.rgStaged);
        recBlock.pvSubmit = nullptr;
    }

    rgBlocks.push_back(recBlock);
    XAudio2SubmittedBlock& recQueued = rgBlocks.back();
    if (!recQueued.rgStaged.empty())
    {
        recQueued.pvSubmit = recQueued.rgStaged.data();
    }

    if (pVoice != nullptr)
    {
        XAUDIO2_BUFFER recBuffer;

        FillVoiceBuffer(recQueued, dwFrameBytes, 0, &recBuffer);

        if (FAILED(pVoice->SubmitSourceBuffer(&recBuffer, nullptr)))
        {
            rgBlocks.pop_back();
            return 0;
        }
    }

    return 1;
}

void XAudio2Stream::ResubmitQueuedBlocksLocked()
{
    if (pVoice == nullptr)
    {
        return;
    }

    uint32_t dwFrameBytes = FrameBytes();

    for (size_t iIndex = 0; iIndex < rgBlocks.size(); iIndex++)
    {
        XAudio2SubmittedBlock& recBlock = rgBlocks[iIndex];

        recBlock.cbPositionBytes = recBlock.cbPlayBeginBytes;
        recBlock.dwRegionPassesDone = 0;

        XAUDIO2_BUFFER recBuffer;

        FillVoiceBuffer(recBlock, dwFrameBytes, 0, &recBuffer);
        pVoice->SubmitSourceBuffer(&recBuffer, nullptr);
    }
}

void XAudio2Stream::ReportQueuedBlocksReleasedLocked()
{
    for (size_t iIndex = 0; iIndex < rgBlocks.size(); iIndex++)
    {
        ullBlocksReleased++;
        pDevice->AppendEventLocked(this, XAudio2Event_BlockReleased, rgBlocks[iIndex].ullToken, ullConsumedBytes, 0);
    }

    rgBlocks.clear();
}

void XAudio2Stream::ReportBlockReleasedLocked(void* pvContext)
{
    if (bCallbacksSuspended != 0)
    {
        return;
    }
    if (pvContext == nullptr || rgBlocks.empty())
    {
        return;
    }
    if ((XAudio2SubmittedBlock*)pvContext != &rgBlocks.front())
    {
        return;
    }

    XAudio2SubmittedBlock* pBlock = &rgBlocks.front();

    ullConsumedBytes += pBlock->cbBytes;
    ullPlayedBytes += pBlock->cbBytes;
    ullBlocksReleased++;
    pDevice->AppendEventLocked(this, XAudio2Event_BlockReleased, pBlock->ullToken, ullConsumedBytes, 0);

    int bEndOfStream = pBlock->bEndOfStream;
    rgBlocks.pop_front();

    CheckWatermarkLocked();

    if (bEndOfStream != 0)
    {
        bPlaying = 0;
        bTailsPlaying = 0;
        bEnded = 1;
        pDevice->AppendEventLocked(this, XAudio2Event_StreamEnded, 0, ullConsumedBytes, 0);
    }
}

void XAudio2Stream::ReportLoopEndedLocked(void* pvContext)
{
    if (bCallbacksSuspended != 0)
    {
        return;
    }
    if (pvContext == nullptr || rgBlocks.empty())
    {
        return;
    }
    if ((XAudio2SubmittedBlock*)pvContext != &rgBlocks.front())
    {
        return;
    }

    XAudio2SubmittedBlock* pBlock = &rgBlocks.front();

    pBlock->dwRegionPassesDone++;
    pDevice->AppendEventLocked(this, XAudio2Event_LoopEnded, pBlock->ullToken, ullConsumedBytes, 0);

    if (pBlock->dwLoopCount > XAUDIO2_LOOP_INFINITE && pBlock->dwRegionPassesDone >= pBlock->dwLoopCount)
    {
        pVoice->ExitLoop(XAUDIO2_COMMIT_NOW);
    }
}

void XAudio2Stream::ReportStreamEndedLocked()
{
    if (bCallbacksSuspended != 0)
    {
        return;
    }

    bPlaying = 0;
    bTailsPlaying = 0;
    bEnded = 1;
    pDevice->AppendEventLocked(this, XAudio2Event_StreamEnded, 0, ullConsumedBytes, 0);
}

void XAudio2Stream::ReportStreamErrorLocked(HRESULT hrError)
{
    pDevice->AppendEventLocked(this, XAudio2Event_StreamError, 0, ullConsumedBytes, (uint32_t)hrError);
}

void XAudio2Stream::CheckWatermarkLocked()
{
    if (ullWatermark == 0)
    {
        return;
    }
    if (ullConsumedBytes < ullWatermark)
    {
        return;
    }

    uint64_t ullMark = ullWatermark;

    ullWatermark = 0;
    pDevice->AppendEventLocked(this, XAudio2Event_Watermark, ullMark, ullConsumedBytes, 0);
}

XAudio2Stream* XAudio2Device::AcquireStream(const struct XAudio2StreamDesc* ptDesc)
{
    if (ptDesc == nullptr)
    {
        return nullptr;
    }
    if (!XAudio2Device::IsFormatValid(&ptDesc->Format))
    {
        return nullptr;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    XAudio2Stream* pStream = new XAudio2Stream(pImplementation, ptDesc);

    pDeviceImplementation->Lock.lock();
    if (pDeviceImplementation->bOpen == 0 || pDeviceImplementation->rgStreams.size() >= pDeviceImplementation->Desc.MaxStreams)
    {
        pDeviceImplementation->Lock.unlock();
        delete pStream;
        return nullptr;
    }

    if (pStream->OpenVoiceLocked() == 0)
    {
        pDeviceImplementation->Lock.unlock();
        delete pStream;
        return nullptr;
    }

    pDeviceImplementation->rgStreams.push_back(pStream);
    pDeviceImplementation->Lock.unlock();

    return pStream;
}

void XAudio2Device::ReleaseStream(XAudio2Stream* pStream)
{
    if (pStream == nullptr)
    {
        return;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();

    if (IsStreamOnDevice(pImplementation, pStream) != 0 && pStream->bPooled != 0)
    {
        pDeviceImplementation->Lock.unlock();
        return;
    }

    if (pDeviceImplementation->EraseStreamLocked(pStream) == 0)
    {
        pImplementation->Lock.unlock();
        return;
    }

    pDeviceImplementation->ForgetStreamEventsLocked(pStream);
    pStream->SuspendCallbacksLocked();
    pDeviceImplementation->Lock.unlock();

    pStream->CloseVoiceUnlocked();

    delete pStream;
}

int XAudio2Device::SetStreamFormat(XAudio2Stream* pStream, const struct XAudio2PcmFormat* ptFormat)
{
    if (!XAudio2Device::IsFormatValid(ptFormat))
    {
        return 0;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    pStream->Format = *ptFormat;
    uint32_t dwNewFrameBytes = pStream->FrameBytes();

    for (size_t iIndex = 0; iIndex < pStream->rgBlocks.size(); iIndex++)
    {
        XAudio2SubmittedBlock& recBlock = pStream->rgBlocks[iIndex];

        recBlock.cbPositionBytes = (recBlock.cbPositionBytes / dwNewFrameBytes) * dwNewFrameBytes;
    }

    int bHadVoice = (pStream->pVoice != nullptr) ? 1 : 0;
    if (bHadVoice != 0)
    {
        pStream->SuspendCallbacksLocked();
    }
    pDeviceImplementation->Lock.unlock();

    if (bHadVoice != 0)
    {
        pStream->CloseVoiceUnlocked();
    }

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    if (pStream->OpenVoiceLocked() == 0)
    {
        pStream->ResumeCallbacksLocked();
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    for (size_t iIndex = 0; iIndex < pStream->rgBlocks.size(); iIndex++)
    {
        XAudio2SubmittedBlock& recBlock = pStream->rgBlocks[iIndex];

        if (pStream->pVoice == nullptr || recBlock.cbPositionBytes >= recBlock.cbBytes)
        {
            continue;
        }

        XAUDIO2_BUFFER recBuffer;

        FillVoiceBuffer(recBlock, dwNewFrameBytes, recBlock.cbPositionBytes, &recBuffer);
        pStream->pVoice->SubmitSourceBuffer(&recBuffer, nullptr);
    }

    if (pStream->bPlaying != 0 && pStream->pVoice != nullptr)
    {
        pStream->pVoice->Start(0, XAUDIO2_COMMIT_NOW);
    }

    pStream->ResumeCallbacksLocked();
    pDeviceImplementation->Lock.unlock();

    return 1;
}

int XAudio2Device::SubmitStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes,
                                     const struct XAudio2BlockDesc* ptDesc)
{
    if (pvBytes == nullptr || ptDesc == nullptr)
    {
        return 0;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    int bAccepted = pStream->QueueBlockLocked(pvBytes, cbBytes, ptDesc);
    pDeviceImplementation->Lock.unlock();

    return bAccepted;
}

int XAudio2Device::StartStream(XAudio2Stream* pStream)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    int iResult = 1;

    pStream->bPlaying = 1;
    pStream->bTailsPlaying = 0;

    if (pStream->pVoice != nullptr && FAILED(pStream->pVoice->Start(0, XAUDIO2_COMMIT_NOW)))
    {
        pStream->bPlaying = 0;
        iResult = 0;
    }

    if (pStream->pVoice != nullptr)
    {
        XAUDIO2_VOICE_STATE recState{};
        pStream->pVoice->GetState(&recState, 0);
        pStream->ullStartSamplesPlayed = recState.SamplesPlayed;
    }
    pDeviceImplementation->Lock.unlock();

    return iResult;
}

int XAudio2Device::StopStream(XAudio2Stream* pStream, int bPlayTails)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    pStream->bPlaying = 0;
    pStream->bTailsPlaying = (bPlayTails != 0) ? 1 : 0;

    if (pStream->pVoice != nullptr)
    {
        pStream->SuspendCallbacksLocked();
        pStream->pVoice->Stop((bPlayTails != 0) ? XAUDIO2_PLAY_TAILS : 0, XAUDIO2_COMMIT_NOW);

        if (bPlayTails == 0)
        {
            pStream->ResubmitQueuedBlocksLocked();
        }

        pStream->ResumeCallbacksLocked();
    }
    pDeviceImplementation->Lock.unlock();

    return 1;
}

void XAudio2Device::FlushStream(XAudio2Stream* pStream)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return;
    }

    pStream->ReportQueuedBlocksReleasedLocked();

    if (pStream->pVoice != nullptr)
    {
        pStream->SuspendCallbacksLocked();
        pStream->pVoice->FlushSourceBuffers();
        pStream->ResumeCallbacksLocked();
    }
    pDeviceImplementation->Lock.unlock();
}

int XAudio2Device::SetRate(XAudio2Stream* pStream, uint32_t dwSampleRate)
{
    if (dwSampleRate < XAUDIO2_MIN_SAMPLE_RATE || dwSampleRate > XAUDIO2_MAX_SAMPLE_RATE)
    {
        return 0;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    int iResult = 1;
    if (pStream->pVoice != nullptr && FAILED(pStream->pVoice->SetSourceSampleRate(dwSampleRate)))
    {
        iResult = 0;
    }
    if (iResult != 0)
    {
        pStream->Format.SampleRate = dwSampleRate;
    }
    pDeviceImplementation->Lock.unlock();

    return iResult;
}

int XAudio2Device::SetRatio(XAudio2Stream* pStream, float fRatio)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    float fApplied = fRatio;
    if (fApplied > pStream->fMaxRatio)
    {
        fApplied = pStream->fMaxRatio;
    }
    if (fApplied < XAUDIO2_MIN_FREQ_RATIO)
    {
        fApplied = XAUDIO2_MIN_FREQ_RATIO;
    }

    pStream->fRatio = fApplied;
    pStream->ApplyRatioLocked();
    pDeviceImplementation->Lock.unlock();

    return 1;
}

float XAudio2Device::GetRatio(XAudio2Stream* pStream) const
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    float fRatio = 1.0f;
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        fRatio = pStream->fRatio;
    }
    pDeviceImplementation->Lock.unlock();

    return fRatio;
}

void XAudio2Device::SetVolume(XAudio2Stream* pStream, float fVolume)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        pStream->fVolume = (fVolume > XAUDIO2_MAX_VOLUME_LEVEL) ? XAUDIO2_MAX_VOLUME_LEVEL : fVolume;
        pStream->fVolume = (pStream->fVolume < XAUDIO2_VOLUME_MIN) ? XAUDIO2_VOLUME_MIN : pStream->fVolume;
        pStream->ApplyVolumeLocked();
    }
    pDeviceImplementation->Lock.unlock();
}

void XAudio2Device::SetPan(XAudio2Stream* pStream, float fPan)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        pStream->fPan = (fPan > XAUDIO2_PAN_RIGHT) ? XAUDIO2_PAN_RIGHT : fPan;
        pStream->fPan = (pStream->fPan < XAUDIO2_PAN_LEFT) ? XAUDIO2_PAN_LEFT : pStream->fPan;
        pStream->ApplyPanLocked();
    }
    pDeviceImplementation->Lock.unlock();
}

int XAudio2Device::SetMatrix(XAudio2Stream* pStream, const float* rgMatrix)
{
    if (rgMatrix == nullptr)
    {
        return 0;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0 || pDeviceImplementation->dwChannels == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    const size_t cEntries = (size_t)pStream->Format.Channels * (size_t)pDeviceImplementation->dwChannels;
    pStream->rgCustomMatrix.assign(rgMatrix, rgMatrix + cEntries);
    pStream->ApplyPanLocked();
    pDeviceImplementation->Lock.unlock();

    return 1;
}

void XAudio2Device::ClearMatrix(XAudio2Stream* pStream)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        pStream->rgCustomMatrix.clear();
        pStream->ApplyPanLocked();
    }
    pDeviceImplementation->Lock.unlock();
}

float XAudio2Device::GetVolume(XAudio2Stream* pStream) const
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    float fVolume = XAUDIO2_VOLUME_MIN;
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        fVolume = pStream->fVolume;
    }
    pDeviceImplementation->Lock.unlock();

    return fVolume;
}

float XAudio2Device::GetPan(XAudio2Stream* pStream) const
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    float fPan = XAUDIO2_PAN_CENTER;
    if (IsStreamOnDevice(pImplementation, pStream) != 0)
    {
        fPan = pStream->fPan;
    }
    pDeviceImplementation->Lock.unlock();

    return fPan;
}

void XAudio2Device::GetStreamState(XAudio2Stream* pStream, struct XAudio2StreamState* ptState) const
{
    if (ptState == nullptr)
    {
        return;
    }

    ptState->ConsumedBytes = 0;
    ptState->PlayedBytes = 0;
    ptState->BlocksQueued = 0;
    ptState->BlocksReleased = 0;
    ptState->bPlaying = 0;
    ptState->bEnded = 0;

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return;
    }

    ptState->ConsumedBytes = pStream->ullConsumedBytes;
    ptState->PlayedBytes = pStream->PlayedBytesLocked();
    ptState->BlocksReleased = (uint32_t)pStream->ullBlocksReleased;
    ptState->bPlaying = (pStream->bPlaying != 0 || pStream->bTailsPlaying != 0) ? 1 : 0;
    ptState->bEnded = pStream->bEnded;

    if (pStream->pVoice != nullptr)
    {
        XAUDIO2_VOICE_STATE recState{};
        pStream->pVoice->GetState(&recState, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        ptState->BlocksQueued = recState.BuffersQueued;
    }
    else
    {
        ptState->BlocksQueued = (uint32_t)pStream->rgBlocks.size();
    }

    pDeviceImplementation->Lock.unlock();
}

int XAudio2Device::SetStreamWatermark(XAudio2Stream* pStream, uint64_t ullPositionBytes)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pImplementation, pStream) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 0;
    }

    pStream->ullWatermark = ullPositionBytes;
    pDeviceImplementation->Lock.unlock();

    return 1;
}

int XAudio2Device::PlayStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes,
                                   const struct XAudio2BlockDesc* ptDesc)
{
    if (XAudio2Device::SubmitStreamBlock(pStream, pvBytes, cbBytes, ptDesc) == 0)
    {
        return 0;
    }

    return XAudio2Device::StartStream(pStream);
}

XAudio2Stream* XAudio2Device::PlaySample(const struct XAudio2PcmFormat* ptFormat, const void* pvBytes, uint32_t cbBytes,
                                const struct XAudio2BlockDesc* ptDesc)
{
    struct XAudio2StreamDesc recVoiceDesc{};

    if (ptFormat == nullptr)
    {
        return nullptr;
    }

    recVoiceDesc.Format = *ptFormat;
    recVoiceDesc.MaxFrequencyRatio = 0.0f;
    recVoiceDesc.FrequencyRatio = XAUDIO2_UNITY_RATIO;
    recVoiceDesc.Volume = XAUDIO2_UNITY_GAIN;
    recVoiceDesc.Pan = XAUDIO2_PAN_CENTER;
    recVoiceDesc.rgMatrix = nullptr;
    recVoiceDesc.LatencyMs = 0;
    recVoiceDesc.bResampleFilter = 0;

    return XAudio2Device::PlaySample(&recVoiceDesc, pvBytes, cbBytes, ptDesc);
}

XAudio2Stream* XAudio2Device::PlaySample(const struct XAudio2StreamDesc* ptVoiceDesc, const void* pvBytes,
                                uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc)
{
    if (ptVoiceDesc == nullptr || pvBytes == nullptr || ptDesc == nullptr)
    {
        return nullptr;
    }
    if (!XAudio2Device::IsFormatValid(&ptVoiceDesc->Format))
    {
        return nullptr;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;
    XAudio2Stream* pSample = nullptr;
    int bNewVoice = 0;

    pDeviceImplementation->Lock.lock();
    if (pDeviceImplementation->bOpen == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return nullptr;
    }

    for (size_t iIndex = 0; iIndex < pDeviceImplementation->rgSamplePool.size(); iIndex++)
    {
        XAudio2Stream* pSlot = pDeviceImplementation->rgSamplePool[iIndex];

        if (pSlot->bSampleReleased == 0 || pSlot->bPlaying != 0 || !pSlot->rgBlocks.empty())
        {
            continue;
        }

        pSample = pSlot;
        break;
    }

    if (pSample == nullptr)
    {
        if (pDeviceImplementation->rgSamplePool.size() >= pDeviceImplementation->Desc.MaxSamples)
        {
            pDeviceImplementation->Lock.unlock();
            return nullptr;
        }

        bNewVoice = 1;
        pDeviceImplementation->Lock.unlock();
    }
    else
    {
        pSample->bSampleReleased = 0;
        pDeviceImplementation->Lock.unlock();
    }

    if (bNewVoice != 0)
    {
        XAudio2Stream* pNewVoice = XAudio2Device::AcquireStream(ptVoiceDesc);
        if (pNewVoice == nullptr)
        {
            return nullptr;
        }

        pDeviceImplementation->Lock.lock();
        if (IsStreamOnDevice(pDeviceImplementation, pNewVoice) == 0)
        {
            pDeviceImplementation->Lock.unlock();
            XAudio2Device::ReleaseStream(pNewVoice);
            return nullptr;
        }

        pSample = pNewVoice;
        pSample->bPooled = 1;
        pSample->bSampleReleased = 0;
        pDeviceImplementation->rgSamplePool.push_back(pSample);
        pDeviceImplementation->Lock.unlock();
    }

    int bSameLayout = (pSample->Format.SampleRate == ptVoiceDesc->Format.SampleRate
                       && pSample->Format.Channels == ptVoiceDesc->Format.Channels
                       && pSample->Format.BitsPerSample == ptVoiceDesc->Format.BitsPerSample
                       && pSample->Format.bSigned == ptVoiceDesc->Format.bSigned
                       && pSample->Format.bByteSwapped == ptVoiceDesc->Format.bByteSwapped) ? 1 : 0;

    float fWidestPitch = (ptVoiceDesc->MaxFrequencyRatio != 0.0f) ? ptVoiceDesc->MaxFrequencyRatio
                                                                  : XAUDIO2_DEFAULT_FREQ_RATIO;
    if (fWidestPitch > XAUDIO2_MAX_FREQ_RATIO)
    {
        fWidestPitch = XAUDIO2_MAX_FREQ_RATIO;
    }
    if (fWidestPitch < XAUDIO2_MIN_FREQ_RATIO)
    {
        fWidestPitch = XAUDIO2_MIN_FREQ_RATIO;
    }

    int bReopenVoice = (bSameLayout == 0 || fWidestPitch > pSample->fOpenedMaxRatio
                        || (ptVoiceDesc->bResampleFilter != 0) != pSample->bOpenedResampleFilter)
                           ? 1
                           : 0;

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pDeviceImplementation, pSample) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return nullptr;
    }

    pSample->fVolume = (ptVoiceDesc->Volume > XAUDIO2_MAX_VOLUME_LEVEL)
                           ? XAUDIO2_MAX_VOLUME_LEVEL
                           : ((ptVoiceDesc->Volume < XAUDIO2_VOLUME_MIN) ? XAUDIO2_VOLUME_MIN : ptVoiceDesc->Volume);
    pSample->fPan = (ptVoiceDesc->Pan > XAUDIO2_PAN_RIGHT)
                        ? XAUDIO2_PAN_RIGHT
                        : ((ptVoiceDesc->Pan < XAUDIO2_PAN_LEFT) ? XAUDIO2_PAN_LEFT : ptVoiceDesc->Pan);

    pSample->rgCustomMatrix.clear();
    if (ptVoiceDesc->rgMatrix != nullptr && pDeviceImplementation->dwChannels != 0
        && ptVoiceDesc->Format.Channels != 0)
    {
        const size_t cEntries = (size_t)ptVoiceDesc->Format.Channels * (size_t)pDeviceImplementation->dwChannels;
        const float* rgSource = ptVoiceDesc->rgMatrix;

        pSample->rgCustomMatrix.assign(rgSource, rgSource + cEntries);
    }

    pSample->fMaxRatio = fWidestPitch;
    pSample->bResampleFilter = (ptVoiceDesc->bResampleFilter != 0) ? 1 : 0;

    float fPitch = (ptVoiceDesc->FrequencyRatio != 0.0f) ? ptVoiceDesc->FrequencyRatio : XAUDIO2_UNITY_RATIO;
    if (fPitch > pSample->fMaxRatio)
    {
        fPitch = pSample->fMaxRatio;
    }
    if (fPitch < XAUDIO2_MIN_FREQ_RATIO)
    {
        fPitch = XAUDIO2_MIN_FREQ_RATIO;
    }
    pSample->fRatio = fPitch;
    pDeviceImplementation->Lock.unlock();

    if (bReopenVoice != 0)
    {
        if (XAudio2Device::SetStreamFormat(pSample, &ptVoiceDesc->Format) == 0)
        {
            XAudio2Device::ReleaseSample(pSample);
            return nullptr;
        }
    }
    else
    {
        pDeviceImplementation->Lock.lock();
        if (IsStreamOnDevice(pDeviceImplementation, pSample) == 0)
        {
            pDeviceImplementation->Lock.unlock();
            return nullptr;
        }

        pSample->ApplyVolumeLocked();
        pSample->ApplyPanLocked();
        pSample->ApplyRatioLocked();
        pDeviceImplementation->Lock.unlock();
    }

    pDeviceImplementation->Lock.lock();
    if (IsStreamOnDevice(pDeviceImplementation, pSample) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return nullptr;
    }

    pSample->ullConsumedBytes = 0;
    pSample->ullPlayedBytes = 0;
    pSample->ullStartSamplesPlayed = 0;
    pSample->ullBlocksReleased = 0;
    pSample->ullWatermark = 0;
    pSample->dConsumedCarry = 0.0;
    pSample->bEnded = 0;
    pDeviceImplementation->Lock.unlock();

    struct XAudio2BlockDesc recBlock = *ptDesc;

    recBlock.bEndOfStream = 1;

    if (XAudio2Device::PlayStreamBlock(pSample, pvBytes, cbBytes, &recBlock) == 0)
    {
        XAudio2Device::ReleaseSample(pSample);
        return nullptr;
    }

    return pSample;
}

void XAudio2Device::ReleaseSample(XAudio2Stream* pSample)
{
    if (pSample == nullptr)
    {
        return;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsPoolSample(pDeviceImplementation, pSample) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return;
    }
    pDeviceImplementation->Lock.unlock();

    XAudio2Device::StopStream(pSample, 0);
    XAudio2Device::FlushStream(pSample);

    pDeviceImplementation->Lock.lock();
    if (IsPoolSample(pDeviceImplementation, pSample) != 0)
    {
        pSample->bSampleReleased = 1;
    }
    pDeviceImplementation->Lock.unlock();
}

int XAudio2Device::IsSamplePlaybackDone(XAudio2Stream* pSample) const
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    if (IsPoolSample(pDeviceImplementation, pSample) == 0)
    {
        pDeviceImplementation->Lock.unlock();
        return 1;
    }

    int bDone = (pSample->bPlaying == 0 && pSample->bTailsPlaying == 0) ? 1 : 0;
    pDeviceImplementation->Lock.unlock();

    return bDone;
}

int XAudio2Device::StopSample(XAudio2Stream* pSample, int bPlayTails)
{
    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;

    pDeviceImplementation->Lock.lock();
    int bPool = IsPoolSample(pDeviceImplementation, pSample);
    pDeviceImplementation->Lock.unlock();

    if (bPool == 0)
    {
        return 0;
    }

    return XAudio2Device::StopStream(pSample, bPlayTails);
}
