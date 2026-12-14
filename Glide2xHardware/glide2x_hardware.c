
#include <windows.h>
#include "glidehardware.h"
#include "glide.h"
#include "glideutl.h"

static void *g_pfnReal_ConvertAndDownloadRle = 0;
static void *g_pfnReal_grAADrawLine = 0;
static void *g_pfnReal_grAADrawPoint = 0;
static void *g_pfnReal_grAADrawPolygon = 0;
static void *g_pfnReal_grAADrawPolygonVertexList = 0;
static void *g_pfnReal_grAADrawTriangle = 0;
static void *g_pfnReal_grAlphaBlendFunction = 0;
static void *g_pfnReal_grAlphaCombine = 0;
static void *g_pfnReal_grAlphaControlsITRGBLighting = 0;
static void *g_pfnReal_grAlphaTestFunction = 0;
static void *g_pfnReal_grAlphaTestReferenceValue = 0;
static void *g_pfnReal_grBufferClear = 0;
static void *g_pfnReal_grBufferNumPending = 0;
static void *g_pfnReal_grBufferSwap = 0;
static void *g_pfnReal_grCheckForRoom = 0;
static void *g_pfnReal_grChromakeyMode = 0;
static void *g_pfnReal_grChromakeyValue = 0;
static void *g_pfnReal_grClipWindow = 0;
static void *g_pfnReal_grColorCombine = 0;
static void *g_pfnReal_grColorMask = 0;
static void *g_pfnReal_grConstantColorValue = 0;
static void *g_pfnReal_grConstantColorValue4 = 0;
static void *g_pfnReal_grCullMode = 0;
static void *g_pfnReal_grDepthBiasLevel = 0;
static void *g_pfnReal_grDepthBufferFunction = 0;
static void *g_pfnReal_grDepthBufferMode = 0;
static void *g_pfnReal_grDepthMask = 0;
static void *g_pfnReal_grDisableAllEffects = 0;
static void *g_pfnReal_grDitherMode = 0;
static void *g_pfnReal_grDrawLine = 0;
static void *g_pfnReal_grDrawPlanarPolygon = 0;
static void *g_pfnReal_grDrawPlanarPolygonVertexList = 0;
static void *g_pfnReal_grDrawPoint = 0;
static void *g_pfnReal_grDrawPolygon = 0;
static void *g_pfnReal_grDrawPolygonVertexList = 0;
static void *g_pfnReal_grDrawTriangle = 0;
static void *g_pfnReal_grErrorSetCallback = 0;
static void *g_pfnReal_grFogColorValue = 0;
static void *g_pfnReal_grFogMode = 0;
static void *g_pfnReal_grFogTable = 0;
static void *g_pfnReal_grGammaCorrectionValue = 0;
static void *g_pfnReal_grGlideGetState = 0;
static void *g_pfnReal_grGlideGetVersion = 0;
static void *g_pfnReal_grGlideInit = 0;
static void *g_pfnReal_grGlideSetState = 0;
static void *g_pfnReal_grGlideShamelessPlug = 0;
static void *g_pfnReal_grGlideShutdown = 0;
static void *g_pfnReal_grHints = 0;
static void *g_pfnReal_grLfbConstantAlpha = 0;
static void *g_pfnReal_grLfbConstantDepth = 0;
static void *g_pfnReal_grLfbLock = 0;
static void *g_pfnReal_grLfbReadRegion = 0;
static void *g_pfnReal_grLfbUnlock = 0;
static void *g_pfnReal_grLfbWriteColorFormat = 0;
static void *g_pfnReal_grLfbWriteColorSwizzle = 0;
static void *g_pfnReal_grLfbWriteRegion = 0;
static void *g_pfnReal_grRenderBuffer = 0;
static void *g_pfnReal_grResetTriStats = 0;
static void *g_pfnReal_grSplash = 0;
static void *g_pfnReal_grSstControl = 0;
static void *g_pfnReal_grSstIdle = 0;
static void *g_pfnReal_grSstIsBusy = 0;
static void *g_pfnReal_grSstOrigin = 0;
static void *g_pfnReal_grSstPerfStats = 0;
static void *g_pfnReal_grSstQueryBoards = 0;
static void *g_pfnReal_grSstQueryHardware = 0;
static void *g_pfnReal_grSstResetPerfStats = 0;
static void *g_pfnReal_grSstScreenHeight = 0;
static void *g_pfnReal_grSstScreenWidth = 0;
static void *g_pfnReal_grSstSelect = 0;
static void *g_pfnReal_grSstStatus = 0;
static void *g_pfnReal_grSstVRetraceOn = 0;
static void *g_pfnReal_grSstVideoLine = 0;
static void *g_pfnReal_grSstWinClose = 0;
static void *g_pfnReal_grSstWinOpen = 0;
static void *g_pfnReal_grTexCalcMemRequired = 0;
static void *g_pfnReal_grTexClampMode = 0;
static void *g_pfnReal_grTexCombine = 0;
static void *g_pfnReal_grTexCombineFunction = 0;
static void *g_pfnReal_grTexDetailControl = 0;
static void *g_pfnReal_grTexDownloadMipMap = 0;
static void *g_pfnReal_grTexDownloadMipMapLevel = 0;
static void *g_pfnReal_grTexDownloadMipMapLevelPartial = 0;
static void *g_pfnReal_grTexDownloadTable = 0;
static void *g_pfnReal_grTexDownloadTablePartial = 0;
static void *g_pfnReal_grTexFilterMode = 0;
static void *g_pfnReal_grTexLodBiasValue = 0;
static void *g_pfnReal_grTexMaxAddress = 0;
static void *g_pfnReal_grTexMinAddress = 0;
static void *g_pfnReal_grTexMipMapMode = 0;
static void *g_pfnReal_grTexMultibase = 0;
static void *g_pfnReal_grTexMultibaseAddress = 0;
static void *g_pfnReal_grTexNCCTable = 0;
static void *g_pfnReal_grTexSource = 0;
static void *g_pfnReal_grTexTextureMemRequired = 0;
static void *g_pfnReal_grTriStats = 0;
static void *g_pfnReal_gu3dfGetInfo = 0;
static void *g_pfnReal_gu3dfLoad = 0;
static void *g_pfnReal_guAADrawTriangleWithClip = 0;
static void *g_pfnReal_guAlphaSource = 0;
static void *g_pfnReal_guColorCombineFunction = 0;
static void *g_pfnReal_guDrawPolygonVertexListWithClip = 0;
static void *g_pfnReal_guDrawTriangleWithClip = 0;
static void *g_pfnReal_guEncodeRLE16 = 0;
static void *g_pfnReal_guEndianSwapBytes = 0;
static void *g_pfnReal_guEndianSwapWords = 0;
static void *g_pfnReal_guFogGenerateExp = 0;
static void *g_pfnReal_guFogGenerateExp2 = 0;
static void *g_pfnReal_guFogGenerateLinear = 0;
static void *g_pfnReal_guFogTableIndexToW = 0;
static void *g_pfnReal_guTexAllocateMemory = 0;
static void *g_pfnReal_guTexChangeAttributes = 0;
static void *g_pfnReal_guTexCombineFunction = 0;
static void *g_pfnReal_guTexCreateColorMipMap = 0;
static void *g_pfnReal_guTexDownloadMipMap = 0;
static void *g_pfnReal_guTexDownloadMipMapLevel = 0;
static void *g_pfnReal_guTexGetCurrentMipMap = 0;
static void *g_pfnReal_guTexGetMipMapInfo = 0;
static void *g_pfnReal_guTexMemQueryAvail = 0;
static void *g_pfnReal_guTexMemReset = 0;
static void *g_pfnReal_guTexSource = 0;

