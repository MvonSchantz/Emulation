#ifndef __GLIDEPROFILE_H__
#define __GLIDEPROFILE_H__


#if defined(PERFORMANCE_TEST)

enum GlideProfileZone
{
    GlideProfileZoneFrame = 0,
    GlideProfileZoneDraw,
    GlideProfileZoneDrawBuildState,
    GlideProfileZoneBuildStateFixed,
    GlideProfileZoneBuildStateFog,
    GlideProfileZoneBuildStateTmu,
    GlideProfileZoneBuildStateChain,
    GlideProfileZoneDrawPointLineMath,
    GlideProfileZoneSetupPlanes,
    GlideProfileZoneDrawSetup,
    GlideProfileZoneDrawConstants,
    GlideProfileZoneDrawBinds,
    GlideProfileZoneDrawDrawCall,
    GlideProfileZoneLfbLock,
    GlideProfileZoneLfbPull,
    GlideProfileZonePullGpuCopy,
    GlideProfileZonePullMapStall,
    GlideProfileZonePullConvert,
    GlideProfileZoneLfbBuildImage,
    GlideProfileZoneLfbUnlock,
    GlideProfileZoneLfbReadImage,
    GlideProfileZoneLfbPush,
    GlideProfileZonePushConvert,
    GlideProfileZonePushGpuCopy,
    GlideProfileZoneLfbWriteRegion,
    GlideProfileZoneLfbReadRegion,
    GlideProfileZoneBufferClear,
    GlideProfileZoneClearUnbind,
    GlideProfileZoneClearFill,
    GlideProfileZoneBufferSwap,
    GlideProfileZoneSwapPump,
    GlideProfileZoneScanOut,
    GlideProfileZoneScanOutSource,
    GlideProfileZonePresent,
    GlideProfileZonePresentResize,
    GlideProfileZonePresentFill,
    GlideProfileZonePresentPushSource,
    GlideProfileZonePresentCopyStretch,
    GlideProfileZonePresentClearBackBuffer,
    GlideProfileZonePresentStretchDraw,
    GlideProfileZonePresentSwapChain,
    GlideProfileZoneTexSource,
    GlideProfileZoneTexDownloadMipMap,
    GlideProfileZoneTexDecodeLevel,
    GlideProfileZoneTexUploadLevels,
    GlideProfileZoneTexCreateChain,
    GlideProfileZoneTexRefreshLevels,
    GlideProfileZoneTexRegisterChain,
    GlideProfileZoneTexInvalidateLevels,
    GlideProfileZoneTexTableDownload,
    GlideProfileZoneStateSet,
    GlideProfileZoneTexNccTable,
    GlideProfileZoneCount
};

enum GlideProfileCounter
{
    GlideProfileCounterCalls = 0,
    GlideProfileCounterTriangles,
    GlideProfileCounterShadedPixels,
    GlideProfileCounterVertices,
    GlideProfileCounterTexelBytes,
    GlideProfileCounterStateSame,
    GlideProfileCounterSourceSame,
    GlideProfileCounterLevelsUploaded,
    GlideProfileCounterUploadHashSame,
    GlideProfileCounterDecodeNoTexture,
    GlideProfileCounterDecodeUnused,
    GlideProfileCounterChainRebuild,
    GlideProfileCounterLevelInvalidates,
    GlideProfileCounterRegisterDecodes,
    GlideProfileCounterTableRefreshed,
    GlideProfileCounterTableRefreshSkipped,
    GlideProfileCounterSelectSame,
    GlideProfileCounterDecodeNeverUsed,
    GlideProfileCounterDecodeRegionMoved,
    GlideProfileCounterDecodeFormatChanged,
    GlideProfileCounterMipMapDecodes,
    GlideProfileCounterWriteDecodes,
    GlideProfileCounterRefreshDecodes,
    GlideProfileCounterLevelsDropped,
    GlideProfileCounterLevelDownloadDecodes,
    GlideProfileCounterLevelsKept,
    GlideProfileCounterTableChangedEntries,
    GlideProfileCounterTableChangedRows,
    GlideProfileCounterCount
};

void GlideProfileBegin(const char *pFileName, int iFrameWidth, int iFrameHeight, int iScale,
    int iWindowWidth, int iWindowHeight, unsigned long long qwBoardFrameStart);

void GlideProfileEnd(void);

int GlideProfileIsActive(void);

void GlideProfileEnter(int iZone);
void GlideProfileLeave(int iZone);

void GlideProfileCount(int iZone, int iCounter, unsigned long long qwAmount);

void GlideProfileAddZoneTime(int iZone, double fMs, unsigned long long qwCount);

void GlideProfileSetGpuWindow(double fDrawMs, double fScanOutMs, double fPresentMs,
    unsigned long long qwGpuFrameNumber, int fValid);

unsigned long long GlideProfileFrameCount(void);

int GlideProfileReportFrames(void);

void GlideProfileNote(const char *pText);

void GlideProfileFrameBoundary(void);

#endif

#endif
