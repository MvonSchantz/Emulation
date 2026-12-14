
#include "pch.h"
#include "mss.h"
#include "mss_debug.h"
#include "mss_digital.h"
#include "mss_extension.h"

#define REDBOOK_EMUL_SAMPLE_RATE 44100
#define REDBOOK_EMUL_FRAME_BYTES 4

static int RedbookIsEmulatedImage(const REDBOOK* pHand)
{
    return (pHand != NULL && pHand->EmulMode == EXT_REDBOOK_IMAGE && RedbookEmulation_IsImageRegistered() != 0) ? 1 : 0;
}

static void RedbookEmulFillTrackTable(REDBOOK* pHand)
{
    const U32* rgStartMs = RedbookEmulation_GetTrackStartMs();
    U32 cTracks = RedbookEmulation_GetTrackCount();

    if (cTracks > 99)
    {
        cTracks = 99;
    }

    pHand->info.tracks = cTracks;
    for (U32 iTrack = 0; iTrack < cTracks; iTrack++)
    {
        pHand->info.trackstarts[iTrack] = rgStartMs[iTrack];
    }
    pHand->info.trackstarts[cTracks] = rgStartMs[cTracks];
}

static U32 RedbookEmulTrackOfMs(U32 dwMs)
{
    const U32* rgStartMs = RedbookEmulation_GetTrackStartMs();
    U32 cTracks = RedbookEmulation_GetTrackCount();
    U32 cTrackNumber = 0;

    if (cTracks > 99)
    {
        cTracks = 99;
    }

    for (U32 iTrack = 0; iTrack < cTracks; iTrack++)
    {
        if (dwMs >= rgStartMs[iTrack])
        {
            cTrackNumber = iTrack + 1;
        }
    }

    return cTrackNumber;
}

static void RedbookEmulPlayMs(REDBOOK* pHand, U32 startmsec, U32 endmsec)
{
    HSAMPLE pSample = pHand->EmulSample;
    const unsigned char* pRegion;
    U32 cRegionBytes;
    U32 dwRegionStartMs;
    unsigned long long ullByteStart;
    unsigned long long ullByteEnd;
    unsigned long long ullByteLength;

    if (pSample == NULL)
    {
        return;
    }

    pRegion = (const unsigned char*)RedbookEmulation_GetRegionPointer();
    cRegionBytes = RedbookEmulation_GetRegionBytes();
    dwRegionStartMs = RedbookEmulation_GetRegionStartMs();

    if (pRegion == NULL || cRegionBytes == 0)
    {
        return;
    }

    if (startmsec < dwRegionStartMs)
    {
        startmsec = dwRegionStartMs;
    }
    if (endmsec <= startmsec)
    {
        endmsec = (U32)((unsigned long long)dwRegionStartMs
                        + ((unsigned long long)cRegionBytes * 1000ull) / 176400ull);
        if (endmsec <= startmsec)
        {
            return;
        }
    }

    ullByteStart = ((unsigned long long)(startmsec - dwRegionStartMs) * 176400ull) / 1000ull;
    ullByteEnd = ((unsigned long long)(endmsec - startmsec) * 176400ull) / 1000ull;

    ullByteStart = (ullByteStart / REDBOOK_EMUL_FRAME_BYTES) * REDBOOK_EMUL_FRAME_BYTES;
    if (ullByteStart >= (unsigned long long)cRegionBytes)
    {
        return;
    }

    ullByteLength = (ullByteEnd / REDBOOK_EMUL_FRAME_BYTES) * REDBOOK_EMUL_FRAME_BYTES;
    if (ullByteStart + ullByteLength > (unsigned long long)cRegionBytes)
    {
        ullByteLength = (unsigned long long)cRegionBytes - ullByteStart;
        ullByteLength = (ullByteLength / REDBOOK_EMUL_FRAME_BYTES) * REDBOOK_EMUL_FRAME_BYTES;
    }
    if (ullByteLength == 0)
    {
        return;
    }

    AIL_init_sample(pSample);
    AIL_set_sample_type(pSample, DIG_F_STEREO_16, 0);
    AIL_set_sample_address(pSample, pRegion + ullByteStart, (U32)ullByteLength);
    AIL_set_sample_playback_rate(pSample, REDBOOK_EMUL_SAMPLE_RATE);
    AIL_set_sample_loop_count(pSample, 1);
    AIL_set_sample_volume(pSample, pHand->EmulVolume);

    AIL_start_sample(pSample);

    pHand->EmulCurrentTrack = RedbookEmulTrackOfMs(startmsec);
}

