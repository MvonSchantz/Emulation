#include "pch.h"
#include "Iso9660Emulation.h"
#include "Iso9660Internal.h"
#include "Iso9660Log.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

using namespace Iso9660Internal;

namespace
{
    Iso9660Find* AsWalk(ISO9660_FIND* pFind)
    {
        return (Iso9660Find*)pFind;
    }

    ISO9660_FIND* AsFind(Iso9660Find* pWalk)
    {
        return (ISO9660_FIND*)pWalk;
    }

    bool CanonicalizeWalkRequest(const char* pszPath, std::string& strDriveLetterOut,
                                 std::vector<std::string>& rgDirectoryNamesOut, std::string& strPatternOut)
    {
        std::vector<std::string> rgNames;
        if (!CanonicalizeRequestPath(pszPath, strDriveLetterOut, rgNames))
        {
            return false;
        }

        const size_t cPathBytes = strlen(pszPath);
        const char cLastPathCharacter = (cPathBytes > 0) ? pszPath[cPathBytes - 1] : '\0';
        const bool bPathNamesNoPattern = rgNames.empty()
                                          || cLastPathCharacter == '\\'
                                          || cLastPathCharacter == '/';

        rgDirectoryNamesOut = rgNames;
        if (bPathNamesNoPattern)
        {
            strPatternOut = "*";
            return true;
        }

        strPatternOut = rgNames.back();
        rgDirectoryNamesOut.pop_back();
        return true;
    }

    bool LocateDirectory(const std::string& strDriveLetter, const std::vector<std::string>& rgDirectoryNames,
                         Iso9660Image** ppImageOut, Iso9660Volume** ppVolumeOut,
                         Iso9660DirectoryRecord& recDirectoryOut)
    {
        std::string strDirectoryPath;
        if (!strDriveLetter.empty())
        {
            strDirectoryPath = strDriveLetter + ":";
        }
        for (size_t iName = 0; iName < rgDirectoryNames.size(); iName++)
        {
            strDirectoryPath += "\\";
            strDirectoryPath += rgDirectoryNames[iName];
        }

        if (!LocatePath(strDirectoryPath.c_str(), ppImageOut, ppVolumeOut, recDirectoryOut))
        {
            return false;
        }
        return recDirectoryOut.bDirectory;
    }

    void CopyFindField(char* pszField, const std::string& strText)
    {
        size_t i = 0;
        while (i < strText.size() && i + 1 < (size_t)ISO9660_MAX_NAME_BYTES && strText[i] != '\0')
        {
            pszField[i] = strText[i];
            i++;
        }
        pszField[i] = '\0';
    }

    void FillFindData(const Iso9660Image& recImage, const Iso9660Volume& recVolume,
                      const Iso9660DirectoryRecord& recRecord, ISO9660_FILE_FIND_DATA& recFindDataOut)
    {
        Iso9660Identifier recIdentifier{};
        SplitIso9660Identifier(recRecord.strIdentifier, recIdentifier);

        CopyFindField(recFindDataOut.pszIdentifier, recRecord.strIdentifier);
        CopyFindField(recFindDataOut.pszName, JoinIso9660Identifier(recIdentifier));
        CopyFindField(recFindDataOut.pszExtension, recIdentifier.strExtension);

        unsigned long long ullExtentStart = 0;
        unsigned long long ullExtentBytes = 0;
        GetRecordExtent(recImage.rgImage, recVolume, recRecord, ullExtentStart, ullExtentBytes);

        recFindDataOut.dwVersionOfIdentifier = recIdentifier.dwVersion;
        recFindDataOut.ullSizeOfFile = ullExtentBytes;
        recFindDataOut.dwStartBlock = recRecord.LocationOfExtent;
        recFindDataOut.dwTrackNumber = GetVolumeTrackNumber(recImage, recVolume);
        recFindDataOut.bIsDirectory = recRecord.bDirectory ? 1 : 0;
        recFindDataOut.bIsMultiExtent = recRecord.bMultiExtent ? 1 : 0;
        FillRecordingTime(recRecord, recFindDataOut.recRecordingTime);
    }

    bool WalkNextRecord(Iso9660Find* pWalk, ISO9660_FILE_FIND_DATA* recFindDataOut)
    {
        if (pWalk == nullptr || recFindDataOut == nullptr)
        {
            return false;
        }
        if (pWalk->bClosed || pWalk->pImage == nullptr || pWalk->pVolume == nullptr)
        {
            return false;
        }
        if ((pWalk->pImage->DiskHandle & GetIso9660State().InsertedDriveMask) == 0)
        {
            return false;
        }

        Iso9660DirectoryRecord recRecord{};
        if (!FindRecordMatchingPatternFrom(pWalk->pImage->rgImage, *pWalk->pVolume, pWalk->recDirectory,
                                           pWalk->strPattern, pWalk->ullWalked, recRecord))
        {
            return false;
        }
        FillFindData(*pWalk->pImage, *pWalk->pVolume, recRecord, *recFindDataOut);
        return true;
    }
}

