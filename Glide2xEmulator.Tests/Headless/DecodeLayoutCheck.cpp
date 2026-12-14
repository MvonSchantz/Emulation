#include <stdio.h>
#include <string.h>
#include <vector>

#include "glide.h"
#include "glideutl.h"
#include "glideext.h"

#include "Direct3D11Emulation.h"

#include "HeadlessChecks.h"

static const int ciWidth = 640;
static const int ciHeight = 480;

static const GrLOD_t ciLargeLod = GR_LOD_256;
static const GrLOD_t ciSmallLod = GR_LOD_1;
static const int ciLargeSide = 256;

enum DownloadForm
{
	DownloadFormWholeChain,
	DownloadFormLevels,
	DownloadFormRowRanges,
	ciDownloadFormCount
};

static const char* const rgstrDownloadForms[ciDownloadFormCount] = {
	"whole chain", "level by level", "row ranges"
};

struct LayoutCase
{
	FxU32 dwAddress;
	const char* strName;
};

static const LayoutCase rgLayoutCases[] = {
	{ 0x00000000u, "at the base" },
	{ 0x00000008u, "one slot up" },
	{ 0x00100000u, "mid the first window" },
	{ 0x00200000u, "at the second window's base" }
};
static const int ciFixedLayoutCases = static_cast<int>(sizeof(rgLayoutCases) / sizeof(rgLayoutCases[0]));

static void LayoutErrorPrinter(const char* strText, FxBool bFatal)
{
	printf("Glide error%s: %s\n", bFatal ? " (fatal)" : "", strText);
}

static int LevelSide(int iLevel)
{
	return ciLargeSide >> iLevel;
}

static size_t LevelBytes(int iLevel)
{
	const size_t tSide = static_cast<size_t>(LevelSide(iLevel));
	return tSide * tSide * 2u;
}

static size_t LevelOffsetInImage(int iLevel)
{
	size_t tOffset = 0;
	for (int i = 0; i < iLevel; i++)
		tOffset += LevelBytes(i);
	return tOffset;
}

static void SetQuadVertex(GrVertex* ptrV, float x, float y, float s, float t)
{
	memset(ptrV, 0, sizeof(*ptrV));
	ptrV->x = x;
	ptrV->y = y;
	ptrV->z = 0.0f;
	ptrV->r = 255.0f;
	ptrV->g = 255.0f;
	ptrV->b = 255.0f;
	ptrV->a = 255.0f;
	ptrV->ooz = 65535.0f;
	ptrV->oow = 1.0f;
	for (int i = 0; i < GLIDE_NUM_TMU; i++) {
		ptrV->tmuvtx[i].sow = s;
		ptrV->tmuvtx[i].tow = t;
		ptrV->tmuvtx[i].oow = 1.0f;
	}
}

static int ReadPresentedFrame(std::vector<FxU16>& rgFrame)
{
	GrLfbInfo_t info;
	memset(&info, 0, sizeof(info));
	info.size = sizeof(info);

	if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565,
		GR_ORIGIN_UPPER_LEFT, FXFALSE, &info)) {
		printf("layout: the read only lock of the presented frame FAILED\n");
		return 0;
	}

	const FxU16* pwRow = static_cast<const FxU16*>(info.lfbPtr);
	const size_t tStrideWords = static_cast<size_t>(info.strideInBytes / 2);
	for (int iY = 0; iY < ciHeight; iY++) {
		for (int iX = 0; iX < ciWidth; iX++)
			rgFrame[static_cast<size_t>(iY) * ciWidth + static_cast<size_t>(iX)] = pwRow[static_cast<size_t>(iY) * tStrideWords + static_cast<size_t>(iX)];
	}

	grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);
	return 1;
}

static void DrawLevelQuad(void)
{
	grColorMask(FXTRUE, FXFALSE);
	grBufferClear(0x00000000, 0, 0);

	const float fLeft = 8.0f;
	const float fTop = 8.0f;
	const float fRight = fLeft + static_cast<float>(ciLargeSide);
	const float fBottom = fTop + static_cast<float>(ciLargeSide);

	GrVertex rgQuad[4];
	SetQuadVertex(&rgQuad[0], fLeft, fTop, 0.0f, 0.0f);
	SetQuadVertex(&rgQuad[1], fRight, fTop, static_cast<float>(ciLargeSide), 0.0f);
	SetQuadVertex(&rgQuad[2], fRight, fBottom, static_cast<float>(ciLargeSide), static_cast<float>(ciLargeSide));
	SetQuadVertex(&rgQuad[3], fLeft, fBottom, 0.0f, static_cast<float>(ciLargeSide));

	grDrawTriangle(&rgQuad[0], &rgQuad[1], &rgQuad[2]);
	grDrawTriangle(&rgQuad[0], &rgQuad[2], &rgQuad[3]);

	grBufferSwap(0);
}

static void DownloadChain(FxU32 dwAddress, DownloadForm iForm, const GrTexInfo& tInfo, FxU8* pbImage)
{
	if (iForm == DownloadFormWholeChain) {
		GrTexInfo tWhole = tInfo;
		tWhole.data = pbImage;
		grTexDownloadMipMap(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tWhole);
		return;
	}

	for (int iLevel = ciLargeLod; iLevel <= ciSmallLod; iLevel++) {
		FxU8* pbLevel = pbImage + LevelOffsetInImage(iLevel);
		if (iForm == DownloadFormLevels) {
			grTexDownloadMipMapLevel(GR_TMU0, dwAddress, static_cast<GrLOD_t>(iLevel), ciLargeLod,
				GR_ASPECT_1x1, GR_TEXFMT_RGB_565, GR_MIPMAPLEVELMASK_BOTH, pbLevel);
			continue;
		}

		const int iSide = LevelSide(iLevel);
		grTexDownloadMipMapLevelPartial(GR_TMU0, dwAddress, static_cast<GrLOD_t>(iLevel), ciLargeLod,
			GR_ASPECT_1x1, GR_TEXFMT_RGB_565, GR_MIPMAPLEVELMASK_BOTH, pbLevel, 0, (iSide / 2) - 1);
		grTexDownloadMipMapLevelPartial(GR_TMU0, dwAddress, static_cast<GrLOD_t>(iLevel), ciLargeLod,
			GR_ASPECT_1x1, GR_TEXFMT_RGB_565, GR_MIPMAPLEVELMASK_BOTH, pbLevel, iSide / 2, iSide - 1);
	}
}

