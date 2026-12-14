#include "pch.h"
#include "framework.h"
#include "XAudio2Internal.h"

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

namespace
{
    int g_bHeadlessInstalled = 0;

    const uint32_t dwLeftSpeakerFlags = SPEAKER_FRONT_LEFT;
    const uint32_t dwRightSpeakerFlags = SPEAKER_FRONT_RIGHT;

    const uint32_t dwSpeakerSlots = 1;

    const uint32_t dwStereoLeftSpeakerFlags = SPEAKER_FRONT_LEFT | SPEAKER_BACK_LEFT
                                            | SPEAKER_FRONT_LEFT_OF_CENTER | SPEAKER_SIDE_LEFT
                                            | SPEAKER_TOP_FRONT_LEFT | SPEAKER_TOP_BACK_LEFT;
    const uint32_t dwStereoRightSpeakerFlags = SPEAKER_FRONT_RIGHT | SPEAKER_BACK_RIGHT
                                             | SPEAKER_FRONT_RIGHT_OF_CENTER | SPEAKER_SIDE_RIGHT
                                             | SPEAKER_TOP_FRONT_RIGHT | SPEAKER_TOP_BACK_RIGHT;

    uint32_t CountMaskBitsBelow(uint32_t dwChannelMask, uint32_t dwSpeakerFlag)
    {
        uint32_t cBits = 0;
        for (uint32_t dwBits = dwChannelMask & (dwSpeakerFlag - 1); dwBits != 0; dwBits >>= 1)
        {
            cBits += dwBits & 1u;
        }

        return cBits;
    }

    uint32_t CollectSpeakerSlots(uint32_t dwChannelMask, uint32_t dwSpeakerFlags, uint32_t rgSlots[dwSpeakerSlots])
    {
        uint32_t cSlots = 0;
        for (uint32_t dwFlag = 1; dwFlag <= SPEAKER_TOP_BACK_RIGHT; dwFlag <<= 1)
        {
            if ((dwSpeakerFlags & dwFlag) != 0 && (dwChannelMask & dwFlag) != 0)
            {
                rgSlots[cSlots] = CountMaskBitsBelow(dwChannelMask, dwFlag);
                cSlots++;
            }
        }

        return cSlots;
    }

    uint32_t AskEndpointMixChannelMask(uint32_t dwChannels)
    {
        uint32_t dwChannelMask = 0;

        IMMDeviceEnumerator* pEnumerator = nullptr;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                    (void**)&pEnumerator)) || pEnumerator == nullptr)
        {
            return 0;
        }

        IMMDevice* pEndpoint = nullptr;
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pEndpoint)) && pEndpoint != nullptr)
        {
            IAudioClient* pAudioClient = nullptr;
            if (SUCCEEDED(pEndpoint->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pAudioClient)) &&
                pAudioClient != nullptr)
            {
                WAVEFORMATEX* pMixFormat = nullptr;
                if (SUCCEEDED(pAudioClient->GetMixFormat(&pMixFormat)) && pMixFormat != nullptr)
                {
                    if (pMixFormat->nChannels == (WORD)dwChannels && pMixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                        pMixFormat->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX))
                    {
                        dwChannelMask = ((const WAVEFORMATEXTENSIBLE*)pMixFormat)->dwChannelMask;
                    }
                    CoTaskMemFree(pMixFormat);
                }
                pAudioClient->Release();
            }
            pEndpoint->Release();
        }
        pEnumerator->Release();

        return dwChannelMask;
    }
}

XAudio2Device& XAudio2Device::Default()
{
    static XAudio2Device* pDevice = new XAudio2Device();
    return *pDevice;
}

void XAudio2Device::SetHeadless(int bHeadless)
{
    g_bHeadlessInstalled = (bHeadless != 0) ? 1 : 0;
}

int XAudio2Device::IsHeadless()
{
    return g_bHeadlessInstalled;
}

XAudio2Device::XAudio2Device()
{
    pImplementation = new XAudio2DeviceImplementation();
}

XAudio2Device::~XAudio2Device()
{
    CloseDevice();
    delete pImplementation;
}

