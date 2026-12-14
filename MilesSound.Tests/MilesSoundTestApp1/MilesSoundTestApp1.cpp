
#include <cmath>
#include <cstdio>
#include <cstring>

#include <windows.h>

#include "mss.h"

namespace
{
    constexpr S32 ToneHz = 440;
    constexpr int ToneFullScaleAmplitude = 12000;
    constexpr S32 CenterPan = 64;
    constexpr S32 ToneDurationMs = 700;
    constexpr S32 SilenceGapMs = 700;
    constexpr S32 FadeMs = 15;
    constexpr int PollMs = 25;

    constexpr int HandleCount = 16;
    constexpr U32 UserDataCount = 8;
    constexpr U32 ToneBufferBytes = 256 * 1024;

    struct TONE_LAYOUT
    {
        const char* szName;
        S32 Format;
        int cBits;
        int cChannels;
        S32 Rate;
        int cFadeOutMs;
    };

    const TONE_LAYOUT rgToneLayouts[] = {
        { "8 bit mono", DIG_F_MONO_8, 8, 1, 11025, FadeMs },
        { "16 bit mono", DIG_F_MONO_16, 16, 1, 22050, FadeMs },
        { "16 bit stereo", DIG_F_STEREO_16, 16, 2, 44100, FadeMs },
        { "8 bit stereo", DIG_F_STEREO_8, 8, 2, 11025, FadeMs },
        { "16 bit mono, looped", DIG_F_MONO_16, 16, 1, 22050, 100 },
    };

    constexpr int ToneLayoutCount = (int)(sizeof(rgToneLayouts) / sizeof(rgToneLayouts[0]));

    HSAMPLE rgSampleHandles[HandleCount];
    HDIGDRIVER pDigDriver = NULL;
    U8 rgToneBytes[ToneBufferBytes];
    U32 cbToneBytes = 0;

    void BuildToneBytes(const TONE_LAYOUT* pLayout)
    {
        memset(rgToneBytes, 0, sizeof(rgToneBytes));

        U32 cFrames = (U32)(((long long)pLayout->Rate * ToneDurationMs) / 1000);
        U32 cFrameBytes = (U32)(pLayout->cBits / 8) * (U32)pLayout->cChannels;
        U32 cFadeInFrames = (U32)(((long long)pLayout->Rate * FadeMs) / 1000);
        U32 cFadeOutFrames = (U32)(((long long)pLayout->Rate * pLayout->cFadeOutMs) / 1000);
        double fStep = (2.0 * 3.1415926535897931 * (double)ToneHz) / (double)pLayout->Rate;

        if (cFadeInFrames == 0)
        {
            cFadeInFrames = 1;
        }
        if (cFadeOutFrames == 0)
        {
            cFadeOutFrames = 1;
        }

        if (cFrames * cFrameBytes > sizeof(rgToneBytes))
        {
            cFrames = (U32)(sizeof(rgToneBytes) / cFrameBytes);
        }

        for (U32 iFrame = 0; iFrame < cFrames; iFrame++)
        {
            double fEnvelope = 1.0;

            if (iFrame < cFadeInFrames)
            {
                fEnvelope = (double)iFrame / (double)cFadeInFrames;
            }
            else if (iFrame + cFadeOutFrames >= cFrames)
            {
                fEnvelope = (double)(cFrames - iFrame) / (double)cFadeOutFrames;
            }

            double fValue = fEnvelope * sin(fStep * (double)iFrame);

            for (int iChannel = 0; iChannel < pLayout->cChannels; iChannel++)
            {
                if (pLayout->cBits == 8)
                {
                    rgToneBytes[iFrame * cFrameBytes + (U32)iChannel] =
                        (U8)(128 + (int)((ToneFullScaleAmplitude / 256.0) * fValue));
                }
                else
                {
                    short sValue = (short)(ToneFullScaleAmplitude * fValue);
                    memcpy(&rgToneBytes[iFrame * cFrameBytes + (U32)iChannel * 2],
                           &sValue,
                           sizeof(short));
                }
            }
        }

        cbToneBytes = cFrames * cFrameBytes;
    }

