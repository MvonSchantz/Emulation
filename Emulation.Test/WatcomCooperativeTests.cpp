#include "pch.h"
#include "CppUnitTest.h"
#include "WatcomEmulation.h"
#include "DosEmulation.h"

#include <stdlib.h>
#include <string.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    static struct DosCooperativeContext* pHostContext = nullptr;
    static struct DosCooperativeContext* pTaskContext = nullptr;

    static char ragzMapStackTopA[8];
    static char ragzMapStackTopB[8];
    static char ragzMapStackTopC[8];
    static char ragzHostStackTop[8];
    static char ragzTaskStackTop[8];
    static char ragzLoopTopHostStackTop[8];
    static char ragzLoopTopTaskStackTop[8];
    static char ragzGameHostStackTop[8];
    static char ragzGameTaskStackTop[8];

    static struct DosCooperativeContext* pContextSeenInEntry = nullptr;
    static void* pvStackSeenInEntry = nullptr;
    static int iEntryRuns = 0;

    static void ReportingEntry(void)
    {
        pContextSeenInEntry = DosCooperativeCurrentContext();
        pvStackSeenInEntry = DosCooperativeCurrentStackPointer();
        iEntryRuns++;
        DosCooperativeSwitchTo(pHostContext);
    }

    static struct sWatcomJumpRecord recShallow;
    static int iEpilogueCounts[5];
    static int iSnapshotCounts[5];
    static int iJumpCount = 0;
    static int iLandedAnswer = -1;

    static void Descend(int iDepth)
    {
        int iAnswer = 0;

        if (iDepth == 0)
        {
            iAnswer = setjmp_(&recShallow);
        }

        if (iDepth == 0 && iAnswer != 0)
        {
            iLandedAnswer = iAnswer;
            memcpy(iSnapshotCounts, iEpilogueCounts, sizeof(iSnapshotCounts));
        }

        if (iDepth == 4)
        {
            if (iJumpCount == 0)
            {
                iJumpCount++;
                longjmp_(&recShallow, 7);
            }

            return;
        }

        Descend(iDepth + 1);
        iEpilogueCounts[iDepth]++;
    }

    static int iLoopTopPasses = 0;
    static int iLoopTopHandovers = 0;
    static int iLoopTopEpilogueCounts[5];
    static int iLoopTopSnapshotCounts[2][5];
    static int iLoopTopTailFlags[2];

    static void LoopTopHandOverDeep(int iDepth)
    {
        if (iDepth == 4)
        {
            iLoopTopHandovers++;
            DosCooperativeSwitchTo(pHostContext);
            return;
        }

        LoopTopHandOverDeep(iDepth + 1);
        iLoopTopEpilogueCounts[iDepth]++;
    }

    static void LoopTopEntry(void)
    {
        iLoopTopPasses++;
        memcpy(iLoopTopSnapshotCounts[iLoopTopPasses - 1], iLoopTopEpilogueCounts,
               sizeof(iLoopTopEpilogueCounts));

        LoopTopHandOverDeep(0);

        iLoopTopTailFlags[iLoopTopPasses - 1] = 1;
        DosCooperativeSwitchTo(pHostContext);
    }

    static struct sWatcomJumpRecord recTaskPoint;
    static struct sWatcomJumpRecord recYieldPoint;
    static int iHostAnswers[4];
    static int iHostAnswerCount = 0;
    static int iTaskRuns = 0;
    static int iTaskYieldAnswers[4];
    static int iTaskYieldAnswerCount = 0;
    static int iTaskTailFlag = 0;
    static int iTaskBelowYieldJumpFlag = 0;
    static int iSetStackReturnedFlag = 0;
    static int iHostBelowResumeJumpFlag = 0;
    static void* pvTaskStackAtYield = nullptr;
    static struct DosCooperativeContext* pTaskContextAtYield = nullptr;

    static void GameShapeTaskEntry(void)
    {
        iTaskRuns++;
        pTaskContextAtYield = DosCooperativeCurrentContext();
        pvTaskStackAtYield = DosCooperativeCurrentStackPointer();

        int iAnswer = setjmp_(&recYieldPoint);
        if (iTaskYieldAnswerCount < 4)
        {
            iTaskYieldAnswers[iTaskYieldAnswerCount] = iAnswer;
        }
        iTaskYieldAnswerCount++;

        if (iAnswer == 0)
        {
            longjmp_(&recTaskPoint, 1);
            iTaskBelowYieldJumpFlag = 1;
        }

        iTaskTailFlag = 1;
        longjmp_(&recTaskPoint, 2);
    }

    TEST_CLASS(WatcomCooperativeTests)
    {
    public:
        TEST_METHOD(SetjmpAnswersZeroOnTheRecordingPath)
        {
            pHostContext = DosCooperativeHostThread("watcom host");
            memset(&recShallow, 0, sizeof(recShallow));

            void* pvStackBefore = DosCooperativeCurrentStackPointer();
            int iAnswer = setjmp_(&recShallow);

            Assert::AreEqual(0, iAnswer, L"the pass that records answers 0");
            Assert::AreEqual((void*)pHostContext, (void*)recShallow.pOwnerContext,
                              L"the record names the context its recorded point sits on");
            Assert::IsTrue(recShallow.recMachine.Eip != 0, L"the record carries the address it lands on");
            Assert::IsTrue(recShallow.recMachine.Esp != 0, L"the record carries the stack pointer it lands on");

            uintptr_t dwStackBefore = (uintptr_t)pvStackBefore;
            uintptr_t dwRecordedStack = (uintptr_t)recShallow.recMachine.Esp;
            uintptr_t dwDistance = dwStackBefore > dwRecordedStack ? dwStackBefore - dwRecordedStack : dwRecordedStack - dwStackBefore;
            Assert::IsTrue(dwDistance < 4096,
                           L"the recorded stack pointer is the caller's own stack, at the depth the call leaves it");
        }

        TEST_METHOD(SetjmpRecordsItsContextAndAnswersTheCarriedValueAfterTheJump)        {
            pHostContext = DosCooperativeHostThread("watcom host");
            memset(&recShallow, 0, sizeof(recShallow));

            volatile int iPathAboveThePointRan = 0;
            int iAnswer = setjmp_(&recShallow);

            if (iAnswer == 0)
            {
                Assert::AreEqual((void*)pHostContext, (void*)recShallow.pOwnerContext,
                                  L"the record names the context its recorded point sits on");
                iPathAboveThePointRan = 1;
                longjmp_(&recShallow, 42);
            }

            Assert::AreEqual(42, iAnswer, L"the recorded point answers the value the jump carried");
            Assert::AreEqual(1, (int)iPathAboveThePointRan, L"the path above the recorded point ran before the jump");
        }

        TEST_METHOD(LongjmpAnswersTheValueZeroAsOne)
        {
            pHostContext = DosCooperativeHostThread("watcom host");
            memset(&recShallow, 0, sizeof(recShallow));

            int iAnswer = setjmp_(&recShallow);
            if (iAnswer == 0)
            {
                longjmp_(&recShallow, 0);
            }

            Assert::AreEqual(1, iAnswer, L"the jump of the value 0 answers 1");
        }

        TEST_METHOD(LongjmpDropsTheEpiloguesOfTheAbandonedFrames)
        {
            pHostContext = DosCooperativeHostThread("watcom host");

            memset(&recShallow, 0, sizeof(recShallow));
            memset(iEpilogueCounts, 0, sizeof(iEpilogueCounts));
            memset(iSnapshotCounts, 0, sizeof(iSnapshotCounts));
            iJumpCount = 0;
            iLandedAnswer = -1;

            Descend(0);

            Assert::AreEqual(1, iJumpCount, L"the yield site jumped once");
            Assert::AreEqual(7, iLandedAnswer, L"the shallow frame landed with the value the jump carried");

            for (int iDepth = 1; iDepth < 4; iDepth++)
            {
                Assert::AreEqual(0, iSnapshotCounts[iDepth],
                                  L"the frame the jump abandoned ran no epilogue before the landing");
            }

            for (int iDepth = 1; iDepth < 4; iDepth++)
            {
                Assert::AreEqual(1, iEpilogueCounts[iDepth],
                                  L"the run that continued from the recorded point ran its epilogues");
            }

            Assert::AreEqual(1, iEpilogueCounts[0], L"the frame that recorded the point ran its own epilogue");
            Assert::AreEqual(0, iEpilogueCounts[4], L"the yield site ran no epilogue of the jumped path");
        }

        TEST_METHOD(RegisteredStackMapsToItsContextAndRepointsOnARepeatHalf)
        {
            pHostContext = DosCooperativeHostThread("watcom host");
            pTaskContext = DosCooperativeCreateContext(ReportingEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "mapped task");
            Assert::IsNotNull(pTaskContext);

            WatcomCooperativeRegisterStack(ragzMapStackTopA, pTaskContext);
            Assert::AreEqual((void*)pTaskContext, (void*)WatcomCooperativeContextOfStack(ragzMapStackTopA),
                              L"the registered stack name reports the context it was registered with");
            Assert::AreEqual((void*)ragzMapStackTopA, (void*)WatcomCooperativeStackOfContext(pTaskContext),
                              L"the context reports the stack name it was registered with");

            Assert::IsNull(WatcomCooperativeContextOfStack(ragzMapStackTopC));

            WatcomCooperativeRegisterStack(ragzMapStackTopB, pTaskContext);
            Assert::AreEqual((void*)pTaskContext, (void*)WatcomCooperativeContextOfStack(ragzMapStackTopB),
                              L"the new stack name maps to the context");
            Assert::AreEqual((void*)ragzMapStackTopB, (void*)WatcomCooperativeStackOfContext(pTaskContext),
                              L"the context runs on one stack name, the latest registered");
            Assert::IsNull(WatcomCooperativeContextOfStack(ragzMapStackTopA));

            DosCooperativeTerminateContext(pTaskContext);
        }

        TEST_METHOD(SetStackRunsTheTaskOnItsRegisteredStackAndAnswersTheReplacedStack)
        {
            pHostContext = DosCooperativeHostThread("watcom host");
            pContextSeenInEntry = nullptr;
            pvStackSeenInEntry = nullptr;
            iEntryRuns = 0;

            pTaskContext = DosCooperativeCreateContext(ReportingEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "switched task");
            Assert::IsNotNull(pTaskContext);

            WatcomCooperativeRegisterStack(ragzTaskStackTop, pTaskContext);
            WatcomCooperativeRegisterStack(ragzHostStackTop, pHostContext);

            void* pvHostStack = DosCooperativeCurrentStackPointer();
            void* pvReplaced = set_stack(ragzTaskStackTop);

            Assert::AreEqual((void*)ragzHostStackTop, pvReplaced,
                              L"the stack switch answers the stack the calling context runs on");
            Assert::AreEqual(1, iEntryRuns, L"the task ran on the stack the switch named");
            Assert::AreEqual((void*)pTaskContext, (void*)pContextSeenInEntry,
                              L"the task ran on its own cooperative context");
            Assert::IsNotNull(pvStackSeenInEntry);

            uintptr_t dwHostStack = (uintptr_t)pvHostStack;
            uintptr_t dwTaskStack = (uintptr_t)pvStackSeenInEntry;
            uintptr_t dwDistance = dwHostStack > dwTaskStack ? dwHostStack - dwTaskStack : dwTaskStack - dwHostStack;
            Assert::IsTrue(dwDistance >= DOS_COOPERATIVE_MIN_STACK_SIZE,
                           L"the task ran a stack width away from the stack it switched from");
            Assert::AreEqual(1u, DosCooperativeContextRunCount(pTaskContext));

            Assert::AreEqual((void*)pHostContext, (void*)DosCooperativeCurrentContext(),
                              L"the switcher is back on the cpu over its stack switch");

            DosCooperativeTerminateContext(pTaskContext);
        }

        TEST_METHOD(SetStackRunsTheTaskAfreshAndDropsItsParkedFrames)
        {
            pHostContext = DosCooperativeHostThread("watcom host");
            iLoopTopPasses = 0;
            iLoopTopHandovers = 0;
            memset(iLoopTopEpilogueCounts, 0, sizeof(iLoopTopEpilogueCounts));
            memset(iLoopTopSnapshotCounts, 0, sizeof(iLoopTopSnapshotCounts));
            memset(iLoopTopTailFlags, 0, sizeof(iLoopTopTailFlags));

            pTaskContext = DosCooperativeCreateContext(LoopTopEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "loop top task");
            Assert::IsNotNull(pTaskContext);
            WatcomCooperativeRegisterStack(ragzLoopTopTaskStackTop, pTaskContext);
            WatcomCooperativeRegisterStack(ragzLoopTopHostStackTop, pHostContext);

            set_stack(ragzLoopTopTaskStackTop);
            Assert::AreEqual(1, iLoopTopPasses, L"the first stack switch ran the task");

            void* pvReplaced = set_stack(ragzLoopTopTaskStackTop);
            Assert::AreEqual(2, iLoopTopPasses,
                              L"the second stack switch ran the task afresh, where a plain switch continues it where it parked");
            Assert::AreEqual(2, iLoopTopHandovers);
            Assert::AreEqual((void*)ragzLoopTopHostStackTop, pvReplaced,
                              L"the stack switch answers the stack of the context that runs the task");
            Assert::AreEqual(2u, DosCooperativeContextRunCount(pTaskContext));

            for (int iDepth = 0; iDepth < 4; iDepth++)
            {
                Assert::AreEqual(0, iLoopTopSnapshotCounts[1][iDepth],
                                  L"the frames the parked run left above its handover ran no epilogue before the new run started");
                Assert::AreEqual(0, iLoopTopEpilogueCounts[iDepth],
                                  L"the frames the stack switch dropped ran no epilogue at all");
            }

            Assert::AreEqual(0, iLoopTopTailFlags[0], L"the tail of the run the switch dropped never ran");
            Assert::AreEqual(0, iLoopTopTailFlags[1], L"the tail of the new run never ran either, on the handover of its own");

            DosCooperativeTerminateContext(pTaskContext);
        }

        TEST_METHOD(TaskAndHandlerPingPongThroughTheRecordedPointsOfBothStacks)
        {
            pHostContext = DosCooperativeHostThread("watcom handler");

            memset(&recTaskPoint, 0, sizeof(recTaskPoint));
            memset(&recYieldPoint, 0, sizeof(recYieldPoint));
            memset(iHostAnswers, 0, sizeof(iHostAnswers));
            memset(iTaskYieldAnswers, 0, sizeof(iTaskYieldAnswers));
            iHostAnswerCount = 0;
            iTaskRuns = 0;
            iTaskYieldAnswerCount = 0;
            iTaskTailFlag = 0;
            iTaskBelowYieldJumpFlag = 0;
            iSetStackReturnedFlag = 0;
            iHostBelowResumeJumpFlag = 0;
            pvTaskStackAtYield = nullptr;
            pTaskContextAtYield = nullptr;

            pTaskContext = DosCooperativeCreateContext(GameShapeTaskEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "game shape task");
            Assert::IsNotNull(pTaskContext);
            WatcomCooperativeRegisterStack(ragzGameTaskStackTop, pTaskContext);
            WatcomCooperativeRegisterStack(ragzGameHostStackTop, pHostContext);

            int iAnswer = setjmp_(&recTaskPoint);
            if (iHostAnswerCount < 4)
            {
                iHostAnswers[iHostAnswerCount] = iAnswer;
            }
            iHostAnswerCount++;

            if (iAnswer == 0)
            {
                set_stack(ragzGameTaskStackTop);
                iSetStackReturnedFlag = 1;
            }
            else if (iAnswer == 1)
            {
                Assert::AreEqual(1, iTaskRuns, L"the task ran its frame work on its own stack");
                Assert::AreEqual((void*)pTaskContext, (void*)pTaskContextAtYield);
                Assert::IsNotNull(pvTaskStackAtYield);

                longjmp_(&recYieldPoint, 1);
                iHostBelowResumeJumpFlag = 1;
            }

            Assert::AreEqual(3, iHostAnswerCount, L"the handler ran its record three times: recording, and landed on twice");
            Assert::AreEqual(0, iHostAnswers[0], L"the pass that recorded answered 0");
            Assert::AreEqual(1, iHostAnswers[1], L"the task's yield jump landed the handler on its point, answering 1");
            Assert::AreEqual(2, iHostAnswers[2], L"the task's second jump landed the handler on its point, answering 2");
            Assert::AreEqual(0, iSetStackReturnedFlag,
                              L"the handler's stack switch never came back: the task's jump landed on the recorded point");
            Assert::AreEqual(0, iHostBelowResumeJumpFlag,
                              L"the handler's path above its yield jump ran no further");

            Assert::AreEqual(1, iTaskRuns, L"the task's frame work ran once on its own stack");
            Assert::AreEqual(2, iTaskYieldAnswerCount, L"the task's yield record answered on both of its passes");
            Assert::AreEqual(0, iTaskYieldAnswers[0], L"the task's yield pass answered 0");
            Assert::AreEqual(1, iTaskYieldAnswers[1], L"the handler's jump landed the task on its yield point, answering 1");
            Assert::AreEqual(1, iTaskTailFlag, L"the task ran the tail of its frame work on its yield point");
            Assert::AreEqual(0, iTaskBelowYieldJumpFlag, L"the task's path above its yield jump ran no further");

            uintptr_t dwHostStack = (uintptr_t)DosCooperativeCurrentStackPointer();
            uintptr_t dwTaskStack = (uintptr_t)pvTaskStackAtYield;
            uintptr_t dwDistance = dwHostStack > dwTaskStack ? dwHostStack - dwTaskStack : dwTaskStack - dwHostStack;
            Assert::IsTrue(dwDistance >= DOS_COOPERATIVE_MIN_STACK_SIZE,
                           L"the task ran its frame work on a stack of its own");

            DosCooperativeTerminateContext(pTaskContext);
        }
    };
}
