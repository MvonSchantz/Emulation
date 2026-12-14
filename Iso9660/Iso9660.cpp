#include "pch.h"
#include "Iso9660Emulation.h"
#include "Iso9660Internal.h"
#include "Iso9660Log.h"

#include <Windows.h>
#include <string>
#include <vector>
#include <memory>
#include <new>
#include <cstring>
#include <cstdlib>
#include <cstdio>

namespace Iso9660Internal
{
    namespace
    {
        const unsigned int AUDIO_BYTES_PER_SECTOR = 2352;
        const unsigned int AUDIO_SAMPLES_PER_SECTOR = AUDIO_BYTES_PER_SECTOR / 2;

        Iso9660State sState = { {}, 1, ISO9660_ALL_DRIVES, {} };
    }

    Iso9660State& GetIso9660State()
    {
        return sState;
    }

    namespace
    {
#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
        void LogTextOfPath(const wchar_t* pszPath, char* pszTextOut, size_t cTextBytes)
        {
            size_t i = 0;
            while (pszPath[i] != L'\0' && i + 1 < cTextBytes)
            {
                pszTextOut[i] = (char)(pszPath[i] & 0x7F);
                i++;
            }
            pszTextOut[i] = '\0';
        }
#endif

        void ClearImages()
        {
            for (size_t iFile = 0; iFile < sState.rgOpenFiles.size(); iFile++)
            {
                sState.rgOpenFiles[iFile]->pImage = nullptr;
                sState.rgOpenFiles[iFile]->pvData = nullptr;
                sState.rgOpenFiles[iFile]->bError = true;
            }

            for (size_t iFind = 0; iFind < sState.rgOpenFinds.size(); iFind++)
            {
                sState.rgOpenFinds[iFind]->pImage = nullptr;
                sState.rgOpenFinds[iFind]->pVolume = nullptr;
                sState.rgOpenFinds[iFind]->bClosed = true;
            }

            for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
            {
                delete sState.rgImages[iImage];
            }
            sState.rgImages.clear();
            sState.NextDiskHandle = 1;
            sState.InsertedDriveMask = ISO9660_ALL_DRIVES;
        }

        Iso9660Image* FindImageByHandle(unsigned int dwDiskHandle)
        {
            for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
            {
                if (sState.rgImages[iImage]->DiskHandle == dwDiskHandle)
                {
                    return sState.rgImages[iImage];
                }
            }
            return nullptr;
        }

        Iso9660Track* FindAudioTrack(Iso9660Image* pImage, unsigned int dwAbsoluteTrackNumber)
        {
            if (pImage == nullptr)
            {
                return nullptr;
            }
            if (dwAbsoluteTrackNumber >= pImage->rgTracks.size())
            {
                return nullptr;
            }
            Iso9660Track& recTrack = pImage->rgTracks[dwAbsoluteTrackNumber];
            if (!recTrack.IsAudio)
            {
                return nullptr;
            }
            return &recTrack;
        }

        Iso9660Track* FindFirstAudioTrack(Iso9660Image* pImage)
        {
            if (pImage == nullptr)
            {
                return nullptr;
            }
            for (size_t i = 0; i < pImage->rgTracks.size(); i++)
            {
                if (pImage->rgTracks[i].IsAudio)
                {
                    return &pImage->rgTracks[i];
                }
            }
            return nullptr;
        }

        bool ReadAllBytes(const wchar_t* pszPath, std::vector<unsigned char>& rgBytesOut)
        {
            rgBytesOut.clear();

            HANDLE hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                       FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE)
            {
                return false;
            }

            LARGE_INTEGER recFileSize;
            if (!GetFileSizeEx(hFile, &recFileSize) || recFileSize.QuadPart < 0)
            {
                CloseHandle(hFile);
                return false;
            }

            const unsigned long long ullSize = (unsigned long long)recFileSize.QuadPart;
            const unsigned long long ullChunkBytes = 1ull << 20;
            rgBytesOut.resize((size_t)ullSize);

            unsigned long long ullPosition = 0;
            while (ullPosition < ullSize)
            {
                unsigned long long ullThisChunk = ullSize - ullPosition;
                if (ullThisChunk > ullChunkBytes)
                {
                    ullThisChunk = ullChunkBytes;
                }

                DWORD dwBytesRead = 0;
                if (!ReadFile(hFile, rgBytesOut.data() + (size_t)ullPosition, (DWORD)ullThisChunk, &dwBytesRead, nullptr)
                    || dwBytesRead == 0)
                {
                    CloseHandle(hFile);
                    rgBytesOut.clear();
                    return false;
                }
                ullPosition += dwBytesRead;
            }

            CloseHandle(hFile);
            return true;
        }

        std::string ToUpperAscii(const std::string& strSource)
        {
            std::string strResult = strSource;
            for (size_t i = 0; i < strResult.size(); i++)
            {
                char c = strResult[i];
                if (c >= 'a' && c <= 'z')
                {
                    strResult[i] = (char)(c - ('a' - 'A'));
                }
            }
            return strResult;
        }

        std::wstring Utf8ToWide(const std::string& strSource)
        {
            if (strSource.empty())
            {
                return std::wstring();
            }

            int cchWide = MultiByteToWideChar(CP_UTF8, 0, strSource.data(), (int)strSource.size(), nullptr, 0);
            std::wstring strWide((size_t)cchWide, L'\0');
            if (cchWide > 0)
            {
                MultiByteToWideChar(CP_UTF8, 0, strSource.data(), (int)strSource.size(), strWide.data(), cchWide);
            }
            return strWide;
        }

