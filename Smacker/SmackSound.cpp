
#include "pch.h"
#include "SmackEmulation.h"
#include "SmackSound.h"

#include <stdlib.h>
#include <string.h>

#include "mss.h"
#include "mss_extension.h"
#include "libsmacker/smacker.h"

static HDIGDRIVER smkMssDriver = nullptr;
static XAudio2Device* smkSoundDevice = nullptr;
static Smack* smkOpenSoundMovies = nullptr;
static u32 smkOpenSoundStreams = 0u;
static XAudio2EventCursor smkSoundEvents = 0u;

#define SMACK_SOUND_LIST_SELF ((Smack*)-1)


s32 SmkSoundTrackIndex(u32 trackflag)
{
    u32 Flags = trackflag & SMACKTRACKS;
    Flags |= (trackflag & 0x7Fu) << 13;
    if (Flags == 0u || (Flags & (Flags - 1u)) != 0u)
    {
        return -1;
    }
    for (s32 Track = 0; Track < 7; Track++)
    {
        if ((Flags & (SMACKTRACK1 << Track)) != 0u)
        {
            return Track;
        }
    }
    return -1;
}

static u32 SmkSoundTrackRate(const Smack* movie, u32 track)
{
    switch (track)
    {
    case 0: return movie->TrackAudioRate0;
    case 1: return movie->TrackAudioRate1;
    case 2: return movie->TrackAudioRate2;
    case 3: return movie->TrackAudioRate3;
    case 4: return movie->TrackAudioRate4;
    case 5: return movie->TrackAudioRate5;
    default: return movie->TrackAudioRate6;
    }
}

static u32 SmkSoundTrackLargestChunk(const Smack* movie, u32 track)
{
    switch (track)
    {
    case 0: return movie->MaxTrackAudioSize0;
    case 1: return movie->MaxTrackAudioSize1;
    case 2: return movie->MaxTrackAudioSize2;
    case 3: return movie->MaxTrackAudioSize3;
    case 4: return movie->MaxTrackAudioSize4;
    case 5: return movie->MaxTrackAudioSize5;
    default: return movie->MaxTrackAudioSize6;
    }
}

static u32 SmkSoundSampleBytes(u32 isStereo, u32 is16Bit)
{
    return (isStereo + 1u) * (is16Bit + 1u);
}

static u32 SmkSoundBlockMilliseconds(u32 millisecPerFrame)
{
    if (millisecPerFrame == 0u)
    {
        return SMACK_SOUND_BLOCK_MILLISECONDS_UNPACED;
    }
    u32 FrameMilliseconds = millisecPerFrame / SMACK_SOUND_HUNDREDTHS_PER_MILLISECOND;
    if (FrameMilliseconds < SMACK_SOUND_BLOCK_MILLISECONDS_MINIMUM)
    {
        FrameMilliseconds = SMACK_SOUND_BLOCK_MILLISECONDS_MINIMUM;
    }
    else if (FrameMilliseconds > SMACK_SOUND_BLOCK_MILLISECONDS_MAXIMUM)
    {
        FrameMilliseconds = SMACK_SOUND_BLOCK_MILLISECONDS_MAXIMUM;
    }
    return FrameMilliseconds;
}

static unsigned long long SmkSoundConsumedBytes(const SmackSoundStreamRecord* record)
{
    struct XAudio2StreamState State;

    if (record->Stream == nullptr || smkSoundDevice == nullptr)
    {
        return 0ull;
    }
    smkSoundDevice->GetStreamState(record->Stream, &State);
    return State.ConsumedBytes;
}

static void SmkSoundRingWrite(SmackSoundStreamRecord* record, const void* bytes, u32 count)
{
    if (count > record->RingSize)
    {
        count = record->RingSize;
    }
    u32 Offset = (u32)(record->FedTotal % record->RingSize);
    u32 First = count;
    if (Offset + First > record->RingSize)
    {
        First = record->RingSize - Offset;
    }
    if (bytes != nullptr && count != 0u)
    {
        memcpy(record->Ring + Offset, bytes, First);
        if (count > First)
        {
            memcpy(record->Ring, (const char*)bytes + First, count - First);
        }
        record->FedTotal += count;
    }
}

