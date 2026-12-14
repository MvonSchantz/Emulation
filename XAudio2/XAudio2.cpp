#include "pch.h"
#include "framework.h"
#include "XAudio2System.h"

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "ole32.lib")

void XAudio2_SetHeadless(int bHeadless)
{
    XAudio2Device::SetHeadless(bHeadless);
}

int XAudio2_IsHeadless(void)
{
    return XAudio2Device::IsHeadless();
}

int XAudio2_AddReference(const struct XAudio2DeviceDesc* ptDesc)
{
    return XAudio2Device::Default().AddReference(ptDesc);
}

void XAudio2_ReleaseReference(void)
{
    XAudio2Device::Default().ReleaseReference();
}

int XAudio2_GetReferenceCount(void)
{
    return XAudio2Device::Default().GetReferenceCount();
}

int XAudio2_IsOpen(void)
{
    return XAudio2Device::Default().IsOpen();
}

uint32_t XAudio2_GetChannels(void)
{
    return XAudio2Device::Default().GetChannels();
}

uint32_t XAudio2_GetSampleRate(void)
{
    return XAudio2Device::Default().GetSampleRate();
}

uint32_t XAudio2_GetChannelMask(void)
{
    return XAudio2Device::Default().GetChannelMask();
}

uint64_t XAudio2_GetRenderSamples(void)
{
    return XAudio2Device::Default().GetRenderSamples();
}

uint64_t XAudio2_GetRenderMs(void)
{
    return XAudio2Device::Default().GetRenderMs();
}

void XAudio2_AdvanceTime(uint32_t iMilliseconds)
{
    XAudio2Device::Default().AdvanceTime(iMilliseconds);
}

uint32_t XAudio2_GetLatencyBlockBytes(const struct XAudio2PcmFormat* ptFormat)
{
    return XAudio2Device::Default().GetLatencyBlockBytes(ptFormat);
}

int XAudio2_IsFormatNative(const struct XAudio2PcmFormat* ptFormat)
{
    return XAudio2Device::IsFormatNative(ptFormat);
}

int XAudio2_IsFormatValid(const struct XAudio2PcmFormat* ptFormat)
{
    return XAudio2Device::IsFormatValid(ptFormat);
}

XAudio2Stream* XAudio2_AcquireStream(const struct XAudio2StreamDesc* ptDesc)
{
    return XAudio2Device::Default().AcquireStream(ptDesc);
}

void XAudio2_ReleaseStream(XAudio2Stream* pStream)
{
    XAudio2Device::Default().ReleaseStream(pStream);
}

int XAudio2_SetStreamFormat(XAudio2Stream* pStream, const struct XAudio2PcmFormat* ptFormat)
{
    return XAudio2Device::Default().SetStreamFormat(pStream, ptFormat);
}

int XAudio2_SubmitStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes,
                              const struct XAudio2BlockDesc* ptDesc)
{
    return XAudio2Device::Default().SubmitStreamBlock(pStream, pvBytes, cbBytes, ptDesc);
}

int XAudio2_StartStream(XAudio2Stream* pStream)
{
    return XAudio2Device::Default().StartStream(pStream);
}

int XAudio2_StopStream(XAudio2Stream* pStream, int bPlayTails)
{
    return XAudio2Device::Default().StopStream(pStream, bPlayTails);
}

void XAudio2_FlushStream(XAudio2Stream* pStream)
{
    XAudio2Device::Default().FlushStream(pStream);
}

int XAudio2_SetRate(XAudio2Stream* pStream, uint32_t dwSampleRate)
{
    return XAudio2Device::Default().SetRate(pStream, dwSampleRate);
}

int XAudio2_SetRatio(XAudio2Stream* pStream, float fRatio)
{
    return XAudio2Device::Default().SetRatio(pStream, fRatio);
}

float XAudio2_GetRatio(XAudio2Stream* pStream)
{
    return XAudio2Device::Default().GetRatio(pStream);
}

