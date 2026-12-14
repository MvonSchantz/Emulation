#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;
constexpr int ciFrames = 10;

constexpr FxU32 ciClearColor = 0x0000ff00;
constexpr FxU32 ciDrawColor = 0x00ffffff;

constexpr int ciInsideX = 250;
constexpr int ciInsideY = 200;

void SetDrawState(void)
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

void CountFramePixels(const FxU16* pwImage, int* piClear, int* piDrawn)
{
    const int cPixels = ciWidth * ciHeight;
    for (int i = 0; i < cPixels; i++) {
        const int iRed = (pwImage[i] >> 11) & 0x1f;
        const int iGreen = (pwImage[i] >> 5) & 0x3f;
        const int iBlue = pwImage[i] & 0x1f;
        if (iRed <= 2 && iGreen >= 0x3a && iBlue <= 2) {
            ++(*piClear);
        }
        if (iRed >= 0x1c && iGreen >= 0x3a && iBlue >= 0x1c) {
            ++(*piDrawn);
        }
    }
}

int ReadPresentedFrame(FxU16* pwImage)
{
    memset(pwImage, 0xcd, (size_t) ciWidth * ciHeight * sizeof(FxU16));
    if (grLfbReadRegion(GR_BUFFER_FRONTBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, pwImage) == 0) {
        printf("window: the read region of the presented frame refused\n");
        return 0;
    }
    return 1;
}

}

int RunWindowOpenCheck(void)
{
    FxU16* pwImage = (FxU16*) malloc((size_t) ciWidth * ciHeight * sizeof(FxU16));
    if (pwImage == nullptr) {
        printf("window: no memory for the frame image\n");
        return 1;
    }

    GlideSst::SetHeadless(FXFALSE);

    printf("window: opening the board on a window, in the game's own sequence\n");
    grGlideInit();

    GrHwConfiguration tConfig = {};
    if (!grSstQueryHardware(&tConfig)) {
        printf("window: the board query answered nothing\n");
        free(pwImage);
        return 1;
    }
    printf("window: %d board(s)\n", tConfig.num_sst);

    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("window: the board would not open on a window\n");
        free(pwImage);
        return 1;
    }
    printf("window: the board opened at %dx%d\n", ciWidth, ciHeight);

    SetDrawState();

    int fFailed = 0;
    for (int iFrame = 0; iFrame < ciFrames; iFrame++) {
        grBufferClear(ciClearColor, 0, GR_WDEPTHVALUE_FARTHEST);
        DrawSolidTriangle();
        grBufferSwap(1);
    }

    int iClear = 0;
    int iDrawn = 0;
    if (!ReadPresentedFrame(pwImage)) {
        fFailed = 1;
    }
    CountFramePixels(pwImage, &iClear, &iDrawn);
    printf("window: %d frames swapped, the presented frame holds %d cleared and %d drawn pixels, "
        "inside (%d,%d) 0x%04x\n", ciFrames, iClear, iDrawn, ciInsideX, ciInsideY,
        (unsigned) pwImage[ciInsideY * ciWidth + ciInsideX]);
    if (iClear <= 0 || iDrawn <= 0) {
        printf("window FAILED: the presented frame holds neither the clear nor the drawing\n");
        fFailed = 1;
    }

    grSstWinClose();
    free(pwImage);
    grGlideShutdown();

    printf("window: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