static void RedbookEmulStop(REDBOOK* pHand)
{
    if (pHand->EmulSample != NULL)
    {
        AIL_end_sample(pHand->EmulSample);
    }
}

static U32 rbstatus(U32 which)
{
    (void)which;
    return 0;
}

static U32 rbcontents(U32 which, REDBOOKTRACKINFO *info)
{
    (void)which;
    (void)info;
    return 0;
}

static U32 rbpos(U32 which, S32 msortrack)
{
    (void)which;
    (void)msortrack;
    return 0;
}

static void rbplay(U32 which, U32 start, U32 leng)
{
    (void)which;
    (void)start;
    (void)leng;
}

static void rbstop(U32 which)
{
    (void)which;
}

static void rbclose(void)
{
}

HREDBOOK cdecl AIL_API_redbook_open_drive(S32 drive)
{
    HREDBOOK hand = (HREDBOOK)AIL_mem_alloc_lock(sizeof(REDBOOK));
    struct _DIG_DRIVER* pDriver;

    if (hand == NULL)
    {
        return NULL;
    }

    memset((void*)hand, 0, sizeof(REDBOOK));

    hand->DeviceID = (U32)drive;
    hand->readcontents = 0;
    hand->EmulVolume = 100;
    hand->EmulMode = (U32)RedbookEmulation_GetMode();

    if (hand->EmulMode == EXT_REDBOOK_IMAGE && RedbookEmulation_IsImageRegistered() != 0)
    {
        pDriver = MilesSoundDigital::Default().GetDigitalDriver();
        if (pDriver != NULL)
        {
            hand->EmulSample = MilesSoundDigital::Default().AllocateSampleHandle(pDriver);

            if (hand->EmulSample != NULL)
            {
                AIL_init_sample(hand->EmulSample);
                AIL_set_sample_type(hand->EmulSample, DIG_F_STEREO_16, 0);
                AIL_set_sample_playback_rate(hand->EmulSample, REDBOOK_EMUL_SAMPLE_RATE);
                AIL_set_sample_pan(hand->EmulSample, 64);
                AIL_set_sample_volume(hand->EmulSample, hand->EmulVolume);
            }
        }

        RedbookEmulFillTrackTable(hand);
        hand->readcontents = 1;
    }

    return hand;
}

HREDBOOK AILEXPORT AIL_redbook_open_drive(S32 drive)
{
    HREDBOOK result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_open_drive(%c:)\r\n", drive);
        }

    result = AIL_API_redbook_open_drive(drive);

    RESULT
        {
        outreshex(static_cast<unsigned long>((uintptr_t)result));
        }

    END;
    return result;
}

void cdecl AIL_API_redbook_close(HREDBOOK hand)
{
    if (hand == NULL)
    {
        return;
    }

    if (hand->EmulSample != NULL)
    {
        AIL_release_sample_handle(hand->EmulSample);
        hand->EmulSample = NULL;
    }

    rbclose();
    AIL_mem_free_lock(hand);
}

void AILEXPORT AIL_redbook_close(HREDBOOK hand)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_close(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)hand));
        }

    AIL_API_redbook_close(hand);

    END;
}

