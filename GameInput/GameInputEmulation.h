#pragma once

#include <stdint.h>
#include <Windows.h>

#define GAMEINPUT_API


typedef enum GameInputDeviceKind
{
    GameInputDeviceKindController = 0x0000000E,
    GameInputDeviceKindKeyboard   = 0x00000010,
    GameInputDeviceKindMouse      = 0x00000020,
    GameInputDeviceKindTouch      = 0x00400000,
    GameInputDeviceKindGamepad    = 0x00040000
} GameInputDeviceKind;

typedef enum GameInputDeviceState
{
    GameInputDeviceStateAbsent = 0,
    GameInputDeviceStateDisconnected,
    GameInputDeviceStateSuspended,
    GameInputDeviceStateActive
} GameInputDeviceState;

typedef void* GameInputDeviceHandle;
typedef void* GameInputReadingHandle;

typedef uint64_t GameInputCallbackToken;

typedef struct GameInputKeyReading
{
    uint32_t ScanCode;
    uint32_t CodePoint;
    uint8_t VirtualKey;
    int bIsDeadKey;
} GameInputKeyReading;

typedef struct GameInputGamepadReading
{
    float LeftThumbstickX;
    float LeftThumbstickY;
    float RightThumbstickX;
    float RightThumbstickY;
    float LeftTrigger;
    float RightTrigger;
    uint32_t Buttons;
} GameInputGamepadReading;

#define GAMEINPUT_MAX_DRAIN_READINGS 256

typedef void (*PFN_GAMEINPUT_READING_CALLBACK)(GameInputDeviceKind kind, GameInputReadingHandle reading, void* context, int bOverrun);

typedef void (*PFN_GAMEINPUT_DEVICE_CALLBACK)(GameInputDeviceKind kind, GameInputDeviceHandle device, GameInputDeviceState state, void* context);

#ifdef __cplusplus

struct RegisteredCallback;

class GameInputSession
{
public:
    static GameInputSession& Default();

    int AddReference();
    void ReleaseReference();
    int GetReferenceCount() const;

    uint64_t GetCurrentTimestamp() const;

    GameInputDeviceHandle AcquireDevice(GameInputDeviceKind kind, const GUID* pvInterfaceClassGuid) const;
    static void ReleaseDevice(GameInputDeviceHandle device);

    static GameInputDeviceState GetDeviceState(GameInputDeviceHandle device);

    GameInputReadingHandle AcquireCurrentReading(GameInputDeviceKind kind, GameInputDeviceHandle device) const;

    GameInputReadingHandle AcquireNextReading(GameInputReadingHandle reading, GameInputDeviceKind kind, GameInputDeviceHandle device) const;

    static uint64_t GetReadingTimestamp(GameInputReadingHandle reading);

    static void ReleaseReading(GameInputReadingHandle reading);

    static uint32_t ReadingGetKeyCount(GameInputReadingHandle reading);
    static uint32_t ReadingGetKeyStates(GameInputReadingHandle reading, uint32_t cCapacity, GameInputKeyReading* prgKeys);

    static uint32_t ReadingGetControllerAxisCount(GameInputReadingHandle reading);
    static uint32_t ReadingGetControllerAxisStates(GameInputReadingHandle reading, uint32_t cCapacity, float* rgflAxisValues);
    static uint32_t ReadingGetControllerButtonCount(GameInputReadingHandle reading);
    static uint32_t ReadingGetControllerButtonStates(GameInputReadingHandle reading, uint32_t cCapacity, int* rgButtonStates);

    static int ReadingGetGamepadState(GameInputReadingHandle reading, GameInputGamepadReading* ptState);

    static GameInputDeviceHandle ReadingGetDevice(GameInputReadingHandle reading);

    GameInputReadingHandle DrainReadings(GameInputDeviceKind kind, GameInputDeviceHandle device,
                                          GameInputReadingHandle referenceReading,
                                          PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext,
                                          int* pbOverrun) const;

    int AddReadingCallback(GameInputDeviceKind kind, GameInputDeviceHandle device,
                           PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext, GameInputCallbackToken* ptToken);

    int AddDeviceCallback(GameInputDeviceKind kind, PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice, void* pvContext, GameInputCallbackToken* ptToken);

    void RemoveCallback(GameInputCallbackToken token);

