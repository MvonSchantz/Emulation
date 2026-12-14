#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cwchar>

#include <glide.h>
#include <glideext.h>

#include "Direct3D11Emulation.h"

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;
constexpr int ciFrames = 3;

const wchar_t* const ciDefaultCaption = L"3Dfx Glide board";
const wchar_t* const ciCaptionBeforeOpen = L"WindowTitleCheck - named before the open";
const wchar_t* const ciCaptionWhileOpen = L"WindowTitleCheck - named while the window is open";
const wchar_t* const ciCaptionForReopen = L"WindowTitleCheck - kept through the close";

constexpr int ciCaptionBufferChars = 512;

void BuildLongCaption(wchar_t* rgwCaption, size_t cChars)
{
    for (size_t i = 0; i < cChars; i++) {
        rgwCaption[i] = L'A';
    }
    rgwCaption[cChars] = L'\0';
}

int ReadWindowCaption(wchar_t* rgwCaption, int iCaptionBufferChars)
{
    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("title: the board has no display, so it has no window to read\n");
        return 0;
    }

    HWND window = display->GetWindowHandle();
    if (window == nullptr) {
        printf("title: the board's display has no window, so there is no caption to read\n");
        return 0;
    }

    int cRead = (int) GetWindowTextW(window, rgwCaption, iCaptionBufferChars);
    if (cRead < 0 || cRead >= iCaptionBufferChars) {
        printf("title: the window answered no caption of the buffer's length\n");
        return 0;
    }
    return cRead;
}

int CheckCaption(const char* strStep, const wchar_t* strExpected)
{
    wchar_t rgwCaption[ciCaptionBufferChars];
    int cRead = ReadWindowCaption(rgwCaption, ciCaptionBufferChars);
    if (cRead == 0) {
        printf("title: %s FAILED: no caption read\n", strStep);
        return 1;
    }

    if (wcscmp(rgwCaption, strExpected) != 0) {
        printf("title: %s FAILED: the window shows `%ls` (%d), expected `%ls` (%d)\n", strStep,
            rgwCaption, cRead, strExpected, (int) wcslen(strExpected));
        return 1;
    }

    printf("title: %s ok, the window shows `%ls`\n", strStep, rgwCaption);
    return 0;
}

void RunFrames(void)
{
    for (int iFrame = 0; iFrame < ciFrames; iFrame++) {
        grBufferClear(0x00204060, 0, GR_WDEPTHVALUE_FARTHEST);
        grBufferSwap(1);
    }
}

int OpenBoard(void)
{
    return grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1) != FXFALSE;
}

}

int RunWindowTitleCheck(void)
{
    GlideSst::SetHeadless(FXFALSE);

    int fFailed = 0;

    grGlideInit();

    GrHwConfiguration tConfig = {};
    if (!grSstQueryHardware(&tConfig)) {
        printf("title: the board query answered nothing\n");
        grGlideShutdown();
        return 1;
    }

    grSstSelect(0);

    gxSetWindowTitle(ciCaptionBeforeOpen);
    if (!OpenBoard()) {
        printf("title: the board would not open on a window\n");
        grGlideShutdown();
        return 1;
    }
    printf("title: the board opened at %dx%d\n", ciWidth, ciHeight);
    RunFrames();
    fFailed |= CheckCaption("the caption named before the open", ciCaptionBeforeOpen);

    gxSetWindowTitle(ciCaptionWhileOpen);
    RunFrames();
    fFailed |= CheckCaption("the caption named while the window is open", ciCaptionWhileOpen);

    gxSetWindowTitle(nullptr);
    RunFrames();
    fFailed |= CheckCaption("the layer's own caption from a NULL caption", ciDefaultCaption);

    gxSetWindowTitle(L"");
    RunFrames();
    fFailed |= CheckCaption("the layer's own caption from an empty caption", ciDefaultCaption);

    wchar_t rgwLongCaption[512];
    BuildLongCaption(rgwLongCaption, (size_t) (ciCaptionBufferChars - 1));
    gxSetWindowTitle(rgwLongCaption);
    RunFrames();
    wchar_t rgwCutCaption[GlideSst::ciWindowTitleMaxChars + 1];
    BuildLongCaption(rgwCutCaption, (size_t) GlideSst::ciWindowTitleMaxChars);
    fFailed |= CheckCaption("a caption longer than the board keeps, cut to the length it keeps",
        rgwCutCaption);

    gxSetWindowTitle(ciCaptionForReopen);
    grSstWinClose();
    if (!OpenBoard()) {
        printf("title: the board would not reopen on a window\n");
        grGlideShutdown();
        return 1;
    }
    RunFrames();
    fFailed |= CheckCaption("the caption kept through the close and the reopen", ciCaptionForReopen);

    grSstWinClose();
    grGlideShutdown();

    printf("title: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
