#include "pch.h"
#include "glide.h"
#include "glideext.h"
#include "voodoo2.h"

#include "Direct3D11Emulation.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include "glidelog.h"
#include "glideprofile.h"

namespace
{
#if defined(_DEBUG)
	int GlideDebug(void)
	{
		static int iDbg = -1;
		if (iDbg < 0)
		{
			const char* p = getenv("VOODOO_DEBUG");
			iDbg = (p != nullptr && p[0] != 0) ? 1 : 0;
		}
		return iDbg;
	}

	void RecordDrawCall(const GrVertex* const* rgpVertices, int iVertexCount,
		int iAntialiasMask)
	{
		if (!GlideDrawRecordIsOpen())
		{
			return;
		}

		GlideRecordDrawBegin(iVertexCount, nullptr, iAntialiasMask, 0);
		for (int iVertex = 0; iVertex < iVertexCount; iVertex++)
		{
			GlideRecordDrawVertex(rgpVertices[iVertex]);
		}
		GlideRecordDrawEnd();
	}

	void RecordPolygonCall(int iVertexCount, const int* rgiIndexList,
		const GrVertex* rgpVertices)
	{
		if (!GlideDrawRecordIsOpen())
		{
			return;
		}

		GlideRecordDrawBegin(iVertexCount, rgiIndexList, -1, 1);
		if (rgpVertices != nullptr)
		{
			int iRecorded = (iVertexCount > GlideDrawRecordVertexCap) ? GlideDrawRecordVertexCap : iVertexCount;
			for (int iVertex = 0; iVertex < iRecorded; iVertex++)
			{
				GlideRecordDrawVertex(&rgpVertices[iVertex]);
			}
		}
		GlideRecordDrawEnd();
	}
#endif

	int g_iBoardSelected = 0;

	const wchar_t* const ciDefaultWindowTitle = L"3Dfx Glide board";
	const unsigned long long ciSwapReportMs = 5000;


	const int rgWidthOfResolution[] = { 320, 320, 400, 512, 640, 640, 640, 640, 800,
		960, 856, 512, 1024, 1280, 1600, 400 };
	const int rgHeightOfResolution[] = { 200, 240, 256, 384, 200, 350, 400, 480, 600,
		720, 480, 256, 768, 1024, 1280, 300 };

	constexpr int ciResolutionCount = (int)(sizeof(rgWidthOfResolution) / sizeof(rgWidthOfResolution[0]));

	int WidthOfResolution(int iResolution)
	{
		if (iResolution < 0 || iResolution >= ciResolutionCount)
		{
			return 640;
		}

		return rgWidthOfResolution[iResolution];
	}

	int HeightOfResolution(int iResolution)
	{
		if (iResolution < 0 || iResolution >= ciResolutionCount)
		{
			return 480;
		}

		return rgHeightOfResolution[iResolution];
	}

	enum Direct3D11Format FrameBufferFormatOf(int iWriteMode)
	{
		switch (iWriteMode)
		{
		case GR_LFBWRITEMODE_555:
		case GR_LFBWRITEMODE_1555:
		case GR_LFBWRITEMODE_1555_DEPTH:
		case GR_LFBWRITEMODE_ZA16:
			return Direct3D11Format_A1R5G5B5;
		case GR_LFBWRITEMODE_888:
		case GR_LFBWRITEMODE_8888:
			return Direct3D11Format_A8R8G8B8;
		default:
			return Direct3D11Format_R5G6B5;
		}
	}

	constexpr FxU32 ciTmuMemory = 4u * 1024u * 1024u;

	int ChipIndex(GrChipID_t iChip)
	{
		if (iChip < 0 || iChip >= GLIDE_NUM_TMU)
		{
			return 0;
		}

		return static_cast<int>(iChip);
	}

	constexpr FxU32 ciTPerspSt = FXBIT(0);
	constexpr FxU32 ciTMinFilter = FXBIT(1);
	constexpr FxU32 ciTMagFilter = FXBIT(2);
	constexpr FxU32 ciTClampW = FXBIT(3);
	constexpr FxU32 ciTLodDither = FXBIT(4);
	constexpr FxU32 ciTClampS = FXBIT(6);
	constexpr FxU32 ciTClampT = FXBIT(7);
	constexpr FxU32 ciTFormatShift = 8;
	constexpr FxU32 ciTrilinear = FXBIT(30);

	constexpr FxU32 ciLodMinShift = 0;
	constexpr FxU32 ciLodMaxShift = 6;
	constexpr FxU32 ciLodFracBits = 2;
	constexpr FxU32 ciLodBiasShift = 12;
	constexpr FxU32 ciLodOdd = FXBIT(18);
	constexpr FxU32 ciLodTsplit = FXBIT(19);
	constexpr FxU32 ciLodSIsWider = FXBIT(20);
	constexpr FxU32 ciLodAspectShift = 21;

	const FxU32 rgAspectLodBits[] = {
		(3u << ciLodAspectShift) | ciLodSIsWider,
		(2u << ciLodAspectShift) | ciLodSIsWider,
		(1u << ciLodAspectShift) | ciLodSIsWider,
		(0u << ciLodAspectShift),
		(1u << ciLodAspectShift),
		(2u << ciLodAspectShift),
		(3u << ciLodAspectShift)
	};

	const FxU32 rgEvenOddLodBits[] = {
		0xFFFFFFFFu,
		ciLodTsplit,
		ciLodTsplit | ciLodOdd,
		0u
	};

	FxU32 LevelOfDetailRegister(int iMinField, int iMaxField, int iAspect, FxU32 dwEvenOdd,
		FxU32 dwLodBias, FxBool bTrilinear, FxU8 bOddEvenMask)
	{
		FxU32 dwTlod = (FxU32)(static_cast<FxU32>(iMinField) << (ciLodFracBits + ciLodMinShift))
			| (FxU32)(static_cast<FxU32>(iMaxField) << (ciLodFracBits + ciLodMaxShift));
		dwTlod |= rgEvenOddLodBits[dwEvenOdd];
		dwTlod |= rgAspectLodBits[iAspect];
		dwTlod |= dwLodBias << ciLodBiasShift;
		if (bTrilinear) {
			if (bOddEvenMask & GR_MIPMAPLEVELMASK_ODD) {
				dwTlod |= ciLodOdd;
			}
			if (bOddEvenMask != GR_MIPMAPLEVELMASK_BOTH) {
				dwTlod |= ciLodTsplit;
			}
		}
		return dwTlod;
	}

	FxU32 TextureModeRegister(int iFormat, GrMipMapMode_t iMipMapMode, GrTextureClampMode_t iSClampMode,
		GrTextureClampMode_t iTClampMode, GrTextureFilterMode_t iMinFilterMode,
		GrTextureFilterMode_t iMagFilterMode, FxBool bTrilinear)
	{
		FxU32 dwFilter = ((iMinFilterMode == GR_TEXTUREFILTER_BILINEAR) ? ciTMinFilter : 0u)
			| ((iMagFilterMode == GR_TEXTUREFILTER_BILINEAR) ? ciTMagFilter : 0u);
		FxU32 dwClamp = ((iSClampMode == GR_TEXTURECLAMP_CLAMP) ? ciTClampS : 0u)
			| ((iTClampMode == GR_TEXTURECLAMP_CLAMP) ? ciTClampT : 0u);

		FxU32 dwTexMode = static_cast<FxU32>(iFormat) << ciTFormatShift;
		dwTexMode |= ciTClampW;
		dwTexMode |= ciTPerspSt;
		dwTexMode |= dwFilter;
		dwTexMode |= dwClamp;
		if (iMipMapMode == GR_MIPMAP_NEAREST_DITHER) {
			dwTexMode |= ciTLodDither;
		}
		if (bTrilinear) {
			dwTexMode |= ciTrilinear;
		}
		return dwTexMode;
	}

	FxU32 FloatLodToFixedLod(float fBias)
	{
		float fQuarters = (fBias + 0.125f) / 0.25f;
		int iValue = static_cast<int>(fQuarters);
		iValue &= 0x003F;
		return static_cast<FxU32>(iValue);
	}

	FxU32 TmuMemoryOf(const Voodoo2Board* ptrBoard)
	{
		if (ptrBoard == nullptr)
		{
			return ciTmuMemory;
		}

		return ptrBoard->TmuMemoryBytes();
	}

	constexpr FxU32 ciTextureWindow = 0x200000u;

	void FillBoardConfiguration(GrHwConfiguration *ptrHardwareConfig)
	{
		GrVoodoo2Config_t* ptrBoard = &ptrHardwareConfig->SSTs[0].sstBoard.Voodoo2Config;

		ptrHardwareConfig->num_sst = 1;
		ptrHardwareConfig->SSTs[0].type = GR_SSTTYPE_Voodoo2;
		ptrBoard->fbRam = 12;
		ptrBoard->fbiRev = 1;
		ptrBoard->nTexelfx = GLIDE_NUM_TMU;
		ptrBoard->sliDetect = FXFALSE;
		for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
		{
			ptrBoard->tmuConfig[iUnit].tmuRev = 1;
			ptrBoard->tmuConfig[iUnit].tmuRam = 4;
		}
	}
}

GlideSst::GlideSst()
{
	InitState();
	display = nullptr;
	board = nullptr;
}

GlideSst::~GlideSst()
{
	CloseBoard();
	delete display;
	display = nullptr;
}

GlideSst& GlideSst::Board(int iBoard)
{
	static GlideSst boards[MAX_NUM_SST];
	if (iBoard < 0 || iBoard >= MAX_NUM_SST)
	{
		return boards[0];
	}

	return boards[iBoard];
}

GlideSst& GlideSst::Current()
{
	return Board(g_iBoardSelected);
}

void GlideSst::InitState(void)
{
	iGlideInitCount = 0;
	iBoardSelected = 0;
	iWindowOpenCount = 0;
	iWindowResolution = 0;
	iWindowRefresh = 0;
	iWindowColorFormat = 0;
	iWindowOrigin = 0;
	iColorBuffers = 0;
	iAuxBuffers = 0;
	iOrigin = 0;
	bShamelessPlug = 0;

	iRenderBuffer = 0;
	fColorMaskRgb = 0;
	fColorMaskAlpha = 0;
	fAuxWriteMask = 0;
	fAlphaBufferEnabled = 0;
	iCullMode = 0;

	iDepthBufferMode = 0;
	iDepthBufferFunction = 0;
	iDepthMask = 0;
	iDepthBiasLevel = 0;

	iAlphaBlendRgbSource = 0;
	iAlphaBlendRgbDest = 0;
	iAlphaBlendAlphaSource = 0;
	iAlphaBlendAlphaDest = 0;
	iAlphaTestFunction = 0;
	iAlphaTestReferenceValue = 0;
	fAlphaControlsITRGBLighting = 0;

	iChromakeyMode = 0;
	dwChromakeyValue = 0;
	dwClipMinX = 0;
	dwClipMinY = 0;
	dwClipMaxX = 0;
	dwClipMaxY = 0;

	iColorCombineFunction = 0;
	iColorCombineRgbFunction = 0;
	iColorCombineRgbFactor = 0;
	iColorCombineAlphaFunction = 0;
	iColorCombineAlphaFactor = 0;
	iColorCombineLocal = 0;
	iColorCombineOther = 0;
	bColorCombineInvert = 0;
	bColorCombineDelta0Mode = 0;
	iAlphaSource = 0;
	iAlphaCombineFunction = 0;
	iAlphaCombineFactor = 0;
	iAlphaCombineLocal = 0;
	iAlphaCombineOther = 0;
	bAlphaCombineInvert = 0;

	iDitherMode = 0;
	iFogMode = 0;
	dwFogColor = 0;
	iFogTableCount = 0;
	memset(rgbFogTable, 0, sizeof(rgbFogTable));
	fGammaCorrection = 0.0f;
	dwConstantColor = 0;

	memset(tmuState, 0, sizeof(tmuState));
	iTableCount = 0;
	iLastTableKind = 0;
	iMipMapCount = 0;
	iSourceCount = 0;
	iTexCombineChip = 0;

	memset(rgMipMapInfo, 0, sizeof(rgMipMapInfo));
	dwFreeMipMapId = 0;
	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		tmuState[iUnit].dwFreeMemBase = 0;
		tmuState[iUnit].mMipMapId = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].rgNccMipMapId[0] = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].rgNccMipMapId[1] = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].iNextNccTable = 0;
	}

	bLfbConstantAlpha = 0;
	wLfbConstantDepth = 0;
	fLfbSwizzleBytes = 0;
	fLfbSwapWords = 0;
	iLfbWriteColorFormat = 0;

	iLockCount = 0;
	iUnlockCount = 0;
	iLastLockType = 0;
	iLastLockBuffer = 0;
	iLastLockWriteMode = 0;
	iLastLockOrigin = 0;
	bLastLockPixelPipeline = 0;
	iLastUnlockType = 0;
	iLastUnlockBuffer = 0;

	iSwapCount = 0;
	iLastSwapInterval = 0;
	qwSwapReportTick = 0;
	iSwapReportCount = 0;
	iClearCount = 0;
	dwClearColor = 0;
	bClearAlpha = 0;
	wClearDepth = 0;

	dwPointsDrawn = 0;
	dwLinesDrawn = 0;
	dwTrisProcessed = 0;
	dwTrisDrawn = 0;
	dwPolygonsDrawn = 0;

	iHintType = 0;
	dwHintMask = 0;
	pfnErrorCallback = nullptr;
	dwLastControlCode = 0;
	dwSplashFrame = 0;

	iResolutionMode = GX_RESOLUTION_NATIVE;
	iHighScale = 1;
	bPresentInWindow = 1;
	iMemoryMode = GX_MEMORY_NATIVE;
	dwInfiniteTextureMB = 8;
	wcscpy(rgwWindowTitle, ciDefaultWindowTitle);
}

void GlideSst::Reset()
{
	InitState();
	CloseBoard();
	if (display != nullptr)
	{
		display->Close();
	}
}

