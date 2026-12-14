
#include <windows.h>
#include "glide_logger.h"

typedef int (__stdcall *PFN_real_ConvertAndDownloadRle)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7, int arg8, int arg9, int arg10, int arg11, int arg12, int arg13, int arg14, void * arg15);
static PFN_real_ConvertAndDownloadRle g_pfnReal_ConvertAndDownloadRle = 0;

int __stdcall ConvertAndDownloadRle_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7, int arg8, int arg9, int arg10, int arg11, int arg12, int arg13, int arg14, void * arg15)
{
    GlideLogger_RecordName("ConvertAndDownloadRle");
    if (g_pfnReal_ConvertAndDownloadRle == 0)
    {
        return 0;
    }
    return g_pfnReal_ConvertAndDownloadRle(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11, arg12, arg13, arg14, arg15);
}

typedef int (__stdcall *PFN_real_grAADrawLine)(void * arg0, void * arg1);
static PFN_real_grAADrawLine g_pfnReal_grAADrawLine = 0;

int __stdcall grAADrawLine_logger(void * arg0, void * arg1)
{
    GlideLogger_RecordName("grAADrawLine");
    if (g_pfnReal_grAADrawLine == 0)
    {
        return 0;
    }
    return g_pfnReal_grAADrawLine(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grAADrawPoint)(void * arg0);
static PFN_real_grAADrawPoint g_pfnReal_grAADrawPoint = 0;

int __stdcall grAADrawPoint_logger(void * arg0)
{
    GlideLogger_RecordName("grAADrawPoint");
    if (g_pfnReal_grAADrawPoint == 0)
    {
        return 0;
    }
    return g_pfnReal_grAADrawPoint(arg0);
}

typedef int (__stdcall *PFN_real_grAADrawPolygon)(int arg0, void * arg1, void * arg2);
static PFN_real_grAADrawPolygon g_pfnReal_grAADrawPolygon = 0;

int __stdcall grAADrawPolygon_logger(int arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("grAADrawPolygon");
    if (g_pfnReal_grAADrawPolygon == 0)
    {
        return 0;
    }
    return g_pfnReal_grAADrawPolygon(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grAADrawPolygonVertexList)(int arg0, void * arg1);
static PFN_real_grAADrawPolygonVertexList g_pfnReal_grAADrawPolygonVertexList = 0;

int __stdcall grAADrawPolygonVertexList_logger(int arg0, void * arg1)
{
    GlideLogger_RecordName("grAADrawPolygonVertexList");
    if (g_pfnReal_grAADrawPolygonVertexList == 0)
    {
        return 0;
    }
    return g_pfnReal_grAADrawPolygonVertexList(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grAADrawTriangle)(void * arg0, void * arg1, void * arg2, int arg3, int arg4, int arg5);
static PFN_real_grAADrawTriangle g_pfnReal_grAADrawTriangle = 0;

int __stdcall grAADrawTriangle_logger(void * arg0, void * arg1, void * arg2, int arg3, int arg4, int arg5)
{
    GlideLogger_RecordName("grAADrawTriangle");
    if (g_pfnReal_grAADrawTriangle == 0)
    {
        return 0;
    }
    return g_pfnReal_grAADrawTriangle(arg0, arg1, arg2, arg3, arg4, arg5);
}

typedef int (__stdcall *PFN_real_grAlphaBlendFunction)(int arg0, int arg1, int arg2, int arg3);
static PFN_real_grAlphaBlendFunction g_pfnReal_grAlphaBlendFunction = 0;

int __stdcall grAlphaBlendFunction_logger(int arg0, int arg1, int arg2, int arg3)
{
    GlideLogger_RecordArgs("grAlphaBlendFunction", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grAlphaBlendFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_grAlphaBlendFunction(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grAlphaCombine)(int arg0, int arg1, int arg2, int arg3, int arg4);
static PFN_real_grAlphaCombine g_pfnReal_grAlphaCombine = 0;

int __stdcall grAlphaCombine_logger(int arg0, int arg1, int arg2, int arg3, int arg4)
{
    GlideLogger_RecordArgs("grAlphaCombine", 5, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grAlphaCombine == 0)
    {
        return 0;
    }
    return g_pfnReal_grAlphaCombine(arg0, arg1, arg2, arg3, arg4);
}

typedef int (__stdcall *PFN_real_grAlphaControlsITRGBLighting)(int arg0);
static PFN_real_grAlphaControlsITRGBLighting g_pfnReal_grAlphaControlsITRGBLighting = 0;

int __stdcall grAlphaControlsITRGBLighting_logger(int arg0)
{
    GlideLogger_RecordArgs("grAlphaControlsITRGBLighting", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaControlsITRGBLighting == 0)
    {
        return 0;
    }
    return g_pfnReal_grAlphaControlsITRGBLighting(arg0);
}

typedef int (__stdcall *PFN_real_grAlphaTestFunction)(int arg0);
static PFN_real_grAlphaTestFunction g_pfnReal_grAlphaTestFunction = 0;

int __stdcall grAlphaTestFunction_logger(int arg0)
{
    GlideLogger_RecordArgs("grAlphaTestFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaTestFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_grAlphaTestFunction(arg0);
}

typedef int (__stdcall *PFN_real_grAlphaTestReferenceValue)(int arg0);
static PFN_real_grAlphaTestReferenceValue g_pfnReal_grAlphaTestReferenceValue = 0;

int __stdcall grAlphaTestReferenceValue_logger(int arg0)
{
    GlideLogger_RecordArgs("grAlphaTestReferenceValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grAlphaTestReferenceValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grAlphaTestReferenceValue(arg0);
}

typedef int (__stdcall *PFN_real_grBufferClear)(int arg0, int arg1, int arg2);
static PFN_real_grBufferClear g_pfnReal_grBufferClear = 0;

int __stdcall grBufferClear_logger(int arg0, int arg1, int arg2)
{
    GlideLogger_RecordArgs("grBufferClear", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grBufferClear == 0)
    {
        return 0;
    }
    return g_pfnReal_grBufferClear(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grBufferNumPending)(void);
static PFN_real_grBufferNumPending g_pfnReal_grBufferNumPending = 0;

int __stdcall grBufferNumPending_logger(void)
{
    GlideLogger_RecordName("grBufferNumPending");
    if (g_pfnReal_grBufferNumPending == 0)
    {
        return 0;
    }
    return g_pfnReal_grBufferNumPending();
}

typedef int (__stdcall *PFN_real_grBufferSwap)(int arg0);
static PFN_real_grBufferSwap g_pfnReal_grBufferSwap = 0;

int __stdcall grBufferSwap_logger(int arg0)
{
    GlideLogger_RecordArgs("grBufferSwap", 1, (unsigned int) arg0);
    if (g_pfnReal_grBufferSwap == 0)
    {
        return 0;
    }
    return g_pfnReal_grBufferSwap(arg0);
}

typedef int (__stdcall *PFN_real_grCheckForRoom)(int arg0);
static PFN_real_grCheckForRoom g_pfnReal_grCheckForRoom = 0;

int __stdcall grCheckForRoom_logger(int arg0)
{
    GlideLogger_RecordName("grCheckForRoom");
    if (g_pfnReal_grCheckForRoom == 0)
    {
        return 0;
    }
    return g_pfnReal_grCheckForRoom(arg0);
}

typedef int (__stdcall *PFN_real_grChromakeyMode)(int arg0);
static PFN_real_grChromakeyMode g_pfnReal_grChromakeyMode = 0;

int __stdcall grChromakeyMode_logger(int arg0)
{
    GlideLogger_RecordArgs("grChromakeyMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grChromakeyMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grChromakeyMode(arg0);
}

typedef int (__stdcall *PFN_real_grChromakeyValue)(int arg0);
static PFN_real_grChromakeyValue g_pfnReal_grChromakeyValue = 0;

int __stdcall grChromakeyValue_logger(int arg0)
{
    GlideLogger_RecordArgs("grChromakeyValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grChromakeyValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grChromakeyValue(arg0);
}

typedef int (__stdcall *PFN_real_grClipWindow)(int arg0, int arg1, int arg2, int arg3);
static PFN_real_grClipWindow g_pfnReal_grClipWindow = 0;

int __stdcall grClipWindow_logger(int arg0, int arg1, int arg2, int arg3)
{
    GlideLogger_RecordArgs("grClipWindow", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grClipWindow == 0)
    {
        return 0;
    }
    return g_pfnReal_grClipWindow(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grColorCombine)(int arg0, int arg1, int arg2, int arg3, int arg4);
static PFN_real_grColorCombine g_pfnReal_grColorCombine = 0;

int __stdcall grColorCombine_logger(int arg0, int arg1, int arg2, int arg3, int arg4)
{
    GlideLogger_RecordArgs("grColorCombine", 5, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grColorCombine == 0)
    {
        return 0;
    }
    return g_pfnReal_grColorCombine(arg0, arg1, arg2, arg3, arg4);
}

typedef int (__stdcall *PFN_real_grColorMask)(int arg0, int arg1);
static PFN_real_grColorMask g_pfnReal_grColorMask = 0;

int __stdcall grColorMask_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grColorMask", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grColorMask == 0)
    {
        return 0;
    }
    return g_pfnReal_grColorMask(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grConstantColorValue4)(float arg0, float arg1, float arg2, float arg3);
static PFN_real_grConstantColorValue4 g_pfnReal_grConstantColorValue4 = 0;

int __stdcall grConstantColorValue4_logger(float arg0, float arg1, float arg2, float arg3)
{
    GlideLogger_RecordArgs("grConstantColorValue4", 4, GlideLogger_FloatBits(arg0), GlideLogger_FloatBits(arg1), GlideLogger_FloatBits(arg2), GlideLogger_FloatBits(arg3));
    if (g_pfnReal_grConstantColorValue4 == 0)
    {
        return 0;
    }
    return g_pfnReal_grConstantColorValue4(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grConstantColorValue)(int arg0);
static PFN_real_grConstantColorValue g_pfnReal_grConstantColorValue = 0;

int __stdcall grConstantColorValue_logger(int arg0)
{
    GlideLogger_RecordArgs("grConstantColorValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grConstantColorValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grConstantColorValue(arg0);
}

typedef int (__stdcall *PFN_real_grCullMode)(int arg0);
static PFN_real_grCullMode g_pfnReal_grCullMode = 0;

int __stdcall grCullMode_logger(int arg0)
{
    GlideLogger_RecordName("grCullMode");
    if (g_pfnReal_grCullMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grCullMode(arg0);
}

typedef int (__stdcall *PFN_real_grDepthBiasLevel)(int arg0);
static PFN_real_grDepthBiasLevel g_pfnReal_grDepthBiasLevel = 0;

int __stdcall grDepthBiasLevel_logger(int arg0)
{
    GlideLogger_RecordArgs("grDepthBiasLevel", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBiasLevel == 0)
    {
        return 0;
    }
    return g_pfnReal_grDepthBiasLevel(arg0);
}

typedef int (__stdcall *PFN_real_grDepthBufferFunction)(int arg0);
static PFN_real_grDepthBufferFunction g_pfnReal_grDepthBufferFunction = 0;

int __stdcall grDepthBufferFunction_logger(int arg0)
{
    GlideLogger_RecordArgs("grDepthBufferFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBufferFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_grDepthBufferFunction(arg0);
}

typedef int (__stdcall *PFN_real_grDepthBufferMode)(int arg0);
static PFN_real_grDepthBufferMode g_pfnReal_grDepthBufferMode = 0;

int __stdcall grDepthBufferMode_logger(int arg0)
{
    GlideLogger_RecordArgs("grDepthBufferMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthBufferMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grDepthBufferMode(arg0);
}

typedef int (__stdcall *PFN_real_grDepthMask)(int arg0);
static PFN_real_grDepthMask g_pfnReal_grDepthMask = 0;

int __stdcall grDepthMask_logger(int arg0)
{
    GlideLogger_RecordArgs("grDepthMask", 1, (unsigned int) arg0);
    if (g_pfnReal_grDepthMask == 0)
    {
        return 0;
    }
    return g_pfnReal_grDepthMask(arg0);
}

typedef int (__stdcall *PFN_real_grDisableAllEffects)(void);
static PFN_real_grDisableAllEffects g_pfnReal_grDisableAllEffects = 0;

int __stdcall grDisableAllEffects_logger(void)
{
    GlideLogger_RecordName("grDisableAllEffects");
    if (g_pfnReal_grDisableAllEffects == 0)
    {
        return 0;
    }
    return g_pfnReal_grDisableAllEffects();
}

typedef int (__stdcall *PFN_real_grDitherMode)(int arg0);
static PFN_real_grDitherMode g_pfnReal_grDitherMode = 0;

int __stdcall grDitherMode_logger(int arg0)
{
    GlideLogger_RecordName("grDitherMode");
    if (g_pfnReal_grDitherMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grDitherMode(arg0);
}

typedef int (__stdcall *PFN_real_grDrawLine)(void * arg0, void * arg1);
static PFN_real_grDrawLine g_pfnReal_grDrawLine = 0;

int __stdcall grDrawLine_logger(void * arg0, void * arg1)
{
    GlideLogger_RecordName("grDrawLine");
    if (g_pfnReal_grDrawLine == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawLine(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grDrawPlanarPolygon)(int arg0, void * arg1, void * arg2);
static PFN_real_grDrawPlanarPolygon g_pfnReal_grDrawPlanarPolygon = 0;

int __stdcall grDrawPlanarPolygon_logger(int arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("grDrawPlanarPolygon");
    if (g_pfnReal_grDrawPlanarPolygon == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawPlanarPolygon(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grDrawPlanarPolygonVertexList)(int arg0, void * arg1);
static PFN_real_grDrawPlanarPolygonVertexList g_pfnReal_grDrawPlanarPolygonVertexList = 0;

int __stdcall grDrawPlanarPolygonVertexList_logger(int arg0, void * arg1)
{
    GlideLogger_RecordName("grDrawPlanarPolygonVertexList");
    if (g_pfnReal_grDrawPlanarPolygonVertexList == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawPlanarPolygonVertexList(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grDrawPoint)(void * arg0);
static PFN_real_grDrawPoint g_pfnReal_grDrawPoint = 0;

int __stdcall grDrawPoint_logger(void * arg0)
{
    GlideLogger_RecordName("grDrawPoint");
    if (g_pfnReal_grDrawPoint == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawPoint(arg0);
}

typedef int (__stdcall *PFN_real_grDrawPolygon)(int arg0, void * arg1, void * arg2);
static PFN_real_grDrawPolygon g_pfnReal_grDrawPolygon = 0;

int __stdcall grDrawPolygon_logger(int arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("grDrawPolygon");
    if (g_pfnReal_grDrawPolygon == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawPolygon(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grDrawPolygonVertexList)(int arg0, void * arg1);
static PFN_real_grDrawPolygonVertexList g_pfnReal_grDrawPolygonVertexList = 0;

int __stdcall grDrawPolygonVertexList_logger(int arg0, void * arg1)
{
    GlideLogger_RecordName("grDrawPolygonVertexList");
    if (g_pfnReal_grDrawPolygonVertexList == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawPolygonVertexList(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grDrawTriangle)(void * arg0, void * arg1, void * arg2);
static PFN_real_grDrawTriangle g_pfnReal_grDrawTriangle = 0;

int __stdcall grDrawTriangle_logger(void * arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("grDrawTriangle");
    if (g_pfnReal_grDrawTriangle == 0)
    {
        return 0;
    }
    return g_pfnReal_grDrawTriangle(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grErrorSetCallback)(int arg0);
static PFN_real_grErrorSetCallback g_pfnReal_grErrorSetCallback = 0;

int __stdcall grErrorSetCallback_logger(int arg0)
{
    GlideLogger_RecordName("grErrorSetCallback");
    if (g_pfnReal_grErrorSetCallback == 0)
    {
        return 0;
    }
    return g_pfnReal_grErrorSetCallback(arg0);
}

typedef int (__stdcall *PFN_real_grFogColorValue)(int arg0);
static PFN_real_grFogColorValue g_pfnReal_grFogColorValue = 0;

int __stdcall grFogColorValue_logger(int arg0)
{
    GlideLogger_RecordArgs("grFogColorValue", 1, (unsigned int) arg0);
    if (g_pfnReal_grFogColorValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grFogColorValue(arg0);
}

typedef int (__stdcall *PFN_real_grFogMode)(int arg0);
static PFN_real_grFogMode g_pfnReal_grFogMode = 0;

int __stdcall grFogMode_logger(int arg0)
{
    GlideLogger_RecordArgs("grFogMode", 1, (unsigned int) arg0);
    if (g_pfnReal_grFogMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grFogMode(arg0);
}

typedef int (__stdcall *PFN_real_grFogTable)(void * arg0);
static PFN_real_grFogTable g_pfnReal_grFogTable = 0;

int __stdcall grFogTable_logger(void * arg0)
{
    GlideLogger_RecordName("grFogTable");
    if (g_pfnReal_grFogTable == 0)
    {
        return 0;
    }
    return g_pfnReal_grFogTable(arg0);
}

typedef int (__stdcall *PFN_real_grGammaCorrectionValue)(float arg0);
static PFN_real_grGammaCorrectionValue g_pfnReal_grGammaCorrectionValue = 0;

int __stdcall grGammaCorrectionValue_logger(float arg0)
{
    GlideLogger_RecordArgs("grGammaCorrectionValue", 1, GlideLogger_FloatBits(arg0));
    if (g_pfnReal_grGammaCorrectionValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grGammaCorrectionValue(arg0);
}

typedef int (__stdcall *PFN_real_grGlideGetState)(void * arg0);
static PFN_real_grGlideGetState g_pfnReal_grGlideGetState = 0;

int __stdcall grGlideGetState_logger(void * arg0)
{
    GlideLogger_RecordName("grGlideGetState");
    if (g_pfnReal_grGlideGetState == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideGetState(arg0);
}

typedef int (__stdcall *PFN_real_grGlideGetVersion)(void * arg0);
static PFN_real_grGlideGetVersion g_pfnReal_grGlideGetVersion = 0;

int __stdcall grGlideGetVersion_logger(void * arg0)
{
    GlideLogger_RecordName("grGlideGetVersion");
    if (g_pfnReal_grGlideGetVersion == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideGetVersion(arg0);
}

typedef int (__stdcall *PFN_real_grGlideInit)(void);
static PFN_real_grGlideInit g_pfnReal_grGlideInit = 0;

int __stdcall grGlideInit_logger(void)
{
    GlideLogger_RecordName("grGlideInit");
    if (g_pfnReal_grGlideInit == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideInit();
}

typedef int (__stdcall *PFN_real_grGlideSetState)(void * arg0);
static PFN_real_grGlideSetState g_pfnReal_grGlideSetState = 0;

int __stdcall grGlideSetState_logger(void * arg0)
{
    GlideLogger_RecordName("grGlideSetState");
    if (g_pfnReal_grGlideSetState == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideSetState(arg0);
}

typedef int (__stdcall *PFN_real_grGlideShamelessPlug)(int arg0);
static PFN_real_grGlideShamelessPlug g_pfnReal_grGlideShamelessPlug = 0;

int __stdcall grGlideShamelessPlug_logger(int arg0)
{
    GlideLogger_RecordArgs("grGlideShamelessPlug", 1, (unsigned int) arg0);
    if (g_pfnReal_grGlideShamelessPlug == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideShamelessPlug(arg0);
}

typedef int (__stdcall *PFN_real_grGlideShutdown)(void);
static PFN_real_grGlideShutdown g_pfnReal_grGlideShutdown = 0;

int __stdcall grGlideShutdown_logger(void)
{
    GlideLogger_RecordName("grGlideShutdown");
    if (g_pfnReal_grGlideShutdown == 0)
    {
        return 0;
    }
    return g_pfnReal_grGlideShutdown();
}

typedef int (__stdcall *PFN_real_grHints)(int arg0, int arg1);
static PFN_real_grHints g_pfnReal_grHints = 0;

int __stdcall grHints_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grHints", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grHints == 0)
    {
        return 0;
    }
    return g_pfnReal_grHints(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grLfbConstantAlpha)(int arg0);
static PFN_real_grLfbConstantAlpha g_pfnReal_grLfbConstantAlpha = 0;

int __stdcall grLfbConstantAlpha_logger(int arg0)
{
    GlideLogger_RecordArgs("grLfbConstantAlpha", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbConstantAlpha == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbConstantAlpha(arg0);
}

typedef int (__stdcall *PFN_real_grLfbConstantDepth)(int arg0);
static PFN_real_grLfbConstantDepth g_pfnReal_grLfbConstantDepth = 0;

int __stdcall grLfbConstantDepth_logger(int arg0)
{
    GlideLogger_RecordArgs("grLfbConstantDepth", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbConstantDepth == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbConstantDepth(arg0);
}

typedef int (__stdcall *PFN_real_grLfbLock)(int arg0, int arg1, int arg2, int arg3, int arg4, void * arg5);
static PFN_real_grLfbLock g_pfnReal_grLfbLock = 0;

int __stdcall grLfbLock_logger(int arg0, int arg1, int arg2, int arg3, int arg4, void * arg5)
{
    GlideLogger_RecordName("grLfbLock");
    if (g_pfnReal_grLfbLock == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbLock(arg0, arg1, arg2, arg3, arg4, arg5);
}

typedef int (__stdcall *PFN_real_grLfbReadRegion)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, void * arg6);
static PFN_real_grLfbReadRegion g_pfnReal_grLfbReadRegion = 0;

int __stdcall grLfbReadRegion_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, void * arg6)
{
    GlideLogger_RecordName("grLfbReadRegion");
    if (g_pfnReal_grLfbReadRegion == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbReadRegion(arg0, arg1, arg2, arg3, arg4, arg5, arg6);
}

typedef int (__stdcall *PFN_real_grLfbUnlock)(int arg0, int arg1);
static PFN_real_grLfbUnlock g_pfnReal_grLfbUnlock = 0;

int __stdcall grLfbUnlock_logger(int arg0, int arg1)
{
    GlideLogger_RecordName("grLfbUnlock");
    if (g_pfnReal_grLfbUnlock == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbUnlock(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grLfbWriteColorFormat)(int arg0);
static PFN_real_grLfbWriteColorFormat g_pfnReal_grLfbWriteColorFormat = 0;

int __stdcall grLfbWriteColorFormat_logger(int arg0)
{
    GlideLogger_RecordArgs("grLfbWriteColorFormat", 1, (unsigned int) arg0);
    if (g_pfnReal_grLfbWriteColorFormat == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbWriteColorFormat(arg0);
}

typedef int (__stdcall *PFN_real_grLfbWriteColorSwizzle)(int arg0, int arg1);
static PFN_real_grLfbWriteColorSwizzle g_pfnReal_grLfbWriteColorSwizzle = 0;

int __stdcall grLfbWriteColorSwizzle_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grLfbWriteColorSwizzle", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grLfbWriteColorSwizzle == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbWriteColorSwizzle(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grLfbWriteRegion)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7);
static PFN_real_grLfbWriteRegion g_pfnReal_grLfbWriteRegion = 0;

int __stdcall grLfbWriteRegion_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7)
{
    GlideLogger_RecordName("grLfbWriteRegion");
    if (g_pfnReal_grLfbWriteRegion == 0)
    {
        return 0;
    }
    return g_pfnReal_grLfbWriteRegion(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7);
}

static void *g_pvReal_grQueryResolutions = 0;
static const char g_rgName_grQueryResolutions[] = "grQueryResolutions";
__declspec(naked) void __stdcall Stub_grQueryResolutions(int arg0, int arg1)
{
    __asm
    {
        pushad
        push offset g_rgName_grQueryResolutions
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_grQueryResolutions]
    }
}

typedef int (__stdcall *PFN_real_grRenderBuffer)(int arg0);
static PFN_real_grRenderBuffer g_pfnReal_grRenderBuffer = 0;

int __stdcall grRenderBuffer_logger(int arg0)
{
    GlideLogger_RecordArgs("grRenderBuffer", 1, (unsigned int) arg0);
    if (g_pfnReal_grRenderBuffer == 0)
    {
        return 0;
    }
    return g_pfnReal_grRenderBuffer(arg0);
}

typedef int (__stdcall *PFN_real_grResetTriStats)(void);
static PFN_real_grResetTriStats g_pfnReal_grResetTriStats = 0;

int __stdcall grResetTriStats_logger(void)
{
    GlideLogger_RecordName("grResetTriStats");
    if (g_pfnReal_grResetTriStats == 0)
    {
        return 0;
    }
    return g_pfnReal_grResetTriStats();
}

typedef int (__stdcall *PFN_real_grSplash)(float arg0, float arg1, float arg2, float arg3, int arg4);
static PFN_real_grSplash g_pfnReal_grSplash = 0;

int __stdcall grSplash_logger(float arg0, float arg1, float arg2, float arg3, int arg4)
{
    GlideLogger_RecordName("grSplash");
    if (g_pfnReal_grSplash == 0)
    {
        return 0;
    }
    return g_pfnReal_grSplash(arg0, arg1, arg2, arg3, arg4);
}

static void *g_pvReal_grSstConfigPipeline = 0;
static const char g_rgName_grSstConfigPipeline[] = "grSstConfigPipeline";
__declspec(naked) void __stdcall Stub_grSstConfigPipeline(int arg0, int arg1, int arg2)
{
    __asm
    {
        pushad
        push offset g_rgName_grSstConfigPipeline
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_grSstConfigPipeline]
    }
}

typedef int (__stdcall *PFN_real_grSstControl)(int arg0);
static PFN_real_grSstControl g_pfnReal_grSstControl = 0;

int __stdcall grSstControl_logger(int arg0)
{
    GlideLogger_RecordName("grSstControl");
    if (g_pfnReal_grSstControl == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstControl(arg0);
}

typedef int (__stdcall *PFN_real_grSstIdle)(void);
static PFN_real_grSstIdle g_pfnReal_grSstIdle = 0;

int __stdcall grSstIdle_logger(void)
{
    GlideLogger_RecordName("grSstIdle");
    if (g_pfnReal_grSstIdle == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstIdle();
}

typedef int (__stdcall *PFN_real_grSstIsBusy)(void);
static PFN_real_grSstIsBusy g_pfnReal_grSstIsBusy = 0;

int __stdcall grSstIsBusy_logger(void)
{
    GlideLogger_RecordName("grSstIsBusy");
    if (g_pfnReal_grSstIsBusy == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstIsBusy();
}

typedef int (__stdcall *PFN_real_grSstOrigin)(int arg0);
static PFN_real_grSstOrigin g_pfnReal_grSstOrigin = 0;

int __stdcall grSstOrigin_logger(int arg0)
{
    GlideLogger_RecordArgs("grSstOrigin", 1, (unsigned int) arg0);
    if (g_pfnReal_grSstOrigin == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstOrigin(arg0);
}

typedef int (__stdcall *PFN_real_grSstPerfStats)(void * arg0);
static PFN_real_grSstPerfStats g_pfnReal_grSstPerfStats = 0;

int __stdcall grSstPerfStats_logger(void * arg0)
{
    GlideLogger_RecordName("grSstPerfStats");
    if (g_pfnReal_grSstPerfStats == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstPerfStats(arg0);
}

typedef int (__stdcall *PFN_real_grSstQueryBoards)(void * arg0);
static PFN_real_grSstQueryBoards g_pfnReal_grSstQueryBoards = 0;

int __stdcall grSstQueryBoards_logger(void * arg0)
{
    GlideLogger_RecordName("grSstQueryBoards");
    if (g_pfnReal_grSstQueryBoards == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstQueryBoards(arg0);
}

typedef int (__stdcall *PFN_real_grSstQueryHardware)(void * arg0);
static PFN_real_grSstQueryHardware g_pfnReal_grSstQueryHardware = 0;

int __stdcall grSstQueryHardware_logger(void * arg0)
{
    GlideLogger_RecordName("grSstQueryHardware");
    if (g_pfnReal_grSstQueryHardware == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstQueryHardware(arg0);
}

typedef int (__stdcall *PFN_real_grSstResetPerfStats)(void);
static PFN_real_grSstResetPerfStats g_pfnReal_grSstResetPerfStats = 0;

int __stdcall grSstResetPerfStats_logger(void)
{
    GlideLogger_RecordName("grSstResetPerfStats");
    if (g_pfnReal_grSstResetPerfStats == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstResetPerfStats();
}

typedef int (__stdcall *PFN_real_grSstScreenHeight)(void);
static PFN_real_grSstScreenHeight g_pfnReal_grSstScreenHeight = 0;

int __stdcall grSstScreenHeight_logger(void)
{
    GlideLogger_RecordName("grSstScreenHeight");
    if (g_pfnReal_grSstScreenHeight == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstScreenHeight();
}

typedef int (__stdcall *PFN_real_grSstScreenWidth)(void);
static PFN_real_grSstScreenWidth g_pfnReal_grSstScreenWidth = 0;

int __stdcall grSstScreenWidth_logger(void)
{
    GlideLogger_RecordName("grSstScreenWidth");
    if (g_pfnReal_grSstScreenWidth == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstScreenWidth();
}

typedef int (__stdcall *PFN_real_grSstSelect)(int arg0);
static PFN_real_grSstSelect g_pfnReal_grSstSelect = 0;

int __stdcall grSstSelect_logger(int arg0)
{
    GlideLogger_RecordArgs("grSstSelect", 1, (unsigned int) arg0);
    if (g_pfnReal_grSstSelect == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstSelect(arg0);
}

typedef int (__stdcall *PFN_real_grSstStatus)(void);
static PFN_real_grSstStatus g_pfnReal_grSstStatus = 0;

int __stdcall grSstStatus_logger(void)
{
    GlideLogger_RecordName("grSstStatus");
    if (g_pfnReal_grSstStatus == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstStatus();
}

typedef int (__stdcall *PFN_real_grSstVRetraceOn)(void);
static PFN_real_grSstVRetraceOn g_pfnReal_grSstVRetraceOn = 0;

int __stdcall grSstVRetraceOn_logger(void)
{
    GlideLogger_RecordName("grSstVRetraceOn");
    if (g_pfnReal_grSstVRetraceOn == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstVRetraceOn();
}

static void *g_pvReal_grSstVidMode = 0;
static const char g_rgName_grSstVidMode[] = "grSstVidMode";
__declspec(naked) void __stdcall Stub_grSstVidMode(int arg0, int arg1)
{
    __asm
    {
        pushad
        push offset g_rgName_grSstVidMode
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_grSstVidMode]
    }
}

typedef int (__stdcall *PFN_real_grSstVideoLine)(void);
static PFN_real_grSstVideoLine g_pfnReal_grSstVideoLine = 0;

int __stdcall grSstVideoLine_logger(void)
{
    GlideLogger_RecordName("grSstVideoLine");
    if (g_pfnReal_grSstVideoLine == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstVideoLine();
}

typedef int (__stdcall *PFN_real_grSstWinClose)(void);
static PFN_real_grSstWinClose g_pfnReal_grSstWinClose = 0;

int __stdcall grSstWinClose_logger(void)
{
    GlideLogger_RecordName("grSstWinClose");
    if (g_pfnReal_grSstWinClose == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstWinClose();
}

typedef int (__stdcall *PFN_real_grSstWinOpen)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6);
static PFN_real_grSstWinOpen g_pfnReal_grSstWinOpen = 0;

int __stdcall grSstWinOpen_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6)
{
    GlideLogger_RecordArgs("grSstWinOpen", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grSstWinOpen == 0)
    {
        return 0;
    }
    return g_pfnReal_grSstWinOpen(arg0, arg1, arg2, arg3, arg4, arg5, arg6);
}

typedef int (__stdcall *PFN_real_grTexCalcMemRequired)(int arg0, int arg1, int arg2, int arg3);
static PFN_real_grTexCalcMemRequired g_pfnReal_grTexCalcMemRequired = 0;

int __stdcall grTexCalcMemRequired_logger(int arg0, int arg1, int arg2, int arg3)
{
    GlideLogger_RecordArgs("grTexCalcMemRequired", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grTexCalcMemRequired == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexCalcMemRequired(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grTexClampMode)(int arg0, int arg1, int arg2);
static PFN_real_grTexClampMode g_pfnReal_grTexClampMode = 0;

int __stdcall grTexClampMode_logger(int arg0, int arg1, int arg2)
{
    GlideLogger_RecordArgs("grTexClampMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexClampMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexClampMode(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grTexCombine)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6);
static PFN_real_grTexCombine g_pfnReal_grTexCombine = 0;

int __stdcall grTexCombine_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6)
{
    GlideLogger_RecordArgs("grTexCombine", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grTexCombine == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexCombine(arg0, arg1, arg2, arg3, arg4, arg5, arg6);
}

typedef int (__stdcall *PFN_real_grTexCombineFunction)(int arg0, int arg1);
static PFN_real_grTexCombineFunction g_pfnReal_grTexCombineFunction = 0;

int __stdcall grTexCombineFunction_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grTexCombineFunction", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexCombineFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexCombineFunction(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grTexDetailControl)(int arg0, int arg1, int arg2, float arg3);
static PFN_real_grTexDetailControl g_pfnReal_grTexDetailControl = 0;

int __stdcall grTexDetailControl_logger(int arg0, int arg1, int arg2, float arg3)
{
    GlideLogger_RecordArgs("grTexDetailControl", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, GlideLogger_FloatBits(arg3));
    if (g_pfnReal_grTexDetailControl == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDetailControl(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grTexDownloadMipMap)(int arg0, int arg1, int arg2, void * arg3);
static PFN_real_grTexDownloadMipMap g_pfnReal_grTexDownloadMipMap = 0;

int __stdcall grTexDownloadMipMap_logger(int arg0, int arg1, int arg2, void * arg3)
{
    GlideLogger_RecordArgs("grTexDownloadMipMap", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexDownloadMipMap == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDownloadMipMap(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grTexDownloadMipMapLevel)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7);
static PFN_real_grTexDownloadMipMapLevel g_pfnReal_grTexDownloadMipMapLevel = 0;

int __stdcall grTexDownloadMipMapLevel_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7)
{
    GlideLogger_RecordArgs("grTexDownloadMipMapLevel", 7, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6);
    if (g_pfnReal_grTexDownloadMipMapLevel == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDownloadMipMapLevel(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7);
}

typedef int (__stdcall *PFN_real_grTexDownloadMipMapLevelPartial)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7, int arg8, int arg9);
static PFN_real_grTexDownloadMipMapLevelPartial g_pfnReal_grTexDownloadMipMapLevelPartial = 0;

int __stdcall grTexDownloadMipMapLevelPartial_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, void * arg7, int arg8, int arg9)
{
    GlideLogger_RecordArgs("grTexDownloadMipMapLevelPartial", 9, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg8, (unsigned int) arg9);
    if (g_pfnReal_grTexDownloadMipMapLevelPartial == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDownloadMipMapLevelPartial(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9);
}

typedef int (__stdcall *PFN_real_grTexDownloadTable)(int arg0, int arg1, void * arg2);
static PFN_real_grTexDownloadTable g_pfnReal_grTexDownloadTable = 0;

int __stdcall grTexDownloadTable_logger(int arg0, int arg1, void * arg2)
{
    GlideLogger_RecordArgs("grTexDownloadTable", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexDownloadTable == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDownloadTable(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grTexDownloadTablePartial)(int arg0, int arg1, void * arg2, int arg3, int arg4);
static PFN_real_grTexDownloadTablePartial g_pfnReal_grTexDownloadTablePartial = 0;

int __stdcall grTexDownloadTablePartial_logger(int arg0, int arg1, void * arg2, int arg3, int arg4)
{
    GlideLogger_RecordArgs("grTexDownloadTablePartial", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg3, (unsigned int) arg4);
    if (g_pfnReal_grTexDownloadTablePartial == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexDownloadTablePartial(arg0, arg1, arg2, arg3, arg4);
}

typedef int (__stdcall *PFN_real_grTexFilterMode)(int arg0, int arg1, int arg2);
static PFN_real_grTexFilterMode g_pfnReal_grTexFilterMode = 0;

int __stdcall grTexFilterMode_logger(int arg0, int arg1, int arg2)
{
    GlideLogger_RecordArgs("grTexFilterMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexFilterMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexFilterMode(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grTexLodBiasValue)(int arg0, float arg1);
static PFN_real_grTexLodBiasValue g_pfnReal_grTexLodBiasValue = 0;

int __stdcall grTexLodBiasValue_logger(int arg0, float arg1)
{
    GlideLogger_RecordArgs("grTexLodBiasValue", 2, (unsigned int) arg0, GlideLogger_FloatBits(arg1));
    if (g_pfnReal_grTexLodBiasValue == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexLodBiasValue(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grTexMaxAddress)(int arg0);
static PFN_real_grTexMaxAddress g_pfnReal_grTexMaxAddress = 0;

int __stdcall grTexMaxAddress_logger(int arg0)
{
    GlideLogger_RecordArgs("grTexMaxAddress", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexMaxAddress == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexMaxAddress(arg0);
}

typedef int (__stdcall *PFN_real_grTexMinAddress)(int arg0);
static PFN_real_grTexMinAddress g_pfnReal_grTexMinAddress = 0;

int __stdcall grTexMinAddress_logger(int arg0)
{
    GlideLogger_RecordArgs("grTexMinAddress", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexMinAddress == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexMinAddress(arg0);
}

typedef int (__stdcall *PFN_real_grTexMipMapMode)(int arg0, int arg1, int arg2);
static PFN_real_grTexMipMapMode g_pfnReal_grTexMipMapMode = 0;

int __stdcall grTexMipMapMode_logger(int arg0, int arg1, int arg2)
{
    GlideLogger_RecordArgs("grTexMipMapMode", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexMipMapMode == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexMipMapMode(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_grTexMultibase)(int arg0, int arg1);
static PFN_real_grTexMultibase g_pfnReal_grTexMultibase = 0;

int __stdcall grTexMultibase_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grTexMultibase", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexMultibase == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexMultibase(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grTexMultibaseAddress)(int arg0, int arg1, int arg2, int arg3, void * arg4);
static PFN_real_grTexMultibaseAddress g_pfnReal_grTexMultibaseAddress = 0;

int __stdcall grTexMultibaseAddress_logger(int arg0, int arg1, int arg2, int arg3, void * arg4)
{
    GlideLogger_RecordArgs("grTexMultibaseAddress", 4, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3);
    if (g_pfnReal_grTexMultibaseAddress == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexMultibaseAddress(arg0, arg1, arg2, arg3, arg4);
}

typedef int (__stdcall *PFN_real_grTexNCCTable)(int arg0, int arg1);
static PFN_real_grTexNCCTable g_pfnReal_grTexNCCTable = 0;

int __stdcall grTexNCCTable_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("grTexNCCTable", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_grTexNCCTable == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexNCCTable(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grTexSource)(int arg0, int arg1, int arg2, void * arg3);
static PFN_real_grTexSource g_pfnReal_grTexSource = 0;

int __stdcall grTexSource_logger(int arg0, int arg1, int arg2, void * arg3)
{
    GlideLogger_RecordArgs("grTexSource", 3, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2);
    if (g_pfnReal_grTexSource == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexSource(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_grTexTextureMemRequired)(int arg0, void * arg1);
static PFN_real_grTexTextureMemRequired g_pfnReal_grTexTextureMemRequired = 0;

int __stdcall grTexTextureMemRequired_logger(int arg0, void * arg1)
{
    GlideLogger_RecordArgs("grTexTextureMemRequired", 1, (unsigned int) arg0);
    if (g_pfnReal_grTexTextureMemRequired == 0)
    {
        return 0;
    }
    return g_pfnReal_grTexTextureMemRequired(arg0, arg1);
}

typedef int (__stdcall *PFN_real_grTriStats)(void * arg0, void * arg1);
static PFN_real_grTriStats g_pfnReal_grTriStats = 0;

int __stdcall grTriStats_logger(void * arg0, void * arg1)
{
    GlideLogger_RecordName("grTriStats");
    if (g_pfnReal_grTriStats == 0)
    {
        return 0;
    }
    return g_pfnReal_grTriStats(arg0, arg1);
}

typedef int (__stdcall *PFN_real_gu3dfGetInfo)(void * arg0, void * arg1);
static PFN_real_gu3dfGetInfo g_pfnReal_gu3dfGetInfo = 0;

int __stdcall gu3dfGetInfo_logger(void * arg0, void * arg1)
{
    GlideLogger_RecordName("gu3dfGetInfo");
    if (g_pfnReal_gu3dfGetInfo == 0)
    {
        return 0;
    }
    return g_pfnReal_gu3dfGetInfo(arg0, arg1);
}

typedef int (__stdcall *PFN_real_gu3dfLoad)(void * arg0, void * arg1);
static PFN_real_gu3dfLoad g_pfnReal_gu3dfLoad = 0;

int __stdcall gu3dfLoad_logger(void * arg0, void * arg1)
{
    GlideLogger_RecordName("gu3dfLoad");
    if (g_pfnReal_gu3dfLoad == 0)
    {
        return 0;
    }
    return g_pfnReal_gu3dfLoad(arg0, arg1);
}

typedef int (__stdcall *PFN_real_guAADrawTriangleWithClip)(void * arg0, void * arg1, void * arg2);
static PFN_real_guAADrawTriangleWithClip g_pfnReal_guAADrawTriangleWithClip = 0;

int __stdcall guAADrawTriangleWithClip_logger(void * arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("guAADrawTriangleWithClip");
    if (g_pfnReal_guAADrawTriangleWithClip == 0)
    {
        return 0;
    }
    return g_pfnReal_guAADrawTriangleWithClip(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_guAlphaSource)(int arg0);
static PFN_real_guAlphaSource g_pfnReal_guAlphaSource = 0;

int __stdcall guAlphaSource_logger(int arg0)
{
    GlideLogger_RecordArgs("guAlphaSource", 1, (unsigned int) arg0);
    if (g_pfnReal_guAlphaSource == 0)
    {
        return 0;
    }
    return g_pfnReal_guAlphaSource(arg0);
}

typedef int (__stdcall *PFN_real_guColorCombineFunction)(int arg0);
static PFN_real_guColorCombineFunction g_pfnReal_guColorCombineFunction = 0;

int __stdcall guColorCombineFunction_logger(int arg0)
{
    GlideLogger_RecordArgs("guColorCombineFunction", 1, (unsigned int) arg0);
    if (g_pfnReal_guColorCombineFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_guColorCombineFunction(arg0);
}

typedef int (__stdcall *PFN_real_guDrawPolygonVertexListWithClip)(int arg0, void * arg1);
static PFN_real_guDrawPolygonVertexListWithClip g_pfnReal_guDrawPolygonVertexListWithClip = 0;

int __stdcall guDrawPolygonVertexListWithClip_logger(int arg0, void * arg1)
{
    GlideLogger_RecordName("guDrawPolygonVertexListWithClip");
    if (g_pfnReal_guDrawPolygonVertexListWithClip == 0)
    {
        return 0;
    }
    return g_pfnReal_guDrawPolygonVertexListWithClip(arg0, arg1);
}

typedef int (__stdcall *PFN_real_guDrawTriangleWithClip)(void * arg0, void * arg1, void * arg2);
static PFN_real_guDrawTriangleWithClip g_pfnReal_guDrawTriangleWithClip = 0;

int __stdcall guDrawTriangleWithClip_logger(void * arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordName("guDrawTriangleWithClip");
    if (g_pfnReal_guDrawTriangleWithClip == 0)
    {
        return 0;
    }
    return g_pfnReal_guDrawTriangleWithClip(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_guEncodeRLE16)(void * arg0, void * arg1, int arg2, int arg3);
static PFN_real_guEncodeRLE16 g_pfnReal_guEncodeRLE16 = 0;

int __stdcall guEncodeRLE16_logger(void * arg0, void * arg1, int arg2, int arg3)
{
    GlideLogger_RecordName("guEncodeRLE16");
    if (g_pfnReal_guEncodeRLE16 == 0)
    {
        return 0;
    }
    return g_pfnReal_guEncodeRLE16(arg0, arg1, arg2, arg3);
}

typedef int (__stdcall *PFN_real_guEndianSwapBytes)(int arg0);
static PFN_real_guEndianSwapBytes g_pfnReal_guEndianSwapBytes = 0;

int __stdcall guEndianSwapBytes_logger(int arg0)
{
    GlideLogger_RecordName("guEndianSwapBytes");
    if (g_pfnReal_guEndianSwapBytes == 0)
    {
        return 0;
    }
    return g_pfnReal_guEndianSwapBytes(arg0);
}

typedef int (__stdcall *PFN_real_guEndianSwapWords)(int arg0);
static PFN_real_guEndianSwapWords g_pfnReal_guEndianSwapWords = 0;

int __stdcall guEndianSwapWords_logger(int arg0)
{
    GlideLogger_RecordName("guEndianSwapWords");
    if (g_pfnReal_guEndianSwapWords == 0)
    {
        return 0;
    }
    return g_pfnReal_guEndianSwapWords(arg0);
}

static void *g_pvReal_guFbReadRegion = 0;
static const char g_rgName_guFbReadRegion[] = "guFbReadRegion";
__declspec(naked) void __stdcall Stub_guFbReadRegion(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5)
{
    __asm
    {
        pushad
        push offset g_rgName_guFbReadRegion
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guFbReadRegion]
    }
}

static void *g_pvReal_guFbWriteRegion = 0;
static const char g_rgName_guFbWriteRegion[] = "guFbWriteRegion";
__declspec(naked) void __stdcall Stub_guFbWriteRegion(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5)
{
    __asm
    {
        pushad
        push offset g_rgName_guFbWriteRegion
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guFbWriteRegion]
    }
}

typedef int (__stdcall *PFN_real_guFogGenerateExp2)(void * arg0, float arg1);
static PFN_real_guFogGenerateExp2 g_pfnReal_guFogGenerateExp2 = 0;

int __stdcall guFogGenerateExp2_logger(void * arg0, float arg1)
{
    GlideLogger_RecordName("guFogGenerateExp2");
    if (g_pfnReal_guFogGenerateExp2 == 0)
    {
        return 0;
    }
    return g_pfnReal_guFogGenerateExp2(arg0, arg1);
}

typedef int (__stdcall *PFN_real_guFogGenerateExp)(void * arg0, float arg1);
static PFN_real_guFogGenerateExp g_pfnReal_guFogGenerateExp = 0;

int __stdcall guFogGenerateExp_logger(void * arg0, float arg1)
{
    GlideLogger_RecordName("guFogGenerateExp");
    if (g_pfnReal_guFogGenerateExp == 0)
    {
        return 0;
    }
    return g_pfnReal_guFogGenerateExp(arg0, arg1);
}

typedef int (__stdcall *PFN_real_guFogGenerateLinear)(void * arg0, float arg1, float arg2);
static PFN_real_guFogGenerateLinear g_pfnReal_guFogGenerateLinear = 0;

int __stdcall guFogGenerateLinear_logger(void * arg0, float arg1, float arg2)
{
    GlideLogger_RecordName("guFogGenerateLinear");
    if (g_pfnReal_guFogGenerateLinear == 0)
    {
        return 0;
    }
    return g_pfnReal_guFogGenerateLinear(arg0, arg1, arg2);
}

typedef float (__stdcall *PFN_real_guFogTableIndexToW)(int arg0);
static PFN_real_guFogTableIndexToW g_pfnReal_guFogTableIndexToW = 0;

float __stdcall guFogTableIndexToW_logger(int arg0)
{
    GlideLogger_RecordName("guFogTableIndexToW");
    if (g_pfnReal_guFogTableIndexToW == 0)
    {
        return 0.0f;
    }
    return g_pfnReal_guFogTableIndexToW(arg0);
}

static void *g_pvReal_guMPDrawTriangle = 0;
static const char g_rgName_guMPDrawTriangle[] = "guMPDrawTriangle";
__declspec(naked) void __stdcall Stub_guMPDrawTriangle(int arg0, int arg1, int arg2)
{
    __asm
    {
        pushad
        push offset g_rgName_guMPDrawTriangle
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMPDrawTriangle]
    }
}

static void *g_pvReal_guMPInit = 0;
static const char g_rgName_guMPInit[] = "guMPInit";
__declspec(naked) void __stdcall Stub_guMPInit(void)
{
    __asm
    {
        pushad
        push offset g_rgName_guMPInit
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMPInit]
    }
}

static void *g_pvReal_guMPTexCombineFunction = 0;
static const char g_rgName_guMPTexCombineFunction[] = "guMPTexCombineFunction";
__declspec(naked) void __stdcall Stub_guMPTexCombineFunction(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_guMPTexCombineFunction
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMPTexCombineFunction]
    }
}

static void *g_pvReal_guMPTexSource = 0;
static const char g_rgName_guMPTexSource[] = "guMPTexSource";
__declspec(naked) void __stdcall Stub_guMPTexSource(int arg0, int arg1)
{
    __asm
    {
        pushad
        push offset g_rgName_guMPTexSource
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMPTexSource]
    }
}

static void *g_pvReal_guMovieSetName = 0;
static const char g_rgName_guMovieSetName[] = "guMovieSetName";
__declspec(naked) void __stdcall Stub_guMovieSetName(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_guMovieSetName
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMovieSetName]
    }
}

static void *g_pvReal_guMovieStart = 0;
static const char g_rgName_guMovieStart[] = "guMovieStart";
__declspec(naked) void __stdcall Stub_guMovieStart(void)
{
    __asm
    {
        pushad
        push offset g_rgName_guMovieStart
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMovieStart]
    }
}

static void *g_pvReal_guMovieStop = 0;
static const char g_rgName_guMovieStop[] = "guMovieStop";
__declspec(naked) void __stdcall Stub_guMovieStop(void)
{
    __asm
    {
        pushad
        push offset g_rgName_guMovieStop
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_guMovieStop]
    }
}

typedef int (__stdcall *PFN_real_guTexAllocateMemory)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11, int arg12, float arg13, int arg14);
static PFN_real_guTexAllocateMemory g_pfnReal_guTexAllocateMemory = 0;

int __stdcall guTexAllocateMemory_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11, int arg12, float arg13, int arg14)
{
    GlideLogger_RecordArgs("guTexAllocateMemory", 15, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg7, (unsigned int) arg8, (unsigned int) arg9, (unsigned int) arg10, (unsigned int) arg11, (unsigned int) arg12, GlideLogger_FloatBits(arg13), (unsigned int) arg14);
    if (g_pfnReal_guTexAllocateMemory == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexAllocateMemory(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11, arg12, arg13, arg14);
}

typedef int (__stdcall *PFN_real_guTexChangeAttributes)(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11);
static PFN_real_guTexChangeAttributes g_pfnReal_guTexChangeAttributes = 0;

int __stdcall guTexChangeAttributes_logger(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11)
{
    GlideLogger_RecordArgs("guTexChangeAttributes", 12, (unsigned int) arg0, (unsigned int) arg1, (unsigned int) arg2, (unsigned int) arg3, (unsigned int) arg4, (unsigned int) arg5, (unsigned int) arg6, (unsigned int) arg7, (unsigned int) arg8, (unsigned int) arg9, (unsigned int) arg10, (unsigned int) arg11);
    if (g_pfnReal_guTexChangeAttributes == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexChangeAttributes(arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11);
}

typedef int (__stdcall *PFN_real_guTexCombineFunction)(int arg0, int arg1);
static PFN_real_guTexCombineFunction g_pfnReal_guTexCombineFunction = 0;

int __stdcall guTexCombineFunction_logger(int arg0, int arg1)
{
    GlideLogger_RecordArgs("guTexCombineFunction", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_guTexCombineFunction == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexCombineFunction(arg0, arg1);
}

typedef void * (__stdcall *PFN_real_guTexCreateColorMipMap)(void);
static PFN_real_guTexCreateColorMipMap g_pfnReal_guTexCreateColorMipMap = 0;

void * __stdcall guTexCreateColorMipMap_logger(void)
{
    GlideLogger_RecordName("guTexCreateColorMipMap");
    if (g_pfnReal_guTexCreateColorMipMap == 0)
    {
        return NULL;
    }
    return g_pfnReal_guTexCreateColorMipMap();
}

typedef int (__stdcall *PFN_real_guTexDownloadMipMap)(int arg0, void * arg1, void * arg2);
static PFN_real_guTexDownloadMipMap g_pfnReal_guTexDownloadMipMap = 0;

int __stdcall guTexDownloadMipMap_logger(int arg0, void * arg1, void * arg2)
{
    GlideLogger_RecordArgs("guTexDownloadMipMap", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexDownloadMipMap == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexDownloadMipMap(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_guTexDownloadMipMapLevel)(int arg0, int arg1, void * arg2);
static PFN_real_guTexDownloadMipMapLevel g_pfnReal_guTexDownloadMipMapLevel = 0;

int __stdcall guTexDownloadMipMapLevel_logger(int arg0, int arg1, void * arg2)
{
    GlideLogger_RecordArgs("guTexDownloadMipMapLevel", 2, (unsigned int) arg0, (unsigned int) arg1);
    if (g_pfnReal_guTexDownloadMipMapLevel == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexDownloadMipMapLevel(arg0, arg1, arg2);
}

typedef int (__stdcall *PFN_real_guTexGetCurrentMipMap)(int arg0);
static PFN_real_guTexGetCurrentMipMap g_pfnReal_guTexGetCurrentMipMap = 0;

int __stdcall guTexGetCurrentMipMap_logger(int arg0)
{
    GlideLogger_RecordArgs("guTexGetCurrentMipMap", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexGetCurrentMipMap == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexGetCurrentMipMap(arg0);
}

typedef void * (__stdcall *PFN_real_guTexGetMipMapInfo)(int arg0);
static PFN_real_guTexGetMipMapInfo g_pfnReal_guTexGetMipMapInfo = 0;

void * __stdcall guTexGetMipMapInfo_logger(int arg0)
{
    GlideLogger_RecordArgs("guTexGetMipMapInfo", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexGetMipMapInfo == 0)
    {
        return NULL;
    }
    return g_pfnReal_guTexGetMipMapInfo(arg0);
}

typedef int (__stdcall *PFN_real_guTexMemQueryAvail)(int arg0);
static PFN_real_guTexMemQueryAvail g_pfnReal_guTexMemQueryAvail = 0;

int __stdcall guTexMemQueryAvail_logger(int arg0)
{
    GlideLogger_RecordArgs("guTexMemQueryAvail", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexMemQueryAvail == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexMemQueryAvail(arg0);
}

typedef int (__stdcall *PFN_real_guTexMemReset)(void);
static PFN_real_guTexMemReset g_pfnReal_guTexMemReset = 0;

int __stdcall guTexMemReset_logger(void)
{
    GlideLogger_RecordName("guTexMemReset");
    if (g_pfnReal_guTexMemReset == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexMemReset();
}

typedef int (__stdcall *PFN_real_guTexSource)(int arg0);
static PFN_real_guTexSource g_pfnReal_guTexSource = 0;

int __stdcall guTexSource_logger(int arg0)
{
    GlideLogger_RecordArgs("guTexSource", 1, (unsigned int) arg0);
    if (g_pfnReal_guTexSource == 0)
    {
        return 0;
    }
    return g_pfnReal_guTexSource(arg0);
}

static void *g_pvReal_pciClose = 0;
static const char g_rgName_pciClose[] = "pciClose";
__declspec(naked) void __stdcall Stub_pciClose(void)
{
    __asm
    {
        pushad
        push offset g_rgName_pciClose
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciClose]
    }
}

static void *g_pvReal_pciDeviceExists = 0;
static const char g_rgName_pciDeviceExists[] = "pciDeviceExists";
__declspec(naked) void __stdcall Stub_pciDeviceExists(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_pciDeviceExists
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciDeviceExists]
    }
}

static void *g_pvReal_pciFindCard = 0;
static const char g_rgName_pciFindCard[] = "pciFindCard";
__declspec(naked) void __stdcall Stub_pciFindCard(int arg0, int arg1, int arg2)
{
    __asm
    {
        pushad
        push offset g_rgName_pciFindCard
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciFindCard]
    }
}

static void *g_pvReal_pciFindCardMulti = 0;
static const char g_rgName_pciFindCardMulti[] = "pciFindCardMulti";
__declspec(naked) void __stdcall Stub_pciFindCardMulti(int arg0, int arg1, int arg2, int arg3)
{
    __asm
    {
        pushad
        push offset g_rgName_pciFindCardMulti
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciFindCardMulti]
    }
}

static void *g_pvReal_pciFindFreeMTRR = 0;
static const char g_rgName_pciFindFreeMTRR[] = "pciFindFreeMTRR";
__declspec(naked) void __stdcall Stub_pciFindFreeMTRR(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_pciFindFreeMTRR
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciFindFreeMTRR]
    }
}

static void *g_pvReal_pciFindMTRRMatch = 0;
static const char g_rgName_pciFindMTRRMatch[] = "pciFindMTRRMatch";
__declspec(naked) void __stdcall Stub_pciFindMTRRMatch(int arg0, int arg1, int arg2, int arg3)
{
    __asm
    {
        pushad
        push offset g_rgName_pciFindMTRRMatch
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciFindMTRRMatch]
    }
}

static void *g_pvReal_pciGetConfigData = 0;
static const char g_rgName_pciGetConfigData[] = "pciGetConfigData";
__declspec(naked) void __stdcall Stub_pciGetConfigData(int arg0, int arg1, int arg2, int arg3, int arg4)
{
    __asm
    {
        pushad
        push offset g_rgName_pciGetConfigData
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciGetConfigData]
    }
}

static void *g_pvReal_pciGetErrorCode = 0;
static const char g_rgName_pciGetErrorCode[] = "pciGetErrorCode";
__declspec(naked) void __stdcall Stub_pciGetErrorCode(void)
{
    __asm
    {
        pushad
        push offset g_rgName_pciGetErrorCode
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciGetErrorCode]
    }
}

static void *g_pvReal_pciGetErrorString = 0;
static const char g_rgName_pciGetErrorString[] = "pciGetErrorString";
__declspec(naked) void __stdcall Stub_pciGetErrorString(void)
{
    __asm
    {
        pushad
        push offset g_rgName_pciGetErrorString
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciGetErrorString]
    }
}

static void *g_pvReal_pciMapCard = 0;
static const char g_rgName_pciMapCard[] = "pciMapCard";
__declspec(naked) void __stdcall Stub_pciMapCard(int arg0, int arg1, int arg2, int arg3, int arg4)
{
    __asm
    {
        pushad
        push offset g_rgName_pciMapCard
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciMapCard]
    }
}

static void *g_pvReal_pciMapCardMulti = 0;
static const char g_rgName_pciMapCardMulti[] = "pciMapCardMulti";
__declspec(naked) void __stdcall Stub_pciMapCardMulti(int arg0, int arg1, int arg2, int arg3, int arg4, int arg5)
{
    __asm
    {
        pushad
        push offset g_rgName_pciMapCardMulti
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciMapCardMulti]
    }
}

static void *g_pvReal_pciMapPhysicalToLinear = 0;
static const char g_rgName_pciMapPhysicalToLinear[] = "pciMapPhysicalToLinear";
__declspec(naked) void __stdcall Stub_pciMapPhysicalToLinear(int arg0, int arg1, int arg2)
{
    __asm
    {
        pushad
        push offset g_rgName_pciMapPhysicalToLinear
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciMapPhysicalToLinear]
    }
}

static void *g_pvReal_pciOpen = 0;
static const char g_rgName_pciOpen[] = "pciOpen";
__declspec(naked) void __stdcall Stub_pciOpen(void)
{
    __asm
    {
        pushad
        push offset g_rgName_pciOpen
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciOpen]
    }
}

static void *g_pvReal_pciOutputDebugString = 0;
static const char g_rgName_pciOutputDebugString[] = "pciOutputDebugString";
__declspec(naked) void __stdcall Stub_pciOutputDebugString(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_pciOutputDebugString
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciOutputDebugString]
    }
}

static void *g_pvReal_pciSetConfigData = 0;
static const char g_rgName_pciSetConfigData[] = "pciSetConfigData";
__declspec(naked) void __stdcall Stub_pciSetConfigData(int arg0, int arg1, int arg2, int arg3, int arg4)
{
    __asm
    {
        pushad
        push offset g_rgName_pciSetConfigData
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciSetConfigData]
    }
}

static void *g_pvReal_pciSetMTRR = 0;
static const char g_rgName_pciSetMTRR[] = "pciSetMTRR";
__declspec(naked) void __stdcall Stub_pciSetMTRR(int arg0, int arg1, int arg2, int arg3)
{
    __asm
    {
        pushad
        push offset g_rgName_pciSetMTRR
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciSetMTRR]
    }
}

static void *g_pvReal_pciSetPassThroughBase = 0;
static const char g_rgName_pciSetPassThroughBase[] = "pciSetPassThroughBase";
__declspec(naked) void __stdcall Stub_pciSetPassThroughBase(int arg0)
{
    __asm
    {
        pushad
        push offset g_rgName_pciSetPassThroughBase
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciSetPassThroughBase]
    }
}

static void *g_pvReal_pciUnmapPhysical = 0;
static const char g_rgName_pciUnmapPhysical[] = "pciUnmapPhysical";
__declspec(naked) void __stdcall Stub_pciUnmapPhysical(int arg0, int arg1)
{
    __asm
    {
        pushad
        push offset g_rgName_pciUnmapPhysical
        call GlideLogger_RecordName
        add esp, 4
        popad
        jmp dword ptr [g_pvReal_pciUnmapPhysical]
    }
}

const GlideLoggerImport g_rgLoggerImports[] =
{
    { "_ConvertAndDownloadRle@64", (void **) &g_pfnReal_ConvertAndDownloadRle },
    { "_grAADrawLine@8", (void **) &g_pfnReal_grAADrawLine },
    { "_grAADrawPoint@4", (void **) &g_pfnReal_grAADrawPoint },
    { "_grAADrawPolygon@12", (void **) &g_pfnReal_grAADrawPolygon },
    { "_grAADrawPolygonVertexList@8", (void **) &g_pfnReal_grAADrawPolygonVertexList },
    { "_grAADrawTriangle@24", (void **) &g_pfnReal_grAADrawTriangle },
    { "_grAlphaBlendFunction@16", (void **) &g_pfnReal_grAlphaBlendFunction },
    { "_grAlphaCombine@20", (void **) &g_pfnReal_grAlphaCombine },
    { "_grAlphaControlsITRGBLighting@4", (void **) &g_pfnReal_grAlphaControlsITRGBLighting },
    { "_grAlphaTestFunction@4", (void **) &g_pfnReal_grAlphaTestFunction },
    { "_grAlphaTestReferenceValue@4", (void **) &g_pfnReal_grAlphaTestReferenceValue },
    { "_grBufferClear@12", (void **) &g_pfnReal_grBufferClear },
    { "_grBufferNumPending@0", (void **) &g_pfnReal_grBufferNumPending },
    { "_grBufferSwap@4", (void **) &g_pfnReal_grBufferSwap },
    { "_grCheckForRoom@4", (void **) &g_pfnReal_grCheckForRoom },
    { "_grChromakeyMode@4", (void **) &g_pfnReal_grChromakeyMode },
    { "_grChromakeyValue@4", (void **) &g_pfnReal_grChromakeyValue },
    { "_grClipWindow@16", (void **) &g_pfnReal_grClipWindow },
    { "_grColorCombine@20", (void **) &g_pfnReal_grColorCombine },
    { "_grColorMask@8", (void **) &g_pfnReal_grColorMask },
    { "_grConstantColorValue4@16", (void **) &g_pfnReal_grConstantColorValue4 },
    { "_grConstantColorValue@4", (void **) &g_pfnReal_grConstantColorValue },
    { "_grCullMode@4", (void **) &g_pfnReal_grCullMode },
    { "_grDepthBiasLevel@4", (void **) &g_pfnReal_grDepthBiasLevel },
    { "_grDepthBufferFunction@4", (void **) &g_pfnReal_grDepthBufferFunction },
    { "_grDepthBufferMode@4", (void **) &g_pfnReal_grDepthBufferMode },
    { "_grDepthMask@4", (void **) &g_pfnReal_grDepthMask },
    { "_grDisableAllEffects@0", (void **) &g_pfnReal_grDisableAllEffects },
    { "_grDitherMode@4", (void **) &g_pfnReal_grDitherMode },
    { "_grDrawLine@8", (void **) &g_pfnReal_grDrawLine },
    { "_grDrawPlanarPolygon@12", (void **) &g_pfnReal_grDrawPlanarPolygon },
    { "_grDrawPlanarPolygonVertexList@8", (void **) &g_pfnReal_grDrawPlanarPolygonVertexList },
    { "_grDrawPoint@4", (void **) &g_pfnReal_grDrawPoint },
    { "_grDrawPolygon@12", (void **) &g_pfnReal_grDrawPolygon },
    { "_grDrawPolygonVertexList@8", (void **) &g_pfnReal_grDrawPolygonVertexList },
    { "_grDrawTriangle@12", (void **) &g_pfnReal_grDrawTriangle },
    { "_grErrorSetCallback@4", (void **) &g_pfnReal_grErrorSetCallback },
    { "_grFogColorValue@4", (void **) &g_pfnReal_grFogColorValue },
    { "_grFogMode@4", (void **) &g_pfnReal_grFogMode },
    { "_grFogTable@4", (void **) &g_pfnReal_grFogTable },
    { "_grGammaCorrectionValue@4", (void **) &g_pfnReal_grGammaCorrectionValue },
    { "_grGlideGetState@4", (void **) &g_pfnReal_grGlideGetState },
    { "_grGlideGetVersion@4", (void **) &g_pfnReal_grGlideGetVersion },
    { "_grGlideInit@0", (void **) &g_pfnReal_grGlideInit },
    { "_grGlideSetState@4", (void **) &g_pfnReal_grGlideSetState },
    { "_grGlideShamelessPlug@4", (void **) &g_pfnReal_grGlideShamelessPlug },
    { "_grGlideShutdown@0", (void **) &g_pfnReal_grGlideShutdown },
    { "_grHints@8", (void **) &g_pfnReal_grHints },
    { "_grLfbConstantAlpha@4", (void **) &g_pfnReal_grLfbConstantAlpha },
    { "_grLfbConstantDepth@4", (void **) &g_pfnReal_grLfbConstantDepth },
    { "_grLfbLock@24", (void **) &g_pfnReal_grLfbLock },
    { "_grLfbReadRegion@28", (void **) &g_pfnReal_grLfbReadRegion },
    { "_grLfbUnlock@8", (void **) &g_pfnReal_grLfbUnlock },
    { "_grLfbWriteColorFormat@4", (void **) &g_pfnReal_grLfbWriteColorFormat },
    { "_grLfbWriteColorSwizzle@8", (void **) &g_pfnReal_grLfbWriteColorSwizzle },
    { "_grLfbWriteRegion@32", (void **) &g_pfnReal_grLfbWriteRegion },
    { "_grQueryResolutions@8", &g_pvReal_grQueryResolutions },
    { "_grRenderBuffer@4", (void **) &g_pfnReal_grRenderBuffer },
    { "_grResetTriStats@0", (void **) &g_pfnReal_grResetTriStats },
    { "_grSplash@20", (void **) &g_pfnReal_grSplash },
    { "_grSstConfigPipeline@12", &g_pvReal_grSstConfigPipeline },
    { "_grSstControl@4", (void **) &g_pfnReal_grSstControl },
    { "_grSstIdle@0", (void **) &g_pfnReal_grSstIdle },
    { "_grSstIsBusy@0", (void **) &g_pfnReal_grSstIsBusy },
    { "_grSstOrigin@4", (void **) &g_pfnReal_grSstOrigin },
    { "_grSstPerfStats@4", (void **) &g_pfnReal_grSstPerfStats },
    { "_grSstQueryBoards@4", (void **) &g_pfnReal_grSstQueryBoards },
    { "_grSstQueryHardware@4", (void **) &g_pfnReal_grSstQueryHardware },
    { "_grSstResetPerfStats@0", (void **) &g_pfnReal_grSstResetPerfStats },
    { "_grSstScreenHeight@0", (void **) &g_pfnReal_grSstScreenHeight },
    { "_grSstScreenWidth@0", (void **) &g_pfnReal_grSstScreenWidth },
    { "_grSstSelect@4", (void **) &g_pfnReal_grSstSelect },
    { "_grSstStatus@0", (void **) &g_pfnReal_grSstStatus },
    { "_grSstVRetraceOn@0", (void **) &g_pfnReal_grSstVRetraceOn },
    { "_grSstVidMode@8", &g_pvReal_grSstVidMode },
    { "_grSstVideoLine@0", (void **) &g_pfnReal_grSstVideoLine },
    { "_grSstWinClose@0", (void **) &g_pfnReal_grSstWinClose },
    { "_grSstWinOpen@28", (void **) &g_pfnReal_grSstWinOpen },
    { "_grTexCalcMemRequired@16", (void **) &g_pfnReal_grTexCalcMemRequired },
    { "_grTexClampMode@12", (void **) &g_pfnReal_grTexClampMode },
    { "_grTexCombine@28", (void **) &g_pfnReal_grTexCombine },
    { "_grTexCombineFunction@8", (void **) &g_pfnReal_grTexCombineFunction },
    { "_grTexDetailControl@16", (void **) &g_pfnReal_grTexDetailControl },
    { "_grTexDownloadMipMap@16", (void **) &g_pfnReal_grTexDownloadMipMap },
    { "_grTexDownloadMipMapLevel@32", (void **) &g_pfnReal_grTexDownloadMipMapLevel },
    { "_grTexDownloadMipMapLevelPartial@40", (void **) &g_pfnReal_grTexDownloadMipMapLevelPartial },
    { "_grTexDownloadTable@12", (void **) &g_pfnReal_grTexDownloadTable },
    { "_grTexDownloadTablePartial@20", (void **) &g_pfnReal_grTexDownloadTablePartial },
    { "_grTexFilterMode@12", (void **) &g_pfnReal_grTexFilterMode },
    { "_grTexLodBiasValue@8", (void **) &g_pfnReal_grTexLodBiasValue },
    { "_grTexMaxAddress@4", (void **) &g_pfnReal_grTexMaxAddress },
    { "_grTexMinAddress@4", (void **) &g_pfnReal_grTexMinAddress },
    { "_grTexMipMapMode@12", (void **) &g_pfnReal_grTexMipMapMode },
    { "_grTexMultibase@8", (void **) &g_pfnReal_grTexMultibase },
    { "_grTexMultibaseAddress@20", (void **) &g_pfnReal_grTexMultibaseAddress },
    { "_grTexNCCTable@8", (void **) &g_pfnReal_grTexNCCTable },
    { "_grTexSource@16", (void **) &g_pfnReal_grTexSource },
    { "_grTexTextureMemRequired@8", (void **) &g_pfnReal_grTexTextureMemRequired },
    { "_grTriStats@8", (void **) &g_pfnReal_grTriStats },
    { "_gu3dfGetInfo@8", (void **) &g_pfnReal_gu3dfGetInfo },
    { "_gu3dfLoad@8", (void **) &g_pfnReal_gu3dfLoad },
    { "_guAADrawTriangleWithClip@12", (void **) &g_pfnReal_guAADrawTriangleWithClip },
    { "_guAlphaSource@4", (void **) &g_pfnReal_guAlphaSource },
    { "_guColorCombineFunction@4", (void **) &g_pfnReal_guColorCombineFunction },
    { "_guDrawPolygonVertexListWithClip@8", (void **) &g_pfnReal_guDrawPolygonVertexListWithClip },
    { "_guDrawTriangleWithClip@12", (void **) &g_pfnReal_guDrawTriangleWithClip },
    { "_guEncodeRLE16@16", (void **) &g_pfnReal_guEncodeRLE16 },
    { "_guEndianSwapBytes@4", (void **) &g_pfnReal_guEndianSwapBytes },
    { "_guEndianSwapWords@4", (void **) &g_pfnReal_guEndianSwapWords },
    { "_guFbReadRegion@24", &g_pvReal_guFbReadRegion },
    { "_guFbWriteRegion@24", &g_pvReal_guFbWriteRegion },
    { "_guFogGenerateExp2@8", (void **) &g_pfnReal_guFogGenerateExp2 },
    { "_guFogGenerateExp@8", (void **) &g_pfnReal_guFogGenerateExp },
    { "_guFogGenerateLinear@12", (void **) &g_pfnReal_guFogGenerateLinear },
    { "_guFogTableIndexToW@4", (void **) &g_pfnReal_guFogTableIndexToW },
    { "_guMPDrawTriangle@12", &g_pvReal_guMPDrawTriangle },
    { "_guMPInit@0", &g_pvReal_guMPInit },
    { "_guMPTexCombineFunction@4", &g_pvReal_guMPTexCombineFunction },
    { "_guMPTexSource@8", &g_pvReal_guMPTexSource },
    { "_guMovieSetName@4", &g_pvReal_guMovieSetName },
    { "_guMovieStart@0", &g_pvReal_guMovieStart },
    { "_guMovieStop@0", &g_pvReal_guMovieStop },
    { "_guTexAllocateMemory@60", (void **) &g_pfnReal_guTexAllocateMemory },
    { "_guTexChangeAttributes@48", (void **) &g_pfnReal_guTexChangeAttributes },
    { "_guTexCombineFunction@8", (void **) &g_pfnReal_guTexCombineFunction },
    { "_guTexCreateColorMipMap@0", (void **) &g_pfnReal_guTexCreateColorMipMap },
    { "_guTexDownloadMipMap@12", (void **) &g_pfnReal_guTexDownloadMipMap },
    { "_guTexDownloadMipMapLevel@12", (void **) &g_pfnReal_guTexDownloadMipMapLevel },
    { "_guTexGetCurrentMipMap@4", (void **) &g_pfnReal_guTexGetCurrentMipMap },
    { "_guTexGetMipMapInfo@4", (void **) &g_pfnReal_guTexGetMipMapInfo },
    { "_guTexMemQueryAvail@4", (void **) &g_pfnReal_guTexMemQueryAvail },
    { "_guTexMemReset@0", (void **) &g_pfnReal_guTexMemReset },
    { "_guTexSource@4", (void **) &g_pfnReal_guTexSource },
    { "_pciClose@0", &g_pvReal_pciClose },
    { "_pciDeviceExists@4", &g_pvReal_pciDeviceExists },
    { "_pciFindCard@12", &g_pvReal_pciFindCard },
    { "_pciFindCardMulti@16", &g_pvReal_pciFindCardMulti },
    { "_pciFindFreeMTRR@4", &g_pvReal_pciFindFreeMTRR },
    { "_pciFindMTRRMatch@16", &g_pvReal_pciFindMTRRMatch },
    { "_pciGetConfigData@20", &g_pvReal_pciGetConfigData },
    { "_pciGetErrorCode@0", &g_pvReal_pciGetErrorCode },
    { "_pciGetErrorString@0", &g_pvReal_pciGetErrorString },
    { "_pciMapCard@20", &g_pvReal_pciMapCard },
    { "_pciMapCardMulti@24", &g_pvReal_pciMapCardMulti },
    { "_pciMapPhysicalToLinear@12", &g_pvReal_pciMapPhysicalToLinear },
    { "_pciOpen@0", &g_pvReal_pciOpen },
    { "_pciOutputDebugString@4", &g_pvReal_pciOutputDebugString },
    { "_pciSetConfigData@20", &g_pvReal_pciSetConfigData },
    { "_pciSetMTRR@16", &g_pvReal_pciSetMTRR },
    { "_pciSetPassThroughBase@4", &g_pvReal_pciSetPassThroughBase },
    { "_pciUnmapPhysical@8", &g_pvReal_pciUnmapPhysical },
};

const unsigned int g_iLoggerImportCount = 151;

