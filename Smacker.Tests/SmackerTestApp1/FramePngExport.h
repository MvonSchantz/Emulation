#ifndef FRAMEPNGEXPORT_H
#define FRAMEPNGEXPORT_H

#ifdef __cplusplus
extern "C" {
#endif

int FramePngExportWrite(const char* pPath, const unsigned char* pvBits, unsigned int iPitch,
    unsigned int iWidth, unsigned int iHeight, unsigned int iBytesPerPixel,
    unsigned int iRedMask, unsigned int iGreenMask, unsigned int iBlueMask,
    const unsigned char* pvPalette);

#ifdef __cplusplus
}
#endif

#endif
