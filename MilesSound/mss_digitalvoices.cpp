#include "pch.h"
#include "mss_digital.h"

#include "XAudio2System.h"

#include <windows.h>
#include <guiddef.h>
#include <ks.h>
#include <ksmedia.h>

#include <math.h>
#include <new>
#include <string.h>
#include <vector>

static constexpr uint32_t MSS_STREAM_HEADROOM = 40;

static constexpr S32 MSS_MAX_SAMPLE_HANDLES = 1024;

static uint32_t MatrixColumnOfSpeaker(uint32_t dwChannelMask, uint32_t dwSpeakerBit)
{
    uint32_t cColumn = 0;
    uint32_t dwBit = 1;

    if ((dwChannelMask & dwSpeakerBit) == 0)
    {
        return 0xFFFFFFFFu;
    }

    while (dwBit < dwSpeakerBit)
    {
        if ((dwChannelMask & dwBit) != 0)
        {
            cColumn++;
        }
        dwBit <<= 1;
    }

    return cColumn;
}

static int ReadPlayableLayout(const struct _SAMPLE* pSample, struct MilesSoundSampleLayout* ptLayout)
{
    if (MilesSoundReadLayout(pSample->format, pSample->flags, ptLayout) == 0)
    {
        return 0;
    }

    return (ptLayout->bSupported != 0) ? 1 : 0;
}

static void SubmitLoopRegion(const struct _SAMPLE* pSample, uint32_t* pulBeginSamples, uint32_t* pulLengthSamples)
{
    struct MilesSoundSampleLayout recLayout;
    uint32_t cSourceSampleFrames;

    *pulBeginSamples = 0;
    *pulLengthSamples = 0;

    if (ReadPlayableLayout(pSample, &recLayout) == 0)
    {
        return;
    }
    if (pSample->len[0] == 0)
    {
        return;
    }

    cSourceSampleFrames = pSample->len[0] / recLayout.GranularityBytes;

    MilesSoundLoopRegion(&recLayout, cSourceSampleFrames, pSample->loop_start, pSample->loop_end,
                         pulBeginSamples, pulLengthSamples);

    *pulBeginSamples *= pSample->ulRateRepeats;
    *pulLengthSamples *= pSample->ulRateRepeats;
}

static void FillVoiceMatrix(const struct _SAMPLE* pSample, std::vector<float>& rgMatrix)
{
    float rgPanGains[2];
    uint32_t dwChannels;
    uint32_t dwChannelMask;
    uint32_t dwSourceChannels;
    uint32_t cLeftColumn;
    uint32_t cRightColumn;

    rgMatrix.clear();

    dwChannels = XAudio2_GetChannels();
    if (dwChannels == 0)
    {
        return;
    }

    dwChannelMask = XAudio2_GetChannelMask();
    dwSourceChannels = (pSample->format == DIG_F_STEREO_8 || pSample->format == DIG_F_STEREO_16) ? 2u : 1u;

    MilesSoundPanGains(pSample->save_pan, rgPanGains);

    rgMatrix.assign((size_t)dwSourceChannels * (size_t)dwChannels, 0.0f);

    if (dwChannels == 1)
    {
        rgMatrix[0] = 1.0f;
        return;
    }

    cLeftColumn = MatrixColumnOfSpeaker(dwChannelMask, SPEAKER_FRONT_LEFT);
    cRightColumn = MatrixColumnOfSpeaker(dwChannelMask, SPEAKER_FRONT_RIGHT);

    if (cLeftColumn >= dwChannels || cRightColumn >= dwChannels)
    {
        cLeftColumn = 0;
        cRightColumn = 1;
    }

    rgMatrix[cLeftColumn] = rgPanGains[0];
    rgMatrix[(size_t)(dwSourceChannels - 1) * (size_t)dwChannels + cRightColumn] = rgPanGains[1];
}

