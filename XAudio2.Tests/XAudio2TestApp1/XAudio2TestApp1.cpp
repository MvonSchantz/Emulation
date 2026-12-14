#include "XAudio2System.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

#include <windows.h>
#include <mmreg.h>

namespace
{
    const uint32_t TONE_SAMPLE_RATE = 48000;
    const uint32_t TONE_CHANNELS = 1;
    const uint32_t TONE_BYTES_PER_SAMPLE = 2;

    const uint32_t TONE_SECONDS = 32;
    const double TONE_HERTZ = 440.0;
    const int16_t TONE_AMPLITUDE = 9000;

    const double TONE_TWO_PI = 6.283185307179586;

    const uint32_t DEVICE_LATENCY_MS = 20;
    const uint32_t MAX_QUEUED_BLOCKS = 4;
    const uint32_t END_TIMEOUT_MS = 10000;

    const uint32_t SWEEP_MS = 4000;

    const uint32_t TOUR_STEP_MS = 2000;

    float SweepPanAtFrame(uint32_t dwFrame)
    {
        uint32_t dwMs = dwFrame * 1000 / TONE_SAMPLE_RATE;
        uint32_t dwPhase = dwMs % SWEEP_MS;
        uint32_t dwHalfPhase = (dwPhase < SWEEP_MS / 2) ? dwPhase : SWEEP_MS - dwPhase;

        return XAUDIO2_PAN_LEFT + 2.0f * (float)dwHalfPhase / (float)(SWEEP_MS / 2);
    }

    const uint32_t cSpeakerSlots = 18;

    const char* SpeakerNameOfMaskBit(uint32_t dwMaskBit)
    {
        if (dwMaskBit == SPEAKER_FRONT_LEFT) { return "FrontLeft"; }
        if (dwMaskBit == SPEAKER_FRONT_RIGHT) { return "FrontRight"; }
        if (dwMaskBit == SPEAKER_FRONT_CENTER) { return "FrontCenter"; }
        if (dwMaskBit == SPEAKER_LOW_FREQUENCY) { return "LowFrequency"; }
        if (dwMaskBit == SPEAKER_BACK_LEFT) { return "BackLeft"; }
        if (dwMaskBit == SPEAKER_BACK_RIGHT) { return "BackRight"; }
        if (dwMaskBit == SPEAKER_FRONT_LEFT_OF_CENTER) { return "FrontLeftOfCenter"; }
        if (dwMaskBit == SPEAKER_FRONT_RIGHT_OF_CENTER) { return "FrontRightOfCenter"; }
        if (dwMaskBit == SPEAKER_BACK_CENTER) { return "BackCenter"; }
        if (dwMaskBit == SPEAKER_SIDE_LEFT) { return "SideLeft"; }
        if (dwMaskBit == SPEAKER_SIDE_RIGHT) { return "SideRight"; }
        if (dwMaskBit == SPEAKER_TOP_CENTER) { return "TopCenter"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_LEFT) { return "TopFrontLeft"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_CENTER) { return "TopFrontCenter"; }
        if (dwMaskBit == SPEAKER_TOP_FRONT_RIGHT) { return "TopFrontRight"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_LEFT) { return "TopBackLeft"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_CENTER) { return "TopBackCenter"; }
        if (dwMaskBit == SPEAKER_TOP_BACK_RIGHT) { return "TopBackRight"; }

        return "Unknown";
    }

    uint32_t CollectEndpointSpeakerNames(uint32_t dwChannelMask, const char* rgSpeakerNames[cSpeakerSlots])
    {
        uint32_t cSpeakers = 0;
        for (uint32_t iBit = 0; iBit < cSpeakerSlots; iBit++)
        {
            const uint32_t dwMaskBit = 1u << iBit;
            if ((dwChannelMask & dwMaskBit) != 0)
            {
                rgSpeakerNames[cSpeakers] = SpeakerNameOfMaskBit(dwMaskBit);
                cSpeakers++;
            }
        }

        return cSpeakers;
    }

    std::string DescribeSideSpeakers(uint32_t dwChannelMask, uint32_t cChannels, float fPan,
                                     const char* rgSpeakerNames[cSpeakerSlots])
    {
        float rgMatrix[TONE_CHANNELS * cSpeakerSlots];
        XAudio2_CalculatePanMatrix(dwChannelMask, TONE_CHANNELS, cChannels, fPan, rgMatrix);

        std::string sDescription;
        for (uint32_t iSlot = 0; iSlot < cChannels; iSlot++)
        {
            float fLevel = 0.0f;
            for (uint32_t dwRow = 0; dwRow < TONE_CHANNELS; dwRow++)
            {
                if (rgMatrix[dwRow * cChannels + iSlot] > fLevel)
                {
                    fLevel = rgMatrix[dwRow * cChannels + iSlot];
                }
            }
            if (fLevel > 0.0f)
            {
                if (!sDescription.empty())
                {
                    sDescription += "+";
                }
                sDescription += (iSlot < cSpeakerSlots) ? rgSpeakerNames[iSlot] : "Unknown";
            }
        }

        return sDescription;
    }

