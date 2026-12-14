
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glide.h"
#include "glideext.h"
#include "glidehardware.h"

static unsigned int g_dwChecksFailed = 0;

static GrVertex g_rgNoDriverVertex;
static char rgpVersion[80];

#define CHECK(condition, message) \
	do { if (!(condition)) { printf("FAIL %s: %s\r\n", (message), #condition); g_dwChecksFailed++; } } while (0)

int main(int iArguments, char *rgpArguments[])
{
	char rgpTarget[MAX_PATH];
	char rgpLog[MAX_PATH];
	GrHwConfiguration hwConfiguration;
	GrState glideState;
	FxBool bOpened;
	FxU32 dwWidth;
	FxU32 dwHeight;
	FxU32 dwSwapped;
	FxFloat fFogWidth;
	GrMipMapInfo *ptrMipMapInfo;
	void *ptrVersionAnswer;

	if (iArguments != 5)
	{
		printf("use: NoDriver.exe --target <path of a driver that is not there> --log <path of the log>\r\n");
		return 2;
	}
	if (strcmp(rgpArguments[1], "--target") != 0 || rgpArguments[2][0] == '\0')
	{
		printf("NoDriver: --target must name a driver that is not there\r\n");
		return 2;
	}
	if (strcmp(rgpArguments[3], "--log") != 0 || rgpArguments[4][0] == '\0')
	{
		printf("NoDriver: --log must name the path of the call log\r\n");
		return 2;
	}
	lstrcpynA(rgpTarget, rgpArguments[2], MAX_PATH);
	lstrcpynA(rgpLog, rgpArguments[4], MAX_PATH);

	_putenv_s("GLIDE_HARDWARE_TARGET_DLL", rgpTarget);
	_putenv_s("GLIDE_HARDWARE_LOG_PATH", rgpLog);

	grGlideInit();
	CHECK(GlideHardware_DriverModule() == 0, "the layer found no driver behind the name it was given");

	bOpened = grSstWinOpen((FxU32) (uintptr_t) GetDesktopWindow(), GR_RESOLUTION_640x480,
	                       GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB, GR_ORIGIN_LOWER_LEFT, 2, 2);
	CHECK(bOpened == FXFALSE, "a call with no routine to pass it to answers FXFALSE");

	dwWidth = grSstScreenWidth();
	dwHeight = grSstScreenHeight();
	CHECK(dwWidth == 0 && dwHeight == 0, "a call with no routine to pass it to answers zero");

	fFogWidth = guFogTableIndexToW(5);
	CHECK(fFogWidth == 0.0f, "a call with no routine to pass it to answers zero as a float");

	dwSwapped = guEndianSwapWords(0x01020304);
	CHECK(dwSwapped == 0, "a call with no routine to pass it to answers zero as a swapped word");

	ptrMipMapInfo = guTexGetMipMapInfo(0);
	CHECK(ptrMipMapInfo == 0, "a call with no routine to pass it to answers a null pointer");

	grSstQueryHardware(&hwConfiguration);
	grGlideGetState(&glideState);
	grBufferSwap(1);
	grDrawPoint(&g_rgNoDriverVertex);
	grGlideShutdown();

	gxSetResolutionMode(GX_RESOLUTION_NATIVE);
	gxSetHighResolutionScaling(1);
	gxSetWindowMode(FXTRUE);
	gxSetWindowTitle(L"the hardware layer has no window to name");
	gxSetMemoryMode(GX_MEMORY_NATIVE, 0u);
#if _DEBUG
	gxEnableLogging(FXTRUE, "no_driver_extensions_should_not_open.log");
	gxExportBoardState("no_driver_state_should_not_open.log", 0, 0, FXFALSE);
	gxCaptureBoard("no_driver_capture_should_not_open");
#endif

	memset(rgpVersion, 'x', sizeof(rgpVersion) - 1);
	rgpVersion[sizeof(rgpVersion) - 1] = '\0';
	grGlideGetVersion(rgpVersion);
	ptrVersionAnswer = (void *) rgpVersion;
	CHECK(ptrVersionAnswer == (void *) rgpVersion, "the caller's version buffer is the caller's own");
	CHECK(rgpVersion[0] == 'x' && rgpVersion[1] == 'x', "the answer of a missing routine left the caller's buffer alone");

	printf("driver module: %s\r\n", GlideHardware_DriverModule() == 0 ? "none" : "loaded");
	printf("log: %s\r\n", rgpLog);
	printf("checks failed: %u\r\n", g_dwChecksFailed);
	printf("result: %s\r\n", g_dwChecksFailed == 0 ? "PASS" : "FAIL");
	return g_dwChecksFailed == 0 ? 0 : 1;
}