int MilesSoundVoice::FillVoice(const struct _SAMPLE* pSample, struct XAudio2StreamDesc* ptVoiceDesc,
                               std::vector<float>& rgMatrix)
{
    struct MilesSoundSampleLayout recLayout;

    if (ReadPlayableLayout(pSample, &recLayout) == 0)
    {
        return 0;
    }

    memset(ptVoiceDesc, 0, sizeof(*ptVoiceDesc));

    ptVoiceDesc->Format.SampleRate = pSample->ulSubmitRate;
    ptVoiceDesc->Format.Channels = recLayout.Channels;
    ptVoiceDesc->Format.BitsPerSample = recLayout.CanonicalBitsPerSample;
    ptVoiceDesc->Format.bSigned = 1;
    ptVoiceDesc->Format.bByteSwapped = recLayout.bByteSwapped;

    ptVoiceDesc->MaxFrequencyRatio = 0.0f;
    ptVoiceDesc->FrequencyRatio = pSample->fPitchRatio;
    ptVoiceDesc->Volume = MilesSoundVolumeGain(pSample->save_volume);
    ptVoiceDesc->Pan = XAUDIO2_PAN_CENTER;
    ptVoiceDesc->LatencyMs = 0;
    ptVoiceDesc->bResampleFilter = (pSample->driver != nullptr) ? (int)pSample->driver->bResampleFilter : 0;

    FillVoiceMatrix(pSample, rgMatrix);

    ptVoiceDesc->rgMatrix = rgMatrix.empty() ? nullptr : rgMatrix.data();

    return 1;
}

int MilesSoundVoice::Play(struct _SAMPLE* pSample, uint32_t cBeginSamples, uint32_t cLoopCount)
{
    struct XAudio2StreamDesc recVoiceDesc;
    struct XAudio2BlockDesc recBlock;
    std::vector<float> rgMatrix;
    void const* pvBlock;
    uint32_t cbBlock;

    if (!pSample->vCanonicalData.empty())
    {
        pvBlock = pSample->vCanonicalData.data();
        cbBlock = (uint32_t)pSample->vCanonicalData.size() * (uint32_t)sizeof(int16_t);
    }
    else
    {
        pvBlock = pSample->start[0];
        cbBlock = pSample->len[0];
    }

    if (pvBlock == nullptr || cbBlock == 0)
    {
        return 0;
    }

    if (MilesSoundVoice::FillVoice(pSample, &recVoiceDesc, rgMatrix) == 0)
    {
        return 0;
    }

    memset(&recBlock, 0, sizeof(recBlock));

    recBlock.PlayBeginSamples = cBeginSamples;
    recBlock.PlayLengthSamples = 0;
    recBlock.bEndOfStream = 1;
    recBlock.LoopCount = cLoopCount;

    if (cLoopCount != XAUDIO2_NO_LOOP_REGION)
    {
        SubmitLoopRegion(pSample, &recBlock.LoopBeginSamples, &recBlock.LoopLengthSamples);
    }

    MilesSoundVoice::Return(pSample);

    pSample->pVoice = XAudio2_PlaySampleDesc(&recVoiceDesc, pvBlock, cbBlock, &recBlock);
    if (pSample->pVoice == nullptr)
    {
        return 0;
    }

    return 1;
}

uint32_t MilesSoundVoice::ResumeBeginSamples(const struct _SAMPLE* pSample)
{
    struct XAudio2StreamState recState;
    uint64_t ullPlayedFrames;
    uint64_t ullFirstPassFrames;
    uint64_t ullPosition;
    uint32_t cLoopBeginSamples;
    uint32_t cLoopLengthSamples;
    uint32_t cBlockSampleFrames;

    if (pSample->pVoice == nullptr || pSample->ulCanonicalFrameBytes == 0 || pSample->ulCanonicalBlockBytes == 0)
    {
        return 0;
    }

    XAudio2_GetStreamState(pSample->pVoice, &recState);

    cBlockSampleFrames = pSample->ulCanonicalBlockBytes / pSample->ulCanonicalFrameBytes;
    SubmitLoopRegion(pSample, &cLoopBeginSamples, &cLoopLengthSamples);

    ullPlayedFrames = recState.PlayedBytes / pSample->ulCanonicalFrameBytes;
    ullPosition = ullPlayedFrames;

    ullFirstPassFrames = (uint64_t)cLoopBeginSamples + (uint64_t)cLoopLengthSamples;
    if (cLoopLengthSamples != 0 && ullPlayedFrames > ullFirstPassFrames)
    {
        ullPosition = (uint64_t)cLoopBeginSamples +
                      ((ullPlayedFrames - ullFirstPassFrames) % (uint64_t)cLoopLengthSamples);
    }

    if (ullPosition >= cBlockSampleFrames)
    {
        ullPosition = cBlockSampleFrames - 1;
    }

    return (uint32_t)ullPosition;
}

