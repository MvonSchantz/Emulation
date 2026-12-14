#include "pch.h"
#include "Iso9660Internal.h"

#include <cstring>
#include <string>
#include <vector>

namespace Iso9660Internal
{
    namespace
    {
        const unsigned int VOLUME_DESCRIPTORS_START_BLOCK = 16;
        const unsigned int PRIMARY_VOLUME_DESCRIPTOR = 1;
        const unsigned int SUPPLEMENTARY_VOLUME_DESCRIPTOR = 2;
        const unsigned int VOLUME_PARTITION_DESCRIPTOR = 3;
        const unsigned int VOLUME_DESCRIPTOR_SET_TERMINATOR = 255;
        const unsigned int MAXIMUM_SCANNED_DESCRIPTORS = 64;
        const unsigned int DESCRIPTOR_STANDARD_OFFSET = 1;
        const unsigned int DESCRIPTOR_VOLUME_IDENTIFIER_OFFSET = 40;
        const unsigned int DESCRIPTOR_VOLUME_SPACE_SIZE_OFFSET = 80;
        const unsigned int DESCRIPTOR_VOLUME_SEQUENCE_NUMBER_OFFSET = 124;
        const unsigned int DESCRIPTOR_LOGICAL_BLOCK_SIZE_OFFSET = 128;
        const unsigned int DESCRIPTOR_PATH_TABLE_SIZE_OFFSET = 132;
        const unsigned int DESCRIPTOR_PATH_TABLE_L_OFFSET = 140;
        const unsigned int DESCRIPTOR_PATH_TABLE_M_OFFSET = 148;
        const unsigned int DESCRIPTOR_ROOT_RECORD_OFFSET = 156;
        const unsigned int DESCRIPTOR_FILE_STRUCTURE_VERSION_OFFSET = 881;
        const unsigned int JOLIET_ESCAPE_OFFSET = 88;

        const unsigned int RECORD_EXTENDED_ATTRIBUTE_LENGTH_OFFSET = 1;
        const unsigned int RECORD_EXTENT_LOCATION_OFFSET = 2;
        const unsigned int RECORD_DATA_LENGTH_OFFSET = 10;
        const unsigned int RECORD_RECORDING_DATE_OFFSET = 18;
        const unsigned int RECORD_FILE_FLAGS_OFFSET = 25;
        const unsigned int RECORD_FILE_UNIT_SIZE_OFFSET = 26;
        const unsigned int RECORD_GAP_SIZE_OFFSET = 27;
        const unsigned int RECORD_VOLUME_SEQUENCE_NUMBER_OFFSET = 28;
        const unsigned int RECORD_IDENTIFIER_LENGTH_OFFSET = 32;
        const unsigned int RECORD_FIXED_FIELDS_BYTES = 33;

        const unsigned int DIRECTORY_FLAG = 0x02;
        const unsigned int MULTI_EXTENT_FLAG = 0x80;

        bool ReadUnsigned8(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned int& dwValueOut)
        {
            if (iAt >= rgImage.size())
            {
                return false;
            }
            dwValueOut = (unsigned int)rgImage[iAt];
            return true;
        }

        bool ReadLittleEndian16(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned int& dwValueOut)
        {
            if (iAt + 2 > rgImage.size())
            {
                return false;
            }
            dwValueOut = (unsigned int)rgImage[iAt] | ((unsigned int)rgImage[iAt + 1] << 8);
            return true;
        }

        bool ReadLittleEndian32(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned long long& ullValueOut)
        {
            if (iAt + 4 > rgImage.size())
            {
                return false;
            }
            ullValueOut = 0;
            for (int iByte = 0; iByte < 4; iByte++)
            {
                ullValueOut |= (unsigned long long)rgImage[iAt + (size_t)iByte] << (8 * iByte);
            }
            return true;
        }

        bool ReadBigEndian32(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned long long& ullValueOut)
        {
            if (iAt + 4 > rgImage.size())
            {
                return false;
            }
            ullValueOut = 0;
            for (int iByte = 0; iByte < 4; iByte++)
            {
                ullValueOut |= (unsigned long long)rgImage[iAt + (size_t)iByte] << (8 * (3 - iByte));
            }
            return true;
        }

        bool ReadBothEndian16(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned int& dwValueOut,
                              bool& bAgreesOut)
        {
            if (iAt + 4 > rgImage.size())
            {
                return false;
            }
            dwValueOut = (unsigned int)rgImage[iAt] | ((unsigned int)rgImage[iAt + 1] << 8);
            unsigned int dwBigEndian = ((unsigned int)rgImage[iAt + 2] << 8) | (unsigned int)rgImage[iAt + 3];
            bAgreesOut = (dwValueOut == dwBigEndian);
            return true;
        }

