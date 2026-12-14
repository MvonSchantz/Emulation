#include "pch.h"
#include "voodoo2.h"
#include "voodoo2_shaders.h"
#include "glide.h"
#include "glideprofile.h"
#include "../Direct3D11/Direct3D11Emulation.h"

#include <string.h>
#include <math.h>
#include <float.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

#if defined(_M_IX86) || defined(_M_X64)
#include <emmintrin.h>
#define VOODO2_HAS_SSE2 1
#endif

#ifndef D3D11_NO_EVAL
#define D3D11_NO_EVAL 0u
#endif

#define G_FOGCOLOR		0
#define G_COLOR0		1
#define G_COLOR1		2
#define G_MODES			3
#define G_MASKS			4
#define G_TEST			5
#define G_BLEND			6
#define G_CCRGB			7
#define G_CCALPHA		8
#define G_CCBITS		9
#define G_CCADD			10
#define G_MISC			11
#define G_FOGBLEND		12
#define G_FOGDELTA		28
#define G_TMU0			44
#define G_TMU1			52
#define G_TEXBASE		60
#define G_EXTRA			61
#define G_RENDER		62

#define G_TMU_GROUPS	8

static const FxU32 rglMipMapSize[4][9] = {
	{ 0x2000, 0x800, 0x200, 0x80, 0x20, 0x10, 8, 4, 4 },
	{ 0x4000, 0x1000, 0x400, 0x100, 0x40, 0x10, 8, 4, 4 },
	{ 0x8000, 0x2000, 0x800, 0x200, 0x80, 0x20, 0x10, 8, 4 },
	{ 0x10000, 0x4000, 0x1000, 0x400, 0x100, 0x40, 0x10, 4, 4 }
};

static int AspectRow(int iAspectRatio)
{
	if (iAspectRatio > GR_ASPECT_1x1)
		return GR_ASPECT_1x8 - iAspectRatio;
	return iAspectRatio;
}

int Voodoo2FormatBytes(int iFormat)
{
	return (iFormat >= GR_TEXFMT_16BIT) ? 2 : 1;
}

static void DecodeTexel(int iFormat, FxU32 dwRaw, const GuNccTable* ptrNcc, const GuTexPalette* ptrPalette,
	FxU8* pbR, FxU8* pbG, FxU8* pbB, FxU8* pbA);

static void BuildFormatColorTables();

static unsigned int NccIndexRowBits(unsigned int iIndex)
{
	const unsigned int iYRow = (iIndex >> 2) & 0x0f;
	const unsigned int iIRow = (iIndex >> 2) & 0x03;
	const unsigned int iQRow = iIndex & 0x03;
	return (1u << iYRow) | (1u << (16 + iIRow)) | (1u << (20 + iQRow));
}

void Voodoo2Board::RebuildPaletteColorTable(int iUnit)
{
	if (!IsOpen() || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	for (unsigned int iIndex = 0; iIndex < 256; iIndex++) {
		FxU8 r, g, b, a;
		DecodeTexel(GR_TEXFMT_P_8, iIndex, nullptr, &tmu.tPalette, &r, &g, &b, &a);
		tmu.rgPaletteColor[iIndex][0] = r;
		tmu.rgPaletteColor[iIndex][1] = g;
		tmu.rgPaletteColor[iIndex][2] = b;
		tmu.rgPaletteColor[iIndex][3] = a;
	}
}

void Voodoo2Board::RebuildNccColorTable(int iUnit, int iTable)
{
	if (!IsOpen() || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return;
	if (iTable < 0 || iTable > 1)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	for (unsigned int iIndex = 0; iIndex < 256; iIndex++) {
		FxU8 r, g, b, a;
		DecodeTexel(GR_TEXFMT_YIQ_422, iIndex, &tmu.tNcc[iTable], nullptr, &r, &g, &b, &a);
		tmu.rgNccColor[iTable][iIndex][0] = r;
		tmu.rgNccColor[iTable][iIndex][1] = g;
		tmu.rgNccColor[iTable][iIndex][2] = b;
		tmu.rgNccColor[iTable][iIndex][3] = a;
	}
}

static void CombineBits(int iFunction, int* pZeroOther, int* pSubLocal, int* pAddLocal)
{
	*pZeroOther = (iFunction == 0 || iFunction == 1 || iFunction == 2 ||
		iFunction == 9 || iFunction == 16) ? 1 : 0;
	*pSubLocal = (iFunction >= 6 && iFunction <= 9) || iFunction == 16 ? 1 : 0;
	*pAddLocal = 0;
	if (iFunction == 1 || iFunction == 4 || iFunction == 7 || iFunction == 9)
		*pAddLocal |= 1;
	if (iFunction == 2 || iFunction == 5 || iFunction == 8 || iFunction == 16)
		*pAddLocal |= 2;
}

static int LodBias88(float fBias)
{
	int iQuant = static_cast<int>((fBias + 0.125f) / 0.25f);
	if (iQuant < -32) iQuant = -32;
	if (iQuant > 31) iQuant = 31;
	return iQuant * 64;
}

static int FogModeRegister(int iMode)
{
	int iRegister = 0;
	int iSource = iMode & 0x3;
	if (iSource != GR_FOG_DISABLE)
		iRegister |= 1;
	if (iMode & GR_FOG_ADD2)
		iRegister |= 2;
	if (iMode & GR_FOG_MULT2)
		iRegister |= 4;
	switch (iSource) {
		case GR_FOG_WITH_ITERATED_ALPHA: iRegister |= 1 << 3; break;
		case GR_FOG_WITH_ITERATED_Z: iRegister |= 2 << 3; break;
	}
	return iRegister;
}

static int DepthModeRegister(int iMode)
{
	switch (iMode) {
		case GR_DEPTHBUFFER_ZBUFFER: return 1;
		case GR_DEPTHBUFFER_WBUFFER: return 2;
		case GR_DEPTHBUFFER_ZBUFFER_COMPARE_TO_BIAS: return 3;
		case GR_DEPTHBUFFER_WBUFFER_COMPARE_TO_BIAS: return 4;
	}
	return 0;
}

#if defined(_DEBUG)
static int Voodoo2Debug(void)
{
	static int iDbg = -1;
	if (iDbg < 0) {
		const char* p = getenv("VOODOO_DEBUG");
		iDbg = (p != nullptr && p[0] != 0) ? 1 : 0;
	}
	return iDbg;
}


int GlideLogIsOpen();
void GlideLogBoardLine(const char* pLine);


static void Voodoo2Log(const char* pFormat, ...)
{
	char rgLine[512];
	va_list rgArguments;
	va_start(rgArguments, pFormat);
	vsnprintf(rgLine, sizeof(rgLine), pFormat, rgArguments);
	va_end(rgArguments);
	if (Voodoo2Debug())
		fputs(rgLine, stderr);
	if (GlideLogIsOpen())
		GlideLogBoardLine(rgLine);
}

static int Voodoo2StateLog(void)
{
	return (Voodoo2Debug() || GlideLogIsOpen()) ? 1 : 0;
}



static int Voodoo2ReadbackDebug(void)
{
	static int iDbg = -1;
	if (iDbg < 0) {
		const char* p = getenv("VOODOO_DEBUG_READBACK");
		iDbg = (p != nullptr && p[0] != 0) ? 1 : 0;
	}
	return iDbg;
}


static int Voodoo2WatchChain(void)
{
	static int iChain = -2;
	if (iChain == -2) {
		const char* p = getenv("VOODOO_DEBUG_DRAWCHAIN");
		iChain = (p != nullptr) ? atoi(p) : -1;
		if (iChain < 0)
			iChain = -1;
	}
	return iChain;
}
#endif

Voodoo2Board::Voodoo2Board()
{
	display = nullptr;
	device = nullptr;
	context = nullptr;

	pVertexShader = nullptr;
	pPixelShader = nullptr;
	pFillVertexShader = nullptr;
	pFillPixelShader = nullptr;
	pPlaneBuffer = nullptr;
	pStateBuffer = nullptr;
	pFillBuffer = nullptr;
	pRasterizer = nullptr;
	pPointSampler = nullptr;
	pCounters = nullptr;
	pCountersUAV = nullptr;
	pCountersStaging = nullptr;
#if defined(_DEBUG)
	pDrawLogFolder = nullptr;
	fDebugDrawOverClipWindow = 0;
#endif
#if defined(PERFORMANCE_TEST)
	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++)
	{
		rgpGpuDisjoint[iSlot] = nullptr;
		rgpGpuDrawStart[iSlot] = nullptr;
		rgpGpuSwapEntry[iSlot] = nullptr;
		rgpGpuScanOutEnd[iSlot] = nullptr;
		rgpGpuPresentStart[iSlot] = nullptr;
		rgfGpuWindowOpen[iSlot] = 0;
		rgfGpuWindowPending[iSlot] = 0;
		qwGpuSlotFrame[iSlot] = 0ULL;
		qwGpuDrawStartStamp[iSlot] = 0ULL;
		qwGpuSwapEntryStamp[iSlot] = 0ULL;
		qwGpuScanOutEndStamp[iSlot] = 0ULL;
		qwGpuPresentStartStamp[iSlot] = 0ULL;
	}
	qwGpuFrame = 0ULL;
	fGpuDrawStartStamped = 0;
	fGpuDrawMs = 0.0;
	fGpuScanOutMs = 0.0;
	qwGpuWindowFrame = 0ULL;
	fGpuWindowValid = 0;
	qwGpuDisjointReadCount = 0ULL;
	qwGpuDisjointReadyCount = 0ULL;
	qwGpuWindowReportedCount = 0ULL;
	qwGpuPresentWindowCount = 0ULL;
	qwGpuStampReadyCount = 0ULL;
	qwGpuFrameNoDrawCount = 0ULL;
	fGpuStatusNoted = 0;
#endif

	iNativeWidth = 0;
	iNativeHeight = 0;
	iHighScale = 1;
	dwTmuMemory = 0;

	memset(strLastError, 0, sizeof(strLastError));

	iRenderIndex = 0;
	iDisplayIndex = 0;
	iColorBufferCount = 2;

	rgLockBuffer[0] = -1;
	rgLockBuffer[1] = -1;
	rgLockWriteMode[0] = 0;
	rgLockWriteMode[1] = 0;
	rgLockOrigin[0] = 0;
	rgLockOrigin[1] = 0;
	rgLockPixelPipeline[0] = 0;
	rgLockPixelPipeline[1] = 0;

	for (int i = 0; i < GLIDE_NUM_TMU; i++)
	{
		Voodoo2Tmu& tmu = rgTmu[i];
		for (size_t iChain = 0; iChain < tmu.rgChains.size(); iChain++) {
			tmu.rgChains[iChain].pTexture = nullptr;
			tmu.rgChains[iChain].pView = nullptr;
		}
	}

	pLevelStaging = nullptr;
	iStagingWidth = 0;
	iStagingHeight = 0;
	pNoTexture = nullptr;
	pNoTextureView = nullptr;

	planes.pColorStaging = nullptr;
	planes.pDepthStaging = nullptr;
	planes.pAlphaStaging = nullptr;
	planes.pDepth = nullptr;
	planes.pDepthUAV = nullptr;
	planes.pAlpha = nullptr;
	planes.pAlphaUAV = nullptr;
	for (int i = 0; i < Voodoo2Planes::ciColorBuffers; i++)
	{
		planes.pColor[i] = nullptr;
		planes.pColorUAV[i] = nullptr;
	}

	dwClearedPixels = 0;
}

Voodoo2Board::~Voodoo2Board()
{
	Close();
}

int Voodoo2Board::IsOpen() const
{
	return (pPixelShader != nullptr) ? 1 : 0;
}

int Voodoo2Board::NativeWidth() const { return iNativeWidth; }
int Voodoo2Board::NativeHeight() const { return iNativeHeight; }
int Voodoo2Board::HighScale() const { return iHighScale; }
int Voodoo2Board::FrameWidth() const { return iNativeWidth * iHighScale; }
int Voodoo2Board::FrameHeight() const { return iNativeHeight * iHighScale; }
FxU32 Voodoo2Board::TmuMemoryBytes() const { return dwTmuMemory; }

#if defined(_DEBUG)
const std::vector<Voodoo2DrawLogEntry>& Voodoo2Board::DrawLog() const
{
	return vecDrawLog;
}

void Voodoo2Board::ClearDrawLog(void)
{
	vecDrawLog.clear();
}

void Voodoo2Board::RecordSwapInDrawLog(void)
{
	if (pDrawLogFolder == nullptr)
		return;

	Voodoo2DrawLogEntry tEntry;
	memset(&tEntry, 0, sizeof(tEntry));
	tEntry.iVertexCount = -1;
	vecDrawLog.push_back(tEntry);
}
#endif

const Voodoo2Tmu* Voodoo2Board::Tmu(int iUnit) const
{
	if (iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return nullptr;
	return &rgTmu[iUnit];
}

const char* Voodoo2Board::LastErrorText(void) const
{
	if (strLastError[0] == 0)
		return "the board open failed";
	return strLastError;
}

void Voodoo2Board::GetPerfStats(GrSstPerfStats_t* ptrStats)
{
	if (ptrStats == nullptr)
		return;

	memset(ptrStats, 0, sizeof(*ptrStats));
	if (!IsOpen() || pCounters == nullptr || pCountersStaging == nullptr)
		return;

	UnbindPipeline();

	context->CopyResource(pCountersStaging, pCounters);

	D3D11_MAPPED_SUBRESOURCE ms;
	if (SUCCEEDED(context->Map(pCountersStaging, 0, D3D11_MAP_READ, 0, &ms))) {
		const FxU32* pdw = static_cast<const FxU32*>(ms.pData);
		ptrStats->pixelsIn = pdw[ciCounterPixelsIn];
		ptrStats->chromaFail = pdw[ciCounterChromaFail];
		ptrStats->zFuncFail = pdw[ciCounterZFuncFail];
		ptrStats->aFuncFail = pdw[ciCounterAlphaFuncFail];
		ptrStats->pixelsOut = pdw[ciCounterPixelsOut] + dwClearedPixels;
		context->Unmap(pCountersStaging, 0);
	}

	ResetPerfStats();

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "perf stats: in %u chroma %u z %u alpha %u out %u\n", (unsigned) ptrStats->pixelsIn,
			(unsigned) ptrStats->chromaFail, (unsigned) ptrStats->zFuncFail, (unsigned) ptrStats->aFuncFail,
			(unsigned) ptrStats->pixelsOut);
#endif
}

void Voodoo2Board::ResetPerfStats(void)
{
	dwClearedPixels = 0;

	if (context == nullptr || pCountersUAV == nullptr)
		return;

	const UINT rgZero[ciCounterEntries] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	context->ClearUnorderedAccessViewUint(pCountersUAV, rgZero);
}

int Voodoo2Board::Open(GlideSst& sst, Direct3D11Display* pDisplay, int iNativeWidthIn, int iNativeHeightIn,
	int iHighScaleIn, FxU32 dwTmuMemoryIn)
{
	Close();

#if defined(_DEBUG)
	vecDrawLog.clear();
#endif

#if defined(_DEBUG)
	const char* pExportFolder = getenv("VOODOO_EXPORT_DIR");
	pDrawLogFolder = (pExportFolder != nullptr && pExportFolder[0] != 0) ? pExportFolder : nullptr;
#endif

	display = pDisplay;
	device = display->GetDevice();
	context = display->GetDeviceContext();
	if (device == nullptr || context == nullptr) {
		strncpy(strLastError, "the display gives no device", sizeof(strLastError) - 1);
		strLastError[sizeof(strLastError) - 1] = 0;
		return 0;
	}

	iNativeWidth = iNativeWidthIn;
	iNativeHeight = iNativeHeightIn;
	iHighScale = (iHighScaleIn < 1) ? 1 : ((iHighScaleIn > 4) ? 4 : iHighScaleIn);
	dwTmuMemory = dwTmuMemoryIn;

	iColorBufferCount = (sst.iColorBuffers >= 2) ? 2 : 1;
	iDisplayIndex = 0;
	iRenderIndex = (iColorBufferCount >= 2) ? 1 : 0;

	for (int i = 0; i < GLIDE_NUM_TMU; i++) {
		Voodoo2Tmu& tmu = rgTmu[i];
		tmu.rgMemory.assign(static_cast<size_t>(dwTmuMemory), 0);
		tmu.rgChains.clear();
		tmu.mapChainByAddress.clear();
		for (int range = 0; range < 4; range++)
			tmu.rgRangeChain[range] = -1;
		memset(&tmu.tNcc[0], 0, sizeof(tmu.tNcc));
		memset(&tmu.tPalette, 0, sizeof(tmu.tPalette));
		tmu.iNccSelect = 0;
		for (unsigned int iIndex = 0; iIndex < 256; iIndex++)
			tmu.dwNccIndexRows[iIndex] = NccIndexRowBits(iIndex);
		memset(tmu.rgPaletteSeen, 0, sizeof(tmu.rgPaletteSeen));
		tmu.uPaletteStamp = 1;
		RebuildPaletteColorTable(i);
		RebuildNccColorTable(i, 0);
		RebuildNccColorTable(i, 1);
	}

	BuildFormatColorTables();

	if (CreateDeviceState() == 0) {
		ReleaseDeviceState();
		return 0;
	}

	int iImageWidth = iNativeWidth;
	int iImageHeight = iNativeHeight;
	planes.iImageWidth = iImageWidth;
	planes.iImageHeight = iImageHeight;
	for (int i = 0; i < Voodoo2Planes::ciColorBuffers; i++) {
		planes.rgColorImage[i].assign(iImageWidth * iImageHeight, 0);
		planes.rgAlphaImage[i].assign(iImageWidth * iImageHeight, 0);
	}
	planes.rgDepthImage.assign(iImageWidth * iImageHeight, 0);

	rgLockBuffer[0] = -1;
	rgLockBuffer[1] = -1;
	rgLockPixelPipeline[0] = 0;
	rgLockPixelPipeline[1] = 0;
#if defined(PERFORMANCE_TEST)
	D3D11_QUERY_DESC tQueryDesc = {};
	tQueryDesc.MiscFlags = 0;
	tQueryDesc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
		if (FAILED(device->CreateQuery(&tQueryDesc, &rgpGpuDisjoint[iSlot]))) {
			rgpGpuDisjoint[iSlot] = nullptr;
		}
	}
	tQueryDesc.Query = D3D11_QUERY_TIMESTAMP;
	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
		if (FAILED(device->CreateQuery(&tQueryDesc, &rgpGpuDrawStart[iSlot]))) {
			rgpGpuDrawStart[iSlot] = nullptr;
		}
		if (FAILED(device->CreateQuery(&tQueryDesc, &rgpGpuSwapEntry[iSlot]))) {
			rgpGpuSwapEntry[iSlot] = nullptr;
		}
		if (FAILED(device->CreateQuery(&tQueryDesc, &rgpGpuScanOutEnd[iSlot]))) {
			rgpGpuScanOutEnd[iSlot] = nullptr;
		}
		if (FAILED(device->CreateQuery(&tQueryDesc, &rgpGpuPresentStart[iSlot]))) {
			rgpGpuPresentStart[iSlot] = nullptr;
		}
	}
	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
		rgfGpuWindowPending[iSlot] = 0;
		rgfGpuWindowOpen[iSlot] = (rgpGpuDisjoint[iSlot] != nullptr) ? 1 : 0;
		if (rgfGpuWindowOpen[iSlot] != 0) {
			context->Begin(rgpGpuDisjoint[iSlot]);
		}
	}
	fGpuDrawStartStamped = 0;
#endif

	return 1;
}

void Voodoo2Board::Close(void)
{
	ReleaseDeviceState();

	for (int i = 0; i < GLIDE_NUM_TMU; i++) {
		Voodoo2Tmu& tmu = rgTmu[i];
		tmu.rgMemory.clear();
		ClearChains(i);
	}

	planes.iImageWidth = 0;
	planes.iImageHeight = 0;
	for (int i = 0; i < Voodoo2Planes::ciColorBuffers; i++) {
		planes.rgColorImage[i].clear();
		planes.rgAlphaImage[i].clear();
	}
	planes.rgDepthImage.clear();

	display = nullptr;
	device = nullptr;
	context = nullptr;
}

int Voodoo2Board::CreateDeviceState(void)
{
	const int iFrameWidth = FrameWidth();
	const int iFrameHeight = FrameHeight();

	ID3DBlob* pVertexBlob = nullptr;
	ID3DBlob* pPixelBlob = nullptr;
	ID3DBlob* pErrorBlob = nullptr;

#define BOARD_FAIL(str) { strncpy(strLastError, (str), sizeof(strLastError) - 1); \
		strLastError[sizeof(strLastError) - 1] = 0; return 0; }

	strncpy(strLastError, "the board shaders did not compile", sizeof(strLastError) - 1);

	const std::string strShader = Voodoo2ShaderSource;
	const char* strSource = strShader.c_str();
	size_t cbSource = strShader.size();

	if (FAILED(D3DCompile(strSource, cbSource, "voodoo2_shaders.h", nullptr, nullptr, "VSMain", "vs_5_0",
		D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pVertexBlob, &pErrorBlob))) {
		if (pErrorBlob != nullptr) {
			strncpy(strLastError, static_cast<const char*>(pErrorBlob->GetBufferPointer()), sizeof(strLastError) - 1);
			strLastError[sizeof(strLastError) - 1] = 0;
#if defined(_DEBUG)
			OutputDebugStringA((const char*) pErrorBlob->GetBufferPointer());
#endif
		}
		if (pErrorBlob) pErrorBlob->Release();
		return 0;
	}
	if (pErrorBlob) pErrorBlob->Release();

	if (FAILED(D3DCompile(strSource, cbSource, "voodoo2_shaders.h", nullptr, nullptr, "PSMain", "ps_5_0",
		D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pPixelBlob, &pErrorBlob))) {
		if (pErrorBlob != nullptr) {
			strncpy(strLastError, static_cast<const char*>(pErrorBlob->GetBufferPointer()), sizeof(strLastError) - 1);
			strLastError[sizeof(strLastError) - 1] = 0;
#if defined(_DEBUG)
			OutputDebugStringA((const char*) pErrorBlob->GetBufferPointer());
#endif
		}
		if (pErrorBlob) pErrorBlob->Release();
		if (pVertexBlob) pVertexBlob->Release();
		return 0;
	}
	if (pErrorBlob) pErrorBlob->Release();

	if (FAILED(device->CreateVertexShader(pVertexBlob->GetBufferPointer(), pVertexBlob->GetBufferSize(), nullptr,
		&pVertexShader))) {
		pVertexBlob->Release(); pPixelBlob->Release();
		BOARD_FAIL("the vertex shader would not build");
	}
	if (FAILED(device->CreatePixelShader(pPixelBlob->GetBufferPointer(), pPixelBlob->GetBufferSize(), nullptr,
		&pPixelShader))) {
		pVertexBlob->Release(); pPixelBlob->Release();
		BOARD_FAIL("the pixel shader would not build");
	}
	pVertexBlob->Release();
	pPixelBlob->Release();

	if (FAILED(D3DCompile(strSource, cbSource, "voodoo2_shaders.h", nullptr, nullptr, "FillVSMain",
		"vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pVertexBlob, &pErrorBlob))) {
		if (pErrorBlob != nullptr) {
			strncpy(strLastError, static_cast<const char*>(pErrorBlob->GetBufferPointer()), sizeof(strLastError) - 1);
			strLastError[sizeof(strLastError) - 1] = 0;
#if defined(_DEBUG)
			OutputDebugStringA((const char*) pErrorBlob->GetBufferPointer());
#endif
		}
		if (pErrorBlob) pErrorBlob->Release();
		return 0;
	}
	if (pErrorBlob) pErrorBlob->Release();

	if (FAILED(D3DCompile(strSource, cbSource, "voodoo2_shaders.h", nullptr, nullptr, "FillPSMain",
		"ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &pPixelBlob, &pErrorBlob))) {
		if (pErrorBlob != nullptr) {
			strncpy(strLastError, static_cast<const char*>(pErrorBlob->GetBufferPointer()), sizeof(strLastError) - 1);
			strLastError[sizeof(strLastError) - 1] = 0;
#if defined(_DEBUG)
			OutputDebugStringA((const char*) pErrorBlob->GetBufferPointer());
#endif
		}
		if (pErrorBlob) pErrorBlob->Release();
		if (pVertexBlob) pVertexBlob->Release();
		return 0;
	}
	if (pErrorBlob) pErrorBlob->Release();

	if (FAILED(device->CreateVertexShader(pVertexBlob->GetBufferPointer(), pVertexBlob->GetBufferSize(), nullptr,
		&pFillVertexShader))) {
		pVertexBlob->Release(); pPixelBlob->Release();
		BOARD_FAIL("the fill vertex shader would not build");
	}
	if (FAILED(device->CreatePixelShader(pPixelBlob->GetBufferPointer(), pPixelBlob->GetBufferSize(), nullptr,
		&pFillPixelShader))) {
		pVertexBlob->Release(); pPixelBlob->Release();
		BOARD_FAIL("the fill pixel shader would not build");
	}
	pVertexBlob->Release();
	pPixelBlob->Release();

	D3D11_BUFFER_DESC bd;
	memset(&bd, 0, sizeof(bd));
	bd.ByteWidth = (UINT) sizeof(PlaneState);
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(device->CreateBuffer(&bd, nullptr, &pPlaneBuffer)))
		BOARD_FAIL("the plane constant buffer would not build");

	bd.ByteWidth = (UINT) sizeof(BoardState);
	if (FAILED(device->CreateBuffer(&bd, nullptr, &pStateBuffer)))
		BOARD_FAIL("the board state constant buffer would not build");

	bd.ByteWidth = 3 * 4 * sizeof(float);
	if (FAILED(device->CreateBuffer(&bd, nullptr, &pFillBuffer)))
		BOARD_FAIL("the fill constant buffer would not build");

	D3D11_RASTERIZER_DESC rd;
	memset(&rd, 0, sizeof(rd));
	rd.FillMode = D3D11_FILL_SOLID;
	rd.CullMode = D3D11_CULL_NONE;
	rd.FrontCounterClockwise = FALSE;
	rd.DepthClipEnable = FALSE;
	rd.ScissorEnable = TRUE;
	if (FAILED(device->CreateRasterizerState(&rd, &pRasterizer)))
		BOARD_FAIL("the rasterizer state would not build");

	D3D11_SAMPLER_DESC sd;
	memset(&sd, 0, sizeof(sd));
	sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sd.MinLOD = 0;
	sd.MaxLOD = FLT_MAX;
	if (FAILED(device->CreateSamplerState(&sd, &pPointSampler)))
		BOARD_FAIL("the texture sampler would not build");

	D3D11_BUFFER_DESC cbd;
	memset(&cbd, 0, sizeof(cbd));
	cbd.ByteWidth = 8 * (UINT) sizeof(FxU32);
	cbd.Usage = D3D11_USAGE_DEFAULT;
	cbd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	if (FAILED(device->CreateBuffer(&cbd, nullptr, &pCounters)))
		BOARD_FAIL("the drawing counters buffer would not build");

	D3D11_UNORDERED_ACCESS_VIEW_DESC cud;
	memset(&cud, 0, sizeof(cud));
	cud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	cud.Format = DXGI_FORMAT_R32_UINT;
	cud.Buffer.FirstElement = 0;
	cud.Buffer.NumElements = 8;
	if (FAILED(device->CreateUnorderedAccessView(pCounters, &cud, &pCountersUAV)))
		BOARD_FAIL("the drawing counters view would not build");

	cbd.Usage = D3D11_USAGE_STAGING;
	cbd.BindFlags = 0;
	cbd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	if (FAILED(device->CreateBuffer(&cbd, nullptr, &pCountersStaging)))
		BOARD_FAIL("the drawing counters staging buffer would not build");

	const UINT rgCounterZero[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	context->ClearUnorderedAccessViewUint(pCountersUAV, rgCounterZero);

	D3D11_TEXTURE2D_DESC td;
	memset(&td, 0, sizeof(td));
	td.Width = static_cast<UINT>(iFrameWidth);
	td.Height = static_cast<UINT>(iFrameHeight);
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.SampleDesc.Count = 1;
	td.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.Format = DXGI_FORMAT_R8G8B8A8_UINT;

	for (int i = 0; i < Voodoo2Planes::ciColorBuffers; i++) {
		if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pColor[i])))
			BOARD_FAIL("a frame buffer plane or texture array would not build");
		D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
		memset(&ud, 0, sizeof(ud));
		ud.Format = DXGI_FORMAT_R8G8B8A8_UINT;
		ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
		if (FAILED(device->CreateUnorderedAccessView(planes.pColor[i], &ud, &planes.pColorUAV[i])))
			BOARD_FAIL("a frame buffer plane or texture array would not build");
	}

	td.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	td.Format = DXGI_FORMAT_R32_FLOAT;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pDepth)))
		BOARD_FAIL("a frame buffer plane or texture array would not build");
	{
		D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
		memset(&ud, 0, sizeof(ud));
		ud.Format = DXGI_FORMAT_R32_FLOAT;
		ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
		if (FAILED(device->CreateUnorderedAccessView(planes.pDepth, &ud, &planes.pDepthUAV)))
			BOARD_FAIL("a frame buffer plane or texture array would not build");
	}
	if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pAlpha)))
		BOARD_FAIL("a frame buffer plane or texture array would not build");
	{
		D3D11_UNORDERED_ACCESS_VIEW_DESC ud;
		memset(&ud, 0, sizeof(ud));
		ud.Format = DXGI_FORMAT_R32_FLOAT;
		ud.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
		if (FAILED(device->CreateUnorderedAccessView(planes.pAlpha, &ud, &planes.pAlphaUAV)))
			BOARD_FAIL("a frame buffer plane or texture array would not build");
	}

	td.BindFlags = 0;
	td.Usage = D3D11_USAGE_STAGING;
	td.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
	td.Format = DXGI_FORMAT_R8G8B8A8_UINT;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pColorStaging)))
		BOARD_FAIL("a frame buffer plane staging surface would not build");
	td.Format = DXGI_FORMAT_R32_FLOAT;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pDepthStaging)))
		BOARD_FAIL("a frame buffer plane or texture array would not build");
	if (FAILED(device->CreateTexture2D(&td, nullptr, &planes.pAlphaStaging)))
		BOARD_FAIL("a frame buffer plane or texture array would not build");

	if (CreateNoTexture() == 0)
		BOARD_FAIL("the board's no texture would not build");

	View.TopLeftX = 0.0f;
	View.TopLeftY = 0.0f;
	View.Width = static_cast<float>(iFrameWidth);
	View.Height = static_cast<float>(iFrameHeight);
	View.MinDepth = 0.0f;
	View.MaxDepth = 1.0f;

	Scissor.left = 0;
	Scissor.top = 0;
	Scissor.right = static_cast<LONG>(iFrameWidth);
	Scissor.bottom = static_cast<LONG>(iFrameHeight);

