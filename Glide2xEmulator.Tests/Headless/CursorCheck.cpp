#include <stdio.h>
#include <string.h>

#include <glide.h>
#include <glideext.h>

#include "Direct3D11Emulation.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciStageFrames = 5;

constexpr FxU32 ciClearColor = 0x0000ff00;

int CursorIsVisible(int* piVisible)
{
    CURSORINFO info = {};
    info.cbSize = sizeof(info);
    if (!GetCursorInfo(&info)) {
        printf("cursor: the cursor state query refused: %u\n", (unsigned) GetLastError());
        return 0;
    }

    *piVisible = (info.hCursor != nullptr) ? 1 : 0;
    return 1;
}

int WindowClientCenter(HWND window, POINT* ptCenter)
{
    RECT client = {};
    if (window == nullptr || !GetClientRect(window, &client)) {
        printf("cursor: the window's client area would not read\n");
        return 0;
    }

    ptCenter->x = (client.left + client.right) / 2;
    ptCenter->y = (client.top + client.bottom) / 2;
    ClientToScreen(window, ptCenter);
    return 1;
}

int FindPointOutsideWindow(HWND window, POINT* ptOut)
{
    RECT bounds = {};
    if (window == nullptr || !GetWindowRect(window, &bounds)) {
        printf("cursor: the window's frame would not read\n");
        return 0;
    }

    const int iLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int iTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int iWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int iHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (iLeft == 0 && iWidth == 0) {
        printf("cursor: the virtual screen would not measure\n");
        return 0;
    }

    const int rgx[4] = { iLeft + 2, iLeft + iWidth - 3, iLeft + iWidth - 3, iLeft + 2 };
    const int rgy[4] = { iTop + 2, iTop + 2, iTop + iHeight - 3, iTop + iHeight - 3 };
    for (int i = 0; i < 4; i++) {
        POINT pt = { rgx[i], rgy[i] };
        if (!PtInRect(&bounds, pt)) {
            *ptOut = pt;
            return 1;
        }
    }

    return 0;
}

void PresentFrames(int iFrames)
{
    for (int i = 0; i < iFrames; i++) {
        grBufferClear(ciClearColor, 0, GR_WDEPTHVALUE_FARTHEST);
        grBufferSwap(1);
    }
}

int RunStage(const char* strName, int iPointerX, int iPointerY, int fWantVisible)
{
    if (!SetCursorPos(iPointerX, iPointerY)) {
        printf("cursor FAILED: the %s stage could not place the pointer at %d,%d: %u\n", strName,
            iPointerX, iPointerY, (unsigned) GetLastError());
        return 1;
    }

    PresentFrames(ciStageFrames);

    int fVisible = 0;
    if (!CursorIsVisible(&fVisible)) {
        return 1;
    }

    printf("cursor: %s, pointer at %d,%d, cursor %s\n", strName, iPointerX, iPointerY,
        fVisible ? "visible" : "hidden");
    if (fVisible != fWantVisible) {
        printf("cursor FAILED: the %s stage shows the pointer %s, the rule wants it %s\n", strName,
            fVisible ? "visible" : "hidden", fWantVisible ? "visible" : "hidden");
        return 1;
    }

    return 0;
}

}

int RunCursorCheck(void)
{
    POINT ptStart = {};
    if (!GetCursorPos(&ptStart)) {
        printf("cursor: the pointer's own position would not read: %u\n", (unsigned) GetLastError());
        return 1;
    }

    printf("cursor: the check moves the pointer for its stages and puts back the position it found "
        "(%d,%d)\n", ptStart.x, ptStart.y);

    GlideSst::SetHeadless(FXFALSE);

    printf("cursor: opening the board windowed, on a real window\n");
    grGlideInit();

    GrHwConfiguration tConfig = {};
    if (!grSstQueryHardware(&tConfig)) {
        printf("cursor: the board query answered nothing\n");
        return 1;
    }

    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("cursor: the board would not open on a window\n");
        grGlideShutdown();
        return 1;
    }

    Direct3D11Display* display = GlideSst::Current().Display();
    if (display == nullptr) {
        printf("cursor: the board opened with no display\n");
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    HWND window = display->GetWindowHandle();
    if (window == nullptr) {
        printf("cursor: the display has no window\n");
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    int fFailed = 0;
    POINT ptWindowed = {};
    if (!WindowClientCenter(window, &ptWindowed)) {
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    PresentFrames(1);
    fFailed |= RunStage("windowed, pointer inside the window", ptWindowed.x, ptWindowed.y, 1);

    POINT ptOutsideWindowed = {};
    if (FindPointOutsideWindow(window, &ptOutsideWindowed)) {
        fFailed |= RunStage("windowed, pointer outside the window", ptOutsideWindowed.x,
            ptOutsideWindowed.y, 1);
    }

    printf("cursor: taking the display's full screen\n");
    gxSetWindowMode(FXFALSE);
    PresentFrames(ciStageFrames);

    POINT ptFull = {};
    if (!WindowClientCenter(window, &ptFull)) {
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    fFailed |= RunStage("full screen, pointer over the full screen window", ptFull.x, ptFull.y, 0);

    POINT ptOutsideFull = {};
    if (FindPointOutsideWindow(window, &ptOutsideFull)) {
        fFailed |= RunStage("full screen, pointer outside the full screen window", ptOutsideFull.x,
            ptOutsideFull.y, 1);
    }
    else {
        printf("cursor: full screen, pointer outside the full screen window: SKIPPED, the full screen "
            "window covers the whole virtual screen, so the pointer has no point outside it to travel "
            "to (a machine with one display)\n");
    }

    printf("cursor: back to the window\n");
    gxSetWindowMode(FXTRUE);
    PresentFrames(ciStageFrames);

    POINT ptWindowedAgain = {};
    if (!WindowClientCenter(window, &ptWindowedAgain)) {
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    fFailed |= RunStage("windowed again, pointer inside the window", ptWindowedAgain.x,
        ptWindowedAgain.y, 1);

    printf("cursor: taking the display's full screen again, to close the board on the hidden pointer\n");
    gxSetWindowMode(FXFALSE);
    PresentFrames(ciStageFrames);

    POINT ptFullAgain = {};
    if (!WindowClientCenter(window, &ptFullAgain)) {
        grSstWinClose();
        grGlideShutdown();
        return 1;
    }

    fFailed |= RunStage("full screen again, pointer over the full screen window", ptFullAgain.x,
        ptFullAgain.y, 0);

    grSstWinClose();
    grGlideShutdown();

    int fVisibleAfterClose = 0;
    if (CursorIsVisible(&fVisibleAfterClose)) {
        printf("cursor: after the close on the hidden pointer, cursor %s\n",
            fVisibleAfterClose ? "visible" : "hidden");
        if (fVisibleAfterClose == 0) {
            printf("cursor FAILED: the board closed while the pointer was hidden over its full screen "
                "window and left it hidden, so the machine is left with no pointer\n");
            fFailed = 1;
        }
    }
    else {
        fFailed = 1;
    }

    if (SetCursorPos(ptStart.x, ptStart.y)) {
        int fVisible = 0;
        if (CursorIsVisible(&fVisible) && fVisible == 0) {
            printf("cursor FAILED: the check left the pointer hidden at the position it started from "
                "(%d,%d)\n", ptStart.x, ptStart.y);
            fFailed = 1;
        }
    }
    else {
        printf("cursor FAILED: the check could not put the pointer back at %d,%d: %u\n", ptStart.x,
            ptStart.y, (unsigned) GetLastError());
        fFailed = 1;
    }

    printf("cursor: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