S32 cdecl AIL_API_redbook_set_volume(HREDBOOK hand, S32 volume)
{
    if (RedbookIsEmulatedImage(hand) != 0)
    {
        if (volume < 0)
        {
            volume = 0;
        }
        if (volume > 127)
        {
            volume = 127;
        }

        hand->EmulVolume = volume;

        if (hand->EmulSample != NULL)
        {
            AIL_set_sample_volume(hand->EmulSample, volume);
        }

        return 1;
    }

    (void)hand;
    (void)volume;
    return 0;
}

S32 AILEXPORT AIL_redbook_set_volume(HREDBOOK hand, S32 volume)
{
    S32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_set_volume(0x%lX,%ld)\r\n", static_cast<unsigned long>((uintptr_t)hand), volume);
        }

    result = AIL_API_redbook_set_volume(hand, volume);

    RESULT
        {
        outresint(static_cast<unsigned long>(result));
        }

    END;
    return result;
}

U32 cdecl AIL_API_redbook_status(HREDBOOK hand)
{
    U32 stat;
    U32 sampleStatus;

    if (hand != NULL && RedbookIsEmulatedImage(hand) != 0)
    {
        if (hand->EmulSample == NULL)
        {
            return REDBOOK_STOPPED;
        }

        sampleStatus = AIL_sample_status(hand->EmulSample);
        if ((sampleStatus & SMP_PLAYING) != 0)
        {
            return REDBOOK_PLAYING;
        }

        return (hand->paused != 0) ? REDBOOK_PAUSED : REDBOOK_STOPPED;
    }

    if (hand != NULL)
    {
        stat = rbstatus(hand->DeviceID);
        if (stat != 0)
        {
            if (hand->readcontents != 0)
            {
                if (rbcontents(hand->DeviceID, &hand->info) != 0)
                {
                    hand->readcontents = 0;
                }
                else
                {
                    goto error;
                }
            }

            if (stat == 1)
            {
                return REDBOOK_PLAYING;
            }

            return (hand->paused != 0) ? REDBOOK_PAUSED : REDBOOK_STOPPED;
        }

    error:
        hand->paused = 0;
        hand->readcontents = 1;
    }

    return REDBOOK_ERROR;
}

U32 AILEXPORT AIL_redbook_status(HREDBOOK hand)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_status(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)hand));
        }

    result = AIL_API_redbook_status(hand);

    RESULT
        {
        outresint(result);
        }

    END;
    return result;
}

U32 cdecl AIL_API_redbook_track(HREDBOOK hand)
{
    if (AIL_redbook_status(hand) == REDBOOK_PLAYING)
    {
        if (RedbookIsEmulatedImage(hand) != 0)
        {
            return hand->EmulCurrentTrack;
        }

        return rbpos(hand->DeviceID, 1);
    }

    return 0;
}

U32 AILEXPORT AIL_redbook_track(HREDBOOK hand)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_track(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)hand));
        }

    result = AIL_API_redbook_track(hand);

    RESULT
        {
        outresint(result);
        }

    END;
    return result;
}

U32 cdecl AIL_API_redbook_tracks(HREDBOOK hand)
{
    if (AIL_redbook_status(hand) == REDBOOK_ERROR)
    {
        return REDBOOK_ERROR;
    }

    return hand->info.tracks;
}

U32 AILEXPORT AIL_redbook_tracks(HREDBOOK hand)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_tracks(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)hand));
        }

    result = AIL_API_redbook_tracks(hand);

    RESULT
        {
        INDENT;
        AIL_fprintf(AIL_debugfile, "Result = %d\r\n", result);
        }

    END;
    return result;
}

void cdecl AIL_API_redbook_track_info(HREDBOOK hand, U32 tracknum, U32 *startmsec, U32 *endmsec)
{
    if ((AIL_redbook_status(hand) == REDBOOK_ERROR) || (tracknum < 1) || (tracknum > hand->info.tracks))
    {
        if (startmsec != NULL)
        {
            *startmsec = 0;
        }

        if (endmsec != NULL)
        {
            *endmsec = 0;
        }

        return;
    }

    if (startmsec != NULL)
    {
        *startmsec = hand->info.trackstarts[tracknum - 1];
    }

    if (endmsec != NULL)
    {
        *endmsec = hand->info.trackstarts[tracknum] - 1;
    }
}

