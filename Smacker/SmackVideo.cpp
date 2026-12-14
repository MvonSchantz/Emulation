
#include "pch.h"
#include "SmackEmulation.h"
#include "SmackSound.h"

#include <stdlib.h>
#include <string.h>

#include "libsmacker/smacker.h"


static u32 smkSimulateSpeed = 0;

static u32 smkFrameRate = 0;

void SmackSimulate(u32 simspeed)
{
    smkSimulateSpeed = simspeed;
}

void SmackFrameRate(u32 framerate)
{
    smkFrameRate = framerate;
}


static u32 SmkClockTicks()
{
    return GetTickCount();
}

static void* SmkAllocateBlock(u32 size)
{
    u8* Block;
    u8 BackOffset;

    if (size == 0u || size == 0xFFFFFFFFu)
    {
        return nullptr;
    }
    Block = (u8*)malloc(size + 16u);
    if (Block == nullptr)
    {
        return nullptr;
    }
    BackOffset = (u8)(0x10u - ((uintptr_t)Block & 0x0Fu));
    Block[BackOffset - 1] = BackOffset;
    return Block + BackOffset;
}

void SmkFreeBlock(void* block)
{
    if (block == nullptr)
    {
        return;
    }
    free((u8*)block - ((u8*)block)[-1]);
}

void* SmkTakeArenaBlock(Smack* smk, u32 size)
{
    smk->ArenaTop += size;
    if (smk->ArenaTop > smk->HighestMemoryUsed)
    {
        smk->HighestMemoryUsed = smk->ArenaTop;
    }
    return SmkAllocateBlock(size);
}

void SmkHandBackArenaBlock(Smack* smk, u32 size)
{
    smk->ArenaTop -= size;
}

static u32 SmkReadMovieData(Smack* smk, u32 position, void* buffer, u32 size)
{
    u32 Read = 0;

    if (smk->Backend.File != nullptr && size != 0u)
    {
        fseek(smk->Backend.File, (long)position, SEEK_SET);
        Read = (u32)fread(buffer, 1, size, smk->Backend.File);
    }
    else if (smk->Backend.DiscFile != nullptr && size != 0u)
    {
        if (Iso9660_fseek(smk->Backend.DiscFile, (long)position, ISO9660_SEEK_SET) == 0)
        {
            Read = (u32)Iso9660_fread(buffer, 1, size, smk->Backend.DiscFile);
        }
    }
    if (Read < size)
    {
        smk->NoVideo = 1;
    }
    return Read;
}


static u32 SmkFileOpensOnDisc(const char* pszName, u32 flags)
{
    if ((flags & SMACKOPENFILEHANDLES) != 0u)
    {
        return 0u;
    }

    char byNameFirstCharacter = pszName[0];
    if (((byNameFirstCharacter < 'A' || byNameFirstCharacter > 'Z')
         && (byNameFirstCharacter < 'a' || byNameFirstCharacter > 'z'))
        || pszName[1] != ':')
    {
        return (Iso9660_IsPathPresent(pszName) != 0) ? 1u : 0u;
    }

    char rgDriveLetter[3] = { 0 };
    rgDriveLetter[0] = (char)((byNameFirstCharacter >= 'a') ? (byNameFirstCharacter - ('a' - 'A'))
                                                             : byNameFirstCharacter);
    rgDriveLetter[1] = '\0';
    return (Iso9660_IsDriveRegistered(rgDriveLetter) != 0) ? 1u : 0u;
}

static const unsigned char* SmkAskDiscMovieBytes(Smack* smk, unsigned long long* ullSizeOut)
{
    return Iso9660_GetFilePointer(smk->Backend.DiscName, ullSizeOut);
}

static void SmkCheckDiscMovieIntact(Smack* smk)
{
    if (smk->Backend.DiscBytes == nullptr
        || (smk->OpenFlags & SMACKALLFRAMES) != 0u)
    {
        return;
    }

    unsigned long long ullSize = 0;
    const unsigned char* pBytes = SmkAskDiscMovieBytes(smk, &ullSize);
    if (pBytes != smk->Backend.DiscBytes
        || ullSize != smk->Backend.DiscBytesSize
        || (unsigned long long)smk->ExtraBufferFilePosition + (unsigned long long)smk->CurrentFrameSize > ullSize)
    {
        smk->NoVideo = 1;
    }
}

static u32 SmkReadMovieFileAt(FILE* file, ISO9660_FILE* discFile, u32 position, void* destination, u32 size)
{
    if (file != nullptr)
    {
        if (fseek(file, (long)position, SEEK_SET) != 0)
        {
            return 0u;
        }
        return (u32)fread(destination, 1, size, file);
    }
    if (discFile != nullptr)
    {
        if (Iso9660_fseek(discFile, (long)position, ISO9660_SEEK_SET) != 0)
        {
            return 0u;
        }
        return (u32)Iso9660_fread(destination, 1, size, discFile);
    }
    return 0u;
}

static void SmkCloseMovieFile(FILE* file, ISO9660_FILE* discFile)
{
    if (file != nullptr)
    {
        fclose(file);
    }
    if (discFile != nullptr)
    {
        Iso9660_fclose(discFile);
    }
}


static void SmkDecoderGoto(Smack* smk, u32 frame)
{
    smk_t* Decoder = smk->Backend.Decoder;
    unsigned long DecoderFrame = 0;
    unsigned long DecoderFrames = 0;
    double MicrosecondsPerFrame = 0;

    if (Decoder == nullptr)
    {
        return;
    }
    smk_info_all(Decoder, &DecoderFrame, &DecoderFrames, &MicrosecondsPerFrame);
    if (DecoderFrame == frame)
    {
        return;
    }
    if (frame == 0u)
    {
        smk_first(Decoder);
        return;
    }
    if (DecoderFrame + 1u == frame)
    {
        smk_next(Decoder);
        return;
    }
#if defined(DIRECT_FRAME_SEEK)
    smk_seek_frame(Decoder, frame);
#else
    smk_seek_keyframe(Decoder, frame);
    smk_info_all(Decoder, &DecoderFrame, &DecoderFrames, &MicrosecondsPerFrame);
    while (DecoderFrame < frame)
    {
        smk_next(Decoder);
        smk_info_all(Decoder, &DecoderFrame, &DecoderFrames, &MicrosecondsPerFrame);
    }
#endif
}

static void SmkDecoderPalette(Smack* smk)
{
    if (smk->Backend.Decoder == nullptr)
    {
        return;
    }
    const u8* Palette = smk_get_palette(smk->Backend.Decoder);
    if (Palette != nullptr)
    {
        memcpy(smk->Palette, Palette, sizeof(smk->Palette));
    }
}


static void SmkReadFrameData(Smack* smk)
{
    if ((smk->OpenFlags & SMACKALLFRAMES) != 0u)
    {
        return;
    }
    smk->FrameDataPointer = smk->FrameDataBuffer;
    smk->CurrentFrameSize = smk->FrameSizeTable[smk->FrameIndex];
    SmkCheckDiscMovieIntact(smk);
    SmkReadMovieData(smk, smk->ExtraBufferFilePosition, smk->FrameDataBuffer, smk->CurrentFrameSize);
    smk->ExtraBufferFilePosition += smk->CurrentFrameSize;
}

