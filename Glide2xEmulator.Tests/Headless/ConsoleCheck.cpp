#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>
#include <glideutl.h>

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;

constexpr int ciGlyphCells = 4;
constexpr int ciFontWidth = 256;
constexpr int ciFontHeight = 128;
constexpr int ciCellSize = 8;

constexpr float ciGlyphX = 40.0f;
constexpr float ciGlyphY = 40.0f;
constexpr float ciGlyphSize = 40.0f;
constexpr float ciGlyphPitch = 50.0f;

constexpr int ciRenderFrames = 3;
constexpr int ciLastStage = 3;

FxU8 rgFont[ciFontWidth * ciFontHeight];
GrTexInfo tFontInfo;
FxU32 dwFontAddress = 0;

GrMipMapId_t mmidBackground = GR_NULL_MIPMAP_HANDLE;
GrMipMapId_t mmidTriangle = GR_NULL_MIPMAP_HANDLE;

void CellTexel(int iCell, float* pfS, float* pfT)
{
    *pfS = (float) (iCell * ciCellSize);
    *pfT = 0.0f;
}

void BuildFont(void)
{
    memset(rgFont, 0, sizeof(rgFont));
    for (int iCell = 0; iCell < ciGlyphCells; iCell++) {
        for (int y = 0; y < ciCellSize; y++) {
            for (int x = 0; x < ciCellSize; x++)
                rgFont[y * ciFontWidth + iCell * ciCellSize + x] = 0xff;
        }
    }

    tFontInfo.smallLod = GR_LOD_128;
    tFontInfo.largeLod = GR_LOD_128;
    tFontInfo.aspectRatio = GR_ASPECT_2x1;
    tFontInfo.format = GR_TEXFMT_ALPHA_8;
    tFontInfo.data = rgFont;

    dwFontAddress = grTexMaxAddress(0) - grTexCalcMemRequired(GR_LOD_128, GR_LOD_128,
        GR_ASPECT_2x1, GR_TEXFMT_ALPHA_8);
}

void DrawCell(int iCell, float fX, float fY, float fWidth, float fHeight)
{
    GrVertex a, b, c, d;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));
    memset(&d, 0, sizeof(d));

    float fS, fT;
    CellTexel(iCell, &fS, &fT);

    a.oow = b.oow = c.oow = d.oow = 1.0f;
    a.x = c.x = fX;
    a.y = b.y = fY;
    d.x = b.x = fX + fWidth;
    d.y = c.y = fY + fHeight;
    a.tmuvtx[0].sow = c.tmuvtx[0].sow = fS;
    a.tmuvtx[0].tow = b.tmuvtx[0].tow = fT;
    d.tmuvtx[0].sow = b.tmuvtx[0].sow = fS + (float) ciCellSize;
    d.tmuvtx[0].tow = c.tmuvtx[0].tow = fT + (float) ciCellSize;

    grDrawTriangle(&a, &d, &c);
    grDrawTriangle(&a, &b, &d);
}

void DrawHelpFrame(void)
{
    GrState state;

    grBufferClear(0, 0, 0);

    grGlideGetState(&state);

    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_LOCAL,
        GR_COMBINE_LOCAL_CONSTANT, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
    grAlphaCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
    grTexCombine(GR_TMU0, GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE, FXFALSE, FXFALSE);
    grAlphaBlendFunction(GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA,
        GR_BLEND_ONE, GR_BLEND_ZERO);
    grAlphaTestFunction(GR_CMP_ALWAYS);
    grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
    grTexMipMapMode(GR_TMU0, GR_MIPMAP_DISABLE, FXFALSE);
    grDepthBufferFunction(GR_CMP_ALWAYS);
    grAlphaTestReferenceValue(0x1);
    grSstOrigin(GR_ORIGIN_UPPER_LEFT);
    grCullMode(GR_CULL_DISABLE);
    grTexDownloadMipMap(0, dwFontAddress, GR_MIPMAPLEVELMASK_BOTH, &tFontInfo);
    grTexSource(0, dwFontAddress, GR_MIPMAPLEVELMASK_BOTH, &tFontInfo);
    grClipWindow(0, 0, ciWidth, ciHeight);

    grConstantColorValue(0xffffff);
    for (int iCell = 0; iCell < ciGlyphCells; iCell++)
        DrawCell(iCell, ciGlyphX + ciGlyphPitch * iCell, ciGlyphY, ciGlyphSize, ciGlyphSize);

    grGlideSetState(&state);

    grBufferSwap(1);
}

void ApplyRenderState(void)
{
    grRenderBuffer(GR_BUFFER_BACKBUFFER);
    guAlphaSource(GR_ALPHASOURCE_ITERATED_ALPHA);
    grAlphaBlendFunction(GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA,
        GR_BLEND_ONE, GR_BLEND_ZERO);
    grAlphaTestFunction(GR_CMP_ALWAYS);
    grTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);
}