void __stdcall ConvertAndDownloadRle(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, FxU8 * arg7, long arg8, FxU32 arg9, FxU32 arg10, FxU32 arg11, FxU32 arg12, FxU32 arg13, FxU32 arg14, FxU16 * arg15)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int, int, int, void *, int, int, int, int, int, int, int, void *);
    GLIDE_LOG_NAME("ConvertAndDownloadRle");
    if (g_pfnReal_ConvertAndDownloadRle == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_ConvertAndDownloadRle)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (void *) arg7, (int) arg8, (int) arg9, (int) arg10, (int) arg11, (int) arg12, (int) arg13, (int) arg14, (void *) arg15);
}

void __stdcall grAADrawLine(const GrVertex * arg0, const GrVertex * arg1)
{
    typedef void (__stdcall *PFN_real)(void *, void *);
    GLIDE_LOG_NAME("grAADrawLine");
    if (g_pfnReal_grAADrawLine == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAADrawLine)((void *) arg0, (void *) arg1);
}

void __stdcall grAADrawPoint(const GrVertex * arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grAADrawPoint");
    if (g_pfnReal_grAADrawPoint == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAADrawPoint)((void *) arg0);
}

void __stdcall grAADrawPolygon(const int arg0, const int arg1[], const GrVertex arg2[])
{
    typedef void (__stdcall *PFN_real)(int, void *, void *);
    GLIDE_LOG_NAME("grAADrawPolygon");
    if (g_pfnReal_grAADrawPolygon == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAADrawPolygon)((int) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall grAADrawPolygonVertexList(const int arg0, const GrVertex arg1[])
{
    typedef void (__stdcall *PFN_real)(int, void *);
    GLIDE_LOG_NAME("grAADrawPolygonVertexList");
    if (g_pfnReal_grAADrawPolygonVertexList == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAADrawPolygonVertexList)((int) arg0, (void *) arg1);
}

void __stdcall grAADrawTriangle(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2, FxBool arg3, FxBool arg4, FxBool arg5)
{
    typedef void (__stdcall *PFN_real)(void *, void *, void *, int, int, int);
    GLIDE_LOG_NAME("grAADrawTriangle");
    if (g_pfnReal_grAADrawTriangle == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAADrawTriangle)((void *) arg0, (void *) arg1, (void *) arg2, (int) arg3, (int) arg4, (int) arg5);
}

void __stdcall grAlphaBlendFunction(GrAlphaBlendFnc_t arg0, GrAlphaBlendFnc_t arg1, GrAlphaBlendFnc_t arg2, GrAlphaBlendFnc_t arg3)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int);
    GLIDE_LOG_CALL("grAlphaBlendFunction", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grAlphaBlendFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAlphaBlendFunction)((int) arg0, (int) arg1, (int) arg2, (int) arg3);
}

void __stdcall grAlphaCombine(GrCombineFunction_t arg0, GrCombineFactor_t arg1, GrCombineLocal_t arg2, GrCombineOther_t arg3, FxBool arg4)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int);
    GLIDE_LOG_CALL("grAlphaCombine", 5, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grAlphaCombine == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAlphaCombine)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4);
}

void __stdcall grAlphaControlsITRGBLighting(FxBool arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grAlphaControlsITRGBLighting", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaControlsITRGBLighting == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAlphaControlsITRGBLighting)((int) arg0);
}

void __stdcall grAlphaTestFunction(GrCmpFnc_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grAlphaTestFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaTestFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAlphaTestFunction)((int) arg0);
}

void __stdcall grAlphaTestReferenceValue(GrAlpha_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grAlphaTestReferenceValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaTestReferenceValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grAlphaTestReferenceValue)((int) arg0);
}

void __stdcall grBufferClear(GrColor_t arg0, GrAlpha_t arg1, FxU16 arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, int);
    GLIDE_LOG_CALL("grBufferClear", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grBufferClear == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grBufferClear)((int) arg0, (int) arg1, (int) arg2);
}

int __stdcall grBufferNumPending(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grBufferNumPending");
    if (g_pfnReal_grBufferNumPending == 0)
    {
        return 0;
    }
    return (int) ((PFN_real) g_pfnReal_grBufferNumPending)();
}

void __stdcall grBufferSwap(int arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grBufferSwap", 1, (unsigned int) arg0);
    if (g_pfnReal_grBufferSwap == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grBufferSwap)((int) arg0);
}

void __stdcall grCheckForRoom(FxI32 arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("grCheckForRoom");
    if (g_pfnReal_grCheckForRoom == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grCheckForRoom)((int) arg0);
}

void __stdcall grChromakeyMode(GrChromakeyMode_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grChromakeyMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grChromakeyMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grChromakeyMode)((int) arg0);
}

void __stdcall grChromakeyValue(GrColor_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grChromakeyValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grChromakeyValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grChromakeyValue)((int) arg0);
}

void __stdcall grClipWindow(FxU32 arg0, FxU32 arg1, FxU32 arg2, FxU32 arg3)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int);
    GLIDE_LOG_CALL("grClipWindow", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grClipWindow == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grClipWindow)((int) arg0, (int) arg1, (int) arg2, (int) arg3);
}

void __stdcall grColorCombine(GrCombineFunction_t arg0, GrCombineFactor_t arg1, GrCombineLocal_t arg2, GrCombineOther_t arg3, FxBool arg4)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int);
    GLIDE_LOG_CALL("grColorCombine", 5, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grColorCombine == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grColorCombine)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4);
}

void __stdcall grColorMask(FxBool arg0, FxBool arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grColorMask", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grColorMask == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grColorMask)((int) arg0, (int) arg1);
}

void __stdcall grConstantColorValue(GrColor_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grConstantColorValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grConstantColorValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grConstantColorValue)((int) arg0);
}

