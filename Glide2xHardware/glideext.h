#ifndef __GLIDEEXT_H__
#define __GLIDEEXT_H__


#include "glide.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GX_RESOLUTION_NATIVE            0
#define GX_RESOLUTION_HIGH              1

#define GX_MEMORY_NATIVE                0
#define GX_MEMORY_HIGH                  1

void GLIDE_API gxSetResolutionMode(FxI32 mode);

void GLIDE_API gxSetHighResolutionScaling(FxI32 scaling);

void GLIDE_API gxSetWindowMode(FxBool bPresentInWindow);

void GLIDE_API gxSetWindowTitle(const wchar_t *pWindowTitle);

void GLIDE_API gxSetMemoryMode(FxI32 mode, FxU32 dwTextureMemoryMegabytes);

void GLIDE_API gxEnableLogging(FxBool bEnable, const char *pFileName);

void GLIDE_API gxExportBoardState(const char *pStateFileName, const char *pTextureFileName0,
    const char *pTextureFileName1, FxBool bRawTextures);

FxBool GLIDE_API gxCaptureBoard(const char *pFolderName);

#ifdef __cplusplus
}
#endif

#endif