        bool IsPathAbsolute(const std::string& strPath)
        {
            if (strPath.size() >= 2 && strPath[1] == ':')
            {
                return true;
            }
            if (!strPath.empty() && (strPath[0] == '\\' || strPath[0] == '/'))
            {
                return true;
            }
            return false;
        }

        std::wstring GetDirectoryPart(const std::wstring& strPath)
        {
            size_t iSeparator = strPath.find_last_of(L"\\/");
            if (iSeparator == std::wstring::npos)
            {
                return std::wstring();
            }
            return strPath.substr(0, iSeparator);
        }

        std::wstring ResolveBinPath(const std::wstring& strCueDirectory, const std::string& strBinName)
        {
            std::wstring strName = Utf8ToWide(strBinName);
            for (size_t i = 0; i < strName.size(); i++)
            {
                if (strName[i] == L'/')
                {
                    strName[i] = L'\\';
                }
            }

            if (IsPathAbsolute(strBinName))
            {
                return strName;
            }

            std::wstring strDirectory = strCueDirectory;
            for (size_t i = 0; i < strDirectory.size(); i++)
            {
                if (strDirectory[i] == L'/')
                {
                    strDirectory[i] = L'\\';
                }
            }
            if (strDirectory.empty())
            {
                return strName;
            }
            if (strDirectory.back() != L'\\')
            {
                strDirectory.push_back(L'\\');
            }
            return strDirectory + strName;
        }

        bool ModeToSector(const std::string& strMode, unsigned int& sectorSizeOut, bool& isAudioOut)
        {
            std::string strUpper = ToUpperAscii(strMode);

            if (strUpper == "AUDIO")
            {
                sectorSizeOut = AUDIO_BYTES_PER_SECTOR;
                isAudioOut = true;
                return true;
            }

            isAudioOut = false;
            if (strUpper == "MODE1/2352" || strUpper == "MODE2/2352" || strUpper == "CDROM2/2352"
                || strUpper == "CDROM_XA/2352" || strUpper == "MODE5/2352")
            {
                sectorSizeOut = 2352;
                return true;
            }
            if (strUpper == "MODE2/2336" || strUpper == "MODE1/2336" || strUpper == "CDROM2/2336"
                || strUpper == "CDROM_XA/2336")
            {
                sectorSizeOut = 2336;
                return true;
            }
            if (strUpper == "MODE1/2048" || strUpper == "MODE2/2048")
            {
                sectorSizeOut = 2048;
                return true;
            }
            return false;
        }

        bool ParseMsfFrames(const std::string& strMsf, unsigned long long& ullFramesOut)
        {
            unsigned long long rgParts[3] = { 0, 0, 0 };
            size_t iPosition = 0;

            for (int iField = 0; iField < 3; iField++)
            {
                if (iPosition >= strMsf.size())
                {
                    return false;
                }
                size_t iStart = iPosition;
                while (iPosition < strMsf.size() && strMsf[iPosition] >= '0' && strMsf[iPosition] <= '9')
                {
                    iPosition++;
                }
                if (iPosition == iStart)
                {
                    return false;
                }

                unsigned long long ullValue = 0;
                for (size_t i = iStart; i < iPosition; i++)
                {
                    ullValue = ullValue * 10 + (unsigned long long)(strMsf[i] - '0');
                }
                rgParts[iField] = ullValue;

                if (iField < 2)
                {
                    if (iPosition >= strMsf.size() || strMsf[iPosition] != ':')
                    {
                        return false;
                    }
                    iPosition++;
                }
            }

            if (iPosition != strMsf.size())
            {
                return false;
            }
            if (rgParts[1] > 59 || rgParts[2] > 74)
            {
                return false;
            }

            ullFramesOut = rgParts[0] * 60 * 75 + rgParts[1] * 75 + rgParts[2];
            return true;
        }

        std::vector<std::string> TokenizeLine(const std::string& strLine)
        {
            std::vector<std::string> rgTokens;
            size_t iPosition = 0;

            while (iPosition < strLine.size())
            {
                char c = strLine[iPosition];
                if (c == ' ' || c == '\t' || c == '\r')
                {
                    iPosition++;
                    continue;
                }

                std::string strToken;
                if (c == '\"')
                {
                    iPosition++;
                    while (iPosition < strLine.size() && strLine[iPosition] != '\"')
                    {
                        strToken.push_back(strLine[iPosition]);
                        iPosition++;
                    }
                    if (iPosition < strLine.size())
                    {
                        iPosition++;
                    }
                }
                else
                {
                    while (iPosition < strLine.size() && strLine[iPosition] != ' '
                           && strLine[iPosition] != '\t' && strLine[iPosition] != '\r')
                    {
                        strToken.push_back(strLine[iPosition]);
                        iPosition++;
                    }
                }
                rgTokens.push_back(strToken);
            }
            return rgTokens;
        }

