#include "pch.h"
#include "mss_extension.h"

#include "Iso9660Emulation.h"
#include "mss_digital.h"
#include "XAudio2System.h"

namespace
{
    struct RedbookImageEmulation
    {
        int Registered;
        unsigned int DiskHandle;
        const void* RegionPointer;
        U32 RegionBytes;
        U32 RegionStartMs;
        U32 TrackCount;
        U32 TrackStartMs[101];
    };

    S32 sEmulationMode = EXT_REDBOOK_PHYSICAL;
    RedbookImageEmulation sImage = {};

    const unsigned long long AUDIO_BYTES_PER_MS_NUMERATOR = 176400ull;
    const unsigned long long AUDIO_MS_DENOMINATOR = 1000ull;

    U32 AudioRegionEndMs(U32 regionStartMs, U32 regionBytes)
    {
        unsigned long long ullFramesMs = (unsigned long long)regionStartMs
            + ((unsigned long long)regionBytes * AUDIO_BYTES_PER_MS_NUMERATOR) / AUDIO_MS_DENOMINATOR;
        return (U32)ullFramesMs;
    }

    void ClearImageRecord()
    {
        sImage = {};
    }
}

void AIL_EXT_redbook_set_emulation(S32 emulationMode)
{
    sEmulationMode = emulationMode;
}

S32 AIL_EXT_redbook_register_track_files(S32 numberOfTracks, char** redbookTrackFiles)
{
    (void)numberOfTracks;
    (void)redbookTrackFiles;
    return 0;
}

S32 AIL_EXT_redbook_register_track_image(U32 redbookDiscHandle)
{
    ClearImageRecord();

    const unsigned int diskHandle = redbookDiscHandle;
    if (diskHandle == 0)
    {
        return 0;
    }

    U32 musicTrackCount = Iso9660_GetNumberOfMusicTracks(diskHandle);
    if (musicTrackCount == 0)
    {
        return 0;
    }

    const void* regionPointer = Iso9660_GetMusicRegionPointer(diskHandle);
    U32 regionBytes = Iso9660_GetMusicRegionSize(diskHandle);
    U32 regionStartMs = Iso9660_GetMusicRegionStartMs(diskHandle);
    if (regionPointer == nullptr || regionBytes == 0)
    {
        return 0;
    }

    U32 trackCount = Iso9660_GetNumberOfTracks(diskHandle);
    if (trackCount == 0 || trackCount > 100)
    {
        return 0;
    }

    for (U32 track = 0; track < trackCount; track++)
    {
        sImage.TrackStartMs[track] = Iso9660_GetTrackStartMs(diskHandle, track);
    }
    sImage.TrackStartMs[trackCount] = AudioRegionEndMs(regionStartMs, regionBytes);

    sImage.DiskHandle = diskHandle;
    sImage.RegionPointer = regionPointer;
    sImage.RegionBytes = regionBytes;
    sImage.RegionStartMs = regionStartMs;
    sImage.TrackCount = trackCount;
    sImage.Registered = 1;

    return 1;
}

void AIL_EXT_redbook_close_emulation()
{
    ClearImageRecord();
    sEmulationMode = EXT_REDBOOK_PHYSICAL;
}

S32 RedbookEmulation_GetMode()
{
    return sEmulationMode;
}

int RedbookEmulation_IsImageRegistered()
{
    return sImage.Registered;
}

U32 RedbookEmulation_GetTrackCount()
{
    return sImage.TrackCount;
}

const U32* RedbookEmulation_GetTrackStartMs()
{
    return sImage.TrackStartMs;
}

const void* RedbookEmulation_GetRegionPointer()
{
    return sImage.RegionPointer;
}

U32 RedbookEmulation_GetRegionBytes()
{
    return sImage.RegionBytes;
}

U32 RedbookEmulation_GetRegionStartMs()
{
    return sImage.RegionStartMs;
}


XAudio2Device* AIL_EXT_get_digital_device(void)
{
    if (MilesSoundDigital::Default().IsDigitalDriverInstalled() == 0)
    {
        return NULL;
    }
    if (XAudio2_IsOpen() == 0)
    {
        return NULL;
    }
    return &XAudio2Device::Default();
}


void AIL_EXT_reset_preferences(void)
{
    S32 iPreference;

    for (iPreference = 0; iPreference < N_PREFS; iPreference++)
    {
        AIL_preference[iPreference] = 0;
    }

    AIL_preference[DIG_RESAMPLING_TOLERANCE] = DEFAULT_DRT;
    AIL_preference[DIG_MIXER_CHANNELS] = DEFAULT_DMC;
    AIL_preference[DIG_MAX_PREDELAY_MS] = DEFAULT_MPDMS;
    AIL_preference[MDI_SERVICE_RATE] = DEFAULT_MSR;
    AIL_preference[MDI_SEQUENCES] = DEFAULT_MS;
    AIL_preference[MDI_DEFAULT_VOLUME] = DEFAULT_MDV;
    AIL_preference[MDI_QUANT_ADVANCE] = DEFAULT_MQA;
    AIL_preference[MDI_ALLOW_LOOP_BRANCHING] = DEFAULT_ALB;
    AIL_preference[MDI_DEFAULT_BEND_RANGE] = DEFAULT_MDBR;
    AIL_preference[MDI_DOUBLE_NOTE_OFF] = DEFAULT_MDNO;
    AIL_preference[DIG_SERVICE_RATE] = DEFAULT_DSR;
    AIL_preference[DIG_HARDWARE_SAMPLE_RATE] = DEFAULT_DHSR;
    AIL_preference[DIG_DMA_RESERVE] = DEFAULT_DDR;
    AIL_preference[DIG_LATENCY] = DEFAULT_DL;
    AIL_preference[DIG_USE_STEREO] = DEFAULT_DUS;
    AIL_preference[DIG_USE_16_BITS] = DEFAULT_DU16;
    AIL_preference[DIG_ALLOW_16_BIT_DMA] = DEFAULT_DA16DMA;
    AIL_preference[DIG_SS_LOCK] = DEFAULT_DSL;
    AIL_preference[AIL_SCAN_FOR_HARDWARE] = DEFAULT_ASH;
    AIL_preference[AIL_ALLOW_VDM_EXECUTION] = DEFAULT_AVE;
    AIL_preference[DIG_ENABLE_RESAMPLE_FILTER] = DEFAULT_DERF;
    AIL_preference[DIG_INPUT_LATENCY] = DEFAULT_DIL;
}