void __stdcall grConstantColorValue4(float arg0, float arg1, float arg2, float arg3)
{
    typedef void (__stdcall *PFN_real)(float, float, float, float);
    GLIDE_LOG_CALL("grConstantColorValue4", 4, GlideHardware_FloatBits(arg0), GlideHardware_FloatBits(arg1), GlideHardware_FloatBits(arg2), GlideHardware_FloatBits(arg3));
    if (g_pfnReal_grConstantColorValue4 == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grConstantColorValue4)(arg0, arg1, arg2, arg3);
}

void __stdcall grCullMode(GrCullMode_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("grCullMode");
    if (g_pfnReal_grCullMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grCullMode)((int) arg0);
}

void __stdcall grDepthBiasLevel(FxI16 arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grDepthBiasLevel", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBiasLevel == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDepthBiasLevel)((int) arg0);
}

void __stdcall grDepthBufferFunction(GrCmpFnc_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grDepthBufferFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBufferFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDepthBufferFunction)((int) arg0);
}

void __stdcall grDepthBufferMode(GrDepthBufferMode_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grDepthBufferMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBufferMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDepthBufferMode)((int) arg0);
}

void __stdcall grDepthMask(FxBool arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grDepthMask", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthMask == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDepthMask)((int) arg0);
}

void __stdcall grDisableAllEffects(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grDisableAllEffects");
    if (g_pfnReal_grDisableAllEffects == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDisableAllEffects)();
}

void __stdcall grDitherMode(GrDitherMode_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("grDitherMode");
    if (g_pfnReal_grDitherMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDitherMode)((int) arg0);
}

void __stdcall grDrawLine(const GrVertex * arg0, const GrVertex * arg1)
{
    typedef void (__stdcall *PFN_real)(void *, void *);
    GLIDE_LOG_NAME("grDrawLine");
    if (g_pfnReal_grDrawLine == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawLine)((void *) arg0, (void *) arg1);
}

void __stdcall grDrawPlanarPolygon(int arg0, const int arg1[], const GrVertex arg2[])
{
    typedef void (__stdcall *PFN_real)(int, void *, void *);
    GLIDE_LOG_NAME("grDrawPlanarPolygon");
    if (g_pfnReal_grDrawPlanarPolygon == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawPlanarPolygon)((int) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall grDrawPlanarPolygonVertexList(int arg0, const GrVertex arg1[])
{
    typedef void (__stdcall *PFN_real)(int, void *);
    GLIDE_LOG_NAME("grDrawPlanarPolygonVertexList");
    if (g_pfnReal_grDrawPlanarPolygonVertexList == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawPlanarPolygonVertexList)((int) arg0, (void *) arg1);
}

void __stdcall grDrawPoint(const GrVertex * arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grDrawPoint");
    if (g_pfnReal_grDrawPoint == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawPoint)((void *) arg0);
}

void __stdcall grDrawPolygon(int arg0, const int arg1[], const GrVertex arg2[])
{
    typedef void (__stdcall *PFN_real)(int, void *, void *);
    GLIDE_LOG_NAME("grDrawPolygon");
    if (g_pfnReal_grDrawPolygon == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawPolygon)((int) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall grDrawPolygonVertexList(int arg0, const GrVertex arg1[])
{
    typedef void (__stdcall *PFN_real)(int, void *);
    GLIDE_LOG_NAME("grDrawPolygonVertexList");
    if (g_pfnReal_grDrawPolygonVertexList == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawPolygonVertexList)((int) arg0, (void *) arg1);
}

void __stdcall grDrawTriangle(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    typedef void (__stdcall *PFN_real)(void *, void *, void *);
    GLIDE_LOG_NAME("grDrawTriangle");
    if (g_pfnReal_grDrawTriangle == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grDrawTriangle)((void *) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall grErrorSetCallback(GrErrorCallbackFnc_t arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grErrorSetCallback");
    if (g_pfnReal_grErrorSetCallback == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grErrorSetCallback)((void *) arg0);
}

void __stdcall grFogColorValue(GrColor_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grFogColorValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grFogColorValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grFogColorValue)((int) arg0);
}

void __stdcall grFogMode(GrFogMode_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grFogMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grFogMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grFogMode)((int) arg0);
}

void __stdcall grFogTable(const GrFog_t arg0[])
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grFogTable");
    if (g_pfnReal_grFogTable == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grFogTable)((void *) arg0);
}

void __stdcall grGammaCorrectionValue(float arg0)
{
    typedef void (__stdcall *PFN_real)(float);
    GLIDE_LOG_CALL("grGammaCorrectionValue", 1, GlideHardware_FloatBits(arg0));
    if (g_pfnReal_grGammaCorrectionValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGammaCorrectionValue)(arg0);
}

void __stdcall grGlideGetState(GrState * arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grGlideGetState");
    if (g_pfnReal_grGlideGetState == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideGetState)((void *) arg0);
}

void __stdcall grGlideGetVersion(char arg0[80])
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grGlideGetVersion");
    if (g_pfnReal_grGlideGetVersion == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideGetVersion)((void *) arg0);
}

void __stdcall grGlideInit(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grGlideInit");
    if (g_pfnReal_grGlideInit == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideInit)();
}

void __stdcall grGlideSetState(const GrState * arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grGlideSetState");
    if (g_pfnReal_grGlideSetState == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideSetState)((void *) arg0);
}

void __stdcall grGlideShamelessPlug(const FxBool arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grGlideShamelessPlug", 1, (unsigned int) arg0);
    if (g_pfnReal_grGlideShamelessPlug == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideShamelessPlug)((int) arg0);
}

void __stdcall grGlideShutdown(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grGlideShutdown");
    if (g_pfnReal_grGlideShutdown == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grGlideShutdown)();
}

void __stdcall grHints(GrHint_t arg0, FxU32 arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grHints", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grHints == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grHints)((int) arg0, (int) arg1);
}

void __stdcall grLfbConstantAlpha(GrAlpha_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grLfbConstantAlpha", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbConstantAlpha == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grLfbConstantAlpha)((int) arg0);
}

void __stdcall grLfbConstantDepth(FxU16 arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grLfbConstantDepth", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbConstantDepth == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grLfbConstantDepth)((int) arg0);
}

FxBool __stdcall grLfbLock(GrLock_t arg0, GrBuffer_t arg1, GrLfbWriteMode_t arg2, GrOriginLocation_t arg3, FxBool arg4, GrLfbInfo_t * arg5)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, void *);
    GLIDE_LOG_NAME("grLfbLock");
    if (g_pfnReal_grLfbLock == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grLfbLock)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (void *) arg5);
}

FxBool __stdcall grLfbReadRegion(GrBuffer_t arg0, FxU32 arg1, FxU32 arg2, FxU32 arg3, FxU32 arg4, FxU32 arg5, void * arg6)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, int, void *);
    GLIDE_LOG_NAME("grLfbReadRegion");
    if (g_pfnReal_grLfbReadRegion == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grLfbReadRegion)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (void *) arg6);
}