static void SmackFrameStateReset(Smack* smk)
{
    u32 DataOffset = 0;

    if (smk->FrameIndex == 0u)
    {
        memset(smk->Palette, 0, sizeof(smk->Palette));
        smk->dwOffset36C = 0;
    }
    for (u32 Frame = 0; Frame < smk->FrameIndex; Frame++)
    {
        DataOffset += smk->FrameSizeTable[Frame];
    }
    if ((smk->OpenFlags & SMACKALLFRAMES) != 0u)
    {
        smk->FrameDataPointer = smk->FrameDataBuffer + DataOffset;
        return;
    }
    const u32 FrameDataPosition = smk->FileReadPosition + DataOffset;
    smk->ExtraBufferFilePosition = FrameDataPosition;
    SmkReadFrameData(smk);
}

static u32 SmackPrepareFrame(Smack* smk)
{
    u8* Chunk;
    u8 FrameType;
    u32 PalettePresent;

    smk->MovieFinished = 0;
    if (smk->FrameIndex >= smk->Frames)
    {
        if ((smk->HeaderFlags & 1u) == 0u)
        {
            smk->FrameIndex = 0;
            SmackFrameStateReset(smk);
        }
        else if (smk->FrameIndex > smk->Frames)
        {
            smk->FrameIndex = 1;
            SmackFrameStateReset(smk);
        }
        if (smk->FrameIndex == smk->Frames)
        {
            SmkReadFrameData(smk);
        }
    }
    FrameType = smk->FrameTypeTable[smk->FrameIndex];
    Chunk = smk->FrameDataPointer;
    smk->FrameChunkBase = Chunk;
    if ((FrameType & 1u) != 0u)
    {
        Chunk += (u32)Chunk[0] * 4u;
    }
    for (u32 ChunkSlot = 0; ChunkSlot < 7; ChunkSlot++)
    {
        if ((FrameType & (2u << ChunkSlot)) != 0u)
        {
            smk->rgpFrameChunkData[ChunkSlot] = Chunk;
        }
        else
        {
            smk->rgpFrameChunkData[ChunkSlot] = nullptr;
        }
        if (smk->rgpFrameChunkData[ChunkSlot] != nullptr)
        {
            Chunk += *(const u32*)smk->rgpFrameChunkData[ChunkSlot];
        }
    }
    smk->FrameChunkEnd = Chunk;
    smk->FrameChunkSize = (u32)(Chunk - smk->FrameChunkBase);

    SmkDecoderGoto(smk, smk->FrameIndex);
    if ((FrameType & 1u) != 0u)
    {
        SmkDecoderPalette(smk);
        PalettePresent = (smk->PaletteFrameIndex != smk->FrameIndex) ? 1u : 0u;
        smk->PalettePresent = PalettePresent;
        if (PalettePresent != 0u)
        {
            smk->NewPaletteThisFrame = 1;
        }
    }
    else
    {
        smk->PalettePresent = 0;
    }
    return smk->PalettePresent;
}

static void SmkServiceSoundLibrary()
{
    SmkSoundServiceLibrary();
}

static void SmkServiceFrameSound(Smack* smk)
{
    SmkSoundServiceFrame(smk);
}

static void SmkServiceReadAhead(Smack* smk)
{
    (void)smk;
}

static u32 SmackBuildSoundStream(Smack* smk, u32 track)
{
    return SmkSoundOpenStream(smk, track);
}


