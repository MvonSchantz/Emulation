#include <stdio.h>
#include <string.h>

#include <glide.h>

#include "glideext.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr GrLOD_t ciLodBig = GR_LOD_256;
constexpr GrLOD_t ciLodSmall = GR_LOD_128;
constexpr int ciSideBig = 256;
constexpr int ciSideSmall = 128;
constexpr int ciBytesBig = ciSideBig * ciSideBig * 2;
constexpr int ciBytesSmall = ciSideSmall * ciSideSmall * 2;

constexpr int ciPreviewFirstRow = 0x4200 / (ciSideBig * 2);
constexpr int ciPreviewRows = 0x18000 / (ciSideBig * 2);
constexpr int ciPreviewLastRow = ciPreviewFirstRow + ciPreviewRows - 1;

constexpr int ciQuadLeft = 192;
constexpr int ciQuadTop = 112;

constexpr FxU16 ciColorArt = 0x07e0;
constexpr FxU16 ciColorPreview = 0xffff;
constexpr FxU16 ciColorSmall = 0xf800;

FxU8 rgpbLevelBig[ciBytesBig];
FxU8 rgpbLevelSmall[ciBytesSmall];
FxU16 rgwFrame[ciWidth * ciHeight];

void BuildBigLevel(FxU8* pbLevel)
{
    FxU16* pwTexels = (FxU16*) pbLevel;
    for (int iRow = 0; iRow < ciSideBig; iRow++) {
        const int fPreview = (iRow >= ciPreviewFirstRow && iRow <= ciPreviewLastRow);
        const FxU16 wColor = (fPreview != 0) ? ciColorPreview : ciColorArt;
        for (int iColumn = 0; iColumn < ciSideBig; iColumn++) {
            pwTexels[iRow * ciSideBig + iColumn] = wColor;
        }
    }
}

void BuildSmallLevel(FxU8* pbLevel)
{
    FxU16* pwTexels = (FxU16*) pbLevel;
    for (int iRow = 0; iRow < ciSideSmall; iRow++) {
        for (int iColumn = 0; iColumn < ciSideSmall; iColumn++) {
            pwTexels[iRow * ciSideSmall + iColumn] = ciColorSmall;
        }
    }
}

void SetPageDrawState()
{
    grRenderBuffer(GR_BUFFER_BACKBUFFER);
    grDepthBufferMode(GR_DEPTHBUFFER_WBUFFER);
    grDepthBufferFunction(GR_CMP_LESS);
    grDepthMask(FXTRUE);
    grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    grTexMipMapMode(GR_TMU0, GR_MIPMAP_DISABLE, FXFALSE);
    grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
    guTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);
    guColorCombineFunction(GR_COLORCOMBINE_TEXTURE_TIMES_ITRGB);
    guAlphaSource(GR_ALPHASOURCE_CC_ALPHA);
    grDitherMode(GR_DITHER_4x4);
    grFogMode(GR_FOG_DISABLE);
    grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
    grColorMask(FXTRUE, FXFALSE);
}

void DrawQuad(int iSide)
{
    GrVertex rgQuad[4];

    for (int iCorner = 0; iCorner < 4; iCorner++) {
        const int iRight = (iCorner == 1 || iCorner == 2) ? 1 : 0;
        const int iBelow = (iCorner >= 2) ? 1 : 0;
        rgQuad[iCorner].x = (float) (ciQuadLeft + (iRight != 0 ? iSide : 0));
        rgQuad[iCorner].y = (float) (ciQuadTop + (iBelow != 0 ? iSide : 0));
        rgQuad[iCorner].z = 0.0f;
        rgQuad[iCorner].r = 255.0f;
        rgQuad[iCorner].g = 255.0f;
        rgQuad[iCorner].b = 255.0f;
        rgQuad[iCorner].a = 255.0f;
        rgQuad[iCorner].oow = 1.0f;
        rgQuad[iCorner].tmuvtx[0].sow = (float) (iRight != 0 ? iSide : 0);
        rgQuad[iCorner].tmuvtx[0].tow = (float) (iBelow != 0 ? iSide : 0);
        rgQuad[iCorner].tmuvtx[0].oow = 1.0f;
    }

    grDrawTriangle(&rgQuad[0], &rgQuad[1], &rgQuad[2]);
    grDrawTriangle(&rgQuad[2], &rgQuad[3], &rgQuad[0]);
}

void DownloadAndSource(FxU8* pbLevel, GrLOD_t eLod, int iSide, FxU32 dwAddress)
{
    GrTexInfo tInfo;
    memset(&tInfo, 0, sizeof(tInfo));
    tInfo.smallLod = eLod;
    tInfo.largeLod = eLod;
    tInfo.aspectRatio = GR_ASPECT_1x1;
    tInfo.format = GR_TEXFMT_RGB_565;
    tInfo.data = pbLevel;

    grTexDownloadMipMap(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tInfo);
    grTexSource(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tInfo);
}

