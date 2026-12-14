
#include "pch.h"
#include "KeyboardEmulation.h"

#include <Windows.h>
#include <string.h>
#include <stdio.h>

#include "KeyboardVirtualKeyScanCodes.h"

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
#define KEYBOARD_DEBUG_LOG_NAME "keyboard_layer.log"
#define KEYBOARD_DEBUG_REPORT_LINES 4000
#define KEYBOARD_DEBUG_TYPEMATIC_REPORT_LINES 2000
#define KEYBOARD_DEBUG_LIST_LENGTH 2048

static const int s_rgiDebugWatchedKeyIndices[] = { 1, 41 };

#define KEYBOARD_DEBUG_PROBE_REPORT_LINES 4000

static int s_iReadingReportLines = 0;
static int s_iTypematicReportLines = 0;
static int s_iProbeReportLines = 0;

static bool IsDebugWatchedKeyIndex(int iKeyIndex)
{
    for (int iWatched = 0; iWatched < (int)(sizeof(s_rgiDebugWatchedKeyIndices) / sizeof(s_rgiDebugWatchedKeyIndices[0])); iWatched++)
    {
        if (s_rgiDebugWatchedKeyIndices[iWatched] == iKeyIndex)
        {
            return true;
        }
    }

    return false;
}

static bool ReadingCarriesWatchedKey(GameInputReadingHandle reading)
{
    GameInputKeyReading rgKeys[KEYBOARD_MAX_READING_KEYS];
    uint32_t cKeys;

    if (reading == nullptr)
    {
        return false;
    }

    cKeys = GameInput_ReadingGetKeyStates(reading, KEYBOARD_MAX_READING_KEYS, rgKeys);
    for (uint32_t iKey = 0; iKey < cKeys; iKey++)
    {
        if (IsDebugWatchedKeyIndex(KeyboardEmulator::GetKeyIndexFromVirtualKey(rgKeys[iKey].VirtualKey)))
        {
            return true;
        }
    }

    return false;
}

static void DebugReadingCallback(GameInputDeviceKind eKind, GameInputReadingHandle reading, void* pvContext, int bOverrun)
{
    (void)eKind;
    (void)bOverrun;

    static_cast<KeyboardEmulator*>(pvContext)->LogWatchedReadingKeys(reading);
}

static void WriteKeyboardLogLine(const char* pstrLine)
{
    static int bOpenedForAppend = 0;
    FILE* pFile = nullptr;

    if (fopen_s(&pFile, KEYBOARD_DEBUG_LOG_NAME, bOpenedForAppend != 0 ? "a" : "w") != 0 || pFile == nullptr)
    {
        return;
    }

    bOpenedForAppend = 1;

    fputs(pstrLine, pFile);
    fclose(pFile);
}

static void FormatKeyboardReadingKeys(char* pstrList, size_t cListSize, const char* pstrTag, GameInputReadingHandle reading)
{
    GameInputKeyReading rgKeys[KEYBOARD_MAX_READING_KEYS];
    uint32_t cKeys = 0;
    char rgstrEntry[128];

    pstrList[0] = '\0';
    strcat_s(pstrList, cListSize, pstrTag);

    if (reading == nullptr)
    {
        return;
    }

    cKeys = GameInput_ReadingGetKeyStates(reading, KEYBOARD_MAX_READING_KEYS, rgKeys);
    for (uint32_t iKey = 0; iKey < cKeys; iKey++)
    {
        unsigned int bVirtualKey = rgKeys[iKey].VirtualKey;
        const VirtualKeyInfo* ptVirtualKey = &rgrecKeyboardVirtualKeyInfo[bVirtualKey & 0xFF];

        sprintf_s(rgstrEntry, " %s (VK%02X, scan %X, AT %02X) -> key%i",
                  ptVirtualKey->strName, bVirtualKey, rgKeys[iKey].ScanCode,
                  (unsigned int)ptVirtualKey->bScanCode, KeyboardEmulator::GetKeyIndexFromVirtualKey(rgKeys[iKey].VirtualKey));

        if (strlen(pstrList) + strlen(rgstrEntry) >= cListSize)
        {
            strcat_s(pstrList, cListSize, " ...");
            break;
        }

        strcat_s(pstrList, cListSize, rgstrEntry);
    }
}
#endif

