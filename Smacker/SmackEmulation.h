#pragma once

#include <stdint.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef signed char s8;
typedef short s16;
typedef long s32;

#define SMACKER_API

#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>
#include <stdio.h>
#include "mss.h"
#include "Iso9660Emulation.h"

#define SMACKTRACK1        0x00002000u
#define SMACKTRACK2        0x00004000u
#define SMACKTRACK3        0x00008000u
#define SMACKTRACK4        0x00010000u
#define SMACKTRACK5        0x00020000u
#define SMACKTRACK6        0x00040000u
#define SMACKTRACK7        0x00080000u
#define SMACKTRACKS        0x000FE000u
#define SMACKVIDEO         0x00100000u
#define SMACKSCALEDOUBLING 0x00200000u
#define SMACKFILEINMEMORY  0x02000000u
#define SMACKNOSKIP        0x00000400u
#define SMACKFRAMERATE     0x00000080u
#define SMACKALLFRAMES     0x00000200u
#define SMACKOPENFILEHANDLES 0x00001000u
#define SMACKSIMULATE      0x00000800u
#define SMACKPRELOAD       0x00000100u
#define SMACKNEEDVOLUME    0x00000040u
#define SMACKAUTOEXTRA     0xFFFFFFFFu
#define SMACKSIGNATURE2    0x324B4D53u

#define SMACKOPENSTOREDFLAGSMASK 0xFFC01FFFu

#define SMACKBUFFER555     0x80000000u
#define SMACKBUFFER565     0xC0000000u
#define SMACKBUFFERREVERSED 0x00000001u

#define SMACKSURFACEFAST   0u
#define SMACKSURFACESLOW   1u
#define SMACKSURFACEDIRECT 2u

#define SMACKBLIT1X        0x00000001u
#define SMACKBLIT2X        0x00000002u
#define SMACKBLIT2XSMOOTHING 0x00000004u
#define SMACKBLIT2XINTERLACE 0x00000008u

#define SMACKAUTOBLIT      0u

#define SMACKPALTYPE_DEFAULT 0u

struct SmackDecoderRecord;
struct SmackSoundStreamRecord;
struct smk_t;

typedef struct SmackRect
{
    u32 x;
    u32 y;
    u32 Width;
    u32 Height;
} SmackRect;

#define SMACK_RECTLIST_CAPACITY 1024u

#define SMACKAUDIORATE_HZ        0x00FFFFFFu
#define SMACKAUDIORATE_STEREO    0x10000000u
#define SMACKAUDIORATE_16BIT     0x20000000u
#define SMACKAUDIORATE_COMPRESSED 0x40000000u

typedef struct SmackBackend
{
    struct smk_t* Decoder;
    FILE* File;
    u32 MovieFromDisc;
    const char* DiscName;
    const unsigned char* DiscBytes;
    unsigned long long DiscBytesSize;
    ISO9660_FILE* DiscFile;

    u8    IndexTranslation[256];
    u32   IndexTranslationActive;
    u8*   PreviousFrameIndices;
    u32   RectListFramesPlayed;
    u32   RectListCount;
    u32   RectListIndex;
    SmackRect RectList[SMACK_RECTLIST_CAPACITY];
    u32   LastRectx;
    u32   LastRecty;
    u32   LastRectw;
    u32   LastRecth;
    struct Smack* SoundListLink;
} SmackBackend;

typedef struct SmackDestination
{
    u8    Installed;  // 0x00
    u8    ScaleDoubling;  // 0x01
    u8    PixelFormat;  // 0x02, 0x80, 0xC0
    u8    Reserved03;
    u8*   Buffer;  // 0x04
    u32   SourceColumns;  // 0x08
    u32   SourceRows;  // 0x0C
    s32   BlockAdvance;  // 0x10
    s32   StripAdvance;  // 0x14
    s32   ColumnAdvance;  // 0x18
    s32   RowAdvance;  // 0x1C
    u32   Unrecovered20;  // 0x20
    u32   SourceWidth;  // 0x24
    u32   SourceHeight;  // 0x28
    u32   Unrecovered2C;  // 0x2C
    u32   Unrecovered30;  // 0x30
    u8    DecoderScratch[4];  // 0x38
} SmackDestination;