        bool ParseCueSheet(const std::string& strCue, const std::wstring& strCueDirectory,
                           std::wstring& strBinPathOut, std::vector<Iso9660Track>& rgTracksOut)
        {
            strBinPathOut.clear();
            rgTracksOut.clear();

            std::string strBinFileName;
            bool bBinFileSeen = false;
            unsigned int cFileDirectives = 0;

            size_t iLineStart = 0;
            while (iLineStart <= strCue.size())
            {
                size_t iLineEnd = strCue.find('\n', iLineStart);
                std::string strLine = (iLineEnd == std::string::npos)
                    ? strCue.substr(iLineStart)
                    : strCue.substr(iLineStart, iLineEnd - iLineStart);
                iLineStart = (iLineEnd == std::string::npos) ? strCue.size() + 1 : iLineEnd + 1;

                std::vector<std::string> rgTokens = TokenizeLine(strLine);
                if (rgTokens.empty())
                {
                    continue;
                }

                std::string strDirective = ToUpperAscii(rgTokens[0]);

                if (strDirective == "FILE")
                {
                    if (rgTokens.size() < 3)
                    {
                        continue;
                    }
                    cFileDirectives++;
                    if (cFileDirectives > 1)
                    {
                        return false;
                    }
                    if (ToUpperAscii(rgTokens[2]) != "BINARY")
                    {
                        return false;
                    }
                    strBinFileName = rgTokens[1];
                    bBinFileSeen = true;
                }
                else if (strDirective == "TRACK")
                {
                    if (rgTokens.size() < 3)
                    {
                        return false;
                    }
                    Iso9660Track recTrack{};
                    recTrack.TrackNumber = (unsigned int)strtoul(rgTokens[1].c_str(), nullptr, 10);
                    if (recTrack.TrackNumber == 0)
                    {
                        return false;
                    }

                    unsigned int sectorSize = 0;
                    bool isAudio = false;
                    if (!ModeToSector(rgTokens[2], sectorSize, isAudio))
                    {
                        return false;
                    }
                    recTrack.strMode = ToUpperAscii(rgTokens[2]);
                    recTrack.SectorSize = sectorSize;
                    recTrack.IsAudio = isAudio;
                    recTrack.HasStartFrame = false;
                    recTrack.StartFrame = 0;
                    recTrack.SpanSectors = 0;
                    recTrack.ByteOffset = 0;
                    recTrack.ByteSize = 0;
                    recTrack.PayloadSectorSize = 0;
                    recTrack.MusicTrackIndex = 0;
                    rgTracksOut.push_back(recTrack);
                }
                else if (strDirective == "INDEX")
                {
                    if (rgTokens.size() < 3)
                    {
                        continue;
                    }
                    unsigned int indexNumber = (unsigned int)strtoul(rgTokens[1].c_str(), nullptr, 10);
                    unsigned long long ullFrames = 0;
                    if (!ParseMsfFrames(rgTokens[2], ullFrames))
                    {
                        return false;
                    }
                    if (indexNumber == 1 && !rgTracksOut.empty() && !rgTracksOut.back().HasStartFrame)
                    {
                        rgTracksOut.back().StartFrame = ullFrames;
                        rgTracksOut.back().HasStartFrame = true;
                    }
                }
                else
                {
                    continue;
                }
            }

            if (!bBinFileSeen || strBinFileName.empty())
            {
                return false;
            }
            if (rgTracksOut.empty())
            {
                return false;
            }

            strBinPathOut = ResolveBinPath(strCueDirectory, strBinFileName);
            return true;
        }

        bool FinalizeLayout(unsigned long long ullBinSize, std::vector<Iso9660Track>& rgTracks)
        {
            size_t cTracks = rgTracks.size();

            for (size_t i = 0; i < cTracks; i++)
            {
                if (!rgTracks[i].HasStartFrame)
                {
                    return false;
                }
                if (i > 0 && rgTracks[i].StartFrame <= rgTracks[i - 1].StartFrame)
                {
                    return false;
                }
            }

            unsigned long long ullOffset = 0;
            for (size_t i = 0; i < cTracks; i++)
            {
                unsigned long long ullSpan = 0;
                if (i + 1 < cTracks)
                {
                    ullSpan = rgTracks[i + 1].StartFrame - rgTracks[i].StartFrame;
                }
                else
                {
                    unsigned long long ullRemaining = ullBinSize - ullOffset;
                    ullSpan = ullRemaining / rgTracks[i].SectorSize;
                    if (ullRemaining % rgTracks[i].SectorSize != 0)
                    {
                        return false;
                    }
                }
                if (ullSpan == 0)
                {
                    return false;
                }

                rgTracks[i].SpanSectors = ullSpan;
                rgTracks[i].ByteOffset = ullOffset;
                rgTracks[i].ByteSize = ullSpan * rgTracks[i].SectorSize;

                if (rgTracks[i].ByteSize > 0xFFFFFFFFull)
                {
                    return false;
                }
                if (rgTracks[i].IsAudio && ullSpan * AUDIO_SAMPLES_PER_SECTOR > 0xFFFFFFFFull)
                {
                    return false;
                }

                ullOffset += rgTracks[i].ByteSize;
            }

            if (ullOffset != ullBinSize)
            {
                return false;
            }
            return true;
        }