static uint64_t QueryPerformanceTimeInMicroseconds(void)
{
    static LARGE_INTEGER s_recFrequency = { 0, 0 };
    static LARGE_INTEGER s_recBaselineCount = {{0, 0}};
    static uint64_t s_ullBaselineTimestamp = 0;
    LARGE_INTEGER recCount;

    QueryPerformanceCounter(&recCount);

    if (s_recFrequency.QuadPart == 0)
    {
        QueryPerformanceFrequency(&s_recFrequency);
    }

    if (s_recBaselineCount.QuadPart == 0)
    {
        s_recBaselineCount = recCount;
        s_ullBaselineTimestamp = static_cast<uint64_t>((int64_t)recCount.QuadPart * 1000000 / s_recFrequency.QuadPart);
        return s_ullBaselineTimestamp;
    }

    int64_t llElapsedTicks = recCount.QuadPart - s_recBaselineCount.QuadPart;
    return s_ullBaselineTimestamp + static_cast<uint64_t>(llElapsedTicks * 1000000 / s_recFrequency.QuadPart);
}

static uint64_t DefaultTimeFunction(void* pvContext)
{
    (void)pvContext;

    if (GameInput_GetReferenceCount() > 0)
    {
        return GameInput_GetCurrentTimestamp();
    }

    return QueryPerformanceTimeInMicroseconds();
}

static int IsTypematicKeyIndex(int iKeyIndex)
{
    return iKeyIndex >= KEYBOARD_FIRST_TYPEMATIC_SCAN_CODE && iKeyIndex <= KEYBOARD_LAST_TYPEMATIC_SCAN_CODE;
}

static void ToggleLockState(unsigned char* pbLockState)
{
    if (pbLockState == nullptr)
    {
        return;
    }

    *pbLockState = static_cast<unsigned char>((*pbLockState) == 0 ? 1 : 0);
}

KeyboardEmulator::KeyboardEmulator()
{
    m_iReferenceCount = 0;
    m_bDeviceReadingsEnabled = 1;
    m_bHasAttachedBlock = 0;
    m_ullLastAppliedTimestamp = 0;
    m_ullTypematicDelayInMicroseconds = KEYBOARD_DEFAULT_TYPEMATIC_DELAY_IN_MICROSECONDS;
    m_ullTypematicRateInMicroseconds = KEYBOARD_DEFAULT_TYPEMATIC_RATE_IN_MICROSECONDS;
    m_pfnTime = DefaultTimeFunction;
    m_pvTimeContext = nullptr;
    m_pKeyboardDevice = nullptr;
    m_pReadingReference = nullptr;

    memset(&m_recBlock, 0, sizeof(m_recBlock));
    memset(m_rgullKeyDownTimestamp, 0, sizeof(m_rgullKeyDownTimestamp));
    memset(m_rgullKeyRepeatTimestamp, 0, sizeof(m_rgullKeyRepeatTimestamp));
    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));
    memset(m_rgpkbKeyOriginDevice, 0, sizeof(m_rgpkbKeyOriginDevice));

#if defined(_DEBUG)
    m_recDebugCallbackToken = 0;
    m_bDebugCallbackRegistered = 0;
#endif
}

KeyboardEmulator::~KeyboardEmulator()
{
}

KeyboardEmulator& KeyboardEmulator::Default()
{
    static KeyboardEmulator recEmulator;
    return recEmulator;
}