int XAudio2Device::AddReference(const struct XAudio2DeviceDesc* ptDesc)
{
    if (ptDesc == nullptr)
    {
        return 0;
    }
    if (ptDesc->Channels > XAUDIO2_MAX_AUDIO_CHANNELS)
    {
        return 0;
    }
    if (ptDesc->SampleRate != 0 &&
        (ptDesc->SampleRate < XAUDIO2_MIN_SAMPLE_RATE || ptDesc->SampleRate > XAUDIO2_MAX_SAMPLE_RATE))
    {
        return 0;
    }

    if (pImplementation->iReferenceCount > 0)
    {
        pImplementation->Lock.lock();
        if (pImplementation->bOpen != 0)
        {
            pImplementation->iReferenceCount++;
        }
        pImplementation->Lock.unlock();

        return (pImplementation->bOpen != 0) ? 1 : 0;
    }

    if (OpenDevice(ptDesc) == 0)
    {
        return 0;
    }

    pImplementation->Lock.lock();
    pImplementation->iReferenceCount = 1;
    pImplementation->Lock.unlock();

    return 1;
}

void XAudio2Device::ReleaseReference()
{
    pImplementation->Lock.lock();
    if (pImplementation->iReferenceCount > 0)
    {
        pImplementation->iReferenceCount--;
    }
    int bLastReference = (pImplementation->iReferenceCount == 0) ? 1 : 0;
    pImplementation->Lock.unlock();

    if (bLastReference != 0)
    {
        CloseDevice();
    }
}

int XAudio2Device::GetReferenceCount() const
{
    pImplementation->Lock.lock();
    int iCount = pImplementation->iReferenceCount;
    pImplementation->Lock.unlock();

    return iCount;
}

int XAudio2Device::IsOpen() const
{
    pImplementation->Lock.lock();
    int bOpen = pImplementation->bOpen;
    pImplementation->Lock.unlock();

    return bOpen;
}

uint32_t XAudio2Device::GetChannels() const
{
    pImplementation->Lock.lock();
    uint32_t dwChannels = (pImplementation->bOpen != 0) ? pImplementation->dwChannels : 0;
    pImplementation->Lock.unlock();

    return dwChannels;
}

uint32_t XAudio2Device::GetChannelMask() const
{
    pImplementation->Lock.lock();
    uint32_t dwChannelMask = (pImplementation->bOpen != 0) ? pImplementation->dwChannelMask : 0;
    pImplementation->Lock.unlock();

    return dwChannelMask;
}

uint32_t XAudio2Device::GetSampleRate() const
{
    pImplementation->Lock.lock();
    uint32_t dwSampleRate = (pImplementation->bOpen != 0) ? pImplementation->dwSampleRate : 0;
    pImplementation->Lock.unlock();

    return dwSampleRate;
}

uint64_t XAudio2Device::GetRenderSamples() const
{
    pImplementation->Lock.lock();
    uint64_t ullSamples = 0;
    if (pImplementation->bOpen != 0)
    {
        ullSamples = (pImplementation->bHeadless != 0) ? pImplementation->HeadlessRenderSamplesLocked()
                                                       : pImplementation->RenderedSamplesOfEngineLocked();
    }
    pImplementation->Lock.unlock();

    return ullSamples;
}

uint64_t XAudio2Device::GetRenderMs() const
{
    pImplementation->Lock.lock();
    uint64_t ullMs = 0;
    if (pImplementation->bOpen != 0 && pImplementation->dwSampleRate != 0)
    {
        uint64_t ullSamples = (pImplementation->bHeadless != 0) ? pImplementation->HeadlessRenderSamplesLocked()
                                                                : pImplementation->RenderedSamplesOfEngineLocked();
        ullMs = ullSamples * 1000 / pImplementation->dwSampleRate;
    }
    pImplementation->Lock.unlock();

    return ullMs;
}

void XAudio2Device::AdvanceTime(uint32_t iMilliseconds)
{
    pImplementation->Lock.lock();
    if (pImplementation->bOpen == 0 || pImplementation->bHeadless == 0)
    {
        pImplementation->Lock.unlock();
        return;
    }

    pImplementation->ullHeadlessMs += iMilliseconds;

    for (size_t iIndex = 0; iIndex < pImplementation->rgStreams.size(); iIndex++)
    {
        pImplementation->rgStreams[iIndex]->ConsumeSimulatedLocked(iMilliseconds);
    }
    pImplementation->Lock.unlock();
}

