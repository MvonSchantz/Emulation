#include "pch.h"
#include "WatcomEmulation.h"

#include <windows.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

namespace
{
    typedef unsigned int WatcomHeapTag;

    struct WatcomHeapBlockLayout
    {
        WatcomHeapTag uHeapLength;
        unsigned int uPreviousSegment;
        unsigned int uNextSegment;
        unsigned int uRover;
        unsigned int uBeforeRover;
        unsigned int uLargestBlock;
        unsigned int uNumberAllocated;
        unsigned int uNumberFree;
        WatcomHeapTag uFreeHeadLength;
        unsigned int uFreeHeadPrevious;
        unsigned int uFreeHeadNext;
    };

    struct WatcomHeapFreeEntry
    {
        WatcomHeapTag uLength;
        unsigned int uPreviousOffset;
        unsigned int uNextOffset;
    };

    struct WatcomMiniHeap
    {
        WatcomHeapTag uLength;
        WatcomMiniHeap* pPrevious;
        WatcomMiniHeap* pNext;
        unsigned int uRoverOffset;
        unsigned int uBeforeRover;
        unsigned int uLargestBlock;
        unsigned int uNumberAllocated;
        unsigned int uNumberFree;
        WatcomHeapFreeEntry recFreeHead;
    };

    constexpr WatcomHeapTag kHeapEndTag = ~0u;

    constexpr unsigned int kHeapTagSize = (unsigned int)sizeof(WatcomHeapTag);

    constexpr unsigned int kHeapRoundSize = kHeapTagSize + kHeapTagSize - 1;

    constexpr unsigned int kHeapFreeEntrySize = ((unsigned int)sizeof(WatcomHeapFreeEntry) + kHeapRoundSize) & ~kHeapRoundSize;

    constexpr unsigned int kHeapAmblksiz = 32 * 1024;

    constexpr size_t kHeapMaxAllocation = (size_t)(0x100000000ull - sizeof(WatcomHeapBlockLayout));

    WatcomMiniHeap* pHeapBegin;
    WatcomMiniHeap* pMiniHeapRover;
    WatcomMiniHeap* pMiniHeapFreeRover;

#if defined(_DEBUG)
    bool HeapDiagOn();
    void HeapDiagAddRange(char* rgbBase, size_t uSize);
    void HeapDiagSite(WatcomMiniHeap* pMiniHeap, const char* strSite);
    void HeapDiagSpot(WatcomMiniHeap* pMiniHeap, const char* strKind, unsigned int uFreeOffset, unsigned int uFreeLength, unsigned int uSpotOffset, unsigned int uPrevOffset);
    void HeapDiagPrintAllocStack();
    void HeapDiagCheckFreeRequest(WatcomMiniHeap* pMiniHeap, void* pvUser, unsigned int uFreeOffset);
    void HeapDiagCheckPoison(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uTag);
    void HeapDiagPoisonBlock(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uLength);
    void HeapDiagPrintBlockOwners(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uLength);
    size_t HeapDiagRangeSize(char* rgbBase);
    void HeapDiagReport(WatcomMiniHeap* pMiniHeap, const char* strWhere, const char* strProblem, unsigned int uOffset);
    void HeapDiagPrintFrames(const void* const* rgFrames, unsigned short usFrames);
    constexpr unsigned int kHeapDiagPoisonPattern = 0xDEADBEEFu;
    constexpr unsigned int kHeapDiagPoisonSize = 4u;
    constexpr unsigned int kHeapDiagPoisonReportLimit = 32;
    constexpr unsigned int kHeapDiagBadFreeReportLimit = 12;
    unsigned int HeapDiagPoisonMin();
    void HeapDiagRecordFreeRequest(WatcomMiniHeap* pMiniHeap, unsigned int uFreeOffset, unsigned int uFreeLength);
    void HeapDiagPrintFreeRequests(WatcomMiniHeap* pMiniHeap, unsigned int uOffset);
    void HeapDiagCheckFreeBoundary(WatcomMiniHeap* pMiniHeap, unsigned int uFreeOffset);
    bool HeapDiagStampWindow(size_t uSize);
    void HeapDiagRecordStamp(void* pvBlock, size_t uRequestSize);
    void HeapDiagCheckStampOnFree(void* pvUser);
#endif

    unsigned int uLargestSizeBeforeRover;

    const unsigned int kFreeHeadOffset = (unsigned int)offsetof(WatcomMiniHeap, recFreeHead);

    constexpr unsigned int kHeapBodyOffset = (unsigned int)sizeof(WatcomMiniHeap);

    WatcomHeapTag* EndTagOf(WatcomMiniHeap* pMiniHeap)
    {
        return (WatcomHeapTag*)((char*)pMiniHeap + pMiniHeap->uLength);
    }

    WatcomHeapFreeEntry* EntryAt(WatcomMiniHeap* pMiniHeap, unsigned int uOffset)
    {
        return (WatcomHeapFreeEntry*)((char*)pMiniHeap + uOffset);
    }

    void* MemAllocator(WatcomMiniHeap* pMiniHeap, unsigned int uSize)
    {
        void* pvResult = nullptr;

        if (uSize == 0)
        {
            return nullptr;
        }

        unsigned int uRoundSize = uSize + kHeapTagSize + kHeapRoundSize;
        if (uRoundSize < uSize)
        {
            return nullptr;
        }

        unsigned int uLen;

        uSize = uRoundSize & ~kHeapRoundSize;
        unsigned int uLargest = pMiniHeap->uLargestBlock;
        if (uSize < kHeapFreeEntrySize)
        {
            uSize = kHeapFreeEntrySize;
        }
        if (uSize > uLargest)
        {
            return nullptr;
        }

        unsigned int uCurOffset = pMiniHeap->uRoverOffset;
        uLargest = pMiniHeap->uBeforeRover;
        if (uSize <= uLargest)
        {
            uCurOffset = pMiniHeap->recFreeHead.uNextOffset;
            uLargest = 0;
        }
#if defined(_DEBUG)
        HeapDiagSite(pMiniHeap, "at the allocation search start");
#endif

        for (;;)
        {
            WatcomHeapFreeEntry* pCur = EntryAt(pMiniHeap, uCurOffset);

            uLen = pCur->uLength;
            if (uSize <= uLen)
            {
                break;
            }
            if (uLen > uLargest)
            {
                uLargest = uLen;
            }
            uCurOffset = pCur->uNextOffset;
            if (uCurOffset == kFreeHeadOffset)
            {
                pMiniHeap->uLargestBlock = uLargest;
                return nullptr;
            }
        }

        WatcomHeapFreeEntry* pCur = EntryAt(pMiniHeap, uCurOffset);

#if defined(_DEBUG)
        if (HeapDiagOn())
        {
            HeapDiagCheckPoison(pMiniHeap, uCurOffset, pCur->uLength);
        }
#endif

        pMiniHeap->uBeforeRover = uLargest;
        pMiniHeap->uNumberAllocated++;
        uLen -= uSize;
        if (uLen >= kHeapFreeEntrySize)
        {
            unsigned int uNewOffset = uCurOffset + uSize;
            WatcomHeapFreeEntry* pNew = EntryAt(pMiniHeap, uNewOffset);
            unsigned int uPrevOffset = pCur->uPreviousOffset;
            unsigned int uNextOffset = pCur->uNextOffset;

            pMiniHeap->uRoverOffset = uNewOffset;
            pNew->uLength = uLen;
            pCur->uLength = uSize;
            pNew->uPreviousOffset = uPrevOffset;
            pNew->uNextOffset = uNextOffset;
            EntryAt(pMiniHeap, uPrevOffset)->uNextOffset = uNewOffset;
            EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset = uNewOffset;
#if defined(_DEBUG)
            if (HeapDiagOn())
            {
                HeapDiagPoisonBlock(pMiniHeap, uNewOffset, uLen);
            }
            HeapDiagSite(pMiniHeap, "just after the split insert");
#endif
        }
        else
        {
            unsigned int uPrevOffset = pCur->uPreviousOffset;
            unsigned int uNextOffset = pCur->uNextOffset;

            pMiniHeap->uNumberFree--;
            pMiniHeap->uRoverOffset = uPrevOffset;
            EntryAt(pMiniHeap, uPrevOffset)->uNextOffset = uNextOffset;
            EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset = uPrevOffset;
#if defined(_DEBUG)
            HeapDiagSite(pMiniHeap, "just after the taken entry removal");
#endif
        }

        pCur->uLength |= 1;

        return (void*)(reinterpret_cast<char*>(pMiniHeap) + uCurOffset + kHeapTagSize);
    }

