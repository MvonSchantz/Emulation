#include "pch.h"
#include "Iso9660Emulation.h"
#include "Iso9660Internal.h"
#include "Iso9660Log.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

using namespace Iso9660Internal;

namespace
{
    Iso9660FileHandle* AsHandle(ISO9660_FILE* file)
    {
        return (Iso9660FileHandle*)file;
    }

    ISO9660_FILE* AsFile(Iso9660FileHandle* pHandle)
    {
        return (ISO9660_FILE*)pHandle;
    }

    bool ModeIsReadable(const char* pszMode, bool& bTextModeOut)
    {
        bTextModeOut = false;
        if (pszMode == nullptr)
        {
            return false;
        }

        bool bReadNamed = false;
        for (const char* p = pszMode; *p != '\0'; p++)
        {
            if (*p == 'r')
            {
                bReadNamed = true;
            }
            else if (*p == 'b')
            {
                bTextModeOut = false;
            }
            else if (*p == 't')
            {
                bTextModeOut = true;
            }
            else
            {
                return false;
            }
        }
        return bReadNamed;
    }

    bool HandleIsReadable(Iso9660FileHandle* pHandle)
    {
        if (pHandle == nullptr)
        {
            return false;
        }
        if (pHandle->bClosed || pHandle->pImage == nullptr || pHandle->pvData == nullptr)
        {
            return false;
        }
        if ((pHandle->pImage->DiskHandle & GetIso9660State().InsertedDriveMask) == 0)
        {
            return false;
        }
        return true;
    }

    void MarkHandleErrored(Iso9660FileHandle* pHandle)
    {
        if (pHandle != nullptr)
        {
            pHandle->bError = true;
        }
    }



    bool ReadTranslatedCharacter(Iso9660FileHandle* pHandle, int& byCharacterOut,
                                 unsigned long long& ullConsumedBytesOut)
    {
        if (pHandle->bHasPushedCharacter)
        {
            byCharacterOut = (int)pHandle->dwPushedCharacter;
            ullConsumedBytesOut = pHandle->bPushedCharacterCameFromPair ? 2ull : 1ull;
            pHandle->bHasPushedCharacter = false;
            pHandle->bLastReadConsumedPair = pHandle->bPushedCharacterCameFromPair;
            pHandle->ullLastReadConsumedBytes = ullConsumedBytesOut;
            return true;
        }

        if (pHandle->ullPosition >= pHandle->ullSize)
        {
            pHandle->bEndOfFileSync = true;
            return false;
        }

        const unsigned char* pvByte = pHandle->pvData + (size_t)pHandle->ullPosition;
        if (pHandle->bTextMode && *pvByte == '\r'
            && pHandle->ullPosition + 1 < pHandle->ullSize
            && *(pvByte + 1) == '\n')
        {
            byCharacterOut = '\n';
            ullConsumedBytesOut = 2ull;
            pHandle->bLastReadConsumedPair = true;
            pHandle->ullLastReadConsumedBytes = ullConsumedBytesOut;
            return true;
        }

        byCharacterOut = (int)*pvByte;
        ullConsumedBytesOut = 1ull;
        pHandle->bLastReadConsumedPair = false;
        pHandle->ullLastReadConsumedBytes = ullConsumedBytesOut;
        return true;
    }

    int ReadCharacter(Iso9660FileHandle* pHandle)
    {
        if (!HandleIsReadable(pHandle))
        {
            MarkHandleErrored(pHandle);
            return ISO9660_EOF;
        }

        int byCharacter = 0;
        unsigned long long ullConsumedBytes = 0;
        if (!ReadTranslatedCharacter(pHandle, byCharacter, ullConsumedBytes))
        {
            return ISO9660_EOF;
        }
        pHandle->ullPosition += ullConsumedBytes;
        return byCharacter;
    }
}

ISO9660_FILE* Iso9660_fopen(const char* pszPath, const char* pszMode)
{
#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogLine[576];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_fopen \"%s\" \"%s\"",
             (pszPath != nullptr) ? pszPath : "", (pszMode != nullptr) ? pszMode : "");
    Iso9660LogEvent(rgLogLine);