int RunDecodeLayoutCheck()
{
	grErrorSetCallback(LayoutErrorPrinter);

	const size_t cbMemory = static_cast<size_t>(grTexMaxAddress(GR_TMU0)) + 8u;
	printf("layout: one 256..1 RGB_565 chain, %d addresses, %d download forms, texture memory "
		"%lu bytes\n", ciFixedLayoutCases + 2, ciDownloadFormCount, (unsigned long) cbMemory);

	GlideSst::SetHeadless(FXTRUE);

	grGlideInit();
	grSstSelect(0);

	GrHwConfiguration hw;
	if (!grSstQueryHardware(&hw)) {
		printf("layout: the board answered no hardware\n");
		return 1;
	}
	if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
		GR_ORIGIN_UPPER_LEFT, 2, 1)) {
		printf("layout: grSstWinOpen FAILED\n");
		return 1;
	}

	grTexMipMapMode(GR_TMU0, GR_MIPMAP_DISABLE, FXFALSE);
	grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
	grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
	guTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);
	grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
		GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
	grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
		GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
	grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
	grCullMode(GR_CULL_DISABLE);

	GrTexInfo tInfo;
	memset(&tInfo, 0, sizeof(tInfo));
	tInfo.largeLod = ciLargeLod;
	tInfo.smallLod = ciSmallLod;
	tInfo.aspectRatio = GR_ASPECT_1x1;
	tInfo.format = GR_TEXFMT_RGB_565;
	const FxU32 dwRequired = grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tInfo);
	std::vector<FxU8> rgImage(dwRequired, 0);
	for (size_t i = 0; i < rgImage.size(); i++)
		rgImage[i] = static_cast<FxU8>((i * 13u) + (i >> 4) * 29u);
	tInfo.data = rgImage.data();

	std::vector<LayoutCase> rgCases(rgLayoutCases, rgLayoutCases + ciFixedLayoutCases);
	const FxU32 dwTopFit = static_cast<FxU32>((cbMemory - static_cast<size_t>(dwRequired)) & ~0x7u);
	rgCases.push_back({ static_cast<FxU32>(dwTopFit - 8u), "one slot short of the top" });
	rgCases.push_back({ dwTopFit, "ends exactly at the top" });
	const int ciLayoutCases = static_cast<int>(rgCases.size());
	printf("layout: the topmost address the whole chain's run fits at is 0x%08x\n", (unsigned) dwTopFit);

	std::vector<FxU16> rgReference(static_cast<size_t>(ciWidth) * ciHeight, 0);
	int fReferenceRead = 0;
	int fFailed = 0;

	for (int iCase = 0; iCase < ciLayoutCases; iCase++) {
		const FxU32 dwAddress = rgCases[static_cast<size_t>(iCase)].dwAddress;

		for (int iForm = 0; iForm < ciDownloadFormCount; iForm++) {
			DownloadChain(dwAddress, static_cast<DownloadForm>(iForm), tInfo, rgImage.data());
			grTexSource(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tInfo);
			DrawLevelQuad();

			std::vector<FxU16> rgFrame(static_cast<size_t>(ciWidth) * ciHeight, 0);
			if (ReadPresentedFrame(rgFrame) == 0)
				return 1;

			if (fReferenceRead == 0) {
				rgReference = rgFrame;
				fReferenceRead = 1;
				printf("layout: address 0x%08x, %s - the reference, %lu texels of chain\n",
					(unsigned) dwAddress, rgstrDownloadForms[iForm],
					(unsigned long) (dwRequired / 2u));
				continue;
			}

			size_t tDiffering = 0;
			size_t tReported = 0;
			for (int iY = 0; iY < ciHeight; iY++) {
				for (int iX = 0; iX < ciWidth; iX++) {
					const size_t tPixel = static_cast<size_t>(iY) * ciWidth + static_cast<size_t>(iX);
					if (rgFrame[tPixel] == rgReference[tPixel])
						continue;
					tDiffering++;
					if (tReported < 8) {
						tReported++;
						printf("  (%d,%d): 0x%04x against the reference 0x%04x\n", iX, iY,
							(unsigned) rgFrame[tPixel], (unsigned) rgReference[tPixel]);
					}
				}
			}

			printf("layout: address 0x%08x, %s, %s - the chain's run 0x%08x..0x%08x of %lu bytes: "
				"%lu differing pixels of %lu\n", (unsigned) dwAddress,
				rgCases[static_cast<size_t>(iCase)].strName,
				rgstrDownloadForms[iForm], (unsigned) dwAddress,
				(unsigned) (dwAddress + dwRequired), (unsigned long) dwRequired,
				(unsigned long) tDiffering, (unsigned long) (ciWidth * ciHeight));
			if (tDiffering != 0)
				fFailed = 1;
		}
	}

	if (fFailed != 0) {
		printf("layout: FAILED, a download lands the texels in places the draws cannot read back the "
			"same as the reference download\n");
		return 1;
	}

	printf("layout: ok, every address and every download form draws the texels its own run landed "
		"them at\n");
	return 0;
}
