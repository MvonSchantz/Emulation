#pragma once

#include <d3d11.h>
#include <d3dcompiler.h>
#include <unordered_map>
#include <vector>

#include "3dfx.h"
#include "glidesys.h"
#include "glide.h"

class GlideSst;
class Direct3D11Display;

inline constexpr int ciKeepGradients = 64;

#if defined(_DEBUG)
struct Voodoo2DrawLogEntry
{
	GrVertex rgVerts[3];
	float rgfBoardX[3];
	float rgfBoardY[3];
	int iVertexCount;
	int iAaMask;
	int rgClip[4];
	FxU32 dwSource[GLIDE_NUM_TMU];
	int iSourceFormat[GLIDE_NUM_TMU];
	int rgSourceLod[GLIDE_NUM_TMU][2];
	int iSourceMipMapId[GLIDE_NUM_TMU];
};
#endif

struct Voodoo2Planes
{
	static constexpr int ciColorBuffers = 2;

	ID3D11Texture2D* pColor[ciColorBuffers];
	ID3D11UnorderedAccessView* pColorUAV[ciColorBuffers];
	ID3D11Texture2D* pDepth;
	ID3D11UnorderedAccessView* pDepthUAV;
	ID3D11Texture2D* pAlpha;
	ID3D11UnorderedAccessView* pAlphaUAV;

	ID3D11Texture2D* pColorStaging;
	ID3D11Texture2D* pDepthStaging;
	ID3D11Texture2D* pAlphaStaging;

	std::vector<FxU16> rgColorImage[ciColorBuffers];
	std::vector<FxU8> rgAlphaImage[ciColorBuffers];
	std::vector<FxU16> rgDepthImage;
	int iImageWidth;
	int iImageHeight;
};

struct Voodoo2Tmu
{
	static constexpr int ciLevelCount = 9;

	std::vector<FxU8> rgMemory;

	struct Chain
	{
		FxU32 dwStartAddress = 0;
		FxU32 dwEvenOdd = GR_MIPMAPLEVELMASK_BOTH;
		int iLargeLod = GR_LOD_256;
		int iSmallLod = GR_LOD_256;
		int iAspectRatio = GR_ASPECT_1x1;
		int iFormat = GR_TEXFMT_8BIT;
		int iBaseRange = -1;

		ID3D11Texture2D* pTexture = nullptr;
		ID3D11ShaderResourceView* pView = nullptr;
		int iMipCount = 0;
		int iTextureLargeLod = -1;
		int iTextureAspectRatio = -1;

		int rgLevelWidth[ciLevelCount] = {};
		int rgLevelHeight[ciLevelCount] = {};
		FxU32 dwLevelAddress[ciLevelCount] = {};
		int iLevelFormat[ciLevelCount] = {};
		int fLevelUsed[ciLevelCount] = {};
		int fLevelDirty[ciLevelCount] = {};

		unsigned long long qwDecodedHash[ciLevelCount] = {};
		unsigned long long qwUploadedHash[ciLevelCount] = {};
		int fUploadedLevel[ciLevelCount] = {};

		unsigned long long qwPaletteBits[ciLevelCount][4] = {};
		unsigned int dwNccBits[ciLevelCount] = {};
		int iNccRead[ciLevelCount] = {};
		int fTableBits[ciLevelCount] = {};

		std::vector<FxU8> rgDecoded[ciLevelCount];
	};
	std::vector<Chain> rgChains;

	std::unordered_map<FxU32, int> mapChainByAddress;

	int rgRangeChain[4];

	GuNccTable tNcc[2];
	GuTexPalette tPalette;
	int iNccSelect = 0;

	unsigned char rgPaletteColor[256][4];
	unsigned char rgNccColor[2][256][4];

	unsigned int dwNccIndexRows[256];
	unsigned char rgPaletteSeen[256];
	unsigned char uPaletteStamp = 1;

	std::vector<FxU8> rgSpanScratch;