#endif

    bool bTextMode = false;
    if (!ModeIsReadable(pszMode, bTextMode))
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: the mode names no read, or a letter the layer does not know");
        return nullptr;
    }

    Iso9660Image* pImage = nullptr;
    Iso9660Volume* pVolume = nullptr;
    Iso9660DirectoryRecord recRecord{};
    if (!LocatePath(pszPath, &pImage, &pVolume, recRecord))
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: no inserted image carries the path");
        return nullptr;
    }
    if (recRecord.bDirectory)
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: the path names a directory, which the enumeration calls answer");
        return nullptr;
    }
    if (recRecord.bMultiExtent)
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: the record is multi-extent");
        return nullptr;
    }
    if (recRecord.FileUnitSize != 0)
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: the record names an interleaved section");
        return nullptr;
    }

    unsigned long long ullExtentStart = 0;
    unsigned long long ullExtentBytes = 0;
    if (!GetRecordExtent(pImage->rgImage, *pVolume, recRecord, ullExtentStart, ullExtentBytes))
    {
        ISO9660_LOG_EVENT("Iso9660_fopen refused: the record's extent lies outside the volume's blocks");
        return nullptr;
    }

    Iso9660FileHandle* pHandle = new (std::nothrow) Iso9660FileHandle();
    if (pHandle == nullptr)
    {
        return nullptr;
    }
    pHandle->pImage = pImage;
    pHandle->pvData = pImage->rgImage.data() + (size_t)ullExtentStart;
    pHandle->ullSize = ullExtentBytes;
    pHandle->ullPosition = 0;
    pHandle->bTextMode = bTextMode;
    pHandle->bClosed = false;
    pHandle->bEndOfFileSync = (ullExtentBytes == 0);
    pHandle->bError = false;
    pHandle->bHasPushedCharacter = false;
    pHandle->dwPushedCharacter = 0;
    pHandle->bPushedCharacterCameFromPair = false;
    pHandle->ullLastReadConsumedBytes = 0;
    pHandle->bLastReadConsumedPair = false;

    GetIso9660State().rgOpenFiles.push_back(pHandle);
    ISO9660_LOG_CALL("Iso9660_fopen answer", 4, (unsigned long long)(size_t)pHandle,
                     (unsigned long long)recRecord.LocationOfExtent, (unsigned long long)ullExtentBytes,
                     (unsigned long long)(bTextMode ? 1u : 0u));
    return AsFile(pHandle);
}

int Iso9660_fclose(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    ISO9660_LOG_CALL("Iso9660_fclose", 1, (unsigned long long)(size_t)pHandle);
    if (pHandle == nullptr)
    {
        return ISO9660_EOF;
    }
    if (pHandle->bClosed)
    {
        return 0;
    }
    pHandle->bClosed = true;
    pHandle->bError = true;
    pHandle->pImage = nullptr;
    pHandle->pvData = nullptr;
    pHandle->bHasPushedCharacter = false;
    return 0;
}

size_t Iso9660_fread(void* pvDestination, size_t sizeOfEntry, size_t numberOfEntries, ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (pvDestination == nullptr || sizeOfEntry == 0 || numberOfEntries == 0)
    {
        return 0;
    }
    if (!HandleIsReadable(pHandle))
    {
        MarkHandleErrored(pHandle);
        return 0;
    }
    if (sizeOfEntry > (SIZE_MAX / numberOfEntries))
    {
        MarkHandleErrored(pHandle);
        return 0;
    }

    unsigned char* pvWrite = (unsigned char*)pvDestination;
    const size_t cRequestBytes = sizeOfEntry * numberOfEntries;
    size_t cFilledBytes = 0;
    while (cFilledBytes < cRequestBytes)
    {
        int byCharacter = 0;
        unsigned long long ullConsumedBytes = 0;
        if (!ReadTranslatedCharacter(pHandle, byCharacter, ullConsumedBytes))
        {
            break;
        }
        *pvWrite = (unsigned char)byCharacter;
        pvWrite++;
        cFilledBytes++;
        pHandle->ullPosition += ullConsumedBytes;
    }

    const size_t cFilledEntries = cFilledBytes / sizeOfEntry;
    ISO9660_LOG_CALL("Iso9660_fread answer", 4, (unsigned long long)sizeOfEntry,
                     (unsigned long long)numberOfEntries, (unsigned long long)cFilledEntries,
                     (unsigned long long)cFilledBytes);
    return cFilledEntries;
}

