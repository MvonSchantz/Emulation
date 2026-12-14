#include "pch.h"
#include "CppUnitTest.h"
#include "Iso9660Emulation.h"
#include "Iso9660TestFixture.h"

#include <windows.h>
#include <cstdio>
#include <set>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <cstdint>
#include <cstring>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace Iso9660TestFixture;

namespace EmulationTest
{
    TEST_CLASS(Iso9660Tests)
    {
    public:

        static constexpr uint32_t SECTOR_2352 = 2352;
        static constexpr uint32_t SECTOR_2336 = 2336;
        static constexpr uint32_t SECTOR_2048 = 2048;
        static constexpr uint32_t SAMPLES_PER_SECTOR = SECTOR_2352 / 2;

        static void FillPattern(std::vector<uint8_t>& rBytes, size_t cBytes, uint32_t dwSeed)
        {
            uint32_t dwState = dwSeed;
            for (size_t i = 0; i < cBytes; i++)
            {
                dwState = dwState * 1103515245u + 12345u;
                rBytes.push_back((uint8_t)((dwState >> 16) & 0xFF));
            }
        }

        static bool WriteBytesToPath(const std::wstring& strPath, const uint8_t* pvBytes, size_t cbBytes)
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

        std::wstring m_strCaseDirectory;

        std::wstring MakeCaseDirectory(const wchar_t* pszTag)
        {
            wchar_t rgBase[MAX_PATH];
            GetTempPathW(MAX_PATH, rgBase);

            std::wstring strDirectory;
            for (uint32_t dwAttempt = 0; dwAttempt < 1024; dwAttempt++)
            {
                strDirectory = std::wstring(rgBase) + L"iso9660_" + pszTag + L"_"
                             + std::to_wstring(GetCurrentProcessId()) + L"_"
                             + std::to_wstring(GetTickCount()) + L"_" + std::to_wstring(dwAttempt);
                if (CreateDirectoryW(strDirectory.c_str(), nullptr) != 0)
                {
                    break;
                }
            }
            m_strCaseDirectory = strDirectory;
            return strDirectory;
        }

        void CleanCaseDirectory()
        {
            if (m_strCaseDirectory.empty())
            {
                return;
            }

            WIN32_FIND_DATAW recFind;
            std::wstring strProbe = m_strCaseDirectory + L"\\*";
            HANDLE hFind = FindFirstFileW(strProbe.c_str(), &recFind);
            if (hFind != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (wcscmp(recFind.cFileName, L".") == 0 || wcscmp(recFind.cFileName, L"..") == 0)
                    {
                        continue;
                    }
                    DeleteFileW((m_strCaseDirectory + L"\\" + recFind.cFileName).c_str());
                } while (FindNextFileW(hFind, &recFind));
                FindClose(hFind);
            }
            RemoveDirectoryW(m_strCaseDirectory.c_str());
            m_strCaseDirectory.clear();
        }

        bool WriteFixture(const std::wstring& strDirectory, const wchar_t* pszBinName, const wchar_t* pszCueName,
                          const std::vector<uint8_t>& rBinBytes, const std::string& strCueText)
        {
            std::wstring strBinPath = strDirectory + L"\\" + pszBinName;
            if (!WriteBytesToPath(strBinPath, rBinBytes.data(), rBinBytes.size()))
            {
                return false;
            }

            std::wstring strCuePath = strDirectory + L"\\" + pszCueName;
            return WriteBytesToPath(strCuePath, (const uint8_t*)strCueText.data(), strCueText.size());
        }

        TEST_METHOD(MixedModes_MusicTracksReadTheRawBytesTheImageStores)
        {
            const uint32_t cDataSectors = 3;
            const uint32_t cFirstAudioSectors = 2;
            const uint32_t cSecondAudioSectors = 1;

            std::vector<uint8_t> rgData;
            std::vector<uint8_t> rgFirstAudio;
            std::vector<uint8_t> rgSecondAudio;
            FillPattern(rgData, (size_t)cDataSectors * SECTOR_2048, 1);
            FillPattern(rgFirstAudio, (size_t)cFirstAudioSectors * SECTOR_2352, 2);
            FillPattern(rgSecondAudio, (size_t)cSecondAudioSectors * SECTOR_2352, 3);

            std::vector<uint8_t> rgBin = rgData;
            rgBin.insert(rgBin.end(), rgFirstAudio.begin(), rgFirstAudio.end());
            rgBin.insert(rgBin.end(), rgSecondAudio.begin(), rgSecondAudio.end());

            std::string strCue = "FILE \"fixture.bin\" BINARY\r\n"
                                 "  TRACK 01 MODE1/2048\r\n"
                                 "    INDEX 01 00:00:00\r\n"
                                 "  TRACK 02 AUDIO\r\n"
                                 "    INDEX 01 00:00:03\r\n"
                                 "  TRACK 03 AUDIO\r\n"
                                 "    INDEX 01 00:00:05\r\n";

            Iso9660_Initialize();

            std::wstring strDirectory = MakeCaseDirectory(L"mixed");
            Assert::IsTrue(WriteFixture(strDirectory, L"fixture.bin", L"fixture.cue", rgBin, strCue),
                           L"The fixture files must be written.");

            unsigned int dwHandle = Iso9660_RegisterImage((strDirectory + L"\\fixture.cue").c_str(), "T:");
            Assert::IsTrue(dwHandle != 0, L"A valid .cue/.bin pair must register.");
            Assert::AreEqual(3u, Iso9660_GetNumberOfTracks(dwHandle), L"Three tracks: one data, two music.");

            Assert::AreEqual(1u, Iso9660_GetMusicTrackNumber(dwHandle, 1), L"The first music track is the second track.");
            Assert::AreEqual(2u, Iso9660_GetMusicTrackNumber(dwHandle, 2));
            Assert::AreEqual(ISO9660_NO_TRACK, Iso9660_GetMusicTrackNumber(dwHandle, 3), L"There is no third music track.");

            Assert::AreEqual((uint32_t)(cFirstAudioSectors * SECTOR_2352), Iso9660_GetMusicTrackSize(dwHandle, 1));
            Assert::AreEqual((uint32_t)(cFirstAudioSectors * SAMPLES_PER_SECTOR), Iso9660_GetMusicTrackLength(dwHandle, 1));
            Assert::AreEqual(Iso9660_GetMusicTrackLength(dwHandle, 1) * 2, Iso9660_GetMusicTrackSize(dwHandle, 1),
                             L"The byte size is twice the sample count.");
            Assert::AreEqual((uint32_t)(cSecondAudioSectors * SECTOR_2352), Iso9660_GetMusicTrackSize(dwHandle, 2));
            Assert::AreEqual((uint32_t)(cSecondAudioSectors * SAMPLES_PER_SECTOR), Iso9660_GetMusicTrackLength(dwHandle, 2));

            void* pvFirst = Iso9660_GetMusicTrackPointer(dwHandle, 1);
            Assert::IsTrue(pvFirst != nullptr);
            Assert::AreEqual(0, memcmp(pvFirst, rgFirstAudio.data(), rgFirstAudio.size()),
                             L"The pointer hands out the audio bytes exactly as the image stores them.");

            void* pvSecond = Iso9660_GetMusicTrackPointer(dwHandle, 2);
            Assert::IsTrue(pvSecond != nullptr);
            Assert::AreEqual(0, memcmp(pvSecond, rgSecondAudio.data(), rgSecondAudio.size()));

            Assert::AreEqual((long long)(rgFirstAudio.size()),
                             (long long)((uint8_t*)pvSecond - (uint8_t*)pvFirst),
                             L"The tracks pack back to back at their mode's sector size.");

            std::vector<uint8_t> rgRead(rgFirstAudio.size(), 0);
            int cbRead = Iso9660_ReadMusicTrackData(dwHandle, 1, rgRead.data());
            Assert::AreEqual((int)rgFirstAudio.size(), cbRead);
            Assert::AreEqual(0, memcmp(rgRead.data(), rgFirstAudio.data(), rgFirstAudio.size()),
                             L"The copy is the raw audio, not a swapped copy.");

            std::vector<uint8_t> rgReadSecond(rgSecondAudio.size(), 0);
            Assert::AreEqual((int)rgSecondAudio.size(), Iso9660_ReadMusicTrackData(dwHandle, 2, rgReadSecond.data()));
            Assert::AreEqual(0, memcmp(rgReadSecond.data(), rgSecondAudio.data(), rgSecondAudio.size()));

            Assert::AreEqual(0u, Iso9660_GetMusicTrackSize(dwHandle, 0), L"A data track answers no music size.");
            Assert::IsTrue(Iso9660_GetMusicTrackPointer(dwHandle, 0) == nullptr);
            Assert::AreEqual(0, Iso9660_ReadMusicTrackData(dwHandle, 0, rgRead.data()));
            Assert::IsTrue(Iso9660_GetMusicTrackPointer(dwHandle, 3) == nullptr, L"No track sits at the index past the last.");
            Assert::AreEqual(0u, Iso9660_GetMusicTrackSize(dwHandle, 3));
            Assert::AreEqual(0, Iso9660_ReadMusicTrackData(dwHandle, 1, nullptr), L"A copy with no destination reads nothing.");

            Iso9660_Shutdown();
            Assert::AreEqual(0u, Iso9660_GetNumberOfTracks(dwHandle), L"A shutdown releases the image.");
            CleanCaseDirectory();
        }

        TEST_METHOD(Mode2336_DataTrackIsLaidOutByItsOwnSectorSize)
        {
            const uint32_t cDataSectors = 2;

            std::vector<uint8_t> rgData;
            std::vector<uint8_t> rgAudio;
            FillPattern(rgData, (size_t)cDataSectors * SECTOR_2336, 4);
            FillPattern(rgAudio, (size_t)1 * SECTOR_2352, 5);

            std::vector<uint8_t> rgBin = rgData;
            rgBin.insert(rgBin.end(), rgAudio.begin(), rgAudio.end());

            std::string strCue = "FILE \"mode2336.bin\" BINARY\r\n"
                                 "  TRACK 01 MODE2/2336\r\n"
                                 "    INDEX 01 00:00:00\r\n"
                                 "  TRACK 02 AUDIO\r\n"
                                 "    INDEX 01 00:00:02\r\n";

            Iso9660_Initialize();

            std::wstring strDirectory = MakeCaseDirectory(L"mode2336");
            Assert::IsTrue(WriteFixture(strDirectory, L"mode2336.bin", L"mode2336.cue", rgBin, strCue));

            unsigned int dwHandle = Iso9660_RegisterImage((strDirectory + L"\\mode2336.cue").c_str(), nullptr);
            Assert::IsTrue(dwHandle != 0, L"A MODE2/2336 sheet with a packed image must register.");
            Assert::AreEqual(2u, Iso9660_GetNumberOfTracks(dwHandle));

            Assert::AreEqual(1u, Iso9660_GetMusicTrackNumber(dwHandle, 1));
            Assert::AreEqual((uint32_t)SECTOR_2352, Iso9660_GetMusicTrackSize(dwHandle, 1));
            Assert::AreEqual((uint32_t)SAMPLES_PER_SECTOR, Iso9660_GetMusicTrackLength(dwHandle, 1));

            void* pvAudio = Iso9660_GetMusicTrackPointer(dwHandle, 1);
            Assert::IsTrue(pvAudio != nullptr);
            Assert::AreEqual(0, memcmp(pvAudio, rgAudio.data(), rgAudio.size()),
                             L"The audio begins after the data track's 2336-byte sectors.");

            Iso9660_Shutdown();
            CleanCaseDirectory();
        }

