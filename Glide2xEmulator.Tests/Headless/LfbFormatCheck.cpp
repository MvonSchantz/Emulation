#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <glide.h>

#include "HeadlessChecks.h"

namespace {

constexpr int ciWidth = 640;
constexpr int ciHeight = 480;
constexpr int ciBlock = 64;
constexpr int ciDstX = 32;
constexpr int ciDstY = 32;
constexpr FxU32 ciClearColor = 0x00204060;

enum ESourceLayout {
    ciLayout565 = 0,
    ciLayout555 = 1,
    ciLayout888 = 2,
    ciLayout565Depth = 3,
    ciLayout555Depth = 4
};

const FxU8 rgColorRed[8] = { 248, 24, 248, 24, 248, 24, 248, 120 };
const FxU8 rgColorGreen[8] = { 40, 40, 248, 248, 24, 248, 120, 0 };
const FxU8 rgColorBlue[8] = { 24, 248, 24, 248, 248, 248, 120, 0 };

FxU16 Color565(FxU8 bRed, FxU8 bGreen, FxU8 bBlue)
{
    return (FxU16)((((int) bRed >> 3) << 11) | (((int) bGreen >> 2) << 5) | ((int) bBlue >> 3));
}

FxU16 Source555Word(FxU16 wColor565)
{
    return (FxU16)(0x8000 | ((wColor565 >> 1) & 0x7C00) | ((wColor565 >> 1) & 0x03E0) | (wColor565 & 0x1f));
}

FxU16 Color555Expanded(FxU8 bRed, FxU8 bGreen, FxU8 bBlue)
{
    int iRed5 = (int) bRed >> 3;
    int iGreen5 = ((int) bGreen >> 2) >> 1;
    int iBlue5 = (int) bBlue >> 3;
    return (FxU16)((iRed5 << 11) | (iGreen5 << 6) | ((iGreen5 & 1) << 5) | iBlue5);
}

int ColorIndexOf(int x, int y)
{
    return (x + y) & 7;
}

FxU32 SourceWord(int iLayout, int x, int y)
{
    int iColor = ColorIndexOf(x, y);
    FxU16 w565 = Color565(rgColorRed[iColor], rgColorGreen[iColor], rgColorBlue[iColor]);
    switch (iLayout) {
        case ciLayout565:
            return (FxU32) w565;
        case ciLayout555:
            return (FxU32) Source555Word(w565);
        case ciLayout888:
            return ((FxU32) 0xff << 24) | ((FxU32) rgColorRed[iColor] << 16)
                | ((FxU32) rgColorGreen[iColor] << 8) | (FxU32) rgColorBlue[iColor];
        case ciLayout565Depth:
            return ((FxU32) (0x1234 + x) << 16) | (FxU32) w565;
        default:
            return ((FxU32) (0x1234 + x) << 16) | (FxU32) Source555Word(w565);
    }
}

int LayoutBytes(int iLayout)
{
    return (iLayout == ciLayout565 || iLayout == ciLayout555) ? 2 : 4;
}

void BuildBlock(FxU8* pbBlock, int iLayout)
{
    int iBytes = LayoutBytes(iLayout);
    for (int y = 0; y < ciBlock; y++) {
        FxU8* pbRow = pbBlock + (size_t) y * (size_t) ciBlock * (size_t) iBytes;
        for (int x = 0; x < ciBlock; x++) {
            FxU32 dwWord = SourceWord(iLayout, x, y);
            memcpy(pbRow + (size_t) x * (size_t) iBytes, &dwWord, (size_t) iBytes);
        }
    }
}

void BuildExpected(FxU16* pwExpected, int iLayout)
{
    for (int y = 0; y < ciBlock; y++) {
        for (int x = 0; x < ciBlock; x++) {
            int iColor = ColorIndexOf(x, y);
            if (iLayout == ciLayout555 || iLayout == ciLayout555Depth)
                pwExpected[y * ciBlock + x] = Color555Expanded(rgColorRed[iColor], rgColorGreen[iColor],
                    rgColorBlue[iColor]);
            else
                pwExpected[y * ciBlock + x] = Color565(rgColorRed[iColor], rgColorGreen[iColor],
                    rgColorBlue[iColor]);
        }
    }
}

int CountSurroundWrong(FxU16 wBackground)
{
    FxU16* pwFrame = (FxU16*) malloc((size_t) ciWidth * (size_t) ciHeight * sizeof(FxU16));
    int cChecked = 0;
    int cWrong = 0;
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, (FxU32) ciWidth, (FxU32) ciHeight,
        (FxU32) ciWidth * 2, pwFrame) == 0) {
        free(pwFrame);
        return -1;
    }
    for (int y = 0; y < ciHeight; y++) {
        for (int x = 0; x < ciWidth; x++) {
            if (x >= ciDstX && x < ciDstX + ciBlock && y >= ciDstY && y < ciDstY + ciBlock)
                continue;
            cChecked++;
            if (pwFrame[(size_t) y * (size_t) ciWidth + (size_t) x] != wBackground) {
                if (cWrong == 0)
                    printf("  surround: pixel (%d,%d) reads 0x%04x, the cleared color is 0x%04x\n",
                        x, y, (unsigned) pwFrame[(size_t) y * (size_t) ciWidth + (size_t) x], (unsigned) wBackground);
                cWrong++;
            }
        }
    }
    free(pwFrame);
    printf("  surround: %d of %d pixels outside the block are not the cleared color\n", cWrong, cChecked);
    return cWrong;
}

