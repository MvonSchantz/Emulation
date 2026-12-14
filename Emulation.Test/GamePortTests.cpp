#include "pch.h"
#include "CppUnitTest.h"
#include "GamePortEmulation.h"

#include <cstring>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    TEST_CLASS(GamePortTests)
    {
    public:

        static constexpr int TEST_AXIS_LOOP_SEED = 6144;

        static constexpr int X_AXIS_INDEX = 0;
        static constexpr int Y_AXIS_INDEX = 1;
        static constexpr int FIRST_BUTTON_INDEX = 0;

        GamePortEmulator* mpEmulator = nullptr;

        TEST_METHOD_INITIALIZE(BuildTheTestsOwnGameport)
        {
            mpEmulator = new GamePortEmulator();
        }

        TEST_METHOD_CLEANUP(DestroyTheTestsOwnGameport)
        {
            if (mpEmulator != nullptr)
            {
                delete mpEmulator;
                mpEmulator = nullptr;
            }
        }

        void OpenGameportWithTestSeed(int* piAxisLoopSeed)
        {
            GamePortStateBlock recBlock;

            Assert::IsTrue(mpEmulator->AddReference() > 0);

            recBlock.pAxisLoopSeed = piAxisLoopSeed;
            Assert::IsTrue(mpEmulator->Attach(&recBlock) != 0);

            Assert::AreEqual(TEST_AXIS_LOOP_SEED, mpEmulator->GetAxisLoopSeed());

            Assert::AreEqual(0, mpEmulator->UseDeviceReadings(0));
        }

        void CloseGameport()
        {
            mpEmulator->ReleaseReference();
            Assert::AreEqual(0, mpEmulator->GetReferenceCount(),
                             L"The test's last reference must close its own gameport.");
        }

        TEST_METHOD(Pump_Publishes_Nothing_WhenTheDeviceReadingsAreOff)
        {
            int iAxisLoopSeed = TEST_AXIS_LOOP_SEED;

            OpenGameportWithTestSeed(&iAxisLoopSeed);

            mpEmulator->InjectAxisPosition(X_AXIS_INDEX, GAMEPORT_AXIS_POSITION_POSITIVE_END);
            mpEmulator->InjectAxisPosition(Y_AXIS_INDEX, GAMEPORT_AXIS_POSITION_NEGATIVE_END);
            mpEmulator->InjectButtonState(FIRST_BUTTON_INDEX, 1);

            mpEmulator->Pump();

            Assert::AreEqual(GAMEPORT_AXIS_POSITION_POSITIVE_END, mpEmulator->GetAxisPosition(X_AXIS_INDEX));
            Assert::AreEqual(GAMEPORT_AXIS_POSITION_NEGATIVE_END, mpEmulator->GetAxisPosition(Y_AXIS_INDEX));
            Assert::AreEqual(1, mpEmulator->GetButtonState(FIRST_BUTTON_INDEX));

            mpEmulator->TriggerAxisTimers();

            Assert::AreEqual(TEST_AXIS_LOOP_SEED, mpEmulator->GetAxisTimerCount(X_AXIS_INDEX));
            Assert::AreEqual(0, mpEmulator->GetAxisTimerCount(Y_AXIS_INDEX));

            CloseGameport();
        }

        TEST_METHOD(GameportReportsNeutralHardware_WithNoSourcePublishing)
        {
            int iAxisLoopSeed = TEST_AXIS_LOOP_SEED;

            OpenGameportWithTestSeed(&iAxisLoopSeed);

            mpEmulator->Pump();
            mpEmulator->TriggerAxisTimers();

            for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
            {
                Assert::AreEqual(GAMEPORT_AXIS_POSITION_CENTER, mpEmulator->GetAxisPosition(iAxisIndex));
                Assert::AreEqual(TEST_AXIS_LOOP_SEED / 2, mpEmulator->GetAxisTimerCount(iAxisIndex));
            }

            Assert::AreEqual(0, mpEmulator->GetButtonState(FIRST_BUTTON_INDEX));
            Assert::AreEqual(0, mpEmulator->GetButtonState(GAMEPORT_BUTTON_COUNT - 1));

            unsigned char bStatus = mpEmulator->ReadStatusPort();

            Assert::AreEqual(0x0F, bStatus & 0x0F);
            Assert::AreEqual(0xF0, bStatus & 0xF0);

            Assert::AreEqual(TEST_AXIS_LOOP_SEED / 2 - 1, mpEmulator->GetAxisTimerCount(X_AXIS_INDEX));

            CloseGameport();
        }

        TEST_METHOD(ApplyGamepadState_PublishesTheBoardAxesAndTriggerButtonsThePadReports)
        {
            int iAxisLoopSeed = TEST_AXIS_LOOP_SEED;

            OpenGameportWithTestSeed(&iAxisLoopSeed);

            GameInputGamepadReading recPadState;

            recPadState.LeftThumbstickX = GAMEPORT_AXIS_POSITION_NEGATIVE_END;
            recPadState.LeftThumbstickY = GAMEPORT_AXIS_POSITION_POSITIVE_END;
            recPadState.RightThumbstickX = 0.5f;
            recPadState.RightThumbstickY = GAMEPORT_AXIS_POSITION_CENTER;
            recPadState.LeftTrigger = 0.0f;
            recPadState.RightTrigger = 1.0f;
            recPadState.Buttons = GAMEPORT_PAD_BUTTON_A | GAMEPORT_PAD_BUTTON_X;

            mpEmulator->ApplyGamepadState(&recPadState);

            Assert::AreEqual(GAMEPORT_AXIS_POSITION_NEGATIVE_END, mpEmulator->GetAxisPosition(X_AXIS_INDEX));
            Assert::AreEqual(GAMEPORT_AXIS_POSITION_NEGATIVE_END, mpEmulator->GetAxisPosition(Y_AXIS_INDEX));

            float flExpectedRightX = (0.5f - GAMEPORT_GAMEPAD_DEAD_ZONE) / (1.0f - GAMEPORT_GAMEPAD_DEAD_ZONE);

            Assert::AreEqual(flExpectedRightX, mpEmulator->GetAxisPosition(2));
            Assert::AreEqual(GAMEPORT_AXIS_POSITION_CENTER, mpEmulator->GetAxisPosition(3));

            Assert::AreEqual(1, mpEmulator->GetButtonState(0));
            Assert::AreEqual(0, mpEmulator->GetButtonState(1));
            Assert::AreEqual(1, mpEmulator->GetButtonState(2));
            Assert::AreEqual(0, mpEmulator->GetButtonState(3));

            mpEmulator->TriggerAxisTimers();

            Assert::AreEqual(0, mpEmulator->GetAxisTimerCount(Y_AXIS_INDEX));

            CloseGameport();
        }

        TEST_METHOD(ApplyGamepadState_PublishesTheRestRegionAsTheCenterOfTheAxis)
        {
            int iAxisLoopSeed = TEST_AXIS_LOOP_SEED;

            OpenGameportWithTestSeed(&iAxisLoopSeed);

            GameInputGamepadReading recPadState;

            recPadState.LeftThumbstickX = -0.018f;
            recPadState.LeftThumbstickY = -0.064f;
            recPadState.RightThumbstickX = -0.022f;
            recPadState.RightThumbstickY = -0.064f;
            recPadState.LeftTrigger = 0.0f;
            recPadState.RightTrigger = 0.0f;
            recPadState.Buttons = 0;

            mpEmulator->ApplyGamepadState(&recPadState);

            for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
            {
                Assert::AreEqual(GAMEPORT_AXIS_POSITION_CENTER, mpEmulator->GetAxisPosition(iAxisIndex));
            }

            recPadState.LeftThumbstickX = 0.5f;
            recPadState.LeftThumbstickY = GAMEPORT_AXIS_POSITION_CENTER;

            mpEmulator->ApplyGamepadState(&recPadState);

            float flExpectedHalf = (0.5f - GAMEPORT_GAMEPAD_DEAD_ZONE) / (1.0f - GAMEPORT_GAMEPAD_DEAD_ZONE);

            Assert::AreEqual(flExpectedHalf, mpEmulator->GetAxisPosition(X_AXIS_INDEX));

            mpEmulator->TriggerAxisTimers();

            int iHalfCount = mpEmulator->GetAxisTimerCount(X_AXIS_INDEX);

            Assert::IsTrue(iHalfCount > TEST_AXIS_LOOP_SEED / 2);
            Assert::IsTrue(iHalfCount < TEST_AXIS_LOOP_SEED);

            recPadState.LeftThumbstickX = GAMEPORT_AXIS_POSITION_POSITIVE_END;

            mpEmulator->ApplyGamepadState(&recPadState);
            mpEmulator->TriggerAxisTimers();

            Assert::AreEqual(GAMEPORT_AXIS_POSITION_POSITIVE_END, mpEmulator->GetAxisPosition(X_AXIS_INDEX));
            Assert::AreEqual(TEST_AXIS_LOOP_SEED, mpEmulator->GetAxisTimerCount(X_AXIS_INDEX));

            CloseGameport();
        }
    };

    TEST_CLASS(GamePortSharedPortTests)
    {
    public:

        static constexpr int SHARED_TEST_AXIS_LOOP_SEED = 4096;
        static constexpr int SHARED_X_AXIS_INDEX = 0;
        static constexpr int SHARED_FIRST_BUTTON_INDEX = 0;

        TEST_METHOD(SharedPortInitializeAndShutdownBracketTheSharedReferenceCount)
        {
            int iReferencesBefore = GamePort_GetReferenceCount();
            int iAxisLoopSeed = SHARED_TEST_AXIS_LOOP_SEED;
            GamePortStateBlock recBlock;

            Assert::IsTrue(GamePort_Initialize() > 0);
            Assert::AreEqual(iReferencesBefore + 1, GamePort_GetReferenceCount(),
                             L"Opening the shared port adds the test's reference to the shared count.");

            recBlock.pAxisLoopSeed = &iAxisLoopSeed;
            Assert::IsTrue(GamePort_Attach(&recBlock) != 0);
            Assert::AreEqual(SHARED_TEST_AXIS_LOOP_SEED, GamePort_GetAxisLoopSeed());

            GamePort_Shutdown();

            Assert::AreEqual(iReferencesBefore, GamePort_GetReferenceCount(),
                             L"The test's last reference takes it off the shared count.");
            Assert::IsTrue(GamePort_GetAxisLoopSeed() > 0,
                           L"Closing the shared port detaches the test's seed and leaves the layer's own.");
        }

        TEST_METHOD(SharedPortAnswersTheStatesPublishedThroughTheCSurface)
        {
            Assert::IsTrue(GamePort_Initialize() > 0);

            Assert::AreEqual(0, GamePort_UseDeviceReadings(0));

            GamePort_InjectAxisPosition(SHARED_X_AXIS_INDEX, GAMEPORT_AXIS_POSITION_POSITIVE_END);
            GamePort_InjectButtonState(SHARED_FIRST_BUTTON_INDEX, 1);
            GamePort_Pump();

            Assert::AreEqual(GAMEPORT_AXIS_POSITION_POSITIVE_END, GamePort_GetAxisPosition(SHARED_X_AXIS_INDEX));
            Assert::AreEqual(1, GamePort_GetButtonState(SHARED_FIRST_BUTTON_INDEX));

            unsigned char bStatus = GamePort_ReadStatusPort();

            Assert::AreEqual(0x00, bStatus & 0x0F);
            Assert::AreEqual(0xE0, bStatus & 0xF0);

            Assert::AreEqual(1, GamePort_UseDeviceReadings(1));
            GamePort_Shutdown();

            Assert::AreEqual(0, GamePort_GetButtonState(SHARED_FIRST_BUTTON_INDEX),
                             L"The last reference closes the shared port and publishes the released buttons.");
            Assert::AreEqual(GAMEPORT_AXIS_POSITION_CENTER, GamePort_GetAxisPosition(SHARED_X_AXIS_INDEX),
                             L"The last reference closes the shared port and publishes the centered axes.");
        }
    };
}