        TEST_METHOD(RegisterImage_RejectsTheSheetThatDoesNotPackOut)
        {
            std::vector<uint8_t> rgBin;
            FillPattern(rgBin, (size_t)3 * SECTOR_2048, 1);
            FillPattern(rgBin, (size_t)2 * SECTOR_2352, 2);
            FillPattern(rgBin, (size_t)1 * SECTOR_2352, 3);

            std::string strCue = "FILE \"bad.bin\" BINARY\r\n"
                                 "  TRACK 01 MODE1/2048\r\n"
                                 "    INDEX 01 00:00:00\r\n"
                                 "  TRACK 02 AUDIO\r\n"
                                 "    INDEX 01 00:00:04\r\n";

            Iso9660_Initialize();
            std::wstring strDirectory = MakeCaseDirectory(L"badpack");
            Assert::IsTrue(WriteFixture(strDirectory, L"bad.bin", L"bad.cue", rgBin, strCue));

            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\bad.cue").c_str(), nullptr) == 0,
                           L"A sheet whose spans leave a ragged tail must be refused.");
            Iso9660_Shutdown();
            CleanCaseDirectory();
        }

        TEST_METHOD(RegisterImage_RejectsAMissingFile_ANonBinaryFile_ABadTimeAndASplitSheet)
        {
            Iso9660_Initialize();
            std::wstring strDirectory = MakeCaseDirectory(L"refusals");

            std::vector<uint8_t> rgSmall;
            FillPattern(rgSmall, (size_t)1 * SECTOR_2352, 7);

            std::string strMissingBin = "FILE \"absent.bin\" BINARY\r\n"
                                        "  TRACK 01 AUDIO\r\n"
                                        "    INDEX 01 00:00:00\r\n";
            WriteBytesToPath((strDirectory + L"\\missing.cue").c_str(), (const uint8_t*)strMissingBin.data(), strMissingBin.size());
            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\missing.cue").c_str(), nullptr) == 0,
                           L"A sheet naming an absent image must be refused.");

            std::string strWave = "FILE \"audio.wav\" WAVE\r\n"
                                  "  TRACK 01 AUDIO\r\n"
                                  "    INDEX 01 00:00:00\r\n";
            WriteBytesToPath((strDirectory + L"\\wave.cue").c_str(), (const uint8_t*)strWave.data(), strWave.size());
            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\wave.cue").c_str(), nullptr) == 0,
                           L"A WAVE image representation is not supported.");

            std::string strBadTime = "FILE \"packed.bin\" BINARY\r\n"
                                     "  TRACK 01 AUDIO\r\n"
                                     "    INDEX 01 00:60:00\r\n";
            Assert::IsTrue(WriteFixture(strDirectory, L"packed.bin", L"badtime.cue", rgSmall, strBadTime));
            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\badtime.cue").c_str(), nullptr) == 0,
                           L"A time outside the MSF range must be refused.");

            std::string strSplit = "FILE \"first.bin\" BINARY\r\n"
                                   "  TRACK 01 AUDIO\r\n"
                                   "    INDEX 01 00:00:00\r\n"
                                   "FILE \"second.bin\" BINARY\r\n"
                                   "  TRACK 02 AUDIO\r\n"
                                   "    INDEX 01 00:00:01\r\n";
            Assert::IsTrue(WriteFixture(strDirectory, L"first.bin", L"split.cue", rgSmall, strSplit));
            WriteBytesToPath((strDirectory + L"\\second.bin").c_str(), rgSmall.data(), rgSmall.size());
            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\split.cue").c_str(), nullptr) == 0,
                           L"A sheet split across two files must be refused.");

            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\packed.bin").c_str(), nullptr) == 0,
                           L"Only the .iso and the .cue/.ins sheets are read; a bare .bin is not registered.");

            Iso9660_Shutdown();
            CleanCaseDirectory();
        }

        TEST_METHOD(InsSheetRegistersAndNamesTheImageUnderItsOwnName)
        {
            std::vector<FixtureFile> rgFiles = MakeNestedFixtureFiles();
            std::vector<uint8_t> rgImage = BuildIsoImage(rgFiles, MakeFixtureSpec("INSHEET"));

            Iso9660_Initialize();
            std::wstring strDirectory = MakeCaseDirectory(L"inssheet");
            Assert::IsTrue(WriteFixture(strDirectory, L"game.gog", L"game.ins", rgImage,
                                        "REM The release's own comment lines carry no layout weight\r\n"
                                        "FILE \"game.gog\" BINARY\r\n"
                                        "  TRACK 01 MODE1/2048\r\n"
                                        "    INDEX 00 00:00:00\r\n"
                                        "    INDEX 01 00:00:00\r\n"),
                           L"The sheet and the image it names must be written.");

            unsigned int dwHandle = Iso9660_RegisterImage((strDirectory + L"\\game.ins").c_str(), "T:");
            Assert::IsTrue(dwHandle != 0, L"An .ins sheet naming its release's image must register.");
            Assert::AreEqual(1u, Iso9660_GetNumberOfTracks(dwHandle), L"The sheet's one data track is the disc.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0,
                           L"The image the sheet names carries the volume the sheet points at.");
            Assert::AreEqual((uint32_t)(rgImage.size() / FIXTURE_BLOCK_BYTES), recInfo.NumberOfBlocks,
                             L"The volume space is the blocks the named image holds.");

            Assert::IsTrue(WriteFixture(strDirectory, L"game.gog", L"game.txt", rgImage,
                                        "FILE \"game.gog\" BINARY\r\n"
                                        "  TRACK 01 MODE1/2048\r\n"
                                        "    INDEX 01 00:00:00\r\n"),
                           L"The refused sheet's files must be written.");
            Assert::IsTrue(Iso9660_RegisterImage((strDirectory + L"\\game.txt").c_str(), "T:") == 0,
                           L"A .txt sheet is no sheet the library reads.");

            Iso9660_Shutdown();
            CleanCaseDirectory();
        }

        TEST_METHOD(RegionGetters_SpanTheAudioTracksFromTheFirstAudioTrack)
        {
            const uint32_t cFirstAudioSectors = 2;
            const uint32_t cSecondAudioSectors = 1;

            std::vector<uint8_t> rgData;
            std::vector<uint8_t> rgFirstAudio;
            std::vector<uint8_t> rgSecondAudio;
            FillPattern(rgData, (size_t)3 * SECTOR_2048, 1);
            FillPattern(rgFirstAudio, (size_t)cFirstAudioSectors * SECTOR_2352, 2);
            FillPattern(rgSecondAudio, (size_t)cSecondAudioSectors * SECTOR_2352, 3);

            std::vector<uint8_t> rgBin = rgData;
            rgBin.insert(rgBin.end(), rgFirstAudio.begin(), rgFirstAudio.end());
            rgBin.insert(rgBin.end(), rgSecondAudio.begin(), rgSecondAudio.end());

            std::string strCue = "FILE \"region.bin\" BINARY\r\n"
                                 "  TRACK 01 MODE1/2048\r\n"
                                 "    INDEX 01 00:00:00\r\n"
                                 "  TRACK 02 AUDIO\r\n"
                                 "    INDEX 01 00:00:03\r\n"
                                 "  TRACK 03 AUDIO\r\n"
                                 "    INDEX 01 00:00:05\r\n";

            Iso9660_Initialize();
            std::wstring strDirectory = MakeCaseDirectory(L"region");
            Assert::IsTrue(WriteFixture(strDirectory, L"region.bin", L"region.cue", rgBin, strCue));
            unsigned int dwHandle = Iso9660_RegisterImage((strDirectory + L"\\region.cue").c_str(), nullptr);
            Assert::IsTrue(dwHandle != 0);

            Assert::AreEqual(2u, Iso9660_GetNumberOfMusicTracks(dwHandle), L"Two audio tracks on the image.");

            Assert::AreEqual(40u, Iso9660_GetMusicTrackStartMs(dwHandle, 1), L"3 frames at 75 a second is 40 ms.");
            Assert::AreEqual(66u, Iso9660_GetMusicTrackStartMs(dwHandle, 2), L"5 frames at 75 a second is 66 ms.");
            Assert::AreEqual(0u, Iso9660_GetMusicTrackStartMs(dwHandle, 0), L"A data track answers no start.");

            void* pvRegion = Iso9660_GetMusicRegionPointer(dwHandle);
            Assert::IsTrue(pvRegion == Iso9660_GetMusicTrackPointer(dwHandle, 1), L"The region begins at the first audio track.");
            Assert::AreEqual((uint32_t)((cFirstAudioSectors + cSecondAudioSectors) * SECTOR_2352),
                             Iso9660_GetMusicRegionSize(dwHandle), L"The region spans every audio sector.");
            Assert::AreEqual(40u, Iso9660_GetMusicRegionStartMs(dwHandle), L"The region starts where the first audio track does.");

            Assert::AreEqual(0, memcmp(pvRegion, rgFirstAudio.data(), rgFirstAudio.size()));
            Assert::AreEqual(0, memcmp((uint8_t*)pvRegion + rgFirstAudio.size(), rgSecondAudio.data(), rgSecondAudio.size()));

            Iso9660_Shutdown();
            CleanCaseDirectory();
        }

        TEST_METHOD(RegisterImage_HandsPowerOfTwoHandles_InRegistrationOrder)
        {
            Iso9660_Initialize();
            std::wstring strDirectory = MakeCaseDirectory(L"handles");

            std::vector<uint8_t> rgData;
            std::vector<uint8_t> rgAudio;
            FillPattern(rgData, (size_t)1 * SECTOR_2048, 11);
            FillPattern(rgAudio, (size_t)1 * SECTOR_2352, 12);
            std::vector<uint8_t> rgBin = rgData;
            rgBin.insert(rgBin.end(), rgAudio.begin(), rgAudio.end());

            std::string strCueOne = "FILE \"cd1.bin\" BINARY\r\n"
                                    "  TRACK 01 MODE1/2048\r\n"
                                    "    INDEX 01 00:00:00\r\n"
                                    "  TRACK 02 AUDIO\r\n"
                                    "    INDEX 01 00:00:01\r\n";
            std::string strCueTwo = "FILE \"cd2.bin\" BINARY\r\n"
                                    "  TRACK 01 AUDIO\r\n"
                                    "    INDEX 01 00:00:00\r\n";

            Assert::IsTrue(WriteFixture(strDirectory, L"cd1.bin", L"cd1.cue", rgBin, strCueOne));
            Assert::IsTrue(WriteFixture(strDirectory, L"cd2.bin", L"cd2.cue", rgAudio, strCueTwo));

            unsigned int dwFirst = Iso9660_RegisterImage((strDirectory + L"\\cd1.cue").c_str(), nullptr);
            unsigned int dwSecond = Iso9660_RegisterImage((strDirectory + L"\\cd2.cue").c_str(), nullptr);

            Assert::AreEqual(1u, dwFirst, L"The first handle of a fresh library is 1.");
            Assert::AreEqual(2u, dwSecond, L"The next handle doubles the series.");
            Assert::AreEqual(2u, Iso9660_GetNumberOfTracks(dwFirst), L"The first image has its own two tracks.");
            Assert::AreEqual(1u, Iso9660_GetNumberOfTracks(dwSecond), L"The second image has its own one track.");
            Assert::AreEqual(0u, Iso9660_GetNumberOfTracks(0x10), L"A handle no image carries answers no count.");

            Iso9660_Shutdown();
            CleanCaseDirectory();
        }
    };


    TEST_CLASS(Iso9660VolumeTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        unsigned int RegisterFixtureImage(const wchar_t* pszImageName, const std::vector<uint8_t>& rgImage,
                                           const char* pszDriveLetter)
        {
            std::wstring strImagePath = m_strCaseDirectory + L"\\" + pszImageName;
            if (!WriteFixtureBytesToPath(strImagePath, rgImage.data(), rgImage.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), pszDriveLetter);
        }

        unsigned int RegisterFixturePair(const wchar_t* pszSheetName, const wchar_t* pszBinName,
                                         const std::vector<uint8_t>& rgBin, const std::string& strSheet,
                                         const char* pszDriveLetter)
        {
            std::wstring strBinPath = m_strCaseDirectory + L"\\" + pszBinName;
            if (!WriteFixtureBytesToPath(strBinPath, rgBin.data(), rgBin.size()))
            {
                return 0;
            }
            std::wstring strSheetPath = m_strCaseDirectory + L"\\" + pszSheetName;
            if (!WriteFixtureBytesToPath(strSheetPath, (const uint8_t*)strSheet.data(), strSheet.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strSheetPath.c_str(), pszDriveLetter);
        }

        TEST_METHOD(IsoImage_RegistersAndAnswerssTheFieldsOfItsVolumeDescriptor)
        {
            std::vector<FixtureFile> rgFiles = MakeNestedFixtureFiles();
            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("FIXTURE"));
            Assert::IsTrue(rgIso.size() % FIXTURE_BLOCK_BYTES == 0, L"A fixture image is whole blocks.");

            Iso9660_Initialize();
            MakeFixtureDirectory(L"volume", m_strCaseDirectory);

            unsigned int dwHandle = RegisterFixtureImage(L"fixture.iso", rgIso, "S:");
            Assert::IsTrue(dwHandle != 0, L"A .iso image of whole blocks must register.");
            Assert::AreEqual(1u, Iso9660_GetNumberOfTracks(dwHandle),
                             L"A .iso image is one data track of 2048-byte sectors.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0, L"The registered image answers a volume.");
            Assert::AreEqual(1u, recInfo.TrackNumber, L"The volume sits on the image's only data track.");
            Assert::AreEqual(FIXTURE_BLOCK_BYTES, recInfo.LogicalBlockSize);
            Assert::AreEqual((uint32_t)(rgIso.size() / FIXTURE_BLOCK_BYTES), recInfo.NumberOfBlocks,
                             L"The volume space is the blocks the track holds.");
            Assert::AreEqual(recInfo.NumberOfBlocks, recInfo.VolumeSpaceSize,
                             L"A descriptor that claims the true count is not clamped.");
            Assert::AreEqual(1u, recInfo.VolumeSequenceNumber);
            Assert::AreEqual(1u, recInfo.FileStructureVersion);
            Assert::AreEqual(FIXTURE_ROOT_BLOCK, recInfo.RootDirectoryBlock,
                             L"The root directory sits at the block the fixture wrote it at.");
            Assert::AreEqual(FIXTURE_BLOCK_BYTES, recInfo.RootDirectorySize,
                             L"The root directory's extent is the block the fixture wrote it into.");
            Assert::AreEqual(FIXTURE_PATH_L_BLOCK, recInfo.PathTableLocationL);
            Assert::AreEqual(FIXTURE_PATH_M_BLOCK, recInfo.PathTableLocationM);
            Assert::AreEqual(34u, recInfo.PathTableSize, L"The path table carries the bytes the fixture wrote.");
            Assert::AreEqual(0, recInfo.bJolietPresent, L"The fixture's set carries no supplementary descriptor.");
            Assert::AreEqual(0, recInfo.bRockRidgePresent, L"The fixture's root carries no SUSP signature.");

            char rgIdentifier[64];
            unsigned int cchWritten = Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier));
            Assert::AreEqual(8u, cchWritten, L"The identifier is written with its terminator.");
            Assert::AreEqual(std::string("FIXTURE"), std::string(rgIdentifier),
                             L"The volume identifier is the label the descriptor records.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_ClampsAnOverClaimedVolumeSpaceAndRecordsTheClaim)
        {
            FixtureSpec recSpec = MakeFixtureSpec("OVERCLAIM");
            recSpec.dwVolumeSpaceSizeClaim = 900000;
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), recSpec);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"overclaim", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"overclaim.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0, L"An over-claiming descriptor must not fail the registration.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(900000u, recInfo.VolumeSpaceSize, L"The claim is recorded as the descriptor gives it.");
            Assert::IsTrue(recInfo.NumberOfBlocks < recInfo.VolumeSpaceSize,
                           L"The usable block count is clamped to the blocks the track holds.");
            Assert::AreEqual((uint32_t)(rgIso.size() / FIXTURE_BLOCK_BYTES), recInfo.NumberOfBlocks);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_RecordsAJolietDescriptorAndReadsOnlyThePrimaryVolume)
        {
            FixtureSpec recSpec = MakeFixtureSpec("PRIMARY");
            recSpec.bJolietDescriptor = true;
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), recSpec);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"joliet", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"joliet.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0, L"A set carrying a supplementary descriptor must register.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(1, recInfo.bJolietPresent, L"The layer records that the disc carries a Joliet tree.");
            Assert::AreEqual(FIXTURE_ROOT_BLOCK, recInfo.RootDirectoryBlock,
                             L"The volume keeps the primary descriptor's root, not the supplementary one.");

            char rgIdentifier[64];
            Assert::AreEqual(8u, Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier)));
            Assert::AreEqual(std::string("PRIMARY"), std::string(rgIdentifier),
                             L"The primary descriptor answers the identifier.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_RecognizesTheLevelOneJolietEscape)
        {
            FixtureSpec recSpec = MakeFixtureSpec("LEVELONE");
            recSpec.bJolietDescriptor = true;
            recSpec.byJolietEscapeLevelByte = 0x40;
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), recSpec);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"levelone", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"levelone.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0);

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(1, recInfo.bJolietPresent, L"The level 1 escape names a Joliet tree.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_RecordsNoJolietForAnEscapeItDoesNotRecognize)
        {
            FixtureSpec recSpec = MakeFixtureSpec("NOESCAPE");
            recSpec.bJolietDescriptor = true;
            recSpec.byJolietEscapeLevelByte = 0x49;
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), recSpec);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"noescape", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"noescape.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0);

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(0, recInfo.bJolietPresent,
                             L"An escape outside the Joliet specification's is not a Joliet tree.");
            Assert::AreEqual(FIXTURE_ROOT_BLOCK, recInfo.RootDirectoryBlock,
                             L"The primary descriptor's tree still answers.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_RecordsTheRockRidgeSignatureOfASteppedDisc)
        {
            FixtureSpec recSpec = MakeFixtureSpec("STEPPED");
            recSpec.bRockRidgeSignature = true;
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), recSpec);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"rockridge", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"stepped.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0);

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(1, recInfo.bRockRidgePresent, L"The root directory carries the SUSP signature.");
            Assert::AreEqual(FIXTURE_BLOCK_BYTES, recInfo.RootDirectorySize,
                             L"The signature rides inside the root's own record, in its block.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(Mode12352Track_RegistersByItsPayloadAndKeepsItsAudioBytes)
        {
            std::vector<FixtureFile> rgFiles = MakeNestedFixtureFiles();
            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("MODE1COMPACT"));
            uint32_t cDataSectors = (uint32_t)(rgIso.size() / FIXTURE_BLOCK_BYTES);

            std::vector<uint8_t> rgBin = WrapMode1Sectors(rgIso, FIXTURE_MODE1_HEADER_BYTES);
            size_t iAudioStart = rgBin.size();
            FillPatternContinued(rgBin, (size_t)2 * FIXTURE_MODE1_2352_SECTOR_BYTES, 21);

            char rgTime[32];
            _snprintf_s(rgTime, sizeof(rgTime), _TRUNCATE, "    INDEX 01 %02u:%02u:%02u\r\n",
                        (unsigned int)((cDataSectors / 4500) % 60), (unsigned int)((cDataSectors / 75) % 60),
                        (unsigned int)(cDataSectors % 75));
            std::string strSheet = "FILE \"mode1.bin\" BINARY\r\n"
                                   "  TRACK 01 MODE1/2352\r\n"
                                   "    INDEX 01 00:00:00\r\n"
                                   "  TRACK 02 AUDIO\r\n";
            strSheet += rgTime;

            Iso9660_Initialize();
            MakeFixtureDirectory(L"mode1compact", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixturePair(L"mode1.cue", L"mode1.bin", rgBin, strSheet, "T:");
            Assert::IsTrue(dwHandle != 0, L"A mode 1 track of 2352-byte sectors must register.");
            Assert::AreEqual(2u, Iso9660_GetNumberOfTracks(dwHandle), L"The sheet names a data track and a music track.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0,
                           L"The volume is read from the payload the sectors carry.");
            Assert::AreEqual(FIXTURE_ROOT_BLOCK, recInfo.RootDirectoryBlock,
                             L"The payload's blocks are numbered from the start of the data track.");
            Assert::AreEqual(cDataSectors, recInfo.NumberOfBlocks,
                             L"The payload is a block per sector of the mode 1 track.");

            char rgIdentifier[64];
            Assert::AreEqual(13u, Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier)),
                             L"The identifier's length is answered with its terminator.");
            Assert::AreEqual(std::string("MODE1COMPACT"), std::string(rgIdentifier));

            Assert::AreEqual(1u, Iso9660_GetMusicTrackNumber(dwHandle, 1));
            Assert::AreEqual((uint32_t)(2 * FIXTURE_MODE1_2352_SECTOR_BYTES), Iso9660_GetMusicTrackSize(dwHandle, 1));
            void* pvAudio = Iso9660_GetMusicTrackPointer(dwHandle, 1);
            Assert::IsTrue(pvAudio != nullptr);
            Assert::IsTrue(pvAudio == Iso9660_GetMusicRegionPointer(dwHandle), L"The audio region begins at the audio track.");
            Assert::AreEqual(0, memcmp(pvAudio, rgBin.data() + iAudioStart, 2 * FIXTURE_MODE1_2352_SECTOR_BYTES),
                             L"The audio bytes are handed out untouched, after the compacted payload.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(Mode2Form1Track_RegistersByThePayloadBehindItsSubheader)
        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("MODE2FORM1"));
            std::vector<uint8_t> rgBin = WrapMode1Sectors(rgIso, FIXTURE_MODE2_FORM1_HEADER_BYTES);
            Assert::AreEqual((size_t)(rgIso.size() / FIXTURE_BLOCK_BYTES) * FIXTURE_MODE1_2352_SECTOR_BYTES, rgBin.size(),
                             L"Wrapping a block in a mode 1 sector stores it at 2352 bytes.");

            std::string strSheet = "FILE \"mode2.bin\" BINARY\r\n"
                                   "  TRACK 01 MODE2/2352\r\n"
                                   "    INDEX 01 00:00:00\r\n";

            Iso9660_Initialize();
            MakeFixtureDirectory(L"mode2form1", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixturePair(L"mode2.cue", L"mode2.bin", rgBin, strSheet, nullptr);
            Assert::IsTrue(dwHandle != 0, L"A mode 2 form 1 track must register.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0,
                           L"The volume is read from the payload behind the 24-byte header.");
            Assert::AreEqual(FIXTURE_BLOCK_BYTES, recInfo.LogicalBlockSize);
            Assert::AreEqual(FIXTURE_ROOT_BLOCK, recInfo.RootDirectoryBlock);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(Mode22336Track_RegistersCarryingNoVolume)
        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("MODE2336"));
            std::vector<uint8_t> rgBin;
            FillPatternContinued(rgBin, (size_t)(rgIso.size() / FIXTURE_BLOCK_BYTES) * FIXTURE_MODE2_2336_SECTOR_BYTES, 31);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"mode2336", m_strCaseDirectory);
            std::string strSheet = "FILE \"narrow.bin\" BINARY\r\n"
                                   "  TRACK 01 MODE2/2336\r\n"
                                   "    INDEX 01 00:00:00\r\n";
            unsigned int dwHandle = RegisterFixturePair(L"narrow.cue", L"narrow.bin", rgBin, strSheet, nullptr);
            Assert::IsTrue(dwHandle != 0, L"A 2336-byte data track must still register.");
            Assert::AreEqual(1u, Iso9660_GetNumberOfTracks(dwHandle));

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) == 0,
                           L"The layer names no payload for the 2336-byte mode, so the track carries no volume.");
            char rgIdentifier[64];
            Assert::AreEqual(0u, Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier)));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DataTrackThatCarriesNoVolumeDescriptorRegistersAndAnswersNoVolume)
        {
            std::vector<uint8_t> rgBin;
            FillPatternContinued(rgBin, (size_t)4 * FIXTURE_BLOCK_BYTES, 41);
            FillPatternContinued(rgBin, (size_t)1 * FIXTURE_MODE1_2352_SECTOR_BYTES, 42);

            std::string strSheet = "FILE \"noise.bin\" BINARY\r\n"
                                   "  TRACK 01 MODE1/2048\r\n"
                                   "    INDEX 01 00:00:00\r\n"
                                   "  TRACK 02 AUDIO\r\n"
                                   "    INDEX 01 00:00:04\r\n";

            Iso9660_Initialize();
            MakeFixtureDirectory(L"novolume", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixturePair(L"noise.cue", L"noise.bin", rgBin, strSheet, nullptr);
            Assert::IsTrue(dwHandle != 0, L"Registration must not depend on a volume descriptor.");
            Assert::AreEqual(2u, Iso9660_GetNumberOfTracks(dwHandle));
            Assert::AreEqual((uint32_t)FIXTURE_MODE1_2352_SECTOR_BYTES, Iso9660_GetMusicTrackSize(dwHandle, 1),
                             L"The music track reads on.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) == 0);
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, nullptr) == 0, L"No record answers no volume.");
            char rgIdentifier[64];
            Assert::AreEqual(0u, Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier)));
            Assert::AreEqual(0u, Iso9660_GetVolumeIdentifier(dwHandle, nullptr, sizeof(rgIdentifier)));

            Iso9660_Shutdown();
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) == 0, L"A shutdown releases the image's volume.");
            Assert::AreEqual(0u, Iso9660_GetNumberOfTracks(dwHandle));
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(ImageWithNoVolumeDescriptorIdentifierRegistersAndAnswersNoVolume)
        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("SCRUBBED"));
            for (size_t i = 1; i <= 5; i++)
            {
                rgIso[(size_t)FIXTURE_PVD_BLOCK * FIXTURE_BLOCK_BYTES + i] = (uint8_t)' ';
            }

            Iso9660_Initialize();
            MakeFixtureDirectory(L"scrubbed", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixtureImage(L"scrubbed.iso", rgIso, nullptr);
            Assert::IsTrue(dwHandle != 0, L"An image with no descriptor registers as a volume-less disc.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) == 0);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(TwoDataTracksInOneImage_AnswersTheFirstOnesVolume)
        {
            FixtureSpec recFirst = MakeFixtureSpec("FIRST TRACK");
            FixtureSpec recSecond = MakeFixtureSpec("SECOND TRACK");
            std::vector<uint8_t> rgFirst = BuildIsoImage(MakeNestedFixtureFiles(), recFirst);
            std::vector<uint8_t> rgSecond = BuildIsoImage(MakeNestedFixtureFiles(), recSecond);
            uint32_t cFirstSectors = (uint32_t)(rgFirst.size() / FIXTURE_BLOCK_BYTES);

            std::vector<uint8_t> rgBin = rgFirst;
            rgBin.insert(rgBin.end(), rgSecond.begin(), rgSecond.end());

            char rgSheet[512];
            _snprintf_s(rgSheet, sizeof(rgSheet), _TRUNCATE,
                        "FILE \"twotracks.bin\" BINARY\r\n"
                        "  TRACK 01 MODE1/2048\r\n"
                        "    INDEX 01 00:00:00\r\n"
                        "  TRACK 02 MODE1/2048\r\n"
                        "    INDEX 01 %02u:%02u:%02u\r\n",
                        (unsigned int)((cFirstSectors / 4500) % 60), (unsigned int)((cFirstSectors / 75) % 60),
                        (unsigned int)(cFirstSectors % 75));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"twotracks", m_strCaseDirectory);
            unsigned int dwHandle = RegisterFixturePair(L"twotracks.cue", L"twotracks.bin", rgBin, rgSheet, nullptr);
            Assert::IsTrue(dwHandle != 0);
            Assert::AreEqual(2u, Iso9660_GetNumberOfTracks(dwHandle), L"Both data tracks are laid out.");

            ISO9660_VOLUME_INFORMATION recInfo{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recInfo) != 0);
            Assert::AreEqual(1u, recInfo.TrackNumber, L"The queries answer the first data track's volume.");
            char rgIdentifier[64];
            Assert::AreEqual(12u, Iso9660_GetVolumeIdentifier(dwHandle, rgIdentifier, sizeof(rgIdentifier)));
            Assert::AreEqual(std::string("FIRST TRACK"), std::string(rgIdentifier));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(VolumeQuery_AnswersTheImageOfItsHandle)
        {
            std::vector<uint8_t> rgFirst = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("IMAGE ONE"));
            std::vector<uint8_t> rgSecond = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("IMAGE TWO"));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"twoimages", m_strCaseDirectory);
            unsigned int dwFirst = RegisterFixtureImage(L"image1.iso", rgFirst, nullptr);
            Assert::IsTrue(dwFirst == 1);
            char rgIdentifier[64];
            Assert::AreEqual(10u, Iso9660_GetVolumeIdentifier(dwFirst, rgIdentifier, sizeof(rgIdentifier)));
            Assert::AreEqual(std::string("IMAGE ONE"), std::string(rgIdentifier));

            unsigned int dwSecond = RegisterFixtureImage(L"image2.iso", rgSecond, "S:");
            Assert::IsTrue(dwSecond == 2);
            Assert::AreEqual(10u, Iso9660_GetVolumeIdentifier(dwFirst, rgIdentifier, sizeof(rgIdentifier)),
                             L"A second registration does not move the first disc's answers.");
            Assert::AreEqual(std::string("IMAGE ONE"), std::string(rgIdentifier));
            Assert::AreEqual(10u, Iso9660_GetVolumeIdentifier(dwSecond, rgIdentifier, sizeof(rgIdentifier)));
            Assert::AreEqual(std::string("IMAGE TWO"), std::string(rgIdentifier),
                             L"The handle of the second image answers the second image.");

            ISO9660_VOLUME_INFORMATION recFirst{};
            ISO9660_VOLUME_INFORMATION recSecond{};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwFirst, &recFirst) != 0);
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwSecond, &recSecond) != 0);
            Assert::AreEqual((uint32_t)(rgFirst.size() / FIXTURE_BLOCK_BYTES), recFirst.NumberOfBlocks);
            Assert::AreEqual((uint32_t)(rgSecond.size() / FIXTURE_BLOCK_BYTES), recSecond.NumberOfBlocks);

            Iso9660_Shutdown();
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwFirst, &recFirst) == 0, L"A released image answers no volume.");
            Assert::AreEqual(0u, Iso9660_GetVolumeIdentifier(dwSecond, rgIdentifier, sizeof(rgIdentifier)));

            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_WalksADirectoryWhoseRecordsSpanSectors)
        {
            std::vector<FixtureFile> rgFiles;
            for (unsigned int i = 0; i < 100; i++)
            {
                char rgName[32];
                _snprintf_s(rgName, sizeof(rgName), _TRUNCATE, "F%03u.TXT", i);
                rgFiles.push_back(MakeFixtureFile(rgName, "filler", ""));
            }
            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("WIDE"));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"wide", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"wide.iso", rgIso, nullptr) != 0);

            Assert::AreEqual(1, Iso9660_IsPathPresent("F000.TXT"), L"The first record resolves.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("F049.TXT"), L"A record after a sector end resolves.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("F099.TXT"), L"The last record resolves.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("F100.TXT"), L"A name the directory does not record does not resolve.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DriveTable_InsertDiscsReplacesTheInsertedSetAndFileLocationFollowsIt)
        {
            std::vector<FixtureFile> rgFirst;
            rgFirst.push_back(MakeFixtureFile("ALL.TXT", "DISC ONE", ""));
            rgFirst.push_back(MakeFixtureFile("D1.TXT", "only on the first disc", ""));
            std::vector<FixtureFile> rgSecond;
            rgSecond.push_back(MakeFixtureFile("ALL.TXT", "DISC TWO", ""));
            rgSecond.push_back(MakeFixtureFile("D2.TXT", "only on the second disc", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"drivetable", m_strCaseDirectory);
            Assert::AreEqual(1u, RegisterFixtureImage(L"first.iso", BuildIsoImage(rgFirst, MakeFixtureSpec("FIRST")), nullptr),
                             L"The first image takes handle one.");
            Assert::AreEqual(2u, RegisterFixtureImage(L"second.iso", BuildIsoImage(rgSecond, MakeFixtureSpec("SECOND")), nullptr),
                             L"The second image takes handle two.");

            Assert::AreEqual((unsigned int)ISO9660_ALL_DRIVES, Iso9660_GetInsertedDiscs(),
                             L"Initialize marks every drive as having a disc inserted.");
            Assert::AreEqual((unsigned int)(ISO9660_DRIVE_1 | ISO9660_DRIVE_2), Iso9660_GetRegisteredDrives(),
                             L"Both registrations carry a drive.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("D1.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("D2.TXT"));

            Iso9660_InsertDiscs(ISO9660_DRIVE_2);
            Assert::AreEqual((unsigned int)ISO9660_DRIVE_2, Iso9660_GetInsertedDiscs(), L"The insert replaces the inserted set.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("D1.TXT"), L"The drive with no disc carries no path.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("D2.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("ALL.TXT"), L"The disc that is in place carries the shared name.");

            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            Assert::AreEqual((unsigned int)ISO9660_NO_DRIVES, Iso9660_GetInsertedDiscs());
            Assert::AreEqual(0, Iso9660_IsPathPresent("ALL.TXT"), L"With no disc inserted nothing resolves.");
            Assert::AreEqual((unsigned int)(ISO9660_DRIVE_1 | ISO9660_DRIVE_2), Iso9660_GetRegisteredDrives(),
                             L"An eject leaves the registrations in place.");

            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Assert::AreEqual(1, Iso9660_IsPathPresent("D1.TXT"), L"Inserting every drive brings every disc back.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DriveTable_ALetteredRequestResolvesOnTheImagesLetter)
        {
            std::vector<FixtureFile> rgS;
            rgS.push_back(MakeFixtureFile("ALL.TXT", "S DISC", ""));
            rgS.push_back(MakeFixtureFile("SONLY.TXT", "only on the S: disc", ""));
            std::vector<FixtureFile> rgT;
            rgT.push_back(MakeFixtureFile("ALL.TXT", "T DISC", ""));
            rgT.push_back(MakeFixtureFile("TONLY.TXT", "only on the T: disc", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"letters", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"s.iso", BuildIsoImage(rgS, MakeFixtureSpec("SDISC")), "S:") != 0);
            Assert::IsTrue(RegisterFixtureImage(L"t.iso", BuildIsoImage(rgT, MakeFixtureSpec("TDISC")), "T") != 0,
                           L"The binding's colon is optional.");

            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\SONLY.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("T:\\TONLY.TXT"));
            Assert::AreEqual(0, Iso9660_IsPathPresent("T:\\SONLY.TXT"), L"A request names the drive it means.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\TONLY.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("ALL.TXT"), L"A request naming no drive searches every drive.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DriveTable_ALetteredRequestResolvesOnAnUnboundImage)
        {
            std::vector<FixtureFile> rgFiles;
            rgFiles.push_back(MakeFixtureFile("ALL.TXT", "UNBOUND DISC", ""));
            rgFiles.push_back(MakeFixtureFile("DATA\\NESTED.BIN", "nested payload bytes", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"unbound", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"unbound.iso", BuildIsoImage(rgFiles, MakeFixtureSpec("UNBOUND")), nullptr) != 0);

            Assert::AreEqual(1, Iso9660_IsPathPresent("Q:\\ALL.TXT"), L"The letter a request names is not the image's binding.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("Q:\\DATA\\NESTED.BIN"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("Z:\\ALL.TXT"));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        static std::string TextOfOpenedPath(const char* pszPath, size_t cBytes)
        {
            ISO9660_FILE* pFile = Iso9660_fopen(pszPath, "rb");
            if (pFile == nullptr)
            {
                return std::string("<no file>");
            }
            std::vector<char> rgBytes(cBytes + 1, '\0');
            Iso9660_fread(rgBytes.data(), cBytes, 1, pFile);
            Iso9660_fclose(pFile);
            return std::string(rgBytes.data());
        }

        TEST_METHOD(DriveTable_TheWorkedExampleOfTheSpecificationAnswersEveryAnnotatedLine)
        {
            std::vector<FixtureFile> rgDisk1;
            rgDisk1.push_back(MakeFixtureFile("D1.TXT", "only on the first disc", ""));
            rgDisk1.push_back(MakeFixtureFile("ALL.TXT", "DISC ONE ALL", ""));
            std::vector<FixtureFile> rgDisk2;
            rgDisk2.push_back(MakeFixtureFile("D2.TXT", "only on the second disc", ""));
            rgDisk2.push_back(MakeFixtureFile("ALL.TXT", "DISC TWO ALL", ""));
            std::vector<FixtureFile> rgDisk3;
            rgDisk3.push_back(MakeFixtureFile("D3.TXT", "only on the third disc", ""));
            rgDisk3.push_back(MakeFixtureFile("ALL.TXT", "DISC THREE ALL", ""));
            std::vector<FixtureFile> rgDisk4;
            rgDisk4.push_back(MakeFixtureFile("D4.TXT", "only on the fourth disc", ""));
            rgDisk4.push_back(MakeFixtureFile("ALL.TXT", "DISC FOUR ALL", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"example", m_strCaseDirectory);
            Assert::AreEqual(1u, RegisterFixtureImage(L"cdimage.iso", BuildIsoImage(rgDisk1, MakeFixtureSpec("DISK1")), nullptr));
            Assert::AreEqual(2u, RegisterFixtureImage(L"imagefile.iso", BuildIsoImage(rgDisk2, MakeFixtureSpec("DISK2")), "S:"));
            Assert::AreEqual(4u, RegisterFixtureImage(L"cd.iso", BuildIsoImage(rgDisk3, MakeFixtureSpec("DISK3")), "T"));
            Assert::AreEqual(8u, RegisterFixtureImage(L"image.iso", BuildIsoImage(rgDisk4, MakeFixtureSpec("DISK4")), "S:"));

            Assert::AreEqual(1, Iso9660_IsPathPresent("D1.TXT"));
            Assert::AreEqual(std::string("DISC ONE ALL"), TextOfOpenedPath("ALL.TXT", 12),
                             L"A request naming no letter is answered by the first registered disc that carries it.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D2.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D1.TXT"),
                             L"The unbound disc answers a lettered path the bound drives do not carry.");
            Assert::AreEqual(std::string("DISC TWO ALL"), TextOfOpenedPath("S:\\ALL.TXT", 12),
                             L"A lettered request goes to the drive it names first.");
            Assert::AreEqual(std::string("DISC THREE ALL"), TextOfOpenedPath("T:\\ALL.TXT", 14),
                             L"The drive the letter names answers its own copy.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\D3.TXT"),
                             L"S: is bound to the second and the fourth drive, and D3.TXT sits on neither.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D4.TXT"));

            Iso9660_InsertDiscs(ISO9660_DRIVE_1);
            Assert::AreEqual(1, Iso9660_IsPathPresent("D1.TXT"));
            Assert::AreEqual(std::string("DISC ONE ALL"), TextOfOpenedPath("ALL.TXT", 12));
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\D2.TXT"),
                             L"S: is bound to the second and the fourth drive, and only the first is inserted.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\ALL.TXT"));
            Assert::AreEqual(0, Iso9660_IsPathPresent("T:\\ALL.TXT"),
                             L"T: is bound to the third drive, and only the first is inserted.");

            Iso9660_InsertDiscs(ISO9660_DRIVE_2);
            Assert::AreEqual(0, Iso9660_IsPathPresent("D1.TXT"), L"D1.TXT does not sit on the second drive.");
            Assert::AreEqual(std::string("DISC TWO ALL"), TextOfOpenedPath("ALL.TXT", 12));
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D2.TXT"));
            Assert::AreEqual(std::string("DISC TWO ALL"), TextOfOpenedPath("S:\\ALL.TXT", 12));
            Assert::AreEqual(0, Iso9660_IsPathPresent("T:\\ALL.TXT"),
                             L"T: is bound to the third drive, and only the second is inserted.");

            Iso9660_InsertDiscs(ISO9660_DRIVE_2 | ISO9660_DRIVE_3);
            Assert::AreEqual(0, Iso9660_IsPathPresent("D1.TXT"),
                             L"D1.TXT does not sit on the second drive or the third.");
            Assert::AreEqual(std::string("DISC TWO ALL"), TextOfOpenedPath("ALL.TXT", 12));
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D2.TXT"));
            Assert::AreEqual(std::string("DISC TWO ALL"), TextOfOpenedPath("S:\\ALL.TXT", 12));
            Assert::AreEqual(std::string("DISC THREE ALL"), TextOfOpenedPath("T:\\ALL.TXT", 14));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DriveTable_ALetterBoundToAnEmptyDriveFails_BoundImagesAnswerBeforeUnboundOnes)
        {
            std::vector<FixtureFile> rgUnbound;
            rgUnbound.push_back(MakeFixtureFile("ALL.TXT", "UNBOUND ALL", ""));
            rgUnbound.push_back(MakeFixtureFile("D1.TXT", "unbound only", ""));
            std::vector<FixtureFile> rgBound;
            rgBound.push_back(MakeFixtureFile("ALL.TXT", "BOUND ALL", ""));
            rgBound.push_back(MakeFixtureFile("SONLY.TXT", "bound only", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"boundfirst", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"unbound.iso", BuildIsoImage(rgUnbound, MakeFixtureSpec("UNBOUND")), nullptr) != 0);
            Assert::IsTrue(RegisterFixtureImage(L"bound.iso", BuildIsoImage(rgBound, MakeFixtureSpec("BOUND")), "S:") != 0);

            Iso9660_InsertDiscs(ISO9660_DRIVE_1);
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\ALL.TXT"),
                             L"The drive the request's letter names has no disc inserted, so the unbound disc does not answer.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\SONLY.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("ALL.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("T:\\ALL.TXT"),
                             L"A letter no image is bound to falls back to the image bound to no letter.");

            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\ALL.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\D1.TXT"),
                             L"The bound drive answers first, and the unbound image carries the path under the letter.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("T:\\SONLY.TXT"));

            ISO9660_FILE* pFile = Iso9660_fopen("S:\\ALL.TXT", "rb");
            Assert::IsTrue(pFile != nullptr, L"The lettered request goes to the image bound to that letter.");
            char rgBoundText[16] = {};
            Assert::AreEqual((size_t)1, Iso9660_fread(rgBoundText, 9, 1, pFile));
            Assert::AreEqual(std::string("BOUND ALL"), std::string(rgBoundText),
                             L"The bound drive's copy answers, not the unbound disc's.");
            Iso9660_fclose(pFile);

            pFile = Iso9660_fopen("S:\\D1.TXT", "rb");
            Assert::IsTrue(pFile != nullptr);
            char rgUnboundText[16] = {};
            Assert::AreEqual((size_t)1, Iso9660_fread(rgUnboundText, 12, 1, pFile));
            Assert::AreEqual(std::string("unbound only"), std::string(rgUnboundText),
                             L"The unbound image answers a lettered path the bound drives do not carry.");
            Iso9660_fclose(pFile);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(PathWalking_ResolvesTheTreeTheDirectoryRecordsCarry)
        {
            Iso9660_Initialize();
            MakeFixtureDirectory(L"walk", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"walk.iso", BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("WALK")), nullptr) != 0);

            Assert::AreEqual(1, Iso9660_IsPathPresent("ALL.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\NESTED.BIN"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\SUB\\DEEP.DAT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA"), L"A directory's own name resolves.");
            Assert::AreEqual(1, Iso9660_IsPathPresent(".\\DATA\\..\\D1.TXT"), L"The root's record and the parent record resolve.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\..\\ALL.TXT"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\SUB\\"), L"A trailing separator takes the directory it names.");

            Assert::AreEqual(1, Iso9660_IsPathPresent("data\\sub\\deep.dat"), L"The standard matches names case-insensitively.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA/SUB/DEEP.DAT"), L"Both separators separate.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\SUB\\DEEP.DAT;1"), L"A request may name the version it wants.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("DATA\\SUB\\DEEP.DAT;2"), L"A version the volume does not record does not resolve.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("DATA\\NESTED.BIN\\TOO.DEEP"), L"A file is not a directory.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("NOTPRESENT.TXT"));
            Assert::AreEqual(0, Iso9660_IsPathPresent("DATA\\NOTPRESENT.TXT"));

            Assert::AreEqual(1, Iso9660_IsPathPresent(""), L"The empty path names the volume's root directory.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("."), L"The root's own record resolves.");
            Assert::AreEqual(1, Iso9660_IsPathPresent(".."), L"The root's parent record is recorded too.");
            Assert::AreEqual(0, Iso9660_IsPathPresent(nullptr), L"No path names no path.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(PathWalking_ResolvesTheVolumeOfEveryDataTrack)
        {
            std::vector<FixtureFile> rgFirst;
            rgFirst.push_back(MakeFixtureFile("ALL.TXT", "SESSION ONE", ""));
            rgFirst.push_back(MakeFixtureFile("ONLY1.TXT", "only on the first session", ""));
            std::vector<FixtureFile> rgSecond;
            rgSecond.push_back(MakeFixtureFile("ALL.TXT", "SESSION TWO", ""));
            rgSecond.push_back(MakeFixtureFile("ONLY2.TXT", "only on the second session", ""));

            std::vector<uint8_t> rgFirstImage = BuildIsoImage(rgFirst, MakeFixtureSpec("SESSIONONE"));
            std::vector<uint8_t> rgSecondImage = BuildIsoImage(rgSecond, MakeFixtureSpec("SESSIONTWO"));
            const uint32_t cFirstSectors = (uint32_t)(rgFirstImage.size() / FIXTURE_BLOCK_BYTES);

            std::vector<uint8_t> rgBin = rgFirstImage;
            rgBin.insert(rgBin.end(), rgSecondImage.begin(), rgSecondImage.end());

            char rgSheet[512];
            _snprintf_s(rgSheet, sizeof(rgSheet), _TRUNCATE,
                        "FILE \"sessions.bin\" BINARY\r\n"
                        "  TRACK 01 MODE1/2048\r\n"
                        "    INDEX 01 00:00:00\r\n"
                        "  TRACK 02 MODE1/2048\r\n"
                        "    INDEX 01 %02u:%02u:%02u\r\n",
                        (unsigned int)((cFirstSectors / 4500) % 60), (unsigned int)((cFirstSectors / 75) % 60),
                        (unsigned int)(cFirstSectors % 75));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"sessions", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixturePair(L"sessions.cue", L"sessions.bin", rgBin, rgSheet, nullptr) != 0);

            Assert::AreEqual(1, Iso9660_IsPathPresent("ONLY1.TXT"), L"The first session's volume answers its names.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("ONLY2.TXT"), L"The second session's volume answers its names.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("ALL.TXT"));
            Assert::AreEqual(0, Iso9660_IsPathPresent("NOTONDISC.TXT"));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(IsoImage_RejectsAFileThatDoesNotEndOnAWholeSector)        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("RAGGED"));
            rgIso.push_back(0x5A);

            Iso9660_Initialize();
            MakeFixtureDirectory(L"ragged", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureImage(L"ragged.iso", rgIso, nullptr) == 0,
                           L"A .iso with a tail that is no whole sector must be refused.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

    };

namespace
{
    std::vector<FixtureFile> MakeStreamFixtureFiles()
    {
        std::vector<FixtureFile> rgFiles;
        rgFiles.push_back(MakeFixtureFile("ALL.TXT", "ALL ON DISK ONE\n", ""));
        rgFiles.push_back(MakeFixtureFile("TEXT.TXT", "alpha\r\nbeta\r\ngamma", ""));
        rgFiles.push_back(MakeFixtureFile("CRONLY.TXT", "a\rb", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\NESTED.BIN", "nested payload bytes", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\SUB\\DEEP.DAT", "deep payload bytes", ""));
        return rgFiles;
    }
}

    TEST_CLASS(Iso9660FileTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        ISO9660_FILE* OpenStreamFixtureFile(const char* pszPath, const char* pszMode, const wchar_t* pszTag)
        {
            MakeFixtureDirectory(pszTag, m_strCaseDirectory);
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeStreamFixtureFiles(), MakeFixtureSpec("STREAMS"));
            if (RegisterFixtureBytesToPath(L"streams.iso", rgIso) == 0)
            {
                return nullptr;
            }
            return Iso9660_fopen(pszPath, pszMode);
        }

        unsigned int RegisterFixtureBytesToPath(const wchar_t* pszImageName, const std::vector<uint8_t>& rgImage)
        {
            std::wstring strImagePath = m_strCaseDirectory + L"\\" + pszImageName;
            if (!WriteFixtureBytesToPath(strImagePath, rgImage.data(), rgImage.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), nullptr);
        }

        TEST_METHOD(FopenTakesTheRecordedFileAndFreadAnswersItsBytes)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("DATA\\NESTED.BIN", "rb", L"streamopen");
            Assert::IsTrue(pFile != nullptr, L"A file the volume records opens.");
            Assert::AreEqual(0L, Iso9660_ftell(pFile), L"A file opens at its first byte.");

            char rgBuffer[64] = {};
            Assert::AreEqual((size_t)20, Iso9660_fread(rgBuffer, 1, sizeof(rgBuffer), pFile),
                             L"A read stops at the end of the file.");
            Assert::AreEqual(std::string("nested payload bytes"), std::string(rgBuffer),
                             L"The bytes are the payload the extent holds.");
            Assert::AreEqual(20L, Iso9660_ftell(pFile), L"The position counts the bytes the read consumed.");
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 1, 4, pFile), L"A read past the end reads nothing.");
            Assert::AreEqual(1, Iso9660_feof(pFile), L"Reading past the end marks the end of file.");
            Assert::AreEqual(0, Iso9660_ferror(pFile), L"Reading to the end of a file is no error.");
            Iso9660_clearerr(pFile);
            Assert::AreEqual(0, Iso9660_feof(pFile), L"clearerr clears the end of file.");
            Assert::AreEqual(0, Iso9660_fclose(pFile));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FopenRefusesWriteModes_ADirectory_AndAPathNothingCarries)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("ALL.TXT", "rb", L"streamrefuse");
            Assert::IsTrue(pFile != nullptr);
            Iso9660_fclose(pFile);

            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "w") == nullptr, L"A write mode is refused.");
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "wb") == nullptr);
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "rb+") == nullptr, L"An update mode is refused.");
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "a") == nullptr);
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "rtx") == nullptr, L"A mode naming a letter the layer does not know is refused.");
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", "") == nullptr, L"A mode naming no read is refused.");
            Assert::IsTrue(Iso9660_fopen("ALL.TXT", nullptr) == nullptr);
            Assert::IsTrue(Iso9660_fopen(nullptr, "rb") == nullptr);
            Assert::IsTrue(Iso9660_fopen("DATA", "rb") == nullptr, L"A directory belongs to the enumeration calls.");
            Assert::IsTrue(Iso9660_fopen("DATA\\SUB", "rb") == nullptr);
            Assert::IsTrue(Iso9660_fopen("NOTPRESENT.TXT", "rb") == nullptr, L"A path no image carries answers no handle.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FreadCountsWholeEntriesOfTheBytesItFills)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("DATA\\NESTED.BIN", "rb", L"streamentries");
            Assert::IsTrue(pFile != nullptr);

            char rgBuffer[64] = {};
            Assert::AreEqual((size_t)2, Iso9660_fread(rgBuffer, 4, 2, pFile), L"Two whole entries are two fours.");
            Assert::AreEqual(8L, Iso9660_ftell(pFile));
            Assert::AreEqual(std::string("nested"), std::string(rgBuffer, 6));

            Assert::AreEqual((size_t)3, Iso9660_fread(rgBuffer, 4, 3, pFile), L"The last whole entries are filled.");
            Assert::AreEqual(20L, Iso9660_ftell(pFile));
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 4, 2, pFile), L"Nothing left fills no entry.");
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 0, 8, pFile), L"An entry of no bytes fills nothing.");
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 4, 0, pFile), L"No entries fill nothing.");

            Iso9660_rewind(pFile);
            Assert::AreEqual((size_t)1, Iso9660_fread(rgBuffer, 12, 1, pFile), L"One entry of twelve is filled.");
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 12, 1, pFile), L"Eight bytes are no entry of twelve.");
            Assert::AreEqual(20L, Iso9660_ftell(pFile), L"The part entry's bytes are read, as the C runtime reads them.");
            Assert::AreEqual(1, Iso9660_feof(pFile), L"The read that ran out to the end marks the end of the file.");

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FseekFtellAndRewindUseTheFilesRawPositions)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("DATA\\NESTED.BIN", "rb", L"streamseek");
            Assert::IsTrue(pFile != nullptr);

            Assert::AreEqual(0, Iso9660_fseek(pFile, 5, ISO9660_SEEK_SET));
            Assert::AreEqual(5L, Iso9660_ftell(pFile));
            Assert::AreEqual(0, Iso9660_fseek(pFile, 3, ISO9660_SEEK_CUR));
            Assert::AreEqual(8L, Iso9660_ftell(pFile));
            Assert::AreEqual(0, Iso9660_fseek(pFile, -4, ISO9660_SEEK_END));
            Assert::AreEqual(16L, Iso9660_ftell(pFile), L"END counts back from the bytes of the extent.");

            char rgBuffer[8] = {};
            Assert::AreEqual((size_t)4, Iso9660_fread(rgBuffer, 1, 8, pFile));
            Assert::AreEqual(std::string("ytes"), std::string(rgBuffer, 4));

            Assert::IsTrue(Iso9660_fseek(pFile, -1, ISO9660_SEEK_SET) != 0, L"A position before the first byte is refused.");
            Assert::AreEqual(20L, Iso9660_ftell(pFile), L"A refused seek leaves the position where it was.");
            Iso9660_clearerr(pFile);

            Iso9660_rewind(pFile);
            Assert::AreEqual(0L, Iso9660_ftell(pFile));
            Assert::AreEqual(0, Iso9660_feof(pFile), L"rewind clears the end of file.");

            Iso9660_fseek(pFile, 0, ISO9660_SEEK_SET);
            Assert::AreEqual((size_t)1, Iso9660_fread(rgBuffer, 1, 1, pFile));
            Assert::AreEqual((int)'n', (int)rgBuffer[0]);

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FgetcReadsEveryByteAndAnswersTheEndOfTheFile)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("CRONLY.TXT", "rb", L"streamgetc");
            Assert::IsTrue(pFile != nullptr);

            Assert::AreEqual((int)'a', Iso9660_fgetc(pFile));
            Assert::AreEqual((int)'\r', Iso9660_fgetc(pFile));
            Assert::AreEqual((int)'b', Iso9660_fgetc(pFile));
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pFile));
            Assert::AreEqual(1, Iso9660_feof(pFile));
            Assert::AreEqual(3L, Iso9660_ftell(pFile), L"The raw position counts the three bytes of the file.");
            Assert::IsTrue(Iso9660_ungetc(ISO9660_EOF, pFile) != 0, L"The end of file is not a character to put back.");
            Assert::AreEqual(3L, Iso9660_ftell(pFile));

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(TextModeTranslatesCrlfPairsIntoLineFeeds)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("TEXT.TXT", "rt", L"streamtext");
            Assert::IsTrue(pFile != nullptr);

            const char* pszExpected = "alpha\nbeta\ngamma";
            for (const char* p = pszExpected; *p != '\0'; p++)
            {
                Assert::AreEqual((int)*p, Iso9660_fgetc(pFile));
            }
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pFile));
            Assert::AreEqual(18L, Iso9660_ftell(pFile),
                             L"The position counts the raw bytes, the pairs included.");

            Iso9660_rewind(pFile);
            char rgBuffer[64] = {};
            Assert::AreEqual((size_t)16, Iso9660_fread(rgBuffer, 1, sizeof(rgBuffer), pFile),
                             L"A text read fills the translated bytes.");
            Assert::AreEqual(std::string("alpha\nbeta\ngamma"), std::string(rgBuffer));
            Assert::AreEqual(18L, Iso9660_ftell(pFile), L"The read consumed the raw pairs.");

            Iso9660_rewind(pFile);
            Assert::AreEqual((size_t)7, Iso9660_fread(rgBuffer, 1, 7, pFile), L"A text read needs the whole pair for its last byte.");
            Assert::AreEqual(std::string("alpha\nb"), std::string(rgBuffer, 7));
            Assert::AreEqual(8L, Iso9660_ftell(pFile), L"Seven translated bytes took eight raw ones.");

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(TextModeKeepsALoneCarriageReturn)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("CRONLY.TXT", "rt", L"streamlonecr");
            Assert::IsTrue(pFile != nullptr);

            Assert::AreEqual((int)'a', Iso9660_fgetc(pFile));
            Assert::AreEqual((int)'\r', Iso9660_fgetc(pFile));
            Assert::AreEqual((int)'b', Iso9660_fgetc(pFile));
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pFile));
            Assert::AreEqual(3L, Iso9660_ftell(pFile));

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FgetsStopsAfterTheTranslatedLineFeed)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("TEXT.TXT", "rt", L"streamfgets");
            Assert::IsTrue(pFile != nullptr);

            char rgLine[32] = {};
            Assert::IsTrue(Iso9660_fgets(rgLine, 32, pFile) == rgLine);
            Assert::AreEqual(std::string("alpha\n"), std::string(rgLine));
            Assert::AreEqual(7L, Iso9660_ftell(pFile), L"The line's raw pair is consumed.");
            Assert::IsTrue(Iso9660_fgets(rgLine, 32, pFile) == rgLine);
            Assert::AreEqual(std::string("beta\n"), std::string(rgLine));
            Assert::IsTrue(Iso9660_fgets(rgLine, 32, pFile) == rgLine);
            Assert::AreEqual(std::string("gamma"), std::string(rgLine), L"The last line has no line feed.");
            Assert::IsTrue(Iso9660_fgets(rgLine, 32, pFile) == nullptr, L"Nothing left to read answers no line.");

            Iso9660_rewind(pFile);
            Assert::IsTrue(Iso9660_fgets(rgLine, 4, pFile) == rgLine);
            Assert::AreEqual(std::string("alp"), std::string(rgLine), L"The buffer's limit cuts the line.");
            Assert::AreEqual(3L, Iso9660_ftell(pFile));

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(BinaryModeFgetsKeepsTheCarriageReturn)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("TEXT.TXT", "rb", L"streamfgetsbinary");
            Assert::IsTrue(pFile != nullptr);

            char rgLine[32] = {};
            Assert::IsTrue(Iso9660_fgets(rgLine, 32, pFile) == rgLine);
            Assert::AreEqual(std::string("alpha\r\n"), std::string(rgLine));
            Assert::AreEqual(7L, Iso9660_ftell(pFile));

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(UngetcPutsBackTheCharacterAndItsHalfOfAPair)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pFile = OpenStreamFixtureFile("TEXT.TXT", "rt", L"streamungetc");
            Assert::IsTrue(pFile != nullptr);

            for (int i = 0; i < 5; i++)
            {
                Iso9660_fgetc(pFile);
            }
            Assert::AreEqual(5L, Iso9660_ftell(pFile));
            Assert::AreEqual((int)'\n', Iso9660_fgetc(pFile));
            Assert::AreEqual(7L, Iso9660_ftell(pFile));

            Assert::AreEqual((int)'\n', Iso9660_ungetc('\n', pFile), L"A push answers the character it pushed.");
            Assert::AreEqual(5L, Iso9660_ftell(pFile), L"The pair goes back whole.");
            Assert::AreEqual((int)'\n', Iso9660_fgetc(pFile));
            Assert::AreEqual(7L, Iso9660_ftell(pFile), L"Rereading the line feed consumes the pair.");
            Assert::AreEqual((int)'b', Iso9660_fgetc(pFile));

            Iso9660_rewind(pFile);
            Assert::AreEqual((int)'a', Iso9660_fgetc(pFile));
            Assert::AreEqual(1L, Iso9660_ftell(pFile));
            Assert::AreEqual((int)'a', Iso9660_ungetc('a', pFile));
            Assert::AreEqual(0L, Iso9660_ftell(pFile));
            Assert::AreEqual((int)'a', Iso9660_fgetc(pFile));
            Assert::AreEqual(1L, Iso9660_ftell(pFile));

            Assert::AreEqual((int)'x', Iso9660_ungetc('x', pFile));
            Assert::AreEqual((int)'y', Iso9660_ungetc('y', pFile));
            Assert::AreEqual((int)'y', Iso9660_fgetc(pFile));
            Assert::AreEqual(1L, Iso9660_ftell(pFile));

            Iso9660_fclose(pFile);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(ReadsOnAClosedHandleAndOnAnEjectedDiscFailCleanly)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pClosed = OpenStreamFixtureFile("DATA\\NESTED.BIN", "rb", L"streamclosed");
            Assert::IsTrue(pClosed != nullptr);
            Assert::AreEqual(0, Iso9660_fclose(pClosed));
            char rgBuffer[8] = {};
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 1, 4, pClosed), L"A closed handle reads nothing.");
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pClosed));
            Assert::AreEqual(1, Iso9660_ferror(pClosed), L"A read on a closed handle marks the error.");
            Assert::IsTrue(Iso9660_fseek(pClosed, 0, ISO9660_SEEK_SET) != 0);
            Assert::AreEqual(-1L, Iso9660_ftell(pClosed), L"A closed handle answers no position.");
            Assert::IsTrue(Iso9660_fgets(rgBuffer, 8, pClosed) == nullptr);

            ISO9660_FILE* pFile = OpenStreamFixtureFile("DATA\\NESTED.BIN", "rb", L"streameject");
            Assert::IsTrue(pFile != nullptr);
            Assert::AreEqual((size_t)4, Iso9660_fread(rgBuffer, 1, 4, pFile));
            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 1, 4, pFile), L"A disc out of the drive reads nothing.");
            Assert::AreEqual(1, Iso9660_ferror(pFile));
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pFile));
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Iso9660_clearerr(pFile);
            Assert::AreEqual(0, Iso9660_ferror(pFile));
            Assert::AreEqual((size_t)4, Iso9660_fread(rgBuffer, 1, 4, pFile), L"The disc that came back reads on.");
            Iso9660_fclose(pFile);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(ShutdownReleasesHandlesAGameNeverClosed)
        {
            Iso9660_Initialize();
            ISO9660_FILE* pLeaked = OpenStreamFixtureFile("ALL.TXT", "rb", L"streamleak");
            Assert::IsTrue(pLeaked != nullptr);
            char rgBuffer[8] = {};
            Assert::AreEqual((size_t)4, Iso9660_fread(rgBuffer, 1, 4, pLeaked));

            Iso9660_Shutdown();
            Assert::AreEqual((size_t)0, Iso9660_fread(rgBuffer, 1, 4, pLeaked), L"The released handle reads nothing.");
            Assert::AreEqual(ISO9660_EOF, Iso9660_fgetc(pLeaked));
            Assert::AreEqual(-1L, Iso9660_ftell(pLeaked));
            Assert::AreEqual(1, Iso9660_ferror(pLeaked));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"streamleak2", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureBytesToPath(L"streams.iso", BuildIsoImage(MakeStreamFixtureFiles(), MakeFixtureSpec("STREAMS"))) != 0);
            ISO9660_FILE* pFile = Iso9660_fopen("ALL.TXT", "rb");
            Assert::IsTrue(pFile != nullptr, L"The next registration opens files again.");
            Assert::AreEqual((size_t)4, Iso9660_fread(rgBuffer, 1, 4, pFile));
            Assert::AreEqual(std::string("ALL "), std::string(rgBuffer, 4));
            Iso9660_fclose(pFile);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FopenTakesTheFirstInsertedImageThatCarriesThePath)
        {
            std::vector<FixtureFile> rgFirst;
            rgFirst.push_back(MakeFixtureFile("ALL.TXT", "FROM THE FIRST DISC", ""));
            rgFirst.push_back(MakeFixtureFile("D1.TXT", "only on the first disc", ""));
            std::vector<FixtureFile> rgSecond;
            rgSecond.push_back(MakeFixtureFile("ALL.TXT", "FROM THE SECOND DISC", ""));
            rgSecond.push_back(MakeFixtureFile("D2.TXT", "only on the second disc", ""));

            Iso9660_Initialize();
            MakeFixtureDirectory(L"streammerge", m_strCaseDirectory);
            Assert::IsTrue(RegisterFixtureBytesToPath(L"first.iso", BuildIsoImage(rgFirst, MakeFixtureSpec("FIRST"))) == 1);
            Assert::IsTrue(RegisterFixtureBytesToPath(L"second.iso", BuildIsoImage(rgSecond, MakeFixtureSpec("SECOND"))) == 2);

            char rgBuffer[32] = {};
            ISO9660_FILE* pFile = Iso9660_fopen("ALL.TXT", "rb");
            Assert::IsTrue(pFile != nullptr);
            Assert::AreEqual((size_t)19, Iso9660_fread(rgBuffer, 1, sizeof(rgBuffer), pFile));
            Assert::AreEqual(std::string("FROM THE FIRST DISC"), std::string(rgBuffer));
            Iso9660_fclose(pFile);

            Iso9660_InsertDiscs(ISO9660_DRIVE_2);
            pFile = Iso9660_fopen("ALL.TXT", "rb");
            Assert::IsTrue(pFile != nullptr);
            Assert::AreEqual((size_t)20, Iso9660_fread(rgBuffer, 1, sizeof(rgBuffer), pFile));
            Assert::AreEqual(std::string("FROM THE SECOND DISC"), std::string(rgBuffer),
                             L"With the first disc out of the drive, the second answers.");
            Iso9660_fclose(pFile);

            Assert::IsTrue(Iso9660_fopen("D1.TXT", "rb") == nullptr, L"A file on an ejected disc does not open.");
            Assert::IsTrue(Iso9660_fopen("D2.TXT", "rb") != nullptr);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

    };

