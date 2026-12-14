
#include "glidehardware.h"
#include "glideext.h"

void GLIDE_API gxSetResolutionMode(FxI32 mode)
{
	(void) mode;
}

void GLIDE_API gxSetHighResolutionScaling(FxI32 scaling)
{
	(void) scaling;
}

void GLIDE_API gxSetWindowMode(FxBool bPresentInWindow)
{
	(void) bPresentInWindow;
}

void GLIDE_API gxSetWindowTitle(const wchar_t *pWindowTitle)
{
	(void) pWindowTitle;
}

void GLIDE_API gxSetMemoryMode(FxI32 mode, FxU32 dwTextureMemoryMegabytes)
{
	(void) mode;
	(void) dwTextureMemoryMegabytes;
}

void GLIDE_API gxEnableLogging(FxBool bEnable, const char *pFileName)
{
	(void) bEnable;
	(void) pFileName;
}

void GLIDE_API gxExportBoardState(const char *pStateFileName, const char *pTextureFileName0,
    const char *pTextureFileName1, FxBool bRawTextures)
{
	(void) pStateFileName;
	(void) pTextureFileName0;
	(void) pTextureFileName1;
	(void) bRawTextures;
}

FxBool GLIDE_API gxCaptureBoard(const char *pFolderName)
{
	(void) pFolderName;
	return FXFALSE;
}
