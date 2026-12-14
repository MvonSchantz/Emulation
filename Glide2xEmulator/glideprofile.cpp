#include "pch.h"
#include "glideprofile.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(PERFORMANCE_TEST)

static const int ciReportFrames = 30;

static const int ciCheckFrames = 10;

static const int ciOpenZoneCap = 32;

struct GlideProfileZoneInfo
{
    const char *pName;
    int iParent;
    int iDepth;
};

static const GlideProfileZoneInfo rgZoneInfo[GlideProfileZoneCount] = {
    { "Frame",                  -1, 0 },
    { "Draw",             GlideProfileZoneFrame, 1 },
    { "DrawBuildState",         GlideProfileZoneDraw, 2 },
    { "BuildStateFixed",        GlideProfileZoneDrawBuildState, 3 },
    { "BuildStateFog",          GlideProfileZoneBuildStateFixed, 4 },
    { "BuildStateTmu",          GlideProfileZoneDrawBuildState, 3 },
    { "BuildStateChain",        GlideProfileZoneBuildStateTmu, 4 },
    { "DrawPointLineMath",      GlideProfileZoneDraw, 2 },
    { "SetupPlanes",            GlideProfileZoneDraw, 2 },
    { "DrawSetup",              GlideProfileZoneDraw, 2 },
    { "DrawConstants",          GlideProfileZoneDrawSetup, 3 },
    { "DrawBinds",              GlideProfileZoneDrawSetup, 3 },
    { "DrawDrawCall",           GlideProfileZoneDrawSetup, 3 },
    { "LfbLock",          GlideProfileZoneFrame, 1 },
    { "LfbPull",                GlideProfileZoneLfbLock, 2 },
    { "PullGpuCopy",            GlideProfileZoneLfbPull, 3 },
    { "PullMapStall",           GlideProfileZoneLfbPull, 3 },
    { "PullConvert",            GlideProfileZoneLfbPull, 3 },
    { "LfbBuildImage",          GlideProfileZoneLfbLock, 2 },
    { "LfbUnlock",        GlideProfileZoneFrame, 1 },
    { "LfbReadImage",           GlideProfileZoneLfbUnlock, 2 },
    { "LfbPush",                GlideProfileZoneLfbUnlock, 2 },
    { "PushConvert",            GlideProfileZoneLfbPush, 3 },
    { "PushGpuCopy",            GlideProfileZoneLfbPush, 3 },
    { "LfbWriteRegion",   GlideProfileZoneFrame, 1 },
    { "LfbReadRegion",    GlideProfileZoneFrame, 1 },
    { "BufferClear",      GlideProfileZoneFrame, 1 },
    { "ClearUnbind",            GlideProfileZoneBufferClear, 2 },
    { "ClearFill",              GlideProfileZoneBufferClear, 2 },
    { "BufferSwap",       GlideProfileZoneFrame, 1 },
    { "SwapPump",               GlideProfileZoneBufferSwap, 2 },
    { "ScanOut",                GlideProfileZoneBufferSwap, 2 },
    { "ScanOutSource",          GlideProfileZoneScanOut, 3 },
    { "Present",                GlideProfileZoneScanOut, 3 },
    { "PresentResize",          GlideProfileZonePresent, 4 },
    { "PresentFill",            GlideProfileZonePresent, 4 },
    { "PresentPushSource",      GlideProfileZonePresent, 4 },
    { "PresentCopyStretch",     GlideProfileZonePresent, 4 },
    { "PresentClearBackBuffer", GlideProfileZonePresent, 4 },
    { "PresentStretchDraw",     GlideProfileZonePresent, 4 },
    { "PresentSwapChain",       GlideProfileZonePresent, 4 },
    { "TexSource",        GlideProfileZoneFrame, 1 },
    { "TexDownloadMipMap", GlideProfileZoneFrame, 1 },
    { "TexDecodeLevel",         GlideProfileZoneTexDownloadMipMap, 2 },
    { "TexUploadLevels",        GlideProfileZoneTexDownloadMipMap, 2 },
    { "TexCreateChain",         GlideProfileZoneTexDownloadMipMap, 2 },
    { "TexRefreshLevels",       GlideProfileZoneTexSource, 2 },
    { "TexRegisterChain",       GlideProfileZoneTexSource, 2 },
    { "TexInvalidateLevels",    GlideProfileZoneTexDownloadMipMap, 2 },
    { "TexTableDownload", GlideProfileZoneFrame, 1 },
    { "StateSet",         GlideProfileZoneFrame, 1 },
    { "TexNccTable",      GlideProfileZoneStateSet, 2 }
};

