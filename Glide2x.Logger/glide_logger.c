
#include <windows.h>
#include <stdio.h>
#include "glide_logger.h"

static CRITICAL_SECTION g_csLogger;
static FILE *g_pLogFile = 0;
static unsigned int g_dwSequence = 0;
static HMODULE g_hModuleReal = 0;
static int iResolved = 0;

static HINSTANCE g_hInstance = 0;

static void GlideLogger_BuildDirectory(char *rgpDirectory, unsigned int iPathSize)
{
    char rgpPath[MAX_PATH];
    char *pSlash;

    unsigned int iLength = GetModuleFileNameA(g_hInstance, rgpPath, MAX_PATH);
    if (iLength == 0 || iLength >= MAX_PATH)
    {
        rgpDirectory[0] = '.';
        rgpDirectory[1] = '\0';
        return;
    }
    lstrcpynA(rgpDirectory, rgpPath, (int)iPathSize);
    pSlash = strrchr(rgpDirectory, '\\');
    if (pSlash != 0)
    {
        *pSlash = '\0';
    }
}

static void GlideLogger_BuildLogPath(char *rgpPath, unsigned int iPathSize)
{
    char rgpDirectory[MAX_PATH];
    char rgpOverride[MAX_PATH];

    rgpOverride[0] = '\0';
    GetEnvironmentVariableA("GLIDE2X_LOG_PATH", rgpOverride, MAX_PATH);
    if (rgpOverride[0] != '\0')
    {
        lstrcpynA(rgpPath, rgpOverride, (int)iPathSize);
        return;
    }

    GlideLogger_BuildDirectory(rgpDirectory, MAX_PATH);
    wsprintfA(rgpPath, "%s\\glide2x_calls.log", rgpDirectory);
}

static void GlideLogger_ResolveImports(void)
{
    char rgpPath[MAX_PATH];
    char rgpDirectory[MAX_PATH];
    char rgpTargetName[MAX_PATH];
    unsigned int iIndex;
    unsigned int iMissing = 0;

    if (g_pLogFile == 0)
    {
        GlideLogger_BuildLogPath(rgpPath, MAX_PATH);
        g_pLogFile = fopen(rgpPath, "wb");
        if (g_pLogFile != 0)
        {
            fprintf(g_pLogFile, "=== glide2x call logger: logging to %s ===\r\n", rgpPath);
        }
    }

    rgpTargetName[0] = '\0';
    GetEnvironmentVariableA("GLIDE_LOGGER_TARGET_DLL", rgpTargetName, MAX_PATH);
    if (rgpTargetName[0] == '\0')
    {
        lstrcpynA(rgpTargetName, GLIDE_LOGGER_TARGET_DLL, MAX_PATH);
    }
    GlideLogger_BuildDirectory(rgpDirectory, MAX_PATH);
    wsprintfA(rgpPath, "%s\\%s", rgpDirectory, rgpTargetName);
    g_hModuleReal = LoadLibraryExA(rgpPath, 0, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (g_pLogFile != 0)
    {
        fprintf(g_pLogFile, "=== real module %s: %s ===\r\n", rgpPath,
                g_hModuleReal != 0 ? "loaded" : "NOT LOADED");
    }

    for (iIndex = 0; iIndex < g_iLoggerImportCount; iIndex++)
    {
        *g_rgLoggerImports[iIndex].ppSlot = (void *)GetProcAddress(g_hModuleReal,
                                                                    g_rgLoggerImports[iIndex].pImportName);
        if (*g_rgLoggerImports[iIndex].ppSlot == 0)
        {
            iMissing++;
            if (g_pLogFile != 0)
            {
                fprintf(g_pLogFile, "=== missing export %s ===\r\n",
                        g_rgLoggerImports[iIndex].pImportName);
            }
        }
    }
    if (g_pLogFile != 0)
    {
        fprintf(g_pLogFile, "=== imports resolved: %u of %u, %u missing ===\r\n",
                g_iLoggerImportCount - iMissing, g_iLoggerImportCount, iMissing);
        fflush(g_pLogFile);
    }
}

static void GlideLogger_Enter(void)
{
    EnterCriticalSection(&g_csLogger);
    if (!iResolved)
    {
        iResolved = 1;
        GlideLogger_ResolveImports();
    }
}

static void GlideLogger_Leave(void)
{
    LeaveCriticalSection(&g_csLogger);
}

void GlideLogger_RecordName(const char *pName)
{
    GlideLogger_Enter();
    if (g_pLogFile != 0)
    {
        g_dwSequence++;
        fprintf(g_pLogFile, "%06u %s\r\n", g_dwSequence, pName);
        fflush(g_pLogFile);
    }
    GlideLogger_Leave();
}

void GlideLogger_RecordArgs(const char *pName, unsigned int dwCount, ...)
{
    va_list rgArgs;
    unsigned int iIndex;

    GlideLogger_Enter();
    if (g_pLogFile != 0)
    {
        g_dwSequence++;
        fprintf(g_pLogFile, "%06u %s", g_dwSequence, pName);
        va_start(rgArgs, dwCount);
        for (iIndex = 0; iIndex < dwCount; iIndex++)
        {
            fprintf(g_pLogFile, " %x", va_arg(rgArgs, unsigned int));
        }
        va_end(rgArgs);
        fprintf(g_pLogFile, "\r\n");
        fflush(g_pLogFile);
    }
    GlideLogger_Leave();
}

unsigned int GlideLogger_FloatBits(float value)
{
    return *(unsigned int *)&value;
}

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID pvReserved)
{
    (void)pvReserved;
    if (dwReason == DLL_PROCESS_ATTACH)
    {
        g_hInstance = hInstance;
        InitializeCriticalSection(&g_csLogger);
        DisableThreadLibraryCalls(hInstance);
    }
    else if (dwReason == DLL_PROCESS_DETACH)
    {
        GlideLogger_Enter();
        if (g_pLogFile != 0)
        {
            fprintf(g_pLogFile, "=== glide2x call logger: detached after %u calls ===\r\n", g_dwSequence);
            fclose(g_pLogFile);
            g_pLogFile = 0;
        }
        GlideLogger_Leave();
        DeleteCriticalSection(&g_csLogger);
    }
    return TRUE;
}
