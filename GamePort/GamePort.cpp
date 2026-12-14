
#include "pch.h"
#include "framework.h"

#include "GamePortEmulation.h"

#include <math.h>
#include <string.h>

#if defined(_DEBUG)
#include <direct.h>
#include <stdio.h>
#endif

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
#define GAMEPORT_DEBUG_LOG_NAME "gameport_layer.log"
#define GAMEPORT_DEBUG_REPORT_LINES 200

static int s_iPublishedAxisReportLines = 0;
static int s_iTriggerReportLines = 0;

static void WriteGamePortLogLine(const char* pstrLine)
{
    FILE* pFile = nullptr;

    if (fopen_s(&pFile, GAMEPORT_DEBUG_LOG_NAME, "a") != 0 || pFile == nullptr)
    {
        return;
    }

    fputs(pstrLine, pFile);
    fclose(pFile);
}

static void ReportGamePortDeviceStateChange(int iPreviousState, int iState)
{
    char rgstrMessage[96];

    if (iPreviousState == iState)
    {
        return;
    }

    sprintf_s(rgstrMessage, "GamePort: device state %d -> %d\n", iPreviousState, iState);
    WriteGamePortLogLine(rgstrMessage);
}

static void ReportGamePortPublishedAxes(const float* rgflAxisPosition, const int* rgButtonIsPressed)
{
    char rgstrMessage[192];
    int bPublished = 0;

    for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
    {
        if (rgflAxisPosition[iAxisIndex] != 0.0f)
        {
            bPublished = 1;
        }
    }

    for (int iButtonIndex = 0; iButtonIndex < GAMEPORT_BUTTON_COUNT; iButtonIndex++)
    {
        if (rgButtonIsPressed[iButtonIndex] != 0)
        {
            bPublished = 1;
        }
    }

    if (bPublished == 0)
    {
        return;
    }

    if (s_iPublishedAxisReportLines >= GAMEPORT_DEBUG_REPORT_LINES)
    {
        return;
    }

    s_iPublishedAxisReportLines++;

    sprintf_s(rgstrMessage, "GamePort: published axes = %+.3f %+.3f %+.3f %+.3f, buttons = %d %d %d %d\n",
              rgflAxisPosition[0], rgflAxisPosition[1], rgflAxisPosition[2], rgflAxisPosition[3],
              rgButtonIsPressed[0], rgButtonIsPressed[1], rgButtonIsPressed[2], rgButtonIsPressed[3]);
    WriteGamePortLogLine(rgstrMessage);
}

static void ReportGamePortSeededCounts(const int* rgAxisTimerCount, int iSeed)
{
    char rgstrMessage[160];

    if (s_iTriggerReportLines >= GAMEPORT_DEBUG_REPORT_LINES)
    {
        return;
    }

    s_iTriggerReportLines++;

    sprintf_s(rgstrMessage, "GamePort: trigger seeded counts = %d %d %d %d at seed %d\n",
              rgAxisTimerCount[0], rgAxisTimerCount[1], rgAxisTimerCount[2], rgAxisTimerCount[3], iSeed);
    WriteGamePortLogLine(rgstrMessage);
}

static void ReportGamePortAttachedSeed(int iSeed)
{
    char rgstrMessage[352];
    char rgstrWorkingDirectory[260];

    rgstrWorkingDirectory[0] = '\0';
    _getcwd(rgstrWorkingDirectory, sizeof(rgstrWorkingDirectory));

    sprintf_s(rgstrMessage, "GamePort: attached, axis loop seed = %d, working directory = %s\n",
              iSeed, rgstrWorkingDirectory);
    WriteGamePortLogLine(rgstrMessage);
}
#endif

namespace
{
    float ClampAxisPosition(float flPosition)
    {
        if (flPosition < GAMEPORT_AXIS_POSITION_NEGATIVE_END)
        {
            return GAMEPORT_AXIS_POSITION_NEGATIVE_END;
        }

        if (flPosition > GAMEPORT_AXIS_POSITION_POSITIVE_END)
        {
            return GAMEPORT_AXIS_POSITION_POSITIVE_END;
        }

        return flPosition;
    }