void AILEXPORT AIL_redbook_track_info(HREDBOOK hand, U32 tracknum, U32 FAR *startmsec, U32 FAR *endmsec)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_track_info(0x%lX, %d, 0x%lX, 0x%lX)\r\n",
            static_cast<unsigned long>((uintptr_t)hand), tracknum,
            static_cast<unsigned long>((uintptr_t)startmsec), static_cast<unsigned long>((uintptr_t)endmsec));
        }

    AIL_API_redbook_track_info(hand, tracknum, startmsec, endmsec);

    END;
}

U32 cdecl AIL_API_redbook_play(HREDBOOK hand, U32 startmsec, U32 endmsec)
{
    U32 stat;

    if (RedbookIsEmulatedImage(hand) != 0)
    {
        RedbookEmulStop(hand);
        hand->paused = 0;

        if (startmsec | endmsec)
        {
            hand->lastendsec = endmsec;
            RedbookEmulPlayMs(hand, startmsec, endmsec);
        }

        return AIL_redbook_status(hand);
    }

    stat = AIL_redbook_status(hand);

    if (stat != REDBOOK_ERROR)
    {
        if (stat != REDBOOK_STOPPED)
        {
            rbstop(hand->DeviceID);
        }

        if (startmsec | endmsec)
        {
            hand->lastendsec = endmsec;
            rbplay(hand->DeviceID, startmsec, endmsec - startmsec);
        }
    }

    return AIL_redbook_status(hand);
}

U32 AILEXPORT AIL_redbook_play(HREDBOOK hand, U32 startmsec, U32 endmsec)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_play(0x%lX, %d, %d)\r\n",
            static_cast<unsigned long>((uintptr_t)hand), startmsec, endmsec);
        }

    result = AIL_API_redbook_play(hand, startmsec, endmsec);

    RESULT
        {
        outresint(result);
        }

    END;
    return result;
}

U32 cdecl AIL_API_redbook_stop(HREDBOOK hand)
{
    if (RedbookIsEmulatedImage(hand) != 0)
    {
        hand->paused = 0;
        RedbookEmulStop(hand);
        hand->EmulCurrentTrack = 0;
        return AIL_redbook_status(hand);
    }

    if (AIL_redbook_status(hand) != REDBOOK_ERROR)
    {
        hand->paused = 0;
        rbstop(hand->DeviceID);
        rbstop(hand->DeviceID);
    }

    return AIL_redbook_status(hand);
}

U32 AILEXPORT AIL_redbook_stop(HREDBOOK hand)
{
    U32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_redbook_stop(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)hand));
        }

    result = AIL_API_redbook_stop(hand);

    RESULT
        {
        outresint(result);
        }

    END;
    return result;
}

U32 AILCALL AIL_redbook_pause(HREDBOOK hand)
{
    if (RedbookIsEmulatedImage(hand) != 0)
    {
        if (hand->EmulSample != NULL && (AIL_sample_status(hand->EmulSample) & SMP_PLAYING) != 0)
        {
            hand->paused = 1;
            AIL_stop_sample(hand->EmulSample);
            return REDBOOK_PAUSED;
        }

        return AIL_redbook_status(hand);
    }

    (void)hand;
    return 0;
}

U32 AILCALL AIL_redbook_resume(HREDBOOK hand)
{
    if (RedbookIsEmulatedImage(hand) != 0)
    {
        if (hand->EmulSample != NULL)
        {
            hand->paused = 0;
            AIL_resume_sample(hand->EmulSample);
            return REDBOOK_PLAYING;
        }

        return AIL_redbook_status(hand);
    }

    (void)hand;
    return 0;
}