uint32_t XAudio2Device::GetLatencyBlockBytes(const struct XAudio2PcmFormat* ptFormat) const
{
    if (!XAudio2Device::IsFormatValid(ptFormat))
    {
        return 0;
    }

    pImplementation->Lock.lock();
    uint32_t dwLatencyMs = (pImplementation->Desc.LatencyMs != 0) ? pImplementation->Desc.LatencyMs
                                                                  : XAUDIO2_LATENCY_MS_DEFAULT;
    pImplementation->Lock.unlock();

    uint64_t ullFrames = ((uint64_t)dwLatencyMs * ptFormat->SampleRate + 999) / 1000;

    return (uint32_t)(ullFrames * ptFormat->Channels * ptFormat->BitsPerSample / 8);
}

int XAudio2Device::IsFormatNative(const struct XAudio2PcmFormat* ptFormat)
{
    if (!XAudio2Device::IsFormatValid(ptFormat))
    {
        return 0;
    }

    if (ptFormat->bByteSwapped != 0)
    {
        return 0;
    }
    if (ptFormat->BitsPerSample == 8)
    {
        return (ptFormat->bSigned == 0) ? 1 : 0;
    }

    return (ptFormat->bSigned != 0) ? 1 : 0;
}

int XAudio2Device::IsFormatValid(const struct XAudio2PcmFormat* ptFormat)
{
    if (ptFormat == nullptr)
    {
        return 0;
    }
    if (ptFormat->Channels < 1 || ptFormat->Channels > 2)
    {
        return 0;
    }
    if (ptFormat->BitsPerSample != 8 && ptFormat->BitsPerSample != 16)
    {
        return 0;
    }
    if (ptFormat->BitsPerSample == 16 && ptFormat->bSigned == 0)
    {
        return 0;
    }
    if (ptFormat->BitsPerSample == 8 && ptFormat->bByteSwapped != 0)
    {
        return 0;
    }
    if (ptFormat->SampleRate < XAUDIO2_MIN_SAMPLE_RATE || ptFormat->SampleRate > XAUDIO2_MAX_SAMPLE_RATE)
    {
        return 0;
    }

    return 1;
}

void XAudio2Device::CalculatePanGains(uint32_t dwSourceChannels, float fPan, float rgGains[2])
{
    if (rgGains == nullptr)
    {
        return;
    }

    if (fPan < XAUDIO2_PAN_LEFT)
    {
        fPan = XAUDIO2_PAN_LEFT;
    }
    if (fPan > XAUDIO2_PAN_RIGHT)
    {
        fPan = XAUDIO2_PAN_RIGHT;
    }

    if (dwSourceChannels <= 1)
    {
        rgGains[0] = 0.5f - fPan * 0.5f;
        rgGains[1] = 0.5f + fPan * 0.5f;
        return;
    }

    float fLeft = 1.0f - fPan;
    float fRight = 1.0f + fPan;

    rgGains[0] = (fLeft > XAUDIO2_UNITY_GAIN) ? XAUDIO2_UNITY_GAIN : fLeft;
    rgGains[1] = (fRight > XAUDIO2_UNITY_GAIN) ? XAUDIO2_UNITY_GAIN : fRight;
}

