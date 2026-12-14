#ifndef __GLIDE_LOGGER_H__
#define __GLIDE_LOGGER_H__


#include <windows.h>

#ifndef GLIDE_LOGGER_TARGET_DLL
#define GLIDE_LOGGER_TARGET_DLL "glide2x_real.dll"
#endif

typedef struct
{
    const char *pImportName;
    void **ppSlot;
} GlideLoggerImport;

extern const GlideLoggerImport g_rgLoggerImports[];
extern const unsigned int g_iLoggerImportCount;

void GlideLogger_RecordName(const char *pName);

void GlideLogger_RecordArgs(const char *pName, unsigned int dwCount, ...);

unsigned int GlideLogger_FloatBits(float value);

#endif
