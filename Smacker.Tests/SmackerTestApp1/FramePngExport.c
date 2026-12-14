#include "FramePngExport.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "png.h"

static jmp_buf s_ExportJump;

static void ExportPngError(png_structp pPng, png_const_charp pMessage)
{
    (void)pPng;
    (void)pMessage;
    longjmp(s_ExportJump, 1);
}

static void ExportPngWarning(png_structp pPng, png_const_charp pMessage)
{
    (void)pPng;
    (void)pMessage;
}

static unsigned int ReadChannel(unsigned int dwPixel, unsigned int dwMask)
{
    unsigned int dwLowBit = 0u;
    unsigned int dwCount = 0u;
    unsigned int dwBit;
    unsigned int dwChannel;

    for (dwBit = 0u; dwBit < 16u; dwBit++)
    {
        if ((dwMask & (1u << dwBit)) != 0u)
        {
            if (dwCount == 0u)
            {
                dwLowBit = dwBit;
            }
            dwCount++;
        }
    }

    dwChannel = (dwPixel & dwMask) >> dwLowBit;
    if (dwCount >= 8u)
    {
        return dwChannel >> (dwCount - 8u);
    }
    return dwChannel << (8u - dwCount);
}

int FramePngExportWrite(const char* pPath, const unsigned char* pvBits, unsigned int iPitch,
    unsigned int iWidth, unsigned int iHeight, unsigned int iBytesPerPixel,
    unsigned int iRedMask, unsigned int iGreenMask, unsigned int iBlueMask,
    const unsigned char* pvPalette)
{
    png_structp pPng;
    png_infop pInfo;
    FILE* pFile;
    volatile unsigned char* pvRow = NULL;
    unsigned int iRowBytes;
    unsigned int iRow;
    unsigned int iColumn;

    pPng = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, ExportPngError, ExportPngWarning);
    if (pPng == NULL)
    {
        return 0;
    }
    pInfo = png_create_info_struct(pPng);
    if (pInfo == NULL)
    {
        png_destroy_write_struct(&pPng, NULL);
        return 0;
    }
    if (fopen_s(&pFile, pPath, "wb") != 0 || pFile == NULL)
    {
        png_destroy_write_struct(&pPng, &pInfo);
        return 0;
    }

    iRowBytes = iWidth * 3u;
    pvRow = (unsigned char*)malloc(iRowBytes);
    if (pvRow == NULL)
    {
        fclose(pFile);
        png_destroy_write_struct(&pPng, &pInfo);
        return 0;
    }

    if (setjmp(s_ExportJump))
    {
        free((void*)pvRow);
        fclose(pFile);
        png_destroy_write_struct(&pPng, &pInfo);
        return 0;
    }

    png_init_io(pPng, pFile);
    png_set_IHDR(pPng, pInfo, (png_uint_32)iWidth, (png_uint_32)iHeight, 8, PNG_COLOR_TYPE_RGB,
        PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(pPng, pInfo);

    for (iRow = 0u; iRow < iHeight; iRow++)
    {
        const unsigned char* pvSourceRow = pvBits + (size_t)iRow * iPitch;
        for (iColumn = 0u; iColumn < iWidth; iColumn++)
        {
            unsigned char* pvPixel = (unsigned char*)pvRow + (size_t)iColumn * 3u;
            if (iBytesPerPixel == 1u)
            {
                const unsigned int iIndex = pvSourceRow[iColumn];
                pvPixel[0] = pvPalette[iIndex * 3u];
                pvPixel[1] = pvPalette[iIndex * 3u + 1u];
                pvPixel[2] = pvPalette[iIndex * 3u + 2u];
                continue;
            }
            {
                const unsigned short wPixel = ((const unsigned short*)pvSourceRow)[iColumn];
                pvPixel[0] = (unsigned char)ReadChannel(wPixel, iRedMask);
                pvPixel[1] = (unsigned char)ReadChannel(wPixel, iGreenMask);
                pvPixel[2] = (unsigned char)ReadChannel(wPixel, iBlueMask);
            }
        }
        png_write_row(pPng, (png_bytep)(void*)pvRow);
    }

    free((void*)pvRow);
    png_write_end(pPng, NULL);
    png_destroy_write_struct(&pPng, &pInfo);
    fclose(pFile);
    return 1;
}