static const char * const rgCounterName[GlideProfileCounterCount] = {
    "calls", "tris", "shaded", "verts", "texbytes", "statesame", "sourcesame",
    "levels", "hashsame", "notexture", "unused", "rebuild", "invalidates", "decoded",
    "refreshed", "skipped", "selectsame", "neverdecoded", "regionmoved", "formatchanged",
    "mipdecoded", "writedecoded", "refreshdecode", "dropped", "leveldecoded", "kept",
    "entrieschanged", "rowschanged"
};

struct GlideProfileZoneStats
{
    double fInclusiveMs;
    double fSelfMs;
    double fMaxMs;
    unsigned long long qwCount;
    unsigned long long qwCounter[GlideProfileCounterCount];
};

static GlideProfileZoneStats rgZoneStats[GlideProfileZoneCount];
static GlideProfileZoneStats rgWindowZoneStats[GlideProfileZoneCount];

static double rgWindowZoneMaxMs[GlideProfileZoneCount];

static unsigned long long qwUnmatchedLeaveCount[GlideProfileZoneCount];
static unsigned long long qwOpenZoneOverflowCount;
static unsigned long long qwLeakBoundaryCount;
static unsigned long long qwZoneBoundaryOpenCount[GlideProfileZoneCount];
static int iOpenZoneMaxCount;

struct GlideProfileOpenZone
{
    int iZone;
    double fStartMs;
    double fChildMs;
};

static GlideProfileOpenZone rgOpenZones[ciOpenZoneCap];
static int iOpenZoneCount;

static double fQpcMsPerCount;
static FILE *pProfileFile;
static int fProfileActive;

static unsigned long long qwSectionCount;

static double fFrameStartMs;
static double fFrameRootSelfMs;
static unsigned long long qwFrameProfileCalls;
static unsigned long long qwFrameProfileCallsAtFrameStart;
static unsigned long long qwSnapshotCounter[GlideProfileZoneCount][GlideProfileCounterCount];

static unsigned long long qwFrameCount;
static unsigned long long qwFramesInWindow;
static double fRunFrameMsSum;
static double fWindowFrameMsSum;
static double fWindowFrameMsMin;
static double fWindowFrameMsMax;
static unsigned long long qwWindowNumber;

static double fGpuDrawMs;
static double fGpuScanOutMs;
static double fGpuPresentMs;
static unsigned long long qwGpuWindowFrame;
static int fGpuWindowValid;

static unsigned long long qwBoardFrameStart;
static unsigned long long qwFrameWithWindowCount;

static double ProfileNowMs(void)
{
    LARGE_INTEGER tNow;
    QueryPerformanceCounter(&tNow);
    return (double) tNow.QuadPart * fQpcMsPerCount;
}

static void ProfileSnapshotCounters(void)
{
    for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
        for (int iCounter = 0; iCounter < GlideProfileCounterCount; iCounter++) {
            qwSnapshotCounter[iZone][iCounter] = rgZoneStats[iZone].qwCounter[iCounter];
        }
    }
}

