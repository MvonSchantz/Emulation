#pragma once

#include <wchar.h>

#define ISO9660_NO_DRIVES 0x00000000
#define ISO9660_ALL_DRIVES 0xFFFFFFFF
#define ISO9660_DRIVE_1 0x000001
#define ISO9660_DRIVE_2 0x000002
#define ISO9660_DRIVE_3 0x000004
#define ISO9660_DRIVE_4 0x000008
#define ISO9660_DRIVE_5 0x000010
#define ISO9660_DRIVE_6 0x000020
#define ISO9660_DRIVE_7 0x000040
#define ISO9660_DRIVE_8 0x000080

#define ISO9660_NO_TRACK 0xFFFFFFFFu

#ifdef __cplusplus
extern "C" {
#endif

void Iso9660_Initialize();
void Iso9660_Shutdown();
unsigned int Iso9660_RegisterImage(const wchar_t* imagePath, const char* driveLetter);

void Iso9660_InsertDiscs(unsigned int driveMask);
unsigned int Iso9660_GetInsertedDiscs();
unsigned int Iso9660_GetRegisteredDrives();
unsigned int Iso9660_GetDrivesBoundToLetter(const char* pszDriveLetter);
int Iso9660_IsDriveRegistered(const char* pszDriveLetter);
int Iso9660_IsPathPresent(const char* pszPath);

typedef struct ISO9660_VOLUME_INFORMATION
{
    unsigned int TrackNumber;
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
    int bJolietPresent;
    int bRockRidgePresent;
} ISO9660_VOLUME_INFORMATION;

typedef struct ISO9660_FILE ISO9660_FILE;

#define ISO9660_SEEK_SET 0
#define ISO9660_SEEK_CUR 1
#define ISO9660_SEEK_END 2
#define ISO9660_EOF (-1)

ISO9660_FILE* Iso9660_fopen(const char* pszPath, const char* pszMode);
int Iso9660_fclose(ISO9660_FILE* file);
size_t Iso9660_fread(void* pvDestination, size_t sizeOfEntry, size_t numberOfEntries, ISO9660_FILE* file);
int Iso9660_fseek(ISO9660_FILE* file, long lOffset, int iOrigin);
long Iso9660_ftell(ISO9660_FILE* file);
void Iso9660_rewind(ISO9660_FILE* file);
int Iso9660_fgetc(ISO9660_FILE* file);
int Iso9660_ungetc(int iCharacter, ISO9660_FILE* file);
char* Iso9660_fgets(char* pszLine, int iMaxCharacters, ISO9660_FILE* file);
int Iso9660_feof(ISO9660_FILE* file);
int Iso9660_ferror(ISO9660_FILE* file);
void Iso9660_clearerr(ISO9660_FILE* file);

#define ISO9660_MAX_NAME_BYTES 256

typedef struct ISO9660_RECORDING_TIME
{
    unsigned int Year;
    unsigned int Month;
    unsigned int Day;
    unsigned int Hour;
    unsigned int Minute;
    unsigned int Second;
    int bCarriesGmtOffset;
    int iGmtOffsetInQuartersOfAnHour;
} ISO9660_RECORDING_TIME;

typedef struct ISO9660_FILE_INFORMATION
{
    unsigned long long ullSizeOfFile;
    unsigned int dwStartBlock;
    unsigned int dwTrackNumber;
    unsigned int dwVersionOfIdentifier;
    int bIsDirectory;
    int bIsMultiExtent;
    int bIsInterleaved;
    ISO9660_RECORDING_TIME recRecordingTime;
} ISO9660_FILE_INFORMATION;

typedef struct ISO9660_FILE_FIND_DATA
{
    char pszIdentifier[ISO9660_MAX_NAME_BYTES];
    char pszName[ISO9660_MAX_NAME_BYTES];
    char pszExtension[ISO9660_MAX_NAME_BYTES];
    unsigned int dwVersionOfIdentifier;
    unsigned long long ullSizeOfFile;
    unsigned int dwStartBlock;
    unsigned int dwTrackNumber;
    int bIsDirectory;
    int bIsMultiExtent;
    ISO9660_RECORDING_TIME recRecordingTime;
} ISO9660_FILE_FIND_DATA;

int Iso9660_GetFileInformation(const char* pszPath, ISO9660_FILE_INFORMATION* recFileInformationOut);
size_t Iso9660_ReadWholeFile(const char* pszPath, void* pvDestination, size_t cDestinationBytes);
const unsigned char* Iso9660_GetFilePointer(const char* pszPath, unsigned long long* pullSizeOut);

typedef struct ISO9660_FIND ISO9660_FIND;
int Iso9660_FindFirstFile(const char* pszPath, ISO9660_FILE_FIND_DATA* recFindDataOut, ISO9660_FIND** ppFindOut);
int Iso9660_FindNextFile(ISO9660_FIND* pFind, ISO9660_FILE_FIND_DATA* recFindDataOut);
void Iso9660_FindClose(ISO9660_FIND* pFind);

int Iso9660_GetVolumeInformation(unsigned int diskHandle, ISO9660_VOLUME_INFORMATION* recVolumeInformationOut);
unsigned int Iso9660_GetVolumeIdentifier(unsigned int diskHandle, char* pszVolumeIdentifier, unsigned int cBufferBytes);
unsigned int Iso9660_GetNumberOfTracks(unsigned int diskHandle);
unsigned int Iso9660_GetMusicTrackNumber(unsigned int diskHandle, unsigned int musicTrackNumber);
unsigned int Iso9660_GetMusicTrackLength(unsigned int diskHandle, unsigned int absoluteTrackNumber);
unsigned int Iso9660_GetMusicTrackSize(unsigned int diskHandle, unsigned int absoluteTrackNumber);
int Iso9660_ReadMusicTrackData(unsigned int diskHandle, unsigned int absoluteTrackNumber, void* destinationBuffer);
void* Iso9660_GetMusicTrackPointer(unsigned int diskHandle, unsigned int absoluteTrackNumber);
unsigned int Iso9660_GetNumberOfMusicTracks(unsigned int diskHandle);
unsigned int Iso9660_GetMusicTrackStartMs(unsigned int diskHandle, unsigned int absoluteTrackNumber);
void* Iso9660_GetMusicRegionPointer(unsigned int diskHandle);
unsigned int Iso9660_GetMusicRegionSize(unsigned int diskHandle);
unsigned int Iso9660_GetMusicRegionStartMs(unsigned int diskHandle);
unsigned int Iso9660_GetTrackStartMs(unsigned int diskHandle, unsigned int absoluteTrackNumber);

#ifdef __cplusplus
}
#endif
