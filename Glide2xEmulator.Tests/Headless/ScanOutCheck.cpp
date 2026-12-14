#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "Direct3D11Emulation.h"
#include "glideext.h"

#include "HeadlessChecks.h"

#if defined(_DEBUG)

namespace {

constexpr int ciWidth = 320;
constexpr int ciHeight = 200;

constexpr int ciAspectWidth = 4;
constexpr int ciAspectHeight = 3;

constexpr FxU32 ciColorRed = 0x000000ffu;
constexpr FxU32 ciColorGreen = 0x0000ff00u;
constexpr FxU32 ciColorBlue = 0x00ff0000u;
constexpr FxU32 ciColorWhite = 0x00ffffffu;

int Expand5(int iValue5)
{
    return (iValue5 << 3) | (iValue5 >> 2);
}

int Expand6(int iValue6)
{
    return (iValue6 << 2) | (iValue6 >> 4);
}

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
}

void DrawQuadrant(int iLeft, int iTop, int iRight, int iBottom, FxU32 dwColor)
{
    grConstantColorValue(dwColor);

    GrVertex rgCorners[4];
    for (int i = 0; i < 4; i++) {
        memset(&rgCorners[i], 0, sizeof(GrVertex));
        rgCorners[i].oow = 1.0f;
        rgCorners[i].ooz = 65535.0f;
        rgCorners[i].a = 255.0f;
    }
    rgCorners[0].x = (float) iLeft;
    rgCorners[0].y = (float) iTop;
    rgCorners[1].x = (float) iRight;
    rgCorners[1].y = (float) iTop;
    rgCorners[2].x = (float) iRight;
    rgCorners[2].y = (float) iBottom;
    rgCorners[3].x = (float) iLeft;
    rgCorners[3].y = (float) iBottom;

    grDrawTriangle(&rgCorners[0], &rgCorners[1], &rgCorners[2]);
    grDrawTriangle(&rgCorners[0], &rgCorners[2], &rgCorners[3]);
}

int ReadPresentedFrame(FxU16* pwFrame, int iWidth, int iHeight)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT,
        FXFALSE, &info)) {
        printf("scan out: the read lock of the presented frame refused\n");
        return 0;
    }

    const FxU16* pwLocked = (const FxU16*) info.lfbPtr;
    const int iStride = (int) (info.strideInBytes / sizeof(FxU16));
    for (int y = 0; y < iHeight; y++) {
        for (int x = 0; x < iWidth; x++) {
            pwFrame[y * iWidth + x] = pwLocked[y * iStride + x];
        }
    }
    grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);
    return 1;
}

constexpr int ciWideWidth = 640;
constexpr int ciWideHeight = 400;

int IsColoredPixel(const unsigned char* pbPixel)
{
    return (pbPixel[0] != 0 || pbPixel[1] != 0 || pbPixel[2] != 0) ? 1 : 0;
}

}