typedef struct Smack
{
    u32   Signature;  // 0x00
    u32   Width;  // 0x04
    u32   Height;  // 0x08
    u32   Frames;  // 0x0C
    s32   HeaderMillisecPerFrame;  // 0x10
    u32   HeaderFlags;  // 0x14
    u32   MaxTrackAudioSize0;  // 0x18, 0x30
    u32   MaxTrackAudioSize1;  // 0x1C
    u32   MaxTrackAudioSize2;  // 0x20
    u32   MaxTrackAudioSize3;  // 0x24
    u32   MaxTrackAudioSize4;  // 0x28
    u32   MaxTrackAudioSize5;  // 0x2C
    u32   MaxTrackAudioSize6;  // 0x30
    u32   TreeDataSize;  // 0x34
    u32   HuffTreeSize0;  // 0x38
    u32   HuffTreeSize1;  // 0x3C
    u32   HuffTreeSize2;  // 0x40
    u32   HuffTreeSize3;  // 0x44
    u32   TrackAudioRate0;  // 0x48, 0x60
    u32   TrackAudioRate1;  // 0x4C
    u32   TrackAudioRate2;  // 0x50
    u32   TrackAudioRate3;  // 0x54
    u32   TrackAudioRate4;  // 0x58
    u32   TrackAudioRate5;  // 0x5C
    u32   TrackAudioRate6;  // 0x60
    u32   FirstFrameSize;  // 0x64, 0x64
    u32   PalettePresent;  // 0x68
    u8    Palette[768];  // 0x6C, 0x100
    u32   dwOffset36C;  // 0x36C
    u32   dwOffset370;  // 0x370
    u32   FrameIndex;  // 0x374
    u32   CurrentFrameSize;  // 0x378
    u32   FrameChunkSize;  // 0x37C
    u32   dwOffset380;  // 0x380
    u32   dwOffset384;  // 0x384
    u32   dwOffset388;  // 0x388
    u32   dwOffset38C;  // 0x38C
    u32   OpenFlags;  // 0x390, 0x392, 0x391, 0x391, 0x391
    u32   DestinationLeft;  // 0x394
    u32   DestinationTop;  // 0x398
    u32   LargestFrameSize;  // 0x39C
    u32   OneSecondDataSum;  // 0x3A0
    u32   HighestDataRateFrame;  // 0x3A4
    u32   NoVideo;  // 0x3A8
    u32   dwOffset3AC;  // 0x3AC
    s32   FileHandle;  // 0x3B0
    u32   FrameDataReadSize;  // 0x3B4
    struct SmackDecoderRecord *DecoderContext;  // 0x3B8
    struct SmackDestination *DestinationRecord;  // 0x3BC
    u32   DestinationRecordSize;  // 0x3C0
    u32   NewPaletteThisFrame;  // 0x3C4
    u16 * DestinationPixelTable;  // 0x3C8, 0x100
    u32   FileReadPosition;  // 0x3CC
    u8 *  FrameDataBuffer;  // 0x3D0
    u8 *  FrameDataPointer;  // 0x3D4
    s32   PaletteFrameIndex;  // 0x3D8
    u32*  FrameSizeTable;  // 0x3DC
    u8*   FrameTypeTable;  // 0x3E0
    u8*   FrameChunkBase;  // 0x3E4
    u8*   rgpFrameChunkData[7];  // 0x3E8
    u8*   FrameChunkEnd;  // 0x404
    u32   FrameDecompressed;  // 0x408
    u32   dwOffset40C;  // 0x40C
    u32   dwOffset410;  // 0x410
    u32   dwOffset414;  // 0x414
    u32   dwOffset418;  // 0x418
    u32   MovieFinished;  // 0x41C
    s32   FrameDeadline;  // 0x420
    u32   MillisecPerFrame;  // 0x424
    struct SmackSoundStreamRecord *rgpSoundStreamRecords[7];  // 0x428, 0x84
    s32   SoundStreamCount;  // 0x444
    u32   SoundFrameDue;  // 0x448
    u32   SoundOff;  // 0x44C
    u8 *  ExtraBuffer;  // 0x450
    u8*   ExtraBufferEnd;  // 0x454
    u8*   ExtraBufferReadAt;  // 0x458
    u8*   ExtraBufferWriteAt;  // 0x45C
    u32   ExtraBufferDataSize;  // 0x460
    u32   ExtraBufferSize;  // 0x464
    u32   ExtraBufferFilePosition;  // 0x468
    u32   dwOffset46C;  // 0x46C
    u32   dwOffset470;  // 0x470
    u32   dwOffset474;  // 0x474
    u32   dwOffset478;  // 0x478
    u32   dwOffset47C;  // 0x47C
    u32   ArenaTop;  // 0x480, 0x618, 0x84
    u32   FramePaceStamp;  // 0x484
    u32   DecompressStamp;  // 0x488, 0x4A8
    u32   SoundServiceStamp;  // 0x48C, 0x4A4
    u32   FirstFrameStamp;  // 0x490
    u32   TimeToOpen;  // 0x494
    u32   dwOffset498;  // 0x498
    u32   FramesPlayed;  // 0x49C
    u32   FramesSkipped;  // 0x4A0
    u32   SoundServiceTime;  // 0x4A4
    u32   DecompressTime;  // 0x4A8
    u32   SlowestFrameTime;  // 0x4AC
    u32   SecondSlowestFrameTime;  // 0x4B0
    u32   SlowestFrameIndex;  // 0x4B4
    u32   SecondSlowestFrameIndex;  // 0x4B8
    u32   AverageFrameSize;  // 0x4BC
    u32   HighestMemoryUsed;  // 0x4C0
    u32   SimulateSpeed;  // 0x4C4
    u32   dwOffset4C8;  // 0x4C8
    u32   dwOffset4CC;  // 0x4CC
    u32   dwOffset4D0;  // 0x4D0
    u32   dwOffset4D4;  // 0x4D4
    u32   dwOffset4D8;  // 0x4D8
    u32   dwOffset4DC;  // 0x4DC
    u32   dwOffset4E0;  // 0x4E0
    u32   dwOffset4E4;  // 0x4E4
    u32   dwOffset4E8;  // 0x4E8
    u32   dwOffset4EC;  // 0x4EC
    u32   dwOffset4F0;  // 0x4F0
    u32   dwOffset4F4;  // 0x4F4
    u32   dwOffset4F8;  // 0x4F8
    u32   dwOffset4FC;  // 0x4FC
    u32   dwOffset500;  // 0x500
    u32   dwOffset504;  // 0x504
    u32   dwOffset508;  // 0x508
    u32   SoundOffFrameIndex;  // 0x50C
    u32   dwOffset510;  // 0x510
    u32   dwOffset514;  // 0x514
    u32   dwOffset518;  // 0x518
    u32   dwOffset51C;  // 0x51C
    u32   dwOffset520;  // 0x520
    u32   dwOffset524;  // 0x524
    u32   dwOffset528;  // 0x528
    u32   dwOffset52C;  // 0x52C
    u32   dwOffset530;  // 0x530
    u32   dwOffset534;  // 0x534
    u32   dwOffset538;  // 0x538
    u32   dwOffset53C;  // 0x53C
    u32   dwOffset540;  // 0x540
    u32   dwOffset544;  // 0x544
    u32   dwOffset548;  // 0x548
    u32   dwOffset54C;  // 0x54C
    u32   dwOffset550;  // 0x550
    u32   dwOffset554;  // 0x554
    u32   dwOffset558;  // 0x558
    u32   dwOffset55C;  // 0x55C
    u32   dwOffset560;  // 0x560
    u32   dwOffset564;  // 0x564
    u32   dwOffset568;  // 0x568
    u32   dwOffset56C;  // 0x56C
    u32   dwOffset570;  // 0x570
    u32   dwOffset574;  // 0x574
    u32   dwOffset578;  // 0x578
    u32   dwOffset57C;  // 0x57C
    u32   dwOffset580;  // 0x580
    u32   dwOffset584;  // 0x584
    u32   dwOffset588;  // 0x588
    u32   dwOffset58C;  // 0x58C
    u32   dwOffset590;  // 0x590
    u32   dwOffset594;  // 0x594
    u32   dwOffset598;  // 0x598
    u32   dwOffset59C;  // 0x59C
    u32   dwOffset5A0;  // 0x5A0
    u32   dwOffset5A4;  // 0x5A4
    u32   dwOffset5A8;  // 0x5A8
    u32   dwOffset5AC;  // 0x5AC
    u32   dwOffset5B0;  // 0x5B0
    u32   dwOffset5B4;  // 0x5B4
    u32   dwOffset5B8;  // 0x5B8
    u32   dwOffset5BC;  // 0x5BC
    u32   dwOffset5C0;  // 0x5C0
    u32   dwOffset5C4;  // 0x5C4
    u32   dwOffset5C8;  // 0x5C8
    u32   dwOffset5CC;  // 0x5CC
    u32   dwOffset5D0;  // 0x5D0
    u32   dwOffset5D4;  // 0x5D4
    u32   dwOffset5D8;  // 0x5D8
    u32   dwOffset5DC;  // 0x5DC
    u32   dwOffset5E0;  // 0x5E0
    u32   dwOffset5E4;  // 0x5E4
    u32   dwOffset5E8;  // 0x5E8
    u32   dwOffset5EC;  // 0x5EC
    u32   dwOffset5F0;  // 0x5F0
    u32   dwOffset5F4;  // 0x5F4
    u32   dwOffset5F8;  // 0x5F8
    u32   dwOffset5FC;  // 0x5FC
    u32   dwOffset600;  // 0x600
    u32   dwOffset604;  // 0x604
    u32   dwOffset608;  // 0x608
    u32   dwOffset60C;  // 0x60C
    u32   dwOffset610;  // 0x610
    u32   dwOffset614;  // 0x614

    SmackBackend Backend;
} Smack;