int Iso9660_fseek(ISO9660_FILE* file, long lOffset, int iOrigin)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (!HandleIsReadable(pHandle))
    {
        MarkHandleErrored(pHandle);
        ISO9660_LOG_CALL("Iso9660_fseek refused", 2, (unsigned long long)lOffset, (unsigned long long)iOrigin);
        return ISO9660_EOF;
    }

    long long llTarget = 0;
    if (iOrigin == ISO9660_SEEK_SET)
    {
        llTarget = (long long)lOffset;
    }
    else if (iOrigin == ISO9660_SEEK_CUR)
    {
        llTarget = (long long)pHandle->ullPosition + (long long)lOffset;
    }
    else if (iOrigin == ISO9660_SEEK_END)
    {
        llTarget = (long long)pHandle->ullSize + (long long)lOffset;
    }
    else
    {
        MarkHandleErrored(pHandle);
        ISO9660_LOG_CALL("Iso9660_fseek refused: no such origin", 2, (unsigned long long)lOffset,
                         (unsigned long long)iOrigin);
        return ISO9660_EOF;
    }

    if (llTarget < 0)
    {
        MarkHandleErrored(pHandle);
        ISO9660_LOG_CALL("Iso9660_fseek refused: the position would go before the first byte", 2,
                         (unsigned long long)lOffset, (unsigned long long)iOrigin);
        return ISO9660_EOF;
    }

    pHandle->ullPosition = (unsigned long long)llTarget;
    pHandle->bHasPushedCharacter = false;
    pHandle->bEndOfFileSync = false;
    ISO9660_LOG_CALL("Iso9660_fseek answer", 3, (unsigned long long)lOffset, (unsigned long long)iOrigin,
                     (unsigned long long)pHandle->ullPosition);
    return 0;
}

long Iso9660_ftell(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (!HandleIsReadable(pHandle))
    {
        ISO9660_LOG_EVENT("Iso9660_ftell: the handle answers no position");
        return -1;
    }
    if (pHandle->ullPosition > 0x7FFFFFFFull)
    {
        ISO9660_LOG_CALL("Iso9660_ftell: the position is past what a long names", 1, pHandle->ullPosition);
        return -1;
    }
    return (long)pHandle->ullPosition;
}

void Iso9660_rewind(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    ISO9660_LOG_NAME("Iso9660_rewind");
    if (!HandleIsReadable(pHandle))
    {
        return;
    }
    pHandle->ullPosition = 0;
    pHandle->bHasPushedCharacter = false;
    pHandle->bEndOfFileSync = (pHandle->ullSize == 0);
    pHandle->bError = false;
}

int Iso9660_fgetc(ISO9660_FILE* file)
{
    const int iCharacter = ReadCharacter(AsHandle(file));
    if (iCharacter == ISO9660_EOF)
    {
        ISO9660_LOG_EVENT("Iso9660_fgetc: the handle has run past its last byte");
    }
    return iCharacter;
}

int Iso9660_ungetc(int iCharacter, ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (!HandleIsReadable(pHandle))
    {
        MarkHandleErrored(pHandle);
        return ISO9660_EOF;
    }
    if (iCharacter == ISO9660_EOF)
    {
        return ISO9660_EOF;
    }

    if (!pHandle->bHasPushedCharacter)
    {
        const unsigned long long ullRollBack = pHandle->bLastReadConsumedPair
            ? ((pHandle->ullPosition >= 2ull) ? 2ull : pHandle->ullPosition)
            : ((pHandle->ullPosition >= 1ull) ? 1ull : pHandle->ullPosition);
        pHandle->ullPosition -= ullRollBack;
        pHandle->bPushedCharacterCameFromPair = pHandle->bLastReadConsumedPair;
        pHandle->bHasPushedCharacter = true;
    }
    pHandle->dwPushedCharacter = (unsigned int)(iCharacter & 0xFF);
    pHandle->bEndOfFileSync = false;
    ISO9660_LOG_CALL("Iso9660_ungetc answer", 2, (unsigned long long)(unsigned int)(iCharacter & 0xFF),
                     pHandle->ullPosition);
    return iCharacter;
}

