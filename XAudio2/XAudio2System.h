#pragma once

#include <stdint.h>

#define XAUDIO2_API

struct XAudio2Stream;
typedef struct XAudio2Stream XAudio2Stream;

#define XAUDIO2_MIN_SAMPLE_RATE 1000
#define XAUDIO2_MAX_SAMPLE_RATE 200000
#define XAUDIO2_MIN_FREQ_RATIO (1/1024.0f)
#define XAUDIO2_MAX_FREQ_RATIO 1024.0f
#define XAUDIO2_DEFAULT_FREQ_RATIO 2.0f

#define XAUDIO2_VOLUME_MIN 0.0f
#define XAUDIO2_UNITY_GAIN 1.0f
#define XAUDIO2_MAX_VOLUME_LEVEL 16777216.0f

#define XAUDIO2_PAN_LEFT -1.0f
#define XAUDIO2_PAN_CENTER 0.0f
#define XAUDIO2_PAN_RIGHT 1.0f

#define XAUDIO2_UNITY_RATIO 1.0f

#define XAUDIO2_MAX_LOOP_COUNT 254
#define XAUDIO2_NO_LOOP_REGION 0
#define XAUDIO2_LOOP_INFINITE 255

#define XAUDIO2_MAX_QUEUED_BUFFERS 64

#define XAUDIO2_EVENT_QUEUE_CAPACITY 4096
#define XAUDIO2_MAX_DRAIN_EVENTS 256

#define XAUDIO2_MAX_STREAMS_DEFAULT 192
#define XAUDIO2_MAX_SAMPLES_DEFAULT 128
#define XAUDIO2_LATENCY_MS_DEFAULT 30
#define XAUDIO2_HEADLESS_DEFAULT_CHANNELS 2
#define XAUDIO2_HEADLESS_DEFAULT_SAMPLE_RATE 48000

struct XAudio2PcmFormat
{
    uint32_t SampleRate;
    uint32_t Channels;
    uint32_t BitsPerSample;
    int bSigned;
    int bByteSwapped;
};

struct XAudio2DeviceDesc
{
    uint32_t Channels;
    uint32_t SampleRate;
    uint32_t MaxStreams;
    uint32_t MaxSamples;
    uint32_t LatencyMs;
    int bHeadless;
};

struct XAudio2StreamDesc
{
    struct XAudio2PcmFormat Format;
    float MaxFrequencyRatio;
    float FrequencyRatio;
    float Volume;
    float Pan;
    const float* rgMatrix;
    uint32_t LatencyMs;
    int bResampleFilter;
};

struct XAudio2BlockDesc
{
    uint32_t LoopBeginSamples;
    uint32_t LoopLengthSamples;
    uint32_t LoopCount;
    uint32_t PlayBeginSamples;
    uint32_t PlayLengthSamples;
    int bEndOfStream;
    uint64_t Token;
};

struct XAudio2StreamState
{
    uint64_t ConsumedBytes;
    uint64_t PlayedBytes;
    uint32_t BlocksQueued;
    uint32_t BlocksReleased;
    int bPlaying;
    int bEnded;
};

enum XAudio2EventKind
{
    XAudio2Event_BlockReleased = 0,
    XAudio2Event_StreamEnded = 1,
    XAudio2Event_LoopEnded = 2,
    XAudio2Event_Watermark = 3,
    XAudio2Event_StreamError = 4
};

struct XAudio2StreamEvent
{
    XAudio2Stream* Stream;
    enum XAudio2EventKind Kind;
    uint64_t Token;
    uint64_t PositionBytes;
    uint32_t Status;
};

typedef uint64_t XAudio2EventCursor;

#ifdef __cplusplus

class XAudio2DeviceImplementation;

class XAudio2Device
{
public:
    static XAudio2Device& Default();

    XAudio2Device();
    ~XAudio2Device();

    static void SetHeadless(int bHeadless);
    static int IsHeadless();

    int AddReference(const struct XAudio2DeviceDesc* ptDesc);
    void ReleaseReference();
    int GetReferenceCount() const;
    int IsOpen() const;