        std::string NormalizeDriveLetter(const char* pszDrive)
        {
            if (pszDrive == nullptr)
            {
                return std::string();
            }
            for (const char* p = pszDrive; *p != '\0'; p++)
            {
                char c = *p;
                if (c >= 'a' && c <= 'z')
                {
                    c = (char)(c - ('a' - 'A'));
                }
                if (c >= 'A' && c <= 'Z')
                {
                    return std::string(1, c);
                }
            }
            return std::string();
        }

    }

    bool CanonicalizeRequestPath(const char* pszPath, std::string& strDriveLetterOut,
                                 std::vector<std::string>& rgNamesOut)
    {
        strDriveLetterOut.clear();
        rgNamesOut.clear();
        if (pszPath == nullptr)
        {
            return false;
        }

        const std::string strPath(pszPath);
        size_t iPosition = 0;
        if (strPath.size() >= 2 && strPath[1] == ':')
        {
            char cLetter = strPath[0];
            if (cLetter >= 'a' && cLetter <= 'z')
            {
                cLetter = (char)(cLetter - ('a' - 'A'));
            }
            if (cLetter < 'A' || cLetter > 'Z')
            {
                return false;
            }
            strDriveLetterOut.assign(1, cLetter);
            iPosition = 2;
        }

        const unsigned int MAXIMUM_PATH_NAMES = 128;
        while (iPosition < strPath.size())
        {
            if (strPath[iPosition] == '\\' || strPath[iPosition] == '/')
            {
                iPosition++;
                continue;
            }

            size_t iNameStart = iPosition;
            while (iPosition < strPath.size() && strPath[iPosition] != '\\' && strPath[iPosition] != '/')
            {
                iPosition++;
            }
            rgNamesOut.push_back(strPath.substr(iNameStart, iPosition - iNameStart));
            if (rgNamesOut.size() > MAXIMUM_PATH_NAMES)
            {
                return false;
            }
        }
        return true;
    }

    bool LocatePath(const char* pszPath, Iso9660Image** ppImageOut, Iso9660Volume** ppVolumeOut,
                    Iso9660DirectoryRecord& recRecordOut)
    {
        std::string strDriveLetter;
        std::vector<std::string> rgNames;
        if (!CanonicalizeRequestPath(pszPath, strDriveLetter, rgNames))
        {
            return false;
        }

        if (!strDriveLetter.empty())
        {
            bool bBoundDriveHasDisc = false;
            bool bLetterIsBound = false;
            for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
            {
                Iso9660Image* pImage = sState.rgImages[iImage];
                if (pImage->strDriveLetter != strDriveLetter)
                {
                    continue;
                }
                bLetterIsBound = true;
                if ((pImage->DiskHandle & sState.InsertedDriveMask) != 0)
                {
                    bBoundDriveHasDisc = true;
                }
            }
            if (bLetterIsBound && !bBoundDriveHasDisc)
            {
                ISO9660_LOG_EVENT("Iso9660 LocatePath refused: the drive the request's letter names has no disc inserted");
                return false;
            }
        }

        const int iPassCount = strDriveLetter.empty() ? 1 : 2;
        for (int iPass = 0; iPass < iPassCount; iPass++)
        {
            const bool bBoundImagesPass = (iPass == 0);
            for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
            {
                Iso9660Image* pImage = sState.rgImages[iImage];
                if ((pImage->DiskHandle & sState.InsertedDriveMask) == 0)
                {
                    continue;
                }
                if (!strDriveLetter.empty())
                {
                    const bool bImageAnswersTheRequest = bBoundImagesPass
                        ? (pImage->strDriveLetter == strDriveLetter)
                        : pImage->strDriveLetter.empty();
                    if (!bImageAnswersTheRequest)
                    {
                        continue;
                    }
                }

                for (size_t iVolume = 0; iVolume < pImage->rgVolumes.size(); iVolume++)
                {
                    Iso9660Volume* pVolume = &pImage->rgVolumes[iVolume];
                    if (FindPathInVolume(pImage->rgImage, *pVolume, rgNames, recRecordOut))
                    {
                        if (ppImageOut != nullptr)
                        {
                            *ppImageOut = pImage;
                        }
                        if (ppVolumeOut != nullptr)
                        {
                            *ppVolumeOut = pVolume;
                        }
                        return true;
                    }
                }
            }
        }
        return false;
    }
}

using namespace Iso9660Internal;

void Iso9660_Initialize()
{
    ISO9660_LOG_EVENT("Iso9660_Initialize: every drive is inserted");
    ClearImages();
}

void Iso9660_Shutdown()
{
    ISO9660_LOG_EVENT("Iso9660_Shutdown: every image is released");
    ClearImages();
#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    Iso9660LogClose();
#endif
}

unsigned int Iso9660_RegisterImage(const wchar_t* imagePath, const char* driveLetter)
{
    ISO9660_LOG_NAME("Iso9660_RegisterImage");
    if (imagePath == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: no path");
        return 0;
    }

    if (sState.NextDiskHandle == 0)
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: every drive already carries a registered image");
        return 0;
    }

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogPath[512];
    LogTextOfPath(imagePath, rgLogPath, sizeof(rgLogPath));
    char rgLogLine[640];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_RegisterImage: \"%s\" bound to \"%s\"",
             rgLogPath, (driveLetter != nullptr) ? driveLetter : "");
    Iso9660LogEvent(rgLogLine);