    void MemFree(WatcomMiniHeap* pMiniHeap, void* pvUser)
    {
        if (pvUser == nullptr)
        {
            return;
        }

        unsigned int uFreeOffset = (unsigned int)(static_cast<char*>(pvUser) - reinterpret_cast<char*>(pMiniHeap) - kHeapTagSize);
        WatcomHeapFreeEntry* pFree = EntryAt(pMiniHeap, uFreeOffset);

#if defined(_DEBUG)
        if (HeapDiagOn())
        {
            HeapDiagCheckFreeRequest(pMiniHeap, pvUser, uFreeOffset);
            HeapDiagCheckStampOnFree(pvUser);
            HeapDiagRecordFreeRequest(pMiniHeap, uFreeOffset, pFree->uLength & ~1u);
            HeapDiagCheckFreeBoundary(pMiniHeap, uFreeOffset);
        }
#endif

        if ((pFree->uLength & 1) == 0)
        {
            return;
        }
#if defined(_DEBUG)
        HeapDiagSite(pMiniHeap, "at the free search start");
#endif

        unsigned int uLen;
        unsigned int uNextOffset;
        unsigned int uPrevOffset;
#if defined(_DEBUG)
        const char* strSpotKind = "the list walk";
#endif

        do
        {
            uLen = pFree->uLength & ~1u;
            uNextOffset = uFreeOffset + uLen;
            WatcomHeapFreeEntry* pNext = EntryAt(pMiniHeap, uNextOffset);
            if ((pNext->uLength & 1) == 0)
            {
                uLen += pNext->uLength;
                pFree->uLength = uLen;
                if (uNextOffset == pMiniHeap->uRoverOffset)
                {
                    pMiniHeap->uRoverOffset = uFreeOffset;
                }
                uPrevOffset = pNext->uPreviousOffset;
                uNextOffset = pNext->uNextOffset;
                EntryAt(pMiniHeap, uPrevOffset)->uNextOffset = uNextOffset;
                EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset = uPrevOffset;
                pMiniHeap->uNumberFree--;
#if defined(_DEBUG)
                strSpotKind = "the next block coalesce";
                HeapDiagSite(pMiniHeap, "just after the next block coalesce");
#endif
                break;
            }

            pFree->uLength = uLen;

            uNextOffset = pMiniHeap->uRoverOffset;
            if (uFreeOffset < uNextOffset)
            {
                if (uFreeOffset > EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset)
                {
#if defined(_DEBUG)
                    strSpotKind = "just before the rover";
#endif
                    break;
                }
                uNextOffset = pMiniHeap->recFreeHead.uNextOffset;
                if (uFreeOffset < uNextOffset)
                {
#if defined(_DEBUG)
                    strSpotKind = "at the list start";
#endif
                    break;
                }
            }
            else
            {
                uNextOffset = EntryAt(pMiniHeap, uNextOffset)->uNextOffset;
                if (uFreeOffset < uNextOffset)
                {
#if defined(_DEBUG)
                    strSpotKind = "just after the rover";
#endif
                    break;
                }
                uNextOffset = kFreeHeadOffset;
                uPrevOffset = EntryAt(pMiniHeap, kFreeHeadOffset)->uPreviousOffset;
                if (uFreeOffset > uPrevOffset)
                {
#if defined(_DEBUG)
                    strSpotKind = "at the list end";
#endif
                    break;
                }
            }

            unsigned int uNumberFree = pMiniHeap->uNumberFree;
            unsigned int uAverage = pMiniHeap->uNumberAllocated / (uNumberFree + 1);
            if (uAverage < uNumberFree)
            {
                unsigned int uWorst = pMiniHeap->uNumberAllocated - uNumberFree;
                unsigned int uStep = uAverage * 2;

                if (uWorst <= uNumberFree)
                {
                    uStep = UINT_MAX;
                }
                uNextOffset = uFreeOffset + pFree->uLength;
                for (;;)
                {
                    WatcomHeapFreeEntry* pNext = EntryAt(pMiniHeap, uNextOffset);

                    uLen = pNext->uLength;
                    if ((uLen & 1) != 0)
                    {
                        if (uLen == kHeapEndTag)
                        {
                            break;
                        }
                        uNextOffset += uLen & ~1u;
                        uStep--;
                        if (uStep == 0)
                        {
                            break;
                        }
                    }
                    else
                    {
#if defined(_DEBUG)
                        strSpotKind = "the block scan";
#endif
                        goto found_spot;
                    }
                }
            }

#if defined(_DEBUG)
            strSpotKind = "the list walk";
#endif
            uNextOffset = pMiniHeap->uRoverOffset;
            if (uFreeOffset < uNextOffset)
            {
                uNextOffset = pMiniHeap->recFreeHead.uNextOffset;
            }
            while (uFreeOffset >= uNextOffset)
            {
	            uNextOffset = EntryAt(pMiniHeap, uNextOffset)->uNextOffset;
                if (uFreeOffset < uNextOffset)
                {
                    break;
                }
                uNextOffset = EntryAt(pMiniHeap, uNextOffset)->uNextOffset;
                if (uFreeOffset < uNextOffset)
                {
                    break;
                }
                uNextOffset = EntryAt(pMiniHeap, uNextOffset)->uNextOffset;
            }
        } while (false);

    found_spot:
        uPrevOffset = EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset;
        uLen = pFree->uLength;
#if defined(_DEBUG)
        HeapDiagSpot(pMiniHeap, strSpotKind, uFreeOffset, uLen, uNextOffset, uPrevOffset);
#endif

        if (uPrevOffset + EntryAt(pMiniHeap, uPrevOffset)->uLength == uFreeOffset)
        {
            WatcomHeapFreeEntry* pPrev = EntryAt(pMiniHeap, uPrevOffset);

            uLen += pPrev->uLength;
            pPrev->uLength = uLen;
            if (pMiniHeap->uRoverOffset == uFreeOffset)
            {
                pMiniHeap->uRoverOffset = uPrevOffset;
            }
            uFreeOffset = uPrevOffset;
#if defined(_DEBUG)
            HeapDiagSite(pMiniHeap, "just after the previous block coalesce");
#endif
        }
        else
        {
            pMiniHeap->uNumberFree++;
            pFree->uNextOffset = uNextOffset;
            pFree->uPreviousOffset = uPrevOffset;
            EntryAt(pMiniHeap, uPrevOffset)->uNextOffset = uFreeOffset;
            EntryAt(pMiniHeap, uNextOffset)->uPreviousOffset = uFreeOffset;
#if defined(_DEBUG)
            HeapDiagSite(pMiniHeap, "just after the free entry insert");
#endif
        }
        pMiniHeap->uNumberAllocated--;

        if (uFreeOffset < pMiniHeap->uRoverOffset)
        {
            if (uLen > pMiniHeap->uBeforeRover)
            {
                pMiniHeap->uBeforeRover = uLen;
            }
        }
        if (uLen > pMiniHeap->uLargestBlock)
        {
            pMiniHeap->uLargestBlock = uLen;
        }

#if defined(_DEBUG)
        if (HeapDiagOn())
        {
            HeapDiagPoisonBlock(pMiniHeap, uFreeOffset, uLen);
        }
#endif
    }

    void LinkUpNewMHeap(WatcomMiniHeap* pNewHeap)
    {
        WatcomMiniHeap* pHeap;
        WatcomMiniHeap* pPreviousHeap = nullptr;

        for (pHeap = pHeapBegin; pHeap != nullptr; pHeap = pHeap->pNext)
        {
            if (pNewHeap < pHeap)
            {
                break;
            }
            pPreviousHeap = pHeap;
        }
        pNewHeap->pPrevious = pPreviousHeap;
        pNewHeap->pNext = pHeap;
        if (pPreviousHeap != nullptr)
        {
            pPreviousHeap->pNext = pNewHeap;
        }
        else
        {
            pHeapBegin = pNewHeap;
        }
        if (pHeap != nullptr)
        {
            pHeap->pPrevious = pNewHeap;
        }

        unsigned int uAmount = pNewHeap->uLength - kHeapBodyOffset;
        pNewHeap->recFreeHead.uLength = 0;
        pNewHeap->recFreeHead.uPreviousOffset = kFreeHeadOffset;
        pNewHeap->recFreeHead.uNextOffset = kFreeHeadOffset;
        pNewHeap->uRoverOffset = kFreeHeadOffset;
        pNewHeap->uBeforeRover = 0;
        pNewHeap->uNumberAllocated = 0;
        pNewHeap->uNumberFree = 0;
        EntryAt(pNewHeap, kHeapBodyOffset)->uLength = uAmount;
        *EndTagOf(pNewHeap) = kHeapEndTag;
#if defined(_DEBUG)
        if (HeapDiagOn())
        {
            HeapDiagPoisonBlock(pNewHeap, kHeapBodyOffset, uAmount);
        }
#endif
    }