    uint32_t GetChannels() const;
    uint32_t GetSampleRate() const;

    uint32_t GetChannelMask() const;

    uint64_t GetRenderSamples() const;
    uint64_t GetRenderMs() const;

    void AdvanceTime(uint32_t iMilliseconds);

    uint32_t GetLatencyBlockBytes(const struct XAudio2PcmFormat* ptFormat) const;

    static int IsFormatNative(const struct XAudio2PcmFormat* ptFormat);
    static int IsFormatValid(const struct XAudio2PcmFormat* ptFormat);

    XAudio2Stream* AcquireStream(const struct XAudio2StreamDesc* ptDesc);
    void ReleaseStream(XAudio2Stream* pStream);

    int SetStreamFormat(XAudio2Stream* pStream, const struct XAudio2PcmFormat* ptFormat);

    int SubmitStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);

    int StartStream(XAudio2Stream* pStream);

    int StopStream(XAudio2Stream* pStream, int bPlayTails);

    void FlushStream(XAudio2Stream* pStream);

    int SetRate(XAudio2Stream* pStream, uint32_t dwSampleRate);

    int SetRatio(XAudio2Stream* pStream, float fRatio);
    float GetRatio(XAudio2Stream* pStream) const;

    void SetVolume(XAudio2Stream* pStream, float fVolume);
    void SetPan(XAudio2Stream* pStream, float fPan);
    float GetVolume(XAudio2Stream* pStream) const;
    float GetPan(XAudio2Stream* pStream) const;

    static void CalculatePanGains(uint32_t dwSourceChannels, float fPan, float rgGains[2]);

    int SetMatrix(XAudio2Stream* pStream, const float* rgMatrix);
    void ClearMatrix(XAudio2Stream* pStream);

    int PlayStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);

    XAudio2Stream* PlaySample(const struct XAudio2PcmFormat* ptFormat, const void* pvBytes, uint32_t cbBytes,
                     const struct XAudio2BlockDesc* ptDesc);

    XAudio2Stream* PlaySample(const struct XAudio2StreamDesc* ptVoiceDesc, const void* pvBytes, uint32_t cbBytes,
                     const struct XAudio2BlockDesc* ptDesc);

    void ReleaseSample(XAudio2Stream* pSample);

    int IsSamplePlaybackDone(XAudio2Stream* pSample) const;

    int StopSample(XAudio2Stream* pSample, int bPlayTails);

    static void CalculatePanMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, uint32_t dwDestinationChannels,
                             float fPan, float* rgMatrix);

    static void CalculateStereoMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, float* rgMatrix);

    void GetStreamState(XAudio2Stream* pStream, struct XAudio2StreamState* ptState) const;

    int SetStreamWatermark(XAudio2Stream* pStream, uint64_t ullPositionBytes);

    uint32_t DrainEvents(XAudio2EventCursor ullCursor, uint32_t cMaxEvents, struct XAudio2StreamEvent* prgEvents, uint32_t* pcEvents, int* pbOverrun, XAudio2EventCursor* pullNewCursor) const;

private:
    XAudio2Device(const XAudio2Device&) = delete;
    XAudio2Device& operator=(const XAudio2Device&) = delete;

    int OpenDevice(const struct XAudio2DeviceDesc* ptDesc);
    void CloseDevice();

    XAudio2DeviceImplementation* pImplementation;
};

