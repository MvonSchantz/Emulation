#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>
#include <glideext.h>

#include "Direct3D11Emulation.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciDestMaxBytes = 3840 * 2160 * 4;

constexpr int ciGreenRed = 0, ciGreenGreen = 252, ciGreenBlue = 0;
constexpr int ciRedRed = 248, ciRedGreen = 0, ciRedBlue = 0;
constexpr int ciBlueRed = 0, ciBlueGreen = 0, ciBlueBlue = 248;
constexpr int ciColorTolerance = 8;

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
    grConstantColorValue(0x00ffffff);
}

LPARAM KeyMessageLParam(int iRepeat, int iFlags)
{
    return (LPARAM) (((LPARAM) (iFlags & 0xffff) << 16) | (LPARAM) (iRepeat & 0x7fff));
}

void SendEnterAndSwap(HWND window, UINT message, LPARAM lParam, const char* strName)
{
    if (!PostMessageW(window, message, (WPARAM) VK_RETURN, lParam)) {
        printf("alt enter: %s: the post of the key message failed: %u\n", strName, (unsigned) GetLastError());
        return;
    }
    grBufferSwap(1);
}

void PresentColorFrame(FxU32 dwColor)
{
    grBufferClear(dwColor, 0, GR_WDEPTHVALUE_FARTHEST);
    grBufferSwap(1);
}

int ReadFrameCenterColor(int* piRed, int* piGreen, int* piBlue)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT,
        FXFALSE, &info)) {
        printf("alt enter: the read lock of the presented frame refused\n");
        return 0;
    }

    const FxU16* pwLocked = (const FxU16*) info.lfbPtr;
    const int iStride = (int) (info.strideInBytes / sizeof(FxU16));
    const FxU16 wPixel = pwLocked[(size_t) (ciHeight / 2) * (size_t) iStride + (size_t) (ciWidth / 2)];
    grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);

    *piRed = ((wPixel >> 11) & 0x1f) << 3;
    *piGreen = ((wPixel >> 5) & 0x3f) << 2;
    *piBlue = (wPixel & 0x1f) << 3;
    return 1;
}

#if defined(_DEBUG)
int ReadDestinationSize(Direct3D11Display* display, unsigned char* pbDest, int* piWidth, int* piHeight)
{
    int iPitch = 0;
    if (!display->ReadScanOutPixels(pbDest, ciDestMaxBytes, piWidth, piHeight, &iPitch)) {
        printf("alt enter: the scan-out destination would not read back (the desktop mode is bigger "
            "than the check reads, or the read refused)\n");
        return 0;
    }
    return 1;
}
#endif

int ColorClose(int iRed, int iGreen, int iBlue, int iWantedRed, int iWantedGreen, int iWantedBlue)
{
    const int fRed = (iRed > iWantedRed - ciColorTolerance) && (iRed < iWantedRed + ciColorTolerance);
    const int fGreen = (iGreen > iWantedGreen - ciColorTolerance) && (iGreen < iWantedGreen + ciColorTolerance);
    const int fBlue = (iBlue > iWantedBlue - ciColorTolerance) && (iBlue < iWantedBlue + ciColorTolerance);
    return (fRed && fGreen && fBlue) ? 1 : 0;
}

void ClientArea(HWND window, int* piWidth, int* piHeight)
{
    RECT client = {};
    *piWidth = 0;
    *piHeight = 0;
    if (window != nullptr && GetClientRect(window, &client)) {
        *piWidth = (int) (client.right - client.left);
        *piHeight = (int) (client.bottom - client.top);
    }
}

int RunStage(Direct3D11Display* display, unsigned char* pbDest, FxU32 dwClearColor,
    int iWantedRed, int iWantedGreen, int iWantedBlue, int fWantFullscreen, int iClientWidth,
    int iClientHeight, int iWindowedDestWidth, int iWindowedDestHeight, const char* strName)
{
    PresentColorFrame(dwClearColor);

    int fFailed = 0;
    int iRed = 0;
    int iGreen = 0;
    int iBlue = 0;
    if (ReadFrameCenterColor(&iRed, &iGreen, &iBlue) &&
        !ColorClose(iRed, iGreen, iBlue, iWantedRed, iWantedGreen, iWantedBlue)) {
        printf("alt enter FAILED: the %s frame's clear read back as rgb(%d,%d,%d), not the rgb(%d,%d,%d) "
            "it was cleared to\n", strName, iRed, iGreen, iBlue, iWantedRed, iWantedGreen, iWantedBlue);
        fFailed = 1;
    }

    const int fFullscreen = display->IsFullscreen();
    if (fFullscreen != fWantFullscreen) {
        printf("alt enter FAILED: the %s stage reports full screen=%d, wanted %d\n", strName,
            fFullscreen, fWantFullscreen);
        fFailed = 1;
    }

#if defined(_DEBUG)
    int iDestWidth = 0;
    int iDestHeight = 0;
    if (!ReadDestinationSize(display, pbDest, &iDestWidth, &iDestHeight)) {
        return 1;
    }
    printf("alt enter: %s, full screen=%d, frame center rgb(%d,%d,%d), destination %dx%d\n", strName,
        fFullscreen, iRed, iGreen, iBlue, iDestWidth, iDestHeight);
    if (fWantFullscreen == 0) {
        if (iDestWidth != iClientWidth || iDestHeight != iClientHeight) {
            printf("alt enter FAILED: the %s destination is %dx%d, not the %dx%d client area\n", strName,
                iDestWidth, iDestHeight, iClientWidth, iClientHeight);
            fFailed = 1;
        }
    }
    else if (iDestWidth <= iWindowedDestWidth && iDestHeight <= iWindowedDestHeight) {
        printf("alt enter FAILED: the %s destination is %dx%d, which is no bigger than the window's %dx%d\n",
            strName, iDestWidth, iDestHeight, iWindowedDestWidth, iWindowedDestHeight);
        fFailed = 1;
    }
#else
    printf("alt enter: %s, full screen=%d, frame center rgb(%d,%d,%d)\n", strName, fFullscreen,
        iRed, iGreen, iBlue);
#endif

    return fFailed;
}

}