Smack* SmackOpen(char* name, u32 flags, u32 extrabuf)
{
    u32 OpenStart = SmkClockTicks();
    u32 LocalFlags = flags;
    FILE* File = nullptr;
    ISO9660_FILE* DiscFile = nullptr;
    u32 ReadPosition = 0;
    Smack* Movie;
    u32 FramesToScan;
    u32 PacingWindow;
    u32 TotalFrameData = 0;
    u32 ExtraBufferAmount = 0;
    u32 TrackFlag;
    u32 Track;

    if (name == nullptr)
    {
        return nullptr;
    }

    if ((LocalFlags & SMACKOPENFILEHANDLES) != 0)
    {
        if ((LocalFlags & SMACKFILEINMEMORY) != 0)
        {
            File = ((Smack*)name)->Backend.File;
        }
        else
        {
            File = (FILE*)name;
        }
        if (File == nullptr)
        {
            return nullptr;
        }
        ReadPosition = (u32)ftell(File);
    }
    else if (SmkFileOpensOnDisc(name, LocalFlags) != 0u)
    {
        DiscFile = Iso9660_fopen(name, "rb");
        if (DiscFile == nullptr)
        {
            return nullptr;
        }
    }
    else
    {
        File = fopen(name, "rb");
        if (File == nullptr)
        {
            return nullptr;
        }
    }

    if ((LocalFlags & SMACKFILEINMEMORY) != 0)
    {
        Movie = (Smack*)name;
    }
    else
    {
        Movie = (Smack*)SmkAllocateBlock(sizeof(Smack));
    }
    if (Movie == nullptr)
    {
        goto FailFile;
    }

    memset(Movie, 0, sizeof(Smack));
    Movie->ArenaTop = sizeof(Smack);
    Movie->HighestMemoryUsed = sizeof(Smack);
    Movie->Backend.File = File;
    Movie->FileHandle = (File != nullptr) ? 0 : -1;
    Movie->FileReadPosition = ReadPosition;

    if (DiscFile != nullptr)
    {
        u32 NameBytes = (u32)strlen(name) + 1u;
        Movie->ArenaTop += NameBytes;
        if (Movie->ArenaTop > Movie->HighestMemoryUsed)
        {
            Movie->HighestMemoryUsed = Movie->ArenaTop;
        }
        char* pName = (char*)SmkAllocateBlock(NameBytes);
        if (pName == nullptr)
        {
            goto FailFile;
        }
        strcpy(pName, name);
        Movie->Backend.DiscName = pName;
        Movie->Backend.DiscFile = DiscFile;
        Movie->Backend.MovieFromDisc = 1u;
    }
    if ((LocalFlags & SMACKSIMULATE) != 0)
    {
        Movie->SimulateSpeed = smkSimulateSpeed;
    }

    SmkReadMovieData(Movie, Movie->FileReadPosition, Movie, 104u);
    Movie->FileReadPosition += 104u;
    if (Movie->Signature != SMACKSIGNATURE2)
    {
        goto FailRecord;
    }

    if ((LocalFlags & SMACKFRAMERATE) != 0)
    {
        Movie->HeaderMillisecPerFrame = (s32)smkFrameRate;
    }
    Movie->MillisecPerFrame = (Movie->HeaderMillisecPerFrame >= 0)
        ? (u32)(100 * Movie->HeaderMillisecPerFrame)
        : (u32)(-Movie->HeaderMillisecPerFrame);
    PacingWindow = (Movie->MillisecPerFrame != 0u) ? (100000u / Movie->MillisecPerFrame) : 100000u;
    if (PacingWindow == 0u)
    {
        PacingWindow = 1u;
    }

    FramesToScan = (Movie->HeaderFlags & 1u) + Movie->Frames;
    Movie->ArenaTop += 5 * FramesToScan + 4u;
    if (Movie->ArenaTop > Movie->HighestMemoryUsed)
    {
        Movie->HighestMemoryUsed = Movie->ArenaTop;
    }
    Movie->FrameTypeTable = (u8*)SmkAllocateBlock(5 * FramesToScan + 4u);
    if (Movie->FrameTypeTable == nullptr)
    {
        goto FailRecord;
    }
    Movie->FrameSizeTable = (u32*)(Movie->FrameTypeTable + FramesToScan);
    SmkReadMovieData(Movie, Movie->FileReadPosition, Movie->FrameSizeTable, 4 * FramesToScan);
    Movie->FileReadPosition += 4 * FramesToScan;
    SmkReadMovieData(Movie, Movie->FileReadPosition, Movie->FrameTypeTable, FramesToScan);
    Movie->FileReadPosition += FramesToScan;

    Movie->FileReadPosition += Movie->TreeDataSize;

    if (DiscFile != nullptr)
    {
        unsigned long long ullDiscBytes = 0;
        const unsigned char* pDiscBytes = Iso9660_GetFilePointer(name, &ullDiscBytes);
        if (pDiscBytes == nullptr
            || ullDiscBytes < (unsigned long long)ReadPosition
            || ullDiscBytes - (unsigned long long)ReadPosition > 0xFFFFFFFFull)
        {
            goto FailFrameTables;
        }
        Movie->Backend.DiscBytes = pDiscBytes + ReadPosition;
        Movie->Backend.DiscBytesSize = ullDiscBytes - (unsigned long long)ReadPosition;
        Iso9660_fseek(DiscFile, (long)ReadPosition, ISO9660_SEEK_SET);
#if defined(DIRECT_MEMORY_DECODE)
        Movie->Backend.Decoder = smk_open_memory_pointer(Movie->Backend.DiscBytes,
                                                         (unsigned long)Movie->Backend.DiscBytesSize);
#else
        Movie->Backend.Decoder = nullptr;
#endif
    }
    else
    {
        fseek(File, (long)ReadPosition, SEEK_SET);
        if ((LocalFlags & SMACKOPENFILEHANDLES) != 0)
        {
            Movie->Backend.Decoder = smk_open_filepointer(File, SMK_MODE_DISK);
        }
        else
        {
            Movie->Backend.Decoder = smk_open_file(name, SMK_MODE_DISK);
        }
    }
    if (Movie->Backend.Decoder == nullptr)
    {
        goto FailFrameTables;
    }
    smk_enable_all(Movie->Backend.Decoder,
                   (unsigned char)(0x80u | ((LocalFlags & SMACKTRACKS) >> 13u)));
    smk_first(Movie->Backend.Decoder);

    FramesToScan = (Movie->HeaderFlags & 1u) + (Movie->Frames - 1);
    {
        const u32* Sizes = Movie->FrameSizeTable;
        u32 LargestFrameSize = 0;
        u32 BusiestWindowSum = 0;
        u32 BusiestWindowFrame = 0;
        u32 WindowSum = 0;
        u32 Walked = 0;

        if (FramesToScan >= PacingWindow)
        {
            u32 WindowTail = FramesToScan - PacingWindow;

            for (u32 Index = 0; Index < PacingWindow; Index++)
            {
                WindowSum += Sizes[Index];
            }
            do
            {
                if (WindowSum > BusiestWindowSum && Walked != 0u)
                {
                    BusiestWindowSum = WindowSum;
                    BusiestWindowFrame = Walked;
                }
                WindowSum = Sizes[PacingWindow + Walked] + WindowSum - Sizes[Walked];
                if (Sizes[Walked] > LargestFrameSize)
                {
                    LargestFrameSize = Sizes[Walked];
                }
                TotalFrameData += Sizes[Walked];
                Walked++;
            }
            while (Walked <= WindowTail);
            while (Walked <= FramesToScan)
            {
                if (Sizes[Walked] > LargestFrameSize)
                {
                    LargestFrameSize = Sizes[Walked];
                }
                TotalFrameData += Sizes[Walked];
                Walked++;
            }
        }
        else
        {
            while (Walked <= FramesToScan)
            {
                BusiestWindowSum += Sizes[Walked];
                if (Sizes[Walked] > LargestFrameSize)
                {
                    LargestFrameSize = Sizes[Walked];
                }
                TotalFrameData += Sizes[Walked];
                Walked++;
            }
        }
        Movie->LargestFrameSize = LargestFrameSize;
        Movie->OneSecondDataSum = BusiestWindowSum;
        Movie->HighestDataRateFrame = BusiestWindowFrame + 1u;
        Movie->AverageFrameSize = TotalFrameData / Walked;
    }

    if ((LocalFlags & SMACKALLFRAMES) != 0)
    {
        Movie->FrameDataReadSize = TotalFrameData;
    }
    else
    {
        if (extrabuf == SMACKAUTOEXTRA)
        {
            ExtraBufferAmount = (Movie->MillisecPerFrame != 0u) ? Movie->OneSecondDataSum : 0x3000u;
            if (ExtraBufferAmount > TotalFrameData >> 2)
            {
                ExtraBufferAmount = TotalFrameData >> 2;
            }
            if (ExtraBufferAmount < 0x3000u)
            {
                ExtraBufferAmount = 0x3000u;
            }
        }
        else
        {
            ExtraBufferAmount = extrabuf;
        }
        ExtraBufferAmount = (ExtraBufferAmount + 0xFFFu) & ~0xFFFu;
        if (ExtraBufferAmount < 0x2000u)
        {
            ExtraBufferAmount = 0x2000u;
        }
        if (4 * TotalFrameData / 5 > ExtraBufferAmount)
        {
            Movie->ExtraBufferSize = ExtraBufferAmount;
            Movie->FrameDataReadSize = Movie->LargestFrameSize;
            Movie->ArenaTop += ExtraBufferAmount + 0x1000u;
            if (Movie->ArenaTop > Movie->HighestMemoryUsed)
            {
                Movie->HighestMemoryUsed = Movie->ArenaTop;
            }
            Movie->ExtraBuffer = (u8*)SmkAllocateBlock(ExtraBufferAmount + 0x1000u);
            Movie->ExtraBufferReadAt = Movie->ExtraBuffer;
            Movie->ExtraBufferWriteAt = Movie->ExtraBuffer;
            if (Movie->ExtraBuffer == nullptr)
            {
                goto FailFrameTables;
            }
            Movie->ExtraBufferEnd = Movie->ExtraBuffer + Movie->ExtraBufferSize;
        }
        else
        {
            LocalFlags |= SMACKALLFRAMES;
            Movie->FrameDataReadSize = TotalFrameData;
        }
    }

    Movie->ArenaTop += Movie->FrameDataReadSize + 8u;
    if (Movie->ArenaTop > Movie->HighestMemoryUsed)
    {
        Movie->HighestMemoryUsed = Movie->ArenaTop;
    }
    Movie->FrameDataBuffer = (u8*)SmkAllocateBlock(Movie->FrameDataReadSize + 8u);
    if (Movie->FrameDataBuffer == nullptr)
    {
        goto FailExtraBuffer;
    }

    Movie->ExtraBufferFilePosition = Movie->FileReadPosition;
    if ((LocalFlags & SMACKALLFRAMES) != 0)
    {
        SmkReadMovieData(Movie, Movie->FileReadPosition, Movie->FrameDataBuffer, TotalFrameData);
        if ((LocalFlags & SMACKOPENFILEHANDLES) == 0)
        {
            if (File != nullptr)
            {
                fclose(File);
            }
            if (DiscFile != nullptr)
            {
                Iso9660_fclose(DiscFile);
            }
        }
        Movie->Backend.File = nullptr;
        Movie->Backend.DiscFile = nullptr;
        Movie->FileHandle = -1;
        Movie->FrameDataPointer = Movie->FrameDataBuffer;
    }
    else
    {
        u32 Headroom = Movie->FileReadPosition & 0xFFFu;
        if (Headroom != 0u)
        {
            u32 Filled = SmkReadMovieData(Movie, Movie->FileReadPosition, Movie->ExtraBuffer, 0x1000u - Headroom);
            Movie->ExtraBufferWriteAt = Movie->ExtraBuffer + Filled;
            Movie->ExtraBufferDataSize = Filled;
        }
        SmkReadFrameData(Movie);
    }

    Movie->PaletteFrameIndex = -1;
    SmackPrepareFrame(Movie);

    Movie->SoundStreamCount = -1;
    Movie->OpenFlags = LocalFlags & SMACKOPENSTOREDFLAGSMASK;

    while ((LocalFlags & SMACKTRACKS) != 0)
    {
        TrackFlag = SMACKTRACK1;
        for (Track = 0; Track < 7; Track++)
        {
            if ((LocalFlags & TrackFlag) != 0)
            {
                LocalFlags &= ~TrackFlag;
                break;
            }
            TrackFlag <<= 1;
        }
        Movie->rgpSoundStreamRecords[Track] = (struct SmackSoundStreamRecord*)SmkTakeArenaBlock(Movie, (u32)sizeof(struct SmackSoundStreamRecord));
        if (Movie->rgpSoundStreamRecords[Track] != nullptr)
        {
            if (SmackBuildSoundStream(Movie, Track) != 0u)
            {
                Movie->OpenFlags |= 1u << (Track + 13);
            }
            else
            {
                SmkFreeBlock(Movie->rgpSoundStreamRecords[Track]);
                SmkHandBackArenaBlock(Movie, (u32)sizeof(struct SmackSoundStreamRecord));
                Movie->rgpSoundStreamRecords[Track] = nullptr;
            }
        }
    }

    Movie->FrameDeadline = -1;

    switch (LocalFlags & (SMACKVIDEO | SMACKSCALEDOUBLING))
    {
    case SMACKVIDEO:
        Movie->HeaderFlags = (Movie->HeaderFlags & ~6u) | 2u;
        break;
    case SMACKSCALEDOUBLING:
        Movie->HeaderFlags = (Movie->HeaderFlags & ~6u) | 4u;
        break;
    case SMACKVIDEO | SMACKSCALEDOUBLING:
        Movie->HeaderFlags &= ~6u;
        break;
    default:
        break;
    }
    if ((Movie->HeaderFlags & 6u) == 2u)
    {
        Movie->OpenFlags |= SMACKVIDEO;
    }
    else if ((Movie->HeaderFlags & 6u) == 4u)
    {
        Movie->OpenFlags |= SMACKSCALEDOUBLING;
    }
    if ((Movie->OpenFlags & (SMACKVIDEO | SMACKSCALEDOUBLING)) != 0u)
    {
        Movie->Height *= 2;
    }

    Movie->TimeToOpen = SmkClockTicks() - OpenStart;
    return Movie;

FailExtraBuffer:
    SmkFreeBlock(Movie->ExtraBuffer);
    Movie->ExtraBuffer = nullptr;
FailFrameTables:
    SmkFreeBlock(Movie->FrameTypeTable);
    Movie->FrameTypeTable = nullptr;
FailRecord:
    if ((LocalFlags & SMACKFILEINMEMORY) == 0)
    {
        SmkFreeBlock(Movie);
    }
FailFile:
    if ((LocalFlags & SMACKOPENFILEHANDLES) == 0)
    {
        if (File != nullptr)
        {
            fclose(File);
        }
        if (DiscFile != nullptr)
        {
            Iso9660_fclose(DiscFile);
        }
    }
    return nullptr;
}

