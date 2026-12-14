#include "pch.h"
#include "DosEmulation.h"

#include <new>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

extern "C" void DosCooperativeReadStackPointer(void** ppStackPointer);

static_assert(offsetof(DosCooperativeRecord, Ebx) == 0, "DosCooperativeRecord::Ebx offset");
static_assert(offsetof(DosCooperativeRecord, Ecx) == sizeof(uintptr_t) * 1, "DosCooperativeRecord::Ecx offset");
static_assert(offsetof(DosCooperativeRecord, Edx) == sizeof(uintptr_t) * 2, "DosCooperativeRecord::Edx offset");
static_assert(offsetof(DosCooperativeRecord, Esi) == sizeof(uintptr_t) * 3, "DosCooperativeRecord::Esi offset");
static_assert(offsetof(DosCooperativeRecord, Edi) == sizeof(uintptr_t) * 4, "DosCooperativeRecord::Edi offset");
static_assert(offsetof(DosCooperativeRecord, Ebp) == sizeof(uintptr_t) * 5, "DosCooperativeRecord::Ebp offset");
static_assert(offsetof(DosCooperativeRecord, Esp) == sizeof(uintptr_t) * 6, "DosCooperativeRecord::Esp offset");
static_assert(offsetof(DosCooperativeRecord, Eip) == sizeof(uintptr_t) * 7, "DosCooperativeRecord::Eip offset");
#if defined(_WIN64)
static_assert(offsetof(DosCooperativeRecord, R12) == sizeof(uintptr_t) * 8, "DosCooperativeRecord::R12 offset");
static_assert(offsetof(DosCooperativeRecord, R13) == sizeof(uintptr_t) * 9, "DosCooperativeRecord::R13 offset");
static_assert(offsetof(DosCooperativeRecord, R14) == sizeof(uintptr_t) * 10, "DosCooperativeRecord::R14 offset");
static_assert(offsetof(DosCooperativeRecord, R15) == sizeof(uintptr_t) * 11, "DosCooperativeRecord::R15 offset");
static_assert(sizeof(DosCooperativeRecord) == sizeof(uintptr_t) * 12, "DosCooperativeRecord width");
#else
static_assert(sizeof(DosCooperativeRecord) == sizeof(uintptr_t) * 8, "DosCooperativeRecord width");
#endif

struct DosCooperativeContext
{
    void (*pEntry)();
    void* pvFiber;
    unsigned long dwThreadId;
    unsigned int uiStackSize;
    unsigned int uiRunCount;
    int bHostThread;
    int bInterruptContext;
    int bTerminated;
    char strName[DOS_COOPERATIVE_NAME_SIZE];
    DosCooperativeRecord recResume;
    int iResumeAnswer;
    int bHasResume;
    DosCooperativeRecord recBase;
    int bStarted;
    DosCooperativeContext* pReturnTarget;
    DosCooperativeContext* pNext;
};

static DosCooperativeContext* pContextRegistry = nullptr;
static __declspec(thread) DosCooperativeContext* pHostContext = nullptr;
static __declspec(thread) DosCooperativeContext* pCurrentContext = nullptr;

static void DosCooperativeTrace(const char* strEvent, const DosCooperativeContext* pFrom,
                                const DosCooperativeContext* pTo, uintptr_t dwValue)
{
#if defined(_DEBUG)
    const char* strPath = getenv("DOS_COOPERATIVE_TRACE_FILE");
    if (strPath == nullptr)
    {
        return;
    }

    FILE* pFile = fopen(strPath, "a");
    if (pFile == nullptr)
    {
        return;
    }

    fprintf(pFile, "%-26s %-18s -> %-18s point %016llX\n", strEvent,
            pFrom != nullptr ? pFrom->strName : "-",
            pTo != nullptr ? pTo->strName : "-",
            (unsigned long long)dwValue);
    fclose(pFile);
#endif
}

static void DosCooperativeSwitchContext(DosCooperativeContext* pFrom, DosCooperativeContext* pTo)
{
    DosCooperativeTrace("switch", pFrom, pTo, 0);

    pCurrentContext = pTo;
    SwitchToFiber(pTo->pvFiber);
    pCurrentContext = pFrom;
}