void XAudio2Device::CalculatePanMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, uint32_t dwDestinationChannels,
                                 float fPan, float* rgMatrix)
{
    if (rgMatrix == nullptr)
    {
        return;
    }

    uint32_t dwSource = (dwSourceChannels == 0) ? 1 : ((dwSourceChannels > 2) ? 2 : dwSourceChannels);
    uint32_t dwDestination = (dwDestinationChannels == 0) ? 1 : dwDestinationChannels;

    float rgGains[2] = { 0.0f, 0.0f };
    CalculatePanGains(dwSource, fPan, rgGains);
    float fLeft = rgGains[0];
    float fRight = rgGains[1];

    for (uint32_t iEntry = 0; iEntry < dwSource * dwDestination; iEntry++)
    {
        rgMatrix[iEntry] = 0.0f;
    }

    uint32_t rgLeftSlots[dwSpeakerSlots];
    uint32_t rgRightSlots[dwSpeakerSlots];
    uint32_t cLeftSlots = CollectSpeakerSlots(dwChannelMask, dwLeftSpeakerFlags, rgLeftSlots);
    uint32_t cRightSlots = CollectSpeakerSlots(dwChannelMask, dwRightSpeakerFlags, rgRightSlots);

    if (cLeftSlots == 0 && cRightSlots == 0)
    {
        if (dwDestination == 1)
        {
            for (uint32_t dwRow = 0; dwRow < dwSource; dwRow++)
            {
                rgMatrix[dwRow * dwDestination] = 1.0f;
            }

            return;
        }

        rgLeftSlots[0] = 0;
        cLeftSlots = 1;
        rgRightSlots[0] = 1;
        cRightSlots = 1;
    }

    for (uint32_t dwRow = 0; dwRow < dwSource; dwRow++)
    {
        float rgRowGains[2];
        rgRowGains[0] = (dwRow == 0) ? fLeft : 0.0f;
        rgRowGains[1] = (dwSource == 1 || dwRow == 1) ? fRight : 0.0f;

        for (uint32_t iSlot = 0; iSlot < cLeftSlots; iSlot++)
        {
            rgMatrix[dwRow * dwDestination + rgLeftSlots[iSlot]] = rgRowGains[0];
        }
        for (uint32_t iSlot = 0; iSlot < cRightSlots; iSlot++)
        {
            rgMatrix[dwRow * dwDestination + rgRightSlots[iSlot]] = rgRowGains[1];
        }
    }
}

void XAudio2Device::CalculateStereoMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, float* rgMatrix)
{
    if (rgMatrix == nullptr)
    {
        return;
    }

    uint32_t dwSource = (dwSourceChannels == 0) ? 1 : ((dwSourceChannels > 2) ? 2 : dwSourceChannels);

    uint32_t dwDestination = CountMaskBitsBelow(dwChannelMask, SPEAKER_ALL);

    for (uint32_t iEntry = 0; iEntry < dwSource * dwDestination; iEntry++)
    {
        rgMatrix[iEntry] = 0.0f;
    }
    if (dwDestination == 0)
    {
        return;
    }

    if (dwSource == 1)
    {
        for (uint32_t iColumn = 0; iColumn < dwDestination; iColumn++)
        {
            rgMatrix[iColumn] = 1.0f;
        }

        return;
    }

    if (dwDestination == 1)
    {
        rgMatrix[0] = 1.0f;
        rgMatrix[dwDestination] = 1.0f;

        return;
    }

    uint32_t iColumn = 0;
    for (uint32_t dwFlag = 1; dwFlag <= SPEAKER_TOP_BACK_RIGHT; dwFlag <<= 1)
    {
        if ((dwChannelMask & dwFlag) == 0)
        {
            continue;
        }

        int bLowFrequency = (dwFlag & SPEAKER_LOW_FREQUENCY) != 0;
        rgMatrix[iColumn] = ((dwFlag & dwStereoLeftSpeakerFlags) != 0 || bLowFrequency) ? 1.0f : 0.0f;
        rgMatrix[dwDestination + iColumn] = ((dwFlag & dwStereoRightSpeakerFlags) != 0 || bLowFrequency) ? 1.0f : 0.0f;
        iColumn++;
    }
}

int XAudio2Device::OpenDevice(const struct XAudio2DeviceDesc* ptDesc)
{
    pImplementation->Lock.lock();
    int bOpened = pImplementation->OpenEngineLocked(ptDesc);
    pImplementation->Lock.unlock();

    return bOpened;
}

void XAudio2Device::CloseDevice()
{
    std::vector<XAudio2Stream*> rgClosing;

    pImplementation->Lock.lock();
    if (pImplementation->bOpen == 0)
    {
        pImplementation->Lock.unlock();
        return;
    }

    rgClosing.swap(pImplementation->rgStreams);

    pImplementation->rgSamplePool.clear();
    pImplementation->rgEvents.clear();
    pImplementation->ullEventSequence = 0;
    pImplementation->Lock.unlock();

    for (size_t iIndex = 0; iIndex < rgClosing.size(); iIndex++)
    {
        XAudio2Stream* pStream = rgClosing[iIndex];

        pStream->SuspendCallbacksLocked();
        pStream->CloseVoiceUnlocked();

        delete pStream;
    }

    pImplementation->Lock.lock();
    pImplementation->CloseEngineLocked();
    pImplementation->Lock.unlock();
}