int LoadMipMaps(const char* strBackground, const char* strTriangle)
{
    Gu3dfInfo bgInfo;
    Gu3dfInfo triInfo;

    mmidBackground = GR_NULL_MIPMAP_HANDLE;
    mmidTriangle = GR_NULL_MIPMAP_HANDLE;

    if (!gu3dfGetInfo(strBackground, &bgInfo)) {
        printf("console: the background texture info of %s was refused\n", strBackground);
        return 1;
    }
    bgInfo.data = malloc(bgInfo.mem_required);
    if (bgInfo.data == nullptr || !gu3dfLoad(strBackground, &bgInfo)) {
        printf("console: the background texture of %s was refused\n", strBackground);
        return 1;
    }
    mmidBackground = guTexAllocateMemory(0, GR_MIPMAPLEVELMASK_BOTH, bgInfo.header.width, bgInfo.header.height,
        bgInfo.header.format, GR_MIPMAP_NEAREST, bgInfo.header.small_lod, bgInfo.header.large_lod,
        bgInfo.header.aspect_ratio, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP,
        GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR, 0.0F, FXFALSE);
    if (mmidBackground == GR_NULL_MIPMAP_HANDLE) {
        printf("console: the background mip map would not allocate\n");
        return 1;
    }
    guTexDownloadMipMap(mmidBackground, bgInfo.data, &bgInfo.table.nccTable);
    free(bgInfo.data);

    if (!gu3dfGetInfo(strTriangle, &triInfo)) {
        printf("console: the triangle texture info of %s was refused\n", strTriangle);
        return 1;
    }
    triInfo.data = malloc(triInfo.mem_required);
    if (triInfo.data == nullptr || !gu3dfLoad(strTriangle, &triInfo)) {
        printf("console: the triangle texture of %s was refused\n", strTriangle);
        return 1;
    }
    mmidTriangle = guTexAllocateMemory(0, GR_MIPMAPLEVELMASK_BOTH, triInfo.header.width, triInfo.header.height,
        triInfo.header.format, GR_MIPMAP_NEAREST, triInfo.header.small_lod, triInfo.header.large_lod,
        triInfo.header.aspect_ratio, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP,
        GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR, 0.0F, FXFALSE);
    if (mmidTriangle == GR_NULL_MIPMAP_HANDLE) {
        printf("console: the triangle mip map would not allocate\n");
        return 1;
    }
    guTexDownloadMipMap(mmidTriangle, triInfo.data, &triInfo.table.nccTable);
    free(triInfo.data);

    return 0;
}

void DrawRenderFrame(int iFrame)
{
    GrState state;
    GrVertex a, b, c, d;
    GrVertex x, y, z;

    guColorCombineFunction(GR_COLORCOMBINE_ITRGB);
    grBufferClear(0xffffffff, 0, GR_WDEPTHVALUE_FARTHEST);

    grGlideGetState(&state);
    grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
    guTexSource(mmidBackground);

    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&c, 0, sizeof(c));
    memset(&d, 0, sizeof(d));
    a.x = 0.0f; a.y = 0.0f;
    b.x = (float) ciWidth; b.y = 0.0f;
    c.x = (float) ciWidth; c.y = (float) ciHeight;
    d.x = 0.0f; d.y = (float) ciHeight;
    for (int i = 0; i < 4; i++) {
        GrVertex* ptrV = (i == 0) ? &a : (i == 1) ? &b : (i == 2) ? &c : &d;
        ptrV->a = 255.0f;
        ptrV->oow = 1.0f;
    }
    a.tmuvtx[0].sow = 0.0f; a.tmuvtx[0].tow = 255.0f;
    b.tmuvtx[0].sow = 255.0f; b.tmuvtx[0].tow = 255.0f;
    c.tmuvtx[0].sow = 255.0f; c.tmuvtx[0].tow = 0.0f;
    d.tmuvtx[0].sow = 0.0f; d.tmuvtx[0].tow = 0.0f;
    grDrawTriangle(&a, &b, &c);
    grDrawTriangle(&c, &d, &a);

    grGlideSetState(&state);
    grClipWindow(0, 0, ciWidth, ciHeight);

    memset(&x, 0, sizeof(x));
    memset(&y, 0, sizeof(y));
    memset(&z, 0, sizeof(z));
    x.x = 0.0f; x.y = 0.75f; x.z = 0.0f;
    y.x = -0.75f; y.y = -0.75f; y.z = 0.0f;
    z.x = 0.75f; z.y = -0.75f; z.z = 0.0f;
    for (int i = 0; i < 3; i++) {
        GrVertex* ptrV = (i == 0) ? &x : (i == 1) ? &y : &z;
        ptrV->x = ptrV->x / 2.0f * (float) ciWidth / 2.0f + (float) ciWidth / 2.0f;
        ptrV->y = ptrV->y / 2.0f * (float) ciHeight / 2.0f + (float) ciHeight / 2.0f;
        ptrV->oow = 1.0f / (2.0f * (float) ciHeight);
        ptrV->r = 245.0f;
        ptrV->g = 10.0f;
        ptrV->b = 10.0f;
        ptrV->a = 255.0f;
    }
    x.r = 245.0f; x.g = 10.0f; x.b = 10.0f;
    x.y = 0.75f / 2.0f * (float) ciHeight / 2.0f + (float) ciHeight / 2.0f;
    y.r = 10.0f; y.g = 245.0f; y.b = 10.0f;
    z.r = 10.0f; z.g = 10.0f; z.b = 245.0f;
    grAADrawTriangle(&x, &y, &z, FXTRUE, FXTRUE, FXTRUE);

    (void) iFrame;
    grBufferSwap(1);
}