#undef BOARD_FAIL

#if defined(_DEBUG)
	VerifySpanDecoders();
#endif

	return 1;
}

void Voodoo2Board::ReleaseDeviceState(void)
{
	for (int i = 0; i < GLIDE_NUM_TMU; i++)
		ClearChains(i);

	if (pLevelStaging) { pLevelStaging->Release(); pLevelStaging = nullptr; }
	iStagingWidth = 0;
	iStagingHeight = 0;
	if (pNoTextureView) { pNoTextureView->Release(); pNoTextureView = nullptr; }
	if (pNoTexture) { pNoTexture->Release(); pNoTexture = nullptr; }

	if (planes.pColorStaging) { planes.pColorStaging->Release(); planes.pColorStaging = nullptr; }
	if (planes.pDepthStaging) { planes.pDepthStaging->Release(); planes.pDepthStaging = nullptr; }
	if (planes.pAlphaStaging) { planes.pAlphaStaging->Release(); planes.pAlphaStaging = nullptr; }

	for (int i = 0; i < Voodoo2Planes::ciColorBuffers; i++) {
		if (planes.pColorUAV[i]) { planes.pColorUAV[i]->Release(); planes.pColorUAV[i] = nullptr; }
		if (planes.pColor[i]) { planes.pColor[i]->Release(); planes.pColor[i] = nullptr; }
	}
	if (planes.pDepthUAV) { planes.pDepthUAV->Release(); planes.pDepthUAV = nullptr; }
	if (planes.pDepth) { planes.pDepth->Release(); planes.pDepth = nullptr; }
	if (planes.pAlphaUAV) { planes.pAlphaUAV->Release(); planes.pAlphaUAV = nullptr; }
	if (planes.pAlpha) { planes.pAlpha->Release(); planes.pAlpha = nullptr; }

	if (pCountersStaging) { pCountersStaging->Release(); pCountersStaging = nullptr; }
	if (pCountersUAV) { pCountersUAV->Release(); pCountersUAV = nullptr; }
	if (pCounters) { pCounters->Release(); pCounters = nullptr; }

#if defined(PERFORMANCE_TEST)
	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
		if (rgpGpuDisjoint[iSlot] != nullptr) {
			rgpGpuDisjoint[iSlot]->Release();
			rgpGpuDisjoint[iSlot] = nullptr;
		}
		if (rgpGpuDrawStart[iSlot] != nullptr) {
			rgpGpuDrawStart[iSlot]->Release();
			rgpGpuDrawStart[iSlot] = nullptr;
		}
		if (rgpGpuSwapEntry[iSlot] != nullptr) {
			rgpGpuSwapEntry[iSlot]->Release();
			rgpGpuSwapEntry[iSlot] = nullptr;
		}
		if (rgpGpuScanOutEnd[iSlot] != nullptr) {
			rgpGpuScanOutEnd[iSlot]->Release();
			rgpGpuScanOutEnd[iSlot] = nullptr;
		}
		if (rgpGpuPresentStart[iSlot] != nullptr) {
			rgpGpuPresentStart[iSlot]->Release();
			rgpGpuPresentStart[iSlot] = nullptr;
		}
		rgfGpuWindowOpen[iSlot] = 0;
		rgfGpuWindowPending[iSlot] = 0;
	}
#endif

	if (pPointSampler) { pPointSampler->Release(); pPointSampler = nullptr; }

	if (pRasterizer) { pRasterizer->Release(); pRasterizer = nullptr; }
	if (pStateBuffer) { pStateBuffer->Release(); pStateBuffer = nullptr; }
	if (pFillBuffer) { pFillBuffer->Release(); pFillBuffer = nullptr; }
	if (pPlaneBuffer) { pPlaneBuffer->Release(); pPlaneBuffer = nullptr; }
	if (pFillPixelShader) { pFillPixelShader->Release(); pFillPixelShader = nullptr; }
	if (pFillVertexShader) { pFillVertexShader->Release(); pFillVertexShader = nullptr; }
	if (pPixelShader) { pPixelShader->Release(); pPixelShader = nullptr; }
	if (pVertexShader) { pVertexShader->Release(); pVertexShader = nullptr; }

	rgLockBuffer[0] = -1;
	rgLockBuffer[1] = -1;
	rgLockPixelPipeline[0] = 0;
	rgLockPixelPipeline[1] = 0;
}

void Voodoo2Board::BuildState(GlideSst& sst, BoardState* ptrState)
{
#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneBuildStateFixed);
#endif
	memset(ptrState, 0, sizeof(*ptrState));
	float (*g)[4] = ptrState->rgGroup;

	g[G_FOGCOLOR][0] = static_cast<float>((sst.dwFogColor >> 24) & 0xff);
	g[G_FOGCOLOR][1] = static_cast<float>((sst.dwFogColor >> 16) & 0xff);
	g[G_FOGCOLOR][2] = static_cast<float>((sst.dwFogColor >> 8) & 0xff);
	g[G_FOGCOLOR][3] = static_cast<float>(sst.dwFogColor & 0xff);

	float fConstantAlpha = static_cast<float>((sst.dwConstantColor >> 24) & 0xff);
	float fConstantRed = static_cast<float>((sst.dwConstantColor >> 16) & 0xff);
	float fConstantGreen = static_cast<float>((sst.dwConstantColor >> 8) & 0xff);
	float fConstantBlue = static_cast<float>(sst.dwConstantColor & 0xff);
	for (int i = G_COLOR0; i <= G_COLOR1; i++) {
		g[i][0] = fConstantAlpha;
		g[i][1] = fConstantRed;
		g[i][2] = fConstantGreen;
		g[i][3] = fConstantBlue;
	}

	int iDitherRegister = 0;
	if (sst.iDitherMode == GR_DITHER_2x2)
		iDitherRegister = 2;
	else if (sst.iDitherMode == GR_DITHER_4x4)
		iDitherRegister = 1;

	int iFogRegister = FogModeRegister(sst.iFogMode);
	if (sst.iDitherMode == GR_DITHER_4x4)
		iFogRegister |= 1 << 6;

	int dwChromaKey = static_cast<int>(sst.dwChromakeyValue & 0x00ffffffu);

	g[G_MODES][0] = static_cast<float>(iDitherRegister);
	g[G_MODES][1] = static_cast<float>(iFogRegister);
	g[G_MODES][2] = (sst.iChromakeyMode != GR_CHROMAKEY_DISABLE) ? 1.0f : 0.0f;
	g[G_MODES][3] = static_cast<float>(dwChromaKey);

	g[G_MASKS][0] = sst.fColorMaskRgb ? 1.0f : 0.0f;
	g[G_MASKS][1] = sst.fColorMaskAlpha ? 1.0f : 0.0f;
	g[G_MASKS][2] = static_cast<float>(DepthModeRegister(sst.iDepthBufferMode));
	g[G_MASKS][3] = static_cast<float>(sst.iDepthBufferFunction);

	g[G_TEST][0] = sst.iDepthMask ? 1.0f : 0.0f;
	g[G_TEST][1] = static_cast<float>(sst.iAlphaTestFunction);
	g[G_TEST][2] = static_cast<float>(sst.iAlphaTestReferenceValue & 0xff);
	g[G_TEST][3] = 0.0f;

	g[G_BLEND][0] = static_cast<float>(sst.iAlphaBlendRgbSource);
	g[G_BLEND][1] = static_cast<float>(sst.iAlphaBlendRgbDest);
	g[G_BLEND][2] = static_cast<float>(sst.iAlphaBlendAlphaSource);
	g[G_BLEND][3] = static_cast<float>(sst.iAlphaBlendAlphaDest);

	g[G_CCRGB][0] = static_cast<float>(sst.iColorCombineRgbFunction);
	g[G_CCRGB][1] = static_cast<float>(sst.iColorCombineRgbFactor);
	g[G_CCRGB][2] = static_cast<float>(sst.iColorCombineLocal);
	g[G_CCRGB][3] = sst.bColorCombineInvert ? 1.0f : 0.0f;

	g[G_CCALPHA][0] = static_cast<float>(sst.iAlphaCombineFunction);
	g[G_CCALPHA][1] = static_cast<float>(sst.iAlphaCombineFactor);
	g[G_CCALPHA][2] = static_cast<float>(sst.iAlphaCombineLocal);
	g[G_CCALPHA][3] = sst.bAlphaCombineInvert ? 1.0f : 0.0f;

	int iZeroOther, iSubLocal, iAddLocal;
	CombineBits(sst.iColorCombineRgbFunction, &iZeroOther, &iSubLocal, &iAddLocal);
	g[G_CCBITS][0] = static_cast<float>(iZeroOther);
	g[G_CCBITS][2] = static_cast<float>(iSubLocal);
	g[G_CCADD][0] = static_cast<float>(iAddLocal);
	CombineBits(sst.iAlphaCombineFunction, &iZeroOther, &iSubLocal, &iAddLocal);
	g[G_CCBITS][1] = static_cast<float>(iZeroOther);
	g[G_CCBITS][3] = static_cast<float>(iSubLocal);
	g[G_CCADD][1] = static_cast<float>(iAddLocal);
	g[G_CCADD][2] = sst.fAlphaControlsITRGBLighting ? 1.0f : 0.0f;

	g[G_MISC][0] = 0xfc;
	g[G_MISC][1] = static_cast<float>(iHighScale);
	g[G_MISC][2] = static_cast<float>(FrameWidth());
	g[G_MISC][3] = static_cast<float>(FrameHeight());
	g[G_EXTRA][3] = (sst.iOrigin == GR_ORIGIN_LOWER_LEFT) ? 1.0f : 0.0f;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneBuildStateFog);
#endif
	for (int i = 0; i < GR_FOG_TABLE_SIZE; i++) {
		g[G_FOGBLEND + (i >> 2)][i & 3] = static_cast<float>(sst.rgbFogTable[i] & 0xff);
		int iDelta = (i < GR_FOG_TABLE_SIZE - 1) ? (static_cast<int>(sst.rgbFogTable[i + 1]) - static_cast<int>(sst.rgbFogTable[i])) << 2 : 0;
		g[G_FOGDELTA + (i >> 2)][i & 3] = static_cast<float>(iDelta);
	}
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneBuildStateFog);
	GlideProfileLeave(GlideProfileZoneBuildStateFixed);
	GlideProfileEnter(GlideProfileZoneBuildStateTmu);
#endif

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		const GlideTmuState& ts = sst.tmuState[iUnit];
		int iBase = (iUnit == 0) ? G_TMU0 : G_TMU1;

		g[iBase][0] = (ts.sClampMode == GR_TEXTURECLAMP_CLAMP) ? 1.0f : 0.0f;
		g[iBase][1] = (ts.tClampMode == GR_TEXTURECLAMP_CLAMP) ? 1.0f : 0.0f;
		g[iBase][2] = 1.0f;
		g[iBase][3] = 1.0f;

		g[iBase + 1][0] = (ts.minFilterMode == GR_TEXTUREFILTER_BILINEAR) ? 1.0f : 0.0f;
		g[iBase + 1][1] = (ts.magFilterMode == GR_TEXTUREFILTER_BILINEAR) ? 1.0f : 0.0f;
		g[iBase + 1][2] = static_cast<float>(ts.rgbCombineFunction);
		g[iBase + 1][3] = static_cast<float>(ts.rgbCombineFactor);

		int iLodMask = 0x1ff;
		if (ts.dwEvenOdd == GR_MIPMAPLEVELMASK_EVEN)
			iLodMask = 0x155;
		else if (ts.dwEvenOdd == GR_MIPMAPLEVELMASK_ODD)
			iLodMask = 0x0aa;

		g[iBase + 2][0] = static_cast<float>(ts.alphaCombineFunction);
		g[iBase + 2][1] = static_cast<float>(ts.alphaCombineFactor);
		g[iBase + 2][2] = (ts.mipMapMode == GR_MIPMAP_NEAREST_DITHER) ? 1.0f : 0.0f;
		g[iBase + 2][3] = (ts.fLodBlend && ts.mipMapMode != GR_MIPMAP_DISABLE) ? 1.0f : 0.0f;

		g[iBase + 3][0] = static_cast<float>(LodBias88(ts.fLodBias));
		g[iBase + 3][1] = static_cast<float>(256 * ts.iDetailBias);
		g[iBase + 3][2] = static_cast<float>(ts.bDetailScale);
		g[iBase + 3][3] = 255.0f * ts.fDetailMax;

		int iLargeLod = ts.tSourceInfo.largeLod;
		int iSmallLod = ts.tSourceInfo.smallLod;
		if (ts.dwEvenOdd == GR_MIPMAPLEVELMASK_EVEN) {
			if (iLargeLod & 1)
				iLargeLod++;
			if (iSmallLod & 1)
				iSmallLod--;
		} else if (ts.dwEvenOdd == GR_MIPMAPLEVELMASK_ODD) {
			if ((iLargeLod & 1) == 0)
				iLargeLod++;
			if ((iSmallLod & 1) == 0)
				iSmallLod--;
		}
		int iLodMin88 = 256 * iLargeLod;
		int iLodMax88 = 256 * iSmallLod;
		if (ts.mipMapMode == GR_MIPMAP_DISABLE)
			iLodMax88 = iLodMin88;

#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneBuildStateChain);
#endif
		int iChain = FindChain(iUnit, ts.dwStartAddress);
		int fChain = (iChain >= 0) ? 1 : 0;
		int fActive = fChain;
		if (iLodMin88 >= 8 * 256)
			fActive = 0;

		g[iBase + 4][0] = static_cast<float>(iLodMin88);
		g[iBase + 4][1] = static_cast<float>(iLodMax88);
		g[iBase + 4][2] = static_cast<float>(iLodMask);
		g[iBase + 4][3] = static_cast<float>(fActive);

		int iAspect = ts.tSourceInfo.aspectRatio;
		int iSideIsWider = (iAspect < GR_ASPECT_1x1) ? 1 : 0;
		int iAspectShift = (iSideIsWider) ? (GR_ASPECT_1x1 - iAspect) : (iAspect - GR_ASPECT_1x1);
		int iWMask = 0xff, iHMask = 0xff;
		if (iSideIsWider)
			iHMask >>= iAspectShift;
		else
			iWMask >>= iAspectShift;

		g[iBase + 5][0] = static_cast<float>(iWMask);
		g[iBase + 5][1] = static_cast<float>(iHMask);
		g[iBase + 5][2] = static_cast<float>(BaseRangeOf(iUnit, ts.dwStartAddress));
		g[iBase + 5][3] = 0.0f;

		CombineBits(ts.rgbCombineFunction, &iZeroOther, &iSubLocal, &iAddLocal);
		g[iBase + 6][0] = static_cast<float>(iSubLocal);
		g[iBase + 6][1] = static_cast<float>(iAddLocal);
		CombineBits(ts.alphaCombineFunction, &iZeroOther, &iSubLocal, &iAddLocal);
		g[iBase + 6][2] = static_cast<float>(iSubLocal);
		g[iBase + 6][3] = static_cast<float>(iAddLocal);
		g[iBase + 7][0] = ts.fRgbCombineInvert ? 1.0f : 0.0f;
		g[iBase + 7][1] = ts.fAlphaCombineInvert ? 1.0f : 0.0f;
		g[iBase + 7][2] = static_cast<float>((ts.rgbCombineFunction == 0 || ts.rgbCombineFunction == 1 ||
			                                     ts.rgbCombineFunction == 2 || ts.rgbCombineFunction == 9 || ts.rgbCombineFunction == 16)
			                                     ? 1
			                                     : 0);
		g[iBase + 7][3] = static_cast<float>((ts.alphaCombineFunction == 0 || ts.alphaCombineFunction == 1 ||
			                                     ts.alphaCombineFunction == 2 || ts.alphaCombineFunction == 9 || ts.alphaCombineFunction == 16)
			                                     ? 1
			                                     : 0);

		int iRange = BaseRangeOf(iUnit, ts.dwStartAddress);
		int iRangeChain = rgTmu[iUnit].rgRangeChain[iRange];
		int iLodBase = 0;
		int iMipTop = 0;
		FxU32 dwPresent = 0;
		if (iRangeChain >= 0 && iRangeChain < static_cast<int>(rgTmu[iUnit].rgChains.size())) {
			Voodoo2Tmu::Chain& chain = rgTmu[iUnit].rgChains[static_cast<size_t>(iRangeChain)];
			iLodBase = chain.iLargeLod;

			RefreshChainLevelsForDraw(iUnit, iRangeChain, iLodMin88 >> 8, (iLodMax88 >> 8) + 1);

			for (int level = chain.iLargeLod; level <= chain.iSmallLod
				&& level < Voodoo2Tmu::ciLevelCount; level++) {
				if (chain.fLevelUsed[level])
					dwPresent |= static_cast<FxU32>(1) << level;
			}

			if (chain.iMipCount > 0)
				iMipTop = chain.iMipCount - 1;
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneBuildStateChain);
#endif

		g[G_TEXBASE][iUnit] = static_cast<float>(iLodBase);
		g[G_TEXBASE][2 + iUnit] = static_cast<float>(iMipTop);

		static int rgGapLast[GLIDE_NUM_TMU] = { -1, -1 };
		int iGap = (iLodMax88 >> 8) - (iLodBase + iMipTop);
		int iSignature = (iRangeChain << 16) | ((iLodMax88 >> 8) << 8) | iMipTop;
#if defined(_DEBUG)
		if (Voodoo2StateLog() && (iGap > 0 || fActive == 0) && rgGapLast[iUnit] != iSignature) {
			rgGapLast[iUnit] = iSignature;
			Voodoo2Log("  lodgap unit %d chain %d start 0x%08x lod %d..%d lodbase %d mips %d "
				"active %d mask 0x%x\n", iUnit, iRangeChain, (unsigned) ts.dwStartAddress,
				iLodMin88, iLodMax88, iLodBase, iMipTop + 1, fActive, iLodMask);
		}
#endif

#if defined(_DEBUG)
		if (Voodoo2Debug())
			fprintf(stderr, "  tmu %d start 0x%08x chain %d range %d texture chain %d memory %u active %d "
				"lod %d..%d mask 0x%x mask %dx%d lod base %d present 0x%x mode %d combine %d\n", iUnit,
				(unsigned) ts.dwStartAddress, iChain, iRange, iRangeChain,
				(unsigned) rgTmu[iUnit].rgMemory.size(),
				fActive, iLodMin88, iLodMax88, iLodMask, iWMask, iHMask, iLodBase, (unsigned) dwPresent,
				ts.mipMapMode, ts.rgbCombineFunction);
#endif
	}
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneBuildStateTmu);
#endif

	g[G_EXTRA][0] = static_cast<float>(sst.iDepthBiasLevel);
	g[G_EXTRA][1] = static_cast<float>(sst.iColorCombineOther);
	g[G_EXTRA][2] = static_cast<float>(sst.iAlphaCombineOther);

	int iRender = (iRenderIndex < Voodoo2Planes::ciColorBuffers) ? iRenderIndex : 0;
	g[G_RENDER][0] = static_cast<float>(iRender);
	g[G_RENDER][1] = 0.0f;
}

int Voodoo2Board::SetupPlanes(GlideSst& sst, const GrVertex* rgVerts, int iCount, int iAaMask,
	PlaneState* ptrPlanes) const
{
	if (iCount < 3)
		return 0;

	const float fScale = static_cast<float>(iHighScale);

	float x[3], y[3];
	float rgAttribute[11][3];

	for (int i = 0; i < 3; i++) {
		const GrVertex& v = rgVerts[i];
		x[i] = BoardCoordinate(v.x) * fScale;
		y[i] = BoardCoordinate(v.y) * fScale;

		rgAttribute[0][i] = v.oow;
		rgAttribute[1][i] = static_cast<float>(ZIteratorCoordinate(v.ooz));
		rgAttribute[2][i] = v.r;
		rgAttribute[3][i] = v.g;
		rgAttribute[4][i] = v.b;
		rgAttribute[5][i] = v.a;
		rgAttribute[6][i] = v.tmuvtx[0].sow;
		rgAttribute[7][i] = v.tmuvtx[0].tow;
#if GLIDE_NUM_TMU >= 2
		rgAttribute[8][i] = v.tmuvtx[1].sow;
		rgAttribute[9][i] = v.tmuvtx[1].tow;
#else
		rgAttribute[8][i] = 0.0f;
		rgAttribute[9][i] = 0.0f;
#endif
		rgAttribute[10][i] = static_cast<float>(sst.iDepthBiasLevel);
	}

	float fArea = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
	if (!(fArea > 0.0f) && !(fArea < 0.0f))
		return 0;
	int iWinding = (fArea > 0.0f) ? 1 : -1;

	const int fKeepGradients = (iAaMask & ciKeepGradients) ? 1 : 0;

	if (!(iAaMask & 16)) {
		if (sst.iCullMode == GR_CULL_NEGATIVE && iWinding < 0)
			return -1;
		if (sst.iCullMode == GR_CULL_POSITIVE && iWinding > 0)
			return -1;
	}

	float rgfDx[11], rgfDy[11];
	if (fKeepGradients) {
		for (int iPlane = 0; iPlane < 11; iPlane++) {
			rgfDx[iPlane] = rgKeepGradients.rgPlanes[iPlane][1];
			rgfDy[iPlane] = rgKeepGradients.rgPlanes[iPlane][2];
		}
	}
	else {
		const float fX0 = x[0], fY0 = y[0];
		float fDiv = 1.0f / ((x[0] - x[1]) * (fY0 - y[2]) - (x[0] - x[2]) * (fY0 - y[1]));
		if (!(fabs(fDiv) < 1.0e30f))
			return 0;
		for (int iPlane = 0; iPlane < 11; iPlane++) {
			const float* A = rgAttribute[iPlane];
			rgfDx[iPlane] = ((A[0] - A[1]) * (fY0 - y[2]) - (A[0] - A[2]) * (fY0 - y[1])) * fDiv;
			rgfDy[iPlane] = -((A[0] - A[1]) * (x[0] - x[2]) - (A[0] - A[2]) * (x[0] - x[1])) * fDiv;
		}
	}

	int iAnchor = 0;
	for (int i = 1; i < 3; i++)
		if (y[i] < y[iAnchor])
			iAnchor = i;

	for (int iPlane = 0; iPlane < 11; iPlane++) {
		const float* A = rgAttribute[iPlane];
		ptrPlanes->rgPlanes[iPlane][0] = A[iAnchor] - rgfDx[iPlane] * x[iAnchor] - rgfDy[iPlane] * y[iAnchor];
		ptrPlanes->rgPlanes[iPlane][1] = rgfDx[iPlane];
		ptrPlanes->rgPlanes[iPlane][2] = rgfDy[iPlane];
		ptrPlanes->rgPlanes[iPlane][3] = 0.0f;
		rgKeepGradients.rgPlanes[iPlane][1] = rgfDx[iPlane];
		rgKeepGradients.rgPlanes[iPlane][2] = rgfDy[iPlane];
	}

	for (int i = 0; i < 3; i++) {
		const int iNext = (i + 1) % 3;
		float fDx = x[iNext] - x[i];
		float fDy = y[iNext] - y[i];
		float fLen = sqrtf(fDx * fDx + fDy * fDy);
		if (!(fLen > 0.0f))
			return 0;
		fDx /= fLen;
		fDy /= fLen;
		float fA = -fDy * static_cast<float>(iWinding);
		float fB = fDx * static_cast<float>(iWinding);
		ptrPlanes->rgEdges[i][0] = -(fA * x[i] + fB * y[i]);
		ptrPlanes->rgEdges[i][1] = fA;
		ptrPlanes->rgEdges[i][2] = fB;
		int fTie = ((fDy * static_cast<float>(iWinding)) < 0.0f ||
			((fDy * static_cast<float>(iWinding)) == 0.0f && (fDx * static_cast<float>(iWinding)) > 0.0f)) ? 1 : 0;
		ptrPlanes->rgEdges[i][3] = static_cast<float>(fTie);
	}

	for (int i = 0; i < 3; i++) {
		ptrPlanes->rgviCorners16[i][0] = static_cast<int>(x[i] * 16.0f);
		ptrPlanes->rgviCorners16[i][1] = static_cast<int>(y[i] * 16.0f);
	}
	ptrPlanes->iQuarterGridFastPath = 0;
	ptrPlanes->iCorners16Spare = 0;

	float fMinOow = rgAttribute[0][0];
	if (rgAttribute[0][1] < fMinOow) fMinOow = rgAttribute[0][1];
	if (rgAttribute[0][2] < fMinOow) fMinOow = rgAttribute[0][2];

	ptrPlanes->rgMisc[0] = static_cast<float>(iWinding);
	ptrPlanes->rgMisc[1] = (float) x[0];
	ptrPlanes->rgMisc[2] = (float) y[0];
	ptrPlanes->rgMisc[3] = fMinOow;

	const float fBoxMargin = (iAaMask & 7) ? (fScale + 0.5f) : 0.5f;
	float fMinX = x[0], fMaxX = x[0], fMinY = y[0], fMaxY = y[0];
	for (int i = 1; i < 3; i++) {
		if (x[i] < fMinX) {
			fMinX = x[i];
		}
		if (x[i] > fMaxX) {
			fMaxX = x[i];
		}
		if (y[i] < fMinY) {
			fMinY = y[i];
		}
		if (y[i] > fMaxY) {
			fMaxY = y[i];
		}
	}
	rgTriangleRasterBounds[0] = fMinX - fBoxMargin;
	rgTriangleRasterBounds[1] = fMinY - fBoxMargin;
	rgTriangleRasterBounds[2] = fMaxX + fBoxMargin;
	rgTriangleRasterBounds[3] = fMaxY + fBoxMargin;

	int fQuarterGrid = 1;
	for (int i = 0; i < 3; i++) {
		if (((ptrPlanes->rgviCorners16[i][0] & 3) != 0) || ((ptrPlanes->rgviCorners16[i][1] & 3) != 0)) {
			fQuarterGrid = 0;
		}
	}
	const float fEdgeExtent = (fMaxX - fMinX > fMaxY - fMinY) ? (fMaxX - fMinX) : (fMaxY - fMinY);
	const INT64 cQuarterExtent = static_cast<INT64>((fEdgeExtent + 2.0f * fBoxMargin + 1.0f) * 4.0f) + 1;
	if (2 * cQuarterExtent * cQuarterExtent > 0x40000000) {
		fQuarterGrid = 0;
	}
	ptrPlanes->iQuarterGridFastPath = fQuarterGrid;
	ptrPlanes->iCorners16Spare = 0;

	rgDrawProbe[0] = (float) x[0];
	rgDrawProbe[1] = (float) y[0];
	rgDrawProbe[2] = (float) x[1];
	rgDrawProbe[3] = (float) y[1];
	rgDrawProbe[4] = (float) x[2];
	rgDrawProbe[5] = (float) y[2];

	return 1;
}

