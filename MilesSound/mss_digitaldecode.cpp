
#include "pch.h"
#include "mss_digitaldecode.h"

#include "XAudio2System.h"

#include <math.h>
#include <string.h>

int MilesSoundReadLayout(S32 lFormat, U32 ulFlags, struct MilesSoundSampleLayout* ptLayout)
{
    S32 lFormatCode = lFormat;

    memset(ptLayout, 0, sizeof(*ptLayout));

    ptLayout->CanonicalBitsPerSample = 16;
    ptLayout->bSigned = 1;
    ptLayout->bInterleaved = ((ulFlags & DIG_PCM_SPLIT) != 0) ? 0 : 1;
    ptLayout->bSupported = 1;

    if ((lFormatCode & DIG_F_USING_ASI) != 0)
    {
        ptLayout->bSupported = 0;
        lFormatCode &= ~DIG_F_USING_ASI;
    }
    if ((lFormatCode & DIG_F_ADPCM_MASK) != 0)
    {
        ptLayout->bSupported = 0;
    }

    ptLayout->bByteSwapped = ((ulFlags & DIG_PCM_ORDER) != 0) ? 1 : 0;

    ptLayout->bSigned = ((ulFlags & DIG_PCM_SIGN) != 0) ? 1 : 0;

    switch (lFormatCode)
    {
        case DIG_F_MONO_8:
            ptLayout->Channels = 1;
            ptLayout->BitsPerSample = 8;
            ptLayout->GranularityBytes = 1;
            ptLayout->bWidened = 1;
            break;

        case DIG_F_MONO_16:
            ptLayout->Channels = 1;
            ptLayout->BitsPerSample = 16;
            ptLayout->GranularityBytes = 2;
            ptLayout->bWidened = 0;
            break;

        case DIG_F_STEREO_8:
            ptLayout->Channels = 2;
            ptLayout->BitsPerSample = 8;
            ptLayout->GranularityBytes = 2;
            ptLayout->bWidened = 1;
            break;

        case DIG_F_STEREO_16:
            ptLayout->Channels = 2;
            ptLayout->BitsPerSample = 16;
            ptLayout->GranularityBytes = 4;
            ptLayout->bWidened = 0;
            break;

        case DIG_F_ADPCM_MONO_16:
        case DIG_F_ADPCM_STEREO_16:
            ptLayout->Channels = ((lFormatCode & DIG_F_STEREO_MASK) != 0) ? 2 : 1;
            ptLayout->BitsPerSample = 16;
            ptLayout->GranularityBytes = ((lFormatCode & DIG_F_STEREO_MASK) != 0) ? 2 : 1;
            ptLayout->bWidened = 0;
            break;

        default:
            return 0;
    }

    if (ptLayout->bInterleaved == 0 && ptLayout->Channels == 2)
    {
        ptLayout->bSupported = 0;
    }

    if (ptLayout->bWidened != 0)
    {
        ptLayout->bByteSwapped = 0;
    }

    return 1;
}

uint32_t MilesSoundSourceFrameBytes(const struct MilesSoundSampleLayout* ptLayout)
{
    return ptLayout->Channels * ptLayout->BitsPerSample / 8;
}

uint32_t MilesSoundCanonicalFrameBytes(const struct MilesSoundSampleLayout* ptLayout)
{
    return ptLayout->Channels * ptLayout->CanonicalBitsPerSample / 8;
}

uint32_t MilesSoundCanonicalize(const struct MilesSoundSampleLayout* ptLayout, void const* pvSource,
                                uint32_t cbSource, int16_t* rgDestination, uint32_t cbDestination)
{
    uint32_t cSourceFrames;
    uint32_t cSourceSamples;
    uint32_t cCanonicalBytes;
    uint32_t cIndex;

    if (ptLayout->bSupported == 0 || pvSource == NULL || rgDestination == NULL)
    {
        return 0;
    }

    if (cbSource == 0 || (cbSource % ptLayout->GranularityBytes) != 0)
    {
        return 0;
    }

    cSourceFrames = cbSource / ptLayout->GranularityBytes;
    cSourceSamples = cSourceFrames * (uint32_t)ptLayout->Channels;
    cCanonicalBytes = cSourceFrames * MilesSoundCanonicalFrameBytes(ptLayout);

    if (cbDestination < cCanonicalBytes)
    {
        return 0;
    }

    if (ptLayout->bWidened == 0)
    {
        memcpy(rgDestination, pvSource, cbSource);
        return cbSource;
    }

    if (ptLayout->BitsPerSample == 8)
    {
        U8 const* puSource = (U8 const*)pvSource;

        for (cIndex = 0; cIndex < cSourceSamples; cIndex++)
        {
            if (ptLayout->bSigned != 0)
            {
                rgDestination[cIndex] = (int16_t)((S8)puSource[cIndex] << 8);
            }
            else
            {
                rgDestination[cIndex] = (int16_t)(((int32_t)puSource[cIndex] - 128) << 8);
            }
        }

        return cCanonicalBytes;
    }

    return 0;
}

