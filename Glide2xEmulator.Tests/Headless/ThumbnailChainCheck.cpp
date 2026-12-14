#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "glideext.h"
#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciLod = GR_LOD_256;
constexpr int ciTextureSide = 256;
constexpr int ciTextureBytes = ciTextureSide * ciTextureSide * 2;

constexpr int ciPreviewFirstRow = (0x4200 / (ciTextureSide * 2));
constexpr int ciPreviewRows = (0x18000 / (ciTextureSide * 2));
constexpr int ciPreviewLastRow = ciPreviewFirstRow + ciPreviewRows - 1;

constexpr int ciQuadLeft = 192;
constexpr int ciQuadTop = 112;

constexpr FxU16 ciColorArt = 0x07e0;
constexpr FxU16 ciColorPreview = 0xffff;
constexpr FxU16 ciColorSecond = 0x001f;

FxU8 rgpbLevelFirst[ciTextureBytes];
FxU8 rgpbLevelSecond[ciTextureBytes];

FxU16 rgwFrame[ciWidth * ciHeight];

FxU16 Pack565(FxU32 dwColor)
{
    int iRed = (int) (dwColor & 0xff);
    int iGreen = (int) ((dwColor >> 8) & 0xff);
    int iBlue = (int) ((dwColor >> 16) & 0xff);
    return (FxU16) (((iRed >> 3) << 11) | ((iGreen >> 2) << 5) | ((iBlue >> 3) & 0x1f));
}

void BuildLevelImage(FxU8* pbLevel, FxU16 wPreviewColor)
{
    FxU16* pwTexels = (FxU16*) pbLevel;
    for (int iRow = 0; iRow < ciTextureSide; iRow++) {
        const int fPreview = (iRow >= ciPreviewFirstRow && iRow <= ciPreviewLastRow);
        const FxU16 wColor = (fPreview != 0) ? wPreviewColor : ciColorArt;
        for (int iColumn = 0; iColumn < ciTextureSide; iColumn++) {
            pwTexels[iRow * ciTextureSide + iColumn] = wColor;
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

void DrawPageQuad()
{
    GrVertex rgQuad[4];

    for (int iCorner = 0; iCorner < 4; iCorner++) {
        const int iRight = (iCorner == 1 || iCorner == 2) ? 1 : 0;
        const int iBelow = (iCorner >= 2) ? 1 : 0;
        rgQuad[iCorner].x = (float) (ciQuadLeft + (iRight != 0 ? ciTextureSide : 0));
        rgQuad[iCorner].y = (float) (ciQuadTop + (iBelow != 0 ? ciTextureSide : 0));
        rgQuad[iCorner].z = 0.0f;
        rgQuad[iCorner].r = 255.0f;
        rgQuad[iCorner].g = 255.0f;
        rgQuad[iCorner].b = 255.0f;
        rgQuad[iCorner].a = 255.0f;
        rgQuad[iCorner].oow = 1.0f;
        rgQuad[iCorner].tmuvtx[0].sow = (float) (iRight != 0 ? ciTextureSide : 0);
        rgQuad[iCorner].tmuvtx[0].tow = (float) (iBelow != 0 ? ciTextureSide : 0);
        rgQuad[iCorner].tmuvtx[0].oow = 1.0f;
    }

    grDrawTriangle(&rgQuad[0], &rgQuad[1], &rgQuad[2]);
    grDrawTriangle(&rgQuad[2], &rgQuad[3], &rgQuad[0]);
}

void DownloadLevel(FxU8* pbLevel)
{
    GrTexInfo tInfo;
    memset(&tInfo, 0, sizeof(tInfo));
    tInfo.smallLod = (GrLOD_t) ciLod;
    tInfo.largeLod = (GrLOD_t) ciLod;
    tInfo.aspectRatio = GR_ASPECT_1x1;
    tInfo.format = GR_TEXFMT_RGB_565;
    tInfo.data = pbLevel;

    const FxU32 dwAddress = grTexMinAddress(GR_TMU0);
    grTexDownloadMipMap(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tInfo);
    grTexSource(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tInfo);
}

void ReportFrameRows(const char* strFrame)
{
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("thumbchain %s: the render buffer read refused\n", strFrame);
        return;
    }

    int rgFirst[5] = { -1, -1, -1, -1, -1 };
    int rgLast[5] = { -1, -1, -1, -1, -1 };
    int rgCount[5] = { 0, 0, 0, 0, 0 };
    const FxU16 wBlack = 0;
    const int ciKindPreview = 0, ciKindArt = 1, ciKindSecond = 2, ciKindBlack = 3, ciKindOther = 4;

    for (int iRow = 0; iRow < ciTextureSide; iRow++) {
        const int iX = ciQuadLeft + ciTextureSide / 2;
        const int iY = ciQuadTop + iRow;
        const FxU16 wPixel = rgwFrame[iY * ciWidth + iX];

        int iKind = ciKindOther;
        if (wPixel == ciColorPreview) {
            iKind = ciKindPreview;
        } else if (wPixel == ciColorArt) {
            iKind = ciKindArt;
        } else if (wPixel == ciColorSecond) {
            iKind = ciKindSecond;
        } else if (wPixel == wBlack) {
            iKind = ciKindBlack;
        }

        rgCount[iKind]++;
        if (rgFirst[iKind] < 0) {
            rgFirst[iKind] = iRow;
        }
        rgLast[iKind] = iRow;
    }

    printf("thumbchain %s: preview rows %d..%d count %d; art rows %d..%d count %d; second rows"
        " %d..%d count %d; black rows %d..%d count %d; other count %d\n",
        strFrame, rgFirst[ciKindPreview], rgLast[ciKindPreview], rgCount[ciKindPreview],
        rgFirst[ciKindArt], rgLast[ciKindArt], rgCount[ciKindArt],
        rgFirst[ciKindSecond], rgLast[ciKindSecond], rgCount[ciKindSecond],
        rgFirst[ciKindBlack], rgLast[ciKindBlack], rgCount[ciKindBlack], rgCount[ciKindOther]);
}

void ReportBlackRuns(const char* strFrame)
{
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("thumbchain %s: the render buffer read refused\n", strFrame);
        return;
    }

    int cRuns = 0;
    for (int iRow = 0; iRow < ciTextureSide; iRow++) {
        int iColumn = 0;
        while (iColumn < ciTextureSide) {
            const FxU16* pwRow = rgwFrame + (ciQuadTop + iRow) * ciWidth + ciQuadLeft;
            if (pwRow[iColumn] != 0) {
                iColumn++;
                continue;
            }
            int iLast = iColumn;
            while (iLast + 1 < ciTextureSide && pwRow[iLast + 1] == 0) {
                iLast++;
            }
            printf("thumbchain %s: black row %d columns %d..%d\n", strFrame, iRow, iColumn, iLast);
            cRuns++;
            iColumn = iLast + 1;
        }
    }
    printf("thumbchain %s: %d black runs\n", strFrame, cRuns);
}

int CheckFrameRows(const char* strFrame, FxU16 wBlockColor)
{
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, rgwFrame) == 0) {
        printf("thumbchain %s: the render buffer read refused\n", strFrame);
        return 1;
    }

    int cBlock = 0, cArt = 0, cBlack = 0, cOther = 0;
    int iFirstBlock = -1, iLastBlock = -1;

    for (int iRow = 0; iRow < ciTextureSide; iRow++) {
        for (int iColumn = 0; iColumn < ciTextureSide; iColumn++) {
            const FxU16 wPixel = rgwFrame[(ciQuadTop + iRow) * ciWidth + ciQuadLeft + iColumn];
            const int fPreviewRow = (iRow >= ciPreviewFirstRow && iRow <= ciPreviewLastRow);
            if (wPixel == wBlockColor) {
                cBlock++;
                if (iFirstBlock < 0) {
                    iFirstBlock = iRow;
                }
                iLastBlock = iRow;
            } else if (wPixel == ciColorArt) {
                cArt++;
            } else if (wPixel == 0) {
                cBlack++;
            } else {
                cOther++;
            }
        }
    }

    const int cBlockWanted = ciPreviewRows * ciTextureSide;
    const int cArtWanted = (ciTextureSide - ciPreviewRows) * ciTextureSide;
    const int fGood = (cBlock == cBlockWanted && cArt == cArtWanted && cBlack == 0 && cOther == 0
        && iFirstBlock == ciPreviewFirstRow && iLastBlock == ciPreviewLastRow);

    printf("thumbchain %s: block %d of %d rows %d..%d wanted %d..%d; art %d of %d; black %d; other"
        " %d - %s\n", strFrame, cBlock, cBlockWanted, iFirstBlock, iLastBlock, ciPreviewFirstRow,
        ciPreviewLastRow, cArt, cArtWanted, cBlack, cOther, (fGood != 0) ? "ok" : "WRONG");
    return (fGood != 0) ? 0 : 1;
}

