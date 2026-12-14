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

void DrawAndPresentFrame(void)
{
    grBufferClear(0x00000000u, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuadrant(0, 0, ciWidth / 2, ciHeight / 2, ciColorRed);
    DrawQuadrant(ciWidth / 2, 0, ciWidth, ciHeight / 2, ciColorGreen);
    DrawQuadrant(0, ciHeight / 2, ciWidth / 2, ciHeight, ciColorBlue);
    DrawQuadrant(ciWidth / 2, ciHeight / 2, ciWidth, ciHeight, ciColorWhite);
    grBufferSwap(1);
}

int CountPresentedFramePixels(void)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT,
        FXFALSE, &info))
        return -1;

    const FxU16* pwLocked = (const FxU16*) info.lfbPtr;
    const int iStride = (int) (info.strideInBytes / sizeof(FxU16));

    int cColored = 0;
    for (int y = 0; y < ciHeight; y++) {
        for (int x = 0; x < ciWidth; x++) {
            if (pwLocked[y * iStride + x] != 0)
                cColored++;
        }
    }
    grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);
    return cColored;
}

int MeasureDestination(const char* strStep, unsigned char* pbDest, int iDestBytes,
                       int* piColored, int* piBoxPixels)
{
    *piColored = 0;
    *piBoxPixels = 0;

    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("modeswitch: %s: the board has no display\n", strStep);
        return 0;
    }

    int iDestWidth = 0;
    int iDestHeight = 0;
    int iDestPitch = 0;
    if (!display->ReadScanOutPixels(pbDest, iDestBytes, &iDestWidth, &iDestHeight, &iDestPitch)) {
        printf("modeswitch: %s: the scan-out destination would not read back\n", strStep);
        return 0;
    }

    int iBoxWidth = iDestWidth;
    int iBoxHeight = iBoxWidth * ciAspectHeight / ciAspectWidth;
    if (iBoxHeight > iDestHeight) {
        iBoxHeight = iDestHeight;
        iBoxWidth = iDestHeight * ciAspectWidth / ciAspectHeight;
    }
    const int iLeft = (iDestWidth - iBoxWidth) / 2;
    const int iTop = (iDestHeight - iBoxHeight) / 2;
    *piBoxPixels = iBoxWidth * iBoxHeight;

    int cColored = 0;
    for (int y = iTop; y < iTop + iBoxHeight; y++) {
        for (int x = iLeft; x < iLeft + iBoxWidth; x++) {
            const unsigned char* pbPixel = pbDest + (size_t) y * iDestPitch + (size_t) x * 4;
            if (pbPixel[0] != 0 || pbPixel[1] != 0 || pbPixel[2] != 0) {
                cColored++;
            }
        }
    }
    *piColored = cColored;

    printf("modeswitch: %s: destination surface %dx%d, picture box %dx%d at (%d,%d), %d of its "
        "%d pixels colored\n", strStep, iDestWidth, iDestHeight, iBoxWidth, iBoxHeight, iLeft,
        iTop, cColored, *piBoxPixels);

    const int rgQuadrantX[4] = { ciWidth / 4, 3 * ciWidth / 4, ciWidth / 4, 3 * ciWidth / 4 };
    const int rgQuadrantY[4] = { ciHeight / 4, ciHeight / 4, 3 * ciHeight / 4, 3 * ciHeight / 4 };
    const char* rgstrQuadrant[4] = { "red", "green", "blue", "white" };
    for (int i = 0; i < 4; i++) {
        const int iDestX = iLeft + (int) (((2 * rgQuadrantX[i] + 1) * (long long) iBoxWidth) / (2 * ciWidth));
        const int iDestY = iTop + (int) (((2 * rgQuadrantY[i] + 1) * (long long) iBoxHeight) / (2 * ciHeight));
        const unsigned char* pbPixel = pbDest + (size_t) iDestY * iDestPitch + (size_t) iDestX * 4;
        printf("  quadrant %s: destination (%d,%d) = rgb(%d,%d,%d)\n", rgstrQuadrant[i], iDestX,
            iDestY, (int) pbPixel[2], (int) pbPixel[1], (int) pbPixel[0]);
    }
    return 1;
}

