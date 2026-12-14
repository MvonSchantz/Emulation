#include "pch.h"
#include "WatcomEmulation.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <ctype.h>
#include <direct.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

namespace
{
    constexpr size_t NameSize = 8;
    constexpr size_t ExtensionSize = 3;

    const char* LastSeparator(const char* strPath)
    {
        const char* strLast = nullptr;

        for (const char* strScan = strPath; *strScan != '\0'; ++strScan)
        {
            if (*strScan == '\\' || *strScan == '/' || *strScan == ':')
            {
                strLast = strScan;
            }
        }

        return strLast;
    }

    bool IsDotsOnly(const char* strName)
    {
        if (strName[0] != '.')
        {
            return false;
        }

        for (const char* strScan = strName; *strScan != '\0'; ++strScan)
        {
            if (*strScan != '.')
            {
                return false;
            }
        }

        return true;
    }

    const char* LastDot(const char* strName)
    {
        const char* strLast = nullptr;

        for (const char* strScan = strName; *strScan != '\0'; ++strScan)
        {
            if (*strScan == '.')
            {
                strLast = strScan;
            }
        }

        return strLast;
    }
}

const char* WatcomDosShortPath(const char* strPath, char* strShortPath, unsigned int uiBufferSize)
{
    if (strPath == nullptr || strShortPath == nullptr || uiBufferSize == 0)
    {
        return nullptr;
    }

    const char* strSeparator = LastSeparator(strPath);
    const char* strName = strSeparator != nullptr ? strSeparator + 1 : strPath;
    const size_t directorySize = static_cast<size_t>(strName - strPath);

    if (IsDotsOnly(strName))
    {
        const size_t pathSize = strlen(strPath);

        if (pathSize + 1 > uiBufferSize)
        {
            return nullptr;
        }

        memcpy(strShortPath, strPath, pathSize + 1);
        return strShortPath;
    }

    const char* strDot = LastDot(strName);
    const size_t baseSize = strDot != nullptr ? static_cast<size_t>(strDot - strName) : strlen(strName);
    const char* strExtension = strDot != nullptr ? strDot + 1 : "";
    const size_t extensionSize = strlen(strExtension);

    const size_t shortBaseSize = baseSize > NameSize ? NameSize : baseSize;
    const size_t shortExtensionSize = extensionSize > ExtensionSize ? ExtensionSize : extensionSize;
    const size_t totalSize = directorySize + shortBaseSize + (shortExtensionSize > 0 ? 1 + shortExtensionSize : 0);

    if (totalSize + 1 > uiBufferSize)
    {
        return nullptr;
    }

    memcpy(strShortPath, strPath, directorySize);
    for (size_t i = 0; i < shortBaseSize; i++)
    {
        strShortPath[directorySize + i] = static_cast<char>(toupper(strName[i]));
    }
    if (shortExtensionSize > 0)
    {
        strShortPath[directorySize + shortBaseSize] = '.';
        for (size_t i = 0; i < shortExtensionSize; i++)
        {
            strShortPath[directorySize + shortBaseSize + 1 + i] = static_cast<char>(toupper(strExtension[i]));
        }
    }
    strShortPath[totalSize] = '\0';

    return strShortPath;
}

FILE* watcom_fopen(const char* strPath, const char* strMode)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return fopen(strPath, strMode);
    }

    FILE* file = fopen(strPath, strMode);
    if (file != nullptr)
    {
        return file;
    }

    return fopen(strShortPath, strMode);
}

int watcom_open(const char* strPath, int iOpenMode)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return _open(strPath, iOpenMode);
    }

    int file = _open(strPath, iOpenMode);
    if (file != -1)
    {
        return file;
    }

    return _open(strShortPath, iOpenMode);
}

int watcom_access(const char* strPath, int iAccessMode)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return _access(strPath, iAccessMode);
    }

    if (_access(strPath, iAccessMode) == 0)
    {
        return 0;
    }

    return _access(strShortPath, iAccessMode);
}

int watcom_unlink(const char* strPath)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return unlink(strPath);
    }

    if (unlink(strPath) == 0)
    {
        return 0;
    }

    return unlink(strShortPath);
}