int RunAltEnterCheck(void)
{
    unsigned char* pbDest = (unsigned char*) malloc((size_t) ciDestMaxBytes);
    if (pbDest == nullptr) {
        printf("alt enter: no memory for the destination image\n");
        return 1;
    }

    GlideSst::SetHeadless(FXFALSE);

    printf("alt enter: opening the board windowed, on a real window\n");
    grGlideInit();

    GrHwConfiguration tConfig = {};
    if (!grSstQueryHardware(&tConfig)) {
        printf("alt enter: the board query answered nothing\n");
        free(pbDest);
        return 1;
    }

    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("alt enter: the board would not open on a window\n");
        free(pbDest);
        return 1;
    }

    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("alt enter: the board opened with no display\n");
        grSstWinClose();
        grGlideShutdown();
        free(pbDest);
        return 1;
    }

    HWND window = display->GetWindowHandle();
    if (window == nullptr) {
        printf("alt enter: the display has no window to post the key to\n");
        grSstWinClose();
        grGlideShutdown();
        free(pbDest);
        return 1;
    }

    SetDrawState();

    int fFailed = 0;
    int iClientWidth = 0;
    int iClientHeight = 0;
    ClientArea(window, &iClientWidth, &iClientHeight);
    printf("alt enter: opened windowed, full screen=%d, client area %dx%d\n", display->IsFullscreen(),
        iClientWidth, iClientHeight);
    if (display->IsFullscreen() != 0) {
        printf("alt enter FAILED: the board opened full screen, so the switch has nothing to switch to\n");
        fFailed = 1;
    }

    fFailed |= RunStage(display, pbDest, 0x0000ff00, ciGreenRed, ciGreenGreen, ciGreenBlue, 0,
        iClientWidth, iClientHeight, 0, 0, "opened");
    int iWindowedDestWidth = iClientWidth;
    int iWindowedDestHeight = iClientHeight;

    SendEnterAndSwap(window, WM_KEYDOWN, KeyMessageLParam(1, 0), "plain Enter");
    if (display->IsFullscreen() != 0) {
        printf("alt enter FAILED: the plain Enter switched the mode, so the handler reads any Enter as Alt-Enter\n");
        fFailed = 1;
    }

    SendEnterAndSwap(window, WM_SYSKEYDOWN, KeyMessageLParam(1, KF_MENUMODE), "menu bar Enter");
    if (display->IsFullscreen() != 0) {
        printf("alt enter FAILED: the F10 menu bar's Enter switched the mode, so the handler reads the "
            "menu mode's system key as Alt-Enter\n");
        fFailed = 1;
    }

    printf("alt enter: posting Alt-Enter as a system key, taking the display's full screen\n");
    SendEnterAndSwap(window, WM_SYSKEYDOWN, KeyMessageLParam(1, KF_ALTDOWN), "Alt-Enter");
    fFailed |= RunStage(display, pbDest, 0x00ff0000, ciRedRed, ciRedGreen, ciRedBlue, 1,
        iClientWidth, iClientHeight, iWindowedDestWidth, iWindowedDestHeight, "full screen");

    printf("alt enter: posting Alt-Enter again, back to the window\n");
    SendEnterAndSwap(window, WM_SYSKEYDOWN, KeyMessageLParam(1, KF_ALTDOWN), "Alt-Enter back");
    fFailed |= RunStage(display, pbDest, 0x000000ff, ciBlueRed, ciBlueGreen, ciBlueBlue, 0,
        iClientWidth, iClientHeight, iWindowedDestWidth, iWindowedDestHeight, "windowed again");

    grSstWinClose();
    grGlideShutdown();
    free(pbDest);

    printf("alt enter: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
