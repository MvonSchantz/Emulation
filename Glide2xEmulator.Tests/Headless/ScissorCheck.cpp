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

static const GrColor_t cdwClearColor = 0x00ff00ff;

static const int ciCellWidth = 75;
static const int ciCellHeight = 70;
static const int ciGridLeft = 20;
static const int ciGridTop = 20;

static constexpr float CellCenterX(int iColumn)
{
    return (float) (ciGridLeft + iColumn * ciCellWidth + ciCellWidth / 2);
}

static constexpr float CellCenterY(int iRow)
{
    return (float) (ciGridTop + iRow * ciCellHeight + ciCellHeight / 2);
}

#define SHAPE_CELLCENTER(iColumn, iRow) (CellCenterX(iColumn), CellCenterY(iRow))
#define SHAPE_FULLREGION { 0, 0, ciWidth, ciHeight }
#define SHAPE_CELLREGION(iColumn, iRow) { ciGridLeft + (iColumn) * ciCellWidth, \
    ciGridTop + (iRow) * ciCellHeight, ciCellWidth, ciCellHeight }

enum ShapeKind {
    ShapeSolid, ShapeAntialiasedTriangle, ShapePoint, ShapeAntialiasedPoint, ShapeLine,
    ShapeAntialiasedLine, ShapePolygon, ShapePlanarFan
};

struct Shape {
    ShapeKind tKind;
    const char* strName;
    float rgfCorners[10];
    int rgClip[4];
    int rgRegion[4];
    int rgAntialiased[3];
    int fCullNegative;
};

#define SHAPE_FULLCLIP { 0, 0, ciWidth, ciHeight }