int KeyboardEmulator::AddReference()
{
	if (m_iReferenceCount == 0)
    {
        GameInputDeviceHandle pDevice = nullptr;

        if (GameInput_Initialize())
        {
            if (!GameInput_AcquireDevice(GameInputDeviceKindKeyboard, nullptr, &pDevice))
            {
#if defined(_DEBUG)
                OutputDebugStringA("Keyboard: GameInput_AcquireDevice found no keyboard device\n");
#endif
            }

            m_pKeyboardDevice = pDevice;

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
            if (GameInput_AddReadingCallback(GameInputDeviceKindKeyboard, nullptr,
                                             DebugReadingCallback, this, &m_recDebugCallbackToken))
            {
                m_bDebugCallbackRegistered = 1;
            }
#endif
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

void KeyboardEmulator::ReleaseReference()
{
    if (m_iReferenceCount == 0)
    {
        return;
    }

    m_iReferenceCount--;
    if (m_iReferenceCount == 0)
    {
#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
        if (m_bDebugCallbackRegistered != 0)
        {
            GameInput_RemoveCallback(m_recDebugCallbackToken);
            m_bDebugCallbackRegistered = 0;
            m_recDebugCallbackToken = 0;
        }
#endif

        if (m_pKeyboardDevice != nullptr)
        {
            GameInput_ReleaseDevice((GameInputDeviceHandle)m_pKeyboardDevice);
            m_pKeyboardDevice = nullptr;
        }

        if (m_pReadingReference != nullptr)
        {
            GameInput_ReleaseReading((GameInputReadingHandle)m_pReadingReference);
            m_pReadingReference = nullptr;
        }

        Detach();
        GameInput_Shutdown();
    }
}

int KeyboardEmulator::GetReferenceCount() const
{
    return m_iReferenceCount;
}

int KeyboardEmulator::Attach(const KeyboardStateBlock* ptBlock)
{
    if (ptBlock == nullptr || ptBlock->pKeyState == nullptr)
    {
        return FALSE;
    }

    if (ptBlock->iKeyStateCount <= 0 || ptBlock->iKeyStateCount > KEYBOARD_MAX_KEY_STATES)
    {
        return FALSE;
    }

    if (ptBlock->iKeyStateBaseIndex < 0 || ptBlock->iKeyStateBaseIndex + ptBlock->iKeyStateCount > KEYBOARD_MAX_KEY_STATES)
    {
        return FALSE;
    }

    m_recBlock = *ptBlock;
    m_bHasAttachedBlock = 1;

    memset(m_rgullKeyDownTimestamp, 0, sizeof(m_rgullKeyDownTimestamp));
    memset(m_rgullKeyRepeatTimestamp, 0, sizeof(m_rgullKeyRepeatTimestamp));
    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));
    memset(m_rgpkbKeyOriginDevice, 0, sizeof(m_rgpkbKeyOriginDevice));

    return TRUE;
}

void KeyboardEmulator::Detach()
{
    memset(&m_recBlock, 0, sizeof(m_recBlock));
    m_bHasAttachedBlock = 0;

    memset(m_rgullKeyDownTimestamp, 0, sizeof(m_rgullKeyDownTimestamp));
    memset(m_rgullKeyRepeatTimestamp, 0, sizeof(m_rgullKeyRepeatTimestamp));
    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));
    memset(m_rgpkbKeyOriginDevice, 0, sizeof(m_rgpkbKeyOriginDevice));
}

uint64_t KeyboardEmulator::GetTime() const
{
    return m_pfnTime(m_pvTimeContext);
}

void KeyboardEmulator::ReadingDrainCallback(GameInputDeviceKind kind, GameInputReadingHandle reading, void* pvContext, int bOverrun)
{
    (void)kind;

    KeyboardEmulator* ptKeyboard = static_cast<KeyboardEmulator*>(pvContext);
    const uint64_t ullTimestamp = GameInput_GetReadingTimestamp(reading);

    ptKeyboard->ApplyReadingKeys(reading, ullTimestamp, bOverrun);
    ptKeyboard->m_ullLastAppliedTimestamp = ullTimestamp;
}

