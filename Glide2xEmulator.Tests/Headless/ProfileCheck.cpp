#include <stdio.h>
#include <string.h>

#include <glide.h>
#include <glideext.h>

#include "HeadlessChecks.h"

#if defined(PERFORMANCE_TEST)

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciFrames = 40;

constexpr int ciCheckLineFrames = 10;

constexpr int ciClearClipMinX = 160;
constexpr int ciClearClipMinY = 120;
constexpr int ciClearClipMaxX = 480;
constexpr int ciClearClipMaxY = 360;
constexpr double cifClearPixelsPerFrame = 640.0 * 480.0
	+ (double) ((ciClearClipMaxX - ciClearClipMinX) * (ciClearClipMaxY - ciClearClipMinY));

constexpr double cifClearMsPerMegapixelCeiling = 1.0;

const char* const strProfileFile = "profile_headless.txt";

const char* const strExitHookFile = "profile_exit_hook.txt";
constexpr int ciExitHookFrames = 12;

struct FrameLine
{
    char strClock[32];
    unsigned long long qwFrame;
    double fWallMs;
    double fLayerMs;
    double fGameMs;
    double fGpuDrawMs;
    double fGpuScanOutMs;
    unsigned long long qwGpuFrame;
    double fTriangles;
    double fProfileCalls;
};

struct ZoneLine
{
    char strName[64];
    double fInclusiveMsPerFrame;
    double fSelfMsPerFrame;
};

struct CheckLine
{
    unsigned long long qwFrame;
    double fWindowFrames;
    double fOfFrames;
    double fZoneStackMax;
    double fUnmatchedLeaves;
    double fEnterOverflows;
    double fLeakFrames;
};

void SetDrawState(void)
{
    grColorMask(FXTRUE, FXFALSE);
    grSstOrigin(GR_ORIGIN_UPPER_LEFT);
    grClipWindow(0, 0, ciWidth, ciHeight);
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
    grConstantColorValue(0x00ffffffu);
}

void DrawFrameTriangles(void)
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

    for (int i = 0; i < 3; i++) {
        grConstantColorValue(0x00ffffffu - (0x00050505u * (FxU32) i));
        grDrawTriangle(&a, &b, &c);
    }
}

void CopyWholeFrameThroughLocks(void)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = (int) sizeof(GrLfbInfo_t);
    if (grLfbLock(GR_LFB_WRITE_ONLY, GR_BUFFER_BACKBUFFER, GR_LFBWRITEMODE_565,
        GR_ORIGIN_UPPER_LEFT, FXFALSE, &info) == FXTRUE) {
        FxU8* pbPixels = static_cast<FxU8*>(info.lfbPtr);
        const size_t cRowBytes = (size_t) ciWidth * 2;
        if (pbPixels != nullptr) {
            for (int y = 0; y < ciHeight; y++) {
                memset(pbPixels + (size_t) y * (size_t) info.strideInBytes, 0x12, cRowBytes);
            }
        }
        grLfbUnlock(GR_LFB_WRITE_ONLY, GR_BUFFER_BACKBUFFER);
    }

    memset(&info, 0, sizeof(info));
    info.size = (int) sizeof(GrLfbInfo_t);
    if (grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_BACKBUFFER, GR_LFBWRITEMODE_565,
        GR_ORIGIN_UPPER_LEFT, FXFALSE, &info) == FXTRUE) {
        const FxU16* pwPixels = static_cast<const FxU16*>(info.lfbPtr);
        if (pwPixels != nullptr) {
            unsigned long long qwSum = 0ULL;
            for (int y = 0; y < ciHeight; y++) {
                qwSum += pwPixels[(size_t) y * (size_t) ciWidth];
            }
            if (qwSum == 0xdeadbeefULL) {
                printf("profile: the read lock sums to nothing\n");
            }
        }
        grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_BACKBUFFER);
    }
}

int ReadReportField(const char* strLine, const char* strField, double* ptrValue)
{
    const char* pField = strstr(strLine, strField);
    if (pField == nullptr) {
        return 0;
    }
    return sscanf(pField + strlen(strField), "%lf", ptrValue) == 1;
}