void ReportAndSwap(const char* strFrame, const int fCheck, const FxU16 wBlockColor, int* pfFailed)
{
    ReportFrameRows(strFrame);
    if (fCheck != 0) {
        *pfFailed |= CheckFrameRows(strFrame, wBlockColor);
    }
    grBufferSwap(0);
}

int RunSequence(void)
{
    int fFailed = 0;

    grClipWindow(0, 0, ciWidth, ciHeight);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    SetPageDrawState();

    memset(rgpbLevelFirst, 0, sizeof(rgpbLevelFirst));
    BuildLevelImage(rgpbLevelFirst, ciColorPreview);
    for (int iRow = 0; iRow < ciPreviewFirstRow; iRow++) {
        for (int iColumn = 0; iColumn < ciTextureSide; iColumn++) {
            ((FxU16*) rgpbLevelFirst)[iRow * ciTextureSide + iColumn] = ciColorArt;
        }
    }
    DownloadLevel(rgpbLevelFirst);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawPageQuad();
    ReportBlackRuns("art frame");
    ReportAndSwap("art frame", 1, ciColorPreview, &fFailed);

    BuildLevelImage(rgpbLevelFirst, ciColorPreview);
    DownloadLevel(rgpbLevelFirst);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawPageQuad();
    ReportAndSwap("preview frame", 1, ciColorPreview, &fFailed);

    BuildLevelImage(rgpbLevelSecond, ciColorSecond);
    DownloadLevel(rgpbLevelSecond);
    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawPageQuad();
    ReportAndSwap("second picture drawn frame", 1, ciColorSecond, &fFailed);

    BuildLevelImage(rgpbLevelFirst, ciColorPreview);
    DownloadLevel(rgpbLevelFirst);
    ReportAndSwap("download without draw keeps the frame", 0, 0, &fFailed);

    grBufferClear(0x00000000, 0, GR_WDEPTHVALUE_FARTHEST);
    DrawPageQuad();
    ReportAndSwap("redraw after download frame", 1, ciColorPreview, &fFailed);

    return fFailed;
}

}

int RunThumbnailChainCheck(void)
{
    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);

    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("thumbchain: the native board would not open\n");
        return 1;
    }

    int fFailed = RunSequence();

    grSstWinClose();
    grGlideShutdown();

    printf("thumbchain: %s\n", (fFailed != 0) ? "FAILED"
        : "ok, the preview block the game blits into the page texture arrives on its own rows");
    return fFailed;
}