    bool AdjustAmount(unsigned int* puAmount)
    {
        unsigned int uAmount = *puAmount;

        uAmount = (uAmount + kHeapTagSize + kHeapRoundSize) & ~kHeapRoundSize;
        if (uAmount == 0)
        {
            return false;
        }
        *puAmount = uAmount;

        uAmount = *puAmount + (unsigned int)(kHeapTagSize + sizeof(WatcomHeapFreeEntry) + sizeof(WatcomMiniHeap));
        if (uAmount < *puAmount)
        {
            return false;
        }
        if (uAmount < kHeapAmblksiz)
        {
            uAmount = kHeapAmblksiz & ~1u;
        }
        *puAmount = uAmount;

        uAmount = *puAmount + 0x0fff;
        if (uAmount < *puAmount)
        {
            return false;
        }
        uAmount &= ~0x0fffu;
        *puAmount = uAmount;

        return uAmount != 0;
    }

    bool CreateNewNHeap(unsigned int uAmount)
    {
	    if (!AdjustAmount(&uAmount))
        {
            return false;
        }

        void* pvBlock = VirtualAlloc(nullptr, uAmount, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (pvBlock == nullptr)
        {
            return false;
        }
#if defined(_DEBUG)
        if (HeapDiagOn())
        {
            HeapDiagAddRange(static_cast<char*>(pvBlock), uAmount);
        }
#endif

        if (uAmount - kHeapTagSize > uAmount)
        {
            return false;
        }
        uAmount -= kHeapTagSize;
        if (uAmount < sizeof(WatcomMiniHeap) + sizeof(WatcomHeapFreeEntry))
        {
            return false;
        }

        WatcomMiniHeap* pNewHeap = static_cast<WatcomMiniHeap*>(pvBlock);
        pNewHeap->uLength = uAmount;
        LinkUpNewMHeap(pNewHeap);
#if defined(_DEBUG)
        HeapDiagSite(pNewHeap, "just after the new mini-heap link-up");
#endif

        unsigned int uBodyLength = EntryAt(pNewHeap, kHeapBodyOffset)->uLength;
        EntryAt(pNewHeap, kHeapBodyOffset)->uLength = uBodyLength | 1;
        pNewHeap->uNumberAllocated++;
        pNewHeap->uLargestBlock = 0;
        _nfree(reinterpret_cast<char*>(pNewHeap) + kHeapBodyOffset + kHeapTagSize);
#if defined(_DEBUG)
        HeapDiagSite(pNewHeap, "just after the new mini-heap body free");
#endif

        return true;
    }

    bool ExpandNearHeap(unsigned int uAmount)
    {
        return CreateNewNHeap(uAmount);
    }

    bool HeapNeed(size_t uiSize)
    {
        (void)uiSize;

        return false;
    }

#if defined(_DEBUG)
    constexpr unsigned int kHeapDiagChainSize = 4096;
    constexpr unsigned int kHeapDiagEventSize = 512;
    constexpr unsigned int kHeapDiagRangeSize = 4096;
    constexpr unsigned int kHeapDiagFreeRequestSize = 4096;
    constexpr unsigned int kHeapDiagReportLimit = 4;

    struct WatcomHeapDiagEvent
    {
        const char* strKind;
        char* pvBlock;
        size_t uSize;
        void* rgFrames[6];
        unsigned short usFrames;
    };

    struct WatcomHeapDiagRange
    {
        char* rgbBase;
        size_t uSize;
    };

    struct WatcomHeapDiagSpot
    {
        const char* strKind;
        WatcomMiniHeap* pMiniHeap;
        unsigned int uFreeOffset;
        unsigned int uRoverOffset;
        unsigned int uSpotOffset;
        unsigned int uPrevOffset;
        unsigned int uFreeLength;
    };

    struct WatcomHeapDiagFreeRequest
    {
        WatcomMiniHeap* pMiniHeap;
        unsigned int uFreeOffset;
        unsigned int uFreeLength;
        void* rgFrames[8];
        unsigned short usFrames;
    };

    WatcomHeapDiagEvent rgHeapDiagEvents[kHeapDiagEventSize];
    WatcomHeapDiagSpot rgHeapDiagSpots[kHeapDiagEventSize];
    WatcomHeapDiagRange rgHeapDiagRanges[kHeapDiagRangeSize];
    WatcomHeapDiagFreeRequest rgHeapDiagFreeRequests[kHeapDiagFreeRequestSize];
    unsigned int uHeapDiagSpots;
    unsigned int uHeapDiagEvents;
    unsigned int uHeapDiagRanges;
    unsigned int uHeapDiagFreeRequests;
    unsigned int uHeapDiagReports;
    unsigned int uHeapDiagPoisonReports;
    unsigned int uHeapDiagBadFreeReports;
    bool fHeapDiagBroke;

    unsigned int HeapDiagPoisonMin()
    {
        static const unsigned int s_uMin = getenv("WATCOM_HEAP_DIAG_POISON_MIN") != nullptr
            ? (unsigned int)strtoull(getenv("WATCOM_HEAP_DIAG_POISON_MIN"), nullptr, 10)
            : 256;
        return s_uMin;
    }

    void HeapDiagRecordFreeRequest(WatcomMiniHeap* pMiniHeap, unsigned int uFreeOffset, unsigned int uFreeLength)
    {
        WatcomHeapDiagFreeRequest* pRequest = &rgHeapDiagFreeRequests[uHeapDiagFreeRequests % kHeapDiagFreeRequestSize];

        pRequest->pMiniHeap = pMiniHeap;
        pRequest->uFreeOffset = uFreeOffset;
        pRequest->uFreeLength = uFreeLength;
        pRequest->usFrames = (unsigned short)CaptureStackBackTrace(2, 8, pRequest->rgFrames, nullptr);
        ++uHeapDiagFreeRequests;
    }

    void HeapDiagCheckFreeBoundary(WatcomMiniHeap* pMiniHeap, unsigned int uFreeOffset)
    {
        unsigned int rgChain[64];
        unsigned int uBlocks = 0;
        unsigned int uChainOffset = kHeapBodyOffset;
        bool fFound = false;
        bool fChainBreaks = false;

        for (unsigned int iBlock = 0; uChainOffset < pMiniHeap->uLength; ++iBlock)
        {
            if (iBlock < 64)
            {
                rgChain[iBlock] = uChainOffset;
            }
            uBlocks++;
            if (uChainOffset == uFreeOffset)
            {
                fFound = true;
                break;
            }
            if (iBlock >= 8192)
            {
                fChainBreaks = true;
                break;
            }
            WatcomHeapTag tag = EntryAt(pMiniHeap, uChainOffset)->uLength;
            unsigned int uBlock = tag & ~1u;
            if (uBlock < kHeapFreeEntrySize || uChainOffset + uBlock > pMiniHeap->uLength)
            {
                fChainBreaks = true;
                break;
            }
            uChainOffset += uBlock;
        }

        if (fFound && !fChainBreaks)
        {
            return;
        }
        if (uHeapDiagBadFreeReports >= kHeapDiagBadFreeReportLimit)
        {
            return;
        }
        ++uHeapDiagBadFreeReports;

        unsigned int uSlot = (uHeapDiagFreeRequests - 1) % kHeapDiagFreeRequestSize;
        fprintf(stderr, "[heapdiag] BAD FREE: pointer %p of mini-heap %p names offset 0x%X, which is %s of the %u blocks the chain of this mini-heap holds%s\n",
            (char*)pMiniHeap + uFreeOffset + kHeapTagSize, (void*)pMiniHeap, uFreeOffset,
            fChainBreaks ? "unreadable next to a chain that breaks" : "not a boundary of any",
            uBlocks, fFound ? " (the chain breaks before reaching it)" : "");
        fprintf(stderr, "[heapdiag]   chain:");
        for (unsigned int iBlock = 0; iBlock < uBlocks && iBlock < 64; ++iBlock)
        {
            fprintf(stderr, " 0x%X", rgChain[iBlock]);
        }
        fprintf(stderr, " of %u blocks, last printed 0x%X\n", uBlocks,
            uBlocks != 0 ? rgChain[(uBlocks < 64 ? uBlocks : 64) - 1] : 0u);

        const WatcomHeapDiagFreeRequest* pRequest = &rgHeapDiagFreeRequests[uSlot];
        HeapDiagPrintFrames(pRequest->rgFrames, pRequest->usFrames);
        fflush(stderr);
    }

    bool HeapDiagOn()
    {
        static const bool s_fOn = getenv("WATCOM_HEAP_DIAG") != nullptr;
        return s_fOn;
    }

    bool HeapDiagBreak()
    {
        static const bool s_fBreak = getenv("WATCOM_HEAP_DIAG_BREAK") != nullptr;
        return s_fBreak;
    }

    size_t HeapDiagLogAllocMin()
    {
        static const size_t s_uMin = getenv("WATCOM_HEAP_DIAG_LOG_ALLOC") != nullptr
            ? (size_t)strtoull(getenv("WATCOM_HEAP_DIAG_LOG_ALLOC"), nullptr, 10) : 0;
        return s_uMin;
    }

    bool HeapDiagLogFree()
    {
        static const bool s_fLog = getenv("WATCOM_HEAP_DIAG_LOG_FREE") != nullptr;
        return s_fLog;
    }

    bool HeapDiagLogStack()
    {
        static const bool s_fLog = getenv("WATCOM_HEAP_DIAG_LOG_STACK") != nullptr;
        return s_fLog;
    }

    void HeapDiagPrintAllocStack()
    {
        constexpr unsigned int kHeapDiagStackDepth = 8;
        void* rgFrames[kHeapDiagStackDepth];
        unsigned short usFrames = (unsigned short)CaptureStackBackTrace(1, kHeapDiagStackDepth, rgFrames, nullptr);

        HMODULE pModule = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(&HeapDiagPrintAllocStack), &pModule);

        fprintf(stderr, "[heapdiag]   frames:");
        for (unsigned short iFrame = 0; iFrame < usFrames; ++iFrame)
        {
            if (pModule != nullptr && reinterpret_cast<char*>(rgFrames[iFrame]) >= reinterpret_cast<char*>(pModule)
                && reinterpret_cast<char*>(rgFrames[iFrame]) < reinterpret_cast<char*>(pModule) + 0x10000000)
            {
                fprintf(stderr, " module+%llX", (unsigned long long)(reinterpret_cast<char*>(rgFrames[iFrame])
                    - reinterpret_cast<char*>(pModule)));
            }
            else
            {
                fprintf(stderr, " %p", rgFrames[iFrame]);
            }
        }
        fprintf(stderr, "\n");
    }