void SmackClose(Smack* smk)
{
    u32 StoredFlags;

    if (smk == nullptr)
    {
        return;
    }

    if (smk->SoundStreamCount != -1)
    {
        for (u32 Track = 0; Track < 7; Track++)
        {
            if (smk->rgpSoundStreamRecords[Track] != nullptr)
            {
                SmkSoundCloseStream(smk, Track);
                SmkFreeBlock(smk->rgpSoundStreamRecords[Track]);
                SmkHandBackArenaBlock(smk, (u32)sizeof(struct SmackSoundStreamRecord));
                smk->rgpSoundStreamRecords[Track] = nullptr;
            }
        }
        smk->SoundStreamCount = -1;
    }

    if (smk->FileHandle != -1 && (smk->OpenFlags & SMACKOPENFILEHANDLES) == 0 && smk->Backend.File != nullptr)
    {
        fclose(smk->Backend.File);
        smk->Backend.File = nullptr;
    }
    if (smk->Backend.DiscFile != nullptr)
    {
        Iso9660_fclose(smk->Backend.DiscFile);
        smk->Backend.DiscFile = nullptr;
    }
    if (smk->Backend.DiscName != nullptr)
    {
        SmkFreeBlock((void*)smk->Backend.DiscName);
        smk->Backend.DiscName = nullptr;
    }
    smk->Backend.DiscBytes = nullptr;
    smk->Backend.DiscBytesSize = 0;

    if (smk->Backend.Decoder != nullptr)
    {
        smk_close(smk->Backend.Decoder);
        smk->Backend.Decoder = nullptr;
    }

    if (smk->Backend.PreviousFrameIndices != nullptr)
    {
        free(smk->Backend.PreviousFrameIndices);
        smk->Backend.PreviousFrameIndices = nullptr;
    }

    SmkFreeBlock(smk->DestinationRecord);
    smk->DestinationRecord = nullptr;
    SmkFreeBlock(smk->DecoderContext);
    smk->DecoderContext = nullptr;
    SmkFreeBlock(smk->FrameTypeTable);
    smk->FrameTypeTable = nullptr;
    SmkFreeBlock(smk->FrameDataBuffer);
    smk->FrameDataBuffer = nullptr;
    SmkFreeBlock(smk->ExtraBuffer);
    smk->ExtraBuffer = nullptr;

    StoredFlags = smk->OpenFlags;
    memset(smk, 0, sizeof(Smack));
    if ((StoredFlags & SMACKFILEINMEMORY) == 0)
    {
        SmkFreeBlock(smk);
    }
}