char* Iso9660_fgets(char* pszLine, int iMaxCharacters, ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (pszLine == nullptr || iMaxCharacters <= 0)
    {
        return nullptr;
    }
    if (!HandleIsReadable(pHandle))
    {
        MarkHandleErrored(pHandle);
        return nullptr;
    }

    const int cLineBytes = iMaxCharacters - 1;
    if (cLineBytes <= 0)
    {
        pszLine[0] = '\0';
        return pszLine;
    }

    int iWritten = 0;
    while (iWritten < cLineBytes)
    {
        const int byCharacter = ReadCharacter(pHandle);
        if (byCharacter == ISO9660_EOF)
        {
            break;
        }
        pszLine[iWritten] = (char)byCharacter;
        iWritten++;
        if (byCharacter == '\n')
        {
            break;
        }
    }
    pszLine[iWritten] = '\0';

    if (iWritten == 0)
    {
        ISO9660_LOG_CALL("Iso9660_fgets: nothing left to read", 1, (unsigned long long)iMaxCharacters);
        return nullptr;
    }
    return pszLine;
}

int Iso9660_feof(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (!HandleIsReadable(pHandle))
    {
        return 1;
    }
    return pHandle->bEndOfFileSync ? 1 : 0;
}

int Iso9660_ferror(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    if (pHandle == nullptr)
    {
        return 1;
    }
    return pHandle->bError ? 1 : 0;
}

void Iso9660_clearerr(ISO9660_FILE* file)
{
    Iso9660FileHandle* pHandle = AsHandle(file);
    ISO9660_LOG_CALL("Iso9660_clearerr", 1, (unsigned long long)(size_t)pHandle);
    if (pHandle == nullptr)
    {
        return;
    }
    pHandle->bError = false;
    pHandle->bEndOfFileSync = false;
}

int Iso9660_GetFileInformation(const char* pszPath, ISO9660_FILE_INFORMATION* recFileInformationOut)
{
    if (recFileInformationOut == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_GetFileInformation refused: no record to fill");
        return 0;
    }

    Iso9660Image* pImage = nullptr;
    Iso9660Volume* pVolume = nullptr;
    Iso9660DirectoryRecord recRecord{};
    if (!LocatePath(pszPath, &pImage, &pVolume, recRecord))
    {
        ISO9660_LOG_EVENT("Iso9660_GetFileInformation: no inserted image carries the path");
        return 0;
    }

    unsigned long long ullExtentStart = 0;
    unsigned long long ullExtentBytes = 0;
    if (!GetRecordExtent(pImage->rgImage, *pVolume, recRecord, ullExtentStart, ullExtentBytes))
    {
        ISO9660_LOG_EVENT("Iso9660_GetFileInformation: the record's extent lies outside the volume's blocks");
        return 0;
    }

    Iso9660Identifier recIdentifier{};
    SplitIso9660Identifier(recRecord.strIdentifier, recIdentifier);

    recFileInformationOut->ullSizeOfFile = ullExtentBytes;
    recFileInformationOut->dwStartBlock = recRecord.LocationOfExtent;
    recFileInformationOut->dwTrackNumber = GetVolumeTrackNumber(*pImage, *pVolume);
    recFileInformationOut->dwVersionOfIdentifier = recIdentifier.dwVersion;
    recFileInformationOut->bIsDirectory = recRecord.bDirectory ? 1 : 0;
    recFileInformationOut->bIsMultiExtent = recRecord.bMultiExtent ? 1 : 0;
    recFileInformationOut->bIsInterleaved = (recRecord.FileUnitSize != 0) ? 1 : 0;
    FillRecordingTime(recRecord, recFileInformationOut->recRecordingTime);
    ISO9660_LOG_CALL("Iso9660_GetFileInformation answer", 6, (unsigned long long)ullExtentBytes,
                     (unsigned long long)recFileInformationOut->dwStartBlock,
                     (unsigned long long)recFileInformationOut->dwTrackNumber,
                     (unsigned long long)recFileInformationOut->dwVersionOfIdentifier,
                     (unsigned long long)recFileInformationOut->bIsDirectory,
                     (unsigned long long)recFileInformationOut->bIsMultiExtent);
    return 1;
}

