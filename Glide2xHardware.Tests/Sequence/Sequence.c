
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glide.h"
#include "glideext.h"
#include "glidehardware.h"

#define STANDIN_MARKER 0x5A5A0000

typedef unsigned int (__stdcall *PFN_StandInCallCount)(void);

static GrVertex g_rgSequenceVertex[3];
static FxU32 g_rgSequenceTextureBytes[256 * 256];
static GrFog_t g_rgSequenceFogTable[GR_FOG_TABLE_SIZE];
static int g_rgSequenceIndexList[3] = { 0, 1, 2 };

static PFN_StandInCallCount g_pfnStandInCallCount = 0;
static unsigned int g_dwCallsIssued = 0;
static unsigned int g_dwChecksFailed = 0;

static unsigned int StandInCallsAnswered(void)
{
	if (g_pfnStandInCallCount == 0)
	{
		return 0u;
	}
	return g_pfnStandInCallCount();
}

#define CHECK(condition, message) \
	do { if (!(condition)) { printf("FAIL %s: %s\r\n", (message), #condition); g_dwChecksFailed++; } } while (0)

static void ResolveStandInCallCount(void)
{
	HMODULE hModule = GlideHardware_DriverModule();

	if (hModule == 0)
	{
		return;
	}
#ifdef _M_IX86
	g_pfnStandInCallCount = (PFN_StandInCallCount) GetProcAddress(hModule, "_StandInCallCount@0");
#else
	g_pfnStandInCallCount = (PFN_StandInCallCount) GetProcAddress(hModule, "StandInCallCount");
#endif
}

#define CALL(statement) \
	do { g_dwCallsIssued++; statement; } while (0)
#define CALL_NOT_ISSUED(statement) \
	do { statement; } while (0)

static void FillSequenceData(void)
{
	int iIndex;

	for (iIndex = 0; iIndex < 3; iIndex++)
	{
		g_rgSequenceVertex[iIndex].x = (float) (iIndex * 100);
		g_rgSequenceVertex[iIndex].y = (float) (iIndex * 50);
		g_rgSequenceVertex[iIndex].z = 1.0f;
		g_rgSequenceVertex[iIndex].r = 255.0f;
		g_rgSequenceVertex[iIndex].g = 128.0f;
		g_rgSequenceVertex[iIndex].b = 64.0f;
		g_rgSequenceVertex[iIndex].ooz = 65535.0f;
		g_rgSequenceVertex[iIndex].a = 255.0f;
		g_rgSequenceVertex[iIndex].oow = 1.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[0].sow = 0.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[0].tow = 0.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[0].oow = 1.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[1].sow = 0.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[1].tow = 0.0f;
		g_rgSequenceVertex[iIndex].tmuvtx[1].oow = 1.0f;
	}
	for (iIndex = 0; iIndex < 256 * 256; iIndex++)
	{
		g_rgSequenceTextureBytes[iIndex] = (FxU32) iIndex;
	}
	for (iIndex = 0; iIndex < GR_FOG_TABLE_SIZE; iIndex++)
	{
		g_rgSequenceFogTable[iIndex] = (GrFog_t) iIndex;
	}
}

int main(int iArguments, char *rgpArguments[])
{
	char rgpTarget[MAX_PATH];
	char rgpLog[MAX_PATH];
	GrHwConfiguration hwConfiguration;
	GrState glideState;
	GrLfbInfo_t lfbInfo;
	GrSstPerfStats_t perfStats;
	GrMipMapId_t mMipMapId;
	FxBool bOpened;
	FxU32 dwFirst;
	FxU32 dwSecond;
	FxU32 dwWidth;
	FxU32 dwHeight;
	unsigned int dwCallsBeforeExtensions;

	if (iArguments != 5)
	{
		printf("use: Sequence.exe --target <driver to pass the calls to> --log <path of the log>\r\n");
		return 2;
	}
	if (strcmp(rgpArguments[1], "--target") != 0 || rgpArguments[2][0] == '\0')
	{
		printf("Sequence: --target must name the driver the layer passes its calls to\r\n");
		return 2;
	}
	if (strcmp(rgpArguments[3], "--log") != 0 || rgpArguments[4][0] == '\0')
	{
		printf("Sequence: --log must name the path of the call log\r\n");
		return 2;
	}
	lstrcpynA(rgpTarget, rgpArguments[2], MAX_PATH);
	lstrcpynA(rgpLog, rgpArguments[4], MAX_PATH);

	_putenv_s("GLIDE_HARDWARE_TARGET_DLL", rgpTarget);
	_putenv_s("GLIDE_HARDWARE_LOG_PATH", rgpLog);

	FillSequenceData();

	CALL(grGlideInit());
	ResolveStandInCallCount();
	CHECK(g_pfnStandInCallCount != 0, "the program resolved the call counter of the driver it passes its calls to");
	CHECK(StandInCallsAnswered() == 1, "the driver answered the first call of the sequence");

	CALL(grSstSelect(0));
	CALL(grSstQueryHardware(&hwConfiguration));
	bOpened = grSstWinOpen((FxU32) (uintptr_t) GetDesktopWindow(), GR_RESOLUTION_640x480,
	                       GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB, GR_ORIGIN_LOWER_LEFT, 2, 2);
	g_dwCallsIssued++;
	CHECK(bOpened != FXFALSE, "the driver opened the window the sequence asked for");
	CHECK(bOpened == STANDIN_MARKER, "the window open answered the value the driver answers with");

	CALL(grRenderBuffer(GR_BUFFER_BACKBUFFER));
	CALL(grColorMask(FXTRUE, FXTRUE));
	CALL(grDepthBufferMode(GR_DEPTHBUFFER_ZBUFFER));
	CALL(grDepthBufferFunction(GR_CMP_LESS));
	CALL(grDepthMask(FXTRUE));
	CALL(grDepthBiasLevel(4));
	CALL(grCullMode(GR_CULL_DISABLE));
	CALL(grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ONE_MINUS_SRC_ALPHA,
	                          GR_BLEND_ONE, GR_BLEND_ONE_MINUS_SRC_ALPHA));
	CALL(grAlphaCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL_ALPHA,
	                    GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE));
	CALL(grAlphaTestFunction(GR_CMP_ALWAYS));
	CALL(grAlphaTestReferenceValue(0xFF));
	CALL(grAlphaControlsITRGBLighting(FXFALSE));
	CALL(guAlphaSource(GR_ALPHASOURCE_TEXTURE_ALPHA));
	CALL(guColorCombineFunction(GR_COLORCOMBINE_DECAL_TEXTURE));
	CALL(grColorCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
	                    GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_TEXTURE, FXFALSE));
	CALL(grChromakeyMode(GR_CHROMAKEY_DISABLE));
	CALL(grChromakeyValue(0));
	CALL(grClipWindow(0, 0, 639, 479));
	CALL(grDitherMode(GR_DITHER_4x4));
	CALL(grFogMode(GR_FOG_WITH_TABLE));
	CALL(grFogColorValue(0x00202020));
	CALL(grFogTable(g_rgSequenceFogTable));
	CALL(grConstantColorValue(0xFFFFFFFF));
	CALL(grConstantColorValue4(1.0f, 1.0f, 1.0f, 1.0f));
	CALL(grGammaCorrectionValue(1.0f));

	mMipMapId = guTexAllocateMemory(GR_TMU0, 0x03, 256, 256, GR_TEXFMT_RGB_565,
	                                GR_MIPMAP_NEAREST, GR_LOD_256, GR_LOD_4, GR_ASPECT_1x1,
	                                GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP,
	                                GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED,
	                                0.0f, FXFALSE);
	g_dwCallsIssued++;
	CHECK(mMipMapId == STANDIN_MARKER, "the texture allocation answered the value the driver answers with");
	CALL(guTexDownloadMipMap(mMipMapId, g_rgSequenceTextureBytes, 0));
	CALL(guTexSource(mMipMapId));
	CALL(grTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL));
	CALL(grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP));
	CALL(grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED));
	CALL(grTexMipMapMode(GR_TMU0, GR_MIPMAP_NEAREST, FXTRUE));
	CALL(grTexDetailControl(GR_TMU0, 1, 0, 1.0f));
	CALL(grTexLodBiasValue(GR_TMU0, 0.0f));
	CALL(grTexNCCTable(GR_TMU0, GR_NCCTABLE_NCC0));
	CALL(grTexMultibase(GR_TMU0, FXFALSE));
	CALL(grTexMinAddress(GR_TMU0));
	CALL(grTexMaxAddress(GR_TMU0));
	CALL(guTexMemQueryAvail(GR_TMU0));
	CALL(guTexGetCurrentMipMap(GR_TMU0));
	CALL(guTexGetMipMapInfo(mMipMapId));
	CALL(guTexMemReset());

	CALL(grBufferClear(0x00101010, 0, GR_ZDEPTHVALUE_FARTHEST));
	CALL(grDrawPoint(g_rgSequenceVertex));
	CALL(grDrawLine(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1]));
	CALL(grDrawTriangle(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1], &g_rgSequenceVertex[2]));
	CALL(grDrawPolygon(3, g_rgSequenceIndexList, g_rgSequenceVertex));
	CALL(grDrawPolygonVertexList(3, g_rgSequenceVertex));
	CALL(grDrawPlanarPolygonVertexList(3, g_rgSequenceVertex));
	CALL(grAADrawPoint(&g_rgSequenceVertex[0]));
	CALL(grAADrawLine(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1]));
	CALL(grAADrawTriangle(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1], &g_rgSequenceVertex[2],
	                       FXTRUE, FXTRUE, FXTRUE));
	CALL(grAADrawPolygonVertexList(3, g_rgSequenceVertex));
	CALL(guAADrawTriangleWithClip(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1], &g_rgSequenceVertex[2]));
	CALL(guDrawTriangleWithClip(&g_rgSequenceVertex[0], &g_rgSequenceVertex[1], &g_rgSequenceVertex[2]));
	CALL(guDrawPolygonVertexListWithClip(3, g_rgSequenceVertex));
	CALL(grBufferSwap(1));

	memset(&lfbInfo, 0, sizeof(lfbInfo));
	lfbInfo.size = sizeof(lfbInfo);
	CALL(grLfbLock(GR_LFB_WRITE_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_8888,
	               GR_ORIGIN_UPPER_LEFT, FXFALSE, &lfbInfo));
	CALL(grLfbWriteColorFormat(GR_LFBWRITEMODE_8888));
	CALL(grLfbWriteColorSwizzle(FXFALSE, FXFALSE));
	CALL(grLfbConstantAlpha(0xFF));
	CALL(grLfbConstantDepth(0xFFFF));
	CALL(grLfbUnlock(GR_LFB_WRITE_ONLY, GR_BUFFER_FRONTBUFFER));

	CALL(grGlideGetState(&glideState));
	CALL(grGlideSetState(&glideState));
	CALL(grGlideShamelessPlug(FXTRUE));
	CALL(grHints(GR_HINT_STWHINT, 0));
	CALL(grSstPerfStats(&perfStats));
	CALL(grResetTriStats());
	CALL(grTriStats(&dwFirst, &dwSecond));
	CALL(grSstOrigin(GR_ORIGIN_LOWER_LEFT));
	CALL(grSstControl(GR_CONTROL_ACTIVATE));
	CALL(grSstIdle());
	dwWidth = grSstScreenWidth();
	g_dwCallsIssued++;
	dwHeight = grSstScreenHeight();
	g_dwCallsIssued++;
	CHECK(dwWidth == STANDIN_MARKER, "the screen width answered the value the driver answers with");
	CHECK(dwHeight == STANDIN_MARKER, "the screen height answered the value the driver answers with");
	CALL(grSstWinClose());
	CALL(grGlideShutdown());

	dwCallsBeforeExtensions = StandInCallsAnswered();
	CALL_NOT_ISSUED(gxSetResolutionMode(GX_RESOLUTION_HIGH));
	CALL_NOT_ISSUED(gxSetHighResolutionScaling(2));
	CALL_NOT_ISSUED(gxSetWindowMode(FXTRUE));
	CALL_NOT_ISSUED(gxSetWindowTitle(L"the hardware layer has no window to name"));
	CALL_NOT_ISSUED(gxSetMemoryMode(GX_MEMORY_HIGH, 128u));
#if _DEBUG
	CALL_NOT_ISSUED(gxEnableLogging(FXTRUE, "sequence_extensions_should_not_open.log"));
	CALL_NOT_ISSUED(gxExportBoardState("sequence_state_should_not_open.log", 0, 0, FXFALSE));
	CALL_NOT_ISSUED(gxCaptureBoard("sequence_capture_should_not_open"));
#endif
	CHECK(StandInCallsAnswered() == dwCallsBeforeExtensions,
	      "no extension entry point reached the driver");

	CHECK(StandInCallsAnswered() == g_dwCallsIssued,
	      "the driver answered exactly the calls the program issued");

	printf("calls issued: %u\r\n", g_dwCallsIssued);
	printf("driver answered: %u\r\n", StandInCallsAnswered());
	printf("log: %s\r\n", rgpLog);
	printf("checks failed: %u\r\n", g_dwChecksFailed);
	printf("result: %s\r\n", g_dwChecksFailed == 0 ? "PASS" : "FAIL");
	return g_dwChecksFailed == 0 ? 0 : 1;
}