static void ProfileWriteZoneLine(int iZone, const GlideProfileZoneStats &tWindow,
    double fFrames, double fFrameMsPerFrame, double fMaxMs)
{
    const GlideProfileZoneInfo &tInfo = rgZoneInfo[iZone];
    const double fInclusivePerFrame = tWindow.fInclusiveMs / fFrames;
    fprintf(pProfileFile, "zone %*s%s count/frame %.1f incl ms/frame %.3f self ms/frame %.3f "
        "max ms %.3f share %.1f%%",
        tInfo.iDepth * 2, "", tInfo.pName, (double) tWindow.qwCount / fFrames,
        fInclusivePerFrame, tWindow.fSelfMs / fFrames, fMaxMs,
        fFrameMsPerFrame > 0.0 ? 100.0 * fInclusivePerFrame / fFrameMsPerFrame : 0.0);
    for (int iCounter = 0; iCounter < GlideProfileCounterCount; iCounter++) {
        if (iCounter == GlideProfileCounterCalls) {
            continue;
        }
        if (tWindow.qwCounter[iCounter] == 0ULL) {
            continue;
        }
        fprintf(pProfileFile, " %s/frame %.1f", rgCounterName[iCounter],
            (double) tWindow.qwCounter[iCounter] / fFrames);
    }
    fprintf(pProfileFile, "\n");
}

static void ProfileClockText(char *pText, size_t cTextSize)
{
    SYSTEMTIME tNow;
    GetLocalTime(&tNow);
    sprintf_s(pText, cTextSize, "%02d:%02d:%02d.%03d", tNow.wHour, tNow.wMinute, tNow.wSecond,
        tNow.wMilliseconds);
}

static void ProfileWriteLeakNote(void)
{
    static int fLeakNoted;

    if (pProfileFile == nullptr || qwLeakBoundaryCount == 0ULL || fLeakNoted != 0) {
        return;
    }
    fLeakNoted = 1;

    char strLeaked[512];
    strLeaked[0] = '\0';
    for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
        if (qwZoneBoundaryOpenCount[iZone] == 0ULL) {
            continue;
        }
        char strOne[64];
        sprintf_s(strOne, " %s/%llu", rgZoneInfo[iZone].pName, qwZoneBoundaryOpenCount[iZone]);
        if (strlen(strLeaked) + strlen(strOne) < sizeof(strLeaked) - 1) {
            strcat_s(strLeaked, strOne);
        }
    }
    char strNote[560];
    sprintf_s(strNote, "zones left open at frame boundaries:%s", strLeaked);

    char strClock[32];
    ProfileClockText(strClock, sizeof(strClock));
    fprintf(pProfileFile, "# note %s %s\n", strClock, strNote);
    fflush(pProfileFile);
}

