#include "pch.h"
#include "CppUnitTest.h"
#include "DosEmulation.h"

#include <stdlib.h>
#include <string.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    static struct DosCooperativeContext* pHostContext = nullptr;
    static struct DosCooperativeRecord recTaskPoint;
    static struct DosCooperativeRecord recYieldPoint;
    static int iTaskRuns = 0;
    static int iTaskEntryTails = 0;
    static int iTaskWakes = 0;
    static int iTaskAnswer = -1;
    static int iHostAnswer = -1;
    static int iHostEpilogueFlag = 0;
    static int iTaskEpilogueFlag = 0;
    static void* pvTaskStack = nullptr;
    static struct DosCooperativeContext* pContextSeenFromTask = nullptr;

    static void TaskEntry()
    {
        int iAnswer = DosCooperativeCaptureRecord(&recTaskPoint);
        iTaskAnswer = iAnswer;
        pContextSeenFromTask = DosCooperativeCurrentContext();
        pvTaskStack = DosCooperativeCurrentStackPointer();

        if (iAnswer == 0)
        {
            iTaskRuns++;
            DosCooperativeSwitchTo(pHostContext);

            iTaskEpilogueFlag = 1;
            return;
        }

        iTaskWakes++;

        DosCooperativeResumeContext(pHostContext, &recYieldPoint, 2);
    }

    static void CountingEntry()
    {
        iTaskRuns++;
        DosCooperativeSwitchTo(pHostContext);
        iTaskEntryTails++;
    }

    static void RecordingEntry()
    {
        pContextSeenFromTask = DosCooperativeCurrentContext();
        pvTaskStack = DosCooperativeCurrentStackPointer();
        DosCooperativeSwitchTo(pHostContext);
    }

    static struct DosCooperativeRecord recShallow;
    static int iEpilogueCounts[5];
    static int iSnapshotCounts[5];
    static int iJumpCount = 0;
    static int iLandedAnswer = -1;

    static void Descend(int iDepth)
    {
        int iAnswer = 0;

        if (iDepth == 0)
        {
            iAnswer = DosCooperativeCaptureRecord(&recShallow);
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
                DosCooperativeResumeRecord(&recShallow, 7);
            }

            return;
        }

        Descend(iDepth + 1);
        iEpilogueCounts[iDepth]++;
    }

    static struct DosCooperativeContext* pRunRequestHost = nullptr;
    static int iRunRequestPasses = 0;
    static int iRunRequestHandovers = 0;
    static int iRunRequestEpilogueCounts[5];
    static int iRunRequestSnapshotCounts[2][5];
    static int iRunRequestTailFlags[2];

    static void RunRequestHandOverDeep(int iDepth)
    {
        if (iDepth == 4)
        {
            iRunRequestHandovers++;
            DosCooperativeSwitchTo(pRunRequestHost);
            return;
        }

        RunRequestHandOverDeep(iDepth + 1);
        iRunRequestEpilogueCounts[iDepth]++;
    }

    static void RunRequestEntry()
    {
        iRunRequestPasses++;
        memcpy(iRunRequestSnapshotCounts[iRunRequestPasses - 1], iRunRequestEpilogueCounts,
               sizeof(iRunRequestEpilogueCounts));

        RunRequestHandOverDeep(0);

        iRunRequestTailFlags[iRunRequestPasses - 1] = 1;
        DosCooperativeSwitchTo(pRunRequestHost);
    }

    static struct DosCooperativeContext* pGameHandlerContext = nullptr;
    static struct DosCooperativeContext* pGameTaskContext = nullptr;
    static struct DosCooperativeRecord recGameTaskPoint;
    static struct DosCooperativeRecord recGameYieldPoint;
    static int iGameHandlerRuns = 0;
    static int iGameHandlerAnswers[8];
    static int iGameHandlerAnswerCount = 0;
    static int iGameTaskRuns = 0;
    static int iGamePlaybackPasses = 0;
    static int iGameYields = 0;
    static int iGameHandlerRunContextReturnedFlag = 0;
    static int iGameTaskBelowJumpFlag = 0;
    static int iGameFramePendingFlag = 0;
    static int iGameYieldPendingFlag = 0;

    static void GameShapeReset()
    {
        iGameHandlerRuns = 0;
        memset(iGameHandlerAnswers, 0, sizeof(iGameHandlerAnswers));
        iGameHandlerAnswerCount = 0;
        iGameTaskRuns = 0;
        iGamePlaybackPasses = 0;
        iGameYields = 0;
        iGameHandlerRunContextReturnedFlag = 0;
        iGameTaskBelowJumpFlag = 0;
        iGameFramePendingFlag = 0;
        iGameYieldPendingFlag = 0;
        memset(&recGameTaskPoint, 0, sizeof(recGameTaskPoint));
        memset(&recGameYieldPoint, 0, sizeof(recGameYieldPoint));
    }

    static void GameShapeHandlerEntry()
    {
        iGameHandlerRuns++;

        if ((iGameHandlerRuns % 2) == 0)
        {
            iGameFramePendingFlag++;
            return;
        }

        int iAnswer = DosCooperativeCaptureRecord(&recGameTaskPoint);
        if (iGameHandlerAnswerCount < 8)
        {
            iGameHandlerAnswers[iGameHandlerAnswerCount] = iAnswer;
        }
        iGameHandlerAnswerCount++;

        if (iAnswer != 0)
        {
            iGameFramePendingFlag = 0;
            return;
        }

        if (iGameYieldPendingFlag != 0)
        {
            iGameYieldPendingFlag = 0;
            DosCooperativeResumeContext(pGameTaskContext, &recGameYieldPoint, 1);
            return;
        }

        DosCooperativeRunContext(pGameTaskContext);

        iGameHandlerRunContextReturnedFlag = 1;
    }

    static void GameShapeTaskEntry()
    {
        iGameTaskRuns++;

        for (int iPass = 0; iPass < 2; iPass++)
        {
            int iAnswer = DosCooperativeCaptureRecord(&recGameYieldPoint);

            if (iAnswer == 0 && iGameFramePendingFlag != 0)
            {
                iGameYieldPendingFlag = 1;
                iGameYields++;

                DosCooperativeResumeContext(pGameHandlerContext, &recGameTaskPoint, 1);
            }

            iGamePlaybackPasses++;
        }

        DosCooperativeResumeContext(pGameHandlerContext, &recGameTaskPoint, 2);

        iGameTaskBelowJumpFlag = 1;
        DosCooperativeSwitchTo(pHostContext);
    }

    static struct DosCooperativeRecord recMainLinePoint;
    static int iMainLineLoopTopAnswer = -1;
    static int iMainLineSafePoints = 0;
    static int iMainLinePasses = 0;

    static void LoopTopJumpEntry()
    {
        DosCooperativeResumeContext(pHostContext, &recMainLinePoint, 7);
    }

    static int iHandlerRuns = 0;
    static int iRaisingHandlerRuns = 0;
    static int iSecondHandlerRuns = 0;
    static int iNestedServiceHandlerRuns = 0;

    static void CountingHandler()
    {
        iHandlerRuns++;
    }

    static void RaisingHandler()
    {
        iRaisingHandlerRuns++;

        if (iRaisingHandlerRuns == 1)
        {
            Dos_RaiseInterrupt(0x09);
        }
    }

    static void SecondHandler()
    {
        iSecondHandlerRuns++;
    }

    static void ServicingHandler()
    {
        iNestedServiceHandlerRuns++;

        if (iNestedServiceHandlerRuns == 1)
        {
            Dos_RaiseInterrupt(0x0B);
            Dos_ServicePendingInterrupts();
        }
    }

    TEST_CLASS(DosCooperativeTests)
    {
    public:

        TEST_METHOD(HostThreadIsTheCurrentContextOfItsThread)
        {
            struct DosCooperativeContext* pFirst = DosCooperativeHostThread("cooperative host");
            struct DosCooperativeContext* pSecond = DosCooperativeHostThread("cooperative host again");

            Assert::IsNotNull(pFirst);
            Assert::AreEqual((void*)pFirst, (void*)pSecond, L"a thread hosts one cooperative run");
            Assert::AreEqual(1, DosCooperativeIsHosted());
            Assert::AreEqual((void*)pFirst, (void*)DosCooperativeCurrentContext());
            Assert::IsTrue(DosCooperativeContextName(pFirst)[0] != 0, L"the host context carries a name");
        }

        TEST_METHOD(CreatedContextReportsItsNameAndNoRuns)
        {
            DosCooperativeHostThread("cooperative host");
            struct DosCooperativeContext* pContext = DosCooperativeCreateContext(CountingEntry, 1, "narrow stack task");

            Assert::IsNotNull(pContext);
            Assert::IsTrue(strcmp(DosCooperativeContextName(pContext), "narrow stack task") == 0,
                           L"the context reports the name it was made with");
            Assert::AreEqual(0u, DosCooperativeContextRunCount(pContext));

            DosCooperativeTerminateContext(pContext);
        }

        TEST_METHOD(SwitchHandsTheCpuToTheContextWhereItParked)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");
            iTaskRuns = 0;
            iTaskEntryTails = 0;

            struct DosCooperativeContext* pContext = DosCooperativeCreateContext(CountingEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "counting task");
            Assert::IsNotNull(pContext);

            for (int iRound = 0; iRound < 4; iRound++)
            {
                DosCooperativeSwitchTo(pContext);
                Assert::AreEqual((void*)pHostContext, (void*)DosCooperativeCurrentContext(),
                                  L"the switcher is back on the cpu inside its own switch");
            }

            Assert::AreEqual(2, iTaskRuns, L"the entry ran once per pass of the context's loop");
            Assert::AreEqual(2, iTaskEntryTails, L"each entry came back over the handover it parked on");
            Assert::AreEqual(4u, DosCooperativeContextRunCount(pContext),
                             L"every switch into the context counts as a run of it");

            DosCooperativeTerminateContext(pContext);
        }

        TEST_METHOD(ContextRunsOnAStackOfItsOwn)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");
            pvTaskStack = nullptr;
            pContextSeenFromTask = nullptr;

            struct DosCooperativeContext* pContext = DosCooperativeCreateContext(RecordingEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "recording task");
            Assert::IsNotNull(pContext);

            void* pvHostStack = DosCooperativeCurrentStackPointer();
            DosCooperativeSwitchTo(pContext);

            Assert::AreEqual((void*)pContext, (void*)pContextSeenFromTask,
                              L"the context reports itself as the one running on the cpu");
            Assert::IsNotNull(pvTaskStack);

            uintptr_t dwHostStack = (uintptr_t)pvHostStack;
            uintptr_t dwTaskStack = (uintptr_t)pvTaskStack;
            uintptr_t dwDistance = dwHostStack > dwTaskStack ? dwHostStack - dwTaskStack : dwTaskStack - dwHostStack;
            Assert::IsTrue(dwDistance >= DOS_COOPERATIVE_MIN_STACK_SIZE,
                           L"the context runs on a stack of its own, a stack width away");

            DosCooperativeTerminateContext(pContext);
        }

        TEST_METHOD(RunContextRunsTheEntryAfreshAndDropsTheParkedFrames)
        {
            pRunRequestHost = DosCooperativeHostThread("cooperative host");

            iRunRequestPasses = 0;
            iRunRequestHandovers = 0;
            memset(iRunRequestEpilogueCounts, 0, sizeof(iRunRequestEpilogueCounts));
            memset(iRunRequestSnapshotCounts, 0, sizeof(iRunRequestSnapshotCounts));
            memset(iRunRequestTailFlags, 0, sizeof(iRunRequestTailFlags));

            struct DosCooperativeContext* pContext = DosCooperativeCreateContext(RunRequestEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "run request task");
            Assert::IsNotNull(pContext);

            DosCooperativeRunContext(pContext);
            Assert::AreEqual(1, iRunRequestPasses, L"the first run request ran the entry");
            Assert::AreEqual(1, iRunRequestHandovers);

            DosCooperativeRunContext(pContext);
            Assert::AreEqual(2, iRunRequestPasses, L"the second run request ran the entry afresh, where a plain switch continues it where it parked");
            Assert::AreEqual(2, iRunRequestHandovers);
            Assert::AreEqual(2u, DosCooperativeContextRunCount(pContext));

            for (int iDepth = 0; iDepth < 4; iDepth++)
            {
                Assert::AreEqual(0, iRunRequestSnapshotCounts[1][iDepth],
                                  L"the frames the parked run left above its handover ran no epilogue before the new run started");
                Assert::AreEqual(0, iRunRequestEpilogueCounts[iDepth],
                                  L"the frames the run request dropped ran no epilogue at all");
            }

            Assert::AreEqual(0, iRunRequestTailFlags[0], L"the entry tail of the run the request dropped never ran");
            Assert::AreEqual(0, iRunRequestTailFlags[1], L"the entry tail of the new run never ran either, on the handover of its own");

            DosCooperativeTerminateContext(pContext);
        }

        TEST_METHOD(ResumeOfTheOwnRecordAnswersTheCarriedValue)
        {
            DosCooperativeHostThread("cooperative host");

            struct DosCooperativeRecord recTest;
            memset(&recTest, 0, sizeof(recTest));

            volatile int iPathAboveThePointRan = 0;
            int iAnswer = DosCooperativeCaptureRecord(&recTest);

            if (iAnswer == 0)
            {
                iPathAboveThePointRan = 1;
                DosCooperativeResumeRecord(&recTest, 42);
            }

            Assert::AreEqual(42, iAnswer, L"the recorded point answers the value the jump carried");
            Assert::AreEqual(1, (int)iPathAboveThePointRan, L"the path above the recorded point ran before the jump");
        }

        TEST_METHOD(ResumeDropsTheEpiloguesOfTheAbandonedFrames)
        {
            DosCooperativeHostThread("cooperative host");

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

        TEST_METHOD(CrossContextJumpRunsTheTaskOnItsOwnStackAndReturnsToTheYieldPoint)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");

            memset(&recTaskPoint, 0, sizeof(recTaskPoint));
            memset(&recYieldPoint, 0, sizeof(recYieldPoint));
            iTaskRuns = 0;
            iTaskWakes = 0;
            iTaskAnswer = -1;
            iHostAnswer = -1;
            iHostEpilogueFlag = 0;
            iTaskEpilogueFlag = 0;

            struct DosCooperativeContext* pContext = DosCooperativeCreateContext(TaskEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "ping-pong task");
            Assert::IsNotNull(pContext);

            int iAnswer = DosCooperativeCaptureRecord(&recYieldPoint);
            iHostAnswer = iAnswer;

            if (iAnswer == 0)
            {
                DosCooperativeSwitchTo(pContext);

                Assert::AreEqual(1, iTaskRuns, L"the task ran its frame work on its own stack");
                Assert::AreEqual((void*)pContext, (void*)pContextSeenFromTask);

                DosCooperativeResumeContext(pContext, &recTaskPoint, 1);

                iHostEpilogueFlag = 1;
            }

            Assert::AreEqual(2, iHostAnswer, L"the yielder's recorded point answers the value the task carried");
            Assert::AreEqual(1, iTaskAnswer, L"the task's recorded point answers the value the yielder carried");
            Assert::AreEqual(1, iTaskWakes, L"the task woke on its recorded point");
            Assert::AreEqual(0, iHostEpilogueFlag, L"the yielder's path above its recorded point ran no further");
            Assert::AreEqual(0, iTaskEpilogueFlag, L"the task's path above its recorded point ran no further");

            DosCooperativeTerminateContext(pContext);
        }

        TEST_METHOD(InstalledHandlerRunsOncePerPendingTick)
        {
            DosCooperativeHostThread("cooperative host");
            iHandlerRuns = 0;

            Dos_SetInterruptContext(0x08, CountingHandler, DOS_COOPERATIVE_MIN_STACK_SIZE);

            struct DosCooperativeContext* pHandlerContext = Dos_GetInterruptContext(0x08);
            Assert::IsNotNull(pHandlerContext);

            Dos_RaiseInterrupt(0x08);
            Dos_RaiseInterrupt(0x08);
            Dos_RaiseInterrupt(0x08);
            Assert::AreEqual(3u, Dos_GetPendingInterruptTicks(0x08));

            Dos_ServicePendingInterrupts();

            Assert::AreEqual(3, iHandlerRuns, L"the handler ran once per tick of its line");
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x08));
            Assert::AreEqual(3u, DosCooperativeContextRunCount(pHandlerContext));

            int dwOffset = 0;
            unsigned short wSegment = 0;
            Dos_GetInterruptVector(0x08, &dwOffset, &wSegment);
            Assert::AreEqual((int)(uintptr_t)(void*)CountingHandler, dwOffset,
                              L"the vector reports the handler the install call put on it");
            Assert::AreEqual((unsigned short)0x2B, wSegment, L"the vector reports the flat model selector");

            Assert::AreEqual((void*)pHandlerContext, (void*)Dos_ClearInterruptContext(0x08));
            Assert::IsNull(Dos_GetInterruptContext(0x08));
            Dos_GetInterruptVector(0x08, &dwOffset, &wSegment);
            Assert::AreEqual(0, dwOffset, L"a cleared line reports no handler");
            DosCooperativeTerminateContext(pHandlerContext);
        }

        TEST_METHOD(HandlerRunAnswersItsOwnTickAfterIt)
        {
            DosCooperativeHostThread("cooperative host");
            iRaisingHandlerRuns = 0;

            Dos_SetInterruptContext(0x09, RaisingHandler, DOS_COOPERATIVE_MIN_STACK_SIZE);
            Dos_RaiseInterrupt(0x09);

            Dos_ServicePendingInterrupts();

            Assert::AreEqual(2, iRaisingHandlerRuns, L"the handler answered the tick its own run raised");
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x09));

            DosCooperativeContext* pHandlerContext = Dos_ClearInterruptContext(0x09);
            Assert::IsNotNull(pHandlerContext);
            DosCooperativeTerminateContext(pHandlerContext);
        }

        TEST_METHOD(HandlerRunServicesNoNestedHandlers)
        {
            DosCooperativeHostThread("cooperative host");
            iNestedServiceHandlerRuns = 0;
            iSecondHandlerRuns = 0;

            Dos_SetInterruptContext(0x0A, ServicingHandler, DOS_COOPERATIVE_MIN_STACK_SIZE);
            Dos_SetInterruptContext(0x0B, SecondHandler, DOS_COOPERATIVE_MIN_STACK_SIZE);

            Dos_RaiseInterrupt(0x0A);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(1, iNestedServiceHandlerRuns, L"the handler ran once, and its own service call ran no handler");
            Assert::AreEqual(1, iSecondHandlerRuns, L"the line the handler raised went to the servicing run that was already running");
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x0A));
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x0B));

            DosCooperativeTerminateContext(Dos_ClearInterruptContext(0x0A));
            DosCooperativeTerminateContext(Dos_ClearInterruptContext(0x0B));
        }

        TEST_METHOD(InterruptTickerRaisesItsLineAndStopsWhenStopped)
        {
            DosCooperativeHostThread("cooperative host");
            iHandlerRuns = 0;

            Dos_SetInterruptContext(0x0C, CountingHandler, DOS_COOPERATIVE_MIN_STACK_SIZE);

            Assert::AreEqual(1, Dos_StartInterruptTicker(0x0C, 1000), L"the host timer took the line");
            Assert::AreEqual(1, Dos_IsInterruptTickerRunning(0x0C));

            Sleep(200);

            Dos_ServicePendingInterrupts();
            const unsigned int uiTicks = static_cast<unsigned int>(iHandlerRuns);
            Assert::IsTrue(uiTicks >= 50u, L"the ticker raised its line at the rate it was started at");
            Assert::IsTrue(uiTicks <= 400u, L"the ticker raised no more than the rate it was started at over the window");

            Dos_StopInterruptTicker(0x0C);
            Assert::AreEqual(0, Dos_IsInterruptTickerRunning(0x0C));
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x0C));

            Sleep(200);
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x0C),
                             L"a stopped ticker raises no tick of its line");

            DosCooperativeTerminateContext(Dos_ClearInterruptContext(0x0C));
        }

        TEST_METHOD(InterruptTickerStartRetunesALineThatRunsOne)
        {
            DosCooperativeHostThread("cooperative host");

            Assert::AreEqual(1, Dos_StartInterruptTicker(0x0D, 1000));
            Assert::AreEqual(1, Dos_StartInterruptTicker(0x0D, 100), L"the line was retuned");
            Assert::AreEqual(1, Dos_IsInterruptTickerRunning(0x0D));

            Sleep(150);
            const unsigned int uiTicks = Dos_GetPendingInterruptTicks(0x0D);

            Assert::IsTrue(uiTicks >= 3u, L"the retuned line ticks at its new rate");
            Assert::IsTrue(uiTicks <= 60u, L"the retuned line runs the new rate, not the rate it was retuned from");

            Dos_StopInterruptTicker(0x0D);
            Assert::AreEqual(0, Dos_IsInterruptTickerRunning(0x0D));
        }

        TEST_METHOD(GameShapeHandlerRunsTheTaskAndEndsOnTheContextThatServicedItsLine)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");
            GameShapeReset();

            Dos_SetInterruptContext(0x12, GameShapeHandlerEntry, DOS_COOPERATIVE_MIN_STACK_SIZE);
            pGameHandlerContext = Dos_GetInterruptContext(0x12);
            Assert::IsNotNull(pGameHandlerContext);

            pGameTaskContext = DosCooperativeCreateContext(GameShapeTaskEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "game task");
            Assert::IsNotNull(pGameTaskContext);

            Dos_RaiseInterrupt(0x12);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(1, iGameHandlerRuns);
            Assert::AreEqual(1, iGameTaskRuns);
            Assert::AreEqual(2, iGamePlaybackPasses, L"the task ran its playback loop on its own stack");
            Assert::AreEqual(0, iGameYields, L"a playback loop with no frame pending yields to no one");
            Assert::AreEqual(2, iGameHandlerAnswerCount);
            Assert::AreEqual(0, iGameHandlerAnswers[0], L"the handler's frame run records its point and answers zero");
            Assert::AreEqual(2, iGameHandlerAnswers[1], L"the task's frame work lands the handler on its recorded point");
            Assert::AreEqual(0, iGameHandlerRunContextReturnedFlag,
                             L"the handler ends its run on the task's jump, not over its run request");
            Assert::AreEqual(0, iGameFramePendingFlag, L"the task's frame work ends the frame");
            Assert::IsTrue(pHostContext == DosCooperativeCurrentContext(), L"the handler ends its run on the servicing context");
            Assert::AreEqual(0u, Dos_GetPendingInterruptTicks(0x12));

            Dos_RaiseInterrupt(0x12);
            Dos_RaiseInterrupt(0x12);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(3, iGameHandlerRuns);
            Assert::AreEqual(2, iGameTaskRuns, L"the frame tick runs the task afresh from its loop top");
            Assert::AreEqual(2, iGamePlaybackPasses, L"the yield parks the playback loop inside the pass that yielded");
            Assert::AreEqual(1, iGameYields, L"the playback loop yields the frame the idle tick raised");
            Assert::AreEqual(1, iGameYieldPendingFlag, L"the yield leaves the task parked at its recorded point");
            Assert::AreEqual(4, iGameHandlerAnswerCount);
            Assert::AreEqual(0, iGameHandlerAnswers[2], L"the second frame run records its point afresh, not as a resume");
            Assert::AreEqual(1, iGameHandlerAnswers[3], L"the yield lands the handler on its point with the yield answer");
            Assert::AreEqual(0, iGameHandlerRunContextReturnedFlag);
            Assert::AreEqual(0, iGameFramePendingFlag);
            Assert::IsTrue(pHostContext == DosCooperativeCurrentContext());

            DosCooperativeTerminateContext(pGameTaskContext);
            DosCooperativeTerminateContext(Dos_ClearInterruptContext(0x12));
        }

        TEST_METHOD(GameShapeYieldParksTheTaskAndTheTickThatArrivesEndsIt)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");
            GameShapeReset();

            Dos_SetInterruptContext(0x13, GameShapeHandlerEntry, DOS_COOPERATIVE_MIN_STACK_SIZE);
            pGameHandlerContext = Dos_GetInterruptContext(0x13);
            pGameTaskContext = DosCooperativeCreateContext(GameShapeTaskEntry, DOS_COOPERATIVE_MIN_STACK_SIZE, "game task");
            Assert::IsNotNull(pGameHandlerContext);
            Assert::IsNotNull(pGameTaskContext);

            Dos_RaiseInterrupt(0x13);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(1, iGameHandlerRuns);
            Assert::AreEqual(1, iGameTaskRuns);
            Assert::AreEqual(2, iGameHandlerAnswerCount);

            Dos_RaiseInterrupt(0x13);
            Dos_ServicePendingInterrupts();
            Assert::AreEqual(2, iGameHandlerRuns, L"the idle tick raises the frame and takes none");
            Assert::AreEqual(1, iGameFramePendingFlag);

            Dos_RaiseInterrupt(0x13);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(3, iGameHandlerRuns);
            Assert::AreEqual(2, iGameTaskRuns);
            Assert::AreEqual(1, iGameYields);
            Assert::AreEqual(1, iGameYieldPendingFlag, L"the yield leaves the task parked at its recorded point");
            Assert::AreEqual(4, iGameHandlerAnswerCount);
            Assert::AreEqual(0, iGameHandlerAnswers[2]);
            Assert::AreEqual(1, iGameHandlerAnswers[3], L"the yield lands the handler on its parked point");
            Assert::AreEqual(0, iGameFramePendingFlag, L"the handler that the yield landed on ends the frame");
            Assert::IsTrue(pHostContext == DosCooperativeCurrentContext(),
                           L"the handler the yield landed on ends its run on the servicing context");

            Dos_RaiseInterrupt(0x13);
            Dos_RaiseInterrupt(0x13);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(5, iGameHandlerRuns);
            Assert::AreEqual(6, iGameHandlerAnswerCount);
            Assert::AreEqual(0, iGameHandlerAnswers[4], L"the handler that ends a pending yield records its point before it ends it");
            Assert::AreEqual(1, iGameHandlerAnswers[5], L"the handler resumes the yield point the task recorded");
            Assert::AreEqual(2, iGameTaskRuns, L"the handler that ends a pending yield runs no frame work");
            Assert::AreEqual(3, iGamePlaybackPasses, L"the resumed playback loop runs its next pass on the task's stack");
            Assert::AreEqual(2, iGameYields, L"the resumed playback loop yields the frame the idle tick raised");
            Assert::AreEqual(1, iGameYieldPendingFlag);
            Assert::AreEqual(0, iGameFramePendingFlag);

            Dos_RaiseInterrupt(0x13);
            Dos_RaiseInterrupt(0x13);
            Dos_ServicePendingInterrupts();

            Assert::AreEqual(7, iGameHandlerRuns);
            Assert::AreEqual(8, iGameHandlerAnswerCount);
            Assert::AreEqual(0, iGameHandlerAnswers[6]);
            Assert::AreEqual(2, iGameHandlerAnswers[7], L"the frame work lands the handler on its parked point");
            Assert::AreEqual(4, iGamePlaybackPasses, L"the playback loop ran all its passes on the task's stack");
            Assert::AreEqual(0, iGameTaskBelowJumpFlag, L"the frame work never comes back over its jump");
            Assert::AreEqual(0, iGameFramePendingFlag);
            Assert::IsTrue(pHostContext == DosCooperativeCurrentContext());

            DosCooperativeTerminateContext(pGameTaskContext);
            DosCooperativeTerminateContext(Dos_ClearInterruptContext(0x13));
        }

        TEST_METHOD(MainLineLoopTopIsThePointAResumeOfTheMainLineLandsOn)
        {
            pHostContext = DosCooperativeHostThread("cooperative host");
            iMainLineLoopTopAnswer = -1;
            iMainLineSafePoints = 0;
            iMainLinePasses = 0;
            memset(&recMainLinePoint, 0, sizeof(recMainLinePoint));

            DosCooperativeContext* pJumperContext = DosCooperativeCreateContext(LoopTopJumpEntry,
                                                                                DOS_COOPERATIVE_MIN_STACK_SIZE, "loop top jumper");
            Assert::IsNotNull(pJumperContext);

            for (int iPass = 0; iPass < 2; iPass++)
            {
                DosCooperativeSetLoopTop(pHostContext);
                iMainLineSafePoints++;

                int iAnswer = DosCooperativeCaptureRecord(&recMainLinePoint);

                if (iAnswer == 0)
                {
                    DosCooperativeSwitchTo(pJumperContext);
                }

                iMainLineLoopTopAnswer = iAnswer;
                iMainLinePasses++;
            }

            Assert::AreEqual(2, iMainLineSafePoints);
            Assert::AreEqual(7, iMainLineLoopTopAnswer, L"the resume lands the main line on the point it recorded");
            Assert::AreEqual(2, iMainLinePasses, L"the main line runs on from the point the resume landed it on");
            Assert::AreEqual(2u, DosCooperativeContextRunCount(pJumperContext),
                             L"the jumper ran afresh from its own loop top after its jump");

            DosCooperativeTerminateContext(pJumperContext);
        }
    };
}