void XAudio2_SetVolume(XAudio2Stream* pStream, float fVolume)
{
    XAudio2Device::Default().SetVolume(pStream, fVolume);
}

void XAudio2_SetPan(XAudio2Stream* pStream, float fPan)
{
    XAudio2Device::Default().SetPan(pStream, fPan);
}

float XAudio2_GetVolume(XAudio2Stream* pStream)
{
    return XAudio2Device::Default().GetVolume(pStream);
}

float XAudio2_GetPan(XAudio2Stream* pStream)
{
    return XAudio2Device::Default().GetPan(pStream);
}

void XAudio2_CalculatePanGains(uint32_t dwSourceChannels, float fPan, float rgGains[2])
{
    XAudio2Device::CalculatePanGains(dwSourceChannels, fPan, rgGains);
}

void XAudio2_CalculatePanMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, uint32_t dwDestinationChannels,
                          float fPan, float* rgMatrix)
{
    XAudio2Device::CalculatePanMatrix(dwChannelMask, dwSourceChannels, dwDestinationChannels, fPan, rgMatrix);
}

void XAudio2_CalculateStereoMatrix(uint32_t dwChannelMask, uint32_t dwSourceChannels, float* rgMatrix)
{
    XAudio2Device::CalculateStereoMatrix(dwChannelMask, dwSourceChannels, rgMatrix);
}

int XAudio2_SetMatrix(XAudio2Stream* pStream, const float* rgMatrix)
{
    return XAudio2Device::Default().SetMatrix(pStream, rgMatrix);
}

void XAudio2_ClearMatrix(XAudio2Stream* pStream)
{
    XAudio2Device::Default().ClearMatrix(pStream);
}

int XAudio2_PlayStreamBlock(XAudio2Stream* pStream, const void* pvBytes, uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc)
{
    return XAudio2Device::Default().PlayStreamBlock(pStream, pvBytes, cbBytes, ptDesc);
}

XAudio2Stream* XAudio2_PlaySample(const struct XAudio2PcmFormat* ptFormat, const void* pvBytes, uint32_t cbBytes,
                         const struct XAudio2BlockDesc* ptDesc)
{
    return XAudio2Device::Default().PlaySample(ptFormat, pvBytes, cbBytes, ptDesc);
}

XAudio2Stream* XAudio2_PlaySampleDesc(const struct XAudio2StreamDesc* ptVoiceDesc, const void* pvBytes,
                         uint32_t cbBytes, const struct XAudio2BlockDesc* ptDesc)
{
    return XAudio2Device::Default().PlaySample(ptVoiceDesc, pvBytes, cbBytes, ptDesc);
}

void XAudio2_ReleaseSample(XAudio2Stream* pSample)
{
    XAudio2Device::Default().ReleaseSample(pSample);
}

int XAudio2_IsSamplePlaybackDone(XAudio2Stream* pSample)
{
    return XAudio2Device::Default().IsSamplePlaybackDone(pSample);
}

int XAudio2_StopSample(XAudio2Stream* pSample, int bPlayTails)
{
    return XAudio2Device::Default().StopSample(pSample, bPlayTails);
}

void XAudio2_GetStreamState(XAudio2Stream* pStream, struct XAudio2StreamState* ptState)
{
    XAudio2Device::Default().GetStreamState(pStream, ptState);
}

int XAudio2_SetStreamWatermark(XAudio2Stream* pStream, uint64_t ullPositionBytes)
{
    return XAudio2Device::Default().SetStreamWatermark(pStream, ullPositionBytes);
}

uint32_t XAudio2_DrainEvents(XAudio2EventCursor ullCursor, uint32_t cMaxEvents,
                             struct XAudio2StreamEvent* prgEvents, uint32_t* pcEvents, int* pbOverrun,
                             XAudio2EventCursor* pullNewCursor)
{
    return XAudio2Device::Default().DrainEvents(ullCursor, cMaxEvents, prgEvents, pcEvents, pbOverrun,
                                                pullNewCursor);
}
