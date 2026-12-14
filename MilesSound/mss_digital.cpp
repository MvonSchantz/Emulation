#include "pch.h"
#include "mss.h"
#include "mss_debug.h"
#include "mss_digital.h"

#include <stddef.h>
#include <string.h>

static void MilesSoundApplyPanLaw(struct _SAMPLE* pSample)
{
    float rgPanGains[2];

    MilesSoundPanGains(pSample->save_pan, rgPanGains);

    pSample->left_volume = rgPanGains[0];
    pSample->right_volume = rgPanGains[1];
}

static void MilesSoundResetSampleRecord(struct _SAMPLE* pSample)
{
    MilesSoundVoice::Return(pSample);

    pSample->status = SMP_DONE;

    pSample->start[0] = NULL;
    pSample->len[0] = 0;
    pSample->pos[0] = 0;
    pSample->done[0] = 0;

    pSample->start[1] = NULL;
    pSample->len[1] = 0;
    pSample->pos[1] = 0;
    pSample->done[1] = 1;

    pSample->current_buffer = 0;
    pSample->last_buffer = -2;
    pSample->starved = 1;

    pSample->loop_count = 1;
    pSample->loop_start = 0;
    pSample->loop_end = -1;

    pSample->format = DIG_F_MONO_8;
    pSample->flags = 0;

    pSample->playback_rate = 11025;

    pSample->save_volume = 1.0f;
    pSample->save_pan = 0.5f;
    MilesSoundApplyPanLaw(pSample);

    pSample->SOB = NULL;
    pSample->EOB = NULL;
    pSample->EOS = NULL;

    pSample->adpcm.blocksize = 256;
    pSample->adpcm.blockleft = 0;
    pSample->adpcm.extrasamples = 0;

    pSample->ulCanonicalFrameBytes = 0;
    pSample->ulCanonicalBlockBytes = 0;
    pSample->ulSubmitRate = 11025;
    pSample->ulRateRepeats = 1;
    pSample->fPitchRatio = 1.0f;
    pSample->ulResumeBeginSamples = 0;
    pSample->ulResumeLoopCount = 0;
    pSample->bCanonicalValid = 0;
    pSample->vCanonicalData.clear();
}

static int MilesSoundPrepareCanonicalData(struct _SAMPLE* pSample)
{
    struct MilesSoundSampleLayout recLayout;
    std::vector<int16_t> rgCanonical;
    uint32_t cCanonicalBytes;
    uint32_t cCanonicalSamples;
    uint32_t cSourceSampleFrames;
    uint32_t cRepeats;
    uint32_t dwSubmitRate;

    pSample->bCanonicalValid = 0;
    pSample->vCanonicalData.clear();
    pSample->ulCanonicalFrameBytes = 0;
    pSample->ulCanonicalBlockBytes = 0;
    pSample->ulRateRepeats = 1;
    pSample->fPitchRatio = 1.0f;

    if (MilesSoundReadLayout(pSample->format, pSample->flags, &recLayout) == 0)
    {
        AIL_set_error("Unknown sample format.");
        return 0;
    }
    if (recLayout.bSupported == 0)
    {
        AIL_set_error("Sample format not supported.");
        return 0;
    }

    if (pSample->len[0] == 0 || pSample->start[0] == NULL)
    {
        AIL_set_error("No sample data.");
        return 0;
    }

    if ((pSample->len[0] % recLayout.GranularityBytes) != 0)
    {
        AIL_set_error("Sample data is not a whole number of samples.");
        return 0;
    }

    cSourceSampleFrames = pSample->len[0] / recLayout.GranularityBytes;
    pSample->ulCanonicalFrameBytes = MilesSoundCanonicalFrameBytes(&recLayout);

    cRepeats = MilesSoundRateFloorRepeats(pSample->playback_rate, &dwSubmitRate);

    if (recLayout.bWidened != 0 || cRepeats > 1)
    {
        cCanonicalBytes = cSourceSampleFrames * pSample->ulCanonicalFrameBytes;
        rgCanonical.resize((size_t)cCanonicalBytes / sizeof(int16_t));

        cCanonicalBytes = MilesSoundCanonicalize(&recLayout, pSample->start[0], pSample->len[0], rgCanonical.data(),
                                                 cCanonicalBytes);
        if (cCanonicalBytes == 0)
        {
            AIL_set_error("Sample data refused.");
            return 0;
        }

        if (cRepeats > 1)
        {
            cCanonicalSamples = (uint32_t)rgCanonical.size() * cRepeats;
            pSample->vCanonicalData.resize((size_t)cCanonicalSamples);

            cCanonicalBytes = MilesSoundRepeatSampleFrames(rgCanonical.data(), cSourceSampleFrames, recLayout.Channels,
                                                           cRepeats, pSample->vCanonicalData.data(),
                                                           (uint32_t)pSample->vCanonicalData.size() * sizeof(int16_t));
            if (cCanonicalBytes == 0)
            {
                AIL_set_error("Sample data refused.");
                pSample->vCanonicalData.clear();
                return 0;
            }
        }
        else
        {
            pSample->vCanonicalData.swap(rgCanonical);
        }
    }

    pSample->ulRateRepeats = cRepeats;
    pSample->ulSubmitRate = dwSubmitRate;
    pSample->fPitchRatio = 1.0f / (float)cRepeats;
    pSample->ulCanonicalBlockBytes = (pSample->vCanonicalData.empty() != 0)
                                          ? pSample->len[0]
                                          : (uint32_t)pSample->vCanonicalData.size() * (uint32_t)sizeof(int16_t);
    pSample->bCanonicalValid = 1;

    return 1;
}