static const Shape rgShapes[] = {
    { ShapeSolid, "cell triangle", { SHAPE_CELLCENTER(0, 0), SHAPE_CELLCENTER(1, 0),
        SHAPE_CELLCENTER(0, 1) }, SHAPE_FULLCLIP, SHAPE_CELLREGION(0, 0), { 0, 0, 0 }, 0 },
    { ShapeSolid, "cell sliver", { SHAPE_CELLCENTER(1, 0), SHAPE_CELLCENTER(2, 0),
        SHAPE_CELLCENTER(1, 1) }, SHAPE_FULLCLIP, SHAPE_CELLREGION(1, 0), { 0, 0, 0 }, 0 },
    { ShapeSolid, "subpixel triangle", { 200.4f, 20.6f, 201.2f, 20.9f, 200.8f, 21.5f },
        SHAPE_FULLCLIP, { 195, 15, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "one pixel triangle", { 270.0f, 20.0f, 271.0f, 20.0f, 270.0f, 21.0f },
        SHAPE_FULLCLIP, { 265, 15, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "frame covering triangle", { -500.0f, -500.0f, 1500.0f, -500.0f, 500.0f,
        1500.0f }, SHAPE_FULLCLIP, SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeSolid, "thin vertical", { 320.0f, 0.0f, 321.0f, 479.0f, 320.0f, 479.0f },
        SHAPE_FULLCLIP, { 310, 0, 20, 480 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "thin horizontal", { 0.0f, 300.0f, 639.0f, 301.0f, 639.0f, 300.0f },
        SHAPE_FULLCLIP, { 0, 292, 640, 20 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "corner triangle", { 0.0f, 0.0f, 639.0f, 0.0f, 0.0f, 479.0f }, SHAPE_FULLCLIP,
        SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeSolid, "collinear degenerate", { 100.0f, 100.0f, 200.0f, 100.0f, 300.0f, 100.0f },
        SHAPE_FULLCLIP, { 90, 85, 220, 40 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "coincident degenerate", { 150.0f, 150.0f, 150.0f, 150.0f, 150.0f, 150.0f },
        SHAPE_FULLCLIP, { 140, 140, 30, 30 }, { 0, 0, 0 }, 0 },

    { ShapeAntialiasedTriangle, "aa triangle all", { SHAPE_CELLCENTER(3, 0),
        SHAPE_CELLCENTER(4, 0), SHAPE_CELLCENTER(3, 1) }, SHAPE_FULLCLIP,
        SHAPE_CELLREGION(3, 0), { 1, 1, 1 }, 0 },
    { ShapeAntialiasedTriangle, "aa triangle left", { SHAPE_CELLCENTER(4, 0),
        SHAPE_CELLCENTER(5, 0), SHAPE_CELLCENTER(4, 1) }, SHAPE_FULLCLIP,
        SHAPE_CELLREGION(4, 0), { 1, 0, 0 }, 0 },
    { ShapeAntialiasedTriangle, "aa triangle top", { SHAPE_CELLCENTER(5, 0),
        SHAPE_CELLCENTER(6, 0), SHAPE_CELLCENTER(5, 1) }, SHAPE_FULLCLIP,
        SHAPE_CELLREGION(5, 0), { 0, 1, 0 }, 0 },
    { ShapeAntialiasedTriangle, "aa triangle right", { SHAPE_CELLCENTER(6, 0),
        SHAPE_CELLCENTER(7, 0), SHAPE_CELLCENTER(6, 1) }, SHAPE_FULLCLIP,
        SHAPE_CELLREGION(6, 0), { 0, 0, 1 }, 0 },
    { ShapeAntialiasedTriangle, "aa subpixel", { 550.4f, 20.6f, 551.2f, 20.9f, 550.8f, 21.5f },
        SHAPE_FULLCLIP, { 545, 15, 20, 20 }, { 1, 1, 1 }, 0 },
    { ShapeAntialiasedTriangle, "aa triangle at the frame's first pixels", { 0.0f, 0.0f, 40.0f,
        0.0f, 0.0f, 40.0f }, SHAPE_FULLCLIP, { 0, 0, 50, 50 }, { 1, 1, 1 }, 0 },
    { ShapeAntialiasedTriangle, "aa triangle at the frame's last pixels", { 600.0f, 440.0f,
        639.0f, 479.0f, 560.0f, 479.0f }, SHAPE_FULLCLIP, { 550, 430, 90, 50 }, { 1, 1, 1 }, 0 },

    { ShapePoint, "point", { SHAPE_CELLCENTER(0, 2), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_CELLREGION(0, 2), { 0, 0, 0 }, 0 },
    { ShapePoint, "point at the frame's first pixel", { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 0, 0, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapePoint, "point at the frame's last pixel", { 639.0f, 479.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 620, 460, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapePoint, "point off the frame", { 700.0f, 700.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedPoint, "aa point", { SHAPE_CELLCENTER(1, 2), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_CELLREGION(1, 2), { 0, 0, 0 }, 0 },
    { ShapeAntialiasedPoint, "aa point at the frame's first pixel", { 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 0, 0, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedPoint, "aa point at the frame's last pixel", { 639.0f, 479.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 620, 460, 20, 20 }, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedPoint, "aa point off the frame", { -3.4f, -4.6f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 0, 0, 20, 20 }, { 0, 0, 0 }, 0 },

    { ShapeLine, "line diagonal", { SHAPE_CELLCENTER(2, 2), SHAPE_CELLCENTER(4, 4), 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeLine, "line across the frame", { 0.0f, 0.0f, 639.0f, 479.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeLine, "line vertical", { 200.0f, 60.0f, 200.0f, 420.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f }, SHAPE_FULLCLIP, { 190, 50, 20, 380 }, { 0, 0, 0 }, 0 },
    { ShapeLine, "line horizontal", { 60.0f, 200.0f, 580.0f, 200.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, { 50, 190, 540, 20 }, { 0, 0, 0 }, 0 },
    { ShapeLine, "line of no length", { 350.0f, 100.0f, 350.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, { 340, 90, 30, 30 }, { 0, 0, 0 }, 0 },
    { ShapeLine, "line across the left edge", { -20.0f, 100.0f, 60.0f, 160.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 0, 90, 80, 90 }, { 0, 0, 0 }, 0 },
    { ShapeLine, "line off the frame", { 700.0f, 700.0f, 800.0f, 800.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f }, SHAPE_FULLCLIP, SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedLine, "aa line diagonal", { SHAPE_CELLCENTER(5, 2),
        SHAPE_CELLCENTER(7, 4), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP,
        SHAPE_FULLREGION, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedLine, "aa line horizontal", { 0.0f, 240.0f, 639.0f, 240.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 0, 230, 640, 20 }, { 0, 0, 0 }, 0 },
    { ShapeAntialiasedLine, "aa line across the bottom edge", { 300.0f, 470.0f, 500.0f, 520.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, SHAPE_FULLCLIP, { 290, 460, 220, 20 },
        { 0, 0, 0 }, 0 },

    { ShapePolygon, "polygon", { SHAPE_CELLCENTER(0, 4), SHAPE_CELLCENTER(1, 4),
        SHAPE_CELLCENTER(1, 5), SHAPE_CELLCENTER(0, 5), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f }, SHAPE_FULLCLIP, { 20, 300, 150, 140 }, { 0, 0, 0 }, 0 },
    { ShapePlanarFan, "planar fan", { SHAPE_CELLCENTER(2, 4), SHAPE_CELLCENTER(3, 4),
        SHAPE_CELLCENTER(3, 5), SHAPE_CELLCENTER(2, 5), SHAPE_CELLCENTER(1, 5) }, SHAPE_FULLCLIP,
        { 95, 300, 225, 140 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "triangle across the left edge", { -60.0f, 380.0f, 40.0f, 350.0f, 20.0f,
        440.0f }, SHAPE_FULLCLIP, { 0, 340, 60, 120 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "triangle across the top edge", { 420.0f, -40.0f, 500.0f, 40.0f, 380.0f, 30.0f },
        SHAPE_FULLCLIP, { 370, 0, 140, 60 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "triangle across the right edge", { 600.0f, 200.0f, 700.0f, 240.0f, 620.0f,
        300.0f }, SHAPE_FULLCLIP, { 590, 190, 50, 130 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "triangle across the bottom edge", { 100.0f, 440.0f, 200.0f, 520.0f, 60.0f,
        500.0f }, SHAPE_FULLCLIP, { 50, 430, 160, 50 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "triangle above the frame", { -50.0f, -50.0f, 20.0f, -50.0f, 0.0f, -20.0f },
        SHAPE_FULLCLIP, { 0, 0, 40, 40 }, { 0, 0, 0 }, 0 },
    { ShapeSolid, "culled winding", { SHAPE_CELLCENTER(6, 4), SHAPE_CELLCENTER(6, 5),
        SHAPE_CELLCENTER(7, 4) }, SHAPE_FULLCLIP, { 470, 300, 150, 140 }, { 0, 0, 0 }, 1 },
};

static void SetVertex(GrVertex* ptrV, float x, float y, int iColor)
{
    memset(ptrV, 0, sizeof(*ptrV));
    ptrV->x = x;
    ptrV->y = y;
    ptrV->z = 0.0f;
    ptrV->r = (float) (16 + (iColor * 37) % 224);
    ptrV->g = (float) (16 + (iColor * 91) % 224);
    ptrV->b = (float) (16 + (iColor * 151) % 224);
    ptrV->a = 255.0f;
    ptrV->ooz = 65535.0f;
    ptrV->oow = 1.0f;
    for (int i = 0; i < GLIDE_NUM_TMU; i++) {
        ptrV->tmuvtx[i].sow = 0.0f;
        ptrV->tmuvtx[i].tow = 0.0f;
        ptrV->tmuvtx[i].oow = 1.0f;
    }
}

static void DrawShape(const Shape& tShape, int iColor)
{
    const float* rgf = tShape.rgfCorners;
    const int iCorners = (tShape.tKind == ShapePolygon) ? 4
        : ((tShape.tKind == ShapePlanarFan) ? 5 : 3);

    GrVertex rgVerts[5];
    for (int i = 0; i < iCorners; i++) {
        SetVertex(&rgVerts[i], rgf[i * 2], rgf[i * 2 + 1], iColor);
    }

    grCullMode(tShape.fCullNegative ? GR_CULL_NEGATIVE : GR_CULL_DISABLE);

    if (tShape.tKind == ShapeSolid) {
        grDrawTriangle(&rgVerts[0], &rgVerts[1], &rgVerts[2]);
    }
    else if (tShape.tKind == ShapeAntialiasedTriangle) {
        grAADrawTriangle(&rgVerts[0], &rgVerts[1], &rgVerts[2],
            (tShape.rgAntialiased[0] != 0) ? FXTRUE : FXFALSE,
            (tShape.rgAntialiased[1] != 0) ? FXTRUE : FXFALSE,
            (tShape.rgAntialiased[2] != 0) ? FXTRUE : FXFALSE);
    }
    else if (tShape.tKind == ShapePoint) {
        grDrawPoint(&rgVerts[0]);
    }
    else if (tShape.tKind == ShapeAntialiasedPoint) {
        grAADrawPoint(&rgVerts[0]);
    }
    else if (tShape.tKind == ShapeLine) {
        grDrawLine(&rgVerts[0], &rgVerts[1]);
    }
    else if (tShape.tKind == ShapeAntialiasedLine) {
        grAADrawLine(&rgVerts[0], &rgVerts[1]);
    }
    else if (tShape.tKind == ShapePolygon) {
        static const int rgIndex[4] = { 0, 1, 2, 3 };
        grDrawPolygon(4, rgIndex, rgVerts);
    }
    else {
        grDrawPlanarPolygonVertexList(5, rgVerts);
    }
}

static void ErrorPrinter(const char* strText, FxBool bFatal)
{
    printf("scissor: Glide error%s: %s\n", bFatal ? " (fatal)" : "", strText);
}

static void SetDrawState(void)
{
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
}

static int ReadRegion(std::vector<FxU16>& rgRegion, int iLeft, int iTop, int iWidth, int iHeight)
{
    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);

    if (!grLfbLock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565,
        GR_ORIGIN_UPPER_LEFT, FXFALSE, &info)) {
        printf("scissor: the read lock failed\n");
        return 1;
    }

    const int iStrideWords = (int) (info.strideInBytes / 2);
    const FxU16* pwPlane = (const FxU16*) info.lfbPtr;
    rgRegion.assign((size_t) iWidth * iHeight, 0);
    for (int iY = 0; iY < iHeight; iY++) {
        memcpy(rgRegion.data() + (size_t) iY * iWidth,
            pwPlane + (size_t) (iTop + iY) * iStrideWords + (size_t) iLeft,
            (size_t) iWidth * sizeof(FxU16));
    }

    grLfbUnlock(GR_LFB_READ_ONLY, GR_BUFFER_FRONTBUFFER);
    return 0;
}

static FxU16 ClearColor565(void)
{
    return (FxU16) (((((cdwClearColor >> 16) & 0xff) >> 3) << 11)
        | ((((cdwClearColor >> 8) & 0xff) >> 2) << 5)
        | (((cdwClearColor & 0xff) >> 3) << 0));
}

struct CompareTotals {
    unsigned long qwCompared;
    unsigned long qwDiff;
    unsigned long qwPaintedBox;
    unsigned long qwPaintedWindow;
};

#if defined(_DEBUG)

static int RunModeSet(const int (*ptrrgModes)[5], int cModes, const char* const* rgstrMode,
    CompareTotals& tTotals)
{
    const int cShapes = (int) (sizeof(rgShapes) / sizeof(rgShapes[0]));
    const FxU16 dwClear565 = ClearColor565();

    for (int iMode = 0; iMode < cModes; iMode++) {
        grSstOrigin((GrOriginLocation_t) ptrrgModes[iMode][4]);
        grClipWindow((FxU32) ptrrgModes[iMode][0], (FxU32) ptrrgModes[iMode][1],
            (FxU32) ptrrgModes[iMode][2], (FxU32) ptrrgModes[iMode][3]);

        for (int iShape = 0; iShape < cShapes; iShape++) {
            const Shape& tShape = rgShapes[iShape];

            int iLeft = tShape.rgRegion[0], iTop = tShape.rgRegion[1];
            int iWidth = tShape.rgRegion[2], iHeight = tShape.rgRegion[3];
            if (iLeft < 0) {
                iWidth += iLeft;
                iLeft = 0;
            }
            if (iTop < 0) {
                iHeight += iTop;
                iTop = 0;
            }
            if (iLeft + iWidth > ciWidth) {
                iWidth = ciWidth - iLeft;
            }
            if (iTop + iHeight > ciHeight) {
                iHeight = ciHeight - iTop;
            }
            if (iWidth <= 0 || iHeight <= 0) {
                continue;
            }

            std::vector<FxU16> rgBoxPath, rgWindowPath;
            for (int iPass = 0; iPass < 2; iPass++) {
                gxDebugDrawOverClipWindow((iPass == 0) ? FXFALSE : FXTRUE);
                grBufferClear(cdwClearColor, 0, 0);
                DrawShape(tShape, iShape + 1);
                if (ReadRegion((iPass == 0) ? rgBoxPath : rgWindowPath, iLeft, iTop, iWidth,
                    iHeight) != 0) {
                    return 1;
                }
            }
            gxDebugDrawOverClipWindow(FXFALSE);

            const size_t cPixels = (rgBoxPath.size() < rgWindowPath.size()) ? rgBoxPath.size()
                : rgWindowPath.size();
            for (size_t t = 0; t < cPixels; t++) {
                tTotals.qwCompared++;
                if (rgBoxPath[t] != dwClear565) {
                    tTotals.qwPaintedBox++;
                }
                if (rgWindowPath[t] != dwClear565) {
                    tTotals.qwPaintedWindow++;
                }
                if (rgBoxPath[t] == rgWindowPath[t]) {
                    continue;
                }
                tTotals.qwDiff++;
                if (tTotals.qwDiff <= 10UL) {
                    printf("scissor: %s / %s pixel (%d,%d) = 0x%04x over the triangle's box, "
                        "0x%04x over the clip window\n", rgstrMode[iMode], tShape.strName,
                        (int) (iLeft + (int) (t % (size_t) iWidth)),
                        (int) (iTop + (int) (t / (size_t) iWidth)),
                        (unsigned) rgBoxPath[t], (unsigned) rgWindowPath[t]);
                }
            }
        }
    }

    return 0;
}

#endif

int RunScissorCheck(void)
{
#if !defined(_DEBUG)
    printf("scissor: the window path is compiled out of this build; the check runs in the debug build\n");
    return 0;
#else

    grErrorSetCallback(ErrorPrinter);

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);

    CompareTotals tTotals = { 0, 0, 0, 0 };

    static const int rgNativeModes[3][5] = {
        { 0, 0, ciWidth, ciHeight, GR_ORIGIN_UPPER_LEFT },
        { 120, 90, 520, 390, GR_ORIGIN_UPPER_LEFT },
        { 0, 0, ciWidth, ciHeight, GR_ORIGIN_LOWER_LEFT },
    };
    static const char* rgstrNativeModes[3] = { "full window, upper left", "inset window, upper left",
        "full window, lower left" };

    gxSetResolutionMode(GX_RESOLUTION_NATIVE);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 1, 1)) {
        printf("scissor: grSstWinOpen failed\n");
        return 1;
    }
    SetDrawState();
    if (RunModeSet(rgNativeModes, 3, rgstrNativeModes, tTotals) != 0) {
        return 1;
    }
    grSstWinClose();

    static const int rgHighModes[2][5] = {
        { 0, 0, ciWidth, ciHeight, GR_ORIGIN_UPPER_LEFT },
        { 0, 0, ciWidth, ciHeight, GR_ORIGIN_LOWER_LEFT },
    };
    static const char* rgstrHighModes[2] = { "full window, upper left, scaling 2",
        "full window, lower left, scaling 2" };

    gxSetResolutionMode(GX_RESOLUTION_HIGH);
    gxSetHighResolutionScaling(2);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ARGB,
        GR_ORIGIN_UPPER_LEFT, 1, 1)) {
        printf("scissor: grSstWinOpen failed at the high resolution board\n");
        return 1;
    }
    SetDrawState();
    if (RunModeSet(rgHighModes, 2, rgstrHighModes, tTotals) != 0) {
        return 1;
    }
    grSstWinClose();
    gxSetResolutionMode(GX_RESOLUTION_NATIVE);

    const int fClean = (tTotals.qwDiff == 0UL
        && tTotals.qwPaintedBox == tTotals.qwPaintedWindow) ? 1 : 0;
    printf("scissor: %d shapes under %d board modes, %lu pixels compared, %lu painted over the "
        "boxes, %lu painted over the window, %lu pixels differ\n",
        (int) (sizeof(rgShapes) / sizeof(rgShapes[0])), 5, tTotals.qwCompared,
        tTotals.qwPaintedBox, tTotals.qwPaintedWindow, tTotals.qwDiff);
    printf("scissor: %s\n", fClean ? "ok, the triangles' boxes paint the pixels the clip window painted"
        : "FAILED, the triangles' boxes paint other pixels than the clip window");

    grGlideShutdown();
    return fClean ? 0 : 1;
#endif
}