    void HeapDiagCheckFreeRequest(WatcomMiniHeap* pMiniHeap, void* pvUser, unsigned int uFreeOffset)
    {
        unsigned int uFreeTag = EntryAt(pMiniHeap, uFreeOffset)->uLength;
        unsigned int uFreeLength = uFreeTag & ~1u;

        if (uFreeOffset >= kHeapBodyOffset
            && uFreeLength >= kHeapFreeEntrySize
            && (unsigned long long)uFreeOffset + uFreeLength <= pMiniHeap->uLength
            && (uFreeTag & 1) != 0)
        {
            return;
        }
        if (uHeapDiagReports >= kHeapDiagReportLimit)
        {
            return;
        }
        ++uHeapDiagReports;

        constexpr unsigned int kHeapDiagStackDepth = 8;
        void* rgFrames[kHeapDiagStackDepth];
        unsigned short usFrames = (unsigned short)CaptureStackBackTrace(2, kHeapDiagStackDepth, rgFrames, nullptr);

        HMODULE pModule = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(&HeapDiagCheckFreeRequest), &pModule);

        fprintf(stderr, "[heapdiag] SUSPECT FREE of %p: mini-heap %p offset 0x%X tag 0x%X block length 0x%X mini-heap length 0x%X rover 0x%X allocated %u free %u\n",
            pvUser, (void*)pMiniHeap, uFreeOffset, uFreeTag, uFreeLength, pMiniHeap->uLength,
            pMiniHeap->uRoverOffset, (unsigned int)pMiniHeap->uNumberAllocated, (unsigned int)pMiniHeap->uNumberFree);
        fprintf(stderr, "[heapdiag]   caller frames:");
        for (unsigned short iFrame = 0; iFrame < usFrames; ++iFrame)
        {
            if (pModule != nullptr && reinterpret_cast<char*>(rgFrames[iFrame]) >= reinterpret_cast<char*>(pModule)
                && reinterpret_cast<char*>(rgFrames[iFrame]) < reinterpret_cast<char*>(pModule) + 0x10000000)
            {
                fprintf(stderr, " module+%llX", (unsigned long long)(reinterpret_cast<char*>(rgFrames[iFrame])
                    - reinterpret_cast<char*>(pModule)));
            }
            else
            {
                fprintf(stderr, " %p", rgFrames[iFrame]);
            }
        }
        fprintf(stderr, "\n");
        fflush(stderr);
    }

    struct WatcomHeapDiagAlloc
    {
        char* pvBlock;
        size_t uSize;
        void* rgFrames[6];
        unsigned short usFrames;
    };
    constexpr unsigned int kHeapDiagAllocSize = 512;
    constexpr unsigned int kHeapDiagStampPattern = 0xC0FFEE11u;
    WatcomHeapDiagAlloc rgHeapDiagAllocs[kHeapDiagAllocSize];
    unsigned int uHeapDiagAllocs;
    unsigned int uHeapDiagStampReports;

    bool HeapDiagStampWindow(size_t uSize)
    {
        static const char* s_strSetting = getenv("WATCOM_HEAP_DIAG_STAMP");
        static size_t s_uMin = 0;
        static size_t s_uMax = 0;

        if (s_strSetting == nullptr)
        {
            return false;
        }
        if (s_uMax == 0)
        {
            const char* strColon = strchr(s_strSetting, ':');
            s_uMin = (size_t)strtoull(s_strSetting, nullptr, 0);
            s_uMax = strColon != nullptr ? (size_t)strtoull(strColon + 1, nullptr, 0) : 0;
        }

        return uSize >= s_uMin && uSize <= s_uMax;
    }

    void HeapDiagRecordStamp(void* pvBlock, size_t uRequestSize)
    {
        WatcomHeapDiagAlloc* pEntry = &rgHeapDiagAllocs[uHeapDiagAllocs % kHeapDiagAllocSize];

        ++uHeapDiagAllocs;
        pEntry->pvBlock = static_cast<char*>(pvBlock);
        pEntry->uSize = uRequestSize;
        pEntry->usFrames = (unsigned short)CaptureStackBackTrace(2, 6, pEntry->rgFrames, nullptr);
        memcpy(static_cast<char*>(pvBlock) + uRequestSize, &kHeapDiagStampPattern, sizeof(kHeapDiagStampPattern));
    }

    void HeapDiagPrintFrames(const void* const* rgFrames, unsigned short usFrames)
    {
        HMODULE pModule = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(&HeapDiagPrintFrames), &pModule);

        fprintf(stderr, "[heapdiag]   allocation frames:");
        for (unsigned short iFrame = 0; iFrame < usFrames; ++iFrame)
        {
            const char* rgbFrame = static_cast<const char*>(rgFrames[iFrame]);
            if (pModule != nullptr && rgbFrame >= reinterpret_cast<const char*>(pModule)
                && rgbFrame < reinterpret_cast<const char*>(pModule) + 0x10000000)
            {
                fprintf(stderr, " module+%llX", (unsigned long long)(rgbFrame - reinterpret_cast<const char*>(pModule)));
            }
            else
            {
                fprintf(stderr, " %p", rgFrames[iFrame]);
            }
        }
        fprintf(stderr, "\n");
    }

    void HeapDiagCheckStampOnFree(void* pvUser)
    {
        for (unsigned int iEntry = 0; iEntry < kHeapDiagAllocSize; ++iEntry)
        {
            WatcomHeapDiagAlloc* pEntry = &rgHeapDiagAllocs[iEntry];
            if (pEntry->pvBlock != static_cast<char*>(pvUser))
            {
                continue;
            }

            unsigned int uStamp = 0;
            memcpy(&uStamp, static_cast<const char*>(pvUser) + pEntry->uSize, sizeof(uStamp));
            pEntry->pvBlock = nullptr;

            if (uStamp == kHeapDiagStampPattern)
            {
                return;
            }
            if (uHeapDiagStampReports >= kHeapDiagReportLimit)
            {
                return;
            }
            ++uHeapDiagStampReports;

            const unsigned char* pubBehind = static_cast<const unsigned char*>(pvUser) + pEntry->uSize;
            fprintf(stderr, "[heapdiag] OVERRUN of block %p request 0x%llX: stamp 0x%08X behind it reads",
                pvUser, (unsigned long long)pEntry->uSize, uStamp);
            for (int iByte = 0; iByte < 8; ++iByte)
            {
                fprintf(stderr, " %02X", pubBehind[iByte]);
            }
            fprintf(stderr, "\n");
            HeapDiagPrintFrames(pEntry->rgFrames, pEntry->usFrames);
            fflush(stderr);

            return;
        }
    }

    void HeapDiagPoisonBlock(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uLength)
    {
        unsigned int uBlockLength = uLength & ~1u;

        if (uBlockLength < kHeapFreeEntrySize + kHeapDiagPoisonSize)
        {
            return;
        }
        if (uOffset + uBlockLength > HeapDiagRangeSize((char*)pMiniHeap))
        {
            return;
        }

        unsigned int uPattern = kHeapDiagPoisonPattern;
        memcpy((char*)pMiniHeap + uOffset + uBlockLength - kHeapDiagPoisonSize, &uPattern, kHeapDiagPoisonSize);
    }

    void HeapDiagCheckPoison(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uTag)
    {
        unsigned int uBlockLength = uTag & ~1u;

        if (uBlockLength < HeapDiagPoisonMin())
        {
            return;
        }
        size_t uCommitted = HeapDiagRangeSize((char*)pMiniHeap);
        if (uCommitted == 0 || uOffset + uBlockLength > uCommitted)
        {
            return;
        }

        unsigned int uPoisonOffset = uOffset + uBlockLength - kHeapDiagPoisonSize;
        unsigned int uPoisonWord = 0;
        memcpy(&uPoisonWord, (const char*)pMiniHeap + uPoisonOffset, kHeapDiagPoisonSize);
        if (uPoisonWord == kHeapDiagPoisonPattern)
        {
            return;
        }
        if (uHeapDiagPoisonReports >= kHeapDiagPoisonReportLimit)
        {
            return;
        }
        ++uHeapDiagPoisonReports;

        WatcomHeapFreeEntry* pEntry = EntryAt(pMiniHeap, uOffset);
        fprintf(stderr, "[heapdiag] POISON WRITE: free block 0x%X length 0x%X of mini-heap %p carries 0x%08X where the free path left 0x%08X; the entry links the allocation is about to unlink with are previous 0x%X next 0x%X\n",
            uOffset, uBlockLength, (void*)pMiniHeap, uPoisonWord, kHeapDiagPoisonPattern,
            pEntry->uPreviousOffset, pEntry->uNextOffset);
        unsigned int uReadOffset = (uPoisonOffset > kHeapBodyOffset + 12u) ? uPoisonOffset - 12u : kHeapBodyOffset;
        fprintf(stderr, "[heapdiag]   bytes at 0x%X:", uReadOffset);
        for (unsigned int iByte = 0; iByte < 32; ++iByte)
        {
            if (uReadOffset + iByte >= uCommitted)
            {
                fprintf(stderr, " --");
                break;
            }
            fprintf(stderr, " %02X", (unsigned int)((unsigned char*)pMiniHeap + uReadOffset)[iByte]);
        }
        fprintf(stderr, "\n");

        constexpr unsigned int kHeapDiagStackDepth = 8;
        void* rgFrames[kHeapDiagStackDepth];
        unsigned short usFrames = (unsigned short)CaptureStackBackTrace(2, kHeapDiagStackDepth, rgFrames, nullptr);
        HeapDiagPrintFrames(rgFrames, usFrames);
        HeapDiagPrintBlockOwners(pMiniHeap, uOffset, uBlockLength);
        HeapDiagPrintFreeRequests(pMiniHeap, uOffset);
        fflush(stderr);
    }

    void HeapDiagPrintFreeRequests(WatcomMiniHeap* pMiniHeap, unsigned int uOffset)
    {
        unsigned int uPrinted = 0;

        for (unsigned int iEntry = 0; iEntry < kHeapDiagFreeRequestSize && uPrinted < 12; ++iEntry)
        {
            unsigned int uSlot = (uHeapDiagFreeRequests - 1 - iEntry) % kHeapDiagFreeRequestSize;
            const WatcomHeapDiagFreeRequest* pRequest = &rgHeapDiagFreeRequests[uSlot];
            if (pRequest->pMiniHeap != pMiniHeap)
            {
                continue;
            }

            bool fCovers = uOffset >= pRequest->uFreeOffset
                && uOffset < pRequest->uFreeOffset + pRequest->uFreeLength;
            fprintf(stderr, "[heapdiag]   free request #%u offset 0x%X length 0x%X%s\n",
                uSlot, pRequest->uFreeOffset, pRequest->uFreeLength,
                fCovers ? " <- covers the damaged block" : "");
            if (fCovers)
            {
                HeapDiagPrintFrames(pRequest->rgFrames, pRequest->usFrames);
            }
            ++uPrinted;
        }
    }

    void HeapDiagPrintBlockOwners(WatcomMiniHeap* pMiniHeap, unsigned int uOffset, unsigned int uLength)
    {
        char* rgbFault = (char*)pMiniHeap + uOffset;

        for (unsigned int iEvent = 0; iEvent < kHeapDiagEventSize; ++iEvent)
        {
            const WatcomHeapDiagEvent* pEvent = &rgHeapDiagEvents[iEvent];
            if (pEvent->strKind == nullptr || pEvent->pvBlock == nullptr || pEvent->uSize == 0)
            {
                continue;
            }
            if (strcmp(pEvent->strKind, "alloc") != 0)
            {
                continue;
            }
            if (pEvent->pvBlock >= rgbFault + uLength || pEvent->pvBlock + pEvent->uSize <= rgbFault)
            {
                continue;
            }

            fprintf(stderr, "[heapdiag]   event #%u %s size 0x%llX at %p covered the damaged block\n",
                iEvent, pEvent->strKind, (unsigned long long)pEvent->uSize, (void*)pEvent->pvBlock);
            HeapDiagPrintFrames(pEvent->rgFrames, pEvent->usFrames);
        }
    }

    size_t HeapDiagRangeSize(char* rgbBase)
    {
        for (unsigned int iRange = 0; iRange < uHeapDiagRanges; ++iRange)
        {
            if (rgHeapDiagRanges[iRange].rgbBase == rgbBase)
            {
                return rgHeapDiagRanges[iRange].uSize;
            }
        }
        return 0;
    }

    void HeapDiagAddRange(char* rgbBase, size_t uSize)
    {
        if (uHeapDiagRanges < kHeapDiagRangeSize)
        {
            rgHeapDiagRanges[uHeapDiagRanges].rgbBase = rgbBase;
            rgHeapDiagRanges[uHeapDiagRanges].uSize = uSize;
            ++uHeapDiagRanges;
        }
    }

    void HeapDiagEvent(const char* strKind, char* pvBlock, size_t uSize)
    {
        WatcomHeapDiagEvent* pEvent = &rgHeapDiagEvents[uHeapDiagEvents % kHeapDiagEventSize];
        pEvent->strKind = strKind;
        pEvent->pvBlock = pvBlock;
        pEvent->uSize = uSize;
        pEvent->usFrames = (unsigned short)CaptureStackBackTrace(3, 6, pEvent->rgFrames, nullptr);
        ++uHeapDiagEvents;
    }

    bool HeapDiagChainHas(const unsigned int* rgOffsets, unsigned int uBlocks, unsigned int uOffset)
    {
        unsigned int uLow = 0;
        unsigned int uHigh = uBlocks;
        while (uLow < uHigh)
        {
            unsigned int uMid = (uLow + uHigh) / 2;
            if (rgOffsets[uMid] == uOffset)
            {
                return true;
            }
            if (rgOffsets[uMid] < uOffset)
            {
                uLow = uMid + 1;
            }
            else
            {
                uHigh = uMid;
            }
        }
        return false;
    }

    void HeapDiagReport(WatcomMiniHeap* pMiniHeap, const char* strWhere, const char* strProblem, unsigned int uOffset)
    {
        if (uHeapDiagReports >= kHeapDiagReportLimit)
        {
            return;
        }

        char* rgbFault = (char*)pMiniHeap + uOffset;
        size_t uCommitted = HeapDiagRangeSize((char*)pMiniHeap);

        fprintf(stderr, "[heapdiag] CORRUPTION at %s: mini-heap %p length 0x%X system storage 0x%llX rover 0x%X largest 0x%X before rover 0x%X allocated %u free %u\n",
            strWhere, (void*)pMiniHeap, pMiniHeap->uLength, (unsigned long long)uCommitted,
            pMiniHeap->uRoverOffset, pMiniHeap->uLargestBlock, pMiniHeap->uBeforeRover,
            pMiniHeap->uNumberAllocated, pMiniHeap->uNumberFree);
        fprintf(stderr, "[heapdiag]   %s: offset 0x%X address %p tag 0x%08X", strProblem, uOffset, (void*)rgbFault,
            (uOffset + kHeapTagSize <= pMiniHeap->uLength) ? EntryAt(pMiniHeap, uOffset)->uLength : 0u);
        if (uCommitted != 0 && (size_t)uOffset >= uCommitted)
        {
            fprintf(stderr, " (past the storage the heap took from the system)");
        }
        fprintf(stderr, "\n[heapdiag]   bytes at the fault:");
        for (unsigned int iByte = 0; iByte < 32; ++iByte)
        {
            if (uCommitted != 0 && uOffset + iByte >= uCommitted)
            {
                fprintf(stderr, " --");
                break;
            }
            fprintf(stderr, " %02X", (unsigned int)((unsigned char*)rgbFault)[iByte]);
        }
        fprintf(stderr, "\n");

        unsigned int uDumpOffset = (uOffset > 0x40u) ? uOffset - 0x40u : kHeapBodyOffset;
        for (unsigned int iLine = 0; iLine < 64; ++iLine)
        {
            unsigned int uLineOffset = uDumpOffset + iLine * 16u;
            if (uCommitted != 0 && uLineOffset >= uCommitted)
            {
                break;
            }
            fprintf(stderr, "[heapdiag]   HEX %p:", (char*)pMiniHeap + uLineOffset);
            for (unsigned int iByte = 0; iByte < 16; ++iByte)
            {
                if (uCommitted != 0 && uLineOffset + iByte >= uCommitted)
                {
                    fprintf(stderr, " --");
                    break;
                }
                fprintf(stderr, " %02X", (unsigned int)((unsigned char*)pMiniHeap + uLineOffset)[iByte]);
            }
            fprintf(stderr, "  ");
            for (unsigned int iByte = 0; iByte < 16; ++iByte)
            {
                if (uCommitted != 0 && uLineOffset + iByte >= uCommitted)
                {
                    break;
                }
                unsigned int uChar = (unsigned int)((unsigned char*)pMiniHeap + uLineOffset)[iByte];
                fprintf(stderr, "%c", (uChar >= 0x20u && uChar < 0x7Fu) ? (char)uChar : '.');
            }
            fprintf(stderr, "\n");
        }

        unsigned int uChainOffset = kHeapBodyOffset;
        unsigned int uLastPrinted = 0;
        for (unsigned int iBlock = 0; iBlock < 24 && uChainOffset < pMiniHeap->uLength; ++iBlock)
        {
            WatcomHeapTag tag = EntryAt(pMiniHeap, uChainOffset)->uLength;
            unsigned int uBlock = tag & ~1u;
            fprintf(stderr, "[heapdiag]   block 0x%X length 0x%X %s%s\n", uChainOffset, uBlock,
                (tag & 1u) != 0 ? "allocated" : "free", (uChainOffset == uOffset) ? " <- fault" : "");
            uLastPrinted = uChainOffset;
            if (uBlock < kHeapFreeEntrySize || uBlock > pMiniHeap->uLength - uChainOffset)
            {
                break;
            }
            uChainOffset += uBlock;
        }
        (void)uLastPrinted;

        fprintf(stderr, "[heapdiag]   free list:");
        unsigned int uNext = pMiniHeap->recFreeHead.uNextOffset;
        for (unsigned int iEntry = 0; iEntry < 16 && uNext != kFreeHeadOffset && uNext < pMiniHeap->uLength; ++iEntry)
        {
            fprintf(stderr, " 0x%X(0x%X)", uNext, EntryAt(pMiniHeap, uNext)->uLength);
            uNext = EntryAt(pMiniHeap, uNext)->uNextOffset;
        }
        fprintf(stderr, "\n");

        fprintf(stderr, "[heapdiag]   recent free list insertions:\n");
        for (unsigned int iSpot = 0; iSpot < 16; ++iSpot)
        {
            unsigned int uSpot = (uHeapDiagSpots - 1 - iSpot) % kHeapDiagEventSize;
            const WatcomHeapDiagSpot* pSpot = &rgHeapDiagSpots[uSpot];
            fprintf(stderr, "[heapdiag]     #%u %s: free offset 0x%X length 0x%X rover 0x%X spot 0x%X prev 0x%X%s\n",
                uSpot, pSpot->strKind, pSpot->uFreeOffset, pSpot->uFreeLength, pSpot->uRoverOffset,
                pSpot->uSpotOffset, pSpot->uPrevOffset, (pSpot->pMiniHeap == pMiniHeap) ? " <- this mini-heap" : "");
        }

        fprintf(stderr, "[heapdiag]   recent heap events:\n");
        for (unsigned int iEvent = 0; iEvent < 16; ++iEvent)
        {
            unsigned int uEvent = (uHeapDiagEvents - 1 - iEvent) % kHeapDiagEventSize;
            const WatcomHeapDiagEvent* pEvent = &rgHeapDiagEvents[uEvent];
            fprintf(stderr, "[heapdiag]     #%u %s size 0x%llX at %p\n", uEvent, pEvent->strKind,
                (unsigned long long)pEvent->uSize, (void*)pEvent->pvBlock);
        }

        HeapDiagPrintBlockOwners(pMiniHeap, uOffset, kHeapFreeEntrySize);
        HeapDiagPrintFreeRequests(pMiniHeap, uOffset);
        fflush(stderr);

        ++uHeapDiagReports;
        if (HeapDiagBreak() && !fHeapDiagBroke)
        {
            fHeapDiagBroke = true;
            __debugbreak();
        }
    }

    bool HeapDiagCheckFreeList(WatcomMiniHeap* pMiniHeap, const char* strWhere)
    {
        unsigned int uLength = pMiniHeap->uLength;

        if (uLength < kHeapBodyOffset + kHeapFreeEntrySize || uLength > kHeapMaxAllocation)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the mini-heap length is not a length", 0);
            return false;
        }
        if (*EndTagOf(pMiniHeap) != kHeapEndTag)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the end tag is not the end tag", uLength);
            return false;
        }
        if (pMiniHeap->uRoverOffset >= uLength)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the rover offset is outside the mini-heap", pMiniHeap->uRoverOffset);
            return false;
        }
        if (pMiniHeap->recFreeHead.uNextOffset >= uLength || pMiniHeap->recFreeHead.uPreviousOffset >= uLength)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the free list head links outside the mini-heap",
                pMiniHeap->recFreeHead.uNextOffset);
            return false;
        }

        unsigned int uNext = pMiniHeap->recFreeHead.uNextOffset;
        unsigned int uPreviousOffset = kFreeHeadOffset;
        for (unsigned int iEntry = 0; uNext != kFreeHeadOffset; ++iEntry)
        {
            if (iEntry >= uLength / kHeapFreeEntrySize || uNext >= uLength)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list does not close on its head", uNext);
                return false;
            }
            WatcomHeapTag tag = EntryAt(pMiniHeap, uNext)->uLength;
            HeapDiagCheckPoison(pMiniHeap, uNext, tag);
            if ((tag & 1u) != 0)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list entry is marked allocated", uNext);
                return false;
            }
            if ((tag & ~1u) < kHeapFreeEntrySize)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list entry length is not a block length", uNext);
                return false;
            }
            if (uNext <= uPreviousOffset)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list is not in address order", uNext);
                return false;
            }
            if (EntryAt(pMiniHeap, uNext)->uPreviousOffset != uPreviousOffset)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list back link is not the entry before it", uNext);
                return false;
            }

            uPreviousOffset = uNext;
            uNext = EntryAt(pMiniHeap, uNext)->uNextOffset;
        }

        if (pMiniHeap->recFreeHead.uPreviousOffset != uPreviousOffset)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the free list head links back to something else than its last entry",
                pMiniHeap->recFreeHead.uPreviousOffset);
            return false;
        }
        if (uNext != kFreeHeadOffset && pMiniHeap->uNumberFree != 0 &&
            uPreviousOffset == kFreeHeadOffset)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the free list is empty while the heap counts free blocks", uNext);
            return false;
        }
        if (pMiniHeap->uRoverOffset != kFreeHeadOffset &&
            (EntryAt(pMiniHeap, pMiniHeap->uRoverOffset)->uLength & 1u) != 0)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the rover points at an allocated block", pMiniHeap->uRoverOffset);
            return false;
        }
        if (uPreviousOffset == kFreeHeadOffset && pMiniHeap->uNumberFree != 0)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the free list is empty while the heap counts free blocks",
                pMiniHeap->recFreeHead.uNextOffset);
            return false;
        }

        return true;
    }

    bool HeapDiagValidateMiniHeap(WatcomMiniHeap* pMiniHeap, const char* strWhere)
    {
        unsigned int uLength = pMiniHeap->uLength;
        size_t uCommitted = HeapDiagRangeSize((char*)pMiniHeap);
        static unsigned int rgOffsets[kHeapDiagChainSize];
        unsigned int uBlocks = 0;

        if (uLength < kHeapBodyOffset + kHeapFreeEntrySize || uLength > kHeapMaxAllocation ||
            (uCommitted != 0 && uLength > uCommitted))
        {
            HeapDiagReport(pMiniHeap, strWhere, "the mini-heap length is not a length", 0);
            return false;
        }

        unsigned int uOffset = kHeapBodyOffset;
        for (;;)
        {
            if (uOffset > uLength)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the block chain runs past the end of the mini-heap", uOffset);
                return false;
            }
            if (uOffset == uLength)
            {
                break;
            }
            if (uBlocks >= kHeapDiagChainSize)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the block chain is longer than the diagnostic can read", uOffset);
                return false;
            }

            WatcomHeapTag tag = EntryAt(pMiniHeap, uOffset)->uLength;
            unsigned int uBlock = tag & ~1u;
            if (uBlock < kHeapFreeEntrySize || uBlock > uLength - uOffset)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the block tag is not a block length", uOffset);
                return false;
            }
            rgOffsets[uBlocks++] = uOffset;
            uOffset += uBlock;
        }

        if (*EndTagOf(pMiniHeap) != kHeapEndTag)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the end tag is not the end tag", uLength);
            return false;
        }

        if (pMiniHeap->recFreeHead.uNextOffset >= uLength || pMiniHeap->recFreeHead.uPreviousOffset >= uLength)
        {
            HeapDiagReport(pMiniHeap, strWhere, "the free list head links outside the mini-heap",
                pMiniHeap->recFreeHead.uNextOffset);
            return false;
        }

        unsigned int uNext = pMiniHeap->recFreeHead.uNextOffset;
        unsigned int uPreviousOffset = kFreeHeadOffset;
        for (unsigned int iEntry = 0; uNext != kFreeHeadOffset; ++iEntry)
        {
            if (iEntry >= uBlocks || uNext >= uLength)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list does not close on its head", uNext);
                return false;
            }
            if (!HeapDiagChainHas(rgOffsets, uBlocks, uNext))
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list entry is not a block of the chain", uNext);
                return false;
            }
            if ((EntryAt(pMiniHeap, uNext)->uLength & 1u) != 0)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list entry is marked allocated", uNext);
                return false;
            }
            if (EntryAt(pMiniHeap, uNext)->uPreviousOffset != uPreviousOffset)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list back link is not the entry before it", uNext);
                return false;
            }
            if (uNext <= uPreviousOffset)
            {
                HeapDiagReport(pMiniHeap, strWhere, "the free list is not in address order", uNext);
                return false;
            }

            uPreviousOffset = uNext;
            uNext = EntryAt(pMiniHeap, uNext)->uNextOffset;
        }

        return true;
    }

    void HeapDiagSite(WatcomMiniHeap* pMiniHeap, const char* strSite)
    {
        if (!HeapDiagOn() || uHeapDiagReports >= kHeapDiagReportLimit)
        {
            return;
        }
        if (!HeapDiagCheckFreeList(pMiniHeap, strSite))
        {
            HeapDiagValidateMiniHeap(pMiniHeap, strSite);
        }
    }

    void HeapDiagSpot(WatcomMiniHeap* pMiniHeap, const char* strKind, unsigned int uFreeOffset, unsigned int uFreeLength, unsigned int uSpotOffset, unsigned int uPrevOffset)
    {
        if (!HeapDiagOn())
        {
            return;
        }
        WatcomHeapDiagSpot* pSpot = &rgHeapDiagSpots[uHeapDiagSpots % kHeapDiagEventSize];
        pSpot->strKind = strKind;
        pSpot->pMiniHeap = pMiniHeap;
        pSpot->uFreeOffset = uFreeOffset;
        pSpot->uRoverOffset = pMiniHeap->uRoverOffset;
        pSpot->uSpotOffset = uSpotOffset;
        pSpot->uPrevOffset = uPrevOffset;
        pSpot->uFreeLength = uFreeLength;
        ++uHeapDiagSpots;
    }

    constexpr unsigned int kHeapDiagGuardLimit = 48;
    unsigned int uHeapDiagGuards;
    unsigned int uHeapDiagGuardSeen;

    size_t HeapDiagWriteGuardSize()
    {
        char rgBuffer[32];
        DWORD dwLength = GetEnvironmentVariableA("WATCOM_HEAP_WRITE_GUARD", rgBuffer, (DWORD)sizeof(rgBuffer));

        if (dwLength == 0 || dwLength >= sizeof(rgBuffer))
        {
            return 0;
        }
        return (size_t)strtoul(rgBuffer, nullptr, 0);
    }

    size_t HeapDiagWriteGuardSkip()
    {
        char rgBuffer[32];
        DWORD dwLength = GetEnvironmentVariableA("WATCOM_HEAP_WRITE_GUARD", rgBuffer, (DWORD)sizeof(rgBuffer));

        if (dwLength == 0 || dwLength >= sizeof(rgBuffer))
        {
            return 0;
        }
        const char* strColon = strchr(rgBuffer, ':');

        if (strColon == nullptr)
        {
            return 0;
        }
        return (size_t)strtoul(strColon + 1, nullptr, 0);
    }

    void* HeapDiagGuardedAlloc(size_t uiSize)
    {
        size_t uGuardSize = HeapDiagWriteGuardSize();

        if (uGuardSize != uiSize || uHeapDiagGuards >= kHeapDiagGuardLimit)
        {
            return nullptr;
        }
        if (uHeapDiagGuardSeen < HeapDiagWriteGuardSkip())
        {
            ++uHeapDiagGuardSeen;
            return nullptr;
        }
        ++uHeapDiagGuards;

        unsigned int uPage = (kHeapBodyOffset + kHeapFreeEntrySize + kHeapTagSize
                + (unsigned int)uiSize + 0x0fffu) & ~0x0fffu;
        unsigned int uBlockEnd = uPage - kHeapTagSize;
        unsigned int uTagOffset = (uBlockEnd - kHeapTagSize - (unsigned int)uiSize) & ~kHeapRoundSize;
        unsigned int uBlockLength = uBlockEnd - uTagOffset;
        unsigned int uCommit = uPage + 0x1000u;
        void* pvBlock = VirtualAlloc(nullptr, uCommit, MEM_COMMIT, PAGE_EXECUTE_READWRITE);

        if (pvBlock == nullptr)
        {
            fprintf(stderr, "[heapdiag] write guard: the guarded mini-heap for size 0x%llX could not be made\n",
                    (unsigned long long)uiSize);
            fflush(stderr);
            return nullptr;
        }

        WatcomMiniHeap* pNewHeap = static_cast<WatcomMiniHeap*>(pvBlock);
        pNewHeap->uLength = uPage;
        LinkUpNewMHeap(pNewHeap);
        if (HeapDiagOn())
        {
            HeapDiagAddRange(reinterpret_cast<char*>(pNewHeap), uCommit);
        }

        pNewHeap->uNumberAllocated = 0;
        if (uTagOffset > kHeapBodyOffset)
        {
            EntryAt(pNewHeap, kHeapBodyOffset)->uLength = (uTagOffset - kHeapBodyOffset) | 1u;
            pNewHeap->uNumberAllocated++;
        }
        EntryAt(pNewHeap, uTagOffset)->uLength = uBlockLength | 1u;
        pNewHeap->uNumberAllocated++;
        pNewHeap->uNumberFree = 0;
        pNewHeap->uLargestBlock = 0;
        pNewHeap->uRoverOffset = kFreeHeadOffset;
        pNewHeap->uBeforeRover = 0;
        pNewHeap->recFreeHead.uLength = 0;
        pNewHeap->recFreeHead.uPreviousOffset = kFreeHeadOffset;
        pNewHeap->recFreeHead.uNextOffset = kFreeHeadOffset;
        *EndTagOf(pNewHeap) = kHeapEndTag;

        *reinterpret_cast<WatcomHeapTag*>(reinterpret_cast<char*>(pNewHeap) + uBlockEnd) = kHeapEndTag;

        DWORD dwOldProtect;
        if (!VirtualProtect(reinterpret_cast<char*>(pNewHeap) + uPage, 0x1000, PAGE_READONLY, &dwOldProtect))
        {
            fprintf(stderr, "[heapdiag] write guard: the guard page for size 0x%llX failed with %u\n",
                    (unsigned long long)uiSize, GetLastError());
            fflush(stderr);
        }

        fprintf(stderr, "[heapdiag] write guard: alloc size 0x%llX at %p in guarded mini-heap %p, write blocked from %p\n",
                (unsigned long long)uiSize,
                reinterpret_cast<char*>(pNewHeap) + uTagOffset + kHeapTagSize,
                (void*)pNewHeap,
                reinterpret_cast<char*>(pNewHeap) + uPage);
        fflush(stderr);

        return reinterpret_cast<char*>(pNewHeap) + uTagOffset + kHeapTagSize;
    }