    void FillSingleSpeakerMatrix(uint32_t cChannels, uint32_t iSlot, float* rgMatrix)
    {
        for (uint32_t iEntry = 0; iEntry < TONE_CHANNELS * cChannels; iEntry++)
        {
            rgMatrix[iEntry] = 0.0f;
        }
        for (uint32_t dwRow = 0; dwRow < TONE_CHANNELS; dwRow++)
        {
            rgMatrix[dwRow * cChannels + iSlot] = 1.0f;
        }
    }

    std::string FormatMatrix(uint32_t cRows, uint32_t cColumns, const float* rgMatrix)
    {
        char rgValue[16];
        std::string sMatrix = "[ ";
        for (uint32_t iEntry = 0; iEntry < cRows * cColumns; iEntry++)
        {
            snprintf(rgValue, sizeof(rgValue), "%.2f", (double)rgMatrix[iEntry]);
            sMatrix += rgValue;
            sMatrix += ((iEntry + 1 == cRows * cColumns) ? " ]" : ", ");
        }

        return sMatrix;
    }

    std::string DescribePanMatrix(uint32_t dwChannelMask, uint32_t cChannels, float fPan)
    {
        std::vector<float> rgMatrix((size_t)TONE_CHANNELS * cChannels, 0.0f);
        XAudio2_CalculatePanMatrix(dwChannelMask, TONE_CHANNELS, cChannels, fPan, rgMatrix.data());

        return FormatMatrix(TONE_CHANNELS, cChannels, rgMatrix.data());
    }

}