FxBool __stdcall grLfbUnlock(GrLock_t arg0, GrBuffer_t arg1)
{
    typedef int (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_NAME("grLfbUnlock");
    if (g_pfnReal_grLfbUnlock == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grLfbUnlock)((int) arg0, (int) arg1);
}

void __stdcall grLfbWriteColorFormat(GrColorFormat_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grLfbWriteColorFormat", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbWriteColorFormat == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grLfbWriteColorFormat)((int) arg0);
}

void __stdcall grLfbWriteColorSwizzle(FxBool arg0, FxBool arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grLfbWriteColorSwizzle", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grLfbWriteColorSwizzle == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grLfbWriteColorSwizzle)((int) arg0, (int) arg1);
}

FxBool __stdcall grLfbWriteRegion(GrBuffer_t arg0, FxU32 arg1, FxU32 arg2, GrLfbSrcFmt_t arg3, FxU32 arg4, FxU32 arg5, FxI32 arg6, void * arg7)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, int, int, void *);
    GLIDE_LOG_NAME("grLfbWriteRegion");
    if (g_pfnReal_grLfbWriteRegion == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grLfbWriteRegion)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (void *) arg7);
}

void __stdcall grRenderBuffer(GrBuffer_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grRenderBuffer", 1, (unsigned int) arg0);
    if (g_pfnReal_grRenderBuffer == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grRenderBuffer)((int) arg0);
}

void __stdcall grResetTriStats(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grResetTriStats");
    if (g_pfnReal_grResetTriStats == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grResetTriStats)();
}

void __stdcall grSplash(float arg0, float arg1, float arg2, float arg3, FxU32 arg4)
{
    typedef void (__stdcall *PFN_real)(float, float, float, float, int);
    GLIDE_LOG_NAME("grSplash");
    if (g_pfnReal_grSplash == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSplash)(arg0, arg1, arg2, arg3, (int) arg4);
}

FxBool __stdcall grSstControl(FxU32 arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("grSstControl");
    if (g_pfnReal_grSstControl == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstControl)((int) arg0);
}

void __stdcall grSstIdle(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstIdle");
    if (g_pfnReal_grSstIdle == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstIdle)();
}

FxBool __stdcall grSstIsBusy(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstIsBusy");
    if (g_pfnReal_grSstIsBusy == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstIsBusy)();
}

void __stdcall grSstOrigin(GrOriginLocation_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grSstOrigin", 1, (unsigned int) arg0);
    if (g_pfnReal_grSstOrigin == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstOrigin)((int) arg0);
}

void __stdcall grSstPerfStats(GrSstPerfStats_t * arg0)
{
    typedef void (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grSstPerfStats");
    if (g_pfnReal_grSstPerfStats == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstPerfStats)((void *) arg0);
}

FxBool __stdcall grSstQueryBoards(GrHwConfiguration * arg0)
{
    typedef int (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grSstQueryBoards");
    if (g_pfnReal_grSstQueryBoards == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstQueryBoards)((void *) arg0);
}

FxBool __stdcall grSstQueryHardware(GrHwConfiguration * arg0)
{
    typedef int (__stdcall *PFN_real)(void *);
    GLIDE_LOG_NAME("grSstQueryHardware");
    if (g_pfnReal_grSstQueryHardware == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstQueryHardware)((void *) arg0);
}

void __stdcall grSstResetPerfStats(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstResetPerfStats");
    if (g_pfnReal_grSstResetPerfStats == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstResetPerfStats)();
}

FxU32 __stdcall grSstScreenHeight(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstScreenHeight");
    if (g_pfnReal_grSstScreenHeight == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grSstScreenHeight)();
}

FxU32 __stdcall grSstScreenWidth(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstScreenWidth");
    if (g_pfnReal_grSstScreenWidth == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grSstScreenWidth)();
}

void __stdcall grSstSelect(int arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grSstSelect", 1, (unsigned int) arg0);
    if (g_pfnReal_grSstSelect == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstSelect)((int) arg0);
}

FxU32 __stdcall grSstStatus(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstStatus");
    if (g_pfnReal_grSstStatus == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grSstStatus)();
}

FxBool __stdcall grSstVRetraceOn(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstVRetraceOn");
    if (g_pfnReal_grSstVRetraceOn == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstVRetraceOn)();
}

FxU32 __stdcall grSstVideoLine(void)
{
    typedef int (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstVideoLine");
    if (g_pfnReal_grSstVideoLine == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grSstVideoLine)();
}

void __stdcall grSstWinClose(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("grSstWinClose");
    if (g_pfnReal_grSstWinClose == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grSstWinClose)();
}

FxBool __stdcall grSstWinOpen(FxU32 arg0, GrScreenResolution_t arg1, GrScreenRefresh_t arg2, GrColorFormat_t arg3, GrOriginLocation_t arg4, int arg5, int arg6)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, int, int);
    GLIDE_LOG_CALL("grSstWinOpen", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grSstWinOpen == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_grSstWinOpen)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6);
}

FxU32 __stdcall grTexCalcMemRequired(GrLOD_t arg0, GrLOD_t arg1, GrAspectRatio_t arg2, GrTextureFormat_t arg3)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int);
    GLIDE_LOG_CALL("grTexCalcMemRequired", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grTexCalcMemRequired == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grTexCalcMemRequired)((int) arg0, (int) arg1, (int) arg2, (int) arg3);
}

void __stdcall grTexClampMode(GrChipID_t arg0, GrTextureClampMode_t arg1, GrTextureClampMode_t arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, int);
    GLIDE_LOG_CALL("grTexClampMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexClampMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexClampMode)((int) arg0, (int) arg1, (int) arg2);
}

void __stdcall grTexCombine(GrChipID_t arg0, GrCombineFunction_t arg1, GrCombineFactor_t arg2, GrCombineFunction_t arg3, GrCombineFactor_t arg4, FxBool arg5, FxBool arg6)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int, int, int);
    GLIDE_LOG_CALL("grTexCombine", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grTexCombine == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexCombine)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6);
}

void __stdcall grTexCombineFunction(GrChipID_t arg0, GrTextureCombineFnc_t arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grTexCombineFunction", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexCombineFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexCombineFunction)((int) arg0, (int) arg1);
}

void __stdcall grTexDetailControl(GrChipID_t arg0, int arg1, FxU8 arg2, float arg3)
{
    typedef void (__stdcall *PFN_real)(int, int, int, float);
    GLIDE_LOG_CALL("grTexDetailControl", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, GlideHardware_FloatBits(arg3));
    if (g_pfnReal_grTexDetailControl == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDetailControl)((int) arg0, (int) arg1, (int) arg2, arg3);
}