void GlideSst::SetHeadless(int bHeadless)
{
	Direct3D11Display::SetHeadless(bHeadless);
}

void GlideSst::ResolutionMode(FxI32 iMode)
{
	iResolutionMode = (iMode == GX_RESOLUTION_HIGH) ? GX_RESOLUTION_HIGH : GX_RESOLUTION_NATIVE;
	HighResolutionScaling(iHighScale);
}

void GlideSst::HighResolutionScaling(FxI32 iScaling)
{
	if (iScaling < 1)
		iScaling = 1;
	if (iScaling > 4)
		iScaling = 4;
	iHighScale = (iResolutionMode == GX_RESOLUTION_NATIVE) ? 1 : iScaling;
}

void GlideSst::WindowMode(FxBool bWantsWindow)
{
	bPresentInWindow = bWantsWindow ? 1 : 0;
	if (display != nullptr)
		display->SetFullscreen(bPresentInWindow ? 0 : 1);
}

void GlideSst::WindowTitle(const wchar_t* pWindowTitle)
{
	const wchar_t* pSource = (pWindowTitle == nullptr || pWindowTitle[0] == L'\0')
		? ciDefaultWindowTitle : pWindowTitle;

	size_t cChars = wcslen(pSource);
	if (cChars > (size_t) ciWindowTitleMaxChars)
		cChars = (size_t) ciWindowTitleMaxChars;
	wmemcpy(rgwWindowTitle, pSource, cChars);
	rgwWindowTitle[cChars] = L'\0';

	if (display != nullptr)
		display->SetTitle(rgwWindowTitle);
}

void GlideSst::MemoryMode(FxI32 iMode, FxU32 dwTextureMemoryMegabytes)
{
	iMemoryMode = (iMode == GX_MEMORY_HIGH) ? GX_MEMORY_HIGH : GX_MEMORY_NATIVE;
	if (dwTextureMemoryMegabytes < 1)
		dwTextureMemoryMegabytes = 1;
	if (dwTextureMemoryMegabytes > 1024)
		dwTextureMemoryMegabytes = 1024;
	dwInfiniteTextureMB = dwTextureMemoryMegabytes;
}

FxU32 GlideSst::TmuMemoryBytes(void) const
{
	if (iMemoryMode == GX_MEMORY_HIGH)
		return dwInfiniteTextureMB * 1024u * 1024u;
	return ciTmuMemory;
}

Voodoo2Board* GlideSst::Voodoo(void)
{
	return board;
}

void GlideSst::CloseBoard(void)
{
	if (board != nullptr)
	{
		board->Close();
		delete board;
		board = nullptr;
	}
}

Direct3D11Display* GlideSst::Display()
{
	return display;
}


void GlideSst::Init(void)
{
	iGlideInitCount++;
}

void GlideSst::Shutdown(void)
{
	if (display != nullptr)
	{
		display->Close();
	}
}

void GlideSst::GetVersion(char *strVersion) const
{
	if (strVersion == nullptr)
	{
		return;
	}

	static const char rgchGlideIdent[] = "@#%" "2.56";
	strcpy_s(strVersion, 80, rgchGlideIdent + 3);
}

void GlideSst::GetState(GrState *ptrState) const
{
	if (ptrState == nullptr)
	{
		return;
	}

	ptrState->iRenderBuffer = iRenderBuffer;
	ptrState->fColorMaskRgb = fColorMaskRgb;
	ptrState->fColorMaskAlpha = fColorMaskAlpha;
	ptrState->iCullMode = iCullMode;
	ptrState->iOrigin = iOrigin;

	ptrState->iDepthBufferMode = iDepthBufferMode;
	ptrState->iDepthBufferFunction = iDepthBufferFunction;
	ptrState->iDepthMask = iDepthMask;
	ptrState->fAuxWriteMask = fAuxWriteMask;
	ptrState->fAlphaBufferEnabled = fAlphaBufferEnabled;
	ptrState->iDepthBiasLevel = iDepthBiasLevel;

	ptrState->iAlphaBlendRgbSource = iAlphaBlendRgbSource;
	ptrState->iAlphaBlendRgbDest = iAlphaBlendRgbDest;
	ptrState->iAlphaBlendAlphaSource = iAlphaBlendAlphaSource;
	ptrState->iAlphaBlendAlphaDest = iAlphaBlendAlphaDest;
	ptrState->iAlphaTestFunction = iAlphaTestFunction;
	ptrState->iAlphaTestReferenceValue = iAlphaTestReferenceValue;
	ptrState->fAlphaControlsITRGBLighting = fAlphaControlsITRGBLighting;

	ptrState->iChromakeyMode = iChromakeyMode;
	ptrState->dwChromakeyValue = dwChromakeyValue;
	ptrState->dwClipMinX = dwClipMinX;
	ptrState->dwClipMinY = dwClipMinY;
	ptrState->dwClipMaxX = dwClipMaxX;
	ptrState->dwClipMaxY = dwClipMaxY;

	ptrState->iColorCombineFunction = iColorCombineFunction;
	ptrState->iColorCombineRgbFunction = iColorCombineRgbFunction;
	ptrState->iColorCombineRgbFactor = iColorCombineRgbFactor;
	ptrState->iColorCombineAlphaFunction = iColorCombineAlphaFunction;
	ptrState->iColorCombineAlphaFactor = iColorCombineAlphaFactor;
	ptrState->iColorCombineLocal = iColorCombineLocal;
	ptrState->iColorCombineOther = iColorCombineOther;
	ptrState->bColorCombineInvert = bColorCombineInvert;
	ptrState->bColorCombineDelta0Mode = bColorCombineDelta0Mode;
	ptrState->iAlphaSource = iAlphaSource;
	ptrState->iAlphaCombineFunction = iAlphaCombineFunction;
	ptrState->iAlphaCombineFactor = iAlphaCombineFactor;
	ptrState->iAlphaCombineLocal = iAlphaCombineLocal;
	ptrState->iAlphaCombineOther = iAlphaCombineOther;
	ptrState->bAlphaCombineInvert = bAlphaCombineInvert;

	ptrState->iDitherMode = iDitherMode;
	ptrState->iFogMode = iFogMode;
	ptrState->dwFogColor = dwFogColor;
	memcpy(ptrState->rgbFogTable, rgbFogTable, sizeof(rgbFogTable));
	ptrState->fGammaCorrection = fGammaCorrection;
	ptrState->dwConstantColor = dwConstantColor;

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
	{
		ptrState->tmuState[iUnit] = tmuState[iUnit];
	}

	ptrState->bLfbConstantAlpha = bLfbConstantAlpha;
	ptrState->wLfbConstantDepth = wLfbConstantDepth;
	ptrState->fLfbSwizzleBytes = fLfbSwizzleBytes;
	ptrState->fLfbSwapWords = fLfbSwapWords;
	ptrState->iLfbWriteColorFormat = iLfbWriteColorFormat;
}

void GlideSst::SetState(const GrState *ptrState)
{
	if (ptrState == nullptr)
	{
		return;
	}

	iRenderBuffer = ptrState->iRenderBuffer;
	fColorMaskRgb = ptrState->fColorMaskRgb;
	fColorMaskAlpha = ptrState->fColorMaskAlpha;
	iCullMode = ptrState->iCullMode;
	iOrigin = ptrState->iOrigin;

	iDepthBufferMode = ptrState->iDepthBufferMode;
	iDepthBufferFunction = ptrState->iDepthBufferFunction;
	iDepthMask = ptrState->iDepthMask;
	fAuxWriteMask = ptrState->fAuxWriteMask;
	fAlphaBufferEnabled = ptrState->fAlphaBufferEnabled;
	iDepthBiasLevel = ptrState->iDepthBiasLevel;

	iAlphaBlendRgbSource = ptrState->iAlphaBlendRgbSource;
	iAlphaBlendRgbDest = ptrState->iAlphaBlendRgbDest;
	iAlphaBlendAlphaSource = ptrState->iAlphaBlendAlphaSource;
	iAlphaBlendAlphaDest = ptrState->iAlphaBlendAlphaDest;
	iAlphaTestFunction = ptrState->iAlphaTestFunction;
	iAlphaTestReferenceValue = ptrState->iAlphaTestReferenceValue;
	fAlphaControlsITRGBLighting = ptrState->fAlphaControlsITRGBLighting;

	iChromakeyMode = ptrState->iChromakeyMode;
	dwChromakeyValue = ptrState->dwChromakeyValue;
	dwClipMinX = ptrState->dwClipMinX;
	dwClipMinY = ptrState->dwClipMinY;
	dwClipMaxX = ptrState->dwClipMaxX;
	dwClipMaxY = ptrState->dwClipMaxY;

	iColorCombineFunction = ptrState->iColorCombineFunction;
	iColorCombineRgbFunction = ptrState->iColorCombineRgbFunction;
	iColorCombineRgbFactor = ptrState->iColorCombineRgbFactor;
	iColorCombineAlphaFunction = ptrState->iColorCombineAlphaFunction;
	iColorCombineAlphaFactor = ptrState->iColorCombineAlphaFactor;
	iColorCombineLocal = ptrState->iColorCombineLocal;
	iColorCombineOther = ptrState->iColorCombineOther;
	bColorCombineInvert = ptrState->bColorCombineInvert;
	bColorCombineDelta0Mode = ptrState->bColorCombineDelta0Mode;
	iAlphaSource = ptrState->iAlphaSource;
	iAlphaCombineFunction = ptrState->iAlphaCombineFunction;
	iAlphaCombineFactor = ptrState->iAlphaCombineFactor;
	iAlphaCombineLocal = ptrState->iAlphaCombineLocal;
	iAlphaCombineOther = ptrState->iAlphaCombineOther;
	bAlphaCombineInvert = ptrState->bAlphaCombineInvert;

	iDitherMode = ptrState->iDitherMode;
	iFogMode = ptrState->iFogMode;
	dwFogColor = ptrState->dwFogColor;
	memcpy(rgbFogTable, ptrState->rgbFogTable, sizeof(rgbFogTable));
	fGammaCorrection = ptrState->fGammaCorrection;
	dwConstantColor = ptrState->dwConstantColor;

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++)
	{
		tmuState[iUnit] = ptrState->tmuState[iUnit];
	}

	bLfbConstantAlpha = ptrState->bLfbConstantAlpha;
	wLfbConstantDepth = ptrState->wLfbConstantDepth;
	fLfbSwizzleBytes = ptrState->fLfbSwizzleBytes;
	fLfbSwapWords = ptrState->fLfbSwapWords;
	iLfbWriteColorFormat = ptrState->iLfbWriteColorFormat;
}

void GlideSst::ShamelessPlug(FxBool bOn)
{
	bShamelessPlug = bOn;
}

void GlideSst::Hints(GrHint_t iType, FxU32 dwMask)
{
	iHintType = iType;
	dwHintMask = dwMask;
}

void GlideSst::ErrorSetCallback(GrErrorCallbackFnc_t pfnCallback)
{
	pfnErrorCallback = pfnCallback;
}


int GlideSst::QueryHardware(GrHwConfiguration *ptrHardwareConfig)
{
	if (ptrHardwareConfig == nullptr)
	{
		return FXFALSE;
	}

	FillBoardConfiguration(ptrHardwareConfig);

	return FXTRUE;
}

int GlideSst::QueryBoards(GrHwConfiguration *ptrHardwareConfig)
{
	if (ptrHardwareConfig == nullptr)
	{
		return FXFALSE;
	}

	FillBoardConfiguration(ptrHardwareConfig);

	return FXTRUE;
}

void GlideSst::Select(int iBoard)
{
	iBoardSelected = iBoard;
	g_iBoardSelected = iBoard;
}

FxBool GlideSst::WinOpen(FxU32 dwWindow, GrScreenResolution_t iResolution, GrScreenRefresh_t iRefresh,
	GrColorFormat_t iColorFormat, GrOriginLocation_t iOriginLocation, int iColorBufferCount, int iAuxBufferCount)
{
#if defined(_DEBUG)
	{
		const char* pHeadless = getenv("VOODOO_HEADLESS");
		if (pHeadless != nullptr && pHeadless[0] != 0)
			SetHeadless(1);

		const char* pHeadlessHardware = getenv("VOODOO_HEADLESS_HARDWARE");
		if (pHeadlessHardware != nullptr && pHeadlessHardware[0] != 0)
			Direct3D11Display::SetHeadlessHardware(1);
	}
#endif

	(void)dwWindow;
	(void)iRefresh;
	(void)iColorFormat;

	iWindowOpenCount++;
	iWindowResolution = iResolution;
	iWindowRefresh = iRefresh;
	iWindowColorFormat = iColorFormat;
	iWindowOrigin = iOriginLocation;
	iOrigin = iOriginLocation;
	iColorBuffers = iColorBufferCount;
	iAuxBuffers = iAuxBufferCount;

	const int iNativeWidth = WidthOfResolution(iResolution);
	const int iNativeHeight = HeightOfResolution(iResolution);
	if (iNativeWidth < 1 || iNativeHeight < 1)
		return FXFALSE;

	const int iScale = (iResolutionMode == GX_RESOLUTION_HIGH) ? iHighScale : 1;

	if (display == nullptr)
	{
		display = new Direct3D11Display();
		if (display == nullptr)
			return FXFALSE;
	}

	struct Direct3D11DisplayDesc desc = {};
	desc.hInstance = GetModuleHandleW(nullptr);
	desc.strTitle = rgwWindowTitle;
	desc.iWidth = iNativeWidth;
	desc.iHeight = iNativeHeight;
	desc.format = Direct3D11Format_R5G6B5;
	desc.iWindowWidth = iNativeWidth * ((iScale > 1) ? iScale : 2);
	desc.iWindowHeight = iNativeHeight * ((iScale > 1) ? iScale : 2);
	desc.bFullscreen = bPresentInWindow ? 0 : 1;
	desc.bScanOutThread = 0;
	desc.bHeadless = Direct3D11Display::IsHeadless();
	desc.iDisplay = 0;
	desc.bGpuSource = 1;

	if (!display->Open(&desc))
	{
#if defined(_DEBUG)
		if (GlideDebug())
			fprintf(stderr, "glide: display open failed: %dx%d, scale %d, window %dx%d, fullscreen %d\n",
				iNativeWidth, iNativeHeight, iScale, desc.iWindowWidth, desc.iWindowHeight, desc.bFullscreen);
#endif
		return FXFALSE;
	}

	CloseBoard();
	board = new Voodoo2Board();
	if (board == nullptr)
		return FXFALSE;
	if (!board->Open(*this, display, iNativeWidth, iNativeHeight, iScale, TmuMemoryBytes())) {
		if (pfnErrorCallback != nullptr)
			pfnErrorCallback(board->LastErrorText(), FXTRUE);
		CloseBoard();
		return FXFALSE;
	}

	SetDrawingDefaults();
	if (fGammaCorrection > 0.0f)
		display->SetScanOutGamma(fGammaCorrection);


#if defined(_DEBUG)
	if (GlideDebug())
		fprintf(stderr, "glide: board opened: %dx%d, scale %d, window %dx%d, fullscreen %d, headless %d, "
			"%d color buffers, %d aux buffers, color format %d\n",
			iNativeWidth, iNativeHeight, iScale, desc.iWindowWidth, desc.iWindowHeight, desc.bFullscreen,
			desc.bHeadless, iColorBuffers, iAuxBuffers, iColorFormat);
#endif

	return FXTRUE;
}