void RunStage(const char* strStep, int bHeadless, unsigned char* pbDest, int iDestBytes,
              int* piFrameColored, int* piDestColored, int* piBoxPixels)
{
    *piFrameColored = -1;
    *piDestColored = 0;
    *piBoxPixels = 0;

    GlideSst::SetHeadless(bHeadless);
    if (!grSstWinOpen(0, GR_RESOLUTION_320x200, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("modeswitch: %s: the board would not open\n", strStep);
        return;
    }

    SetDrawState();
    DrawAndPresentFrame();

    *piFrameColored = CountPresentedFramePixels();
    MeasureDestination(strStep, pbDest, iDestBytes, piDestColored, piBoxPixels);

    printf("modeswitch: %s: frame buffer holds %d of %d colored texels, destination box holds %d "
        "of %d colored pixels\n", strStep, *piFrameColored, ciWidth * ciHeight, *piDestColored,
        *piBoxPixels);

    Direct3D11Display* display = GlideSst::Current().Display();
    printf("modeswitch: %s: the display answers open %d, window %p, full screen %d\n", strStep,
        (display != nullptr) ? display->IsOpen() : 0,
        (display != nullptr) ? (void*) display->GetWindowHandle() : nullptr,
        (display != nullptr) ? display->IsFullscreen() : 0);

    grSstWinClose();
}

int RunProgramCloseStage(unsigned char* pbDest, int iDestBytes, int* piFrameColored,
                         int* piDestColored, int* piBoxPixels)
{
    *piFrameColored = -1;
    *piDestColored = 0;
    *piBoxPixels = 0;

    const char* strStep = "stage 5, the program's close of its window";

    GlideSst::SetHeadless(FXFALSE);
    if (!grSstWinOpen(0, GR_RESOLUTION_320x200, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("modeswitch: %s: the board would not open\n", strStep);
        return 0;
    }

    SetDrawState();
    DrawAndPresentFrame();

    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("modeswitch: %s: the board has no display\n", strStep);
        return 0;
    }

    HWND window = display->GetWindowHandle();
    if (window == nullptr) {
        printf("modeswitch: %s: the windowed board has no window to close\n", strStep);
        grSstWinClose();
        return 0;
    }

    PostMessageW(window, WM_CLOSE, 0, 0);
    display->PumpMessages();

    int fClosed = (display->IsOpen() == 0) ? 1 : 0;
    *piFrameColored = CountPresentedFramePixels();
    MeasureDestination(strStep, pbDest, iDestBytes, piDestColored, piBoxPixels);
    printf("modeswitch: %s: the display answers open %d, frame buffer holds %d of %d colored "
        "texels, destination box holds %d of %d colored pixels\n", strStep, display->IsOpen(),
        *piFrameColored, ciWidth * ciHeight, *piDestColored, *piBoxPixels);

    grSstWinClose();
    return fClosed;
}

}

int RunModeSwitchCheck(void)
{
    const int ciDestBytes = 2048 * 2048 * 4;
    unsigned char* pbDest = (unsigned char*) malloc((size_t) ciDestBytes);
    if (pbDest == nullptr) {
        printf("modeswitch: no memory for the destination image\n");
        return 1;
    }

    int fFailed = 0;

    grGlideInit();
    grSstSelect(0);
    gxSetResolutionMode(GX_RESOLUTION_NATIVE);

    int iFrameColored[6] = { -1, -1, -1, -1, -1, -1 };
    int iDestColored[6] = { 0, 0, 0, 0, 0, 0 };
    int iBoxPixels[6] = { 0, 0, 0, 0, 0, 0 };

    RunStage("stage 1, the first no-window open", FXTRUE, pbDest, ciDestBytes, &iFrameColored[0],
        &iDestColored[0], &iBoxPixels[0]);
    RunStage("stage 2, reopened with no mode change", FXTRUE, pbDest, ciDestBytes, &iFrameColored[1],
        &iDestColored[1], &iBoxPixels[1]);
    RunStage("stage 3, the windowed open", FXFALSE, pbDest, ciDestBytes, &iFrameColored[2],
        &iDestColored[2], &iBoxPixels[2]);

    RunStage("stage 4, the switch from a window to no window", FXTRUE, pbDest, ciDestBytes,
        &iFrameColored[3], &iDestColored[3], &iBoxPixels[3]);

    int fProgramCloseClosed = RunProgramCloseStage(pbDest, ciDestBytes, &iFrameColored[4],
        &iDestColored[4], &iBoxPixels[4]);
    RunStage("stage 6, reopened after the program closed the window", FXTRUE, pbDest, ciDestBytes,
        &iFrameColored[5], &iDestColored[5], &iBoxPixels[5]);

    grGlideShutdown();

    if (iDestColored[3] * 2 < iBoxPixels[3]) {
        printf("modeswitch FAILED: the board presented its four quadrant colors after the display "
            "went from a window to no window, and the scan-out destination the backend reports "
            "holds %d colored pixels of the %d pixel picture box - the scan-out is not painting "
            "the surface the destination read reads.\n", iDestColored[3], iBoxPixels[3]);
        fFailed = 1;
    }
    if (fProgramCloseClosed == 0) {
        printf("modeswitch FAILED: the window the board presented in was closed the way a program "
            "closes the window it runs in, and the display still answers open - the program has "
            "no way to learn its window is gone.\n");
        fFailed = 1;
    }
    if (iDestColored[5] * 2 < iBoxPixels[5]) {
        printf("modeswitch FAILED: the board reopened after the program closed its window and "
            "presented its four quadrant colors, and the scan-out destination the backend reports "
            "holds %d colored pixels of the %d pixel picture box.\n", iDestColored[5],
            iBoxPixels[5]);
        fFailed = 1;
    }

    printf("modeswitch: %s; destination box colored pixels by stage:", fFailed ? "FAILED" : "ok");
    for (int i = 0; i < 6; i++) {
        printf(" %d/%d", iDestColored[i], iBoxPixels[i]);
    }
    printf("; frame buffer colored texels by stage:");
    for (int i = 0; i < 6; i++) {
        printf(" %d/%d", iFrameColored[i], ciWidth * ciHeight);
    }
    printf("\n");

    free(pbDest);
    return fFailed;
}

#else
int RunModeSwitchCheck(void)
{
    printf("modeswitch: the scan-out destination read is a debug build feature; the check runs "
        "in the debug build\n");
    return 0;
}
#endif