static void SmkSoundRingFill(SmackSoundStreamRecord* record, u32 count)
{
    const unsigned char Silence = (unsigned char)(record->SampleIs16Bit != 0u ? 0x00u : SMACK_SOUND_SILENCE_8_BIT);
    if (count > record->RingSize)
    {
        count = record->RingSize;
    }
    u32 Offset = (u32)(record->FedTotal % record->RingSize);
    u32 First = count;
    if (Offset + First > record->RingSize)
    {
        First = record->RingSize - Offset;
    }
    if (count != 0u)
    {
        memset(record->Ring + Offset, Silence, First);
        if (count > First)
        {
            memset(record->Ring, Silence, count - First);
        }
        record->FedTotal += count;
    }
}

static unsigned long long SmkSoundPaceTarget(const SmackSoundStreamRecord* record, u32 useFrameClock)
{
    const u32 Clock = (useFrameClock != 0u) ? record->FrameClock : record->ElapsedClock;
    return (unsigned long long)record->FedFrameOffset + (Clock >> 10);
}


static void SmkSoundAddMovie(Smack* movie)
{
    if (movie->Backend.SoundListLink != nullptr)
    {
        return;
    }
    movie->Backend.SoundListLink = (smkOpenSoundMovies == nullptr) ? SMACK_SOUND_LIST_SELF : smkOpenSoundMovies;
    smkOpenSoundMovies = movie;
}

static void SmkSoundRemoveMovie(Smack* movie)
{
    if (movie->Backend.SoundListLink == nullptr)
    {
        return;
    }
    Smack* Next = movie->Backend.SoundListLink;
    movie->Backend.SoundListLink = nullptr;
    if (smkOpenSoundMovies == movie)
    {
        smkOpenSoundMovies = (Next == SMACK_SOUND_LIST_SELF) ? nullptr : Next;
        return;
    }
    for (Smack* Other = smkOpenSoundMovies; Other != nullptr && Other != SMACK_SOUND_LIST_SELF; Other = Other->Backend.SoundListLink)
    {
        if (Other->Backend.SoundListLink == movie)
        {
            Other->Backend.SoundListLink = Next;
            return;
        }
    }
}

static int SmkSoundHasStreams(const Smack* movie)
{
    for (u32 Track = 0; Track < 7u; Track++)
    {
        if (movie->rgpSoundStreamRecords[Track] != nullptr)
        {
            return 1;
        }
    }
    return 0;
}


u32 SmackSoundUseMSS(HDIGDRIVER hDigDriver)
{
    if (hDigDriver == nullptr || hDigDriver != DIG_first)
    {
        return 0u;
    }
    XAudio2Device* Device = AIL_EXT_get_digital_device();
    if (Device == nullptr)
    {
        return 0u;
    }
    if (smkOpenSoundStreams != 0u)
    {
        return 0u;
    }
    if (smkSoundDevice == nullptr)
    {
        struct XAudio2DeviceDesc Desc;

        memset(&Desc, 0, sizeof(Desc));
        if (Device->AddReference(&Desc) == 0)
        {
            return 0u;
        }
    }
    smkSoundDevice = Device;
    smkMssDriver = hDigDriver;
    return 1u;
}