int RunScanOutCheck(void)
{
    FxU16* pwFrame = (FxU16*) malloc((size_t) ciWidth * ciHeight * sizeof(FxU16));
    unsigned char* pbDest = (unsigned char*) malloc((size_t) 2048 * 2048 * 4);
    if (pwFrame == nullptr || pbDest == nullptr) {
        printf("scan out: no memory for the frame images\n");
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_320x200, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("scan out: the board would not open\n");
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    SetDrawState();

    grBufferClear(0x00000000u, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuadrant(0, 0, ciWidth / 2, ciHeight / 2, ciColorRed);
    DrawQuadrant(ciWidth / 2, 0, ciWidth, ciHeight / 2, ciColorGreen);
    DrawQuadrant(0, ciHeight / 2, ciWidth / 2, ciHeight, ciColorBlue);
    DrawQuadrant(ciWidth / 2, ciHeight / 2, ciWidth, ciHeight, ciColorWhite);
    grBufferSwap(1);

    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("scan out: the board has no display\n");
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    int iDestWidth = 0;
    int iDestHeight = 0;
    int iDestPitch = 0;
    if (!display->ReadScanOutPixels(pbDest, 2048 * 2048 * 4, &iDestWidth, &iDestHeight, &iDestPitch)) {
        printf("scan out: the scan-out destination would not read back\n");
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    if (!ReadPresentedFrame(pwFrame, ciWidth, ciHeight)) {
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    int iRectWidth = iDestWidth;
    int iRectHeight = iRectWidth * ciAspectHeight / ciAspectWidth;
    if (iRectHeight > iDestHeight) {
        iRectHeight = iDestHeight;
        iRectWidth = iDestHeight * ciAspectWidth / ciAspectHeight;
    }
    const int iLeft = (iDestWidth - iRectWidth) / 2;
    const int iTop = (iDestHeight - iRectHeight) / 2;

    printf("scan out: frame %dx%d, destination surface %dx%d, stretched into %dx%d at (%d,%d)\n",
        ciWidth, ciHeight, iDestWidth, iDestHeight, iRectWidth, iRectHeight, iLeft, iTop);

    int cBoxColored = 0;
    for (int y = iTop; y < iTop + iRectHeight; y++) {
        for (int x = iLeft; x < iLeft + iRectWidth; x++) {
            cBoxColored += IsColoredPixel(pbDest + (size_t) y * iDestPitch + (size_t) x * 4);
        }
    }
    if (cBoxColored * 2 < iRectWidth * iRectHeight) {
        printf("scan out FAILED: the destination read holds no frame - %d colored pixels of the "
            "%dx%d picture box. The scan-out is not painting the surface the destination read "
            "reads, so there is nothing here to compare texel by texel.\n", cBoxColored,
            iRectWidth, iRectHeight);
        free(pwFrame);
        free(pbDest);
        return 1;
    }

    int cChecked = 0;
    int cDifference = 0;
    int iFirstDifferenceX = -1;
    int iFirstDifferenceY = -1;
    int iFirstExpectedR = 0, iFirstExpectedG = 0, iFirstExpectedB = 0;
    int iFirstShownR = 0, iFirstShownG = 0, iFirstShownB = 0;
    for (int y = 0; y < ciHeight; y++) {
        for (int x = 0; x < ciWidth; x++) {
            const int iDestX = iLeft + (int) (((2 * x + 1) * (long long) iRectWidth) / (2 * ciWidth));
            const int iDestY = iTop + (int) (((2 * y + 1) * (long long) iRectHeight) / (2 * ciHeight));
            const unsigned char* pbPixel = pbDest + (size_t) iDestY * iDestPitch + (size_t) iDestX * 4;

            const FxU16 wFrame = pwFrame[y * ciWidth + x];
            const int iExpectedR = Expand5((wFrame >> 11) & 0x1fu);
            const int iExpectedG = Expand6((wFrame >> 5) & 0x3fu);
            const int iExpectedB = Expand5(wFrame & 0x1fu);

            cChecked++;
            if ((int) pbPixel[0] == iExpectedB && (int) pbPixel[1] == iExpectedG && (int) pbPixel[2] == iExpectedR) {
                continue;
            }

            cDifference++;
            if (iFirstDifferenceX < 0) {
                iFirstDifferenceX = x;
                iFirstDifferenceY = y;
                iFirstExpectedR = iExpectedR;
                iFirstExpectedG = iExpectedG;
                iFirstExpectedB = iExpectedB;
                iFirstShownR = (int) pbPixel[2];
                iFirstShownG = (int) pbPixel[1];
                iFirstShownB = (int) pbPixel[0];
            }
        }
    }

    const int rgQuadrantX[4] = { ciWidth / 4, 3 * ciWidth / 4, ciWidth / 4, 3 * ciWidth / 4 };
    const int rgQuadrantY[4] = { ciHeight / 4, ciHeight / 4, 3 * ciHeight / 4, 3 * ciHeight / 4 };
    const char* rgstrQuadrant[4] = { "red", "green", "blue", "white" };
    for (int i = 0; i < 4; i++) {
        const int iDestX = iLeft + (int) (((2 * rgQuadrantX[i] + 1) * (long long) iRectWidth) / (2 * ciWidth));
        const int iDestY = iTop + (int) (((2 * rgQuadrantY[i] + 1) * (long long) iRectHeight) / (2 * ciHeight));
        const unsigned char* pbPixel = pbDest + (size_t) iDestY * iDestPitch + (size_t) iDestX * 4;
        printf("  quadrant %s: destination (%d,%d) = rgb(%d,%d,%d)\n", rgstrQuadrant[i], iDestX, iDestY,
            (int) pbPixel[2], (int) pbPixel[1], (int) pbPixel[0]);
    }

    int fFailed = 0;
    if (cDifference != 0) {
        printf("scan out FAILED: %d of %d texels differ from the frame the read lock hands out; "
            "first at (%d,%d), frame rgb(%d,%d,%d), destination rgb(%d,%d,%d)\n", cDifference, cChecked,
            iFirstDifferenceX, iFirstDifferenceY, iFirstExpectedR, iFirstExpectedG, iFirstExpectedB,
            iFirstShownR, iFirstShownG, iFirstShownB);
        fFailed = 1;
    }

    free(pwFrame);
    free(pbDest);
    grGlideShutdown();

    printf("scan out: %s, %d texels compared\n", fFailed ? "FAILED" : "ok", cChecked);
    return fFailed;
}

int RunScanOutAspectCheck(void)
{
    unsigned char* pbDest = (unsigned char*) malloc((size_t) 2048 * 2048 * 4);
    if (pbDest == nullptr) {
        printf("aspect: no memory for the destination image\n");
        return 1;
    }

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x400, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("aspect: the board would not open\n");
        free(pbDest);
        return 1;
    }

    SetDrawState();

    grBufferClear(0x00000000u, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuadrant(0, 0, ciWideWidth / 2, ciWideHeight / 2, ciColorRed);
    DrawQuadrant(ciWideWidth / 2, 0, ciWideWidth, ciWideHeight / 2, ciColorGreen);
    DrawQuadrant(0, ciWideHeight / 2, ciWideWidth / 2, ciWideHeight, ciColorBlue);
    DrawQuadrant(ciWideWidth / 2, ciWideHeight / 2, ciWideWidth, ciWideHeight, ciColorWhite);
    grBufferSwap(1);

    Direct3D11Display* display = GlideSst::Current().Display();
    int iDestWidth = 0;
    int iDestHeight = 0;
    int iDestPitch = 0;
    if (display == nullptr ||
        !display->ReadScanOutPixels(pbDest, 2048 * 2048 * 4, &iDestWidth, &iDestHeight, &iDestPitch)) {
        printf("aspect: the scan-out destination would not read back\n");
        free(pbDest);
        grGlideShutdown();
        return 1;
    }

    int iLeft = -1;
    int iRight = -1;
    for (int x = 0; x < iDestWidth; x++) {
        if (IsColoredPixel(pbDest + (size_t) (iDestHeight / 2) * iDestPitch + (size_t) x * 4)) {
            if (iLeft < 0) {
                iLeft = x;
            }
            iRight = x;
        }
    }
    int iTop = -1;
    int iBottom = -1;
    for (int y = 0; y < iDestHeight; y++) {
        if (IsColoredPixel(pbDest + (size_t) y * iDestPitch + (size_t) (iDestWidth / 2) * 4)) {
            if (iTop < 0) {
                iTop = y;
            }
            iBottom = y;
        }
    }

    if (iLeft < 0 || iTop < 0) {
        printf("aspect FAILED: the destination holds no colored pixel at all\n");
        free(pbDest);
        grGlideShutdown();
        return 1;
    }

    const int iPictureWidth = iRight - iLeft + 1;
    const int iPictureHeight = iBottom - iTop + 1;
    const double fPictureRatio = (double) iPictureWidth / (double) iPictureHeight;
    const double fAreaRatio = (double) iDestWidth / (double) iDestHeight;
    printf("aspect: frame %dx%d ratio %.4f, destination %dx%d ratio %.4f\n", ciWideWidth, ciWideHeight,
        (double) ciWideWidth / (double) ciWideHeight, iDestWidth, iDestHeight, fAreaRatio);
    printf("aspect: picture %dx%d at (%d,%d), ratio %.4f; the screen wants 4:3, which is %.4f\n",
        iPictureWidth, iPictureHeight, iLeft, iTop, fPictureRatio, 4.0 / 3.0);

    int cMarginColored = 0;
    int cPictureBlack = 0;
    for (int y = 0; y < iDestHeight; y++) {
        for (int x = 0; x < iDestWidth; x++) {
            const int fInside = (x >= iLeft && x <= iRight && y >= iTop && y <= iBottom) ? 1 : 0;
            const int fColored = IsColoredPixel(pbDest + (size_t) y * iDestPitch + (size_t) x * 4);
            if (fInside == 0 && fColored != 0) {
                cMarginColored++;
            }
            if (fInside != 0 && fColored == 0) {
                cPictureBlack++;
            }
        }
    }

    const int rgQuadrantX[4] = { iPictureWidth / 4, 3 * iPictureWidth / 4, iPictureWidth / 4, 3 * iPictureWidth / 4 };
    const int rgQuadrantY[4] = { iPictureHeight / 4, iPictureHeight / 4, 3 * iPictureHeight / 4, 3 * iPictureHeight / 4 };
    const int rgQuadrantRed[4] = { 255, 0, 0, 255 };
    const int rgQuadrantGreen[4] = { 0, 255, 0, 255 };
    const int rgQuadrantBlue[4] = { 0, 0, 255, 255 };
    const char* rgstrQuadrant[4] = { "red", "green", "blue", "white" };
    int cQuadrantWrong = 0;
    for (int i = 0; i < 4; i++) {
        const unsigned char* pbPixel = pbDest + (size_t) (iTop + rgQuadrantY[i]) * iDestPitch
            + (size_t) (iLeft + rgQuadrantX[i]) * 4;
        if ((int) pbPixel[2] == rgQuadrantRed[i] && (int) pbPixel[1] == rgQuadrantGreen[i]
            && (int) pbPixel[0] == rgQuadrantBlue[i]) {
            continue;
        }
        cQuadrantWrong++;
        printf("  quadrant %s: destination rgb(%d,%d,%d), frame rgb(%d,%d,%d)\n", rgstrQuadrant[i],
            (int) pbPixel[2], (int) pbPixel[1], (int) pbPixel[0], rgQuadrantRed[i], rgQuadrantGreen[i],
            rgQuadrantBlue[i]);
    }

    int fFailed = 0;

    const int iRatioSlack = (iPictureWidth > 128 || iPictureHeight > 128) ? 8 : 2;
    if ((iPictureWidth * 3 - iPictureHeight * 4) > iRatioSlack
        || (iPictureHeight * 4 - iPictureWidth * 3) > iRatioSlack) {
        printf("aspect FAILED: the picture is %dx%d, ratio %.4f, where the screen wants 4:3 (%.4f)",
            iPictureWidth, iPictureHeight, fPictureRatio, 4.0 / 3.0);
        if (iPictureWidth == iDestWidth && iPictureHeight == iDestHeight) {
            printf(" - the picture fills the whole destination, so the scan-out stretched the frame "
                "to the destination's own %.4f shape", fAreaRatio);
        }
        printf("\n");
        fFailed = 1;
    }
    if (cMarginColored != 0) {
        printf("aspect FAILED: %d pixels outside the picture box carry color\n", cMarginColored);
        fFailed = 1;
    }
    if (cPictureBlack != 0) {
        printf("aspect FAILED: %d pixels inside the picture box are black; the frame is four solid "
            "colors and has no black in it\n", cPictureBlack);
        fFailed = 1;
    }
    if (cQuadrantWrong != 0) {
        printf("aspect FAILED: %d of the frame's four quadrants land on the wrong color\n",
            cQuadrantWrong);
        fFailed = 1;
    }

    printf("aspect: %s\n", fFailed ? "FAILED" : "ok");

    free(pbDest);
    grGlideShutdown();
    return fFailed;
}

#else

int RunScanOutCheck(void)
{
    printf("scan out: the scan-out destination read is a debug build feature; nothing to check here\n");
    return 0;
}

int RunScanOutAspectCheck(void)
{
    printf("aspect: the scan-out destination read is a debug build feature; nothing to check here\n");
    return 0;
}

#endif
