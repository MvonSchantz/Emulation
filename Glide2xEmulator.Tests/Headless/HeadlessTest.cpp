#include <stdio.h>
#include <string.h>

#include "glide.h"
#include "glideutl.h"
#include "glideext.h"

#include "Direct3D11Emulation.h"

#include "HeadlessChecks.h"

static const int ciWidth = 640;
static const int ciHeight = 480;

static void SetVertex(GrVertex* ptrV, float x, float y, float r, float g, float b, float a)
{
    memset(ptrV, 0, sizeof(*ptrV));
    ptrV->x = x;
    ptrV->y = y;
    ptrV->z = 0.0f;
    ptrV->r = r;
    ptrV->g = g;
    ptrV->b = b;
    ptrV->a = a;
    ptrV->ooz = 65535.0f;
    ptrV->oow = 1.0f;
    for (int i = 0; i < GLIDE_NUM_TMU; i++) {
        ptrV->tmuvtx[i].sow = 0.0f;
        ptrV->tmuvtx[i].tow = 0.0f;
        ptrV->tmuvtx[i].oow = 1.0f;
    }
}

static int ReadBackPixel(FxU16* ptrOut, int iX, int iY)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);

    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565,
        GR_ORIGIN_UPPER_LEFT, FXFALSE, &info)) {
        return -1;
    }

    const FxU16* pwRow = (const FxU16*) info.lfbPtr;
    FxU16 wPixel = pwRow[(size_t) iY * (info.strideInBytes / 2) + (size_t) iX];

    grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);

    *ptrOut = wPixel;
    return 0;
}

static void ReportPixel(const char* strName, int iX, int iY)
{
    FxU16 w = 0;
    if (ReadBackPixel(&w, iX, iY) != 0) {
        printf("%s: the read lock failed\n", strName);
        return;
    }
    int r = ((w >> 11) & 0x1f) << 3;
    int g = ((w >> 5) & 0x3f) << 2;
    int b = (w & 0x1f) << 3;
    printf("%s: (%d,%d) = 0x%04x rgb(%d,%d,%d)\n", strName, iX, iY, w, r, g, b);
}

static FxU16 rgTexture[64 * 64];

static void BuildTexture(void)
{
    for (int t = 0; t < 64; t++) {
        for (int s = 0; s < 64; s++) {
            int r = (s < 32) ? 31 : 0;
            int g = (s < 32) ? 0 : 56;
            int b = (t >> 3) & 0x1f;
            rgTexture[t * 64 + s] = (FxU16) ((r << 11) | (g << 5) | b);
        }
    }
}

static void ErrorPrinter(const char* strText, FxBool bFatal)
{
    printf("Glide error%s: %s\n", bFatal ? " (fatal)" : "", strText);
}