void __stdcall grTexDownloadMipMap(GrChipID_t arg0, FxU32 arg1, FxU32 arg2, GrTexInfo * arg3)
{
    typedef void (__stdcall *PFN_real)(int, int, int, void *);
    GLIDE_LOG_CALL("grTexDownloadMipMap", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexDownloadMipMap == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDownloadMipMap)((int) arg0, (int) arg1, (int) arg2, (void *) arg3);
}

void __stdcall grTexDownloadMipMapLevel(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, void * arg7)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int, int, int, void *);
    GLIDE_LOG_CALL("grTexDownloadMipMapLevel", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grTexDownloadMipMapLevel == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDownloadMipMapLevel)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (void *) arg7);
}

void __stdcall grTexDownloadMipMapLevelPartial(GrChipID_t arg0, FxU32 arg1, GrLOD_t arg2, GrLOD_t arg3, GrAspectRatio_t arg4, GrTextureFormat_t arg5, FxU32 arg6, void * arg7, int arg8, int arg9)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, int, int, int, void *, int, int);
    GLIDE_LOG_CALL("grTexDownloadMipMapLevelPartial", 9, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg8, (unsigned int) arg9);
    if (g_pfnReal_grTexDownloadMipMapLevelPartial == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDownloadMipMapLevelPartial)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (void *) arg7, (int) arg8, (int) arg9);
}

void __stdcall grTexDownloadTable(GrChipID_t arg0, GrTexTable_t arg1, void * arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, void *);
    GLIDE_LOG_CALL("grTexDownloadTable", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexDownloadTable == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDownloadTable)((int) arg0, (int) arg1, (void *) arg2);
}

void __stdcall grTexDownloadTablePartial(GrChipID_t arg0, GrTexTable_t arg1, void * arg2, int arg3, int arg4)
{
    typedef void (__stdcall *PFN_real)(int, int, void *, int, int);
    GLIDE_LOG_CALL("grTexDownloadTablePartial", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grTexDownloadTablePartial == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexDownloadTablePartial)((int) arg0, (int) arg1, (void *) arg2, (int) arg3, (int) arg4);
}

void __stdcall grTexFilterMode(GrChipID_t arg0, GrTextureFilterMode_t arg1, GrTextureFilterMode_t arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, int);
    GLIDE_LOG_CALL("grTexFilterMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexFilterMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexFilterMode)((int) arg0, (int) arg1, (int) arg2);
}

void __stdcall grTexLodBiasValue(GrChipID_t arg0, float arg1)
{
    typedef void (__stdcall *PFN_real)(int, float);
    GLIDE_LOG_CALL("grTexLodBiasValue", 2, (unsigned int) arg0, GlideHardware_FloatBits(arg1));
    if (g_pfnReal_grTexLodBiasValue == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexLodBiasValue)((int) arg0, arg1);
}

FxU32 __stdcall grTexMaxAddress(GrChipID_t arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grTexMaxAddress", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexMaxAddress == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grTexMaxAddress)((int) arg0);
}

FxU32 __stdcall grTexMinAddress(GrChipID_t arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("grTexMinAddress", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexMinAddress == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grTexMinAddress)((int) arg0);
}

void __stdcall grTexMipMapMode(GrChipID_t arg0, GrMipMapMode_t arg1, FxBool arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, int);
    GLIDE_LOG_CALL("grTexMipMapMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexMipMapMode == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexMipMapMode)((int) arg0, (int) arg1, (int) arg2);
}

void __stdcall grTexMultibase(GrChipID_t arg0, FxBool arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grTexMultibase", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexMultibase == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexMultibase)((int) arg0, (int) arg1);
}

void __stdcall grTexMultibaseAddress(GrChipID_t arg0, GrTexBaseRange_t arg1, FxU32 arg2, FxU32 arg3, GrTexInfo * arg4)
{
    typedef void (__stdcall *PFN_real)(int, int, int, int, void *);
    GLIDE_LOG_CALL("grTexMultibaseAddress", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grTexMultibaseAddress == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexMultibaseAddress)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (void *) arg4);
}

void __stdcall grTexNCCTable(GrChipID_t arg0, GrNCCTable_t arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("grTexNCCTable", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexNCCTable == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexNCCTable)((int) arg0, (int) arg1);
}

void __stdcall grTexSource(GrChipID_t arg0, FxU32 arg1, FxU32 arg2, GrTexInfo * arg3)
{
    typedef void (__stdcall *PFN_real)(int, int, int, void *);
    GLIDE_LOG_CALL("grTexSource", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexSource == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTexSource)((int) arg0, (int) arg1, (int) arg2, (void *) arg3);
}

FxU32 __stdcall grTexTextureMemRequired(FxU32 arg0, GrTexInfo * arg1)
{
    typedef int (__stdcall *PFN_real)(int, void *);
    GLIDE_LOG_CALL("grTexTextureMemRequired", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexTextureMemRequired == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_grTexTextureMemRequired)((int) arg0, (void *) arg1);
}

void __stdcall grTriStats(FxU32 * arg0, FxU32 * arg1)
{
    typedef void (__stdcall *PFN_real)(void *, void *);
    GLIDE_LOG_NAME("grTriStats");
    if (g_pfnReal_grTriStats == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_grTriStats)((void *) arg0, (void *) arg1);
}

FxBool __stdcall gu3dfGetInfo(const char * arg0, Gu3dfInfo * arg1)
{
    typedef int (__stdcall *PFN_real)(void *, void *);
    GLIDE_LOG_NAME("gu3dfGetInfo");
    if (g_pfnReal_gu3dfGetInfo == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_gu3dfGetInfo)((void *) arg0, (void *) arg1);
}

FxBool __stdcall gu3dfLoad(const char * arg0, Gu3dfInfo * arg1)
{
    typedef int (__stdcall *PFN_real)(void *, void *);
    GLIDE_LOG_NAME("gu3dfLoad");
    if (g_pfnReal_gu3dfLoad == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_gu3dfLoad)((void *) arg0, (void *) arg1);
}

