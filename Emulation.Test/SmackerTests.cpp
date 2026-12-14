#include "pch.h"
#include "CppUnitTest.h"
#include "SmackEmulation.h"
#include "SmackSound.h"
#include "libsmacker/smacker.h"
#include "SmackerMovieData.h"
#include "XAudio2System.h"
#include "mss.h"

#include "Iso9660TestFixture.h"

#include <windows.h>
#include <stdio.h>
#include <algorithm>
#include <vector>
#include <string>

#include "mss_extension.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace Iso9660TestFixture;

namespace EmulationTest
{
    TEST_CLASS(SmackerFrameLoopTests)
    {
        static constexpr u32 WMAN_WIDTH = 128u;
        static constexpr u32 WMAN_HEIGHT = 128u;
        static constexpr u32 WMAN_FRAMES = 80u;
        static constexpr s32 WMAN_HEADER_MILLISEC_PER_FRAME = -8333;
        static constexpr u32 WMAN_MILLISEC_PER_FRAME = 8333u;

        static constexpr u32 STRIP_WIDTHS = 3u;

        static constexpr u32 PLAIN_OPEN_FLAGS = SMACKALLFRAMES | SMACKVIDEO | SMACKSCALEDOUBLING;

        std::string mMoviePath;

        void WriteMovieFile(const char* pName)
        {
            mMoviePath = MakeFixtureFilePath(pName);
            FILE* File = nullptr;
            Assert::IsTrue(fopen_s(&File, mMoviePath.c_str(), "wb") == 0 && File != nullptr);
            const size_t Written = fwrite(smkWMANMovieBytes, 1, sizeof(smkWMANMovieBytes), File);
            fclose(File);
            Assert::AreEqual(sizeof(smkWMANMovieBytes), Written);
        }

        void RemoveMovieFile()
        {
            if (!mMoviePath.empty())
            {
                DeleteFileA(mMoviePath.c_str());
                mMoviePath.clear();
            }
        }

        Smack* OpenMovie(u32 dwOpenFlags)
        {
            Smack* pMovie = SmackOpen(const_cast<char*>(mMoviePath.c_str()), dwOpenFlags, 0u);
            Assert::IsTrue(pMovie != nullptr, L"the layer opened the movie");
            return pMovie;
        }

        smk_t* OpenDecoder()
        {
            smk_t* pDecoder = smk_open_file(mMoviePath.c_str(), SMK_MODE_DISK);
            Assert::IsTrue(pDecoder != nullptr, L"the decoder opened the movie");
            smk_enable_all(pDecoder, SMK_VIDEO_TRACK);
            Assert::AreEqual((int)SMK_MORE, (int)smk_first(pDecoder));
            return pDecoder;
        }

        static u32 ExpectedRecordSize(u32 dwWidth, u32 dwRows, u32 dwTableSize)
        {
            return ((((dwWidth * dwRows) >> 8) + 32u + 35u) & ~3u) + dwTableSize;
        }

    public:

        TEST_METHOD_CLEANUP(CleanUpMovie)
        {
            RemoveMovieFile();
        }

        TEST_METHOD(OpenReadsTheMovieAndSetsTheFirstFrameUp)
        {
            WriteMovieFile("smackerWmanOpen.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            Assert::AreEqual(WMAN_WIDTH, pMovie->Width);
            Assert::AreEqual(WMAN_HEIGHT, pMovie->Height);
            Assert::AreEqual(WMAN_FRAMES, pMovie->Frames);
            Assert::AreEqual(WMAN_HEADER_MILLISEC_PER_FRAME, pMovie->HeaderMillisecPerFrame);
            Assert::AreEqual(WMAN_MILLISEC_PER_FRAME, pMovie->MillisecPerFrame);
            Assert::AreEqual((u32)0, pMovie->NoVideo);
            Assert::AreEqual((u32)0, pMovie->FrameIndex);
            Assert::AreEqual((u32)0, (u32)(pMovie->FrameDataPointer - pMovie->FrameDataBuffer));
            Assert::AreEqual((u32)0, pMovie->CurrentFrameSize);
            Assert::IsTrue(pMovie->FrameChunkBase == pMovie->FrameDataPointer);
            Assert::IsTrue(pMovie->FrameChunkEnd > pMovie->FrameChunkBase);
            Assert::AreEqual(pMovie->FrameChunkSize,
                (u32)(pMovie->FrameChunkEnd - pMovie->FrameChunkBase));
            Assert::AreEqual((u32)1u, pMovie->PalettePresent);
            Assert::AreEqual((u32)1u, pMovie->NewPaletteThisFrame);
            Assert::AreEqual((u32)(pMovie->FrameTypeTable[0] & 1u), (u32)1u);
            Assert::IsTrue(pMovie->Backend.Decoder != nullptr, L"the layer opened its decoder");

            SmackClose(pMovie);
        }

        TEST_METHOD(DestinationForAnEightBitBufferTakesTheCallersPitch)
        {
            WriteMovieFile("smackerWmanDestination8.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            const SmackDestination* pRecord = pMovie->DestinationRecord;
            Assert::IsTrue(pRecord != nullptr);
            Assert::IsTrue(pMovie->DestinationPixelTable == nullptr,
                L"an 8 bit destination takes no palette to pixel table");
            Assert::AreEqual((u8)1, pRecord->Installed);
            Assert::AreEqual((u8)0, pRecord->ScaleDoubling);
            Assert::AreEqual((u8)0, pRecord->PixelFormat);
            Assert::IsTrue(pRecord->Buffer == Buffer.data());
            Assert::AreEqual(WMAN_WIDTH / 4u, pRecord->SourceColumns);
            Assert::AreEqual(WMAN_HEIGHT / 4u, pRecord->SourceRows);
            Assert::AreEqual(WMAN_WIDTH, pRecord->SourceWidth);
            Assert::AreEqual(WMAN_HEIGHT, pRecord->SourceHeight);
            Assert::AreEqual((s32)WMAN_WIDTH, pRecord->ColumnAdvance);
            Assert::AreEqual((s32)(STRIP_WIDTHS * WMAN_WIDTH), pRecord->StripAdvance);
            Assert::AreEqual((s32)(STRIP_WIDTHS * WMAN_WIDTH - 4u), pRecord->BlockAdvance);
            Assert::AreEqual((s32)(WMAN_WIDTH - WMAN_WIDTH + STRIP_WIDTHS * WMAN_WIDTH),
                pRecord->RowAdvance);
            Assert::AreEqual(ExpectedRecordSize(WMAN_WIDTH, WMAN_HEIGHT, 0u),
                pMovie->DestinationRecordSize);

            SmackClose(pMovie);
        }

        TEST_METHOD(DestinationForASixteenBitBufferTakesItsPixelTable)
        {
            WriteMovieFile("smackerWmanDestination16.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * 2u * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, Buffer.data(), SMACKBUFFER565);

            const SmackDestination* pRecord = pMovie->DestinationRecord;
            Assert::IsTrue(pRecord != nullptr);
            Assert::AreEqual((u8)0xC0, pRecord->PixelFormat);
            Assert::AreEqual((s32)(WMAN_WIDTH * 2u), pRecord->ColumnAdvance);
            Assert::AreEqual((s32)(STRIP_WIDTHS * WMAN_WIDTH * 2u), pRecord->StripAdvance);
            Assert::AreEqual((s32)(STRIP_WIDTHS * WMAN_WIDTH * 2u - 8u), pRecord->BlockAdvance);
            Assert::IsTrue(pMovie->DestinationPixelTable != nullptr);
            Assert::IsTrue((const u8*)pMovie->DestinationPixelTable ==
                (const u8*)pRecord + pMovie->DestinationRecordSize - 512u,
                L"the table sits at the end of the record's block");
            Assert::AreEqual(ExpectedRecordSize(WMAN_WIDTH, WMAN_HEIGHT, 512u),
                pMovie->DestinationRecordSize);

            SmackClose(pMovie);
        }

        TEST_METHOD(ZeroBufferTakesTheDestinationOffTheMovie)
        {
            WriteMovieFile("smackerWmanDestinationOff.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);
            Assert::IsTrue(pMovie->DestinationRecord != nullptr);
            const u32 ArenaWithDestination = pMovie->ArenaTop;
            const u32 RecordSize = pMovie->DestinationRecordSize;

            SmackToBuffer(pMovie, 0u, 0u, 0u, 0u, nullptr, 0u);
            Assert::IsTrue(pMovie->DestinationRecord == nullptr);
            Assert::AreEqual(ArenaWithDestination - RecordSize, pMovie->ArenaTop);
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            Assert::AreEqual((u32)1u, pMovie->FramesPlayed);
            Assert::AreEqual((u32)0, pMovie->FramesSkipped);
            Assert::AreEqual((u32)0, pMovie->FrameDecompressed);

            SmackClose(pMovie);
        }

        TEST_METHOD(SmallerDestinationReusesTheInstalledRecord)
        {
            WriteMovieFile("smackerWmanDestinationReuse.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> WideBuffer(WMAN_WIDTH * 2u * WMAN_HEIGHT, 0u);
            std::vector<u8> NarrowBuffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, NarrowBuffer.data(), 0u);
            const SmackDestination* pFirstRecord = pMovie->DestinationRecord;
            const u32 RecordSize = pMovie->DestinationRecordSize;
            const u32 ArenaWithEightBitDestination = pMovie->ArenaTop;

            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, WideBuffer.data(), 0u);
            Assert::IsTrue(pMovie->DestinationRecord == pFirstRecord,
                L"the wider 8 bit destination reused the installed record");
            Assert::AreEqual((s32)(WMAN_WIDTH * 2u), pMovie->DestinationRecord->ColumnAdvance);
            Assert::AreEqual(RecordSize, pMovie->DestinationRecordSize);
            Assert::AreEqual(ArenaWithEightBitDestination, pMovie->ArenaTop);
            Assert::IsTrue(pMovie->DestinationRecord->Buffer == WideBuffer.data());

            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, WideBuffer.data(), SMACKBUFFER565);
            Assert::IsTrue(pMovie->DestinationRecord != pFirstRecord,
                L"the 16 bit destination took a record of its own");
            Assert::AreEqual(RecordSize + 512u, pMovie->DestinationRecordSize);
            Assert::AreEqual(ArenaWithEightBitDestination + 512u, pMovie->ArenaTop);

            SmackClose(pMovie);
        }

        TEST_METHOD(FrameLoopWritesEachFrameIntoTheDestination)
        {
            WriteMovieFile("smackerWmanLoop.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            for (u32 dwFrame = 0; dwFrame < 12u; dwFrame++)
            {
                const u8* pIndices = smk_get_video(pDecoder);
                Assert::IsTrue(pIndices != nullptr);

                Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"the frame was not skipped");
                Assert::AreEqual(dwFrame + 1u, pMovie->FramesPlayed);
                Assert::AreEqual(dwFrame, pMovie->FrameIndex);
                Assert::AreEqual((u32)1u, pMovie->FrameDecompressed);

                for (u32 dwRow = 0; dwRow < WMAN_HEIGHT; dwRow++)
                {
                    const u8* pExpected = pIndices + dwRow * WMAN_WIDTH;
                    const u8* pActual = Buffer.data() + dwRow * WMAN_WIDTH;
                    Assert::IsTrue(memcmp(pExpected, pActual, WMAN_WIDTH) == 0,
                        L"the frame's pixels landed on the destination's rows");
                }

                SmackNextFrame(pMovie);
                Assert::AreEqual(dwFrame + 1u, pMovie->FrameIndex);
                if (dwFrame + 1u < 12u)
                {
                    Assert::AreEqual((int)SMK_MORE, (int)smk_next(pDecoder));
                }
            }

            Assert::AreEqual((u32)12u, pMovie->FramesPlayed);
            Assert::AreEqual((u32)0, pMovie->FramesSkipped);

            smk_close(pDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(DoubledRowsLayEveryFrameOnTwiceTheRows)
        {
            WriteMovieFile("smackerWmanDoubled.smk");
            Smack* pMovie = OpenMovie(SMACKALLFRAMES | SMACKVIDEO);

            Assert::AreEqual((u32)2u, pMovie->HeaderFlags & 6u);
            Assert::AreEqual(WMAN_HEIGHT * 2u, pMovie->Height);
            Assert::IsTrue((pMovie->OpenFlags & SMACKVIDEO) != 0u);
            Assert::IsTrue((pMovie->OpenFlags & SMACKSCALEDOUBLING) == 0u);

            std::vector<u8> Buffer(WMAN_WIDTH * 2u * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT * 2u, Buffer.data(), 0u);

            const SmackDestination* pRecord = pMovie->DestinationRecord;
            Assert::AreEqual(WMAN_HEIGHT, pRecord->SourceHeight);
            Assert::AreEqual(WMAN_HEIGHT / 4u, pRecord->SourceRows);
            Assert::AreEqual((s32)(WMAN_WIDTH * 2u), pRecord->ColumnAdvance);
            Assert::AreEqual((u8)0, pRecord->ScaleDoubling);

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            const u8* pIndices = smk_get_video(pMovie->Backend.Decoder);
            Assert::IsTrue(pIndices != nullptr);
            for (u32 dwRow = 0; dwRow < WMAN_HEIGHT; dwRow++)
            {
                const u8* pExpected = pIndices + dwRow * WMAN_WIDTH;
                const u8* pRow = Buffer.data() + dwRow * 2u * WMAN_WIDTH;
                Assert::IsTrue(memcmp(pExpected, pRow, WMAN_WIDTH) == 0,
                    L"the source row landed on its first destination row");
                Assert::IsTrue(memcmp(pExpected, pRow + WMAN_WIDTH, WMAN_WIDTH) == 0,
                    L"and on its double, the row right below it");
            }

            SmackClose(pMovie);
        }

        TEST_METHOD(InterlacedRowsStepOverEveryOtherDestinationRow)
        {
            WriteMovieFile("smackerWmanInterlaced.smk");
            Smack* pMovie = OpenMovie(SMACKALLFRAMES | SMACKSCALEDOUBLING);

            Assert::AreEqual((u32)4u, pMovie->HeaderFlags & 6u);
            Assert::AreEqual(WMAN_HEIGHT * 2u, pMovie->Height);
            Assert::IsTrue((pMovie->OpenFlags & SMACKSCALEDOUBLING) != 0u);
            Assert::IsTrue((pMovie->OpenFlags & SMACKVIDEO) == 0u);

            std::vector<u8> Buffer(WMAN_WIDTH * 2u * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT * 2u, Buffer.data(), 0u);

            const SmackDestination* pRecord = pMovie->DestinationRecord;
            Assert::AreEqual((u8)1, pRecord->ScaleDoubling);
            Assert::AreEqual(WMAN_HEIGHT, pRecord->SourceHeight);
            Assert::AreEqual((s32)WMAN_WIDTH, pRecord->ColumnAdvance);
            Assert::AreEqual((s32)(7u * WMAN_WIDTH), pRecord->StripAdvance);

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            const u8* pIndices = smk_get_video(pMovie->Backend.Decoder);
            Assert::IsTrue(pIndices != nullptr);
            for (u32 dwRow = 0; dwRow < WMAN_HEIGHT; dwRow++)
            {
                const u8* pExpected = pIndices + dwRow * WMAN_WIDTH;
                const u8* pRow = Buffer.data() + dwRow * 2u * WMAN_WIDTH;
                Assert::IsTrue(memcmp(pExpected, pRow, WMAN_WIDTH) == 0,
                    L"the source row landed on its first destination row");
                Assert::IsTrue(memcmp(pExpected, pRow + WMAN_WIDTH, WMAN_WIDTH) == 0,
                    L"and on its double, the row right below it");
            }

            SmackClose(pMovie);
        }

        TEST_METHOD(PaletteToPixelTablePacksTheMoviePaletteIntoTheDestinationFormat)
        {
            WriteMovieFile("smackerWmanPixelTable.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * 2u * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, Buffer.data(), SMACKBUFFER565);
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            Assert::AreEqual((u32)1u, pMovie->NewPaletteThisFrame);

            const u16* pTable = pMovie->DestinationPixelTable;
            Assert::IsTrue(pTable != nullptr);
            for (u32 dwColor = 0; dwColor < 256u; dwColor++)
            {
                const u8 Red = pMovie->Palette[dwColor * 3u];
                const u8 Green = pMovie->Palette[dwColor * 3u + 1u];
                const u8 Blue = pMovie->Palette[dwColor * 3u + 2u];
                const u16 Expected = (u16)(((Red >> 3) << 11) | ((Green >> 2) << 5) | (Blue >> 3));
                Assert::AreEqual(Expected, pTable[dwColor],
                    L"the 16 bit table packs red in bits 11 to 15, green in bits 5 to 10 and blue in bits 0 to 4");
            }

            const u8* pIndices = smk_get_video(pMovie->Backend.Decoder);
            Assert::IsTrue(pIndices != nullptr);
            const u16* pPixels = (const u16*)Buffer.data();
            for (u32 dwPixel = 0; dwPixel < WMAN_WIDTH * WMAN_HEIGHT; dwPixel += 977u)
            {
                Assert::AreEqual(pTable[pIndices[dwPixel]], pPixels[dwPixel],
                    L"the frame's pixels landed through the table");
            }

            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, Buffer.data(), SMACKBUFFER555);
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            pTable = pMovie->DestinationPixelTable;
            Assert::IsTrue(pTable != nullptr);
            for (u32 dwColor = 0; dwColor < 256u; dwColor++)
            {
                const u8 Red = pMovie->Palette[dwColor * 3u];
                const u8 Green = pMovie->Palette[dwColor * 3u + 1u];
                const u8 Blue = pMovie->Palette[dwColor * 3u + 2u];
                const u16 Expected = (u16)(((Green >> 3) << 10) | ((Red >> 3) << 5) | (Blue >> 3));
                Assert::AreEqual(Expected, pTable[dwColor],
                    L"the 15 bit table packs green in bits 10 to 14, red in bits 5 to 9 and blue in bits 0 to 4");
            }

            SmackClose(pMovie);
        }

        TEST_METHOD(ReversedDestinationWritesFromTheBottomRowUp)
        {
            WriteMovieFile("smackerWmanReversed.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), SMACKBUFFERREVERSED);

            const SmackDestination* pRecord = pMovie->DestinationRecord;
            Assert::IsTrue(pRecord->Buffer == Buffer.data() + (WMAN_HEIGHT - 1u) * WMAN_WIDTH);
            Assert::AreEqual(-(s32)WMAN_WIDTH, pRecord->ColumnAdvance);
            Assert::AreEqual(-(s32)(STRIP_WIDTHS * WMAN_WIDTH), pRecord->StripAdvance);
            Assert::AreEqual(-(s32)(STRIP_WIDTHS * WMAN_WIDTH + 4u), pRecord->BlockAdvance);
            Assert::AreEqual((s32)(WMAN_WIDTH - WMAN_WIDTH - (STRIP_WIDTHS + 2u) * WMAN_WIDTH),
                pRecord->RowAdvance);

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            const u8* pIndices = smk_get_video(pMovie->Backend.Decoder);
            Assert::IsTrue(pIndices != nullptr);
            for (u32 dwRow = 0; dwRow < WMAN_HEIGHT; dwRow++)
            {
                const u8* pExpected = pIndices + dwRow * WMAN_WIDTH;
                const u8* pActual = pRecord->Buffer - (ptrdiff_t)dwRow * (ptrdiff_t)WMAN_WIDTH;
                Assert::IsTrue(memcmp(pExpected, pActual, WMAN_WIDTH) == 0,
                    L"the frame's rows landed from the bottom row up");
            }

            SmackClose(pMovie);
        }

        TEST_METHOD(MovieLoopsBackToItsFirstFrame)
        {
            WriteMovieFile("smackerWmanLoopRound.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            Assert::AreEqual((u32)0, pMovie->HeaderFlags & 1u);
            for (u32 dwFrame = 0; dwFrame < WMAN_FRAMES; dwFrame++)
            {
                Assert::AreEqual(dwFrame, pMovie->FrameIndex);
                SmackNextFrame(pMovie);
            }
            Assert::AreEqual((u32)0, pMovie->FrameIndex,
                L"the movie wrapped back to its first frame");
            Assert::AreEqual((u32)0, (u32)(pMovie->FrameDataPointer - pMovie->FrameDataBuffer),
                L"and its frame data starts over at the front of the block");
            Assert::AreEqual((u32)0, pMovie->CurrentFrameSize,
                L"and a movie read in whole tracks no frame size of its own");

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            Assert::AreEqual((u32)1u, pMovie->FramesPlayed);

            SmackClose(pMovie);
        }

        TEST_METHOD(PacingArmsTheDeadlineAndKeepsTheMovieOffASpinningCore)
        {
            WriteMovieFile("smackerWmanPacing.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            Assert::AreEqual((s32)-1, pMovie->FrameDeadline);
            Assert::AreEqual((u32)1u, SmackWait(pMovie));
            Assert::IsTrue(pMovie->FrameDeadline != -1, L"the deadline was armed");
            Assert::AreEqual((u32)0, pMovie->MovieFinished);
            Assert::AreEqual((u32)1u, SmackWait(pMovie), L"the frame is not due yet");
            Assert::AreEqual((u32)0, pMovie->MovieFinished);

            SmackClose(pMovie);
        }

        TEST_METHOD(FrameLoopKeepsItsOwnStatistics)
        {
            WriteMovieFile("smackerWmanStatistics.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            for (u32 dwFrame = 0; dwFrame < 6u; dwFrame++)
            {
                SmackDoFrame(pMovie);
                Sleep(5);
                SmackNextFrame(pMovie);
            }

            Assert::AreEqual((u32)6u, pMovie->FramesPlayed);
            Assert::AreEqual((u32)0, pMovie->FramesSkipped);
            Assert::IsTrue(pMovie->DecompressTime != 0u,
                L"the frame loop accounted its decompressing");
            Assert::AreEqual((u32)0, pMovie->FramePaceStamp,
                L"the frame pace stamp is cleared by the accounting");
            Assert::IsTrue(pMovie->SlowestFrameTime != 0u,
                L"the intervals between the frames asked for were measured");
            Assert::IsTrue(pMovie->SlowestFrameTime >= pMovie->SecondSlowestFrameTime);
            Assert::IsTrue(pMovie->SlowestFrameIndex != pMovie->SecondSlowestFrameIndex);
            Assert::IsTrue(pMovie->SecondSlowestFrameIndex < pMovie->Frames);

            SmackClose(pMovie);
        }
    };

    TEST_CLASS(SmackerSeekAndColourTests)
    {
        static constexpr u32 WMAN_WIDTH = 128u;
        static constexpr u32 WMAN_HEIGHT = 128u;
        static constexpr u32 WMAN_FRAMES = 80u;
        static constexpr u32 WMAN_MILLISEC_PER_FRAME = 8333u;
        static constexpr u32 WMAN_FILE_SIZE = 58292u;
        static constexpr u32 PLAIN_OPEN_FLAGS = SMACKALLFRAMES | SMACKVIDEO | SMACKSCALEDOUBLING;

        std::string mMoviePath;

        void WriteMovieBytes(const char* pName, const unsigned char* pData, size_t cbSize)
        {
            mMoviePath = MakeFixtureFilePath(pName);
            FILE* File = nullptr;
            Assert::IsTrue(fopen_s(&File, mMoviePath.c_str(), "wb") == 0 && File != nullptr);
            const size_t Written = fwrite(pData, 1, cbSize, File);
            fclose(File);
            Assert::AreEqual(cbSize, Written);
        }

        void WriteMovieFile(const char* pName)
        {
            WriteMovieBytes(pName, smkWMANMovieBytes, sizeof(smkWMANMovieBytes));
        }

        void RemoveMovieFile()
        {
            if (!mMoviePath.empty())
            {
                DeleteFileA(mMoviePath.c_str());
                mMoviePath.clear();
            }
        }

        Smack* OpenMovie(u32 dwOpenFlags)
        {
            Smack* pMovie = SmackOpen(const_cast<char*>(mMoviePath.c_str()), dwOpenFlags, 0u);
            Assert::IsTrue(pMovie != nullptr, L"the layer opened the movie");
            return pMovie;
        }

        smk_t* OpenDecoder()
        {
            smk_t* pDecoder = smk_open_file(mMoviePath.c_str(), SMK_MODE_DISK);
            Assert::IsTrue(pDecoder != nullptr, L"the decoder opened the movie");
            smk_enable_all(pDecoder, SMK_VIDEO_TRACK);
            Assert::AreEqual((int)SMK_MORE, (int)smk_first(pDecoder));
            return pDecoder;
        }

        static void SeekDecoderTo(smk_t* pDecoder, u32 dwFrame)
        {
            Assert::AreEqual((int)SMK_DONE, (int)smk_seek_frame(pDecoder, dwFrame));
            unsigned long dwDecoderFrame = 0u;
            unsigned long dwDecoderFrames = 0u;
            double dwMicrosecondsPerFrame = 0.0;
            smk_info_all(pDecoder, &dwDecoderFrame, &dwDecoderFrames, &dwMicrosecondsPerFrame);
            Assert::AreEqual(dwFrame, (u32)dwDecoderFrame);
        }

        static void ReadFrameSizes(std::vector<u32>& rSizes)
        {
            rSizes.resize(WMAN_FRAMES);
            for (u32 dwFrame = 0; dwFrame < WMAN_FRAMES; dwFrame++)
            {
                const u32 Size = *(const u32*)(smkWMANMovieBytes + 104 + 4 * dwFrame) & 0xFFFFFFFCu;
                rSizes[dwFrame] = Size;
            }
        }

    public:

        TEST_METHOD_CLEANUP(CleanUpMovie)
        {
            RemoveMovieFile();
        }

        TEST_METHOD(GotoLandsOnTheFrameTheCallerNumbers)
        {
            WriteMovieFile("smackerWmanGoto.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            SmackGoto(pMovie, 12u);
            Assert::AreEqual((u32)11u, pMovie->FrameIndex, L"the caller's frame 12 is the movie's frame 11");

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"the frame was decompressed");
            Assert::AreEqual((u32)1u, pMovie->FramesPlayed);

            SeekDecoderTo(pDecoder, 11u);
            const u8* pIndices = smk_get_video(pDecoder);
            Assert::IsTrue(pIndices != nullptr);
            for (u32 dwRow = 0; dwRow < WMAN_HEIGHT; dwRow++)
            {
                Assert::IsTrue(memcmp(pIndices + dwRow * WMAN_WIDTH, Buffer.data() + dwRow * WMAN_WIDTH, WMAN_WIDTH) == 0,
                    L"the sought frame landed on the destination");
            }

            smk_close(pDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(GotoDecodesTheFrameItLandsOnAndNotTheFramesItSkips)
        {
            WriteMovieFile("smackerWmanGotoJump.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pJumpDecoder = OpenDecoder();
            smk_t* pWalkDecoder = OpenDecoder();

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);

            for (u32 iFrame = 1u; iFrame <= 11u; iFrame++)
            {
                Assert::AreEqual((u32)0u, SmackDoFrame(pMovie), L"the frame plays");
                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pJumpDecoder));
                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pWalkDecoder));
                SmackNextFrame(pMovie);
            }

            SmackGoto(pMovie, 18u);
            Assert::AreEqual((u32)17u, pMovie->FrameIndex, L"the caller's frame 18 is the movie's frame 17");
            Assert::AreEqual((u32)11u, pMovie->FramesPlayed, L"the jump decompressed no frame");

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"the jumped frame decompresses");
            Assert::AreEqual((u32)12u, pMovie->FramesPlayed, L"the jumped frame is the frame the loop draws");

            SeekDecoderTo(pJumpDecoder, 17u);
            const u8* pJumpedFrame = smk_get_video(pJumpDecoder);
            Assert::IsTrue(pJumpedFrame != nullptr);
            Assert::IsTrue(memcmp(Buffer.data(), pJumpedFrame, Buffer.size()) == 0,
                L"the jumped frame is the frame sought to on its own");

            for (u32 iFrame = 12u; iFrame <= 17u; iFrame++)
            {
                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pWalkDecoder));
            }
            const u8* pWalkedFrame = smk_get_video(pWalkDecoder);
            Assert::IsTrue(pWalkedFrame != nullptr);
            Assert::IsTrue(memcmp(Buffer.data(), pWalkedFrame, Buffer.size()) != 0,
                L"the jumped frame carries the picture it jumped from, not the frames it jumped over");

            smk_close(pJumpDecoder);
            smk_close(pWalkDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(GotoIgnoresTheFrameTheMovieIsAlreadyOn)
        {
            WriteMovieFile("smackerWmanGotoSame.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            SmackGoto(pMovie, 12u);
            Assert::AreEqual((u32)11u, pMovie->FrameIndex);
            Assert::AreEqual((u32)0u, pMovie->MovieFinished, L"the seek cleared the movie's late flag");
            const u32 ArenaTop = pMovie->ArenaTop;

            SmackGoto(pMovie, 12u);
            Assert::AreEqual((u32)11u, pMovie->FrameIndex);
            Assert::AreEqual((u32)0, pMovie->FramesPlayed, L"no frame was decompressed by the seek that had nothing to do");
            Assert::AreEqual(ArenaTop, pMovie->ArenaTop, L"the seek that had nothing to do allocated nothing");

            SmackClose(pMovie);
        }

        TEST_METHOD(ColorTransMovesEveryIndexThroughTheTranslation)
        {
            WriteMovieFile("smackerWmanTrans.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            u8 Translation[256];
            for (u32 dwColor = 0; dwColor < 256u; dwColor++)
            {
                Translation[dwColor] = (u8)((dwColor + 7u) & 0xFFu);
            }

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);
            SmackColorTrans(pMovie, Translation);

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            const u8* pIndices = smk_get_video(pDecoder);
            Assert::IsTrue(pIndices != nullptr);
            for (u32 dwPixel = 0; dwPixel < WMAN_WIDTH * WMAN_HEIGHT; dwPixel++)
            {
                Assert::AreEqual((u8)Translation[pIndices[dwPixel]], (u8)Buffer[dwPixel],
                    L"the destination shows the index the translation names");
            }

            SmackNextFrame(pMovie);
            Assert::AreEqual((int)SMK_MORE, (int)smk_next(pDecoder));
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            pIndices = smk_get_video(pDecoder);
            for (u32 dwPixel = 0; dwPixel < WMAN_WIDTH * WMAN_HEIGHT; dwPixel++)
            {
                Assert::AreEqual((u8)Translation[pIndices[dwPixel]], (u8)Buffer[dwPixel],
                    L"the next frame goes through the same translation");
            }

            smk_close(pDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(ColorRemapShowsTheMovieInTheNewPalette)
        {
            WriteMovieFile("smackerWmanRemap.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            u8 NewPalette[256 * 3];
            for (u32 dwColor = 0; dwColor < 256u; dwColor++)
            {
                NewPalette[dwColor * 3u] = (u8)(dwColor * 7u);
                NewPalette[dwColor * 3u + 1u] = (u8)(dwColor * 13u);
                NewPalette[dwColor * 3u + 2u] = (u8)(dwColor * 5u);
            }
            SmackColorRemap(pMovie, NewPalette, 256u, SMACKPALTYPE_DEFAULT);
            Assert::IsTrue(memcmp(pMovie->Palette, NewPalette, sizeof(NewPalette)) == 0,
                L"the movie took the palette the caller gave");
            Assert::AreEqual((u32)1u, pMovie->PalettePresent);

            const u32 dwSize = WMAN_WIDTH * WMAN_HEIGHT * 2u;
            std::vector<u8> Buffer(dwSize, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH * 2u, WMAN_HEIGHT, Buffer.data(), SMACKBUFFER565);

            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            const u8* pIndices = smk_get_video(pDecoder);
            Assert::IsTrue(pIndices != nullptr);
            const u16* pPixels = (const u16*)Buffer.data();
            for (u32 dwPixel = 0; dwPixel < WMAN_WIDTH * WMAN_HEIGHT; dwPixel++)
            {
                const u8* pColor = NewPalette + pIndices[dwPixel] * 3u;
                const u16 Expected = (u16)((((pColor[0] >> 3) << 11) | ((pColor[1] >> 2) << 5) | (pColor[2] >> 3)) & 0xFFFFu);
                Assert::AreEqual((u32)Expected, (u32)pPixels[dwPixel],
                    L"the movie shows the palette the caller gave, packed for the destination");
            }

            smk_close(pDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(GetInfoReadsTheMovieFileInformation)
        {
            WriteMovieFile("smackerWmanInfo.smk");
            SmackInfo Info = {};
            Assert::AreEqual((u32)1u, SmackGetInfo(const_cast<char*>(mMoviePath.c_str()), &Info));

            std::vector<u32> Sizes;
            ReadFrameSizes(Sizes);
            u32 Total = 0u;
            u32 Largest = 0u;
            for (u32 dwFrame = 0; dwFrame < WMAN_FRAMES; dwFrame++)
            {
                Total += Sizes[dwFrame];
                if (Sizes[dwFrame] > Largest)
                {
                    Largest = Sizes[dwFrame];
                }
            }

            Assert::AreEqual((u32)2u, Info.version, L"the file's version, from its signature");
            Assert::AreEqual(WMAN_WIDTH, Info.width);
            Assert::AreEqual(WMAN_HEIGHT, Info.height);
            Assert::AreEqual(WMAN_FRAMES, Info.frames);
            Assert::AreEqual(WMAN_MILLISEC_PER_FRAME / 100u, Info.millisecPerFrame, L"the frame duration in milliseconds");
            Assert::AreEqual(WMAN_MILLISEC_PER_FRAME % 100u, Info.millisecPerFrameFrac, L"the hundredths of a millisecond the header stores");
            Assert::AreEqual((u32)12u, Info.framesPerSec, L"the frames a second comes out to");
            Assert::AreEqual((u32)0u, Info.framesPerSecFrac);
            Assert::AreEqual(Total / WMAN_FRAMES, Info.averageFrameSize);
            Assert::AreEqual(Largest, Info.largestFrameSize);
            Assert::AreEqual((u32)0u, Info.ringFrame, L"the file header's ring frame bit");
            Assert::AreEqual(WMAN_FILE_SIZE, Info.fileSize);
            Assert::AreEqual((u32)0u, Info.trackFreq, L"the movie has no sound tracks, so its first track has no rate");
            Assert::AreEqual((u32)8u, Info.trackBits);
            Assert::AreEqual((u32)0u, Info.trackStereo);
            Assert::AreEqual((u32)(((unsigned long long)Total * 100000ull) / ((unsigned long long)WMAN_FRAMES * WMAN_MILLISEC_PER_FRAME + 1ull)),
                Info.minimumSpeed, L"the bytes a second of the movie asks for");

            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            Assert::AreEqual(WMAN_WIDTH, pMovie->Width);
            Assert::AreEqual(Info.largestFrameSize, pMovie->LargestFrameSize, L"the largest frame the open walks out of the same table");
            Assert::AreEqual(Info.averageFrameSize, pMovie->AverageFrameSize);
            SmackClose(pMovie);
        }

        TEST_METHOD(GetInfoRefusesAFileThatIsNotAMovie)
        {
            static const unsigned char NotAMovie[] = { 'N', 'O', 'T', 'S', 'M', 'K' };
            WriteMovieBytes("smackerNotAMovie.smk", NotAMovie, sizeof(NotAMovie));
            SmackInfo Info = {};
            Assert::AreEqual((u32)0u, SmackGetInfo(const_cast<char*>(mMoviePath.c_str()), &Info));
        }

        TEST_METHOD(SummaryReportsTheStatisticsTheFrameLoopKept)
        {
            WriteMovieFile("smackerWmanSummary.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            std::vector<u8> Buffer(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, Buffer.data(), 0u);
            for (u32 dwFrame = 0; dwFrame < 6u; dwFrame++)
            {
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
                SmackNextFrame(pMovie);
            }

            SmackSum Sum = {};
            SmackSummary(pMovie, &Sum);
            Assert::AreEqual((u32)6u, Sum.FramesPlayed);
            Assert::AreEqual((u32)0u, Sum.FramesSkipped);
            Assert::AreEqual(WMAN_MILLISEC_PER_FRAME, Sum.MillisecPerFrame);
            Assert::AreEqual((u32)6u * (WMAN_MILLISEC_PER_FRAME / 100u), Sum.TotalPlaybackTime);
            Assert::AreEqual(pMovie->TimeToOpen, Sum.TimeToOpen, L"the open's own measured time");
            Assert::AreEqual(pMovie->DecompressTime, Sum.TimeToDecompress, L"the frames' decompress time the frame loop accumulated");
            Assert::AreEqual(pMovie->SoundServiceTime, Sum.TimeToRead);
            Assert::AreEqual(pMovie->SlowestFrameTime, Sum.SlowestFrameTime);
            Assert::AreEqual(pMovie->SecondSlowestFrameTime, Sum.SecondSlowestFrameTime);
            Assert::AreEqual(pMovie->LargestFrameSize, (u32)952u, L"the largest frame the open walked out of the frame table");
            Assert::AreEqual(pMovie->OneSecondDataSum, Sum.HighestDataRate);
            Assert::AreEqual(pMovie->HighestDataRateFrame, Sum.HighestDataRateFrame);
            Assert::AreEqual(pMovie->AverageFrameSize, Sum.AverageFrameSize);
            Assert::AreEqual(pMovie->HighestMemoryUsed, Sum.HighestMemoryUsed);
            Assert::AreEqual(pMovie->ExtraBufferSize, Sum.ExtraBufferAllocated);
            Assert::AreEqual((u32)0u, Sum.TimeToReadInWaits, L"the layer runs no read-ahead, so its waits read nothing");

            SmackClose(pMovie);
        }

        TEST_METHOD(SoundInTrackAnswersNoAudioForAMovieWithNone)
        {
            WriteMovieFile("smackerWmanSound.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);

            Assert::AreEqual((u32)0u, SmackSoundInTrack(pMovie, SMACKTRACKS));
            Assert::AreEqual((u32)0u, SmackSoundInTrack(pMovie, SMACKTRACK1 | SMACKTRACK4 | SMACKTRACK7));
            for (u32 dwFrame = 0; dwFrame < 10u; dwFrame++)
            {
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
                SmackNextFrame(pMovie);
                Assert::AreEqual((u32)0u, SmackSoundInTrack(pMovie, SMACKTRACKS));
            }

            SmackClose(pMovie);
        }

        TEST_METHOD(ToBufferRectReportsTheBlocksThatChanged)
        {
            WriteMovieFile("smackerWmanRects.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            const u32 BlockColumns = WMAN_WIDTH / 4u;
            const u32 BlockRows = WMAN_HEIGHT / 4u;
            const size_t Pixels = (size_t)WMAN_WIDTH * WMAN_HEIGHT;
            std::vector<u8> Previous(Pixels);
            std::vector<char> Changed((size_t)BlockColumns * BlockRows);
            std::vector<char> Covered((size_t)BlockColumns * BlockRows);

            memcpy(Previous.data(), smk_get_video(pDecoder), Pixels);
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));

            u32 dwRectangles = 0u;
            while (SmackToBufferRect(pMovie, SMACKSURFACEFAST) != 0u)
            {
                dwRectangles++;
                Assert::AreEqual((u32)0u, pMovie->Backend.LastRectx);
                Assert::AreEqual((u32)0u, pMovie->Backend.LastRecty);
                Assert::AreEqual(WMAN_WIDTH, pMovie->Backend.LastRectw);
                Assert::AreEqual(WMAN_HEIGHT, pMovie->Backend.LastRecth);
            }
            Assert::AreEqual((u32)1u, dwRectangles, L"the first frame is all dirty");
            u32 dwTotalRectangles = dwRectangles;

            for (u32 dwFrame = 1u; dwFrame < 12u; dwFrame++)
            {
                SmackNextFrame(pMovie);
                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pDecoder));
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
                const u8* pIndices = smk_get_video(pDecoder);
                Assert::IsTrue(pIndices != nullptr);

                std::fill(Changed.begin(), Changed.end(), (char)0);
                std::fill(Covered.begin(), Covered.end(), (char)0);
                u32 dwChangedBlocks = 0u;
                for (u32 dwBlockRow = 0; dwBlockRow < BlockRows; dwBlockRow++)
                {
                    for (u32 dwBlockColumn = 0; dwBlockColumn < BlockColumns; dwBlockColumn++)
                    {
                        bool fBlockChanged = false;
                        for (u32 dwRow = 0; dwRow < 4u; dwRow++)
                        {
                            const size_t Offset = (size_t)(4u * dwBlockRow + dwRow) * WMAN_WIDTH + 4u * dwBlockColumn;
                            if (memcmp(pIndices + Offset, Previous.data() + Offset, 4u) != 0)
                            {
                                fBlockChanged = true;
                            }
                        }
                        if (fBlockChanged)
                        {
                            Changed[(size_t)dwBlockRow * BlockColumns + dwBlockColumn] = 1;
                            dwChangedBlocks++;
                        }
                    }
                }

                dwRectangles = 0u;
                while (SmackToBufferRect(pMovie, SMACKSURFACEFAST) != 0u)
                {
                    dwRectangles++;
                    const u32 dwFirstColumn = pMovie->Backend.LastRectx / 4u;
                    const u32 dwFirstRow = pMovie->Backend.LastRecty / 4u;
                    const u32 dwLastColumn = (pMovie->Backend.LastRectx + pMovie->Backend.LastRectw) / 4u;
                    const u32 dwLastRow = (pMovie->Backend.LastRecty + pMovie->Backend.LastRecth) / 4u;
                    for (u32 dwRow = dwFirstRow; dwRow < dwLastRow; dwRow++)
                    {
                        for (u32 dwColumn = dwFirstColumn; dwColumn < dwLastColumn; dwColumn++)
                        {
                            Assert::AreEqual((char)1, Changed[(size_t)dwRow * BlockColumns + dwColumn],
                                L"every rectangle the layer reports covers changed blocks only");
                            Covered[(size_t)dwRow * BlockColumns + dwColumn] = 1;
                        }
                    }
                }
                if (dwChangedBlocks == 0u)
                {
                    Assert::AreEqual((u32)0u, dwRectangles, L"a frame identical to the frame before reports no rectangles");
                }
                else
                {
                    Assert::IsTrue(dwRectangles > 0u, L"a frame that changed reports at least one rectangle");
                }
                dwTotalRectangles += dwRectangles;

                u32 dwCoveredBlocks = 0u;
                for (size_t dwIndex = 0; dwIndex < Changed.size(); dwIndex++)
                {
                    if (Changed[dwIndex] != 0)
                    {
                        Assert::AreEqual((char)1, Covered[dwIndex],
                            L"every changed block is inside a rectangle the layer reports");
                        dwCoveredBlocks++;
                    }
                }
                Assert::AreEqual(dwChangedBlocks, dwCoveredBlocks);

                memcpy(Previous.data(), pIndices, Pixels);
            }

            Assert::IsTrue(dwTotalRectangles > 1u, L"the frames that changed reported their rectangles");

            smk_close(pDecoder);
            SmackClose(pMovie);
        }

        TEST_METHOD(ToBufferRectAnswersTheSurfaceTheCallerAsksFor)
        {
            WriteMovieFile("smackerWmanRectSurface.smk");
            Smack* pMovie = OpenMovie(PLAIN_OPEN_FLAGS);
            smk_t* pDecoder = OpenDecoder();

            const size_t Pixels = (size_t)WMAN_WIDTH * WMAN_HEIGHT;
            std::vector<u8> Previous(Pixels);
            memcpy(Previous.data(), smk_get_video(pDecoder), Pixels);
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
            Assert::AreEqual((u32)0u, SmackToBufferRect(pMovie, SMACKSURFACEDIRECT),
                L"the direct surface asks for no rectangles");

            Assert::AreEqual((u32)1u, SmackToBufferRect(pMovie, SMACKSURFACESLOW),
                L"the frame the movie decompresses first is all dirty");
            Assert::AreEqual((u32)0u, pMovie->Backend.LastRectx);
            Assert::AreEqual((u32)0u, pMovie->Backend.LastRecty);
            Assert::AreEqual(WMAN_WIDTH, pMovie->Backend.LastRectw);
            Assert::AreEqual(WMAN_HEIGHT, pMovie->Backend.LastRecth);
            Assert::AreEqual((u32)0u, SmackToBufferRect(pMovie, SMACKSURFACESLOW),
                L"the first frame reports the whole frame as its one rectangle");

            u32 dwLeft = WMAN_WIDTH, dwTop = WMAN_HEIGHT, dwRight = 0u, dwBottom = 0u;
            const u8* pIndices = nullptr;
            for (u32 dwFrame = 1u; dwFrame < 12u; dwFrame++)
            {
                SmackNextFrame(pMovie);
                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pDecoder));
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie));
                pIndices = smk_get_video(pDecoder);

                dwLeft = WMAN_WIDTH;
                dwTop = WMAN_HEIGHT;
                dwRight = 0u;
                dwBottom = 0u;
                for (u32 dwBlockRow = 0; dwBlockRow < WMAN_HEIGHT / 4u; dwBlockRow++)
                {
                    for (u32 dwBlockColumn = 0; dwBlockColumn < WMAN_WIDTH / 4u; dwBlockColumn++)
                    {
                        bool fBlockChanged = false;
                        for (u32 dwRow = 0; dwRow < 4u; dwRow++)
                        {
                            const size_t Offset = (size_t)(4u * dwBlockRow + dwRow) * WMAN_WIDTH + 4u * dwBlockColumn;
                            if (memcmp(pIndices + Offset, Previous.data() + Offset, 4u) != 0)
                            {
                                fBlockChanged = true;
                            }
                        }
                        if (!fBlockChanged)
                        {
                            continue;
                        }
                        if (4u * dwBlockColumn < dwLeft)
                        {
                            dwLeft = 4u * dwBlockColumn;
                        }
                        if (4u * dwBlockRow < dwTop)
                        {
                            dwTop = 4u * dwBlockRow;
                        }
                        if (4u * (dwBlockColumn + 1u) > dwRight)
                        {
                            dwRight = 4u * (dwBlockColumn + 1u);
                        }
                        if (4u * (dwBlockRow + 1u) > dwBottom)
                        {
                            dwBottom = 4u * (dwBlockRow + 1u);
                        }
                    }
                }
                memcpy(Previous.data(), pIndices, Pixels);
                if (dwRight > dwLeft && dwBottom > dwTop)
                {
                    break;
                }
            }
            Assert::IsTrue(dwRight > dwLeft && dwBottom > dwTop, L"a frame of the movie changes its blocks");

            u32 dwRectangles = 0u;
            while (SmackToBufferRect(pMovie, SMACKSURFACESLOW) != 0u)
            {
                dwRectangles++;
                Assert::AreEqual(dwLeft, pMovie->Backend.LastRectx);
                Assert::AreEqual(dwTop, pMovie->Backend.LastRecty);
                Assert::AreEqual(dwRight - dwLeft, pMovie->Backend.LastRectw);
                Assert::AreEqual(dwBottom - dwTop, pMovie->Backend.LastRecth);
            }
            Assert::AreEqual((u32)1u, dwRectangles, L"the slow surface asks for the one big region");

            smk_close(pDecoder);
            SmackClose(pMovie);
        }
    };

    TEST_CLASS(SmackerConsumerSequenceTests)
    {
        static constexpr u32 WMAN_WIDTH = 128u;
        static constexpr u32 WMAN_HEIGHT = 128u;
        static constexpr u32 WMAN_FRAMES = 80u;

        static constexpr u32 CONSUMER_OPEN_FLAGS = SMACKNEEDVOLUME | SMACKTRACKS | SMACKVIDEO | SMACKSCALEDOUBLING;

        static constexpr u32 PLAYED_FRAMES = 24u;

        std::string mMoviePath;

        void WriteMovieFile(const char* pName)
        {
            mMoviePath = MakeFixtureFilePath(pName);
            FILE* File = nullptr;
            Assert::IsTrue(fopen_s(&File, mMoviePath.c_str(), "wb") == 0 && File != nullptr);
            const size_t Written = fwrite(smkWMANMovieBytes, 1, sizeof(smkWMANMovieBytes), File);
            fclose(File);
            Assert::AreEqual(sizeof(smkWMANMovieBytes), Written);
        }

        void RemoveMovieFile()
        {
            if (!mMoviePath.empty())
            {
                DeleteFileA(mMoviePath.c_str());
                mMoviePath.clear();
            }
        }

        Smack* OpenConsumerMovie()
        {
            Smack* pMovie = SmackOpen(const_cast<char*>(mMoviePath.c_str()), CONSUMER_OPEN_FLAGS, SMACKAUTOEXTRA);
            Assert::IsTrue(pMovie != nullptr, L"the consumer's open flags open the movie");
            return pMovie;
        }

        smk_t* OpenDecoder()
        {
            smk_t* pDecoder = smk_open_file(mMoviePath.c_str(), SMK_MODE_DISK);
            Assert::IsTrue(pDecoder != nullptr, L"the decoder opened the movie");
            smk_enable_all(pDecoder, SMK_VIDEO_TRACK);
            Assert::AreEqual((int)SMK_MORE, (int)smk_first(pDecoder));
            return pDecoder;
        }

        static void SeekDecoderTo(smk_t* pDecoder, u32 dwFrame)
        {
            Assert::AreEqual((int)SMK_DONE, (int)smk_seek_frame(pDecoder, dwFrame));
            unsigned long dwDecoderFrame = 0u;
            unsigned long dwDecoderFrames = 0u;
            double dwMicrosecondsPerFrame = 0.0;
            smk_info_all(pDecoder, &dwDecoderFrame, &dwDecoderFrames, &dwMicrosecondsPerFrame);
            Assert::AreEqual(dwFrame, (u32)dwDecoderFrame);
        }

        static u32 MovieFrameSize(u32 dwFrame)
        {
            return ((const u32*)(smkWMANMovieBytes + 104))[dwFrame];
        }

        static u32 MovieFrameDataBase()
        {
            const u32 dwHeaderFlags = ((const u32*)(smkWMANMovieBytes + 20))[0];
            const u32 dwTreeDataSize = ((const u32*)(smkWMANMovieBytes + 0x34))[0];
            return 104u + 5u * ((dwHeaderFlags & 1u) + WMAN_FRAMES) + dwTreeDataSize;
        }

        u32 MovieReadPositionAfterFrame(u32 dwFrame)
        {
            u32 dwSizes = 0u;
            for (u32 Frame = 0; Frame <= dwFrame; Frame++)
            {
                dwSizes += MovieFrameSize(Frame);
            }
            return MovieFrameDataBase() + dwSizes;
        }

    public:

        TEST_METHOD_CLEANUP(CleanUpMovie)
        {
            RemoveMovieFile();
        }

        TEST_METHOD(ConsumerOpenFlagsOpenTheMovieAtItsOwnSize)
        {
            WriteMovieFile("smackerWmanConsumerOpen.smk");
            Smack* pMovie = OpenConsumerMovie();

            Assert::AreEqual(WMAN_WIDTH, pMovie->Width);
            Assert::AreEqual(WMAN_HEIGHT, pMovie->Height);
            Assert::AreEqual(WMAN_FRAMES, pMovie->Frames);
            Assert::AreEqual((u32)0u, pMovie->NoVideo);
            Assert::AreEqual((u32)0u, pMovie->FrameIndex);

            Assert::AreEqual((u32)SMACKNEEDVOLUME, pMovie->OpenFlags,
                L"the consumer's flags leave the volume flag stored");

            Assert::IsTrue(pMovie->FileHandle != -1, L"the movie keeps reading its file");
            Assert::AreEqual((u32)0x3000u, pMovie->ExtraBufferSize,
                L"the auto extra size clamps to the library's 12 KiB floor");
            Assert::AreEqual(pMovie->LargestFrameSize, pMovie->FrameDataReadSize,
                L"a streaming movie's frame block is sized for its largest frame");
            Assert::AreEqual((u32)(*(const u32*)(smkWMANMovieBytes + 104) & 0xFFFFFFFCu),
                pMovie->CurrentFrameSize, L"the open read the movie's first frame in");
            Assert::IsTrue(pMovie->FrameDataPointer == pMovie->FrameDataBuffer);
            Assert::IsTrue(pMovie->ExtraBufferWriteAt > pMovie->ExtraBufferReadAt,
                L"the open filled the read-ahead ring with the file's first block");

            SmackClose(pMovie);
        }

        TEST_METHOD(ConsumerFrameLoopPlaysTheFramesTheConsumerDraws)
        {
            WriteMovieFile("smackerWmanConsumerLoop.smk");

            Assert::AreEqual((u32)1u, SmackUseMMX(1u), L"the consumer's MMX probe gets its answer");
            Assert::AreEqual((u32)0u, SmackSoundUseMSS(nullptr),
                L"a driver the sound system did not install is refused");

            Smack* pMovie = OpenConsumerMovie();
            smk_t* pDecoder = OpenDecoder();

            std::vector<u8> Surface((size_t)WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, pMovie->Width, pMovie->Height, Surface.data(), 0u);
            Assert::IsTrue(pMovie->DestinationRecord != nullptr, L"the consumer's surface stands on the movie");
            Assert::AreEqual((u32)1u, (u32)pMovie->DestinationRecord->Installed);
            Assert::AreEqual(WMAN_WIDTH, pMovie->DestinationRecord->SourceWidth);
            Assert::AreEqual(WMAN_HEIGHT, pMovie->DestinationRecord->SourceHeight);
            Assert::AreEqual((u32)0u, (u32)pMovie->DestinationRecord->PixelFormat);
            Assert::AreEqual((u32)0u, pMovie->DestinationLeft);
            Assert::AreEqual((u32)0u, pMovie->DestinationTop);

            std::vector<u8> MoviePalette(sizeof(pMovie->Palette), 0u);
            u32 dwPaletteReads = 0u;
            u32 dwFrameIndex = 0u;
            for (u32 iFrame = 1u; iFrame <= PLAYED_FRAMES; iFrame++)
            {
                if (iFrame == 12u)
                {
                    const u32 dwKeyFrame = 18u;
                    SmackSoundOnOff(pMovie, 0u);
                    SmackGoto(pMovie, dwKeyFrame);
                    SmackSoundOnOff(pMovie, 1u);
                    dwFrameIndex = dwKeyFrame - 1u;
                    SeekDecoderTo(pDecoder, dwFrameIndex);
                }
                Assert::AreEqual(dwFrameIndex, pMovie->FrameIndex,
                    L"the movie stands on the frame the loop draws");

                if (pMovie->PalettePresent != 0u)
                {
                    memcpy(MoviePalette.data(), pMovie->Palette, sizeof(pMovie->Palette));
                    dwPaletteReads++;
                    const u8* pDecoderPalette = smk_get_palette(pDecoder);
                    Assert::IsTrue(pDecoderPalette != nullptr);
                    Assert::IsTrue(memcmp(MoviePalette.data(), pDecoderPalette, sizeof(pMovie->Palette)) == 0,
                        L"the palette the consumer reads is the palette of the frame it draws");
                }

                Assert::AreEqual((u32)0u, SmackDoFrame(pMovie), L"the consumer's frame decompresses");
                const u8* pIndices = smk_get_video(pDecoder);
                Assert::IsTrue(pIndices != nullptr);
                Assert::IsTrue(memcmp(Surface.data(), pIndices, Surface.size()) == 0,
                    L"the frame the consumer draws is the frame the decoder renders");
                SmackNextFrame(pMovie);
                dwFrameIndex++;

                Assert::AreEqual((int)SMK_MORE, (int)smk_next(pDecoder));

                while (SmackWait(pMovie) != 0u)
                {
                    ;
                }
            }

            Assert::AreEqual(dwFrameIndex, pMovie->FrameIndex);
            Assert::AreEqual(PLAYED_FRAMES, pMovie->FramesPlayed, L"every loop turn decompressed its frame");
            Assert::AreEqual((u32)0u, pMovie->FramesSkipped, L"the paced loop skipped no frame");
            Assert::IsTrue(dwPaletteReads > 0u, L"the loop read the movie's palette");

            SmackClose(pMovie);
            smk_close(pDecoder);
        }

        TEST_METHOD(ConsumerJumpsOnAStreamingMovieReadTheirTargetFrames)
        {
            WriteMovieFile("smackerWmanConsumerStreamingJumps.smk");

            Smack* pStreaming = OpenConsumerMovie();
            Smack* pWhole = SmackOpen(const_cast<char*>(mMoviePath.c_str()), CONSUMER_OPEN_FLAGS | SMACKALLFRAMES, SMACKAUTOEXTRA);
            Assert::IsTrue(pWhole != nullptr, L"the consumer's flags with the read whole flag open the movie");
            Assert::IsTrue((pWhole->OpenFlags & SMACKALLFRAMES) != 0u, L"the read whole flag stands on the movie opened with it");
            Assert::IsTrue(pStreaming->FileHandle != -1, L"the streaming movie keeps reading its file");

            const u32 dwFrameDataBase = MovieFrameDataBase();
            Assert::AreEqual(dwFrameDataBase, pStreaming->FileReadPosition,
                L"the open leaves the streaming movie's frames at where they start in the file");

            std::vector<u8> StreamingSurface((size_t)WMAN_WIDTH * WMAN_HEIGHT, 0u);
            std::vector<u8> WholeSurface((size_t)WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pStreaming, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, StreamingSurface.data(), 0u);
            SmackToBuffer(pWhole, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, WholeSurface.data(), 0u);

            static constexpr u32 KEY_FRAMES[] = { 18u, 40u, 62u };
            static constexpr u32 NUMBER_OF_KEY_FRAMES = 3u;
            static constexpr u32 FRAMES_AFTER_EACH_JUMP = 4u;

            for (u32 dwJump = 0; dwJump < NUMBER_OF_KEY_FRAMES; dwJump++)
            {
                const u32 dwKeyFrame = KEY_FRAMES[dwJump];
                SmackSoundOnOff(pStreaming, 0u);
                SmackGoto(pStreaming, dwKeyFrame);
                SmackSoundOnOff(pStreaming, 1u);
                SmackGoto(pWhole, dwKeyFrame);

                Assert::AreEqual((u32)0u, pStreaming->NoVideo,
                    L"the frame a streaming jump lands on is inside the movie's frames");
                Assert::AreEqual(dwFrameDataBase, pStreaming->FileReadPosition,
                    L"a frame read never moves where the movie's frames start");
                Assert::AreEqual(MovieReadPositionAfterFrame(dwKeyFrame - 1u), pStreaming->ExtraBufferFilePosition,
                    L"the jump read its target frame from where the frames before it add up to");
                Assert::AreEqual(dwKeyFrame - 1u, pStreaming->FrameIndex);

                for (u32 dwFrame = 0; dwFrame < FRAMES_AFTER_EACH_JUMP; dwFrame++)
                {
                    const u32 iFrame = dwKeyFrame - 1u + dwFrame;
                    Assert::AreEqual((u32)0u, SmackDoFrame(pStreaming), L"the streaming movie decompressed its frame");
                    Assert::AreEqual((u32)0u, SmackDoFrame(pWhole), L"the movie read whole decompressed its frame");
                    Assert::IsTrue(memcmp(StreamingSurface.data(), WholeSurface.data(), StreamingSurface.size()) == 0,
                        L"a streaming movie draws the frame the movie read whole draws");
                    if (dwFrame + 1u < FRAMES_AFTER_EACH_JUMP)
                    {
                        Assert::AreEqual(MovieReadPositionAfterFrame(iFrame), pStreaming->ExtraBufferFilePosition,
                            L"the frame reads are left at the next frame's data");
                        Assert::AreEqual((u32)0u, pStreaming->NoVideo,
                            L"the frame after a streaming jump is read from inside the movie's frames");
                    }
                    SmackNextFrame(pStreaming);
                    SmackNextFrame(pWhole);
                }
            }

            Assert::AreEqual((u32)0u, pStreaming->NoVideo, L"the streaming movie kept its video over every jump");
            Assert::AreEqual(pWhole->FramesPlayed, pStreaming->FramesPlayed,
                L"the streaming movie decompressed as many frames as the movie read whole");

            SmackClose(pStreaming);
            SmackClose(pWhole);
        }

        TEST_METHOD(StreamingMovieStartingOverReadsItsFirstFrameFromTheFrameDataBase)
        {
            WriteMovieFile("smackerWmanConsumerStreamingLoop.smk");
            Assert::AreEqual((u32)0u, ((const u32*)(smkWMANMovieBytes + 20))[0] & 1u,
                L"the fixture movie has no ring frame, so its play starts over at its first frame");

            Smack* pStreaming = OpenConsumerMovie();
            Smack* pWhole = SmackOpen(const_cast<char*>(mMoviePath.c_str()), CONSUMER_OPEN_FLAGS | SMACKALLFRAMES, SMACKAUTOEXTRA);
            Assert::IsTrue(pWhole != nullptr, L"the consumer's flags with the read whole flag open the movie");

            const u32 dwFrameDataBase = MovieFrameDataBase();

            std::vector<u8> StreamingSurface((size_t)WMAN_WIDTH * WMAN_HEIGHT, 0u);
            std::vector<u8> WholeSurface((size_t)WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pStreaming, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, StreamingSurface.data(), 0u);
            SmackToBuffer(pWhole, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, WholeSurface.data(), 0u);

            for (u32 iFrame = 0u; iFrame < WMAN_FRAMES; iFrame++)
            {
                Assert::AreEqual((u32)0u, pStreaming->NoVideo, L"the streaming movie kept its video all the way over");
                Assert::AreEqual(iFrame, pStreaming->FrameIndex);
                Assert::AreEqual((u32)0u, SmackDoFrame(pStreaming), L"the streaming movie decompressed its frame");
                Assert::AreEqual((u32)0u, SmackDoFrame(pWhole), L"the movie read whole decompressed its frame");
                Assert::IsTrue(memcmp(StreamingSurface.data(), WholeSurface.data(), StreamingSurface.size()) == 0,
                    L"the streaming movie draws the frame the movie read whole draws");
                Assert::AreEqual(MovieReadPositionAfterFrame(iFrame), pStreaming->ExtraBufferFilePosition,
                    L"the frame reads stepped over the frame the movie took out of the file");
                SmackNextFrame(pStreaming);
                SmackNextFrame(pWhole);
            }

            Assert::AreEqual((u32)0u, pStreaming->FrameIndex, L"the played out movie is back on its first frame");
            Assert::AreEqual(MovieReadPositionAfterFrame(0u), pStreaming->ExtraBufferFilePosition,
                L"the start over read its first frame from where the movie's frames start");
            Assert::AreEqual(dwFrameDataBase, pStreaming->FileReadPosition,
                L"the start over left where the movie's frames start where the open put it");

            Assert::AreEqual((u32)0u, SmackDoFrame(pStreaming), L"the movie starting over decompressed its first frame");
            Assert::AreEqual((u32)0u, SmackDoFrame(pWhole), L"the movie read whole decompressed its first frame again");
            Assert::IsTrue(memcmp(StreamingSurface.data(), WholeSurface.data(), StreamingSurface.size()) == 0,
                L"the movie starting over draws its first frame, not the frame it ended on");
            Assert::AreEqual(MovieReadPositionAfterFrame(0u), pStreaming->ExtraBufferFilePosition,
                L"the first frame of the movie starting over came from where the frames start");
            Assert::AreEqual(WMAN_FRAMES + 1u, pStreaming->FramesPlayed,
                L"the movie starting over decompressed its first frame on top of the whole movie");
            Assert::AreEqual((u32)0u, pStreaming->NoVideo, L"the movie played out and started over without losing its video");

            SmackClose(pStreaming);
            SmackClose(pWhole);
        }
    };

    TEST_CLASS(SmackerDiscSourceTests)
    {
        static constexpr u32 WMAN_WIDTH = 128u;
        static constexpr u32 WMAN_HEIGHT = 128u;
        static constexpr u32 WMAN_FRAMES = 80u;

        static constexpr u32 STREAMING_OPEN_FLAGS = SMACKVIDEO | SMACKSCALEDOUBLING;

        std::wstring m_strCaseDirectory;
        std::string m_strWindowsMoviePath;

        void RegisterMovieDisc(const char* pszDriveLetter, const char* pszDiscPath,
                               const uint8_t* pvMovieBytes, size_t cbMovieBytes)
        {
            FixtureFile recMovieFile{};
            recMovieFile.strPath = pszDiscPath;
            recMovieFile.rgContent.assign(pvMovieBytes, pvMovieBytes + cbMovieBytes);

            std::vector<FixtureFile> rgFiles;
            rgFiles.push_back(recMovieFile);
            std::vector<uint8_t> rgIso = BuildIsoImage(rgFiles, MakeFixtureSpec("MOVIES"));

            std::wstring strImagePath = m_strCaseDirectory + L"\\movies.iso";
            Assert::IsTrue(WriteFixtureBytesToPath(strImagePath, rgIso.data(), rgIso.size()),
                           L"The test could not write its disc image.");
            Assert::IsTrue(Iso9660_RegisterImage(strImagePath.c_str(), pszDriveLetter) != 0,
                           L"The movie disc did not register.");
        }

        void WriteWindowsMovieFile(const char* pszName, const uint8_t* pvMovieBytes, size_t cbMovieBytes)
        {
            m_strWindowsMoviePath = MakeFixtureFilePath(pszName);

            FILE* File = nullptr;
            Assert::IsTrue(fopen_s(&File, m_strWindowsMoviePath.c_str(), "wb") == 0 && File != nullptr,
                           L"The test could not write its movie file.");
            Assert::AreEqual(cbMovieBytes, fwrite(pvMovieBytes, 1, cbMovieBytes, File),
                             L"The movie file holds every byte.");
            fclose(File);
        }

        Smack* OpenStreamingMovie(const char* pszName)
        {
            Smack* pMovie = SmackOpen(const_cast<char*>(pszName), STREAMING_OPEN_FLAGS, 0u);
            Assert::IsTrue(pMovie != nullptr, L"The layer opened the movie.");
            return pMovie;
        }

        void DecompressAllFramesInto(Smack* pMovie, std::vector<u8>& rBuffer)
        {
            rBuffer.assign(WMAN_WIDTH * WMAN_HEIGHT, 0u);
            SmackToBuffer(pMovie, 0u, 0u, WMAN_WIDTH, WMAN_HEIGHT, rBuffer.data(), 0u);

            for (u32 dwFrame = 0; dwFrame < WMAN_FRAMES; dwFrame++)
            {
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"The frame decompressed.");
                SmackNextFrame(pMovie);
            }
        }

    public:

        TEST_METHOD_INITIALIZE(OpenDiscCase)
        {
            Iso9660_Initialize();
            MakeFixtureDirectory(L"smackerdisc", m_strCaseDirectory);
        }

        TEST_METHOD_CLEANUP(CloseDiscCase)
        {
            if (!m_strWindowsMoviePath.empty())
            {
                DeleteFileA(m_strWindowsMoviePath.c_str());
                m_strWindowsMoviePath.clear();
            }
            Iso9660_Shutdown();
            RemoveFixtureDirectory(m_strCaseDirectory);
        }

        TEST_METHOD(DiscMovieDecodesTheSameFramesAsTheWindowsMovie)
        {
            const size_t cMovieBytes = sizeof(smkWMANMovieBytes);
            WriteWindowsMovieFile("smkDiscPair.smk", smkWMANMovieBytes, cMovieBytes);
            RegisterMovieDisc("S:", "WMAN.SMK", smkWMANMovieBytes, cMovieBytes);

            Smack* pWindows = OpenStreamingMovie(m_strWindowsMoviePath.c_str());
            Smack* pDisc = OpenStreamingMovie("S:\\WMAN.SMK");

            Assert::AreEqual(pWindows->Width, pDisc->Width);
            Assert::AreEqual(pWindows->Height, pDisc->Height);
            Assert::AreEqual(WMAN_WIDTH, pDisc->Width);
            Assert::AreEqual(WMAN_HEIGHT, pDisc->Height);
            Assert::AreEqual(WMAN_FRAMES, pDisc->Frames);
            Assert::AreEqual(pWindows->MillisecPerFrame, pDisc->MillisecPerFrame);
            Assert::AreEqual(pWindows->FramesPlayed, pDisc->FramesPlayed);
            Assert::AreEqual((u32)0u, pDisc->NoVideo, L"A disc movie on its disc has video.");
            Assert::IsTrue(pDisc->Backend.MovieFromDisc != 0u, L"The disc movie is a movie from a disc.");
            Assert::AreEqual((u32)0u, pWindows->Backend.MovieFromDisc,
                             L"A movie on a Windows file is not one from a disc.");
            Assert::IsTrue(pDisc->Backend.DiscBytes != nullptr,
                           L"The disc movie's decoder reads the image's own bytes.");
            Assert::IsTrue(pWindows->Backend.DiscBytes == nullptr);

            std::vector<u8> rgWindowsFrame, rgDiscFrame;
            DecompressAllFramesInto(pWindows, rgWindowsFrame);
            DecompressAllFramesInto(pDisc, rgDiscFrame);

            Assert::IsTrue(memcmp(rgWindowsFrame.data(), rgDiscFrame.data(), rgWindowsFrame.size()) == 0,
                           L"Every frame the disc movie decompressed is the frame the file movie decompressed.");
            Assert::AreEqual(pWindows->FramesPlayed, pDisc->FramesPlayed);
            Assert::AreEqual((u32)WMAN_FRAMES, pDisc->FramesPlayed);
            Assert::AreEqual((u32)0u, pDisc->NoVideo, L"No frame of the disc movie ran out of data.");

            SmackClose(pWindows);
            SmackClose(pDisc);
        }

        TEST_METHOD(DiscMovieAnswersTheSameFileInformation)
        {
            const size_t cMovieBytes = sizeof(smkWMANMovieBytes);
            WriteWindowsMovieFile("smkDiscInfo.smk", smkWMANMovieBytes, cMovieBytes);
            RegisterMovieDisc("S:", "WMAN.SMK", smkWMANMovieBytes, cMovieBytes);

            SmackInfo recWindows{};
            Assert::AreEqual(1u, (unsigned int)SmackGetInfo(m_strWindowsMoviePath.data(), &recWindows),
                             L"The Windows movie answers its information.");

            char rgDiscName[] = "S:\\WMAN.SMK";
            SmackInfo recDisc{};
            Assert::AreEqual(1u, (unsigned int)SmackGetInfo(rgDiscName, &recDisc),
                             L"The disc movie answers its information.");

            Assert::AreEqual(recWindows.version, recDisc.version);
            Assert::AreEqual(recWindows.width, recDisc.width);
            Assert::AreEqual(recWindows.height, recDisc.height);
            Assert::AreEqual(recWindows.frames, recDisc.frames);
            Assert::AreEqual(recWindows.framesPerSec, recDisc.framesPerSec);
            Assert::AreEqual(recWindows.framesPerSecFrac, recDisc.framesPerSecFrac);
            Assert::AreEqual(recWindows.millisecPerFrame, recDisc.millisecPerFrame);
            Assert::AreEqual(recWindows.millisecPerFrameFrac, recDisc.millisecPerFrameFrac);
            Assert::AreEqual(recWindows.averageFrameSize, recDisc.averageFrameSize);
            Assert::AreEqual(recWindows.largestFrameSize, recDisc.largestFrameSize);
            Assert::AreEqual(recWindows.minimumSpeed, recDisc.minimumSpeed);
            Assert::AreEqual(recWindows.ringFrame, recDisc.ringFrame);
            Assert::AreEqual(recWindows.trackFreq, recDisc.trackFreq);
            Assert::AreEqual(recWindows.trackBits, recDisc.trackBits);
            Assert::AreEqual(recWindows.trackStereo, recDisc.trackStereo);
            Assert::AreEqual((u32)cMovieBytes, recWindows.fileSize, L"The file's own end answers its size.");
            Assert::AreEqual(recWindows.fileSize, recDisc.fileSize,
                             L"The size the record records is the size the file ends at.");
        }

        TEST_METHOD(ClaimedDriveLetterAnswersTheDiscAndNotWindows)
        {
            const size_t cMovieBytes = sizeof(smkWMANMovieBytes);

            WriteWindowsMovieFile("smkDiscPriority.smk", smkWMANMovieBytes, cMovieBytes);
            std::string strDiscPath = m_strWindowsMoviePath.substr(2);
            while (!strDiscPath.empty() && (strDiscPath[0] == '\\' || strDiscPath[0] == '/'))
            {
                strDiscPath.erase(strDiscPath.begin());
            }
            Assert::IsTrue(!strDiscPath.empty(), L"The movie file names a path below its drive letter.");

            std::vector<uint8_t> rgDoubledMovie(smkWMANMovieBytes, smkWMANMovieBytes + cMovieBytes);
            rgDoubledMovie.insert(rgDoubledMovie.end(), smkWMANMovieBytes, smkWMANMovieBytes + cMovieBytes);
            char rgDriveLetter[3] = { m_strWindowsMoviePath[0], ':', '\0' };

            SmackInfo recWindows{};
            Assert::AreEqual(1u, (unsigned int)SmackGetInfo(m_strWindowsMoviePath.data(), &recWindows));
            Assert::AreEqual((u32)cMovieBytes, recWindows.fileSize);

            RegisterMovieDisc(rgDriveLetter, strDiscPath.c_str(), rgDoubledMovie.data(), rgDoubledMovie.size());

            char rgMovieName[MAX_PATH];
            strcpy_s(rgMovieName, m_strWindowsMoviePath.c_str());
            SmackInfo recAnswered{};
            Assert::AreEqual(1u, (unsigned int)SmackGetInfo(rgMovieName, &recAnswered),
                             L"The path answers a movie.");
            Assert::AreEqual((u32)(cMovieBytes * 2u), recAnswered.fileSize,
                             L"The answer names the size the disc's record records, not the file's end.");

            Smack* pMovie = OpenStreamingMovie(m_strWindowsMoviePath.c_str());
            Assert::IsTrue(pMovie->Backend.MovieFromDisc != 0u,
                           L"The movie opened on the disc the letter carries.");
            Assert::AreEqual((u32)WMAN_FRAMES, pMovie->Frames);
            Assert::AreEqual(WMAN_WIDTH, pMovie->Width);
            SmackClose(pMovie);
        }

        TEST_METHOD(MissingUnderAClaimedLetterAnswersNoMovie)
        {
            RegisterMovieDisc("Q:", "WMAN.SMK", smkWMANMovieBytes, sizeof(smkWMANMovieBytes));

            char rgAbsentName[] = "Q:\\NOPE.SMK";
            Assert::IsTrue(SmackOpen(rgAbsentName, STREAMING_OPEN_FLAGS, 0u) == nullptr,
                           L"A letter the discs own has no movie to give, and no Windows file to fall back on.");

            SmackInfo recInfo{};
            Assert::AreEqual(0u, (unsigned int)SmackGetInfo(rgAbsentName, &recInfo),
                           L"The same name answers no file information.");
        }

        TEST_METHOD(UnclaimedPathOpensOnWindows)
        {
            WriteWindowsMovieFile("smkDiscWindows.smk", smkWMANMovieBytes, sizeof(smkWMANMovieBytes));
            Assert::AreEqual(0u, Iso9660_GetRegisteredDrives(), L"No drive carries a registered image.");

            Smack* pMovie = OpenStreamingMovie(m_strWindowsMoviePath.c_str());
            Assert::AreEqual((u32)0u, pMovie->Backend.MovieFromDisc, L"The movie opened on a Windows file.");
            Assert::AreEqual((u32)WMAN_FRAMES, pMovie->Frames);

            std::vector<u8> rgFrame;
            DecompressAllFramesInto(pMovie, rgFrame);
            Assert::AreEqual((u32)WMAN_FRAMES, pMovie->FramesPlayed);
            Assert::AreEqual((u32)0u, pMovie->NoVideo);

            SmackClose(pMovie);
        }

        TEST_METHOD(EjectedDiscStopsTheMovieItWasPlaying)
        {
            RegisterMovieDisc("S:", "WMAN.SMK", smkWMANMovieBytes, sizeof(smkWMANMovieBytes));

            Smack* pMovie = OpenStreamingMovie("S:\\WMAN.SMK");
            Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"The first frame decompresses.");
            Assert::AreEqual((u32)0u, pMovie->NoVideo);

            Iso9660_InsertDiscs(ISO9660_NO_DRIVES);

            SmackNextFrame(pMovie);
            SmackDoFrame(pMovie);
            Assert::AreEqual((u32)1u, pMovie->NoVideo,
                             L"A movie whose image is gone marks that it has no video.");

            SmackClose(pMovie);
        }
    };

    TEST_CLASS(SmackMssSoundTests)
    {
        static constexpr u32 TRACK0_FLAG = 0x2000u;
        static constexpr u32 ALL_TRACK_FLAGS = 0xFE000u;
        static constexpr u32 SOUND_OPEN_FLAGS = SMACKALLFRAMES | ALL_TRACK_FLAGS | SMACKNEEDVOLUME;

        static constexpr u32 HYPNOTIX_FRAMES = 270u;
        static constexpr uint32_t HYPNOTIX_TRACK_RATE = 22050u;
        static constexpr uint32_t HYPNOTIX_MILLISEC_PER_FRAME = 28u;

        static constexpr uint32_t WETLOGO_TRACK_RATE = 22050u;

        static constexpr uint32_t ARUINS1_TRACK_RATE = 11025u;
        static constexpr uint32_t ARUINS1_TRACK_CHANNELS = 2u;

        static HDIGDRIVER InstalledDigDriver()
        {
            static int sInstalled = 0;
            static HDIGDRIVER sDigDriver = nullptr;

            if (sInstalled == 0)
            {
                XAudio2_SetHeadless(1);
                AIL_startup();

                Assert::AreEqual((int)AIL_INIT_SUCCESS, (int)AIL_install_DIG_INI(&sDigDriver),
                                 L"The digital driver installs on the headless device.");
                Assert::IsTrue(sDigDriver != nullptr, L"The install answers its driver handle.");
                sInstalled = 1;
            }

            return sDigDriver;
        }

        std::string mMoviePath;
        Smack* m_pMovie = nullptr;
        XAudio2EventCursor mllEventCursor = 0;

        void CloseSoundMovie()
        {
            if (m_pMovie != nullptr)
            {
                SmackClose(m_pMovie);
                m_pMovie = nullptr;
            }
            RemoveMovieFile();
        }

        TEST_METHOD_CLEANUP(CloseSoundMovieAfterEachTest)
        {
            CloseSoundMovie();
        }

        void WriteMovieBytes(const char* pName, const unsigned char* pData, size_t cbSize)
        {
            mMoviePath = MakeFixtureFilePath(pName);
            FILE* File = nullptr;
            Assert::IsTrue(fopen_s(&File, mMoviePath.c_str(), "wb") == 0 && File != nullptr);
            const size_t Written = fwrite(pData, 1, cbSize, File);
            fclose(File);
            Assert::AreEqual(cbSize, Written);
        }

        void RemoveMovieFile()
        {
            if (!mMoviePath.empty())
            {
                DeleteFileA(mMoviePath.c_str());
                mMoviePath.clear();
            }
        }

        Smack* OpenSoundMovie(const char* pName, const unsigned char* pData, size_t cbSize,
                              u32 dwOpenFlags)
        {
            WriteMovieBytes(pName, pData, cbSize);

            Assert::AreEqual((u32)1u, SmackSoundUseMSS(InstalledDigDriver()),
                             L"The MSS path takes the installed driver.");

            Smack* pMovie = SmackOpen(const_cast<char*>(mMoviePath.c_str()), dwOpenFlags, 0u);
            Assert::IsTrue(pMovie != nullptr, L"The layer opened the movie.");
            m_pMovie = pMovie;
            return pMovie;
        }

        void CollectStreams(Smack* pMovie, std::vector<XAudio2Stream*>& rgStreams)
        {
            for (u32 dwTrack = 0; dwTrack < 7u; dwTrack++)
            {
                const struct SmackSoundStreamRecord* pRecord = pMovie->rgpSoundStreamRecords[dwTrack];
                if (pRecord == nullptr || pRecord->Stream == nullptr)
                {
                    continue;
                }

                bool bSeen = false;
                for (size_t iStream = 0; iStream < rgStreams.size(); iStream++)
                {
                    if (rgStreams[iStream] == pRecord->Stream)
                    {
                        bSeen = true;
                        break;
                    }
                }
                if (!bSeen)
                {
                    rgStreams.push_back(pRecord->Stream);
                }
            }
        }

        void ServiceFrames(Smack* pMovie, uint32_t cFrames, uint32_t cAdvanceMsPerFrame)
        {
            for (uint32_t iFrame = 0; iFrame < cFrames; iFrame++)
            {
                SmackDoFrame(pMovie);
                SmackNextFrame(pMovie);
                SmackSoundCheck();
                if (cAdvanceMsPerFrame != 0)
                {
                    XAudio2_AdvanceTime(cAdvanceMsPerFrame);
                }
            }
            CollectStreams(pMovie, mrgObserved);
        }

        std::vector<XAudio2Stream*> mrgObserved;

        uint64_t ObservedConsumedBytes(Smack* pMovie)
        {
            CollectStreams(pMovie, mrgObserved);

            uint64_t ullTotal = 0;
            for (size_t iStream = 0; iStream < mrgObserved.size(); iStream++)
            {
                struct XAudio2StreamState recState;
                XAudio2_GetStreamState(mrgObserved[iStream], &recState);
                ullTotal += recState.ConsumedBytes;
            }
            return ullTotal;
        }

        TEST_METHOD(InfoReportsTheFirstTracksRateAndFormat)
        {
            struct ExpectedTrack
            {
                const char* pName;
                const unsigned char* pData;
                size_t cbSize;
                u32 Rate;
                u32 Bits;
                u32 Stereo;
            };

            const ExpectedTrack rgMovies[] = {
                { "smackSoundInfoHypnotix.smk", smkHypnotixMovieBytes, sizeof(smkHypnotixMovieBytes), HYPNOTIX_TRACK_RATE, 8u, 0u },
                { "smackSoundInfoWetlogo.smk", smkWetlogoMovieBytes, sizeof(smkWetlogoMovieBytes), WETLOGO_TRACK_RATE, 8u, 0u },
                { "smackSoundInfoRuins.smk", smkARuins1MovieBytes, sizeof(smkARuins1MovieBytes), ARUINS1_TRACK_RATE, 8u, 1u },
            };

            for (const ExpectedTrack& Movie : rgMovies)
            {
                WriteMovieBytes(Movie.pName, Movie.pData, Movie.cbSize);

                SmackInfo Info = {};
                Assert::AreEqual(1u, (unsigned int)SmackGetInfo(const_cast<char*>(mMoviePath.c_str()), &Info),
                                 L"The layer read the movie's information.");
                Assert::AreEqual(Movie.Rate, Info.trackFreq, L"The rate field of the header's track dword, not the whole dword");
                Assert::AreEqual(Movie.Bits, Info.trackBits, L"The sample width, from the header's flag above the rate");
                Assert::AreEqual(Movie.Stereo, Info.trackStereo, L"The channel count, from the header's stereo flag");

                RemoveMovieFile();
            }
        }

        TEST_METHOD(MssHandshakeAnswersDriverState)
        {
            const HDIGDRIVER hDigDriver = InstalledDigDriver();
            const int cReferencesBefore = XAudio2_GetReferenceCount();

            Assert::AreEqual((u32)1u, SmackSoundUseMSS(hDigDriver),
                             L"The MSS path takes the installed driver.");

            Assert::IsTrue(XAudio2_GetReferenceCount() >= cReferencesBefore,
                           L"The handshake takes no reference off the driver's device.");
            Assert::IsTrue(XAudio2_GetReferenceCount() >= 2,
                           L"The device carries the driver install's reference and the MSS path's own.");

            Smack* pMovie = OpenSoundMovie("smackSoundHandshake.smk", smkHypnotixMovieBytes,
                                           sizeof(smkHypnotixMovieBytes), SOUND_OPEN_FLAGS);

            Assert::AreEqual((u32)0u, SmackSoundUseMSS(hDigDriver),
                             L"The driver swap is refused while a movie's sound is open.");

            CloseSoundMovie();

            Assert::AreEqual((u32)1u, SmackSoundUseMSS(hDigDriver),
                             L"The install answers again once no movie's sound is open.");
            Assert::AreEqual((u32)0u, SmackSoundUseMSS(nullptr),
                             L"A driver the library does not know is refused.");
        }

        TEST_METHOD(HypnotixOpensOneStreamPerAudioTrack)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundHypnotixStreams.smk", smkHypnotixMovieBytes,
                                           sizeof(smkHypnotixMovieBytes), SOUND_OPEN_FLAGS);

            Assert::AreEqual((s32)0, pMovie->SoundStreamCount,
                             L"The first opened stream names track 0, the movie's first sound track.");

            ServiceFrames(pMovie, 200, HYPNOTIX_MILLISEC_PER_FRAME * 10u);
            CollectStreams(pMovie, mrgObserved);

            Assert::AreEqual((size_t)3, mrgObserved.size(),
                             L"The three sound tracks of the movie opened three streams.");

            for (size_t iStream = 0; iStream < mrgObserved.size(); iStream++)
            {
                struct XAudio2StreamState recState;
                XAudio2_GetStreamState(mrgObserved[iStream], &recState);
                Assert::IsTrue(recState.BlocksQueued + recState.BlocksReleased >= 1u,
                               L"A fed stream has had blocks of audio submitted on it.");
            }

            XAudio2_AdvanceTime(100);
            SmackSoundCheck();

            for (size_t iStream = 0; iStream < mrgObserved.size(); iStream++)
            {
                struct XAudio2StreamState recState;
                XAudio2_GetStreamState(mrgObserved[iStream], &recState);
                Assert::IsTrue(recState.ConsumedBytes > 0,
                               L"The clock the test advanced consumed audio on every track's stream.");
            }

            CloseSoundMovie();
        }

        TEST_METHOD(TrackDataCarriesTheFrameDecodedBesideIt)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundWetlogoTrack.smk", smkWetlogoMovieBytes,
                                           sizeof(smkWetlogoMovieBytes), SOUND_OPEN_FLAGS);

            smk_t* pDecoder = smk_open_file(mMoviePath.c_str(), SMK_MODE_DISK);
            Assert::IsTrue(pDecoder != nullptr, L"The decoder opened the movie.");
            smk_enable_all(pDecoder, SMK_AUDIO_TRACK_0);
            Assert::AreEqual((int)SMK_MORE, (int)smk_first(pDecoder));

            std::vector<unsigned char> rgTrackData((size_t)(pMovie->MaxTrackAudioSize0 & 0xFFFFFFFCu) + 16u);

            for (u32 dwFrame = 0; dwFrame < 10u; dwFrame++)
            {
                Assert::AreEqual((u32)0, SmackDoFrame(pMovie), L"The frame decompresses.");

                const int DecoderStep = (dwFrame == 0) ? smk_first(pDecoder) : smk_next(pDecoder);
                Assert::IsTrue(DecoderStep > 0, L"The decoder stepped to the frame.");

                const unsigned char* pDecoderChunk = smk_get_audio(pDecoder, 0);
                const unsigned long cDecoderBytes = smk_get_audio_size(pDecoder, 0);

                const u32 cbCopied = SmackGetTrackData(pMovie, rgTrackData.data(), TRACK0_FLAG);
                Assert::AreEqual((u32)cDecoderBytes, cbCopied,
                                 L"SmackGetTrackData copies the frame's decoded chunk, its size first.");
                Assert::IsTrue(memcmp(rgTrackData.data(), pDecoderChunk, cDecoderBytes) == 0,
                               L"The chunk bytes are the decoder's, sample for sample.");

                SmackNextFrame(pMovie);
            }

            smk_close(pDecoder);
            CloseSoundMovie();
        }

        TEST_METHOD(ConsumedAudioFollowsTheAdvancedClock)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundRuinsPace.smk", smkARuins1MovieBytes,
                                           sizeof(smkARuins1MovieBytes), SOUND_OPEN_FLAGS);