void GlideProfileBegin(const char *pFileName, int iFrameWidth, int iFrameHeight, int iScale,
    int iWindowWidth, int iWindowHeight, unsigned long long qwBoardFrameStartArg)
{
    if (pFileName == nullptr || fProfileActive) {
        return;
    }

    LARGE_INTEGER tFrequency;
    QueryPerformanceFrequency(&tFrequency);
    fQpcMsPerCount = (tFrequency.QuadPart > 0LL) ? 1000.0 / (double) tFrequency.QuadPart : 0.0;
    memset(rgZoneStats, 0, sizeof(rgZoneStats));
    memset(rgWindowZoneStats, 0, sizeof(rgWindowZoneStats));
    memset(rgOpenZones, 0, sizeof(rgOpenZones));
    iOpenZoneCount = 0;
    memset(rgWindowZoneMaxMs, 0, sizeof(rgWindowZoneMaxMs));
    memset(qwUnmatchedLeaveCount, 0, sizeof(qwUnmatchedLeaveCount));
    memset(qwZoneBoundaryOpenCount, 0, sizeof(qwZoneBoundaryOpenCount));
    qwOpenZoneOverflowCount = 0ULL;
    qwLeakBoundaryCount = 0ULL;
    iOpenZoneMaxCount = 0;
    qwFrameWithWindowCount = 0ULL;
    qwBoardFrameStart = qwBoardFrameStartArg;
    qwFrameCount = 0ULL;
    qwFramesInWindow = 0ULL;
    qwWindowNumber = 0ULL;
    qwFrameProfileCalls = 0ULL;
    fRunFrameMsSum = 0.0;
    fWindowFrameMsSum = 0.0;
    fWindowFrameMsMin = 0.0;
    fWindowFrameMsMax = 0.0;
    fGpuWindowValid = 0;
    fGpuDrawMs = 0.0;
    fGpuScanOutMs = 0.0;
    fGpuPresentMs = 0.0;
    qwGpuWindowFrame = 0ULL;

    const int fFirstSection = (qwSectionCount == 0ULL) ? 1 : 0;
    pProfileFile = fopen(pFileName, fFirstSection ? "w" : "a");
    if (pProfileFile == nullptr) {
        return;
    }
    static char rgBuffer[65536];
    setvbuf(pProfileFile, rgBuffer, _IOFBF, sizeof(rgBuffer));
    ++qwSectionCount;

    time_t tNow = time(nullptr);
    struct tm tTime;
    localtime_s(&tTime, &tNow);

    char strClock[32];
    ProfileClockText(strClock, sizeof(strClock));

    if (fFirstSection) {
        fprintf(pProfileFile, "# Glide2xEmulator performance profile, PERFORMANCE_TEST build\n");
        fprintf(pProfileFile, "# start %04d-%02d-%02d %02d:%02d:%02d\n",
            tTime.tm_year + 1900, tTime.tm_mon + 1, tTime.tm_mday,
            tTime.tm_hour, tTime.tm_min, tTime.tm_sec);
        fprintf(pProfileFile, "# %d zones, a report window of %d frames\n",
            GlideProfileZoneCount, ciReportFrames);
        fprintf(pProfileFile, "# a section line names the section, its clock, the frame size,\n");
        fprintf(pProfileFile, "# the high resolution scale and the window it presents to\n");
        fprintf(pProfileFile, "# a frame line names the frame's clock, its wall ms, the ms the\n");
        fprintf(pProfileFile, "# layer ran in, the ms the game ran in, the newest GPU windows\n");
        fprintf(pProfileFile, "# the device answered - the draws, the scan out with its present,\n");
        fprintf(pProfileFile, "# and the present inside the scan out - with the frame they\n");
        fprintf(pProfileFile, "# measured, the triangles, the shaded megapixels and the\n");
        fprintf(pProfileFile, "# profile's own enter/leave calls\n");
        fprintf(pProfileFile, "# a zone line names the zone's calls per frame, its inclusive and\n");
        fprintf(pProfileFile, "# self ms per frame, its slowest call of the frames reported, its\n");
        fprintf(pProfileFile, "# share of the frame ms\n");
        fprintf(pProfileFile, "# a check line, written every %d frames, names the frame it is\n",
            ciCheckFrames);
        fprintf(pProfileFile, "# written at and the running totals of the profile's own bookkeeping\n");
        fprintf(pProfileFile, "# check - its deepest zone stack, the leaves that did not match the\n");
        fprintf(pProfileFile, "# open zone, the enters the stack cap refused, the frames closed with\n");
        fprintf(pProfileFile, "# zones left open - and the frames whose line carried a GPU window\n");
        fprintf(pProfileFile, "# a summary line, written when a section closes, names the same\n");
        fprintf(pProfileFile, "# totals of the closed section with its frame ms mean, min, max and fps\n");
    }
    fprintf(pProfileFile, "section %llu clock %s frame %dx%d high resolution scale %d presented "
        "at %dx%d\n", qwSectionCount, strClock, iFrameWidth, iFrameHeight, iScale,
        iWindowWidth, iWindowHeight);
    fflush(pProfileFile);

    fProfileActive = 1;
    fFrameStartMs = ProfileNowMs();
    fFrameRootSelfMs = 0.0;
    qwFrameProfileCallsAtFrameStart = 0ULL;
    ProfileSnapshotCounters();
    GlideProfileEnter(GlideProfileZoneFrame);
}