void GlideSst::WinClose()
{
	CloseBoard();
	if (display != nullptr)
	{
		display->Close();
	}
}

void GlideSst::SetDrawingDefaults(void)
{
	iOrigin = iWindowOrigin;

	iRenderBuffer = GR_BUFFER_BACKBUFFER;

	fColorMaskRgb = FXTRUE;
	fColorMaskAlpha = FXFALSE;
	fAuxWriteMask = FXFALSE;
	fAlphaBufferEnabled = FXFALSE;
	iCullMode = GR_CULL_DISABLE;

	iDepthBufferMode = GR_DEPTHBUFFER_DISABLE;
	iDepthBufferFunction = GR_CMP_LESS;
	iDepthMask = FXFALSE;
	iDepthBiasLevel = 0;

	iAlphaBlendRgbSource = GR_BLEND_ONE;
	iAlphaBlendRgbDest = GR_BLEND_ZERO;
	iAlphaBlendAlphaSource = GR_BLEND_ONE;
	iAlphaBlendAlphaDest = GR_BLEND_ZERO;
	iAlphaTestFunction = GR_CMP_ALWAYS;
	iAlphaTestReferenceValue = 0;
	fAlphaControlsITRGBLighting = FXFALSE;

	iChromakeyMode = GR_CHROMAKEY_DISABLE;
	dwChromakeyValue = 0;
	dwClipMinX = 0;
	dwClipMinY = 0;
	dwClipMaxX = static_cast<FxU32>(WidthOfResolution(iWindowResolution));
	dwClipMaxY = static_cast<FxU32>(HeightOfResolution(iWindowResolution));

	iColorCombineFunction = GR_COLORCOMBINE_ITRGB;
	iColorCombineRgbFunction = GR_COMBINE_FUNCTION_SCALE_OTHER;
	iColorCombineRgbFactor = GR_COMBINE_FACTOR_ONE;
	iColorCombineLocal = GR_COMBINE_LOCAL_ITERATED;
	iColorCombineOther = GR_COMBINE_OTHER_ITERATED;
	bColorCombineInvert = FXFALSE;
	bColorCombineDelta0Mode = FXFALSE;
	iAlphaCombineFunction = GR_COMBINE_FUNCTION_SCALE_OTHER;
	iAlphaCombineFactor = GR_COMBINE_FACTOR_ONE;
	iAlphaCombineLocal = GR_COMBINE_LOCAL_NONE;
	iAlphaCombineOther = GR_COMBINE_OTHER_CONSTANT;
	bAlphaCombineInvert = FXFALSE;
	iAlphaSource = GR_ALPHASOURCE_CC_ALPHA;
	dwConstantColor = 0xFFFFFFFFu;

	iDitherMode = GR_DITHER_4x4;
	iFogMode = GR_FOG_DISABLE;
	dwFogColor = 0;
	fGammaCorrection = 1.0f;

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		GlideTmuState* ptrTmu = &tmuState[iUnit];
		memset(ptrTmu, 0, sizeof(*ptrTmu));
		ptrTmu->sClampMode = GR_TEXTURECLAMP_CLAMP;
		ptrTmu->tClampMode = GR_TEXTURECLAMP_CLAMP;
		ptrTmu->mipMapMode = GR_MIPMAP_DISABLE;
		ptrTmu->fLodBlend = FXFALSE;
		ptrTmu->minFilterMode = GR_TEXTUREFILTER_POINT_SAMPLED;
		ptrTmu->magFilterMode = GR_TEXTUREFILTER_POINT_SAMPLED;
		ptrTmu->combineFunction = GR_TEXTURECOMBINE_DECAL;
		ptrTmu->rgbCombineFunction = GR_COMBINE_FUNCTION_LOCAL;
		ptrTmu->rgbCombineFactor = GR_COMBINE_FACTOR_NONE;
		ptrTmu->alphaCombineFunction = GR_COMBINE_FUNCTION_LOCAL;
		ptrTmu->alphaCombineFactor = GR_COMBINE_FACTOR_NONE;
		ptrTmu->fRgbCombineInvert = FXFALSE;
		ptrTmu->fAlphaCombineInvert = FXFALSE;
		ptrTmu->iDetailBias = 0;
		ptrTmu->bDetailScale = 1;
		ptrTmu->fDetailMax = 1.0f;
		ptrTmu->fLodBias = 0.0f;
		ptrTmu->fMultibase = FXFALSE;
		ptrTmu->iNccTable = GR_NCCTABLE_NCC0;
		ptrTmu->tSourceInfo.smallLod = GR_LOD_1;
		ptrTmu->tSourceInfo.largeLod = GR_LOD_1;
		ptrTmu->tSourceInfo.aspectRatio = GR_ASPECT_1x1;
		ptrTmu->tSourceInfo.format = GR_TEXFMT_8BIT;
		ptrTmu->tSourceInfo.data = nullptr;
		ptrTmu->dwStartAddress = 0;
		ptrTmu->dwEvenOdd = GR_MIPMAPLEVELMASK_BOTH;
	}

	bLfbConstantAlpha = 0xff;
	wLfbConstantDepth = 0;
	fLfbSwizzleBytes = FXFALSE;
	fLfbSwapWords = FXFALSE;
	iLfbWriteColorFormat = GR_LFBWRITEMODE_565;
}

FxBool GlideSst::Control(FxU32 dwCode)
{
	dwLastControlCode = dwCode;

	return FXTRUE;
}

void GlideSst::Origin(GrOriginLocation_t iLocation)
{
	iOrigin = iLocation;
}

FxBool GlideSst::IsBusy() const
{
	return FXFALSE;
}

FxBool GlideSst::VRetraceOn() const
{
	return FXFALSE;
}

FxU32 GlideSst::VideoLine() const
{
	return 0;
}

void GlideSst::Idle()
{
}

FxU32 GlideSst::ScreenWidth() const
{
	if (display == nullptr)
	{
		return static_cast<FxU32>(WidthOfResolution(iWindowResolution));
	}

	return static_cast<FxU32>(display->GetWidth());
}

FxU32 GlideSst::ScreenHeight() const
{
	if (display == nullptr)
	{
		return static_cast<FxU32>(HeightOfResolution(iWindowResolution));
	}

	return static_cast<FxU32>(display->GetHeight());
}

FxU32 GlideSst::Status() const
{
	return 0;
}

void GlideSst::PerfStats(GrSstPerfStats_t *ptrStats)
{
	if (ptrStats == nullptr)
	{
		return;
	}

	if (board != nullptr)
	{
		board->GetPerfStats(ptrStats);
		return;
	}

	ptrStats->pixelsIn = 0;
	ptrStats->chromaFail = 0;
	ptrStats->zFuncFail = 0;
	ptrStats->aFuncFail = 0;
	ptrStats->pixelsOut = 0;
}

void GlideSst::ResetPerfStats()
{
	if (board != nullptr)
	{
		board->ResetPerfStats();
	}
}

void GlideSst::ResetTriStats()
{
	dwTrisProcessed = 0;
	dwTrisDrawn = 0;
}

void GlideSst::TriStats(FxU32 *pdwTrisProcessed, FxU32 *pdwTrisDrawn) const
{
	if (pdwTrisProcessed != nullptr)
	{
		*pdwTrisProcessed = dwTrisProcessed;
	}

	if (pdwTrisDrawn != nullptr)
	{
		*pdwTrisDrawn = dwTrisDrawn;
	}
}


void GlideSst::RenderBuffer(GrBuffer_t iBuffer)
{
	iRenderBuffer = iBuffer;
	if (board != nullptr)
		board->RenderBuffer(iBuffer);
}

void GlideSst::ColorMask(FxBool fRgb, FxBool fAlpha)
{
	fColorMaskRgb = fRgb;

	if (iDepthBufferMode == GR_DEPTHBUFFER_DISABLE && iColorBuffers < 3)
	{
		fAlphaBufferEnabled = fAlpha;
		fAuxWriteMask = fAlpha;
	}

	fColorMaskAlpha = fAlpha;
}

int GlideSst::BufferNumPending(void) const
{
	return 0;
}

void GlideSst::BufferSwap(int iSwapInterval)
{
	iSwapCount++;
	iLastSwapInterval = iSwapInterval;
	ReportFrameRate();

	(void)iSwapInterval;

	if (board != nullptr)
		board->BufferSwap(iSwapInterval);
	else if (display != nullptr)
	{
		display->PumpMessages();
		display->Present();
	}


#if defined(_DEBUG)
	if (board != nullptr)
	{
		board->RecordSwapInDrawLog();
	}

	if (GlideDebug())
	{
		fprintf(stderr, "swap %d\n", iSwapCount);
	}

	{
		static const char* pExportFrame = getenv("VOODOO_EXPORT_FRAME");
		static const char* pExportFolder = getenv("VOODOO_EXPORT_DIR");
		static int fExportWritten = 0;
		if (fExportWritten == 0 && pExportFrame != nullptr && pExportFrame[0] != 0
			&& pExportFolder != nullptr && pExportFolder[0] != 0
			&& iSwapCount >= atoi(pExportFrame))
		{
			fExportWritten = 1;

			if (GlideDebug())
				fprintf(stderr, "export at swap %d\n", iSwapCount);

			char strStateFile[512];
			char strTextureFile0[512];
			char strTextureFile1[512];
			snprintf(strStateFile, sizeof(strStateFile), "%sboard_%d.txt", pExportFolder, iSwapCount);
			snprintf(strTextureFile0, sizeof(strTextureFile0), "%stmu0_%d.png", pExportFolder, iSwapCount);
			snprintf(strTextureFile1, sizeof(strTextureFile1), "%stmu1_%d.png", pExportFolder, iSwapCount);

			gxExportBoardState(strStateFile, strTextureFile0, strTextureFile1, FXFALSE);
			gxCaptureBoard(pExportFolder);
		}
	}
#endif
}

void GlideSst::ReportFrameRate(void)
{
	iSwapReportCount++;

	unsigned long long qwTick = GetTickCount64();
	if (qwSwapReportTick == 0)
	{
		qwSwapReportTick = qwTick;
		return;
	}

	unsigned long long qwElapsed = qwTick - qwSwapReportTick;
	if (qwElapsed < ciSwapReportMs)
		return;

	int iFramesPerSecond = static_cast<int>((qwElapsed > 0)
		                                        ? ((unsigned long long)iSwapReportCount * 1000ULL) / qwElapsed
		                                        : 0);
	qwSwapReportTick = qwTick;
	iSwapReportCount = 0;

	if (display == nullptr || display->IsFullscreen())
		return;

	wchar_t rgwTitle[GlideSst::ciWindowTitleBufferChars];
	swprintf_s(rgwTitle, L"%s - %d fps", rgwWindowTitle, iFramesPerSecond);
	display->SetTitle(rgwTitle);
}

void GlideSst::BufferClear(GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth)
{
	int fWriteColor = (fColorMaskRgb != FXFALSE);
	int fWriteAlpha = (fAuxWriteMask != FXFALSE) && (fAlphaBufferEnabled != FXFALSE);
	int fWriteDepth = (fAuxWriteMask != FXFALSE) && !fWriteAlpha
		&& (iDepthBufferMode != GR_DEPTHBUFFER_DISABLE);

	if (!fWriteColor && !fWriteAlpha && !fWriteDepth)
		return;

	iClearCount++;

	dwClearColor = SwizzleColor(dwColor);
	bClearAlpha = bAlpha;
	wClearDepth = wDepth;

	if (board != nullptr)
		board->BufferClear(dwClearColor, bAlpha, wDepth, fWriteColor, fWriteAlpha, fWriteDepth,
			static_cast<int>(dwClipMinX), static_cast<int>(dwClipMinY),
			static_cast<int>(dwClipMaxX), static_cast<int>(dwClipMaxY));
	else if (fWriteColor)
		FillFrameBuffer(dwClearColor);
}


void GlideSst::DepthBufferMode(GrDepthBufferMode_t iMode)
{
	iDepthBufferMode = iMode;
}

void GlideSst::DepthBufferFunction(GrCmpFnc_t iFunction)
{
	iDepthBufferFunction = iFunction;
}

void GlideSst::DepthMask(FxBool bMask)
{
	iDepthMask = bMask;
	fAuxWriteMask = bMask;
}

void GlideSst::DepthBiasLevel(FxI16 iLevel)
{
	iDepthBiasLevel = iLevel;
}