size_t Iso9660_ReadWholeFile(const char* pszPath, void* pvDestination, size_t cDestinationBytes)
{
    ISO9660_LOG_CALL("Iso9660_ReadWholeFile", 1, (unsigned long long)cDestinationBytes);
    if (pvDestination == nullptr || cDestinationBytes == 0)
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile refused: no destination to copy into");
        return 0;
    }

    Iso9660Image* pImage = nullptr;
    Iso9660Volume* pVolume = nullptr;
    Iso9660DirectoryRecord recRecord{};
    if (!LocatePath(pszPath, &pImage, &pVolume, recRecord))
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile: no inserted image carries the path");
        return 0;
    }
    if (recRecord.bDirectory)
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile refused: the path names a directory");
        return 0;
    }
    if (recRecord.bMultiExtent)
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile refused: the record is multi-extent");
        return 0;
    }
    if (recRecord.FileUnitSize != 0)
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile refused: the record names an interleaved section");
        return 0;
    }

    unsigned long long ullExtentStart = 0;
    unsigned long long ullExtentBytes = 0;
    if (!GetRecordExtent(pImage->rgImage, *pVolume, recRecord, ullExtentStart, ullExtentBytes))
    {
        ISO9660_LOG_EVENT("Iso9660_ReadWholeFile: the record's extent lies outside the volume's blocks");
        return 0;
    }
    if (ullExtentBytes > (unsigned long long)cDestinationBytes)
    {
        ISO9660_LOG_CALL("Iso9660_ReadWholeFile refused: the file is larger than the destination", 1,
                         ullExtentBytes);
        return 0;
    }

    memcpy(pvDestination, pImage->rgImage.data() + (size_t)ullExtentStart, (size_t)ullExtentBytes);
    ISO9660_LOG_CALL("Iso9660_ReadWholeFile answer", 3, ullExtentBytes, (unsigned long long)ullExtentStart,
                     (unsigned long long)recRecord.LocationOfExtent);
    return (size_t)ullExtentBytes;
}

const unsigned char* Iso9660_GetFilePointer(const char* pszPath, unsigned long long* pullSizeOut)
{
    if (pullSizeOut == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer refused: no place to answer the size");
        return nullptr;
    }
    *pullSizeOut = 0;

    Iso9660Image* pImage = nullptr;
    Iso9660Volume* pVolume = nullptr;
    Iso9660DirectoryRecord recRecord{};
    if (!LocatePath(pszPath, &pImage, &pVolume, recRecord))
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer: no inserted image carries the path");
        return nullptr;
    }
    if (recRecord.bDirectory)
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer refused: the path names a directory");
        return nullptr;
    }
    if (recRecord.bMultiExtent)
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer refused: the record is multi-extent");
        return nullptr;
    }
    if (recRecord.FileUnitSize != 0)
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer refused: the record names an interleaved section");
        return nullptr;
    }

    unsigned long long ullExtentStart = 0;
    unsigned long long ullExtentBytes = 0;
    if (!GetRecordExtent(pImage->rgImage, *pVolume, recRecord, ullExtentStart, ullExtentBytes))
    {
        ISO9660_LOG_EVENT("Iso9660_GetFilePointer: the record's extent lies outside the volume's blocks");
        return nullptr;
    }

    *pullSizeOut = ullExtentBytes;
    ISO9660_LOG_CALL("Iso9660_GetFilePointer answer", 2, ullExtentBytes,
                     (unsigned long long)recRecord.LocationOfExtent);
    return pImage->rgImage.data() + (size_t)ullExtentStart;
}