#endif

    std::wstring strPath(imagePath);
    size_t iDot = strPath.find_last_of(L'.');
    std::wstring strExtension = (iDot == std::wstring::npos) ? std::wstring() : strPath.substr(iDot + 1);
    for (size_t i = 0; i < strExtension.size(); i++)
    {
        if (strExtension[i] >= L'A' && strExtension[i] <= L'Z')
        {
            strExtension[i] = (wchar_t)(strExtension[i] - (L'A' - L'a'));
        }
    }
    const bool bIsoImage = (strExtension == L"iso");
    const bool bCueImage = (strExtension == L"cue" || strExtension == L"ins");
    if (!bIsoImage && !bCueImage)
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the file names no .iso and no .cue or .ins sheet");
        return 0;
    }

    std::unique_ptr<Iso9660Image> pImageOwner(new (std::nothrow) Iso9660Image());
    if (pImageOwner == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: no memory for the image");
        return 0;
    }
    Iso9660Image* pImage = pImageOwner.get();
    pImage->DiskHandle = 0;
    pImage->strImagePath = strPath;
    pImage->strDriveLetter = NormalizeDriveLetter(driveLetter);
    pImage->MusicTrackCount = 0;

    std::vector<Iso9660Track> rgTracks;
    if (bIsoImage)
    {
        if (!ReadAllBytes(strPath.c_str(), pImage->rgImage))
        {
            ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the .iso did not read");
            return 0;
        }

        Iso9660Track recTrack{};
        recTrack.strMode = "MODE1/2048";
        recTrack.TrackNumber = 1;
        recTrack.SectorSize = 2048;
        recTrack.PayloadSectorSize = 0;
        recTrack.IsAudio = false;
        recTrack.StartFrame = 0;
        recTrack.HasStartFrame = true;
        recTrack.MusicTrackIndex = 0;
        rgTracks.push_back(recTrack);
    }
    else
    {
        std::vector<unsigned char> rgCueBytes;
        if (!ReadAllBytes(strPath.c_str(), rgCueBytes))
        {
            ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the .cue sheet did not read");
            return 0;
        }
        std::string strCue((const char*)rgCueBytes.data(), rgCueBytes.size());
        if (strCue.size() >= 3 && (unsigned char)strCue[0] == 0xEF && (unsigned char)strCue[1] == 0xBB
            && (unsigned char)strCue[2] == 0xBF)
        {
            strCue.erase(0, 3);
        }

        std::wstring strCueDirectory = GetDirectoryPart(strPath);
        std::wstring strBinPath;
        if (!ParseCueSheet(strCue, strCueDirectory, strBinPath, rgTracks))
        {
            ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the sheet does not pack out with its .bin");
            return 0;
        }
        if (strBinPath.empty())
        {
            ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the sheet names no data file");
            return 0;
        }
        if (!ReadAllBytes(strBinPath.c_str(), pImage->rgImage))
        {
            ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the .bin the sheet names did not read");
            return 0;
        }
    }

    if (!FinalizeLayout((unsigned long long)pImage->rgImage.size(), rgTracks))
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the sheet's tracks do not fit the image");
        return 0;
    }
    if (!CompactDataTrackPayloads(pImage->rgImage, rgTracks))
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: a track names a mode the layer cannot read");
        return 0;
    }

    unsigned int dwMusicTrackNumber = 0;
    for (size_t i = 0; i < rgTracks.size(); i++)
    {
        if (rgTracks[i].IsAudio)
        {
            dwMusicTrackNumber++;
            rgTracks[i].MusicTrackIndex = dwMusicTrackNumber;
        }
    }
    pImage->MusicTrackCount = dwMusicTrackNumber;
    pImage->rgTracks = std::move(rgTracks);

    if (!ParseImageVolumes(pImage->rgImage, pImage))
    {
        ISO9660_LOG_EVENT("Iso9660_RegisterImage refused: the volume pass ran out of image bytes");
        return 0;
    }

    pImage->DiskHandle = sState.NextDiskHandle;
    sState.NextDiskHandle <<= 1;
    sState.rgImages.push_back(pImage);
    pImageOwner.release();

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogReportLine[320];
    for (size_t iTrack = 0; iTrack < pImage->rgTracks.size(); iTrack++)
    {
        const Iso9660Track& recTrack = pImage->rgTracks[iTrack];
        snprintf(rgLogReportLine, sizeof(rgLogReportLine),
                 "track %u %s: %llu sectors, %llu bytes, %s, start frame %llu, music track %u",
                 recTrack.TrackNumber, recTrack.strMode.c_str(), recTrack.SpanSectors, recTrack.ByteSize,
                 recTrack.IsAudio ? "audio" : "data", recTrack.StartFrame, recTrack.MusicTrackIndex);
        Iso9660LogEvent(rgLogReportLine);
    }
    for (size_t iVolume = 0; iVolume < pImage->rgVolumes.size(); iVolume++)
    {
        const Iso9660Volume& recVolume = pImage->rgVolumes[iVolume];
        snprintf(rgLogReportLine, sizeof(rgLogReportLine),
                 "volume %u: %u block bytes, %u blocks (claim %u), root at %u of %u, path L at %u M at %u of %u bytes, %s%s%s",
                 (unsigned int)iVolume, recVolume.LogicalBlockSize, recVolume.NumberOfBlocks,
                 recVolume.VolumeSpaceSize, recVolume.RootDirectoryBlock, recVolume.RootDirectorySize,
                 recVolume.PathTableLocationL, recVolume.PathTableLocationM, recVolume.PathTableSize,
                 recVolume.bJolietPresent ? "Joliet " : "", recVolume.bRockRidgePresent ? "RockRidge " : "",
                 recVolume.strVolumeIdentifier.c_str());
        Iso9660LogEvent(rgLogReportLine);
    }
#endif
    ISO9660_LOG_CALL("Iso9660_RegisterImage answer", 1, (unsigned long long)pImage->DiskHandle);
    return pImage->DiskHandle;
}

void Iso9660_InsertDiscs(unsigned int driveMask)
{
    sState.InsertedDriveMask = driveMask;
    ISO9660_LOG_CALL("Iso9660_InsertDiscs", 1, (unsigned long long)driveMask);
}

unsigned int Iso9660_GetInsertedDiscs()
{
    ISO9660_LOG_CALL("Iso9660_GetInsertedDiscs answer", 1, (unsigned long long)sState.InsertedDriveMask);
    return sState.InsertedDriveMask;
}

unsigned int Iso9660_GetRegisteredDrives()
{
    unsigned int dwDriveMask = 0;
    for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
    {
        dwDriveMask |= sState.rgImages[iImage]->DiskHandle;
    }
    ISO9660_LOG_CALL("Iso9660_GetRegisteredDrives answer", 1, (unsigned long long)dwDriveMask);
    return dwDriveMask;
}