int Iso9660_FindFirstFile(const char* pszPath, ISO9660_FILE_FIND_DATA* recFindDataOut, ISO9660_FIND** ppFindOut)
{
    if (pszPath == nullptr || recFindDataOut == nullptr || ppFindOut == nullptr)
    {
        return 0;
    }
    *ppFindOut = nullptr;

    std::string strDriveLetter;
    std::vector<std::string> rgDirectoryNames;
    std::string strPattern;
    if (!CanonicalizeWalkRequest(pszPath, strDriveLetter, rgDirectoryNames, strPattern))
    {
        ISO9660_LOG_EVENT("Iso9660_FindFirstFile refused: the path names what the layer cannot take apart");
        return 0;
    }

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogLine[640];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_FindFirstFile \"%s\" pattern \"%s\"", pszPath, strPattern.c_str());
    Iso9660LogEvent(rgLogLine);
#endif

    Iso9660Image* pImage = nullptr;
    Iso9660Volume* pVolume = nullptr;
    Iso9660DirectoryRecord recDirectory{};
    if (!LocateDirectory(strDriveLetter, rgDirectoryNames, &pImage, &pVolume, recDirectory))
    {
        ISO9660_LOG_EVENT("Iso9660_FindFirstFile refused: no inserted image carries a directory there");
        return 0;
    }

    Iso9660Find* pWalk = new (std::nothrow) Iso9660Find();
    if (pWalk == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_FindFirstFile refused: no memory for the walk");
        return 0;
    }
    pWalk->pImage = pImage;
    pWalk->pVolume = pVolume;
    pWalk->recDirectory = recDirectory;
    pWalk->strPattern = strPattern;
    pWalk->ullWalked = 0;
    pWalk->bClosed = false;

    if (!WalkNextRecord(pWalk, recFindDataOut))
    {
        ISO9660_LOG_EVENT("Iso9660_FindFirstFile refused: the directory carries no record the pattern matches");
        delete pWalk;
        return 0;
    }

    GetIso9660State().rgOpenFinds.push_back(pWalk);
    *ppFindOut = AsFind(pWalk);

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_FindFirstFile -> walk %p, first \"%s\", block %u, %llu bytes, directory %d, version %u",
             (void*)pWalk, recFindDataOut->pszName, recFindDataOut->dwStartBlock, recFindDataOut->ullSizeOfFile,
             recFindDataOut->bIsDirectory, recFindDataOut->dwVersionOfIdentifier);
    Iso9660LogEvent(rgLogLine);
#endif
    return 1;
}

int Iso9660_FindNextFile(ISO9660_FIND* pFind, ISO9660_FILE_FIND_DATA* recFindDataOut)
{
    Iso9660Find* pWalk = AsWalk(pFind);
    if (pWalk == nullptr || recFindDataOut == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_FindNextFile refused: no walk and no record to fill");
        return 0;
    }

    const bool bWalkGone = pWalk->bClosed || pWalk->pImage == nullptr || pWalk->pVolume == nullptr
                           || ((pWalk->pImage->DiskHandle & GetIso9660State().InsertedDriveMask) == 0);
    if (bWalkGone)
    {
        ISO9660_LOG_EVENT("Iso9660_FindNextFile refused: the walk is closed, or its disc is out of the drive");
        return 0;
    }

    if (!WalkNextRecord(pWalk, recFindDataOut))
    {
        ISO9660_LOG_EVENT("Iso9660_FindNextFile answered the end of the walk");
        return 0;
    }

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogLine[640];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_FindNextFile -> \"%s\", block %u, %llu bytes, directory %d, version %u",
             recFindDataOut->pszName, recFindDataOut->dwStartBlock, recFindDataOut->ullSizeOfFile,
             recFindDataOut->bIsDirectory, recFindDataOut->dwVersionOfIdentifier);
    Iso9660LogEvent(rgLogLine);
#endif
    return 1;
}

void Iso9660_FindClose(ISO9660_FIND* pFind)
{
    Iso9660Find* pWalk = AsWalk(pFind);
    if (pWalk == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_FindClose refused: no walk");
        return;
    }
    ISO9660_LOG_NAME("Iso9660_FindClose");
    pWalk->bClosed = true;
    pWalk->pImage = nullptr;
    pWalk->pVolume = nullptr;
}