int RunHeadlessSmokeTest(int argc, char* argv[])
{
    (void) argc;
    (void) argv;

    grErrorSetCallback(ErrorPrinter);

    GlideSst::SetHeadless(FXTRUE);
    printf("headless = %d, hardware = %d\n", Direct3D11Display::IsHeadless(),
        Direct3D11Display::IsHeadlessHardware());

    grGlideInit();
    grSstSelect(0);

    GrSstPerfStats_t stats;
    GrHwConfiguration hw;

    int nResult = grSstQueryHardware(&hw);
    printf("QueryHardware = %d, num_sst = %d, texelfx = %d, tmuRam = %d\n", (int) nResult,
        hw.num_sst, hw.SSTs[0].sstBoard.Voodoo2Config.nTexelfx,
        hw.SSTs[0].sstBoard.Voodoo2Config.tmuConfig[0].tmuRam);

    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("grSstWinOpen FAILED\n");
        return 1;
    }
    printf("the board opened at %ux%u\n",
        (unsigned) grSstScreenWidth(), (unsigned) grSstScreenHeight());

    grSstOrigin(GR_ORIGIN_UPPER_LEFT);
    grClipWindow(0, 0, ciWidth, ciHeight);
    grColorMask(FXTRUE, FXFALSE);
    grCullMode(GR_CULL_DISABLE);
    grDepthBufferMode(GR_DEPTHBUFFER_DISABLE);
    grDepthMask(FXFALSE);
    grAlphaTestFunction(GR_CMP_ALWAYS);
    grAlphaTestReferenceValue(0);
    grChromakeyMode(GR_CHROMAKEY_DISABLE);
    grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
    grDitherMode(GR_DITHER_DISABLE);
    grFogMode(GR_FOG_DISABLE);
    grSstPerfStats(&stats);

    grBufferClear(0x00204060, 0, 0);
    grBufferSwap(0);
    ReportPixel("clear center", ciWidth / 2, ciHeight / 2);
    ReportPixel("clear corner", 4, 4);

    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_ITERATED, FXFALSE);
    grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);
    grAlphaBlendFunction(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);

    grBufferClear(0x00000000, 0, 0);

    GrVertex rgTri[3];
    SetVertex(&rgTri[0], 100.0f, 100.0f, 255.0f, 0.0f, 0.0f, 255.0f);
    SetVertex(&rgTri[1], 400.0f, 100.0f, 0.0f, 255.0f, 0.0f, 255.0f);
    SetVertex(&rgTri[2], 250.0f, 400.0f, 0.0f, 0.0f, 255.0f, 255.0f);
    grDrawTriangle(&rgTri[0], &rgTri[1], &rgTri[2]);
    grBufferSwap(0);

    ReportPixel("solid barycenter", 250, 200);
    ReportPixel("solid top edge", 250, 104);
    ReportPixel("solid outside", 500, 400);

    BuildTexture();

    GrTexInfo tex;
    memset(&tex, 0, sizeof(tex));
    tex.smallLod = GR_LOD_64;
    tex.largeLod = GR_LOD_64;
    tex.aspectRatio = GR_ASPECT_1x1;
    tex.format = GR_TEXFMT_RGB_565;
    tex.data = rgTexture;

    FxU32 dwAddress = grTexMinAddress(GR_TMU0);
    grTexDownloadMipMap(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tex);
    grTexSource(GR_TMU0, dwAddress, GR_MIPMAPLEVELMASK_BOTH, &tex);
    grTexMipMapMode(GR_TMU0, GR_MIPMAP_DISABLE, FXFALSE);
    grTexFilterMode(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
    grTexClampMode(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    guTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);
    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_TEXTURE, FXFALSE);
    grAlphaCombine(GR_COMBINE_FUNCTION_LOCAL, GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_LOCAL_ITERATED, GR_COMBINE_OTHER_NONE, FXFALSE);

    grBufferClear(0x00000000, 0, 0);

    GrVertex rgTex[3];
    SetVertex(&rgTex[0], 100.0f, 100.0f, 255.0f, 255.0f, 255.0f, 255.0f);
    SetVertex(&rgTex[1], 500.0f, 100.0f, 255.0f, 255.0f, 255.0f, 255.0f);
    SetVertex(&rgTex[2], 300.0f, 440.0f, 255.0f, 255.0f, 255.0f, 255.0f);
    for (int i = 0; i < 3; i++) {
        rgTex[i].tmuvtx[0].sow = (rgTex[i].x - 100.0f) * (256.0f / 400.0f);
        rgTex[i].tmuvtx[0].tow = (rgTex[i].y - 100.0f) * (256.0f / 340.0f);
    }
    grDrawTriangle(&rgTex[0], &rgTex[1], &rgTex[2]);
    grBufferSwap(0);

    ReportPixel("textured left", 150, 150);
    ReportPixel("textured right", 400, 150);
    ReportPixel("textured middle", 280, 300);

    guTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_OTHER);
    grBufferClear(0x00000000, 0, 0);
    grDrawTriangle(&rgTex[0], &rgTex[1], &rgTex[2]);
    grBufferSwap(0);
    ReportPixel("passthrough", 150, 150);
    guTexCombineFunction(GR_TMU0, GR_TEXTURECOMBINE_DECAL);

    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER, GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE, GR_COMBINE_OTHER_ITERATED, FXFALSE);
    grTexMipMapMode(GR_TMU0, GR_MIPMAP_DISABLE, FXFALSE);

    grBufferClear(0x00000000, 0, 0);

    GrVertex rgPoint;
    SetVertex(&rgPoint, 300.0f, 200.0f, 255.0f, 255.0f, 255.0f, 255.0f);
    grDrawPoint(&rgPoint);

    GrVertex rgL1, rgL2;
    SetVertex(&rgL1, 100.0f, 300.0f, 0.0f, 255.0f, 255.0f, 255.0f);
    SetVertex(&rgL2, 500.0f, 300.0f, 0.0f, 255.0f, 255.0f, 255.0f);
    grDrawLine(&rgL1, &rgL2);
    grBufferSwap(0);

    ReportPixel("point", 300, 200);
    ReportPixel("line", 300, 300);
    ReportPixel("off the line", 300, 340);

    grDepthBufferMode(GR_DEPTHBUFFER_ZBUFFER);
    grDepthBufferFunction(GR_CMP_GREATER);
    grDepthMask(FXTRUE);

    grBufferClear(0x00000000, 0, GR_ZDEPTHVALUE_FARTHEST);

    GrVertex rgFar[3], rgNear[3];
    SetVertex(&rgFar[0], 100.0f, 100.0f, 255.0f, 0.0f, 0.0f, 255.0f);
    SetVertex(&rgFar[1], 500.0f, 100.0f, 255.0f, 0.0f, 0.0f, 255.0f);
    SetVertex(&rgFar[2], 300.0f, 440.0f, 255.0f, 0.0f, 0.0f, 255.0f);
    for (int i = 0; i < 3; i++) {
        rgFar[i].ooz = 65535.0f / 8000.0f;
        rgNear[i].ooz = 65535.0f / 4000.0f;
    }
    SetVertex(&rgNear[0], 100.0f, 100.0f, 0.0f, 255.0f, 0.0f, 255.0f);
    SetVertex(&rgNear[1], 500.0f, 100.0f, 0.0f, 255.0f, 0.0f, 255.0f);
    SetVertex(&rgNear[2], 300.0f, 440.0f, 0.0f, 255.0f, 0.0f, 255.0f);
    grDrawTriangle(&rgFar[0], &rgFar[1], &rgFar[2]);
    grDrawTriangle(&rgNear[0], &rgNear[1], &rgNear[2]);
    grBufferSwap(0);

    ReportPixel("depth winner", 300, 200);

    grSstPerfStats(&stats);
    printf("pixelsIn=%u chromaFail=%u zFail=%u aFail=%u pixelsOut=%u\n",
        stats.pixelsIn, stats.chromaFail, stats.zFuncFail, stats.aFuncFail, stats.pixelsOut);

    grSstWinClose();
    grGlideShutdown();

    printf("done\n");
    return 0;
}
