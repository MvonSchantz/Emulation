#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Iso9660TestFixture
{
    constexpr uint32_t FIXTURE_BLOCK_BYTES = 2048;
    constexpr uint32_t FIXTURE_PVD_BLOCK = 16;
    constexpr uint32_t FIXTURE_JOLIET_BLOCK = 17;
    constexpr uint32_t FIXTURE_TERMINATOR_BLOCK = 17;
    constexpr uint32_t FIXTURE_PATH_L_BLOCK = 20;
    constexpr uint32_t FIXTURE_PATH_M_BLOCK = 22;
    constexpr uint32_t FIXTURE_ROOT_BLOCK = 24;
    constexpr uint32_t FIXTURE_RECORD_HEADER_BYTES = 33;
    constexpr uint32_t FIXTURE_MODE1_HEADER_BYTES = 16;
    constexpr uint32_t FIXTURE_MODE2_FORM1_HEADER_BYTES = 24;
    constexpr uint32_t FIXTURE_MODE1_2352_SECTOR_BYTES = 2352;
    constexpr uint32_t FIXTURE_MODE2_2336_SECTOR_BYTES = 2336;

    struct FixtureFile
    {
        std::string strPath;
        std::vector<uint8_t> rgContent;
        std::string strRecordedName;
        uint8_t byFileFlags = 0;
        uint8_t byGmtOffset = 0;
        uint8_t byFileUnitSize = 0;
        uint8_t byGapSize = 0;
    };

    struct FixtureSpec
    {
        std::string strVolumeIdentifier;
        uint32_t dwVolumeSpaceSizeClaim;
        bool bJolietDescriptor;
        uint8_t byJolietEscapeLevelByte;  // 0x40, 0x43, 0x45
        bool bRockRidgeSignature;
    };

    struct FixtureDirectory
    {
        std::string strName;
        std::vector<FixtureDirectory> rgChildren;
        std::vector<FixtureFile> rgFiles;
        FixtureDirectory* pParent;
        uint32_t dwLba;
        uint32_t dwExtentBlocks;
        uint32_t dwRecordBytes;
        uint32_t dwPathTableIndex;
        uint32_t dwDepth;
    };

    std::string ToUpperAsciiFixture(const std::string& strSource);

    std::vector<std::string> SplitFixturePath(const std::string& strPath);

    std::string RecordedNameOf(const FixtureFile& recFile);

    uint32_t FixtureRecordLength(const std::string& strIdentifier, bool bSpEntry);

    void InsertFixtureFile(FixtureDirectory& rRoot, const FixtureFile& recFile);

    void SortFixtureTree(FixtureDirectory& rDirectory);

    uint32_t CountFixtureStreamBytesWithSectorPadding(const std::vector<uint32_t>& rgRecordBytes);

    uint32_t MeasureFixtureDirectory(FixtureDirectory& rDirectory, bool bRootDirectory, bool bSpEntry);

    void CollectFixtureDirectories(FixtureDirectory& rDirectory, std::vector<FixtureDirectory*>& rgOut);

    void WriteFixtureBothEndian32(std::vector<uint8_t>& rImage, size_t iAt, uint32_t dwValue);

    void WriteFixtureBothEndian16(std::vector<uint8_t>& rImage, size_t iAt, uint32_t dwValue);

    void WriteFixtureTextPadded(std::vector<uint8_t>& rImage, size_t iAt, size_t cWidth, const std::string& strText);

    void WriteFixtureRecordingDate(std::vector<uint8_t>& rImage, size_t iAt, int iYear, int iMonth,
                                   int iDay, int iHour, int iMinute, int iSecond, uint8_t byGmtOffset = 0);

    void AppendFixtureRecord(std::vector<uint8_t>& rStream, const std::string& strIdentifier,
                             uint32_t dwLba, uint32_t dwSize, bool bDirectory, bool bSpEntry,
                             uint8_t byFileFlags = 0, uint8_t byGmtOffset = 0,
                             uint8_t byFileUnitSize = 0, uint8_t byGapSize = 0);

    void AppendFixturePathRecord(std::vector<uint8_t>& rStream, const std::string& strName, uint32_t dwLba,
                                 uint32_t dwParentIndex, bool bLittleEndian);

    void WriteFixtureDecDateTime(std::vector<uint8_t>& rImage, size_t iAt, const std::string& strDigits);

    struct FixtureLayout
    {
        std::map<std::string, uint32_t> mapFileLbas;
        std::map<std::string, uint32_t> mapFileSizes;
        std::map<std::string, uint32_t> mapDirectoryLbas;
        std::map<std::string, uint32_t> mapDirectoryExtentBytes;
    };

    std::string FixtureKeyOf(const std::string& strPath);

    std::string FixtureDirectoryPathOf(const FixtureDirectory& rDirectory);

    std::vector<uint8_t> BuildIsoImage(const std::vector<FixtureFile>& rgFiles, const FixtureSpec& recSpec,
                                       FixtureLayout* precLayoutOut = nullptr);

    std::vector<uint8_t> WrapMode1Sectors(const std::vector<uint8_t>& rgIsoBytes, uint32_t dwHeaderBytes);

    void FillPatternContinued(std::vector<uint8_t>& rgBytes, size_t cBytes, uint32_t dwSeed);

    bool WriteFixtureBytesToPath(const std::wstring& strPath, const uint8_t* pvBytes, size_t cbBytes);

    std::string MakeFixtureFilePath(const char* pszName);

    void MakeFixtureDirectory(const wchar_t* pszTag, std::wstring& strDirectoryOut);

    void RemoveFixtureDirectory(std::wstring& strDirectory);

    FixtureFile MakeFixtureFile(const char* pszPath, const char* pszContent, const char* pszRecordedName);

    FixtureSpec MakeFixtureSpec(const char* pszVolumeIdentifier);

    std::vector<FixtureFile> MakeNestedFixtureFiles();
}