u32 SmkSoundOpenStream(Smack* smk, u32 track)
{
    if (smk == nullptr || track >= 7u || smkSoundDevice == nullptr)
    {
        return 0u;
    }
    SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[track];
    if (Record == nullptr)
    {
        return 0u;
    }
    const u32 Rate = SmkSoundTrackRate(smk, track);
    if ((Rate & SMACKAUDIORATE_COMPRESSED) == 0u)
    {
        return 0u;
    }
    const u32 Hz = Rate & SMACKAUDIORATE_HZ;
    if (Hz == 0u)
    {
        return 0u;
    }
    const u32 IsStereo = (Rate & SMACKAUDIORATE_STEREO) != 0u ? 1u : 0u;
    const u32 Is16Bit = (Rate & SMACKAUDIORATE_16BIT) != 0u ? 1u : 0u;
    const u32 BytesPerSecond = Hz * (IsStereo + 1u) * (Is16Bit + 1u);
    const u32 BlockMilliseconds = SmkSoundBlockMilliseconds(smk->MillisecPerFrame);

    memset(Record, 0, sizeof(*Record));
    Record->Movie = smk;
    Record->BytesPerSecond = BytesPerSecond;
    Record->SampleRateHz = Hz;
    Record->SampleIs16Bit = Is16Bit;
    Record->IsStereo = IsStereo;
    Record->FrameByteClock = (u32)((unsigned long long)smk->MillisecPerFrame * (BytesPerSecond << 10) / SMACK_SOUND_CLOCK_DIVISOR);
    Record->ElapsedClock = BytesPerSecond << 9;
    Record->VolumeLevel = SMACK_SOUND_VOLUME_UNITY;

    u32 RingSize = (BytesPerSecond + (Record->FrameByteClock >> 9) + (SMACK_SOUND_RING_ROUND_BYTES - 1u)) & ~(SMACK_SOUND_RING_ROUND_BYTES - 1u);
    if (RingSize < SMACK_SOUND_RING_MINIMUM_BYTES)
    {
        RingSize = SMACK_SOUND_RING_MINIMUM_BYTES;
    }
    Record->RingSize = RingSize;
    Record->Ring = (unsigned char*)SmkTakeArenaBlock(smk, RingSize);
    if (Record->Ring == nullptr)
    {
        SmkHandBackArenaBlock(smk, RingSize);
        return 0u;
    }
    Record->RingEnd = Record->Ring + RingSize;
    Record->MaxChunkBytes = SmkSoundTrackLargestChunk(smk, track) & ~(SMACK_SOUND_CHUNK_ROUND_BYTES - 1u);
    Record->BlockBytes = (u32)((unsigned long long)BlockMilliseconds * BytesPerSecond / SMACK_SOUND_MILLISECONDS_PER_SECOND);
    const u32 SampleBytes = SmkSoundSampleBytes(IsStereo, Is16Bit);
    Record->BlockBytes -= Record->BlockBytes % SampleBytes;
    if (Record->BlockBytes < SampleBytes)
    {
        Record->BlockBytes = SampleBytes;
    }

    struct XAudio2StreamDesc Desc;

    memset(&Desc, 0, sizeof(Desc));
    Desc.Format.SampleRate = Hz;
    Desc.Format.Channels = IsStereo + 1u;
    Desc.Format.BitsPerSample = Is16Bit + 8u;
    Desc.Format.bSigned = (Is16Bit != 0u) ? 1 : 0;
    Desc.Format.bByteSwapped = 0;
    Desc.MaxFrequencyRatio = 1.0f;
    Desc.FrequencyRatio = 0.0f;
    Desc.Volume = (float)Record->VolumeLevel / (float)SMACK_SOUND_VOLUME_UNITY;
    Desc.Pan = 0.0f;
    Desc.LatencyMs = BlockMilliseconds;
    Desc.bResampleFilter = (int)AIL_preference[DIG_ENABLE_RESAMPLE_FILTER];
    Record->Stream = smkSoundDevice->AcquireStream(&Desc);
    if (Record->Stream == nullptr)
    {
        SmkFreeBlock(Record->Ring);
        SmkHandBackArenaBlock(smk, RingSize);
        Record->Ring = nullptr;
        Record->RingEnd = nullptr;
        return 0u;
    }

    if (smk->Backend.Decoder != nullptr)
    {
        smk_enable_audio(smk->Backend.Decoder, (unsigned char)track, 1);
    }
    if (smk->SoundStreamCount == -1)
    {
        smk->SoundStreamCount = (s32)track;
    }
    smkOpenSoundStreams += 1u;
    SmkSoundAddMovie(smk);
    return 1u;
}