typedef char SmackHandleSizeCheck[(sizeof(Smack) >= 0x618) ? 1 : -1];

typedef struct SmackSum
{
    u32 TotalPlaybackTime;
    u32 MillisecPerFrame;
    u32 TimeToOpen;
    u32 FramesPlayed;
    u32 FramesSkipped;
    u32 TimeToBlit;
    u32 TimeToRead;
    u32 TimeToDecompress;
    u32 TimeToReadInWaits;
    u32 DeviceSpeed;
    u32 SlowestFrameTime;
    u32 SecondSlowestFrameTime;
    u32 SlowestFrameNumber;
    u32 SecondSlowestFrameNumber;
    u32 AverageFrameSize;
    u32 HighestDataRate;
    u32 HighestDataRateFrame;
    u32 HighestMemoryUsed;
    u32 ExtraBufferAllocated;
    u32 ExtraBufferHighestUsed;
} SmackSum;

typedef struct SmackInfo
{
    u32 version;
    u32 width;
    u32 height;
    u32 frames;
    u32 framesPerSec;
    u32 framesPerSecFrac;
    u32 millisecPerFrame;
    u32 millisecPerFrameFrac;
    u32 averageFrameSize;
    u32 largestFrameSize;
    u32 minimumSpeed;
    u32 ringFrame;
    u32 fileSize;
    u32 trackFreq;  // 0x48
    u32 trackBits;
    u32 trackStereo;
} SmackInfo;