void GlideProfileEnd(void)
{
    if (!fProfileActive) {
        return;
    }
    fProfileActive = 0;

    if (pProfileFile == nullptr) {
        return;
    }

    const unsigned long long qwSummaryFrames = (qwFrameCount > 0ULL) ? qwFrameCount : 1ULL;
    unsigned long long qwSummaryUnmatchedLeaves = 0ULL;
    for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
        qwSummaryUnmatchedLeaves += qwUnmatchedLeaveCount[iZone];
    }
    char strClock[32];
    ProfileClockText(strClock, sizeof(strClock));
    fprintf(pProfileFile, "summary section %llu clock %s frames %llu frame ms mean %.3f "
        "min %.3f max %.3f fps %.2f gpu window frames %llu of %llu zone stack max %d "
        "unmatched leaves %llu enter overflows %llu leak frames %llu\n",
        qwSectionCount, strClock, qwFrameCount, fRunFrameMsSum / (double) qwSummaryFrames,
        fWindowFrameMsMin, fWindowFrameMsMax,
        1000.0 / (fRunFrameMsSum / (double) qwSummaryFrames), qwFrameWithWindowCount,
        qwFrameCount, iOpenZoneMaxCount, qwSummaryUnmatchedLeaves, qwOpenZoneOverflowCount,
        qwLeakBoundaryCount);
    for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
        if (rgZoneStats[iZone].qwCount == 0ULL) {
            continue;
        }
        ProfileWriteZoneLine(iZone, rgZoneStats[iZone], (double) qwSummaryFrames,
            fRunFrameMsSum / (double) qwSummaryFrames, rgZoneStats[iZone].fMaxMs);
    }

    ProfileWriteLeakNote();
    fflush(pProfileFile);
    fclose(pProfileFile);
    pProfileFile = nullptr;
}

int GlideProfileIsActive(void)
{
    return fProfileActive;
}

unsigned long long GlideProfileFrameCount(void)
{
    return qwFrameCount;
}

int GlideProfileReportFrames(void)
{
    return ciReportFrames;
}

void GlideProfileEnter(int iZone)
{
    if (!fProfileActive) {
        return;
    }
    if (iZone < 0 || iZone >= GlideProfileZoneCount) {
        return;
    }
    if (iOpenZoneCount >= ciOpenZoneCap) {
        ++qwOpenZoneOverflowCount;
        return;
    }

    rgOpenZones[iOpenZoneCount].iZone = iZone;
    rgOpenZones[iOpenZoneCount].fStartMs = ProfileNowMs();
    rgOpenZones[iOpenZoneCount].fChildMs = 0.0;
    ++iOpenZoneCount;
    if (iOpenZoneCount > iOpenZoneMaxCount) {
        iOpenZoneMaxCount = iOpenZoneCount;
    }
    ++qwFrameProfileCalls;
}

void GlideProfileLeave(int iZone)
{
    if (!fProfileActive) {
        return;
    }
    if (iZone < 0 || iZone >= GlideProfileZoneCount) {
        return;
    }
    if (iOpenZoneCount == 0) {
        ++qwUnmatchedLeaveCount[iZone];
        return;
    }

    const int iTop = iOpenZoneCount - 1;
    if (rgOpenZones[iTop].iZone != iZone) {
        ++qwUnmatchedLeaveCount[iZone];
        return;
    }

    const double fNow = ProfileNowMs();
    const double fInclusive = fNow - rgOpenZones[iTop].fStartMs;
    double fSelf = fInclusive - rgOpenZones[iTop].fChildMs;
    if (fSelf < 0.0) {
        fSelf = 0.0;
    }

    GlideProfileZoneStats *ptrStats = &rgZoneStats[iZone];
    ptrStats->fInclusiveMs += fInclusive;
    ptrStats->fSelfMs += fSelf;
    ++ptrStats->qwCount;
    ++ptrStats->qwCounter[GlideProfileCounterCalls];
    if (fInclusive > ptrStats->fMaxMs) {
        ptrStats->fMaxMs = fInclusive;
    }
    if (fInclusive > rgWindowZoneMaxMs[iZone]) {
        rgWindowZoneMaxMs[iZone] = fInclusive;
    }

    --iOpenZoneCount;
    if (iOpenZoneCount > 0) {
        rgOpenZones[iOpenZoneCount - 1].fChildMs += fInclusive;
    }
    ++qwFrameProfileCalls;
}

void GlideProfileCount(int iZone, int iCounter, unsigned long long qwAmount)
{
    if (!fProfileActive) {
        return;
    }
    if (iZone < 0 || iZone >= GlideProfileZoneCount) {
        return;
    }
    if (iCounter < 0 || iCounter >= GlideProfileCounterCount) {
        return;
    }
    rgZoneStats[iZone].qwCounter[iCounter] += qwAmount;
}