void SmkSoundCloseStream(Smack* smk, u32 track)
{
    if (smk == nullptr || track >= 7u)
    {
        return;
    }
    SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[track];
    if (Record == nullptr)
    {
        return;
    }
    if (Record->Stream != nullptr)
    {
        smkSoundDevice->StopStream(Record->Stream, 0);
        smkSoundDevice->ReleaseStream(Record->Stream);
        Record->Stream = nullptr;
    }
    if (Record->Ring != nullptr)
    {
        SmkHandBackArenaBlock(smk, Record->RingSize);
        SmkFreeBlock(Record->Ring);
        Record->Ring = nullptr;
        Record->RingEnd = nullptr;
    }
    Record->RingSize = 0u;
    smk->rgpSoundStreamRecords[track] = nullptr;
    if (smkOpenSoundStreams != 0u)
    {
        smkOpenSoundStreams -= 1u;
    }
    if (SmkSoundHasStreams(smk) == 0)
    {
        SmkSoundRemoveMovie(smk);
    }
}


static void SmkSoundDrainEvents(void)
{
    struct XAudio2StreamEvent Events[XAUDIO2_MAX_DRAIN_EVENTS];

    if (smkSoundDevice == nullptr)
    {
        return;
    }
    for (;;)
    {
        uint32_t Count = 0u;
        int Overrun = 0;
        XAudio2EventCursor Cursor = smkSoundEvents;
        XAudio2EventCursor NewCursor = smkSoundEvents;

        smkSoundDevice->DrainEvents(Cursor, XAUDIO2_MAX_DRAIN_EVENTS, Events, &Count, &Overrun, &NewCursor);
        smkSoundEvents = NewCursor;
        if (Count < XAUDIO2_MAX_DRAIN_EVENTS)
        {
            break;
        }
    }
}

static void SmkSoundPumpRecord(SmackSoundStreamRecord* record)
{
    if (record->Stream == nullptr || smkSoundDevice == nullptr)
    {
        return;
    }
    struct XAudio2StreamState State;

    smkSoundDevice->GetStreamState(record->Stream, &State);
    u32 queued = State.BlocksQueued;
    while (queued < SMACK_SOUND_MAX_QUEUED_BLOCKS)
    {
        const unsigned long long unwritten = record->FedTotal - record->SubmitPosition;
        const unsigned long long outstanding = record->SubmitPosition - State.ConsumedBytes;
        if (outstanding + record->BlockBytes > record->RingSize)
        {
            break;
        }
        if (unwritten < record->BlockBytes)
        {
            if (record->bStarted == 0)
            {
                break;
            }
            const u32 PadBytes = record->BlockBytes - (u32)unwritten;
            SmkSoundRingFill(record, PadBytes);
            record->SilenceFills += 1u;
            record->FedFrameOffset += PadBytes;
        }
        const u32 offset = (u32)(record->SubmitPosition % record->RingSize);
        u32 span = record->BlockBytes;
        if (offset + span > record->RingSize)
        {
            span = record->RingSize - offset;
        }
        struct XAudio2BlockDesc Block;

        memset(&Block, 0, sizeof(Block));
        Block.Token = record->SubmitPosition;
        Block.PlayLengthSamples = 0u;
        if (smkSoundDevice->SubmitStreamBlock(record->Stream, record->Ring + offset, span, &Block) == 0)
        {
            break;
        }
        record->SubmitPosition += span;
        queued += 1u;
    }
    if (record->bStarted == 0)
    {
        if (queued >= SMACK_SOUND_START_BLOCKS)
        {
            smkSoundDevice->StartStream(record->Stream);
            record->bStarted = 1;
        }
    }
    else if (State.bPlaying == 0 && queued == 0u)
    {
        smkSoundDevice->StartStream(record->Stream);
    }
    if (queued < SMACK_SOUND_START_BLOCKS)
    {
        smkSoundDevice->SetStreamWatermark(record->Stream, State.ConsumedBytes + record->BlockBytes);
    }
}