static u32 SmkDestinationRecordSize(u32 width, u32 rows, u32 tableSize)
{
    return ((((width * rows) >> 8) + 32u + 35u) & ~3u) + tableSize;
}

void SmackToBuffer(Smack* smk, u32 left, u32 top, u32 destwidth, u32 destheight, void* buf, u32 flags)
{
    u32 Rows;
    u32 DestinationWidth;
    u32 RowsPerSourceRow;
    u32 BytesPerPixel;
    u32 TableSize;
    u32 RecordSize;
    u32 RowOffset;
    u32 StripAdvance;
    SmackDestination* OldRecord;
    u16* OldTable;
    SmackDestination* FreeRecord;
    SmackDestination* Record;

    if (smk == nullptr)
    {
        return;
    }
    if (buf == nullptr)
    {
        if (smk->DestinationRecord != nullptr)
        {
            SmkFreeBlock(smk->DestinationRecord);
            SmkHandBackArenaBlock(smk, smk->DestinationRecordSize);
            smk->DestinationRecord = nullptr;
        }
        return;
    }

    Rows = smk->Height;
    DestinationWidth = destwidth;
    RowsPerSourceRow = 3;
    if ((smk->OpenFlags & SMACKVIDEO) != 0u)
    {
        Rows >>= 1;
        DestinationWidth = 2u * destwidth;
    }
    else if ((smk->OpenFlags & SMACKSCALEDOUBLING) != 0u)
    {
        Rows >>= 1;
        RowsPerSourceRow = 7;
    }

    BytesPerPixel = ((flags & 0xC0000000u) != 0u) ? 2u : 1u;
    TableSize = ((flags & 0xC0000000u) != 0u) ? 512u : 0u;
    RecordSize = SmkDestinationRecordSize(smk->Width, Rows, TableSize);

    OldRecord = smk->DestinationRecord;
    OldTable = smk->DestinationPixelTable;
    FreeRecord = nullptr;
    Record = OldRecord;
    if (OldRecord != nullptr)
    {
        if (OldRecord->Installed == 1u && RecordSize <= smk->DestinationRecordSize)
        {
            goto FillInDestination;
        }
        FreeRecord = OldRecord;
        SmkHandBackArenaBlock(smk, smk->DestinationRecordSize);
    }

    smk->DestinationRecordSize = RecordSize;
    smk->ArenaTop += RecordSize;
    if (smk->ArenaTop > smk->HighestMemoryUsed)
    {
        smk->HighestMemoryUsed = smk->ArenaTop;
    }
    Record = (SmackDestination*)SmkAllocateBlock(RecordSize);
    if (Record == nullptr)
    {
        if (FreeRecord != nullptr)
        {
            SmkFreeBlock(FreeRecord);
        }
        return;
    }
    memset(Record, 0, RecordSize);
    smk->DestinationRecord = Record;

FillInDestination:
    if ((flags & 0xC0000000u) != 0u)
    {
        smk->DestinationPixelTable = (u16*)((u8*)Record + RecordSize - 512u);
    }
    else
    {
        smk->DestinationPixelTable = nullptr;
    }
    if (OldTable != nullptr && smk->DestinationPixelTable != nullptr && OldTable != smk->DestinationPixelTable)
    {
        memmove(smk->DestinationPixelTable, OldTable, 512u);
    }

    StripAdvance = RowsPerSourceRow * DestinationWidth;
    Record->Installed = 1;
    Record->ScaleDoubling = (smk->OpenFlags & SMACKSCALEDOUBLING) != 0u;
    Record->PixelFormat = ((flags & 0xC0000000u) != 0u) ? (u8)(flags >> 24) : 0u;
    if ((flags & SMACKBUFFERREVERSED) != 0u)
    {
        RowOffset = destheight - top - 1u;
        Record->Buffer = (u8*)buf + BytesPerPixel * left + RowOffset * DestinationWidth;
        Record->BlockAdvance = -(s32)(StripAdvance + 4u * BytesPerPixel);
        Record->StripAdvance = -(s32)StripAdvance;
        Record->ColumnAdvance = -(s32)DestinationWidth;
        Record->RowAdvance = (s32)(DestinationWidth - BytesPerPixel * smk->Width
                                   - (RowsPerSourceRow + 2u) * DestinationWidth);
    }
    else
    {
        RowOffset = top;
        Record->Buffer = (u8*)buf + BytesPerPixel * left + RowOffset * DestinationWidth;
        Record->BlockAdvance = (s32)StripAdvance - (s32)(4u * BytesPerPixel);
        Record->StripAdvance = (s32)StripAdvance;
        Record->ColumnAdvance = (s32)DestinationWidth;
        Record->RowAdvance = (s32)(DestinationWidth - BytesPerPixel * smk->Width + StripAdvance);
    }
    Record->SourceColumns = smk->Width >> 2;
    Record->SourceRows = Rows >> 2;
    Record->SourceWidth = smk->Width;
    Record->SourceHeight = Rows;

    if (FreeRecord != nullptr)
    {
        SmkFreeBlock(FreeRecord);
    }
}


static void SmkBuildPixelTable(Smack* smk)
{
    u32 Color;

    if (smk->DestinationPixelTable == nullptr || smk->DestinationRecord == nullptr)
    {
        return;
    }
    const u8* Translation = smk->Backend.IndexTranslationActive != 0u ? smk->Backend.IndexTranslation : nullptr;
    for (Color = 0; Color < 256; Color++)
    {
        const u32 PaletteIndex = Translation != nullptr ? Translation[Color] : Color;
        const u8 Red = smk->Palette[PaletteIndex * 3u];
        const u8 Green = smk->Palette[PaletteIndex * 3u + 1u];
        const u8 Blue = smk->Palette[PaletteIndex * 3u + 2u];
        if (smk->DestinationRecord->PixelFormat == 0x80u)
        {
            smk->DestinationPixelTable[Color] = (u16)(((Green >> 3) << 10) | ((Red >> 3) << 5) | (Blue >> 3));
        }
        else
        {
            smk->DestinationPixelTable[Color] = (u16)(((Red >> 3) << 11) | ((Green >> 2) << 5) | (Blue >> 3));
        }
    }
}

static void SmkBlitRow(u8* destination, const u8* indices, u32 width, const SmackDestination* record, const u16* pixelTable, const u8* translation)
{
    if (record->PixelFormat == 0u)
    {
        if (translation != nullptr)
        {
            for (u32 Column = 0; Column < width; Column++)
            {
                destination[Column] = translation[indices[Column]];
            }
        }
        else
        {
            memcpy(destination, indices, width);
        }
    }
    else
    {
        u16* RowPixels = (u16*)destination;
        for (u32 Column = 0; Column < width; Column++)
        {
            RowPixels[Column] = pixelTable[indices[Column]];
        }
    }
}