int main()
{
    printf("Tone: %.0f Hz sine, %u Hz %u-channel %u-bit, %u seconds, out of the device Windows\n"
           "has active. Each speaker plays it alone for %u ms in turn: read the word, listen.\n"
           "Then the pan sweeps left to right. Every line names the speaker or speakers and prints\n"
           "the routing matrix in use: the tone's channel rows by the device's channels.\n",
           TONE_HERTZ, TONE_SAMPLE_RATE, TONE_CHANNELS, TONE_BYTES_PER_SAMPLE * 8, TONE_SECONDS, TOUR_STEP_MS);

    XAudio2_SetHeadless(0);
    if (XAudio2_IsHeadless() != 0)
    {
        printf("FAIL: the headless switch is installed, so this program would play no sound.\n");
        return 1;
    }

    struct XAudio2PcmFormat recFormat
    {
    };
    recFormat.SampleRate = TONE_SAMPLE_RATE;
    recFormat.Channels = TONE_CHANNELS;
    recFormat.BitsPerSample = TONE_BYTES_PER_SAMPLE * 8;
    recFormat.bSigned = 1;
    recFormat.bByteSwapped = 0;

    struct XAudio2DeviceDesc recDesc
    {
    };
    recDesc.Channels = 0;
    recDesc.SampleRate = 0;
    recDesc.MaxStreams = 2;
    recDesc.LatencyMs = DEVICE_LATENCY_MS;
    recDesc.bHeadless = 0;

    if (XAudio2_AddReference(&recDesc) == 0)
    {
        printf("FAIL: the audio engine answered no device, which is what a machine with no\n"
               "sound device answers.\n");
        return 1;
    }

    const uint32_t dwChannelMask = XAudio2_GetChannelMask();
    const uint32_t cEndpointChannels = XAudio2_GetChannels();
    const char* rgSpeakerNames[cSpeakerSlots];
    for (uint32_t iSlot = 0; iSlot < cSpeakerSlots; iSlot++)
    {
        rgSpeakerNames[iSlot] = "Unknown";
    }
    const uint32_t cEndpointSpeakers = CollectEndpointSpeakerNames(dwChannelMask, rgSpeakerNames);

    printf("Device: %u channels at %u Hz, mask 0x%08X.\n", cEndpointChannels, XAudio2_GetSampleRate(), dwChannelMask);

    const uint32_t cFrames = TONE_SAMPLE_RATE * TONE_SECONDS;
    std::vector<int16_t> rgTone((size_t)cFrames * TONE_CHANNELS, 0);
    for (uint32_t dwFrame = 0; dwFrame < cFrames; dwFrame++)
    {
        double dAngle = (double)dwFrame * TONE_TWO_PI * TONE_HERTZ / (double)TONE_SAMPLE_RATE;
        int16_t iSample = (int16_t)(sin(dAngle) * (double)TONE_AMPLITUDE);
        for (uint32_t dwChannel = 0; dwChannel < TONE_CHANNELS; dwChannel++)
        {
            rgTone[(size_t)dwFrame * TONE_CHANNELS + dwChannel] = iSample;
        }
    }

    const uint32_t cbBlockBytes = XAudio2_GetLatencyBlockBytes(&recFormat);
    const uint32_t cbFrameBytes = TONE_CHANNELS * TONE_BYTES_PER_SAMPLE;
    const uint32_t cBlockFrames = cbBlockBytes / cbFrameBytes;
    const uint32_t cBlocks = (cFrames + cBlockFrames - 1) / cBlockFrames;

    struct XAudio2StreamDesc recStreamDesc
    {
    };
    recStreamDesc.Format = recFormat;
    recStreamDesc.MaxFrequencyRatio = 1.0f;
    recStreamDesc.Volume = XAUDIO2_UNITY_GAIN;
    recStreamDesc.Pan = XAUDIO2_PAN_CENTER;
    recStreamDesc.LatencyMs = 0;
    recStreamDesc.bResampleFilter = 0;

    XAudio2Stream* pStream = XAudio2_AcquireStream(&recStreamDesc);
    if (pStream == nullptr)
    {
        printf("FAIL: the stream of the tone's layout would not open on the device.\n");
        XAudio2_ReleaseReference();
        return 1;
    }

    if (XAudio2_StartStream(pStream) == 0)
    {
        printf("FAIL: the stream would not start.\n");
        XAudio2_ReleaseStream(pStream);
        XAudio2_ReleaseReference();
        return 1;
    }

    XAudio2EventCursor ullCursor = 0;
    uint32_t dwBlocksSubmitted = 0;
    uint32_t dwReleases = 0;
    int bStreamEnded = 0;
    int bStreamErrored = 0;
    const uint64_t ullStartMs = (uint64_t)GetTickCount64();

    const uint64_t ullTourMs = (uint64_t)cEndpointSpeakers * (uint64_t)TOUR_STEP_MS;
    const std::string sLeftSide = DescribeSideSpeakers(dwChannelMask, cEndpointChannels, XAUDIO2_PAN_LEFT,
                                                       rgSpeakerNames);
    const std::string sRightSide = DescribeSideSpeakers(dwChannelMask, cEndpointChannels, XAUDIO2_PAN_RIGHT,
                                                        rgSpeakerNames);
    const uint32_t NO_STEP = 0xFFFFFFFFu;
    uint32_t dwLastStep = NO_STEP;
    float fLastPan = XAUDIO2_PAN_CENTER;
    std::vector<float> rgSingleSpeaker((size_t)TONE_CHANNELS * cEndpointChannels, 0.0f);

    while (bStreamEnded == 0 && bStreamErrored == 0 &&
           (uint64_t)GetTickCount64() - ullStartMs < (uint64_t)TONE_SECONDS * 1000 + END_TIMEOUT_MS)
    {
        const uint64_t ullElapsedMs = (uint64_t)GetTickCount64() - ullStartMs;
        const uint32_t dwStep = (ullElapsedMs < ullTourMs) ? (uint32_t)(ullElapsedMs / TOUR_STEP_MS)
                                                          : cEndpointSpeakers;
        if (dwStep != dwLastStep)
        {
            if (dwStep < cEndpointSpeakers)
            {
                FillSingleSpeakerMatrix(cEndpointChannels, dwStep, rgSingleSpeaker.data());


                XAudio2_SetMatrix(pStream, rgSingleSpeaker.data());
                printf("%s  %s\n", rgSpeakerNames[dwStep],
                       FormatMatrix(TONE_CHANNELS, cEndpointChannels, rgSingleSpeaker.data()).c_str());
            }
            else
            {
                XAudio2_ClearMatrix(pStream);
                printf("sweep: %s  ->  %s every %u ms, center %s\n", sLeftSide.c_str(), sRightSide.c_str(),
                       SWEEP_MS, DescribePanMatrix(dwChannelMask, cEndpointChannels, XAUDIO2_PAN_CENTER).c_str());
            }
            dwLastStep = dwStep;
        }

        struct XAudio2StreamState recState
        {
        };
        XAudio2_GetStreamState(pStream, &recState);

        if (dwBlocksSubmitted < cBlocks && recState.BlocksQueued < MAX_QUEUED_BLOCKS)
        {
            struct XAudio2BlockDesc recBlockDesc
            {
            };
            recBlockDesc.LoopBeginSamples = 0;
            recBlockDesc.LoopLengthSamples = 0;
            recBlockDesc.LoopCount = XAUDIO2_NO_LOOP_REGION;
            recBlockDesc.PlayBeginSamples = 0;
            recBlockDesc.PlayLengthSamples = 0;
            recBlockDesc.bEndOfStream = (dwBlocksSubmitted + 1 == cBlocks) ? 1 : 0;
            recBlockDesc.Token = (uint64_t)dwBlocksSubmitted + 1;

            const uint32_t dwFrame = dwBlocksSubmitted * cBlockFrames;
            const uint32_t cbBytes = (cFrames - dwFrame < cBlockFrames) ? (cFrames - dwFrame) * cbFrameBytes
                                                                        : cbBlockBytes;

            if (dwStep >= cEndpointSpeakers)
            {
                const float fPan = SweepPanAtFrame(dwFrame);
                if (fPan == XAUDIO2_PAN_LEFT && fLastPan != XAUDIO2_PAN_LEFT)
                {
                    printf("pan left: %s  %s\n", sLeftSide.c_str(),
                           DescribePanMatrix(dwChannelMask, cEndpointChannels, XAUDIO2_PAN_LEFT).c_str());
                }
                if (fPan == XAUDIO2_PAN_RIGHT && fLastPan != XAUDIO2_PAN_RIGHT)
                {
                    printf("pan right: %s  %s\n", sRightSide.c_str(),
                           DescribePanMatrix(dwChannelMask, cEndpointChannels, XAUDIO2_PAN_RIGHT).c_str());
                }
                fLastPan = fPan;
                XAudio2_SetPan(pStream, fPan);
            }
            if (XAudio2_SubmitStreamBlock(pStream, rgTone.data() + (size_t)dwFrame * TONE_CHANNELS, cbBytes,
                                           &recBlockDesc) == 0)
            {
                printf("FAIL: the stream refused block %llu of %u bytes.\n",
                       (unsigned long long)recBlockDesc.Token, cbBytes);
                bStreamErrored = 1;
                break;
            }
            dwBlocksSubmitted++;
        }

        struct XAudio2StreamEvent rgEvents[XAUDIO2_MAX_DRAIN_EVENTS];
        uint32_t cEvents = 0;
        int bOverrun = 0;
        XAudio2EventCursor ullNewCursor = ullCursor;
        XAudio2_DrainEvents(ullCursor, XAUDIO2_MAX_DRAIN_EVENTS, rgEvents, &cEvents, &bOverrun, &ullNewCursor);
        ullCursor = ullNewCursor;
        for (uint32_t dwIndex = 0; dwIndex < cEvents; dwIndex++)
        {
            if (rgEvents[dwIndex].Kind == XAudio2Event_BlockReleased)
            {
                dwReleases++;
            }
            else if (rgEvents[dwIndex].Kind == XAudio2Event_StreamEnded)
            {
                bStreamEnded = 1;
            }
            else if (rgEvents[dwIndex].Kind == XAudio2Event_StreamError)
            {
                printf("FAIL: the engine reported a stream error, code 0x%08X.\n", rgEvents[dwIndex].Status);
                bStreamErrored = 1;
            }
        }

        Sleep(5);
    }

    struct XAudio2StreamState recFinalState
    {
    };
    XAudio2_GetStreamState(pStream, &recFinalState);
    const uint32_t dwAllBlocksReleased = (dwReleases == dwBlocksSubmitted) ? 1 : 0;

    XAudio2_StopStream(pStream, 0);
    XAudio2_ReleaseStream(pStream);
    XAudio2_ReleaseReference();

    const int bConsumedWholeTone = (recFinalState.ConsumedBytes == (uint64_t)cFrames * cbFrameBytes) ? 1 : 0;
    if (bStreamErrored != 0)
    {
        printf("FAIL: the stream reported an error.\n");
        return 1;
    }
    if (bStreamEnded == 0)
    {
        printf("FAIL: the stream never reported its end.\n");
        return 1;
    }
    if (bConsumedWholeTone == 0)
    {
        printf("FAIL: the consumed byte count is not the whole tone.\n");
        return 1;
    }
    if (dwAllBlocksReleased == 0)
    {
        printf("FAIL: %u of %u blocks never reported their release.\n", dwBlocksSubmitted - dwReleases,
               dwBlocksSubmitted);
        return 1;
    }

    printf("PASS\n");
    return 0;
}