void __stdcall guAADrawTriangleWithClip(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    typedef void (__stdcall *PFN_real)(void *, void *, void *);
    GLIDE_LOG_NAME("guAADrawTriangleWithClip");
    if (g_pfnReal_guAADrawTriangleWithClip == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guAADrawTriangleWithClip)((void *) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall guAlphaSource(GrAlphaSource_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guAlphaSource", 1, (unsigned int) arg0);
    if (g_pfnReal_guAlphaSource == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guAlphaSource)((int) arg0);
}

void __stdcall guColorCombineFunction(GrColorCombineFnc_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guColorCombineFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_guColorCombineFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guColorCombineFunction)((int) arg0);
}

void __stdcall guDrawPolygonVertexListWithClip(int arg0, const GrVertex arg1[])
{
    typedef void (__stdcall *PFN_real)(int, void *);
    GLIDE_LOG_NAME("guDrawPolygonVertexListWithClip");
    if (g_pfnReal_guDrawPolygonVertexListWithClip == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guDrawPolygonVertexListWithClip)((int) arg0, (void *) arg1);
}

void __stdcall guDrawTriangleWithClip(const GrVertex * arg0, const GrVertex * arg1, const GrVertex * arg2)
{
    typedef void (__stdcall *PFN_real)(void *, void *, void *);
    GLIDE_LOG_NAME("guDrawTriangleWithClip");
    if (g_pfnReal_guDrawTriangleWithClip == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guDrawTriangleWithClip)((void *) arg0, (void *) arg1, (void *) arg2);
}

int __stdcall guEncodeRLE16(void * arg0, void * arg1, FxU32 arg2, FxU32 arg3)
{
    typedef int (__stdcall *PFN_real)(void *, void *, int, int);
    GLIDE_LOG_NAME("guEncodeRLE16");
    if (g_pfnReal_guEncodeRLE16 == 0)
    {
        return 0;
    }
    return (int) ((PFN_real) g_pfnReal_guEncodeRLE16)((void *) arg0, (void *) arg1, (int) arg2, (int) arg3);
}

FxU16 __stdcall guEndianSwapBytes(FxU16 arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("guEndianSwapBytes");
    if (g_pfnReal_guEndianSwapBytes == 0)
    {
        return 0;
    }
    return (FxU16) ((PFN_real) g_pfnReal_guEndianSwapBytes)((int) arg0);
}

FxU32 __stdcall guEndianSwapWords(FxU32 arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("guEndianSwapWords");
    if (g_pfnReal_guEndianSwapWords == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_guEndianSwapWords)((int) arg0);
}

void __stdcall guFogGenerateExp(GrFog_t arg0[], float arg1)
{
    typedef void (__stdcall *PFN_real)(void *, float);
    GLIDE_LOG_NAME("guFogGenerateExp");
    if (g_pfnReal_guFogGenerateExp == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guFogGenerateExp)((void *) arg0, arg1);
}

void __stdcall guFogGenerateExp2(GrFog_t arg0[], float arg1)
{
    typedef void (__stdcall *PFN_real)(void *, float);
    GLIDE_LOG_NAME("guFogGenerateExp2");
    if (g_pfnReal_guFogGenerateExp2 == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guFogGenerateExp2)((void *) arg0, arg1);
}

void __stdcall guFogGenerateLinear(GrFog_t arg0[], float arg1, float arg2)
{
    typedef void (__stdcall *PFN_real)(void *, float, float);
    GLIDE_LOG_NAME("guFogGenerateLinear");
    if (g_pfnReal_guFogGenerateLinear == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guFogGenerateLinear)((void *) arg0, arg1, arg2);
}

float __stdcall guFogTableIndexToW(int arg0)
{
    typedef float (__stdcall *PFN_real)(int);
    GLIDE_LOG_NAME("guFogTableIndexToW");
    if (g_pfnReal_guFogTableIndexToW == 0)
    {
        return 0.0f;
    }
    return (float) ((PFN_real) g_pfnReal_guFogTableIndexToW)((int) arg0);
}

GrMipMapId_t __stdcall guTexAllocateMemory(GrChipID_t arg0, FxU8 arg1, int arg2, int arg3, GrTextureFormat_t arg4, GrMipMapMode_t arg5, GrLOD_t arg6, GrLOD_t arg7, GrAspectRatio_t arg8, GrTextureClampMode_t arg9, GrTextureClampMode_t arg10, GrTextureFilterMode_t arg11, GrTextureFilterMode_t arg12, float arg13, FxBool arg14)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, int, int, int, int, int, int, int, int, float, int);
    GLIDE_LOG_CALL("guTexAllocateMemory", 15, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg7, (unsigned int) arg8, (unsigned int) arg9, (unsigned int) arg10, (unsigned int) arg11, (unsigned int) arg12, GlideHardware_FloatBits(arg13), (unsigned int) arg14);
    if (g_pfnReal_guTexAllocateMemory == 0)
    {
        return 0;
    }
    return (GrMipMapId_t) ((PFN_real) g_pfnReal_guTexAllocateMemory)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (int) arg7, (int) arg8, (int) arg9, (int) arg10, (int) arg11, (int) arg12, arg13, (int) arg14);
}

FxBool __stdcall guTexChangeAttributes(GrMipMapId_t arg0, int arg1, int arg2, GrTextureFormat_t arg3, GrMipMapMode_t arg4, GrLOD_t arg5, GrLOD_t arg6, GrAspectRatio_t arg7, GrTextureClampMode_t arg8, GrTextureClampMode_t arg9, GrTextureFilterMode_t arg10, GrTextureFilterMode_t arg11)
{
    typedef int (__stdcall *PFN_real)(int, int, int, int, int, int, int, int, int, int, int, int);
    GLIDE_LOG_CALL("guTexChangeAttributes", 12, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg7, (unsigned int) arg8, (unsigned int) arg9, (unsigned int) arg10, (unsigned int) arg11);
    if (g_pfnReal_guTexChangeAttributes == 0)
    {
        return 0;
    }
    return (FxBool) ((PFN_real) g_pfnReal_guTexChangeAttributes)((int) arg0, (int) arg1, (int) arg2, (int) arg3, (int) arg4, (int) arg5, (int) arg6, (int) arg7, (int) arg8, (int) arg9, (int) arg10, (int) arg11);
}

void __stdcall guTexCombineFunction(GrChipID_t arg0, GrTextureCombineFnc_t arg1)
{
    typedef void (__stdcall *PFN_real)(int, int);
    GLIDE_LOG_CALL("guTexCombineFunction", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_guTexCombineFunction == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guTexCombineFunction)((int) arg0, (int) arg1);
}

