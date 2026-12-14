#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;
constexpr int ciFrames = 3;

constexpr FxU32 ciClearColor = 0x00ff0000;
constexpr FxU32 ciDrawColor = 0x00ffffff;

constexpr int ciInsideX = 250;
constexpr int ciInsideY = 200;

struct ColorCounts {
    int iClear;
    int iDrawn;
    int iBlack;
    int iOther;
};

void CountPixel(FxU16 wColor, ColorCounts* ptrCounts)
{
    int iRed = (wColor >> 11) & 0x1f;
    int iGreen = (wColor >> 5) & 0x3f;
    int iBlue = wColor & 0x1f;
    if (iRed <= 2 && iGreen <= 4 && iBlue >= 0x1c)
        ptrCounts->iClear++;
    else if (iRed >= 0x1c && iGreen >= 0x3a && iBlue >= 0x1c)
        ptrCounts->iDrawn++;
    else if (iRed == 0 && iGreen == 0 && iBlue == 0)
        ptrCounts->iBlack++;
    else
        ptrCounts->iOther++;
}

void ReportImage(const char* strName, const FxU16* pwImage)
{
    ColorCounts counts = { 0, 0, 0, 0 };
    const int cPixels = ciWidth * ciHeight;
    for (int i = 0; i < cPixels; i++) {
        CountPixel(pwImage[i], &counts);
    }
    printf("  %s: cleared %d, drawn %d, black %d, other %d, inside (%d,%d) 0x%04x\n", strName,
        counts.iClear, counts.iDrawn, counts.iBlack, counts.iOther, ciInsideX, ciInsideY,
        (unsigned) pwImage[ciInsideY * ciWidth + ciInsideX]);
}

void ReadWithRegion(int iBuffer, FxU16* pwImage)
{
    memset(pwImage, 0xcd, (size_t) ciWidth * ciHeight * sizeof(FxU16));
    if (grLfbReadRegion(iBuffer, 0, 0, ciWidth, ciHeight, ciWidth * 2, pwImage) == 0)
        printf("  region of buffer %d: the read refused\n", iBuffer);
}

void ReadWithLock(int iBuffer, FxU16* pwImage)
{
    memset(pwImage, 0xcd, (size_t) ciWidth * ciHeight * sizeof(FxU16));
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_READ_ONLY, iBuffer, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT,
        FXFALSE, &info)) {
        printf("  lock of buffer %d: the lock refused\n", iBuffer);
        return;
    }
    const FxU16* pwLocked = (const FxU16*) info.lfbPtr;
    const int iStride = (int) (info.strideInBytes / sizeof(FxU16));
    for (int y = 0; y < ciHeight; y++) {
        for (int x = 0; x < ciWidth; x++)
            pwImage[y * ciWidth + x] = pwLocked[y * iStride + x];
    }
    grLfbUnlock(GR_LFB_READ_ONLY, iBuffer);
}

void SetTextState(void)
{
    grColorMask(FXTRUE, FXFALSE);
    grSstOrigin(GR_ORIGIN_UPPER_LEFT);
    grCullMode(GR_CULL_DISABLE);
    grDitherMode(GR_DITHER_DISABLE);
    grDepthBufferMode(GR_DEPTHBUFFER_DISABLE);
    grAlphaTestFunction(GR_CMP_ALWAYS);
    grAlphaTestReferenceValue(0);
    grChromakeyMode(GR_CHROMAKEY_DISABLE);
    grFogMode(GR_FOG_DISABLE);
    grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
    grColorCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, GR_COMBINE_LOCAL_CONSTANT,
        GR_COMBINE_OTHER_NONE, FXFALSE);
    grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, GR_COMBINE_LOCAL_ITERATED,
        GR_COMBINE_OTHER_NONE, FXFALSE);
    grConstantColorValue(ciDrawColor);
}

void DrawSolidTriangle(void)
{
    GrVertex a, b, c;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));
    a.x = 100.0f; a.y = 100.0f;
    b.x = 400.0f; b.y = 100.0f;
    c.x = 250.0f; c.y = 400.0f;
    a.oow = b.oow = c.oow = 1.0f;
    a.ooz = b.ooz = c.ooz = 65535.0f;
    a.a = b.a = c.a = 255.0f;
    grDrawTriangle(&a, &b, &c);
}

}

int RunSwapCheck(void)
{
    const int cPixels = ciWidth * ciHeight;
    FxU16* rgImage = (FxU16*) malloc((size_t) cPixels * sizeof(FxU16));
    if (rgImage == nullptr) {
        printf("swap: no memory for the frame images\n");
        return 1;
    }

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("swap: the board would not open\n");
        free(rgImage);
        return 1;
    }

    SetTextState();

    int fFailed = 0;
    for (int iFrame = 0; iFrame < ciFrames; iFrame++) {
        grBufferClear(ciClearColor, 0, GR_WDEPTHVALUE_FARTHEST);
        DrawSolidTriangle();

        printf("frame %d, before the swap:\n", iFrame + 1);
        ReadWithRegion(GR_BUFFER_FRONTBUFFER, rgImage);
        ReportImage("front region", rgImage);
        ReadWithRegion(GR_BUFFER_BACKBUFFER, rgImage);
        ReportImage("back region", rgImage);

        grBufferSwap(1);

        printf("frame %d, after the swap:\n", iFrame + 1);
        ReadWithRegion(GR_BUFFER_FRONTBUFFER, rgImage);
        ReportImage("front region", rgImage);
        ReadWithLock(GR_BUFFER_FRONTBUFFER, rgImage);
        ReportImage("front lock", rgImage);
        ReadWithRegion(GR_BUFFER_BACKBUFFER, rgImage);
        ReportImage("back region", rgImage);
        ReadWithLock(GR_BUFFER_BACKBUFFER, rgImage);
        ReportImage("back lock", rgImage);
    }

    {
        ColorCounts counts = { 0, 0, 0, 0 };
        ReadWithRegion(GR_BUFFER_FRONTBUFFER, rgImage);
        for (int i = 0; i < cPixels; i++)
            CountPixel(rgImage[i], &counts);
        if (counts.iDrawn == 0 || counts.iClear == 0) {
            printf("swap FAILED: the presented frame holds neither the clear nor the drawing\n");
            fFailed = 1;
        }
    }

    free(rgImage);
    grGlideShutdown();

    printf("swap: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