#if defined(_DEBUG)
void Voodoo2Board::DebugDrawOverClipWindow(int fOn)
{
	fDebugDrawOverClipWindow = fOn;
}
#endif

void Voodoo2Board::DrawSetup(GlideSst& sst, const PlaneState* ptrPlanes, int iScissor[4])
{
	D3D11_MAPPED_SUBRESOURCE ms;

	const float fBoxLeft = rgTriangleRasterBounds[0];
	const float fBoxRight = rgTriangleRasterBounds[2];
	float fBoxTop, fBoxBottom;
	if (StateCache.rgGroup[G_EXTRA][3] == 1.0f) {
		const float fFrameHeight = static_cast<float>(FrameHeight());
		fBoxTop = fFrameHeight - rgTriangleRasterBounds[3];
		fBoxBottom = fFrameHeight - rgTriangleRasterBounds[1];
	}
	else {
		fBoxTop = rgTriangleRasterBounds[1];
		fBoxBottom = rgTriangleRasterBounds[3];
	}
	int iLeft, iRight, iTop, iBottom;
	if (!(fBoxLeft <= fBoxRight) || !(fBoxTop <= fBoxBottom)) {
		iLeft = static_cast<int>(ClipWindow.left);
		iTop = static_cast<int>(ClipWindow.top);
		iRight = static_cast<int>(ClipWindow.right);
		iBottom = static_cast<int>(ClipWindow.bottom);
	}
	else {
		iLeft = static_cast<int>(ceilf(fBoxLeft));
		iTop = static_cast<int>(ceilf(fBoxTop));
		iRight = static_cast<int>(floorf(fBoxRight)) + 1;
		iBottom = static_cast<int>(floorf(fBoxBottom)) + 1;
	}
	if (iLeft < static_cast<int>(ClipWindow.left)) {
		iLeft = static_cast<int>(ClipWindow.left);
	}
	if (iTop < static_cast<int>(ClipWindow.top)) {
		iTop = static_cast<int>(ClipWindow.top);
	}
	if (iRight > static_cast<int>(ClipWindow.right)) {
		iRight = static_cast<int>(ClipWindow.right);
	}
	if (iBottom > static_cast<int>(ClipWindow.bottom)) {
		iBottom = static_cast<int>(ClipWindow.bottom);
	}
	int fWholeWindow = 0;
#if defined(_DEBUG)
	fWholeWindow = fDebugDrawOverClipWindow;
#endif
	if (fWholeWindow == 0 && (iLeft >= iRight || iTop >= iBottom)) {
		return;
	}
	if (fWholeWindow) {
		Scissor = ClipWindow;
	}
	else {
		Scissor.left = static_cast<LONG>(iLeft);
		Scissor.top = static_cast<LONG>(iTop);
		Scissor.right = static_cast<LONG>(iRight);
		Scissor.bottom = static_cast<LONG>(iBottom);
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneDrawConstants);
#endif
	if (SUCCEEDED(context->Map(pStateBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
		memcpy(ms.pData, &StateCache, sizeof(BoardState));
		context->Unmap(pStateBuffer, 0);
	}
	if (SUCCEEDED(context->Map(pPlaneBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
		memcpy(ms.pData, ptrPlanes, sizeof(PlaneState));
		context->Unmap(pPlaneBuffer, 0);
	}
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneDrawConstants);
	GlideProfileEnter(GlideProfileZoneDrawBinds);
#endif

	int iRender = (iRenderIndex < Voodoo2Planes::ciColorBuffers) ? iRenderIndex : 0;

	ID3D11UnorderedAccessView* rgUav[5] = {
		planes.pColorUAV[0], planes.pColorUAV[1], planes.pDepthUAV, planes.pAlphaUAV,
		pCountersUAV
	};
	const UINT rgCounts[5] = {
		D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL
	};

	context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 5, rgUav, rgCounts);

	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	context->RSSetState(pRasterizer);
	context->RSSetViewports(1, &View);
	context->RSSetScissorRects(1, &Scissor);

	context->VSSetShader(pVertexShader, nullptr, 0);
	context->VSSetConstantBuffers(0, 1, &pPlaneBuffer);
	context->PSSetShader(pPixelShader, nullptr, 0);
	context->PSSetConstantBuffers(0, 1, &pPlaneBuffer);
	context->PSSetConstantBuffers(1, 1, &pStateBuffer);
	context->PSSetSamplers(0, 1, &pPointSampler);
	ID3D11ShaderResourceView* rgSrv[GLIDE_NUM_TMU] = { pNoTextureView, pNoTextureView };
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		int iBaseGroup = (iUnit == 0) ? G_TMU0 : G_TMU1;
		int iRange = static_cast<int>(StateCache.rgGroup[iBaseGroup + 5][2] + 0.5);
		if (iRange < 0 || iRange >= 4)
			continue;
		int iChain = rgTmu[iUnit].rgRangeChain[iRange];
		if (iChain < 0 || iChain >= static_cast<int>(rgTmu[iUnit].rgChains.size()))
			continue;
		if (rgTmu[iUnit].rgChains[static_cast<size_t>(iChain)].pView != nullptr)
			rgSrv[iUnit] = rgTmu[iUnit].rgChains[static_cast<size_t>(iChain)].pView;
	}
	context->PSSetShaderResources(0, GLIDE_NUM_TMU, rgSrv);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneDrawBinds);
	GlideProfileEnter(GlideProfileZoneDrawDrawCall);
#endif

	context->Draw(3, 0);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneDrawDrawCall);

	GlideProfileCount(GlideProfileZoneDraw, GlideProfileCounterShadedPixels,
		static_cast<unsigned long long>(Scissor.right - Scissor.left) *
		static_cast<unsigned long long>(Scissor.bottom - Scissor.top));
#endif

#if defined(_DEBUG)
	if (Voodoo2Debug()) {
		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
			int iBaseGroup = (iUnit == 0) ? G_TMU0 : G_TMU1;
			int iRange = (int) (StateCache.rgGroup[iBaseGroup + 5][2] + 0.5);
			int iChain = (iRange >= 0 && iRange < 4) ? rgTmu[iUnit].rgRangeChain[iRange] : -1;
			const float* ptrS = ptrPlanes->rgPlanes[(iUnit == 0) ? 6 : 8];
			const float* ptrT = ptrPlanes->rgPlanes[(iUnit == 0) ? 7 : 9];
			fprintf(stderr, "draw tmu %d range %d chain %d lod %d..%d lodmask 0x%x sizes %dx%d "
				"active %d base %d present 0x%x filter %d/%d clamp %d/%d s(%.6g,%.6g,%.6g,%.6g) "
				"t(%.6g,%.6g,%.6g,%.6g)\n", iUnit, iRange, iChain,
				(int) StateCache.rgGroup[iBaseGroup + 4][0], (int) StateCache.rgGroup[iBaseGroup + 4][1],
				(unsigned) (FxU32) (StateCache.rgGroup[iBaseGroup + 4][2] + 0.5f),
				(int) StateCache.rgGroup[iBaseGroup + 5][0], (int) StateCache.rgGroup[iBaseGroup + 5][1],
				(int) StateCache.rgGroup[iBaseGroup + 4][3],
				(int) StateCache.rgGroup[G_TEXBASE][iUnit],
				(unsigned) (FxU32) (StateCache.rgGroup[G_TEXBASE][2 + iUnit] + 0.5f),
				(int) StateCache.rgGroup[iBaseGroup + 1][0], (int) StateCache.rgGroup[iBaseGroup + 1][1],
				(int) StateCache.rgGroup[iBaseGroup][0], (int) StateCache.rgGroup[iBaseGroup][1],
				ptrS[0], ptrS[1], ptrS[2], ptrS[3], ptrT[0], ptrT[1], ptrT[2], ptrT[3]);
		}

		int iWatchChain = Voodoo2WatchChain();
		if (iWatchChain >= 0) {
			for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
				int iBaseGroup = (iUnit == 0) ? G_TMU0 : G_TMU1;
				int iRange = (int) (StateCache.rgGroup[iBaseGroup + 5][2] + 0.5);
				int iChain = (iRange >= 0 && iRange < 4) ? rgTmu[iUnit].rgRangeChain[iRange] : -1;
				if (iChain != iWatchChain)
					continue;
				GrSstPerfStats_t tStats;
				GetPerfStats(&tStats);
				fprintf(stderr, "drawcounters unit %d chain %d: in %u chroma %u z %u alpha %u out %u\n",
					iUnit, iChain, (unsigned) tStats.pixelsIn, (unsigned) tStats.chromaFail,
					(unsigned) tStats.zFuncFail, (unsigned) tStats.aFuncFail,
					(unsigned) tStats.pixelsOut);
				break;
			}
		}

		UnbindPipeline();
		D3D11_MAPPED_SUBRESOURCE msDraw;
		const int fReadback = Voodoo2ReadbackDebug();
		if (fReadback)
			context->CopyResource(planes.pColorStaging, planes.pColor[iRender]);
		if (fReadback && SUCCEEDED(context->Map(planes.pColorStaging, 0, D3D11_MAP_READ, 0, &msDraw))) {
			const FxU8* pb = (const FxU8*) msDraw.pData;
			const int iWidth = FrameWidth(), iHeight = FrameHeight();
			int iAtX = (int) ptrPlanes->rgMisc[1], iAtY = (int) ptrPlanes->rgMisc[2];
			if (iAtX < 0) iAtX = 0;
			if (iAtY < 0) iAtY = 0;
			if (iAtX >= iWidth) iAtX = iWidth - 1;
			if (iAtY >= iHeight) iAtY = iHeight - 1;
			const FxU8* pbAt = pb + (size_t) iAtY * msDraw.RowPitch + (size_t) iAtX * 4;
			fprintf(stderr, "draw: aa=%d scissor(%d,%d,%d,%d) render=%d winding=%d at(%d,%d)=%d,%d,%d\n",
				(int) StateCache.rgGroup[G_RENDER][1], (int) Scissor.left, (int) Scissor.top,
				(int) Scissor.right, (int) Scissor.bottom, iRender, (int) ptrPlanes->rgMisc[0],
				iAtX, iAtY, pbAt[0], pbAt[1], pbAt[2]);

			auto fSample = [&](float fX, float fY, int rgOut[3]) {
				int iX = (int) fX, iY = (int) fY;
				if (iX < 0) iX = 0;
				if (iY < 0) iY = 0;
				if (iX >= iWidth) iX = iWidth - 1;
				if (iY >= iHeight) iY = iHeight - 1;
				const FxU8* pbPoint = pb + (size_t) iY * msDraw.RowPitch + (size_t) iX * 4;
				rgOut[0] = pbPoint[0];
				rgOut[1] = pbPoint[1];
				rgOut[2] = pbPoint[2];
			};
			const float* ptrProbe = rgDrawProbe;
			const float fCx = (ptrProbe[0] + ptrProbe[2] + ptrProbe[4]) / 3.0f;
			const float fCy = (ptrProbe[1] + ptrProbe[3] + ptrProbe[5]) / 3.0f;
			const float fMidX[3] = { (ptrProbe[0] + fCx) * 0.5f, (ptrProbe[2] + fCx) * 0.5f, (ptrProbe[4] + fCx) * 0.5f };
			const float fMidY[3] = { (ptrProbe[1] + fCy) * 0.5f, (ptrProbe[3] + fCy) * 0.5f, (ptrProbe[5] + fCy) * 0.5f };
			int rgPoint[4][3];
			fSample(fCx, fCy, rgPoint[0]);
			for (int i = 0; i < 3; i++)
				fSample(fMidX[i], fMidY[i], rgPoint[1 + i]);
			fprintf(stderr, " in(%.0f,%.0f)=%d,%d,%d mid(%.0f,%.0f)=%d,%d,%d mid(%.0f,%.0f)=%d,%d,%d"
				" mid(%.0f,%.0f)=%d,%d,%d\n",
				fCx, fCy, rgPoint[0][0], rgPoint[0][1], rgPoint[0][2],
				fMidX[0], fMidY[0], rgPoint[1][0], rgPoint[1][1], rgPoint[1][2],
				fMidX[1], fMidY[1], rgPoint[2][0], rgPoint[2][1], rgPoint[2][2],
				fMidX[2], fMidY[2], rgPoint[3][0], rgPoint[3][1], rgPoint[3][2]);
			context->Unmap(planes.pColorStaging, 0);
		}
		else if (fReadback)
			fprintf(stderr, "draw readback: map failed\n");
	}
#endif

}

int Voodoo2Board::FindChain(int iUnit, FxU32 dwStartAddress) const
{
	const Voodoo2Tmu& tmu = rgTmu[iUnit];
	std::unordered_map<FxU32, int>::const_iterator tFound = tmu.mapChainByAddress.find(dwStartAddress);
	if (tFound == tmu.mapChainByAddress.end())
		return -1;
	return tFound->second;
}

int Voodoo2Board::ChainRangeOf(const Voodoo2Tmu::Chain& chain) const
{
	if (chain.iBaseRange >= 0 && chain.iBaseRange < 4)
		return chain.iBaseRange;
	int iRegion = static_cast<int>(chain.dwStartAddress >> 20);
	if (iRegion < 0)
		iRegion = 0;
	if (iRegion > 3)
		iRegion = 3;
	return iRegion;
}

int Voodoo2Board::BaseRangeOf(int iUnit, FxU32 dwStartAddress) const
{
	const Voodoo2Tmu& tmu = rgTmu[iUnit];
	int iChain = FindChain(iUnit, dwStartAddress);
	if (iChain < 0) {
		int iRegion = static_cast<int>(dwStartAddress >> 20);
		if (iRegion < 0)
			iRegion = 0;
		if (iRegion > 3)
			iRegion = 3;
		return iRegion;
	}
	return ChainRangeOf(tmu.rgChains[static_cast<size_t>(iChain)]);
}

float Voodoo2Board::BoardCoordinate(float fValue)
{
	const float fRange = 4096.0f * 16.0f;
	float fSixteenths = fmodf(truncf(fValue * 16.0f), fRange);
	if (fSixteenths >= 32768.0f)
		fSixteenths -= fRange;
	else if (fSixteenths < -32768.0f)
		fSixteenths += fRange;
	return fSixteenths / 16.0f;
}

INT32 Voodoo2Board::ZIteratorCoordinate(float fValue)
{
	const double fScaled = static_cast<double>(fValue) * 4096.0;
	if (!(fScaled >= -2147483648.0) || !(fScaled <= 2147483647.0))
		return static_cast<INT32>(0x80000000);
	return static_cast<INT32>(fScaled);
}

GrVertex Voodoo2Board::VertexAlongLine(const GrVertex& v1, const GrVertex& v2, float fT)
{
	GrVertex v = v1;
	v.z = v1.z + (v2.z - v1.z) * fT;
	v.r = v1.r + (v2.r - v1.r) * fT;
	v.g = v1.g + (v2.g - v1.g) * fT;
	v.b = v1.b + (v2.b - v1.b) * fT;
	v.ooz = v1.ooz + (v2.ooz - v1.ooz) * fT;
	v.a = v1.a + (v2.a - v1.a) * fT;
	v.oow = v1.oow + (v2.oow - v1.oow) * fT;
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		v.tmuvtx[iUnit].sow = v1.tmuvtx[iUnit].sow + (v2.tmuvtx[iUnit].sow - v1.tmuvtx[iUnit].sow) * fT;
		v.tmuvtx[iUnit].tow = v1.tmuvtx[iUnit].tow + (v2.tmuvtx[iUnit].tow - v1.tmuvtx[iUnit].tow) * fT;
		v.tmuvtx[iUnit].oow = v1.tmuvtx[iUnit].oow + (v2.tmuvtx[iUnit].oow - v1.tmuvtx[iUnit].oow) * fT;
	}
	return v;
}

int Voodoo2Board::Draw(GlideSst& sst, const GrVertex* rgVerts, int iCount, int iAaMask)
{
	if (!IsOpen() || iCount < 1)
		return 0;

	const float fScale = static_cast<float>(iHighScale);
	const int iFrameWidth = FrameWidth();
	const int iFrameHeight = FrameHeight();

	int iMinX = static_cast<int>(sst.dwClipMinX) * iHighScale;
	int iMaxX = static_cast<int>(sst.dwClipMaxX) * iHighScale;
	int iMinY = static_cast<int>(sst.dwClipMinY) * iHighScale;
	int iMaxY = static_cast<int>(sst.dwClipMaxY) * iHighScale;
	if (iMinX < 0) iMinX = 0;
	if (iMinY < 0) iMinY = 0;
	if (iMaxX > iFrameWidth) iMaxX = iFrameWidth;
	if (iMaxY > iFrameHeight) iMaxY = iFrameHeight;
	if (iMinX >= iMaxX || iMinY >= iMaxY)
		return 0;

#if defined(PERFORMANCE_TEST)
	ProfileDrawStart();
	GlideProfileEnter(GlideProfileZoneDraw);
	GlideProfileCount(GlideProfileZoneDraw, GlideProfileCounterVertices,
		static_cast<unsigned long long>(iCount));
#endif

	ClipWindow.left = static_cast<LONG>(iMinX);
	ClipWindow.top = static_cast<LONG>(iMinY);
	ClipWindow.right = static_cast<LONG>(iMaxX);
	ClipWindow.bottom = static_cast<LONG>(iMaxY);
	Scissor = ClipWindow;

#if defined(_DEBUG)
	if (pDrawLogFolder != nullptr)
	{
		Voodoo2DrawLogEntry tEntry;
		tEntry.iVertexCount = iCount;
		tEntry.iAaMask = iAaMask;
		tEntry.rgClip[0] = iMinX;
		tEntry.rgClip[1] = iMinY;
		tEntry.rgClip[2] = iMaxX;
		tEntry.rgClip[3] = iMaxY;

		for (int i = 0; i < 3; i++)
		{
			const int iVertex = (i < iCount) ? i : 0;
			tEntry.rgVerts[i] = rgVerts[iVertex];
			tEntry.rgfBoardX[i] = BoardCoordinate(rgVerts[iVertex].x) * fScale;
			tEntry.rgfBoardY[i] = BoardCoordinate(rgVerts[iVertex].y) * fScale;
		}

		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
		{
			const GlideTmuState* ptrTmu = &sst.tmuState[iUnit];
			tEntry.dwSource[iUnit] = ptrTmu->dwStartAddress;
			tEntry.iSourceFormat[iUnit] = (int) ptrTmu->tSourceInfo.format;
			tEntry.rgSourceLod[iUnit][0] = (int) ptrTmu->tSourceInfo.smallLod;
			tEntry.rgSourceLod[iUnit][1] = (int) ptrTmu->tSourceInfo.largeLod;
			tEntry.iSourceMipMapId[iUnit] = (int) ptrTmu->mMipMapId;
		}

		vecDrawLog.push_back(tEntry);
	}
#endif

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneDrawBuildState);
#endif
	BuildState(sst, &StateCache);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneDrawBuildState);
#endif
	StateCache.rgGroup[G_RENDER][1] = static_cast<float>(iAaMask);

#if defined(PERFORMANCE_TEST)
	static BoardState tLastBuiltState;
	static FxU32 rgdwLastSource[GLIDE_NUM_TMU] = { 0, 0 };
	static int fLastBuiltStateValid = 0;
	if (fLastBuiltStateValid != 0) {
		if (memcmp(&tLastBuiltState, &StateCache, sizeof(tLastBuiltState)) == 0) {
			GlideProfileCount(GlideProfileZoneDrawBuildState, GlideProfileCounterStateSame, 1ULL);
		}
		int fSourceSame = 1;
		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
			if (rgdwLastSource[iUnit] != sst.tmuState[iUnit].dwStartAddress) {
				fSourceSame = 0;
				break;
			}
		}
		if (fSourceSame != 0) {
			GlideProfileCount(GlideProfileZoneDrawBuildState, GlideProfileCounterSourceSame, 1ULL);
		}
	}
	tLastBuiltState = StateCache;
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		rgdwLastSource[iUnit] = sst.tmuState[iUnit].dwStartAddress;
	}
	fLastBuiltStateValid = 1;
#endif

	GrVertex rgTriangle[3];
	PlaneState Planes;

	int iSetupResult = 0;
	auto DrawTriangle = [&](const GrVertex* rgV3, int iMask) -> void
	{
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneSetupPlanes);
#endif
		const int iResult = SetupPlanes(sst, rgV3, 3, iMask, &Planes);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneSetupPlanes);
#endif
		if (iResult <= 0) {
			iSetupResult = iResult;
			return;
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneDrawSetup);
#endif
		DrawSetup(sst, &Planes, nullptr);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneDrawSetup);
		GlideProfileCount(GlideProfileZoneDraw, GlideProfileCounterTriangles, 1ULL);
#endif
		iSetupResult = 1;
	};

	if (iCount == 1) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneDrawPointLineMath);
#endif
		const float fX = BoardCoordinate(rgVerts[0].x);
		const float fY = BoardCoordinate(rgVerts[0].y);

		if (!(iAaMask & 8)) {
			const float fX0 = floorf(fX), fY0 = floorf(fY);
			const float rgfX[4] = { fX0, fX0 + 1.0f, fX0 + 1.0f, fX0 };
			const float rgfY[4] = { fY0, fY0, fY0 + 1.0f, fY0 + 1.0f };

			GrVertex rgCorner[4];
			for (int i = 0; i < 4; i++) {
				rgCorner[i] = rgVerts[0];
				rgCorner[i].x = rgfX[i];
				rgCorner[i].y = rgfY[i];
			}

#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZoneDrawPointLineMath);
#endif
			rgTriangle[0] = rgCorner[0]; rgTriangle[1] = rgCorner[1]; rgTriangle[2] = rgCorner[2];
			DrawTriangle(rgTriangle, iAaMask);
			rgTriangle[0] = rgCorner[0]; rgTriangle[1] = rgCorner[2]; rgTriangle[2] = rgCorner[3];
			DrawTriangle(rgTriangle, iAaMask);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZoneDraw);
#endif
			return iSetupResult;
		}

		const float rgfBoxX[5] = { fX - 1.0f, fX + 1.0f, fX + 1.0f, fX - 1.0f, fX };
		const float rgfBoxY[5] = { fY - 1.0f, fY - 1.0f, fY + 1.0f, fY + 1.0f, fY };
		static const int rgTriangleOfPoint[4][3] = { { 4, 3, 2 }, { 1, 4, 2 }, { 0, 4, 3 }, { 0, 1, 4 } };
		static const int rgCornerOfPointAlpha[4][3] = { { 1, 0, -1 }, { 0, -1, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
		const float fAlpha = rgVerts[0].a;

#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneDrawPointLineMath);
#endif
		for (int iTriangle = 0; iTriangle < 4; iTriangle++) {
			const int* rgCorners = rgTriangleOfPoint[iTriangle];
			const int* rgAlpha = rgCornerOfPointAlpha[iTriangle];
			const int iCornerA = rgCorners[0];
			for (int i = 0; i < 3; i++) {
				const int iCorner = rgCorners[i];
				rgTriangle[i] = rgVerts[0];
				rgTriangle[i].x = rgfBoxX[iCorner];
				rgTriangle[i].y = rgfBoxY[iCorner];
				rgTriangle[i].a = fAlpha * (static_cast<float>(rgAlpha[0])
					+ static_cast<float>(rgAlpha[1]) * (rgTriangle[i].x - rgfBoxX[iCornerA])
					+ static_cast<float>(rgAlpha[2]) * (rgTriangle[i].y - rgfBoxY[iCornerA]));
			}
			DrawTriangle(rgTriangle, iAaMask);
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneDraw);
#endif
		return iSetupResult;
	}

	if (iCount == 2) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneDrawPointLineMath);
