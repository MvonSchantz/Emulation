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

#if defined(_DEBUG)

void GLIDE_API gxEnableLogging(FxBool bEnable, const char *pFileName);

void GLIDE_API gxExportBoardState(const char *pStateFileName, const char *pTextureFileName0,
    const char *pTextureFileName1, FxBool bRawTextures);

void GLIDE_API gxBeginRecording(const char *pFileName, const char *pImageFileName);

void GLIDE_API gxStopRecording();

FxBool GLIDE_API gxCaptureBoard(const char *pFolderName);

void GLIDE_API gxDebugDrawOverClipWindow(FxBool bEnable);

#endif

#if defined(PERFORMANCE_TEST)

void GLIDE_API gxBeginPerformanceProfile(const char *pFileName);

void GLIDE_API gxStopPerformanceProfile(void);

#endif

#ifdef __cplusplus
}
#endif

#endif