static int MilesSoundStartPlayback(struct _SAMPLE* pSample, uint32_t cBeginSamples, uint32_t cLoopCount)
{
    if (pSample->bCanonicalValid == 0)
    {
        if (MilesSoundPrepareCanonicalData(pSample) == 0)
        {
            return 0;
        }
    }

    if (pSample->len[0] == 0 || pSample->start[0] == NULL)
    {
        AIL_set_error("Sample block refused.");
        return 0;
    }

    if (MilesSoundVoice::Play(pSample, cBeginSamples, cLoopCount) == 0)
    {
        AIL_set_error("No sample voice available.");
        return 0;
    }

    pSample->status = SMP_PLAYING;

    return 1;
}

static uint32_t MilesSoundSubmittedSampleFrames(const struct _SAMPLE* pSample, uint32_t ulByteOffset)
{
    struct MilesSoundSampleLayout recLayout;

    if (MilesSoundReadLayout(pSample->format, pSample->flags, &recLayout) == 0)
    {
        return 0;
    }
    if (recLayout.bSupported == 0)
    {
        return 0;
    }

    return (ulByteOffset / recLayout.GranularityBytes) * pSample->ulRateRepeats;
}

MilesSoundDigital& MilesSoundDigital::Default()
{
    static MilesSoundDigital recDigital;
    return recDigital;
}

MilesSoundDigital::MilesSoundDigital()
{
    pDriver = nullptr;
    pMidiDriver = nullptr;
    bDeviceReferenced = 0;
}

MilesSoundDigital::~MilesSoundDigital()
{
    Shutdown();
}

int MilesSoundDigital::IsDigitalDriverInstalled() const
{
    return (pDriver != nullptr) ? 1 : 0;
}

struct _DIG_DRIVER* MilesSoundDigital::GetDigitalDriver() const
{
    return pDriver;
}

struct _SAMPLE* MilesSoundDigital::ValidateSample(HSAMPLE S) const
{
    struct _SAMPLE* pSample = (struct _SAMPLE*)S;

    if (pDriver == nullptr || pSample == nullptr)
    {
        return nullptr;
    }

    if (pSample < pDriver->samples || pSample >= pDriver->samples + pDriver->n_samples)
    {
        return nullptr;
    }
    if (pSample->status == SMP_FREE)
    {
        return nullptr;
    }

    return pSample;
}

struct _SAMPLE* MilesSoundDigital::AllocateSampleHandle(struct _DIG_DRIVER* pDriverIn)
{
    struct _SAMPLE* pSample;
    struct _DIG_DRIVER* pDriver = pDriverIn;
    S32 iSample;

    if (pDriver == nullptr || pDriver != this->pDriver)
    {
        return nullptr;
    }

    for (iSample = 0; iSample < pDriver->n_samples; iSample++)
    {
        if (pDriver->samples[iSample].status == SMP_FREE)
        {
            break;
        }
    }

    if (iSample >= pDriver->n_samples)
    {
        AIL_set_error("Out of sample handles.");
        return nullptr;
    }

    pSample = &pDriver->samples[iSample];

    MilesSoundResetSampleRecord(pSample);

    return pSample;
}

HSAMPLE cdecl AIL_API_allocate_sample_handle(HDIGDRIVER dig)
{
    return (HSAMPLE)MilesSoundDigital::Default().AllocateSampleHandle(dig);
}

HSAMPLE AILEXPORT AIL_allocate_sample_handle(HDIGDRIVER dig)
{
    HSAMPLE result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_allocate_sample_handle(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)dig));
        }

    result = AIL_API_allocate_sample_handle(dig);

    RESULT
        {
        outreshex(static_cast<unsigned long>((uintptr_t)result));
        }

    END;
    return result;
}