#endif
		const int fAntialiased = (iAaMask & 32) ? 1 : 0;
		const float fBand = fAntialiased ? 1.0f : 0.5f;

		GrVertex rgEnd[2] = { rgVerts[0], rgVerts[1] };
		rgEnd[0].x = BoardCoordinate(rgEnd[0].x); rgEnd[0].y = BoardCoordinate(rgEnd[0].y);
		rgEnd[1].x = BoardCoordinate(rgEnd[1].x); rgEnd[1].y = BoardCoordinate(rgEnd[1].y);
		if (rgEnd[1].y < rgEnd[0].y) {
			GrVertex vSwap = rgEnd[0]; rgEnd[0] = rgEnd[1]; rgEnd[1] = vSwap;
		}
		const GrVertex& v1 = rgEnd[0];
		const GrVertex& v2 = rgEnd[1];
		const float fDx = v1.x - v2.x;
		const float fDy = v2.y - v1.y;
		const int fXMajor = (fabsf(fDx) >= fDy) ? 1 : 0;
		if (fXMajor) {
			if (fDx == 0.0f) {
#if defined(PERFORMANCE_TEST)
				GlideProfileLeave(GlideProfileZoneDrawPointLineMath);
				GlideProfileLeave(GlideProfileZoneDraw);
#endif
				return 0;
			}
		}
		else if (fDy == 0.0f) {
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZoneDrawPointLineMath);
			GlideProfileLeave(GlideProfileZoneDraw);
#endif
			return 0;
		}

		float rgfX[6], rgfY[6];
		if (fXMajor) {
			rgfX[0] = v1.x; rgfY[0] = v1.y - fBand;
			rgfX[1] = v2.x; rgfY[1] = v2.y - fBand;
			rgfX[2] = v2.x; rgfY[2] = v2.y + fBand;
			rgfX[3] = v1.x; rgfY[3] = v1.y + fBand;
			rgfX[4] = v1.x; rgfY[4] = v1.y;
			rgfX[5] = v2.x; rgfY[5] = v2.y;
		}
		else {
			rgfX[0] = v1.x - fBand; rgfY[0] = v1.y;
			rgfX[1] = v2.x - fBand; rgfY[1] = v2.y;
			rgfX[2] = v2.x + fBand; rgfY[2] = v2.y;
			rgfX[3] = v1.x + fBand; rgfY[3] = v1.y;
			rgfX[4] = v1.x; rgfY[4] = v1.y;
			rgfX[5] = v2.x; rgfY[5] = v2.y;
		}
		static const float rgfT[6] = { 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f };
		static const int rgTriangleOfLine[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
		static const int rgTriangleOfAntialiasedLineX[4][3] = { { 0, 1, 5 }, { 0, 4, 5 }, { 4, 3, 2 }, { 4, 5, 2 } };
		static const int rgTriangleOfAntialiasedLineY[4][3] = { { 4, 5, 1 }, { 4, 0, 1 }, { 3, 4, 5 }, { 3, 2, 5 } };

		const float fInv = fXMajor ? (1.0f / fDx) : (-1.0f / fDy);
		const float fTmp1 = fXMajor ? (-v1.a * fDy) : (v1.a * fDx);
		const float fTmp2 = fXMajor ? (-v2.a * fDy) : (v2.a * fDx);
		float rgfFa[4], rgfDadx[4], rgfDady[4];
		if (fXMajor) {
			rgfFa[0] = 0.0f; rgfDadx[0] = -fTmp2 * fInv; rgfDady[0] = v2.a;
			rgfFa[1] = 0.0f; rgfDadx[1] = (v1.a - v2.a - fTmp1) * fInv; rgfDady[1] = v1.a;
			rgfFa[2] = v1.a; rgfDadx[2] = fTmp1 * fInv; rgfDady[2] = -v1.a;
			rgfFa[3] = v1.a; rgfDadx[3] = (v1.a - v2.a + fTmp2) * fInv; rgfDady[3] = -v2.a;
		}
		else {
			rgfFa[0] = v1.a; rgfDadx[0] = v2.a; rgfDady[0] = (v1.a - fTmp2 - v2.a) * fInv;
			rgfFa[1] = v1.a; rgfDadx[1] = v1.a; rgfDady[1] = -fTmp1 * fInv;
			rgfFa[2] = 0.0f; rgfDadx[2] = -v1.a; rgfDady[2] = (v1.a - v2.a + fTmp1) * fInv;
			rgfFa[3] = 0.0f; rgfDadx[3] = -v2.a; rgfDady[3] = fTmp2 * fInv;
		}

		const int iTriangleCount = fAntialiased ? 4 : 2;
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneDrawPointLineMath);
#endif
		for (int iTriangle = 0; iTriangle < iTriangleCount; iTriangle++) {
			const int* rgCorners = fAntialiased
				? ((fXMajor) ? rgTriangleOfAntialiasedLineX[iTriangle] : rgTriangleOfAntialiasedLineY[iTriangle])
				: rgTriangleOfLine[iTriangle];
			const int iCornerA = rgCorners[0];
			for (int i = 0; i < 3; i++) {
				const int iCorner = rgCorners[i];
				GrVertex v = VertexAlongLine(v1, v2, rgfT[iCorner]);
				v.x = rgfX[iCorner];
				v.y = rgfY[iCorner];
				if (fAntialiased)
					v.a = rgfFa[iTriangle] + rgfDadx[iTriangle] * (v.x - rgfX[iCornerA])
						+ rgfDady[iTriangle] * (v.y - rgfY[iCornerA]);
				rgTriangle[i] = v;
			}
			DrawTriangle(rgTriangle, iAaMask);
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneDraw);
#endif
		return iSetupResult;
	}

	rgTriangle[0] = rgVerts[0];
	rgTriangle[1] = rgVerts[1];
	rgTriangle[2] = rgVerts[2];
	DrawTriangle(rgTriangle, iAaMask);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneDraw);
#endif
	return iSetupResult;
}

void Voodoo2Board::RenderBuffer(int iBuffer)
{
	if (iBuffer == GR_BUFFER_FRONTBUFFER)
		iRenderIndex = iDisplayIndex;
	else if (iColorBufferCount >= 2)
		iRenderIndex = (iDisplayIndex + 1) % iColorBufferCount;
	else
		iRenderIndex = iDisplayIndex;
}

int Voodoo2Board::PlaneOf(int iBuffer) const
{
	if (iBuffer == GR_BUFFER_FRONTBUFFER)
		return iDisplayIndex;
	return iRenderIndex;
}

int Voodoo2Board::RenderIndex() const
{
	return iRenderIndex;
}

int Voodoo2Board::DisplayIndex() const
{
	return iDisplayIndex;
}

const FxU16* Voodoo2Board::ColorImage(int iPlane) const
{
	if (iPlane < 0 || iPlane >= Voodoo2Planes::ciColorBuffers) {
		return nullptr;
	}
	if (planes.rgColorImage[iPlane].empty()) {
		return nullptr;
	}
	return planes.rgColorImage[iPlane].data();
}

int Voodoo2Board::ImageWidth() const
{
	return planes.iImageWidth;
}

int Voodoo2Board::ImageHeight() const
{
	return planes.iImageHeight;
}

void Voodoo2Board::BufferClear(GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth,
	int fWriteColor, int fWriteAlpha, int fWriteDepth, int iClipMinX, int iClipMinY,
	int iClipMaxX, int iClipMaxY)
{
	if (!IsOpen())
		return;
#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneBufferClear);
#endif
	ClearPlaneRect(iRenderIndex, dwColor, bAlpha, wDepth, fWriteColor, fWriteAlpha, fWriteDepth,
		iClipMinX, iClipMinY, iClipMaxX, iClipMaxY);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneBufferClear);
#endif
}

struct FillConstants
{
	float rgColor[4];
	float rgFlags[4];
	float rgValue[4];
};

void Voodoo2Board::ClearPlaneRect(int iBuffer, GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth,
	int fWriteColor, int fWriteAlpha, int fWriteDepth, int iClipMinX, int iClipMinY,
	int iClipMaxX, int iClipMaxY)
{
	if (iBuffer >= Voodoo2Planes::ciColorBuffers)
		return;

	const int iScale = iHighScale;
	const int iFrameWidth = FrameWidth();
	const int iFrameHeight = FrameHeight();
	int iFillMinX = iClipMinX * iScale;
	int iFillMinY = iClipMinY * iScale;
	int iFillMaxX = iClipMaxX * iScale;
	int iFillMaxY = iClipMaxY * iScale;
	if (iFillMinX < 0) iFillMinX = 0;
	if (iFillMinY < 0) iFillMinY = 0;
	if (iFillMaxX > iFrameWidth) iFillMaxX = iFrameWidth;
	if (iFillMaxY > iFrameHeight) iFillMaxY = iFrameHeight;
	if (iFillMinX >= iFillMaxX || iFillMinY >= iFillMaxY)
		return;

	const int iFillWidth = iFillMaxX - iFillMinX;
	const int iFillHeight = iFillMaxY - iFillMinY;
	const int fFullFrame = (iFillMinX == 0 && iFillMinY == 0 && iFillMaxX == iFrameWidth
		&& iFillMaxY == iFrameHeight);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneClearUnbind);
#endif
	UnbindPipeline();
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneClearUnbind);
	GlideProfileEnter(GlideProfileZoneClearFill);
#endif

	if (fFullFrame && fWriteDepth) {
		const float rgDepth[4] = { static_cast<float>(wDepth), 0.0f, 0.0f, 0.0f };
		context->ClearUnorderedAccessViewFloat(planes.pDepthUAV, rgDepth);
	}
	if (fFullFrame && fWriteAlpha) {
		const float rgAlpha[4] = { static_cast<float>(bAlpha & 0xff), 0.0f, 0.0f, 0.0f };
		context->ClearUnorderedAccessViewFloat(planes.pAlphaUAV, rgAlpha);
	}

	FillConstants recFill;
	const int iRed5 = ((dwColor >> 16) & 0xff) >> 3;
	const int iGreen6 = ((dwColor >> 8) & 0xff) >> 2;
	const int iBlue5 = (dwColor & 0xff) >> 3;
	recFill.rgColor[0] = static_cast<float>((iRed5 << 3) | (iRed5 >> 2));
	recFill.rgColor[1] = static_cast<float>((iGreen6 << 2) | (iGreen6 >> 4));
	recFill.rgColor[2] = static_cast<float>((iBlue5 << 3) | (iBlue5 >> 2));
	recFill.rgColor[3] = static_cast<float>(bAlpha & 0xff);
	recFill.rgFlags[0] = static_cast<float>(fWriteColor);
	recFill.rgFlags[1] = static_cast<float>(fWriteAlpha);
	recFill.rgFlags[2] = (fFullFrame) ? 0.0f : static_cast<float>(fWriteAlpha);
	recFill.rgFlags[3] = (fFullFrame) ? 0.0f : static_cast<float>(fWriteDepth);
	recFill.rgValue[0] = static_cast<float>(iBuffer);
	recFill.rgValue[1] = static_cast<float>(wDepth);
	recFill.rgValue[2] = 0.0f;
	recFill.rgValue[3] = 0.0f;

	D3D11_MAPPED_SUBRESOURCE ms;
	if (SUCCEEDED(context->Map(pFillBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
		memcpy(ms.pData, &recFill, sizeof(recFill));
		context->Unmap(pFillBuffer, 0);
	}

	ID3D11UnorderedAccessView* rgUav[4] = {
		planes.pColorUAV[0], planes.pColorUAV[1], planes.pDepthUAV, planes.pAlphaUAV
	};
	const UINT rgCounts[4] = { D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL };
	context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 4, rgUav, rgCounts);

	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	D3D11_VIEWPORT vpFill;
	vpFill.TopLeftX = static_cast<FLOAT>(iFillMinX);
	vpFill.TopLeftY = static_cast<FLOAT>(iFillMinY);
	vpFill.Width = static_cast<FLOAT>(iFillWidth);
	vpFill.Height = static_cast<FLOAT>(iFillHeight);
	vpFill.MinDepth = 0.0f;
	vpFill.MaxDepth = 1.0f;
	D3D11_RECT rcFill;
	rcFill.left = static_cast<LONG>(iFillMinX);
	rcFill.top = static_cast<LONG>(iFillMinY);
	rcFill.right = static_cast<LONG>(iFillMaxX);
	rcFill.bottom = static_cast<LONG>(iFillMaxY);

	context->RSSetState(pRasterizer);
	context->RSSetViewports(1, &vpFill);
	context->RSSetScissorRects(1, &rcFill);

	context->VSSetShader(pFillVertexShader, nullptr, 0);
	context->VSSetConstantBuffers(2, 1, &pFillBuffer);
	context->PSSetShader(pFillPixelShader, nullptr, 0);
	context->PSSetConstantBuffers(2, 1, &pFillBuffer);
	context->Draw(3, 0);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneClearFill);
#endif

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "clear buf %d color 0x%06x alpha %u depth %u: color %d alpha %d depth %d"
			" window (%d,%d)-(%d,%d) filled (%d,%d)-(%d,%d)\n", iBuffer,
			(unsigned) (dwColor & 0xffffff), (unsigned) (bAlpha & 0xff), (unsigned) wDepth,
			fWriteColor, fWriteAlpha, fWriteDepth,
			iClipMinX, iClipMinY, iClipMaxX, iClipMaxY,
			iFillMinX, iFillMinY, iFillMaxX, iFillMaxY);



	if (Voodoo2Debug() && fWriteColor) {
		const int iInsideX = iFillMinX;
		const int iInsideY = iFillMinY;
		const int iOutsideX = (iFillMaxX < iFrameWidth) ? iFillMaxX : (iFillMinX - 1);
		const int iOutsideY = (iFillMaxY < iFrameHeight) ? iFillMaxY : (iFillMinY - 1);

		D3D11_MAPPED_SUBRESOURCE msClear;
		context->CopyResource(planes.pColorStaging, planes.pColor[iBuffer]);
		if (SUCCEEDED(context->Map(planes.pColorStaging, 0, D3D11_MAP_READ, 0, &msClear))) {
			const FxU8* pbInside = (const FxU8*) msClear.pData
				+ static_cast<size_t>(iInsideY) * msClear.RowPitch
				+ static_cast<size_t>(iInsideX) * 4;
			fprintf(stderr, "  clear readback px(%d,%d)=%d,%d,%d,%d", iInsideX, iInsideY,
				pbInside[0], pbInside[1], pbInside[2], pbInside[3]);
			if (iOutsideX >= 0 && iOutsideY >= 0 && iOutsideX < iFrameWidth && iOutsideY < iFrameHeight) {
				const FxU8* pbOutside = (const FxU8*) msClear.pData
					+ static_cast<size_t>(iOutsideY) * msClear.RowPitch
					+ static_cast<size_t>(iOutsideX) * 4;
				fprintf(stderr, "  outside px(%d,%d)=%d,%d,%d,%d", iOutsideX, iOutsideY,
					pbOutside[0], pbOutside[1], pbOutside[2], pbOutside[3]);
			}
			fprintf(stderr, "\n");
			context->Unmap(planes.pColorStaging, 0);
		}
		else
			fprintf(stderr, "  clear readback map failed\n");
	}
#endif

	if (fWriteColor || fWriteAlpha || fWriteDepth)
		dwClearedPixels += static_cast<FxU32>(iFillWidth) * static_cast<FxU32>(iFillHeight);
}

void Voodoo2Board::BufferSwap(int iSwapInterval)
{
	if (!IsOpen())
		return;

	int iFront = iDisplayIndex;
	iDisplayIndex = iRenderIndex;
	iRenderIndex = (iColorBufferCount >= 2) ? iFront : iDisplayIndex;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneBufferSwap);
	ProfileSwapEntry();
#endif

	if (display != nullptr) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneSwapPump);
#endif
		display->PumpMessages();
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneSwapPump);
#endif
	}

	ScanOut();

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneBufferSwap);
#endif
}

void Voodoo2Board::UnbindPipeline(void)
{
	if (context == nullptr)
		return;

	static ID3D11ShaderResourceView* rgNullSrv[8] = {
		nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr
	};
	context->VSSetShader(nullptr, nullptr, 0);
	context->PSSetShader(nullptr, nullptr, 0);
	context->VSSetShaderResources(0, 8, rgNullSrv);
	context->PSSetShaderResources(0, 8, rgNullSrv);

	ID3D11UnorderedAccessView* rgNullUav[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
	const UINT rgCounts[5] = { D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL, D3D11_NO_EVAL };
	context->OMSetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, 5, rgNullUav, rgCounts);
}

void Voodoo2Board::RefreshColorImage(int iPlane)
{
	PullPlanes(iPlane, 1, 0, 0);
}

void Voodoo2Board::PullPlanes(int iBuffer, int fColor, int fDepth, int fAlpha)
{
	if (!IsOpen())
		return;
	if (iBuffer >= Voodoo2Planes::ciColorBuffers)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbPull);
#endif

	UnbindPipeline();

	const int iFrameWidth = FrameWidth();
	const int iFrameHeight = FrameHeight();
	const int iImageWidth = planes.iImageWidth;
	const int iImageHeight = planes.iImageHeight;
	const int iScale = iHighScale;

	D3D11_MAPPED_SUBRESOURCE ms;

	if (fColor) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePullGpuCopy);
#endif
		context->CopyResource(planes.pColorStaging, planes.pColor[iBuffer]);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullGpuCopy);
		GlideProfileEnter(GlideProfileZonePullMapStall);
#endif
		HRESULT hrMap = context->Map(planes.pColorStaging, 0, D3D11_MAP_READ, 0, &ms);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullMapStall);
#endif
#if defined(_DEBUG)
		if (Voodoo2Debug()) {
			if (SUCCEEDED(hrMap))
				fprintf(stderr, "pull color buf %d: pitch=%u frame %dx%d image %dx%d px(0,0)=%d,%d,%d,%d\n",
					iBuffer, (unsigned) ms.RowPitch, iFrameWidth, iFrameHeight, iImageWidth, iImageHeight,
					((const FxU8*) ms.pData)[0], ((const FxU8*) ms.pData)[1],
					((const FxU8*) ms.pData)[2], ((const FxU8*) ms.pData)[3]);
			else
				fprintf(stderr, "pull color buf %d: map hr=0x%08lx\n", iBuffer, (unsigned long) hrMap);
		}
#endif
		if (SUCCEEDED(hrMap)) {
#if defined(PERFORMANCE_TEST)
			GlideProfileEnter(GlideProfileZonePullConvert);
#endif
			const FxU8* rgpRow = static_cast<const FxU8*>(ms.pData);
			FxU16* pwImage = planes.rgColorImage[iBuffer].data();
			for (int y = 0; y < iImageHeight; y++) {
				for (int x = 0; x < iImageWidth; x++) {
					int iSumR = 0, iSumG = 0, iSumB = 0, n = 0;
					for (int sy = 0; sy < iScale; sy++) {
						int iy = y * iScale + sy;
						if (iy >= iFrameHeight) break;
						const FxU8* rgpPixel = rgpRow + static_cast<size_t>(iy) * ms.RowPitch + static_cast<size_t>(x * iScale) * 4;
						for (int sx = 0; sx < iScale; sx++) {
							if (x * iScale + sx >= iFrameWidth) break;
							iSumR += rgpPixel[0];
							iSumG += rgpPixel[1];
							iSumB += rgpPixel[2];
							n++;
							rgpPixel += 4;
						}
					}
					if (n == 0) n = 1;
					int r8 = (iSumR + n / 2) / n;
					int g8 = (iSumG + n / 2) / n;
					int b8 = (iSumB + n / 2) / n;
					pwImage[y * iImageWidth + x] = static_cast<FxU16>(((r8 >> 3) << 11) | ((g8 >> 2) << 5) | (b8 >> 3));
				}
			}
			context->Unmap(planes.pColorStaging, 0);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePullConvert);
#endif
#if defined(_DEBUG)
			if (Voodoo2Debug())
				fprintf(stderr, "pull color image: center 0x%04x corner 0x%04x\n",
					pwImage[(size_t) (iImageHeight / 2) * iImageWidth + (size_t) (iImageWidth / 2)], pwImage[0]);
#endif
		}
	}

	if (fDepth) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePullGpuCopy);
#endif
		context->CopyResource(planes.pDepthStaging, planes.pDepth);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullGpuCopy);
		GlideProfileEnter(GlideProfileZonePullConvert);
#endif
		if (SUCCEEDED(context->Map(planes.pDepthStaging, 0, D3D11_MAP_READ, 0, &ms))) {
			const float* rgpRow = static_cast<const float*>(ms.pData);
			FxU16* pwImage = planes.rgDepthImage.data();
			for (int y = 0; y < iImageHeight; y++) {
				for (int x = 0; x < iImageWidth; x++) {
					int iSum = 0, n = 0;
					for (int sy = 0; sy < iScale; sy++) {
						int iy = y * iScale + sy;
						if (iy >= iFrameHeight) break;
						const float* rgpPixel = rgpRow + static_cast<size_t>(iy) * (ms.RowPitch / sizeof(float)) + static_cast<size_t>(x * iScale);
						for (int sx = 0; sx < iScale; sx++) {
							if (x * iScale + sx >= iFrameWidth) break;
							iSum += static_cast<int>(rgpPixel[sx] + 0.5f);
							n++;
						}
					}
					if (n == 0) n = 1;
					pwImage[y * iImageWidth + x] = static_cast<FxU16>((iSum + n / 2) / n);
				}
			}
			context->Unmap(planes.pDepthStaging, 0);
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullConvert);
#endif
	}

	if (fAlpha) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePullGpuCopy);
#endif
		context->CopyResource(planes.pAlphaStaging, planes.pAlpha);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullGpuCopy);
		GlideProfileEnter(GlideProfileZonePullConvert);
#endif
		if (SUCCEEDED(context->Map(planes.pAlphaStaging, 0, D3D11_MAP_READ, 0, &ms))) {
			const float* rgpRow = static_cast<const float*>(ms.pData);
			FxU8* pbImage = planes.rgAlphaImage[iBuffer].data();
			for (int y = 0; y < iImageHeight; y++) {
				for (int x = 0; x < iImageWidth; x++) {
					int iSum = 0, n = 0;
					for (int sy = 0; sy < iScale; sy++) {
						int iy = y * iScale + sy;
						if (iy >= iFrameHeight) break;
						const float* rgpPixel = rgpRow + static_cast<size_t>(iy) * (ms.RowPitch / sizeof(float)) + static_cast<size_t>(x * iScale);
						for (int sx = 0; sx < iScale; sx++) {
							if (x * iScale + sx >= iFrameWidth) break;
							iSum += static_cast<int>(rgpPixel[sx] + 0.5f);
							n++;
						}
					}
					if (n == 0) n = 1;
					pbImage[y * iImageWidth + x] = static_cast<FxU8>((iSum + n / 2) / n);
				}
			}
			context->Unmap(planes.pAlphaStaging, 0);
		}
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZonePullConvert);
#endif
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbPull);
#endif
}

void Voodoo2Board::PushPlanes(int iBuffer, int fColor, int fDepth, int fAlpha)
{
	if (!IsOpen())
		return;
	if (iBuffer >= Voodoo2Planes::ciColorBuffers)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbPush);
#endif

	UnbindPipeline();

	const int iFrameWidth = FrameWidth();
	const int iFrameHeight = FrameHeight();
	const int iImageWidth = planes.iImageWidth;
	const int iImageHeight = planes.iImageHeight;
	const int iScale = iHighScale;

	D3D11_MAPPED_SUBRESOURCE ms;

	if (fColor) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePushConvert);
#endif
		if (SUCCEEDED(context->Map(planes.pColorStaging, 0, D3D11_MAP_WRITE, 0, &ms))) {
			FxU8* rgpRow = static_cast<FxU8*>(ms.pData);
			const FxU16* pwImage = planes.rgColorImage[iBuffer].data();
			for (int Y = 0; Y < iFrameHeight; Y++) {
				FxU8* rgpPixel = rgpRow + static_cast<size_t>(Y) * ms.RowPitch;
				int y = Y / iScale;
				for (int X = 0; X < iFrameWidth; X++) {
					int x = X / iScale;
					FxU16 w = pwImage[y * iImageWidth + x];
					rgpPixel[0] = static_cast<FxU8>(((w >> 11) & 0x1f) * 8 + (((w >> 11) & 0x1f) >> 2));
					rgpPixel[1] = static_cast<FxU8>(((w >> 5) & 0x3f) * 4 + (((w >> 5) & 0x3f) >> 4));
					rgpPixel[2] = static_cast<FxU8>(((w) & 0x1f) * 8 + (((w) & 0x1f) >> 2));
					rgpPixel[3] = planes.rgAlphaImage[iBuffer][y * iImageWidth + x];
					rgpPixel += 4;
				}
			}
			context->Unmap(planes.pColorStaging, 0);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushConvert);
			GlideProfileEnter(GlideProfileZonePushGpuCopy);
#endif
			context->CopyResource(planes.pColor[iBuffer], planes.pColorStaging);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushGpuCopy);
#endif
		}
	}

	if (fDepth) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePushConvert);
#endif
		if (SUCCEEDED(context->Map(planes.pDepthStaging, 0, D3D11_MAP_WRITE, 0, &ms))) {
			float* rgpRow = static_cast<float*>(ms.pData);
			const FxU16* pwImage = planes.rgDepthImage.data();
			for (int Y = 0; Y < iFrameHeight; Y++) {
				float* rgpPixel = rgpRow + static_cast<size_t>(Y) * (ms.RowPitch / sizeof(float));
				int y = Y / iScale;
				for (int X = 0; X < iFrameWidth; X++)
					rgpPixel[X] = static_cast<float>(pwImage[y * iImageWidth + X / iScale]);
			}
			context->Unmap(planes.pDepthStaging, 0);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushConvert);
			GlideProfileEnter(GlideProfileZonePushGpuCopy);
#endif
			context->CopyResource(planes.pDepth, planes.pDepthStaging);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushGpuCopy);