static void SmkBlitFrame(Smack* smk)
{
    SmackDestination* Destination = smk->DestinationRecord;
    smk_t* Decoder = smk->Backend.Decoder;
    const u8* Indices;
    const u16* PixelTable;
    u8* Row;
    s32 RowStep;
    s32 DoubleStep = 0;
    u32 Width;
    u32 Rows;
    bool Doubled = (smk->OpenFlags & SMACKVIDEO) != 0u;
    bool Interlaced = (smk->OpenFlags & SMACKSCALEDOUBLING) != 0u;

    if (Destination == nullptr || Decoder == nullptr)
    {
        return;
    }
    Indices = smk_get_video(Decoder);
    if (Indices == nullptr)
    {
        return;
    }
    if (Destination->PixelFormat != 0u)
    {
        PixelTable = smk->DestinationPixelTable;
        if (PixelTable == nullptr)
        {
            return;
        }
    }
    else
    {
        PixelTable = nullptr;
    }

    const u8* Translation = smk->Backend.IndexTranslationActive != 0u ? smk->Backend.IndexTranslation : nullptr;

    Width = Destination->SourceWidth;
    Rows = Destination->SourceHeight;
    Row = Destination->Buffer;
    RowStep = Destination->ColumnAdvance;
    if (Doubled)
    {
        DoubleStep = RowStep / 2;
    }
    else if (Interlaced)
    {
        DoubleStep = RowStep;
        RowStep *= 2;
    }
    for (u32 SourceRow = 0; SourceRow < Rows; SourceRow++)
    {
        SmkBlitRow(Row, Indices, Width, Destination, PixelTable, Translation);
        if (Doubled || Interlaced)
        {
            SmkBlitRow(Row + DoubleStep, Indices, Width, Destination, PixelTable, Translation);
        }
        Row += RowStep;
        Indices += Width;
    }
}

static void SmkAccountFrameTiming(Smack* smk)
{
    u32 Now = 0xFFFFFFFFu;
    u32 Interval;

    if (smk->FramePaceStamp != 0u)
    {
        Now = SmkClockTicks();
        Interval = Now - smk->FramePaceStamp;
        smk->FramePaceStamp = 0;
        if (Interval <= smk->SlowestFrameTime)
        {
            if (Interval > smk->SecondSlowestFrameTime
                && smk->SlowestFrameIndex != smk->FrameIndex)
            {
                smk->SecondSlowestFrameTime = Interval;
                smk->SecondSlowestFrameIndex = smk->FrameIndex;
            }
        }
        else
        {
            if (smk->SlowestFrameIndex != smk->FrameIndex)
            {
                smk->SecondSlowestFrameTime = smk->SlowestFrameTime;
                smk->SecondSlowestFrameIndex = smk->SlowestFrameIndex;
                smk->SlowestFrameIndex = smk->FrameIndex;
            }
            smk->SlowestFrameTime = Interval;
        }
    }
    if (smk->SoundServiceStamp != 0u)
    {
        if (Now == 0xFFFFFFFFu)
        {
            Now = SmkClockTicks();
        }
        Interval = Now - smk->SoundServiceStamp;
        smk->SoundServiceStamp = 0;
        smk->SoundServiceTime += Interval;
    }
    if (smk->DecompressStamp != 0u)
    {
        if (Now == 0xFFFFFFFFu)
        {
            Now = SmkClockTicks();
        }
        Interval = Now - smk->DecompressStamp;
        smk->DecompressStamp = 0;
        smk->DecompressTime += Interval;
    }
}

static u32 SmkDecideFrameSkip(Smack* smk)
{
    return SmkSoundDecideFrameSkip(smk);
}

void SmackNextFrame(Smack* smk)
{
    if (smk == nullptr)
    {
        return;
    }
    if (smk->NoVideo != 0u)
    {
        smk->FrameIndex += 1;
        return;
    }
    SmkServiceSoundLibrary();
    SmkAccountFrameTiming(smk);
    smk->FrameDataPointer += smk->FrameSizeTable[smk->FrameIndex];
    smk->FrameIndex += 1;
    if (smk->FrameIndex < smk->Frames
        && (smk->OpenFlags & SMACKALLFRAMES) == 0u)
    {
        SmkReadFrameData(smk);
    }
    SmackPrepareFrame(smk);
    SmkServiceSoundLibrary();
}

u32 SmackDoFrame(Smack* smk)
{
    u32 FrameSkipped;

    if (smk == nullptr)
    {
        return 0u;
    }
    if (smk->NoVideo != 0u)
    {
        return 0u;
    }
    const u32 Now = SmkClockTicks();
    smk->DecompressStamp = Now;
    if (smk->FirstFrameStamp == 0u)
    {
        smk->FirstFrameStamp = Now;
    }
    smk->FramePaceStamp = Now;
    if (smk->PalettePresent != 0u)
    {
        smk->PaletteFrameIndex = smk->FrameIndex;
    }
    smk->FramesPlayed += 1;
    SmkServiceFrameSound(smk);
    if (smk->MillisecPerFrame != 0u)
    {
        FrameSkipped = SmkDecideFrameSkip(smk);
        if ((smk->OpenFlags & SMACKNOSKIP) != 0u)
        {
            FrameSkipped = 0u;
        }
    }
    else
    {
        FrameSkipped = 0u;
    }
    if (smk->DestinationRecord != nullptr)
    {
        if (FrameSkipped != 0u)
        {
            smk->FramesSkipped += 1;
        }
        else
        {
            smk->FrameDecompressed = 1;
            if (smk->DestinationPixelTable != nullptr
                && smk->NewPaletteThisFrame != 0u)
            {
                SmkBuildPixelTable(smk);
            }
            SmkBlitFrame(smk);
        }
    }
    SmkServiceSoundLibrary();
    return FrameSkipped;
}

u32 SmackWait(Smack* smk)
{
    if (smk == nullptr)
    {
        return 0u;
    }
    if (smk->NoVideo != 0u)
    {
        return 0u;
    }
    SmkServiceSoundLibrary();
    if (smk->SoundStreamCount != -1)
    {
        if (SmkSoundDecideFrameWait(smk) == 0u)
        {
            return 0u;
        }
        goto FrameIsDue;
    }
    if (smk->MovieFinished != 0u)
    {
        return 0u;
    }
    {
        const u32 Centis = 100u * SmkClockTicks();
        if (smk->FrameDeadline == -1)
        {
            smk->FrameDeadline = (s32)(Centis + smk->MillisecPerFrame);
            goto FrameIsDue;
        }
        if (Centis < (u32)smk->FrameDeadline)
        {
            goto FrameIsDue;
        }
        {
            const u32 PerFrame = smk->MillisecPerFrame;
            const u32 NextDeadline = PerFrame + (u32)smk->FrameDeadline;
            smk->FrameDeadline = (s32)NextDeadline;
            if (Centis - NextDeadline > PerFrame)
            {
                smk->FrameDeadline = (s32)(Centis + PerFrame);
            }
            if (PerFrame != 0u)
            {
                smk->MovieFinished = 1;
            }
            return 0u;
        }
    }
FrameIsDue:
    SmkServiceReadAhead(smk);
    Sleep(1);
    return 1u;
}