int watcom_mkdir(const char* strPath)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return mkdir(strPath);
    }

    return mkdir(strShortPath);
}

int watcom_chdir(const char* strPath)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return chdir(strPath);
    }

    if (chdir(strPath) == 0)
    {
        return 0;
    }

    return chdir(strShortPath);
}

int watcom_stat(const char* strPath, struct stat* pStat)
{
    char strShortPath[WATCOMDOS_PATH_SIZE];

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) == nullptr)
    {
        return stat(strPath, pStat);
    }

    if (stat(strPath, pStat) == 0)
    {
        return 0;
    }

    return stat(strShortPath, pStat);
}

namespace
{
    constexpr char DirIsFirst = 0;
    constexpr char DirNotFirst = 1;
    constexpr char DirMaxForCloseOk = 2;
    constexpr char DirClosed = 3;

    constexpr int DirStepParentPending = 0;
    constexpr int DirStepFoundPending = 1;
    constexpr int DirStepReading = 2;

    struct DirentRecord
    {
        struct dirent dir;
        void* hFind;
        int iStep;
        bool bWildcardSearch;
        WIN32_FIND_DATAA findData;
    };

    char DosAttributes(DWORD dwAttributes)
    {
        char chAttributes = 0;

        if ((dwAttributes & FILE_ATTRIBUTE_READONLY) != 0)
        {
            chAttributes |= _A_RDONLY;
        }
        if ((dwAttributes & FILE_ATTRIBUTE_HIDDEN) != 0)
        {
            chAttributes |= _A_HIDDEN;
        }
        if ((dwAttributes & FILE_ATTRIBUTE_SYSTEM) != 0)
        {
            chAttributes |= _A_SYSTEM;
        }
        if ((dwAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            chAttributes |= _A_SUBDIR;
        }
        if ((dwAttributes & FILE_ATTRIBUTE_ARCHIVE) != 0)
        {
            chAttributes |= _A_ARCH;
        }

        return chAttributes;
    }

    void FillEntryName(struct dirent* pDir, const WIN32_FIND_DATAA& findData)
    {
        const char* strName = findData.cAlternateFileName[0] != '\0' ? findData.cAlternateFileName : findData.cFileName;
        char strShortName[WATCOMDOS_PATH_SIZE];

        if (WatcomDosShortPath(strName, strShortName, sizeof(strShortName)) != nullptr)
        {
            strName = strShortName;
        }

        strncpy(pDir->d_name, strName, sizeof(pDir->d_name) - 1);
        pDir->d_name[sizeof(pDir->d_name) - 1] = '\0';
    }

    void FillEntryTimeAndDate(struct dirent* pDir, const WIN32_FIND_DATAA& findData)
    {
        FILETIME localTime;
        SYSTEMTIME time;

        pDir->d_time = 0;
        pDir->d_date = 0;

        if (FileTimeToLocalFileTime(&findData.ftLastWriteTime, &localTime) == 0
            || FileTimeToSystemTime(&localTime, &time) == 0)
        {
            return;
        }

        pDir->d_time = static_cast<unsigned short>((time.wHour << 11) | (time.wMinute << 5) | (time.wSecond / 2));
        pDir->d_date = static_cast<unsigned short>(((time.wYear - 1980) << 9) | (time.wMonth << 5) | time.wDay);
    }

    bool IsLongNameRecord(const WIN32_FIND_DATAA& findData)
    {
        char strShortName[WATCOMDOS_PATH_SIZE];

        if (findData.cAlternateFileName[0] == '\0')
        {
            return false;
        }

        if (WatcomDosShortPath(findData.cFileName, strShortName, sizeof(strShortName)) == nullptr)
        {
            return false;
        }

        return _stricmp(strShortName, findData.cFileName) != 0;
    }

    void FillEntry(struct dirent* pDir, const WIN32_FIND_DATAA& findData)
    {
        pDir->d_attr = DosAttributes(findData.dwFileAttributes);
        pDir->d_size = static_cast<long>(findData.nFileSizeLow);
        FillEntryName(pDir, findData);
        FillEntryTimeAndDate(pDir, findData);
    }

    void FillDotEntry(struct dirent* pDir, const char* strName)
    {
        pDir->d_attr = _A_SUBDIR;
        pDir->d_time = 0;
        pDir->d_date = 0;
        pDir->d_size = 0;
        strncpy(pDir->d_name, strName, sizeof(pDir->d_name) - 1);
        pDir->d_name[sizeof(pDir->d_name) - 1] = '\0';
    }

    constexpr size_t FindHandleOffset = sizeof(void*) <= 4 ? 4 : 13 - sizeof(void*);

    void StoreFindHandle(struct find_t* pFindData, void* hFind)
    {
        memcpy(pFindData->reserved + FindHandleOffset, &hFind, sizeof(hFind));
    }

    void* LoadFindHandle(const struct find_t* pFindData)
    {
        void* hFind = nullptr;
        memcpy(&hFind, pFindData->reserved + FindHandleOffset, sizeof(hFind));
        return hFind;
    }

    bool WildcardSearchSpec(const char* strSpec)
    {
        return strpbrk(strSpec, "*?") != nullptr;
    }

    constexpr size_t FindWildcardFlagOffset = 3;

    void StoreFindWildcardFlag(struct find_t* pFindData, bool bWildcardSearch)
    {
        pFindData->reserved[FindWildcardFlagOffset] = bWildcardSearch ? 1 : 0;
    }

    bool LoadFindWildcardFlag(const struct find_t* pFindData)
    {
        return pFindData->reserved[FindWildcardFlagOffset] != 0;
    }

    bool MatchesFindAttributes(const WIN32_FIND_DATAA& findData, unsigned int uiAttributes)
    {
        const char chAttributes = DosAttributes(findData.dwFileAttributes);

        if ((chAttributes & _A_SUBDIR) != 0 && (uiAttributes & _A_SUBDIR) == 0)
        {
            return false;
        }

        if ((chAttributes & _A_HIDDEN) != 0 && (uiAttributes & _A_HIDDEN) == 0)
        {
            return false;
        }

        if ((chAttributes & _A_SYSTEM) != 0 && (uiAttributes & _A_SYSTEM) == 0)
        {
            return false;
        }

        return true;
    }

    void FillFindEntry(struct find_t* pFindData, const WIN32_FIND_DATAA& findData)
    {
        const char* strName = findData.cAlternateFileName[0] != '\0' ? findData.cAlternateFileName : findData.cFileName;
        char strShortName[WATCOMDOS_PATH_SIZE];

        pFindData->attrib = DosAttributes(findData.dwFileAttributes);
        pFindData->size = findData.nFileSizeLow;

        if (WatcomDosShortPath(strName, strShortName, sizeof(strShortName)) != nullptr)
        {
            strName = strShortName;
        }

        strncpy(pFindData->name, strName, sizeof(pFindData->name) - 1);
        pFindData->name[sizeof(pFindData->name) - 1] = '\0';

        FILETIME localTime;
        SYSTEMTIME time;

        pFindData->wr_time = 0;
        pFindData->wr_date = 0;

        if (FileTimeToLocalFileTime(&findData.ftLastWriteTime, &localTime) != 0
            && FileTimeToSystemTime(&localTime, &time) != 0)
        {
            pFindData->wr_time = static_cast<unsigned short>((time.wHour << 11) | (time.wMinute << 5) | (time.wSecond / 2));
            pFindData->wr_date = static_cast<unsigned short>(((time.wYear - 1980) << 9) | (time.wMonth << 5) | time.wDay);
        }
    }

    bool IsDirectoryName(const char* strPath)
    {
        if (strPath[0] == '\0')
        {
            return false;
        }

        for (const char* strScan = strPath; strScan[1] != '\0'; ++strScan)
        {
            if (*strScan == '*' || *strScan == '?')
            {
                return false;
            }
        }

        const char chLast = strPath[strlen(strPath) - 1];

        return chLast == '\\' || chLast == '/' || chLast == '.';
    }

    bool BuildContentsPattern(const char* strPath, char* strPattern, size_t iBufferSize)
    {
        size_t pathSize = strlen(strPath);

        if (pathSize + 5 > iBufferSize)
        {
            return false;
        }

        memcpy(strPattern, strPath, pathSize);

        if (pathSize != 0 && strPattern[pathSize - 1] != '\\' && strPattern[pathSize - 1] != '/')
        {
            strPattern[pathSize++] = '\\';
        }

        strcpy(strPattern + pathSize, "*.*");

        return true;
    }

    bool ReportsDotEntries(const char* strPattern)
    {
        const char* strSeparator = LastSeparator(strPattern);
        const char* strName = strSeparator != nullptr ? strSeparator + 1 : strPattern;

        return _stricmp(strName, "*.*") == 0;
    }
}

struct dirent* opendir(const char* strPath)
{
    if (strPath == nullptr)
    {
        return nullptr;
    }