void SmkSoundServiceRecords(Smack* smk)
{
    if (smk == nullptr)
    {
        return;
    }
    SmkSoundDrainEvents();
    for (u32 Track = 0; Track < 7u; Track++)
    {
        if (smk->rgpSoundStreamRecords[Track] != nullptr)
        {
            SmkSoundPumpRecord(smk->rgpSoundStreamRecords[Track]);
        }
    }
}

void SmkSoundServiceLibrary(void)
{
    if (smkOpenSoundMovies == nullptr)
    {
        return;
    }
    SmkSoundDrainEvents();
    for (Smack* Movie = smkOpenSoundMovies; Movie != nullptr && Movie != SMACK_SOUND_LIST_SELF; Movie = Movie->Backend.SoundListLink)
    {
        SmkSoundServiceRecords(Movie);
    }
}


static u32 SmkSoundRingOccupancy(const SmackSoundStreamRecord* record)
{
    const unsigned long long Consumed = SmkSoundConsumedBytes(record);
    if (record->FedTotal <= Consumed)
    {
        return 0u;
    }
    return (u32)(record->FedTotal - Consumed);
}

static void SmkSoundFoldPaceClocks(SmackSoundStreamRecord* pace)
{
    const unsigned long long Target = (unsigned long long)pace->FedFrameOffset + (pace->FrameClock >> 10);
    if (Target > pace->FedTotal)
    {
        const u32 FrameClock = pace->FrameClock;
        pace->FrameClock = 0u;
        pace->ElapsedClock -= FrameClock;
        pace->FedFrameOffset = (u32)Target;
    }
}

static s32 SmkSoundTakeTrack(u32* trackflags)
{
    for (s32 Track = 0; Track < 7; Track++)
    {
        const u32 Flag = SMACKTRACK1 << Track;
        if ((*trackflags & Flag) != 0u)
        {
            *trackflags &= ~Flag;
            return Track;
        }
    }
    return -1;
}

static unsigned char* SmkSoundFrameChunk(Smack* movie, s32 track, u32* size)
{
    *size = 0u;
    if (movie->Backend.Decoder == nullptr || track < 0 || track >= 7)
    {
        return nullptr;
    }
    const unsigned char* Chunk = smk_get_audio(movie->Backend.Decoder, (unsigned char)track);
    *size = (u32)smk_get_audio_size(movie->Backend.Decoder, (unsigned char)track);
    return (unsigned char*)Chunk;
}

