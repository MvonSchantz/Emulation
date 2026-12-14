#include <stdio.h>

#include <glide.h>

#include "glideext.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr FxU32 ciClearColor = 0x00ff00;
FxU16 rgwFrame[ciWidth * ciHeight];

void DrawOpenStateTriangle()
{
    GrVertex rgMark[3];

    rgMark[0].x = 100.0f;
    rgMark[0].y = 100.0f;
    rgMark[1].x = 540.0f;
    rgMark[1].y = 100.0f;
    rgMark[2].x = 320.0f;
    rgMark[2].y = 380.0f;
    for (int iCorner = 0; iCorner < 3; iCorner++) {
        rgMark[iCorner].z = 0.0f;
        rgMark[iCorner].r = 255.0f;
        rgMark[iCorner].g = 255.0f;
        rgMark[iCorner].b = 255.0f;
        rgMark[iCorner].a = 255.0f;
        rgMark[iCorner].oow = 1.0f;
        rgMark[iCorner].tmuvtx[0].sow = 0.0f;
        rgMark[iCorner].tmuvtx[0].tow = 0.0f;
        rgMark[iCorner].tmuvtx[0].oow = 1.0f;
    }

    grDrawTriangle(&rgMark[0], &rgMark[1], &rgMark[2]);
}

void CountColor(const char* strName, int iFirstX, int iFirstY, int iLastX, int iLastY,
    FxU16 wReference, int* piSame, int* piOther)
{
    int iCountSame = 0, iCountOther = 0;

    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("defaults %s: the render buffer read refused\n", strName);
        *piSame = -1;
        *piOther = -1;
        return;
    }

    for (int iY = iFirstY; iY <= iLastY; iY++) {
        for (int iX = iFirstX; iX <= iLastX; iX++) {
            if (rgwFrame[iY * ciWidth + iX] == wReference) {
                iCountSame++;
            } else {
                iCountOther++;
            }
        }
    }

    *piSame = iCountSame;
    *piOther = iCountOther;
}

int RunSequence(void)
{
    int fFailed = 0;
    int iSame = 0, iOther = 0;

    grBufferClear(ciClearColor, 0, GR_WDEPTHVALUE_FARTHEST);
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("defaults clear: the render buffer read refused\n");
        return 1;
    }
    const FxU16 wClear = rgwFrame[0];
    const int ciClearedPixels = ciWidth * ciHeight;
    CountColor("clear", 0, 0, ciWidth - 1, ciHeight - 1, wClear, &iSame, &iOther);
    const int fClearGood = (wClear != 0 && iSame == ciClearedPixels && iOther == 0);
    printf("defaults clear: cleared pixel %04x, same %d of %d, other %d - %s\n", wClear, iSame,
        ciClearedPixels, iOther, (fClearGood != 0) ? "ok" : "WRONG");
    if (!fClearGood) {
        fFailed = 1;
    }

    DrawOpenStateTriangle();
    int iInsideSame = 0, iInsideOther = 0;
    CountColor("draw inside", 150, 120, 480, 350, wClear, &iInsideSame, &iInsideOther);
    int iOutsideSame = 0, iOutsideOther = 0;
    CountColor("draw outside", 0, 0, ciWidth - 1, 20, wClear, &iOutsideSame, &iOutsideOther);
    const int ciInsidePixels = (480 - 150 + 1) * (350 - 120 + 1);
    const int ciOutsidePixels = ciWidth * 21;
    const int fDrawGood = (iInsideOther > ciInsidePixels / 2 && iOutsideSame == ciOutsidePixels);
    printf("defaults draw: inside cleared-color %d drawn %d of %d; outside cleared-color %d of %d"
        " - %s\n", iInsideSame, iInsideOther, ciInsidePixels, iOutsideSame, ciOutsidePixels,
        (fDrawGood != 0) ? "ok" : "WRONG");
    if (!fDrawGood) {
        fFailed = 1;
    }

    return fFailed;
}

}

int RunDefaultsCheck(void)
{
    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);

    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("defaults: the native board would not open\n");
        return 1;
    }

    int fFailed = RunSequence();

    grSstWinClose();
    grGlideShutdown();

    printf("defaults: %s\n", (fFailed != 0) ? "FAILED"
        : "ok, the board's open defaults let the clear and the drawing write the color plane");
    return fFailed;
}
