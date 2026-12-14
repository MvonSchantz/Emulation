#pragma once


#include <string>
#include <vector>

#include "Iso9660Emulation.h"

namespace Iso9660Internal
{
    struct Iso9660TrackPayload
    {
        unsigned int SectorSize;
        unsigned int PayloadOffset;
        unsigned int PayloadSize;
    };

    struct Iso9660Track
    {
        std::string strMode;
        unsigned int TrackNumber;
        unsigned int SectorSize;
        unsigned int PayloadSectorSize;
        bool IsAudio;
        unsigned long long StartFrame;
        bool HasStartFrame;
        unsigned long long SpanSectors;
        unsigned long long ByteOffset;
        unsigned long long ByteSize;
        unsigned int MusicTrackIndex;
    };

    struct Iso9660DirectoryRecord
    {
        unsigned int RecordLength;
        unsigned int ExtendedAttributeLength;
        unsigned int LocationOfExtent;
        unsigned int LengthOfDataFile;
        unsigned int FileFlags;
        unsigned int VolumeSequenceNumber;
        unsigned int FileUnitSize;
        unsigned int GapSize;
        unsigned int Year;
        unsigned int Month;
        unsigned int Day;
        unsigned int Hour;
        unsigned int Minute;
        unsigned int Second;
        unsigned int GmtOffset;
        std::string strIdentifier;
        bool bDirectory;
        bool bMultiExtent;
    };

    struct Iso9660DataArea
    {
        unsigned long long BlockOffset;
        unsigned long long NumberOfBlocks;
        unsigned int PayloadSectorSize;
    };

    struct Iso9660Volume
    {
        Iso9660DataArea DataArea;
        unsigned int LogicalBlockSize;
        unsigned int NumberOfBlocks;
        unsigned int VolumeSpaceSize;
        unsigned int VolumeSequenceNumber;
        unsigned int FileStructureVersion;
        unsigned int PathTableSize;
        unsigned int PathTableLocationL;
        unsigned int PathTableLocationM;
        unsigned int RootDirectoryBlock;
        unsigned int RootDirectorySize;
        std::string strVolumeIdentifier;
        bool bJolietPresent;
        bool bRockRidgePresent;
    };

    struct Iso9660Image
    {
        unsigned int DiskHandle;
        std::wstring strImagePath;
        std::string strDriveLetter;
        std::vector<unsigned char> rgImage;
        std::vector<Iso9660Track> rgTracks;
        std::vector<Iso9660Volume> rgVolumes;
        unsigned int MusicTrackCount;
    };

    struct Iso9660FileHandle
    {
        Iso9660Image* pImage;
        const unsigned char* pvData;
        unsigned long long ullSize;
        unsigned long long ullPosition;
        bool bTextMode;
        bool bClosed;
        bool bEndOfFileSync;
        bool bError;
        bool bHasPushedCharacter;
        unsigned int dwPushedCharacter;
        bool bPushedCharacterCameFromPair;
        unsigned long long ullLastReadConsumedBytes;
        bool bLastReadConsumedPair;
    };

    struct Iso9660Find
    {
        Iso9660Image* pImage;
        Iso9660Volume* pVolume;
        Iso9660DirectoryRecord recDirectory;
        std::string strPattern;
        unsigned long long ullWalked;
        bool bClosed;
    };

    struct Iso9660State
    {
        std::vector<Iso9660Image*> rgImages;
        unsigned int NextDiskHandle;
        unsigned int InsertedDriveMask;
        std::vector<Iso9660FileHandle*> rgOpenFiles;
        std::vector<Iso9660Find*> rgOpenFinds;
    };

    Iso9660State& GetIso9660State();

    bool FindTrackPayload(const std::string& strMode, Iso9660TrackPayload& recPayloadOut);

    bool CompactDataTrackPayloads(std::vector<unsigned char>& rgImageOut, std::vector<Iso9660Track>& rgTracksOut);

    bool ParseImageVolumes(const std::vector<unsigned char>& rgImage, Iso9660Image* pImageOut);

    bool ReadIso9660DirectoryRecord(const std::vector<unsigned char>& rgImage, size_t iRecordAt, size_t iAreaEnd,
                                    Iso9660DirectoryRecord& recRecordOut);

    struct Iso9660Identifier
    {
        std::string strName;
        std::string strExtension;
        unsigned int dwVersion;
    };

    void SplitIso9660Identifier(const std::string& strIdentifier, Iso9660Identifier& recIdentifierOut);

    std::string JoinIso9660Identifier(const Iso9660Identifier& recIdentifier);

    bool FindRecordForNameInDirectory(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                                      const Iso9660DirectoryRecord& recDirectory, const std::string& strRequestedName,
                                      Iso9660DirectoryRecord& recRecordOut);

    bool FindPathInVolume(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                          const std::vector<std::string>& rgNames, Iso9660DirectoryRecord& recRecordOut);

    bool GetRecordExtent(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                         const Iso9660DirectoryRecord& recRecord, unsigned long long& ullExtentStartOut,
                         unsigned long long& ullExtentBytesOut);

    bool FindVolumeDataTrack(const Iso9660Image& recImage, const Iso9660Volume& recVolume,
                             Iso9660Track& recTrackOut);

    unsigned int GetVolumeTrackNumber(const Iso9660Image& recImage, const Iso9660Volume& recVolume);

    void FillRecordingTime(const Iso9660DirectoryRecord& recRecord, ISO9660_RECORDING_TIME& recTimeOut);

    bool IdentifierMatchesPattern(const std::string& strIdentifier, const std::string& strPattern);

    bool FindRecordMatchingPatternFrom(const std::vector<unsigned char>& rgImage, const Iso9660Volume& recVolume,
                                       const Iso9660DirectoryRecord& recDirectory, const std::string& strPattern,
                                       unsigned long long& ullWalkedInOut, Iso9660DirectoryRecord& recRecordOut);

    bool CanonicalizeRequestPath(const char* pszPath, std::string& strDriveLetterOut,
                                 std::vector<std::string>& rgNamesOut);

    bool LocatePath(const char* pszPath, Iso9660Image** ppImageOut, Iso9660Volume** ppVolumeOut,
                    Iso9660DirectoryRecord& recRecordOut);
}