    int AxisTimerCountFromPosition(float flPosition, int iSeed)
    {
        if (iSeed <= 0)
        {
            return 0;
        }

        float flHalfTravel = (ClampAxisPosition(flPosition) + 1.0f) * 0.5f;
        int iCount = static_cast<int>(flHalfTravel * static_cast<float>(iSeed) + 0.5f);

        if (iCount < 0)
        {
            return 0;
        }

        if (iCount > iSeed)
        {
            return iSeed;
        }

        return iCount;
    }

    float ApplyThumbstickDeadZone(float flValue, float flDeadZone)
    {
        float flMagnitude = fabsf(flValue);

        if (flMagnitude <= flDeadZone)
        {
            return GAMEPORT_AXIS_POSITION_CENTER;
        }

        float flScaled = (flMagnitude - flDeadZone) / (1.0f - flDeadZone);

        if (flScaled > 1.0f)
        {
            flScaled = 1.0f;
        }

        return (flValue < 0.0f ? -1.0f : 1.0f) * flScaled;
    }
}

GamePortEmulator::GamePortEmulator()
{
    m_iReferenceCount = 0;
    m_bDeviceReadingsEnabled = 1;
    m_bHasAttachedBlock = 0;
    m_iDeviceState = GameInputDeviceStateAbsent;

    memset(&m_recBlock, 0, sizeof(m_recBlock));
    memset(m_rgflAxisPosition, 0, sizeof(m_rgflAxisPosition));
    memset(m_rgiAxisTimerCount, 0, sizeof(m_rgiAxisTimerCount));
    memset(m_rgButtonIsPressed, 0, sizeof(m_rgButtonIsPressed));
}

GamePortEmulator::~GamePortEmulator()
{
}

GamePortEmulator& GamePortEmulator::Default()
{
    static GamePortEmulator recEmulator;
    return recEmulator;
}

int GamePortEmulator::AddReference()
{
    if (m_iReferenceCount == 0)
    {
        if (GameInput_Initialize() == 0)
        {
            m_iDeviceState = GameInputDeviceStateAbsent;
        }

        m_iReferenceCount = 1;
    }
    else
    {
        m_iReferenceCount++;
    }

    int iReferenceCount = m_iReferenceCount;
    return iReferenceCount;
}

void GamePortEmulator::ReleaseReference()
{
    if (m_iReferenceCount == 0)
    {
        return;
    }

    m_iReferenceCount--;
    if (m_iReferenceCount == 0)
    {
        Detach();
        GameInput_Shutdown();
        m_iDeviceState = GameInputDeviceStateAbsent;
    }
}

int GamePortEmulator::GetReferenceCount() const
{
    return m_iReferenceCount;
}

int GamePortEmulator::Attach(const GamePortStateBlock* ptBlock)
{
    if (ptBlock == nullptr)
    {
        return false;
    }

    m_recBlock = *ptBlock;
    m_bHasAttachedBlock = 1;

    PublishNeutralState();

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
    ReportGamePortAttachedSeed(GetActiveAxisLoopSeed());
#endif

    return true;
}

void GamePortEmulator::Detach()
{
    memset(&m_recBlock, 0, sizeof(m_recBlock));
    m_bHasAttachedBlock = 0;

    PublishNeutralState();
}

void GamePortEmulator::PublishNeutralState()
{
    memset(m_rgflAxisPosition, 0, sizeof(m_rgflAxisPosition));
    memset(m_rgiAxisTimerCount, 0, sizeof(m_rgiAxisTimerCount));
    memset(m_rgButtonIsPressed, 0, sizeof(m_rgButtonIsPressed));
}

void GamePortEmulator::ApplyGamepadState(const GameInputGamepadReading* ptGamepadState)
{
    if (ptGamepadState == nullptr)
    {
        PublishNeutralState();
        return;
    }

    m_rgflAxisPosition[0] = ApplyThumbstickDeadZone(ClampAxisPosition(ptGamepadState->LeftThumbstickX), GAMEPORT_GAMEPAD_DEAD_ZONE);
    m_rgflAxisPosition[1] = ApplyThumbstickDeadZone(ClampAxisPosition(-ptGamepadState->LeftThumbstickY), GAMEPORT_GAMEPAD_DEAD_ZONE);
    m_rgflAxisPosition[2] = ApplyThumbstickDeadZone(ClampAxisPosition(ptGamepadState->RightThumbstickX), GAMEPORT_GAMEPAD_DEAD_ZONE);
    m_rgflAxisPosition[3] = ApplyThumbstickDeadZone(ClampAxisPosition(-ptGamepadState->RightThumbstickY), GAMEPORT_GAMEPAD_DEAD_ZONE);

    m_rgButtonIsPressed[0] = ((ptGamepadState->Buttons & GAMEPORT_PAD_BUTTON_A) != 0) ? 1 : 0;
    m_rgButtonIsPressed[1] = ((ptGamepadState->Buttons & GAMEPORT_PAD_BUTTON_B) != 0) ? 1 : 0;
    m_rgButtonIsPressed[2] = ((ptGamepadState->Buttons & GAMEPORT_PAD_BUTTON_X) != 0) ? 1 : 0;
    m_rgButtonIsPressed[3] = ((ptGamepadState->Buttons & GAMEPORT_PAD_BUTTON_Y) != 0) ? 1 : 0;
}