XAudio2DeviceImplementation::XAudio2DeviceImplementation()
{
    Desc.Channels = 0;
    Desc.SampleRate = 0;
    Desc.MaxStreams = XAUDIO2_MAX_STREAMS_DEFAULT;
    Desc.MaxSamples = XAUDIO2_MAX_SAMPLES_DEFAULT;
    Desc.LatencyMs = XAUDIO2_LATENCY_MS_DEFAULT;
    Desc.bHeadless = 0;

    pEngine = nullptr;
    pMasterVoice = nullptr;
    dwChannels = 0;
    dwSampleRate = 0;
    dwChannelMask = 0;
    bHeadless = 0;
    bOpen = 0;
    bOwnsComInitialization = 0;
    iReferenceCount = 0;
    ullEventSequence = 0;
    ullHeadlessMs = 0;
    ullEngineStartMs = 0;
}

int XAudio2DeviceImplementation::OpenEngineLocked(const struct XAudio2DeviceDesc* ptDesc)
{
    Desc = *ptDesc;
    if (Desc.MaxStreams == 0)
    {
        Desc.MaxStreams = XAUDIO2_MAX_STREAMS_DEFAULT;
    }
    if (Desc.MaxSamples == 0)
    {
        Desc.MaxSamples = XAUDIO2_MAX_SAMPLES_DEFAULT;
    }
    if (Desc.LatencyMs == 0)
    {
        Desc.LatencyMs = XAUDIO2_LATENCY_MS_DEFAULT;
    }

    bHeadless = (Desc.bHeadless != 0 || g_bHeadlessInstalled != 0) ? 1 : 0;
    ullHeadlessMs = 0;
    ullEventSequence = 0;
    rgEvents.clear();
    rgStreams.clear();
    rgSamplePool.clear();

    if (bHeadless != 0)
    {
        dwChannels = (Desc.Channels != 0) ? Desc.Channels : XAUDIO2_HEADLESS_DEFAULT_CHANNELS;
        dwSampleRate = (Desc.SampleRate != 0) ? Desc.SampleRate : XAUDIO2_HEADLESS_DEFAULT_SAMPLE_RATE;

        if (dwChannels == 1)
        {
            dwChannelMask = SPEAKER_FRONT_CENTER;
        }
        else if (dwChannels == 2)
        {
            dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        }
        else
        {
            dwChannelMask = 0;
        }

        bOpen = 1;
        return 1;
    }

    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bOwnsComInitialization = (hr == S_OK) ? 1 : 0;
    if (hr == RPC_E_CHANGED_MODE)
    {
        CloseEngineLocked();
        return 0;
    }

    UINT32 dwFlags = 0;
#if defined(_DEBUG)
    dwFlags = XAUDIO2_DEBUG_ENGINE;
#endif

    hr = XAudio2Create(&pEngine, dwFlags);
    if (FAILED(hr))
    {
        pEngine = nullptr;
        CloseEngineLocked();
        return 0;
    }

#if defined(_DEBUG)
    XAUDIO2_DEBUG_CONFIGURATION recDebug{};

    recDebug.TraceMask = XAUDIO2_LOG_ERRORS | XAUDIO2_LOG_WARNINGS;
    recDebug.BreakMask = 0;
    recDebug.LogThreadID = FALSE;
    recDebug.LogFileline = TRUE;
    recDebug.LogFunctionName = TRUE;
    recDebug.LogTiming = FALSE;
    pEngine->SetDebugConfiguration(&recDebug);
#endif

    hr = pEngine->CreateMasteringVoice(&pMasterVoice, Desc.Channels, Desc.SampleRate, 0, nullptr, nullptr,
                                       AudioCategory_GameEffects);
    if (FAILED(hr))
    {
        pMasterVoice = nullptr;
        CloseEngineLocked();
        return 0;
    }

    XAUDIO2_VOICE_DETAILS recDetails{};
    pMasterVoice->GetVoiceDetails(&recDetails);
    dwChannels = recDetails.InputChannels;
    dwSampleRate = recDetails.InputSampleRate;

    dwChannelMask = AskEndpointMixChannelMask(dwChannels);
    if (dwChannelMask == 0)
    {
        DWORD dwMask = 0;
        pMasterVoice->GetChannelMask(&dwMask);
        dwChannelMask = (uint32_t)dwMask;
    }
    if (dwChannels == 0)
    {
        dwChannels = XAUDIO2_HEADLESS_DEFAULT_CHANNELS;
    }
    if (dwSampleRate == 0)
    {
        dwSampleRate = XAUDIO2_HEADLESS_DEFAULT_SAMPLE_RATE;
    }

    hr = pEngine->StartEngine();
    if (FAILED(hr))
    {
        CloseEngineLocked();
        return 0;
    }

    ullEngineStartMs = (uint64_t)GetTickCount64();
    bOpen = 1;

    return 1;
}