static void ReportBrokenCooperativeRun()
{
    DosCooperativeTrace("broken-run", pCurrentContext, nullptr, 0);
#if defined(_DEBUG)
    __debugbreak();
#endif
    abort();
}

static void WINAPI DosCooperativeFiberEntry(void* pvParameter)
{
    DosCooperativeContext* pContext = (DosCooperativeContext*)pvParameter;

    pContext->bStarted = 1;
    DosCooperativeTrace("entry:start", pContext, nullptr, 0);

    for (;;)
    {
        DosCooperativeCaptureRecord(&pContext->recBase);

        if (pContext->bHasResume)
        {
            pContext->bHasResume = 0;
            DosCooperativeTrace("entry:applyresume", pContext, nullptr, pContext->recResume.Eip);
            DosCooperativeResumeRecord(&pContext->recResume, pContext->iResumeAnswer);
        }

        if (pContext->pEntry != nullptr)
        {
            pContext->pEntry();
        }

        DosCooperativeContext* pReturn = pContext->pReturnTarget;
        if (pReturn == nullptr)
        {
            pReturn = pHostContext;
        }
        if (pReturn == nullptr)
        {
#if defined(_DEBUG)
            __debugbreak();
#endif
            return;
        }

        DosCooperativeTrace("entry:end", pContext, pReturn, pContext->recBase.Eip);

        DosCooperativeSwitchContext(pContext, pReturn);
    }
}


DosCooperativeContext* DosCooperative::HostThread(const char* strName)
{
    if (pHostContext != nullptr)
    {
        return pHostContext;
    }

    DosCooperativeContext* pContext = new (std::nothrow) DosCooperativeContext();
    if (pContext == nullptr)
    {
        return nullptr;
    }

    memset(pContext, 0, sizeof(*pContext));
    pContext->pvFiber = ConvertThreadToFiber(pContext);
    if (pContext->pvFiber == nullptr)
    {
        delete pContext;
#if defined(_DEBUG)
        __debugbreak();
#endif
        return nullptr;
    }

    pContext->pEntry = nullptr;
    pContext->dwThreadId = GetCurrentThreadId();
    pContext->uiStackSize = 0;
    pContext->bHostThread = 1;
    if (strName == nullptr)
    {
        strName = "DOS host thread";
    }
    strncpy(pContext->strName, strName, DOS_COOPERATIVE_NAME_SIZE - 1);

    pContext->pNext = pContextRegistry;
    pContextRegistry = pContext;

    pHostContext = pContext;
    pCurrentContext = pContext;

    return pContext;
}

int DosCooperative::IsHosted()
{
    return pHostContext != nullptr;
}

DosCooperativeContext* DosCooperative::CreateContext(void (*pEntry)(), unsigned int uiStackSize, const char* strName)
{
    if (pHostContext == nullptr)
    {
        return nullptr;
    }

    if (uiStackSize < DOS_COOPERATIVE_MIN_STACK_SIZE)
    {
        uiStackSize = DOS_COOPERATIVE_MIN_STACK_SIZE;
    }

    DosCooperativeContext* pContext = new (std::nothrow) DosCooperativeContext();
    if (pContext == nullptr)
    {
        return nullptr;
    }

    memset(pContext, 0, sizeof(*pContext));
    pContext->pvFiber = CreateFiber(uiStackSize, DosCooperativeFiberEntry, pContext);
    if (pContext->pvFiber == nullptr)
    {
        delete pContext;
        return nullptr;
    }

    pContext->pEntry = pEntry;
    pContext->dwThreadId = GetCurrentThreadId();
    pContext->uiStackSize = uiStackSize;
    if (strName != nullptr)
    {
        strncpy(pContext->strName, strName, DOS_COOPERATIVE_NAME_SIZE - 1);
    }

    pContext->pNext = pContextRegistry;
    pContextRegistry = pContext;

    DosCooperativeTrace("create", pContext, pContext, uiStackSize);

    return pContext;
}

void DosCooperative::MarkInterruptContext(DosCooperativeContext* pContext)
{
    if (pContext == nullptr || pContext->bHostThread != 0)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    pContext->bInterruptContext = 1;
}