uint64_t KeyboardEmulator::ApplyReadingDrain()
{
    if (!m_bDeviceReadingsEnabled)
    {
        return m_ullLastAppliedTimestamp;
    }

    int bOverrun = 0;
    GameInputReadingHandle pReference = GameInput_DrainReadings(GameInputDeviceKindKeyboard, nullptr,
                                                                (GameInputReadingHandle)m_pReadingReference,
                                                                ReadingDrainCallback, this, &bOverrun);

    if (pReference != nullptr)
    {
        GameInput_ReleaseReading((GameInputReadingHandle)m_pReadingReference);
        m_pReadingReference = pReference;
    }
    else if (bOverrun != 0)
    {
        GameInput_ReleaseReading((GameInputReadingHandle)m_pReadingReference);
        m_pReadingReference = nullptr;
    }

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
    {
        static char s_strLastMergedKeyList[KEYBOARD_DEBUG_LIST_LENGTH] = { 0 };
        char rgstrMergedKeyList[KEYBOARD_DEBUG_LIST_LENGTH];
        char rgstrDeviceKeyList[KEYBOARD_DEBUG_LIST_LENGTH];
        char rgstrLine[2 * KEYBOARD_DEBUG_LIST_LENGTH];
        GameInputReadingHandle pMergedReading = (GameInputReadingHandle)m_pReadingReference;
        GameInputReadingHandle pDeviceReading = GameInput_AcquireCurrentReading(GameInputDeviceKindKeyboard, (GameInputDeviceHandle)m_pKeyboardDevice);

        FormatKeyboardReadingKeys(rgstrMergedKeyList, KEYBOARD_DEBUG_LIST_LENGTH, "merged", pMergedReading);

        if (strcmp(rgstrMergedKeyList, s_strLastMergedKeyList) != 0)
        {
            strcpy_s(s_strLastMergedKeyList, rgstrMergedKeyList);

            if (s_iReadingReportLines < KEYBOARD_DEBUG_REPORT_LINES && ReadingCarriesWatchedKey(pMergedReading))
            {
                s_iReadingReportLines++;

                FormatKeyboardReadingKeys(rgstrDeviceKeyList, KEYBOARD_DEBUG_LIST_LENGTH,
                                          pDeviceReading != nullptr ? "device" : "nodevice", pDeviceReading);
                if (sprintf_s(rgstrLine, "ts %llu | %s | %s\n", GameInput_GetReadingTimestamp(pMergedReading),
                              rgstrMergedKeyList, rgstrDeviceKeyList) > 0)
                {
                    WriteKeyboardLogLine(rgstrLine);
                }
            }
        }

        if (pDeviceReading != nullptr)
        {
            GameInput_ReleaseReading(pDeviceReading);
        }
    }
#endif

    return m_ullLastAppliedTimestamp;
}

void KeyboardEmulator::ApplyReadingKeys(GameInputReadingHandle reading, uint64_t ullTimestamp, int bOverrun)
{
    GameInputKeyReading rgKeys[KEYBOARD_MAX_READING_KEYS];
    int rgKeyIsDown[KEYBOARD_MAX_KEY_STATES];
    uint32_t pulScanCodes[KEYBOARD_MAX_KEY_STATES];

    (void)bOverrun;

    if (reading == nullptr)
    {
        return;
    }

    for (int iIndex = 0; iIndex < KEYBOARD_MAX_KEY_STATES; iIndex++)
    {
        rgKeyIsDown[iIndex] = 0;
        pulScanCodes[iIndex] = 0;
    }

    GameInputDeviceHandle pReadingDevice = GameInput_ReadingGetDevice(reading);

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
    GameInputReadingHandle pPreviousReading = GameInput_AcquirePreviousReading(reading, GameInputDeviceKindKeyboard, nullptr);
    GameInputKeyReading rgPreviousKeys[KEYBOARD_MAX_READING_KEYS];
    uint32_t cPreviousKeys = 0;

    if (pPreviousReading != nullptr)
    {
        cPreviousKeys = GameInput_ReadingGetKeyStates(pPreviousReading, KEYBOARD_MAX_READING_KEYS, rgPreviousKeys);
    }
#endif

    uint32_t cKeys = GameInput_ReadingGetKeyStates(reading, KEYBOARD_MAX_READING_KEYS, rgKeys);
    for (uint32_t iKey = 0; iKey < cKeys; iKey++)
    {
        int iKeyIndex = GetKeyIndexFromVirtualKey(rgKeys[iKey].VirtualKey);
        if (iKeyIndex < 0)
        {
            continue;
        }

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
        if (IsDebugWatchedKeyIndex(iKeyIndex))
        {
            WriteWatchedKeyProbeLine("pump", rgKeys[iKey], ullTimestamp);
            WriteWatchedKeyPreviousStateProbe(iKeyIndex, rgPreviousKeys, cPreviousKeys, pPreviousReading);
        }
#endif

        rgKeyIsDown[iKeyIndex] = 1;
        pulScanCodes[iKeyIndex] = rgKeys[iKey].ScanCode;
    }

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
    if (pPreviousReading != nullptr)
    {
        GameInput_ReleaseReading(pPreviousReading);
    }
#endif

    ApplyPhysicalKeyStates(rgKeyIsDown, pulScanCodes, ullTimestamp, pReadingDevice);
}

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
void KeyboardEmulator::WriteWatchedKeyProbeLine(const char* pstrTag, const GameInputKeyReading& recKey,
                                                uint64_t ullReadingTimestamp) const
{
    char rgstrLine[224];
    int iKeyIndex = GetKeyIndexFromVirtualKey(recKey.VirtualKey);

    if (!IsDebugWatchedKeyIndex(iKeyIndex) || s_iProbeReportLines >= KEYBOARD_DEBUG_PROBE_REPORT_LINES)
    {
        return;
    }

    s_iProbeReportLines++;
    if (sprintf_s(rgstrLine,
                  "ts %llu | %s key %d vk %02X scan %X cp %u dead %d age %lld async %04X logical %04X device %d\n",
                  ullReadingTimestamp, pstrTag, iKeyIndex, (unsigned int)recKey.VirtualKey, recKey.ScanCode,
                  recKey.CodePoint, recKey.bIsDeadKey,
                  (long long)(GetTime() - ullReadingTimestamp),
                  (unsigned int)GetAsyncKeyState((int)recKey.VirtualKey),
                  (unsigned int)GetKeyState((int)recKey.VirtualKey),
                  (int)GameInput_GetDeviceState((GameInputDeviceHandle)m_pKeyboardDevice)) > 0)
    {
        WriteKeyboardLogLine(rgstrLine);
    }
}