void XAudio2DeviceImplementation::CloseEngineLocked()
{
    if (pMasterVoice != nullptr)
    {
        pMasterVoice->DestroyVoice();
        pMasterVoice = nullptr;
    }
    if (pEngine != nullptr)
    {
        pEngine->StopEngine();
        pEngine->Release();
        pEngine = nullptr;
    }
    if (bOwnsComInitialization != 0)
    {
        CoUninitialize();
        bOwnsComInitialization = 0;
    }

    bOpen = 0;
    dwChannels = 0;
    dwSampleRate = 0;
    dwChannelMask = 0;
    rgStreams.clear();
    rgEvents.clear();
    ullEventSequence = 0;
}

void XAudio2DeviceImplementation::AppendEventLocked(XAudio2Stream* pStream, enum XAudio2EventKind eKind,
                                                    uint64_t ullToken, uint64_t ullPositionBytes, uint32_t dwStatus)
{
    XAudio2EventEntry Entry{};

    Entry.Event.Stream = pStream;
    Entry.Event.Kind = eKind;
    Entry.Event.Token = ullToken;
    Entry.Event.PositionBytes = ullPositionBytes;
    Entry.Event.Status = dwStatus;
    Entry.ullSequence = ++ullEventSequence;

    rgEvents.push_back(Entry);
    if (rgEvents.size() > XAUDIO2_EVENT_QUEUE_CAPACITY)
    {
        rgEvents.pop_front();
    }
}

void XAudio2DeviceImplementation::ForgetStreamEventsLocked(XAudio2Stream* pStream)
{
    for (std::deque<XAudio2EventEntry>::iterator itEntry = rgEvents.begin(); itEntry != rgEvents.end();)
    {
        if (itEntry->Event.Stream == pStream)
        {
            itEntry = rgEvents.erase(itEntry);
        }
        else
        {
            itEntry++;
        }
    }
}

int XAudio2DeviceImplementation::EraseStreamLocked(XAudio2Stream* pStream)
{
    for (size_t iIndex = 0; iIndex < rgStreams.size(); iIndex++)
    {
        if (rgStreams[iIndex] == pStream)
        {
            rgStreams.erase(rgStreams.begin() + iIndex);
            return 1;
        }
    }

    return 0;
}

void XAudio2DeviceImplementation::BuildPanMatrixLocked(uint32_t dwSourceChannels, float fPan,
                                                       std::vector<float>& rgMatrix) const
{
    uint32_t dwSource = (dwSourceChannels == 0) ? 1 : ((dwSourceChannels > 2) ? 2 : dwSourceChannels);
    uint32_t dwDestination = (dwChannels == 0) ? 1 : dwChannels;

    rgMatrix.assign((size_t)dwSource * dwDestination, 0.0f);

    XAudio2Device::CalculatePanMatrix(dwChannelMask, dwSource, dwDestination, fPan, rgMatrix.data());
}

uint64_t XAudio2DeviceImplementation::HeadlessRenderSamplesLocked() const
{
    return ullHeadlessMs * dwSampleRate / 1000;
}

uint64_t XAudio2DeviceImplementation::RenderedSamplesOfEngineLocked() const
{
    uint64_t ullMs = (uint64_t)GetTickCount64() - ullEngineStartMs;

    return ullMs * dwSampleRate / 1000;
}