uint32_t MilesSoundVoice::ResumeLoopCount(const struct _SAMPLE* pSample)
{
    struct XAudio2StreamState recState;
    uint64_t ullPlayedFrames;
    uint64_t ullFirstPassFrames;
    uint64_t ullPasses;
    uint32_t cLoopCount;
    uint32_t cLoopBeginSamples;
    uint32_t cLoopLengthSamples;

    cLoopCount = MilesSoundLoopCount(pSample->loop_count);

    if (cLoopCount == XAUDIO2_LOOP_INFINITE)
    {
        return XAUDIO2_LOOP_INFINITE;
    }
    if (cLoopCount == XAUDIO2_NO_LOOP_REGION)
    {
        return XAUDIO2_NO_LOOP_REGION;
    }
    if (pSample->pVoice == nullptr || pSample->ulCanonicalFrameBytes == 0)
    {
        return cLoopCount;
    }

    XAudio2_GetStreamState(pSample->pVoice, &recState);

    SubmitLoopRegion(pSample, &cLoopBeginSamples, &cLoopLengthSamples);
    if (cLoopLengthSamples == 0)
    {
        return cLoopCount;
    }

    ullPlayedFrames = recState.PlayedBytes / pSample->ulCanonicalFrameBytes;
    ullFirstPassFrames = (uint64_t)cLoopBeginSamples + (uint64_t)cLoopLengthSamples;

    ullPasses = 1;
    if (ullPlayedFrames > ullFirstPassFrames)
    {
        ullPasses += (ullPlayedFrames - ullFirstPassFrames) / (uint64_t)cLoopLengthSamples;
    }

    if (ullPasses >= (uint64_t)pSample->loop_count)
    {
        return XAUDIO2_NO_LOOP_REGION;
    }

    return (uint32_t)(pSample->loop_count - 1) - (uint32_t)(ullPasses - 1u);
}

void MilesSoundVoice::Stop(struct _SAMPLE* pSample)
{
    if (pSample->pVoice == nullptr)
    {
        return;
    }

    pSample->ulResumeBeginSamples = MilesSoundVoice::ResumeBeginSamples(pSample);
    pSample->ulResumeLoopCount = MilesSoundVoice::ResumeLoopCount(pSample);

    XAudio2_StopSample(pSample->pVoice, 0);
}

void MilesSoundVoice::Return(struct _SAMPLE* pSample)
{
    if (pSample->pVoice == nullptr)
    {
        return;
    }

    XAudio2_ReleaseSample(pSample->pVoice);
    pSample->pVoice = nullptr;
}

int MilesSoundVoice::IsDone(const struct _SAMPLE* pSample)
{
    if (pSample->pVoice == nullptr)
    {
        return 1;
    }

    return XAudio2_IsSamplePlaybackDone(pSample->pVoice);
}

void MilesSoundVoice::ApplyLevels(struct _SAMPLE* pSample)
{
    std::vector<float> rgMatrix;

    if (pSample->pVoice == nullptr)
    {
        return;
    }

    XAudio2_SetVolume(pSample->pVoice, MilesSoundVolumeGain(pSample->save_volume));

    FillVoiceMatrix(pSample, rgMatrix);

    if (rgMatrix.empty() == 0)
    {
        XAudio2_SetMatrix(pSample->pVoice, rgMatrix.data());
    }
    else
    {
        XAudio2_ClearMatrix(pSample->pVoice);
    }
}

void MilesSoundVoice::ReleaseAllVoices(struct _DIG_DRIVER* pDriver)
{
    S32 iSample;

    if (pDriver == nullptr || pDriver->samples == nullptr)
    {
        return;
    }

    for (iSample = 0; iSample < pDriver->n_samples; iSample++)
    {
        MilesSoundVoice::Return(&pDriver->samples[iSample]);
    }
}