namespace
{
    std::vector<FixtureFile> MakeQueryFixtureFiles()
    {
        std::vector<FixtureFile> rgFiles;
        rgFiles.push_back(MakeFixtureFile("A1.BIN", "first file bytes", ""));
        rgFiles.push_back(MakeFixtureFile("A2.BIN", "second file bytes", ""));
        rgFiles.push_back(MakeFixtureFile("A10.BIN", "third file bytes", ""));
        rgFiles.push_back(MakeFixtureFile("NOEXT", "no extension bytes", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\DEEP.TXT", "deep text bytes", ""));
        rgFiles.push_back(MakeFixtureFile("DATA\\SUB\\INNER.BIN", "inner bytes", ""));
        return rgFiles;
    }
}

    TEST_CLASS(Iso9660QueryTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        FixtureLayout RegisterQueryFixture(const wchar_t* pszTag, const std::vector<FixtureFile>& rgFiles,
                                           const char* pszVolumeIdentifier, const char* pszDriveLetter)
        {
            if (m_strCaseDirectory.empty())
            {
                MakeFixtureDirectory(pszTag, m_strCaseDirectory);
            }

            FixtureSpec recSpec = MakeFixtureSpec(pszVolumeIdentifier);
            FixtureLayout recLayout;
            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, recSpec, &recLayout);

            std::wstring strImagePath = m_strCaseDirectory + L"\\" + pszTag + L".iso";
            if (!WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()))
            {
                return recLayout;
            }
            Iso9660_RegisterImage(strImagePath.c_str(), pszDriveLetter);
            return recLayout;
        }