int ReadFrameLine(const char* strLine, FrameLine* ptrFrame)
{
    memset(ptrFrame, 0, sizeof(*ptrFrame));
    if (strncmp(strLine, "frame ", 6) != 0) {
        return 0;
    }
    if (sscanf(strLine, "frame %llu clock %31s wall %lf layer %lf game %lf", &ptrFrame->qwFrame,
        ptrFrame->strClock, &ptrFrame->fWallMs, &ptrFrame->fLayerMs, &ptrFrame->fGameMs) != 5) {
        return 0;
    }

    ReadReportField(strLine, " gpu_draw ", &ptrFrame->fGpuDrawMs);
    ReadReportField(strLine, " gpu_scanout ", &ptrFrame->fGpuScanOutMs);
    double fGpuFrameNumber = 0.0;
    if (ReadReportField(strLine, " gpu_frame ", &fGpuFrameNumber) != 0) {
        ptrFrame->qwGpuFrame = static_cast<unsigned long long> (fGpuFrameNumber);
    }
    ReadReportField(strLine, " tris ", &ptrFrame->fTriangles);
    ReadReportField(strLine, " profile_calls ", &ptrFrame->fProfileCalls);
    return 1;
}

int ReadZoneLine(const char* strLine, ZoneLine* ptrZone)
{
    memset(ptrZone, 0, sizeof(*ptrZone));
    if (strncmp(strLine, "zone ", 5) != 0) {
        return 0;
    }

    const char* pName = strLine + 5;
    while (*pName == ' ') {
        pName++;
    }
    if (sscanf(pName, "%63s", ptrZone->strName) != 1) {
        return 0;
    }
    if (ReadReportField(strLine, " incl ms/frame ", &ptrZone->fInclusiveMsPerFrame) == 0) {
        return 0;
    }
    return ReadReportField(strLine, " self ms/frame ", &ptrZone->fSelfMsPerFrame) != 0;
}

}