void ReportAndCheckBig(const char* strFrame, int* pfFailed)
{
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("chainrecycle %s: the render buffer read refused\n", strFrame);
        *pfFailed |= 1;
        return;
    }

    int rgFirst[4] = { -1, -1, -1, -1 };
    int rgLast[4] = { -1, -1, -1, -1 };
    int rgCount[4] = { 0, 0, 0, 0 };
    int cFirstBlackRow = -1, cLastBlackRow = -1;

    for (int iRow = 0; iRow < ciSideBig; iRow++) {
        int rgRow[4] = { 0, 0, 0, 0 };
        for (int iColumn = 0; iColumn < ciSideBig; iColumn++) {
            const FxU16 wPixel = rgwFrame[(ciQuadTop + iRow) * ciWidth + ciQuadLeft + iColumn];
            if (wPixel == ciColorPreview) {
                rgRow[0]++;
            } else if (wPixel == ciColorArt) {
                rgRow[1]++;
            } else if (wPixel == ciColorSmall) {
                rgRow[2]++;
            } else if (wPixel == 0) {
                rgRow[3]++;
            }
        }
        const int fPreviewRow = (iRow >= ciPreviewFirstRow && iRow <= ciPreviewLastRow);
        const int iKind = (fPreviewRow != 0) ? ((rgRow[0] > rgRow[1]) ? 0 : 3)
            : ((rgRow[1] > rgRow[0]) ? 1 : 3);
        rgCount[iKind] += rgRow[iKind];
        if (rgFirst[iKind] < 0) {
            rgFirst[iKind] = iRow;
        }
        rgLast[iKind] = iRow;
        if (rgRow[3] > ciSideBig / 2) {
            if (cFirstBlackRow < 0) {
                cFirstBlackRow = iRow;
            }
            cLastBlackRow = iRow;
        }
    }

    const int cPreviewWanted = ciPreviewRows * ciSideBig;
    const int cArtWanted = (ciSideBig - ciPreviewRows) * ciSideBig;
    const int fGood = (rgCount[0] == cPreviewWanted && rgCount[1] == cArtWanted
        && rgCount[2] == 0 && rgCount[3] == 0);

    printf("chainrecycle %s: preview %d of %d on %d..%d wanted %d..%d; art %d of %d on %d..%d;"
        " small %d on %d..%d; black %d on whole rows %d..%d - %s\n", strFrame,
        rgCount[0], cPreviewWanted, rgFirst[0], rgLast[0], ciPreviewFirstRow, ciPreviewLastRow,
        rgCount[1], cArtWanted, rgFirst[1], rgLast[1],
        rgCount[2], rgFirst[2], rgLast[2], rgCount[3], cFirstBlackRow, cLastBlackRow,
        (fGood != 0) ? "ok" : "WRONG");
    *pfFailed |= (fGood != 0) ? 0 : 1;
}

int RunSequence(void)
{
    int fFailed = 0;

    grClipWindow(0, 0, ciWidth, ciHeight);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    SetPageDrawState();

    BuildBigLevel(rgpbLevelBig);
    BuildSmallLevel(rgpbLevelSmall);

    const FxU32 dwRecycled = grTexMinAddress(GR_TMU0);
    const FxU32 dwFresh = grTexMinAddress(GR_TMU0) + (FxU32) ciBytesBig;

    DownloadAndSource(rgpbLevelBig, ciLodBig, ciSideBig, dwRecycled);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuad(ciSideBig);
    ReportAndCheckBig("slot level on a free address", &fFailed);
    grBufferSwap(0);

    DownloadAndSource(rgpbLevelSmall, ciLodSmall, ciSideSmall, dwRecycled);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuad(ciSideSmall);
    grBufferSwap(0);

    DownloadAndSource(rgpbLevelBig, ciLodBig, ciSideBig, dwRecycled);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuad(ciSideBig);
    ReportAndCheckBig("slot level after a smaller level at the same address", &fFailed);
    grBufferSwap(0);

    DownloadAndSource(rgpbLevelBig, ciLodBig, ciSideBig, dwFresh);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawQuad(ciSideBig);
    ReportAndCheckBig("slot level on a fresh address", &fFailed);
    grBufferSwap(0);

    return fFailed;
}

}

int RunChainRecycleCheck(void)
{
    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);

    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("chainrecycle: the native board would not open\n");
        return 1;
    }

    int fFailed = RunSequence();

    grSstWinClose();
    grGlideShutdown();

    printf("chainrecycle: %s\n", (fFailed != 0) ? "FAILED"
        : "ok, a level re-downloaded at a recycled address answers the level it describes");
    return fFailed;
}
