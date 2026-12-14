#pragma once

#include <stdint.h>

#include "GameInputEmulation.h"

#define GAMEPORT_API

#define GAMEPORT_STATUS_PORT_ADDRESS 0x201

#define GAMEPORT_AXIS_COUNT 4
#define GAMEPORT_BUTTON_COUNT 4

#define GAMEPORT_DEFAULT_AXIS_LOOP_SEED 6144

#define GAMEPORT_AXIS_POSITION_CENTER 0.0f
#define GAMEPORT_AXIS_POSITION_NEGATIVE_END (-1.0f)
#define GAMEPORT_AXIS_POSITION_POSITIVE_END 1.0f

#define GAMEPORT_GAMEPAD_DEAD_ZONE 0.24f

#define GAMEPORT_PAD_BUTTON_A 0x00000004u
#define GAMEPORT_PAD_BUTTON_B 0x00000008u
#define GAMEPORT_PAD_BUTTON_X 0x00000010u
#define GAMEPORT_PAD_BUTTON_Y 0x00000020u

#define GAMEPORT_AXIS_TIMER_BIT(iAxis) (1 << (iAxis))
#define GAMEPORT_FIRST_BUTTON_BIT 4

typedef struct GamePortStateBlock
{
    int* pAxisLoopSeed;
} GamePortStateBlock;

#ifdef __cplusplus

class GamePortEmulator
{
public:
    static GamePortEmulator& Default();

    int AddReference();
    void ReleaseReference();
    int GetReferenceCount() const;

    int Attach(const GamePortStateBlock* ptBlock);
    void Detach();

    void Pump();

    void TriggerAxisTimers();

    unsigned char ReadStatusPort();

    int GetAxisTimerCount(int iAxisIndex) const;

    float GetAxisPosition(int iAxisIndex) const;

    int GetButtonState(int iButtonIndex) const;

    int InjectAxisPosition(int iAxisIndex, float flPosition);

    int InjectButtonState(int iButtonIndex, int bPressed);

    void InjectAxisTimerCounts(const int* rgAxisTimerCounts);

    int GetDeviceState() const;

    int UseDeviceReadings(int bEnable);
    int GetDeviceReadingsEnabled() const;

    int GetAxisLoopSeed() const;

    void ApplyGamepadState(const GameInputGamepadReading* ptGamepadState);

    GamePortEmulator(const GamePortEmulator&) = delete;
    GamePortEmulator& operator=(const GamePortEmulator&) = delete;

public:
    GamePortEmulator();
    ~GamePortEmulator();

private:
    void PublishNeutralState();

    int GetActiveAxisLoopSeed() const;

    int m_iReferenceCount;
    int m_bDeviceReadingsEnabled;
    int m_bHasAttachedBlock;
    GamePortStateBlock m_recBlock;

    int m_iDeviceState;
    float m_rgflAxisPosition[GAMEPORT_AXIS_COUNT];
    int m_rgiAxisTimerCount[GAMEPORT_AXIS_COUNT];
    int m_rgButtonIsPressed[GAMEPORT_BUTTON_COUNT];
};

extern "C" {
#endif


GAMEPORT_API int GamePort_Initialize(void);
GAMEPORT_API void GamePort_Shutdown(void);
GAMEPORT_API int GamePort_GetReferenceCount(void);

GAMEPORT_API int GamePort_Attach(const GamePortStateBlock* ptBlock);
GAMEPORT_API void GamePort_Detach(void);

GAMEPORT_API void GamePort_Pump(void);

GAMEPORT_API void GamePort_TriggerAxisTimers(void);
GAMEPORT_API unsigned char GamePort_ReadStatusPort(void);

GAMEPORT_API int GamePort_GetAxisTimerCount(int iAxisIndex);
GAMEPORT_API float GamePort_GetAxisPosition(int iAxisIndex);
GAMEPORT_API int GamePort_GetButtonState(int iButtonIndex);

GAMEPORT_API int GamePort_InjectAxisPosition(int iAxisIndex, float flPosition);
GAMEPORT_API int GamePort_InjectButtonState(int iButtonIndex, int bPressed);
GAMEPORT_API void GamePort_InjectAxisTimerCounts(const int* rgAxisTimerCounts);

GAMEPORT_API int GamePort_GetDeviceState(void);
GAMEPORT_API int GamePort_UseDeviceReadings(int bEnable);
GAMEPORT_API int GamePort_GetDeviceReadingsEnabled(void);
GAMEPORT_API int GamePort_GetAxisLoopSeed(void);

#ifdef __cplusplus
}
#endif