void GlideProfileAddZoneTime(int iZone, double fMs, unsigned long long qwCount)
{
    if (!fProfileActive) {
        return;
    }
    if (iZone < 0 || iZone >= GlideProfileZoneCount) {
        return;
    }
    if (fMs < 0.0) {
        fMs = 0.0;
    }

    GlideProfileZoneStats *ptrStats = &rgZoneStats[iZone];
    ptrStats->fInclusiveMs += fMs;
    ptrStats->fSelfMs += fMs;
    ptrStats->qwCount += qwCount;
    ptrStats->qwCounter[GlideProfileCounterCalls] += qwCount;
    if (fMs > ptrStats->fMaxMs) {
        ptrStats->fMaxMs = fMs;
    }
    if (fMs > rgWindowZoneMaxMs[iZone]) {
        rgWindowZoneMaxMs[iZone] = fMs;
    }

    if (iOpenZoneCount > 0) {
        rgOpenZones[iOpenZoneCount - 1].fChildMs += fMs;
    }
}

void GlideProfileSetGpuWindow(double fDrawMs, double fScanOutMs, double fPresentMs,
    unsigned long long qwGpuFrameNumber, int fValid)
{
    if (!fProfileActive) {
        return;
    }
    fGpuDrawMs = fDrawMs;
    fGpuScanOutMs = fScanOutMs;
    fGpuPresentMs = fPresentMs;
    qwGpuWindowFrame = qwGpuFrameNumber;
    fGpuWindowValid = fValid;
}

void GlideProfileNote(const char *pText)
{
    if (!fProfileActive || pProfileFile == nullptr || pText == nullptr) {
        return;
    }

    char strClock[32];
    ProfileClockText(strClock, sizeof(strClock));
    fprintf(pProfileFile, "# note %s %s\n", strClock, pText);
    fflush(pProfileFile);
}