void KeyboardEmulator::WriteWatchedKeyPreviousStateProbe(int iKeyIndex, const GameInputKeyReading* prgPreviousKeys,
                                                         uint32_t cPreviousKeys, GameInputReadingHandle previousReading) const
{
    char rgstrLine[128];
    uint64_t ullPreviousTimestamp = 0;

    if (previousReading == nullptr)
    {
        if (sprintf_s(rgstrLine, "key %d | prev none\n", iKeyIndex) > 0)
        {
            WriteKeyboardLogLine(rgstrLine);
        }

        return;
    }

    ullPreviousTimestamp = GameInput_GetReadingTimestamp(previousReading);

    for (uint32_t iKey = 0; iKey < cPreviousKeys; iKey++)
    {
        if (GetKeyIndexFromVirtualKey(prgPreviousKeys[iKey].VirtualKey) == iKeyIndex)
        {
            WriteWatchedKeyProbeLine("prev", prgPreviousKeys[iKey], ullPreviousTimestamp);
            return;
        }
    }

    if (sprintf_s(rgstrLine, "key %d | prev absent ts %llu\n", iKeyIndex, ullPreviousTimestamp) > 0)
    {
        WriteKeyboardLogLine(rgstrLine);
    }
}

void KeyboardEmulator::LogWatchedReadingKeys(GameInputReadingHandle reading) const
{
    GameInputKeyReading rgKeys[KEYBOARD_MAX_READING_KEYS];
    uint32_t cKeys;
    uint64_t ullTimestamp;

    if (reading == nullptr)
    {
        return;
    }

    ullTimestamp = GameInput_GetReadingTimestamp(reading);
    cKeys = GameInput_ReadingGetKeyStates(reading, KEYBOARD_MAX_READING_KEYS, rgKeys);
    for (uint32_t iKey = 0; iKey < cKeys; iKey++)
    {
        WriteWatchedKeyProbeLine("callback", rgKeys[iKey], ullTimestamp);
    }
}
#endif

void KeyboardEmulator::ApplyPhysicalKeyStates(const int* rgKeyIsDown, const uint32_t* pulScanCodes, uint64_t ullTimestamp, GameInputDeviceHandle readingDevice)
{
    for (int iKeyIndex = 0; iKeyIndex < KEYBOARD_MAX_KEY_STATES; iKeyIndex++)
    {
        int bWasDown = m_rgullKeyDownTimestamp[iKeyIndex] != 0 ? 1 : 0;
        if (rgKeyIsDown[iKeyIndex] == bWasDown)
        {
            continue;
        }

        if (rgKeyIsDown[iKeyIndex] == 0 &&
            m_rgpkbKeyOriginDevice[iKeyIndex] != KEYBOARD_KEY_ORIGIN_INJECTED &&
            m_rgpkbKeyOriginDevice[iKeyIndex] != readingDevice)
        {
            continue;
        }

        ApplyKeyEdge(iKeyIndex, pulScanCodes[iKeyIndex], rgKeyIsDown[iKeyIndex], ullTimestamp, readingDevice);
    }
}

