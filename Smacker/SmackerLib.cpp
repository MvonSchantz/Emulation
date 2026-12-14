
#include "pch.h"
#include "SmackEmulation.h"
#include "SmackSound.h"

#include <intrin.h>
#include <string.h>

static u32 smkMmxFlags = 0;

static u32 smkMmxState = 1;

static int SmkDetectMmx(void)
{
    if ((smkMmxFlags & 2u) == 0)
    {
        smkMmxFlags |= 2u;
        size_t flags = __readeflags();
        __writeeflags(flags | 0x40000u);
        size_t flipped = __readeflags();
        __writeeflags(flags);
        if ((flipped & 0x40000u) != 0)
        {
            flags = __readeflags();
            __writeeflags(flags ^ 0x200000u);
            flipped = __readeflags();
            __writeeflags(flags);
            if ((flipped & 0x200000u) != (flags & 0x200000u))
            {
                int info[4];
                __cpuid(info, 1);
                smkMmxFlags |= (u32)(static_cast<u32>((unsigned int)info[3]) >> 23) & 1u;
            }
        }
    }
    int result = 1;
    if (smkMmxFlags == 3u)
    {
        result = 2;
    }
    smkMmxState = static_cast<u32>(result);
    return result;
}

u32 SmackUseMMX(u32 flags)
{
    if (flags <= 1u)
    {
        if (flags == 1u)
        {
            smkMmxFlags &= ~4u;
        }
        else
        {
            smkMmxFlags |= 4u;
        }
    }
    int result = SmkDetectMmx() - 1;
    if (result != 1)
    {
        return 0u;
    }
    return static_cast<u32>(result);
}



u32 SmackSoundUseDirectSound(LPDIRECTSOUND lpDirectSound)
{
    return 0u;
}

void SmackSoundSetDirectSoundHWND(HWND hwnd)
{
}

u32 SmackSoundUseDW(u32 freq, u32 bits, u32 channels)
{
    return 0u;
}

void SmackSoundUseSOS3(void)
{
}

void SmackSoundUseSOS4(void)
{
}

void SmackSoundCheck(void)
{
    SmkSoundServiceLibrary();
}


void SmackToScreen(Smack* smk, u32 left, u32 top, u32 Pitch, u16* WinTbl, u32 SetBank, u32 Flags)
{
}




void SmackVolumePan(Smack* smk, u32 trackflag, u32 volume, u32 pan)
{
    SmkSoundVolumePan(smk, trackflag, volume, pan);
}

u32 SmackGetTrackData(Smack* smk, void* dest, u32 trackflag)
{
    return SmkSoundGetTrackData(smk, dest, trackflag);
}

u32 SmackSoundOnOff(Smack* smk, u32 On)
{
    return SmkSoundOnOff(smk, On);
}


SmackBuf* SmackBufferOpen(HWND wnd, u32 BlitType, u32 width, u32 height, u32 zoomW, u32 zoomH)
{
    return 0;
}

u32 SmackBufferFocused(SmackBuf* buf)
{
    return 0u;
}

u16 SmackBufferBlit(SmackBuf* sbuf, HDC dc, u32 wndx, u32 wndy, u32 subx, u32 suby, u32 subwidth, u32 subheight)
{
    return 0;
}

void SmackBufferNewPalette(SmackBuf* sbuf, void* pal, u32 paltype)
{
}

u32 SmackBufferSetPalette(SmackBuf* sbuf)
{
    return 0u;
}

void SmackBufferClose(SmackBuf* sbuf)
{
}

void SmackBufferToBuffer(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh)
{
}

void SmackBufferToBufferTrans(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 TransColor)
{
}

void SmackBufferToBufferMerge(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 MergeColor, SmackBuf* backbuf)
{
}

void SmackBufferToBufferMask(SmackBuf* destbuf, s32 destx, s32 desty, SmackBuf* sourcebuf, s32 sourcex, s32 sourcey, s32 sourcew, s32 sourceh, u32 MaskColor, SmackBuf* backbuf)
{
}

void SmackBufferFromScreen(SmackBuf* destbuf, HWND hw, s32 x, s32 y)
{
}

void SmackBufferCopyPalette(SmackBuf* destbuf, SmackBuf* sourcebuf, u32 remap)
{
}

void SmackBufferClear(SmackBuf* destbuf, u32 color)
{
}

static char smkBufferString[] = "SmackBuffer (stub)";

char* SmackBufferString(SmackBuf* destbuf, u32 BlitType)
{
    return smkBufferString;
}


u32 SmackSetSystemRes(u32 mode)
{
    return 0u;
}

s32 SmackDDSurfaceType(LPDIRECTDRAWSURFACE lpddb)
{
    return 0;
}

u32 SmackIsSoftwareCursor(LPDIRECTDRAWSURFACE lpPrimary, HCURSOR cur)
{
    return 0u;
}

s32 SmackCheckCursor(HWND wnd, s32 x, s32 y, s32 w, s32 h)
{
    return 0;
}

void SmackRestoreCursor(s32 checkcount)
{
}


HSMACKBLIT SmackBlitOpen(u32 flags)
{
    return 0;
}

void SmackBlitClose(HSMACKBLIT sblit)
{
}

void SmackBlitSetPalette(HSMACKBLIT sblit, void* Palette, u32 PalType)
{
}

u32 SmackBlitSetFlags(HSMACKBLIT sblit, u32 flags)
{
    return 0u;
}

void SmackBlit(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch)
{
}

void SmackBlitTrans(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 transcolor)
{
}

void SmackBlitMerge(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 mergecolor, void* back)
{
}

void SmackBlitMask(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, void* src, u32 srcpitch, u32 srcx, u32 srcy, u32 srcw, u32 srch, u32 maskcolor, void* mask)
{
}

void SmackBlitClear(HSMACKBLIT sblit, void* dest, u32 destpitch, u32 destx, u32 desty, u32 destw, u32 desth, s32 color)
{
}

char* SmackBlitString(HSMACKBLIT sblit, char* dest)
{
    return dest;
}