uint32_t MilesSoundRateFloorRepeats(S32 lPlaybackRate, uint32_t* pulSubmitRate)
{
    uint32_t cRepeats;

    if (lPlaybackRate <= 0)
    {
        *pulSubmitRate = XAUDIO2_MIN_SAMPLE_RATE;
        return 1;
    }

    if (lPlaybackRate >= XAUDIO2_MIN_SAMPLE_RATE)
    {
        *pulSubmitRate = (uint32_t)lPlaybackRate;
        return 1;
    }

    cRepeats = ((uint32_t)XAUDIO2_MIN_SAMPLE_RATE + (uint32_t)lPlaybackRate - 1u) / (uint32_t)lPlaybackRate;

    *pulSubmitRate = (uint32_t)lPlaybackRate * cRepeats;

    return cRepeats;
}

uint32_t MilesSoundRepeatSampleFrames(int16_t const* rgSource, uint32_t cSourceSampleFrames, uint32_t cChannels,
                                      uint32_t cRepeats, int16_t* rgDestination, uint32_t cbDestination)
{
    uint32_t cSourceBytes;
    uint32_t cFrame;
    uint32_t cRepeat;
    uint32_t cWrite;

    if (rgSource == NULL || rgDestination == NULL || cChannels == 0)
    {
        return 0;
    }

    cSourceBytes = cSourceSampleFrames * cChannels * sizeof(int16_t);

    if (cbDestination < cSourceBytes * cRepeats)
    {
        return 0;
    }

    if (cRepeats <= 1)
    {
        memcpy(rgDestination, rgSource, cSourceBytes);
        return cSourceBytes;
    }

    cWrite = 0;
    for (cFrame = 0; cFrame < cSourceSampleFrames; cFrame++)
    {
        for (cRepeat = 0; cRepeat < cRepeats; cRepeat++)
        {
            memcpy(rgDestination + cWrite, rgSource + cFrame * cChannels, cChannels * sizeof(int16_t));
            cWrite += cChannels;
        }
    }

    return cWrite * sizeof(int16_t);
}

void MilesSoundLoopRegion(const struct MilesSoundSampleLayout* ptLayout, uint32_t cSourceSampleFrames,
                          S32 lLoopStartBytes, S32 lLoopEndBytes, uint32_t* pulBeginSamples,
                          uint32_t* pulLengthSamples)
{
    uint32_t cGranularity = ptLayout->GranularityBytes;
    uint32_t cBeginFrames = 0;
    uint32_t cEndFrames;

    if (cSourceSampleFrames == 0)
    {
        *pulBeginSamples = 0;
        *pulLengthSamples = 0;
        return;
    }

    cEndFrames = cSourceSampleFrames - 1;

    if (lLoopStartBytes > 0)
    {
        cBeginFrames = (uint32_t)lLoopStartBytes / cGranularity;
    }
    if (cBeginFrames >= cSourceSampleFrames)
    {
        cBeginFrames = 0;
    }

    if (lLoopEndBytes >= 0)
    {
        cEndFrames = (uint32_t)lLoopEndBytes / cGranularity;
        if (cEndFrames >= cSourceSampleFrames)
        {
            cEndFrames = cSourceSampleFrames - 1;
        }
    }

    if (cEndFrames < cBeginFrames)
    {
        cBeginFrames = 0;
        cEndFrames = cSourceSampleFrames - 1;
    }

    *pulBeginSamples = cBeginFrames;
    *pulLengthSamples = cEndFrames - cBeginFrames + 1;
}

uint32_t MilesSoundLoopCount(S32 lLoopCount)
{
    if (lLoopCount <= 0)
    {
        return XAUDIO2_LOOP_INFINITE;
    }
    if (lLoopCount == 1)
    {
        return XAUDIO2_NO_LOOP_REGION;
    }

    return (uint32_t)(lLoopCount - 1);
}

float MilesSoundCanonicalVolume(S32 lVolume)
{
    if (lVolume <= 0)
    {
        return 0.0f;
    }
    if (lVolume >= 127)
    {
        return 1.0f;
    }

    return (float)lVolume / 127.0f;
}

float MilesSoundCanonicalPan(S32 lPan)
{
    if (lPan <= 0)
    {
        return 0.0f;
    }
    if (lPan >= 127)
    {
        return 1.0f;
    }

    return (float)lPan / 127.0f;
}

float MilesSoundVolumeGain(float fCanonicalVolume)
{
    if (fCanonicalVolume <= 0.0f)
    {
        return 0.0f;
    }
    if (fCanonicalVolume >= 1.0f)
    {
        return 1.0f;
    }

    return powf(fCanonicalVolume, 10.0f / 6.0f);
}

void MilesSoundPanGains(float fCanonicalPan, float rgGains[2])
{
    if (fCanonicalPan <= 0.0f)
    {
        rgGains[0] = 1.0f;
        rgGains[1] = 0.0f;
        return;
    }
    if (fCanonicalPan >= 1.0f)
    {
        rgGains[0] = 0.0f;
        rgGains[1] = 1.0f;
        return;
    }

    rgGains[0] = powf(1.0f - fCanonicalPan, 0.3f);
    rgGains[1] = powf(fCanonicalPan, 0.3f);
}
