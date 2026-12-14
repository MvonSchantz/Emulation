#include "pch.h"
#include "CppUnitTest.h"
#include "XAudio2System.h"

#include <vector>

#include <windows.h>
#include <mmreg.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    TEST_CLASS(XAudio2Tests)
    {
    public:

        static constexpr uint32_t DEFAULT_HEADLESS_CHANNELS = 2;
        static constexpr uint32_t DEFAULT_HEADLESS_SAMPLE_RATE = 48000;

        static constexpr uint32_t TEST_MAX_STREAMS = 4;
        static constexpr uint32_t TEST_MAX_SAMPLES = 2;
        static constexpr uint32_t TEST_LATENCY_MS = 20;

        static constexpr uint32_t TEST_SAMPLE_RATE = 8000;
        static constexpr uint32_t TEST_FRAME_BYTES = 1;

        static constexpr uint32_t ONE_HUNDRED_MS_IN_SAMPLES = 800;

        static constexpr uint32_t ONE_HUNDRED_MS_OF_STEREO16_AT_44100_IN_BYTES = 17640;
        static constexpr uint32_t FIFTY_MS_OF_STEREO16_AT_44100_IN_BYTES = 8820;

        static constexpr uint32_t MonoSpeakerMask = SPEAKER_FRONT_CENTER;
        static constexpr uint32_t StereoSpeakerMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        static constexpr uint32_t TwoPointOneSpeakerMask = StereoSpeakerMask | SPEAKER_LOW_FREQUENCY;
        static constexpr uint32_t QuadSpeakerMask = StereoSpeakerMask | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT;
        static constexpr uint32_t FourPointOneSpeakerMask = QuadSpeakerMask | SPEAKER_LOW_FREQUENCY;
        static constexpr uint32_t FivePointOneSpeakerMask = QuadSpeakerMask | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY;
        static constexpr uint32_t SevenPointOneSpeakerMask = FivePointOneSpeakerMask | SPEAKER_FRONT_LEFT_OF_CENTER | SPEAKER_FRONT_RIGHT_OF_CENTER;
        static constexpr uint32_t FivePointOneSurroundSpeakerMask = StereoSpeakerMask | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY
                                                                  | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT;
        static constexpr uint32_t SevenPointOneSurroundSpeakerMask = FivePointOneSpeakerMask | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT;

        static void AssertMatrixLevel(float fExpected, float fActual,
                                      const wchar_t* pszMessage = L"The matrix does not carry the level the routing law answers.")
        {
            Assert::AreEqual(fExpected, fActual, 0.0001f, pszMessage);
        }

        XAudio2Device* mpDevice = nullptr;

        void OpenOwnDevice(uint32_t dwMaxStreams = TEST_MAX_STREAMS, uint32_t dwLatencyMs = TEST_LATENCY_MS,
                                uint32_t dwMaxSamples = 0)
        {
            XAudio2DeviceDesc recDesc{};

            XAudio2Device::SetHeadless(1);

            recDesc.Channels = 0;
            recDesc.SampleRate = 0;
            recDesc.MaxStreams = dwMaxStreams;
            recDesc.MaxSamples = dwMaxSamples;
            recDesc.LatencyMs = dwLatencyMs;
            recDesc.bHeadless = 1;

            Assert::IsTrue(mpDevice->AddReference(&recDesc) != 0, L"The headless device must open with no audio device present.");
            Assert::IsTrue(mpDevice->IsOpen() != 0);
        }

        void CloseOwnDevice()
        {
            mpDevice->ReleaseReference();
            Assert::IsTrue(mpDevice->IsOpen() == 0, L"The last reference must take the test's own device down.");
        }

        TEST_METHOD_INITIALIZE(BuildTheTestsOwnDevice)
        {
            mpDevice = new XAudio2Device();
            OpenOwnDevice();
        }

        TEST_METHOD_CLEANUP(DestroyTheTestsOwnDevice)
        {
            if (mpDevice != nullptr)
            {
                delete mpDevice;
                mpDevice = nullptr;
            }
        }

        XAudio2Stream* OpenStream(uint32_t dwSampleRate, uint32_t dwChannels, uint32_t dwBitsPerSample, int bSigned,
                         float fMaxRatio = 2.0f, float fVolume = XAUDIO2_UNITY_GAIN, float fPan = XAUDIO2_PAN_CENTER)
        {
            XAudio2StreamDesc recDesc{};

            recDesc.Format.SampleRate = dwSampleRate;
            recDesc.Format.Channels = dwChannels;
            recDesc.Format.BitsPerSample = dwBitsPerSample;
            recDesc.Format.bSigned = bSigned;
            recDesc.Format.bByteSwapped = 0;
            recDesc.MaxFrequencyRatio = fMaxRatio;
            recDesc.Volume = fVolume;
            recDesc.Pan = fPan;
            recDesc.LatencyMs = 0;
            recDesc.bResampleFilter = 0;

            XAudio2Stream* pStream = mpDevice->AcquireStream(&recDesc);
            Assert::IsTrue(pStream != nullptr, L"A stream of a valid layout must open on an open device.");
            return pStream;
        }

        XAudio2Stream* StartSample(uint32_t dwSampleRate, uint32_t dwChannels, uint32_t dwBitsPerSample, int bSigned,
                        const void* pvBytes, uint32_t cbBytes, uint64_t ullToken)
        {
            XAudio2PcmFormat recFormat{};
            XAudio2BlockDesc recDesc{};

            recFormat.SampleRate = dwSampleRate;
            recFormat.Channels = dwChannels;
            recFormat.BitsPerSample = dwBitsPerSample;
            recFormat.bSigned = bSigned;
            recFormat.bByteSwapped = 0;

            recDesc.Token = ullToken;

            XAudio2Stream* pSample = mpDevice->PlaySample(&recFormat, pvBytes, cbBytes, &recDesc);
            Assert::IsTrue(pSample != nullptr, L"A sample of a valid layout must reach a voice of the pool.");
            return pSample;
        }

        void SubmitBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, uint64_t ullToken,
                         uint32_t dwLoopBeginSamples = 0, uint32_t dwLoopLengthSamples = 0,
                         uint32_t dwLoopCount = XAUDIO2_NO_LOOP_REGION,
                         uint32_t dwPlayBeginSamples = 0, int bEndOfStream = 0)
        {
            XAudio2BlockDesc recDesc{};

            recDesc.LoopBeginSamples = dwLoopBeginSamples;
            recDesc.LoopLengthSamples = dwLoopLengthSamples;
            recDesc.LoopCount = dwLoopCount;
            recDesc.PlayBeginSamples = dwPlayBeginSamples;
            recDesc.PlayLengthSamples = 0;
            recDesc.bEndOfStream = bEndOfStream;
            recDesc.Token = ullToken;

            Assert::IsTrue(mpDevice->SubmitStreamBlock(pStream, pvBytes, cbBytes, &recDesc) != 0,
                           L"A valid block must be accepted by a stream with room for it.");
        }

        void DrainAllEvents(std::vector<XAudio2StreamEvent>& rEvents, XAudio2EventCursor* pullCursor)
        {
            rEvents.clear();

            for (uint32_t dwRound = 0; dwRound < 64; dwRound++)
            {
                XAudio2StreamEvent rgBatch[XAUDIO2_MAX_DRAIN_EVENTS];
                uint32_t cEvents = 0;
                int bOverrun = 0;
                XAudio2EventCursor ullNewCursor = *pullCursor;

                mpDevice->DrainEvents(*pullCursor, XAUDIO2_MAX_DRAIN_EVENTS, rgBatch, &cEvents, &bOverrun, &ullNewCursor);
                *pullCursor = ullNewCursor;

                for (uint32_t dwIndex = 0; dwIndex < cEvents; dwIndex++)
                {
                    rEvents.push_back(rgBatch[dwIndex]);
                }

                if (cEvents < XAUDIO2_MAX_DRAIN_EVENTS)
                {
                    break;
                }
            }
        }

        static uint32_t CountEventsOfKind(const std::vector<XAudio2StreamEvent>& rEvents, enum XAudio2EventKind eKind)
        {
            uint32_t cFound = 0;

            for (size_t iIndex = 0; iIndex < rEvents.size(); iIndex++)
            {
                if (rEvents[iIndex].Kind == eKind)
                {
                    cFound++;
                }
            }
            return cFound;
        }

        XAudio2StreamState ReadState(XAudio2Stream* pStream)
        {
            XAudio2StreamState recState{};

            mpDevice->GetStreamState(pStream, &recState);
            return recState;
        }

        TEST_METHOD(HeadlessDevice_OpensAndCountsItsReferences)
        {
            Assert::AreEqual(1, mpDevice->GetReferenceCount());
            XAudio2DeviceDesc recDesc{};
            recDesc.Channels = 6;
            recDesc.SampleRate = 96000;
            recDesc.MaxStreams = 2;
            recDesc.LatencyMs = 10;
            recDesc.bHeadless = 1;
            Assert::IsTrue(mpDevice->AddReference(&recDesc) != 0, L"A second reference must join the open device, not refuse it.");
            Assert::AreEqual(2, mpDevice->GetReferenceCount());
            Assert::AreEqual(DEFAULT_HEADLESS_CHANNELS, mpDevice->GetChannels(), L"The device that opened first owns the mixing limits.");
            Assert::AreEqual(DEFAULT_HEADLESS_SAMPLE_RATE, mpDevice->GetSampleRate());

            mpDevice->ReleaseReference();
            Assert::AreEqual(1, mpDevice->GetReferenceCount());
            Assert::IsTrue(mpDevice->IsOpen() != 0, L"A device with a reference left stays open.");

            mpDevice->ReleaseReference();
            Assert::AreEqual(0, mpDevice->GetReferenceCount());
            Assert::IsTrue(mpDevice->IsOpen() == 0, L"The last reference must take the device down.");
        }

        TEST_METHOD(HeadlessDevice_TakesTheDocumentedDefaults_WhenTheDescriptorAsksForNone)
        {
            Assert::AreEqual(DEFAULT_HEADLESS_CHANNELS, mpDevice->GetChannels(), L"A headless device mixes the stereo pair.");
            Assert::AreEqual(DEFAULT_HEADLESS_SAMPLE_RATE, mpDevice->GetSampleRate(), L"A headless device mixes at the documented rate.");
            Assert::AreEqual(StereoSpeakerMask, mpDevice->GetChannelMask(), L"A headless device answers the stereo pair as the layout it renders into.");

            CloseOwnDevice();

            XAudio2DeviceDesc recDesc{};
            recDesc.Channels = 6;
            recDesc.SampleRate = 44100;
            recDesc.MaxStreams = 2;
            recDesc.LatencyMs = 10;
            recDesc.bHeadless = 1;
            XAudio2Device::SetHeadless(1);
            Assert::IsTrue(mpDevice->AddReference(&recDesc) != 0);
            Assert::AreEqual(6u, mpDevice->GetChannels());
            Assert::AreEqual(44100u, mpDevice->GetSampleRate());
            Assert::AreEqual((uint64_t)0, mpDevice->GetRenderSamples(), L"A device that has advanced no time has put out no samples.");

            CloseOwnDevice();
        }

        TEST_METHOD(FormatValidation_RejectsTheLayoutsNoLayerProduces)
        {
            XAudio2PcmFormat recFormat{};
            recFormat.SampleRate = TEST_SAMPLE_RATE;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            recFormat.bSigned = 0;
            recFormat.bByteSwapped = 0;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) != 0);

            recFormat.Channels = 0;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0, L"A layout with no channel is no layout at all.");

            recFormat.Channels = 3;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0, L"The layers above produce mono and stereo, no more.");

            recFormat.Channels = 2;
            recFormat.BitsPerSample = 12;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0);

            recFormat.BitsPerSample = 8;
            recFormat.bByteSwapped = 1;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0, L"Byte swapping is a 16-bit layout property.");

            recFormat.bByteSwapped = 0;
            recFormat.SampleRate = XAUDIO2_MIN_SAMPLE_RATE - 1;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0);

            recFormat.SampleRate = XAUDIO2_MAX_SAMPLE_RATE + 1;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0);


            XAudio2StreamDesc recStreamDesc{};
            recStreamDesc.Format = recFormat;
            recStreamDesc.MaxFrequencyRatio = 2.0f;
            recStreamDesc.Volume = XAUDIO2_UNITY_GAIN;
            recStreamDesc.Pan = XAUDIO2_PAN_CENTER;
            Assert::IsTrue(mpDevice->AcquireStream(&recStreamDesc) == nullptr, L"A stream of a refused layout must not open.");

            CloseOwnDevice();
        }

        TEST_METHOD(NativeFormats_AreTheLayoutsTheEngineTakesAsTheyAre)
        {
            XAudio2PcmFormat recFormat{};
            recFormat.SampleRate = TEST_SAMPLE_RATE;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            recFormat.bSigned = 0;
            recFormat.bByteSwapped = 0;

            Assert::IsTrue(XAudio2Device::IsFormatNative(&recFormat) != 0);

            recFormat.bSigned = 1;
            Assert::IsTrue(XAudio2Device::IsFormatNative(&recFormat) == 0);

            recFormat.BitsPerSample = 16;
            recFormat.bSigned = 0;
            Assert::IsTrue(XAudio2Device::IsFormatValid(&recFormat) == 0, L"A 16-bit sample is the signed pair of bytes the format names.");

            recFormat.bSigned = 1;
            recFormat.bByteSwapped = 0;
            Assert::IsTrue(XAudio2Device::IsFormatNative(&recFormat) != 0);

            recFormat.bByteSwapped = 1;
            Assert::IsTrue(XAudio2Device::IsFormatNative(&recFormat) == 0);
        }

        TEST_METHOD(AcquireStream_LimitsStreams_AndRefusesAClosedDevice)
        {
            CloseOwnDevice();
            OpenOwnDevice(2);

            XAudio2Stream* pFirst = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            XAudio2Stream* pSecond = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);

            XAudio2StreamDesc recStreamDesc{};
            recStreamDesc.Format.SampleRate = TEST_SAMPLE_RATE;
            recStreamDesc.Format.Channels = 1;
            recStreamDesc.Format.BitsPerSample = 8;
            recStreamDesc.MaxFrequencyRatio = 2.0f;
            Assert::IsTrue(mpDevice->AcquireStream(&recStreamDesc) == nullptr, L"The stream limit the device opened with is a limit.");

            mpDevice->ReleaseStream(pFirst);
            XAudio2Stream* pThird = OpenStream(TEST_SAMPLE_RATE, 2, 16, 1);
            Assert::IsTrue(pThird != nullptr, L"A released stream hands its slot back.");

            mpDevice->ReleaseStream(pSecond);
            mpDevice->ReleaseStream(pThird);
            CloseOwnDevice();

            Assert::IsTrue(mpDevice->AcquireStream(&recStreamDesc) == nullptr, L"A closed device opens no stream.");
        }

        TEST_METHOD(AdvanceTime_ReleasesBlocksInSubmissionOrder)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x7F);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 1);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 2);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            Assert::AreEqual((uint64_t)0, ReadState(pStream).ConsumedBytes, L"Nothing is consumed before time advances.");

            mpDevice->AdvanceTime(100);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes);
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.PlayedBytes);
            Assert::AreEqual(1u, recState.BlocksQueued);
            Assert::AreEqual(1u, recState.BlocksReleased);

            mpDevice->AdvanceTime(100);
            recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)(2 * rgBlock.size()), recState.ConsumedBytes);
            Assert::AreEqual(0u, recState.BlocksQueued);

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);

            Assert::AreEqual((size_t)2, rEvents.size());
            Assert::AreEqual((int)XAudio2Event_BlockReleased, (int)rEvents[0].Kind);
            Assert::AreEqual((uint64_t)1, rEvents[0].Token, L"The release event names the block by the caller's own token.");
            Assert::AreEqual((uint64_t)2, rEvents[1].Token);
            Assert::IsTrue(rEvents[0].Stream == pStream && rEvents[1].Stream == pStream);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(EndOfStream_ReportsTheStreamEndedEvent)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x40);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 7, 0, 0, XAUDIO2_NO_LOOP_REGION, 0, 1);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(50);
            Assert::IsTrue(ReadState(pStream).bEnded == 0, L"A half played block has not ended its chain.");

            mpDevice->AdvanceTime(50);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::IsTrue(recState.bEnded != 0);
            Assert::IsTrue(recState.bPlaying == 0, L"A played out chain stops playing on its own.");

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);

            Assert::AreEqual(1u, CountEventsOfKind(rEvents, XAudio2Event_StreamEnded));
            Assert::AreEqual(1u, CountEventsOfKind(rEvents, XAudio2Event_BlockReleased));
            Assert::AreEqual((size_t)2, rEvents.size());
            Assert::AreEqual((int)XAudio2Event_BlockReleased, (int)rEvents[0].Kind, L"The block is released before the chain it ends reports its end.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(InfiniteLoop_KeepsTheBlock_AndReportsEveryLoopEnd)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x20);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 11, 0, 0, XAUDIO2_LOOP_INFINITE, 0, 1);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(500);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)0, recState.ConsumedBytes, L"A block that is still looping was not played out.");
            Assert::AreEqual((uint64_t)(5 * rgBlock.size()), recState.PlayedBytes);
            Assert::AreEqual(1u, recState.BlocksQueued);
            Assert::AreEqual(0u, recState.BlocksReleased);
            Assert::IsTrue(recState.bPlaying != 0);
            Assert::IsTrue(recState.bEnded == 0);

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(5u, CountEventsOfKind(rEvents, XAudio2Event_LoopEnded), L"Each pass through the loop region reports one loop end.");
            Assert::AreEqual(0u, CountEventsOfKind(rEvents, XAudio2Event_BlockReleased));
            Assert::AreEqual(0u, CountEventsOfKind(rEvents, XAudio2Event_StreamEnded));

            mpDevice->StopStream(pStream, 0);
            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(FiniteLoopCount_PlaysItsRepeatsPlusOnePasses_AndThenEnds)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x10);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 21, 0, 0, 2, 0, 1);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(200);
            Assert::IsTrue(ReadState(pStream).bEnded == 0, L"Two passes of a three pass loop has not ended.");

            mpDevice->AdvanceTime(100);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)(3 * rgBlock.size()), recState.PlayedBytes);
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes);
            Assert::AreEqual(1u, recState.BlocksReleased);
            Assert::IsTrue(recState.bEnded != 0);

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(2u, CountEventsOfKind(rEvents, XAudio2Event_LoopEnded), L"A three pass loop repeats twice, and reports the two repeats.");
            Assert::AreEqual(1u, CountEventsOfKind(rEvents, XAudio2Event_StreamEnded));

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(LoopRegion_LoopsOnlyTheRegionTheBlockNames)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x08);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 31, 400, 400, 2, 0, 1);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(1000);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::IsTrue(recState.bEnded != 0);
            Assert::AreEqual((uint64_t)rgBlock.size() + 2 * 400, recState.PlayedBytes, L"The tail of the block is played once, the loop region three times.");
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes);

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(2u, CountEventsOfKind(rEvents, XAudio2Event_LoopEnded));

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(PlayBegin_SkipsTheLeadingSamples_AndCountsThemPlayed)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x04);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 41, 0, 0, XAUDIO2_NO_LOOP_REGION, 200, 1);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(70);
            Assert::IsTrue(ReadState(pStream).bEnded == 0, L"Five hundred of the six hundred played samples are played at seventy milliseconds.");

            mpDevice->AdvanceTime(5);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::IsTrue(recState.bEnded != 0, L"The played region of the block is 600 samples.");
            Assert::AreEqual((uint64_t)600, recState.PlayedBytes, L"The skipped leading samples are not played bytes.");
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes, L"The whole block is consumed when the block finishes.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(Watermark_FiresOnce_WhenTheConsumedCountCrossesIt)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x02);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 51);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 52);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            Assert::IsTrue(mpDevice->SetStreamWatermark(pStream, (uint64_t)rgBlock.size() + 400) != 0);

            mpDevice->AdvanceTime(100);
            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(0u, CountEventsOfKind(rEvents, XAudio2Event_Watermark), L"One block played out has not crossed the mark.");

            mpDevice->AdvanceTime(100);
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(1u, CountEventsOfKind(rEvents, XAudio2Event_Watermark));

            uint32_t cWatermarks = 0;
            for (size_t iIndex = 0; iIndex < rEvents.size(); iIndex++)
            {
                if (rEvents[iIndex].Kind == XAudio2Event_Watermark)
                {
                    cWatermarks++;
                    Assert::AreEqual((uint64_t)(2 * rgBlock.size()), rEvents[iIndex].PositionBytes, L"The watermark reports the consumed count it crossed.");
                }
            }
            Assert::AreEqual(1u, cWatermarks);

            mpDevice->AdvanceTime(200);
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(0u, CountEventsOfKind(rEvents, XAudio2Event_Watermark), L"A mark fires once and is cleared when it fires.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(Drain_HandsEachEventOnce_AndReportsWhatItLeftBehind)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x01);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 61);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 62);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 63);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 64);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(400);

            XAudio2StreamEvent rgEvents[XAUDIO2_MAX_DRAIN_EVENTS];
            uint32_t cEvents = 0;
            int bOverrun = 1;
            XAudio2EventCursor ullCursor = 0;
            XAudio2EventCursor ullNewCursor = 0;

            mpDevice->DrainEvents(ullCursor, XAUDIO2_MAX_DRAIN_EVENTS, rgEvents, &cEvents, &bOverrun, &ullNewCursor);
            Assert::AreEqual(4u, cEvents);
            Assert::AreEqual(0, bOverrun, L"A consumer that is up to date is told no overrun.");
            Assert::AreEqual((uint64_t)4, ullNewCursor, L"The drain answers the queue position the caller hands in next.");

            cEvents = 1;
            mpDevice->DrainEvents(ullNewCursor, XAUDIO2_MAX_DRAIN_EVENTS, rgEvents, &cEvents, &bOverrun, &ullCursor);
            Assert::AreEqual(0u, cEvents, L"An event is handed over once.");
            Assert::AreEqual(ullNewCursor, ullCursor, L"A drain with nothing to hand keeps the position.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(Drain_ReportsTheOverrun_AConsumerThatServicedTooLate)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgByte(1, 0x00);

            if (mpDevice->StartStream(pStream) == 0)
            {
                Assert::Fail(L"The stream must start on the headless device.");
            }

            const uint32_t cBlocks = 4300;
            for (uint32_t dwIndex = 0; dwIndex < cBlocks; dwIndex++)
            {
                XAudio2BlockDesc recDesc{};
                recDesc.LoopCount = XAUDIO2_NO_LOOP_REGION;
                recDesc.Token = (uint64_t)dwIndex + 1;
                Assert::IsTrue(mpDevice->SubmitStreamBlock(pStream, rgByte.data(), 1, &recDesc) != 0);

                if ((dwIndex % 8) == 7)
                {
                    mpDevice->AdvanceTime(1);
                }
            }
            mpDevice->AdvanceTime(100);

            XAudio2StreamEvent rgEvents[XAUDIO2_MAX_DRAIN_EVENTS];
            uint32_t cEvents = 0;
            int bOverrun = 0;
            XAudio2EventCursor ullCursor = 1;
            XAudio2EventCursor ullNewCursor = 0;

            mpDevice->DrainEvents(ullCursor, XAUDIO2_MAX_DRAIN_EVENTS, rgEvents, &cEvents, &bOverrun, &ullNewCursor);

            Assert::AreEqual((uint32_t)XAUDIO2_MAX_DRAIN_EVENTS, cEvents, L"A consumer that let the queue overflow is handed the oldest events the queue keeps.");
            Assert::AreEqual(1, bOverrun, L"The events between its cursor and the queue are lost, and the drain says so.");
            Assert::IsTrue(ullNewCursor > ullCursor);
            Assert::IsTrue(rgEvents[0].Token > 1, L"The drain starts inside the queue, after the events it lost.");
            for (uint32_t dwIndex = 1; dwIndex < cEvents; dwIndex++)
            {
                Assert::IsTrue(rgEvents[dwIndex].Token > rgEvents[dwIndex - 1].Token, L"Events are handed over oldest first.");
            }

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(Flush_ReportsQueuedBlocksReleased_AndAdvancesNothing)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x03);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 71);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 72);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 73);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(100);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes);

            mpDevice->FlushStream(pStream);
            recState = ReadState(pStream);
            Assert::AreEqual(0u, recState.BlocksQueued, L"A flush drops every queued block.");
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes, L"A dropped block is not consumed bytes.");
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.PlayedBytes, L"A flush leaves the played position where it was.");
            Assert::AreEqual(3u, recState.BlocksReleased, L"Every dropped block is reported released.");

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(3u, CountEventsOfKind(rEvents, XAudio2Event_BlockReleased));
            Assert::AreEqual((uint64_t)72, rEvents[1].Token);
            Assert::AreEqual((uint64_t)73, rEvents[2].Token);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(StopWithoutTails_FreezesProgress_AndStartResumesAtThePosition)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x07);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 81);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 82);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 83);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(100);
            Assert::IsTrue(mpDevice->StopStream(pStream, 0) != 0);
            Assert::IsTrue(ReadState(pStream).bPlaying == 0);

            mpDevice->AdvanceTime(500);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)rgBlock.size(), recState.ConsumedBytes, L"A stopped stream consumes nothing.");
            Assert::AreEqual(2u, recState.BlocksQueued);
            Assert::IsTrue(recState.bEnded == 0);

            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);
            mpDevice->AdvanceTime(200);
            recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)(3 * rgBlock.size()), recState.ConsumedBytes, L"A start after a stop continues where the stop left the stream.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(StopWithTails_PlaysOutTheQueuedBlocks)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x06);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 91);
            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 92);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(100);
            Assert::IsTrue(mpDevice->StopStream(pStream, 1) != 0, L"Stopping with tails keeps the queued blocks.");

            mpDevice->AdvanceTime(100);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)(2 * rgBlock.size()), recState.ConsumedBytes, L"Tail playing plays out what the caller queued.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(SetRate_AndRatio_ChangeTheConsumptionRate)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES * 30, 0x05);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 101);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            mpDevice->AdvanceTime(500);
            Assert::AreEqual((uint64_t)4000, ReadState(pStream).PlayedBytes, L"At 8000 Hz a millisecond is eight bytes.");

            Assert::IsTrue(mpDevice->SetRate(pStream, 16000) != 0);
            mpDevice->AdvanceTime(500);
            Assert::AreEqual((uint64_t)12000, ReadState(pStream).PlayedBytes, L"Twice the rate reads the same blocks twice as fast.");

            Assert::IsTrue(mpDevice->SetRatio(pStream, 2.0f) != 0);
            mpDevice->AdvanceTime(250);
            Assert::AreEqual((uint64_t)20000, ReadState(pStream).PlayedBytes);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(SetRatio_ClampsToTheWidestRatioTheStreamOpenedWith)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0, 2.0f);

            Assert::IsTrue(mpDevice->SetRatio(pStream, 4.0f) != 0);
            Assert::AreEqual(2.0f, mpDevice->GetRatio(pStream), 0.0001f, L"The engine needs the widest ratio at creation, so a wider ask lands on it.");

            Assert::IsTrue(mpDevice->SetRatio(pStream, 0.5f) != 0);
            Assert::AreEqual(0.5f, mpDevice->GetRatio(pStream), 0.0001f);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(SetStreamFormat_KeepsVolumePanAndPlaysAtTheNewRate)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0, 2.0f, 0.75f, -0.5f);
            std::vector<uint8_t> rgBlock(8820, 0x11);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 111);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);
            mpDevice->AdvanceTime(50);
            Assert::AreEqual((uint64_t)400, ReadState(pStream).PlayedBytes);

            XAudio2PcmFormat recFormat{};
            recFormat.SampleRate = 44100;
            recFormat.Channels = 2;
            recFormat.BitsPerSample = 16;
            recFormat.bSigned = 1;
            recFormat.bByteSwapped = 0;
            Assert::IsTrue(mpDevice->SetStreamFormat(pStream, &recFormat) != 0);

            Assert::AreEqual(0.75f, mpDevice->GetVolume(pStream), 0.0001f, L"A format change keeps the stream's own volume.");
            Assert::AreEqual(-0.5f, mpDevice->GetPan(pStream), 0.0001f, L"A format change keeps the stream's own pan.");

            mpDevice->AdvanceTime(10);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)(400 + 441 * 4), recState.PlayedBytes, L"16-bit stereo at 44100 Hz reads four bytes per sample.");
            Assert::AreEqual((uint64_t)0, recState.ConsumedBytes, L"The block that is still playing is no consumed bytes.");
            Assert::AreEqual(1u, recState.BlocksQueued);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(PanGains_FollowTheDocumentedLaw)
        {
            float rgMono[2] = { 0.0f, 0.0f };
            float rgStereo[2] = { 0.0f, 0.0f };

            XAudio2Device::CalculatePanGains(1, XAUDIO2_PAN_LEFT, rgMono);
            Assert::AreEqual(1.0f, rgMono[0], 0.0001f);
            Assert::AreEqual(0.0f, rgMono[1], 0.0001f);

            XAudio2Device::CalculatePanGains(1, XAUDIO2_PAN_RIGHT, rgMono);
            Assert::AreEqual(0.0f, rgMono[0], 0.0001f);
            Assert::AreEqual(1.0f, rgMono[1], 0.0001f);

            XAudio2Device::CalculatePanGains(1, XAUDIO2_PAN_CENTER, rgMono);
            Assert::AreEqual(0.5f, rgMono[0], 0.0001f);
            Assert::AreEqual(0.5f, rgMono[1], 0.0001f);
            Assert::AreEqual(1.0f, rgMono[0] + rgMono[1], 0.0001f, L"The crossfade keeps the source's own level.");

            XAudio2Device::CalculatePanGains(2, XAUDIO2_PAN_LEFT, rgStereo);
            Assert::AreEqual(1.0f, rgStereo[0], 0.0001f);
            Assert::AreEqual(0.0f, rgStereo[1], 0.0001f);

            XAudio2Device::CalculatePanGains(2, XAUDIO2_PAN_CENTER, rgStereo);
            Assert::AreEqual(1.0f, rgStereo[0], 0.0001f);
            Assert::AreEqual(1.0f, rgStereo[1], 0.0001f);

            XAudio2Device::CalculatePanGains(2, XAUDIO2_PAN_RIGHT, rgStereo);
            Assert::AreEqual(0.0f, rgStereo[0], 0.0001f);
            Assert::AreEqual(1.0f, rgStereo[1], 0.0001f);

            XAudio2Device::CalculatePanGains(2, -0.25f, rgStereo);
            Assert::AreEqual(1.0f, rgStereo[0], 0.0001f, L"The near side of the center stays at full.");
            Assert::AreEqual(0.75f, rgStereo[1], 0.0001f, L"The far side fades by the pan's distance from the center.");

            XAudio2Device::CalculatePanGains(2, 0.25f, rgStereo);
            Assert::AreEqual(0.75f, rgStereo[0], 0.0001f);
            Assert::AreEqual(1.0f, rgStereo[1], 0.0001f);
        }

        TEST_METHOD(PanMatrix_RoutesTheImageOntoTheFrontPairTheMaskNames)
        {
            float rgMatrix[16];

            XAudio2Device::CalculatePanMatrix(StereoSpeakerMask, 1, 2, XAUDIO2_PAN_LEFT, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"The left pan sends the whole signal to the front left.");
            AssertMatrixLevel(0.0f, rgMatrix[1], L"The left pan sends nothing to the front right.");

            XAudio2Device::CalculatePanMatrix(TwoPointOneSpeakerMask, 1, 3, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The center pan splits the mono signal.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The low frequency speaker takes none of the pan.");

            XAudio2Device::CalculatePanMatrix(QuadSpeakerMask, 1, 4, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The pan image moves between the front pair.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The rear pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3]);

            XAudio2Device::CalculatePanMatrix(FourPointOneSpeakerMask, 1, 5, XAUDIO2_PAN_RIGHT, rgMatrix);
            AssertMatrixLevel(0.0f, rgMatrix[0], L"The right pan sends nothing to the front left.");
            AssertMatrixLevel(1.0f, rgMatrix[1], L"The right pan sends the whole signal to the front right.");
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center channel takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The low frequency speaker takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The rear pair takes none of the pan.");

            XAudio2Device::CalculatePanMatrix(FivePointOneSpeakerMask, 1, 6, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The pan image moves between the front pair.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center channel takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The low frequency speaker takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The rear pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[5]);

            XAudio2Device::CalculatePanMatrix(SevenPointOneSpeakerMask, 1, 8, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The pan image moves between the front pair.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center channel takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The low frequency speaker takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The rear pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(0.0f, rgMatrix[6], L"The 7.1 pair beside the center takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[7]);

            XAudio2Device::CalculatePanMatrix(FivePointOneSurroundSpeakerMask, 1, 6, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The pan image moves between the front pair.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center channel takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The low frequency speaker takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The side pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[5]);

            XAudio2Device::CalculatePanMatrix(SevenPointOneSurroundSpeakerMask, 1, 8, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"The pan image moves between the front pair.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center channel takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The low frequency speaker takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The rear pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(0.0f, rgMatrix[6], L"The side pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[7]);
        }

        TEST_METHOD(PanMatrix_RoutesEachChannelOfAStereoSourceOntoItsOwnSide)
        {
            float rgMatrix[16];

            XAudio2Device::CalculatePanMatrix(StereoSpeakerMask, 2, 2, XAUDIO2_PAN_LEFT, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"A stereo source at the left end plays its left channel at full.");
            AssertMatrixLevel(0.0f, rgMatrix[1], L"The far side of a stereo source fades out.");
            AssertMatrixLevel(0.0f, rgMatrix[2], L"A stereo source routes its left channel onto the left speaker alone.");
            AssertMatrixLevel(0.0f, rgMatrix[3], L"The far side of a stereo source fades out.");

            XAudio2Device::CalculatePanMatrix(StereoSpeakerMask, 2, 2, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"The center plays the source's left channel at its own level.");
            AssertMatrixLevel(0.0f, rgMatrix[1], L"A stereo source routes its left channel onto the left speaker alone.");
            AssertMatrixLevel(0.0f, rgMatrix[2], L"A stereo source routes its right channel onto the right speaker alone.");
            AssertMatrixLevel(1.0f, rgMatrix[3]);

            XAudio2Device::CalculatePanMatrix(StereoSpeakerMask, 2, 2, XAUDIO2_PAN_RIGHT, rgMatrix);
            AssertMatrixLevel(0.0f, rgMatrix[0], L"The far side of a stereo source fades out.");
            AssertMatrixLevel(0.0f, rgMatrix[1], L"A stereo source routes its left channel onto the left speaker alone.");
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The far side of a stereo source fades out.");
            AssertMatrixLevel(1.0f, rgMatrix[3], L"A stereo source at the right end plays its right channel at full.");

            XAudio2Device::CalculatePanMatrix(QuadSpeakerMask, 2, 4, XAUDIO2_PAN_RIGHT, rgMatrix);
            for (uint32_t iEntry = 0; iEntry < 4; iEntry++)
            {
                AssertMatrixLevel(0.0f, rgMatrix[iEntry], L"The right pan silences the whole row of the source's left channel.");
            }
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The right pan leaves the front left silent.");
            AssertMatrixLevel(1.0f, rgMatrix[5], L"A stereo source on a quad endpoint plays its right channel from the front right.");
            AssertMatrixLevel(0.0f, rgMatrix[6], L"The rear pair takes none of the pan.");
            AssertMatrixLevel(0.0f, rgMatrix[7], L"The rear pair takes none of the pan.");
        }

        TEST_METHOD(PanMatrix_GivesASingleSpeakerEndpointTheWholeSignal)
        {
            float rgMatrix[16];

            XAudio2Device::CalculatePanMatrix(MonoSpeakerMask, 1, 1, XAUDIO2_PAN_RIGHT, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"A single-speaker endpoint takes the whole signal at full level.");

            XAudio2Device::CalculatePanMatrix(MonoSpeakerMask, 2, 1, XAUDIO2_PAN_LEFT, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0]);
            AssertMatrixLevel(1.0f, rgMatrix[1], L"A single-speaker endpoint takes every channel of the source at full level.");

            XAudio2Device::CalculatePanMatrix(SPEAKER_ALL, 1, 6, XAUDIO2_PAN_CENTER, rgMatrix);
            AssertMatrixLevel(0.5f, rgMatrix[0], L"A mask that names no side takes the endpoint's first channel as the left.");
            AssertMatrixLevel(0.5f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"A mask that names no side fills only the two channels it took as the sides.");
            AssertMatrixLevel(0.0f, rgMatrix[3]);
            AssertMatrixLevel(0.0f, rgMatrix[4]);
            AssertMatrixLevel(0.0f, rgMatrix[5]);
        }

        TEST_METHOD(StereoMatrix_RoutesEachSourceChannelOntoEverySpeakerOfItsOwnSide)
        {
            float rgMatrix[16];

            XAudio2Device::CalculateStereoMatrix(QuadSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"The source's left channel plays in the layout's left speakers.");
            AssertMatrixLevel(0.0f, rgMatrix[1], L"It takes nothing of the right speakers.");
            AssertMatrixLevel(1.0f, rgMatrix[2], L"The rear left speaker takes the left channel too, at full level.");
            AssertMatrixLevel(0.0f, rgMatrix[3]);
            AssertMatrixLevel(0.0f, rgMatrix[4], L"The source's right channel plays in the layout's right speakers.");
            AssertMatrixLevel(1.0f, rgMatrix[5]);
            AssertMatrixLevel(0.0f, rgMatrix[6]);
            AssertMatrixLevel(1.0f, rgMatrix[7]);

            XAudio2Device::CalculateStereoMatrix(FourPointOneSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0]);
            AssertMatrixLevel(0.0f, rgMatrix[1]);
            AssertMatrixLevel(1.0f, rgMatrix[2], L"The subwoofer takes the source's left channel.");
            AssertMatrixLevel(1.0f, rgMatrix[3]);
            AssertMatrixLevel(0.0f, rgMatrix[4]);
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(1.0f, rgMatrix[6]);
            AssertMatrixLevel(1.0f, rgMatrix[7], L"The subwoofer takes the source's right channel too.");
            AssertMatrixLevel(0.0f, rgMatrix[8]);
            AssertMatrixLevel(1.0f, rgMatrix[9]);

            XAudio2Device::CalculateStereoMatrix(SevenPointOneSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0]);
            AssertMatrixLevel(0.0f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center speaker takes nothing of a stereo source.");
            AssertMatrixLevel(1.0f, rgMatrix[3]);
            AssertMatrixLevel(1.0f, rgMatrix[4]);
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(1.0f, rgMatrix[6], L"The wide left speaker takes the left channel at full level too.");
            AssertMatrixLevel(0.0f, rgMatrix[7]);
            AssertMatrixLevel(0.0f, rgMatrix[8]);
            AssertMatrixLevel(1.0f, rgMatrix[9]);
            AssertMatrixLevel(0.0f, rgMatrix[10], L"The center speaker takes nothing of a stereo source.");
            AssertMatrixLevel(1.0f, rgMatrix[11]);
            AssertMatrixLevel(0.0f, rgMatrix[12]);
            AssertMatrixLevel(1.0f, rgMatrix[13]);
            AssertMatrixLevel(0.0f, rgMatrix[14]);
            AssertMatrixLevel(1.0f, rgMatrix[15], L"The wide right speaker takes the right channel at full level too.");
        }

        TEST_METHOD(StereoMatrix_RoutesTheSidePairOfASurroundLayoutOntoItsOwnSide)
        {
            float rgMatrix[16];

            XAudio2Device::CalculateStereoMatrix(FivePointOneSurroundSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0]);
            AssertMatrixLevel(0.0f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2], L"The center speaker takes nothing of a stereo source.");
            AssertMatrixLevel(1.0f, rgMatrix[3], L"The subwoofer takes both channels.");
            AssertMatrixLevel(1.0f, rgMatrix[4], L"The side left speaker takes the source's left channel.");
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(0.0f, rgMatrix[6]);
            AssertMatrixLevel(1.0f, rgMatrix[7]);
            AssertMatrixLevel(0.0f, rgMatrix[8], L"The center speaker takes nothing of a stereo source.");
            AssertMatrixLevel(1.0f, rgMatrix[9], L"The subwoofer takes both channels.");
            AssertMatrixLevel(0.0f, rgMatrix[10]);
            AssertMatrixLevel(1.0f, rgMatrix[11], L"The side right speaker takes the source's right channel.");

            XAudio2Device::CalculateStereoMatrix(SevenPointOneSurroundSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0]);
            AssertMatrixLevel(0.0f, rgMatrix[1]);
            AssertMatrixLevel(0.0f, rgMatrix[2]);
            AssertMatrixLevel(1.0f, rgMatrix[3]);
            AssertMatrixLevel(1.0f, rgMatrix[4]);
            AssertMatrixLevel(0.0f, rgMatrix[5]);
            AssertMatrixLevel(1.0f, rgMatrix[6], L"The side pair is a left speaker, so it takes the left channel.");
            AssertMatrixLevel(0.0f, rgMatrix[7]);
            AssertMatrixLevel(0.0f, rgMatrix[8]);
            AssertMatrixLevel(1.0f, rgMatrix[9]);
            AssertMatrixLevel(0.0f, rgMatrix[10]);
            AssertMatrixLevel(1.0f, rgMatrix[11]);
            AssertMatrixLevel(0.0f, rgMatrix[12]);
            AssertMatrixLevel(1.0f, rgMatrix[13]);
            AssertMatrixLevel(0.0f, rgMatrix[14], L"The side pair is a right speaker, so it takes the right channel.");
            AssertMatrixLevel(1.0f, rgMatrix[15]);
        }

        TEST_METHOD(StereoMatrix_MergesBothSourceChannelsIntoASingleSpeaker)
        {
            float rgMatrix[16];

            XAudio2Device::CalculateStereoMatrix(MonoSpeakerMask, 2, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"A single speaker takes the source's left channel.");
            AssertMatrixLevel(1.0f, rgMatrix[1], L"And it takes the source's right channel, which is the merge.");
        }

        TEST_METHOD(StereoMatrix_FillsEverySpeakerForAMonoSource)
        {
            float rgMatrix[16];

            XAudio2Device::CalculateStereoMatrix(FivePointOneSurroundSpeakerMask, 1, rgMatrix);
            for (uint32_t iColumn = 0; iColumn < 6; iColumn++)
            {
                AssertMatrixLevel(1.0f, rgMatrix[iColumn], L"A mono source fills every speaker of the layout, the center included.");
            }

            XAudio2Device::CalculateStereoMatrix(FivePointOneSpeakerMask, 1, rgMatrix);
            for (uint32_t iColumn = 0; iColumn < 6; iColumn++)
            {
                AssertMatrixLevel(1.0f, rgMatrix[iColumn], L"A mono source fills every speaker of the layout, the center included.");
            }

            XAudio2Device::CalculateStereoMatrix(MonoSpeakerMask, 1, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"A single speaker takes a mono source at full level.");
        }

        TEST_METHOD(StereoMatrix_TakesItsSourceChannelCountFromTheLayout_AndWritesNothingForNoLayout)
        {
            float rgMatrix[16];

            XAudio2Device::CalculateStereoMatrix(StereoSpeakerMask, 0, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"No source count is the one channel a mono source has.");
            AssertMatrixLevel(1.0f, rgMatrix[1]);

            XAudio2Device::CalculateStereoMatrix(TwoPointOneSpeakerMask, 3, rgMatrix);
            AssertMatrixLevel(1.0f, rgMatrix[0], L"A source count wider than stereo is the stereo case.");
            AssertMatrixLevel(0.0f, rgMatrix[1]);
            AssertMatrixLevel(1.0f, rgMatrix[2], L"The subwoofer takes the left channel.");
            AssertMatrixLevel(0.0f, rgMatrix[3]);
            AssertMatrixLevel(1.0f, rgMatrix[4]);
            AssertMatrixLevel(1.0f, rgMatrix[5], L"The subwoofer takes the right channel, which is the two-row answer.");

            for (uint32_t iEntry = 0; iEntry < 16; iEntry++)
            {
                rgMatrix[iEntry] = 0.75f;
            }
            XAudio2Device::CalculateStereoMatrix(0, 2, rgMatrix);
            for (uint32_t iEntry = 0; iEntry < 16; iEntry++)
            {
                AssertMatrixLevel(0.75f, rgMatrix[iEntry], L"No layout writes nothing to the caller's matrix.");
            }

            XAudio2Device::CalculateStereoMatrix(StereoSpeakerMask, 2, nullptr);
        }

        TEST_METHOD(Matrix_ReplacesThePanRouting_AndClearingHandsItBack)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 2, 16, 1);

            const float rgBothOntoLeft[4] = { 1.0f, 0.0f, 1.0f, 0.0f };
            Assert::IsTrue(mpDevice->SetMatrix(pStream, rgBothOntoLeft) != 0,
                           L"The stream takes the caller's own routing matrix.");
            Assert::IsTrue(mpDevice->SetMatrix(pStream, nullptr) == 0,
                           L"A matrix the caller has no answer for is refused.");

            mpDevice->ClearMatrix(pStream);
            mpDevice->ClearMatrix(pStream);
            Assert::IsTrue(mpDevice->GetPan(pStream) == XAUDIO2_PAN_CENTER,
                           L"Handing the routing back leaves the pan where it was.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(SetVolume_And_SetPan_RoundTripTheEngineNumberSpaces)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 2, 16, 1, 2.0f, 0.5f, 0.25f);

            Assert::AreEqual(0.5f, mpDevice->GetVolume(pStream), 0.0001f, L"The stream opens at the volume its descriptor names.");
            Assert::AreEqual(0.25f, mpDevice->GetPan(pStream), 0.0001f, L"The stream opens at the pan its descriptor names.");

            mpDevice->SetVolume(pStream, 0.6f);
            Assert::AreEqual(0.6f, mpDevice->GetVolume(pStream), 0.0001f);

            mpDevice->SetPan(pStream, -0.4f);
            Assert::AreEqual(-0.4f, mpDevice->GetPan(pStream), 0.0001f);

            mpDevice->SetPan(pStream, XAUDIO2_PAN_RIGHT + 0.5f);
            Assert::AreEqual(XAUDIO2_PAN_RIGHT, mpDevice->GetPan(pStream), 0.0001f, L"A pan over the range lands on the end of the range.");

            mpDevice->SetPan(pStream, XAUDIO2_PAN_LEFT - 0.5f);
            Assert::AreEqual(XAUDIO2_PAN_LEFT, mpDevice->GetPan(pStream), 0.0001f, L"A pan under the range lands on the end of the range.");

            mpDevice->SetVolume(pStream, -0.5f);
            Assert::AreEqual(XAUDIO2_VOLUME_MIN, mpDevice->GetVolume(pStream), 0.0001f, L"A volume under the range lands on silence.");

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(Submit_RefusesPartialFrames_AndAStretchedQueue)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 2, 8, 0);
            std::vector<uint8_t> rgBytes(4, 0x00);
            XAudio2BlockDesc recDesc{};
            recDesc.LoopCount = XAUDIO2_NO_LOOP_REGION;

            Assert::IsTrue(mpDevice->SubmitStreamBlock(pStream, rgBytes.data(), 3, &recDesc) == 0,
                           L"A block that ends mid-sample is no block.");
            Assert::IsTrue(mpDevice->SubmitStreamBlock(pStream, rgBytes.data(), 4, &recDesc) != 0);

            mpDevice->ReleaseStream(pStream);

            XAudio2Stream* pFull = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgOne(1, 0x00);
            uint32_t cAccepted = 0;
            for (uint32_t dwIndex = 0; dwIndex < XAUDIO2_MAX_QUEUED_BUFFERS + 4; dwIndex++)
            {
                recDesc.Token = (uint64_t)dwIndex + 1;
                if (mpDevice->SubmitStreamBlock(pFull, rgOne.data(), 1, &recDesc) == 0)
                {
                    break;
                }
                cAccepted++;
            }
            Assert::AreEqual((uint32_t)XAUDIO2_MAX_QUEUED_BUFFERS, cAccepted, L"A stream that is not started queues the queue's own limit of blocks and no more.");

            mpDevice->ReleaseStream(pFull);
            CloseOwnDevice();
        }

        TEST_METHOD(GetLatencyBlockBytes_SizesTheBlockTheTargetAsksFor)
        {
            CloseOwnDevice();
            OpenOwnDevice(TEST_MAX_STREAMS, 20);

            XAudio2PcmFormat recFormat{};
            recFormat.SampleRate = 8000;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            Assert::AreEqual(160u, mpDevice->GetLatencyBlockBytes(&recFormat), L"Twenty milliseconds at 8000 bytes a second is 160 bytes.");

            recFormat.SampleRate = 44100;
            recFormat.Channels = 2;
            recFormat.BitsPerSample = 16;
            recFormat.bSigned = 1;
            Assert::AreEqual(3528u, mpDevice->GetLatencyBlockBytes(&recFormat),
                             L"Twenty milliseconds at 44100 frames a second, four bytes a frame, is 3528 bytes.");

            CloseOwnDevice();
        }

        TEST_METHOD(HeadlessDevice_AdvancesNoTimeOfItsOwn)
        {
            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x09);

            SubmitBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), 121);
            Assert::IsTrue(mpDevice->StartStream(pStream) != 0);

            Sleep(30);
            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual((uint64_t)0, recState.PlayedBytes, L"A headless device consumes only when its test advances its clock.");
            Assert::AreEqual(1u, recState.BlocksQueued);

            mpDevice->AdvanceTime(10);
            Assert::AreEqual((uint64_t)80, ReadState(pStream).PlayedBytes);

            mpDevice->ReleaseStream(pStream);
            CloseOwnDevice();
        }

        TEST_METHOD(PlaySample_PlaysItsBlock_AndNamesTheSampleInItsEvents)
        {
            std::vector<uint8_t> rgSample(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x3C);
            XAudio2Stream* pSample = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 301);

            mpDevice->AdvanceTime(50);
            Assert::IsTrue(mpDevice->IsSamplePlaybackDone(pSample) == 0, L"A half played sample is not done.");

            mpDevice->AdvanceTime(50);
            Assert::IsTrue(mpDevice->IsSamplePlaybackDone(pSample) != 0, L"Polling a sample reads the layer's state, with no event drained by the test.");

            XAudio2StreamState recState = ReadState(pSample);
            Assert::AreEqual((uint64_t)rgSample.size(), recState.ConsumedBytes);
            Assert::AreEqual(1u, recState.BlocksReleased);
            Assert::IsTrue(recState.bEnded != 0, L"The layer marks the sample's own block as the end of its chain.");

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);

            Assert::AreEqual((size_t)2, rEvents.size());
            Assert::AreEqual((int)XAudio2Event_BlockReleased, (int)rEvents[0].Kind);
            Assert::AreEqual((uint64_t)301, rEvents[0].Token, L"A sample reports its block by the caller's own token.");
            Assert::IsTrue(rEvents[0].Stream == pSample, L"A sample's events name the sample handle, not a stream the caller set up.");
            Assert::AreEqual((int)XAudio2Event_StreamEnded, (int)rEvents[1].Kind);
            Assert::IsTrue(rEvents[1].Stream == pSample);

            mpDevice->ReleaseSample(pSample);
            CloseOwnDevice();
        }

        TEST_METHOD(PlaySample_PoolsItsVoices_AndRefusesBeyondThePoolCap)
        {
            CloseOwnDevice();
            OpenOwnDevice(TEST_MAX_STREAMS, TEST_LATENCY_MS, TEST_MAX_SAMPLES);

            std::vector<uint8_t> rgSample(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x11);

            XAudio2Stream* pFirst = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 401);
            XAudio2Stream* pSecond = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 402);
            Assert::IsTrue(pFirst != pSecond, L"A voice that is playing a sample is no free slot for the next sample.");

            XAudio2PcmFormat recFormat{};
            XAudio2BlockDesc recDesc{};
            recFormat.SampleRate = TEST_SAMPLE_RATE;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            recFormat.bSigned = 0;
            recDesc.Token = 403;
            Assert::IsTrue(mpDevice->PlaySample(&recFormat, rgSample.data(), (uint32_t)rgSample.size(), &recDesc) == nullptr,
                           L"A pool of two voices answers no voice to the third sample its first two are still playing.");

            mpDevice->ReleaseSample(pFirst);
            XAudio2Stream* pThird = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 404);
            Assert::IsTrue(pThird == pFirst, L"The voice a released sample leaves behind is the voice the next sample reuses.");

            mpDevice->ReleaseSample(pSecond);
            mpDevice->ReleaseSample(pThird);
            CloseOwnDevice();
        }

        TEST_METHOD(ReleaseSample_StopsAPlayingSample_AndReportsItsBlockReleased)
        {
            std::vector<uint8_t> rgSample(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x55);
            XAudio2Stream* pSample = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 501);

            mpDevice->AdvanceTime(25);
            mpDevice->ReleaseSample(pSample);

            Assert::IsTrue(mpDevice->IsSamplePlaybackDone(pSample) != 0, L"A released sample is done playing.");
            XAudio2StreamState recState = ReadState(pSample);
            Assert::AreEqual(1u, recState.BlocksReleased, L"A released sample reports its block released, so the caller owns its data again.");
            Assert::AreEqual((uint64_t)0, recState.ConsumedBytes, L"A block dropped by the release is not counted consumed.");

            std::vector<XAudio2StreamEvent> rEvents;
            XAudio2EventCursor ullCursor = 0;
            DrainAllEvents(rEvents, &ullCursor);
            Assert::AreEqual(1u, CountEventsOfKind(rEvents, XAudio2Event_BlockReleased));
            Assert::AreEqual(0u, CountEventsOfKind(rEvents, XAudio2Event_StreamEnded), L"A stopped sample never played its chain out, so it reports no end.");
            Assert::AreEqual((uint64_t)501, rEvents[0].Token);

            mpDevice->ReleaseStream(pSample);
            XAudio2Stream* pReuse = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 502);
            Assert::IsTrue(pReuse == pSample, L"ReleaseStream answers a voice of the pool as the no-op the header says it is, so its voice is still there.");

            mpDevice->ReleaseSample(pReuse);
            CloseOwnDevice();
        }

        TEST_METHOD(PlaySample_RebuildsThePooledVoiceForAnotherLayout_AndItsCountsStartAtZero)
        {
            std::vector<uint8_t> rgMono8(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x22);
            XAudio2Stream* pSample = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgMono8.data(), (uint32_t)rgMono8.size(), 601);

            mpDevice->AdvanceTime(50);
            mpDevice->ReleaseSample(pSample);

            std::vector<uint8_t> rgStereo16(ONE_HUNDRED_MS_OF_STEREO16_AT_44100_IN_BYTES, 0x00);
            XAudio2Stream* pWide = StartSample(44100, 2, 16, 1, rgStereo16.data(), (uint32_t)rgStereo16.size(), 602);
            Assert::IsTrue(pWide == pSample, L"The pool rebuilds its own voice onto the new layout, rather than opening a second voice.");
            Assert::IsTrue(mpDevice->IsSamplePlaybackDone(pWide) == 0, L"The sample on the rebuilt voice is playing.");

            XAudio2StreamState recState = ReadState(pWide);
            Assert::AreEqual((uint64_t)0, recState.PlayedBytes, L"A sample on a reused voice counts its own bytes, not the ones the sample before it counted.");

            mpDevice->AdvanceTime(50);
            recState = ReadState(pWide);
            Assert::AreEqual((uint64_t)FIFTY_MS_OF_STEREO16_AT_44100_IN_BYTES, recState.PlayedBytes,
                             L"The rebuilt voice reads at the rate of the layout the new sample names.");
            Assert::AreEqual((uint64_t)0, recState.ConsumedBytes, L"A half played sample has not been played out, so nothing is consumed yet.");

            mpDevice->ReleaseSample(pWide);
            CloseOwnDevice();
        }

        TEST_METHOD(PlaySample_RefusesAnInvalidLayout_AClosedDevice_AndMissingArguments)
        {
            std::vector<uint8_t> rgSample(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x33);
            XAudio2PcmFormat recFormat{};
            XAudio2BlockDesc recDesc{};

            recFormat.SampleRate = TEST_SAMPLE_RATE;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            recDesc.Token = 701;

            Assert::IsTrue(mpDevice->PlaySample(&recFormat, rgSample.data(), (uint32_t)rgSample.size(), &recDesc) != nullptr);

            XAudio2PcmFormat recRefused = recFormat;
            recRefused.Channels = 3;
            Assert::IsTrue(mpDevice->PlaySample(&recRefused, rgSample.data(), (uint32_t)rgSample.size(), &recDesc) == nullptr,
                           L"A sample of a layout the validation refuses answers no sample handle.");

            Assert::IsTrue(mpDevice->PlaySample((const XAudio2PcmFormat*)nullptr, rgSample.data(), (uint32_t)rgSample.size(), &recDesc) == nullptr,
                           L"A sample with no layout answers no sample handle.");
            Assert::IsTrue(mpDevice->PlaySample(&recFormat, nullptr, (uint32_t)rgSample.size(), &recDesc) == nullptr);
            Assert::IsTrue(mpDevice->PlaySample(&recFormat, rgSample.data(), (uint32_t)rgSample.size(), nullptr) == nullptr);

            CloseOwnDevice();

            Assert::IsTrue(mpDevice->PlaySample(&recFormat, rgSample.data(), (uint32_t)rgSample.size(), &recDesc) == nullptr,
                           L"A closed device has no sample pool to hand a voice out of.");
        }

        TEST_METHOD(PlayStreamBlock_SubmitsAndStartsInOneCall_AndARefusedBlockStartsNothing)
        {
            std::vector<uint8_t> rgBlock(ONE_HUNDRED_MS_OF_STEREO16_AT_44100_IN_BYTES, 0x00);
            XAudio2Stream* pStream = OpenStream(44100, 2, 16, 1);

            XAudio2BlockDesc recDesc{};
            recDesc.Token = 801;
            recDesc.bEndOfStream = 1;
            Assert::IsTrue(mpDevice->PlayStreamBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), &recDesc) != 0);

            XAudio2StreamState recState = ReadState(pStream);
            Assert::AreEqual(1u, recState.BlocksQueued, L"PlayStreamBlock queues the block and starts the stream in one call.");
            Assert::IsTrue(recState.bPlaying != 0);

            XAudio2BlockDesc recPartial{};
            recPartial.Token = 802;
            Assert::IsTrue(mpDevice->PlayStreamBlock(pStream, rgBlock.data(), 101, &recPartial) == 0);
            recState = ReadState(pStream);
            Assert::AreEqual(1u, recState.BlocksQueued, L"The refused submit leaves the queue the caller already filled.");
            Assert::AreEqual(0u, recState.BlocksReleased, L"A refused block never joined the queue to be released.");

            mpDevice->ReleaseStream(pStream);

            XAudio2Stream* pFresh = OpenStream(44100, 2, 16, 1);
            Assert::IsTrue(mpDevice->PlayStreamBlock(pFresh, rgBlock.data(), 101, &recPartial) == 0);
            Assert::IsTrue(ReadState(pFresh).bPlaying == 0, L"A stream a refused block never started stays stopped.");
            mpDevice->ReleaseStream(pFresh);

            CloseOwnDevice();
        }

        TEST_METHOD(SetVolumePanRateRatio_ServeASampleVoice_AndTheCallersOwnStream)
        {
            std::vector<uint8_t> rgSample(ONE_HUNDRED_MS_IN_SAMPLES * TEST_FRAME_BYTES, 0x44);
            XAudio2Stream* pSample = StartSample(TEST_SAMPLE_RATE, 1, 8, 0, rgSample.data(), (uint32_t)rgSample.size(), 901);

            mpDevice->SetVolume(pSample, 0.5f);
            mpDevice->SetPan(pSample, XAUDIO2_PAN_LEFT);
            Assert::AreEqual(0.5f, mpDevice->GetVolume(pSample), L"A sample's volume is the volume of the voice the pool gave it.");
            Assert::AreEqual(XAUDIO2_PAN_LEFT, mpDevice->GetPan(pSample));

            Assert::IsTrue(mpDevice->SetRatio(pSample, 4.0f) != 0);
            Assert::AreEqual(XAUDIO2_DEFAULT_FREQ_RATIO, mpDevice->GetRatio(pSample), 0.0001f, L"A voice the pool opened with no ratio declaration clamps a wider pitch ask to the engine's own default.");
            Assert::IsTrue(mpDevice->SetRatio(pSample, 1.5f) != 0);
            Assert::AreEqual(1.5f, mpDevice->GetRatio(pSample), 0.0001f, L"A pitch inside the declaration reaches the voice.");
            Assert::IsTrue(mpDevice->SetRate(pSample, 16000) != 0);

            XAudio2Stream* pStream = OpenStream(TEST_SAMPLE_RATE, 1, 8, 0);
            mpDevice->SetVolume(pStream, 0.25f);
            Assert::AreEqual(0.25f, mpDevice->GetVolume(pStream), L"One setter serves a caller's stream as it serves a pooled voice.");
            Assert::IsTrue(mpDevice->SetRate(pStream, 16000) != 0);
            Assert::IsTrue(mpDevice->SetRatio(pStream, 4.0f) != 0);

            Assert::IsTrue(mpDevice->StopSample(pStream, 0) == 0, L"StopSample is a sample's own call: a caller's stream stops with StopStream.");
            Assert::IsTrue(mpDevice->IsSamplePlaybackDone(pStream) != 0, L"A handle the pool never handed out answers done.");

            mpDevice->ReleaseStream(pStream);
            mpDevice->ReleaseSample(pSample);
            CloseOwnDevice();
        }

    };

    TEST_CLASS(XAudio2SharedDeviceTests)
    {
    public:

        static constexpr uint32_t SampleRate = 8000;
        static constexpr uint32_t OneHundredMsOfBytes = 800;

        static constexpr uint32_t StereoSpeakerMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        static constexpr uint32_t QuadSpeakerMask = StereoSpeakerMask | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT;

        TEST_METHOD(SharedDeviceCallsForwardToTheDeviceAndItsReferenceCount)
        {
            XAudio2_SetHeadless(1);

            const int cReferencesBefore = XAudio2_GetReferenceCount();

            XAudio2DeviceDesc recDesc{};
            recDesc.MaxStreams = 4;
            recDesc.LatencyMs = 20;
            recDesc.bHeadless = 1;
            Assert::IsTrue(XAudio2_AddReference(&recDesc) != 0, L"The shared device answers the test's reference.");
            Assert::AreEqual(cReferencesBefore + 1, XAudio2_GetReferenceCount(), L"The C surface counts the reference it took on the shared device.");
            Assert::IsTrue(XAudio2_IsOpen() != 0, L"The shared device is open while references are held.");

            Assert::IsTrue(XAudio2_GetChannels() > 0, L"An open device answers the channel count it mixes at.");
            Assert::IsTrue(XAudio2_GetSampleRate() > 0, L"An open device answers the rate it mixes at.");
            Assert::IsTrue(XAudio2_GetChannelMask() != 0, L"An open device answers the speaker layout it renders into.");

            XAudio2PcmFormat recFormat{};
            recFormat.SampleRate = SampleRate;
            recFormat.Channels = 1;
            recFormat.BitsPerSample = 8;
            recFormat.bSigned = 0;
            Assert::IsTrue(XAudio2_IsFormatNative(&recFormat) != 0, L"8-bit unsigned mono is a layout the engine takes as it is.");
            Assert::IsTrue(XAudio2_IsFormatValid(&recFormat) != 0, L"The validation the C surface answers is the class's.");

            XAudio2StreamDesc recStreamDesc{};
            recStreamDesc.Format = recFormat;
            recStreamDesc.MaxFrequencyRatio = XAUDIO2_DEFAULT_FREQ_RATIO;
            recStreamDesc.Volume = XAUDIO2_UNITY_GAIN;
            recStreamDesc.Pan = XAUDIO2_PAN_CENTER;
            XAudio2Stream* pStream = XAudio2_AcquireStream(&recStreamDesc);
            Assert::IsTrue(pStream != nullptr, L"The shared device hands out a stream of a valid layout.");

            Assert::IsTrue(XAudio2_GetLatencyBlockBytes(&recFormat) > 0, L"The latency target sizes a block of the layout.");

            std::vector<uint8_t> rgBlock(OneHundredMsOfBytes, 0x40);
            XAudio2BlockDesc recBlockDesc{};
            recBlockDesc.Token = 901;
            Assert::IsTrue(XAudio2_SubmitStreamBlock(pStream, rgBlock.data(), (uint32_t)rgBlock.size(), &recBlockDesc) != 0,
                           L"The C surface submits the caller's block to the stream of the shared device.");
            Assert::IsTrue(XAudio2_StartStream(pStream) != 0, L"The C surface starts the stream of the shared device.");

            XAudio2_SetVolume(pStream, 0.5f);
            Assert::AreEqual(0.5f, XAudio2_GetVolume(pStream), 0.0001f, L"The volume the C surface set is the stream's.");
            XAudio2_SetPan(pStream, -0.25f);
            Assert::AreEqual(-0.25f, XAudio2_GetPan(pStream), 0.0001f, L"The pan the C surface set is the stream's.");
            Assert::IsTrue(XAudio2_SetRate(pStream, 16000) != 0, L"The C surface moves the stream's rate.");
            Assert::IsTrue(XAudio2_SetRatio(pStream, 1.5f) != 0, L"The C surface sets the pitch ratio.");
            Assert::AreEqual(1.5f, XAudio2_GetRatio(pStream), 0.0001f, L"The ratio the C surface set is the stream's.");

            float rgMatrix[1] = { 0.75f };
            Assert::IsTrue(XAudio2_SetMatrix(pStream, rgMatrix) != 0, L"The C surface installs the caller's routing matrix.");
            XAudio2_ClearMatrix(pStream);
            Assert::IsTrue(XAudio2_SetStreamWatermark(pStream, 100) != 0, L"The C surface arms a byte mark on the stream.");

            const uint64_t ullRenderSamplesBefore = XAudio2_GetRenderSamples();
            XAudio2_AdvanceTime(100);
            Assert::IsTrue(XAudio2_GetRenderSamples() > ullRenderSamplesBefore,
                           L"On a headless device the audio clock moves with the time the C surface advances.");

            XAudio2StreamState recState{};
            XAudio2_GetStreamState(pStream, &recState);
            Assert::IsTrue(recState.ConsumedBytes > 0, L"The stream of the shared device counts the bytes its blocks consumed.");

            XAudio2StreamEvent rgEvents[XAUDIO2_MAX_DRAIN_EVENTS];
            uint32_t cEvents = 0;
            int bOverrun = 0;
            XAudio2EventCursor ullCursor = 0;
            const uint32_t cDrained = XAudio2_DrainEvents(0, XAUDIO2_MAX_DRAIN_EVENTS, rgEvents, &cEvents, &bOverrun, &ullCursor);
            Assert::AreEqual(cEvents, cDrained, L"The C surface hands over the events the drain found.");
            Assert::IsTrue(cEvents > 0, L"The block the advanced time consumed reports its release through the C surface.");

            Assert::IsTrue(XAudio2_StopStream(pStream, 0) != 0);
            XAudio2_ReleaseStream(pStream);

            std::vector<uint8_t> rgSample(OneHundredMsOfBytes, 0x11);
            XAudio2BlockDesc recSampleDesc{};
            recSampleDesc.Token = 902;
            XAudio2Stream* pSample = XAudio2_PlaySample(&recFormat, rgSample.data(), (uint32_t)rgSample.size(), &recSampleDesc);
            Assert::IsTrue(pSample != nullptr, L"The C surface plays a sample on the shared device's sample pool.");
            Assert::IsTrue(XAudio2_IsSamplePlaybackDone(pSample) == 0, L"A sample that has played no time is not done.");
            Assert::IsTrue(XAudio2_StopSample(pSample, 0) != 0, L"The C surface stops a playing sample.");
            Assert::IsTrue(XAudio2_IsSamplePlaybackDone(pSample) != 0, L"A stopped sample reports done.");
            XAudio2_ReleaseSample(pSample);

            XAudio2_ReleaseReference();
            Assert::AreEqual(cReferencesBefore, XAudio2_GetReferenceCount(), L"The test's reference leaves the shared device as it found it.");
            Assert::AreEqual(XAudio2_GetReferenceCount() != 0 ? 1 : 0, XAudio2_IsOpen() != 0 ? 1 : 0,
                             L"The shared device is open exactly while a reference is held.");
        }

        TEST_METHOD(SharedDevicePanRecipesAnswerThroughTheCSurface)
        {
            float rgGains[2] = { 0.0f, 0.0f };
            XAudio2_CalculatePanGains(1, 0.0f, rgGains);
            Assert::AreEqual(0.5f, rgGains[0], 0.0001f, L"The center of a mono stream is half onto each side.");
            Assert::AreEqual(0.5f, rgGains[1], 0.0001f);

            float rgMatrix[8] = {};
            XAudio2_CalculatePanMatrix(StereoSpeakerMask, 1, 2, -1.0f, rgMatrix);
            Assert::AreEqual(1.0f, rgMatrix[0], 0.0001f, L"Full left gives the whole signal to the front left speaker.");
            Assert::AreEqual(0.0f, rgMatrix[1], 0.0001f);

            XAudio2_CalculateStereoMatrix(QuadSpeakerMask, 2, rgMatrix);
            Assert::AreEqual(1.0f, rgMatrix[0], 0.0001f, L"The stereo source's left channel fills the layout's left speakers.");
            Assert::AreEqual(0.0f, rgMatrix[1], 0.0001f, L"and nothing of it goes to the layout's right speakers.");
        }
    };
}