void GlideSst::AlphaBlendFunction(GrAlphaBlendFnc_t iRgbSource, GrAlphaBlendFnc_t iRgbDest,
	GrAlphaBlendFnc_t iAlphaSource, GrAlphaBlendFnc_t iAlphaDest)
{
	if (iAlphaSource != GR_BLEND_ONE && iAlphaSource != GR_BLEND_ZERO)
	{
		iAlphaSource = GR_BLEND_ONE;
	}
	if (iAlphaDest != GR_BLEND_ONE && iAlphaDest != GR_BLEND_ZERO)
	{
		iAlphaDest = GR_BLEND_ZERO;
	}

	iAlphaBlendRgbSource = iRgbSource;
	iAlphaBlendRgbDest = iRgbDest;
	iAlphaBlendAlphaSource = iAlphaSource;
	iAlphaBlendAlphaDest = iAlphaDest;
}

void GlideSst::AlphaCombine(GrCombineFunction_t iFunction, GrCombineFactor_t iFactor,
	GrCombineLocal_t iLocal, GrCombineOther_t iOther, FxBool bInvert)
{
	iAlphaCombineFunction = iFunction;
	iAlphaCombineFactor = iFactor;
	iAlphaCombineLocal = iLocal;
	iAlphaCombineOther = iOther;
	bAlphaCombineInvert = bInvert;
}

void GlideSst::AlphaControlsITRGBLighting(FxBool bEnable)
{
	fAlphaControlsITRGBLighting = bEnable;
}

void GlideSst::AlphaTestFunction(GrCmpFnc_t iFunction)
{
	iAlphaTestFunction = iFunction;
}

void GlideSst::AlphaTestReferenceValue(GrAlpha_t bValue)
{
	iAlphaTestReferenceValue = bValue;
}

void GlideSst::ChromakeyMode(GrChromakeyMode_t iMode)
{
	iChromakeyMode = iMode;
}

void GlideSst::ChromakeyValue(GrColor_t dwValue)
{
	dwChromakeyValue = SwizzleColor(dwValue);
}

void GlideSst::ClipWindow(FxU32 dwMinX, FxU32 dwMinY, FxU32 dwMaxX, FxU32 dwMaxY)
{
	dwClipMinX = dwMinX;
	dwClipMinY = dwMinY;
	dwClipMaxX = dwMaxX;
	dwClipMaxY = dwMaxY;
}

void GlideSst::ColorCombine(GrCombineFunction_t iFunction, GrCombineFactor_t iFactor,
	GrCombineLocal_t iLocal, GrCombineOther_t iOther, FxBool bInvert)
{
	iColorCombineRgbFunction = iFunction;
	iColorCombineRgbFactor = iFactor;
	iColorCombineLocal = iLocal;
	iColorCombineOther = iOther;
	bColorCombineInvert = bInvert;
}

void GlideSst::ColorCombineDelta0Mode(FxBool bDelta0Mode)
{
	bColorCombineDelta0Mode = bDelta0Mode;
}

void GlideSst::CullMode(GrCullMode_t iMode)
{
	iCullMode = iMode;
}

void GlideSst::ConstantColorValue(GrColor_t dwValue)
{
	dwConstantColor = SwizzleColor(dwValue);
}

void GlideSst::ConstantColorValue4(float fAlpha, float fRed, float fGreen, float fBlue)
{
	dwConstantColor = (static_cast<GrColor_t>(static_cast<unsigned int>(fAlpha * 255.0f)) << 24)
		| (static_cast<GrColor_t>(static_cast<unsigned int>(fRed * 255.0f)) << 16)
		| (static_cast<GrColor_t>(static_cast<unsigned int>(fGreen * 255.0f)) << 8)
		| static_cast<GrColor_t>(static_cast<unsigned int>(fBlue * 255.0f));
}

void GlideSst::DisableAllEffects(void)
{
	iDepthBufferMode = GR_DEPTHBUFFER_DISABLE;
	iDepthBufferFunction = GR_CMP_ALWAYS;
	iDepthMask = FXFALSE;
	iAlphaTestFunction = GR_CMP_ALWAYS;
	iChromakeyMode = GR_CHROMAKEY_DISABLE;
	iCullMode = GR_CULL_DISABLE;
	iDitherMode = GR_DITHER_DISABLE;
	iFogMode = GR_FOG_DISABLE;
}

void GlideSst::DitherMode(GrDitherMode_t iMode)
{
	iDitherMode = iMode;
}

void GlideSst::FogColorValue(GrColor_t dwColorValue)
{
	dwFogColor = SwizzleColor(dwColorValue);
}

void GlideSst::FogMode(GrFogMode_t iMode)
{
	iFogMode = iMode;
}

void GlideSst::FogTable(const GrFog_t *ptrTable)
{
	if (ptrTable != nullptr)
	{
		memcpy(rgbFogTable, ptrTable, sizeof(rgbFogTable));
	}

	iFogTableCount++;
}

void GlideSst::GammaCorrectionValue(float fValue)
{
	fGammaCorrection = fValue;
	if (display != nullptr)
	{
		display->SetScanOutGamma(fValue);
	}
}

void GlideSst::Splash(float fX, float fY, float fWidth, float fHeight, FxU32 dwFrame)
{
	dwSplashFrame = dwFrame;
}

GrColor_t GlideSst::SwizzleColor(GrColor_t dwColor) const
{
	FxU32 dwRed = 0;
	FxU32 dwGreen = 0;
	FxU32 dwBlue = 0;
	FxU32 dwAlpha = 0;
	GrColor_t dwSwizzled = dwColor;

	switch (iWindowColorFormat)
	{
	case GR_COLORFORMAT_ARGB:
		break;

	case GR_COLORFORMAT_ABGR:
		dwRed = (dwSwizzled & 0x000000ff) << 16;
		dwBlue = (dwSwizzled & 0x00ff0000) >> 16;
		dwSwizzled &= 0xff00ff00;
		dwSwizzled |= dwRed | dwBlue;
		break;

	case GR_COLORFORMAT_RGBA:
		dwBlue = (dwSwizzled & 0x0000ff00) >> 8;
		dwGreen = (dwSwizzled & 0x00ff0000) >> 8;
		dwRed = (dwSwizzled & 0xff000000) >> 8;
		dwAlpha = (dwSwizzled & 0x000000ff) << 24;
		dwSwizzled = dwAlpha | dwRed | dwGreen | dwBlue;
		break;

	case GR_COLORFORMAT_BGRA:
		dwBlue = (dwSwizzled & 0xff000000) >> 24;
		dwGreen = (dwSwizzled & 0x00ff0000) >> 8;
		dwRed = (dwSwizzled & 0x0000ff00) << 8;
		dwAlpha = (dwSwizzled & 0x000000ff) << 24;
		dwSwizzled = dwAlpha | dwRed | dwGreen | dwBlue;
		break;
	}

	return dwSwizzled;
}

static void ReportTextureFailure(const GlideSst& sst, const char* pName, const char* pText)
{
	char rgchMessage[256];
	sprintf_s(rgchMessage, "%s: %s.\n", pName, pText);
#if defined(_DEBUG)
	fprintf(stderr, "%s", rgchMessage);
#endif
	if (sst.pfnErrorCallback != nullptr) {
		sst.pfnErrorCallback(rgchMessage, FXTRUE);
	}
}

static FxBool TextureDownloadAddressOk(const GlideSst& sst, const char* pName, FxU32 dwStartAddress,
	FxU32 dwSize)
{
	if (dwStartAddress + dwSize > sst.TmuMemoryBytes()) {
		ReportTextureFailure(sst, pName, "insufficient texture ram at startAddress");
		return FXFALSE;
	}
	if (dwStartAddress & 0x7) {
		ReportTextureFailure(sst, pName, "unaligned startAddress");
		return FXFALSE;
	}
	if ((dwStartAddress < 0x200000) && (dwStartAddress + dwSize > 0x200000)) {
		ReportTextureFailure(sst, pName, "mipmap cannot span 2 Mbyte boundary");
		return FXFALSE;
	}
	return FXTRUE;
}

static FxBool TextureDownloadLevelOk(const GlideSst& sst, const char* pName, FxU32 dwStartAddress,
	int iThisLod, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd, const void* pvData,
	int iLastRow)
{
	(void)iFormat;

	if (dwEvenOdd > 0x3 || dwEvenOdd == 0) {
		ReportTextureFailure(sst, pName, "evenOdd mask invalid");
		return FXFALSE;
	}
	if (iThisLod > GR_LOD_1) {
		ReportTextureFailure(sst, pName, "thisLod invalid");
		return FXFALSE;
	}
	if (iLargeLod > GR_LOD_1) {
		ReportTextureFailure(sst, pName, "largeLod invalid");
		return FXFALSE;
	}
	if (iThisLod < iLargeLod) {
		ReportTextureFailure(sst, pName, "thisLod may not be larger than largeLod");
		return FXFALSE;
	}
	if (iAspectRatio > GR_ASPECT_1x8 || iAspectRatio < GR_ASPECT_8x1) {
		ReportTextureFailure(sst, pName, "aspectRatio invalid");
		return FXFALSE;
	}
	if (pvData == nullptr) {
		ReportTextureFailure(sst, pName, "invalid data pointer");
		return FXFALSE;
	}

	int w = 0, h = 0;
	Voodoo2MipMapHostWH(iAspectRatio, iThisLod, &w, &h);
	if (iLastRow >= h) {
		ReportTextureFailure(sst, pName, "invalid end row");
		return FXFALSE;
	}

	FxU32 dwSize = Voodoo2TextureMemRequired(iThisLod, iThisLod, iAspectRatio, iFormat, dwEvenOdd);
	return TextureDownloadAddressOk(sst, pName, dwStartAddress, dwSize);
}


FxU32 GlideSst::TexMinAddress(GrChipID_t iChip) const
{
	(void)iChip;

	return 0;
}

FxU32 GlideSst::TexMaxAddress(GrChipID_t iChip) const
{
	(void)iChip;

	return TmuMemoryBytes() - 8u;
}

void GlideSst::TexNCCTable(GrChipID_t iChip, GrNCCTable_t iTable)
{
	tmuState[ChipIndex(iChip)].iNccTable = iTable;
	if (board != nullptr)
		board->TmuNccTable(ChipIndex(iChip), iTable);
}

void GlideSst::TexSource(GrChipID_t iChip, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo *ptrInfo)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->dwStartAddress = dwStartAddress;
	ptrTmu->dwEvenOdd = dwEvenOdd;
	if (ptrInfo != nullptr)
	{
		ptrTmu->tSourceInfo = *ptrInfo;
	}

	iSourceCount++;

	if (board != nullptr)
		board->TextureSource(ChipIndex(iChip), dwStartAddress, dwEvenOdd, ptrInfo, ptrTmu->iNccTable);
}

void GlideSst::TexClampMode(GrChipID_t iChip, GrTextureClampMode_t iSClampMode, GrTextureClampMode_t iTClampMode)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->sClampMode = iSClampMode;
	ptrTmu->tClampMode = iTClampMode;
}

void GlideSst::TexCombine(GrChipID_t iChip, GrCombineFunction_t iRgbFunction, GrCombineFactor_t iRgbFactor,
	GrCombineFunction_t iAlphaFunction, GrCombineFactor_t iAlphaFactor,
	FxBool bRgbInvert, FxBool bAlphaInvert)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->rgbCombineFunction = iRgbFunction;
	ptrTmu->rgbCombineFactor = iRgbFactor;
	ptrTmu->alphaCombineFunction = iAlphaFunction;
	ptrTmu->alphaCombineFactor = iAlphaFactor;
	ptrTmu->fRgbCombineInvert = bRgbInvert;
	ptrTmu->fAlphaCombineInvert = bAlphaInvert;
}

void GlideSst::TexCombineFunction(GrChipID_t iChip, GrTextureCombineFnc_t iFunction)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->combineFunction = iFunction;

	struct GuTexCombineShorthand {
		GrCombineFunction_t rgbFunction;
		GrCombineFactor_t rgbFactor;
		GrCombineFunction_t alphaFunction;
		GrCombineFactor_t alphaFactor;
		FxBool bRgbInvert;
		FxBool bAlphaInvert;
	};
	static const GuTexCombineShorthand ciShorthand[] = {
		 { GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL, GR_COMBINE_FACTOR_ONE, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
			GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL, GR_COMBINE_FACTOR_ONE,
			GR_COMBINE_FUNCTION_SCALE_OTHER_MINUS_LOCAL, GR_COMBINE_FACTOR_ONE, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_ONE_MINUS_DETAIL_FACTOR,
			GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_ONE_MINUS_DETAIL_FACTOR, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_DETAIL_FACTOR,
			GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_DETAIL_FACTOR, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_ONE_MINUS_LOD_FRACTION,
			GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_ONE_MINUS_LOD_FRACTION, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_LOD_FRACTION,
			GR_COMBINE_FUNCTION_BLEND, GR_COMBINE_FACTOR_LOD_FRACTION, FXFALSE, FXFALSE },
		 { GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE,
			GR_COMBINE_FUNCTION_ZERO, GR_COMBINE_FACTOR_NONE, FXTRUE, FXTRUE },
	};

	if (iFunction >= 0 && iFunction < static_cast<int>(sizeof(ciShorthand) / sizeof(ciShorthand[0]))) {
		const GuTexCombineShorthand* ptrShorthand = &ciShorthand[iFunction];
		ptrTmu->rgbCombineFunction = ptrShorthand->rgbFunction;
		ptrTmu->rgbCombineFactor = ptrShorthand->rgbFactor;
		ptrTmu->alphaCombineFunction = ptrShorthand->alphaFunction;
		ptrTmu->alphaCombineFactor = ptrShorthand->alphaFactor;
		ptrTmu->fRgbCombineInvert = ptrShorthand->bRgbInvert;
		ptrTmu->fAlphaCombineInvert = ptrShorthand->bAlphaInvert;
	}
}