        bool ReadBothEndian32(const std::vector<unsigned char>& rgImage, size_t iAt, unsigned long long& ullValueOut,
                              bool& bAgreesOut)
        {
            unsigned long long ullLittleEndian = 0;
            unsigned long long ullBigEndian = 0;
            if (!ReadLittleEndian32(rgImage, iAt, ullLittleEndian) || !ReadBigEndian32(rgImage, iAt + 4, ullBigEndian))
            {
                return false;
            }
            ullValueOut = ullLittleEndian;
            bAgreesOut = (ullLittleEndian == ullBigEndian);
            return true;
        }

        std::string ReadTrimmedField(const std::vector<unsigned char>& rgImage, size_t iAt, size_t cWidth)
        {
            if (iAt + cWidth > rgImage.size())
            {
                return std::string();
            }
            std::string strField;
            for (size_t i = 0; i < cWidth; i++)
            {
                strField.push_back((char)rgImage[iAt + i]);
            }
            while (!strField.empty() && (strField.back() == ' ' || strField.back() == '\0'))
            {
                strField.pop_back();
            }
            return strField;
        }

        bool DescriptorCarriesStandard(const std::vector<unsigned char>& rgImage, size_t iDescriptorAt,
                                       unsigned int& byTypeOut)
        {
            if (iDescriptorAt + 7 > rgImage.size())
            {
                return false;
            }
            if (rgImage[iDescriptorAt + DESCRIPTOR_STANDARD_OFFSET] != 'C'
                || rgImage[iDescriptorAt + DESCRIPTOR_STANDARD_OFFSET + 1] != 'D'
                || rgImage[iDescriptorAt + DESCRIPTOR_STANDARD_OFFSET + 2] != '0'
                || rgImage[iDescriptorAt + DESCRIPTOR_STANDARD_OFFSET + 3] != '0'
                || rgImage[iDescriptorAt + DESCRIPTOR_STANDARD_OFFSET + 4] != '1')
            {
                return false;
            }
            byTypeOut = (unsigned int)rgImage[iDescriptorAt];
            return true;
        }

