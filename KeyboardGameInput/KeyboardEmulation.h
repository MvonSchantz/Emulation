#pragma once

#include <stdint.h>

#include "GameInputEmulation.h"

#define KEYBOARD_API

#define KEYBOARD_MAX_KEY_STATES 128

#define KEYBOARD_MAX_READING_KEYS 256

#define KEYBOARD_KEY_ORIGIN_NONE nullptr
#define KEYBOARD_KEY_ORIGIN_INJECTED ((GameInputDeviceHandle)(intptr_t)-1)

#define KEYBOARD_FIRST_TYPEMATIC_SCAN_CODE 0x01
#define KEYBOARD_LAST_TYPEMATIC_SCAN_CODE 0x39
#define KEYBOARD_DEFAULT_TYPEMATIC_DELAY_IN_MICROSECONDS 500000
#define KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS 30000

#define KEYBOARD_CAPS_LOCK_SCAN_CODE 0x3A
#define KEYBOARD_SCROLL_LOCK_SCAN_CODE 0x46
#define KEYBOARD_NUM_LOCK_SCAN_CODE 0x45

#define KEYBOARD_KEY_STATE_UP 0
#define KEYBOARD_KEY_STATE_DOWN 1

typedef struct KeyboardStateBlock
{
    short* pKeyState;
    int iKeyStateCount;
    int iKeyStateBaseIndex;
    unsigned char* pbCapsLockState;
    unsigned char* pbScrollLockState;
    unsigned char* pbNumLockState;
    unsigned char* pbLastScanCode;
} KeyboardStateBlock;

typedef uint64_t (*PFN_KEYBOARD_TIME)(void* context);

#ifdef __cplusplus

class KeyboardEmulator
{
public:
    static KeyboardEmulator& Default();

    int AddReference();
    void ReleaseReference();
    int GetReferenceCount() const;

    int Attach(const KeyboardStateBlock* ptBlock);
    void Detach();

    void Pump();

    void PumpToTimestamp(uint64_t ullTimestamp);

    void DrainReadings();

    void ApplyReadingKeys(GameInputReadingHandle reading, uint64_t ullTimestamp, int bOverrun);

#if defined(_DEBUG)
    void LogWatchedReadingKeys(GameInputReadingHandle reading) const;
#endif

    int InjectKeyState(int iKeyIndex, int bDown);

    void ClearKeyStates() const;

    int GetKeyState(int iKeyIndex) const;

    // 0xE0
    uint64_t GetKeyScanCode(int iKeyIndex) const;

    uint64_t GetLastAppliedReadingTimestamp() const;

    static int GetKeyIndexFromScanCode(uint32_t ulScanCode);

    static int GetKeyIndexFromVirtualKey(uint8_t bVirtualKey);

    int GetDeviceState() const;

    int UseDeviceReadings(int bEnable);
    int GetDeviceReadingsEnabled() const;

    void SetTypematicTiming(uint64_t ullDelayInMicroseconds, uint64_t ullRateInMicroseconds);
    void GetTypematicTiming(uint64_t* pullDelayInMicroseconds, uint64_t* pullRateInMicroseconds) const;

    void SetTimeFunction(PFN_KEYBOARD_TIME pfnTime, void* pvContext);

    KeyboardEmulator(const KeyboardEmulator&) = delete;
    KeyboardEmulator& operator=(const KeyboardEmulator&) = delete;

public:
    KeyboardEmulator();
    ~KeyboardEmulator();

private:
    uint64_t GetTime() const;

    void ApplyPhysicalKeyStates(const int* rgKeyIsDown, const uint32_t* pulScanCodes, uint64_t ullTimestamp, GameInputDeviceHandle readingDevice);

    void ApplyKeyEdge(int iKeyIndex, uint32_t ulScanCode, int bDown, uint64_t ullTimestamp, GameInputDeviceHandle originDevice);

    void RunTypematicPass(uint64_t ullTimestamp);

    uint64_t ApplyReadingDrain();

    static void ReadingDrainCallback(GameInputDeviceKind kind, GameInputReadingHandle reading, void* context, int bOverrun);

    int WriteKeyState(int iKeyIndex, int iKeyState) const;

    int m_iReferenceCount;
    int m_bDeviceReadingsEnabled;
    int m_bHasAttachedBlock;
    KeyboardStateBlock m_recBlock;

    uint64_t m_ullLastAppliedTimestamp;
    void* m_pReadingReference;
    void* m_rgpkbKeyOriginDevice[KEYBOARD_MAX_KEY_STATES];
    uint64_t m_ullTypematicDelayInMicroseconds;
    uint64_t m_ullTypematicRateInMicroseconds;
    uint64_t m_rgullKeyDownTimestamp[KEYBOARD_MAX_KEY_STATES];
    uint64_t m_rgullKeyRepeatTimestamp[KEYBOARD_MAX_KEY_STATES];
    uint64_t m_rgullKeyScanCode[KEYBOARD_MAX_KEY_STATES];

    PFN_KEYBOARD_TIME m_pfnTime;
    void* m_pvTimeContext;
    void* m_pKeyboardDevice;

#if defined(_DEBUG)
    void WriteWatchedKeyProbeLine(const char* pstrTag, const GameInputKeyReading& recKey,
                                 uint64_t ullReadingTimestamp) const;

    void WriteWatchedKeyPreviousStateProbe(int iKeyIndex, const GameInputKeyReading* prgPreviousKeys,
                                           uint32_t cPreviousKeys, GameInputReadingHandle previousReading) const;

    GameInputCallbackToken m_recDebugCallbackToken;
    int m_bDebugCallbackRegistered;
#endif
};

extern "C" {
#endif


KEYBOARD_API int Keyboard_Initialize(void);
KEYBOARD_API void Keyboard_Shutdown(void);
KEYBOARD_API int Keyboard_GetReferenceCount(void);

KEYBOARD_API int Keyboard_Attach(const KeyboardStateBlock* ptBlock);
KEYBOARD_API void Keyboard_Detach(void);

KEYBOARD_API void Keyboard_Pump(void);
KEYBOARD_API void Keyboard_PumpToTimestamp(uint64_t ullTimestamp);
KEYBOARD_API void Keyboard_DrainReadings(void);

KEYBOARD_API int Keyboard_InjectKeyState(int iKeyIndex, int bDown);
KEYBOARD_API void Keyboard_ClearKeyStates(void);
KEYBOARD_API int Keyboard_GetKeyState(int iKeyIndex);
KEYBOARD_API uint64_t Keyboard_GetKeyScanCode(int iKeyIndex);
KEYBOARD_API uint64_t Keyboard_GetLastAppliedReadingTimestamp(void);
KEYBOARD_API int Keyboard_GetKeyIndexFromScanCode(uint32_t ulScanCode);
KEYBOARD_API int Keyboard_GetKeyIndexFromVirtualKey(uint8_t bVirtualKey);
KEYBOARD_API int Keyboard_GetDeviceState(void);

KEYBOARD_API int Keyboard_UseDeviceReadings(int bEnable);
KEYBOARD_API int Keyboard_GetDeviceReadingsEnabled(void);
KEYBOARD_API void Keyboard_SetTypematicTiming(uint64_t ullDelayInMicroseconds, uint64_t ullRateInMicroseconds);
KEYBOARD_API void Keyboard_GetTypematicTiming(uint64_t* pullDelayInMicroseconds, uint64_t* pullRateInMicroseconds);
KEYBOARD_API void Keyboard_SetTimeFunction(PFN_KEYBOARD_TIME pfnTime, void* pvContext);

#ifdef __cplusplus
}
#endif
