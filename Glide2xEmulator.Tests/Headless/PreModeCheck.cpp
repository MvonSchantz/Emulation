#include <stdio.h>
#include <string.h>

#include <glide.h>

#include "Direct3D11Emulation.h"
#include "glideext.h"

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;
constexpr int ciStageFrames = 5;

void PresentStageFrames(void)
{
    for (int i = 0; i < ciStageFrames; i++) {
        grBufferClear(0x00ff0000u, 0, 0);
        grBufferSwap(1);
    }
}

int ReportStage(const char* strStage)
{
    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("premode: %s: the board has no display\n", strStage);
        return -1;
    }

    const int fFullscreen = display->IsFullscreen();
    const HWND window = display->GetWindowHandle();

    LONG iLeft = 0, iTop = 0, iRight = 0, iBottom = 0;
    LONG lStyle = 0, lExStyle = 0;
    if (window != nullptr) {
        RECT bounds = {};
        if (GetWindowRect(window, &bounds)) {
            iLeft = bounds.left;
            iTop = bounds.top;
            iRight = bounds.right;
            iBottom = bounds.bottom;
        }
        lStyle = (LONG) GetWindowLongPtrW(window, GWL_STYLE);
        lExStyle = (LONG) GetWindowLongPtrW(window, GWL_EXSTYLE);
    }

    const int iVDesktop = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int iVHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    printf("premode: %s: open %d, full screen %d, window %p, rect (%ld,%ld)-(%ld,%ld) "
        "style 0x%08lx exstyle 0x%08lx, virtual screen %dx%d\n",
        strStage, display->IsOpen(), fFullscreen, (void*) window, iLeft, iTop, iRight, iBottom,
        lStyle, lExStyle, iVDesktop, iVHeight);

    return fFullscreen;
}

}

int RunPreModeCheck(void)
{
    int fFailed = 0;

    GlideSst::SetHeadless(FXFALSE);

    grGlideInit();
    grSstSelect(0);

    const FxBool bOpened = grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz,
        GR_COLORFORMAT_ARGB, GR_ORIGIN_UPPER_LEFT, 2, 1) ? FXTRUE : FXFALSE;
    if (!bOpened) {
        printf("premode: the board would not open\n");
        grGlideShutdown();
        return 1;
    }

    printf("premode: the open below is asked for as a full screen before the board opens\n");
    grSstWinClose();
    gxSetWindowMode(FXFALSE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("premode: the board would not reopen\n");
        grGlideShutdown();
        return 1;
    }
    PresentStageFrames();
    const int fStage1 = ReportStage("stage 1, the full screen asked for before the open");
    if (fStage1 != 1) {
        printf("premode FAILED: gxSetWindowMode(FXFALSE) was answered before grSstWinOpen, and "
            "the board opened on %s - the board has to open on the full screen the caller named "
            "before the open.\n", (fStage1 == 0) ? "a window" : "no display");
        fFailed = 1;
    }

    gxSetWindowMode(FXTRUE);
    PresentStageFrames();
    const int fStage2 = ReportStage("stage 2, the window asked for after the open");
    if (fStage2 != 0) {
        printf("premode FAILED: gxSetWindowMode(FXTRUE) was answered while the board was open, "
            "and the display answers full screen.\n");
        fFailed = 1;
    }

    gxSetWindowMode(FXFALSE);
    PresentStageFrames();
    const int fStage3 = ReportStage("stage 3, the full screen asked for after the open");
    if (fStage3 != 1) {
        printf("premode FAILED: gxSetWindowMode(FXFALSE) was answered while the board was open, "
            "and the display answers %s.\n", (fStage3 == 0) ? "a window" : "no display");
        fFailed = 1;
    }

    grSstWinClose();
    gxSetWindowMode(FXFALSE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("premode: the board would not reopen\n");
        grGlideShutdown();
        return 1;
    }
    PresentStageFrames();
    const int fStage4 = ReportStage("stage 4, the full screen named before a reopen");
    if (fStage4 != 1) {
        printf("premode FAILED: the board closed on the full screen, the full screen was named "
            "before the reopen, and the reopened board answers %s.\n",
            (fStage4 == 0) ? "a window" : "no display");
        fFailed = 1;
    }

    grSstWinClose();
    grGlideShutdown();

    printf("premode: %s; full screen by stage: %d %d %d %d\n", fFailed ? "FAILED" : "ok",
        fStage1, fStage2, fStage3, fStage4);
    return fFailed;
}