FxU16 * __stdcall guTexCreateColorMipMap(void)
{
    typedef void * (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("guTexCreateColorMipMap");
    if (g_pfnReal_guTexCreateColorMipMap == 0)
    {
        return NULL;
    }
    return (FxU16 *) ((PFN_real) g_pfnReal_guTexCreateColorMipMap)();
}

void __stdcall guTexDownloadMipMap(GrMipMapId_t arg0, const void * arg1, const GuNccTable * arg2)
{
    typedef void (__stdcall *PFN_real)(int, void *, void *);
    GLIDE_LOG_CALL("guTexDownloadMipMap", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexDownloadMipMap == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guTexDownloadMipMap)((int) arg0, (void *) arg1, (void *) arg2);
}

void __stdcall guTexDownloadMipMapLevel(GrMipMapId_t arg0, GrLOD_t arg1, const void ** arg2)
{
    typedef void (__stdcall *PFN_real)(int, int, void *);
    GLIDE_LOG_CALL("guTexDownloadMipMapLevel", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_guTexDownloadMipMapLevel == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guTexDownloadMipMapLevel)((int) arg0, (int) arg1, (void *) arg2);
}

GrMipMapId_t __stdcall guTexGetCurrentMipMap(GrChipID_t arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guTexGetCurrentMipMap", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexGetCurrentMipMap == 0)
    {
        return 0;
    }
    return (GrMipMapId_t) ((PFN_real) g_pfnReal_guTexGetCurrentMipMap)((int) arg0);
}

GrMipMapInfo * __stdcall guTexGetMipMapInfo(GrMipMapId_t arg0)
{
    typedef void * (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guTexGetMipMapInfo", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexGetMipMapInfo == 0)
    {
        return NULL;
    }
    return (GrMipMapInfo *) ((PFN_real) g_pfnReal_guTexGetMipMapInfo)((int) arg0);
}

FxU32 __stdcall guTexMemQueryAvail(GrChipID_t arg0)
{
    typedef int (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guTexMemQueryAvail", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexMemQueryAvail == 0)
    {
        return 0;
    }
    return (FxU32) ((PFN_real) g_pfnReal_guTexMemQueryAvail)((int) arg0);
}

void __stdcall guTexMemReset(void)
{
    typedef void (__stdcall *PFN_real)(void);
    GLIDE_LOG_NAME("guTexMemReset");
    if (g_pfnReal_guTexMemReset == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guTexMemReset)();
}

void __stdcall guTexSource(GrMipMapId_t arg0)
{
    typedef void (__stdcall *PFN_real)(int);
    GLIDE_LOG_CALL("guTexSource", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexSource == 0)
    {
        return;
    }
    ((PFN_real) g_pfnReal_guTexSource)((int) arg0);
}

const GlideHardwareImport g_rgHardwareImports[] =
{
    { "ConvertAndDownloadRle", 64, (void **) &g_pfnReal_ConvertAndDownloadRle },
    { "grAADrawLine", 8, (void **) &g_pfnReal_grAADrawLine },
    { "grAADrawPoint", 4, (void **) &g_pfnReal_grAADrawPoint },
    { "grAADrawPolygon", 12, (void **) &g_pfnReal_grAADrawPolygon },
    { "grAADrawPolygonVertexList", 8, (void **) &g_pfnReal_grAADrawPolygonVertexList },
    { "grAADrawTriangle", 24, (void **) &g_pfnReal_grAADrawTriangle },
    { "grAlphaBlendFunction", 16, (void **) &g_pfnReal_grAlphaBlendFunction },
    { "grAlphaCombine", 20, (void **) &g_pfnReal_grAlphaCombine },
    { "grAlphaControlsITRGBLighting", 4, (void **) &g_pfnReal_grAlphaControlsITRGBLighting },
    { "grAlphaTestFunction", 4, (void **) &g_pfnReal_grAlphaTestFunction },
    { "grAlphaTestReferenceValue", 4, (void **) &g_pfnReal_grAlphaTestReferenceValue },
    { "grBufferClear", 12, (void **) &g_pfnReal_grBufferClear },
    { "grBufferNumPending", 0, (void **) &g_pfnReal_grBufferNumPending },
    { "grBufferSwap", 4, (void **) &g_pfnReal_grBufferSwap },
    { "grCheckForRoom", 4, (void **) &g_pfnReal_grCheckForRoom },
    { "grChromakeyMode", 4, (void **) &g_pfnReal_grChromakeyMode },
    { "grChromakeyValue", 4, (void **) &g_pfnReal_grChromakeyValue },
    { "grClipWindow", 16, (void **) &g_pfnReal_grClipWindow },
    { "grColorCombine", 20, (void **) &g_pfnReal_grColorCombine },
    { "grColorMask", 8, (void **) &g_pfnReal_grColorMask },
    { "grConstantColorValue", 4, (void **) &g_pfnReal_grConstantColorValue },
    { "grConstantColorValue4", 16, (void **) &g_pfnReal_grConstantColorValue4 },
    { "grCullMode", 4, (void **) &g_pfnReal_grCullMode },
    { "grDepthBiasLevel", 4, (void **) &g_pfnReal_grDepthBiasLevel },
    { "grDepthBufferFunction", 4, (void **) &g_pfnReal_grDepthBufferFunction },
    { "grDepthBufferMode", 4, (void **) &g_pfnReal_grDepthBufferMode },
    { "grDepthMask", 4, (void **) &g_pfnReal_grDepthMask },
    { "grDisableAllEffects", 0, (void **) &g_pfnReal_grDisableAllEffects },
    { "grDitherMode", 4, (void **) &g_pfnReal_grDitherMode },
    { "grDrawLine", 8, (void **) &g_pfnReal_grDrawLine },
    { "grDrawPlanarPolygon", 12, (void **) &g_pfnReal_grDrawPlanarPolygon },
    { "grDrawPlanarPolygonVertexList", 8, (void **) &g_pfnReal_grDrawPlanarPolygonVertexList },
    { "grDrawPoint", 4, (void **) &g_pfnReal_grDrawPoint },
    { "grDrawPolygon", 12, (void **) &g_pfnReal_grDrawPolygon },
    { "grDrawPolygonVertexList", 8, (void **) &g_pfnReal_grDrawPolygonVertexList },
    { "grDrawTriangle", 12, (void **) &g_pfnReal_grDrawTriangle },
    { "grErrorSetCallback", 4, (void **) &g_pfnReal_grErrorSetCallback },
    { "grFogColorValue", 4, (void **) &g_pfnReal_grFogColorValue },
    { "grFogMode", 4, (void **) &g_pfnReal_grFogMode },
    { "grFogTable", 4, (void **) &g_pfnReal_grFogTable },
    { "grGammaCorrectionValue", 4, (void **) &g_pfnReal_grGammaCorrectionValue },
    { "grGlideGetState", 4, (void **) &g_pfnReal_grGlideGetState },
    { "grGlideGetVersion", 4, (void **) &g_pfnReal_grGlideGetVersion },
    { "grGlideInit", 0, (void **) &g_pfnReal_grGlideInit },
    { "grGlideSetState", 4, (void **) &g_pfnReal_grGlideSetState },
    { "grGlideShamelessPlug", 4, (void **) &g_pfnReal_grGlideShamelessPlug },
    { "grGlideShutdown", 0, (void **) &g_pfnReal_grGlideShutdown },
    { "grHints", 8, (void **) &g_pfnReal_grHints },
    { "grLfbConstantAlpha", 4, (void **) &g_pfnReal_grLfbConstantAlpha },
    { "grLfbConstantDepth", 4, (void **) &g_pfnReal_grLfbConstantDepth },
    { "grLfbLock", 24, (void **) &g_pfnReal_grLfbLock },
    { "grLfbReadRegion", 28, (void **) &g_pfnReal_grLfbReadRegion },
    { "grLfbUnlock", 8, (void **) &g_pfnReal_grLfbUnlock },
    { "grLfbWriteColorFormat", 4, (void **) &g_pfnReal_grLfbWriteColorFormat },
    { "grLfbWriteColorSwizzle", 8, (void **) &g_pfnReal_grLfbWriteColorSwizzle },
    { "grLfbWriteRegion", 32, (void **) &g_pfnReal_grLfbWriteRegion },
    { "grRenderBuffer", 4, (void **) &g_pfnReal_grRenderBuffer },
    { "grResetTriStats", 0, (void **) &g_pfnReal_grResetTriStats },
    { "grSplash", 20, (void **) &g_pfnReal_grSplash },
    { "grSstControl", 4, (void **) &g_pfnReal_grSstControl },
    { "grSstIdle", 0, (void **) &g_pfnReal_grSstIdle },
    { "grSstIsBusy", 0, (void **) &g_pfnReal_grSstIsBusy },
    { "grSstOrigin", 4, (void **) &g_pfnReal_grSstOrigin },
    { "grSstPerfStats", 4, (void **) &g_pfnReal_grSstPerfStats },
    { "grSstQueryBoards", 4, (void **) &g_pfnReal_grSstQueryBoards },
    { "grSstQueryHardware", 4, (void **) &g_pfnReal_grSstQueryHardware },
    { "grSstResetPerfStats", 0, (void **) &g_pfnReal_grSstResetPerfStats },
    { "grSstScreenHeight", 0, (void **) &g_pfnReal_grSstScreenHeight },
    { "grSstScreenWidth", 0, (void **) &g_pfnReal_grSstScreenWidth },
    { "grSstSelect", 4, (void **) &g_pfnReal_grSstSelect },
    { "grSstStatus", 0, (void **) &g_pfnReal_grSstStatus },
    { "grSstVRetraceOn", 0, (void **) &g_pfnReal_grSstVRetraceOn },
    { "grSstVideoLine", 0, (void **) &g_pfnReal_grSstVideoLine },
    { "grSstWinClose", 0, (void **) &g_pfnReal_grSstWinClose },
    { "grSstWinOpen", 28, (void **) &g_pfnReal_grSstWinOpen },
    { "grTexCalcMemRequired", 16, (void **) &g_pfnReal_grTexCalcMemRequired },
    { "grTexClampMode", 12, (void **) &g_pfnReal_grTexClampMode },
    { "grTexCombine", 28, (void **) &g_pfnReal_grTexCombine },
    { "grTexCombineFunction", 8, (void **) &g_pfnReal_grTexCombineFunction },
    { "grTexDetailControl", 16, (void **) &g_pfnReal_grTexDetailControl },
    { "grTexDownloadMipMap", 16, (void **) &g_pfnReal_grTexDownloadMipMap },
    { "grTexDownloadMipMapLevel", 32, (void **) &g_pfnReal_grTexDownloadMipMapLevel },
    { "grTexDownloadMipMapLevelPartial", 40, (void **) &g_pfnReal_grTexDownloadMipMapLevelPartial },
    { "grTexDownloadTable", 12, (void **) &g_pfnReal_grTexDownloadTable },
    { "grTexDownloadTablePartial", 20, (void **) &g_pfnReal_grTexDownloadTablePartial },
    { "grTexFilterMode", 12, (void **) &g_pfnReal_grTexFilterMode },
    { "grTexLodBiasValue", 8, (void **) &g_pfnReal_grTexLodBiasValue },
    { "grTexMaxAddress", 4, (void **) &g_pfnReal_grTexMaxAddress },
    { "grTexMinAddress", 4, (void **) &g_pfnReal_grTexMinAddress },
    { "grTexMipMapMode", 12, (void **) &g_pfnReal_grTexMipMapMode },
    { "grTexMultibase", 8, (void **) &g_pfnReal_grTexMultibase },
    { "grTexMultibaseAddress", 20, (void **) &g_pfnReal_grTexMultibaseAddress },
    { "grTexNCCTable", 8, (void **) &g_pfnReal_grTexNCCTable },
    { "grTexSource", 16, (void **) &g_pfnReal_grTexSource },
    { "grTexTextureMemRequired", 8, (void **) &g_pfnReal_grTexTextureMemRequired },
    { "grTriStats", 8, (void **) &g_pfnReal_grTriStats },
    { "gu3dfGetInfo", 8, (void **) &g_pfnReal_gu3dfGetInfo },
    { "gu3dfLoad", 8, (void **) &g_pfnReal_gu3dfLoad },
    { "guAADrawTriangleWithClip", 12, (void **) &g_pfnReal_guAADrawTriangleWithClip },
    { "guAlphaSource", 4, (void **) &g_pfnReal_guAlphaSource },
    { "guColorCombineFunction", 4, (void **) &g_pfnReal_guColorCombineFunction },
    { "guDrawPolygonVertexListWithClip", 8, (void **) &g_pfnReal_guDrawPolygonVertexListWithClip },
    { "guDrawTriangleWithClip", 12, (void **) &g_pfnReal_guDrawTriangleWithClip },
    { "guEncodeRLE16", 16, (void **) &g_pfnReal_guEncodeRLE16 },
    { "guEndianSwapBytes", 4, (void **) &g_pfnReal_guEndianSwapBytes },
    { "guEndianSwapWords", 4, (void **) &g_pfnReal_guEndianSwapWords },
    { "guFogGenerateExp", 8, (void **) &g_pfnReal_guFogGenerateExp },
    { "guFogGenerateExp2", 8, (void **) &g_pfnReal_guFogGenerateExp2 },
    { "guFogGenerateLinear", 12, (void **) &g_pfnReal_guFogGenerateLinear },
    { "guFogTableIndexToW", 4, (void **) &g_pfnReal_guFogTableIndexToW },
    { "guTexAllocateMemory", 60, (void **) &g_pfnReal_guTexAllocateMemory },
    { "guTexChangeAttributes", 48, (void **) &g_pfnReal_guTexChangeAttributes },
    { "guTexCombineFunction", 8, (void **) &g_pfnReal_guTexCombineFunction },
    { "guTexCreateColorMipMap", 0, (void **) &g_pfnReal_guTexCreateColorMipMap },
    { "guTexDownloadMipMap", 12, (void **) &g_pfnReal_guTexDownloadMipMap },
    { "guTexDownloadMipMapLevel", 12, (void **) &g_pfnReal_guTexDownloadMipMapLevel },
    { "guTexGetCurrentMipMap", 4, (void **) &g_pfnReal_guTexGetCurrentMipMap },
    { "guTexGetMipMapInfo", 4, (void **) &g_pfnReal_guTexGetMipMapInfo },
    { "guTexMemQueryAvail", 4, (void **) &g_pfnReal_guTexMemQueryAvail },
    { "guTexMemReset", 0, (void **) &g_pfnReal_guTexMemReset },
    { "guTexSource", 4, (void **) &g_pfnReal_guTexSource },
};

const unsigned int g_iHardwareImportCount = 121;

