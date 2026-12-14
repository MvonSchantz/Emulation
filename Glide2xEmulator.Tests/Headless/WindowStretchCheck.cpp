#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cwchar>

#include <glide.h>

#include "Direct3D11Emulation.h"
#include "glideext.h"

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 320;
constexpr int ciHeight = 200;

constexpr int ciWideClientWidth = 800;
constexpr int ciWideClientHeight = 450;

constexpr int ciSmallClientWidth = 400;
constexpr int ciSmallClientHeight = 200;

const wchar_t* const ciCaptureFolder = L"d:\\Decompilation\\Emulation\\_output\\";

unsigned char* CaptureWindow(HWND window, int* piWindowWidth, int* piWindowHeight, int* piPitch,
    int* piClientLeft, int* piClientTop, int* piClientWidth, int* piClientHeight)
{
    RECT windowRect = {};
    RECT clientRect = {};
    if (window == nullptr || !GetWindowRect(window, &windowRect) || !GetClientRect(window, &clientRect)) {
        return nullptr;
    }

    const int iWindowWidth = (int) (windowRect.right - windowRect.left);
    const int iWindowHeight = (int) (windowRect.bottom - windowRect.top);
    if (iWindowWidth <= 0 || iWindowHeight <= 0) {
        return nullptr;
    }

    POINT clientOrigin = { 0, 0 };
    ClientToScreen(window, &clientOrigin);

    const int iPitch = (int) (((UINT) iWindowWidth * 4 + 3) & ~3u);
    unsigned char* pbPixels = (unsigned char*) malloc((size_t) iPitch * (size_t) iWindowHeight);
    if (pbPixels == nullptr) {
        return nullptr;
    }

    BITMAPINFO info;
    memset(&info, 0, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = (LONG) iWindowWidth;
    info.bmiHeader.biHeight = -(LONG) iWindowHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    int fCaptured = 0;
    HDC screen = GetDC(nullptr);
    HDC surface = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, iWindowWidth, iWindowHeight);
    if (bitmap != nullptr) {
        HBITMAP pOldBitmap = (HBITMAP) SelectObject(surface, bitmap);

        if (PrintWindow(window, surface, 0x2 ) != 0) {
            fCaptured = 1;
        }
        if (fCaptured == 0) {
            HDC windowDc = GetDC(window);
            if (BitBlt(surface, 0, 0, iWindowWidth, iWindowHeight, windowDc, 0, 0, SRCCOPY) != 0) {
                fCaptured = 1;
            }
            ReleaseDC(window, windowDc);
        }

        if (fCaptured != 0 && GetDIBits(surface, bitmap, 0, (UINT) iWindowHeight, pbPixels, &info,
            DIB_RGB_COLORS) != 0) {
            fCaptured = 1;
        }

        SelectObject(surface, pOldBitmap);
        DeleteObject(bitmap);
    }
    DeleteDC(surface);
    ReleaseDC(nullptr, screen);

    if (fCaptured == 0) {
        free(pbPixels);
        return nullptr;
    }

    *piWindowWidth = iWindowWidth;
    *piWindowHeight = iWindowHeight;
    *piPitch = iPitch;
    *piClientLeft = (int) clientOrigin.x - (int) windowRect.left;
    *piClientTop = (int) clientOrigin.y - (int) windowRect.top;
    *piClientWidth = (int) (clientRect.right - clientRect.left);
    *piClientHeight = (int) (clientRect.bottom - clientRect.top);
    return pbPixels;
}

void WriteCaptureBmp(const wchar_t* strPath, const unsigned char* pbPixels, int iWidth, int iHeight,
    int iPitch)
{
    const int iRowBytes = iWidth * 3;
    const int iRowPitch = (iRowBytes + 3) & ~3;
    const UINT dwBitsSize = (UINT) iRowPitch * (UINT) iHeight;

    BITMAPFILEHEADER fileHeader;
    memset(&fileHeader, 0, sizeof(fileHeader));
    fileHeader.bfType = 0x4d42;
    fileHeader.bfOffBits = (DWORD) (sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER));
    fileHeader.bfSize = (DWORD) fileHeader.bfOffBits + dwBitsSize;

    BITMAPINFOHEADER infoHeader;
    memset(&infoHeader, 0, sizeof(infoHeader));
    infoHeader.biSize = sizeof(BITMAPINFOHEADER);
    infoHeader.biWidth = (LONG) iWidth;
    infoHeader.biHeight = (LONG) iHeight;
    infoHeader.biPlanes = 1;
    infoHeader.biBitCount = 24;
    infoHeader.biCompression = BI_RGB;

    unsigned char* pbRows = (unsigned char*) malloc((size_t) iRowPitch * (size_t) iHeight);
    FILE* pFile = nullptr;
    if (pbRows != nullptr && _wfopen_s(&pFile, strPath, L"wb") == 0 && pFile != nullptr) {
        for (int y = 0; y < iHeight; y++) {
            const unsigned char* pbSource = pbPixels + (size_t) (iHeight - 1 - y) * (size_t) iPitch;
            unsigned char* pbRow = pbRows + (size_t) y * (size_t) iRowPitch;
            memcpy(pbRow, pbSource, (size_t) iRowBytes);
            memset(pbRow + iRowBytes, 0, (size_t) (iRowPitch - iRowBytes));
        }
        fwrite(&fileHeader, sizeof(fileHeader), 1, pFile);
        fwrite(&infoHeader, sizeof(infoHeader), 1, pFile);
        fwrite(pbRows, (size_t) iRowPitch * (size_t) iHeight, 1, pFile);
        fclose(pFile);
    }
    free(pbRows);
}

