#include "pch.h"
#include "CppUnitTest.h"
#include "KeyboardEmulation.h"

#include <cstring>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    TEST_CLASS(KeyboardTests)
    {
    public:

        static uint64_t s_ullTestTimeInMicroseconds;

        static uint64_t TestTimeFunction(void* pvContext)
        {
            (void)pvContext;
            return s_ullTestTimeInMicroseconds;
        }

        static void SetTestTime(uint64_t ullTimeInMicroseconds)
        {
            s_ullTestTimeInMicroseconds = ullTimeInMicroseconds;
        }

        static uint64_t FirstRepeatTime(uint64_t ullMakeTimeInMicroseconds)
        {
            return ullMakeTimeInMicroseconds + KEYBOARD_DEFAULT_TYPEMATIC_DELAY_IN_MICROSECONDS;
        }

        static uint64_t SecondRepeatTime(uint64_t ullMakeTimeInMicroseconds)
        {
            return FirstRepeatTime(ullMakeTimeInMicroseconds) + KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS;
        }

        static constexpr int LETTER_A_SCAN_CODE = 30;
        static constexpr int LETTER_T_SCAN_CODE = 20;
        static constexpr int ARROW_UP_SCAN_CODE = 72;
        static constexpr int FUNCTION_F1_SCAN_CODE = 59;

        static constexpr uint64_t KEYBOARD_MAKE_TIME_IN_MICROSECONDS = 1000;

        short m_rgKeyState[KEYBOARD_MAX_KEY_STATES];
        unsigned char m_bCapsLockState;
        unsigned char m_bScrollLockState;
        unsigned char m_bNumLockState;
        unsigned char m_bLastScanCode;

        void AttachFullKeyStateWindow(void)
        {
            KeyboardStateBlock recBlock;

            recBlock.pKeyState = m_rgKeyState;
            recBlock.iKeyStateCount = KEYBOARD_MAX_KEY_STATES;
            recBlock.iKeyStateBaseIndex = 0;
            recBlock.pbCapsLockState = &m_bCapsLockState;
            recBlock.pbScrollLockState = &m_bScrollLockState;
            recBlock.pbNumLockState = &m_bNumLockState;
            recBlock.pbLastScanCode = &m_bLastScanCode;
            Assert::IsTrue(Keyboard_Attach(&recBlock) != 0, L"the keyboard takes the program's key state window");
        }

        TEST_METHOD_INITIALIZE(OpenKeyboardWithTestTime)
        {
            memset(m_rgKeyState, 0, sizeof(m_rgKeyState));
            m_bCapsLockState = 0;
            m_bScrollLockState = 0;
            m_bNumLockState = 0;
            m_bLastScanCode = 0;
            s_ullTestTimeInMicroseconds = KEYBOARD_MAKE_TIME_IN_MICROSECONDS;

            Assert::IsTrue(Keyboard_Initialize() != 0, L"the keyboard opens the GameInput session");
            Keyboard_UseDeviceReadings(0);
            Keyboard_SetTimeFunction(TestTimeFunction, NULL);
            Keyboard_SetTypematicTiming(KEYBOARD_DEFAULT_TYPEMATIC_DELAY_IN_MICROSECONDS,
                                        KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS);
            AttachFullKeyStateWindow();
        }

        TEST_METHOD_CLEANUP(CloseKeyboard)
        {
            Keyboard_Detach();
            Keyboard_SetTimeFunction(NULL, NULL);
            Keyboard_Shutdown();
        }

        TEST_METHOD(ReferenceCountFollowsInitializeAndShutdown)
        {
            Keyboard_Shutdown();

            Assert::IsTrue(Keyboard_GetReferenceCount() == 0, L"a keyboard nobody opened has no reference");
            Assert::IsTrue(Keyboard_Initialize() != 0, L"the keyboard opens again after its last release");
            Assert::IsTrue(Keyboard_GetReferenceCount() == 1, L"the first user holds one reference");
            Assert::IsTrue(Keyboard_Initialize() != 0, L"the keyboard opens for a second user");
            Assert::IsTrue(Keyboard_GetReferenceCount() == 2, L"the second user adds its own reference");

            Keyboard_Shutdown();
            Keyboard_Shutdown();
            Assert::IsTrue(Keyboard_GetReferenceCount() == 0, L"the last release closes the keyboard");

            Assert::IsTrue(Keyboard_Initialize() != 0, L"the keyboard is left open for the fixture cleanup");
        }

        TEST_METHOD(AttachRefusesAWindowTheLayerCannotWrite)
        {
            KeyboardStateBlock recBlock;
            short rgKeyState[KEYBOARD_MAX_KEY_STATES];
            short* pNothing = NULL;

            memset(rgKeyState, 0, sizeof(rgKeyState));

            Assert::IsTrue(Keyboard_Attach(NULL) == 0, L"a window the layer was not given is refused");

            recBlock.pKeyState = pNothing;
            recBlock.iKeyStateCount = KEYBOARD_MAX_KEY_STATES;
            recBlock.iKeyStateBaseIndex = 0;
            recBlock.pbCapsLockState = NULL;
            recBlock.pbScrollLockState = NULL;
            recBlock.pbNumLockState = NULL;
            recBlock.pbLastScanCode = NULL;
            Assert::IsTrue(Keyboard_Attach(&recBlock) == 0, L"a block with no key state array is refused");

            recBlock.pKeyState = rgKeyState;
            recBlock.iKeyStateCount = 0;
            Assert::IsTrue(Keyboard_Attach(&recBlock) == 0, L"a window with no entry is refused");

            recBlock.iKeyStateCount = KEYBOARD_MAX_KEY_STATES + 1;
            Assert::IsTrue(Keyboard_Attach(&recBlock) == 0, L"a window wider than the index space is refused");

            recBlock.iKeyStateCount = KEYBOARD_MAX_KEY_STATES;
            recBlock.iKeyStateBaseIndex = KEYBOARD_MAX_KEY_STATES;
            Assert::IsTrue(Keyboard_Attach(&recBlock) == 0, L"a window past the end of the index space is refused");

            recBlock.iKeyStateBaseIndex = -1;
            Assert::IsTrue(Keyboard_Attach(&recBlock) == 0, L"a window below the index space is refused");

            recBlock.iKeyStateBaseIndex = 0;
            Assert::IsTrue(Keyboard_Attach(&recBlock) != 0, L"a window of the whole index space is taken");
        }

        TEST_METHOD(MakeSetsTheKeyStateAndBreakClearsIt)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"a key of the index space takes the injected state");
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"a make reads as the key being down");
            Assert::IsTrue(m_rgKeyState[LETTER_A_SCAN_CODE] == KEYBOARD_KEY_STATE_DOWN,
                           L"the make is written into the program's array");

            Keyboard_Pump();
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"a pump of a held key keeps it down");

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 1000);
            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_UP) != 0,
                           L"a break of the same key is accepted");
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a break reads as the key being up");

            Keyboard_Pump();
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a pump of a released key keeps it up");
        }

        TEST_METHOD(ConsumedKeyStaysConsumedUntilItsFirstRepeat)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the key is held from the make time");

            Keyboard_ClearKeyStates();
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a consumed key reads as up");

            Keyboard_PumpToTimestamp(FirstRepeatTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS) - 1);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"no repeat is delivered before the typematic delay has run");

            Keyboard_PumpToTimestamp(FirstRepeatTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS));
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the first repeat lands at the end of the typematic delay");

            Keyboard_ClearKeyStates();
            Keyboard_PumpToTimestamp(SecondRepeatTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS) - 1);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"the key stays consumed between the repeats");

            Keyboard_PumpToTimestamp(SecondRepeatTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS));
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the repeat after the first re-asserts the consumed key");
        }

        TEST_METHOD(HeldKeyRepeatsAtTheTypematicRate)
        {
            uint64_t ullRepeatTime;

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);

            ullRepeatTime = FirstRepeatTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            for (int iRepeat = 0; iRepeat < 5; iRepeat++)
            {
                Keyboard_ClearKeyStates();
                Keyboard_PumpToTimestamp(ullRepeatTime);
                Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                               L"a repeat is delivered at its typematic clock");

                Keyboard_ClearKeyStates();
                Keyboard_PumpToTimestamp(ullRepeatTime + KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS - 1);
                Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                               L"no repeat is delivered between the typematic clock ticks");

                ullRepeatTime += KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS;
            }
        }

        TEST_METHOD(TypematicCoversOnlyTheRepeatableScanCodes)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Keyboard_InjectKeyState(ARROW_UP_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Keyboard_InjectKeyState(FUNCTION_F1_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);

            Keyboard_ClearKeyStates();
            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 2000000);

            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"a held letter keeps repeating");
            Assert::IsTrue(Keyboard_GetKeyState(ARROW_UP_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a held arrow key gets no repeat");
            Assert::IsTrue(Keyboard_GetKeyState(FUNCTION_F1_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a held function key gets no repeat");

            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(KEYBOARD_FIRST_TYPEMATIC_SCAN_CODE)
                           == KEYBOARD_FIRST_TYPEMATIC_SCAN_CODE, L"the first repeatable scan code is a key");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(KEYBOARD_LAST_TYPEMATIC_SCAN_CODE)
                           == KEYBOARD_LAST_TYPEMATIC_SCAN_CODE, L"the last repeatable scan code is a key");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(KEYBOARD_LAST_TYPEMATIC_SCAN_CODE + 1)
                           == KEYBOARD_LAST_TYPEMATIC_SCAN_CODE + 1, L"the scan code past the range is a key too");
        }

        TEST_METHOD(TypematicTimingIsTheCallersToSet)
        {
            uint64_t ullDelayInMicroseconds;
            uint64_t ullRateInMicroseconds;

            Keyboard_SetTypematicTiming(100000, 50000);
            Keyboard_GetTypematicTiming(&ullDelayInMicroseconds, &ullRateInMicroseconds);
            Assert::IsTrue(ullDelayInMicroseconds == 100000, L"the layer reports the delay it was given");
            Assert::IsTrue(ullRateInMicroseconds == 50000, L"the layer reports the rate it was given");

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Keyboard_InjectKeyState(LETTER_T_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);

            Keyboard_ClearKeyStates();
            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 99999);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_T_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"the delay the caller set holds the first repeat off");

            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 100000);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_T_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the first repeat runs on the delay the caller set");

            Keyboard_ClearKeyStates();
            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 149999);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_T_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"the rate the caller set holds the second repeat off");

            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 150000);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_T_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the repeats run on the rate the caller set");

            Keyboard_SetTypematicTiming(100000, 0);
            Keyboard_ClearKeyStates();
            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 1000000);
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_T_SCAN_CODE) == KEYBOARD_KEY_STATE_UP,
                           L"a typematic rate of zero delivers no repeat");
        }

        TEST_METHOD(LockKeysToggleTheirStateOnTheMakeEdge)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Assert::IsTrue(Keyboard_InjectKeyState(KEYBOARD_CAPS_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the caps lock key is a key of the index space");
            Assert::IsTrue(m_bCapsLockState == 1, L"the make of the caps lock key lights it");
            Assert::IsTrue(Keyboard_InjectKeyState(KEYBOARD_CAPS_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_UP) != 0,
                           L"the caps lock key takes its break");
            Assert::IsTrue(m_bCapsLockState == 1, L"the break of the caps lock key leaves its state alone");
            Assert::IsTrue(Keyboard_InjectKeyState(KEYBOARD_CAPS_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the caps lock key is made again");
            Assert::IsTrue(m_bCapsLockState == 0, L"the second make of the caps lock key turns it off");

            Keyboard_InjectKeyState(KEYBOARD_SCROLL_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_bScrollLockState == 1, L"the scroll lock key has its own state");
            Keyboard_InjectKeyState(KEYBOARD_SCROLL_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_bScrollLockState == 0, L"the scroll lock key toggles on its own make");

            Keyboard_InjectKeyState(KEYBOARD_NUM_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_bNumLockState == 1, L"the num lock key has its own state");

            m_bCapsLockState = 1;
            m_bScrollLockState = 1;
            m_bNumLockState = 1;
            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_bCapsLockState == 1, L"a letter make leaves the caps lock state alone");
            Assert::IsTrue(m_bScrollLockState == 1, L"a letter make leaves the scroll lock state alone");
            Assert::IsTrue(m_bNumLockState == 1, L"a letter make leaves the num lock state alone");
        }

        TEST_METHOD(LockKeyStatesAreOptionalInTheAttachedWindow)
        {
            KeyboardStateBlock recBlock;

            recBlock.pKeyState = m_rgKeyState;
            recBlock.iKeyStateCount = KEYBOARD_MAX_KEY_STATES;
            recBlock.iKeyStateBaseIndex = 0;
            recBlock.pbCapsLockState = NULL;
            recBlock.pbScrollLockState = NULL;
            recBlock.pbNumLockState = NULL;
            recBlock.pbLastScanCode = NULL;
            Assert::IsTrue(Keyboard_Attach(&recBlock) != 0, L"a window with no state address is taken");

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Assert::IsTrue(Keyboard_InjectKeyState(KEYBOARD_CAPS_LOCK_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the lock key is applied with no state address attached");
            Assert::IsTrue(Keyboard_GetKeyState(KEYBOARD_CAPS_LOCK_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the key stream is delivered to a window with no state address");
            Assert::IsTrue(m_bCapsLockState == 0, L"the layer writes no caps lock state it was not given");
            Assert::IsTrue(m_bLastScanCode == 0, L"the layer writes no last scan code it was not given");
        }

        TEST_METHOD(MakeRecordsTheLastScanCode)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the first key of the stream is applied");
            Assert::IsTrue(m_bLastScanCode == LETTER_A_SCAN_CODE, L"a make records the scan code it carried");

            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_UP);
            Assert::IsTrue(m_bLastScanCode == LETTER_A_SCAN_CODE, L"a break leaves the last scan code as it was");

            Keyboard_InjectKeyState(LETTER_T_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_bLastScanCode == LETTER_T_SCAN_CODE, L"the next make records its own scan code");
        }

        TEST_METHOD(KeyScanCodeReportsTheLastMakeEdge)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Assert::IsTrue(Keyboard_GetKeyScanCode(LETTER_A_SCAN_CODE) == 0, L"a key the layer never made carries no scan code");
            Assert::IsTrue(Keyboard_GetKeyScanCode(0) == 0, L"index zero answers no scan code");
            Assert::IsTrue(Keyboard_GetKeyScanCode(-1) == 0, L"an index below the index space answers no scan code");
            Assert::IsTrue(Keyboard_GetKeyScanCode(KEYBOARD_MAX_KEY_STATES) == 0, L"an index above the index space answers no scan code");

            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the make of the key is applied");
            Assert::IsTrue(Keyboard_GetKeyScanCode(LETTER_A_SCAN_CODE) == (uint64_t)LETTER_A_SCAN_CODE,
                           L"the make records the scan code the key carried");

            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_UP);
            Assert::IsTrue(Keyboard_GetKeyScanCode(LETTER_A_SCAN_CODE) == (uint64_t)LETTER_A_SCAN_CODE,
                           L"a break leaves the scan code of the last make as it was");

            Keyboard_InjectKeyState(LETTER_T_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(Keyboard_GetKeyScanCode(LETTER_T_SCAN_CODE) == (uint64_t)LETTER_T_SCAN_CODE,
                           L"the next make records its own key");
            Assert::IsTrue(Keyboard_GetKeyScanCode(LETTER_A_SCAN_CODE) == (uint64_t)LETTER_A_SCAN_CODE,
                           L"a make of another key leaves the first key's scan code as it was");
        }

        TEST_METHOD(WindowBaseIndexAndCountBoundEveryWrite)
        {
            KeyboardStateBlock recBlock;

            recBlock.pKeyState = m_rgKeyState;
            recBlock.iKeyStateCount = 10;
            recBlock.iKeyStateBaseIndex = 40;
            recBlock.pbCapsLockState = NULL;
            recBlock.pbScrollLockState = NULL;
            recBlock.pbNumLockState = NULL;
            recBlock.pbLastScanCode = NULL;
            Assert::IsTrue(Keyboard_Attach(&recBlock) != 0, L"a window of part of the index space is taken");

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Keyboard_InjectKeyState(39, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_rgKeyState[0] == KEYBOARD_KEY_STATE_UP, L"a key below the window writes no entry");

            Keyboard_InjectKeyState(40, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_rgKeyState[0] == KEYBOARD_KEY_STATE_DOWN, L"the window's base index is its first entry");
            Assert::IsTrue(Keyboard_GetKeyState(40) == KEYBOARD_KEY_STATE_DOWN, L"the base index reads back");

            Keyboard_InjectKeyState(49, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_rgKeyState[9] == KEYBOARD_KEY_STATE_DOWN, L"the last entry of the window is written");

            Keyboard_InjectKeyState(50, KEYBOARD_KEY_STATE_DOWN);
            Assert::IsTrue(m_rgKeyState[0] == KEYBOARD_KEY_STATE_DOWN, L"a key past the window writes no entry");

            m_rgKeyState[10] = KEYBOARD_KEY_STATE_DOWN;
            Keyboard_ClearKeyStates();
            Assert::IsTrue(m_rgKeyState[0] == KEYBOARD_KEY_STATE_UP, L"the clear covers the start of the window");
            Assert::IsTrue(m_rgKeyState[9] == KEYBOARD_KEY_STATE_UP, L"the clear covers the end of the window");
            Assert::IsTrue(m_rgKeyState[10] == KEYBOARD_KEY_STATE_DOWN, L"the clear leaves the entries above the window");

            Assert::IsTrue(Keyboard_GetKeyState(39) == KEYBOARD_KEY_STATE_UP, L"an index below the window reads as up");
            Assert::IsTrue(Keyboard_GetKeyState(50) == KEYBOARD_KEY_STATE_UP, L"an index past the window reads as up");
            Assert::IsTrue(Keyboard_InjectKeyState(-1, KEYBOARD_KEY_STATE_DOWN) == 0, L"an index below the index space is refused");
            Assert::IsTrue(Keyboard_InjectKeyState(KEYBOARD_MAX_KEY_STATES, KEYBOARD_KEY_STATE_DOWN) == 0,
                           L"an index past the index space is refused");
        }

        TEST_METHOD(DetachStopsWritingTheWindow)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Keyboard_Detach();
            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Keyboard_PumpToTimestamp(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 2000000);
            Assert::IsTrue(m_rgKeyState[LETTER_A_SCAN_CODE] == KEYBOARD_KEY_STATE_UP, L"a detached layer writes no array");
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_UP, L"a detached layer has no key state");
            Assert::IsTrue(m_bCapsLockState == 0, L"a detached layer writes no lock state");

            AttachFullKeyStateWindow();

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS + 1000);
            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"a re-attached window takes the injected key");
            Assert::IsTrue(Keyboard_GetKeyState(LETTER_A_SCAN_CODE) == KEYBOARD_KEY_STATE_DOWN,
                           L"the re-attached window is written");
        }

        TEST_METHOD(ClearKeyStatesClearsEveryEntryOfTheWindow)
        {
            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);

            Keyboard_InjectKeyState(1, KEYBOARD_KEY_STATE_DOWN);
            Keyboard_InjectKeyState(LETTER_A_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN);
            Keyboard_InjectKeyState(KEYBOARD_MAX_KEY_STATES - 1, KEYBOARD_KEY_STATE_DOWN);

            Keyboard_ClearKeyStates();

            for (int iKey = 0; iKey < KEYBOARD_MAX_KEY_STATES; iKey++)
            {
                Assert::IsTrue(m_rgKeyState[iKey] == KEYBOARD_KEY_STATE_UP, L"the clear covers every entry of the window");
            }
        }

        TEST_METHOD(KeyIndexOfAScanCodeIsItsLowByte)
        {
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(LETTER_A_SCAN_CODE) == LETTER_A_SCAN_CODE,
                           L"an AT translated scan code is its own index");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(KEYBOARD_CAPS_LOCK_SCAN_CODE) == KEYBOARD_CAPS_LOCK_SCAN_CODE,
                           L"a lock key scan code is its own index");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(0xE048) == 0x48, L"an extended key indexes by its low byte");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(0xE075) == 0x75, L"the last extended key scan code indexes");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(127) == 127, L"the last scan code of the set is a key");

            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(0) == -1, L"scan code zero is no key");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(0xE0) == -1, L"an extended key prefix is no key");
            Assert::IsTrue(Keyboard_GetKeyIndexFromScanCode(0x8E0) == -1, L"a scan code above the set is no key");
        }

        TEST_METHOD(VirtualKeyIndexIsTheScanCodeTheDriverReportsForTheKey)
        {
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA0) == 42, L"left shift is key state 42");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA1) == 54, L"right shift is key state 54");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA2) == 29, L"left control is key state 29");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA3) == 29, L"right control shares it");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA4) == 56, L"left alt is key state 56");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0xA5) == 56, L"right alt shares it");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x20) == 57, L"space is key state 57");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x0D) == 28, L"enter is key state 28");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x26) == 72, L"arrow up is key state 72");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x25) == 75, L"arrow left is key state 75");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x27) == 77, L"arrow right is key state 77");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x28) == 80, L"arrow down is key state 80");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x14) == KEYBOARD_CAPS_LOCK_SCAN_CODE,
                           L"the caps lock virtual key names the caps lock scan code");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x90) == KEYBOARD_NUM_LOCK_SCAN_CODE,
                           L"the num lock virtual key names the num lock scan code");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x91) == KEYBOARD_SCROLL_LOCK_SCAN_CODE,
                           L"the scroll lock virtual key names the scroll lock scan code");
        }

        TEST_METHOD(SequenceSpelledVirtualKeysHaveNoKeyState)
        {
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x2B) == -1, L"print screen has no key state");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x2A) == -1, L"print has no key state");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0x13) == -1, L"pause has no key state");
            Assert::IsTrue(Keyboard_GetKeyIndexFromVirtualKey(0) == -1, L"virtual key zero is no key");
        }

        TEST_METHOD(DeviceReadingsAreTheOnlySourceThePumpRunsOn)
        {
            int iDeviceState = Keyboard_GetDeviceState();
            short rgKeyStateBefore[KEYBOARD_MAX_KEY_STATES];

            Assert::IsTrue(Keyboard_UseDeviceReadings(1) == 1, L"the device readings are on when the caller turns them on");
            Assert::IsTrue(Keyboard_GetDeviceReadingsEnabled() == 1, L"the layer reports the source state it is in");

            Assert::IsTrue(iDeviceState == (int)GameInputDeviceStateAbsent
                           || iDeviceState == (int)GameInputDeviceStateDisconnected
                           || iDeviceState == (int)GameInputDeviceStateSuspended
                           || iDeviceState == (int)GameInputDeviceStateActive,
                           L"the keyboard device answers a known device state");

            SetTestTime(KEYBOARD_MAKE_TIME_IN_MICROSECONDS);
            Assert::IsTrue(Keyboard_InjectKeyState(LETTER_T_SCAN_CODE, KEYBOARD_KEY_STATE_DOWN) != 0,
                           L"the caller can drive a key state of the index space itself");

            Keyboard_UseDeviceReadings(0);
            memcpy(rgKeyStateBefore, m_rgKeyState, sizeof(rgKeyStateBefore));
            Keyboard_Pump();

            Assert::IsTrue(memcmp(rgKeyStateBefore, m_rgKeyState, sizeof(rgKeyStateBefore)) == 0,
                           L"a pump with the layer's only source switched off writes no key state");
            Assert::IsTrue(Keyboard_GetDeviceReadingsEnabled() == 0, L"the device readings switch back off");
        }
    };

    uint64_t KeyboardTests::s_ullTestTimeInMicroseconds = 0;
}