    char strPattern[WATCOMDOS_PATH_SIZE + 6];
    WIN32_FIND_DATAA findData;
    const char* strSearch = strPath;

    if (IsDirectoryName(strPath))
    {
        if (!BuildContentsPattern(strPath, strPattern, sizeof(strPattern)))
        {
            return nullptr;
        }

        strSearch = strPattern;
    }

    HANDLE hFind = FindFirstFileA(strSearch, &findData);

    if (hFind == INVALID_HANDLE_VALUE)
    {
        return nullptr;
    }

    if ((DosAttributes(findData.dwFileAttributes) & _A_SUBDIR) != 0 && !IsDirectoryName(strPath) && !ReportsDotEntries(strSearch))
    {
        FindClose(hFind);

        if (!BuildContentsPattern(strPath, strPattern, sizeof(strPattern)))
        {
            return nullptr;
        }

        hFind = FindFirstFileA(strPattern, &findData);

        if (hFind == INVALID_HANDLE_VALUE)
        {
            return nullptr;
        }

        strSearch = strPattern;
    }

    const bool bWildcardSearch = WildcardSearchSpec(strSearch);

    while (bWildcardSearch && IsLongNameRecord(findData))
    {
        if (FindNextFileA(hFind, &findData) == 0)
        {
            FindClose(hFind);
            return nullptr;
        }
    }