void SetClientSize(HWND window, int iWidth, int iHeight)
{
    RECT windowRect = {};
    RECT clientRect = {};
    if (!GetWindowRect(window, &windowRect) || !GetClientRect(window, &clientRect)) {
        return;
    }

    const int iFrameWidth = (int) ((windowRect.right - windowRect.left) - (clientRect.right - clientRect.left));
    const int iFrameHeight = (int) ((windowRect.bottom - windowRect.top) - (clientRect.bottom - clientRect.top));
    SetWindowPos(window, nullptr, (int) windowRect.left, (int) windowRect.top, iWidth + iFrameWidth,
        iHeight + iFrameHeight, SWP_NOZORDER | SWP_NOACTIVATE);
}

int IsColoredPixel(const unsigned char* pbPixel)
{
    return (pbPixel[0] != 0 || pbPixel[1] != 0 || pbPixel[2] != 0) ? 1 : 0;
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

void DrawFourQuadrants(void)
{
    grBufferClear(0x00000000u, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuadrant(0, 0, ciWidth / 2, ciHeight / 2, 0x000000ffu);
    DrawQuadrant(ciWidth / 2, 0, ciWidth, ciHeight / 2, 0x0000ff00u);
    DrawQuadrant(0, ciHeight / 2, ciWidth / 2, ciHeight, 0x00ff0000u);
    DrawQuadrant(ciWidth / 2, ciHeight / 2, ciWidth, ciHeight, 0x00ffffffu);
}

int MeasureWindowPicture(HWND window, const char* strName, int fTransition)
{
    int iWindowWidth = 0;
    int iWindowHeight = 0;
    int iPitch = 0;
    int iClientLeft = 0;
    int iClientTop = 0;
    int iClientWidth = 0;
    int iClientHeight = 0;
    unsigned char* pbPixels = CaptureWindow(window, &iWindowWidth, &iWindowHeight, &iPitch,
        &iClientLeft, &iClientTop, &iClientWidth, &iClientHeight);
    if (pbPixels == nullptr) {
        printf("stretch: %s - the window gave no pixels to measure\n", strName);
        return -1;
    }

    wchar_t strPath[512] = {};
    swprintf_s(strPath, L"%sglide_window_%hs_%dx%d.bmp", ciCaptureFolder, strName, iClientWidth,
        iClientHeight);
    WriteCaptureBmp(strPath, pbPixels, iWindowWidth, iWindowHeight, iPitch);

    const unsigned char* pbClient = pbPixels + (size_t) iClientTop * (size_t) iPitch
        + (size_t) iClientLeft * 4;

    int iLeft = -1;
    int iRight = -1;
    const int iMiddleRow = iClientHeight / 2;
    for (int x = 0; x < iClientWidth; x++) {
        if (IsColoredPixel(pbClient + (size_t) iMiddleRow * (size_t) iPitch + (size_t) x * 4)) {
            if (iLeft < 0) {
                iLeft = x;
            }
            iRight = x;
        }
    }
    int iTop = -1;
    int iBottom = -1;
    const int iMiddleColumn = iClientWidth / 2;
    for (int y = 0; y < iClientHeight; y++) {
        if (IsColoredPixel(pbClient + (size_t) y * (size_t) iPitch + (size_t) iMiddleColumn * 4)) {
            if (iTop < 0) {
                iTop = y;
            }
            iBottom = y;
        }
    }

    if (iLeft < 0 || iTop < 0) {
        printf("stretch: %s FAILED - the client area of the capture at %dx%d holds no color; "
            "the capture wrote %ls\n", strName, iClientWidth, iClientHeight, strPath);
        free(pbPixels);
        return -1;
    }

    const int iPictureWidth = iRight - iLeft + 1;
    const int iPictureHeight = iBottom - iTop + 1;
    const int iLeftMargin = iLeft;
    const int iRightMargin = iClientWidth - 1 - iRight;
    const int iTopMargin = iTop;
    const int iBottomMargin = iClientHeight - 1 - iBottom;
    const int fFillsClient = (iPictureWidth == iClientWidth && iPictureHeight == iClientHeight) ? 1 : 0;
    printf("stretch: %s - client %dx%d ratio %.4f, picture %dx%d at (%d,%d) ratio %.4f; 4:3 is %.4f\n",
        strName, iClientWidth, iClientHeight, (double) iClientWidth / (double) iClientHeight,
        iPictureWidth, iPictureHeight, iLeft, iTop,
        (double) iPictureWidth / (double) iPictureHeight, 4.0 / 3.0);
    printf("stretch: %s - margins left %d right %d top %d bottom %d\n", strName, iLeftMargin,
        iRightMargin, iTopMargin, iBottomMargin);
    printf("stretch: %s - capture written to %ls\n", strName, strPath);
    free(pbPixels);

    const int iSlack = 8;
    const char* strFail = (fTransition != 0) ? "stretch: transition note -" : "stretch FAILED:";
    const int fRatioIs43 = ((iPictureWidth * 3 - iPictureHeight * 4) <= iSlack
        && (iPictureHeight * 4 - iPictureWidth * 3) <= iSlack) ? 1 : 0;
    if (fRatioIs43 == 0) {
        printf("%s the window shows a %dx%d picture, ratio %.4f, where the screen wants "
            "4:3 (%.4f)%s\n", strFail, iPictureWidth, iPictureHeight,
            (double) iPictureWidth / (double) iPictureHeight, 4.0 / 3.0,
            fFillsClient != 0 ? " - the picture fills the client area, so the frame is stretched to "
            "the window's own shape" : " - the picture is clipped to the client area, so the window "
            "shows part of it and the rest of the client area holds nothing");
        return 0;
    }

    const int iCenterSlack = 2;
    if ((iLeftMargin - iRightMargin) > iCenterSlack || (iRightMargin - iLeftMargin) > iCenterSlack
        || (iTopMargin - iBottomMargin) > iCenterSlack || (iBottomMargin - iTopMargin) > iCenterSlack) {
        printf("%s the %dx%d picture sits at (%d,%d) in the %dx%d client area, leaving "
            "%d at its left, %d at its right, %d above it and %d below it - the picture is not "
            "centered in the window\n", strFail, iPictureWidth, iPictureHeight, iLeft, iTop, iClientWidth,
            iClientHeight, iLeftMargin, iRightMargin, iTopMargin, iBottomMargin);
        return 0;
    }

    return 1;
}

}

int RunWindowStretchCheck(void)
{
    GlideSst::SetHeadless(FXFALSE);

    grGlideInit();
    grSstSelect(0);
    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_320x200, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("stretch: the board would not open on a window\n");
        grGlideShutdown();
        return 1;
    }

    Direct3D11Display* display = GlideSst::Current().Display();
    HWND window = (display != nullptr) ? display->GetWindowHandle() : nullptr;
    if (window == nullptr) {
        printf("stretch: the board opened with no window to measure\n");
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    SetDrawState();

    DrawFourQuadrants();
    grBufferSwap(1);

    int fFailed = 0;
    int iMeasure = MeasureWindowPicture(window, "opened window", 0);
    if (iMeasure <= 0) {
        fFailed = 1;
    }

    SetClientSize(window, ciWideClientWidth, ciWideClientHeight);

    MeasureWindowPicture(window, "wide window, mid-resize", 1);

    DrawFourQuadrants();
    grBufferSwap(1);
    DrawFourQuadrants();
    grBufferSwap(1);

    iMeasure = MeasureWindowPicture(window, "wide window", 0);
    if (iMeasure <= 0) {
        fFailed = 1;
    }

    SetClientSize(window, ciSmallClientWidth, ciSmallClientHeight);

    MeasureWindowPicture(window, "small window, mid-resize", 1);

    DrawFourQuadrants();
    grBufferSwap(1);
    DrawFourQuadrants();
    grBufferSwap(1);

    iMeasure = MeasureWindowPicture(window, "small window", 0);
    if (iMeasure <= 0) {
        fFailed = 1;
    }

    grSstWinClose();
    grGlideShutdown();

    printf("stretch: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
