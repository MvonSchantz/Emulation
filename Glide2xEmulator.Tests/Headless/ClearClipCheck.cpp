#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "glideext.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciClipMinX = 10;
constexpr int ciClipMinY = 20;
constexpr int ciClipMaxX = 30;
constexpr int ciClipMaxY = 40;

constexpr FxU32 ciColorFirst = 0x00ff0000;
constexpr FxU32 ciColorSecond = 0x000000ff;
constexpr FxU32 ciColorMaskedOff = 0x0000ff00;

FxU16 Pack565(FxU32 dwColor)
{
    int iRed = (int) (dwColor & 0xff);
    int iGreen = (int) ((dwColor >> 8) & 0xff);
    int iBlue = (int) ((dwColor >> 16) & 0xff);
    return (FxU16) (((iRed >> 3) << 11) | ((iGreen >> 2) << 5) | ((iBlue >> 3) & 0x1f));
}

int ReadWindowCounts(const char* strName, FxU16 wInside, FxU16 wOutside)
{
    const int cPixels = ciWidth * ciHeight;
    FxU16* rgFrame = (FxU16*) malloc((size_t) cPixels * sizeof(FxU16));
    memset(rgFrame, 0xcd, (size_t) cPixels * sizeof(FxU16));

    int nRead = grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgFrame);
    if (nRead == 0) {
        printf("%s: the render buffer read refused\n", strName);
        free(rgFrame);
        return 1;
    }

    int cInsideWanted = 0, cInsideOther = 0;
    int cOutsideWanted = 0, cOutsideOther = 0;
    int iFirstInsideX = -1, iFirstInsideY = -1, iLastInsideX = -1, iLastInsideY = -1;
    for (int Y = 0; Y < ciHeight; Y++) {
        for (int X = 0; X < ciWidth; X++) {
            const int fInside = (X >= ciClipMinX && X < ciClipMaxX && Y >= ciClipMinY && Y < ciClipMaxY);
            if (fInside) {
                if (rgFrame[Y * ciWidth + X] == wInside) {
                    cInsideWanted++;
                    if (iFirstInsideX < 0 || X < iFirstInsideX) iFirstInsideX = X;
                    if (X > iLastInsideX) iLastInsideX = X;
                    if (iFirstInsideY < 0 || Y < iFirstInsideY) iFirstInsideY = Y;
                    if (Y > iLastInsideY) iLastInsideY = Y;
                }
                else
                    cInsideOther++;
            }
            else if (rgFrame[Y * ciWidth + X] == wOutside)
                cOutsideWanted++;
            else
                cOutsideOther++;
        }
    }

    const int cInside = (ciClipMaxX - ciClipMinX) * (ciClipMaxY - ciClipMinY);
    printf("%s: inside %d of %d the second color and %d not, outside %d of %d the first and"
        " %d not; inside spans (%d,%d)-(%d,%d)\n", strName, cInsideWanted, cInside, cInsideOther,
        cOutsideWanted, cPixels - cInside, cOutsideOther,
        iFirstInsideX, iFirstInsideY, iLastInsideX, iLastInsideY);
    printf("%s: edges (%d,%d)=0x%04x (%d,%d)=0x%04x (%d,%d)=0x%04x (%d,%d)=0x%04x\n", strName,
        ciClipMinX, ciClipMinY, (unsigned) rgFrame[ciClipMinY * ciWidth + ciClipMinX],
        ciClipMinX - 1, ciClipMinY, (unsigned) rgFrame[ciClipMinY * ciWidth + (ciClipMinX - 1)],
        ciClipMaxX - 1, ciClipMaxY - 1,
        (unsigned) rgFrame[(ciClipMaxY - 1) * ciWidth + (ciClipMaxX - 1)],
        ciClipMaxX, ciClipMaxY, (unsigned) rgFrame[ciClipMaxY * ciWidth + ciClipMaxX]);

    const int fFailed = (nRead == 0) || cInsideOther != 0 || cOutsideOther != 0
        || iFirstInsideX != ciClipMinX || iLastInsideX != ciClipMaxX - 1
        || iFirstInsideY != ciClipMinY || iLastInsideY != ciClipMaxY - 1;
    free(rgFrame);
    return fFailed;
}

}

static int RunOneMode(const char* strMode)
{
    const FxU16 wFirst = Pack565(ciColorFirst);
    const FxU16 wSecond = Pack565(ciColorSecond);
    const FxU16 wMaskedOff = Pack565(ciColorMaskedOff);

    grClipWindow(0, 0, (FxU32) ciWidth, (FxU32) ciHeight);
    grColorMask(FXTRUE, FXFALSE);
    grBufferClear(ciColorFirst, 0, 0);

    grClipWindow((FxU32) ciClipMinX, (FxU32) ciClipMinY, (FxU32) ciClipMaxX, (FxU32) ciClipMaxY);
    grBufferClear(ciColorSecond, 0, 0);

    char strName[128];
    snprintf(strName, sizeof(strName), "%s clipped clear", strMode);
    int fFailed = ReadWindowCounts(strName, wSecond, wFirst);

    grColorMask(FXFALSE, FXFALSE);
    grBufferClear(ciColorMaskedOff, 0, 0);
    grColorMask(FXTRUE, FXFALSE);
    snprintf(strName, sizeof(strName), "%s masked off clear", strMode);
    fFailed |= ReadWindowCounts(strName, wSecond, wFirst);

    grClipWindow((FxU32) ciClipMinX, (FxU32) ciClipMinY, (FxU32) ciClipMinX, (FxU32) ciClipMinY);
    grBufferClear(ciColorMaskedOff, 0, 0);
    grClipWindow((FxU32) ciClipMinX, (FxU32) ciClipMinY, (FxU32) ciClipMaxX, (FxU32) ciClipMaxY);
    snprintf(strName, sizeof(strName), "%s empty window clear", strMode);
    fFailed |= ReadWindowCounts(strName, wSecond, wFirst);

    printf("%s: masked off color 0x%04x is not to be found in the frame\n", strMode,
        (unsigned) wMaskedOff);
    return fFailed;
}

int RunClearClipCheck(void)
{
    int fFailed = 0;

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);

    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("clearclip: the native board would not open\n");
        return 1;
    }
    fFailed |= RunOneMode("native");
    grSstWinClose();

    gxSetResolutionMode(GX_RESOLUTION_HIGH);
    gxSetHighResolutionScaling(2);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("clearclip: the high resolution board would not open\n");
        return 1;
    }
    fFailed |= RunOneMode("high scaling 2");
    grSstWinClose();
    gxSetHighResolutionScaling(1);

    grGlideShutdown();

    printf("clearclip: %s\n", fFailed ? "FAILED" : "ok, the clear fills the clip window and"
        " leaves the frame's other pixels as they were");
    return fFailed;
}