S32 MilesSoundDigital::InstallDigitalDriver(struct _DIG_DRIVER** ppDriver)
{
    struct XAudio2DeviceDesc recDesc;
    struct _DIG_DRIVER* pNewDriver;
    S32 iSample;
    S32 n_samples;

    if (pDriver != nullptr)
    {
        if (ppDriver != nullptr)
        {
            *ppDriver = pDriver;
        }
        return AIL_INIT_SUCCESS;
    }

    n_samples = AIL_preference[DIG_MIXER_CHANNELS];
    if (n_samples <= 0)
    {
        n_samples = DEFAULT_DMC;
    }
    if (n_samples > MSS_MAX_SAMPLE_HANDLES)
    {
        n_samples = MSS_MAX_SAMPLE_HANDLES;
    }

    pNewDriver = new (std::nothrow) struct _DIG_DRIVER;
    if (pNewDriver == nullptr)
    {
        AIL_set_error("Out of memory.");
        return AIL_INIT_FAILURE;
    }

    memset((void*)pNewDriver, 0, sizeof(*pNewDriver));

    pNewDriver->samples = new (std::nothrow) struct _SAMPLE[(size_t)n_samples];
    if (pNewDriver->samples == nullptr)
    {
        delete pNewDriver;
        AIL_set_error("Out of memory.");
        return AIL_INIT_FAILURE;
    }

    pNewDriver->n_samples = n_samples;
    pNewDriver->bResampleFilter = (AIL_preference[DIG_ENABLE_RESAMPLE_FILTER] != 0) ? 1 : 0;

    for (iSample = 0; iSample < n_samples; iSample++)
    {
        memset((void*)&pNewDriver->samples[iSample], 0, sizeof(pNewDriver->samples[iSample]));

        pNewDriver->samples[iSample].tag[0] = 'H';
        pNewDriver->samples[iSample].tag[1] = 'S';
        pNewDriver->samples[iSample].tag[2] = 'A';
        pNewDriver->samples[iSample].tag[3] = 'M';
        pNewDriver->samples[iSample].driver = pNewDriver;
        pNewDriver->samples[iSample].status = SMP_FREE;
    }

    memset(&recDesc, 0, sizeof(recDesc));
    recDesc.MaxSamples = (uint32_t)n_samples;
    recDesc.MaxStreams = (uint32_t)n_samples + MSS_STREAM_HEADROOM;

    bDeviceReferenced = XAudio2_AddReference(&recDesc);
    if (bDeviceReferenced == 0)
    {
        AIL_set_error("No sound device.");
    }

    pDriver = pNewDriver;
    DIG_first = pDriver;

    if (ppDriver != nullptr)
    {
        *ppDriver = pDriver;
    }

    return AIL_INIT_SUCCESS;
}

S32 MilesSoundDigital::InstallMidiDriver(struct _MDI_DRIVER** ppDriver)
{
    struct _MDI_DRIVER* pNewMidiDriver;

    if (pMidiDriver != nullptr)
    {
        if (ppDriver != nullptr)
        {
            *ppDriver = pMidiDriver;
        }
        return AIL_INIT_SUCCESS;
    }

    pNewMidiDriver = new (std::nothrow) struct _MDI_DRIVER;
    if (pNewMidiDriver == nullptr)
    {
        AIL_set_error("Out of memory.");
        return AIL_INIT_FAILURE;
    }

    pNewMidiDriver->next = nullptr;

    pMidiDriver = pNewMidiDriver;
    MDI_first = pMidiDriver;

    if (ppDriver != nullptr)
    {
        *ppDriver = pMidiDriver;
    }

    return AIL_INIT_SUCCESS;
}

void MilesSoundDigital::Shutdown()
{
    MilesSoundVoice::ReleaseAllVoices(pDriver);

    if (pDriver != nullptr)
    {
        delete[] pDriver->samples;
        pDriver->samples = nullptr;
        pDriver->next = nullptr;
        delete pDriver;
        pDriver = nullptr;
    }

    if (pMidiDriver != nullptr)
    {
        pMidiDriver->next = nullptr;
        delete pMidiDriver;
        pMidiDriver = nullptr;
    }

    DIG_first = nullptr;
    MDI_first = nullptr;

    if (bDeviceReferenced != 0)
    {
        XAudio2_ReleaseReference();
        bDeviceReferenced = 0;
    }
}
