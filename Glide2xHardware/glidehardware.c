
#include <windows.h>
#include <stdio.h>
#include "glidehardware.h"

typedef struct
{
    CRITICAL_SECTION csLog;
    FILE *pLogFile;
    unsigned int dwSequence;
    HMODULE hModuleDriver;
    unsigned int dwMissingImports;
} GlideHardwareState;

static GlideHardwareState g_glideHardware;
static INIT_ONCE g_initOpenDriver = INIT_ONCE_STATIC_INIT;

static int GlideHardware_ReadEnvironment(const char *pName, char *rgpValue, unsigned int iValueSize)
{
    unsigned int iLength = GetEnvironmentVariableA(pName, rgpValue, iValueSize);
    return (iLength > 0 && iLength < iValueSize) ? 1 : 0;
}

static void GlideHardware_BuildLogPath(char *rgpPath, unsigned int iPathSize)
{
    char rgpOverride[MAX_PATH];

    rgpOverride[0] = '\0';
    if (GlideHardware_ReadEnvironment(GLIDE_HARDWARE_LOG_PATH_ENV, rgpOverride, MAX_PATH))
    {
        lstrcpynA(rgpPath, rgpOverride, (int)iPathSize);
        return;
    }
    lstrcpynA(rgpPath, GLIDE_HARDWARE_LOG_FILE, (int)iPathSize);
}

static void GlideHardware_BuildDriverName(char *rgpName, unsigned int iNameSize)
{
    if (GlideHardware_ReadEnvironment(GLIDE_HARDWARE_TARGET_DLL_ENV, rgpName, iNameSize))
    {
        return;
    }
    lstrcpynA(rgpName, GLIDE_HARDWARE_TARGET_DLL, (int)iNameSize);
}

static void GlideHardware_LoadDriver(void)
{
    char rgpName[MAX_PATH];

    GlideHardware_BuildDriverName(rgpName, MAX_PATH);
    if (strchr(rgpName, '\\') != 0 || strchr(rgpName, '/') != 0)
    {
        g_glideHardware.hModuleDriver = LoadLibraryExA(rgpName, 0, LOAD_WITH_ALTERED_SEARCH_PATH);
        return;
    }
    g_glideHardware.hModuleDriver = LoadLibraryA(rgpName);
}

static void GlideHardware_ExportName(const GlideHardwareImport *pImport, char *rgpName,
                                     unsigned int iNameSize)
{
#ifdef _M_IX86
    (void) iNameSize;
    sprintf(rgpName, "_%s@%u", pImport->pName, pImport->dwArgumentBytes);
#else
    (void) pImport->dwArgumentBytes;
    lstrcpynA(rgpName, pImport->pName, (int) iNameSize);
#endif
}

static BOOL CALLBACK GlideHardware_OpenDriver(PINIT_ONCE pInitOnce, PVOID pvParameter, PVOID *pvContext)
{
    char rgpName[MAX_PATH];
    unsigned int iIndex;

    (void) pInitOnce;
    (void) pvParameter;
    (void) pvContext;

    InitializeCriticalSection(&g_glideHardware.csLog);

#if defined(GLIDE_ENABLE_LOGGING)
    char rgpPath[MAX_PATH];

    GlideHardware_BuildLogPath(rgpPath, MAX_PATH);
    g_glideHardware.pLogFile = fopen(rgpPath, "wb");
    if (g_glideHardware.pLogFile != 0)
    {
        fprintf(g_glideHardware.pLogFile, "=== glide2x hardware pass-through: logging to %s ===\r\n", rgpPath);
    }
#endif

    GlideHardware_BuildDriverName(rgpName, MAX_PATH);
    GlideHardware_LoadDriver();
    if (g_glideHardware.pLogFile != 0)
    {
        fprintf(g_glideHardware.pLogFile, "=== driver %s: %s ===\r\n", rgpName,
                g_glideHardware.hModuleDriver != 0 ? "loaded" : "NOT LOADED");
    }

    for (iIndex = 0; iIndex < g_iHardwareImportCount; iIndex++)
    {
        GlideHardware_ExportName(&g_rgHardwareImports[iIndex], rgpName, MAX_PATH);
        *g_rgHardwareImports[iIndex].ppSlot = (void *) GetProcAddress(g_glideHardware.hModuleDriver,
                                                                      rgpName);
        if (*g_rgHardwareImports[iIndex].ppSlot == 0)
        {
            g_glideHardware.dwMissingImports++;
            if (g_glideHardware.pLogFile != 0)
            {
                fprintf(g_glideHardware.pLogFile, "=== missing export %s ===\r\n",
                        g_rgHardwareImports[iIndex].pName);
            }
        }
    }
    if (g_glideHardware.pLogFile != 0)
    {
        fprintf(g_glideHardware.pLogFile, "=== entry points resolved: %u of %u, %u missing ===\r\n",
                g_iHardwareImportCount - g_glideHardware.dwMissingImports,
                g_iHardwareImportCount, g_glideHardware.dwMissingImports);
        fflush(g_glideHardware.pLogFile);
    }
    return TRUE;
}

void GlideHardware_Resolve(void)
{
    InitOnceExecuteOnce(&g_initOpenDriver, GlideHardware_OpenDriver, 0, 0);
}

static void GlideHardware_Enter(void)
{
    GlideHardware_Resolve();
    EnterCriticalSection(&g_glideHardware.csLog);
}

static void GlideHardware_Leave(void)
{
    LeaveCriticalSection(&g_glideHardware.csLog);
}

HMODULE GlideHardware_DriverModule(void)
{
    GlideHardware_Enter();
    return g_glideHardware.hModuleDriver;
}

void GlideHardware_LogName(const char *pName)
{
    GlideHardware_Enter();
    if (g_glideHardware.pLogFile != 0)
    {
        g_glideHardware.dwSequence++;
        fprintf(g_glideHardware.pLogFile, "%06u %s\r\n", g_glideHardware.dwSequence, pName);
        fflush(g_glideHardware.pLogFile);
    }
    GlideHardware_Leave();
}

void GlideHardware_LogArgs(const char *pName, unsigned int dwCount, ...)
{
    va_list rgArgs;
    unsigned int iIndex;

    GlideHardware_Enter();
    if (g_glideHardware.pLogFile != 0)
    {
        g_glideHardware.dwSequence++;
        fprintf(g_glideHardware.pLogFile, "%06u %s", g_glideHardware.dwSequence, pName);
        va_start(rgArgs, dwCount);
        for (iIndex = 0; iIndex < dwCount; iIndex++)
        {
            fprintf(g_glideHardware.pLogFile, " %x", va_arg(rgArgs, unsigned int));
        }
        va_end(rgArgs);
        fprintf(g_glideHardware.pLogFile, "\r\n");
        fflush(g_glideHardware.pLogFile);
    }
    GlideHardware_Leave();
}

unsigned int GlideHardware_FloatBits(float value)
{
    return *(unsigned int *) &value;
}
