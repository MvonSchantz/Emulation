#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr FxU32 ciClearColor = 0x00ff0000;

void ReportPixels(const char* strName, const FxU16* pwImage, int cPixels)
{
    printf("%s: first pixel 0x%04x, center 0x%04x, last pixel 0x%04x\n", strName,
        (unsigned) pwImage[0], (unsigned) pwImage[cPixels / 2], (unsigned) pwImage[cPixels - 1]);
}

FxU16 ClearColor565(void)
{
    int iRed = (int) (ciClearColor & 0xff);
    int iGreen = (int) ((ciClearColor >> 8) & 0xff);
    int iBlue = (int) ((ciClearColor >> 16) & 0xff);
    return (FxU16) (((iRed >> 3) << 11) | ((iGreen >> 2) << 5) | ((iBlue >> 3) & 0x1f));
}

}

int RunReadCheck(void)
{
    int fFailed = 0;

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("read: the board would not open\n");
        return 1;
    }

    const FxU16 wClear = ClearColor565();
    printf("read: cleared color 0x%04x\n", (unsigned) wClear);

    grColorMask(FXTRUE, FXFALSE);

    grBufferClear(ciClearColor, 0, GR_WDEPTHVALUE_FARTHEST);
    grBufferSwap(1);

    const int cPixels = ciWidth * ciHeight;
    FxU16* rgRegion = (FxU16*) malloc((size_t) cPixels * sizeof(FxU16));
    memset(rgRegion, 0xcd, (size_t) cPixels * sizeof(FxU16));

    int nRead = grLfbReadRegion(GR_BUFFER_FRONTBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgRegion);
    int cMatched = 0;
    for (int i = 0; i < cPixels; i++) {
        if (rgRegion[i] == wClear)
            cMatched++;
    }
    printf("read region: return code %d, %d of %d pixels of the cleared color\n",
        nRead, cMatched, cPixels);
    ReportPixels("read region", rgRegion, cPixels);
    if (nRead == 0 || cMatched != cPixels) {
        printf("read region FAILED: the front buffer the swap presented did not read back\n");
        fFailed = 1;
    }

    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565,
        GR_ORIGIN_UPPER_LEFT, FXFALSE, &info)) {
        printf("read lock FAILED: the front buffer lock refused\n");
        fFailed = 1;
    }
    else {
        const FxU16* pwLocked = (const FxU16*) info.lfbPtr;
        int cLocked = 0;
        for (int i = 0; i < cPixels; i++) {
            if (pwLocked[i] == wClear)
                cLocked++;
        }
        printf("read lock: stride %d bytes, %d of %d pixels of the cleared color\n",
            (int) info.strideInBytes, cLocked, cPixels);
        ReportPixels("read lock", pwLocked, cPixels);
        if (cLocked != cPixels || info.strideInBytes != ciWidth * 2) {
            printf("read lock FAILED: the locked front buffer is not the presented frame\n");
            fFailed = 1;
        }
        grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);
    }

    memset(rgRegion, 0xcd, (size_t) cPixels * sizeof(FxU16));
    int nBack = grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgRegion);
    int cBack = 0, cClear = 0;
    for (int i = 0; i < cPixels; i++) {
        if (rgRegion[i] != 0xcdcd)
            cBack++;
        if (rgRegion[i] == wClear)
            cClear++;
    }
    printf("read back buffer: return code %d, %d pixels written, %d of them the cleared color\n",
        nBack, cBack, cClear);

    free(rgRegion);
    grGlideShutdown();

    printf("read: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