static char ParseDriveLetterSpelling(const char* pszDriveLetter)
{
    if (pszDriveLetter == nullptr)
    {
        return 0;
    }

    char cLetter = pszDriveLetter[0];
    if (cLetter >= 'a' && cLetter <= 'z')
    {
        cLetter = (char)(cLetter - ('a' - 'A'));
    }
    if (cLetter < 'A' || cLetter > 'Z')
    {
        return 0;
    }
    if (pszDriveLetter[1] != '\0' && pszDriveLetter[1] != ':')
    {
        return 0;
    }
    if (pszDriveLetter[1] == ':' && pszDriveLetter[2] != '\0')
    {
        return 0;
    }
    return cLetter;
}

int Iso9660_IsDriveRegistered(const char* pszDriveLetter)
{
    char cDriveLetter = ParseDriveLetterSpelling(pszDriveLetter);
    if (cDriveLetter == 0)
    {
        ISO9660_LOG_CALL("Iso9660_IsDriveRegistered refused: the spelling names no drive letter", 1,
                         (unsigned long long)(pszDriveLetter != nullptr ? pszDriveLetter[0] : 0));
        return 0;
    }

    const std::string strDriveLetter(1, cDriveLetter);
    for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
    {
        if (sState.rgImages[iImage]->strDriveLetter == strDriveLetter)
        {
            ISO9660_LOG_CALL("Iso9660_IsDriveRegistered answer", 2, (unsigned long long)cDriveLetter,
                             (unsigned long long)sState.rgImages[iImage]->DiskHandle);
            return 1;
        }
    }

    ISO9660_LOG_CALL("Iso9660_IsDriveRegistered answer", 1, (unsigned long long)cDriveLetter);
    return 0;
}

unsigned int Iso9660_GetDrivesBoundToLetter(const char* pszDriveLetter)
{
    char cDriveLetter = ParseDriveLetterSpelling(pszDriveLetter);
    if (cDriveLetter == 0)
    {
        ISO9660_LOG_CALL("Iso9660_GetDrivesBoundToLetter refused: the spelling names no drive letter", 1,
                         (unsigned long long)(pszDriveLetter != nullptr ? pszDriveLetter[0] : 0));
        return 0;
    }

    const std::string strDriveLetter(1, cDriveLetter);
    unsigned int dwDriveMask = ISO9660_NO_DRIVES;
    for (size_t iImage = 0; iImage < sState.rgImages.size(); iImage++)
    {
        if (sState.rgImages[iImage]->strDriveLetter == strDriveLetter)
        {
            dwDriveMask |= sState.rgImages[iImage]->DiskHandle;
        }
    }

    ISO9660_LOG_CALL("Iso9660_GetDrivesBoundToLetter answer", 2, (unsigned long long)cDriveLetter,
                     (unsigned long long)dwDriveMask);
    return dwDriveMask;
}

int Iso9660_IsPathPresent(const char* pszPath)
{
    Iso9660DirectoryRecord recRecord{};
    const bool bPathIsPresent = LocatePath(pszPath, nullptr, nullptr, recRecord);
#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogLine[576];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_IsPathPresent \"%s\" -> %s",
             (pszPath != nullptr) ? pszPath : "", bPathIsPresent ? "present" : "absent");
    Iso9660LogEvent(rgLogLine);
#endif
    return bPathIsPresent ? 1 : 0;
}

unsigned int Iso9660_GetNumberOfTracks(unsigned int diskHandle){
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    ISO9660_LOG_CALL("Iso9660_GetNumberOfTracks answer", 2, (unsigned long long)diskHandle,
                     (unsigned long long)((pImage != nullptr) ? pImage->rgTracks.size() : 0u));
    if (pImage == nullptr)
    {
        return 0;
    }
    return (unsigned int)pImage->rgTracks.size();
}

int Iso9660_GetVolumeInformation(unsigned int diskHandle, ISO9660_VOLUME_INFORMATION* recVolumeInformationOut)
{
    if (recVolumeInformationOut == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_GetVolumeInformation refused: no record to fill");
        return 0;
    }
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    if (pImage == nullptr || pImage->rgVolumes.empty())
    {
        ISO9660_LOG_CALL("Iso9660_GetVolumeInformation: the handle names no image carrying a volume", 1,
                         (unsigned long long)diskHandle);
        return 0;
    }

    const Iso9660Volume& recVolume = pImage->rgVolumes[0];
    recVolumeInformationOut->TrackNumber = 0;
    Iso9660Track recDataTrack{};
    if (FindVolumeDataTrack(*pImage, recVolume, recDataTrack))
    {
        recVolumeInformationOut->TrackNumber = recDataTrack.TrackNumber;
    }
    recVolumeInformationOut->LogicalBlockSize = recVolume.LogicalBlockSize;
    recVolumeInformationOut->NumberOfBlocks = recVolume.NumberOfBlocks;
    recVolumeInformationOut->VolumeSpaceSize = recVolume.VolumeSpaceSize;
    recVolumeInformationOut->VolumeSequenceNumber = recVolume.VolumeSequenceNumber;
    recVolumeInformationOut->FileStructureVersion = recVolume.FileStructureVersion;
    recVolumeInformationOut->PathTableSize = recVolume.PathTableSize;
    recVolumeInformationOut->PathTableLocationL = recVolume.PathTableLocationL;
    recVolumeInformationOut->PathTableLocationM = recVolume.PathTableLocationM;
    recVolumeInformationOut->RootDirectoryBlock = recVolume.RootDirectoryBlock;
    recVolumeInformationOut->RootDirectorySize = recVolume.RootDirectorySize;
    recVolumeInformationOut->bJolietPresent = recVolume.bJolietPresent ? 1 : 0;
    recVolumeInformationOut->bRockRidgePresent = recVolume.bRockRidgePresent ? 1 : 0;
    ISO9660_LOG_CALL("Iso9660_GetVolumeInformation answer", 6, (unsigned long long)recVolumeInformationOut->TrackNumber,
                     (unsigned long long)recVolumeInformationOut->LogicalBlockSize,
                     (unsigned long long)recVolumeInformationOut->NumberOfBlocks,
                     (unsigned long long)recVolumeInformationOut->VolumeSpaceSize,
                     (unsigned long long)recVolumeInformationOut->RootDirectoryBlock,
                     (unsigned long long)recVolumeInformationOut->RootDirectorySize);
    return 1;
}

