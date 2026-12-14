#pragma once

#include "XAudio2System.h"

#define XAUDIO2_HELPER_FUNCTIONS
#include <math.h>
#include <xaudio2.h>

#include <atomic>
#include <deque>
#include <mutex>
#include <vector>

class XAudio2DeviceImplementation;
struct XAudio2Stream;

class XAudio2VoiceCallback : public IXAudio2VoiceCallback
{
public:
    XAudio2VoiceCallback()
    {
        pStream = nullptr;
    }

    STDMETHOD(QueryInterface)(REFIID riid, void** ppvObject)
    {
        (void)riid;
        if (ppvObject != nullptr)
        {
            *ppvObject = nullptr;
        }
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)()
    {
        return 1;
    }
    STDMETHOD_(ULONG, Release)()
    {
        return 1;
    }

    STDMETHOD_(void, OnVoiceProcessingPassStart)(UINT32 BytesRequired)
    {
        (void)BytesRequired;
    }
    STDMETHOD_(void, OnVoiceProcessingPassEnd)()
    {
    }
    STDMETHOD_(void, OnStreamEnd)();
    STDMETHOD_(void, OnBufferStart)(void* pBufferContext)
    {
        (void)pBufferContext;
    }
    STDMETHOD_(void, OnBufferEnd)(void* pBufferContext);
    STDMETHOD_(void, OnLoopEnd)(void* pBufferContext);
    STDMETHOD_(void, OnVoiceError)(void* pBufferContext, HRESULT Error);

    XAudio2Stream* pStream;
};

struct XAudio2SubmittedBlock
{
    uint64_t ullToken;
    uint32_t cbBytes;
    uint32_t cbPlayBeginBytes;
    uint32_t cbPlayLengthBytes;
    uint32_t cbLoopBeginBytes;
    uint32_t cbLoopLengthBytes;
    uint32_t dwLoopCount;
    uint32_t cbPositionBytes;
    uint32_t dwRegionPassesDone;
    int bEndOfStream;
    std::vector<uint8_t> rgStaged;
    const void* pvSubmit;
};

struct XAudio2EventEntry
{
    XAudio2StreamEvent Event;
    uint64_t ullSequence;
};

class XAudio2DeviceImplementation
{
public:
    XAudio2DeviceImplementation();

    int OpenEngineLocked(const struct XAudio2DeviceDesc* ptDesc);
    void CloseEngineLocked();

    void AppendEventLocked(XAudio2Stream* pStream, enum XAudio2EventKind eKind, uint64_t ullToken,
                           uint64_t ullPositionBytes, uint32_t dwStatus);

    void ForgetStreamEventsLocked(XAudio2Stream* pStream);

    int EraseStreamLocked(XAudio2Stream* pStream);

    void BuildPanMatrixLocked(uint32_t dwSourceChannels, float fPan, std::vector<float>& rgMatrix) const;

    uint64_t HeadlessRenderSamplesLocked() const;

    uint64_t RenderedSamplesOfEngineLocked() const;

    struct XAudio2DeviceDesc Desc;
    IXAudio2* pEngine;
    IXAudio2MasteringVoice* pMasterVoice;
    uint32_t dwChannels;
    uint32_t dwSampleRate;

    uint32_t dwChannelMask;

    int bHeadless;
    int bOpen;
    int bOwnsComInitialization;
    int iReferenceCount;

    std::mutex Lock;
    std::vector<XAudio2Stream*> rgStreams;

    std::vector<XAudio2Stream*> rgSamplePool;
    std::deque<XAudio2EventEntry> rgEvents;
    uint64_t ullEventSequence;
    uint64_t ullHeadlessMs;
    uint64_t ullEngineStartMs;
};

struct XAudio2Stream
{
public:
    XAudio2Stream(XAudio2DeviceImplementation* pDevice, const struct XAudio2StreamDesc* ptDesc);
    ~XAudio2Stream();

    int OpenVoiceLocked();

    void CloseVoiceUnlocked();

    void SuspendCallbacksLocked();
    void ResumeCallbacksLocked();

    void ApplyVolumeLocked();
    void ApplyPanLocked();
    void ApplyRatioLocked();

    uint32_t FrameBytes() const;

    uint64_t PlayedBytesLocked() const;

    void ConsumeSimulatedLocked(uint32_t iMilliseconds);

    int QueueBlockLocked(const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);

    void ResubmitQueuedBlocksLocked();

    void ReportQueuedBlocksReleasedLocked();

    void ReportBlockReleasedLocked(void* pvContext);
    void ReportLoopEndedLocked(void* pvContext);
    void ReportStreamEndedLocked();
    void ReportStreamErrorLocked(HRESULT hrError);

    void CheckWatermarkLocked();

    XAudio2DeviceImplementation* pDevice;
    IXAudio2SourceVoice* pVoice;
    XAudio2VoiceCallback Callback;

    struct XAudio2PcmFormat Format;
    float fVolume;
    float fPan;

    std::vector<float> rgCustomMatrix;
    float fRatio;
    float fMaxRatio;

    float fOpenedMaxRatio;
    int bOpenedResampleFilter;

    uint32_t dwLatencyMs;
    int bResampleFilter;

    int bPooled;
    int bSampleReleased;

    std::deque<XAudio2SubmittedBlock> rgBlocks;
    uint64_t ullConsumedBytes;
    uint64_t ullPlayedBytes;

    uint64_t ullStartSamplesPlayed;

    uint64_t ullBlocksReleased;
    uint64_t ullWatermark;
    double dConsumedCarry;
    int bPlaying;
    int bTailsPlaying;
    int bEnded;

    std::atomic<int> bCallbacksSuspended;
};
