#ifndef __GLIDEHARDWARE_H__
#define __GLIDEHARDWARE_H__


#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif


#ifndef GLIDE_HARDWARE_TARGET_DLL
#define GLIDE_HARDWARE_TARGET_DLL "glide2x.dll"
#endif

#ifndef GLIDE_HARDWARE_LOG_FILE
#define GLIDE_HARDWARE_LOG_FILE "glide2x_hardware_calls.log"
#endif

#define GLIDE_HARDWARE_TARGET_DLL_ENV "GLIDE_HARDWARE_TARGET_DLL"
#define GLIDE_HARDWARE_LOG_PATH_ENV "GLIDE_HARDWARE_LOG_PATH"

typedef struct
{
    const char *pName;
    unsigned int dwArgumentBytes;
    void **ppSlot;
} GlideHardwareImport;

extern const GlideHardwareImport g_rgHardwareImports[];
extern const unsigned int g_iHardwareImportCount;

HMODULE GlideHardware_DriverModule(void);

void GlideHardware_Resolve(void);

void GlideHardware_LogName(const char *pName);

void GlideHardware_LogArgs(const char *pName, unsigned int dwCount, ...);

unsigned int GlideHardware_FloatBits(float value);

#ifdef GLIDE_ENABLE_LOGGING

#define GLIDE_LOG_NAME(functionName) \
    GlideHardware_LogName(functionName)
#define GLIDE_LOG_CALL(functionName, argumentCount, ...) \
    GlideHardware_LogArgs(functionName, (unsigned int)(argumentCount), __VA_ARGS__)

#else

#define GLIDE_LOG_NAME(functionName) \
    GlideHardware_Resolve()
#define GLIDE_LOG_CALL(functionName, argumentCount, ...) \
    GlideHardware_Resolve()

#endif

#ifdef __cplusplus
}
#endif

#endif