            ServiceFrames(pMovie, 60, 0);
            XAudio2_AdvanceTime(0);
            Assert::AreEqual((uint64_t)0, ObservedConsumedBytes(pMovie),
                             L"No advanced time consumes no audio.");

            ServiceFrames(pMovie, 100, 10);
            const uint64_t ullConsumed = ObservedConsumedBytes(pMovie);
            const uint64_t ullExpected = (uint64_t)ARUINS1_TRACK_RATE * ARUINS1_TRACK_CHANNELS;
            Assert::IsTrue(ullConsumed >= ullExpected / 10u * 9u,
                           L"A second of clock consumes a second of the track's audio.");
            Assert::IsTrue(ullConsumed <= ullExpected / 10u * 12u,
                           L"The movie never consumes more audio than the clock it advanced.");

            CloseSoundMovie();
        }

        TEST_METHOD(SoundPacedMovieKeepsEveryFrameDueAndSkipsNone)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundHypnotixPace.smk", smkHypnotixMovieBytes,
                                           sizeof(smkHypnotixMovieBytes), SOUND_OPEN_FLAGS);

            const struct SmackSoundStreamRecord* pRecord = pMovie->rgpSoundStreamRecords[0];
            Assert::IsTrue(pRecord != nullptr, L"The movie's first track opened its stream.");

            uint32_t cShown = 0;
            uint32_t cSkipped = 0;
            for (uint32_t iFrame = 0; iFrame < 40u; iFrame++)
            {
                if (SmackDoFrame(pMovie) == 0u)
                {
                    cShown++;
                }
                else
                {
                    cSkipped++;
                }
                SmackNextFrame(pMovie);
                SmackSoundCheck();
            }
            Assert::AreEqual((uint64_t)0, ObservedConsumedBytes(pMovie),
                             L"No advanced time consumes no audio.");
            Assert::AreEqual((uint32_t)0u, cSkipped,
                             L"A movie whose streams have played nothing out skips no frame.");
            Assert::AreEqual((uint32_t)40u, cShown,
                             L"Every frame of a movie whose streams have played nothing out is due.");
            Assert::IsTrue(pRecord->DroppedChunks > 0u,
                           L"Feeding the ring past its size drops the chunks that do not fit, the frame clock runs ahead of what the frames carry.");

            Assert::AreEqual((u32)1u, SmackWait(pMovie),
                             L"The frame is due while the fed position the clocks work out is ahead of what has played out.");
            XAudio2_AdvanceTime(2000u);
            SmackSoundCheck();
            Assert::AreEqual((u32)1u, SmackWait(pMovie),
                             L"Playing the queued sound out never passes the fed position the pacing works on.");

            cSkipped = 0;
            for (uint32_t iFrame = 0; iFrame < 200u; iFrame++)
            {
                if (SmackDoFrame(pMovie) != 0u)
                {
                    cSkipped++;
                }
                SmackNextFrame(pMovie);
                SmackSoundCheck();
                XAudio2_AdvanceTime(HYPNOTIX_MILLISEC_PER_FRAME * 10u);
            }
            Assert::IsTrue(ObservedConsumedBytes(pMovie) > 0,
                           L"The advanced clock consumes the movie's fed audio.");
            Assert::AreEqual((uint32_t)0u, cSkipped,
                           L"A pacing target the frames keep ahead of the played position skips no frame.");
            Assert::IsTrue(pRecord->SilenceFills > 0u,
                           L"A block the frames left short is padded with the layout's silence, so the stream never runs dry.");

            CloseSoundMovie();
        }

        TEST_METHOD(SoundOnOffKeepsItsPositionAndSeekFlushes)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundWetlogoToggle.smk", smkWetlogoMovieBytes,
                                           sizeof(smkWetlogoMovieBytes), SOUND_OPEN_FLAGS);

            ServiceFrames(pMovie, 20, 10);
            CollectStreams(pMovie, mrgObserved);
            Assert::AreEqual((size_t)1, mrgObserved.size(), L"The movie's one track opened one stream.");

            struct XAudio2StreamState recBefore;
            XAudio2_GetStreamState(mrgObserved[0], &recBefore);
            Assert::IsTrue(recBefore.ConsumedBytes > 0, L"The stream played before the toggle.");

            Assert::AreEqual((u32)1u, SmackSoundOnOff(pMovie, 0), L"The sound switch answers off.");
            XAudio2_AdvanceTime(400);
            CollectStreams(pMovie, mrgObserved);

            struct XAudio2StreamState recOff;
            XAudio2_GetStreamState(mrgObserved[0], &recOff);
            Assert::AreEqual(recBefore.ConsumedBytes, recOff.ConsumedBytes,
                             L"The off switch stops the stream: the advanced time consumes nothing.");

            Assert::AreEqual((u32)1u, SmackSoundOnOff(pMovie, 1),
                             L"The sound switch answers on, resuming its position.");
            ServiceFrames(pMovie, 20, 10);

            struct XAudio2StreamState recAfter;
            XAudio2_GetStreamState(mrgObserved[0], &recAfter);
            Assert::IsTrue(recAfter.ConsumedBytes > recOff.ConsumedBytes,
                           L"The resumed stream plays on from the position the off switch left.");
            Assert::IsTrue(recAfter.BlocksQueued >= 1u,
                           L"The resumed stream's queues are refilled.");

            const u32 dwFrames = pMovie->Frames;
            Assert::AreEqual((u32)1u, SmackSoundOnOff(pMovie, 0), L"The sound switch answers off.");
            SmackGoto(pMovie, pMovie->FrameIndex + 5u + 1u);
            Assert::AreEqual((u32)1u, SmackSoundOnOff(pMovie, 1), L"The sound switch answers on.");

            ServiceFrames(pMovie, 20, 10);

            struct XAudio2StreamState recSeeked;
            XAudio2_GetStreamState(mrgObserved[0], &recSeeked);
            Assert::IsTrue(recSeeked.ConsumedBytes >= recAfter.ConsumedBytes,
                           L"The consumed byte count of a flushed stream never steps back.");
            Assert::IsTrue(recSeeked.BlocksReleased >= recAfter.BlocksReleased,
                           L"The flushed blocks are released back to the caller.");
            Assert::IsTrue(recSeeked.ConsumedBytes > recAfter.ConsumedBytes,
                           L"The seeked movie plays on its new frames' audio.");
            Assert::IsTrue(pMovie->FrameIndex < dwFrames, L"The movie plays inside its frame count.");

            CloseSoundMovie();
        }

        TEST_METHOD(VolumeRidesTheStreamWithTheNeedVolumeFlag)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundWetlogoVolume.smk", smkWetlogoMovieBytes,
                                           sizeof(smkWetlogoMovieBytes), SOUND_OPEN_FLAGS);

            ServiceFrames(pMovie, 5, 10);
            CollectStreams(pMovie, mrgObserved);
            Assert::AreEqual((size_t)1, mrgObserved.size(), L"The movie's one track opened one stream.");

            SmackVolumePan(pMovie, TRACK0_FLAG, 100u, 0u);
            SmackSoundCheck();
            const float fFullVolume = XAudio2_GetVolume(mrgObserved[0]);
            Assert::IsTrue(fFullVolume > XAUDIO2_VOLUME_MIN,
                           L"SMACKNEEDVOLUME lets SmackVolumePan raise the track's volume.");

            SmackVolumePan(pMovie, TRACK0_FLAG, 0u, 0u);
            SmackSoundCheck();
            Assert::AreEqual(0.0f, XAudio2_GetVolume(mrgObserved[0]),
                             L"SmackVolumePan takes the track's volume down to silence.");

            CloseSoundMovie();
        }

             TEST_METHOD(AudioOnlyMoviePlaysThroughSoundCheck)
        {
            Smack* pMovie = OpenSoundMovie("smackSoundRuinsAudioOnly.smk", smkARuins1MovieBytes,
                                           sizeof(smkARuins1MovieBytes),
                                           SMACKALLFRAMES | ALL_TRACK_FLAGS | SMACKNEEDVOLUME);

            for (uint32_t iFrame = 0; iFrame < 80u; iFrame++)
            {
                SmackDoFrame(pMovie);
                SmackNextFrame(pMovie);
                SmackSoundCheck();
                XAudio2_AdvanceTime(20);
            }
            CollectStreams(pMovie, mrgObserved);
            Assert::AreEqual((size_t)1, mrgObserved.size(), L"The audio-only movie opened its track's stream.");
            Assert::IsTrue(ObservedConsumedBytes(pMovie) > 0,
                           L"The serviced movie plays its sound with no video destination.");

            CloseSoundMovie();
        }
    };

    TEST_CLASS(SmackerSoundSystemExitTests)
    {
        TEST_METHOD(ExitWedgeHeadlessSwitchOnly)
        {
            XAudio2_SetHeadless(1);
        }

        TEST_METHOD(ExitWedgeHeadlessDeviceOpen)
        {
            XAudio2DeviceDesc Desc{};

            XAudio2_SetHeadless(1);
            XAudio2_AddReference(&Desc);
        }

        TEST_METHOD(ExitWedgeHeadlessDeviceOpenAndClosed)
        {
            XAudio2DeviceDesc Desc{};

            XAudio2_SetHeadless(1);
            XAudio2_AddReference(&Desc);
            XAudio2_ReleaseReference();
        }

        TEST_METHOD(ExitWedgeHeadlessDriverInstalledAndShutDown)
        {
            XAudio2_SetHeadless(1);
            AIL_startup();

            HDIGDRIVER pDigDriver = nullptr;
            AIL_install_DIG_INI(&pDigDriver);
            AIL_shutdown();
        }

        TEST_METHOD(ExitWedgeHeadlessStartupOnly)
        {
            XAudio2_SetHeadless(1);
            AIL_startup();
        }

        TEST_METHOD(ExitWedgeRealDeviceOpen)
        {
            XAudio2DeviceDesc Desc{};

            XAudio2_AddReference(&Desc);
        }
    };
}