void GlideSst::TexDetailControl(GrChipID_t iChip, int iLodBias, FxU8 bDetailScale, float fDetailMax)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	if (iLodBias < -32) iLodBias = -32;
	if (iLodBias > 31) iLodBias = 31;
	if (bDetailScale > 7) bDetailScale = 7;
	if (fDetailMax < 0.0f) fDetailMax = 0.0f;
	if (fDetailMax > 1.0f) fDetailMax = 1.0f;

	ptrTmu->iDetailBias = iLodBias;
	ptrTmu->bDetailScale = bDetailScale;
	ptrTmu->fDetailMax = fDetailMax;
}

void GlideSst::TexFilterMode(GrChipID_t iChip, GrTextureFilterMode_t iMinFilterMode, GrTextureFilterMode_t iMagFilterMode)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->minFilterMode = iMinFilterMode;
	ptrTmu->magFilterMode = iMagFilterMode;
}

void GlideSst::TexLodBiasValue(GrChipID_t iChip, float fBias)
{
	tmuState[ChipIndex(iChip)].fLodBias = fBias;
}

void GlideSst::TexDownloadMipMap(GrChipID_t iChip, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo *ptrInfo)
{
	const char* pName = "grTexDownloadMipMap";
	if (ptrInfo == nullptr) {
		ReportTextureFailure(*this, pName, "info invalid");
		return;
	}
	if (dwEvenOdd > 0x3) {
		ReportTextureFailure(*this, pName, "evenOdd mask invalid");
		return;
	}

	FxU32 dwSize = Voodoo2TextureMemRequired(ptrInfo->smallLod, ptrInfo->largeLod, ptrInfo->aspectRatio,
		ptrInfo->format, dwEvenOdd);
	if (!TextureDownloadAddressOk(*this, pName, dwStartAddress, dwSize))
		return;

	if (board != nullptr)
		board->TextureDownloadMipMap(ChipIndex(iChip), dwStartAddress, dwEvenOdd, ptrInfo);

	iMipMapCount++;
}

void GlideSst::TexDownloadMipMapLevel(GrChipID_t iChip, FxU32 dwStartAddress, GrLOD_t thisLod,
	GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t iFormat,
	FxU32 dwEvenOdd, void *pvData)
{
	int w = 0, h = 0;
	Voodoo2MipMapHostWH(aspectRatio, thisLod, &w, &h);

	TexDownloadMipMapLevelPartial(iChip, dwStartAddress, thisLod, largeLod, aspectRatio, iFormat,
		dwEvenOdd, pvData, 0, h - 1);
}

void GlideSst::TexDownloadMipMapLevelPartial(GrChipID_t iChip, FxU32 dwStartAddress, GrLOD_t thisLod,
	GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t iFormat,
	FxU32 dwEvenOdd, void *pvData, int iStart, int iEnd)
{
	if (!TextureDownloadLevelOk(*this, "grTexDownloadMipMapLevelPartial", dwStartAddress, thisLod,
		largeLod, aspectRatio, iFormat, dwEvenOdd, pvData, iEnd))
		return;

	if (board != nullptr)
		board->TextureDownloadMipMapLevel(ChipIndex(iChip), dwStartAddress, thisLod, largeLod,
			aspectRatio, iFormat, dwEvenOdd, pvData, iStart, iEnd);
}

void GlideSst::TexDownloadTable(GrChipID_t iChip, GrTexTable_t iTableKind, void *pvTable)
{
	if (board != nullptr) {
		int iLast = (iTableKind == GR_TEXTABLE_PALETTE) ? 255 : 11;
		board->TableDownload(ChipIndex(iChip), iTableKind, pvTable, 0, iLast);
	}

	iTableCount++;
	iLastTableKind = iTableKind;
}

void GlideSst::TexDownloadTablePartial(GrChipID_t iChip, GrTexTable_t iTableKind, void *pvTable,
	int iStart, int iEnd)
{
	if (board != nullptr)
		board->TableDownload(ChipIndex(iChip), iTableKind, pvTable, iStart, iEnd);

	iTableCount++;
	iLastTableKind = iTableKind;
}

void GlideSst::TexMipMapMode(GrChipID_t iChip, GrMipMapMode_t iMode, FxBool bLodBlend)
{
	GlideTmuState* ptrTmu = &tmuState[ChipIndex(iChip)];

	ptrTmu->mipMapMode = iMode;
	ptrTmu->fLodBlend = bLodBlend;
}

void GlideSst::TexMultibase(GrChipID_t iChip, FxBool bEnable)
{
	tmuState[ChipIndex(iChip)].fMultibase = bEnable;
}

void GlideSst::TexMultibaseAddress(GrChipID_t iChip, GrTexBaseRange_t iRange, FxU32 dwStartAddress,
	FxU32 dwEvenOdd, const GrTexInfo *ptrInfo)
{
	if (board != nullptr && ptrInfo != nullptr) {
		int iBaseRange = static_cast<int>(iRange);
		if (iBaseRange < 0 || iBaseRange >= 4) {
			iBaseRange = 0;
		}
		board->TextureRegisterChain(ChipIndex(iChip), dwStartAddress, dwEvenOdd, ptrInfo->largeLod,
			ptrInfo->smallLod, ptrInfo->aspectRatio, ptrInfo->format, iBaseRange);
	}
}

void GlideSst::CheckForRoom(FxI32 iCount)
{
	(void)iCount;
}

static void ReportMipMapFailure(const GlideSst& sst, const char* pText)
{
	if (sst.pfnErrorCallback != nullptr) {
		sst.pfnErrorCallback(pText, FXTRUE);
	}
}


GrMipMapId_t GlideSst::MipMapAllocate(GrChipID_t iChip, FxU8 bOddEvenMask, int iWidth, int iHeight,
	GrTextureFormat_t iFormat, GrMipMapMode_t iMipMapMode, GrLOD_t iSmallLod, GrLOD_t iLargeLod,
	GrAspectRatio_t iAspect, GrTextureClampMode_t iSClampMode, GrTextureClampMode_t iTClampMode,
	GrTextureFilterMode_t iMinFilterMode, GrTextureFilterMode_t iMagFilterMode,
	float fLodBias, FxBool bTrilinear)
{
	int iUnit = ChipIndex(iChip);
	GlideTmuState* ptrTmu = &tmuState[iUnit];

	if (iSmallLod < iLargeLod) {
		ReportMipMapFailure(*this, "guTexAllocateMemory: smallest_lod is larger than large_lod");
		return GR_NULL_MIPMAP_HANDLE;
	}

	FxU32 dwEvenOdd = (FxU32)bOddEvenMask;
	if (dwEvenOdd == 0 || dwEvenOdd > GR_MIPMAPLEVELMASK_BOTH) {
		ReportMipMapFailure(*this, "guTexAllocateMemory: invalid evenOdd mask");
		dwEvenOdd = GR_MIPMAPLEVELMASK_BOTH;
	}
	if (iAspect < GR_ASPECT_8x1 || iAspect > GR_ASPECT_1x8) {
		iAspect = GR_ASPECT_1x1;
	}

	FxU32 dwMemRequired = Voodoo2TextureMemRequired(iSmallLod, iLargeLod, iAspect, iFormat, dwEvenOdd);

	if (ptrTmu->dwFreeMemBase < ciTextureWindow &&
		ptrTmu->dwFreeMemBase + dwMemRequired > ciTextureWindow) {
		ptrTmu->dwFreeMemBase = ciTextureWindow;
	}

	if (MipMapMemQueryAvail(iUnit) < dwMemRequired) {
		return GR_NULL_MIPMAP_HANDLE;
	}
	if (dwFreeMipMapId >= static_cast<FxU32>(ciMipMapCount)) {
		return GR_NULL_MIPMAP_HANDLE;
	}

	GrMipMapId_t mmid = dwFreeMipMapId++;

	FxU32 dwBaseAddress = Voodoo2TexCalcBaseAddress(ptrTmu->dwFreeMemBase, iLargeLod, iAspect, iFormat, dwEvenOdd);

	ptrTmu->dwFreeMemBase += dwMemRequired;

	FxU32 dwLodBias = FloatLodToFixedLod(fLodBias);
	FxU32 dwTlod = LevelOfDetailRegister(iLargeLod, (iMipMapMode == GR_MIPMAP_DISABLE) ? iLargeLod : iSmallLod,
		iAspect, dwEvenOdd, dwLodBias, bTrilinear, bOddEvenMask);
	FxU32 dwTexMode = TextureModeRegister(iFormat, iMipMapMode, iSClampMode, iTClampMode,
		iMinFilterMode, iMagFilterMode, bTrilinear);

	GrMipMapInfo* ptrInfo = &rgMipMapInfo[mmid];
	ptrInfo->sst = iBoardSelected;
	ptrInfo->valid = FXTRUE;
	ptrInfo->width = iWidth;
	ptrInfo->height = iHeight;
	ptrInfo->aspect_ratio = iAspect;
	ptrInfo->data = nullptr;
	ptrInfo->format = iFormat;
	ptrInfo->mipmap_mode = iMipMapMode;
	ptrInfo->magfilter_mode = iMagFilterMode;
	ptrInfo->minfilter_mode = iMinFilterMode;
	ptrInfo->s_clamp_mode = iSClampMode;
	ptrInfo->t_clamp_mode = iTClampMode;
	ptrInfo->tLOD = dwTlod;
	ptrInfo->tTextureMode = dwTexMode;
	ptrInfo->lod_bias = dwLodBias;
	ptrInfo->lod_min = iSmallLod;
	ptrInfo->lod_max = iLargeLod;
	ptrInfo->tmu = iUnit;
	ptrInfo->odd_even_mask = dwEvenOdd;
	ptrInfo->tmu_base_address = dwBaseAddress;
	ptrInfo->trilinear = bTrilinear;

	iMipMapCount++;

	return mmid;
}

FxBool GlideSst::MipMapChangeAttributes(GrMipMapId_t mmid, int iWidth, int iHeight, GrTextureFormat_t iFormat,
	GrMipMapMode_t iMipMapMode, GrLOD_t iSmallLod, GrLOD_t iLargeLod, GrAspectRatio_t iAspect,
	GrTextureClampMode_t iSClampMode, GrTextureClampMode_t iTClampMode,
	GrTextureFilterMode_t iMinFilterMode, GrTextureFilterMode_t iMagFilterMode)
{
	if (mmid == GR_NULL_MIPMAP_HANDLE || mmid >= dwFreeMipMapId) {
		return FXFALSE;
	}

	GrMipMapInfo* ptrInfo = &rgMipMapInfo[mmid];

	if (iFormat != -1) {
		ptrInfo->format = iFormat;
	}
	if (iMipMapMode != -1) {
		ptrInfo->mipmap_mode = iMipMapMode;
	}
	if (iSmallLod != -1) {
		ptrInfo->lod_min = iSmallLod;
	}
	if (iLargeLod != -1) {
		ptrInfo->lod_max = iLargeLod;
	}
	if (iMinFilterMode != -1) {
		ptrInfo->minfilter_mode = iMinFilterMode;
	}
	if (iMagFilterMode != -1) {
		ptrInfo->magfilter_mode = iMagFilterMode;
	}
	if (iSClampMode != -1) {
		ptrInfo->s_clamp_mode = iSClampMode;
	}
	if (iTClampMode != -1) {
		ptrInfo->t_clamp_mode = iTClampMode;
	}
	if (iAspect != -1) {
		ptrInfo->aspect_ratio = iAspect;
	}
	if (iWidth != -1) {
		ptrInfo->width = iWidth;
	}
	if (iHeight != -1) {
		ptrInfo->height = iHeight;
	}

	ptrInfo->tTextureMode = TextureModeRegister(ptrInfo->format, ptrInfo->mipmap_mode, ptrInfo->s_clamp_mode,
		ptrInfo->t_clamp_mode, ptrInfo->minfilter_mode, ptrInfo->magfilter_mode, ptrInfo->trilinear);
	ptrInfo->tLOD = LevelOfDetailRegister(ptrInfo->lod_max,
		(ptrInfo->mipmap_mode == GR_MIPMAP_DISABLE) ? ptrInfo->lod_max : ptrInfo->lod_min,
		ptrInfo->aspect_ratio, ptrInfo->odd_even_mask, ptrInfo->lod_bias, ptrInfo->trilinear,
		static_cast<FxU8>(ptrInfo->odd_even_mask));

	return FXTRUE;
}

GrMipMapId_t GlideSst::MipMapCurrentMipMap(GrChipID_t iChip)
{
	return tmuState[ChipIndex(iChip)].mMipMapId;
}

GrMipMapInfo* GlideSst::MipMapAttributes(GrMipMapId_t mmid)
{
	if (mmid == GR_NULL_MIPMAP_HANDLE || mmid >= dwFreeMipMapId) {
		return nullptr;
	}

	return &rgMipMapInfo[mmid];
}

FxU32 GlideSst::MipMapMemQueryAvail(GrChipID_t iChip)
{
	FxU32 dwTotal = TmuMemoryOf(board);
	FxU32 dwUsed = tmuState[ChipIndex(iChip)].dwFreeMemBase;

	if (dwUsed > dwTotal) {
		return 0;
	}

	return dwTotal - dwUsed;
}

void GlideSst::MipMapMemReset()
{
	memset(rgMipMapInfo, 0, sizeof(rgMipMapInfo));
	dwFreeMipMapId = 0;
	iMipMapCount = 0;

	for (int iUnit = 0; iUnit < GLIDE_NUM_TMU; iUnit++) {
		tmuState[iUnit].dwFreeMemBase = 0;
		tmuState[iUnit].mMipMapId = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].rgNccMipMapId[0] = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].rgNccMipMapId[1] = GR_NULL_MIPMAP_HANDLE;
		tmuState[iUnit].iNextNccTable = 0;
	}
}