void cdecl AIL_API_init_sample(HSAMPLE S)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    MilesSoundResetSampleRecord(pSample);
}

void AILEXPORT AIL_init_sample(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_init_sample(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_init_sample(S);

    END;
}

void cdecl AIL_API_release_sample_handle(HSAMPLE S)
{
    struct _SAMPLE* pSample;

    if (S == NULL)
    {
        return;
    }

    pSample = MilesSoundDigital::Default().ValidateSample(S);
    if (pSample == nullptr)
    {
        return;
    }

    MilesSoundVoice::Return(pSample);

    pSample->bCanonicalValid = 0;
    pSample->vCanonicalData.clear();
    pSample->status = SMP_FREE;
}

void AILEXPORT AIL_release_sample_handle(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_release_sample_handle(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_release_sample_handle(S);

    END;
}

U32 cdecl AIL_API_sample_status(HSAMPLE S)
{
    struct _SAMPLE* pSample;

    if (S == NULL)
    {
        return 0;
    }

    pSample = MilesSoundDigital::Default().ValidateSample(S);
    if (pSample == nullptr)
    {
        return SMP_DONE;
    }

    if (pSample->status == SMP_PLAYING && MilesSoundVoice::IsDone(pSample) != 0)
    {
        MilesSoundVoice::Return(pSample);
        pSample->status = SMP_DONE;
    }

    return pSample->status;
}

U32 AILEXPORT AIL_sample_status(HSAMPLE S)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_sample_status(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    result = AIL_API_sample_status(S);

    RESULT
        {
        outresint(result);
        }

    END;
    return result;
}

void cdecl AIL_API_end_sample(HSAMPLE S)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if (pSample->status == SMP_DONE)
    {
        return;
    }

    pSample->status = SMP_DONE;
    pSample->starved = 1;

    MilesSoundVoice::Return(pSample);

}

void AILEXPORT AIL_end_sample(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_end_sample(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_end_sample(S);

    END;
}

void cdecl AIL_API_set_sample_user_data(HSAMPLE S, U32 index, intptr_t value)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }
    if (index >= 8)
    {
        return;
    }

    pSample->user_data[index] = value;
}

void AILEXPORT AIL_set_sample_user_data(HSAMPLE S, U32 index, intptr_t value)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_user_data(0x%llX,%ld,%lld)\r\n",
                    static_cast<unsigned long long>((uintptr_t)S), static_cast<signed long>(index),
                    static_cast<long long>(value));
        }

    AIL_API_set_sample_user_data(S, index, value);

    END;
}

intptr_t cdecl AIL_API_sample_user_data(HSAMPLE S, U32 index)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return 0;
    }
    if (index >= 8)
    {
        return 0;
    }

    return pSample->user_data[index];
}

intptr_t AILEXPORT AIL_sample_user_data(HSAMPLE S, U32 index)
{
    intptr_t result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_sample_user_data(0x%lX,%lu)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), static_cast<unsigned long>(index));
        }

    result = AIL_API_sample_user_data(S, index);

    RESULT
        {
        outresint(static_cast<U32>(result));
        }

    END;
    return result;
}

void cdecl AIL_API_set_sample_loop_block(HSAMPLE S, S32 loop_start_offset, S32 loop_end_offset)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);
    struct MilesSoundSampleLayout recLayout;
    U32 gran;

    if (pSample == nullptr)
    {
        return;
    }

    gran = 1;
    if (MilesSoundReadLayout(pSample->format, pSample->flags, &recLayout) != 0)
    {
        gran = recLayout.GranularityBytes;
    }

    pSample->loop_start = ((loop_start_offset + (S32)gran / 2) / (S32)gran) * (S32)gran;
    pSample->loop_end = loop_end_offset;
}

void AILEXPORT AIL_set_sample_loop_block(HSAMPLE S, S32 loop_start_offset, S32 loop_end_offset)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_loop_block(0x%lX,%ld,%ld)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), loop_start_offset, loop_end_offset);
        }

    AIL_API_set_sample_loop_block(S, loop_start_offset, loop_end_offset);

    END;
}

void cdecl AIL_API_set_sample_loop_count(HSAMPLE S, S32 loop_count)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    pSample->loop_count = loop_count;
}

void AILEXPORT AIL_set_sample_loop_count(HSAMPLE S, S32 loop_count)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_loop_count(0x%lX,%ld)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), loop_count);
        }

    AIL_API_set_sample_loop_count(S, loop_count);

    END;
}

void cdecl AIL_API_set_sample_pan(HSAMPLE S, S32 pan)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    pSample->save_pan = MilesSoundCanonicalPan(pan);
    MilesSoundApplyPanLaw(pSample);

    MilesSoundVoice::ApplyLevels(pSample);
}