void SmackGoto(Smack* smk, u32 frame)
{
    u32 TargetFrame = frame;

    if (smk == nullptr)
    {
        return;
    }
    if (smk->NoVideo != 0u)
    {
        return;
    }
    if (frame != 0u)
    {
        TargetFrame = frame - 1u;
    }
    if (TargetFrame == smk->FrameIndex)
    {
        return;
    }
    smk->FrameIndex = TargetFrame;
    SmackFrameStateReset(smk);
    SmackPrepareFrame(smk);
}

static const u8* SmkFrameIndices(Smack* smk, u32* width, u32* rows)
{
    *width = smk->Width;
    *rows = smk->Height;
    if ((smk->OpenFlags & (SMACKVIDEO | SMACKSCALEDOUBLING)) != 0u)
    {
        *rows /= 2u;
    }
    if (smk->Backend.Decoder == nullptr)
    {
        return nullptr;
    }
    return smk_get_video(smk->Backend.Decoder);
}

void SmackColorTrans(Smack* smk, void* trans)
{
    if (smk == nullptr || trans == nullptr)
    {
        return;
    }
    memcpy(smk->Backend.IndexTranslation, trans, 256u);
    smk->Backend.IndexTranslationActive = 1u;
    if (smk->DestinationPixelTable != nullptr)
    {
        SmkBuildPixelTable(smk);
    }
}

void SmackColorRemap(Smack* smk, void* remappal, u32 numcolors, u32 paltype)
{
    if (smk == nullptr || remappal == nullptr || paltype != SMACKPALTYPE_DEFAULT)
    {
        return;
    }
    if (numcolors > 256u)
    {
        numcolors = 256u;
    }
    memcpy(smk->Palette, remappal, 3u * numcolors);
    smk->NewPaletteThisFrame = 1u;
    smk->PalettePresent = 1u;
    if (smk->DestinationPixelTable != nullptr)
    {
        SmkBuildPixelTable(smk);
    }
}

void SmackSummary(Smack* smk, SmackSum* sum)
{
    if (smk == nullptr || sum == nullptr)
    {
        return;
    }
    sum->TotalPlaybackTime = smk->FramesPlayed * (smk->MillisecPerFrame / 100u);
    sum->MillisecPerFrame = smk->MillisecPerFrame;
    sum->TimeToOpen = smk->TimeToOpen;
    sum->FramesPlayed = smk->FramesPlayed;
    sum->FramesSkipped = smk->FramesSkipped;
    sum->TimeToBlit = 0u;
    sum->TimeToRead = smk->SoundServiceTime;
    sum->TimeToDecompress = smk->DecompressTime;
    sum->TimeToReadInWaits = 0u;
    sum->DeviceSpeed = smk->SimulateSpeed;
    sum->SlowestFrameTime = smk->SlowestFrameTime;
    sum->SecondSlowestFrameTime = smk->SecondSlowestFrameTime;
    sum->SlowestFrameNumber = smk->SlowestFrameIndex;
    sum->SecondSlowestFrameNumber = smk->SecondSlowestFrameIndex;
    sum->AverageFrameSize = smk->AverageFrameSize;
    sum->HighestDataRate = smk->OneSecondDataSum;
    sum->HighestDataRateFrame = smk->HighestDataRateFrame;
    sum->HighestMemoryUsed = smk->HighestMemoryUsed;
    sum->ExtraBufferAllocated = smk->ExtraBufferSize;
    sum->ExtraBufferHighestUsed = smk->ExtraBufferDataSize;
}

u32 SmackGetInfo(char* smkname, SmackInfo* si)
{
    if (smkname == nullptr || si == nullptr)
    {
        return 0u;
    }

    FILE* File = nullptr;
    ISO9660_FILE* DiscFile = nullptr;
    if (SmkFileOpensOnDisc(smkname, 0u) != 0u)
    {
        DiscFile = Iso9660_fopen(smkname, "rb");
        if (DiscFile == nullptr)
        {
            return 0u;
        }
    }
    else if (fopen_s(&File, smkname, "rb") != 0 || File == nullptr)
    {
        return 0u;
    }

    u8 Header[104];
    if (SmkReadMovieFileAt(File, DiscFile, 0u, Header, sizeof(Header)) != sizeof(Header))
    {
        SmkCloseMovieFile(File, DiscFile);
        return 0u;
    }
    if (memcmp(Header, "SMK2", 4) != 0)
    {
        SmkCloseMovieFile(File, DiscFile);
        return 0u;
    }

    const u32 Frames = *(const u32*)(Header + 12);
    const s32 HeaderMillisecPerFrame = *(const s32*)(Header + 16);
    const u32 HeaderFlags = *(const u32*)(Header + 20);
    if (Frames == 0u || Frames > 1000000u)
    {
        SmkCloseMovieFile(File, DiscFile);
        return 0u;
    }

    u32* Sizes = (u32*)malloc(Frames * sizeof(u32));
    if (Sizes == nullptr)
    {
        SmkCloseMovieFile(File, DiscFile);
        return 0u;
    }
    if (SmkReadMovieFileAt(File, DiscFile, 104u, Sizes, 4u * Frames) != 4u * Frames)
    {
        free(Sizes);
        SmkCloseMovieFile(File, DiscFile);
        return 0u;
    }

    u32 TotalSize = 0u;
    u32 LargestSize = 0u;
    for (u32 Frame = 0; Frame < Frames; Frame++)
    {
        Sizes[Frame] &= 0xFFFFFFFCu;
        TotalSize += Sizes[Frame];
        if (Sizes[Frame] > LargestSize)
        {
            LargestSize = Sizes[Frame];
        }
    }

    u32 FileSize = 0u;
    if (DiscFile != nullptr)
    {
        ISO9660_FILE_INFORMATION recInformation{};
        if (Iso9660_GetFileInformation(smkname, &recInformation) != 0
            && recInformation.ullSizeOfFile <= 0xFFFFFFFFull)
        {
            FileSize = (u32)recInformation.ullSizeOfFile;
        }
    }
    else if (fseek(File, 0, SEEK_END) == 0)
    {
        const long End = ftell(File);
        if (End > 0)
        {
            FileSize = (u32)End;
        }
    }
    SmkCloseMovieFile(File, DiscFile);

    const u32 MillisecPerFrame = (u32)(HeaderMillisecPerFrame < 0 ? -HeaderMillisecPerFrame : HeaderMillisecPerFrame);

    si->version = Header[3] - '0';
    si->width = *(const u32*)(Header + 4);
    si->height = *(const u32*)(Header + 8);
    si->frames = Frames;
    si->millisecPerFrame = MillisecPerFrame / 100u;
    si->millisecPerFrameFrac = MillisecPerFrame % 100u;
    const u32 HundredthsPerSecond = 100000u;
    const u32 FrameDuration = MillisecPerFrame != 0u ? MillisecPerFrame : 1u;
    si->framesPerSec = HundredthsPerSecond / FrameDuration;
    si->framesPerSecFrac = (u32)((100ull * HundredthsPerSecond) / FrameDuration % 100ull);
    si->averageFrameSize = TotalSize / Frames;
    si->largestFrameSize = LargestSize;
    si->minimumSpeed = (u32)(((unsigned long long)TotalSize * 100000ull)
                             / ((unsigned long long)Frames * FrameDuration + 1ull));
    si->ringFrame = HeaderFlags & 1u;
    si->fileSize = FileSize;
    const u32 TrackRate = *(const u32*)(Header + 0x48);
    si->trackFreq = TrackRate & SMACKAUDIORATE_HZ;
    si->trackBits = (TrackRate & SMACKAUDIORATE_16BIT) != 0u ? 16u : 8u;
    si->trackStereo = (TrackRate & SMACKAUDIORATE_STEREO) != 0u ? 1u : 0u;
    free(Sizes);
    return 1u;
}