#endif
}

#if defined(_DEBUG)
int WatcomHeapDiagValidate(const char* strWhere)
{
    if (!HeapDiagOn() || uHeapDiagReports >= kHeapDiagReportLimit)
    {
        return 0;
    }

    int iProblems = 0;
    for (WatcomMiniHeap* pMiniHeap = pHeapBegin; pMiniHeap != nullptr; pMiniHeap = pMiniHeap->pNext)
    {
        if (!HeapDiagCheckFreeList(pMiniHeap, strWhere))
        {
            ++iProblems;
            HeapDiagValidateMiniHeap(pMiniHeap, strWhere);
        }
        if (uHeapDiagReports >= kHeapDiagReportLimit)
        {
            break;
        }
    }
    return iProblems;
}

int WatcomHeapDiagLocate(void* pvAddress, char** ppMiniHeapBase, char** ppBlockUser,
    size_t* puBlockLength, int* pfBlockAllocated)
{
    char* rgbAddress = static_cast<char*>(pvAddress);

    *ppMiniHeapBase = nullptr;
    *ppBlockUser = nullptr;
    *puBlockLength = 0;
    *pfBlockAllocated = 0;

    for (WatcomMiniHeap* pMiniHeap = pHeapBegin; pMiniHeap != nullptr; pMiniHeap = pMiniHeap->pNext)
    {
        char* rgbBase = reinterpret_cast<char*>(pMiniHeap);

        if (rgbAddress < rgbBase || rgbAddress >= rgbBase + pMiniHeap->uLength)
        {
            continue;
        }

        *ppMiniHeapBase = rgbBase;
        unsigned int uAddressOffset = (unsigned int)(rgbAddress - rgbBase);
        unsigned int uOffset = kHeapBodyOffset;

        for (;;)
        {
            WatcomHeapTag tag = EntryAt(pMiniHeap, uOffset)->uLength;
            unsigned int uBlock = tag & ~1u;

            if (uBlock < kHeapFreeEntrySize || uBlock > pMiniHeap->uLength - uOffset)
            {
                return 2;
            }
            if (uAddressOffset < uOffset + uBlock)
            {
                *ppBlockUser = rgbBase + uOffset + kHeapTagSize;
                *puBlockLength = uBlock - kHeapTagSize;
                *pfBlockAllocated = (tag & 1u) != 0;
                return 1;
            }
            uOffset += uBlock;
        }
    }

    return 0;
}
#endif