void SmkSoundServiceFrame(Smack* smk)
{
    if (smk->SoundStreamCount == -1 || smk->SoundOff != 0u)
    {
        return;
    }
    if (smk->MillisecPerFrame != 0u)
    {
        smk->SoundFrameDue = 1u;
    }
    SmackSoundStreamRecord* Pace = smk->rgpSoundStreamRecords[smk->SoundStreamCount];
    const u32 FrameBytes = Pace->FrameByteClock;
    Pace->FrameClock += FrameBytes;
    Pace->ElapsedClock += FrameBytes;
    if (Pace->FrameClock > SMACK_SOUND_CLOCK_FRAME_WRAP_VALUE &&
        Pace->ElapsedClock > SMACK_SOUND_CLOCK_ELAPSED_WRAP_FLOOR)
    {
        Pace->FrameClock -= SMACK_SOUND_CLOCK_FRAME_WRAP_VALUE;
        Pace->ElapsedClock -= SMACK_SOUND_CLOCK_FRAME_WRAP_VALUE;
        Pace->FedFrameOffset += SMACK_SOUND_CLOCK_WRAP_BYTES;
    }

    u32 OpenTracks = smk->OpenFlags & SMACKTRACKS;
    s32 Track = SmkSoundTakeTrack(&OpenTracks);
    u32 ChunkBytes = 0u;
    unsigned char* Chunk = SmkSoundFrameChunk(smk, Track, &ChunkBytes);
    SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
    Record->NoSoundDataThisFrame = (ChunkBytes == 0u) ? 1u : 0u;
    if (ChunkBytes == 0u)
    {
        SmkSoundFoldPaceClocks(Pace);
        return;
    }

    if (smkOpenSoundStreams != 0u)
    {
        SmkSoundServiceLibrary();
    }
    for (;;)
    {
        Record = smk->rgpSoundStreamRecords[Track];
        const u32 Occupancy = SmkSoundRingOccupancy(Record);
        u32 Room = (Occupancy < Record->RingSize) ? Record->RingSize - Occupancy : 0u;
        if (ChunkBytes > Room)
        {
            ChunkBytes = Room;
            Record->DroppedChunks += 1u;
        }
        if (Record->SilenceFillDone != 0u)
        {
            Record->SilenceFillArmed = 0u;
            Record->SilenceFillDone = 0u;
        }
        u32 FillBytes = 0u;
        if (Record->SilenceFillArmed != 0u)
        {
            Record->SilenceFillDone = 1u;
            if (ChunkBytes < Record->MaxChunkBytes && Record->FedTotal != 0ull)
            {
                FillBytes = Record->MaxChunkBytes - ChunkBytes;
                if (Record->MaxChunkBytes > Room)
                {
                    FillBytes = Room - ChunkBytes;
                }
                if (FillBytes != 0u)
                {
                    Record->SilenceFills += 1u;
                    SmkSoundRingFill(Record, FillBytes);
                    Record->FedFrameOffset += FillBytes;
                }
            }
        }
        if (ChunkBytes != 0u)
        {
            SmkSoundRingWrite(Record, Chunk, ChunkBytes);
        }
        Track = SmkSoundTakeTrack(&OpenTracks);
        if (Track < 0)
        {
            break;
        }
        Chunk = SmkSoundFrameChunk(smk, Track, &ChunkBytes);
    }
    SmkSoundFoldPaceClocks(Pace);
}


u32 SmkSoundDecideFrameSkip(Smack* smk)
{
    const s32 Track = smk->SoundStreamCount;
    if (Track == -1 || smk->SoundOff != 0u)
    {
        return 0u;
    }
    if (smk->SoundFrameDue == 0u)
    {
        return 1u;
    }
    SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
    if (Record->NoSoundDataThisFrame != 0u)
    {
        return 0u;
    }
    if (SmkSoundConsumedBytes(Record) < SmkSoundPaceTarget(Record, 0u))
    {
        return 0u;
    }
    smk->SoundFrameDue = 0u;
    return 1u;
}

u32 SmkSoundDecideFrameWait(Smack* smk)
{
    const s32 Track = smk->SoundStreamCount;
    if (smk->SoundFrameDue == 0u || smk->SoundOff != 0u)
    {
        return 0u;
    }
    SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
    if (SmkSoundConsumedBytes(Record) + SMACK_SOUND_PACE_SLACK_BYTES >= SmkSoundPaceTarget(Record, 1u))
    {
        smk->SoundFrameDue = 0u;
        return 0u;
    }
    return 1u;
}