extern "C" {
#endif


XAUDIO2_API void XAudio2_SetHeadless(int bHeadless);
XAUDIO2_API int XAudio2_IsHeadless();
XAUDIO2_API int XAudio2_AddReference(const struct XAudio2DeviceDesc* ptDesc);
XAUDIO2_API void XAudio2_ReleaseReference();
XAUDIO2_API int XAudio2_GetReferenceCount();
XAUDIO2_API int XAudio2_IsOpen();
XAUDIO2_API uint32_t XAudio2_GetChannels();
XAUDIO2_API uint32_t XAudio2_GetSampleRate();
XAUDIO2_API uint32_t XAudio2_GetChannelMask();
XAUDIO2_API uint64_t XAudio2_GetRenderSamples();
XAUDIO2_API uint64_t XAudio2_GetRenderMs();
XAUDIO2_API void XAudio2_AdvanceTime(uint32_t iMilliseconds);
XAUDIO2_API uint32_t XAudio2_GetLatencyBlockBytes(const struct XAudio2PcmFormat* ptFormat);
XAUDIO2_API int XAudio2_IsFormatNative(const struct XAudio2PcmFormat* ptFormat);
XAUDIO2_API int XAudio2_IsFormatValid(const struct XAudio2PcmFormat* ptFormat);

XAUDIO2_API XAudio2Stream* XAudio2_AcquireStream(const struct XAudio2StreamDesc* ptDesc);
XAUDIO2_API void XAudio2_ReleaseStream(XAudio2Stream* pStream);
XAUDIO2_API int XAudio2_SetStreamFormat(XAudio2Stream* pStream, const struct XAudio2PcmFormat* ptFormat);
XAUDIO2_API int XAudio2_SubmitStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);
XAUDIO2_API int XAudio2_StartStream(XAudio2Stream* pStream);
XAUDIO2_API int XAudio2_StopStream(XAudio2Stream* pStream, int bPlayTails);
XAUDIO2_API void XAudio2_FlushStream(XAudio2Stream* pStream);
XAUDIO2_API int XAudio2_SetRate(XAudio2Stream* pStream, uint32_t dwSampleRate);
XAUDIO2_API int XAudio2_SetRatio(XAudio2Stream* pStream, float fRatio);
XAUDIO2_API float XAudio2_GetRatio(XAudio2Stream* pStream);
XAUDIO2_API void XAudio2_SetVolume(XAudio2Stream* pStream, float fVolume);
XAUDIO2_API void XAudio2_SetPan(XAudio2Stream* pStream, float fPan);
XAUDIO2_API float XAudio2_GetVolume(XAudio2Stream* pStream);
XAUDIO2_API float XAudio2_GetPan(XAudio2Stream* pStream);
XAUDIO2_API void XAudio2_CalculatePanGains(uint32_t dwSourceChannels, float fPan, float rgGains[2]);
XAUDIO2_API void XAudio2_CalculatePanMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, uint32_t dwDestinationChannels, float fPan, float* rgMatrix);
XAUDIO2_API void XAudio2_CalculateStereoMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, float* rgMatrix);
XAUDIO2_API int XAudio2_SetMatrix(XAudio2Stream* pStream, const float* rgMatrix);
XAUDIO2_API void XAudio2_ClearMatrix(XAudio2Stream* pStream);

XAUDIO2_API int XAudio2_PlayStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);
XAUDIO2_API XAudio2Stream* XAudio2_PlaySample(const struct XAudio2PcmFormat* ptFormat, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);
XAUDIO2_API XAudio2Stream* XAudio2_PlaySampleDesc(const struct XAudio2StreamDesc* ptVoiceDesc, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc);
XAUDIO2_API void XAudio2_ReleaseSample(XAudio2Stream* pSample);
XAUDIO2_API int XAudio2_IsSamplePlaybackDone(XAudio2Stream* pSample);
XAUDIO2_API int XAudio2_StopSample(XAudio2Stream* pSample, int bPlayTails);
XAUDIO2_API void XAudio2_GetStreamState(XAudio2Stream* pStream, struct XAudio2StreamState* ptState);
XAUDIO2_API int XAudio2_SetStreamWatermark(XAudio2Stream* pStream, uint64_t ullPositionBytes);

XAUDIO2_API uint32_t XAudio2_DrainEvents(XAudio2EventCursor ullCursor, uint32_t cMaxEvents, struct XAudio2StreamEvent* prgEvents, uint32_t* pcEvents, int* pbOverrun, XAudio2EventCursor* pullNewCursor);

#ifdef __cplusplus
}
#endif