void KeyboardEmulator::ApplyKeyEdge(int iKeyIndex, uint32_t ulScanCode, int bDown, uint64_t ullTimestamp, GameInputDeviceHandle originDevice)
{
    WriteKeyState(iKeyIndex, bDown != FALSE ? KEYBOARD_KEY_STATE_DOWN : KEYBOARD_KEY_STATE_UP);

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
    if (IsDebugWatchedKeyIndex(iKeyIndex) &&
        s_iReadingReportLines < KEYBOARD_DEBUG_REPORT_LINES)
    {
        char rgstrLine[128];

        s_iReadingReportLines++;
        if (sprintf_s(rgstrLine, "ts %llu | edge key %d %s (scan %X, device %d)\n",
                      ullTimestamp, iKeyIndex, bDown != FALSE ? "down" : "up", ulScanCode,
                      (int)GameInput_GetDeviceState((GameInputDeviceHandle)m_pKeyboardDevice)) > 0)
        {
            WriteKeyboardLogLine(rgstrLine);
        }
    }
#endif

    if (bDown == FALSE)
    {
        m_rgullKeyDownTimestamp[iKeyIndex] = 0;
        m_rgullKeyRepeatTimestamp[iKeyIndex] = 0;
        m_rgpkbKeyOriginDevice[iKeyIndex] = KEYBOARD_KEY_ORIGIN_NONE;
        return;
    }

    m_rgullKeyDownTimestamp[iKeyIndex] = ullTimestamp;
    m_rgullKeyScanCode[iKeyIndex] = ulScanCode;
    m_rgpkbKeyOriginDevice[iKeyIndex] = originDevice;

    m_rgullKeyRepeatTimestamp[iKeyIndex] = IsTypematicKeyIndex(iKeyIndex) ? ullTimestamp + m_ullTypematicDelayInMicroseconds : 0;

    if (iKeyIndex == KEYBOARD_CAPS_LOCK_SCAN_CODE)
    {
        ToggleLockState(m_bHasAttachedBlock != 0 ? m_recBlock.pbCapsLockState : nullptr);
    }
    else if (iKeyIndex == KEYBOARD_SCROLL_LOCK_SCAN_CODE)
    {
        ToggleLockState(m_bHasAttachedBlock != 0 ? m_recBlock.pbScrollLockState : nullptr);
    }
    else if (iKeyIndex == KEYBOARD_NUM_LOCK_SCAN_CODE)
    {
        ToggleLockState(m_bHasAttachedBlock != 0 ? m_recBlock.pbNumLockState : nullptr);
    }

    if (m_bHasAttachedBlock && m_recBlock.pbLastScanCode != nullptr)
    {
        *(m_recBlock.pbLastScanCode) = static_cast<unsigned char>(iKeyIndex);
    }
}

void KeyboardEmulator::RunTypematicPass(uint64_t ullTimestamp)
{
	if (m_ullTypematicRateInMicroseconds == 0)
    {
        return;
    }

    for (int iKeyIndex = 0; iKeyIndex < KEYBOARD_MAX_KEY_STATES; iKeyIndex++)
    {
        if (m_rgullKeyDownTimestamp[iKeyIndex] == 0 || !IsTypematicKeyIndex(iKeyIndex))
        {
            continue;
        }

        uint64_t ullRepeatDue = m_rgullKeyRepeatTimestamp[iKeyIndex];
        if (ullRepeatDue == 0 || ullRepeatDue > ullTimestamp)
        {
            continue;
        }

        uint64_t cRepeats = (ullTimestamp - ullRepeatDue) / m_ullTypematicRateInMicroseconds;
        uint64_t ullLastRepeat = ullRepeatDue + cRepeats * m_ullTypematicRateInMicroseconds;
        m_rgullKeyRepeatTimestamp[iKeyIndex] = ullLastRepeat + m_ullTypematicRateInMicroseconds;

        WriteKeyState(iKeyIndex, KEYBOARD_KEY_STATE_DOWN);

#if defined(_DEBUG) && defined(KEYBOARD_CALL_LOG)
        if (IsDebugWatchedKeyIndex(iKeyIndex) &&
            s_iTypematicReportLines < KEYBOARD_DEBUG_TYPEMATIC_REPORT_LINES)
        {
            char rgstrLine[128];

            s_iTypematicReportLines++;
            if (sprintf_s(rgstrLine, "ts %llu | typematic key %d down (repeat %llu)\n",
                          ullTimestamp, iKeyIndex, cRepeats) > 0)
            {
                WriteKeyboardLogLine(rgstrLine);
            }
        }
#endif
    }
}