int RunRegionStage(const char* strName, GrLfbSrcFmt_t tFormat, int iLayout, const FxU8* pbBlock,
    const FxU16* pwExpected, FxU16 wBackground)
{
    grBufferClear(ciClearColor, 0, 0);

    int nWrite = grLfbWriteRegion(GR_BUFFER_BACKBUFFER, (FxU32) ciDstX, (FxU32) ciDstY, tFormat,
        (FxU32) ciBlock, (FxU32) ciBlock, (FxI32) (ciBlock * LayoutBytes(iLayout)), (void*) pbBlock);

    FxU16 rgRead[ciBlock * ciBlock];
    memset(rgRead, 0xcd, sizeof(rgRead));
    int nRead = grLfbReadRegion(GR_BUFFER_BACKBUFFER, (FxU32) ciDstX, (FxU32) ciDstY, (FxU32) ciBlock,
        (FxU32) ciBlock, (FxU32) ciBlock * 2, rgRead);

    int cWrong = 0;
    int iFirstX = 0, iFirstY = 0;
    for (int y = 0; y < ciBlock; y++) {
        for (int x = 0; x < ciBlock; x++) {
            if (rgRead[y * ciBlock + x] != pwExpected[y * ciBlock + x]) {
                if (cWrong == 0) {
                    iFirstX = x;
                    iFirstY = y;
                }
                cWrong++;
            }
        }
    }

    int cSurroundWrong = CountSurroundWrong(wBackground);
    printf("%s: write %s, read %s, %d of %d block pixels wrong", strName,
        nWrite != 0 ? "ok" : "FAILED", nRead != 0 ? "ok" : "FAILED", cWrong, ciBlock * ciBlock);
    if (cWrong != 0) {
        int iColor = ColorIndexOf(iFirstX, iFirstY);
        printf(", first at (%d,%d): color (%d,%d,%d), expected 0x%04x, read 0x%04x", iFirstX, iFirstY,
            (int) rgColorRed[iColor], (int) rgColorGreen[iColor], (int) rgColorBlue[iColor],
            (unsigned) pwExpected[iFirstY * ciBlock + iFirstX], (unsigned) rgRead[iFirstY * ciBlock + iFirstX]);
    }
    printf("\n");

    return (nWrite == 0 || nRead == 0 || cWrong != 0 || cSurroundWrong != 0) ? 1 : 0;
}

int RunLockStage(const char* strName, GrLfbWriteMode_t tMode, int iLayout, const FxU16* pwExpected)
{
    grBufferClear(ciClearColor, 0, 0);

    const int iBytes = LayoutBytes(iLayout);

    GrLfbInfo_t info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!grLfbLock(GR_LFB_WRITE_ONLY, GR_BUFFER_BACKBUFFER, tMode, GR_ORIGIN_UPPER_LEFT, FXFALSE, &info)) {
        printf("%s: FAILED - the write lock of the back buffer in mode %d refused\n", strName, (int) tMode);
        return 1;
    }

    int fStrideWrong = (info.strideInBytes != (FxU32) (ciWidth * iBytes)) ? 1 : 0;
    FxU8* pbImage = (FxU8*) info.lfbPtr;
    for (int y = 0; y < ciBlock; y++) {
        FxU8* pbRow = pbImage + ((size_t) (ciDstY + y) * (size_t) info.strideInBytes)
            + ((size_t) ciDstX * (size_t) iBytes);
        for (int x = 0; x < ciBlock; x++) {
            FxU32 dwWord = SourceWord(iLayout, x, y);
            memcpy(pbRow + (size_t) x * (size_t) iBytes, &dwWord, (size_t) iBytes);
        }
    }
    grLfbUnlock(GR_LFB_WRITE_ONLY, GR_BUFFER_BACKBUFFER);

    FxU16 rgRead[ciBlock * ciBlock];
    memset(rgRead, 0xcd, sizeof(rgRead));
    int nRead = grLfbReadRegion(GR_BUFFER_BACKBUFFER, (FxU32) ciDstX, (FxU32) ciDstY, (FxU32) ciBlock,
        (FxU32) ciBlock, (FxU32) ciBlock * 2, rgRead);

    int cWrong = 0;
    for (int i = 0; i < ciBlock * ciBlock; i++) {
        if (rgRead[i] != pwExpected[i])
            cWrong++;
    }

    printf("%s: stride %d bytes (expected %d), read %s, %d of %d block pixels wrong\n", strName,
        (int) info.strideInBytes, ciWidth * iBytes, nRead != 0 ? "ok" : "FAILED", cWrong, ciBlock * ciBlock);
    if (fStrideWrong != 0)
        printf("  stride FAILED: the board's stride of this layout is width x %d bytes\n", iBytes);

    return (fStrideWrong != 0 || nRead == 0 || cWrong != 0) ? 1 : 0;
}

}

