#include "pch.h"
#include "WatcomEmulation.h"

#include <cstddef>
#include <stdlib.h>

static_assert(offsetof(sWatcomJumpRecord, recMachine) == 0, "sWatcomJumpRecord::recMachine offset");
static_assert(offsetof(sWatcomJumpRecord, pOwnerContext) == sizeof(DosCooperativeRecord), "sWatcomJumpRecord::pOwnerContext offset");
#if defined(_WIN64)
static_assert(sizeof(sWatcomJumpRecord) == sizeof(uintptr_t) * 12 + sizeof(void*) + 4 * sizeof(unsigned int), "sWatcomJumpRecord width");
#else
static_assert(sizeof(sWatcomJumpRecord) == 13 * sizeof(unsigned int), "sWatcomJumpRecord width");
#endif

struct sWatcomStackEntry
{
    void* pStackTop;
    struct DosCooperativeContext* pContext;
};

static constexpr int ciMaxStackEntries = 8;
static struct sWatcomStackEntry rgStackEntries[ciMaxStackEntries];
static int iStackEntryCount = 0;

void WatcomCooperativeRegisterStack(void* pStackTop, struct DosCooperativeContext* pContext)
{
    if (pStackTop == nullptr || pContext == nullptr)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    for (int i = 0; i < iStackEntryCount; i++)
    {
        if (rgStackEntries[i].pStackTop == pStackTop)
        {
            rgStackEntries[i].pContext = pContext;
            return;
        }
    }

    for (int i = 0; i < iStackEntryCount; i++)
    {
        if (rgStackEntries[i].pContext == pContext)
        {
            rgStackEntries[i].pStackTop = pStackTop;
            return;
        }
    }

    if (iStackEntryCount >= ciMaxStackEntries)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    rgStackEntries[iStackEntryCount].pStackTop = pStackTop;
    rgStackEntries[iStackEntryCount].pContext = pContext;
    iStackEntryCount++;
}

struct DosCooperativeContext* WatcomCooperativeContextOfStack(void* pStackTop)
{
    for (int i = 0; i < iStackEntryCount; i++)
    {
        if (rgStackEntries[i].pStackTop == pStackTop)
        {
            return rgStackEntries[i].pContext;
        }
    }

    return nullptr;
}

void* WatcomCooperativeStackOfContext(struct DosCooperativeContext* pContext)
{
    for (int i = 0; i < iStackEntryCount; i++)
    {
        if (rgStackEntries[i].pContext == pContext)
        {
            return rgStackEntries[i].pStackTop;
        }
    }

    return nullptr;
}

void* set_stack(void* pNewStack)
{
    struct DosCooperativeContext* pCurrent = DosCooperative::CurrentContext();

    void* pReplacedStack = WatcomCooperativeStackOfContext(pCurrent);
    if (pReplacedStack == nullptr)
    {
        pReplacedStack = DosCooperativeCurrentStackPointer();
    }

    struct DosCooperativeContext* pTarget = WatcomCooperativeContextOfStack(pNewStack);
    if (pTarget == nullptr)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return pReplacedStack;
    }

    DosCooperative::RunContext(pTarget);

    return pReplacedStack;
}


void longjmp_(struct sWatcomJumpRecord* pRecord, int iValue)
{
    if (pRecord == nullptr)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        abort();
    }

    if (iValue == 0)
    {
        iValue = 1;
    }

    DosCooperative::ResumeContext(pRecord->pOwnerContext, &pRecord->recMachine, iValue);
}