u32 SmackSoundInTrack(Smack* smk, u32 trackflags)
{
    if (smk == nullptr)
    {
        return 0u;
    }
    const u32 FrameType = smk->FrameTypeTable != nullptr ? smk->FrameTypeTable[smk->FrameIndex] : 0u;
    for (u32 Track = 0; Track < 7; Track++)
    {
        if ((trackflags & (SMACKTRACK1 << Track)) == 0u)
        {
            continue;
        }
        if ((FrameType & (2u << Track)) != 0u)
        {
            return 1u;
        }
    }
    return 0u;
}

static u32 SmkMin(u32 a, u32 b)
{
    return a < b ? a : b;
}

static void SmkBuildDirtyRectangles(Smack* smk, u32 surface)
{
    u32 Width = 0u;
    u32 Rows = 0u;
    const u8* Current = SmkFrameIndices(smk, &Width, &Rows);
    SmackBackend* Backend = &smk->Backend;

    Backend->RectListCount = 0u;
    Backend->RectListIndex = 0u;
    Backend->RectListFramesPlayed = smk->FramesPlayed;
    if (Current == nullptr || Width == 0u || Rows == 0u)
    {
        return;
    }

    const u32 Pixels = Width * Rows;
    if (Backend->PreviousFrameIndices == nullptr)
    {
        Backend->PreviousFrameIndices = (u8*)malloc(Pixels);
        if (Backend->PreviousFrameIndices == nullptr)
        {
            return;
        }
        memcpy(Backend->PreviousFrameIndices, Current, Pixels);
        Backend->RectList[0].x = 0u;
        Backend->RectList[0].y = 0u;
        Backend->RectList[0].Width = Width;
        Backend->RectList[0].Height = Rows;
        Backend->RectListCount = 1u;
        return;
    }

    const u32 BlockColumns = (Width + 3u) / 4u;
    const u32 BlockRows = (Rows + 3u) / 4u;
    u32 BoundedLeft = Width;
    u32 BoundedTop = Rows;
    u32 BoundedRight = 0u;
    u32 BoundedBottom = 0u;

    for (u32 BlockRow = 0; BlockRow < BlockRows; BlockRow++)
    {
        u32 RunStart = 0u;
        u32 RunLength = 0u;
        for (u32 BlockColumn = 0; BlockColumn <= BlockColumns; BlockColumn++)
        {
            bool Changed = false;
            if (BlockColumn < BlockColumns)
            {
                const u32 RowEnd = SmkMin(4u, Rows - 4u * BlockRow);
                const u32 ColumnEnd = SmkMin(4u, Width - 4u * BlockColumn);
                for (u32 Row = 0; Row < RowEnd && !Changed; Row++)
                {
                    const u32 Offset = (4u * BlockRow + Row) * Width + 4u * BlockColumn;
                    Changed = memcmp(Current + Offset, Backend->PreviousFrameIndices + Offset, ColumnEnd) != 0;
                }
            }
            if (Changed)
            {
                if (RunLength == 0u)
                {
                    RunStart = BlockColumn;
                }
                RunLength++;
                if (4u * BlockColumn < BoundedLeft)
                {
                    BoundedLeft = 4u * BlockColumn;
                }
                if (4u * BlockRow < BoundedTop)
                {
                    BoundedTop = 4u * BlockRow;
                }
                if (4u * (BlockColumn + 1u) > BoundedRight)
                {
                    BoundedRight = 4u * (BlockColumn + 1u);
                }
                if (4u * (BlockRow + 1u) > BoundedBottom)
                {
                    BoundedBottom = 4u * (BlockRow + 1u);
                }
                continue;
            }
            if (RunLength == 0u)
            {
                continue;
            }
            if (surface == SMACKSURFACEFAST && Backend->RectListCount < SMACK_RECTLIST_CAPACITY)
            {
                SmackRect* Rect = &Backend->RectList[Backend->RectListCount++];
                Rect->x = 4u * RunStart;
                Rect->y = 4u * BlockRow;
                Rect->Width = SmkMin(4u * RunLength, Width - Rect->x);
                Rect->Height = SmkMin(4u, Rows - Rect->y);
            }
            RunLength = 0u;
        }
    }

    memcpy(Backend->PreviousFrameIndices, Current, Pixels);
    if (BoundedRight == 0u || BoundedBottom == 0u)
    {
        return;
    }
    if (surface != SMACKSURFACEFAST && Backend->RectListCount < SMACK_RECTLIST_CAPACITY)
    {
        SmackRect* Rect = &Backend->RectList[Backend->RectListCount++];
        Rect->x = BoundedLeft;
        Rect->y = BoundedTop;
        Rect->Width = SmkMin(BoundedRight, Width) - BoundedLeft;
        Rect->Height = SmkMin(BoundedBottom, Rows) - BoundedTop;
    }
}

u32 SmackToBufferRect(Smack* smk, u32 SmackSurface)
{
    if (smk == nullptr || SmackSurface == SMACKSURFACEDIRECT)
    {
        return 0u;
    }
    if (smk->Backend.RectListFramesPlayed != smk->FramesPlayed)
    {
        SmkBuildDirtyRectangles(smk, SmackSurface);
    }
    if (smk->Backend.RectListIndex >= smk->Backend.RectListCount)
    {
        return 0u;
    }
    const SmackRect* Rect = &smk->Backend.RectList[smk->Backend.RectListIndex++];
    smk->Backend.LastRectx = Rect->x;
    smk->Backend.LastRecty = Rect->y;
    smk->Backend.LastRectw = Rect->Width;
    smk->Backend.LastRecth = Rect->Height;
    return 1u;
}