#endif
		}
	}

	if (fAlpha) {
#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZonePushConvert);
#endif
		if (SUCCEEDED(context->Map(planes.pAlphaStaging, 0, D3D11_MAP_WRITE, 0, &ms))) {
			float* rgpRow = static_cast<float*>(ms.pData);
			const FxU8* pbImage = planes.rgAlphaImage[iBuffer].data();
			for (int Y = 0; Y < iFrameHeight; Y++) {
				float* rgpPixel = rgpRow + static_cast<size_t>(Y) * (ms.RowPitch / sizeof(float));
				int y = Y / iScale;
				for (int X = 0; X < iFrameWidth; X++)
					rgpPixel[X] = static_cast<float>(pbImage[y * iImageWidth + X / iScale]);
			}
			context->Unmap(planes.pAlphaStaging, 0);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushConvert);
			GlideProfileEnter(GlideProfileZonePushGpuCopy);
#endif
			context->CopyResource(planes.pAlpha, planes.pAlphaStaging);
#if defined(PERFORMANCE_TEST)
			GlideProfileLeave(GlideProfileZonePushGpuCopy);
#endif
		}
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbPush);
#endif
}

void Voodoo2Board::ScanOut(void)
{
	if (!IsOpen() || display == nullptr)
		return;

	UnbindPipeline();

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneScanOut);
	GlideProfileEnter(GlideProfileZoneScanOutSource);
#endif
	if (!display->SetGpuSource(planes.pColor[iDisplayIndex])) {
#if defined(_DEBUG)
		OutputDebugStringA("the scan out could not name the plane it scans out\n");
#endif
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneScanOutSource);
		GlideProfileLeave(GlideProfileZoneScanOut);
#endif
		return;
	}
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneScanOutSource);
	GlideProfileEnter(GlideProfileZonePresent);
	ProfilePresentStart();
#endif

	display->Present();

#if defined(PERFORMANCE_TEST)
	Direct3D11PresentProfile tPresentProfile = {};
	display->ReadPresentProfile(&tPresentProfile);
	GlideProfileAddZoneTime(GlideProfileZonePresentResize, tPresentProfile.fResizeMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentFill, tPresentProfile.fFillMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentPushSource, tPresentProfile.fPushSourceMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentCopyStretch, tPresentProfile.fCopyStretchMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentClearBackBuffer, tPresentProfile.fClearBackBufferMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentStretchDraw, tPresentProfile.fStretchDrawMs, tPresentProfile.dwPresentCount);
	GlideProfileAddZoneTime(GlideProfileZonePresentSwapChain, tPresentProfile.fSwapChainMs, tPresentProfile.dwPresentCount);
	GlideProfileLeave(GlideProfileZonePresent);
	ProfileScanOutEnd();

	GlideProfileLeave(GlideProfileZoneScanOut);
#endif
}

void Voodoo2MipMapHostWH(int iAspectRatio, int iLod, int* pw, int* ph)
{
	int iRow = AspectRow(iAspectRatio);
	int iAspectShift = 3 - iRow;
	int w = 256 >> iLod;
	int h = (256 >> iAspectShift) >> iLod;
	if (w < 1) {
		w = 1;
	}
	if (h < 1) {
		h = 1;
	}
	if (iAspectRatio > GR_ASPECT_1x1) {
		int t = w; w = h; h = t;
	}
	*pw = w;
	*ph = h;
}

static FxU32 MipMapOffset(int iRow, int iLod, int iStep)
{
	FxU32 dwSum = 0;
	for (int iLevel = (iStep == 2) ? (iLod & 1) : 0; iLevel < iLod; iLevel += iStep)
		dwSum += rglMipMapSize[iRow][iLevel];
	return dwSum;
}

static FxU32 TexCalcBaseAddress(FxU32 dwStart, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd)
{
	int iRow = AspectRow(iAspectRatio);
	int iStep = (dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;
	if (dwEvenOdd == GR_MIPMAPLEVELMASK_EVEN && (iLargeLod & 1))
		iLargeLod += 1;
	if (dwEvenOdd == GR_MIPMAPLEVELMASK_ODD && !(iLargeLod & 1))
		iLargeLod += 1;

	FxU32 dwSum = MipMapOffset(iRow, iLargeLod, iStep);
	if (iFormat >= GR_TEXFMT_16BIT)
		dwSum <<= 1;
	return dwStart - dwSum;
}

FxU32 Voodoo2TexLevelAddress(FxU32 dwStart, int iThisLod, int iLargeLod, int iAspectRatio, int iFormat,
	FxU32 dwEvenOdd)
{
	int iRow = AspectRow(iAspectRatio);
	int iStep = (dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;
	FxU32 dwSum = MipMapOffset(iRow, iThisLod, iStep);
	if (iFormat >= GR_TEXFMT_16BIT)
		dwSum <<= 1;
	return TexCalcBaseAddress(dwStart, iLargeLod, iAspectRatio, iFormat, dwEvenOdd) + dwSum;
}

FxU32 Voodoo2TextureMemRequired(int iSmallLod, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd)
{
	int iRow = AspectRow(iAspectRatio);
	FxU32 dwRequired;

	if (iLargeLod < 0) {
		iLargeLod = 0;
	}
	if (iSmallLod > Voodoo2Tmu::ciLevelCount - 1) {
		iSmallLod = Voodoo2Tmu::ciLevelCount - 1;
	}

	if (dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) {
		dwRequired = MipMapOffset(iRow, iSmallLod + 1, 1) - MipMapOffset(iRow, iLargeLod, 1);
	}
	else {
		int iParity = (dwEvenOdd == GR_MIPMAPLEVELMASK_EVEN) ? 1 : 0;
		dwRequired = 0;
		for (int iLevel = iLargeLod; iLevel <= iSmallLod; iLevel++) {
			if (((iLevel ^ iParity) & 1) != 0) {
				dwRequired += rglMipMapSize[iRow][iLevel];
			}
		}
	}

	if (iFormat >= GR_TEXFMT_16BIT)
		dwRequired <<= 1;
	dwRequired += 7;
	dwRequired &= ~7u;
	return dwRequired;
}

FxU32 Voodoo2TexCalcBaseAddress(FxU32 dwStart, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd)
{
	return TexCalcBaseAddress(dwStart, iLargeLod, iAspectRatio, iFormat, dwEvenOdd);
}

FxU32 Voodoo2TexStartAddress(FxU32 dwBaseAddress, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd)
{
	int iRow = AspectRow(iAspectRatio);
	int iStep = (dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;
	if (dwEvenOdd == GR_MIPMAPLEVELMASK_EVEN && (iLargeLod & 1))
		iLargeLod += 1;
	if (dwEvenOdd == GR_MIPMAPLEVELMASK_ODD && !(iLargeLod & 1))
		iLargeLod += 1;
	if (iLargeLod > Voodoo2Tmu::ciLevelCount - 1)
		iLargeLod = Voodoo2Tmu::ciLevelCount - 1;

	FxU32 dwSum = MipMapOffset(iRow, iLargeLod, iStep);
	if (iFormat >= GR_TEXFMT_16BIT)
		dwSum <<= 1;
	return dwBaseAddress + dwSum;
}

static void DecodeTexel(int iFormat, FxU32 dwRaw, const GuNccTable* ptrNcc, const GuTexPalette* ptrPalette,
	FxU8* pbR, FxU8* pbG, FxU8* pbB, FxU8* pbA)
{
	int r = 0, g = 0, b = 0, a = 255;

	switch (iFormat) {
		case GR_TEXFMT_RGB_332:
		{
			int iR = static_cast<int>((dwRaw >> 5) & 7);
			int iG = static_cast<int>((dwRaw >> 2) & 7);
			int iB = static_cast<int>(dwRaw & 3);
			r = (iR << 3) | (iR >> 2);
			g = (iG << 3) | (iG >> 2);
			b = (iB << 6) | (iB << 4) | (iB << 2) | iB;
			break;
		}
		case GR_TEXFMT_YIQ_422:
		case GR_TEXFMT_AYIQ_8422:
		{
			const GuNccTable* ncc = ptrNcc;
			int iIndex = static_cast<int>(dwRaw & 0xff);
			r = ncc->yRGB[(iIndex >> 2) & 0x0f] + ncc->iRGB[(iIndex >> 2) & 0x03][0] + ncc->qRGB[iIndex & 0x03][0];
			g = ncc->yRGB[(iIndex >> 2) & 0x0f] + ncc->iRGB[(iIndex >> 2) & 0x03][1] + ncc->qRGB[iIndex & 0x03][1];
			b = ncc->yRGB[(iIndex >> 2) & 0x0f] + ncc->iRGB[(iIndex >> 2) & 0x03][2] + ncc->qRGB[iIndex & 0x03][2];
			r = max(0, min(255, r));
			g = max(0, min(255, g));
			b = max(0, min(255, b));
			if (iFormat == GR_TEXFMT_AYIQ_8422)
				a = static_cast<int>((dwRaw >> 8) & 0xff);
			break;
		}
		case GR_TEXFMT_ALPHA_8:
			r = g = b = static_cast<int>(dwRaw & 0xff);
			a = r;
			break;
		case GR_TEXFMT_INTENSITY_8:
			r = g = b = a = static_cast<int>(dwRaw & 0xff);
			break;
		case GR_TEXFMT_ALPHA_INTENSITY_44:
			r = g = b = static_cast<int>((dwRaw & 0x0f) * 17);
			a = static_cast<int>((dwRaw >> 4) * 17);
			break;
		case GR_TEXFMT_P_8:
		{
			FxU32 dwColor = ptrPalette->data[dwRaw & 0xff];
			r = static_cast<int>((dwColor >> 16) & 0xff);
			g = static_cast<int>((dwColor >> 8) & 0xff);
			b = static_cast<int>(dwColor & 0xff);
			break;
		}
		case GR_TEXFMT_ARGB_8332:
			a = static_cast<int>(dwRaw >> 8);
			r = ((dwRaw >> 5) << 3) | ((dwRaw >> 5) >> 2);
			g = (((dwRaw >> 2) & 7) << 3) | (((dwRaw >> 2) & 7) >> 1);
			b = ((dwRaw & 3) << 6) | ((dwRaw & 3) << 4) | ((dwRaw & 3) << 2) | (dwRaw & 3);
			break;
		case GR_TEXFMT_RGB_565:
			r = (((dwRaw >> 11) & 0x1f) << 3) | (((dwRaw >> 11) & 0x1f) >> 2);
			g = (((dwRaw >> 5) & 0x3f) << 2) | (((dwRaw >> 5) & 0x3f) >> 4);
			b = ((dwRaw & 0x1f) << 3) | ((dwRaw & 0x1f) >> 2);
			break;
		case GR_TEXFMT_ARGB_1555:
			a = ((dwRaw >> 15) & 1) ? 255 : 0;
			r = (((dwRaw >> 10) & 0x1f) << 3) | (((dwRaw >> 10) & 0x1f) >> 2);
			g = (((dwRaw >> 5) & 0x1f) << 3) | (((dwRaw >> 5) & 0x1f) >> 2);
			b = ((dwRaw & 0x1f) << 3) | ((dwRaw & 0x1f) >> 2);
			break;
		case GR_TEXFMT_ARGB_4444:
			a = static_cast<int>(((dwRaw >> 12) & 0x0f) * 17);
			r = static_cast<int>(((dwRaw >> 8) & 0x0f) * 17);
			g = static_cast<int>(((dwRaw >> 4) & 0x0f) * 17);
			b = static_cast<int>((dwRaw & 0x0f) * 17);
			break;
		case GR_TEXFMT_ALPHA_INTENSITY_88:
			r = g = b = static_cast<int>(dwRaw & 0xff);
			a = static_cast<int>((dwRaw >> 8) & 0xff);
			break;
		case GR_TEXFMT_AP_88:
		{
			FxU32 dwColor = ptrPalette->data[dwRaw & 0xff];
			r = static_cast<int>((dwColor >> 16) & 0xff);
			g = static_cast<int>((dwColor >> 8) & 0xff);
			b = static_cast<int>(dwColor & 0xff);
			a = static_cast<int>((dwRaw >> 8) & 0xff);
			break;
		}
		default:
			r = static_cast<int>((dwRaw >> 16) & 0xff);
			g = static_cast<int>((dwRaw >> 8) & 0xff);
			b = static_cast<int>(dwRaw & 0xff);
			break;
	}

	*pbR = static_cast<FxU8>(r);
	*pbG = static_cast<FxU8>(g);
	*pbB = static_cast<FxU8>(b);
	*pbA = static_cast<FxU8>(a);
}

static unsigned long long HashBytes64(const FxU8* pbBytes, size_t cbBytes)
{
	unsigned long long qwHash = 14695981039346656037ULL;
	const size_t cbWords = cbBytes / 8;
	for (size_t i = 0; i < cbWords; i++) {
		unsigned long long qwWord;
		memcpy(&qwWord, pbBytes + i * 8, sizeof(qwWord));
		qwHash ^= qwWord;
		qwHash *= 1099511628211ULL;
	}
	for (size_t i = cbWords * 8; i < cbBytes; i++) {
		qwHash ^= static_cast<unsigned long long>(pbBytes[i]);
		qwHash *= 1099511628211ULL;
	}
	return qwHash;
}

static unsigned long long HashLevelTexels(const FxU8* pbTexels, size_t cbTexels)
{
	return HashBytes64(pbTexels, cbTexels);
}

template <int tBytes>
static void DecodeSpanTableRun(const FxU8* pbSource, const unsigned char* pbColor,
	unsigned char* pbPaletteSeen, unsigned char uStamp, const unsigned int* pdwNccIndexRows,
	unsigned int* pdwNccBits, FxU8* pbDecoded, size_t cbTexels, unsigned long* pSum)
{
	unsigned long ulSum = *pSum;
	unsigned int dwNccBits = (pdwNccBits != nullptr) ? *pdwNccBits : 0u;

	for (size_t i = 0; i < cbTexels; i++) {
		FxU32 dwWord = static_cast<FxU32>(pbSource[0]);
		if (tBytes == 2) {
			dwWord |= static_cast<FxU32>(pbSource[1]) << 8;
		}
		pbSource += tBytes;

		const FxU32 dwIndex = dwWord & 0xffu;
		if (pbPaletteSeen != nullptr) {
			pbPaletteSeen[dwIndex] = uStamp;
		}
		if (pdwNccIndexRows != nullptr) {
			dwNccBits |= pdwNccIndexRows[dwIndex];
		}

		unsigned int dwColor;
		memcpy(&dwColor, pbColor + (dwIndex << 2), sizeof(dwColor));
		if (tBytes == 2) {
			dwColor = (dwColor & 0x00ffffffu) | ((dwWord & 0xff00u) << 16);
		}
		memcpy(pbDecoded, &dwColor, sizeof(dwColor));

		ulSum += (dwColor & 0xffu) + ((dwColor >> 8) & 0xffu) + ((dwColor >> 16) & 0xffu);
		pbDecoded += 4;
	}

	*pSum = ulSum;
	if (pdwNccBits != nullptr) {
		*pdwNccBits = dwNccBits;
	}
}

static void DecodeRgb565Texel(FxU32 dwRaw, int* pr, int* pg, int* pb)
{
	*pr = static_cast<int>(((dwRaw >> 11) & 0x1f) << 3) | static_cast<int>(((dwRaw >> 11) & 0x1f) >> 2);
	*pg = static_cast<int>(((dwRaw >> 5) & 0x3f) << 2) | static_cast<int>(((dwRaw >> 5) & 0x3f) >> 4);
	*pb = static_cast<int>((dwRaw & 0x1f) << 3) | static_cast<int>((dwRaw & 0x1f) >> 2);
}

static void DecodeSpanFormatColor16(const FxU8* pbSource, const unsigned char* pbColor, FxU8* pbDecoded,
	size_t cbTexels, unsigned long* pSum)
{
	unsigned long ulSum = *pSum;

	for (size_t i = 0; i < cbTexels; i++) {
		const FxU32 dwRaw = static_cast<FxU32>(pbSource[0]) | (static_cast<FxU32>(pbSource[1]) << 8);
		pbSource += 2;

		unsigned int dwColor;
		memcpy(&dwColor, pbColor + (dwRaw << 2), sizeof(dwColor));
		memcpy(pbDecoded, &dwColor, sizeof(dwColor));

		ulSum += (dwColor & 0xffu) + ((dwColor >> 8) & 0xffu) + ((dwColor >> 16) & 0xffu);
		pbDecoded += 4;
	}

	*pSum = ulSum;
}

static void DecodeSpanRgb565(const FxU8* pbSource, FxU8* pbDecoded, size_t cbTexels, unsigned long* pSum)
{
	unsigned long ulSum = *pSum;
	size_t iTexel = 0;

#if defined(VOODO2_HAS_SSE2)
	const __m128i tAlpha = _mm_set1_epi8(static_cast<char>(0xff));
	const __m128i tSix = _mm_set1_epi16(0x3f);
	const __m128i tFive = _mm_set1_epi16(0x1f);

	for (; iTexel + 8 <= cbTexels; iTexel += 8) {
		__m128i tWords = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pbSource + iTexel * 2));
		__m128i tFiveRed = _mm_srli_epi16(tWords, 11);
		__m128i tSixGreen = _mm_and_si128(_mm_srli_epi16(tWords, 5), tSix);
		__m128i tFiveBlue = _mm_and_si128(tWords, tFive);
		__m128i tRed = _mm_or_si128(_mm_slli_epi16(tFiveRed, 3), _mm_srli_epi16(tFiveRed, 2));
		__m128i tGreen = _mm_or_si128(_mm_slli_epi16(tSixGreen, 2), _mm_srli_epi16(tSixGreen, 4));
		__m128i tBlue = _mm_or_si128(_mm_slli_epi16(tFiveBlue, 3), _mm_srli_epi16(tFiveBlue, 2));

		const __m128i tRedBytes = _mm_packus_epi16(tRed, tRed);
		const __m128i tGreenBytes = _mm_packus_epi16(tGreen, tGreen);
		const __m128i tBlueBytes = _mm_packus_epi16(tBlue, tBlue);
		const __m128i tRedGreen = _mm_unpacklo_epi8(tRedBytes, tGreenBytes);
		const __m128i tBlueAlpha = _mm_unpacklo_epi8(tBlueBytes, tAlpha);
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pbDecoded + iTexel * 4),
			_mm_unpacklo_epi16(tRedGreen, tBlueAlpha));
		_mm_storeu_si128(reinterpret_cast<__m128i*>(pbDecoded + iTexel * 4 + 16),
			_mm_unpackhi_epi16(tRedGreen, tBlueAlpha));

		short rgSum[8];
		_mm_storeu_si128(reinterpret_cast<__m128i*>(rgSum),
			_mm_add_epi16(tRed, _mm_add_epi16(tGreen, tBlue)));
		for (int i = 0; i < 8; i++)
			ulSum += static_cast<unsigned long>(rgSum[i]);
	}
#endif

	for (; iTexel < cbTexels; iTexel++) {
		const FxU32 dwRaw = static_cast<FxU32>(pbSource[iTexel * 2])
			| (static_cast<FxU32>(pbSource[iTexel * 2 + 1]) << 8);
		int r, g, b;
		DecodeRgb565Texel(dwRaw, &r, &g, &b);
		pbDecoded[0] = static_cast<FxU8>(r);
		pbDecoded[1] = static_cast<FxU8>(g);
		pbDecoded[2] = static_cast<FxU8>(b);
		pbDecoded[3] = static_cast<FxU8>(255);
		ulSum += static_cast<unsigned long>((unsigned int) static_cast<FxU8>(r)
			+ (unsigned int) static_cast<FxU8>(g) + (unsigned int) static_cast<FxU8>(b));
		pbDecoded += 4;
	}

	*pSum = ulSum;
}

static unsigned char rgFormatColor8[16][256][4];
static unsigned char rgFormatColor16[8][65536][4];

static void BuildFormatColorTables()
{
	static int fBuilt = 0;
	if (fBuilt != 0)
		return;

	for (int iFormat = 0; iFormat < 16; iFormat++) {
		if (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88
			|| iFormat == GR_TEXFMT_YIQ_422 || iFormat == GR_TEXFMT_AYIQ_8422)
			continue;
		if (iFormat < GR_TEXFMT_16BIT) {
			for (unsigned int iRaw = 0; iRaw < 256; iRaw++) {
				FxU8 r, g, b, a;
				DecodeTexel(iFormat, iRaw, nullptr, nullptr, &r, &g, &b, &a);
				rgFormatColor8[iFormat][iRaw][0] = r;
				rgFormatColor8[iFormat][iRaw][1] = g;
				rgFormatColor8[iFormat][iRaw][2] = b;
				rgFormatColor8[iFormat][iRaw][3] = a;
			}
			continue;
		}
		for (unsigned int iRaw = 0; iRaw < 65536; iRaw++) {
			FxU8 r, g, b, a;
			DecodeTexel(iFormat, iRaw, nullptr, nullptr, &r, &g, &b, &a);
			rgFormatColor16[iFormat - GR_TEXFMT_16BIT][iRaw][0] = r;
			rgFormatColor16[iFormat - GR_TEXFMT_16BIT][iRaw][1] = g;
			rgFormatColor16[iFormat - GR_TEXFMT_16BIT][iRaw][2] = b;
			rgFormatColor16[iFormat - GR_TEXFMT_16BIT][iRaw][3] = a;
		}
	}
	fBuilt = 1;
}

static void DecodeSpanForFormat(int iFormat, const FxU8* pbSource, int iBytes, const unsigned char* pbColor,
	unsigned char* pbPaletteSeen, unsigned char uStamp, const unsigned int* pdwNccIndexRows,
	unsigned int* pdwNccBits, FxU8* pbDecoded, size_t cbTexels, unsigned long* pSum)
{
	const int iTableRead = (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88)
		? 1
		: ((iFormat == GR_TEXFMT_YIQ_422 || iFormat == GR_TEXFMT_AYIQ_8422) ? 2 : 0);

	if (iFormat == GR_TEXFMT_RGB_565) {
		DecodeSpanRgb565(pbSource, pbDecoded, cbTexels, pSum);
		return;
	}

	const unsigned char* pbRunColor = (iTableRead != 0)
		? pbColor
		: ((iBytes == 1) ? &rgFormatColor8[iFormat][0][0]
			: &rgFormatColor16[iFormat - GR_TEXFMT_16BIT][0][0]);

	if (iBytes == 1) {
		DecodeSpanTableRun<1>(pbSource, pbRunColor,
			(iTableRead == 1) ? pbPaletteSeen : nullptr, uStamp,
			(iTableRead == 2) ? pdwNccIndexRows : nullptr, (iTableRead == 2) ? pdwNccBits : nullptr,
			pbDecoded, cbTexels, pSum);
		return;
	}

	if (iTableRead != 0) {
		DecodeSpanTableRun<2>(pbSource, pbRunColor,
			(iTableRead == 1) ? pbPaletteSeen : nullptr, uStamp,
			(iTableRead == 2) ? pdwNccIndexRows : nullptr, (iTableRead == 2) ? pdwNccBits : nullptr,
			pbDecoded, cbTexels, pSum);
		return;
	}

	DecodeSpanFormatColor16(pbSource, pbRunColor, pbDecoded, cbTexels, pSum);
}