void CountHelpPixels(int* piWhite, int* piBlack)
{
    FxU16* pwImage = (FxU16*) malloc((size_t) ciWidth * ciHeight * sizeof(FxU16));
    *piWhite = 0;
    *piBlack = 0;
    if (pwImage == nullptr) {
        printf("console: no memory for the frame image\n");
        return;
    }
    if (!grLfbReadRegion(GR_BUFFER_FRONTBUFFER, 0, 0, ciWidth, ciHeight, ciWidth * 2, pwImage)) {
        printf("console: the read of the presented frame was refused\n");
        free(pwImage);
        return;
    }

    for (int iCell = 0; iCell < ciGlyphCells; iCell++) {
        int iLeft = (int) (ciGlyphX + ciGlyphPitch * iCell) + 4;
        int iRight = (int) (ciGlyphX + ciGlyphPitch * iCell + ciGlyphSize) - 4;
        int iTop = (int) ciGlyphY + 4;
        int iBottom = (int) (ciGlyphY + ciGlyphSize) - 4;
        for (int y = iTop; y <= iBottom; y++) {
            for (int x = iLeft; x <= iRight; x++) {
                FxU16 wColor = pwImage[y * ciWidth + x];
                int iRed = (wColor >> 11) & 0x1f;
                int iGreen = (wColor >> 5) & 0x3f;
                int iBlue = wColor & 0x1f;
                if (iRed >= 0x1c && iGreen >= 0x3a && iBlue >= 0x1c)
                    (*piWhite)++;
                else if (iRed == 0 && iGreen == 0 && iBlue == 0)
                    (*piBlack)++;
            }
        }
    }
    free(pwImage);
}

int RunScenario(int iStage, const char* strBackground, const char* strTriangle)
{
    int iWhiteFirst = 0, iBlackFirst = 0;
    int iWhiteSecond = 0, iBlackSecond = 0;

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_LOWER_LEFT, 2, 1)) {
        printf("console: the board would not open\n");
        return 1;
    }

    grColorMask(FXTRUE, FXFALSE);

    DrawHelpFrame();
    CountHelpPixels(&iWhiteFirst, &iBlackFirst);

    if (iStage >= 1)
        ApplyRenderState();
    if (iStage >= 2 && LoadMipMaps(strBackground, strTriangle) != 0) {
        grGlideShutdown();
        return 1;
    }
    if (iStage >= 3) {
        for (int iFrame = 0; iFrame < ciRenderFrames; iFrame++)
            DrawRenderFrame(iFrame);
    }

    DrawHelpFrame();
    CountHelpPixels(&iWhiteSecond, &iBlackSecond);

    printf("console: stage %d: first help %d white of %d, second help %d white of %d -> %s\n",
        iStage, iWhiteFirst, iWhiteFirst + iBlackFirst, iWhiteSecond, iWhiteSecond + iBlackSecond,
        (iWhiteFirst > 0 && iWhiteSecond == 0) ? "SECOND HELP BLACK" : (iWhiteSecond > 0 ? "ok" : "NO HELP AT ALL"));

    grGlideShutdown();
    return (iWhiteFirst > 0 && iWhiteSecond == 0) ? 1 : 0;
}

}

int RunConsoleCheck(void)
{
    const char* strDirectory = getenv("VOODOO_3DF_DIR");
    if (strDirectory == nullptr || strDirectory[0] == 0) {
        printf("console: set VOODOO_3DF_DIR to the folder holding miro.3df and matt1.3df\n");
        return 1;
    }

    char rgBackground[1024];
    char rgTriangle[1024];
    sprintf(rgBackground, "%s\\miro.3df", strDirectory);
    sprintf(rgTriangle, "%s\\matt1.3df", strDirectory);

    BuildFont();

    int fFailed = 0;
    for (int iStage = 0; iStage <= ciLastStage; iStage++) {
        fFailed |= RunScenario(iStage, rgBackground, rgTriangle);
    }

    printf("console: the check reports the counts above; a stage printing SECOND HELP BLACK is the\n"
           "console drawing losing to the render loop's state of that stage.\n");
    return fFailed;
}