int GamePortEmulator::GetActiveAxisLoopSeed() const
{
    if (m_bHasAttachedBlock && m_recBlock.pAxisLoopSeed != nullptr)
    {
        return *m_recBlock.pAxisLoopSeed;
    }

    return GAMEPORT_DEFAULT_AXIS_LOOP_SEED;
}

void GamePortEmulator::Pump()
{
    if (m_iReferenceCount == 0)
    {
        return;
    }

    if (m_bDeviceReadingsEnabled == 0)
    {
        return;
    }

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
    int iPreviousDeviceState = m_iDeviceState;
#endif

    GameInputReadingHandle pReading = GameInput_AcquireCurrentReading(GameInputDeviceKindGamepad, nullptr);

    if (pReading == nullptr)
    {
        m_iDeviceState = GameInputDeviceStateDisconnected;
        PublishNeutralState();

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
        ReportGamePortDeviceStateChange(iPreviousDeviceState, m_iDeviceState);
#endif
        return;
    }

    m_iDeviceState = GameInputDeviceStateActive;

    GameInputGamepadReading recGamepadState;

    if (GameInput_ReadingGetGamepadState(pReading, &recGamepadState) != 0)
    {
        ApplyGamepadState(&recGamepadState);
    }
    else
    {
        PublishNeutralState();
    }

    GameInput_ReleaseReading(pReading);

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
    ReportGamePortDeviceStateChange(iPreviousDeviceState, m_iDeviceState);
    ReportGamePortPublishedAxes(m_rgflAxisPosition, m_rgButtonIsPressed);
#endif
}

void GamePortEmulator::TriggerAxisTimers()
{
    int iSeed = GetActiveAxisLoopSeed();

    for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
    {
        m_rgiAxisTimerCount[iAxisIndex] = AxisTimerCountFromPosition(m_rgflAxisPosition[iAxisIndex], iSeed);
    }

#if defined(_DEBUG) && defined(GAMEPORT_CALL_LOG)
    ReportGamePortSeededCounts(m_rgiAxisTimerCount, iSeed);
#endif
}

unsigned char GamePortEmulator::ReadStatusPort()
{
    unsigned char bStatus = 0;

    for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
    {
        if (m_rgiAxisTimerCount[iAxisIndex] > 0)
        {
            bStatus |= static_cast<unsigned char>(GAMEPORT_AXIS_TIMER_BIT(iAxisIndex));
            m_rgiAxisTimerCount[iAxisIndex]--;
        }
    }

    for (int iButtonIndex = 0; iButtonIndex < GAMEPORT_BUTTON_COUNT; iButtonIndex++)
    {
        if (m_rgButtonIsPressed[iButtonIndex] == 0)
        {
            bStatus |= static_cast<unsigned char>(1 << (GAMEPORT_FIRST_BUTTON_BIT + iButtonIndex));
        }
    }

    return bStatus;
}

int GamePortEmulator::GetAxisTimerCount(int iAxisIndex) const
{
    if (iAxisIndex < 0 || iAxisIndex >= GAMEPORT_AXIS_COUNT)
    {
        return 0;
    }

    return m_rgiAxisTimerCount[iAxisIndex];
}

float GamePortEmulator::GetAxisPosition(int iAxisIndex) const
{
    if (iAxisIndex < 0 || iAxisIndex >= GAMEPORT_AXIS_COUNT)
    {
        return GAMEPORT_AXIS_POSITION_CENTER;
    }

    return m_rgflAxisPosition[iAxisIndex];
}