	unsigned long long qwPaletteChanged[4] = {};
	unsigned int dwNccChanged = 0;
	int iNccChangedTable = -1;
};

void Voodoo2MipMapHostWH(int iAspectRatio, int iLod, int* pw, int* ph);

FxU32 Voodoo2TextureMemRequired(int iSmallLod, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd);

FxU32 Voodoo2TexCalcBaseAddress(FxU32 dwStart, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd);

FxU32 Voodoo2TexStartAddress(FxU32 dwBaseAddress, int iLargeLod, int iAspectRatio, int iFormat, FxU32 dwEvenOdd);

int Voodoo2FormatBytes(int iFormat);

FxU32 Voodoo2TexLevelAddress(FxU32 dwStart, int iThisLod, int iLargeLod, int iAspectRatio, int iFormat,
	FxU32 dwEvenOdd);

enum Voodoo2CounterSlot
{
	ciCounterPixelsIn = 0,
	ciCounterChromaFail = 1,
	ciCounterZFuncFail = 2,
	ciCounterAlphaFuncFail = 3,
	ciCounterPixelsOut = 4,
	ciCounterEntries = 8
};

class Voodoo2Board
{
public:
	Voodoo2Board();
	~Voodoo2Board();

	int Open(GlideSst& sst, Direct3D11Display* pDisplay, int iNativeWidth, int iNativeHeight,
		int iHighScale, FxU32 dwTmuMemory);

	void Close(void);

	int IsOpen(void) const;

	int NativeWidth() const;
	int NativeHeight() const;
	int HighScale() const;
	int FrameWidth() const;
	int FrameHeight() const;

#if defined(_DEBUG)
	const std::vector<Voodoo2DrawLogEntry>& DrawLog() const;
	void ClearDrawLog(void);

	void RecordSwapInDrawLog(void);
#endif

#if defined(PERFORMANCE_TEST)
	void ProfileDrawStart(void);
	void ProfileSwapEntry(void);
	void ProfilePresentStart(void);
	void ProfileScanOutEnd(void);

	void ProfileFrameBoundary(void);

	unsigned long long ProfileFrameNumber(void) const;
#endif

	void RenderBuffer(int iBuffer);
	void BufferClear(GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth,
		int fWriteColor, int fWriteAlpha, int fWriteDepth, int iClipMinX, int iClipMinY,
		int iClipMaxX, int iClipMaxY);
	void BufferSwap(int iSwapInterval);

	int PlaneOf(int iBuffer) const;

	int RenderIndex(void) const;
	int DisplayIndex(void) const;

	const FxU16* ColorImage(int iPlane) const;
	int ImageWidth(void) const;
	int ImageHeight(void) const;

	void RefreshColorImage(int iPlane);

	int Draw(GlideSst& sst, const GrVertex* rgVerts, int iCount, int iAaMask);

	int LfbLock(int iType, int iBuffer, int iWriteMode, int iOrigin, int fPixelPipeline, GrLfbInfo_t* ptrInfo);
	int LfbUnlock(int iType, int iBuffer);

	int LfbWriteRegion(GlideSst& sst, int iBuffer, FxU32 dwX, FxU32 dwY, int iFormat,
		FxU32 dwWidth, FxU32 dwHeight, FxI32 iStride, const void* pvData);
	int LfbReadRegion(int iBuffer, FxU32 dwX, FxU32 dwY, FxU32 dwWidth, FxU32 dwHeight,
		FxU32 dwStride, void* pvData);

	void TextureDownloadMipMap(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo* ptrInfo);
	void TextureDownloadMipMapLevel(int iUnit, FxU32 dwStartAddress, int iThisLod, int iLargeLod,
		int iAspectRatio, int iFormat, FxU32 dwEvenOdd, const void* pvData, int iFirstRow, int iLastRow);
	void TextureRegisterChain(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, int iLargeLod, int iSmallLod,
		int iAspectRatio, int iFormat, int iBaseRange);
	void TableDownload(int iUnit, int iTableKind, const void* pvTable, int iFirst, int iLast);