    void PrintSampleStatus(const char* szStage, HSAMPLE pSample)
    {
        U32 dwStatus = AIL_sample_status(pSample);

        printf("    %s: status 0x%X%s%s%s%s, AIL_last_error() = \"%s\"\n",
               szStage,
               dwStatus,
               ((dwStatus & SMP_FREE) != 0) ? " FREE" : "",
               ((dwStatus & SMP_DONE) != 0) ? " DONE" : "",
               ((dwStatus & SMP_PLAYING) != 0) ? " PLAYING" : "",
               ((dwStatus & SMP_PLAYINGBUTRELEASED) != 0) ? " PLAYINGBUTRELEASED" : "",
               AIL_last_error());
    }

    void SilenceGap(const char* szName)
    {
        printf("    silence for %d ms (%s)\n", SilenceGapMs, szName);
        Sleep(SilenceGapMs);
    }

    void SleepUntilElapsed(U32 dwStartMs, U32 dwTargetMs)
    {
        while (AIL_ms_count() - dwStartMs < dwTargetMs)
        {
            Sleep(5);
        }
    }

    int FindFreeHandleIndex()
    {
        for (int iHandle = 0; iHandle < HandleCount; iHandle++)
        {
            if (rgSampleHandles[iHandle] != NULL && AIL_sample_status(rgSampleHandles[iHandle]) == SMP_DONE)
            {
                return iHandle;
            }
        }

        return -1;
    }

    void PlayToneOnHandle(int iHandle, const TONE_LAYOUT* pLayout, int bLoopForever)
    {
        HSAMPLE pSample = rgSampleHandles[iHandle];

        AIL_init_sample(pSample);
        AIL_set_sample_type(pSample, pLayout->Format, 0);
        AIL_set_sample_address(pSample, rgToneBytes, cbToneBytes);
        AIL_set_sample_playback_rate(pSample, pLayout->Rate);
        AIL_set_sample_pan(pSample, CenterPan);

        if (bLoopForever != 0)
        {
            U32 cFrameBytes = (U32)(pLayout->cBits / 8) * (U32)pLayout->cChannels;

            AIL_set_sample_loop_count(pSample, 0);
            AIL_set_sample_loop_block(pSample, 0, (S32)(cbToneBytes - cFrameBytes));
        }

        AIL_start_sample(pSample);
        AIL_set_sample_volume(pSample, 127);

        for (U32 iUserData = 0; iUserData < UserDataCount; iUserData++)
        {
            AIL_set_sample_user_data(pSample, iUserData, 0);
        }
    }
}