    DirentRecord* pRecord = static_cast<DirentRecord*>(malloc(sizeof(DirentRecord)));

    if (pRecord == nullptr)
    {
        FindClose(hFind);
        return nullptr;
    }

    memset(pRecord, 0, sizeof(*pRecord));

    struct dirent* pDir = &pRecord->dir;
    pRecord->hFind = hFind;
    pRecord->bWildcardSearch = bWildcardSearch;
    pDir->d_openpath = _strdup(strPath);
    pRecord->findData = findData;

    if (ReportsDotEntries(strSearch))
    {
        pRecord->iStep = DirStepParentPending;
        FillDotEntry(pDir, ".");
    }
    else
    {
        pRecord->iStep = DirStepReading;
        FillEntry(pDir, findData);
    }

    pDir->d_first = DirIsFirst;

    return pDir;
}

struct dirent* readdir(struct dirent* pDir)
{
    if (pDir == nullptr || pDir->d_first == DirClosed)
    {
        return nullptr;
    }

    DirentRecord* pRecord = reinterpret_cast<DirentRecord*>(pDir);

    if (pDir->d_first == DirIsFirst)
    {
        pDir->d_first = DirNotFirst;
        return pDir;
    }

    if (pRecord->iStep == DirStepParentPending)
    {
        pRecord->iStep = DirStepFoundPending;
        FillDotEntry(pDir, "..");
        return pDir;
    }

    if (pRecord->iStep == DirStepFoundPending)
    {
        pRecord->iStep = DirStepReading;
        FillEntry(pDir, pRecord->findData);
        return pDir;
    }

    while (FindNextFileA(static_cast<HANDLE>(pRecord->hFind), &pRecord->findData) != 0)
    {
        if (pRecord->bWildcardSearch && IsLongNameRecord(pRecord->findData))
        {
            continue;
        }

        FillEntry(pDir, pRecord->findData);

        return pDir;
    }