unsigned int Iso9660_GetVolumeIdentifier(unsigned int diskHandle, char* pszVolumeIdentifier, unsigned int cBufferBytes)
{
    if (pszVolumeIdentifier == nullptr || cBufferBytes == 0)
    {
        ISO9660_LOG_EVENT("Iso9660_GetVolumeIdentifier refused: no buffer");
        return 0;
    }
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    if (pImage == nullptr || pImage->rgVolumes.empty())
    {
        ISO9660_LOG_CALL("Iso9660_GetVolumeIdentifier refused: the handle names no image carrying a volume", 1,
                         (unsigned long long)diskHandle);
        pszVolumeIdentifier[0] = '\0';
        return 0;
    }

    const std::string& strIdentifier = pImage->rgVolumes[0].strVolumeIdentifier;
    if (strIdentifier.size() + 1 > (size_t)cBufferBytes)
    {
        ISO9660_LOG_EVENT("Iso9660_GetVolumeIdentifier refused: the buffer is shorter than the identifier");
        pszVolumeIdentifier[0] = '\0';
        return 0;
    }
    for (size_t i = 0; i < strIdentifier.size(); i++)
    {
        pszVolumeIdentifier[i] = strIdentifier[i];
    }
    pszVolumeIdentifier[strIdentifier.size()] = '\0';

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)
    char rgLogLine[256];
    snprintf(rgLogLine, sizeof(rgLogLine), "Iso9660_GetVolumeIdentifier \"%s\" in %u buffer bytes -> %u",
             strIdentifier.c_str(), cBufferBytes, (unsigned int)strIdentifier.size() + 1u);
    Iso9660LogEvent(rgLogLine);
#endif
    return (unsigned int)strIdentifier.size() + 1u;
}

unsigned int Iso9660_GetMusicTrackNumber(unsigned int diskHandle, unsigned int musicTrackNumber)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    if (pImage == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_GetMusicTrackNumber answer", 2, (unsigned long long)musicTrackNumber,
                         (unsigned long long)ISO9660_NO_TRACK);
        return ISO9660_NO_TRACK;
    }
    for (size_t i = 0; i < pImage->rgTracks.size(); i++)
    {
        if (pImage->rgTracks[i].IsAudio && pImage->rgTracks[i].MusicTrackIndex == musicTrackNumber)
        {
            ISO9660_LOG_CALL("Iso9660_GetMusicTrackNumber answer", 2, (unsigned long long)musicTrackNumber,
                             (unsigned long long)i);
            return (unsigned int)i;
        }
    }
    ISO9660_LOG_CALL("Iso9660_GetMusicTrackNumber answer", 2, (unsigned long long)musicTrackNumber,
                     (unsigned long long)ISO9660_NO_TRACK);
    return ISO9660_NO_TRACK;
}

unsigned int Iso9660_GetMusicTrackLength(unsigned int diskHandle, unsigned int absoluteTrackNumber)
{
    Iso9660Track* pTrack = FindAudioTrack(FindImageByHandle(diskHandle), absoluteTrackNumber);
    if (pTrack == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_GetMusicTrackLength answer", 2, (unsigned long long)absoluteTrackNumber, 0ull);
        return 0;
    }
    const unsigned int dwLengthInSamples = (unsigned int)(pTrack->SpanSectors * AUDIO_SAMPLES_PER_SECTOR);
    ISO9660_LOG_CALL("Iso9660_GetMusicTrackLength answer", 2, (unsigned long long)absoluteTrackNumber,
                     (unsigned long long)dwLengthInSamples);
    return dwLengthInSamples;
}

unsigned int Iso9660_GetMusicTrackSize(unsigned int diskHandle, unsigned int absoluteTrackNumber)
{
    Iso9660Track* pTrack = FindAudioTrack(FindImageByHandle(diskHandle), absoluteTrackNumber);
    if (pTrack == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_GetMusicTrackSize answer", 2, (unsigned long long)absoluteTrackNumber, 0ull);
        return 0;
    }
    ISO9660_LOG_CALL("Iso9660_GetMusicTrackSize answer", 2, (unsigned long long)absoluteTrackNumber,
                     (unsigned long long)pTrack->ByteSize);
    return (unsigned int)pTrack->ByteSize;
}