#if defined(_DEBUG)
void Voodoo2Board::VerifySpanDecoders()
{
	static const int rgFormats[] = {
		GR_TEXFMT_8BIT, GR_TEXFMT_YIQ_422, GR_TEXFMT_ALPHA_8, GR_TEXFMT_INTENSITY_8,
		GR_TEXFMT_ALPHA_INTENSITY_44, GR_TEXFMT_P_8, GR_TEXFMT_RSVD0, GR_TEXFMT_RSVD1,
		GR_TEXFMT_16BIT, GR_TEXFMT_AYIQ_8422, GR_TEXFMT_RGB_565, GR_TEXFMT_ARGB_1555,
		GR_TEXFMT_ARGB_4444, GR_TEXFMT_ALPHA_INTENSITY_88, GR_TEXFMT_AP_88, GR_TEXFMT_RSVD2
	};
	const int ciFormats = static_cast<int>(sizeof(rgFormats) / sizeof(rgFormats[0]));

	const size_t cbTexelsWide = 65536;
	std::vector<FxU8> rgSource(cbTexelsWide * 2, 0);
	std::vector<FxU8> rgFast(cbTexelsWide * 4, 0);
	std::vector<FxU8> rgSlow(cbTexelsWide * 4, 0);

	size_t tCasesChecked = 0;
	size_t tDifferencesTotal = 0;

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		Voodoo2Tmu& tmu = rgTmu[iUnit];

		for (int iTable = 0; iTable < 2; iTable++) {
			GuNccTable& ncc = tmu.tNcc[iTable];
			for (int i = 0; i < 16; i++)
				ncc.yRGB[i] = static_cast<FxU8>(i * 17);
			for (int iRow = 0; iRow < 4; iRow++) {
				for (int iChannel = 0; iChannel < 3; iChannel++) {
					ncc.iRGB[iRow][iChannel] = static_cast<FxI16>(iRow * 21 + iChannel * 9 - 30);
					ncc.qRGB[iRow][iChannel] = static_cast<FxI16>(iRow * 11 - iChannel * 17 + 12);
				}
			}
			RebuildNccColorTable(iUnit, iTable);
		}
		for (int iEntry = 0; iEntry < 256; iEntry++)
			tmu.tPalette.data[iEntry] = static_cast<FxU32>(iEntry * 0x010101u) ^ static_cast<FxU32>(iEntry << 5);
		RebuildPaletteColorTable(iUnit);
		tmu.iNccSelect = 0;

		for (int iCase = 0; iCase < ciFormats; iCase++) {
			const int iFormat = rgFormats[iCase];
			const int iBytes = Voodoo2FormatBytes(iFormat);
			const size_t cbTestTexels = (iBytes == 1) ? 256 : cbTexelsWide;

			for (size_t i = 0; i < cbTestTexels * static_cast<size_t>(iBytes); i++)
				rgSource[i] = static_cast<FxU8>(i & 0xff);

			const int iTableRead = (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88)
				? 1
				: ((iFormat == GR_TEXFMT_YIQ_422 || iFormat == GR_TEXFMT_AYIQ_8422) ? 2 : 0);

			memset(tmu.rgPaletteSeen, 0, sizeof(tmu.rgPaletteSeen));
			const unsigned char uCheckStamp = 200;
			unsigned int dwNccFast = 0;

			unsigned long ulFast = 0;
			unsigned long ulSlow = 0;
			const unsigned char* pbColor = (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88)
				? &tmu.rgPaletteColor[0][0]
				: &tmu.rgNccColor[tmu.iNccSelect & 1][0][0];
			DecodeSpanForFormat(iFormat, rgSource.data(), iBytes, pbColor, tmu.rgPaletteSeen,
				uCheckStamp, tmu.dwNccIndexRows, &dwNccFast, rgFast.data(), cbTestTexels, &ulFast);

			unsigned int dwNccSlow = 0;
			std::vector<unsigned char> rgEntrySeen(256, 0);

			for (size_t i = 0; i < cbTestTexels; i++) {
				FxU32 dwRaw = 0;
				for (int k = 0; k < iBytes; k++)
					dwRaw |= static_cast<FxU32>(rgSource[i * static_cast<size_t>(iBytes) + k]) << (8 * k);
				FxU8 r, g, b, a;
				DecodeTexel(iFormat, dwRaw, &tmu.tNcc[tmu.iNccSelect & 1], &tmu.tPalette, &r, &g, &b, &a);
				rgSlow[i * 4] = r;
				rgSlow[i * 4 + 1] = g;
				rgSlow[i * 4 + 2] = b;
				rgSlow[i * 4 + 3] = a;
				ulSlow += static_cast<unsigned long>((unsigned int)r + (unsigned int)g + (unsigned int)b);
				rgEntrySeen[dwRaw & 0xffu] = 1;
				dwNccSlow |= NccIndexRowBits(dwRaw & 0xffu);
			}

			size_t tEntryMismatches = 0;
			if (iTableRead == 1) {
				for (int iEntry = 0; iEntry < 256; iEntry++) {
					const int fStamped = (tmu.rgPaletteSeen[iEntry] == uCheckStamp) ? 1 : 0;
					if (fStamped != (int) rgEntrySeen[iEntry])
						tEntryMismatches++;
				}
			}
			else if (iTableRead == 2) {
				if (dwNccFast != dwNccSlow)
					tEntryMismatches++;
			}

			size_t tDifferences = 0;
			for (size_t i = 0; i < cbTestTexels * 4; i++) {
				if (rgFast[i] != rgSlow[i])
					tDifferences++;
			}
			tCasesChecked++;
			tDifferencesTotal += tDifferences + ((ulFast != ulSlow) ? 1u : 0u) + tEntryMismatches;
			if (tEntryMismatches != 0) {
				printf("span decoder check unit %d format %d: %zu entry mismatches, ncc fast 0x%08x "
					"slow 0x%08x\n", iUnit, iFormat, tEntryMismatches, (unsigned) dwNccFast,
					(unsigned) dwNccSlow);
				Voodoo2Log("  span decoder check unit %d format %d: %zu entry mismatches, ncc fast "
					"0x%08x slow 0x%08x\n", iUnit, iFormat, tEntryMismatches, (unsigned) dwNccFast,
					(unsigned) dwNccSlow);
			}
			if (tDifferences != 0 || ulFast != ulSlow) {
				printf("span decoder check unit %d format %d: %zu differing texels of %zu, sum fast %lu slow %lu\n",
					iUnit, iFormat, tDifferences, cbTestTexels, ulFast, ulSlow);
				Voodoo2Log("  span decoder check unit %d format %d: %zu differing texels of %zu, sum fast %lu slow %lu\n",
					iUnit, iFormat, tDifferences, cbTestTexels, ulFast, ulSlow);
				size_t tReported = 0;
				for (size_t i = 0; i < cbTestTexels && tReported < 8; i++) {
					const size_t tPixel = i * 4;
					if (memcmp(&rgFast[tPixel], &rgSlow[tPixel], 4) == 0)
						continue;
					FxU32 dwRaw = 0;
					for (int k = 0; k < iBytes; k++)
						dwRaw |= static_cast<FxU32>(rgSource[i * static_cast<size_t>(iBytes) + k]) << (8 * k);
					printf("  texel %zu raw 0x%08x fast %d,%d,%d,%d slow %d,%d,%d,%d\n", i,
						(unsigned) dwRaw,
						(int) rgFast[tPixel], (int) rgFast[tPixel + 1], (int) rgFast[tPixel + 2], (int) rgFast[tPixel + 3],
						(int) rgSlow[tPixel], (int) rgSlow[tPixel + 1], (int) rgSlow[tPixel + 2], (int) rgSlow[tPixel + 3]);
					Voodoo2Log("    texel %zu raw 0x%08x fast %d,%d,%d,%d slow %d,%d,%d,%d\n", i,
						(unsigned) dwRaw,
						(int) rgFast[tPixel], (int) rgFast[tPixel + 1], (int) rgFast[tPixel + 2], (int) rgFast[tPixel + 3],
						(int) rgSlow[tPixel], (int) rgSlow[tPixel + 1], (int) rgSlow[tPixel + 2], (int) rgSlow[tPixel + 3]);
					tReported++;
				}
			}
		}

		memset(tmu.rgPaletteSeen, 0, sizeof(tmu.rgPaletteSeen));
		memset(&tmu.tNcc[0], 0, sizeof(tmu.tNcc));
		memset(&tmu.tPalette, 0, sizeof(tmu.tPalette));
		RebuildNccColorTable(iUnit, 0);
		RebuildNccColorTable(iUnit, 1);
		RebuildPaletteColorTable(iUnit);
	}

	printf("span decoder check: %zu format cases, %zu differing texels\n", tCasesChecked,
		tDifferencesTotal);
	Voodoo2Log("span decoder check: %zu format cases, %zu differing texels\n", tCasesChecked,
		tDifferencesTotal);
}
#endif

int Voodoo2Board::DecodeLevel(int iUnit, int iChain, int iLevel)
{
	if (!IsOpen())
		return 0;
	if (iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return 0;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return 0;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	if (iLevel < 0 || iLevel >= Voodoo2Tmu::ciLevelCount)
		return 0;
	if (tmu.rgMemory.empty())
		return 0;

	const int iWidth = chain.rgLevelWidth[iLevel];
	const int iHeight = chain.rgLevelHeight[iLevel];
	const int iFormat = chain.iLevelFormat[iLevel];
	const FxU32 dwAddress = chain.dwLevelAddress[iLevel];
	if (iWidth <= 0 || iHeight <= 0)
		return 0;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexDecodeLevel);
#endif

	const int iBytes = Voodoo2FormatBytes(iFormat);
	const size_t cbTexels = static_cast<size_t>(iWidth) * static_cast<size_t>(iHeight);
	const size_t cbLevel = cbTexels * 4;

	chain.rgDecoded[iLevel].assign(cbLevel, 0);
	FxU8* pbDecoded = chain.rgDecoded[iLevel].data();

	FxU32 dwFirstRaw = 0;
	FxU8 rgFirstDecoded[4] = { 0, 0, 0, 0 };
	unsigned long ulLevelSum = 0;

	const size_t cbMemory = tmu.rgMemory.size();
	const size_t cbSpan = cbTexels * static_cast<size_t>(iBytes);
	const size_t tStart = static_cast<size_t>(dwAddress) % cbMemory;
	const FxU8* pbSource = nullptr;
	if (cbSpan <= cbMemory && tStart + cbSpan <= cbMemory) {
		pbSource = tmu.rgMemory.data() + tStart;
	}
	else {
		if (tmu.rgSpanScratch.size() < cbSpan)
			tmu.rgSpanScratch.resize(cbSpan);
		FxU8* pbSpan = tmu.rgSpanScratch.data();
		if (cbSpan <= cbMemory) {
			const size_t cbFirst = cbMemory - tStart;
			memcpy(pbSpan, tmu.rgMemory.data() + tStart, cbFirst);
			memcpy(pbSpan + cbFirst, tmu.rgMemory.data(), cbSpan - cbFirst);
		}
		else {
			for (size_t i = 0; i < cbSpan; i++)
				pbSpan[i] = tmu.rgMemory[(tStart + i) % cbMemory];
		}
		pbSource = pbSpan;
	}

	for (int i = 0; i < iBytes; i++)
		dwFirstRaw |= static_cast<FxU32>(pbSource[i]) << (8 * i);

	const int iTableRead = (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88)
		? 1
		: ((iFormat == GR_TEXFMT_YIQ_422 || iFormat == GR_TEXFMT_AYIQ_8422) ? 2 : 0);
	unsigned long long qwPaletteBits[4] = { 0, 0, 0, 0 };
	unsigned int dwNccBits = 0;

	const unsigned char uStamp = tmu.uPaletteStamp;
	const unsigned char* pbColor = (iTableRead == 1) ? &tmu.rgPaletteColor[0][0]
		: &tmu.rgNccColor[tmu.iNccSelect & 1][0][0];
	DecodeSpanForFormat(iFormat, pbSource, iBytes, pbColor, tmu.rgPaletteSeen, uStamp,
		tmu.dwNccIndexRows, &dwNccBits, pbDecoded, cbTexels, &ulLevelSum);

	if (iTableRead == 1) {
		for (int iEntry = 0; iEntry < 256; iEntry++) {
			if (tmu.rgPaletteSeen[iEntry] == uStamp)
				qwPaletteBits[iEntry >> 6] |= (1ULL << (iEntry & 63));
		}
		if (tmu.uPaletteStamp == 255) {
			memset(tmu.rgPaletteSeen, 0, sizeof(tmu.rgPaletteSeen));
			tmu.uPaletteStamp = 1;
		}
		else {
			tmu.uPaletteStamp = static_cast<unsigned char>(tmu.uPaletteStamp + 1);
		}
	}

	rgFirstDecoded[0] = pbDecoded[0];
	rgFirstDecoded[1] = pbDecoded[1];
	rgFirstDecoded[2] = pbDecoded[2];
	rgFirstDecoded[3] = pbDecoded[3];

#if defined(_DEBUG)
	if (Voodoo2Debug() || (GlideLogIsOpen() && ulLevelSum == 0))
		Voodoo2Log("  decode unit %d chain %d level %d addr 0x%08x %dx%d format %d bytes %d sum %lu "
			"texel(0,0) raw 0x%08x -> %d,%d,%d,%d\n", iUnit, iChain, iLevel, (unsigned) dwAddress,
			iWidth, iHeight, iFormat, iBytes, ulLevelSum, (unsigned) dwFirstRaw,
			(int) rgFirstDecoded[0], (int) rgFirstDecoded[1], (int) rgFirstDecoded[2],
			(int) rgFirstDecoded[3]);
#endif

	chain.fLevelUsed[iLevel] = 1;
	chain.fLevelDirty[iLevel] = 1;
	chain.qwDecodedHash[iLevel] = HashLevelTexels(pbDecoded, cbLevel);
	for (int iWord = 0; iWord < 4; iWord++) {
		chain.qwPaletteBits[iLevel][iWord] = qwPaletteBits[iWord];
	}
	chain.dwNccBits[iLevel] = dwNccBits;
	chain.iNccRead[iLevel] = (iTableRead == 2) ? (tmu.iNccSelect & 1) : -1;
	chain.fTableBits[iLevel] = (iTableRead != 0) ? 1 : 0;

#if defined(PERFORMANCE_TEST)
	GlideProfileCount(GlideProfileZoneTexDecodeLevel, GlideProfileCounterTexelBytes,
		static_cast<unsigned long long>(cbLevel));
	GlideProfileLeave(GlideProfileZoneTexDecodeLevel);
#endif
	return (cbTexels > 0) ? 1 : 0;
}

static void WriteMemoryRun(Voodoo2Tmu& tmu, size_t tStart, const FxU8* pbSource, size_t cbRun)
{
	const size_t cbMemory = tmu.rgMemory.size();
	FxU8* pbMemory = tmu.rgMemory.data();
	if (cbMemory == 0 || cbRun == 0)
		return;

	const size_t tRun = tStart % cbMemory;
	if (cbRun <= cbMemory && tRun + cbRun <= cbMemory) {
		memcpy(pbMemory + tRun, pbSource, cbRun);
		return;
	}
	if (cbRun <= cbMemory) {
		const size_t cbFirst = cbMemory - tRun;
		memcpy(pbMemory + tRun, pbSource, cbFirst);
		memcpy(pbMemory, pbSource + cbFirst, cbRun - cbFirst);
		return;
	}
	for (size_t i = 0; i < cbRun; i++)
		pbMemory[(tRun + i) % cbMemory] = pbSource[i];
}

void Voodoo2Board::CopyLevelIntoMemory(int iUnit, FxU32 dwAddress, int iWidth, int iHeight, int iFormat,
	const void* pvData, int iMaxTexels)
{
	if (pvData == nullptr)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (tmu.rgMemory.empty())
		return;

	const int iBytes = Voodoo2FormatBytes(iFormat);
	const FxU8* pbSource = static_cast<const FxU8*>(pvData);

	size_t cbData = static_cast<size_t>(iWidth) * static_cast<size_t>(iHeight) * static_cast<size_t>(iBytes);
	size_t cbMax = static_cast<size_t>((iMaxTexels > 0) ? iMaxTexels : iWidth * iHeight) * static_cast<size_t>(iBytes);
	if (cbData > cbMax)
		cbData = cbMax;

	WriteMemoryRun(tmu, static_cast<size_t>(dwAddress), pbSource, cbData);

	if (cbData > 0)
		InvalidateChainLevels(iUnit, dwAddress, dwAddress + static_cast<FxU32>(cbData - 1));
}

int Voodoo2Board::CreateChainTexture(int iUnit, int iChain)
{
	if (device == nullptr || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return 0;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return 0;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	if (chain.pTexture != nullptr)
		return 1;

	int iWidth = 0;
	int iHeight = 0;
	Voodoo2MipMapHostWH(chain.iAspectRatio, chain.iLargeLod, &iWidth, &iHeight);
	if (iWidth <= 0 || iHeight <= 0)
		return 0;

	int iMipCount = chain.iSmallLod - chain.iLargeLod + 1;
	if (iMipCount < 1)
		iMipCount = 1;
	if (iMipCount > Voodoo2Tmu::ciLevelCount)
		iMipCount = Voodoo2Tmu::ciLevelCount;

	D3D11_TEXTURE2D_DESC td;
	memset(&td, 0, sizeof(td));
	td.Width = static_cast<UINT>(iWidth);
	td.Height = static_cast<UINT>(iHeight);
	td.MipLevels = static_cast<UINT>(iMipCount);
	td.ArraySize = 1;
	td.SampleDesc.Count = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &chain.pTexture))) {
#if defined(_DEBUG)
		if (Voodoo2Debug())
			fprintf(stderr, "  unit %d: the texture of chain %d, %dx%d of %d levels, would not build\n",
				iUnit, iChain, iWidth, iHeight, iMipCount);
#endif
		if (chain.pTexture) {
			chain.pTexture->Release();
			chain.pTexture = nullptr;
		}
		return 0;
	}

	chain.iMipCount = iMipCount;

	D3D11_SHADER_RESOURCE_VIEW_DESC vd;
	memset(&vd, 0, sizeof(vd));
	vd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	vd.Texture2D.MostDetailedMip = 0;
	vd.Texture2D.MipLevels = iMipCount;
	if (FAILED(device->CreateShaderResourceView(chain.pTexture, &vd, &chain.pView))) {
#if defined(_DEBUG)
		if (Voodoo2Debug())
			fprintf(stderr, "  unit %d: the shader resource view of the texture of chain %d would not build\n",
				iUnit, iChain);
#endif
		chain.pTexture->Release();
		chain.pTexture = nullptr;
		chain.iMipCount = 0;
		chain.iTextureLargeLod = -1;
		return 0;
	}

	chain.iTextureLargeLod = chain.iLargeLod;
	chain.iTextureAspectRatio = chain.iAspectRatio;

	for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		chain.fUploadedLevel[iLevel] = 0;
	}

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "  unit %d: chain %d takes a texture of %dx%d of %d levels\n", iUnit, iChain,
			iWidth, iHeight, iMipCount);
#endif

	return 1;
}

void Voodoo2Board::ReleaseChainTexture(Voodoo2Tmu::Chain* ptrChain) const
{
	if (ptrChain == nullptr)
		return;
	if (ptrChain->pView) {
		ptrChain->pView->Release();
		ptrChain->pView = nullptr;
	}
	if (ptrChain->pTexture) {
		ptrChain->pTexture->Release();
		ptrChain->pTexture = nullptr;
	}
	ptrChain->iMipCount = 0;
	ptrChain->iTextureLargeLod = -1;
	ptrChain->iTextureAspectRatio = -1;

	for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		ptrChain->fUploadedLevel[iLevel] = 0;
	}
}

void Voodoo2Board::ClearChains(int iUnit)
{
	if (iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	for (size_t iChain = 0; iChain < tmu.rgChains.size(); iChain++)
		ReleaseChainTexture(&tmu.rgChains[iChain]);
	tmu.rgChains.clear();
	tmu.mapChainByAddress.clear();

	for (int range = 0; range < 4; range++)
		tmu.rgRangeChain[range] = -1;
}

int Voodoo2Board::EnsureLevelStaging(int iWidth, int iHeight)
{
	if (device == nullptr || iWidth <= 0 || iHeight <= 0)
		return 0;
	if (pLevelStaging != nullptr && iStagingWidth == iWidth && iStagingHeight == iHeight)
		return 1;

	if (pLevelStaging) {
		pLevelStaging->Release();
		pLevelStaging = nullptr;
	}

	D3D11_TEXTURE2D_DESC td;
	memset(&td, 0, sizeof(td));
	td.Width = static_cast<UINT>(iWidth);
	td.Height = static_cast<UINT>(iHeight);
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.SampleDesc.Count = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.Usage = D3D11_USAGE_STAGING;
	td.BindFlags = 0;
	td.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
	if (FAILED(device->CreateTexture2D(&td, nullptr, &pLevelStaging))) {
		iStagingWidth = 0;
		iStagingHeight = 0;
#if defined(_DEBUG)
		if (Voodoo2Debug())
			fprintf(stderr, "  the level staging surface of %dx%d would not build\n", iWidth, iHeight);
#endif
		return 0;
	}

	iStagingWidth = iWidth;
	iStagingHeight = iHeight;
	return 1;
}

int Voodoo2Board::CreateNoTexture(void)
{
	if (device == nullptr)
		return 0;

	const FxU8 rgbBlack[4] = { 0, 0, 0, 255 };
	D3D11_SUBRESOURCE_DATA sd;
	memset(&sd, 0, sizeof(sd));
	sd.pSysMem = rgbBlack;
	sd.SysMemPitch = 4;

	D3D11_TEXTURE2D_DESC td;
	memset(&td, 0, sizeof(td));
	td.Width = 1;
	td.Height = 1;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.SampleDesc.Count = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if (FAILED(device->CreateTexture2D(&td, &sd, &pNoTexture)))
		return 0;

	D3D11_SHADER_RESOURCE_VIEW_DESC vd;
	memset(&vd, 0, sizeof(vd));
	vd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	vd.Texture2D.MostDetailedMip = 0;
	vd.Texture2D.MipLevels = 1;
	if (FAILED(device->CreateShaderResourceView(pNoTexture, &vd, &pNoTextureView))) {
		pNoTexture->Release();
		pNoTexture = nullptr;
		return 0;
	}

	return 1;
}

void Voodoo2Board::InvalidateChainLevels(int iUnit, FxU32 dwFirst, FxU32 dwLast)
{
	if (!IsOpen() || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexInvalidateLevels);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];

	for (size_t iChain = 0; iChain < tmu.rgChains.size(); iChain++) {
		Voodoo2Tmu::Chain& chain = tmu.rgChains[iChain];
		for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
			if (!chain.fLevelUsed[iLevel])
				continue;
			if (chain.rgLevelWidth[iLevel] <= 0 || chain.rgLevelHeight[iLevel] <= 0)
				continue;
			FxU32 dwLevelFirst = chain.dwLevelAddress[iLevel];
			FxU32 dwLevelLast = dwLevelFirst
				+ static_cast<FxU32>(chain.rgLevelWidth[iLevel]) * static_cast<FxU32>(chain.rgLevelHeight[iLevel])
				* static_cast<FxU32>(Voodoo2FormatBytes(chain.iLevelFormat[iLevel])) - 1;
			if (dwFirst > dwLevelLast || dwLast < dwLevelFirst)
				continue;
			chain.fLevelUsed[iLevel] = 0;
#if defined(PERFORMANCE_TEST)
			GlideProfileCount(GlideProfileZoneTexInvalidateLevels,
				GlideProfileCounterLevelInvalidates, 1ULL);
#endif
		}
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexInvalidateLevels);
#endif
}

void Voodoo2Board::UploadChainLevels(int iUnit, int iChain)
{
	if (!IsOpen())
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexUploadLevels);
#endif

	if (EnsureChainTexture(iUnit, iChain) == 0) {
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneTexUploadLevels);
#endif
		return;
	}

	int fAnyDirty = 0;
	for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		fAnyDirty |= chain.fLevelDirty[iLevel];
	}
	if (fAnyDirty == 0) {
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneTexUploadLevels);
#endif
		return;
	}

	UnbindPipeline();

	D3D11_MAPPED_SUBRESOURCE ms;

	for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		if (!chain.fLevelDirty[iLevel])
			continue;
		chain.fLevelDirty[iLevel] = 0;

		const int w = chain.rgLevelWidth[iLevel];
		const int h = chain.rgLevelHeight[iLevel];
		if (w <= 0 || h <= 0)
			continue;

		int iMip = iLevel - chain.iLargeLod;
		if (iMip < 0 || iMip >= chain.iMipCount)
			continue;

		if (chain.fUploadedLevel[iLevel] != 0 && chain.qwUploadedHash[iLevel] == chain.qwDecodedHash[iLevel]) {
#if defined(PERFORMANCE_TEST)
			GlideProfileCount(GlideProfileZoneTexUploadLevels, GlideProfileCounterUploadHashSame, 1ULL);
#endif
			continue;
		}

		if (EnsureLevelStaging(w, h) == 0)
			continue;

		HRESULT hrMap = context->Map(pLevelStaging, 0, D3D11_MAP_WRITE, 0, &ms);
		if (FAILED(hrMap)) {
#if defined(_DEBUG)
			if (Voodoo2Debug())
				fprintf(stderr, "  upload unit %d chain %d level %d: the staging map failed 0x%08x\n",
					iUnit, iChain, iLevel, (unsigned) hrMap);
#endif
			continue;
		}
		const FxU8* pbDecoded = chain.rgDecoded[iLevel].data();
		const size_t cbLevelBytes = chain.rgDecoded[iLevel].size();
		FxU8* pbRow = static_cast<FxU8*>(ms.pData);
		for (int iRow = 0; iRow < h; iRow++)
			memcpy(pbRow + static_cast<size_t>(iRow) * ms.RowPitch, pbDecoded + static_cast<size_t>(iRow) * static_cast<size_t>(w) * 4,
				static_cast<size_t>(w) * 4);
		context->Unmap(pLevelStaging, 0);

		context->CopySubresourceRegion(chain.pTexture, static_cast<UINT>(iMip), 0, 0, 0, pLevelStaging, 0,
			nullptr);

		chain.fUploadedLevel[iLevel] = 1;
		chain.qwUploadedHash[iLevel] = chain.qwDecodedHash[iLevel];

#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexUploadLevels, GlideProfileCounterLevelsUploaded, 1ULL);
		GlideProfileCount(GlideProfileZoneTexUploadLevels, GlideProfileCounterTexelBytes,
			static_cast<unsigned long long>(cbLevelBytes));
#endif

		D3D11_TEXTURE2D_DESC td;
		chain.pTexture->GetDesc(&td);
		UINT uWidth = (td.Width >> iMip) ? (td.Width >> iMip) : 1;
		UINT uHeight = (td.Height >> iMip) ? (td.Height >> iMip) : 1;
#if defined(_DEBUG)
		unsigned long ulSum = 0;
		for (size_t i = 0; i + 2 < cbLevelBytes; i += 4)
			ulSum += (unsigned long) ((unsigned int) pbDecoded[i] + (unsigned int) pbDecoded[i + 1]
				+ (unsigned int) pbDecoded[i + 2]);
		if (Voodoo2StateLog() && (ulSum == 0 || (UINT) w != uWidth || (UINT) h != uHeight
			|| iMip >= (int) td.MipLevels)) {
			Voodoo2Log("  uploadbad unit %d chain %d level %d mip %d %dx%d dst %ux%u mips %u "
				"top %ux%u sum %lu texel(0,0)=%d,%d,%d,%d\n",
				iUnit, iChain, iLevel, iMip, w, h, uWidth, uHeight, td.MipLevels, td.Width, td.Height,
				ulSum, (int) pbDecoded[0], (int) pbDecoded[1], (int) pbDecoded[2], (int) pbDecoded[3]);
		}
#endif
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexUploadLevels);
#endif
}

int Voodoo2Board::ReadChainLevel(int iUnit, int iChain, int iLevel, FxU8* pbImage, int iImageBytes,
	int* pw, int* ph)
{
	if (!IsOpen() || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return 0;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return 0;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	if (iLevel < 0 || iLevel >= Voodoo2Tmu::ciLevelCount)
		return 0;

	const int w = chain.rgLevelWidth[iLevel];
	const int h = chain.rgLevelHeight[iLevel];
	if (w <= 0 || h <= 0)
		return 0;
	if (pbImage == nullptr || iImageBytes < w * h * 4)
		return 0;

	for (int iLevelFresh = 0; iLevelFresh < Voodoo2Tmu::ciLevelCount; iLevelFresh++) {
		if (chain.rgLevelWidth[iLevelFresh] <= 0 || chain.rgLevelHeight[iLevelFresh] <= 0)
			continue;
		DecodeLevel(iUnit, iChain, iLevelFresh);
	}

	UploadChainLevels(iUnit, iChain);

	int iMip = iLevel - chain.iLargeLod;
	if (chain.pTexture == nullptr || iMip < 0 || iMip >= chain.iMipCount)
		return 0;
	if (EnsureLevelStaging(w, h) == 0)
		return 0;

	UnbindPipeline();
	context->CopySubresourceRegion(pLevelStaging, 0, 0, 0, 0, chain.pTexture, static_cast<UINT>(iMip), nullptr);

	D3D11_MAPPED_SUBRESOURCE ms;
	HRESULT hr = context->Map(pLevelStaging, 0, D3D11_MAP_READ, 0, &ms);
	if (FAILED(hr)) {
#if defined(_DEBUG)
		if (Voodoo2Debug())
			fprintf(stderr, "  readback unit %d chain %d level %d: the staging map failed 0x%08x\n",
				iUnit, iChain, iLevel, (unsigned) hr);
#endif
		return 0;
	}

	for (int iRow = 0; iRow < h; iRow++)
		memcpy(pbImage + static_cast<size_t>(iRow) * static_cast<size_t>(w) * 4,
			static_cast<const FxU8*>(ms.pData) + static_cast<size_t>(iRow) * ms.RowPitch, static_cast<size_t>(w) * 4);
	context->Unmap(pLevelStaging, 0);

	if (pw)
		*pw = w;
	if (ph)
		*ph = h;

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "  readback unit %d chain %d level %d mip %d %dx%d texel(0,0)=%d,%d,%d,%d\n",
			iUnit, iChain, iLevel, iMip, w, h, (int) pbImage[0], (int) pbImage[1], (int) pbImage[2],
			(int) pbImage[3]);
#endif

	return 1;
}

static void SetLevelRecord(Voodoo2Tmu::Chain& chain, int iLevel, FxU32 dwLevelAddress)
{
	if (iLevel < 0 || iLevel >= Voodoo2Tmu::ciLevelCount)
		return;

	chain.rgLevelWidth[iLevel] = 0;
	chain.rgLevelHeight[iLevel] = 0;
	Voodoo2MipMapHostWH(chain.iAspectRatio, iLevel, &chain.rgLevelWidth[iLevel], &chain.rgLevelHeight[iLevel]);
	chain.iLevelFormat[iLevel] = chain.iFormat;
	chain.dwLevelAddress[iLevel] = dwLevelAddress;
	chain.fLevelUsed[iLevel] = 0;
	chain.fLevelDirty[iLevel] = 0;
}