typedef struct SmackBuf SmackBuf;

typedef struct SmackBlit* HSMACKBLIT;

#ifdef __cplusplus

class SmackMovie
{
public:
};

extern "C" {
#endif



SMACKER_API u32 SmackUseMMX(u32 flags);

SMACKER_API u32 SmackSoundUseMSS(HDIGDRIVER hDigDriver);

SMACKER_API u32 SmackSoundUseDirectSound(LPDIRECTSOUND lpDirectSound);

SMACKER_API void SmackSoundSetDirectSoundHWND(HWND hwnd);

SMACKER_API u32 SmackSoundUseDW(u32 freq, u32 bits, u32 channels);

SMACKER_API void SmackSoundUseSOS3();

SMACKER_API void SmackSoundUseSOS4();

SMACKER_API void SmackSimulate(u32 simspeed);

SMACKER_API void SmackFrameRate(u32 framerate);

SMACKER_API void SmackSoundCheck();


SMACKER_API Smack* SmackOpen(char* name, u32 flags, u32 extrabuf);

SMACKER_API void SmackClose(Smack* smk);


SMACKER_API void SmackToBuffer(Smack* smk, u32 left, u32 top, u32 destwidth, u32 destheight, void* buf, u32 Flags);

SMACKER_API void SmackToScreen(Smack* smk, u32 left, u32 top, u32 Pitch, u16* WinTbl, u32 SetBank, u32 Flags);


SMACKER_API u32 SmackDoFrame(Smack* smk);

SMACKER_API u32 SmackWait(Smack* smk);

SMACKER_API void SmackNextFrame(Smack* smk);

SMACKER_API u32 SmackToBufferRect(Smack* smk, u32 SmackSurface);

SMACKER_API void SmackGoto(Smack* smk, u32 frame);


SMACKER_API void SmackColorRemap(Smack* smk, void* remappal, u32 numcolors, u32 paltype);

SMACKER_API void SmackColorTrans(Smack* smk, void* trans);


SMACKER_API void SmackSummary(Smack* smk, SmackSum* sum);

SMACKER_API u32 SmackGetInfo(char* smkname, SmackInfo* si);


SMACKER_API u32 SmackSoundInTrack(Smack* smk, u32 trackflags);

SMACKER_API void SmackVolumePan(Smack* smk, u32 trackflag, u32 volume, u32 pan);

SMACKER_API u32 SmackGetTrackData(Smack* smk, void* dest, u32 trackflag);

SMACKER_API u32 SmackSoundOnOff(Smack* smk, u32 On);


SMACKER_API SmackBuf* SmackBufferOpen(HWND wnd, u32 BlitType, u32 width, u32 height, u32 zoomW, u32 zoomH);

SMACKER_API u32 SmackBufferFocused(SmackBuf* buf);

SMACKER_API u16 SmackBufferBlit(SmackBuf* sbuf, HDC dc, u32 wndx, u32 wndy, u32 subx, u32 suby, u32 subwidth, u32 subheight);

SMACKER_API void SmackBufferNewPalette(SmackBuf* sbuf, void* pal, u32 paltype);

SMACKER_API u32 SmackBufferSetPalette(SmackBuf* sbuf);

SMACKER_API void SmackBufferClose(SmackBuf* sbuf);

SMACKER_API void SmackBufferToBuffer(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh);

SMACKER_API void SmackBufferToBufferTrans(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 TransColor);

SMACKER_API void SmackBufferToBufferMerge(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 MergeColor, SmackBuf* backbuf);

SMACKER_API void SmackBufferToBufferMask(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 MaskColor, SmackBuf* backbuf);

SMACKER_API void SmackBufferFromScreen(SmackBuf* destbuf, HWND hw, s32 x, s32 y);

SMACKER_API void SmackBufferCopyPalette(SmackBuf* destbuf, SmackBuf* sourcebuf, u32 remap);

SMACKER_API void SmackBufferClear(SmackBuf* destbuf, u32 color);

SMACKER_API char* SmackBufferString(SmackBuf* destbuf, u32 BlitType);


SMACKER_API u32 SmackSetSystemRes(u32 mode);

SMACKER_API s32 SmackDDSurfaceType(LPDIRECTDRAWSURFACE lpddb);

SMACKER_API u32 SmackIsSoftwareCursor(LPDIRECTDRAWSURFACE lpPrimary, HCURSOR cur);

SMACKER_API s32 SmackCheckCursor(HWND wnd, s32 x, s32 y, s32 w, s32 h);

SMACKER_API void SmackRestoreCursor(s32 checkcount);


SMACKER_API HSMACKBLIT SmackBlitOpen(u32 flags);

SMACKER_API void SmackBlitClose(HSMACKBLIT sblit);

SMACKER_API void SmackBlitSetPalette(HSMACKBLIT sblit, void* Palette, u32 PalType);

SMACKER_API u32 SmackBlitSetFlags(HSMACKBLIT sblit, u32 flags);

SMACKER_API void SmackBlit(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch);

SMACKER_API void SmackBlitTrans(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 transcolor);

SMACKER_API void SmackBlitMerge(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 mergecolor, void* back);

SMACKER_API void SmackBlitMask(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 maskcolor, void* mask);

SMACKER_API void SmackBlitClear(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, u32 destw, u32 desth, s32 color);

SMACKER_API char* SmackBlitString(HSMACKBLIT sblit, char* dest);

#ifdef __cplusplus
}
#endif
