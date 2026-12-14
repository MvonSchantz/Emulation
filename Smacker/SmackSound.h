#pragma once

#include "SmackEmulation.h"
#include "XAudio2System.h"

#define SMACK_SOUND_HUNDREDTHS_PER_MILLISECOND 100u
#define SMACK_SOUND_BLOCK_MILLISECONDS_MINIMUM 20u
#define SMACK_SOUND_BLOCK_MILLISECONDS_MAXIMUM 60u
#define SMACK_SOUND_BLOCK_MILLISECONDS_UNPACED 40u
#define SMACK_SOUND_START_BLOCKS 2u
#define SMACK_SOUND_MAX_QUEUED_BLOCKS 8u

#define SMACK_SOUND_RING_ROUND_BYTES 4096u
#define SMACK_SOUND_RING_MINIMUM_BYTES 8192u

#define SMACK_SOUND_CLOCK_SCALE 1024u
#define SMACK_SOUND_CLOCK_DIVISOR 100000u
#define SMACK_SOUND_CLOCK_FRAME_WRAP_VALUE 262144000u
#define SMACK_SOUND_CLOCK_ELAPSED_WRAP_FLOOR 0x2000000u
#define SMACK_SOUND_CLOCK_WRAP_BYTES 256000u
#define SMACK_SOUND_MILLISECONDS_PER_SECOND 1000u

#define SMACK_SOUND_SILENCE_8_BIT 0x80u

#define SMACK_SOUND_VOLUME_UNITY 127u

#define SMACK_SOUND_CHUNK_ROUND_BYTES 4u

#define SMACK_SOUND_PACE_SLACK_BYTES 8u
#define SMACK_SOUND_KEEP_BUFFERED_FLAG 0x80000000u
#define SMACK_SOUND_PAN_FULL_VALUE 127

typedef struct SmackSoundStreamRecord
{
    struct Smack* Movie;
    XAudio2Stream* Stream;
    unsigned char* Ring;  // 0x00
    unsigned char* RingEnd;  // 0x04
    u32 RingSize;  // 0x18
    u32 BytesPerSecond;  // 0x14
    u32 FrameByteClock;  // 0x1C
    u32 FrameClock;  // 0x20
    u32 FedFrameOffset;  // 0x24
    u32 ElapsedClock;  // 0x28
    unsigned long long FedTotal;  // 0x2C
    u32 DroppedChunks;  // 0x30
    u32 SilenceFills;  // 0x34
    u32 MaxChunkBytes;  // 0x38
    u32 SampleRateHz;  // 0x48
    u32 NoSoundDataThisFrame;  // 0x4C
    u32 SampleIs16Bit;  // 0x50
    u32 IsStereo;  // 0x54
    u32 SilenceFillArmed;  // 0x58
    u32 SilenceFillDone;  // 0x5C
    u32 BlockBytes;
    unsigned long long SubmitPosition;
    u32 VolumeLevel;
    int bStarted;
} SmackSoundStreamRecord;

void* SmkTakeArenaBlock(Smack* smk, u32 size);
void SmkHandBackArenaBlock(Smack* smk, u32 size);
void SmkFreeBlock(void* block);

u32 SmackSoundUseMSS(HDIGDRIVER hDigDriver);

u32 SmkSoundOpenStream(Smack* smk, u32 track);

void SmkSoundCloseStream(Smack* smk, u32 track);

void SmkSoundServiceRecords(Smack* smk);

void SmkSoundServiceLibrary(void);

void SmkSoundServiceFrame(Smack* smk);

u32 SmkSoundDecideFrameSkip(Smack* smk);

u32 SmkSoundDecideFrameWait(Smack* smk);

u32 SmkSoundOnOff(Smack* smk, u32 on);

void SmkSoundVolumePan(Smack* smk, u32 trackflags, u32 volume, u32 pan);

u32 SmkSoundGetTrackData(Smack* smk, void* dest, u32 trackflag);

s32 SmkSoundTrackIndex(u32 trackflag);
