#include "pch.h"
#include "CppUnitTest.h"
#include "WatcomEmulation.h"

#include <stdlib.h>
#include <string.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    TEST_CLASS(WatcomHeapTests)
    {
    public:

        TEST_METHOD(AllocatedBlockIsWritableAndReportsItsSize)
        {
            char* pvBlock = (char*)_nmalloc(100);

            Assert::IsNotNull((void*)pvBlock);
            Assert::IsTrue(_nmsize(pvBlock) >= 100, L"the block is at least as wide as the request");
            Assert::IsTrue(((uintptr_t)pvBlock & 3) == 0, L"the block is 4 byte aligned, the way the Watcom heap aligned it");

            memset(pvBlock, 0x5A, 100);
            Assert::AreEqual((char)0x5A, pvBlock[99]);

            _nfree(pvBlock);
        }

        TEST_METHOD(EmptyAndOversizedRequestsAreRefused)
        {
            Assert::IsNull(_nmalloc(0));
            Assert::IsNull(_nmalloc((size_t)0xFFFFFFFF));
        }

        TEST_METHOD(FreedBlockKeepsTheBytesPastItsFreeListLinks)
        {
            const unsigned int uiBlockSize = 60;
            char* pvBlock = (char*)_nmalloc(uiBlockSize);

            Assert::IsNotNull((void*)pvBlock);

            memset(pvBlock, 0x3C, uiBlockSize);

            _nfree(pvBlock);

            for (unsigned int uiByte = 8; uiByte < uiBlockSize; uiByte++)
            {
                Assert::AreEqual((char)0x3C, pvBlock[uiByte], L"byte past the free list links changed");
            }

            Assert::IsTrue(((unsigned int*)pvBlock)[0] != 0, L"a freed block reads non-zero where the free list link was written");
        }

        TEST_METHOD(FreeIgnoresForeignAndDoublyFreedBlocks)
        {
            char* pvBlock = (char*)_nmalloc(64);
            char* pvForeign = (char*)malloc(64);

            Assert::IsNotNull((void*)pvBlock);
            Assert::IsNotNull((void*)pvForeign);

            memset(pvBlock, 0x11, 64);
            memset(pvForeign, 0x22, 64);

            _nfree(pvBlock);
            _nfree(pvBlock);
            _nfree(pvForeign);

            Assert::AreEqual((char)0x22, pvForeign[63]);
            free(pvForeign);

            pvBlock = (char*)_nmalloc(64);
            Assert::IsNotNull((void*)pvBlock);
            _nfree(pvBlock);
        }

        TEST_METHOD(HeapGrowsToAnswerManyBlocks)
        {
            const int iNumberBlocks = 256;
            const unsigned int uiBlockSize = 1024*16;
            char* rgpvBlocks[iNumberBlocks];

            memset(rgpvBlocks, 0, sizeof(rgpvBlocks));

            for (int iBlock = 0; iBlock < iNumberBlocks; iBlock++)
            {
                rgpvBlocks[iBlock] = (char*)_nmalloc(uiBlockSize);
                Assert::IsNotNull((void*)rgpvBlocks[iBlock], L"the heap grew to answer the request");
                memset(rgpvBlocks[iBlock], (char)(iBlock & 0x7F), uiBlockSize);
            }

            for (int iBlock = 0; iBlock < iNumberBlocks; iBlock++)
            {
                Assert::AreEqual((char)(iBlock & 0x7F), rgpvBlocks[iBlock][uiBlockSize - 1]);
                for (int iOther = iBlock + 1; iOther < iNumberBlocks; iOther++)
                {
                    Assert::AreNotEqual((size_t)(uintptr_t)rgpvBlocks[iBlock], (size_t)(uintptr_t)rgpvBlocks[iOther], L"two allocations never answer the same block");
                }
            }

            for (int iBlock = 0; iBlock < iNumberBlocks; iBlock++)
            {
                _nfree(rgpvBlocks[iBlock]);
            }
        }

        TEST_METHOD(AdjacentFreeBlocksCoalesce)
        {
            const unsigned int uiBlockSize = 200;
            char* pvFirst = (char*)_nmalloc(uiBlockSize);
            char* pvSecond = (char*)_nmalloc(uiBlockSize);
            char* pvThird = (char*)_nmalloc(uiBlockSize);
            char* pvWide;

            Assert::IsNotNull((void*)pvFirst);
            Assert::IsNotNull((void*)pvSecond);
            Assert::IsNotNull((void*)pvThird);

            _nfree(pvSecond);
            _nfree(pvThird);

            pvWide = (char*)_nmalloc(uiBlockSize * 2);
            Assert::IsNotNull((void*)pvWide, L"the two adjacent free blocks coalesced");
            memset(pvWide, 0x4E, uiBlockSize * 2);
            Assert::AreEqual((char)0x4E, pvWide[uiBlockSize * 2 - 1]);

            _nfree(pvWide);
            _nfree(pvFirst);
        }

        TEST_METHOD(SplitFreeBlocksAnswerLaterRequests)
        {
            char* pvWide = (char*)_nmalloc(4096);
            char* pvNarrow;

            Assert::IsNotNull((void*)pvWide);

            _nfree(pvWide);

            pvWide = (char*)_nmalloc(2000);
            Assert::IsNotNull((void*)pvWide);

            pvNarrow = (char*)_nmalloc(2000);
            Assert::IsNotNull((void*)pvNarrow, L"the slice the split left over answered the next request");
            Assert::AreNotEqual((size_t)(uintptr_t)pvWide, (size_t)(uintptr_t)pvNarrow);

            memset(pvWide, 0x37, 2000);
            memset(pvNarrow, 0x61, 2000);
            Assert::AreEqual((char)0x37, pvWide[1999]);
            Assert::AreEqual((char)0x61, pvNarrow[1999]);

            _nfree(pvWide);
            _nfree(pvNarrow);
        }
    };
}