int Voodoo2Board::EnsureChainTexture(int iUnit, int iChain)
{
	if (device == nullptr || iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return 0;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return 0;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	int iMipCount = chain.iSmallLod - chain.iLargeLod + 1;
	if (iMipCount < 1)
		iMipCount = 1;
	if (iMipCount > Voodoo2Tmu::ciLevelCount)
		iMipCount = Voodoo2Tmu::ciLevelCount;

	if (chain.pTexture != nullptr && chain.iTextureLargeLod == chain.iLargeLod
		&& chain.iTextureAspectRatio == chain.iAspectRatio && chain.iMipCount == iMipCount)
		return 1;

	if (chain.pTexture == nullptr)
		return CreateChainTexture(iUnit, iChain);

	ReleaseChainTexture(&chain);
#if defined(PERFORMANCE_TEST)
	GlideProfileCount(GlideProfileZoneTexCreateChain, GlideProfileCounterChainRebuild, 1ULL);
#endif
	if (CreateChainTexture(iUnit, iChain) == 0)
		return 0;

	const int iStep = (chain.dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;
	for (int iLevel = chain.iLargeLod; iLevel <= chain.iSmallLod
		&& iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		if (((iLevel - chain.iLargeLod) % iStep) != 0)
			continue;

		FxU32 dwLevel = Voodoo2TexLevelAddress(chain.dwStartAddress, iLevel, chain.iLargeLod,
			chain.iAspectRatio, chain.iFormat, chain.dwEvenOdd);
		int w = 0;
		int h = 0;
		Voodoo2MipMapHostWH(chain.iAspectRatio, iLevel, &w, &h);
		if (chain.fLevelUsed[iLevel] != 0 && chain.dwLevelAddress[iLevel] == dwLevel
			&& chain.iLevelFormat[iLevel] == chain.iFormat
			&& chain.rgLevelWidth[iLevel] == w && chain.rgLevelHeight[iLevel] == h) {
			chain.fLevelDirty[iLevel] = 1;
			continue;
		}

		SetLevelRecord(chain, iLevel, dwLevel);
#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexRegisterChain, GlideProfileCounterRegisterDecodes, 1ULL);
#endif
		DecodeLevel(iUnit, iChain, iLevel);
	}

	return 1;
}

int Voodoo2Board::RegisterChain(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, int iLargeLod,
	int iSmallLod, int iAspectRatio, int iFormat, int iBaseRange)
{
	Voodoo2Tmu& tmu = rgTmu[iUnit];

	int iChain = FindChain(iUnit, dwStartAddress);
	if (iChain < 0) {
		Voodoo2Tmu::Chain chain;
		chain.dwStartAddress = dwStartAddress;
		chain.dwEvenOdd = dwEvenOdd;
		chain.iLargeLod = iLargeLod;
		chain.iSmallLod = iSmallLod;
		chain.iAspectRatio = iAspectRatio;
		chain.iFormat = iFormat;
		chain.iBaseRange = iBaseRange;
		tmu.rgChains.push_back(chain);
		iChain = static_cast<int>(tmu.rgChains.size()) - 1;
		tmu.mapChainByAddress.insert(std::make_pair(dwStartAddress, iChain));
		if (CreateChainTexture(iUnit, iChain) == 0)
		{
#if defined(_DEBUG)
			if (Voodoo2Debug())
			{
				fprintf(stderr, "  unit %d: chain %d gets no texture\n", iUnit, iChain);
			}
#endif
		}
	}
	else {
		Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
		chain.dwEvenOdd = dwEvenOdd;
		chain.iLargeLod = iLargeLod;
		chain.iSmallLod = iSmallLod;
		chain.iAspectRatio = iAspectRatio;
		chain.iFormat = iFormat;
		if (iBaseRange >= 0)
			chain.iBaseRange = iBaseRange;
	}
	return iChain;
}

void Voodoo2Board::ProgramLodSet(int iUnit, int iChain)
{
	if (iUnit < 0 || iUnit >= GLIDE_NUM_TMU)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	int iRange = ChainRangeOf(chain);
	int iStep = (chain.dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexCreateChain);
	const int fChainReady = (EnsureChainTexture(iUnit, iChain) != 0);
	GlideProfileLeave(GlideProfileZoneTexCreateChain);
	if (fChainReady == 0) {
#else
	if (EnsureChainTexture(iUnit, iChain) == 0) {
#endif
		tmu.rgRangeChain[iRange] = iChain;
		return;
	}

	FxU32 dwPresent = 0;
	for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
		if (iLevel < chain.iLargeLod || iLevel > chain.iSmallLod
			|| ((iLevel - chain.iLargeLod) % iStep) != 0)
			continue;

		FxU32 dwLevel = Voodoo2TexLevelAddress(chain.dwStartAddress, iLevel, chain.iLargeLod,
			chain.iAspectRatio, chain.iFormat, chain.dwEvenOdd);
		const int fNeverUsed = (chain.fLevelUsed[iLevel] == 0) ? 1 : 0;
		const int fRegionMoved = (chain.dwLevelAddress[iLevel] != dwLevel) ? 1 : 0;
		const int fFormatChanged = (chain.iLevelFormat[iLevel] != chain.iFormat) ? 1 : 0;
		if (fNeverUsed != 0 || fRegionMoved != 0 || fFormatChanged != 0) {
#if defined(PERFORMANCE_TEST)
			GlideProfileCount(GlideProfileZoneTexSource,
				(fNeverUsed != 0) ? GlideProfileCounterDecodeNeverUsed
					: ((fRegionMoved != 0) ? GlideProfileCounterDecodeRegionMoved
						: GlideProfileCounterDecodeFormatChanged), 1ULL);
#endif
			SetLevelRecord(chain, iLevel, dwLevel);
			if (DecodeLevel(iUnit, iChain, iLevel) == 0)
				continue;
		}
		dwPresent |= static_cast<FxU32>(1) << iLevel;
	}

	tmu.rgRangeChain[iRange] = iChain;

#if defined(_DEBUG)
	if (Voodoo2StateLog())
		Voodoo2Log("  lodset unit %d chain %d start 0x%08x range %d levels %d..%d mask 0x%x mips %d present 0x%x\n",
			iUnit, iChain, (unsigned) chain.dwStartAddress, iRange, chain.iLargeLod, chain.iSmallLod,
			(unsigned) chain.dwEvenOdd, chain.iMipCount, (unsigned) dwPresent);
#endif

	UploadChainLevels(iUnit, iChain);
}

void Voodoo2Board::TextureDownloadMipMap(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo* ptrInfo)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexDownloadMipMap);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	int iLargeLod = ptrInfo->largeLod;
	int iSmallLod = ptrInfo->smallLod;
	int iAspect = ptrInfo->aspectRatio;
	int iFormat = ptrInfo->format;

	int iChain = RegisterChain(iUnit, dwStartAddress, dwEvenOdd, iLargeLod, iSmallLod, iAspect, iFormat, -1);
	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "  download unit %d start 0x%08x chain %d range %d levels %d..%d memory %u\n",
			iUnit, (unsigned) dwStartAddress, iChain, ChainRangeOf(chain), iLargeLod, iSmallLod,
			(unsigned) tmu.rgMemory.size());
#endif

	const FxU8* pbSource = static_cast<const FxU8*>(ptrInfo->data);
	if (pbSource == nullptr) {
		ProgramLodSet(iUnit, iChain);
#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneTexDownloadMipMap);
#endif
		return;
	}

	int iStep = (dwEvenOdd == GR_MIPMAPLEVELMASK_BOTH) ? 1 : 2;
	FxU32 dwOffset = 0;
	for (int iLevel = iLargeLod; iLevel <= iSmallLod; iLevel += iStep) {
		int w, h;
		Voodoo2MipMapHostWH(iAspect, iLevel, &w, &h);
		FxU32 dwSize = rglMipMapSize[AspectRow(iAspect)][iLevel];
		const FxU8* pbLevel = pbSource + dwOffset;
		FxU32 dwLevel = Voodoo2TexLevelAddress(dwStartAddress, iLevel, iLargeLod, iAspect, iFormat, dwEvenOdd);
		CopyLevelIntoMemory(iUnit, dwLevel, w, h, iFormat, pbLevel, static_cast<int>(dwSize));

		const FxU32 dwWrittenTexels = (static_cast<FxU32>(w) * static_cast<FxU32>(h) < dwSize)
			? (static_cast<FxU32>(w) * static_cast<FxU32>(h)) : dwSize;
		InvalidateChainLevels(iUnit, dwLevel, dwLevel
			+ dwWrittenTexels * static_cast<FxU32>(Voodoo2FormatBytes(iFormat)) - 1);

		SetLevelRecord(chain, iLevel, dwLevel);
#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexDownloadMipMap, GlideProfileCounterMipMapDecodes, 1ULL);
#endif
		DecodeLevel(iUnit, iChain, iLevel);
		dwOffset += dwSize * static_cast<FxU32>(Voodoo2FormatBytes(iFormat));
	}

	ProgramLodSet(iUnit, iChain);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexDownloadMipMap);
#endif
}

void Voodoo2Board::TextureDownloadMipMapLevel(int iUnit, FxU32 dwStartAddress, int iThisLod, int iLargeLod,
	int iAspectRatio, int iFormat, FxU32 dwEvenOdd, const void* pvData, int iFirstRow, int iLastRow)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU || pvData == nullptr)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];

	int iChain = RegisterChain(iUnit, dwStartAddress, dwEvenOdd, iLargeLod, iThisLod, iAspectRatio, iFormat, -1);
	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];
	if (iThisLod > chain.iSmallLod)
		chain.iSmallLod = iThisLod;
	if (iLargeLod < chain.iLargeLod)
		chain.iLargeLod = iLargeLod;

	if (!(dwEvenOdd & ((iThisLod & 0x1) != 0 ? GR_MIPMAPLEVELMASK_ODD : GR_MIPMAPLEVELMASK_EVEN))) {
		ProgramLodSet(iUnit, iChain);
		return;
	}

	int w, h;
	Voodoo2MipMapHostWH(iAspectRatio, iThisLod, &w, &h);
	if (iLastRow >= h)
		iLastRow = h - 1;
	if (iFirstRow < 0)
		iFirstRow = 0;

	FxU32 dwLevel = Voodoo2TexLevelAddress(dwStartAddress, iThisLod, iLargeLod, iAspectRatio, iFormat, dwEvenOdd);
	const FxU8* pbSource = static_cast<const FxU8*>(pvData) + static_cast<size_t>(iFirstRow) * static_cast<size_t>(w) * static_cast<size_t>(Voodoo2FormatBytes(iFormat));

	FxU32 dwRowStride = static_cast<FxU32>(w) * static_cast<FxU32>(Voodoo2FormatBytes(iFormat));
	if (iLastRow >= iFirstRow) {
		const size_t cbRows = static_cast<size_t>(iLastRow - iFirstRow + 1) * static_cast<size_t>(dwRowStride);
		WriteMemoryRun(tmu, static_cast<size_t>(dwLevel)
			+ static_cast<size_t>(iFirstRow) * static_cast<size_t>(dwRowStride), pbSource, cbRows);
	}

	InvalidateChainLevels(iUnit, dwLevel, dwLevel + static_cast<FxU32>(w) * static_cast<FxU32>(h)
		* static_cast<FxU32>(Voodoo2FormatBytes(iFormat)) - 1);

	SetLevelRecord(chain, iThisLod, dwLevel);
#if defined(PERFORMANCE_TEST)
	GlideProfileCount(GlideProfileZoneTexDownloadMipMap, GlideProfileCounterLevelDownloadDecodes, 1ULL);
#endif
	DecodeLevel(iUnit, iChain, iThisLod);

	ProgramLodSet(iUnit, iChain);
}

void Voodoo2Board::TextureRegisterChain(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, int iLargeLod,
	int iSmallLod, int iAspectRatio, int iFormat, int iBaseRange)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU)
		return;

	int iChain = RegisterChain(iUnit, dwStartAddress, dwEvenOdd, iLargeLod, iSmallLod, iAspectRatio,
		iFormat, iBaseRange);
	ProgramLodSet(iUnit, iChain);
}

void Voodoo2Board::TextureSource(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo* ptrInfo,
	int iNccTable)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU || ptrInfo == nullptr)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexSource);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	int iNcc = (iNccTable & 1) ? 1 : 0;
	int fNccChanged = (tmu.iNccSelect != iNcc);
	tmu.iNccSelect = iNcc;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexRegisterChain);
#endif
	int iChain = RegisterChain(iUnit, dwStartAddress, dwEvenOdd, ptrInfo->largeLod, ptrInfo->smallLod,
		ptrInfo->aspectRatio, ptrInfo->format, -1);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexRegisterChain);
#endif
	if (fNccChanged)
		RefreshDecodedLevels(iUnit);
	ProgramLodSet(iUnit, iChain);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexSource);
#endif
}

void Voodoo2Board::TableDownload(int iUnit, int iTableKind, const void* pvTable, int iFirst, int iLast)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU || pvTable == nullptr)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexTableDownload);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];

	const GuNccTable tNccBefore = tmu.tNcc[(iTableKind == GR_TEXTABLE_NCC1) ? 1 : 0];
	const GuTexPalette tPaletteBefore = tmu.tPalette;
	const int iSelectBefore = tmu.iNccSelect;

	if (iTableKind == GR_TEXTABLE_PALETTE) {
		const FxU32* pwData = static_cast<const FxU32*>(pvTable);
		for (int i = iFirst; i <= iLast && i < 256; i++)
			tmu.tPalette.data[i] = pwData[i];
	}
	else {
		int iTable = (iTableKind == GR_TEXTABLE_NCC1) ? 1 : 0;
		const FxU8* pbData = static_cast<const FxU8*>(pvTable);
		FxU8* pbTable = (FxU8*) &tmu.tNcc[iTable];
		const int iTableBytes = static_cast<int>(sizeof(GuNccTable)) / 12;
		for (int i = iFirst; i <= iLast; i++) {
			int iEntry = i % 12;
			memcpy(pbTable + static_cast<size_t>(iEntry) * static_cast<size_t>(iTableBytes),
				pbData + static_cast<size_t>(i) * static_cast<size_t>(iTableBytes), (size_t) iTableBytes);
		}
		if (iLast >= 11)
			tmu.tNcc[iTable].packed_data[11] = static_cast<FxU32>(iTable);
		if (iFirst == 0 && iLast >= 11)
			tmu.iNccSelect = iTable;
	}

	unsigned long long qwPaletteChanged[4] = { 0, 0, 0, 0 };
	unsigned int dwNccChanged = 0;
	int iNccChangedTable = -1;

	const int iChangedTable = (iTableKind == GR_TEXTABLE_NCC1) ? 1 : 0;
	if (iTableKind == GR_TEXTABLE_PALETTE) {
		for (int i = 0; i < 256; i++) {
			if (tPaletteBefore.data[i] != tmu.tPalette.data[i]) {
				qwPaletteChanged[i >> 6] |= (1ULL << (i & 63));
			}
		}
	}
	else {
		const GuNccTable& tNccAfter = tmu.tNcc[iChangedTable];
		for (int i = 0; i < 16; i++) {
			if (tNccBefore.yRGB[i] != tNccAfter.yRGB[i]) {
				dwNccChanged |= (1u << i);
			}
		}
		for (int iRow = 0; iRow < 4; iRow++) {
			for (int iChannel = 0; iChannel < 3; iChannel++) {
				if (tNccBefore.iRGB[iRow][iChannel] != tNccAfter.iRGB[iRow][iChannel]) {
					dwNccChanged |= (1u << (16 + iRow));
				}
				if (tNccBefore.qRGB[iRow][iChannel] != tNccAfter.qRGB[iRow][iChannel]) {
					dwNccChanged |= (1u << (20 + iRow));
				}
			}
		}
		if (dwNccChanged != 0)
			iNccChangedTable = iChangedTable;
	}

	const unsigned long long qwPaletteChangedAny = qwPaletteChanged[0] | qwPaletteChanged[1]
		| qwPaletteChanged[2] | qwPaletteChanged[3];
	const int fTableChanged = (tmu.iNccSelect != iSelectBefore)
		|| (qwPaletteChangedAny != 0)
		|| (dwNccChanged != 0)
		|| ((iTableKind == GR_TEXTABLE_PALETTE)
			? (memcmp(&tPaletteBefore, &tmu.tPalette, sizeof(GuTexPalette)) != 0)
			: (memcmp(&tNccBefore, &tmu.tNcc[iChangedTable], sizeof(GuNccTable)) != 0));

	tmu.qwPaletteChanged[0] = qwPaletteChanged[0];
	tmu.qwPaletteChanged[1] = qwPaletteChanged[1];
	tmu.qwPaletteChanged[2] = qwPaletteChanged[2];
	tmu.qwPaletteChanged[3] = qwPaletteChanged[3];
	tmu.dwNccChanged = dwNccChanged;
	tmu.iNccChangedTable = iNccChangedTable;

	if (qwPaletteChangedAny != 0)
		RebuildPaletteColorTable(iUnit);
	if (dwNccChanged != 0)
		RebuildNccColorTable(iUnit, iChangedTable);
#if defined(PERFORMANCE_TEST)
	GlideProfileCount(GlideProfileZoneTexTableDownload,
		(fTableChanged != 0) ? GlideProfileCounterTableRefreshed : GlideProfileCounterTableRefreshSkipped,
		1ULL);
	unsigned long long qwChangedEntries = 0;
	unsigned long long qwChangedWords = 0;
	for (int iWord = 0; iWord < 4; iWord++) {
		qwChangedWords = qwPaletteChanged[iWord];
		while (qwChangedWords != 0) {
			qwChangedEntries++;
			qwChangedWords &= (qwChangedWords - 1ULL);
		}
	}
	GlideProfileCount(GlideProfileZoneTexTableDownload, GlideProfileCounterTableChangedEntries,
		qwChangedEntries);
	unsigned long long qwChangedRows = dwNccChanged;
	unsigned long long qwRowBits = 0;
	while (qwChangedRows != 0) {
		qwRowBits++;
		qwChangedRows &= (qwChangedRows - 1ULL);
	}
	GlideProfileCount(GlideProfileZoneTexTableDownload, GlideProfileCounterTableChangedRows,
		qwRowBits);
#endif
	if (fTableChanged != 0)
		RefreshDecodedLevels(iUnit);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexTableDownload);
#endif
}

void Voodoo2Board::TmuNccTable(int iUnit, int iTable)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexNccTable);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (tmu.iNccSelect == ((iTable & 1) ? 1 : 0)) {
#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexNccTable, GlideProfileCounterSelectSame, 1ULL);
		GlideProfileLeave(GlideProfileZoneTexNccTable);
#endif
		return;
	}

	tmu.iNccSelect = (iTable & 1) ? 1 : 0;

	RefreshDecodedLevels(iUnit);

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexNccTable);
#endif
}

void Voodoo2Board::RefreshDecodedLevels(int iUnit)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU)
		return;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexRefreshLevels);
#endif

	Voodoo2Tmu& tmu = rgTmu[iUnit];

	int rgChainRead[4];
	for (int range = 0; range < 4; range++)
		rgChainRead[range] = tmu.rgRangeChain[range];

	for (int iChain = 0; iChain < static_cast<int>(tmu.rgChains.size()); iChain++) {
		Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];

		int fRead = 0;
		for (int range = 0; range < 4; range++) {
			if (rgChainRead[range] == iChain)
				fRead = 1;
		}

		for (int iLevel = 0; iLevel < Voodoo2Tmu::ciLevelCount; iLevel++) {
			if (chain.rgLevelWidth[iLevel] <= 0 || chain.rgLevelHeight[iLevel] <= 0)
				continue;
			int iFormat = chain.iLevelFormat[iLevel];
			if (iFormat != GR_TEXFMT_YIQ_422 && iFormat != GR_TEXFMT_AYIQ_8422
				&& iFormat != GR_TEXFMT_P_8 && iFormat != GR_TEXFMT_AP_88)
				continue;
			const int fPalette = (iFormat == GR_TEXFMT_P_8 || iFormat == GR_TEXFMT_AP_88) ? 1 : 0;
			if (chain.fLevelUsed[iLevel] != 0 && chain.fTableBits[iLevel] != 0) {
				int fReached = 0;
				if (fPalette != 0) {
					for (int iWord = 0; iWord < 4; iWord++) {
						fReached |= static_cast<int>(chain.qwPaletteBits[iLevel][iWord]
							& tmu.qwPaletteChanged[iWord]);
					}
				}
				else {
					fReached = (chain.iNccRead[iLevel] == tmu.iNccChangedTable)
						&& ((chain.dwNccBits[iLevel] & tmu.dwNccChanged) != 0);
				}
				const int fTableSwitched = (fPalette == 0 && chain.iNccRead[iLevel] != (tmu.iNccSelect & 1)) ? 1 : 0;
				if (fReached == 0 && fTableSwitched == 0) {
#if defined(PERFORMANCE_TEST)
					GlideProfileCount(GlideProfileZoneTexRefreshLevels, GlideProfileCounterLevelsKept, 1ULL);
#endif
					continue;
				}
			}
			if (fRead == 0) {
#if defined(PERFORMANCE_TEST)
				if (chain.fLevelUsed[iLevel] != 0)
					GlideProfileCount(GlideProfileZoneTexRefreshLevels, GlideProfileCounterLevelsDropped, 1ULL);
#endif
				chain.fLevelUsed[iLevel] = 0;
				continue;
			}
#if defined(PERFORMANCE_TEST)
			GlideProfileCount(GlideProfileZoneTexRefreshLevels, GlideProfileCounterRefreshDecodes, 1ULL);
#endif
			DecodeLevel(iUnit, iChain, iLevel);
		}
	}

	tmu.qwPaletteChanged[0] = 0;
	tmu.qwPaletteChanged[1] = 0;
	tmu.qwPaletteChanged[2] = 0;
	tmu.qwPaletteChanged[3] = 0;
	tmu.dwNccChanged = 0;
	tmu.iNccChangedTable = -1;

	for (int range = 0; range < 4; range++) {
		if (rgChainRead[range] >= 0)
			UploadChainLevels(iUnit, rgChainRead[range]);
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexRefreshLevels);
#endif
}

void Voodoo2Board::RefreshChainLevelsForDraw(int iUnit, int iChain, int iFirstLod, int iLastLod)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (iChain < 0 || iChain >= static_cast<int>(tmu.rgChains.size()))
		return;

	Voodoo2Tmu::Chain& chain = tmu.rgChains[static_cast<size_t>(iChain)];

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneTexRefreshLevels);
#endif

	int fDecoded = 0;
	for (int level = iFirstLod; level <= iLastLod && level < Voodoo2Tmu::ciLevelCount; level++) {
		if (level < chain.iLargeLod || level > chain.iSmallLod)
			continue;
		if (chain.rgLevelWidth[level] <= 0 || chain.rgLevelHeight[level] <= 0)
			continue;
		if (chain.fLevelUsed[level] && chain.pTexture != nullptr)
			continue;
#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexRefreshLevels,
			(chain.pTexture == nullptr) ? GlideProfileCounterDecodeNoTexture
				: GlideProfileCounterDecodeUnused, 1ULL);
#endif
		if (DecodeLevel(iUnit, iChain, level) == 0)
			continue;
		fDecoded = 1;
	}

	if (fDecoded != 0)
		UploadChainLevels(iUnit, iChain);

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneTexRefreshLevels);
#endif
}

void Voodoo2Board::TextureWriteTexels565(int iUnit, FxU32 dwStartAddress, int iLargeLod, int iThisLod,
	int iAspectRatio, int iFormat, FxU32 dwEvenOdd, int iRow, int iColumn, FxU32 dwCount, const FxU16* pwTexels)
{
	if (!IsOpen() || iUnit >= GLIDE_NUM_TMU || pwTexels == nullptr)
		return;

	Voodoo2Tmu& tmu = rgTmu[iUnit];
	if (tmu.rgMemory.empty())
		return;

	FxU32 dwLevel = Voodoo2TexLevelAddress(dwStartAddress, iThisLod, iLargeLod, iAspectRatio, iFormat, dwEvenOdd);
	int w, h;
	Voodoo2MipMapHostWH(iAspectRatio, iThisLod, &w, &h);

	FxU32 dwTarget = dwLevel + (static_cast<FxU32>(iRow) * static_cast<FxU32>(w) + static_cast<FxU32>(iColumn)) * 2;
	WriteMemoryRun(tmu, static_cast<size_t>(dwTarget),
		reinterpret_cast<const FxU8*>(pwTexels), static_cast<size_t>(dwCount) * 2u);

	if (dwCount > 0)
		InvalidateChainLevels(iUnit, dwTarget, dwTarget + dwCount * 2 - 1);

	int iChain = FindChain(iUnit, dwStartAddress);
	if (iChain >= 0) {
		SetLevelRecord(tmu.rgChains[static_cast<size_t>(iChain)], iThisLod, dwLevel);
#if defined(PERFORMANCE_TEST)
		GlideProfileCount(GlideProfileZoneTexInvalidateLevels, GlideProfileCounterWriteDecodes, 1ULL);
#endif
		DecodeLevel(iUnit, iChain, iThisLod);
		UploadChainLevels(iUnit, iChain);
	}
}

static int LfbFormatBytes(int iWriteMode)
{
	switch (iWriteMode) {
		case GR_LFBWRITEMODE_565:
		case GR_LFBWRITEMODE_555:
		case GR_LFBWRITEMODE_1555:
		case GR_LFBWRITEMODE_ZA16:
			return 2;
		case GR_LFBWRITEMODE_888:
		case GR_LFBWRITEMODE_8888:
		case GR_LFBWRITEMODE_565_DEPTH:
		case GR_LFBWRITEMODE_555_DEPTH:
		case GR_LFBWRITEMODE_1555_DEPTH:
			return 4;
	}
	return 0;
}

static void LfbFormatPlanes(int iWriteMode, int* pfColor, int* pfDepth, int* pfAlpha)
{
	*pfColor = 0;
	*pfDepth = 0;
	*pfAlpha = 0;

	switch (iWriteMode) {
		case GR_LFBWRITEMODE_565:
		case GR_LFBWRITEMODE_555:
		case GR_LFBWRITEMODE_1555:
		case GR_LFBWRITEMODE_888:
			*pfColor = 1;
			break;
		case GR_LFBWRITEMODE_8888:
			*pfColor = 1;
			*pfAlpha = 1;
			break;
		case GR_LFBWRITEMODE_565_DEPTH:
		case GR_LFBWRITEMODE_555_DEPTH:
		case GR_LFBWRITEMODE_1555_DEPTH:
			*pfColor = 1;
			*pfDepth = 1;
			break;
		case GR_LFBWRITEMODE_ZA16:
			*pfDepth = 1;
			*pfAlpha = 1;
			break;
	}
}