void DosCooperative::SetReturnTarget(DosCooperativeContext* pContext, DosCooperativeContext* pReturnContext)
{
    if (pContext == nullptr || pReturnContext == nullptr || pContext == pReturnContext
        || pContext->bTerminated != 0 || pReturnContext->bTerminated != 0)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    pContext->pReturnTarget = pReturnContext;
    DosCooperativeTrace("setreturntarget", pContext, pReturnContext, 0);
}

DOS_NOINLINE void DosCooperative::SetLoopTop(DosCooperativeContext* pContext)
{
    DosCooperativeContext* pCurrent = CurrentContext();

    if (pContext == nullptr || pContext->bTerminated != 0 || pCurrent != pContext)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    DosCooperativeCaptureRecord(&pContext->recBase);
    pContext->bStarted = 1;
    DosCooperativeTrace("setlooptop", pContext, pContext, pContext->recBase.Eip);
}

void DosCooperative::SwitchTo(DosCooperativeContext* pTarget)
{
    DosCooperativeContext* pCurrent = CurrentContext();

    if (pTarget == nullptr || pTarget->bTerminated != 0)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (pTarget->dwThreadId != GetCurrentThreadId())
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (pTarget->bInterruptContext != 0)
    {
        if (pTarget->bStarted != 0 && pTarget->bHasResume == 0)
        {
            pTarget->recResume = pTarget->recBase;
            pTarget->iResumeAnswer = 0;
            pTarget->bHasResume = 1;
            DosCooperativeTrace("switchto:freshrun", pCurrent, pTarget, pTarget->recBase.Eip);
        }
    }
    else
    {
        pTarget->pReturnTarget = pCurrent;
    }
    pTarget->uiRunCount++;
    DosCooperativeTrace("switchto", pCurrent, pTarget, pTarget->bInterruptContext);

    DosCooperativeSwitchContext(pCurrent, pTarget);

    if (pCurrent->bHasResume)
    {
        pCurrent->bHasResume = 0;
        DosCooperativeTrace("switchto:woken", pCurrent, pCurrent, pCurrent->recResume.Eip);
        DosCooperativeResumeRecord(&pCurrent->recResume, pCurrent->iResumeAnswer);
    }
}

void DosCooperative::RunContext(DosCooperativeContext* pTarget)
{
    DosCooperativeContext* pCurrent = CurrentContext();

    if (pTarget == nullptr || pTarget->bTerminated != 0)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (pTarget->dwThreadId != GetCurrentThreadId())
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (pTarget == pCurrent)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (pTarget->bInterruptContext == 0)
    {
        pTarget->pReturnTarget = pCurrent;
    }
    pTarget->uiRunCount++;

    if (pTarget->bStarted != 0)
    {
        pTarget->recResume = pTarget->recBase;
        pTarget->iResumeAnswer = 0;
        pTarget->bHasResume = 1;
        DosCooperativeTrace("runcontext:looptop", pCurrent, pTarget, pTarget->recBase.Eip);
    }
    DosCooperativeTrace("runcontext", pCurrent, pTarget, pTarget->bStarted);

    DosCooperativeSwitchContext(pCurrent, pTarget);

    if (pCurrent->bHasResume)
    {
        pCurrent->bHasResume = 0;
        DosCooperativeTrace("runcontext:woken", pCurrent, pCurrent, pCurrent->recResume.Eip);
        DosCooperativeResumeRecord(&pCurrent->recResume, pCurrent->iResumeAnswer);
    }
}

DosCooperativeContext* DosCooperative::CurrentContext()
{
    if (pCurrentContext == nullptr)
    {
        HostThread("DOS host thread");
    }

    return pCurrentContext;
}

void DosCooperative::TerminateContext(DosCooperativeContext* pContext)
{
    if (pContext == nullptr || pContext->bHostThread != 0 || pContext == pCurrentContext)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    DosCooperativeContext** ppNext = &pContextRegistry;
    while (*ppNext != nullptr)
    {
        if (*ppNext == pContext)
        {
            *ppNext = pContext->pNext;
            break;
        }
        ppNext = &(*ppNext)->pNext;
    }

    pContext->bTerminated = 1;
    pContext->pvFiber = nullptr;
    DosCooperativeTrace("terminate", pContext, pContext->pReturnTarget, 0);
    delete pContext;
}