    return nullptr;
}

int closedir(struct dirent* pDir)
{
    if (pDir == nullptr || pDir->d_first > DirMaxForCloseOk)
    {
        return 1;
    }

    DirentRecord* pRecord = reinterpret_cast<DirentRecord*>(pDir);

    FindClose(static_cast<HANDLE>(pRecord->hFind));
    pDir->d_first = DirClosed;

    if (pDir->d_openpath != nullptr)
    {
        free(pDir->d_openpath);
        pDir->d_openpath = nullptr;
    }

    free(pRecord);

    return 0;
}

unsigned int _dos_getfileattr(const char* strPath, unsigned int* pAttributes)
{
    if (strPath == nullptr || pAttributes == nullptr)
    {
        return ERROR_PATH_NOT_FOUND;
    }

    char strShortPath[WATCOMDOS_PATH_SIZE];
    const char* strOpenPath = strPath;

    if (WatcomDosShortPath(strPath, strShortPath, sizeof(strShortPath)) != nullptr)
    {
        strOpenPath = strShortPath;
    }

    const DWORD dwAttributes = GetFileAttributesA(strOpenPath);

    if (dwAttributes == INVALID_FILE_ATTRIBUTES)
    {
        return ERROR_FILE_NOT_FOUND;
    }

    *pAttributes = (*pAttributes & 0xFFFF0000u) | static_cast<unsigned int>(DosAttributes(dwAttributes));

    return 0;
}

unsigned int _dos_findfirst(const char* strFileSpec, unsigned int uiAttributes, struct find_t* pFindData)
{
    if (strFileSpec == nullptr || pFindData == nullptr)
    {
        return ERROR_FILE_NOT_FOUND;
    }

    StoreFindHandle(pFindData, nullptr);

    char strShortPath[WATCOMDOS_PATH_SIZE];
    const char* strSearch = strFileSpec;

    if (WatcomDosShortPath(strFileSpec, strShortPath, sizeof(strShortPath)) != nullptr)
    {
        strSearch = strShortPath;
    }

    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA(strSearch, &findData);

    if (hFind == INVALID_HANDLE_VALUE)
    {
        return ERROR_FILE_NOT_FOUND;
    }

    const bool bWildcardSearch = WildcardSearchSpec(strSearch);

    while (!MatchesFindAttributes(findData, uiAttributes) || (bWildcardSearch && IsLongNameRecord(findData)))
    {
        if (FindNextFileA(hFind, &findData) == 0)
        {
            FindClose(hFind);
            return ERROR_NO_MORE_FILES;
        }
    }

    FillFindEntry(pFindData, findData);
    StoreFindHandle(pFindData, hFind);
    StoreFindWildcardFlag(pFindData, bWildcardSearch);

    return 0;
}

unsigned int _dos_findnext(struct find_t* pFindData)
{
    if (pFindData == nullptr)
    {
        return ERROR_FILE_NOT_FOUND;
    }

    HANDLE hFind = static_cast<HANDLE>(LoadFindHandle(pFindData));

    if (hFind == nullptr || hFind == INVALID_HANDLE_VALUE)
    {
        return ERROR_HANDLE_EOF;
    }

    const bool bWildcardSearch = LoadFindWildcardFlag(pFindData);
    WIN32_FIND_DATAA findData;

    while (FindNextFileA(hFind, &findData) != 0)
    {
        if (bWildcardSearch && IsLongNameRecord(findData))
        {
            continue;
        }

        FillFindEntry(pFindData, findData);

        return 0;
    }

    return ERROR_NO_MORE_FILES;
}

unsigned int _dos_findclose(struct find_t* pFindData)
{
    if (pFindData == nullptr)
    {
        return ERROR_FILE_NOT_FOUND;
    }

    HANDLE hFind = static_cast<HANDLE>(LoadFindHandle(pFindData));

    if (hFind == nullptr || hFind == INVALID_HANDLE_VALUE)
    {
        return ERROR_INVALID_HANDLE;
    }

    FindClose(hFind);
    StoreFindHandle(pFindData, nullptr);

    return 0;
}