	void TmuNccTable(int iUnit, int iTable);

	void TextureWriteTexels565(int iUnit, FxU32 dwStartAddress, int iLargeLod, int iThisLod,
		int iAspectRatio, int iFormat, FxU32 dwEvenOdd, int iRow, int iColumn, FxU32 dwCount, const FxU16* pwTexels);

	void TextureSource(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, const GrTexInfo* ptrInfo,
		int iNccTable);

	FxU32 TmuMemoryBytes() const;

	const Voodoo2Tmu* Tmu(int iUnit) const;

	int FindChain(int iUnit, FxU32 dwStartAddress) const;
	int ChainRangeOf(const Voodoo2Tmu::Chain& chain) const;

	int BaseRangeOf(int iUnit, FxU32 dwStartAddress) const;

	int ReadChainLevel(int iUnit, int iChain, int iLevel, FxU8* pbImage, int iImageBytes,
		int* pw, int* ph);

	void GetPerfStats(GrSstPerfStats_t* ptrStats);
	void ResetPerfStats(void);

	const char* LastErrorText(void) const;

#if defined(_DEBUG)
	void DebugDrawOverClipWindow(int fOn);
#endif

private:
	struct PlaneState
	{
		float rgPlanes[11][4];
		float rgEdges[3][4];
		float rgMisc[4];
		int rgviCorners16[3][2];
		int iQuarterGridFastPath;
		int iCorners16Spare;
	};

	struct BoardState
	{
		float rgGroup[63][4];
	};

	void BuildState(GlideSst& sst, BoardState* ptrState);

	int SetupPlanes(GlideSst& sst, const GrVertex* rgVerts, int iCount, int iAaMask, PlaneState* ptrPlanes) const;

	static float BoardCoordinate(float fValue);

	static INT32 ZIteratorCoordinate(float fValue);

	static GrVertex VertexAlongLine(const GrVertex& v1, const GrVertex& v2, float fT);

	void DrawSetup(GlideSst& sst, const PlaneState* ptrPlanes, int iScissor[4]);

	void PullPlanes(int iBuffer, int fColor, int fDepth, int fAlpha);
	void PushPlanes(int iBuffer, int fColor, int fDepth, int fAlpha);
	void ClearPlaneRect(int iBuffer, GrColor_t dwColor, GrAlpha_t bAlpha, FxU16 wDepth,
		int fWriteColor, int fWriteAlpha, int fWriteDepth, int iClipMinX, int iClipMinY,
		int iClipMaxX, int iClipMaxY);

	void RefreshDecodedLevels(int iUnit);

	void RefreshChainLevelsForDraw(int iUnit, int iChain, int iFirstLod, int iLastLod);

	void UnbindPipeline(void);

	void ScanOut(void);

	int CreateDeviceState(void);
	void ReleaseDeviceState(void);

	int CreateChainTexture(int iUnit, int iChain);

	int EnsureChainTexture(int iUnit, int iChain);

	void ReleaseChainTexture(Voodoo2Tmu::Chain* ptrChain) const;

	void ClearChains(int iUnit);

	int EnsureLevelStaging(int iWidth, int iHeight);

	int CreateNoTexture(void);

	void UploadChainLevels(int iUnit, int iChain);

	void ProgramLodSet(int iUnit, int iChain);

	int RegisterChain(int iUnit, FxU32 dwStartAddress, FxU32 dwEvenOdd, int iLargeLod, int iSmallLod,
		int iAspectRatio, int iFormat, int iBaseRange);

	void InvalidateChainLevels(int iUnit, FxU32 dwFirst, FxU32 dwLast);

	int DecodeLevel(int iUnit, int iChain, int iLevel);

	void RebuildPaletteColorTable(int iUnit);
	void RebuildNccColorTable(int iUnit, int iTable);

#if defined(_DEBUG)
	void VerifySpanDecoders();
#endif