void* _nmalloc(size_t uiSize)
{
	WatcomMiniHeap* pMiniHeap;
	bool fExpanded = false;

#if defined(_DEBUG)
    WatcomHeapDiagValidate("at the nmalloc entry");
#endif

    if (uiSize == 0 || uiSize > kHeapMaxAllocation)
    {
        return nullptr;
    }

#if defined(_DEBUG)
    size_t uHeapDiagRequest = uiSize;
    bool fHeapDiagStamp = false;
    if (HeapDiagOn() && HeapDiagStampWindow(uiSize))
    {
        uiSize += 8;
        fHeapDiagStamp = true;
    }
#endif

    unsigned int uSize = (unsigned int)(uiSize + kHeapTagSize + kHeapRoundSize) & ~kHeapRoundSize;
    if (uSize < kHeapFreeEntrySize)
    {
        uSize = kHeapFreeEntrySize;
    }

#if defined(_DEBUG)
    void* pvGuardedBlock = HeapDiagGuardedAlloc(uSize);
    if (pvGuardedBlock != nullptr)
    {
        return pvGuardedBlock;
    }
#endif

    for (;;)
    {
        if (uSize > uLargestSizeBeforeRover)
        {
            pMiniHeap = pMiniHeapRover;
            if (pMiniHeap == nullptr)
            {
                uLargestSizeBeforeRover = 0;
                pMiniHeap = pHeapBegin;
            }
        }
        else
        {
            uLargestSizeBeforeRover = 0;
            pMiniHeap = pHeapBegin;
        }

        while (pMiniHeap != nullptr)
        {
	        pMiniHeapRover = pMiniHeap;
            unsigned int uLargest = pMiniHeap->uLargestBlock;
            if (uLargest >= uiSize)
            {
                void* pvResult = MemAllocator(pMiniHeap, (unsigned int)uiSize);
                if (pvResult != nullptr)
                {
#if defined(_DEBUG)
                    if (fHeapDiagStamp)
                    {
                        HeapDiagRecordStamp(pvResult, uHeapDiagRequest);
                    }
                    if (HeapDiagOn())
                    {
                        HeapDiagEvent("alloc", static_cast<char*>(pvResult), uiSize);
                        if (uiSize >= HeapDiagLogAllocMin())
                        {
                            fprintf(stderr, "[heapdiag] alloc #%u size 0x%llX at %p in mini-heap %p\n",
                                uHeapDiagEvents, (unsigned long long)uiSize, pvResult, (void*)pMiniHeap);
                            if (HeapDiagLogStack())
                            {
                                HeapDiagPrintAllocStack();
                            }
                            fflush(stderr);
                        }
                    }
#endif
                    return pvResult;
                }
            }
            if (uLargest > uLargestSizeBeforeRover)
            {
                uLargestSizeBeforeRover = uLargest;
            }
            pMiniHeap = pMiniHeap->pNext;
        }

        if (fExpanded || !ExpandNearHeap((unsigned int)uiSize))
        {
            if (!HeapNeed(uiSize))
            {
                return nullptr;
            }
            fExpanded = false;
        }
        else
        {
            fExpanded = true;
        }
    }
}