        bool ReadRecordAt(const std::vector<unsigned char>& rgImage, size_t iRecordAt, size_t iAreaEnd,
                          Iso9660DirectoryRecord& recRecordOut)
        {
            unsigned int byRecordLength = 0;
            if (!ReadUnsigned8(rgImage, iRecordAt, byRecordLength))
            {
                return false;
            }
            if (byRecordLength == 0 || byRecordLength > 255 || byRecordLength < RECORD_FIXED_FIELDS_BYTES)
            {
                return false;
            }
            const size_t iRecordEnd = iRecordAt + (size_t)byRecordLength;
            if (iRecordEnd > iAreaEnd || iRecordEnd > rgImage.size())
            {
                return false;
            }

            unsigned int byExtendedAttributeLength = 0;
            if (!ReadUnsigned8(rgImage, iRecordAt + RECORD_EXTENDED_ATTRIBUTE_LENGTH_OFFSET,
                               byExtendedAttributeLength))
            {
                return false;
            }

            unsigned int byIdentifierLength = 0;
            if (!ReadUnsigned8(rgImage, iRecordAt + RECORD_IDENTIFIER_LENGTH_OFFSET, byIdentifierLength))
            {
                return false;
            }
            const size_t cIdentifierAt = iRecordAt + RECORD_FIXED_FIELDS_BYTES;
            if (cIdentifierAt + (size_t)byIdentifierLength > iRecordEnd)
            {
                return false;
            }

            unsigned long long ullExtentLocation = 0;
            unsigned long long ullDataLength = 0;
            bool bExtentAgrees = false;
            bool bLengthAgrees = false;
            if (!ReadBothEndian32(rgImage, iRecordAt + RECORD_EXTENT_LOCATION_OFFSET, ullExtentLocation, bExtentAgrees)
                || !ReadBothEndian32(rgImage, iRecordAt + RECORD_DATA_LENGTH_OFFSET, ullDataLength, bLengthAgrees))
            {
                return false;
            }
            if (ullExtentLocation > 0xFFFFFFFFull || ullDataLength > 0xFFFFFFFFull)
            {
                return false;
            }

            unsigned int byFileFlags = 0;
            unsigned int byFileUnitSize = 0;
            unsigned int byGapSize = 0;
            unsigned int dwVolumeSequenceNumber = 0;
            bool bSequenceAgrees = false;
            if (!ReadUnsigned8(rgImage, iRecordAt + RECORD_FILE_FLAGS_OFFSET, byFileFlags)
                || !ReadUnsigned8(rgImage, iRecordAt + RECORD_FILE_UNIT_SIZE_OFFSET, byFileUnitSize)
                || !ReadUnsigned8(rgImage, iRecordAt + RECORD_GAP_SIZE_OFFSET, byGapSize)
                || !ReadBothEndian16(rgImage, iRecordAt + RECORD_VOLUME_SEQUENCE_NUMBER_OFFSET,
                                     dwVolumeSequenceNumber, bSequenceAgrees))
            {
                return false;
            }

            recRecordOut.RecordLength = byRecordLength;
            recRecordOut.ExtendedAttributeLength = byExtendedAttributeLength;
            recRecordOut.LocationOfExtent = (unsigned int)ullExtentLocation;
            recRecordOut.LengthOfDataFile = (unsigned int)ullDataLength;
            recRecordOut.FileFlags = byFileFlags;
            recRecordOut.VolumeSequenceNumber = dwVolumeSequenceNumber;
            recRecordOut.FileUnitSize = byFileUnitSize;
            recRecordOut.GapSize = byGapSize;
            recRecordOut.Year = 1900u + (iRecordAt + RECORD_RECORDING_DATE_OFFSET < rgImage.size()
                                          ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET] : 0u);
            recRecordOut.Month = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 1 < rgImage.size())
                                          ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 1] : 0u;
            recRecordOut.Day = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 2 < rgImage.size())
                                        ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 2] : 0u;
            recRecordOut.Hour = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 3 < rgImage.size())
                                         ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 3] : 0u;
            recRecordOut.Minute = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 4 < rgImage.size())
                                           ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 4] : 0u;
            recRecordOut.Second = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 5 < rgImage.size())
                                           ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 5] : 0u;
            recRecordOut.GmtOffset = (iRecordAt + RECORD_RECORDING_DATE_OFFSET + 6 < rgImage.size())
                                              ? (unsigned int)rgImage[iRecordAt + RECORD_RECORDING_DATE_OFFSET + 6] : 0u;
            recRecordOut.bDirectory = (byFileFlags & DIRECTORY_FLAG) != 0;
            recRecordOut.bMultiExtent = (byFileFlags & MULTI_EXTENT_FLAG) != 0;
            recRecordOut.strIdentifier.clear();
            for (size_t i = 0; i < (size_t)byIdentifierLength; i++)
            {
                recRecordOut.strIdentifier.push_back((char)rgImage[cIdentifierAt + i]);
            }
            return true;
        }

        bool EscapeFieldCarriesUcs2Escape(const std::vector<unsigned char>& rgImage, size_t iEscapeAt)
        {
            if (iEscapeAt + 3 > rgImage.size())
            {
                return false;
            }
            return rgImage[iEscapeAt] == 0x25 && rgImage[iEscapeAt + 1] == 0x2F
                   && (rgImage[iEscapeAt + 2] == 0x40 || rgImage[iEscapeAt + 2] == 0x43
                       || rgImage[iEscapeAt + 2] == 0x45);
        }

        bool AreaCarriesSuspSignature(const std::vector<unsigned char>& rgImage, size_t iAreaAt, size_t cAreaBytes)
        {
            const size_t iScanEnd = iAreaAt + cAreaBytes;
            if (iScanEnd > rgImage.size())
            {
                return false;
            }
            for (size_t i = iAreaAt; i + 5 < iScanEnd; i++)
            {
                if (rgImage[i] == 'S' && rgImage[i + 1] == 'P' && rgImage[i + 2] == 0x08
                    && rgImage[i + 4] == 0xBE && rgImage[i + 5] == 0xFF)
                {
                    return true;
                }
            }
            return false;
        }

        bool ParseVolumeOfTrack(const std::vector<unsigned char>& rgImage, const Iso9660Track& recTrack,
                                Iso9660Volume& recVolumeOut)
        {
            if (recTrack.PayloadSectorSize == 0)
            {
                return false;
            }
            if (recTrack.ByteOffset + recTrack.ByteSize > rgImage.size())
            {
                return false;
            }

            const unsigned long long ullAreaStart = recTrack.ByteOffset;
            const unsigned long long ullAreaBytes = recTrack.ByteSize;
            const unsigned long long ullAreaBlocks = ullAreaBytes / recTrack.PayloadSectorSize;
            if (ullAreaBlocks <= VOLUME_DESCRIPTORS_START_BLOCK)
            {
                return false;
            }

            const unsigned int rgProbedBlockSizes[] = { recTrack.PayloadSectorSize, 2048 };
            for (size_t iProbe = 0; iProbe < sizeof(rgProbedBlockSizes) / sizeof(rgProbedBlockSizes[0]); iProbe++)
            {
                const unsigned int dwBlockSize = rgProbedBlockSizes[iProbe];
                const unsigned long long ullDescriptorAt = ullAreaStart
                    + (unsigned long long)VOLUME_DESCRIPTORS_START_BLOCK * (unsigned long long)dwBlockSize;
                if (ullDescriptorAt + dwBlockSize > rgImage.size())
                {
                    continue;
                }

                unsigned int byDescriptorType = 0;
                if (!DescriptorCarriesStandard(rgImage, (size_t)ullDescriptorAt, byDescriptorType))
                {
                    continue;
                }
                if (byDescriptorType != PRIMARY_VOLUME_DESCRIPTOR)
                {
                    continue;
                }
                unsigned int byDescriptorVersion = 0;
                if (!ReadUnsigned8(rgImage, (size_t)ullDescriptorAt + 6, byDescriptorVersion)
                    || byDescriptorVersion != 1)
                {
                    continue;
                }

                const size_t iDescriptor = (size_t)ullDescriptorAt;

                unsigned int dwClaimedBlockSize = 0;
                bool bBlockSizeAgrees = false;
                if (!ReadBothEndian16(rgImage, iDescriptor + DESCRIPTOR_LOGICAL_BLOCK_SIZE_OFFSET,
                                      dwClaimedBlockSize, bBlockSizeAgrees)
                    || dwClaimedBlockSize != dwBlockSize)
                {
                    continue;
                }

                unsigned long long ullVolumeSpaceSize = 0;
                bool bSpaceSizeAgrees = false;
                if (!ReadBothEndian32(rgImage, iDescriptor + DESCRIPTOR_VOLUME_SPACE_SIZE_OFFSET,
                                      ullVolumeSpaceSize, bSpaceSizeAgrees))
                {
                    continue;
                }

                unsigned long long ullPathTableSize = 0;
                bool bPathTableSizeAgrees = false;
                ReadBothEndian32(rgImage, iDescriptor + DESCRIPTOR_PATH_TABLE_SIZE_OFFSET,
                                 ullPathTableSize, bPathTableSizeAgrees);
                unsigned long long ullPathTableL = 0;
                ReadLittleEndian32(rgImage, iDescriptor + DESCRIPTOR_PATH_TABLE_L_OFFSET, ullPathTableL);
                unsigned long long ullPathTableM = 0;
                ReadBigEndian32(rgImage, iDescriptor + DESCRIPTOR_PATH_TABLE_M_OFFSET, ullPathTableM);

                unsigned int dwVolumeSequenceNumber = 0;
                bool bSequenceAgrees = false;
                ReadBothEndian16(rgImage, iDescriptor + DESCRIPTOR_VOLUME_SEQUENCE_NUMBER_OFFSET,
                                 dwVolumeSequenceNumber, bSequenceAgrees);

                unsigned int byFileStructureVersion = 0;
                ReadUnsigned8(rgImage, iDescriptor + DESCRIPTOR_FILE_STRUCTURE_VERSION_OFFSET,
                              byFileStructureVersion);

                Iso9660DirectoryRecord recRootRecord{};
                if (!ReadRecordAt(rgImage, iDescriptor + DESCRIPTOR_ROOT_RECORD_OFFSET,
                                  iDescriptor + dwBlockSize, recRootRecord)
                    || !recRootRecord.bDirectory)
                {
                    continue;
                }
                const unsigned long long ullRootBlocks = ((unsigned long long)recRootRecord.LengthOfDataFile
                                                          + (unsigned long long)dwBlockSize - 1)
                                                         / (unsigned long long)dwBlockSize;
                if ((unsigned long long)recRootRecord.LocationOfExtent + ullRootBlocks > ullAreaBlocks)
                {
                    continue;
                }

                recVolumeOut.DataArea.BlockOffset = ullAreaStart;
                recVolumeOut.DataArea.NumberOfBlocks = ullAreaBlocks;
                recVolumeOut.DataArea.PayloadSectorSize = recTrack.PayloadSectorSize;
                recVolumeOut.LogicalBlockSize = dwBlockSize;
                recVolumeOut.VolumeSpaceSize = (ullVolumeSpaceSize > 0xFFFFFFFFull)
                    ? 0xFFFFFFFFu : (unsigned int)ullVolumeSpaceSize;
                const unsigned int dwTrackBlocks = (ullAreaBlocks > 0xFFFFFFFFull)
                    ? 0xFFFFFFFFu : (unsigned int)ullAreaBlocks;
                recVolumeOut.NumberOfBlocks = (ullVolumeSpaceSize != 0 && ullVolumeSpaceSize < ullAreaBlocks)
                    ? (unsigned int)ullVolumeSpaceSize : dwTrackBlocks;
                recVolumeOut.VolumeSequenceNumber = dwVolumeSequenceNumber;
                recVolumeOut.FileStructureVersion = byFileStructureVersion;
                recVolumeOut.PathTableSize = (ullPathTableSize > 0xFFFFFFFFull)
                    ? 0u : (unsigned int)ullPathTableSize;
                recVolumeOut.PathTableLocationL = (ullPathTableL > 0xFFFFFFFFull)
                    ? 0u : (unsigned int)ullPathTableL;
                recVolumeOut.PathTableLocationM = (ullPathTableM > 0xFFFFFFFFull)
                    ? 0u : (unsigned int)ullPathTableM;
                recVolumeOut.RootDirectoryBlock = recRootRecord.LocationOfExtent;
                recVolumeOut.RootDirectorySize = recRootRecord.LengthOfDataFile;
                recVolumeOut.strVolumeIdentifier = ReadTrimmedField(rgImage,
                    iDescriptor + DESCRIPTOR_VOLUME_IDENTIFIER_OFFSET, 32);
                recVolumeOut.bJolietPresent = false;
                recVolumeOut.bRockRidgePresent = false;

                unsigned long long ullBlock = VOLUME_DESCRIPTORS_START_BLOCK;
                for (unsigned int iDescriptorNumber = 0; iDescriptorNumber < MAXIMUM_SCANNED_DESCRIPTORS;
                     iDescriptorNumber++)
                {
                    const unsigned long long ullScanAt = ullAreaStart + ullBlock * (unsigned long long)dwBlockSize;
                    if (ullScanAt + dwBlockSize > rgImage.size() || ullBlock >= ullAreaBlocks)
                    {
                        break;
                    }
                    unsigned int byScanType = 0;
                    if (!DescriptorCarriesStandard(rgImage, (size_t)ullScanAt, byScanType))
                    {
                        break;
                    }
                    if (byScanType == SUPPLEMENTARY_VOLUME_DESCRIPTOR)
                    {
                        const size_t iEscape = (size_t)ullScanAt + JOLIET_ESCAPE_OFFSET;
                        if (EscapeFieldCarriesUcs2Escape(rgImage, iEscape))
                        {
                            recVolumeOut.bJolietPresent = true;
                        }
                    }
                    if (byScanType == VOLUME_DESCRIPTOR_SET_TERMINATOR
                        || byScanType == VOLUME_PARTITION_DESCRIPTOR)
                    {
                        break;
                    }
                    ullBlock++;
                }

                const unsigned long long ullRootAt = ullAreaStart
                    + (unsigned long long)recRootRecord.LocationOfExtent * (unsigned long long)dwBlockSize;
                const unsigned long long ullRootBytes = (unsigned long long)recRootRecord.LengthOfDataFile;
                if (ullRootAt + ullRootBytes <= rgImage.size() && ullRootBytes > 0)
                {
                    recVolumeOut.bRockRidgePresent = AreaCarriesSuspSignature(rgImage, (size_t)ullRootAt,
                        (ullRootBytes > (unsigned long long)dwBlockSize) ? (size_t)dwBlockSize : (size_t)ullRootBytes);
                }
                return true;
            }
            return false;
        }
    }

    bool ReadIso9660DirectoryRecord(const std::vector<unsigned char>& rgImage, size_t iRecordAt, size_t iAreaEnd,
                                    Iso9660DirectoryRecord& recRecordOut)
    {
        return ReadRecordAt(rgImage, iRecordAt, iAreaEnd, recRecordOut);
    }

    void FillRecordingTime(const Iso9660DirectoryRecord& recRecord, ISO9660_RECORDING_TIME& recTimeOut)
    {
        recTimeOut.Year = recRecord.Year;
        recTimeOut.Month = recRecord.Month;
        recTimeOut.Day = recRecord.Day;
        recTimeOut.Hour = recRecord.Hour;
        recTimeOut.Minute = recRecord.Minute;
        recTimeOut.Second = recRecord.Second;
        recTimeOut.bCarriesGmtOffset = (recRecord.GmtOffset != 0) ? 1 : 0;
        recTimeOut.iGmtOffsetInQuartersOfAnHour = (int)(signed char)recRecord.GmtOffset;
    }

    void SplitIso9660Identifier(const std::string& strIdentifier, Iso9660Identifier& recIdentifierOut)
    {
        std::string strRemainder = strIdentifier;
        while (!strRemainder.empty() && strRemainder.back() == ' ')
        {
            strRemainder.pop_back();
        }

        size_t iVersionSeparator = strRemainder.find(';');
        unsigned int dwVersion = 0;
        if (iVersionSeparator != std::string::npos)
        {
            bool bVersionDigits = false;
            for (size_t i = iVersionSeparator + 1; i < strRemainder.size(); i++)
            {
                if (strRemainder[i] < '0' || strRemainder[i] > '9')
                {
                    dwVersion = 0;
                    bVersionDigits = false;
                    break;
                }
                dwVersion = dwVersion * 10u + (unsigned int)(strRemainder[i] - '0');
                bVersionDigits = true;
            }
            if (!bVersionDigits)
            {
                dwVersion = 0;
            }
            strRemainder.erase(iVersionSeparator);
        }

        size_t iExtensionSeparator = strRemainder.find_last_of('.');
        if (iExtensionSeparator != std::string::npos)
        {
            recIdentifierOut.strExtension = strRemainder.substr(iExtensionSeparator + 1);
            strRemainder.erase(iExtensionSeparator);
        }
        else
        {
            recIdentifierOut.strExtension.clear();
        }
        recIdentifierOut.strName = strRemainder;
        recIdentifierOut.dwVersion = dwVersion;

        for (size_t i = 0; i < recIdentifierOut.strName.size(); i++)
        {
            if (recIdentifierOut.strName[i] >= 'a' && recIdentifierOut.strName[i] <= 'z')
            {
                recIdentifierOut.strName[i] = (char)(recIdentifierOut.strName[i] - ('a' - 'A'));
            }
        }
        for (size_t i = 0; i < recIdentifierOut.strExtension.size(); i++)
        {
            if (recIdentifierOut.strExtension[i] >= 'a' && recIdentifierOut.strExtension[i] <= 'z')
            {
                recIdentifierOut.strExtension[i] = (char)(recIdentifierOut.strExtension[i] - ('a' - 'A'));
            }
        }
    }

    bool GetRecordExtent(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                         const Iso9660DirectoryRecord& recRecord, unsigned long long& ullExtentStartOut,
                         unsigned long long& ullExtentBytesOut)
    {
        const unsigned long long ullBlockSize = (unsigned long long)recVolume.LogicalBlockSize;
        const unsigned long long ullAreaStart = recVolume.DataArea.BlockOffset;
        const unsigned long long ullAreaBytes = (unsigned long long)recVolume.NumberOfBlocks * ullBlockSize;
        if (ullAreaStart + ullAreaBytes > rgImage.size() || ullBlockSize == 0)
        {
            return false;
        }

        const unsigned long long ullExtentStart = ullAreaStart
            + (unsigned long long)recRecord.LocationOfExtent * ullBlockSize;
        if (ullExtentStart >= ullAreaStart + ullAreaBytes)
        {
            return false;
        }

        ullExtentStartOut = ullExtentStart;
        ullExtentBytesOut = (unsigned long long)recRecord.LengthOfDataFile;
        const unsigned long long ullRemainingArea = ullAreaStart + ullAreaBytes - ullExtentStart;
        if (ullExtentBytesOut > ullRemainingArea)
        {
            ullExtentBytesOut = ullRemainingArea;
        }
        return ullExtentBytesOut > 0;
    }

    bool FindRecordForNameInDirectory(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                                      const Iso9660DirectoryRecord& recDirectory, const std::string& strRequestedName,
                                      Iso9660DirectoryRecord& recRecordOut)
    {
        unsigned long long ullExtentStart = 0;
        unsigned long long ullExtentBytes = 0;
        if (!GetRecordExtent(rgImage, recVolume, recDirectory, ullExtentStart, ullExtentBytes))
        {
            return false;
        }

        std::string strRequest = strRequestedName;
        for (size_t i = 0; i < strRequest.size(); i++)
        {
            if (strRequest[i] >= 'a' && strRequest[i] <= 'z')
            {
                strRequest[i] = (char)(strRequest[i] - ('a' - 'A'));
            }
        }
        const bool bRequestIsDot = (strRequest == ".");
        const bool bRequestIsDotDot = (strRequest == "..");

        Iso9660Identifier recRequested{};
        bool bRequestNamesVersion = false;
        if (!bRequestIsDot && !bRequestIsDotDot)
        {
            SplitIso9660Identifier(strRequestedName, recRequested);
            bRequestNamesVersion = (strRequestedName.find(';') != std::string::npos);
        }

        const unsigned long long ullBlockSize = (unsigned long long)recVolume.LogicalBlockSize;
        bool bFound = false;
        Iso9660DirectoryRecord recBest{};
        unsigned int dwBestVersion = 0;

        unsigned long long ullWalked = 0;
        while (ullWalked < ullExtentBytes)
        {
            const unsigned long long ullSectorOffset = ullWalked % ullBlockSize;
            unsigned long long ullSectorEnd = ullWalked - ullSectorOffset + ullBlockSize;
            if (ullSectorEnd > ullExtentBytes)
            {
                ullSectorEnd = ullExtentBytes;
            }

            const size_t iRecordAt = (size_t)(ullExtentStart + ullWalked);
            const size_t iSectorEnd = (size_t)(ullExtentStart + ullSectorEnd);
            if (iRecordAt >= rgImage.size())
            {
                break;
            }
            if (rgImage[iRecordAt] == 0)
            {
                ullWalked = ullSectorEnd;
                continue;
            }

            Iso9660DirectoryRecord recRecord{};
            if (!ReadRecordAt(rgImage, iRecordAt, iSectorEnd, recRecord))
            {
                break;
            }

            bool bMatches = false;
            unsigned int dwRecordVersion = 0;
            if (bRequestIsDot || bRequestIsDotDot)
            {
                bMatches = (recRecord.strIdentifier.size() == 1
                            && (unsigned char)recRecord.strIdentifier[0]
                               == (bRequestIsDot ? (unsigned char)0x00 : (unsigned char)0x01));
            }
            else
            {
                Iso9660Identifier recRecordIdentifier{};
                SplitIso9660Identifier(recRecord.strIdentifier, recRecordIdentifier);
                bMatches = (recRecordIdentifier.strName == recRequested.strName
                            && recRecordIdentifier.strExtension == recRequested.strExtension
                            && (!bRequestNamesVersion
                                || recRecordIdentifier.dwVersion == recRequested.dwVersion));
                dwRecordVersion = recRecordIdentifier.dwVersion;
            }

            if (bMatches)
            {
                if (!bFound || dwRecordVersion > dwBestVersion)
                {
                    recBest = recRecord;
                    dwBestVersion = dwRecordVersion;
                    bFound = true;
                }
            }

            ullWalked += (unsigned long long)recRecord.RecordLength;
        }

        if (!bFound)
        {
            return false;
        }
        recRecordOut = recBest;
        return true;
    }

    std::string JoinIso9660Identifier(const Iso9660Identifier& recIdentifier)
    {
        std::string strName = recIdentifier.strName;
        if (!recIdentifier.strExtension.empty())
        {
            strName += ".";
            strName += recIdentifier.strExtension;
        }
        return strName;
    }

    namespace
    {
        bool MatchesNamePattern(const std::string& strText, const std::string& strPattern)
        {
            size_t iText = 0;
            size_t iPattern = 0;
            size_t iLastStar = std::string::npos;
            size_t iTextAfterLastStar = 0;
            while (iText < strText.size())
            {
                if (iPattern < strPattern.size()
                    && (strPattern[iPattern] == '?' || strPattern[iPattern] == strText[iText]))
                {
                    iText++;
                    iPattern++;
                    continue;
                }
                if (iPattern < strPattern.size() && strPattern[iPattern] == '*')
                {
                    iLastStar = iPattern;
                    iTextAfterLastStar = iText;
                    iPattern++;
                    continue;
                }
                if (iLastStar == std::string::npos)
                {
                    return false;
                }
                iPattern = iLastStar + 1;
                iTextAfterLastStar++;
                iText = iTextAfterLastStar;
            }

            while (iPattern < strPattern.size() && strPattern[iPattern] == '*')
            {
                iPattern++;
            }
            return iPattern == strPattern.size();
        }
    }

    bool IdentifierMatchesPattern(const std::string& strIdentifier, const std::string& strPattern)
    {
        Iso9660Identifier recRecord{};
        Iso9660Identifier recPattern{};
        SplitIso9660Identifier(strIdentifier, recRecord);
        SplitIso9660Identifier(strPattern, recPattern);
        if (strPattern.find(';') != std::string::npos && recPattern.dwVersion != recRecord.dwVersion)
        {
            return false;
        }

        return MatchesNamePattern(JoinIso9660Identifier(recRecord), JoinIso9660Identifier(recPattern));
    }

    bool FindRecordMatchingPatternFrom(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                                       const Iso9660DirectoryRecord& recDirectory, const std::string& strPattern,
                                       unsigned long long& ullWalkedInOut, Iso9660DirectoryRecord& recRecordOut)
    {
        unsigned long long ullExtentStart = 0;
        unsigned long long ullExtentBytes = 0;
        if (!GetRecordExtent(rgImage, recVolume, recDirectory, ullExtentStart, ullExtentBytes))
        {
            return false;
        }

        const unsigned long long ullBlockSize = (unsigned long long)recVolume.LogicalBlockSize;
        while (ullWalkedInOut < ullExtentBytes)
        {
            const unsigned long long ullSectorOffset = ullWalkedInOut % ullBlockSize;
            unsigned long long ullSectorEnd = ullWalkedInOut - ullSectorOffset + ullBlockSize;
            if (ullSectorEnd > ullExtentBytes)
            {
                ullSectorEnd = ullExtentBytes;
            }

            const size_t iRecordAt = (size_t)(ullExtentStart + ullWalkedInOut);
            const size_t iSectorEnd = (size_t)(ullExtentStart + ullSectorEnd);
            if (iRecordAt >= rgImage.size())
            {
                return false;
            }
            if (rgImage[iRecordAt] == 0)
            {
                ullWalkedInOut = ullSectorEnd;
                continue;
            }

            Iso9660DirectoryRecord recRecord{};
            if (!ReadRecordAt(rgImage, iRecordAt, iSectorEnd, recRecord))
            {
                return false;
            }
            ullWalkedInOut += (unsigned long long)recRecord.RecordLength;

            const bool bNamesSelfOrParent = (recRecord.strIdentifier.size() == 1
                                             && ((unsigned char)recRecord.strIdentifier[0] == 0x00
                                                 || (unsigned char)recRecord.strIdentifier[0] == 0x01));
            if (bNamesSelfOrParent)
            {
                continue;
            }
            if (!IdentifierMatchesPattern(recRecord.strIdentifier, strPattern))
            {
                continue;
            }

            recRecordOut = recRecord;
            return true;
        }
        return false;
    }

    bool FindPathInVolume(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                          const std::vector<std::string>& rgNames, Iso9660DirectoryRecord& recRecordOut)
    {
        Iso9660DirectoryRecord recCurrent{};
        recCurrent.LocationOfExtent = recVolume.RootDirectoryBlock;
        recCurrent.LengthOfDataFile = recVolume.RootDirectorySize;
        recCurrent.FileFlags = DIRECTORY_FLAG;
        recCurrent.bDirectory = true;
        recCurrent.RecordLength = 0;

        for (size_t iName = 0; iName < rgNames.size(); iName++)
        {
            Iso9660DirectoryRecord recFound{};
            if (!FindRecordForNameInDirectory(rgImage, recVolume, recCurrent, rgNames[iName], recFound))
            {
                return false;
            }
            if (iName + 1 < rgNames.size() && !recFound.bDirectory)
            {
                return false;
            }
            recCurrent = recFound;
        }

        recRecordOut = recCurrent;
        return true;
    }

    bool ParseImageVolumes(const std::vector<unsigned char>& rgImage, Iso9660Image* pImageOut)
    {
        if (pImageOut == nullptr)
        {
            return false;
        }
        pImageOut->rgVolumes.clear();

        for (size_t iTrack = 0; iTrack < pImageOut->rgTracks.size(); iTrack++)
        {
            const Iso9660Track& recTrack = pImageOut->rgTracks[iTrack];
            if (recTrack.IsAudio)
            {
                continue;
            }

            Iso9660Volume recVolume{};
            if (!ParseVolumeOfTrack(rgImage, recTrack, recVolume))
            {
                continue;
            }
            pImageOut->rgVolumes.push_back(recVolume);
        }
        return true;
    }
}