const char* DosCooperative::ContextName(const DosCooperativeContext* pContext)
{
    if (pContext == nullptr)
    {
        return "";
    }

    return pContext->strName;
}

unsigned int DosCooperative::ContextRunCount(const DosCooperativeContext* pContext)
{
    if (pContext == nullptr)
    {
        return 0;
    }

    return pContext->uiRunCount;
}

DOS_NORETURN void DosCooperative::ResumeContext(DosCooperativeContext* pTarget, const DosCooperativeRecord* pRecord, int iAnswer)
{
    DosCooperativeContext* pCurrent = CurrentContext();

    if (pTarget == nullptr || pRecord == nullptr || pTarget->bTerminated != 0)
    {
        ReportBrokenCooperativeRun();
    }

    if (pTarget == pCurrent)
    {
        DosCooperativeResumeRecord(pRecord, iAnswer);
    }

    pTarget->recResume = *pRecord;
    pTarget->iResumeAnswer = iAnswer;
    pTarget->bHasResume = 1;
    DosCooperativeTrace("resumecontext", pCurrent, pTarget, pRecord->Eip);

    if (pCurrent->bStarted != 0)
    {
        pCurrent->recResume = pCurrent->recBase;
        pCurrent->iResumeAnswer = 0;
        pCurrent->bHasResume = 1;
        DosCooperativeTrace("resumecontext:ownlooptop", pCurrent, pCurrent, pCurrent->recBase.Eip);
    }

    DosCooperative::SwitchTo(pTarget);

    pTarget->bHasResume = 0;
    ReportBrokenCooperativeRun();
}


DosCooperativeContext* DosCooperativeHostThread(const char* strName)
{
    return DosCooperative::HostThread(strName);
}

int DosCooperativeIsHosted(void)
{
    return DosCooperative::IsHosted();
}

DosCooperativeContext* DosCooperativeCreateContext(void (*pEntry)(), unsigned int uiStackSize, const char* strName)
{
    return DosCooperative::CreateContext(pEntry, uiStackSize, strName);
}

void DosCooperativeSwitchTo(struct DosCooperativeContext* pTarget)
{
    DosCooperative::SwitchTo(pTarget);
}

void DosCooperativeRunContext(struct DosCooperativeContext* pTarget)
{
    DosCooperative::RunContext(pTarget);
}

struct DosCooperativeContext* DosCooperativeCurrentContext(void)
{
    return DosCooperative::CurrentContext();
}

void DosCooperativeTerminateContext(struct DosCooperativeContext* pContext)
{
    DosCooperative::TerminateContext(pContext);
}

void DosCooperativeMarkInterruptContext(struct DosCooperativeContext* pContext)
{
    DosCooperative::MarkInterruptContext(pContext);
}

void DosCooperativeSetReturnTarget(struct DosCooperativeContext* pContext, struct DosCooperativeContext* pReturnContext)
{
    DosCooperative::SetReturnTarget(pContext, pReturnContext);
}

void DosCooperativeSetLoopTop(struct DosCooperativeContext* pContext)
{
    DosCooperative::SetLoopTop(pContext);
}

const char* DosCooperativeContextName(const struct DosCooperativeContext* pContext)
{
    return DosCooperative::ContextName(pContext);
}

unsigned int DosCooperativeContextRunCount(const struct DosCooperativeContext* pContext)
{
    return DosCooperative::ContextRunCount(pContext);
}

void DosCooperativeResumeContext(struct DosCooperativeContext* pTarget, const struct DosCooperativeRecord* pRecord, int iAnswer)
{
    DosCooperative::ResumeContext(pTarget, pRecord, iAnswer);
}

void* DosCooperativeCurrentStackPointer(void)
{
    void* pvStackPointer = nullptr;
    DosCooperativeReadStackPointer(&pvStackPointer);
    return pvStackPointer;
}