        TEST_METHOD(GetFileInformation_AnswersTheRecordedExtentOfAFile)
        {
            Iso9660_Initialize();
            FixtureLayout recLayout = RegisterQueryFixture(L"queryextent", MakeQueryFixtureFiles(), "EXTENT", nullptr);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("DATA\\DEEP.TXT", &recInfo) == 1);
            Assert::AreEqual((unsigned long long)recLayout.mapFileSizes["DATA\\DEEP.TXT"], recInfo.ullSizeOfFile);
            Assert::AreEqual(recLayout.mapFileLbas["DATA\\DEEP.TXT"], recInfo.dwStartBlock);
            Assert::AreEqual(1u, recInfo.dwTrackNumber, L"The volume's data track carries the extent.");
            Assert::AreEqual(0, recInfo.bIsDirectory);
            Assert::AreEqual(0, recInfo.bIsMultiExtent);
            Assert::AreEqual(0, recInfo.bIsInterleaved);
            Assert::AreEqual(1u, recInfo.dwVersionOfIdentifier);
            Assert::AreEqual(1998u, recInfo.recRecordingTime.Year, L"The date byte counts from 1900.");
            Assert::AreEqual(11u, recInfo.recRecordingTime.Month);
            Assert::AreEqual(4u, recInfo.recRecordingTime.Day);
            Assert::AreEqual(8u, recInfo.recRecordingTime.Hour);
            Assert::AreEqual(7u, recInfo.recRecordingTime.Minute);
            Assert::AreEqual(50u, recInfo.recRecordingTime.Second);
            Assert::AreEqual(0, recInfo.recRecordingTime.bCarriesGmtOffset);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(GetFileInformation_AnswersTheRecordedExtentOfADirectory)
        {
            Iso9660_Initialize();
            FixtureLayout recLayout = RegisterQueryFixture(L"querydirectory", MakeQueryFixtureFiles(), "DIRECTORY", nullptr);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("DATA", &recInfo) == 1);
            Assert::AreEqual(1, recInfo.bIsDirectory);
            Assert::AreEqual((unsigned long long)recLayout.mapDirectoryExtentBytes["DATA"], recInfo.ullSizeOfFile);
            Assert::AreEqual(recLayout.mapDirectoryLbas["DATA"], recInfo.dwStartBlock);