int Iso9660_ReadMusicTrackData(unsigned int diskHandle, unsigned int absoluteTrackNumber, void* destinationBuffer)
{
    if (destinationBuffer == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_ReadMusicTrackData refused", 1, (unsigned long long)absoluteTrackNumber);
        return 0;
    }

    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    Iso9660Track* pTrack = FindAudioTrack(pImage, absoluteTrackNumber);
    if (pTrack == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_ReadMusicTrackData refused", 1, (unsigned long long)absoluteTrackNumber);
        return 0;
    }

    memcpy(destinationBuffer, pImage->rgImage.data() + (size_t)pTrack->ByteOffset,
           (size_t)pTrack->ByteSize);
    ISO9660_LOG_CALL("Iso9660_ReadMusicTrackData answer", 3, (unsigned long long)absoluteTrackNumber,
                     (unsigned long long)pTrack->ByteOffset, (unsigned long long)pTrack->ByteSize);
    return (int)pTrack->ByteSize;
}

void* Iso9660_GetMusicTrackPointer(unsigned int diskHandle, unsigned int absoluteTrackNumber)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    Iso9660Track* pTrack = FindAudioTrack(pImage, absoluteTrackNumber);
    ISO9660_LOG_CALL("Iso9660_GetMusicTrackPointer answer", 2, (unsigned long long)absoluteTrackNumber,
                     (unsigned long long)((pTrack != nullptr) ? pTrack->ByteOffset : 0ull));
    if (pTrack == nullptr)
    {
        return nullptr;
    }
    return (void*)(pImage->rgImage.data() + (size_t)pTrack->ByteOffset);
}

unsigned int Iso9660_GetNumberOfMusicTracks(unsigned int diskHandle)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    ISO9660_LOG_CALL("Iso9660_GetNumberOfMusicTracks answer", 1,
                     (unsigned long long)((pImage != nullptr) ? pImage->MusicTrackCount : 0u));
    if (pImage == nullptr)
    {
        return 0;
    }
    return pImage->MusicTrackCount;
}

unsigned int Iso9660_GetMusicTrackStartMs(unsigned int diskHandle, unsigned int absoluteTrackNumber)
{
    Iso9660Track* pTrack = FindAudioTrack(FindImageByHandle(diskHandle), absoluteTrackNumber);
    if (pTrack == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_GetMusicTrackStartMs answer", 2, (unsigned long long)absoluteTrackNumber, 0ull);
        return 0;
    }
    const unsigned int dwStartMs = (unsigned int)(pTrack->StartFrame * 1000ull / 75ull);
    ISO9660_LOG_CALL("Iso9660_GetMusicTrackStartMs answer", 2, (unsigned long long)absoluteTrackNumber,
                     (unsigned long long)dwStartMs);
    return dwStartMs;
}

void* Iso9660_GetMusicRegionPointer(unsigned int diskHandle)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    Iso9660Track* pFirstAudio = FindFirstAudioTrack(pImage);
    ISO9660_LOG_CALL("Iso9660_GetMusicRegionPointer answer", 1,
                     (unsigned long long)((pFirstAudio != nullptr) ? pFirstAudio->ByteOffset : 0ull));
    if (pFirstAudio == nullptr)
    {
        return nullptr;
    }
    return (void*)(pImage->rgImage.data() + (size_t)pFirstAudio->ByteOffset);
}

unsigned int Iso9660_GetMusicRegionSize(unsigned int diskHandle)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    Iso9660Track* pFirstAudio = FindFirstAudioTrack(pImage);
    if (pFirstAudio == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_GetMusicRegionSize: the image carries no audio track");
        return 0;
    }
    const unsigned int dwRegionSize = (unsigned int)(pImage->rgImage.size()
                                                     - (size_t)pFirstAudio->ByteOffset);
    ISO9660_LOG_CALL("Iso9660_GetMusicRegionSize answer", 2, (unsigned long long)pFirstAudio->ByteOffset,
                     (unsigned long long)dwRegionSize);
    return dwRegionSize;
}

unsigned int Iso9660_GetMusicRegionStartMs(unsigned int diskHandle)
{
    Iso9660Track* pFirstAudio = FindFirstAudioTrack(FindImageByHandle(diskHandle));
    if (pFirstAudio == nullptr)
    {
        ISO9660_LOG_EVENT("Iso9660_GetMusicRegionStartMs: the image carries no audio track");
        return 0;
    }
    const unsigned int dwRegionStartMs = (unsigned int)(pFirstAudio->StartFrame * 1000ull / 75ull);
    ISO9660_LOG_CALL("Iso9660_GetMusicRegionStartMs answer", 1, (unsigned long long)dwRegionStartMs);
    return dwRegionStartMs;
}

unsigned int Iso9660_GetTrackStartMs(unsigned int diskHandle, unsigned int absoluteTrackNumber)
{
    Iso9660Image* pImage = FindImageByHandle(diskHandle);
    if (pImage == nullptr)
    {
        ISO9660_LOG_CALL("Iso9660_GetTrackStartMs refused", 2, (unsigned long long)diskHandle,
                         (unsigned long long)absoluteTrackNumber);
        return 0;
    }
    if (absoluteTrackNumber >= pImage->rgTracks.size())
    {
        ISO9660_LOG_CALL("Iso9660_GetTrackStartMs refused", 2, (unsigned long long)diskHandle,
                         (unsigned long long)absoluteTrackNumber);
        return 0;
    }
    const unsigned int dwStartMs
        = (unsigned int)(pImage->rgTracks[absoluteTrackNumber].StartFrame * 1000ull / 75ull);
    ISO9660_LOG_CALL("Iso9660_GetTrackStartMs answer", 3, (unsigned long long)diskHandle,
                     (unsigned long long)absoluteTrackNumber, (unsigned long long)dwStartMs);
    return dwStartMs;
}