int GamePortEmulator::GetButtonState(int iButtonIndex) const
{
    if (iButtonIndex < 0 || iButtonIndex >= GAMEPORT_BUTTON_COUNT)
    {
        return 0;
    }

    return m_rgButtonIsPressed[iButtonIndex];
}

int GamePortEmulator::InjectAxisPosition(int iAxisIndex, float flPosition)
{
    if (iAxisIndex < 0 || iAxisIndex >= GAMEPORT_AXIS_COUNT)
    {
        return 0;
    }

    m_rgflAxisPosition[iAxisIndex] = ClampAxisPosition(flPosition);
    return 1;
}

int GamePortEmulator::InjectButtonState(int iButtonIndex, int bPressed)
{
    if (iButtonIndex < 0 || iButtonIndex >= GAMEPORT_BUTTON_COUNT)
    {
        return 0;
    }

    m_rgButtonIsPressed[iButtonIndex] = (bPressed != 0) ? 1 : 0;
    return 1;
}

void GamePortEmulator::InjectAxisTimerCounts(const int* rgAxisTimerCounts)
{
    if (rgAxisTimerCounts == nullptr)
    {
        return;
    }

    for (int iAxisIndex = 0; iAxisIndex < GAMEPORT_AXIS_COUNT; iAxisIndex++)
    {
        m_rgiAxisTimerCount[iAxisIndex] = rgAxisTimerCounts[iAxisIndex];
    }
}

int GamePortEmulator::GetDeviceState() const
{
    return m_iDeviceState;
}

int GamePortEmulator::UseDeviceReadings(int bEnable)
{
    m_bDeviceReadingsEnabled = (bEnable != 0) ? 1 : 0;
    return m_bDeviceReadingsEnabled;
}

int GamePortEmulator::GetDeviceReadingsEnabled() const
{
    return m_bDeviceReadingsEnabled;
}

int GamePortEmulator::GetAxisLoopSeed() const
{
    return GetActiveAxisLoopSeed();
}


int GamePort_Initialize()
{
    return GamePortEmulator::Default().AddReference();
}

void GamePort_Shutdown()
{
    GamePortEmulator::Default().ReleaseReference();
}

int GamePort_GetReferenceCount()
{
    return GamePortEmulator::Default().GetReferenceCount();
}

int GamePort_Attach(const GamePortStateBlock* ptBlock)
{
    return GamePortEmulator::Default().Attach(ptBlock);
}

void GamePort_Detach()
{
    GamePortEmulator::Default().Detach();
}

void GamePort_Pump()
{
    GamePortEmulator::Default().Pump();
}

void GamePort_TriggerAxisTimers()
{
    GamePortEmulator::Default().TriggerAxisTimers();
}

unsigned char GamePort_ReadStatusPort()
{
    return GamePortEmulator::Default().ReadStatusPort();
}

int GamePort_GetAxisTimerCount(int iAxisIndex)
{
    return GamePortEmulator::Default().GetAxisTimerCount(iAxisIndex);
}

float GamePort_GetAxisPosition(int iAxisIndex)
{
    return GamePortEmulator::Default().GetAxisPosition(iAxisIndex);
}

int GamePort_GetButtonState(int iButtonIndex)
{
    return GamePortEmulator::Default().GetButtonState(iButtonIndex);
}

int GamePort_InjectAxisPosition(int iAxisIndex, float flPosition)
{
    return GamePortEmulator::Default().InjectAxisPosition(iAxisIndex, flPosition);
}

int GamePort_InjectButtonState(int iButtonIndex, int bPressed)
{
    return GamePortEmulator::Default().InjectButtonState(iButtonIndex, bPressed);
}

void GamePort_InjectAxisTimerCounts(const int* rgAxisTimerCounts)
{
    GamePortEmulator::Default().InjectAxisTimerCounts(rgAxisTimerCounts);
}

int GamePort_GetDeviceState()
{
    return GamePortEmulator::Default().GetDeviceState();
}

int GamePort_UseDeviceReadings(int bEnable)
{
    return GamePortEmulator::Default().UseDeviceReadings(bEnable);
}

int GamePort_GetDeviceReadingsEnabled()
{
    return GamePortEmulator::Default().GetDeviceReadingsEnabled();
}

int GamePort_GetAxisLoopSeed()
{
    return GamePortEmulator::Default().GetAxisLoopSeed();
}
