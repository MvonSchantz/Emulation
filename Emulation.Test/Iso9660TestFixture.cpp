
#include "pch.h"
#include "CppUnitTest.h"
#include "Iso9660TestFixture.h"

#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace Iso9660TestFixture
{

    std::string ToUpperAsciiFixture(const std::string& strSource)
    {
        std::string strResult = strSource;
        for (size_t i = 0; i < strResult.size(); i++)
        {
            if (strResult[i] >= 'a' && strResult[i] <= 'z')
            {
                strResult[i] = (char)(strResult[i] - ('a' - 'A'));
            }
        }
        return strResult;
    }

    std::vector<std::string> SplitFixturePath(const std::string& strPath)
    {
        std::vector<std::string> rgComponents;
        size_t iPosition = 0;
        while (iPosition < strPath.size())
        {
            size_t iSeparator = strPath.find_first_of("\\/", iPosition);
            std::string strComponent = (iSeparator == std::string::npos)
                ? strPath.substr(iPosition)
                : strPath.substr(iPosition, iSeparator - iPosition);
            iPosition = (iSeparator == std::string::npos) ? strPath.size() : iSeparator + 1;
            if (!strComponent.empty())
            {
                rgComponents.push_back(strComponent);
            }
        }
        return rgComponents;
    }

    std::string RecordedNameOf(const FixtureFile& recFile)
    {
        if (!recFile.strRecordedName.empty())
        {
            return recFile.strRecordedName;
        }
        std::vector<std::string> rgComponents = SplitFixturePath(recFile.strPath);
        return ToUpperAsciiFixture(rgComponents.back()) + ";1";
    }

    uint32_t FixtureRecordLength(const std::string& strIdentifier, bool bSpEntry)
    {
        uint32_t dwLength = FIXTURE_RECORD_HEADER_BYTES + (uint32_t)strIdentifier.size();
        if ((dwLength & 1u) != 0)
        {
            dwLength++;
        }
        if (bSpEntry)
        {
            dwLength += 8;
        }
        return dwLength;
    }

    void InsertFixtureFile(FixtureDirectory& rRoot, const FixtureFile& recFile)
    {
        std::vector<std::string> rgComponents = SplitFixturePath(recFile.strPath);
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::IsTrue(!rgComponents.empty(),
            L"A fixture file names a path with no components.");

        FixtureDirectory* pDirectory = &rRoot;
        for (size_t i = 0; i + 1 < rgComponents.size(); i++)
        {
            std::string strChildName = ToUpperAsciiFixture(rgComponents[i]);
            FixtureDirectory* pChild = nullptr;
            for (size_t iChild = 0; iChild < pDirectory->rgChildren.size(); iChild++)
            {
                if (pDirectory->rgChildren[iChild].strName == strChildName)
                {
                    pChild = &pDirectory->rgChildren[iChild];
                    break;
                }
            }
            if (pChild == nullptr)
            {
                FixtureDirectory recDirectory{};
                recDirectory.strName = strChildName;
                recDirectory.pParent = pDirectory;
                recDirectory.dwDepth = pDirectory->dwDepth + 1;
                pDirectory->rgChildren.push_back(recDirectory);
                pChild = &pDirectory->rgChildren.back();
            }
            pDirectory = pChild;
        }
        pDirectory->rgFiles.push_back(recFile);
    }

    void SortFixtureTree(FixtureDirectory& rDirectory)
    {
        std::sort(rDirectory.rgChildren.begin(), rDirectory.rgChildren.end(),
                  [](const FixtureDirectory& recLeft, const FixtureDirectory& recRight)
                  { return recLeft.strName < recRight.strName; });
        std::sort(rDirectory.rgFiles.begin(), rDirectory.rgFiles.end(),
                  [](const FixtureFile& recLeft, const FixtureFile& recRight)
                  { return RecordedNameOf(recLeft) < RecordedNameOf(recRight); });
        for (size_t i = 0; i < rDirectory.rgChildren.size(); i++)
        {
            SortFixtureTree(rDirectory.rgChildren[i]);
        }
    }

    uint32_t CountFixtureStreamBytesWithSectorPadding(const std::vector<uint32_t>& rgRecordBytes)
    {
        uint32_t dwBytes = 0;
        for (size_t i = 0; i < rgRecordBytes.size(); i++)
        {
            const uint32_t dwSectorOffset = dwBytes % FIXTURE_BLOCK_BYTES;
            if (dwSectorOffset + rgRecordBytes[i] > FIXTURE_BLOCK_BYTES)
            {
                dwBytes += FIXTURE_BLOCK_BYTES - dwSectorOffset;
            }
            dwBytes += rgRecordBytes[i];
        }
        return dwBytes;
    }

    uint32_t MeasureFixtureDirectory(FixtureDirectory& rDirectory, bool bRootDirectory, bool bSpEntry)
    {
        std::vector<uint32_t> rgRecordBytes;
        rgRecordBytes.push_back(FixtureRecordLength(std::string(1, (char)0x00), bRootDirectory && bSpEntry));
        rgRecordBytes.push_back(FixtureRecordLength(std::string(1, (char)0x01), false));
        for (size_t i = 0; i < rDirectory.rgChildren.size(); i++)
        {
            rgRecordBytes.push_back(FixtureRecordLength(rDirectory.rgChildren[i].strName, false));
        }
        for (size_t i = 0; i < rDirectory.rgFiles.size(); i++)
        {
            rgRecordBytes.push_back(FixtureRecordLength(RecordedNameOf(rDirectory.rgFiles[i]), false));
        }

        rDirectory.dwRecordBytes = CountFixtureStreamBytesWithSectorPadding(rgRecordBytes);
        rDirectory.dwExtentBlocks = (rDirectory.dwRecordBytes + FIXTURE_BLOCK_BYTES - 1) / FIXTURE_BLOCK_BYTES;
        for (size_t i = 0; i < rDirectory.rgChildren.size(); i++)
        {
            MeasureFixtureDirectory(rDirectory.rgChildren[i], false, false);
        }
        return rDirectory.dwRecordBytes;
    }

    void CollectFixtureDirectories(FixtureDirectory& rDirectory, std::vector<FixtureDirectory*>& rgOut)
    {
        rgOut.push_back(&rDirectory);
        for (size_t i = 0; i < rDirectory.rgChildren.size(); i++)
        {
            CollectFixtureDirectories(rDirectory.rgChildren[i], rgOut);
        }
    }

    void WriteFixtureBothEndian32(std::vector<uint8_t>& rImage, size_t iAt, uint32_t dwValue)
    {
        for (int iByte = 0; iByte < 4; iByte++)
        {
            rImage[iAt + (size_t)iByte] = (uint8_t)((dwValue >> (8 * iByte)) & 0xFF);
        }
        for (int iByte = 0; iByte < 4; iByte++)
        {
            rImage[iAt + 4 + (size_t)iByte] = (uint8_t)((dwValue >> (8 * (3 - iByte))) & 0xFF);
        }
    }

    void WriteFixtureBothEndian16(std::vector<uint8_t>& rImage, size_t iAt, uint32_t dwValue)
    {
        rImage[iAt] = (uint8_t)(dwValue & 0xFF);
        rImage[iAt + 1] = (uint8_t)((dwValue >> 8) & 0xFF);
        rImage[iAt + 2] = (uint8_t)((dwValue >> 8) & 0xFF);
        rImage[iAt + 3] = (uint8_t)(dwValue & 0xFF);
    }

    void WriteFixtureTextPadded(std::vector<uint8_t>& rImage, size_t iAt, size_t cWidth, const std::string& strText)
    {
        for (size_t i = 0; i < cWidth; i++)
        {
            rImage[iAt + i] = (i < strText.size()) ? (uint8_t)strText[i] : (uint8_t)' ';
        }
    }

    void WriteFixtureRecordingDate(std::vector<uint8_t>& rImage, size_t iAt, int iYear, int iMonth,
                                   int iDay, int iHour, int iMinute, int iSecond, uint8_t byGmtOffset)
    {
        rImage[iAt] = (uint8_t)(iYear - 1900);
        rImage[iAt + 1] = (uint8_t)iMonth;
        rImage[iAt + 2] = (uint8_t)iDay;
        rImage[iAt + 3] = (uint8_t)iHour;
        rImage[iAt + 4] = (uint8_t)iMinute;
        rImage[iAt + 5] = (uint8_t)iSecond;
        rImage[iAt + 6] = byGmtOffset;
    }

    void AppendFixtureRecord(std::vector<uint8_t>& rStream, const std::string& strIdentifier,
                             uint32_t dwLba, uint32_t dwSize, bool bDirectory, bool bSpEntry,
                             uint8_t byFileFlags, uint8_t byGmtOffset,
                             uint8_t byFileUnitSize, uint8_t byGapSize)
    {
        uint32_t dwLength = FixtureRecordLength(strIdentifier, bSpEntry);
        size_t iAt = rStream.size();
        const size_t iSectorOffset = iAt % FIXTURE_BLOCK_BYTES;
        if (iSectorOffset != 0 && iSectorOffset + (size_t)dwLength > FIXTURE_BLOCK_BYTES)
        {
            iAt += FIXTURE_BLOCK_BYTES - iSectorOffset;
        }
        rStream.resize(iAt + (size_t)dwLength, 0);

        rStream[iAt] = (uint8_t)dwLength;
        rStream[iAt + 1] = 0;
        WriteFixtureBothEndian32(rStream, iAt + 2, dwLba);
        WriteFixtureBothEndian32(rStream, iAt + 10, dwSize);
        WriteFixtureRecordingDate(rStream, iAt + 18, 1998, 11, 4, 8, 7, 50, byGmtOffset);
        rStream[iAt + 25] = (uint8_t)((bDirectory ? 0x02 : 0x00) | byFileFlags);
        rStream[iAt + 26] = byFileUnitSize;
        rStream[iAt + 27] = byGapSize;
        WriteFixtureBothEndian16(rStream, iAt + 28, 1);
        rStream[iAt + 32] = (uint8_t)strIdentifier.size();
        for (size_t i = 0; i < strIdentifier.size(); i++)
        {
            rStream[iAt + 33 + i] = (uint8_t)strIdentifier[i];
        }
        if (bSpEntry)
        {
            size_t iSystemUse = iAt + 33 + strIdentifier.size();
            rStream[iSystemUse] = (uint8_t)'S';
            rStream[iSystemUse + 1] = (uint8_t)'P';
            rStream[iSystemUse + 2] = 8;
            rStream[iSystemUse + 3] = 0;
            rStream[iSystemUse + 4] = 0xBE;
            rStream[iSystemUse + 5] = 0xFF;
            rStream[iSystemUse + 6] = 0;
            rStream[iSystemUse + 7] = 0;
        }
    }

    void AppendFixturePathRecord(std::vector<uint8_t>& rStream, const std::string& strName, uint32_t dwLba,
                                 uint32_t dwParentIndex, bool bLittleEndian)
    {
        size_t iAt = rStream.size();
        uint32_t dwRecordBytes = 8 + (uint32_t)strName.size();
        if ((dwRecordBytes & 1u) != 0)
        {
            dwRecordBytes++;
        }
        rStream.resize(iAt + (size_t)dwRecordBytes, 0);

        rStream[iAt] = (uint8_t)strName.size();
        rStream[iAt + 1] = 0;
        for (int iByte = 0; iByte < 4; iByte++)
        {
            rStream[iAt + 2 + iByte] = bLittleEndian
                ? (uint8_t)((dwLba >> (8 * iByte)) & 0xFF)
                : (uint8_t)((dwLba >> (8 * (3 - iByte))) & 0xFF);
        }
        for (int iByte = 0; iByte < 2; iByte++)
        {
            rStream[iAt + 6 + iByte] = bLittleEndian
                ? (uint8_t)((dwParentIndex >> (8 * iByte)) & 0xFF)
                : (uint8_t)((dwParentIndex >> (8 * (1 - iByte))) & 0xFF);
        }
        for (size_t i = 0; i < strName.size(); i++)
        {
            rStream[iAt + 8 + i] = (uint8_t)strName[i];
        }
    }

    void WriteFixtureDecDateTime(std::vector<uint8_t>& rImage, size_t iAt, const std::string& strDigits)
    {
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::AreEqual((size_t)16, strDigits.size(),
            L"A dec-datetime field is sixteen ASCII digits.");
        for (size_t i = 0; i < 16; i++)
        {
            rImage[iAt + i] = (uint8_t)strDigits[i];
        }
        rImage[iAt + 16] = 0;
    }

    std::string FixtureKeyOf(const std::string& strPath)
    {
        std::string strKey = ToUpperAsciiFixture(strPath);
        for (size_t i = 0; i < strKey.size(); i++)
        {
            if (strKey[i] == '/')
            {
                strKey[i] = '\\';
            }
        }
        return strKey;
    }

    std::string FixtureDirectoryPathOf(const FixtureDirectory& rDirectory)
    {
        std::vector<std::string> rgNames;
        const FixtureDirectory* pChain = &rDirectory;
        while (pChain->pParent != nullptr)
        {
            rgNames.push_back(pChain->strName);
            pChain = pChain->pParent;
        }
        std::string strPath;
        for (size_t i = rgNames.size(); i > 0; i--)
        {
            strPath += rgNames[i - 1];
            if (i > 1)
            {
                strPath += "\\";
            }
        }
        return strPath;
    }

    std::vector<uint8_t> BuildIsoImage(const std::vector<FixtureFile>& rgFiles, const FixtureSpec& recSpec,
                                       FixtureLayout* precLayoutOut)
    {
        FixtureSpec recUse = recSpec;
        if (recUse.strVolumeIdentifier.empty())
        {
            recUse.strVolumeIdentifier = "FIXTURE";
        }

        FixtureDirectory recRoot{};
        recRoot.pParent = nullptr;
        recRoot.dwDepth = 0;
        for (size_t i = 0; i < rgFiles.size(); i++)
        {
            InsertFixtureFile(recRoot, rgFiles[i]);
        }
        SortFixtureTree(recRoot);
        MeasureFixtureDirectory(recRoot, true, recUse.bRockRidgeSignature);

        std::vector<FixtureDirectory*> rgDirectories;
        CollectFixtureDirectories(recRoot, rgDirectories);

        std::vector<FixtureDirectory*> rgPathOrder = rgDirectories;
        std::sort(rgPathOrder.begin(), rgPathOrder.end(),
                  [](const FixtureDirectory* pLeft, const FixtureDirectory* pRight)
                  {
                      if (pLeft->dwDepth != pRight->dwDepth)
                      {
                          return pLeft->dwDepth < pRight->dwDepth;
                      }
                      return pLeft->strName < pRight->strName;
                  });
        for (size_t i = 0; i < rgPathOrder.size(); i++)
        {
            rgPathOrder[i]->dwPathTableIndex = (uint32_t)i + 1;
        }

        std::vector<uint8_t> rgPathTableL;
        std::vector<uint8_t> rgPathTableM;
        for (size_t i = 0; i < rgPathOrder.size(); i++)
        {
            const FixtureDirectory* pDirectory = rgPathOrder[i];
            std::string strIdentifier = pDirectory->pParent ? pDirectory->strName : std::string(1, '\0');
            AppendFixturePathRecord(rgPathTableL, strIdentifier, pDirectory->dwLba,
                                    pDirectory->pParent ? pDirectory->pParent->dwPathTableIndex : 1, true);
            AppendFixturePathRecord(rgPathTableM, strIdentifier, pDirectory->dwLba,
                                    pDirectory->pParent ? pDirectory->pParent->dwPathTableIndex : 1, false);
        }
        uint32_t dwPathTableSize = (uint32_t)rgPathTableL.size();
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::AreEqual((size_t)dwPathTableSize, rgPathTableM.size(),
            L"The two path tables carry the same bytes.");

        uint32_t dwNextBlock = FIXTURE_ROOT_BLOCK + recRoot.dwExtentBlocks;
        recRoot.dwLba = FIXTURE_ROOT_BLOCK;
        for (size_t i = 0; i < rgDirectories.size(); i++)
        {
            if (rgDirectories[i] == &recRoot)
            {
                continue;
            }
            rgDirectories[i]->dwLba = dwNextBlock;
            dwNextBlock += rgDirectories[i]->dwExtentBlocks;
        }
        std::map<const FixtureFile*, uint32_t> mapFileLbas;
        for (size_t i = 0; i < rgDirectories.size(); i++)
        {
            FixtureDirectory* pDirectory = rgDirectories[i];
            for (size_t iFile = 0; iFile < pDirectory->rgFiles.size(); iFile++)
            {
                FixtureFile* pFile = &pDirectory->rgFiles[iFile];
                uint32_t dwExtentBlocks = (uint32_t)((pFile->rgContent.size() + FIXTURE_BLOCK_BYTES - 1)
                                                     / FIXTURE_BLOCK_BYTES);
                if (dwExtentBlocks == 0)
                {
                    dwExtentBlocks = 1;
                }
                mapFileLbas[pFile] = dwNextBlock;
                dwNextBlock += dwExtentBlocks;
            }
        }

        uint32_t dwTerminatorBlock = FIXTURE_TERMINATOR_BLOCK;
        if (recUse.bJolietDescriptor)
        {
            dwTerminatorBlock = FIXTURE_JOLIET_BLOCK + 1;
        }
        uint32_t dwBlocksUsed = dwNextBlock;
        if (dwBlocksUsed < FIXTURE_PATH_M_BLOCK + 2)
        {
            dwBlocksUsed = FIXTURE_PATH_M_BLOCK + 2;
        }
        if (dwBlocksUsed < dwTerminatorBlock + 1)
        {
            dwBlocksUsed = dwTerminatorBlock + 1;
        }
        if (dwBlocksUsed < recRoot.dwLba + recRoot.dwExtentBlocks)
        {
            dwBlocksUsed = recRoot.dwLba + recRoot.dwExtentBlocks;
        }

        uint32_t dwVolumeSpaceSizeClaim = (recUse.dwVolumeSpaceSizeClaim != 0)
            ? recUse.dwVolumeSpaceSizeClaim : dwBlocksUsed;

        std::vector<uint8_t> rgImage((size_t)dwBlocksUsed * FIXTURE_BLOCK_BYTES, 0);
        auto WriteAt = [&rgImage](uint32_t dwBlock, const std::vector<uint8_t>& rgBytes)
        {
            Microsoft::VisualStudio::CppUnitTestFramework::Assert::IsTrue(
                (size_t)dwBlock * FIXTURE_BLOCK_BYTES + rgBytes.size() <= rgImage.size(),
                L"A fixture write must land inside the image.");
            for (size_t i = 0; i < rgBytes.size(); i++)
            {
                rgImage[(size_t)dwBlock * FIXTURE_BLOCK_BYTES + i] = rgBytes[i];
            }
        };

        for (size_t i = 0; i < rgDirectories.size(); i++)
        {
            FixtureDirectory* pDirectory = rgDirectories[i];
            bool bRootDirectory = (pDirectory->pParent == nullptr);
            std::vector<uint8_t> rgStream;
            AppendFixtureRecord(rgStream, std::string(1, (char)0x00), pDirectory->dwLba,
                                pDirectory->dwExtentBlocks * FIXTURE_BLOCK_BYTES, true,
                                bRootDirectory && recUse.bRockRidgeSignature);
            const FixtureDirectory* pParent = bRootDirectory ? &recRoot : pDirectory->pParent;
            AppendFixtureRecord(rgStream, std::string(1, (char)0x01), pParent->dwLba,
                                pParent->dwExtentBlocks * FIXTURE_BLOCK_BYTES, true, false);
            for (size_t iChild = 0; iChild < pDirectory->rgChildren.size(); iChild++)
            {
                const FixtureDirectory& recChild = pDirectory->rgChildren[iChild];
                AppendFixtureRecord(rgStream, recChild.strName, recChild.dwLba,
                                    recChild.dwExtentBlocks * FIXTURE_BLOCK_BYTES, true, false);
            }
            for (size_t iFile = 0; iFile < pDirectory->rgFiles.size(); iFile++)
            {
                const FixtureFile* pFile = &pDirectory->rgFiles[iFile];
                AppendFixtureRecord(rgStream, RecordedNameOf(*pFile), mapFileLbas[pFile],
                                    (uint32_t)pFile->rgContent.size(), false, false, pFile->byFileFlags,
                                    pFile->byGmtOffset, pFile->byFileUnitSize, pFile->byGapSize);
            }
            rgStream.resize((size_t)pDirectory->dwExtentBlocks * FIXTURE_BLOCK_BYTES, 0);
            WriteAt(pDirectory->dwLba, rgStream);
        }

        for (size_t i = 0; i < rgDirectories.size(); i++)
        {
            FixtureDirectory* pDirectory = rgDirectories[i];
            for (size_t iFile = 0; iFile < pDirectory->rgFiles.size(); iFile++)
            {
                const FixtureFile* pFile = &pDirectory->rgFiles[iFile];
                WriteAt(mapFileLbas[pFile], pFile->rgContent);
            }
        }

        WriteAt(FIXTURE_PATH_L_BLOCK, rgPathTableL);
        WriteAt(FIXTURE_PATH_M_BLOCK, rgPathTableM);

        std::vector<uint8_t> rgDescriptor(FIXTURE_BLOCK_BYTES, 0);
        rgDescriptor[0] = 1;
        for (size_t i = 0; i < 5; i++)
        {
            rgDescriptor[1 + i] = (uint8_t)"CD001"[i];
        }
        rgDescriptor[6] = 1;
        rgDescriptor[7] = 0;
        WriteFixtureTextPadded(rgDescriptor, 8, 32, recUse.bRockRidgeSignature ? "X" : "");
        WriteFixtureTextPadded(rgDescriptor, 40, 32, recUse.strVolumeIdentifier);
        WriteFixtureBothEndian32(rgDescriptor, 80, dwVolumeSpaceSizeClaim);
        WriteFixtureBothEndian16(rgDescriptor, 120, 1);
        WriteFixtureBothEndian16(rgDescriptor, 124, 1);
        WriteFixtureBothEndian16(rgDescriptor, 128, FIXTURE_BLOCK_BYTES);
        WriteFixtureBothEndian32(rgDescriptor, 132, dwPathTableSize);
        for (int iByte = 0; iByte < 4; iByte++)
        {
            rgDescriptor[140 + iByte] = (uint8_t)((FIXTURE_PATH_L_BLOCK >> (8 * iByte)) & 0xFF);
            rgDescriptor[144 + iByte] = 0;
            rgDescriptor[148 + iByte] = (uint8_t)((FIXTURE_PATH_M_BLOCK >> (8 * (3 - iByte))) & 0xFF);
            rgDescriptor[152 + iByte] = 0;
        }
        rgDescriptor[156] = FIXTURE_RECORD_HEADER_BYTES + 1;
        rgDescriptor[157] = 0;
        WriteFixtureBothEndian32(rgDescriptor, 158, recRoot.dwLba);
        WriteFixtureBothEndian32(rgDescriptor, 166, recRoot.dwExtentBlocks * FIXTURE_BLOCK_BYTES);
        WriteFixtureRecordingDate(rgDescriptor, 174, 1998, 11, 4, 8, 7, 50);
        rgDescriptor[181] = 0x02;
        rgDescriptor[182] = 0;
        rgDescriptor[183] = 0;
        WriteFixtureBothEndian16(rgDescriptor, 184, 1);
        rgDescriptor[188] = 1;
        rgDescriptor[189] = 0;
        WriteFixtureTextPadded(rgDescriptor, 190, 128, "FIXTURE SET");
        WriteFixtureTextPadded(rgDescriptor, 318, 128, "PUBLISHER");
        WriteFixtureTextPadded(rgDescriptor, 446, 128, "PREPARER");
        WriteFixtureTextPadded(rgDescriptor, 574, 128, "APPLICATION");
        WriteFixtureTextPadded(rgDescriptor, 702, 37, "COPYRIGHT.TXT");
        WriteFixtureTextPadded(rgDescriptor, 739, 37, "ABSTRACT.TXT");
        WriteFixtureTextPadded(rgDescriptor, 776, 37, "BIBLIO.TXT");
        WriteFixtureDecDateTime(rgDescriptor, 813, "1998110408075000");
        WriteFixtureDecDateTime(rgDescriptor, 830, "1998110408075000");
        WriteFixtureDecDateTime(rgDescriptor, 847, "1998110408075000");
        WriteFixtureDecDateTime(rgDescriptor, 864, "1998110408075000");
        rgDescriptor[881] = 1;
        rgDescriptor[882] = 0;
        WriteAt(FIXTURE_PVD_BLOCK, rgDescriptor);

        if (recUse.bJolietDescriptor)
        {
            std::vector<uint8_t> rgJoliet(FIXTURE_BLOCK_BYTES, 0);
            rgJoliet[0] = 2;
            for (size_t i = 0; i < 5; i++)
            {
                rgJoliet[1 + i] = (uint8_t)"CD001"[i];
            }
            rgJoliet[6] = 1;
            rgJoliet[88] = 0x25;
            rgJoliet[89] = 0x2F;
            rgJoliet[90] = recUse.byJolietEscapeLevelByte;
            rgJoliet[91] = 0x00;
            WriteFixtureTextPadded(rgJoliet, 40, 32, "JOLIET TREE");
            WriteAt(FIXTURE_JOLIET_BLOCK, rgJoliet);
        }

        std::vector<uint8_t> rgTerminator(FIXTURE_BLOCK_BYTES, 0);
        rgTerminator[0] = 0xFF;
        for (size_t i = 0; i < 5; i++)
        {
            rgTerminator[1 + i] = (uint8_t)"CD001"[i];
        }
        rgTerminator[6] = 1;
        WriteAt(dwTerminatorBlock, rgTerminator);

        if (precLayoutOut != nullptr)
        {
            for (size_t i = 0; i < rgDirectories.size(); i++)
            {
                const FixtureDirectory* pDirectory = rgDirectories[i];
                const std::string strDirectoryKey = FixtureKeyOf(FixtureDirectoryPathOf(*pDirectory));
                precLayoutOut->mapDirectoryLbas[strDirectoryKey] = pDirectory->dwLba;
                precLayoutOut->mapDirectoryExtentBytes[strDirectoryKey]
                    = pDirectory->dwExtentBlocks * FIXTURE_BLOCK_BYTES;
                for (size_t iFile = 0; iFile < pDirectory->rgFiles.size(); iFile++)
                {
                    const FixtureFile* pFile = &pDirectory->rgFiles[iFile];
                    const std::string strFileKey = FixtureKeyOf(pFile->strPath);
                    precLayoutOut->mapFileLbas[strFileKey] = mapFileLbas[pFile];
                    precLayoutOut->mapFileSizes[strFileKey] = (uint32_t)pFile->rgContent.size();
                }
            }
        }

        return rgImage;
    }

    std::vector<uint8_t> WrapMode1Sectors(const std::vector<uint8_t>& rgIsoBytes, uint32_t dwHeaderBytes)
    {
        std::vector<uint8_t> rgSectors;
        uint32_t dwBlocks = (uint32_t)(rgIsoBytes.size() / FIXTURE_BLOCK_BYTES);
        for (uint32_t iBlock = 0; iBlock < dwBlocks; iBlock++)
        {
            for (size_t i = 0; i < 12; i++)
            {
                rgSectors.push_back((i == 11) ? 0x01 : 0x00);
            }
            uint32_t dwAddress = iBlock + 150;
            rgSectors.push_back(dwHeaderBytes == FIXTURE_MODE1_HEADER_BYTES ? 0x01 : 0x02);
            rgSectors.push_back((uint8_t)(dwAddress / 4500));
            rgSectors.push_back((uint8_t)((dwAddress / 75) % 60));
            rgSectors.push_back((uint8_t)(dwAddress % 75));
            if (dwHeaderBytes == FIXTURE_MODE2_FORM1_HEADER_BYTES)
            {
                rgSectors.push_back((uint8_t)(dwAddress / 4500));
                rgSectors.push_back((uint8_t)((dwAddress / 75) % 60));
                rgSectors.push_back((uint8_t)(dwAddress % 75));
                rgSectors.push_back(0);
                rgSectors.push_back(0x14);
                rgSectors.push_back(0);
                rgSectors.push_back(0);
                rgSectors.push_back(0);
            }
            for (size_t i = 0; i < FIXTURE_BLOCK_BYTES; i++)
            {
                rgSectors.push_back(rgIsoBytes[(size_t)iBlock * FIXTURE_BLOCK_BYTES + i]);
            }
            for (size_t i = dwHeaderBytes + FIXTURE_BLOCK_BYTES; i < FIXTURE_MODE1_2352_SECTOR_BYTES; i++)
            {
                rgSectors.push_back(0xFF);
            }
        }
        return rgSectors;
    }

    void FillPatternContinued(std::vector<uint8_t>& rgBytes, size_t cBytes, uint32_t dwSeed)
    {
        uint32_t dwState = dwSeed;
        for (size_t i = 0; i < cBytes; i++)
        {
            dwState = dwState * 1103515245u + 12345u;
            rgBytes.push_back((uint8_t)((dwState >> 16) & 0xFF));
        }
    }

    bool WriteFixtureBytesToPath(const std::wstring& strPath, const uint8_t* pvBytes, size_t cbBytes)
    {
        HANDLE hFile = CreateFileW(strPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
        {
            return false;
        }

        size_t iPosition = 0;
        while (iPosition < cbBytes)
        {
            DWORD dwChunk = (DWORD)((cbBytes - iPosition > 1048576) ? 1048576 : (cbBytes - iPosition));
            DWORD dwWritten = 0;
            if (!WriteFile(hFile, pvBytes + iPosition, dwChunk, &dwWritten, nullptr) || dwWritten == 0)
            {
                CloseHandle(hFile);
                return false;
            }
            iPosition += dwWritten;
        }
        CloseHandle(hFile);
        return true;
    }

    std::string MakeFixtureFilePath(const char* pszName)
    {
        char rgTempPath[MAX_PATH];
        GetTempPathA(MAX_PATH, rgTempPath);
        return std::string(rgTempPath) + "fixture_" + std::to_string(GetCurrentProcessId()) + "_" + pszName;
    }

    void MakeFixtureDirectory(const wchar_t* pszTag, std::wstring& strDirectoryOut)
    {
        wchar_t rgBase[MAX_PATH];
        GetTempPathW(MAX_PATH, rgBase);

        strDirectoryOut.clear();
        for (uint32_t dwAttempt = 0; dwAttempt < 1024; dwAttempt++)
        {
            std::wstring strCandidate = std::wstring(rgBase) + L"iso9660_" + pszTag + L"_"
                + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(GetTickCount())
                + L"_" + std::to_wstring(dwAttempt);
            if (CreateDirectoryW(strCandidate.c_str(), nullptr) != 0)
            {
                strDirectoryOut = strCandidate;
                return;
            }
        }
    }

    void RemoveFixtureDirectory(std::wstring& strDirectory)
    {
        if (strDirectory.empty())
        {
            return;
        }

        WIN32_FIND_DATAW recFind;
        std::wstring strProbe = strDirectory + L"\\*";
        HANDLE hFind = FindFirstFileW(strProbe.c_str(), &recFind);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (wcscmp(recFind.cFileName, L".") == 0 || wcscmp(recFind.cFileName, L"..") == 0)
                {
                    continue;
                }
                DeleteFileW((strDirectory + L"\\" + recFind.cFileName).c_str());
            } while (FindNextFileW(hFind, &recFind));
            FindClose(hFind);
        }
        RemoveDirectoryW(strDirectory.c_str());
        strDirectory.clear();
    }

    FixtureFile MakeFixtureFile(const char* pszPath, const char* pszContent, const char* pszRecordedName)
    {
        FixtureFile recFile;
        recFile.strPath = pszPath;
        recFile.rgContent.assign(pszContent, pszContent + strlen(pszContent));
        recFile.strRecordedName = pszRecordedName;
        return recFile;
    }

    FixtureSpec MakeFixtureSpec(const char* pszVolumeIdentifier)
    {
        FixtureSpec recSpec;
        recSpec.strVolumeIdentifier = pszVolumeIdentifier;
        recSpec.dwVolumeSpaceSizeClaim = 0;
        recSpec.bJolietDescriptor = false;
        recSpec.byJolietEscapeLevelByte = 0x45;
        recSpec.bRockRidgeSignature = false;
        return recSpec;
    }

    std::vector<FixtureFile> MakeNestedFixtureFiles()
    {
        std::vector<FixtureFile> rgFiles;
        rgFiles.push_back(MakeFixtureFile("ALL.TXT", "ALL ON DISK ONE\n", ""));
        rgFiles.push_back(MakeFixtureFile("D1.TXT", "DISK ONE ONLY\n", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\NESTED.BIN", "nested payload bytes", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\SUB\\DEEP.DAT", "deep payload bytes", ""));
        return rgFiles;
    }
}