void GlideSst::MipMapDownload(GrMipMapId_t mmid, const void *pvSrc, const GuNccTable *ptrTable)
{
	if (mmid == GR_NULL_MIPMAP_HANDLE || mmid >= dwFreeMipMapId) {
		ReportMipMapFailure(*this, "guTexDownloadMipMap: invalid mip map handle passed");
		return;
	}
	if (pvSrc == nullptr) {
		return;
	}

	GrMipMapInfo* ptrInfo = &rgMipMapInfo[mmid];
	ptrInfo->data = (void*)pvSrc;
	if (ptrInfo->format == GR_TEXFMT_YIQ_422 && ptrTable != nullptr) {
		ptrInfo->ncc_table = *ptrTable;
	}

	const void* pvLevel = pvSrc;
	for (int iLod = ptrInfo->lod_max; iLod <= ptrInfo->lod_min; iLod++) {
		MipMapDownloadLevel(mmid, (GrLOD_t)iLod, &pvLevel);
	}
}

void GlideSst::MipMapDownloadLevel(GrMipMapId_t mmid, GrLOD_t iLod, const void **ppvSrc)
{
	if (mmid == GR_NULL_MIPMAP_HANDLE || mmid >= dwFreeMipMapId || ppvSrc == nullptr || *ppvSrc == nullptr) {
		return;
	}

	const GrMipMapInfo* ptrInfo = &rgMipMapInfo[mmid];
	if (iLod > ptrInfo->lod_min || iLod < ptrInfo->lod_max) {
		ReportMipMapFailure(*this, "guTexDownloadMipMapLevel: specified lod is out of range");
		return;
	}

	int iUnit = ChipIndex((GrChipID_t)ptrInfo->tmu);
	FxU32 dwStartAddress = Voodoo2TexStartAddress(ptrInfo->tmu_base_address, ptrInfo->lod_max,
		ptrInfo->aspect_ratio, ptrInfo->format, ptrInfo->odd_even_mask);

	TexDownloadMipMapLevel((GrChipID_t)iUnit, dwStartAddress, iLod, ptrInfo->lod_max,
		ptrInfo->aspect_ratio, ptrInfo->format, ptrInfo->odd_even_mask, (void*)*ppvSrc);

	int w = 0, h = 0;
	Voodoo2MipMapHostWH(ptrInfo->aspect_ratio, iLod, &w, &h);
	*ppvSrc = static_cast<const FxU8*>(*ppvSrc) + static_cast<size_t>(w) * static_cast<size_t>(h) * ((ptrInfo->format >= GR_TEXFMT_16BIT) ? 2u : 1u);
}

void GlideSst::MipMapSource(GrMipMapId_t mmid)
{
	if (mmid == GR_NULL_MIPMAP_HANDLE || mmid >= dwFreeMipMapId) {
		return;
	}

	GrMipMapInfo* ptrInfo = &rgMipMapInfo[mmid];
	int iUnit = ChipIndex((GrChipID_t)ptrInfo->tmu);
	GlideTmuState* ptrTmu = &tmuState[iUnit];

	ptrTmu->mMipMapId = mmid;

	ptrTmu->mipMapMode = ptrInfo->mipmap_mode;
	ptrTmu->sClampMode = ptrInfo->s_clamp_mode;
	ptrTmu->tClampMode = ptrInfo->t_clamp_mode;
	ptrTmu->minFilterMode = ptrInfo->minfilter_mode;
	ptrTmu->magFilterMode = ptrInfo->magfilter_mode;
	ptrTmu->fLodBlend = ptrInfo->trilinear;
	ptrTmu->fLodBias = static_cast<float>(ptrInfo->lod_bias) / 4.0f;
	ptrTmu->dwStartAddress = Voodoo2TexStartAddress(ptrInfo->tmu_base_address, ptrInfo->lod_max,
		ptrInfo->aspect_ratio, ptrInfo->format, ptrInfo->odd_even_mask);
	ptrTmu->dwEvenOdd = ptrInfo->odd_even_mask;
	ptrTmu->tSourceInfo.smallLod = ptrInfo->lod_min;
	ptrTmu->tSourceInfo.largeLod = ptrInfo->lod_max;
	ptrTmu->tSourceInfo.aspectRatio = ptrInfo->aspect_ratio;
	ptrTmu->tSourceInfo.format = ptrInfo->format;
	ptrTmu->tSourceInfo.data = ptrInfo->data;

	if (ptrInfo->format == GR_TEXFMT_YIQ_422 || ptrInfo->format == GR_TEXFMT_AYIQ_8422) {
		int iTable;
		if (ptrTmu->rgNccMipMapId[0] == mmid) {
			iTable = 0;
		}
		else if (ptrTmu->rgNccMipMapId[1] == mmid) {
			iTable = 1;
		}
		else {
			iTable = ptrTmu->iNextNccTable;
			if (board != nullptr) {
				board->TableDownload(iUnit, (iTable == 0) ? GR_TEXTABLE_NCC0 : GR_TEXTABLE_NCC1,
					&ptrInfo->ncc_table, 0, 11);
			}
			ptrTmu->rgNccMipMapId[iTable] = mmid;
			ptrTmu->iNextNccTable = (iTable == 0) ? 1 : 0;
		}
		ptrTmu->iNccTable = iTable;
	}

	iSourceCount++;

	if (board != nullptr) {
		board->TextureSource(iUnit, ptrTmu->dwStartAddress, ptrTmu->dwEvenOdd, &ptrTmu->tSourceInfo,
			ptrTmu->iNccTable);
	}
}


int GlideSst::LfbLock(GrLock_t iType, GrBuffer_t iBuffer, GrLfbWriteMode_t iWriteMode,
	GrOriginLocation_t iOriginLocation, FxBool bPixelPipeline, GrLfbInfo_t *ptrInfo)
{

	if (ptrInfo == nullptr)
		return FXFALSE;

	iLockCount++;
	iLastLockType = iType;
	iLastLockBuffer = iBuffer;
	iLastLockWriteMode = iWriteMode;
	iLastLockOrigin = iOriginLocation;
	bLastLockPixelPipeline = bPixelPipeline;

	if (board == nullptr)
		return FXFALSE;

	return board->LfbLock(iType, iBuffer, iWriteMode, iOriginLocation, bPixelPipeline ? 1 : 0, ptrInfo);
}

int GlideSst::LfbUnlock(GrLock_t iType, GrBuffer_t iBuffer)
{
	iUnlockCount++;
	iLastUnlockType = iType;
	iLastUnlockBuffer = iBuffer;

	if (board == nullptr)
		return FXTRUE;

	return board->LfbUnlock(iType, iBuffer);
}

void GlideSst::LfbConstantAlpha(GrAlpha_t bAlpha)
{
	bLfbConstantAlpha = bAlpha;
}

void GlideSst::LfbConstantDepth(FxU16 wDepth)
{
	wLfbConstantDepth = wDepth;
}

void GlideSst::LfbWriteColorSwizzle(FxBool fSwizzleBytes, FxBool fSwapWords)
{
	fLfbSwizzleBytes = fSwizzleBytes;
	fLfbSwapWords = fSwapWords;
}

void GlideSst::LfbWriteColorFormat(GrColorFormat_t iColorFormat)
{
	iLfbWriteColorFormat = iColorFormat;
}

int GlideSst::LfbWriteRegion(GrBuffer_t iBuffer, FxU32 dwX, FxU32 dwY, GrLfbSrcFmt_t iFormat,
	FxU32 dwWidth, FxU32 dwHeight, FxI32 iStride, void *pvData)
{
	if (board == nullptr)
		return FXTRUE;

	return board->LfbWriteRegion(*this, iBuffer, dwX, dwY, iFormat, dwWidth, dwHeight, iStride, pvData);
}

int GlideSst::LfbReadRegion(GrBuffer_t iBuffer, FxU32 dwX, FxU32 dwY, FxU32 dwWidth, FxU32 dwHeight,
	FxU32 dwStride, void *pvData)
{
	if (board == nullptr)
		return FXTRUE;

	return board->LfbReadRegion(iBuffer, dwX, dwY, dwWidth, dwHeight, dwStride, pvData);
}


static int FanTriangleIndices(const int* rgiList, int iStep, int iVertexCount, int rgIndices[3])
{
	rgIndices[0] = (rgiList != nullptr) ? rgiList[0] : 0;
	rgIndices[1] = (rgiList != nullptr) ? rgiList[iStep] : iStep;
	rgIndices[2] = (rgiList != nullptr) ? rgiList[iStep + 1] : iStep + 1;
	for (int i = 0; i < 3; i++) {
		if (rgIndices[i] < 0 || rgIndices[i] >= iVertexCount) {
			return 0;
		}
	}
	return 1;
}

void GlideSst::DrawPoint(const GrVertex *ptrPoint)
{
	dwPointsDrawn++;

	if (board != nullptr && ptrPoint != nullptr)
		board->Draw(*this, ptrPoint, 1, 16);
}

void GlideSst::DrawLine(const GrVertex *ptrV1, const GrVertex *ptrV2)
{
	dwLinesDrawn++;

	if (board != nullptr && ptrV1 != nullptr && ptrV2 != nullptr) {
		GrVertex rgVerts[2] = { *ptrV1, *ptrV2 };
		board->Draw(*this, rgVerts, 2, 16);
	}
}

void GlideSst::DrawTriangle(const GrVertex *ptrA, const GrVertex *ptrB, const GrVertex *ptrC)
{
	dwTrisProcessed++;

	if (board != nullptr && ptrA != nullptr && ptrB != nullptr && ptrC != nullptr) {
		GrVertex rgVerts[3] = { *ptrA, *ptrB, *ptrC };
		board->Draw(*this, rgVerts, 3, 0);
	}
}