int RunProfileCheck(void)
{
    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("profile: the board would not open\n");
        return 1;
    }

    gxBeginPerformanceProfile(strProfileFile);
    for (int iFrame = 0; iFrame < ciFrames; iFrame++) {
        grBufferClear(0x00101010, 0, GR_WDEPTHVALUE_FARTHEST);
        grClipWindow((FxU32) ciClearClipMinX, (FxU32) ciClearClipMinY,
            (FxU32) ciClearClipMaxX, (FxU32) ciClearClipMaxY);
        grBufferClear(0x00202020, 0, GR_WDEPTHVALUE_FARTHEST);
        grClipWindow(0, 0, (FxU32) ciWidth, (FxU32) ciHeight);
        SetDrawState();
        DrawFrameTriangles();
        CopyWholeFrameThroughLocks();
        grBufferSwap(1);
    }
    gxStopPerformanceProfile();

    int fFailed = 0;
    int iSectionLines = 0;
    int iFrameLines = 0;
    int iWindowLines = 0;
    int iGpuWindowFrames = 0;
    double fTriangleSum = 0.0;
    double fProfileCallSum = 0.0;
    int fSummary = 0;
    double fSummaryFrameMs = 0.0;
    double fSummaryZoneStackMax = 0.0;
    double fSummaryUnmatchedLeaves = -1.0;
    double fSummaryEnterOverflows = -1.0;
    double fSummaryLeakFrames = -1.0;
    double fSummaryGpuWindowFrames = -1.0;
    int iGpuFrameOrderFaults = 0;
    int iCheckLines = 0;
    int fCheckLine = 0;
    CheckLine tLastCheck = {};
    ZoneLine tFrameZone = {};
    int fFrameZone = 0;
    ZoneLine tDrawZone = {};
    int fDrawZone = 0;
    ZoneLine tLfbUnlockZone = {};
    int fLfbUnlockZone = 0;
    ZoneLine tClearZone = {};
    int fClearZone = 0;
    ZoneLine tClearFillZone = {};
    int fClearFillZone = 0;

    FILE* pFile = fopen(strProfileFile, "r");
    if (pFile == nullptr) {
        printf("profile FAILED: the profile wrote no '%s'\n", strProfileFile);
        grGlideShutdown();
        return 1;
    }

    printf("profile: the report of %d headless frames, read back from '%s'\n", ciFrames,
        strProfileFile);

    char strLine[512];
    while (fgets(strLine, (int) sizeof(strLine), pFile) != nullptr) {
        if (strLine[0] == '#') {
            printf("  %s", strLine);
            continue;
        }
        if (strncmp(strLine, "section ", 8) == 0) {
            iSectionLines++;
            printf("  %s", strLine);
            continue;
        }
        if (strncmp(strLine, "check ", 6) == 0) {
            iCheckLines++;
            memset(&tLastCheck, 0, sizeof(tLastCheck));
            if (sscanf(strLine, "check frame %llu", &tLastCheck.qwFrame) == 1) {
                ReadReportField(strLine, " gpu window frames ", &tLastCheck.fWindowFrames);
                ReadReportField(strLine, " of ", &tLastCheck.fOfFrames);
                ReadReportField(strLine, " zone stack max ", &tLastCheck.fZoneStackMax);
                ReadReportField(strLine, " unmatched leaves ", &tLastCheck.fUnmatchedLeaves);
                ReadReportField(strLine, " enter overflows ", &tLastCheck.fEnterOverflows);
                ReadReportField(strLine, " leak frames ", &tLastCheck.fLeakFrames);
                fCheckLine = 1;
            }
            printf("  %s", strLine);
            continue;
        }
        if (strncmp(strLine, "summary ", 8) == 0) {
            fSummary = 1;
            ReadReportField(strLine, " frame ms mean ", &fSummaryFrameMs);
            ReadReportField(strLine, " zone stack max ", &fSummaryZoneStackMax);
            ReadReportField(strLine, " unmatched leaves ", &fSummaryUnmatchedLeaves);
            ReadReportField(strLine, " enter overflows ", &fSummaryEnterOverflows);
            ReadReportField(strLine, " leak frames ", &fSummaryLeakFrames);
            ReadReportField(strLine, " gpu window frames ", &fSummaryGpuWindowFrames);
            printf("  %s", strLine);
            continue;
        }
        if (strncmp(strLine, "window ", 7) == 0) {
            iWindowLines++;
            printf("  %s", strLine);
            continue;
        }
        FrameLine tFrame = {};
        if (ReadFrameLine(strLine, &tFrame) != 0) {
            iFrameLines++;
            fTriangleSum += tFrame.fTriangles;
            fProfileCallSum += tFrame.fProfileCalls;
            if (tFrame.fGpuDrawMs > 0.0 || tFrame.fGpuScanOutMs > 0.0) {
                iGpuWindowFrames++;
                if (tFrame.qwGpuFrame > tFrame.qwFrame) {
                    iGpuFrameOrderFaults++;
                }
            }
            if (iFrameLines == ciFrames) {
                printf("  the last frame line: %s", strLine);
            }
            if (tFrame.fWallMs <= 0.0) {
                printf("profile FAILED: frame %llu reports no wall time\n", tFrame.qwFrame);
                fFailed = 1;
            }
            if (tFrame.fLayerMs + tFrame.fGameMs > tFrame.fWallMs + 1.0) {
                printf("profile FAILED: frame %llu splits %.3f ms of layer and game out of its "
                    "%.3f ms\n", tFrame.qwFrame, tFrame.fLayerMs + tFrame.fGameMs, tFrame.fWallMs);
                fFailed = 1;
            }
            continue;
        }
        ZoneLine tZone = {};
        if (ReadZoneLine(strLine, &tZone) != 0) {
            if (strcmp(tZone.strName, "Frame") == 0) {
                tFrameZone = tZone;
                fFrameZone = 1;
            }
            if (strcmp(tZone.strName, "Draw") == 0) {
                tDrawZone = tZone;
                fDrawZone = 1;
            }
            if (strcmp(tZone.strName, "LfbUnlock") == 0) {
                tLfbUnlockZone = tZone;
                fLfbUnlockZone = 1;
            }
            if (strcmp(tZone.strName, "BufferClear") == 0) {
                tClearZone = tZone;
                fClearZone = 1;
            }
            if (strcmp(tZone.strName, "ClearFill") == 0) {
                tClearFillZone = tZone;
                fClearFillZone = 1;
            }
            printf("  %s", strLine);
        }
    }
    fclose(pFile);

    if (iSectionLines != 1) {
        printf("profile FAILED: the report has %d section lines for the one section the check "
            "opened\n", iSectionLines);
        fFailed = 1;
    }
    if (iFrameLines != ciFrames) {
        printf("profile FAILED: the report has %d frame lines for %d swapped frames\n",
            iFrameLines, ciFrames);
        fFailed = 1;
    }
    if (iWindowLines == 0) {
        printf("profile FAILED: the report has no window line of the report window it filled\n");
        fFailed = 1;
    }
    if (fSummary == 0) {
        printf("profile FAILED: the report has no summary of the run\n");
        fFailed = 1;
    }
    if (fTriangleSum <= 0.0) {
        printf("profile FAILED: no frame reports a triangle\n");
        fFailed = 1;
    }
    if (fProfileCallSum <= 0.0) {
        printf("profile FAILED: no frame reports a profile enter/leave call\n");
        fFailed = 1;
    }
    if (iFrameLines > 0 && iGpuWindowFrames * 10 < iFrameLines * 9) {
        printf("profile FAILED: the device answered a GPU window on %d of %d frames, where the "
            "instruments are made to answer one on every frame the device runs past\n",
            iGpuWindowFrames, iFrameLines);
        fFailed = 1;
    }
    if (iGpuFrameOrderFaults > 0) {
        printf("profile FAILED: %d frame lines name a GPU window of a frame after themselves\n",
            iGpuFrameOrderFaults);
        fFailed = 1;
    }
    if (fSummaryGpuWindowFrames < 0.0) {
        printf("profile FAILED: the summary names no GPU window count\n");
        fFailed = 1;
    }
    else if (static_cast<int> (fSummaryGpuWindowFrames) != iGpuWindowFrames) {
        printf("profile FAILED: the summary counts GPU windows on %.0f frames, the frame lines "
            "count %d\n", fSummaryGpuWindowFrames, iGpuWindowFrames);
        fFailed = 1;
    }

    if (fSummaryUnmatchedLeaves < 0.0 || fSummaryEnterOverflows < 0.0
        || fSummaryLeakFrames < 0.0) {
        printf("profile FAILED: the summary names no bookkeeping check\n");
        fFailed = 1;
    }
    else {
        printf("profile: its own check - deepest zone stack %.0f, leaves that did not match "
            "%.0f, enters the cap refused %.0f, frames closed with a zone open %.0f\n",
            fSummaryZoneStackMax, fSummaryUnmatchedLeaves, fSummaryEnterOverflows,
            fSummaryLeakFrames);
        if (fSummaryUnmatchedLeaves > 0.0) {
            printf("profile FAILED: %.0f leaves did not match the zone that was open, so the "
                "enter/leave pairs of the measured code do not balance\n", fSummaryUnmatchedLeaves);
            fFailed = 1;
        }
        if (fSummaryEnterOverflows > 0.0) {
            printf("profile FAILED: the zone stack cap refused %.0f enters, so the report misses "
                "the time of those zones\n", fSummaryEnterOverflows);
            fFailed = 1;
        }
        if (fSummaryLeakFrames > 0.0) {
            printf("profile FAILED: %.0f frames closed with a zone left open, which breaks the "
                "zone times of the frames after them\n", fSummaryLeakFrames);
            fFailed = 1;
        }
        if (fSummaryZoneStackMax < 3.0) {
            printf("profile FAILED: the deepest zone stack reached is %.0f, where the frame root, "
                "the frame buffer lock and its pull nest three deep\n", fSummaryZoneStackMax);
            fFailed = 1;
        }
    }
    if (fCheckLine == 0) {
        printf("profile FAILED: the report has no check line, so a run that never closed its "
            "section leaves a report that says nothing about its own zone times\n");
        fFailed = 1;
    }
    else {
        if (iCheckLines < ciFrames / ciCheckLineFrames) {
            printf("profile FAILED: the report has %d check lines of the %d the run wrote frames "
                "for\n", iCheckLines, ciFrames);
            fFailed = 1;
        }
        if (tLastCheck.qwFrame != static_cast<unsigned long long> (iFrameLines)) {
            printf("profile FAILED: the last check line names frame %llu of %d frame lines\n",
                tLastCheck.qwFrame, iFrameLines);
            fFailed = 1;
        }
        if (static_cast<int> (tLastCheck.fWindowFrames) != iGpuWindowFrames
            || static_cast<int> (tLastCheck.fOfFrames) != iFrameLines) {
            printf("profile FAILED: the last check line counts GPU windows on %.0f of %.0f "
                "frames, the frame lines count %d of %d\n", tLastCheck.fWindowFrames,
                tLastCheck.fOfFrames, iGpuWindowFrames, iFrameLines);
            fFailed = 1;
        }
        if (tLastCheck.fUnmatchedLeaves > 0.0 || tLastCheck.fEnterOverflows > 0.0
            || tLastCheck.fLeakFrames > 0.0 || tLastCheck.fZoneStackMax < 3.0) {
            printf("profile FAILED: the last check line reads stack max %.0f, unmatched leaves "
                "%.0f, enter overflows %.0f, leak frames %.0f\n", tLastCheck.fZoneStackMax,
                tLastCheck.fUnmatchedLeaves, tLastCheck.fEnterOverflows, tLastCheck.fLeakFrames);
            fFailed = 1;
        }
        printf("profile: the last check line at frame %llu - GPU windows on %.0f of %.0f frames, "
            "deepest zone stack %.0f, unmatched leaves %.0f, enter overflows %.0f, leak frames "
            "%.0f\n", tLastCheck.qwFrame, tLastCheck.fWindowFrames, tLastCheck.fOfFrames,
            tLastCheck.fZoneStackMax, tLastCheck.fUnmatchedLeaves, tLastCheck.fEnterOverflows,
            tLastCheck.fLeakFrames);
    }

    if (fFrameZone == 0) {
        printf("profile FAILED: the report has no zone line of the frame root\n");
        fFailed = 1;
    }
    if (fDrawZone == 0) {
        printf("profile FAILED: the report has no zone line of the drawing\n");
        fFailed = 1;
    }
    if (fLfbUnlockZone == 0) {
        printf("profile FAILED: the report has no zone line of the frame buffer write unlock\n");
        fFailed = 1;
    }

    if (fFrameZone != 0 && fSummaryFrameMs > 0.0) {
        if (tFrameZone.fInclusiveMsPerFrame > fSummaryFrameMs * 1.05) {
            printf("profile FAILED: the frame root reports %.3f ms of a %.3f ms frame\n",
                tFrameZone.fInclusiveMsPerFrame, fSummaryFrameMs);
            fFailed = 1;
        }
        printf("profile: %.3f ms per frame, the frame root self %.3f ms, the drawing inclusive "
            "%.3f ms, the write unlock inclusive %.3f ms\n", fSummaryFrameMs,
            tFrameZone.fSelfMsPerFrame, tDrawZone.fInclusiveMsPerFrame,
            tLfbUnlockZone.fInclusiveMsPerFrame);
    }

    if (fClearZone == 0) {
        printf("profile FAILED: the report has no zone line of the buffer clear\n");
        fFailed = 1;
    }
    if (fClearFillZone == 0) {
        printf("profile FAILED: the report has no zone line of the fill\n");
        fFailed = 1;
    }
    if (fClearZone != 0 && fClearFillZone != 0) {
        const double fClearMsPerMegapixel = tClearZone.fInclusiveMsPerFrame
            / (cifClearPixelsPerFrame / 1000000.0);
        printf("profile: the frame's clears paint %.0f pixels, the clear %.3f ms per frame of "
            "which the fill is %.3f ms, which is %.3f ms per megapixel filled\n",
            cifClearPixelsPerFrame, tClearZone.fInclusiveMsPerFrame,
            tClearFillZone.fInclusiveMsPerFrame, fClearMsPerMegapixel);
        if (fClearMsPerMegapixel > cifClearMsPerMegapixelCeiling) {
            printf("profile FAILED: the clear costs %.3f ms per megapixel it fills, over the "
                "%.3f ms per megapixel the device's fill is held to\n", fClearMsPerMegapixel,
                cifClearMsPerMegapixelCeiling);
            fFailed = 1;
        }
    }

    gxBeginPerformanceProfile(strExitHookFile);
    for (int iFrame = 0; iFrame < ciExitHookFrames; iFrame++) {
        grBufferClear(0x00101010, 0, GR_WDEPTHVALUE_FARTHEST);
        grClipWindow((FxU32) ciClearClipMinX, (FxU32) ciClearClipMinY,
            (FxU32) ciClearClipMaxX, (FxU32) ciClearClipMaxY);
        grBufferClear(0x00202020, 0, GR_WDEPTHVALUE_FARTHEST);
        grClipWindow(0, 0, (FxU32) ciWidth, (FxU32) ciHeight);
        SetDrawState();
        DrawFrameTriangles();
        CopyWholeFrameThroughLocks();
        grBufferSwap(1);
    }
    printf("profile: the check leaves a section open with %d frames in '%s' and never closes it; "
        "after this process exits, that file has to carry its check lines with clean counts\n",
        ciExitHookFrames, strExitHookFile);

    grGlideShutdown();

    printf("profile: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}

#else

int RunProfileCheck(void)
{
    printf("profile: the profile is compiled out of this build; define PERFORMANCE_TEST to run "
        "the check\n");
    return 0;
}

#endif