	void CopyLevelIntoMemory(int iUnit, FxU32 dwAddress, int iWidth, int iHeight, int iFormat,
		const void* pvData, int iMaxTexels);

	Direct3D11Display* display;
	ID3D11Device* device;
	ID3D11DeviceContext* context;

	ID3D11VertexShader* pVertexShader;
	ID3D11PixelShader* pPixelShader;
	ID3D11VertexShader* pFillVertexShader;
	ID3D11PixelShader* pFillPixelShader;
	ID3D11Buffer* pPlaneBuffer;
	ID3D11Buffer* pStateBuffer;
	ID3D11Buffer* pFillBuffer;
	ID3D11SamplerState* pPointSampler;
	ID3D11RasterizerState* pRasterizer;

	ID3D11Buffer* pCounters;
	ID3D11UnorderedAccessView* pCountersUAV;
	ID3D11Buffer* pCountersStaging;

	D3D11_VIEWPORT View;
	D3D11_RECT ClipWindow;
	D3D11_RECT Scissor;
	BoardState StateCache;
	mutable PlaneState rgKeepGradients;
	mutable float rgTriangleRasterBounds[4];
#if defined(_DEBUG)
	int fDebugDrawOverClipWindow;
#endif

	Voodoo2Planes planes;
	Voodoo2Tmu rgTmu[GLIDE_NUM_TMU];

	ID3D11Texture2D* pLevelStaging = nullptr;
	int iStagingWidth = 0;
	int iStagingHeight = 0;

	ID3D11Texture2D* pNoTexture = nullptr;
	ID3D11ShaderResourceView* pNoTextureView = nullptr;

	int iNativeWidth;
	int iNativeHeight;
	int iHighScale;
	FxU32 dwTmuMemory;

	char strLastError[512];

	int iRenderIndex;
	int iDisplayIndex;
	int iColorBufferCount;

	int rgLockBuffer[2];
	int rgLockWriteMode[2];
	int rgLockOrigin[2];
	int rgLockPixelPipeline[2];
	std::vector<FxU8> rgLockImage[2];

	FxU32 dwClearedPixels;

#if defined(_DEBUG)
	std::vector<Voodoo2DrawLogEntry> vecDrawLog;
	const char* pDrawLogFolder;
#endif

#if defined(PERFORMANCE_TEST)
	static const int ciGpuSlotCount = 4;
	ID3D11Query* rgpGpuDisjoint[ciGpuSlotCount];
	ID3D11Query* rgpGpuDrawStart[ciGpuSlotCount];
	ID3D11Query* rgpGpuSwapEntry[ciGpuSlotCount];
	ID3D11Query* rgpGpuScanOutEnd[ciGpuSlotCount];
	ID3D11Query* rgpGpuPresentStart[ciGpuSlotCount];
	int rgfGpuWindowOpen[ciGpuSlotCount];
	int rgfGpuWindowPending[ciGpuSlotCount];
	unsigned long long qwGpuSlotFrame[ciGpuSlotCount];

	unsigned long long qwGpuDrawStartStamp[ciGpuSlotCount];
	unsigned long long qwGpuSwapEntryStamp[ciGpuSlotCount];
	unsigned long long qwGpuScanOutEndStamp[ciGpuSlotCount];
	unsigned long long qwGpuPresentStartStamp[ciGpuSlotCount];

	int fGpuDrawStartStamped;

	double fGpuDrawMs;
	double fGpuScanOutMs;
	double fGpuPresentMs;
	unsigned long long qwGpuWindowFrame;
	int fGpuWindowValid;

	unsigned long long qwGpuFrame;

	unsigned long long qwGpuDisjointReadCount;
	unsigned long long qwGpuDisjointReadyCount;
	unsigned long long qwGpuWindowReportedCount;
	unsigned long long qwGpuPresentWindowCount;
	unsigned long long qwGpuStampReadyCount;
	unsigned long long qwGpuFrameNoDrawCount;
	int fGpuStatusNoted;
#endif

	mutable float rgDrawProbe[6];
};