u32 SmkSoundOnOff(Smack* smk, u32 on)
{
    if (smk == nullptr)
    {
        return 0u;
    }
    if (smk->SoundStreamCount == -1)
    {
        return 1u;
    }
    if (on != 0u)
    {
        if (smk->SoundOff == 0u)
        {
            return 1u;
        }
        smk->SoundOff = 0u;
        for (u32 Track = 0; Track < 7u; Track++)
        {
            SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
            if (Record == nullptr)
            {
                continue;
            }
            Record->SilenceFillArmed = 0u;
            Record->SilenceFillDone = 0u;
            Record->NoSoundDataThisFrame = 0u;
            if (smk->FrameIndex != 0u)
            {
                u32 MaxChunk = Record->MaxChunkBytes;
                if (MaxChunk > Record->RingSize)
                {
                    MaxChunk = Record->RingSize;
                }
                const unsigned long long Consumed = SmkSoundConsumedBytes(Record);
                if (smk->SoundOffFrameIndex != smk->FrameIndex || (on & SMACK_SOUND_KEEP_BUFFERED_FLAG) == 0u)
                {
                    SmkSoundRingFill(Record, MaxChunk);
                }
                else
                {
                    Record->FedTotal = Consumed + MaxChunk;
                }
                Record->SubmitPosition = Consumed;
                Record->FedFrameOffset = (u32)Consumed;
                Record->ElapsedClock -= Record->FrameClock;
                Record->FrameClock = 0u;
            }
            Record->bStarted = 0;
            SmkSoundPumpRecord(Record);
        }
        SmkSoundServiceLibrary();
        return 1u;
    }
    if (smk->SoundOff != 0u)
    {
        return 1u;
    }
    smk->SoundOff = 1u;
    smk->SoundOffFrameIndex = smk->FrameIndex;
    for (u32 Track = 0; Track < 7u; Track++)
    {
        SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
        if (Record == nullptr)
        {
            continue;
        }
        smkSoundDevice->StopStream(Record->Stream, 0);
        smkSoundDevice->FlushStream(Record->Stream);
        Record->FedTotal = SmkSoundConsumedBytes(Record);
        Record->SubmitPosition = Record->FedTotal;
        Record->bStarted = 0;
    }
    SmkSoundServiceLibrary();
    return 1u;
}


void SmkSoundVolumePan(Smack* smk, u32 trackflags, u32 volume, u32 pan)
{
    if (smk == nullptr || (smk->OpenFlags & SMACKNEEDVOLUME) == 0u)
    {
        return;
    }
    u32 OpenTracks = (trackflags & SMACKTRACKS) | ((trackflags & 0x7Fu) << 13);
    if (OpenTracks == 0u)
    {
        OpenTracks = SMACKTRACKS;
    }
    const float Gain = (float)volume / (float)SMACK_SOUND_VOLUME_UNITY;
    float Pan = (float)(s32)pan / (float)SMACK_SOUND_PAN_FULL_VALUE;
    if (Pan < XAUDIO2_PAN_LEFT)
    {
        Pan = XAUDIO2_PAN_LEFT;
    }
    if (Pan > XAUDIO2_PAN_RIGHT)
    {
        Pan = XAUDIO2_PAN_RIGHT;
    }
    for (s32 Track = SmkSoundTakeTrack(&OpenTracks); Track >= 0; Track = SmkSoundTakeTrack(&OpenTracks))
    {
        SmackSoundStreamRecord* Record = smk->rgpSoundStreamRecords[Track];
        if (Record == nullptr)
        {
            continue;
        }
        Record->VolumeLevel = volume;
        if (Record->Stream != nullptr)
        {
            smkSoundDevice->SetVolume(Record->Stream, Gain);
            smkSoundDevice->SetPan(Record->Stream, Pan);
        }
    }
}

u32 SmkSoundGetTrackData(Smack* smk, void* dest, u32 trackflag)
{
    if (dest == nullptr)
    {
        return 0u;
    }
    const s32 Track = SmkSoundTrackIndex(trackflag);
    if (Track < 0)
    {
        return 0u;
    }
    u32 Size = 0u;
    const unsigned char* Chunk = SmkSoundFrameChunk(smk, Track, &Size);
    if (Size == 0u)
    {
        return 0u;
    }
    memcpy(dest, Chunk, Size);
    return Size;
}