void _nfree(void* pvBlock)
{
	WatcomMiniHeap* pTryHeap;

#if defined(_DEBUG)
    WatcomHeapDiagValidate("at the nfree entry");
#endif

    if (pvBlock == nullptr)
    {
        return;
    }

#if defined(_DEBUG)
    if (HeapDiagOn())
    {
        HeapDiagEvent("free", static_cast<char*>(pvBlock), 0);
        if (HeapDiagLogFree())
        {
            fprintf(stderr, "[heapdiag] free #%u at %p\n", uHeapDiagEvents, pvBlock);
            fflush(stderr);
        }
    }
#endif

    WatcomMiniHeap* pMiniHeap = pMiniHeapFreeRover;
    if (pMiniHeap != nullptr)
    {
        if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
        {
            goto found_mini_heap;
        }
        pTryHeap = pMiniHeap;
        pMiniHeap = pMiniHeap->pPrevious;
        if (pMiniHeap != nullptr)
        {
            if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
            {
                goto found_mini_heap;
            }
        }
        pMiniHeap = pTryHeap->pNext;
        if (pMiniHeap != nullptr)
        {
            if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
            {
                goto found_mini_heap;
            }
        }
    }
    pMiniHeap = pMiniHeapRover;
    if (pMiniHeap != nullptr)
    {
        if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
        {
            goto found_mini_heap;
        }
        pTryHeap = pMiniHeap;
        pMiniHeap = pMiniHeap->pPrevious;
        if (pMiniHeap != nullptr)
        {
            if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
            {
                goto found_mini_heap;
            }
        }
        pMiniHeap = pTryHeap->pNext;
        if (pMiniHeap != nullptr)
        {
            if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
            {
                goto found_mini_heap;
            }
        }
    }

    for (pMiniHeap = pHeapBegin; pMiniHeap != nullptr; pMiniHeap = pMiniHeap->pNext)
    {
        if (reinterpret_cast<char*>(pMiniHeap) <= static_cast<char*>(pvBlock) && static_cast<char*>(pvBlock) < reinterpret_cast<char*>(pMiniHeap) + pMiniHeap->uLength)
        {
            goto found_mini_heap;
        }
    }

    return;

found_mini_heap:
    MemFree(pMiniHeap, pvBlock);
    pMiniHeapFreeRover = pMiniHeap;
    if (pMiniHeap < pMiniHeapRover)
    {
        if (pMiniHeap->uLargestBlock > uLargestSizeBeforeRover)
        {
            uLargestSizeBeforeRover = pMiniHeap->uLargestBlock;
        }
    }
}