int RunLfbFormatCheck(void)
{
    int fFailed = 0;

    GlideSst::SetHeadless(FXTRUE);
    grGlideInit();
    grSstSelect(0);
    if (!grSstWinOpen(0, GR_RESOLUTION_640x480, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR,
        GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        printf("lfb formats: the board would not open\n");
        return 1;
    }

    grColorMask(FXTRUE, FXFALSE);
    grDitherMode(GR_DITHER_DISABLE);

    grBufferClear(ciClearColor, 0, 0);
    FxU16 wBackground = 0;
    if (grLfbReadRegion(GR_BUFFER_BACKBUFFER, 0, 0, 1, 1, 2, &wBackground) == 0) {
        printf("lfb formats: FAILED - the cleared frame would not read back\n");
        grGlideShutdown();
        return 1;
    }
    printf("lfb formats: the cleared frame reads back 0x%04x\n", (unsigned) wBackground);

    FxU8* pbBlock = (FxU8*) malloc((size_t) ciBlock * ciBlock * 4);
    FxU16* pwExpected = (FxU16*) malloc((size_t) ciBlock * ciBlock * sizeof(FxU16));

    BuildBlock(pbBlock, ciLayout565);
    BuildExpected(pwExpected, ciLayout565);
    fFailed |= RunRegionStage("565", GR_LFB_SRC_FMT_565, ciLayout565, pbBlock, pwExpected, wBackground);

    BuildBlock(pbBlock, ciLayout555);
    BuildExpected(pwExpected, ciLayout555);
    fFailed |= RunRegionStage("555", GR_LFB_SRC_FMT_555, ciLayout555, pbBlock, pwExpected, wBackground);
    fFailed |= RunRegionStage("1555", GR_LFB_SRC_FMT_1555, ciLayout555, pbBlock, pwExpected, wBackground);

    BuildBlock(pbBlock, ciLayout888);
    BuildExpected(pwExpected, ciLayout888);
    fFailed |= RunRegionStage("888", GR_LFB_SRC_FMT_888, ciLayout888, pbBlock, pwExpected, wBackground);
    fFailed |= RunRegionStage("8888", GR_LFB_SRC_FMT_8888, ciLayout888, pbBlock, pwExpected, wBackground);

    BuildBlock(pbBlock, ciLayout565Depth);
    BuildExpected(pwExpected, ciLayout565Depth);
    fFailed |= RunRegionStage("565_DEPTH", GR_LFB_SRC_FMT_565_DEPTH, ciLayout565Depth, pbBlock, pwExpected, wBackground);

    BuildBlock(pbBlock, ciLayout555Depth);
    BuildExpected(pwExpected, ciLayout555Depth);
    fFailed |= RunRegionStage("555_DEPTH", GR_LFB_SRC_FMT_555_DEPTH, ciLayout555Depth, pbBlock, pwExpected, wBackground);
    fFailed |= RunRegionStage("1555_DEPTH", GR_LFB_SRC_FMT_1555_DEPTH, ciLayout555Depth, pbBlock, pwExpected, wBackground);

    BuildExpected(pwExpected, ciLayout888);
    fFailed |= RunLockStage("write lock 888", GR_LFBWRITEMODE_888, ciLayout888, pwExpected);
    fFailed |= RunLockStage("write lock 8888", GR_LFBWRITEMODE_8888, ciLayout888, pwExpected);
    BuildExpected(pwExpected, ciLayout555Depth);
    fFailed |= RunLockStage("write lock 555_DEPTH", GR_LFBWRITEMODE_555_DEPTH, ciLayout555Depth, pwExpected);
    fFailed |= RunLockStage("write lock 1555_DEPTH", GR_LFBWRITEMODE_1555_DEPTH, ciLayout555Depth, pwExpected);
    BuildExpected(pwExpected, ciLayout565);
    fFailed |= RunLockStage("write lock 565", GR_LFBWRITEMODE_565, ciLayout565, pwExpected);

    free(pbBlock);
    free(pwExpected);
    grGlideShutdown();

    printf("lfb formats: %s\n", fFailed ? "FAILED" : "ok");
    return fFailed;
}