void GlideSst::DrawPolygon(int iVertexCount, const int *rgiList, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	if (board == nullptr || rgVertices == nullptr || rgiList == nullptr) {
		return;
	}

	for (int i = 1; i < iVertexCount - 1; i++) {
		int rgIndex[3];
		if (FanTriangleIndices(rgiList, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		board->Draw(*this, rgVerts, 3, 0);
	}
}

void GlideSst::DrawPolygonVertexList(int iVertexCount, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	if (board == nullptr || rgVertices == nullptr) {
		return;
	}

	for (int i = 1; i < iVertexCount - 1; i++) {
		int rgIndex[3];
		if (FanTriangleIndices(nullptr, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		board->Draw(*this, rgVerts, 3, 0);
	}
}

void GlideSst::DrawPlanarFan(int iVertexCount, const int *rgiList, const GrVertex *rgVertices)
{
	if (board == nullptr || rgVertices == nullptr) {
		return;
	}

	int rgIndex[3];
	int i = 1;
	for (; i < iVertexCount - 1; i++) {
		if (FanTriangleIndices(rgiList, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		const int iSetupResult = board->Draw(*this, rgVerts, 3, 0);
		if (iSetupResult > 0) {
			break;
		}
		if (iSetupResult < 0) {
			return;
		}
	}

	for (i = i + 1; i < iVertexCount - 1; i++) {
		if (FanTriangleIndices(rgiList, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		board->Draw(*this, rgVerts, 3, ciKeepGradients);
	}
}

void GlideSst::DrawPlanarPolygon(int iVertexCount, const int *rgiList, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	if (rgiList == nullptr) {
		return;
	}

	DrawPlanarFan(iVertexCount, rgiList, rgVertices);
}

void GlideSst::DrawPlanarPolygonVertexList(int iVertexCount, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	DrawPlanarFan(iVertexCount, nullptr, rgVertices);
}

void GlideSst::AADrawLine(const GrVertex *ptrV1, const GrVertex *ptrV2)
{
	dwLinesDrawn++;

	if (board != nullptr && ptrV1 != nullptr && ptrV2 != nullptr) {
		GrVertex rgVerts[2] = { *ptrV1, *ptrV2 };
		board->Draw(*this, rgVerts, 2, 16 | 32);
	}
}

void GlideSst::AADrawPoint(const GrVertex *ptrPoint)
{
	dwPointsDrawn++;

	if (board != nullptr && ptrPoint != nullptr)
		board->Draw(*this, ptrPoint, 1, 16 | 8);
}

void GlideSst::AADrawPolygon(int iVertexCount, const int *rgiList, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	if (board == nullptr || rgVertices == nullptr || rgiList == nullptr) {
		return;
	}

	for (int i = 1; i < iVertexCount - 1; i++) {
		int rgIndex[3];
		if (FanTriangleIndices(rgiList, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		int iAaMask = 2;
		if (i == 1) {
			iAaMask |= 1;
		}
		if (i == iVertexCount - 2) {
			iAaMask |= 4;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		board->Draw(*this, rgVerts, 3, iAaMask);
	}
}

void GlideSst::AADrawPolygonVertexList(int iVertexCount, const GrVertex *rgVertices)
{
	dwPolygonsDrawn++;

	if (board == nullptr || rgVertices == nullptr) {
		return;
	}

	for (int i = 1; i < iVertexCount - 1; i++) {
		int rgIndex[3];
		if (FanTriangleIndices(nullptr, i, iVertexCount, rgIndex) == 0) {
			continue;
		}
		int iAaMask = 2;
		if (i == 1) {
			iAaMask |= 1;
		}
		if (i == iVertexCount - 2) {
			iAaMask |= 4;
		}
		GrVertex rgVerts[3] = { rgVertices[rgIndex[0]], rgVertices[rgIndex[1]], rgVertices[rgIndex[2]] };
		board->Draw(*this, rgVerts, 3, iAaMask);
	}
}

void GlideSst::AADrawTriangle(const GrVertex *ptrA, const GrVertex *ptrB, const GrVertex *ptrC,
	FxBool bAbAntialias, FxBool bBcAntialias, FxBool bCaAntialias)
{
	dwTrisProcessed++;

	if (board == nullptr || ptrA == nullptr || ptrB == nullptr || ptrC == nullptr)
		return;

	int iAaMask = (bAbAntialias ? 1 : 0) | (bBcAntialias ? 2 : 0) | (bCaAntialias ? 4 : 0);
	GrVertex rgVerts[3] = { *ptrA, *ptrB, *ptrC };
	board->Draw(*this, rgVerts, 3, iAaMask);
}

void GlideSst::FillFrameBuffer(GrColor_t dwColor)
{
	if (display == nullptr)
	{
		return;
	}

	display->FillSource(dwColor);
}


void GLIDE_API grGlideInit(void)
{
	GLIDE_LOG_NAME("grGlideInit");

	GlideSst::Current().Init();
}

FxBool GLIDE_API grSstQueryHardware(GrHwConfiguration *ptrHardwareConfig)
{
	GLIDE_LOG_NAME("grSstQueryHardware");

	return GlideSst::Current().QueryHardware(ptrHardwareConfig);
}

void GLIDE_API grSstSelect(int iBoard)
{
	GLIDE_LOG_CALL("grSstSelect", 1, (unsigned int) iBoard);

	GlideSst::Current().Select(iBoard);
}

FxBool GLIDE_API grSstWinOpen(FxU32 dwWindow, GrScreenResolution_t iResolution, GrScreenRefresh_t iRefresh,
	GrColorFormat_t iColorFormat, GrOriginLocation_t iOrigin, int iColorBuffers, int iAuxBuffers)
{
	GLIDE_LOG_CALL("grSstWinOpen", 7, (unsigned int) dwWindow, (unsigned int) iResolution, (unsigned int) iRefresh, (unsigned int) iColorFormat, (unsigned int) iOrigin, (unsigned int) iColorBuffers, (unsigned int) iAuxBuffers);

	return GlideSst::Current().WinOpen(dwWindow, iResolution, iRefresh, iColorFormat, iOrigin,
		iColorBuffers, iAuxBuffers);
}

void GLIDE_API grRenderBuffer(GrBuffer_t iBuffer)
{
	GLIDE_LOG_CALL("grRenderBuffer", 1, (unsigned int) iBuffer);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().RenderBuffer(iBuffer);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDepthBufferMode(GrDepthBufferMode_t iMode)
{
	GLIDE_LOG_CALL("grDepthBufferMode", 1, (unsigned int) iMode);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DepthBufferMode(iMode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDepthBufferFunction(GrCmpFnc_t iFunction)
{
	GLIDE_LOG_CALL("grDepthBufferFunction", 1, (unsigned int) iFunction);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DepthBufferFunction(iFunction);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDepthMask(FxBool bMask)
{
	GLIDE_LOG_CALL("grDepthMask", 1, (unsigned int) bMask);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DepthMask(bMask);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexClampMode(GrChipID_t iChip, GrTextureClampMode_t iSClampMode, GrTextureClampMode_t iTClampMode)
{
	GLIDE_LOG_CALL("grTexClampMode", 3, (unsigned int) iChip, (unsigned int) iSClampMode, (unsigned int) iTClampMode);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexClampMode(iChip, iSClampMode, iTClampMode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexMipMapMode(GrChipID_t iChip, GrMipMapMode_t iMode, FxBool bLodBlend)
{
	GLIDE_LOG_CALL("grTexMipMapMode", 3, (unsigned int) iChip, (unsigned int) iMode, (unsigned int) bLodBlend);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexMipMapMode(iChip, iMode, bLodBlend);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexFilterMode(GrChipID_t iChip, GrTextureFilterMode_t iMinFilterMode, GrTextureFilterMode_t iMagFilterMode)
{
	GLIDE_LOG_CALL("grTexFilterMode", 3, (unsigned int) iChip, (unsigned int) iMinFilterMode, (unsigned int) iMagFilterMode);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexFilterMode(iChip, iMinFilterMode, iMagFilterMode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDitherMode(GrDitherMode_t iMode)
{
	GLIDE_LOG_NAME("grDitherMode");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DitherMode(iMode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grFogMode(GrFogMode_t iMode)
{
	GLIDE_LOG_CALL("grFogMode", 1, (unsigned int) iMode);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().FogMode(iMode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grFogTable(const GrFog_t rgbFogTable[])
{
	GLIDE_LOG_NAME("grFogTable");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().FogTable(rgbFogTable);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexDownloadTable(GrChipID_t iChip, GrTexTable_t iTableKind, void *pvTable)
{
	GLIDE_LOG_CALL("grTexDownloadTable", 2, (unsigned int) iChip, (unsigned int) iTableKind);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexDownloadTable(iChip, iTableKind, pvTable);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

FxBool GLIDE_API grLfbLock(GrLock_t iType, GrBuffer_t iBuffer, GrLfbWriteMode_t iWriteMode,
	GrOriginLocation_t iOrigin, FxBool bPixelPipeline, GrLfbInfo_t *ptrInfo)
{
	GLIDE_LOG_NAME("grLfbLock");

	return GlideSst::Current().LfbLock(iType, iBuffer, iWriteMode, iOrigin, bPixelPipeline, ptrInfo);
}

FxBool GLIDE_API grLfbUnlock(GrLock_t iType, GrBuffer_t iBuffer)
{
	GLIDE_LOG_NAME("grLfbUnlock");

	return GlideSst::Current().LfbUnlock(iType, iBuffer);
}

void GLIDE_API grBufferSwap(int iSwapInterval)
{
	GLIDE_LOG_CALL("grBufferSwap", 1, (unsigned int) iSwapInterval);

	GlideSst::Current().BufferSwap(iSwapInterval);

#if defined(PERFORMANCE_TEST)
	Voodoo2Board* board = GlideSst::Current().Voodoo();
	if (board != nullptr) {
		board->ProfileFrameBoundary();
	}
#endif
}

void GLIDE_API grBufferClear(GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth)
{
	GLIDE_LOG_CALL("grBufferClear", 3, (unsigned int) dwColor, (unsigned int) bAlpha, (unsigned int) wDepth);

	GlideSst::Current().BufferClear(dwColor, bAlpha, wDepth);
}


void GLIDE_API grGlideShutdown()
{
	GLIDE_LOG_NAME("grGlideShutdown");

	GlideSst::Current().Shutdown();
}

void GLIDE_API grGlideGetVersion(char version[80])
{
	GLIDE_LOG_NAME("grGlideGetVersion");

	GlideSst::Current().GetVersion(version);
}

void GLIDE_API grGlideGetState(GrState *state)
{
	GLIDE_LOG_NAME("grGlideGetState");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().GetState(state);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grGlideSetState(const GrState *state)
{
	GLIDE_LOG_NAME("grGlideSetState");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().SetState(state);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grGlideShamelessPlug(const FxBool on)
{
	GLIDE_LOG_CALL("grGlideShamelessPlug", 1, (unsigned int) on);

	GlideSst::Current().ShamelessPlug(on);
}

void GLIDE_API grHints(GrHint_t hintType, FxU32 hintMask)
{
	GLIDE_LOG_CALL("grHints", 2, (unsigned int) hintType, (unsigned int) hintMask);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().Hints(hintType, hintMask);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grErrorSetCallback(GrErrorCallbackFnc_t fnc)
{
	GLIDE_LOG_NAME("grErrorSetCallback");

	GlideSst::Current().ErrorSetCallback(fnc);
}

FxBool GLIDE_API grSstQueryBoards(GrHwConfiguration *hwconfig)
{
	GLIDE_LOG_NAME("grSstQueryBoards");

	return GlideSst::Current().QueryBoards(hwconfig);
}

void GLIDE_API grSstWinClose()
{
	GLIDE_LOG_NAME("grSstWinClose");

	GlideSst::Current().WinClose();
}

FxBool GLIDE_API grSstControl(FxU32 code)
{
	GLIDE_LOG_NAME("grSstControl");

	return GlideSst::Current().Control(code);
}

void GLIDE_API grSstOrigin(GrOriginLocation_t origin)
{
	GLIDE_LOG_CALL("grSstOrigin", 1, (unsigned int) origin);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().Origin(origin);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

FxBool GLIDE_API grSstIsBusy()
{
	GLIDE_LOG_NAME("grSstIsBusy");

	return GlideSst::Current().IsBusy();
}

FxBool GLIDE_API grSstVRetraceOn()
{
	GLIDE_LOG_NAME("grSstVRetraceOn");

	return GlideSst::Current().VRetraceOn();
}

FxU32 GLIDE_API grSstVideoLine()
{
	GLIDE_LOG_NAME("grSstVideoLine");

	return GlideSst::Current().VideoLine();
}

void GLIDE_API grSstIdle()
{
	GLIDE_LOG_NAME("grSstIdle");

	GlideSst::Current().Idle();
}

FxU32 GLIDE_API grSstScreenWidth()
{
	GLIDE_LOG_NAME("grSstScreenWidth");

	return GlideSst::Current().ScreenWidth();
}

FxU32 GLIDE_API grSstScreenHeight()
{
	GLIDE_LOG_NAME("grSstScreenHeight");

	return GlideSst::Current().ScreenHeight();
}

FxU32 GLIDE_API grSstStatus()
{
	GLIDE_LOG_NAME("grSstStatus");

	return GlideSst::Current().Status();
}

void GLIDE_API grSstPerfStats(GrSstPerfStats_t *pStats)
{
	GLIDE_LOG_NAME("grSstPerfStats");

	GlideSst::Current().PerfStats(pStats);
}

void GLIDE_API grSstResetPerfStats()
{
	GLIDE_LOG_NAME("grSstResetPerfStats");

	GlideSst::Current().ResetPerfStats();
}

void GLIDE_API grResetTriStats()
{
	GLIDE_LOG_NAME("grResetTriStats");

	GlideSst::Current().ResetTriStats();
}

void GLIDE_API grTriStats(FxU32 *trisProcessed, FxU32 *trisDrawn)
{
	GLIDE_LOG_NAME("grTriStats");

	GlideSst::Current().TriStats(trisProcessed, trisDrawn);
}

int GLIDE_API grBufferNumPending()
{
	GLIDE_LOG_NAME("grBufferNumPending");

	return GlideSst::Current().BufferNumPending();
}

void GLIDE_API grColorMask(FxBool rgb, FxBool a)
{
	GLIDE_LOG_CALL("grColorMask", 2, (unsigned int) rgb, (unsigned int) a);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ColorMask(rgb, a);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDepthBiasLevel(FxI16 level)
{
	GLIDE_LOG_CALL("grDepthBiasLevel", 1, (unsigned int) level);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DepthBiasLevel(level);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grAlphaBlendFunction(GrAlphaBlendFnc_t rgb_sf, GrAlphaBlendFnc_t rgb_df,
	GrAlphaBlendFnc_t alpha_sf, GrAlphaBlendFnc_t alpha_df)
{
	GLIDE_LOG_CALL("grAlphaBlendFunction", 4, (unsigned int) rgb_sf, (unsigned int) rgb_df, (unsigned int) alpha_sf, (unsigned int) alpha_df);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().AlphaBlendFunction(rgb_sf, rgb_df, alpha_sf, alpha_df);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grAlphaCombine(GrCombineFunction_t function, GrCombineFactor_t factor,
	GrCombineLocal_t local, GrCombineOther_t other, FxBool invert)
{
	GLIDE_LOG_CALL("grAlphaCombine", 5, (unsigned int) function, (unsigned int) factor, (unsigned int) local, (unsigned int) other, (unsigned int) invert);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().AlphaCombine(function, factor, local, other, invert);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grAlphaControlsITRGBLighting(FxBool enable)
{
	GLIDE_LOG_CALL("grAlphaControlsITRGBLighting", 1, (unsigned int) enable);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().AlphaControlsITRGBLighting(enable);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grAlphaTestFunction(GrCmpFnc_t function)
{
	GLIDE_LOG_CALL("grAlphaTestFunction", 1, (unsigned int) function);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().AlphaTestFunction(function);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grAlphaTestReferenceValue(GrAlpha_t value)
{
	GLIDE_LOG_CALL("grAlphaTestReferenceValue", 1, (unsigned int) value);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().AlphaTestReferenceValue(value);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grChromakeyMode(GrChromakeyMode_t mode)
{
	GLIDE_LOG_CALL("grChromakeyMode", 1, (unsigned int) mode);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ChromakeyMode(mode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grChromakeyValue(GrColor_t value)
{
	GLIDE_LOG_CALL("grChromakeyValue", 1, (unsigned int) value);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ChromakeyValue(value);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grClipWindow(FxU32 minx, FxU32 miny, FxU32 maxx, FxU32 maxy)
{
	GLIDE_LOG_CALL("grClipWindow", 4, (unsigned int) minx, (unsigned int) miny, (unsigned int) maxx, (unsigned int) maxy);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ClipWindow(minx, miny, maxx, maxy);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grColorCombine(GrCombineFunction_t function, GrCombineFactor_t factor,
	GrCombineLocal_t local, GrCombineOther_t other, FxBool invert)
{
	GLIDE_LOG_CALL("grColorCombine", 5, (unsigned int) function, (unsigned int) factor, (unsigned int) local, (unsigned int) other, (unsigned int) invert);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ColorCombine(function, factor, local, other, invert);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grCullMode(GrCullMode_t mode)
{
	GLIDE_LOG_NAME("grCullMode");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().CullMode(mode);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grConstantColorValue(GrColor_t value)
{
	GLIDE_LOG_CALL("grConstantColorValue", 1, (unsigned int) value);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ConstantColorValue(value);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grConstantColorValue4(float a, float r, float g, float b)
{
	GLIDE_LOG_CALL("grConstantColorValue4", 4, GlideLogFloatBits(a), GlideLogFloatBits(r), GlideLogFloatBits(g), GlideLogFloatBits(b));

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().ConstantColorValue4(a, r, g, b);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grDisableAllEffects()
{
	GLIDE_LOG_NAME("grDisableAllEffects");

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().DisableAllEffects();
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grFogColorValue(GrColor_t fogcolor)
{
	GLIDE_LOG_CALL("grFogColorValue", 1, (unsigned int) fogcolor);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().FogColorValue(fogcolor);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grGammaCorrectionValue(float value)
{
	GLIDE_LOG_CALL("grGammaCorrectionValue", 1, GlideLogFloatBits(value));

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().GammaCorrectionValue(value);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grSplash(float x, float y, float width, float height, FxU32 frame)
{
	GLIDE_LOG_NAME("grSplash");

	GlideSst::Current().Splash(x, y, width, height, frame);
}

FxU32 GLIDE_API grTexMinAddress(GrChipID_t tmu)
{
	GLIDE_LOG_CALL("grTexMinAddress", 1, (unsigned int) tmu);

	return GlideSst::Current().TexMinAddress(tmu);
}

FxU32 GLIDE_API grTexMaxAddress(GrChipID_t tmu)
{
	GLIDE_LOG_CALL("grTexMaxAddress", 1, (unsigned int) tmu);

	return GlideSst::Current().TexMaxAddress(tmu);
}

void GLIDE_API grTexNCCTable(GrChipID_t tmu, GrNCCTable_t table)
{
	GLIDE_LOG_CALL("grTexNCCTable", 2, (unsigned int) tmu, (unsigned int) table);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexNCCTable(tmu, table);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexSource(GrChipID_t tmu, FxU32 startAddress, FxU32 evenOdd, GrTexInfo *info)
{
	GLIDE_LOG_CALL("grTexSource", 3, (unsigned int) tmu, (unsigned int) startAddress, (unsigned int) evenOdd);

	GlideSst::Current().TexSource(tmu, startAddress, evenOdd, info);
}

void GLIDE_API grTexCombine(GrChipID_t tmu, GrCombineFunction_t rgb_function, GrCombineFactor_t rgb_factor,
	GrCombineFunction_t alpha_function, GrCombineFactor_t alpha_factor,
	FxBool rgb_invert, FxBool alpha_invert)
{
	GLIDE_LOG_CALL("grTexCombine", 7, (unsigned int) tmu, (unsigned int) rgb_function, (unsigned int) rgb_factor, (unsigned int) alpha_function, (unsigned int) alpha_factor, (unsigned int) rgb_invert, (unsigned int) alpha_invert);

	GlideSst::Current().TexCombine(tmu, rgb_function, rgb_factor, alpha_function, alpha_factor,	rgb_invert, alpha_invert);
}

void GLIDE_API grTexCombineFunction(GrChipID_t tmu, GrTextureCombineFnc_t fnc)
{
	GLIDE_LOG_CALL("grTexCombineFunction", 2, (unsigned int) tmu, (unsigned int) fnc);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexCombineFunction(tmu, fnc);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexDetailControl(GrChipID_t tmu, int lod_bias, FxU8 detail_scale, float detail_max)
{
	GLIDE_LOG_CALL("grTexDetailControl", 4, (unsigned int) tmu, (unsigned int) lod_bias, (unsigned int) detail_scale, GlideLogFloatBits(detail_max));

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexDetailControl(tmu, lod_bias, detail_scale, detail_max);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexLodBiasValue(GrChipID_t tmu, float bias)
{
	GLIDE_LOG_CALL("grTexLodBiasValue", 2, (unsigned int) tmu, GlideLogFloatBits(bias));

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexLodBiasValue(tmu, bias);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexDownloadMipMap(GrChipID_t tmu, FxU32 startAddress, FxU32 evenOdd, GrTexInfo *info)
{
	GLIDE_LOG_CALL("grTexDownloadMipMap", 3, (unsigned int) tmu, (unsigned int) startAddress, (unsigned int) evenOdd);

	GlideSst::Current().TexDownloadMipMap(tmu, startAddress, evenOdd, info);
}

void GLIDE_API grTexDownloadMipMapLevel(GrChipID_t tmu, FxU32 startAddress, GrLOD_t thisLod,
	GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format,
	FxU32 evenOdd, void *data)
{
	GLIDE_LOG_CALL("grTexDownloadMipMapLevel", 7, (unsigned int) tmu, (unsigned int) startAddress, (unsigned int) thisLod, (unsigned int) largeLod, (unsigned int) aspectRatio, (unsigned int) format, (unsigned int) evenOdd);

	GlideSst::Current().TexDownloadMipMapLevel(tmu, startAddress, thisLod, largeLod, aspectRatio, format, evenOdd, data);
}

void GLIDE_API grTexDownloadMipMapLevelPartial(GrChipID_t tmu, FxU32 startAddress, GrLOD_t thisLod,
	GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format,
	FxU32 evenOdd, void *data, int start, int end)
{
	GLIDE_LOG_CALL("grTexDownloadMipMapLevelPartial", 9, (unsigned int) tmu, (unsigned int) startAddress, (unsigned int) thisLod, (unsigned int) largeLod, (unsigned int) aspectRatio, (unsigned int) format, (unsigned int) evenOdd, (unsigned int) start, (unsigned int) end);

	GlideSst::Current().TexDownloadMipMapLevelPartial(tmu, startAddress, thisLod, largeLod, aspectRatio, format, evenOdd, data, start, end);
}

void GLIDE_API grTexDownloadTablePartial(GrChipID_t tmu, GrTexTable_t type, void *data,
	int start, int end)
{
	GLIDE_LOG_CALL("grTexDownloadTablePartial", 4, (unsigned int) tmu, (unsigned int) type, (unsigned int) start, (unsigned int) end);

	GlideSst::Current().TexDownloadTablePartial(tmu, type, data, start, end);
}

void GLIDE_API grTexMultibase(GrChipID_t tmu, FxBool enable)
{
	GLIDE_LOG_CALL("grTexMultibase", 2, (unsigned int) tmu, (unsigned int) enable);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexMultibase(tmu, enable);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grTexMultibaseAddress(GrChipID_t tmu, GrTexBaseRange_t range, FxU32 startAddress,
	FxU32 evenOdd, GrTexInfo *info)
{
	GLIDE_LOG_CALL("grTexMultibaseAddress", 4, (unsigned int) tmu, (unsigned int) range, (unsigned int) startAddress, (unsigned int) evenOdd);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexMultibaseAddress(tmu, range, startAddress, evenOdd, info);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

void GLIDE_API grCheckForRoom(FxI32 n)
{
	GLIDE_LOG_NAME("grCheckForRoom");

	GlideSst::Current().CheckForRoom(n);
}

void GLIDE_API guTexCombineFunction(GrChipID_t tmu, GrTextureCombineFnc_t fnc)
{
	GLIDE_LOG_CALL("guTexCombineFunction", 2, (unsigned int) tmu, (unsigned int) fnc);

#if defined(PERFORMANCE_TEST)
	GlideProfileEnter(GlideProfileZoneStateSet);
#endif
	GlideSst::Current().TexCombineFunction(tmu, fnc);
#if defined(PERFORMANCE_TEST)
	GlideProfileLeave(GlideProfileZoneStateSet);
#endif
}

FxU32 GLIDE_API grTexCalcMemRequired(GrLOD_t lodmin, GrLOD_t lodmax,
	GrAspectRatio_t aspect, GrTextureFormat_t fmt)
{
	GLIDE_LOG_CALL("grTexCalcMemRequired", 4, (unsigned int) lodmin, (unsigned int) lodmax, (unsigned int) aspect, (unsigned int) fmt);

	return Voodoo2TextureMemRequired(lodmin, lodmax, aspect, fmt, GR_MIPMAPLEVELMASK_BOTH);
}

FxU32 GLIDE_API grTexTextureMemRequired(FxU32 evenOdd, GrTexInfo *info)
{
	GLIDE_LOG_CALL("grTexTextureMemRequired", 1, (unsigned int) evenOdd);

	if (info == nullptr) {
		return 0;
	}

	return Voodoo2TextureMemRequired(info->smallLod, info->largeLod, info->aspectRatio,
		info->format, evenOdd);
}

void GLIDE_API ConvertAndDownloadRle(GrChipID_t tmu, FxU32 startAddress, GrLOD_t thisLod,
	GrLOD_t largeLod, GrAspectRatio_t aspectRatio, GrTextureFormat_t format,
	FxU32 evenOdd, FxU8 *bm_data, long bm_h, FxU32 u0, FxU32 v0, FxU32 width, FxU32 height,
	FxU32 dest_width, FxU32 dest_height, FxU16 *tlut)
{
	(void)tmu;
	(void)startAddress;
	(void)thisLod;
	(void)largeLod;
	(void)aspectRatio;
	(void)format;
	(void)evenOdd;
	(void)bm_data;
	(void)bm_h;
	(void)u0;
	(void)v0;
	(void)width;
	(void)height;
	(void)dest_width;
	(void)dest_height;
	(void)tlut;
}

void GLIDE_API grDrawPoint(const GrVertex *pt)
{
	GLIDE_LOG_DRAW_NAME("grDrawPoint");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[1] = { pt };
	RecordDrawCall(rgpVertices, 1, -1);
#endif
	GlideSst::Current().DrawPoint(pt);
}

void GLIDE_API grDrawLine(const GrVertex *v1, const GrVertex *v2)
{
	GLIDE_LOG_DRAW_NAME("grDrawLine");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[2] = { v1, v2 };
	RecordDrawCall(rgpVertices, 2, -1);
#endif
	GlideSst::Current().DrawLine(v1, v2);
}

void GLIDE_API grDrawTriangle(const GrVertex *a, const GrVertex *b, const GrVertex *c)
{
	GLIDE_LOG_DRAW_NAME("grDrawTriangle");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[3] = { a, b, c };
	RecordDrawCall(rgpVertices, 3, -1);
#endif
	GlideSst::Current().DrawTriangle(a, b, c);
}

void GLIDE_API grDrawPolygon(int nverts, const int ilist[], const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grDrawPolygon");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, ilist, vlist);
#endif
	GlideSst::Current().DrawPolygon(nverts, ilist, vlist);
}

void GLIDE_API grDrawPolygonVertexList(int nverts, const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grDrawPolygonVertexList");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, nullptr, vlist);
#endif
	GlideSst::Current().DrawPolygonVertexList(nverts, vlist);
}

void GLIDE_API grDrawPlanarPolygon(int nverts, const int ilist[], const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grDrawPlanarPolygon");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, ilist, vlist);
#endif
	GlideSst::Current().DrawPlanarPolygon(nverts, ilist, vlist);
}

void GLIDE_API grDrawPlanarPolygonVertexList(int nverts, const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grDrawPlanarPolygonVertexList");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, nullptr, vlist);
#endif
	GlideSst::Current().DrawPlanarPolygonVertexList(nverts, vlist);
}

void GLIDE_API grAADrawLine(const GrVertex *v1, const GrVertex *v2)
{
	GLIDE_LOG_DRAW_NAME("grAADrawLine");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[2] = { v1, v2 };
	RecordDrawCall(rgpVertices, 2, -1);
#endif
	GlideSst::Current().AADrawLine(v1, v2);
}

void GLIDE_API grAADrawPoint(const GrVertex *pt)
{
	GLIDE_LOG_DRAW_NAME("grAADrawPoint");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[1] = { pt };
	RecordDrawCall(rgpVertices, 1, -1);
#endif
	GlideSst::Current().AADrawPoint(pt);
}

void GLIDE_API grAADrawPolygon(const int nverts, const int ilist[], const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grAADrawPolygon");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, ilist, vlist);
#endif
	GlideSst::Current().AADrawPolygon(nverts, ilist, vlist);
}

void GLIDE_API grAADrawPolygonVertexList(const int nverts, const GrVertex vlist[])
{
	GLIDE_LOG_DRAW_NAME("grAADrawPolygonVertexList");

#if defined(_DEBUG)
	RecordPolygonCall(nverts, nullptr, vlist);
#endif
	GlideSst::Current().AADrawPolygonVertexList(nverts, vlist);
}

void GLIDE_API grAADrawTriangle(const GrVertex *a, const GrVertex *b, const GrVertex *c,
	FxBool ab_antialias, FxBool bc_antialias, FxBool ca_antialias)
{
	GLIDE_LOG_DRAW_NAME("grAADrawTriangle");

#if defined(_DEBUG)
	const GrVertex* rgpVertices[3] = { a, b, c };
	RecordDrawCall(rgpVertices, 3,
		(ab_antialias ? 1 : 0) | (bc_antialias ? 2 : 0) | (ca_antialias ? 4 : 0));
#endif
	GlideSst::Current().AADrawTriangle(a, b, c, ab_antialias, bc_antialias, ca_antialias);
}

void GLIDE_API grLfbConstantAlpha(GrAlpha_t alpha)
{
	GLIDE_LOG_CALL("grLfbConstantAlpha", 1, (unsigned int) alpha);

	GlideSst::Current().LfbConstantAlpha(alpha);
}

void GLIDE_API grLfbConstantDepth(FxU16 depth)
{
	GLIDE_LOG_CALL("grLfbConstantDepth", 1, (unsigned int) depth);

	GlideSst::Current().LfbConstantDepth(depth);
}

void GLIDE_API grLfbWriteColorSwizzle(FxBool swizzleBytes, FxBool swapWords)
{
	GLIDE_LOG_CALL("grLfbWriteColorSwizzle", 2, (unsigned int) swizzleBytes, (unsigned int) swapWords);

	GlideSst::Current().LfbWriteColorSwizzle(swizzleBytes, swapWords);
}

void GLIDE_API grLfbWriteColorFormat(GrColorFormat_t colorFormat)
{
	GLIDE_LOG_CALL("grLfbWriteColorFormat", 1, (unsigned int) colorFormat);

	GlideSst::Current().LfbWriteColorFormat(colorFormat);
}

FxBool GLIDE_API grLfbWriteRegion(GrBuffer_t dst_buffer, FxU32 dst_x, FxU32 dst_y,
	GrLfbSrcFmt_t src_format, FxU32 src_width, FxU32 src_height,
	FxI32 src_stride, void *src_data)
{
	GLIDE_LOG_NAME("grLfbWriteRegion");

	return GlideSst::Current().LfbWriteRegion(dst_buffer, dst_x, dst_y, src_format, src_width, src_height, src_stride, src_data);
}

FxBool GLIDE_API grLfbReadRegion(GrBuffer_t src_buffer, FxU32 src_x, FxU32 src_y,
	FxU32 src_width, FxU32 src_height, FxU32 dst_stride, void *dst_data)
{
	GLIDE_LOG_NAME("grLfbReadRegion");

	return GlideSst::Current().LfbReadRegion(src_buffer, src_x, src_y, src_width, src_height, dst_stride, dst_data);
}