size_t _nmsize(void* pvBlock)
{
	WatcomHeapTag* puLength = reinterpret_cast<WatcomHeapTag*>(static_cast<char*>(pvBlock) - kHeapTagSize);

    return (size_t)((*puLength & ~1u) - kHeapTagSize);
}

size_t _memavl()
{
    size_t uiLength = 0;

    for (WatcomMiniHeap* pMiniHeap = pHeapBegin; pMiniHeap != nullptr; pMiniHeap = pMiniHeap->pNext)
    {
        WatcomHeapFreeEntry* pFreeEntry = EntryAt(pMiniHeap, pMiniHeap->recFreeHead.uNextOffset);
        while (pFreeEntry != &pMiniHeap->recFreeHead)
        {
            uiLength += pFreeEntry->uLength - kHeapTagSize;
            pFreeEntry = EntryAt(pMiniHeap, pFreeEntry->uNextOffset);
        }
    }

    return uiLength;
}

size_t _memmax()
{
    size_t uiLargest = 0;

    for (WatcomMiniHeap* pMiniHeap = pHeapBegin; pMiniHeap != nullptr; pMiniHeap = pMiniHeap->pNext)
    {
        WatcomHeapFreeEntry* pFreeEntry = EntryAt(pMiniHeap, pMiniHeap->recFreeHead.uNextOffset);
        while (pFreeEntry != &pMiniHeap->recFreeHead)
        {
            size_t uiLength = pFreeEntry->uLength - kHeapTagSize;

            if (uiLength > uiLargest)
            {
                uiLargest = uiLength;
            }

            pFreeEntry = EntryAt(pMiniHeap, pFreeEntry->uNextOffset);
        }
    }

    return uiLargest;
}