static void LfbPutPixel(FxU8* pbPixel, int iWriteMode, FxU16 wColor, FxU16 wDepth, FxU8 bAlpha)
{
	int r5 = (wColor >> 11) & 0x1f;
	int g6 = (wColor >> 5) & 0x3f;
	int b5 = wColor & 0x1f;

	switch (iWriteMode) {
		case GR_LFBWRITEMODE_565:
			pbPixel[0] = static_cast<FxU8>(wColor & 0xff);
			pbPixel[1] = static_cast<FxU8>(wColor >> 8);
			break;
		case GR_LFBWRITEMODE_555:
		{
			FxU16 w = static_cast<FxU16>((r5 << 10) | ((g6 >> 1) << 5) | b5);
			pbPixel[0] = static_cast<FxU8>(w & 0xff);
			pbPixel[1] = static_cast<FxU8>(w >> 8);
			break;
		}
		case GR_LFBWRITEMODE_1555:
		{
			FxU16 w = static_cast<FxU16>(((bAlpha & 0x80) ? 0x8000 : 0) | (r5 << 10) | ((g6 >> 1) << 5) | b5);
			pbPixel[0] = static_cast<FxU8>(w & 0xff);
			pbPixel[1] = static_cast<FxU8>(w >> 8);
			break;
		}
		case GR_LFBWRITEMODE_ZA16:
		{
			FxU16 w = static_cast<FxU16>(((FxU16)(bAlpha >> 4) << 12) | (wDepth & 0x0fff));
			pbPixel[0] = static_cast<FxU8>(w & 0xff);
			pbPixel[1] = static_cast<FxU8>(w >> 8);
			break;
		}
		case GR_LFBWRITEMODE_888:
			pbPixel[0] = static_cast<FxU8>(b5 << 3);
			pbPixel[1] = static_cast<FxU8>(g6 << 2);
			pbPixel[2] = static_cast<FxU8>(r5 << 3);
			pbPixel[3] = 0;
			break;
		case GR_LFBWRITEMODE_8888:
			pbPixel[0] = static_cast<FxU8>(b5 << 3);
			pbPixel[1] = static_cast<FxU8>(g6 << 2);
			pbPixel[2] = static_cast<FxU8>(r5 << 3);
			pbPixel[3] = bAlpha;
			break;
		case GR_LFBWRITEMODE_565_DEPTH:
			pbPixel[0] = static_cast<FxU8>(wColor & 0xff);
			pbPixel[1] = static_cast<FxU8>(wColor >> 8);
			pbPixel[2] = static_cast<FxU8>(wDepth & 0xff);
			pbPixel[3] = static_cast<FxU8>(wDepth >> 8);
			break;
		case GR_LFBWRITEMODE_555_DEPTH:
		case GR_LFBWRITEMODE_1555_DEPTH:
		{
			FxU16 w = static_cast<FxU16>(((iWriteMode == GR_LFBWRITEMODE_1555_DEPTH && (bAlpha & 0x80) != 0) ? 0x8000 : 0)
				| (r5 << 10) | ((g6 >> 1) << 5) | b5);
			pbPixel[0] = static_cast<FxU8>(w & 0xff);
			pbPixel[1] = static_cast<FxU8>(w >> 8);
			pbPixel[2] = static_cast<FxU8>(wDepth & 0xff);
			pbPixel[3] = static_cast<FxU8>(wDepth >> 8);
			break;
		}
	}
}

static void LfbGetPixel(const FxU8* pbPixel, int iWriteMode, FxU16* pwColor, FxU16* pwDepth, FxU8* pbAlpha)
{
	FxU16 wLow = static_cast<FxU16>(pbPixel[0] | (pbPixel[1] << 8));

	switch (iWriteMode) {
		case GR_LFBWRITEMODE_565:
			*pwColor = wLow;
			break;
		case GR_LFBWRITEMODE_555:
		{
			int r5 = (wLow >> 10) & 0x1f;
			int g5 = (wLow >> 5) & 0x1f;
			int b5 = wLow & 0x1f;
			*pwColor = static_cast<FxU16>((r5 << 11) | ((FxU16)g5 << 6) | (FxU16)(g5 & 1) << 5 | b5);
			break;
		}
		case GR_LFBWRITEMODE_1555:
		{
			int r5 = (wLow >> 10) & 0x1f;
			int g5 = (wLow >> 5) & 0x1f;
			int b5 = wLow & 0x1f;
			*pwColor = static_cast<FxU16>((r5 << 11) | ((FxU16)g5 << 6) | (FxU16)(g5 & 1) << 5 | b5);
			*pbAlpha = ((wLow & 0x8000) != 0) ? 0xff : 0x00;
			break;
		}
		case GR_LFBWRITEMODE_ZA16:
			*pwDepth = static_cast<FxU16>(wLow & 0x0fff);
			*pbAlpha = static_cast<FxU8>(((wLow >> 12) & 0x0f) * 17);
			break;
		case GR_LFBWRITEMODE_888:
			*pwColor = static_cast<FxU16>((((FxU16)pbPixel[2]) >> 3) << 11 | (((FxU16)pbPixel[1]) >> 2) << 5
				| (((FxU16)pbPixel[0]) >> 3));
			break;
		case GR_LFBWRITEMODE_8888:
			*pwColor = static_cast<FxU16>((((FxU16)pbPixel[2]) >> 3) << 11 | (((FxU16)pbPixel[1]) >> 2) << 5
				| (((FxU16)pbPixel[0]) >> 3));
			*pbAlpha = pbPixel[3];
			break;
		case GR_LFBWRITEMODE_565_DEPTH:
			*pwColor = wLow;
			*pwDepth = static_cast<FxU16>(pbPixel[2] | (pbPixel[3] << 8));
			break;
		case GR_LFBWRITEMODE_555_DEPTH:
		case GR_LFBWRITEMODE_1555_DEPTH:
		{
			int r5 = (wLow >> 10) & 0x1f;
			int g5 = (wLow >> 5) & 0x1f;
			int b5 = wLow & 0x1f;
			*pwColor = static_cast<FxU16>((r5 << 11) | ((FxU16)g5 << 6) | (FxU16)(g5 & 1) << 5 | b5);
			*pwDepth = static_cast<FxU16>(pbPixel[2] | (pbPixel[3] << 8));
			if (iWriteMode == GR_LFBWRITEMODE_1555_DEPTH) {
				*pbAlpha = ((wLow & 0x8000) != 0) ? 0xff : 0x00;
			}
			break;
		}
	}
}

int Voodoo2Board::LfbLock(int iType, int iBuffer, int iWriteMode, int iOrigin, int fPixelPipeline, GrLfbInfo_t* ptrInfo)
{
	if (!IsOpen() || ptrInfo == nullptr)
		return 0;

	int iSlot = iType & 0x0f;
	if (iSlot != GR_LFB_READ_ONLY && iSlot != GR_LFB_WRITE_ONLY)
		return 0;
	if (iBuffer != GR_BUFFER_FRONTBUFFER && iBuffer != GR_BUFFER_BACKBUFFER && iBuffer != GR_BUFFER_AUXBUFFER)
		return 0;
	if (rgLockBuffer[iSlot] != -1)
		return 0;

	if (iWriteMode == GR_LFBWRITEMODE_ANY)
		iWriteMode = (iBuffer == GR_BUFFER_AUXBUFFER) ? GR_LFBWRITEMODE_ZA16 : GR_LFBWRITEMODE_565;
	else if (iSlot == GR_LFB_WRITE_ONLY) {
		if (iBuffer == GR_BUFFER_AUXBUFFER && iWriteMode != GR_LFBWRITEMODE_ZA16)
			return 0;
		if (iBuffer != GR_BUFFER_AUXBUFFER && iWriteMode == GR_LFBWRITEMODE_ZA16)
			return 0;
	}

	const int iBytes = LfbFormatBytes(iWriteMode);
	if (iBytes == 0)
		return 0;

	int iPlane = PlaneOf(iBuffer);
	if (iPlane >= Voodoo2Planes::ciColorBuffers)
		iPlane = Voodoo2Planes::ciColorBuffers - 1;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbLock);
#endif

	PullPlanes(iPlane, 1, 1, 1);

	const int iImageWidth = planes.iImageWidth;
	const int iImageHeight = planes.iImageHeight;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbBuildImage);
#endif
	std::vector<FxU8>& rgLock = rgLockImage[iSlot];
	rgLock.assign(static_cast<size_t>(iImageWidth) * static_cast<size_t>(iImageHeight) * static_cast<size_t>(iBytes), 0);

	const FxU16* pwColor = planes.rgColorImage[iPlane].data();
	const FxU16* pwDepth = planes.rgDepthImage.data();
	const FxU8* pbAlpha = planes.rgAlphaImage[iPlane].data();

	for (int y = 0; y < iImageHeight; y++) {
		int yImage = (iOrigin == GR_ORIGIN_LOWER_LEFT) ? (iImageHeight - 1 - y) : y;
		FxU8* pbRow = rgLock.data() + static_cast<size_t>(y) * static_cast<size_t>(iImageWidth) * static_cast<size_t>(iBytes);
		for (int x = 0; x < iImageWidth; x++) {
			FxU16 wColor = pwColor[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)];
			FxU16 wDepth = pwDepth[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)];
			FxU8 bAlpha = pbAlpha[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)];
			LfbPutPixel(pbRow + static_cast<size_t>(x) * static_cast<size_t>(iBytes), iWriteMode, wColor, wDepth, bAlpha);
		}
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbBuildImage);
#endif

	rgLockBuffer[iSlot] = iBuffer;
	rgLockWriteMode[iSlot] = iWriteMode;
	rgLockOrigin[iSlot] = iOrigin;
	rgLockPixelPipeline[iSlot] = fPixelPipeline ? 1 : 0;

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "lfb lock slot %d buf %d mode %d bytes %d origin %d pipeline %d %dx%d px0=%02x %02x center=%02x %02x\n",
			iSlot, iBuffer, iWriteMode, iBytes, iOrigin, rgLockPixelPipeline[iSlot], iImageWidth, iImageHeight,
			rgLock[0], rgLock[1],
			rgLock[(size_t) (iImageHeight / 2) * (size_t) iImageWidth * (size_t) iBytes],
			rgLock[(size_t) (iImageHeight / 2) * (size_t) iImageWidth * (size_t) iBytes + 1]);
#endif

	ptrInfo->size = sizeof(GrLfbInfo_t);
	ptrInfo->lfbPtr = rgLock.data();
	ptrInfo->strideInBytes = static_cast<FxU32>(iImageWidth) * static_cast<FxU32>(iBytes);
	ptrInfo->writeMode = static_cast<GrLfbWriteMode_t>(iWriteMode);
	ptrInfo->origin = static_cast<GrOriginLocation_t>(iOrigin);

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbLock);
#endif
	return 1;
}

int Voodoo2Board::LfbUnlock(int iType, int iBuffer)
{
	if (!IsOpen())
		return 0;

	int iSlot = iType & 0x0f;
	if (iSlot != GR_LFB_READ_ONLY && iSlot != GR_LFB_WRITE_ONLY)
		return 0;
	if (rgLockBuffer[iSlot] != iBuffer)
		return 0;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbUnlock);
#endif

	if (iSlot == GR_LFB_WRITE_ONLY) {
		int iPlane = PlaneOf(iBuffer);
		if (iPlane >= Voodoo2Planes::ciColorBuffers)
			iPlane = Voodoo2Planes::ciColorBuffers - 1;

		const int iImageWidth = planes.iImageWidth;
		const int iImageHeight = planes.iImageHeight;
		const int iBytes = LfbFormatBytes(rgLockWriteMode[iSlot]);
		int fColor = 0, fDepth = 0, fAlpha = 0;
		LfbFormatPlanes(rgLockWriteMode[iSlot], &fColor, &fDepth, &fAlpha);

		FxU16* pwColor = planes.rgColorImage[iPlane].data();
		FxU16* pwDepth = planes.rgDepthImage.data();
		FxU8* pbAlpha = planes.rgAlphaImage[iPlane].data();

#if defined(PERFORMANCE_TEST)
		GlideProfileEnter(GlideProfileZoneLfbReadImage);
#endif
		const std::vector<FxU8>& rgLock = rgLockImage[iSlot];
		for (int y = 0; y < iImageHeight; y++) {
			int yImage = (rgLockOrigin[iSlot] == GR_ORIGIN_LOWER_LEFT) ? (iImageHeight - 1 - y) : y;
			const FxU8* pbRow = rgLock.data() + static_cast<size_t>(y) * static_cast<size_t>(iImageWidth) * static_cast<size_t>(iBytes);
			for (int x = 0; x < iImageWidth; x++) {
				FxU16 wColor = 0, wDepth = 0;
				FxU8 bAlpha = 0;
				LfbGetPixel(pbRow + static_cast<size_t>(x) * static_cast<size_t>(iBytes), rgLockWriteMode[iSlot], &wColor, &wDepth, &bAlpha);
				if (fColor)
					pwColor[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)] = wColor;
				if (fDepth)
					pwDepth[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)] = wDepth;
				if (fAlpha)
					pbAlpha[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(x)] = bAlpha;
			}
		}

#if defined(PERFORMANCE_TEST)
		GlideProfileLeave(GlideProfileZoneLfbReadImage);
#endif

		PushPlanes(iPlane, fColor, fDepth, fAlpha);
	}

	rgLockBuffer[iSlot] = -1;
	rgLockPixelPipeline[iSlot] = 0;
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbUnlock);
#endif
	return 1;
}

int Voodoo2Board::LfbWriteRegion(GlideSst& sst, int iBuffer, FxU32 dwX, FxU32 dwY, int iFormat,
	FxU32 dwWidth, FxU32 dwHeight, FxI32 iStride, const void* pvData)
{
	if (!IsOpen() || pvData == nullptr)
		return 0;
	if (iFormat == GR_LFB_SRC_FMT_RLE16)
		return 0;

	int iPlane = PlaneOf(iBuffer);
	if (iPlane >= Voodoo2Planes::ciColorBuffers)
		iPlane = Voodoo2Planes::ciColorBuffers - 1;

	const int iBytes = LfbFormatBytes(iFormat);
	if (iBytes == 0)
		return 0;

	const int iImageWidth = planes.iImageWidth;
	const int iImageHeight = planes.iImageHeight;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbWriteRegion);
#endif

	PullPlanes(iPlane, 1, 1, 1);

	FxU16* pwColor = planes.rgColorImage[iPlane].data();
	FxU16* pwDepth = planes.rgDepthImage.data();
	FxU8* pbAlpha = planes.rgAlphaImage[iPlane].data();

	const FxU8* pbSource = static_cast<const FxU8*>(pvData);

	for (FxU32 row = 0; row < dwHeight; row++) {
		FxU32 yDraw = dwY + row;
		if (yDraw >= static_cast<FxU32>(iImageHeight))
			break;
		if (sst.iOrigin == GR_ORIGIN_LOWER_LEFT) {
			if (yDraw >= static_cast<FxU32>(iImageHeight))
				break;
		}
		int yImage = (sst.iOrigin == GR_ORIGIN_LOWER_LEFT) ? (iImageHeight - 1 - static_cast<int>(yDraw)) : static_cast<int>(yDraw);

		const FxU8* pbRow = pbSource + static_cast<size_t>(row) * static_cast<size_t>(iStride < 0 ? -iStride : iStride);
		for (FxU32 col = 0; col < dwWidth; col++) {
			FxU32 xDraw = dwX + col;
			if (xDraw >= static_cast<FxU32>(iImageWidth))
				break;
			FxU16 wColor = 0, wDepth = 0;
			FxU8 bAlpha = 0;
			LfbGetPixel(pbRow + static_cast<size_t>(col) * static_cast<size_t>(iBytes), iFormat, &wColor, &wDepth, &bAlpha);
			pwColor[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(xDraw)] = wColor;
			pwDepth[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(xDraw)] = wDepth;
			pbAlpha[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(xDraw)] = bAlpha;
		}
	}

	PushPlanes(iPlane, 1, 1, 1);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbWriteRegion);
#endif
	return 1;
}

int Voodoo2Board::LfbReadRegion(int iBuffer, FxU32 dwX, FxU32 dwY, FxU32 dwWidth, FxU32 dwHeight,
	FxU32 dwStride, void* pvData)
{
	if (!IsOpen() || pvData == nullptr)
		return 0;

	int iPlane = PlaneOf(iBuffer);
	if (iPlane >= Voodoo2Planes::ciColorBuffers)
		iPlane = Voodoo2Planes::ciColorBuffers - 1;

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneLfbReadRegion);
#endif

	PullPlanes(iPlane, 1, 1, 1);

	const int iImageWidth = planes.iImageWidth;
	const int iImageHeight = planes.iImageHeight;
	const int iBytes = LfbFormatBytes(GR_LFBWRITEMODE_565);

	FxU8* pbTarget = static_cast<FxU8*>(pvData);
	const FxU16* pwColor = planes.rgColorImage[iPlane].data();

#if defined(_DEBUG)
	if (Voodoo2Debug())
		fprintf(stderr, "read region buf %d plane %d region %dx%d at (%u,%u) image %dx%d center 0x%04x\n",
			iBuffer, iPlane, dwWidth, dwHeight, dwX, dwY, iImageWidth, iImageHeight,
			pwColor[(size_t) (iImageHeight / 2) * iImageWidth + (size_t) (iImageWidth / 2)]);
#endif

	for (FxU32 row = 0; row < dwHeight; row++) {
		FxU32 yImage = dwY + row;
		if (yImage >= static_cast<FxU32>(iImageHeight))
			break;
		FxU8* pbRow = pbTarget + static_cast<size_t>(row) * static_cast<size_t>(dwStride);
		for (FxU32 col = 0; col < dwWidth; col++) {
			FxU32 xImage = dwX + col;
			if (xImage >= static_cast<FxU32>(iImageWidth))
				break;
			FxU16 w = pwColor[static_cast<size_t>(yImage) * static_cast<size_t>(iImageWidth) + static_cast<size_t>(xImage)];
			pbRow[static_cast<size_t>(col) * static_cast<size_t>(iBytes)] = static_cast<FxU8>(w & 0xff);
			pbRow[static_cast<size_t>(col) * static_cast<size_t>(iBytes) + 1] = static_cast<FxU8>(w >> 8);
		}
	}

#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneLfbReadRegion);
#endif
	return 1;
}

#if defined(PERFORMANCE_TEST)
static void StampGpuPoint(ID3D11DeviceContext* context, ID3D11Query* pQuery, int fSlotUsable)
{
	if (context == nullptr || pQuery == nullptr || fSlotUsable == 0) {
		return;
	}
	context->Begin(pQuery);
	context->End(pQuery);
}

void Voodoo2Board::ProfileDrawStart(void)
{
	if (context == nullptr || !GlideProfileIsActive() || fGpuDrawStartStamped != 0) {
		return;
	}

	const int iSlot = static_cast<int> (qwGpuFrame % ciGpuSlotCount);
	StampGpuPoint(context, rgpGpuDrawStart[iSlot], (rgfGpuWindowPending[iSlot] == 0) ? 1 : 0);
	fGpuDrawStartStamped = 1;
}

void Voodoo2Board::ProfileSwapEntry(void)
{
	if (context == nullptr || !GlideProfileIsActive()) {
		return;
	}

	const int iSlot = static_cast<int> (qwGpuFrame % ciGpuSlotCount);
	StampGpuPoint(context, rgpGpuSwapEntry[iSlot], (rgfGpuWindowPending[iSlot] == 0) ? 1 : 0);
}

void Voodoo2Board::ProfileScanOutEnd(void)
{
	if (context == nullptr || !GlideProfileIsActive()) {
		return;
	}

	const int iSlot = static_cast<int> (qwGpuFrame % ciGpuSlotCount);
	StampGpuPoint(context, rgpGpuScanOutEnd[iSlot], (rgfGpuWindowPending[iSlot] == 0) ? 1 : 0);
}

void Voodoo2Board::ProfilePresentStart(void)
{
	if (context == nullptr || !GlideProfileIsActive()) {
		return;
	}

	const int iSlot = static_cast<int> (qwGpuFrame % ciGpuSlotCount);
	StampGpuPoint(context, rgpGpuPresentStart[iSlot], (rgfGpuWindowPending[iSlot] == 0) ? 1 : 0);
}

static const unsigned long long ciGpuStampTicksPerMs = 1000000ULL;

static unsigned long long ReadGpuStamp(ID3D11DeviceContext* context, ID3D11Query* pQuery, int* pfReady)
{
	unsigned long long qwStamp = 0ULL;

	*pfReady = 0;
	if (context == nullptr || pQuery == nullptr) {
		return qwStamp;
	}
	if (context->GetData(pQuery, &qwStamp, sizeof(qwStamp), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK) {
		*pfReady = 1;
	}
	return qwStamp;
}

void Voodoo2Board::ProfileFrameBoundary(void)
{
	if (!GlideProfileIsActive()) {
		return;
	}

	const int iClosing = static_cast<int> (qwGpuFrame % ciGpuSlotCount);
	if (fGpuDrawStartStamped == 0) {
		++qwGpuFrameNoDrawCount;
	}

	if (context != nullptr && rgfGpuWindowOpen[iClosing] != 0) {
		context->End(rgpGpuDisjoint[iClosing]);
		rgfGpuWindowOpen[iClosing] = 0;
		rgfGpuWindowPending[iClosing] = 1;
		qwGpuSlotFrame[iClosing] = qwGpuFrame;
	}

	for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
		if (context == nullptr || rgfGpuWindowPending[iSlot] == 0) {
			continue;
		}

		D3D11_QUERY_DATA_TIMESTAMP_DISJOINT tDisjoint = {};
		++qwGpuDisjointReadCount;
		if (context->GetData(rgpGpuDisjoint[iSlot], &tDisjoint, sizeof(tDisjoint),
			D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK || tDisjoint.Disjoint != FALSE) {
			continue;
		}
		++qwGpuDisjointReadyCount;

		int fDrawStartReady = 0;
		int fSwapEntryReady = 0;
		int fScanOutEndReady = 0;
		int fPresentStartReady = 0;
		const unsigned long long qwDrawStart = ReadGpuStamp(context, rgpGpuDrawStart[iSlot],
			&fDrawStartReady);
		const unsigned long long qwSwapEntry = ReadGpuStamp(context, rgpGpuSwapEntry[iSlot],
			&fSwapEntryReady);
		const unsigned long long qwScanOutEnd = ReadGpuStamp(context, rgpGpuScanOutEnd[iSlot],
			&fScanOutEndReady);
		const unsigned long long qwPresentStart = ReadGpuStamp(context, rgpGpuPresentStart[iSlot],
			&fPresentStartReady);
		qwGpuStampReadyCount += (fDrawStartReady != 0) ? 1ULL : 0ULL;
		qwGpuStampReadyCount += (fSwapEntryReady != 0) ? 1ULL : 0ULL;
		qwGpuStampReadyCount += (fScanOutEndReady != 0) ? 1ULL : 0ULL;
		qwGpuStampReadyCount += (fPresentStartReady != 0) ? 1ULL : 0ULL;
		qwGpuDrawStartStamp[iSlot] = qwDrawStart;
		qwGpuSwapEntryStamp[iSlot] = qwSwapEntry;
		qwGpuScanOutEndStamp[iSlot] = qwScanOutEnd;
		qwGpuPresentStartStamp[iSlot] = qwPresentStart;

		if (fDrawStartReady != 0 && fSwapEntryReady != 0 && fScanOutEndReady != 0
			&& qwSwapEntry >= qwDrawStart && qwScanOutEnd >= qwSwapEntry) {
			fGpuDrawMs = (double) (qwSwapEntry - qwDrawStart) / (double) ciGpuStampTicksPerMs;
			fGpuScanOutMs = (double) (qwScanOutEnd - qwSwapEntry) / (double) ciGpuStampTicksPerMs;
			fGpuPresentMs = 0.0;
			if (fPresentStartReady != 0 && qwPresentStart >= qwSwapEntry
				&& qwScanOutEnd >= qwPresentStart) {
				fGpuPresentMs = (double) (qwScanOutEnd - qwPresentStart) / (double) ciGpuStampTicksPerMs;
				++qwGpuPresentWindowCount;
			}
			qwGpuWindowFrame = qwGpuSlotFrame[iSlot];
			fGpuWindowValid = 1;
			++qwGpuWindowReportedCount;
		}

		rgfGpuWindowPending[iSlot] = 0;
		if (rgpGpuDisjoint[iSlot] != nullptr) {
			context->Begin(rgpGpuDisjoint[iSlot]);
			rgfGpuWindowOpen[iSlot] = 1;
		}
	}

	const int fFreshWindow = (fGpuWindowValid != 0
		&& qwGpuFrame - qwGpuWindowFrame <= (unsigned long long) ciGpuSlotCount) ? 1 : 0;

	if (fGpuStatusNoted == 0
		&& GlideProfileFrameCount() >= (unsigned long long) GlideProfileReportFrames()) {
		fGpuStatusNoted = 1;
		int iStampQueries = 0;
		int iDisjointQueries = 0;
		for (int iSlot = 0; iSlot < ciGpuSlotCount; iSlot++) {
			if (rgpGpuDrawStart[iSlot] != nullptr) {
				++iStampQueries;
			}
			if (rgpGpuSwapEntry[iSlot] != nullptr) {
				++iStampQueries;
			}
			if (rgpGpuScanOutEnd[iSlot] != nullptr) {
				++iStampQueries;
			}
			if (rgpGpuPresentStart[iSlot] != nullptr) {
				++iStampQueries;
			}
			if (rgpGpuDisjoint[iSlot] != nullptr) {
				++iDisjointQueries;
			}
		}
		char strStatus[384];
		sprintf_s(strStatus, "gpu window instruments: disjoint queries %d, stamp queries %d, "
			"window reads ready %llu/%llu, stamps ready %llu, windows reported %llu of %llu frames, "
			"present windows reported %llu of the frames the device answered, frames that drew "
			"nothing %llu, state block %u bytes, plane block %u bytes",
			iDisjointQueries, iStampQueries, qwGpuDisjointReadyCount, qwGpuDisjointReadCount,
			qwGpuStampReadyCount, qwGpuWindowReportedCount, GlideProfileFrameCount(),
			qwGpuPresentWindowCount, qwGpuFrameNoDrawCount, (unsigned) sizeof(BoardState),
			(unsigned) sizeof(PlaneState));
		GlideProfileNote(strStatus);
	}

	GlideProfileSetGpuWindow(fGpuDrawMs, fGpuScanOutMs, fGpuPresentMs, qwGpuWindowFrame,
		fFreshWindow);
	GlideProfileFrameBoundary();
	++qwGpuFrame;
	fGpuDrawStartStamped = 0;
}

unsigned long long Voodoo2Board::ProfileFrameNumber(void) const
{
	return qwGpuFrame;
}
#endif