void KeyboardEmulator::Pump()
{
    PumpToTimestamp(GetTime());
}

void KeyboardEmulator::PumpToTimestamp(uint64_t ullTimestamp)
{
    ApplyReadingDrain();
    RunTypematicPass(ullTimestamp);
}

void KeyboardEmulator::DrainReadings()
{
    ApplyReadingDrain();
}

int KeyboardEmulator::InjectKeyState(int iKeyIndex, int bDown)
{
    if (iKeyIndex < 0 || iKeyIndex >= KEYBOARD_MAX_KEY_STATES)
    {
        return 0;
    }

    ApplyKeyEdge(iKeyIndex, static_cast<uint32_t>(iKeyIndex), bDown != 0 ? 1 : 0, GetTime(), KEYBOARD_KEY_ORIGIN_INJECTED);
    return 1;
}

void KeyboardEmulator::ClearKeyStates() const
{
	if (!m_bHasAttachedBlock)
    {
        return;
    }

    for (int iKeyIndex = 0; iKeyIndex < m_recBlock.iKeyStateCount; iKeyIndex++)
    {
        m_recBlock.pKeyState[iKeyIndex] = static_cast<short>(KEYBOARD_KEY_STATE_UP);
    }
}

int KeyboardEmulator::GetKeyState(int iKeyIndex) const
{
	if (!m_bHasAttachedBlock)
    {
        return KEYBOARD_KEY_STATE_UP;
    }

    int iEntry = iKeyIndex - m_recBlock.iKeyStateBaseIndex;
    if (iEntry < 0 || iEntry >= m_recBlock.iKeyStateCount)
    {
        return KEYBOARD_KEY_STATE_UP;
    }

    return (int)m_recBlock.pKeyState[iEntry];
}

uint64_t KeyboardEmulator::GetKeyScanCode(int iKeyIndex) const
{
    if (iKeyIndex < 0 || iKeyIndex >= KEYBOARD_MAX_KEY_STATES)
    {
        return 0;
    }

    return m_rgullKeyScanCode[iKeyIndex];
}

uint64_t KeyboardEmulator::GetLastAppliedReadingTimestamp() const
{
    return m_ullLastAppliedTimestamp;
}

int KeyboardEmulator::WriteKeyState(int iKeyIndex, int iKeyState) const
{
	if (!m_bHasAttachedBlock)
    {
        return 0;
    }

    int iEntry = iKeyIndex - m_recBlock.iKeyStateBaseIndex;
    if (iEntry < 0 || iEntry >= m_recBlock.iKeyStateCount)
    {
        return 0;
    }

    m_recBlock.pKeyState[iEntry] = static_cast<short>(iKeyState);
    return 1;
}

int KeyboardEmulator::GetKeyIndexFromScanCode(uint32_t ulScanCode)
{
    int iKeyIndex = static_cast<int>(ulScanCode & 0xFF);

    if (iKeyIndex == 0 || iKeyIndex >= KEYBOARD_MAX_KEY_STATES)
    {
        return -1;
    }

    return iKeyIndex;
}

int KeyboardEmulator::GetKeyIndexFromVirtualKey(uint8_t bVirtualKey)
{
    unsigned int bScanCode = rgrecKeyboardVirtualKeyInfo[bVirtualKey & 0xFF].bScanCode;

    return GetKeyIndexFromScanCode(bScanCode);
}

int KeyboardEmulator::GetDeviceState() const
{
    return (int)GameInput_GetDeviceState((GameInputDeviceHandle)m_pKeyboardDevice);
}

int KeyboardEmulator::UseDeviceReadings(int bEnable)
{
    m_bDeviceReadingsEnabled = bEnable != 0 ? 1 : 0;
    return m_bDeviceReadingsEnabled;
}

int KeyboardEmulator::GetDeviceReadingsEnabled() const
{
    return m_bDeviceReadingsEnabled;
}