void GlideProfileFrameBoundary(void)
{
    if (!fProfileActive) {
        return;
    }

    const double fNow = ProfileNowMs();
    const double fWallMs = fNow - fFrameStartMs;

    const int fFrameIsTop = (iOpenZoneCount > 0
        && rgOpenZones[iOpenZoneCount - 1].iZone == GlideProfileZoneFrame) ? 1 : 0;
    if (iOpenZoneCount > 1 || fFrameIsTop == 0) {
        ++qwLeakBoundaryCount;
        for (int iOpen = 0; iOpen < iOpenZoneCount; iOpen++) {
            if (rgOpenZones[iOpen].iZone != GlideProfileZoneFrame) {
                ++qwZoneBoundaryOpenCount[rgOpenZones[iOpen].iZone];
            }
        }
        iOpenZoneCount = 0;
    }

    GlideProfileLeave(GlideProfileZoneFrame);

    const double fGameMs = rgZoneStats[GlideProfileZoneFrame].fSelfMs - fFrameRootSelfMs;
    const double fLayerMs = fWallMs - fGameMs;

    ++qwFrameCount;
    ++qwFramesInWindow;
    fRunFrameMsSum += fWallMs;
    fWindowFrameMsSum += fWallMs;
    if (qwFramesInWindow == 1ULL) {
        fWindowFrameMsMin = fWallMs;
        fWindowFrameMsMax = fWallMs;
    }
    else {
        if (fWallMs < fWindowFrameMsMin) {
            fWindowFrameMsMin = fWallMs;
        }
        if (fWallMs > fWindowFrameMsMax) {
            fWindowFrameMsMax = fWallMs;
        }
    }

    char strClock[32];
    ProfileClockText(strClock, sizeof(strClock));

    fprintf(pProfileFile, "frame %llu clock %s wall %.3f layer %.3f game %.3f",
        qwFrameCount, strClock, fWallMs, fLayerMs, fGameMs);
    if (fGpuWindowValid) {
        fprintf(pProfileFile, " gpu_draw %.3f gpu_scanout %.3f gpu_present %.3f gpu_frame %llu",
            fGpuDrawMs, fGpuScanOutMs, fGpuPresentMs, qwGpuWindowFrame - qwBoardFrameStart + 1ULL);
        ++qwFrameWithWindowCount;
    }
    else {
        fprintf(pProfileFile, " gpu_draw none gpu_scanout none gpu_present none");
    }
    fprintf(pProfileFile, " tris %.1f shaded_mpx %.1f profile_calls %llu\n",
        (double) (rgZoneStats[GlideProfileZoneDraw].qwCounter[GlideProfileCounterTriangles] -
            qwSnapshotCounter[GlideProfileZoneDraw][GlideProfileCounterTriangles]),
        (double) (rgZoneStats[GlideProfileZoneDraw].qwCounter[GlideProfileCounterShadedPixels] -
            qwSnapshotCounter[GlideProfileZoneDraw][GlideProfileCounterShadedPixels]) / 1000000.0,
        qwFrameProfileCalls - qwFrameProfileCallsAtFrameStart);

    if (qwFrameCount % (unsigned long long) ciCheckFrames == 0ULL) {
        unsigned long long qwUnmatchedSoFar = 0ULL;
        for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
            qwUnmatchedSoFar += qwUnmatchedLeaveCount[iZone];
        }
        fprintf(pProfileFile, "check frame %llu gpu window frames %llu of %llu zone stack max %d "
            "unmatched leaves %llu enter overflows %llu leak frames %llu\n",
            qwFrameCount, qwFrameWithWindowCount, qwFrameCount, iOpenZoneMaxCount,
            qwUnmatchedSoFar, qwOpenZoneOverflowCount, qwLeakBoundaryCount);
        ProfileWriteLeakNote();
    }

    if (qwFramesInWindow >= (unsigned long long) ciReportFrames) {
        ++qwWindowNumber;
        const double fFrames = (double) qwFramesInWindow;
        const double fFrameMsPerFrame = fWindowFrameMsSum / fFrames;
        fprintf(pProfileFile, "window %llu frames %llu frame ms mean %.3f min %.3f max %.3f "
            "fps %.2f\n",
            qwWindowNumber, qwFramesInWindow, fFrameMsPerFrame,
            fWindowFrameMsMin, fWindowFrameMsMax, 1000.0 / fFrameMsPerFrame);
        for (int iZone = 0; iZone < GlideProfileZoneCount; iZone++) {
            GlideProfileZoneStats tWindow;
            tWindow.fInclusiveMs = rgZoneStats[iZone].fInclusiveMs -
                rgWindowZoneStats[iZone].fInclusiveMs;
            tWindow.fSelfMs = rgZoneStats[iZone].fSelfMs - rgWindowZoneStats[iZone].fSelfMs;
            tWindow.qwCount = rgZoneStats[iZone].qwCount - rgWindowZoneStats[iZone].qwCount;
            int fAnyCounter = 0;
            for (int iCounter = 0; iCounter < GlideProfileCounterCount; iCounter++) {
                tWindow.qwCounter[iCounter] = rgZoneStats[iZone].qwCounter[iCounter] -
                    rgWindowZoneStats[iZone].qwCounter[iCounter];
                if (tWindow.qwCounter[iCounter] != 0ULL) {
                    fAnyCounter = 1;
                }
            }
            rgWindowZoneStats[iZone] = rgZoneStats[iZone];
            if (tWindow.qwCount == 0ULL && fAnyCounter == 0) {
                continue;
            }
            ProfileWriteZoneLine(iZone, tWindow, fFrames, fFrameMsPerFrame,
                rgWindowZoneMaxMs[iZone]);
        }
        memset(rgWindowZoneMaxMs, 0, sizeof(rgWindowZoneMaxMs));
        qwFramesInWindow = 0ULL;
        fWindowFrameMsSum = 0.0;
        fWindowFrameMsMin = 0.0;
        fWindowFrameMsMax = 0.0;
    }

    fflush(pProfileFile);

    fFrameStartMs = fNow;
    fFrameRootSelfMs = rgZoneStats[GlideProfileZoneFrame].fSelfMs;
    qwFrameProfileCallsAtFrameStart = qwFrameProfileCalls;
    ProfileSnapshotCounters();
    GlideProfileEnter(GlideProfileZoneFrame);
}

#endif