void AILEXPORT AIL_set_sample_pan(HSAMPLE S, S32 pan)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_pan(0x%lX,%ld)\r\n", static_cast<unsigned long>((uintptr_t)S), pan);
        }

    AIL_API_set_sample_pan(S, pan);

    END;
}

void cdecl AIL_API_set_sample_volume(HSAMPLE S, S32 volume)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    pSample->save_volume = MilesSoundCanonicalVolume(volume);
    MilesSoundVoice::ApplyLevels(pSample);
}

void AILEXPORT AIL_set_sample_volume(HSAMPLE S, S32 volume)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_volume(0x%lX,%ld)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), volume);
        }

    AIL_API_set_sample_volume(S, volume);

    END;
}

void cdecl AIL_API_start_sample(HSAMPLE S)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if (pSample->len[0] == 0 || pSample->start[0] == NULL)
    {
        return;
    }

    if (pSample->status == SMP_PLAYING)
    {
        MilesSoundVoice::Return(pSample);
    }

    pSample->pos[0] = 0;

    MilesSoundStartPlayback(pSample, 0, MilesSoundLoopCount(pSample->loop_count));
}

void AILEXPORT AIL_start_sample(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_start_sample(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_start_sample(S);

    END;
}

void cdecl AIL_API_stop_sample(HSAMPLE S)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if (pSample->status != SMP_PLAYING)
    {
        return;
    }

    MilesSoundVoice::Stop(pSample);

    pSample->status = SMP_STOPPED;
}

void AILEXPORT AIL_stop_sample(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_stop_sample(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_stop_sample(S);

    END;
}

void cdecl AIL_API_resume_sample(HSAMPLE S)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if (pSample->status == SMP_STOPPED)
    {
        MilesSoundStartPlayback(pSample, pSample->ulResumeBeginSamples, pSample->ulResumeLoopCount);
        return;
    }

    if (pSample->status == SMP_DONE)
    {
        if (pSample->len[0] == 0 || pSample->start[0] == NULL)
        {
            return;
        }
        if (pSample->bCanonicalValid == 0 && MilesSoundPrepareCanonicalData(pSample) == 0)
        {
            return;
        }

        MilesSoundStartPlayback(pSample, MilesSoundSubmittedSampleFrames(pSample, pSample->pos[0]),
                                MilesSoundLoopCount(pSample->loop_count));
    }
}

void AILEXPORT AIL_resume_sample(HSAMPLE S)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_resume_sample(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)S));
        }

    AIL_API_resume_sample(S);

    END;
}

void cdecl AIL_API_set_sample_playback_rate(HSAMPLE S, S32 playback_rate)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if (playback_rate > 0)
    {
        pSample->playback_rate = playback_rate;

        pSample->bCanonicalValid = 0;

    }
}

void AILEXPORT AIL_set_sample_playback_rate(HSAMPLE S, S32 playback_rate)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_playback_rate(0x%lX,%ld)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), playback_rate);
        }

    AIL_API_set_sample_playback_rate(S, playback_rate);

    END;
}

void cdecl AIL_API_set_sample_type(HSAMPLE S, S32 format, U32 flags)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    if ((format != pSample->format) || (flags != pSample->flags))
    {
        pSample->format = format;
        pSample->flags = flags;

        pSample->bCanonicalValid = 0;
        pSample->adpcm.blockleft = 0;
        pSample->adpcm.extrasamples = 0;
    }
}

void AILEXPORT AIL_set_sample_type(HSAMPLE S, S32 format, U32 flags)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_type(0x%lX,%ld,%lu)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), format, flags);
        }

    AIL_API_set_sample_type(S, format, flags);

    END;
}

void cdecl AIL_API_set_sample_address(HSAMPLE S, void const FAR *start, U32 len)
{
    struct _SAMPLE* pSample = MilesSoundDigital::Default().ValidateSample(S);

    if (pSample == nullptr)
    {
        return;
    }

    pSample->start[0] = start;
    pSample->len[0] = len;

    pSample->start[1] = NULL;
    pSample->len[1] = 0;

    pSample->bCanonicalValid = 0;
    MilesSoundPrepareCanonicalData(pSample);
}

void AILEXPORT AIL_set_sample_address(HSAMPLE S, void const FAR *start, U32 len)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_sample_address(0x%lX,0x%lX,%lu)\r\n",
                    static_cast<unsigned long>((uintptr_t)S), static_cast<unsigned long>((uintptr_t)start), len);
        }

    AIL_API_set_sample_address(S, start, len);

    END;
}