int main()
{

    printf("AIL_startup_stack() -> %ld\n", AIL_startup_stack());
    AIL_set_driver_directory("SOUND");
    AIL_set_preference(DIG_USE_STEREO, TRUE);
    AIL_set_preference(DIG_HARDWARE_SAMPLE_RATE, 22050);
    AIL_set_preference(DIG_USE_16_BITS, TRUE);
    AIL_set_preference(DIG_SS_LOCK, TRUE);
    AIL_set_preference(DIG_LATENCY, 50);
    AIL_set_preference(DIG_SERVICE_RATE, 250);
    AIL_set_preference(DIG_MIXER_CHANNELS, 24);

    S32 iInstallResult = AIL_install_DIG_INI(&pDigDriver);

    printf("AIL_install_DIG_INI -> %ld%s, driver 0x%llX, AIL_last_error() = \"%s\"\n",
           iInstallResult,
           (iInstallResult == AIL_NO_INI_FILE) ? " (AIL_NO_INI_FILE)" : "",
           (unsigned long long)(uintptr_t)pDigDriver,
           AIL_last_error());

    if (pDigDriver == NULL)
    {
        printf("No digital driver: the app cannot allocate sample handles.\n");
        AIL_shutdown();
        return 1;
    }


    int cHandles = 0;

    for (int iHandle = 0; iHandle < HandleCount; iHandle++)
    {
        rgSampleHandles[iHandle] = AIL_allocate_sample_handle(pDigDriver);

        if (rgSampleHandles[iHandle] != NULL)
        {
            AIL_init_sample(rgSampleHandles[iHandle]);
            cHandles++;
        }
    }

    printf("Allocated %d of %d sample handles, AIL_last_error() = \"%s\"\n",
           cHandles, HandleCount, AIL_last_error());

    if (cHandles == 0)
    {
        printf("No sample handle: the app cannot play a tone.\n");
        AIL_shutdown();
        return 1;
    }

    PrintSampleStatus("after allocation", rgSampleHandles[0]);


    for (int iLayout = 0; iLayout < ToneLayoutCount; iLayout++)
    {
        const TONE_LAYOUT* pLayout = &rgToneLayouts[iLayout];
        int bLoopForever = (iLayout + 1 == ToneLayoutCount) ? 1 : 0;

        BuildToneBytes(pLayout);

        int iHandle = FindFreeHandleIndex();

        if (iHandle < 0)
        {
            printf("No handle is ready for the %s tone.\n", pLayout->szName);
            break;
        }

        printf("TONE %d OF %d: %s, %u bytes at %ld Hz, %d ms expected\n",
               iLayout + 1, ToneLayoutCount, pLayout->szName, cbToneBytes, pLayout->Rate,
               ToneDurationMs);

        U32 dwStartMs = AIL_ms_count();

        PlayToneOnHandle(iHandle, pLayout, bLoopForever);

        if (bLoopForever != 0)
        {
            U32 dwCutMs = (U32)(ToneDurationMs - pLayout->cFadeOutMs / 4);

            printf("    the loop is stopped %lu ms into the tone, in its %d ms fade out\n",
                   (unsigned long)dwCutMs, pLayout->cFadeOutMs);

            SleepUntilElapsed(dwStartMs, dwCutMs);
            AIL_stop_sample(rgSampleHandles[iHandle]);
            PrintSampleStatus("after AIL_stop_sample", rgSampleHandles[iHandle]);
            SilenceGap("stopped loop");

            dwStartMs = AIL_ms_count();
            AIL_resume_sample(rgSampleHandles[iHandle]);
            PrintSampleStatus("after AIL_resume_sample", rgSampleHandles[iHandle]);
            SleepUntilElapsed(dwStartMs, (U32)ToneDurationMs);
            AIL_end_sample(rgSampleHandles[iHandle]);
            PrintSampleStatus("after AIL_end_sample", rgSampleHandles[iHandle]);
            SilenceGap("ended loop");
            continue;
        }

        int iPlayedMs = 0;

        while (iPlayedMs < ToneDurationMs + 3000)
        {
            Sleep(PollMs);
            iPlayedMs += PollMs;

            if (AIL_sample_status(rgSampleHandles[iHandle]) != SMP_PLAYING)
            {
                break;
            }
        }

        printf("    the handle reported the sample done after %d ms of polling, %lu ms by AIL_ms_count()\n",
               iPlayedMs, (unsigned long)(AIL_ms_count() - dwStartMs));
        PrintSampleStatus("sample finished", rgSampleHandles[iHandle]);
        SilenceGap(pLayout->szName);
    }


    for (int iHandle = 0; iHandle < HandleCount; iHandle++)
    {
        if (rgSampleHandles[iHandle] != NULL)
        {
            AIL_release_sample_handle(rgSampleHandles[iHandle]);
            rgSampleHandles[iHandle] = NULL;
        }
    }

    AIL_shutdown();

    printf("MilesSoundTestApp1 done.\n");

    return 0;
}
