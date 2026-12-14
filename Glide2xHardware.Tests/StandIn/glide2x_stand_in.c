
#include <windows.h>
#include "glide.h"
#include "glideutl.h"

#define GLIDE_STANDIN_MARKER 0x5A5A0000
#define GLIDE_STANDIN_FLOAT 1.5f

static char g_rgStandInBuffer[64];
static unsigned int g_dwStandInCalls = 0;

unsigned int __stdcall StandInCallCount(void)
{
    return g_dwStandInCalls;
}

void __stdcall ConvertAndDownloadRle(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, FxU8 * arg7, long arg8, FxU32 arg9, FxU32 arg10, FxU32 arg11, FxU32 arg12, FxU32 arg13, FxU32 arg14, FxU16 * arg15)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    (void) arg8;
    (void) arg9;
    (void) arg10;
    (void) arg11;
    (void) arg12;
    (void) arg13;
    (void) arg14;
    (void) arg15;
    g_dwStandInCalls++;
}

void __stdcall grAADrawLine(const GrVertex * arg0, const GrVertex * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grAADrawPoint(const GrVertex * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grAADrawPolygon(const int arg0, const int arg1[], const GrVertex arg2[])
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grAADrawPolygonVertexList(const int arg0, const GrVertex arg1[])
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grAADrawTriangle(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2, FxBool arg3, FxBool arg4, FxBool arg5)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    g_dwStandInCalls++;
}

void __stdcall grAlphaBlendFunction(GrAlphaBlendFnc_t arg0, GrAlphaBlendFnc_t arg1, GrAlphaBlendFnc_t arg2, GrAlphaBlendFnc_t arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

void __stdcall grAlphaCombine(GrCombineFunction_t arg0, GrCombineFactor_t arg1, GrCombineLocal_t arg2, GrCombineOther_t arg3, FxBool arg4)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    g_dwStandInCalls++;
}

void __stdcall grAlphaControlsITRGBLighting(FxBool arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grAlphaTestFunction(GrCmpFnc_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grAlphaTestReferenceValue(GrAlpha_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grBufferClear(GrColor_t arg0, GrAlpha_t arg1, FxU16 arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

int __stdcall grBufferNumPending(void)
{
    g_dwStandInCalls++;
    return (int) GLIDE_STANDIN_MARKER;
}

void __stdcall grBufferSwap(int arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grCheckForRoom(FxI32 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grChromakeyMode(GrChromakeyMode_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grChromakeyValue(GrColor_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grClipWindow(FxU32 arg0, FxU32 arg1, FxU32 arg2, FxU32 arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

void __stdcall grColorCombine(GrCombineFunction_t arg0, GrCombineFactor_t arg1, GrCombineLocal_t arg2, GrCombineOther_t arg3, FxBool arg4)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    g_dwStandInCalls++;
}

void __stdcall grColorMask(FxBool arg0, FxBool arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grConstantColorValue(GrColor_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grConstantColorValue4(float arg0, float arg1, float arg2, float arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

void __stdcall grCullMode(GrCullMode_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDepthBiasLevel(FxI16 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDepthBufferFunction(GrCmpFnc_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDepthBufferMode(GrDepthBufferMode_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDepthMask(FxBool arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDisableAllEffects(void)
{
    g_dwStandInCalls++;
}

void __stdcall grDitherMode(GrDitherMode_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDrawLine(const GrVertex * arg0, const GrVertex * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grDrawPlanarPolygon(int arg0, const int arg1[], const GrVertex arg2[])
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grDrawPlanarPolygonVertexList(int arg0, const GrVertex arg1[])
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grDrawPoint(const GrVertex * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grDrawPolygon(int arg0, const int arg1[], const GrVertex arg2[])
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grDrawPolygonVertexList(int arg0, const GrVertex arg1[])
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grDrawTriangle(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grErrorSetCallback(GrErrorCallbackFnc_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grFogColorValue(GrColor_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grFogMode(GrFogMode_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grFogTable(const GrFog_t arg0[])
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGammaCorrectionValue(float arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGlideGetState(GrState * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGlideGetVersion(char arg0[80])
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGlideInit(void)
{
    g_dwStandInCalls++;
}

void __stdcall grGlideSetState(const GrState * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGlideShamelessPlug(const FxBool arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grGlideShutdown(void)
{
    g_dwStandInCalls++;
}

void __stdcall grHints(GrHint_t arg0, FxU32 arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grLfbConstantAlpha(GrAlpha_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grLfbConstantDepth(FxU16 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

FxBool __stdcall grLfbLock(GrLock_t arg0, GrBuffer_t arg1, GrLfbWriteMode_t arg2, GrOriginLocation_t arg3, FxBool arg4, GrLfbInfo_t * arg5)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall grLfbReadRegion(GrBuffer_t arg0, FxU32 arg1, FxU32 arg2, FxU32 arg3, FxU32 arg4, FxU32 arg5, void * arg6)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall grLfbUnlock(GrLock_t arg0, GrBuffer_t arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall grLfbWriteColorFormat(GrColorFormat_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grLfbWriteColorSwizzle(FxBool arg0, FxBool arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

FxBool __stdcall grLfbWriteRegion(GrBuffer_t arg0, FxU32 arg1, FxU32 arg2, GrLfbSrcFmt_t arg3, FxU32 arg4, FxU32 arg5, FxI32 arg6, void * arg7)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall grRenderBuffer(GrBuffer_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grResetTriStats(void)
{
    g_dwStandInCalls++;
}

void __stdcall grSplash(float arg0, float arg1, float arg2, float arg3, FxU32 arg4)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    g_dwStandInCalls++;
}

FxBool __stdcall grSstControl(FxU32 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall grSstIdle(void)
{
    g_dwStandInCalls++;
}

FxBool __stdcall grSstIsBusy(void)
{
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall grSstOrigin(GrOriginLocation_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall grSstPerfStats(GrSstPerfStats_t * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

FxBool __stdcall grSstQueryBoards(GrHwConfiguration * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall grSstQueryHardware(GrHwConfiguration * arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall grSstResetPerfStats(void)
{
    g_dwStandInCalls++;
}

FxU32 __stdcall grSstScreenHeight(void)
{
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

FxU32 __stdcall grSstScreenWidth(void)
{
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall grSstSelect(int arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

FxU32 __stdcall grSstStatus(void)
{
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall grSstVRetraceOn(void)
{
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxU32 __stdcall grSstVideoLine(void)
{
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall grSstWinClose(void)
{
    g_dwStandInCalls++;
}

FxBool __stdcall grSstWinOpen(FxU32 arg0, GrScreenResolution_t arg1, GrScreenRefresh_t arg2, GrColorFormat_t arg3, GrOriginLocation_t arg4, int arg5, int arg6)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxU32 __stdcall grTexCalcMemRequired(GrLOD_t arg0, GrLOD_t arg1, GrAspectRatio_t arg2, GrTextureFormat_t arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall grTexClampMode(GrChipID_t arg0, GrTextureClampMode_t arg1, GrTextureClampMode_t arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grTexCombine(GrChipID_t arg0, GrCombineFunction_t arg1, GrCombineFactor_t arg2, GrCombineFunction_t arg3, GrCombineFactor_t arg4, FxBool arg5, FxBool arg6)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    g_dwStandInCalls++;
}

void __stdcall grTexCombineFunction(GrChipID_t arg0, GrTextureCombineFnc_t arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grTexDetailControl(GrChipID_t arg0, int arg1, FxU8 arg2, float arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

void __stdcall grTexDownloadMipMap(GrChipID_t arg0, FxU32 arg1, FxU32 arg2, GrTexInfo * arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

void __stdcall grTexDownloadMipMapLevel(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, void * arg7)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    g_dwStandInCalls++;
}

void __stdcall grTexDownloadMipMapLevelPartial(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, void * arg7, int arg8, int arg9)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    (void) arg8;
    (void) arg9;
    g_dwStandInCalls++;
}

void __stdcall grTexDownloadTable(GrChipID_t arg0, GrTexTable_t arg1, void * arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grTexDownloadTablePartial(GrChipID_t arg0, GrTexTable_t arg1, void * arg2, int arg3, int arg4)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    g_dwStandInCalls++;
}

void __stdcall grTexFilterMode(GrChipID_t arg0, GrTextureFilterMode_t arg1, GrTextureFilterMode_t arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grTexLodBiasValue(GrChipID_t arg0, float arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

FxU32 __stdcall grTexMaxAddress(GrChipID_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

FxU32 __stdcall grTexMinAddress(GrChipID_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall grTexMipMapMode(GrChipID_t arg0, GrMipMapMode_t arg1, FxBool arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall grTexMultibase(GrChipID_t arg0, FxBool arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grTexMultibaseAddress(GrChipID_t arg0, GrTexBaseRange_t arg1, FxU32 arg2, FxU32 arg3, GrTexInfo * arg4)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    g_dwStandInCalls++;
}

void __stdcall grTexNCCTable(GrChipID_t arg0, GrNCCTable_t arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall grTexSource(GrChipID_t arg0, FxU32 arg1, FxU32 arg2, GrTexInfo * arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
}

FxU32 __stdcall grTexTextureMemRequired(FxU32 arg0, GrTexInfo * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall grTriStats(FxU32 * arg0, FxU32 * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

FxBool __stdcall gu3dfGetInfo(const char * arg0, Gu3dfInfo * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall gu3dfLoad(const char * arg0, Gu3dfInfo * arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall guAADrawTriangleWithClip(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall guAlphaSource(GrAlphaSource_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall guColorCombineFunction(GrColorCombineFnc_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

void __stdcall guDrawPolygonVertexListWithClip(int arg0, const GrVertex arg1[])
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall guDrawTriangleWithClip(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

int __stdcall guEncodeRLE16(void * arg0, void * arg1, FxU32 arg2, FxU32 arg3)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    g_dwStandInCalls++;
    return (int) GLIDE_STANDIN_MARKER;
}

FxU16 __stdcall guEndianSwapBytes(FxU16 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxU16) GLIDE_STANDIN_MARKER;
}

FxU32 __stdcall guEndianSwapWords(FxU32 arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall guFogGenerateExp(GrFog_t arg0[], float arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall guFogGenerateExp2(GrFog_t arg0[], float arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

void __stdcall guFogGenerateLinear(GrFog_t arg0[], float arg1, float arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

float __stdcall guFogTableIndexToW(int arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (float) GLIDE_STANDIN_FLOAT;
}

GrMipMapId_t __stdcall guTexAllocateMemory(GrChipID_t arg0, FxU8 arg1, int arg2, int arg3, GrTextureFormat_t arg4, GrMipMapMode_t arg5, GrLOD_t arg6, GrLOD_t arg7, GrAspectRatio_t arg8, GrTextureClampMode_t arg9, GrTextureClampMode_t arg10, GrTextureFilterMode_t arg11, GrTextureFilterMode_t arg12, float arg13, FxBool arg14)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    (void) arg8;
    (void) arg9;
    (void) arg10;
    (void) arg11;
    (void) arg12;
    (void) arg13;
    (void) arg14;
    g_dwStandInCalls++;
    return (GrMipMapId_t) GLIDE_STANDIN_MARKER;
}

FxBool __stdcall guTexChangeAttributes(GrMipMapId_t arg0, int arg1, int arg2, GrTextureFormat_t arg3, GrMipMapMode_t arg4, GrLOD_t arg5, GrLOD_t arg6, GrAspectRatio_t arg7, GrTextureClampMode_t arg8, GrTextureClampMode_t arg9, GrTextureFilterMode_t arg10, GrTextureFilterMode_t arg11)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    (void) arg3;
    (void) arg4;
    (void) arg5;
    (void) arg6;
    (void) arg7;
    (void) arg8;
    (void) arg9;
    (void) arg10;
    (void) arg11;
    g_dwStandInCalls++;
    return (FxBool) GLIDE_STANDIN_MARKER;
}

void __stdcall guTexCombineFunction(GrChipID_t arg0, GrTextureCombineFnc_t arg1)
{
    (void) arg0;
    (void) arg1;
    g_dwStandInCalls++;
}

FxU16 * __stdcall guTexCreateColorMipMap(void)
{
    g_dwStandInCalls++;
    return (FxU16 *) (void *) g_rgStandInBuffer;
}

void __stdcall guTexDownloadMipMap(GrMipMapId_t arg0, const void * arg1, const GuNccTable * arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

void __stdcall guTexDownloadMipMapLevel(GrMipMapId_t arg0, GrLOD_t arg1, const void ** arg2)
{
    (void) arg0;
    (void) arg1;
    (void) arg2;
    g_dwStandInCalls++;
}

GrMipMapId_t __stdcall guTexGetCurrentMipMap(GrChipID_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (GrMipMapId_t) GLIDE_STANDIN_MARKER;
}

GrMipMapInfo * __stdcall guTexGetMipMapInfo(GrMipMapId_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (GrMipMapInfo *) (void *) g_rgStandInBuffer;
}

FxU32 __stdcall guTexMemQueryAvail(GrChipID_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
    return (FxU32) GLIDE_STANDIN_MARKER;
}

void __stdcall guTexMemReset(void)
{
    g_dwStandInCalls++;
}

void __stdcall guTexSource(GrMipMapId_t arg0)
{
    (void) arg0;
    g_dwStandInCalls++;
}