void KeyboardEmulator::SetTypematicTiming(uint64_t ullDelayInMicroseconds, uint64_t ullRateInMicroseconds)
{
    m_ullTypematicDelayInMicroseconds = ullDelayInMicroseconds;
    m_ullTypematicRateInMicroseconds = ullRateInMicroseconds;
}

void KeyboardEmulator::GetTypematicTiming(uint64_t* pullDelayInMicroseconds, uint64_t* pullRateInMicroseconds) const
{
    if (pullDelayInMicroseconds != nullptr)
    {
        *pullDelayInMicroseconds = m_ullTypematicDelayInMicroseconds;
    }

    if (pullRateInMicroseconds != nullptr)
    {
        *pullRateInMicroseconds = m_ullTypematicRateInMicroseconds;
    }
}

void KeyboardEmulator::SetTimeFunction(PFN_KEYBOARD_TIME pfnTime, void* pvContext)
{
    m_pfnTime = pfnTime != nullptr ? pfnTime : DefaultTimeFunction;
    m_pvTimeContext = pfnTime != nullptr ? pvContext : nullptr;
}


int Keyboard_Initialize()
{
    return KeyboardEmulator::Default().AddReference() != 0 ? TRUE : FALSE;
}

void Keyboard_Shutdown()
{
    KeyboardEmulator::Default().ReleaseReference();
}

int Keyboard_GetReferenceCount()
{
    return KeyboardEmulator::Default().GetReferenceCount();
}

int Keyboard_Attach(const KeyboardStateBlock* ptBlock)
{
    return KeyboardEmulator::Default().Attach(ptBlock);
}

void Keyboard_Detach()
{
    KeyboardEmulator::Default().Detach();
}

void Keyboard_Pump()
{
    KeyboardEmulator::Default().Pump();
}

void Keyboard_PumpToTimestamp(uint64_t ullTimestamp)
{
    KeyboardEmulator::Default().PumpToTimestamp(ullTimestamp);
}

void Keyboard_DrainReadings()
{
    KeyboardEmulator::Default().DrainReadings();
}

int Keyboard_InjectKeyState(int iKeyIndex, int bDown)
{
    return KeyboardEmulator::Default().InjectKeyState(iKeyIndex, bDown);
}

void Keyboard_ClearKeyStates()
{
    KeyboardEmulator::Default().ClearKeyStates();
}

int Keyboard_GetKeyState(int iKeyIndex)
{
    return KeyboardEmulator::Default().GetKeyState(iKeyIndex);
}

uint64_t Keyboard_GetKeyScanCode(int iKeyIndex)
{
    return KeyboardEmulator::Default().GetKeyScanCode(iKeyIndex);
}

uint64_t Keyboard_GetLastAppliedReadingTimestamp()
{
    return KeyboardEmulator::Default().GetLastAppliedReadingTimestamp();
}

int Keyboard_GetKeyIndexFromScanCode(uint32_t ulScanCode)
{
    return KeyboardEmulator::GetKeyIndexFromScanCode(ulScanCode);
}

int Keyboard_GetKeyIndexFromVirtualKey(uint8_t bVirtualKey)
{
    return KeyboardEmulator::GetKeyIndexFromVirtualKey(bVirtualKey);
}

int Keyboard_GetDeviceState()
{
    return KeyboardEmulator::Default().GetDeviceState();
}

int Keyboard_UseDeviceReadings(int bEnable)
{
    return KeyboardEmulator::Default().UseDeviceReadings(bEnable);
}

int Keyboard_GetDeviceReadingsEnabled()
{
    return KeyboardEmulator::Default().GetDeviceReadingsEnabled();
}

void Keyboard_SetTypematicTiming(uint64_t ullDelayInMicroseconds, uint64_t ullRateInMicroseconds)
{
    KeyboardEmulator::Default().SetTypematicTiming(ullDelayInMicroseconds, ullRateInMicroseconds);
}

void Keyboard_GetTypematicTiming(uint64_t* pullDelayInMicroseconds, uint64_t* pullRateInMicroseconds)
{
    KeyboardEmulator::Default().GetTypematicTiming(pullDelayInMicroseconds, pullRateInMicroseconds);
}

void Keyboard_SetTimeFunction(PFN_KEYBOARD_TIME pfnTime, void* pvContext)
{
    KeyboardEmulator::Default().SetTimeFunction(pfnTime, pvContext);
}