            ISO9660_FILE_INFORMATION recRoot = {};
            Assert::IsTrue(Iso9660_GetFileInformation("", &recRoot) == 1);
            Assert::AreEqual(1, recRoot.bIsDirectory);
            Assert::AreEqual(recLayout.mapDirectoryLbas[""], recRoot.dwStartBlock);
            Assert::AreEqual((unsigned long long)recLayout.mapDirectoryExtentBytes[""], recRoot.ullSizeOfFile);

            ISO9660_FILE_INFORMATION recNothing = {};
            Assert::IsTrue(Iso9660_GetFileInformation("NOTPRESENT.BIN", &recNothing) == 0);
            Assert::IsTrue(Iso9660_GetFileInformation(nullptr, &recNothing) == 0);
            Assert::IsTrue(Iso9660_GetFileInformation("A1.BIN", nullptr) == 0);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(GetFileInformation_ResolvesThePathTheWayAnOpenDoes)
        {
            Iso9660_Initialize();
            RegisterQueryFixture(L"queryletter", MakeQueryFixtureFiles(), "LETTERED", nullptr);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\A1.BIN", &recInfo) == 1,
                           L"A lettered request resolves on an image that bound no letter.");
            Assert::IsTrue(Iso9660_GetFileInformation("T:/DATA/DEEP.TXT", &recInfo) == 1,
                           L"A request takes either separator.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);

            Iso9660_Initialize();
            RegisterQueryFixture(L"querybound", MakeQueryFixtureFiles(), "BOUND", "S:");
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\A1.BIN", &recInfo) == 1);
            Assert::IsTrue(Iso9660_GetFileInformation("T:\\A1.BIN", &recInfo) == 0,
                           L"An image bound to another letter answers no match.");
            Assert::IsTrue(Iso9660_GetFileInformation("A1.BIN", &recInfo) == 1,
                           L"An unlettered request still resolves on the bound image.");

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(ReadWholeFile_CopiesTheFilesWholeRecordedBytes)
        {
            Iso9660_Initialize();
            RegisterQueryFixture(L"querywhole", MakeQueryFixtureFiles(), "WHOLE", nullptr);

            char rgBuffer[64] = {};
            Assert::AreEqual((size_t)15, Iso9660_ReadWholeFile("DATA\\DEEP.TXT", rgBuffer, sizeof(rgBuffer)));
            Assert::AreEqual(std::string("deep text bytes"), std::string(rgBuffer));

            char rgSmall[14] = {};
            Assert::AreEqual((size_t)0, Iso9660_ReadWholeFile("DATA\\DEEP.TXT", rgSmall, sizeof(rgSmall)),
                             L"A destination smaller than the file is refused, so no caller gets a partial file.");
            Assert::AreEqual(std::string(""), std::string(rgSmall), L"The refused copy writes nothing.");

            Assert::AreEqual((size_t)0, Iso9660_ReadWholeFile("DATA", rgBuffer, sizeof(rgBuffer)),
                             L"A directory is refused.");
            Assert::AreEqual((size_t)0, Iso9660_ReadWholeFile("NOTPRESENT.BIN", rgBuffer, sizeof(rgBuffer)));
            Assert::AreEqual((size_t)0, Iso9660_ReadWholeFile(nullptr, rgBuffer, sizeof(rgBuffer)));
            Assert::AreEqual((size_t)0, Iso9660_ReadWholeFile("A1.BIN", nullptr, sizeof(rgBuffer)));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(ReadWholeFile_TakesTheFirstInsertedImageThatCarriesThePath)
        {
            std::vector<FixtureFile> rgFirst;
            rgFirst.push_back(MakeFixtureFile("SHARED.BIN", "from the first image", ""));
            std::vector<FixtureFile> rgSecond;
            rgSecond.push_back(MakeFixtureFile("SHARED.BIN", "from the second", ""));
            rgSecond.push_back(MakeFixtureFile("SECONDONLY.BIN", "second only", ""));

            Iso9660_Initialize();
            RegisterQueryFixture(L"querymerge", rgFirst, "FIRST", nullptr);
            RegisterQueryFixture(L"querymerge", rgSecond, "SECOND", nullptr);

            char rgBuffer[64] = {};
            Assert::AreEqual((size_t)20, Iso9660_ReadWholeFile("SHARED.BIN", rgBuffer, sizeof(rgBuffer)));
            Assert::AreEqual(std::string("from the first image"), std::string(rgBuffer));

            Iso9660_InsertDiscs(ISO9660_DRIVE_2);
            memset(rgBuffer, 0, sizeof(rgBuffer));
            Assert::AreEqual((size_t)15, Iso9660_ReadWholeFile("SHARED.BIN", rgBuffer, sizeof(rgBuffer)));
            Assert::AreEqual(std::string("from the second"), std::string(rgBuffer));

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindFirstFile_WalksTheRecordsOfTheDirectoryInOrder)
        {
            Iso9660_Initialize();
            FixtureLayout recLayout = RegisterQueryFixture(L"querywalk", MakeQueryFixtureFiles(), "WALK", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            Assert::IsTrue(Iso9660_FindFirstFile("*", &recFind, &pFind) == 1);

            std::vector<std::string> rgNames;
            std::vector<std::string> rgIdentifiers;
            rgNames.push_back(recFind.pszName);
            rgIdentifiers.push_back(recFind.pszIdentifier);
            Assert::AreEqual(1, recFind.bIsDirectory, L"The subdirectory is the first record.");
            Assert::AreEqual((unsigned long long)recLayout.mapDirectoryExtentBytes["DATA"], recFind.ullSizeOfFile);
            Assert::AreEqual(0u, recFind.dwVersionOfIdentifier, L"A directory's name carries no version.");
            Assert::AreEqual(0u, (unsigned int)strlen(recFind.pszExtension), L"A directory names no extension.");

            while (Iso9660_FindNextFile(pFind, &recFind))
            {
                rgNames.push_back(recFind.pszName);
                rgIdentifiers.push_back(recFind.pszIdentifier);
                Assert::IsTrue(strcmp(recFind.pszIdentifier, ".") != 0, L"The self record is no entry.");
                Assert::IsTrue(strcmp(recFind.pszIdentifier, "..") != 0, L"The parent record is no entry.");
            }
            Assert::AreEqual((size_t)5, rgNames.size(), L"The directory carries five records.");
            Assert::AreEqual(std::string("DATA"), rgNames[0]);
            Assert::AreEqual(std::string("A1.BIN"), rgNames[1]);
            Assert::AreEqual(std::string("A10.BIN"), rgNames[2]);
            Assert::AreEqual(std::string("A2.BIN"), rgNames[3]);
            Assert::AreEqual(std::string("NOEXT"), rgNames[4]);
            Assert::AreEqual(std::string("A1.BIN;1"), rgIdentifiers[1], L"The identifier carries its version.");
            Assert::AreEqual(std::string("NOEXT;1"), rgIdentifiers[4], L"A record with no extension records none.");

            Iso9660_FindClose(pFind);
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindFirstFile_MatchesAPatternAgainstTheRecordsOfTheDirectory)
        {
            Iso9660_Initialize();
            RegisterQueryFixture(L"querypattern", MakeQueryFixtureFiles(), "PATTERN", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};

            std::vector<std::string> rgNames;
            Assert::IsTrue(Iso9660_FindFirstFile("A?.BIN", &recFind, &pFind) == 1);
            rgNames.push_back(recFind.pszName);
            while (Iso9660_FindNextFile(pFind, &recFind))
            {
                rgNames.push_back(recFind.pszName);
            }
            Iso9660_FindClose(pFind);
            Assert::AreEqual((size_t)2, rgNames.size(), L"'?' matches one character, so the ten does not match.");
            Assert::AreEqual(std::string("A1.BIN"), rgNames[0]);
            Assert::AreEqual(std::string("A2.BIN"), rgNames[1]);

            rgNames.clear();
            Assert::IsTrue(Iso9660_FindFirstFile("*.BIN", &recFind, &pFind) == 1);
            rgNames.push_back(recFind.pszName);
            while (Iso9660_FindNextFile(pFind, &recFind))
            {
                rgNames.push_back(recFind.pszName);
            }
            Iso9660_FindClose(pFind);
            Assert::AreEqual((size_t)3, rgNames.size(), L"A record with no extension matches no extension.");

            rgNames.clear();
            Assert::IsTrue(Iso9660_FindFirstFile("noext", &recFind, &pFind) == 1, L"A pattern matches a name in any case.");
            rgNames.push_back(recFind.pszName);
            Assert::AreEqual(std::string("NOEXT"), rgNames[0]);
            Assert::AreEqual((size_t)0, strlen(recFind.pszExtension), L"The record names no extension.");
            Iso9660_FindClose(pFind);
            Assert::IsTrue(Iso9660_FindFirstFile("NOEXT;2", &recFind, &pFind) == 0, L"A named version must match.");
            Assert::IsTrue(Iso9660_FindFirstFile("NOEXT;1", &recFind, &pFind) == 1, L"A named version matches exactly.");
            Iso9660_FindClose(pFind);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindFirstFile_WalksTheDirectoryTheLeadingComponentsName)
        {
            Iso9660_Initialize();
            RegisterQueryFixture(L"querynested", MakeQueryFixtureFiles(), "NESTED", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            Assert::IsTrue(Iso9660_FindFirstFile("DATA\\*.TXT", &recFind, &pFind) == 1);
            Assert::AreEqual(std::string("DEEP.TXT"), std::string(recFind.pszName),
                             L"The name the walk answers is the name an open takes.");
            Assert::AreEqual(std::string("TXT"), std::string(recFind.pszExtension));
            Iso9660_FindClose(pFind);

            Assert::IsTrue(Iso9660_FindFirstFile("DATA\\SUB\\*.BIN", &recFind, &pFind) == 1);
            Assert::AreEqual(std::string("INNER.BIN"), std::string(recFind.pszName));
            Assert::AreEqual(0, Iso9660_FindNextFile(pFind, &recFind), L"The deepest directory carries one record.");
            Iso9660_FindClose(pFind);

            std::vector<std::string> rgNames;
            Assert::IsTrue(Iso9660_FindFirstFile("DATA\\", &recFind, &pFind) == 1);
            rgNames.push_back(recFind.pszName);
            while (Iso9660_FindNextFile(pFind, &recFind))
            {
                rgNames.push_back(recFind.pszName);
            }
            Iso9660_FindClose(pFind);
            Assert::AreEqual((size_t)2, rgNames.size());
            Assert::AreEqual(std::string("SUB"), rgNames[0], L"A directory records its subdirectories first.");
            Assert::AreEqual(std::string("DEEP.TXT"), rgNames[1]);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindFirstFile_AnswersTheFileAPathNamesExactly)
        {
            Iso9660_Initialize();
            FixtureLayout recLayout = RegisterQueryFixture(L"queryexact", MakeQueryFixtureFiles(), "EXACT", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            Assert::IsTrue(Iso9660_FindFirstFile("DATA\\DEEP.TXT", &recFind, &pFind) == 1);
            Assert::AreEqual(std::string("DEEP.TXT"), std::string(recFind.pszName),
                             L"A name with its extension in it names the whole name.");
            Assert::AreEqual(0, recFind.bIsDirectory);
            Assert::AreEqual(recLayout.mapFileLbas["DATA\\DEEP.TXT"], recFind.dwStartBlock);
            Assert::AreEqual((unsigned long long)recLayout.mapFileSizes["DATA\\DEEP.TXT"], recFind.ullSizeOfFile);
            Assert::AreEqual(1u, recFind.dwTrackNumber);
            Assert::AreEqual(1998u, recFind.recRecordingTime.Year);
            Assert::IsTrue(Iso9660_FindNextFile(pFind, &recFind) == 0);
            Iso9660_FindClose(pFind);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindFirstFile_RefusesThePathNoImageCarries_APatternNothingMatches_ANullArgument)
        {
            Iso9660_Initialize();
            RegisterQueryFixture(L"queryrefuse", MakeQueryFixtureFiles(), "REFUSE", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            Assert::IsTrue(Iso9660_FindFirstFile("NOTADIRECTORY\\*", &recFind, &pFind) == 0);
            Assert::IsTrue(Iso9660_FindFirstFile("NOPE\\NOPE.BIN", &recFind, &pFind) == 0);
            Assert::IsTrue(Iso9660_FindFirstFile("*.XYZ", &recFind, &pFind) == 0, L"No record matches the pattern.");
            Assert::IsTrue(pFind == nullptr, L"A refused walk names no walk to keep.");
            Assert::IsTrue(Iso9660_FindFirstFile(nullptr, &recFind, &pFind) == 0);
            Assert::IsTrue(Iso9660_FindFirstFile("*", nullptr, &pFind) == 0);
            Assert::IsTrue(Iso9660_FindFirstFile("*", &recFind, nullptr) == 0);
            Assert::IsTrue(Iso9660_FindNextFile(nullptr, &recFind) == 0);
            Iso9660_FindClose(nullptr);

            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(FindNextFile_EndsTheWalkOfAClosedWalk_AReleasedWalk_AndADiscOutOfTheDrive)
        {
            std::vector<FixtureFile> rgFirst;
            rgFirst.push_back(MakeFixtureFile("SHARED.BIN", "from the first image", ""));
            rgFirst.push_back(MakeFixtureFile("FIRSTONLY.BIN", "first only", ""));
            std::vector<FixtureFile> rgSecond;
            rgSecond.push_back(MakeFixtureFile("SHARED.BIN", "from the second", ""));
            rgSecond.push_back(MakeFixtureFile("SECONDONLY.BIN", "second only", ""));

            Iso9660_Initialize();
            RegisterQueryFixture(L"querylife", rgFirst, "LIFE ONE", nullptr);
            RegisterQueryFixture(L"querylife", rgSecond, "LIFE TWO", nullptr);

            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            Assert::IsTrue(Iso9660_FindFirstFile("*", &recFind, &pFind) == 1);
            Assert::AreEqual(std::string("FIRSTONLY.BIN"), std::string(recFind.pszName), L"The first image answers first.");
            Assert::IsTrue(Iso9660_FindNextFile(pFind, &recFind) == 1);
            Assert::AreEqual(std::string("SHARED.BIN"), std::string(recFind.pszName));
            Iso9660_FindClose(pFind);
            Assert::IsTrue(Iso9660_FindNextFile(pFind, &recFind) == 0, L"A closed walk answers the end of the walk.");

            Assert::IsTrue(Iso9660_FindFirstFile("*", &recFind, &pFind) == 1);
            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            Assert::IsTrue(Iso9660_FindNextFile(pFind, &recFind) == 0, L"A walk on no disc answers the end.");
            Assert::IsTrue(Iso9660_FindFirstFile("*", &recFind, &pFind) == 0, L"No disc carries a directory to walk.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Iso9660_FindClose(pFind);

            Iso9660_Shutdown();
            Iso9660_FindClose(pFind);
            RemoveFixtureDirectory(m_strCaseDirectory);
        }
    };

#if defined(_DEBUG) && defined(REAL_ISO9660_COMPARISON)

    TEST_CLASS(Iso9660RealImageWalkTests)
    {
    public:

        static constexpr uint64_t READ_LIMIT_BYTES = 8ull * 1024ull * 1024ull;
        static constexpr int MAX_WALK_DEPTH = 32;
        static constexpr size_t MAX_WALKED_RECORDS = 200000;
        static constexpr uint32_t BYTES_PER_BLOCK = 2048u;

        struct WalkedRecord
        {
            std::string strPath;
            std::string strIdentifier;
            std::string strName;
            std::string strExtension;
            std::string strRecording;
            std::string strFirst16;
            std::string strLast16;
            uint64_t ullSize;
            uint64_t ullQuerySize;
            uint32_t dwStartBlock;
            uint32_t dwEndBlock;
            uint32_t dwQueryStartBlock;
            uint32_t dwTrackNumber;
            uint32_t dwVersion;
            bool bDirectory;
            bool bMultiExtent;
            bool bRead;

            WalkedRecord()
                : strPath(), strIdentifier(), strName(), strExtension(), strRecording(), strFirst16(), strLast16(),
                  ullSize(0), ullQuerySize(0), dwStartBlock(0), dwEndBlock(0), dwQueryStartBlock(0),
                  dwTrackNumber(0), dwVersion(0), bDirectory(false), bMultiExtent(false), bRead(false)
            {
            }
        };

        static std::string HexTextOf(const uint8_t* rgBytes, size_t cBytes)
        {
            std::string strOut;
            for (size_t i = 0; i < cBytes; i++)
            {
                char rgByte[8];
                snprintf(rgByte, sizeof(rgByte), (i > 0) ? " %02x" : "%02x", (unsigned int)rgBytes[i]);
                strOut += rgByte;
            }
            return strOut;
        }

        static std::string JsonTextOf(const std::string& strText)
        {
            std::string strOut = "\"";
            for (size_t i = 0; i < strText.size(); i++)
            {
                const char c = strText[i];
                if (c == '\\' || c == '\"')
                {
                    strOut += '\\';
                    strOut += c;
                }
                else if ((unsigned char)c < 0x20)
                {
                    char rgEscape[10];
                    snprintf(rgEscape, sizeof(rgEscape), "\\u%04x", (unsigned int)(unsigned char)c);
                    strOut += rgEscape;
                }
                else
                {
                    strOut += c;
                }
            }
            strOut += "\"";
            return strOut;
        }

        void WalkDirectory(const std::string& strDirectoryPath, std::vector<WalkedRecord>& rgRecordsOut,
                           std::set<uint32_t>& rgWalkedDirectories, int iDepth)
        {
            if (iDepth > MAX_WALK_DEPTH || rgRecordsOut.size() >= MAX_WALKED_RECORDS)
            {
                return;
            }

            std::string strRequest = strDirectoryPath.empty()
                ? std::string("*") : (strDirectoryPath + "\\" + "*");
            ISO9660_FIND* pFind = nullptr;
            ISO9660_FILE_FIND_DATA recFind = {};
            if (Iso9660_FindFirstFile(strRequest.c_str(), &recFind, &pFind) == 0)
            {
                return;
            }

            do
            {
                WalkedRecord rec;
                rec.strPath = strDirectoryPath.empty()
                    ? std::string(recFind.pszName) : (strDirectoryPath + "\\" + recFind.pszName);
                rec.strIdentifier = recFind.pszIdentifier;
                rec.strName = recFind.pszName;
                rec.strExtension = recFind.pszExtension;
                rec.ullSize = recFind.ullSizeOfFile;
                rec.dwStartBlock = recFind.dwStartBlock;
                rec.dwEndBlock = recFind.dwStartBlock
                    + (uint32_t)((recFind.ullSizeOfFile + BYTES_PER_BLOCK - 1u) / BYTES_PER_BLOCK);
                rec.dwVersion = recFind.dwVersionOfIdentifier;
                rec.dwTrackNumber = recFind.dwTrackNumber;
                rec.bDirectory = (recFind.bIsDirectory != 0);
                rec.bMultiExtent = (recFind.bIsMultiExtent != 0);

                char rgStamp[32];
                snprintf(rgStamp, sizeof(rgStamp), "%04u-%02u-%02u %02u:%02u:%02u",
                         recFind.recRecordingTime.Year, recFind.recRecordingTime.Month, recFind.recRecordingTime.Day,
                         recFind.recRecordingTime.Hour, recFind.recRecordingTime.Minute, recFind.recRecordingTime.Second);
                rec.strRecording = rgStamp;

                ISO9660_FILE_INFORMATION recInformation = {};
                if (Iso9660_GetFileInformation(rec.strPath.c_str(), &recInformation) == 1)
                {
                    rec.ullQuerySize = recInformation.ullSizeOfFile;
                    rec.dwQueryStartBlock = recInformation.dwStartBlock;
                }

                if (!rec.bDirectory && rec.ullSize > 0 && rec.ullSize <= READ_LIMIT_BYTES)
                {
                    std::vector<uint8_t> rgBytes((size_t)rec.ullSize);
                    if (Iso9660_ReadWholeFile(rec.strPath.c_str(), rgBytes.data(), rgBytes.size()) == rgBytes.size())
                    {
                        rec.bRead = true;
                        size_t cSampleBytes = (rgBytes.size() < 16) ? rgBytes.size() : 16;
                        rec.strFirst16 = HexTextOf(rgBytes.data(), cSampleBytes);
                        rec.strLast16 = HexTextOf(rgBytes.data() + rgBytes.size() - cSampleBytes, cSampleBytes);
                    }
                }

                rgRecordsOut.push_back(rec);

                if (rec.bDirectory && rgWalkedDirectories.count(rec.dwStartBlock) == 0)
                {
                    rgWalkedDirectories.insert(rec.dwStartBlock);
                    WalkDirectory(rec.strPath, rgRecordsOut, rgWalkedDirectories, iDepth + 1);
                }
            } while (Iso9660_FindNextFile(pFind, &recFind) == 1);

            Iso9660_FindClose(pFind);
        }

        static std::string TextOfPath(const wchar_t* pszPath)
        {
            std::string strOut;
            for (size_t i = 0; pszPath[i] != L'\0'; i++)
            {
                strOut += (char)pszPath[i];
            }
            return strOut;
        }

        static void WriteReport(const wchar_t* pszReportPath, const wchar_t* pszImagePath,
                                const std::vector<WalkedRecord>& rgRecords,
                                const ISO9660_VOLUME_INFORMATION& recVolume, const std::string& strVolumeIdentifier)
        {
            FILE* pReport = _wfopen(pszReportPath, L"wb");
            Assert::IsTrue(pReport != nullptr, L"The comparison report did not open.");

            fprintf(pReport, "{\n");
            fprintf(pReport, " \"generated_by\": %s,\n", JsonTextOf("Iso9660Tests.cpp Iso9660RealImageWalkTests").c_str());
            fprintf(pReport, " \"image\": %s,\n", JsonTextOf(TextOfPath(pszImagePath)).c_str());
            fprintf(pReport, " \"volume_identifier\": %s,\n", JsonTextOf(strVolumeIdentifier).c_str());
            fprintf(pReport, " \"root_directory_block\": %u,\n", recVolume.RootDirectoryBlock);
            fprintf(pReport, " \"track_number\": %u,\n", recVolume.TrackNumber);
            fprintf(pReport, " \"read_limit_bytes\": %llu,\n", (unsigned long long)READ_LIMIT_BYTES);
            fprintf(pReport, " \"record_count\": %d,\n", (int)rgRecords.size());
            fprintf(pReport, " \"records\": [\n");
            for (size_t i = 0; i < rgRecords.size(); i++)
            {
                const WalkedRecord& rec = rgRecords[i];
                fprintf(pReport, "  {\"path\": %s, \"identifier\": %s, \"is_dir\": %s, \"size\": %llu,"
                                 " \"start_block\": %u, \"end_block\": %u, \"version_answered\": %u,"
                                 " \"track_number\": %u, \"is_multi_extent\": %s, \"recording\": %s,"
                                 " \"read\": %s, \"first16\": %s, \"last16\": %s,"
                                 " \"query_size\": %llu, \"query_start_block\": %u}%s\n",
                        JsonTextOf(rec.strPath).c_str(), JsonTextOf(rec.strIdentifier).c_str(),
                        rec.bDirectory ? "true" : "false", (unsigned long long)rec.ullSize, rec.dwStartBlock,
                        rec.dwEndBlock, rec.dwVersion, rec.dwTrackNumber, rec.bMultiExtent ? "true" : "false",
                        JsonTextOf(rec.strRecording).c_str(), rec.bRead ? "true" : "false",
                        rec.bRead ? JsonTextOf(rec.strFirst16).c_str() : "null",
                        rec.bRead ? JsonTextOf(rec.strLast16).c_str() : "null",
                        (unsigned long long)rec.ullQuerySize, rec.dwQueryStartBlock,
                        (i + 1 < rgRecords.size()) ? "," : "");
            }
            fprintf(pReport, " ]\n}\n");
            fclose(pReport);
        }

        TEST_METHOD(WalkTheRealImageAndWriteWhatTheLayerAnswers)
        {
            Iso9660_Initialize();
            unsigned int dwHandle = Iso9660_RegisterImage(REAL_ISO9660_IMAGE_PATH, nullptr);
            Assert::IsTrue(dwHandle != 0, L"The real image did not register.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_VOLUME_INFORMATION recVolume = {};
            Assert::IsTrue(Iso9660_GetVolumeInformation(dwHandle, &recVolume) == 1, L"The real image carries no volume.");
            char rgVolumeIdentifier[64] = {};
            Iso9660_GetVolumeIdentifier(dwHandle, rgVolumeIdentifier, sizeof(rgVolumeIdentifier));

            std::vector<WalkedRecord> rgRecords;
            std::set<uint32_t> rgWalkedDirectories;
            rgWalkedDirectories.insert(recVolume.RootDirectoryBlock);
            WalkDirectory(std::string(), rgRecords, rgWalkedDirectories, 0);
            Assert::IsTrue(!rgRecords.empty(), L"The walk answered no record of the real image.");

            WriteReport(REAL_ISO9660_REPORT_PATH, REAL_ISO9660_IMAGE_PATH, rgRecords, recVolume,
                        std::string(rgVolumeIdentifier));
            Iso9660_Shutdown();
        }
    };
#endif

    TEST_CLASS(Iso9660DriveClaimTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        TEST_METHOD_INITIALIZE(OpenClaimFixture)
        {
            Iso9660_Initialize();
            MakeFixtureDirectory(L"driveclaim", m_strCaseDirectory);
        }

        TEST_METHOD_CLEANUP(CloseClaimFixture)
        {
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        unsigned int RegisterClaimFixtureImage(const char* pszDriveLetter)
        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("CLAIM"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\claim.iso";
            if (!WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), pszDriveLetter);
        }

        TEST_METHOD(RegisteredDriveOwnsItsLetterWithItsDiscEjected)
        {
            Assert::IsTrue(RegisterClaimFixtureImage("S:") != 0, L"The fixture image must register on S:.");

            Assert::AreEqual(1, Iso9660_IsDriveRegistered("S:"));
            Assert::AreEqual(1, Iso9660_IsDriveRegistered("s:"));
            Assert::AreEqual(1, Iso9660_IsDriveRegistered("S"));
            Assert::AreEqual(1, Iso9660_IsDriveRegistered("s"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("T:"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("SS:"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("S :"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("1:"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered(""));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered(nullptr));

            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            Assert::AreEqual(1, Iso9660_IsDriveRegistered("S:"),
                             L"A drive with its disc ejected keeps its image, and so keeps its letter.");
            Assert::AreEqual(0, Iso9660_IsPathPresent("S:\\DATA\\NESTED.BIN"),
                             L"With no disc in the drive, the letter carries no path.");

            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Assert::AreEqual(1, Iso9660_IsDriveRegistered("S:"));
            Assert::AreEqual(1, Iso9660_IsPathPresent("S:\\DATA\\NESTED.BIN"));
        }

        TEST_METHOD(UnboundImageClaimsNoDriveLetter)
        {
            Assert::IsTrue(RegisterClaimFixtureImage(nullptr) != 0, L"The fixture image must register.");

            Assert::AreEqual(0, Iso9660_IsDriveRegistered("S:"));
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("C:"));
            Assert::AreEqual(1u, Iso9660_GetRegisteredDrives(),
                             L"The mask names the image's drive slot, which an unbound image has too.");
            Assert::AreEqual(1, Iso9660_IsPathPresent("DATA\\NESTED.BIN"),
                             L"A path naming no letter is still answered by the unbound disc.");
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter("S:"),
                             L"An unbound image belongs to no letter's mask.");
        }

        TEST_METHOD(DrivesBoundToLetterAnswersTheMaskOfTheLetter)
        {
            unsigned int dwHandle = RegisterClaimFixtureImage("S:");
            Assert::IsTrue(dwHandle != 0, L"The fixture image must register on S:.");

            Assert::AreEqual(dwHandle, Iso9660_GetDrivesBoundToLetter("S:"));
            Assert::AreEqual(dwHandle, Iso9660_GetDrivesBoundToLetter("s:"));
            Assert::AreEqual(dwHandle, Iso9660_GetDrivesBoundToLetter("S"));
            Assert::AreEqual(dwHandle, Iso9660_GetDrivesBoundToLetter("s"));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter("T:"));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter("SS:"));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter("S :"));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter("1:"));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter(""));
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, Iso9660_GetDrivesBoundToLetter(nullptr));

            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            Assert::AreEqual(dwHandle, Iso9660_GetDrivesBoundToLetter("S:"),
                             L"The mask counts registered images, so the ejected disc stays in it.");
            Assert::AreEqual((uint32_t)ISO9660_NO_DRIVES, dwHandle & Iso9660_GetInsertedDiscs(),
                             L"The live set of the letter is its mask anded with the inserted drives.");

            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);
            Assert::AreEqual(dwHandle, dwHandle & Iso9660_GetInsertedDiscs());
        }

        TEST_METHOD(DrivesBoundToLetterAnswersEveryDriveOfAMultiDiscLetter)
        {
            unsigned int dwFirst = RegisterClaimFixtureImage("D:");
            Assert::IsTrue(dwFirst == 1, L"The first image takes the first drive.");
            unsigned int dwSecond = RegisterClaimFixtureImage("D:");
            Assert::IsTrue(dwSecond == 2, L"The second image takes the next drive.");
            Assert::IsTrue(RegisterClaimFixtureImage("E:") == 4, L"An image of another letter rides beside them.");

            Assert::AreEqual(dwFirst | dwSecond, Iso9660_GetDrivesBoundToLetter("D:"));
            Assert::AreEqual(dwFirst | dwSecond | 4u, Iso9660_GetRegisteredDrives(),
                             L"Every registered drive is in the registered mask, the letter query answers one letter's share of it.");

            Iso9660_InsertDiscs(dwSecond);
            Assert::AreEqual(dwSecond, Iso9660_GetDrivesBoundToLetter("D:") & Iso9660_GetInsertedDiscs(),
                             L"The letter keeps both drives registered and has one of them inserted.");
            Assert::AreEqual(dwFirst | dwSecond, Iso9660_GetDrivesBoundToLetter("D:"),
                             L"Ejecting the disc takes it out of the inserted drives, not out of the letter.");
        }

        TEST_METHOD(RegistrationRefusesTheDrivePastTheLastDriveBit)
        {
            std::vector<uint8_t> rgIso = BuildIsoImage(MakeNestedFixtureFiles(), MakeFixtureSpec("FULL"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\full.iso";
            Assert::IsTrue(WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()));

            unsigned int dwRegisteredMask = ISO9660_NO_DRIVES;
            for (int iDrive = 0; iDrive < 32; iDrive++)
            {
                unsigned int dwHandle = Iso9660_RegisterImage(strImagePath.c_str(), nullptr);
                Assert::IsTrue(dwHandle != 0, L"Every drive bit up to the last one must register.");
                dwRegisteredMask |= dwHandle;
            }
            Assert::AreEqual(ISO9660_ALL_DRIVES, dwRegisteredMask, L"Thirty-two images fill every drive bit.");
            Assert::AreEqual(ISO9660_ALL_DRIVES, Iso9660_GetRegisteredDrives());

            Assert::IsTrue(Iso9660_RegisterImage(strImagePath.c_str(), nullptr) == 0,
                           L"There is no drive left for a 33rd image, so the registration is refused.");
            Assert::IsTrue(Iso9660_RegisterImage(strImagePath.c_str(), "S:") == 0,
                           L"A letter cannot buy a drive the mask has none of.");
            Assert::AreEqual(ISO9660_ALL_DRIVES, Iso9660_GetRegisteredDrives(),
                             L"The refused registration registers nothing.");
        }

        TEST_METHOD(FilePointerAnswersTheFileBytesInsideTheLoadedImage)
        {
            Assert::IsTrue(RegisterClaimFixtureImage("S:") != 0, L"The fixture image must register on S:.");

            const std::string strNested = "nested payload bytes";
            unsigned long long ullSize = 0x5A5A5A5Au;
            const unsigned char* pBytes = Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", &ullSize);
            Assert::IsTrue(pBytes != nullptr, L"The image carries the nested file.");
            Assert::AreEqual((unsigned long long)strNested.size(), ullSize,
                             L"The answer names the bytes the record records.");
            Assert::IsTrue(memcmp(pBytes, strNested.data(), strNested.size()) == 0,
                           L"The bytes are the file's own bytes.");

            const unsigned char* pAgain = Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", &ullSize);
            Assert::AreEqual((const void*)pBytes, (const void*)pAgain,
                             L"A re-ask answers the same bytes, so a caller working a file in steps reads in place.");

            std::vector<unsigned char> rgCopied(strNested.size(), 0u);
            Assert::AreEqual(strNested.size(),
                             Iso9660_ReadWholeFile("S:\\DATA\\NESTED.BIN", rgCopied.data(), rgCopied.size()),
                             L"The whole-file copy reads the same bytes.");
            Assert::IsTrue(memcmp(pBytes, rgCopied.data(), rgCopied.size()) == 0,
                           L"The in-place bytes and the copied bytes agree.");

            const std::string strAll = "ALL ON DISK ONE\n";
            ullSize = 0;
            const unsigned char* pAll = Iso9660_GetFilePointer("ALL.TXT", &ullSize);
            Assert::IsTrue(pAll != nullptr, L"The merged search carries the name.");
            Assert::AreEqual((unsigned long long)strAll.size(), ullSize);
            Assert::IsTrue(memcmp(pAll, strAll.data(), strAll.size()) == 0);
        }

        TEST_METHOD(FilePointerRefusesWhatItCannotHandOutInPlace)
        {
            Assert::IsTrue(RegisterClaimFixtureImage("S:") != 0, L"The fixture image must register on S:.");

            unsigned long long ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\NOPE.SMK", &ullSize) == nullptr,
                           L"A path no inserted image carries answers no bytes.");
            Assert::AreEqual(0ull, ullSize, L"A refused call answers no size.");

            ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\DATA", &ullSize) == nullptr,
                           L"A directory's bytes belong to the enumeration calls.");
            Assert::AreEqual(0ull, ullSize);

            Assert::IsTrue(Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", nullptr) == nullptr,
                           L"A call with no place to answer the size is refused.");

            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);
            ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", &ullSize) == nullptr,
                           L"A drive with no disc inserted answers no bytes.");
            Assert::AreEqual(0ull, ullSize);
        }

        TEST_METHOD(FilePointerAnswersNothingAfterTheImageIsReleased)
        {
            Assert::IsTrue(RegisterClaimFixtureImage("S:") != 0, L"The fixture image must register on S:.");

            unsigned long long ullSize = 0;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", &ullSize) != nullptr);

            Iso9660_Shutdown();

            ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\DATA\\NESTED.BIN", &ullSize) == nullptr,
                           L"A released image answers no bytes.");
            Assert::AreEqual(0, Iso9660_IsDriveRegistered("S:"));
        }
    };

    TEST_CLASS(Iso9660RecordFlagTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        TEST_METHOD_INITIALIZE(OpenFlagFixture)
        {
            Iso9660_Initialize();
            MakeFixtureDirectory(L"recordflags", m_strCaseDirectory);
        }

        TEST_METHOD_CLEANUP(CloseFlagFixture)
        {
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        unsigned int RegisterFlaggedFileImage(const char* pszPath, uint8_t byFileFlags)
        {
            std::vector<FixtureFile> rgFiles;
            FixtureFile recFile = MakeFixtureFile(pszPath, "flags payload bytes", "");
            recFile.byFileFlags = byFileFlags;
            rgFiles.push_back(recFile);
            rgFiles.push_back(MakeFixtureFile("DATA\\PLAIN.BIN", "plain payload bytes", ""));

            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("FLAGS"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\flags.iso";
            if (!WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), "S:");
        }

        TEST_METHOD(MultiExtentFlagIsTheHighestBitOfTheFlagsByte)
        {
            Assert::IsTrue(RegisterFlaggedFileImage("EXTENT.BIN", 0x80) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\EXTENT.BIN", &recInfo) == 1,
                           L"The image carries the flagged file.");
            Assert::AreEqual(1, recInfo.bIsMultiExtent, L"The 9.1.6 bit 7 record is the multi-extent record.");
            Assert::AreEqual(0, recInfo.bIsDirectory);
            Assert::AreEqual((unsigned long long)strlen("flags payload bytes"), recInfo.ullSizeOfFile,
                             L"A multi-extent record is answered as its own extent.");

            unsigned long long ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\EXTENT.BIN", &ullSize) == nullptr,
                           L"The bytes of a multi-extent record are not promised to sit back to back.");
            Assert::AreEqual(0ull, ullSize);

            Assert::IsTrue(Iso9660_fopen("S:\\EXTENT.BIN", "rb") == nullptr,
                           L"A handle reads one run of bytes, and this record names one extent of the file.");
            char rgDestination[64];
            Assert::AreEqual((unsigned long long)0,
                             (unsigned long long)Iso9660_ReadWholeFile("S:\\EXTENT.BIN", rgDestination, sizeof(rgDestination)),
                             L"The whole-file copy refuses a multi-extent record.");
        }

        TEST_METHOD(ProtectionBitIsNotAMultiExtentFlag)
        {
            Assert::IsTrue(RegisterFlaggedFileImage("PROTECT.BIN", 0x10) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\PROTECT.BIN", &recInfo) == 1,
                           L"The image carries the flagged file.");
            Assert::AreEqual(0, recInfo.bIsMultiExtent,
                             L"The 9.1.6 bit 4 record is a Protection record, not a multi-extent one.");

            unsigned long long ullSize = 0;
            const unsigned char* pBytes = Iso9660_GetFilePointer("S:\\PROTECT.BIN", &ullSize);
            Assert::IsTrue(pBytes != nullptr, L"A record carrying the Protection bit is an ordinary file.");
            Assert::AreEqual((unsigned long long)strlen("flags payload bytes"), ullSize);
            Assert::IsTrue(memcmp(pBytes, "flags payload bytes", strlen("flags payload bytes")) == 0);
        }

        unsigned int RegisterInterleavedFileImage(const char* pszPath, uint8_t byFileUnitSize,
                                                 uint8_t byGapSize, uint8_t byFileFlags)
        {
            std::vector<FixtureFile> rgFiles;
            FixtureFile recFile = MakeFixtureFile(pszPath, "interleaved payload bytes", "");
            recFile.byFileUnitSize = byFileUnitSize;
            recFile.byGapSize = byGapSize;
            recFile.byFileFlags = byFileFlags;
            rgFiles.push_back(recFile);
            rgFiles.push_back(MakeFixtureFile("DATA\\PLAIN.BIN", "plain payload bytes", ""));

            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("INTERLEAVE"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\interleave.iso";
            if (!WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), "S:");
        }

        TEST_METHOD(InterleavingComesFromTheFileUnitSize)
        {
            Assert::IsTrue(RegisterInterleavedFileImage("UNIT.BIN", 16, 16, 0x00) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\UNIT.BIN", &recInfo) == 1,
                           L"The image carries the record naming a unit.");
            Assert::AreEqual(1, recInfo.bIsInterleaved,
                             L"A record with a File Unit Size names a section recorded interleaved.");
            Assert::AreEqual(0, recInfo.bIsMultiExtent,
                             L"The 9.1.7 fields say nothing about the record's extent count.");

            ISO9660_FILE_INFORMATION recPlain = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATA\\PLAIN.BIN", &recPlain) == 1);
            Assert::AreEqual(0, recPlain.bIsInterleaved,
                             L"A record whose unit and gap are zero is not recorded interleaved.");

            unsigned long long ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\UNIT.BIN", &ullSize) == nullptr,
                           L"A section recorded in units separated by gaps is not a run of bytes to read in place.");
            Assert::AreEqual(0ull, ullSize);
            const unsigned char* pPlain = Iso9660_GetFilePointer("S:\\DATA\\PLAIN.BIN", &ullSize);
            Assert::IsTrue(pPlain != nullptr, L"The section naming no unit is answered in place.");
            Assert::AreEqual((unsigned long long)strlen("plain payload bytes"), ullSize);
        }

        TEST_METHOD(InterleavedSectionIsRefusedByEveryReadPath)
        {
            Assert::IsTrue(RegisterInterleavedFileImage("UNITREFUSAL.BIN", 16, 16, 0x00) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            Assert::IsTrue(Iso9660_fopen("S:\\UNITREFUSAL.BIN", "rb") == nullptr,
                           L"A handle reads one run of bytes, which a unit-separated section is not.");
            char rgDestination[64];
            Assert::AreEqual((unsigned long long)0,
                             (unsigned long long)Iso9660_ReadWholeFile("S:\\UNITREFUSAL.BIN", rgDestination, sizeof(rgDestination)),
                             L"The whole-file copy refuses a section recorded in units.");
            unsigned long long ullSize = 0x5A5A5A5Au;
            Assert::IsTrue(Iso9660_GetFilePointer("S:\\UNITREFUSAL.BIN", &ullSize) == nullptr);
            Assert::AreEqual(0ull, ullSize);

            ISO9660_FILE* file = Iso9660_fopen("S:\\DATA\\PLAIN.BIN", "rb");
            Assert::IsTrue(file != nullptr, L"A record naming no unit opens.");
            char rgPlain[32];
            Assert::AreEqual((unsigned long long)strlen("plain payload bytes"),
                             (unsigned long long)Iso9660_ReadWholeFile("S:\\DATA\\PLAIN.BIN", rgPlain, sizeof(rgPlain)),
                             L"A record naming no unit is copied whole.");
            Assert::IsTrue(Iso9660_fclose(file) == 0);
        }

        TEST_METHOD(GapSizeWithNoUnitIsNotAnInterleavedSection)
        {
            Assert::IsTrue(RegisterInterleavedFileImage("GAPONLY.BIN", 0, 16, 0x00) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\GAPONLY.BIN", &recInfo) == 1);
            Assert::AreEqual(0, recInfo.bIsInterleaved,
                             L"9.1.7 names the unit as the section's marker, and the record names none.");

            unsigned long long ullSize = 0;
            const unsigned char* pBytes = Iso9660_GetFilePointer("S:\\GAPONLY.BIN", &ullSize);
            Assert::IsTrue(pBytes != nullptr, L"Section bytes with no unit named sit in a run.");
            Assert::AreEqual((unsigned long long)strlen("interleaved payload bytes"), ullSize);
        }

        TEST_METHOD(RecordBitIsNotAnInterleavingFlag)
        {
            Assert::IsTrue(RegisterInterleavedFileImage("RECORDED.BIN", 0, 0, 0x08) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\RECORDED.BIN", &recInfo) == 1,
                           L"The image carries the record carrying bit 3.");
            Assert::AreEqual(0, recInfo.bIsInterleaved,
                             L"9.1.6 bit 3 is the Record bit, which names no interleaving.");

            unsigned long long ullSize = 0;
            const unsigned char* pBytes = Iso9660_GetFilePointer("S:\\RECORDED.BIN", &ullSize);
            Assert::IsTrue(pBytes != nullptr, L"A record carrying bit 3 is an ordinary contiguous file.");
            Assert::AreEqual((unsigned long long)strlen("interleaved payload bytes"), ullSize);
            Assert::IsTrue(memcmp(pBytes, "interleaved payload bytes", strlen("interleaved payload bytes")) == 0);
        }

        TEST_METHOD(DirectoryFlagIsBitOneOfTheFlagsByte)
        {
            Assert::IsTrue(RegisterFlaggedFileImage("FLAGGED.BIN", 0x00) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recDirectory = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATA", &recDirectory) == 1,
                           L"The image carries the nested directory.");
            Assert::AreEqual(1, recDirectory.bIsDirectory, L"The 9.1.6 bit 1 record is the directory record.");
            Assert::AreEqual(0, recDirectory.bIsMultiExtent,
                             L"9.1.6 requires a directory record to leave its multi-extent bit zero.");

            ISO9660_FILE_INFORMATION recFile = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATA\\PLAIN.BIN", &recFile) == 1,
                           L"The image carries the plain file.");
            Assert::AreEqual(0, recFile.bIsDirectory, L"A file record carries no directory bit.");
            Assert::AreEqual(0, recFile.bIsMultiExtent);
        }
    };

    TEST_CLASS(Iso9660RecordDateTests)
    {
    public:

        std::wstring m_strCaseDirectory;

        TEST_METHOD_INITIALIZE(OpenDateFixture)
        {
            Iso9660_Initialize();
            MakeFixtureDirectory(L"recorddate", m_strCaseDirectory);
        }

        TEST_METHOD_CLEANUP(CloseDateFixture)
        {
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        unsigned int RegisterOffsetFileImage(const char* pszPath, uint8_t byGmtOffset)
        {
            std::vector<FixtureFile> rgFiles;
            FixtureFile recFile = MakeFixtureFile(pszPath, "dated payload bytes", "");
            recFile.byGmtOffset = byGmtOffset;
            rgFiles.push_back(recFile);
            rgFiles.push_back(MakeFixtureFile("DATELESS.BIN", "plain payload bytes", ""));

            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("DATES"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\dates.iso";
            if (!WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()))
            {
                return 0;
            }
            return Iso9660_RegisterImage(strImagePath.c_str(), "S:");
        }

        TEST_METHOD(RecordingDateAnswersTheSevenBytesOf9Point1Point5)
        {
            Assert::IsTrue(RegisterOffsetFileImage("DATED.BIN", 0xFC) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recInfo = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATED.BIN", &recInfo) == 1,
                           L"The image carries the dated file.");
            Assert::AreEqual(1998u, recInfo.recRecordingTime.Year, L"The first date byte counts years from 1900.");
            Assert::AreEqual(11u, recInfo.recRecordingTime.Month);
            Assert::AreEqual(4u, recInfo.recRecordingTime.Day);
            Assert::AreEqual(8u, recInfo.recRecordingTime.Hour);
            Assert::AreEqual(7u, recInfo.recRecordingTime.Minute);
            Assert::AreEqual(50u, recInfo.recRecordingTime.Second);
            Assert::AreEqual(1, recInfo.recRecordingTime.bCarriesGmtOffset);
            Assert::AreEqual(-4, recInfo.recRecordingTime.iGmtOffsetInQuartersOfAnHour,
                             L"0xFC is the signed -4 of 7.1.2, four quarters of an hour west of GMT.");
        }

        TEST_METHOD(RecordingDateNamesNoOffsetWhenTheSeventhByteIsZero)
        {
            Assert::IsTrue(RegisterOffsetFileImage("OFFSET.BIN", 0x30) != 0,
                           L"The fixture image must register on S:.");
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            ISO9660_FILE_INFORMATION recOffset = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\OFFSET.BIN", &recOffset) == 1);
            Assert::AreEqual(1, recOffset.recRecordingTime.bCarriesGmtOffset);
            Assert::AreEqual(48, recOffset.recRecordingTime.iGmtOffsetInQuartersOfAnHour,
                             L"0x30 is a positive signed byte under 7.1.2 - 48 quarters, twelve hours east of GMT.");

            ISO9660_FILE_INFORMATION recPlain = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATELESS.BIN", &recPlain) == 1);
            Assert::AreEqual(0, recPlain.recRecordingTime.bCarriesGmtOffset,
                             L"A zero seventh byte names no offset.");
            Assert::AreEqual(0, recPlain.recRecordingTime.iGmtOffsetInQuartersOfAnHour);
        }

        TEST_METHOD(DottedNamesResolveByTheRecordsOf6Point8Point2)
        {
            std::vector<FixtureFile> rgFiles;
            rgFiles.push_back(MakeFixtureFile("ROOTFILE.BIN", "root payload bytes", ""));
            rgFiles.push_back(MakeFixtureFile("DATA\\NESTED.BIN", "nested payload bytes", ""));

            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("DOTS"));
            std::wstring strImagePath = m_strCaseDirectory + L"\\dots.iso";
            Assert::IsTrue(WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()));
            Assert::IsTrue(Iso9660_RegisterImage(strImagePath.c_str(), "S:") != 0);
            Iso9660_InsertDiscs(ISO9660_ALL_DRIVES);

            Assert::IsTrue(Iso9660_IsPathPresent("S:\\DATA\\..\\ROOTFILE.BIN") == 1,
                           L"A parent record step out of DATA reaches the root's file.");
            Assert::IsTrue(Iso9660_IsPathPresent("S:\\.\\DATA\\NESTED.BIN") == 1,
                           L"A self record step names the root it stands for.");
            Assert::IsTrue(Iso9660_IsPathPresent("S:\\DATA\\.\\NESTED.BIN") == 1);

            ISO9660_FILE_INFORMATION recFromParent = {};
            ISO9660_FILE_INFORMATION recFromRoot = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATA\\..\\ROOTFILE.BIN", &recFromParent) == 1);
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\ROOTFILE.BIN", &recFromRoot) == 1);
            Assert::AreEqual(recFromRoot.ullSizeOfFile, recFromParent.ullSizeOfFile,
                             L"The parent record step answers the record the root's directory carries.");
            Assert::AreEqual(recFromRoot.dwStartBlock, recFromParent.dwStartBlock);

            ISO9660_FILE_INFORMATION recRootStep = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\..", &recRootStep) == 1,
                           L"The root's second record describes the root, so a step up from the root is the root.");
            Assert::AreEqual(1, recRootStep.bIsDirectory);

            ISO9660_FILE_INFORMATION recSelfStep = {};
            Assert::IsTrue(Iso9660_GetFileInformation("S:\\DATA\\.", &recSelfStep) == 1,
                           L"A directory's first record describes that directory.");
            Assert::AreEqual(1, recSelfStep.bIsDirectory);
        }
    };
}
