#include "pch.h"
#include "framework.h"
#include "XAudio2Internal.h"

#include <windows.h>

namespace
{
    void ReportFromEngine(XAudio2Stream* pStream, void (XAudio2Stream::*pfnReport)(void*), void* pvContext)
    {
        pStream->pDevice->Lock.lock();
        (pStream->*pfnReport)(pvContext);
        pStream->pDevice->Lock.unlock();
    }

    void ReportFromEngine(XAudio2Stream* pStream, void (XAudio2Stream::*pfnReport)())
    {
        pStream->pDevice->Lock.lock();
        (pStream->*pfnReport)();
        pStream->pDevice->Lock.unlock();
    }
}

void XAudio2VoiceCallback::OnBufferEnd(void* pBufferContext)
{
    if (pStream == nullptr)
    {
        return;
    }

    if (pStream->bCallbacksSuspended != 0)
    {
        return;
    }

    ReportFromEngine(pStream, &XAudio2Stream::ReportBlockReleasedLocked, pBufferContext);
}

void XAudio2VoiceCallback::OnLoopEnd(void* pBufferContext)
{
    if (pStream == nullptr)
    {
        return;
    }
    if (pStream->bCallbacksSuspended != 0)
    {
        return;
    }

    ReportFromEngine(pStream, &XAudio2Stream::ReportLoopEndedLocked, pBufferContext);
}

void XAudio2VoiceCallback::OnStreamEnd()
{
    if (pStream == nullptr)
    {
        return;
    }
    if (pStream->bCallbacksSuspended != 0)
    {
        return;
    }

    ReportFromEngine(pStream, &XAudio2Stream::ReportStreamEndedLocked);
}

void XAudio2VoiceCallback::OnVoiceError(void* pBufferContext, HRESULT Error)
{
    (void)pBufferContext;

    if (pStream == nullptr)
    {
        return;
    }

    pStream->pDevice->Lock.lock();
    pStream->ReportStreamErrorLocked(Error);
    pStream->pDevice->Lock.unlock();
}

uint32_t XAudio2Device::DrainEvents(XAudio2EventCursor ullCursor, uint32_t cMaxEvents,
                                    struct XAudio2StreamEvent* prgEvents, uint32_t* pcEvents, int* pbOverrun,
                                    XAudio2EventCursor* pullNewCursor) const
{
    if (cMaxEvents > XAUDIO2_MAX_DRAIN_EVENTS)
    {
        cMaxEvents = XAUDIO2_MAX_DRAIN_EVENTS;
    }

    if (pcEvents != nullptr)
    {
        *pcEvents = 0;
    }
    if (pbOverrun != nullptr)
    {
        *pbOverrun = 0;
    }
    if (pullNewCursor != nullptr)
    {
        *pullNewCursor = ullCursor;
    }
    if (prgEvents == nullptr)
    {
        return 0;
    }

    XAudio2DeviceImplementation* pDeviceImplementation = pImplementation;
    uint32_t cCopied = 0;

    pDeviceImplementation->Lock.lock();

    uint64_t ullOldest = (pDeviceImplementation->rgEvents.empty() != 0) ? pDeviceImplementation->ullEventSequence
                                                                        : pDeviceImplementation->rgEvents.front().ullSequence;

    if (ullCursor != 0 && ullOldest > ullCursor + 1)
    {
        if (pbOverrun != nullptr)
        {
            *pbOverrun = 1;
        }
    }

    uint64_t ullNewCursor = ullCursor;

    while (cCopied < cMaxEvents && !pDeviceImplementation->rgEvents.empty() &&
           pDeviceImplementation->rgEvents.front().ullSequence > ullCursor)
    {
        prgEvents[cCopied] = pDeviceImplementation->rgEvents.front().Event;
        ullNewCursor = pDeviceImplementation->rgEvents.front().ullSequence;
        cCopied++;

        pDeviceImplementation->rgEvents.pop_front();
    }

    pDeviceImplementation->Lock.unlock();

    if (pcEvents != nullptr)
    {
        *pcEvents = cCopied;
    }
    if (pullNewCursor != nullptr)
    {
        *pullNewCursor = ullNewCursor;
    }

    return cCopied;
}