    GameInputReadingHandle AcquirePreviousReading(GameInputReadingHandle reading, GameInputDeviceKind kind, GameInputDeviceHandle device) const;

    void AddCallbackEntry(GameInputCallbackToken token, const struct RegisteredCallback* ptEntry);
    void FindReadingCallback(GameInputCallbackToken token, PFN_GAMEINPUT_READING_CALLBACK* ppfnReading, GameInputDeviceKind* peKind);
    void FindDeviceCallback(GameInputCallbackToken token, PFN_GAMEINPUT_DEVICE_CALLBACK* ppfnDevice, GameInputDeviceKind* peKind);

    GameInputSession(const GameInputSession&) = delete;
    GameInputSession& operator=(const GameInputSession&) = delete;

public:
    GameInputSession();
    ~GameInputSession();

private:
    void* m_pGameInput;
    int m_iReferenceCount;
    void* m_pvCallbackMap;
    CRITICAL_SECTION m_recLock;
};

extern "C" {
#endif


GAMEINPUT_API int GameInput_Initialize(void);
GAMEINPUT_API void GameInput_Shutdown(void);
GAMEINPUT_API int GameInput_GetReferenceCount(void);

GAMEINPUT_API uint64_t GameInput_GetCurrentTimestamp(void);

GAMEINPUT_API int GameInput_AcquireDevice(GameInputDeviceKind eKind, const GUID* pvInterfaceClassGuid, GameInputDeviceHandle* ppDevice);
GAMEINPUT_API void GameInput_ReleaseDevice(GameInputDeviceHandle pDevice);
GAMEINPUT_API GameInputDeviceState GameInput_GetDeviceState(GameInputDeviceHandle pDevice);

GAMEINPUT_API GameInputReadingHandle GameInput_AcquireCurrentReading(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice);
GAMEINPUT_API GameInputReadingHandle GameInput_AcquireNextReading(GameInputReadingHandle pReading, GameInputDeviceKind eKind, GameInputDeviceHandle pDevice);
GAMEINPUT_API GameInputReadingHandle GameInput_AcquirePreviousReading(GameInputReadingHandle pReading, GameInputDeviceKind eKind, GameInputDeviceHandle pDevice);
GAMEINPUT_API uint64_t GameInput_GetReadingTimestamp(GameInputReadingHandle pReading);
GAMEINPUT_API void GameInput_ReleaseReading(GameInputReadingHandle pReading);

GAMEINPUT_API uint32_t GameInput_ReadingGetKeyCount(GameInputReadingHandle pReading);
GAMEINPUT_API uint32_t GameInput_ReadingGetKeyStates(GameInputReadingHandle pReading, uint32_t cCapacity, GameInputKeyReading* prgKeys);

GAMEINPUT_API GameInputDeviceHandle GameInput_ReadingGetDevice(GameInputReadingHandle pReading);

GAMEINPUT_API GameInputReadingHandle GameInput_DrainReadings(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice,
                                                             GameInputReadingHandle pReferenceReading,
                                                             PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext,
                                                             int* pbOverrun);

GAMEINPUT_API int GameInput_AddReadingCallback(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice,
                                               PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext, GameInputCallbackToken* ptToken);
GAMEINPUT_API int GameInput_AddDeviceCallback(GameInputDeviceKind eKind, PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice, void* pvContext, GameInputCallbackToken* ptToken);
GAMEINPUT_API void GameInput_RemoveCallback(GameInputCallbackToken token);

GAMEINPUT_API uint32_t GameInput_ReadingGetControllerAxisCount(GameInputReadingHandle pReading);
GAMEINPUT_API uint32_t GameInput_ReadingGetControllerAxisStates(GameInputReadingHandle pReading, uint32_t cCapacity, float* rgflAxisValues);

GAMEINPUT_API uint32_t GameInput_ReadingGetControllerButtonCount(GameInputReadingHandle pReading);
GAMEINPUT_API uint32_t GameInput_ReadingGetControllerButtonStates(GameInputReadingHandle pReading, uint32_t cCapacity, int* rgButtonStates);

GAMEINPUT_API int GameInput_ReadingGetGamepadState(GameInputReadingHandle pReading, GameInputGamepadReading* ptState);


#ifdef __cplusplus
}
#endif
