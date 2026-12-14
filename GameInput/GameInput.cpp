
#include "pch.h"
#include "GameInputEmulation.h"

#include <GameInput.h>
#include <setupapi.h>

#include <vector>
#include <unordered_map>
#include <wchar.h>

using namespace GameInput::v4;

#pragma comment(lib, "gameinput.lib")
#pragma comment(lib, "setupapi.lib")

static constexpr GUID recKeyboardDeviceInterfaceClass =
    { 0x884b96c3, 0x56ef, 0x11d1, { 0xbc, 0x8c, 0x00, 0xa0, 0xc9, 0x14, 0x05, 0xdd } };

#define GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE 0

struct RegisteredCallback
{
    GameInputDeviceKind Kind;
    PFN_GAMEINPUT_READING_CALLBACK ReadingCallback;
    PFN_GAMEINPUT_DEVICE_CALLBACK DeviceCallback;
};

typedef std::unordered_map<GameInputCallbackToken, RegisteredCallback> CallbackMap;

static bool FindFirstDeviceInterfacePath(const GUID* pvInterfaceClassGuid, std::vector<WCHAR>& rgstrPath)
{
    HDEVINFO hDeviceInfo = SetupDiGetClassDevsW(pvInterfaceClassGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hDeviceInfo == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    bool bFound = false;
    for (DWORD dwIndex = 0; !bFound; dwIndex++)
    {
        SP_DEVICE_INTERFACE_DATA recInterface;
        DWORD dwRequired = 0;
        std::vector<BYTE> rgBuffer;

        recInterface.cbSize = sizeof(recInterface);
        if (!SetupDiEnumDeviceInterfaces(hDeviceInfo, nullptr, pvInterfaceClassGuid, dwIndex, &recInterface))
        {
            break;
        }

        SetupDiGetDeviceInterfaceDetailW(hDeviceInfo, &recInterface, nullptr, 0, &dwRequired, nullptr);
        if (dwRequired < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
        {
            continue;
        }

        rgBuffer.resize(dwRequired);
        SP_DEVICE_INTERFACE_DETAIL_DATA_W* ptDetail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(rgBuffer.data());
        ptDetail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(hDeviceInfo, &recInterface, ptDetail, dwRequired, nullptr, nullptr))
        {
            continue;
        }

        size_t cCharactersAvailable = (dwRequired - static_cast<size_t>(reinterpret_cast<char*>(ptDetail->DevicePath) - reinterpret_cast<char*>(ptDetail))) /
	        sizeof(WCHAR);
        size_t cPathCharacters = wcsnlen(ptDetail->DevicePath, cCharactersAvailable);
        if (cPathCharacters != 0 && cPathCharacters < cCharactersAvailable)
        {
            rgstrPath.assign(ptDetail->DevicePath, ptDetail->DevicePath + cPathCharacters);
            bFound = true;
        }
    }

    SetupDiDestroyDeviceInfoList(hDeviceInfo);
    return bFound;
}

#if defined(_DEBUG)
static void ReportGameInputFailure(const char* pstrAction, HRESULT hr)
{
    char rgstrMessage[128];

    sprintf_s(rgstrMessage, "%s failed: HRESULT = 0x%08X\n", pstrAction, static_cast<unsigned int>(hr));
    OutputDebugStringA(rgstrMessage);
}

static void ReportGameInputNote(const char* pstrNote)
{
    char rgstrMessage[128];

    sprintf_s(rgstrMessage, "GameInput device lookup: %s\n", pstrNote);
    OutputDebugStringA(rgstrMessage);
}
#endif

static void CALLBACK ReadingCallbackTrampoline(GameInputCallbackToken token, void* pvContext, IGameInputReading* pReading)
{
    GameInputSession& recSession = GameInputSession::Default();
    PFN_GAMEINPUT_READING_CALLBACK pfnReading = nullptr;
    GameInputDeviceKind eKind = GameInputDeviceKindKeyboard;

    recSession.FindReadingCallback(token, &pfnReading, &eKind);
    if (pfnReading != nullptr)
    {
        pfnReading(eKind, static_cast<GameInputReadingHandle>(pReading), pvContext, 0);
    }
}

static void CALLBACK DeviceCallbackTrampoline(GameInputCallbackToken token, void* pvContext, GameInputDeviceEvent eDeviceEvent, IGameInputDevice* pDevice)
{
    GameInputSession& recSession = GameInputSession::Default();
    PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice = nullptr;
    GameInputDeviceKind eKind = GameInputDeviceKindKeyboard;
    GameInputDeviceState eState = recSession.GetDeviceState((GameInputDeviceHandle)pDevice);

    if (eDeviceEvent == GameInputDeviceEventConnected)
    {
        eState = GameInputDeviceStateActive;
    }
    else if (eDeviceEvent == GameInputDeviceEventDisconnected)
    {
        eState = GameInputDeviceStateDisconnected;
    }

    recSession.FindDeviceCallback(token, &pfnDevice, &eKind);
    if (pfnDevice != nullptr)
    {
        pfnDevice(eKind, static_cast<GameInputDeviceHandle>(pDevice), eState, pvContext);
    }
}

static GameInputCallbackToken RegisterGameInputCallback(IGameInput* pGameInput, GameInputSession& recSession, GameInputDeviceKind eKind,
                                                        PFN_GAMEINPUT_READING_CALLBACK pfnReading, PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice,
                                                        GameInputDeviceHandle pDevice, void* pvContext)
{
    RegisteredCallback recEntry;
    GameInputCallbackToken token = GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE;
    HRESULT hr;

    if (pfnReading != nullptr)
    {
        hr = pGameInput->RegisterReadingCallback(static_cast<IGameInputDevice*>(pDevice), static_cast<GameInputKind>(eKind),
                                                 pvContext, ReadingCallbackTrampoline, &token);
    }
    else
    {
        hr = pGameInput->RegisterDeviceCallback(static_cast<IGameInputDevice*>(pDevice), static_cast<GameInputKind>(eKind),
                                                pvContext, DeviceCallbackTrampoline, &token);
    }

    if (FAILED(hr) || token == GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE)
    {
        return GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE;
    }

    recEntry.Kind = eKind;
    recEntry.ReadingCallback = pfnReading;
    recEntry.DeviceCallback = pfnDevice;
    recSession.AddCallbackEntry(token, &recEntry);

    return token;
}

GameInputSession::GameInputSession()
{
    InitializeCriticalSection(&m_recLock);

    m_pGameInput = nullptr;
    m_iReferenceCount = 0;
    m_pvCallbackMap = new CallbackMap();
}

GameInputSession::~GameInputSession()
{
    delete static_cast<CallbackMap*>(m_pvCallbackMap);
    m_pvCallbackMap = nullptr;

    DeleteCriticalSection(&m_recLock);
}

GameInputSession& GameInputSession::Default()
{
    static GameInputSession recSession;
    return recSession;
}

int GameInputSession::AddReference()
{
    EnterCriticalSection(&m_recLock);

    if (m_iReferenceCount == 0)
    {
        IGameInput* pGameInput = nullptr;

        HRESULT hr = GameInputCreate(&pGameInput);

        if (FAILED(hr))
        {
#if defined(_DEBUG)
            char buffer[128];

            sprintf_s(buffer,
                "GameInputCreate failed: HRESULT = 0x%08X\n",
                static_cast<unsigned int>(hr));

            OutputDebugStringA(buffer);
#endif
        }
        else
        {
            m_pGameInput = pGameInput;
            m_iReferenceCount = 1;

            pGameInput->EnableBackgroundInput(false);
        }
    }
    else
    {
        m_iReferenceCount++;
    }

    int iReferenceCount = m_iReferenceCount;
    LeaveCriticalSection(&m_recLock);

    return iReferenceCount;
}

void GameInputSession::ReleaseReference()
{
    EnterCriticalSection(&m_recLock);

    if (m_iReferenceCount != 0)
    {
        m_iReferenceCount--;
        if (m_iReferenceCount == 0 && m_pGameInput != nullptr)
        {
            static_cast<IGameInput*>(m_pGameInput)->Release();
            m_pGameInput = nullptr;
        }
    }

    LeaveCriticalSection(&m_recLock);
}

int GameInputSession::GetReferenceCount() const
{
    return m_iReferenceCount;
}

uint64_t GameInputSession::GetCurrentTimestamp() const
{
    if (m_pGameInput == nullptr)
    {
        return 0;
    }

    return static_cast<IGameInput*>(m_pGameInput)->GetCurrentTimestamp();
}

GameInputDeviceHandle GameInputSession::AcquireDevice(GameInputDeviceKind kind, const GUID* pvInterfaceClassGuid) const
{
    IGameInputDevice* pDevice = nullptr;

    if (m_pGameInput == nullptr)
    {
        return nullptr;
    }

    IGameInput* pGameInput = static_cast<IGameInput*>(m_pGameInput);
    GameInputKind eKind = static_cast<GameInputKind>(kind);

    APP_LOCAL_DEVICE_ID recAggregateDeviceId = { 0 };
    HRESULT hrAggregate = pGameInput->CreateAggregateDevice(eKind, &recAggregateDeviceId);

    if (FAILED(hrAggregate))
    {
#if defined(_DEBUG)
        ReportGameInputFailure("CreateAggregateDevice", hrAggregate);
#endif
    }
    else if (FAILED(pGameInput->FindDeviceFromId(&recAggregateDeviceId, &pDevice)))
    {
#if defined(_DEBUG)
        ReportGameInputFailure("FindDeviceFromId of the aggregate device id of the kind", GAMEINPUT_E_DEVICE_NOT_FOUND);
#endif
        pDevice = nullptr;
    }
    else if ((pDevice->GetSupportedInput() & eKind) == 0)
    {
#if defined(_DEBUG)
        ReportGameInputFailure("FindDeviceFromId of a kind the device does not read", GAMEINPUT_E_DEVICE_NOT_FOUND);
#endif
        pDevice->Release();
        pDevice = nullptr;
    }
    else
    {
        return (GameInputDeviceHandle)pDevice;
    }

    if (pvInterfaceClassGuid != nullptr)
    {
        std::vector<WCHAR> rgstrPath;

        if (!FindFirstDeviceInterfacePath(pvInterfaceClassGuid, rgstrPath))
        {
#if defined(_DEBUG)
            ReportGameInputNote("no present device interface of the class the caller named");
#endif
        }
        else if (FAILED(pGameInput->FindDeviceFromPlatformString(rgstrPath.data(), &pDevice)))
        {
#if defined(_DEBUG)
            ReportGameInputFailure("FindDeviceFromPlatformString of the device interface path",
                                   GAMEINPUT_E_DEVICE_NOT_FOUND);
#endif
            pDevice = nullptr;
        }
    }

    return (GameInputDeviceHandle)pDevice;
}

void GameInputSession::ReleaseDevice(GameInputDeviceHandle device)
{
    if (device != nullptr)
    {
        static_cast<IGameInputDevice*>(device)->Release();
    }
}

GameInputDeviceState GameInputSession::GetDeviceState(GameInputDeviceHandle device)
{
    if (device == nullptr)
    {
        return GameInputDeviceStateAbsent;
    }

    return GameInputDeviceStateActive;
}

GameInputReadingHandle GameInputSession::AcquireCurrentReading(GameInputDeviceKind kind, GameInputDeviceHandle device) const
{
    IGameInputReading* pReading = nullptr;

    if (m_pGameInput == nullptr)
    {
        return nullptr;
    }

    if (FAILED((static_cast<IGameInput*>(m_pGameInput))->GetCurrentReading(static_cast<GameInputKind>(kind), static_cast<IGameInputDevice*>(device), &pReading)))
    {
        return nullptr;
    }

    return (GameInputReadingHandle)pReading;
}

GameInputReadingHandle GameInputSession::AcquireNextReading(GameInputReadingHandle reading, GameInputDeviceKind kind, GameInputDeviceHandle device) const
{
    IGameInputReading* pReading = nullptr;

    if (m_pGameInput == nullptr || reading == nullptr)
    {
        return nullptr;
    }

    if (FAILED((static_cast<IGameInput*>(m_pGameInput))->GetNextReading(static_cast<IGameInputReading*>(reading), static_cast<GameInputKind>(kind), static_cast<IGameInputDevice*>(device), &pReading)))
    {
        return nullptr;
    }

    return (GameInputReadingHandle)pReading;
}

GameInputReadingHandle GameInputSession::AcquirePreviousReading(GameInputReadingHandle reading, GameInputDeviceKind kind, GameInputDeviceHandle device) const
{
    IGameInputReading* pReading = nullptr;

    if (m_pGameInput == nullptr || reading == nullptr)
    {
        return nullptr;
    }

    if (FAILED((static_cast<IGameInput*>(m_pGameInput))->GetPreviousReading(static_cast<IGameInputReading*>(reading), static_cast<GameInputKind>(kind), static_cast<IGameInputDevice*>(device), &pReading)))
    {
        return nullptr;
    }

    return (GameInputReadingHandle)pReading;
}

uint64_t GameInputSession::GetReadingTimestamp(GameInputReadingHandle reading)
{
    if (reading == nullptr)
    {
        return 0;
    }

    return static_cast<IGameInputReading*>(reading)->GetTimestamp();
}

void GameInputSession::ReleaseReading(GameInputReadingHandle reading)
{
    if (reading != nullptr)
    {
        static_cast<IGameInputReading*>(reading)->Release();
    }
}

GameInputDeviceHandle GameInputSession::ReadingGetDevice(GameInputReadingHandle reading)
{
    if (reading == nullptr)
    {
        return nullptr;
    }

    IGameInputDevice* pDevice = nullptr;
    static_cast<IGameInputReading*>(reading)->GetDevice(&pDevice);
    if (pDevice == nullptr)
    {
        return nullptr;
    }

    pDevice->Release();

    return static_cast<GameInputDeviceHandle>(pDevice);
}

uint32_t GameInputSession::ReadingGetKeyCount(GameInputReadingHandle reading)
{
    if (reading == nullptr)
    {
        return 0;
    }

    return static_cast<IGameInputReading*>(reading)->GetKeyCount();
}

uint32_t GameInputSession::ReadingGetKeyStates(GameInputReadingHandle reading, uint32_t cCapacity, GameInputKeyReading* prgKeys)
{
    std::vector<GameInputKeyState> rgStates;
    uint32_t iKey;

    if (reading == nullptr || prgKeys == nullptr || cCapacity == 0)
    {
        return 0;
    }

    uint32_t cCount = static_cast<IGameInputReading*>(reading)->GetKeyCount();
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    rgStates.resize(cCount);
    for (iKey = 0; iKey < cCount; iKey++)
    {
        rgStates[iKey].scanCode = 0;
        rgStates[iKey].codePoint = 0;
        rgStates[iKey].virtualKey = 0;
        rgStates[iKey].isDeadKey = false;
    }

    cCount = static_cast<IGameInputReading*>(reading)->GetKeyState(cCount, rgStates.data());
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    for (iKey = 0; iKey < cCount; iKey++)
    {
        prgKeys[iKey].ScanCode = rgStates[iKey].scanCode;
        prgKeys[iKey].CodePoint = rgStates[iKey].codePoint;
        prgKeys[iKey].VirtualKey = rgStates[iKey].virtualKey;
        prgKeys[iKey].bIsDeadKey = rgStates[iKey].isDeadKey ? 1 : 0;
    }

    return cCount;
}

uint32_t GameInputSession::ReadingGetControllerAxisCount(GameInputReadingHandle reading)
{
    if (reading == nullptr)
    {
        return 0;
    }

    return static_cast<IGameInputReading*>(reading)->GetControllerAxisCount();
}

uint32_t GameInputSession::ReadingGetControllerAxisStates(GameInputReadingHandle reading, uint32_t cCapacity, float* rgflAxisValues)
{
    std::vector<float> rgValues;

    if (reading == nullptr || rgflAxisValues == nullptr || cCapacity == 0)
    {
        return 0;
    }

    uint32_t cCount = static_cast<IGameInputReading*>(reading)->GetControllerAxisCount();
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    rgValues.resize(cCount, 0.0f);
    cCount = static_cast<IGameInputReading*>(reading)->GetControllerAxisState(cCount, rgValues.data());
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    for (uint32_t iAxis = 0; iAxis < cCount; iAxis++)
    {
        rgflAxisValues[iAxis] = rgValues[iAxis];
    }

    return cCount;
}

uint32_t GameInputSession::ReadingGetControllerButtonCount(GameInputReadingHandle reading)
{
    if (reading == nullptr)
    {
        return 0;
    }

    return static_cast<IGameInputReading*>(reading)->GetControllerButtonCount();
}

static constexpr uint32_t kControllerButtonStateCapacity = 16;

uint32_t GameInputSession::ReadingGetControllerButtonStates(GameInputReadingHandle reading, uint32_t cCapacity, int* rgButtonStates)
{
    bool rgStates[kControllerButtonStateCapacity];

    if (reading == nullptr || rgButtonStates == nullptr || cCapacity == 0)
    {
        return 0;
    }

    uint32_t cCount = static_cast<IGameInputReading*>(reading)->GetControllerButtonCount();
    if (cCount > kControllerButtonStateCapacity)
    {
        cCount = kControllerButtonStateCapacity;
    }
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    cCount = static_cast<IGameInputReading*>(reading)->GetControllerButtonState(cCount, rgStates);
    if (cCount > kControllerButtonStateCapacity)
    {
        cCount = kControllerButtonStateCapacity;
    }
    if (cCount > cCapacity)
    {
        cCount = cCapacity;
    }

    for (uint32_t iButton = 0; iButton < cCount; iButton++)
    {
        rgButtonStates[iButton] = rgStates[iButton] ? 1 : 0;
    }

    return cCount;
}

int GameInputSession::ReadingGetGamepadState(GameInputReadingHandle reading, GameInputGamepadReading* ptState)
{
    GameInputGamepadState recGamepadState;

    if (reading == nullptr || ptState == nullptr)
    {
        return 0;
    }

    if (!static_cast<IGameInputReading*>(reading)->GetGamepadState(&recGamepadState))
    {
        return 0;
    }

    ptState->LeftThumbstickX = recGamepadState.leftThumbstickX;
    ptState->LeftThumbstickY = recGamepadState.leftThumbstickY;
    ptState->RightThumbstickX = recGamepadState.rightThumbstickX;
    ptState->RightThumbstickY = recGamepadState.rightThumbstickY;
    ptState->LeftTrigger = recGamepadState.leftTrigger;
    ptState->RightTrigger = recGamepadState.rightTrigger;
    ptState->Buttons = static_cast<uint32_t>(recGamepadState.buttons);

    return 1;
}

GameInputReadingHandle GameInputSession::DrainReadings(GameInputDeviceKind kind, GameInputDeviceHandle device,
                                                       GameInputReadingHandle referenceReading,
                                                       PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext,
                                                       int* pbOverrun) const
{
    std::vector<IGameInputReading*> rgReadings;
    bool bOverrun = false;

    if (pbOverrun != nullptr)
    {
        *pbOverrun = 0;
    }

    if (m_pGameInput == nullptr || pfnReading == nullptr)
    {
        return nullptr;
    }

    if (referenceReading == nullptr)
    {
        GameInputReadingHandle pSeedReading = AcquireCurrentReading(kind, device);
        if (pSeedReading == nullptr)
        {
            return nullptr;
        }

        pfnReading(kind, pSeedReading, pvContext, 0);
        return pSeedReading;
    }

    IGameInput* pGameInput = static_cast<IGameInput*>(m_pGameInput);
    GameInputKind eKind = static_cast<GameInputKind>(kind);
    IGameInputDevice* pDevice = static_cast<IGameInputDevice*>(device);

    IGameInputReading* pPosition = static_cast<IGameInputReading*>(referenceReading);
    bool bPositionIsOwned = false;
    int cSteps = 0;

    while (cSteps < GAMEINPUT_MAX_DRAIN_READINGS)
    {
        IGameInputReading* pNextReading = nullptr;
        HRESULT hr = pGameInput->GetNextReading(pPosition, eKind, pDevice, &pNextReading);

        if (hr == GAMEINPUT_E_READING_NOT_FOUND)
        {
            break;
        }

        if (FAILED(hr))
        {
            bOverrun = true;
            break;
        }

        cSteps++;

        if ((pNextReading->GetInputKind() & eKind) == 0)
        {
            if (bPositionIsOwned)
            {
                ReleaseReading(static_cast<GameInputReadingHandle>(pPosition));
            }
            pPosition = pNextReading;
            bPositionIsOwned = true;
            continue;
        }

        rgReadings.push_back(pNextReading);
        pPosition = pNextReading;
        bPositionIsOwned = true;
    }

    const size_t cReadings = rgReadings.size();
    for (size_t iReading = 0; iReading < cReadings; iReading++)
    {
        const int bReadingOverrun = (bOverrun && iReading + 1 == cReadings) ? 1 : 0;
        pfnReading(kind, static_cast<GameInputReadingHandle>(rgReadings[iReading]), pvContext, bReadingOverrun);
    }

    for (size_t iReading = 0; iReading + 1 < cReadings; iReading++)
    {
        ReleaseReading(static_cast<GameInputReadingHandle>(rgReadings[iReading]));
    }

    if (cReadings != 0)
    {
        if (pbOverrun != nullptr)
        {
            *pbOverrun = bOverrun ? 1 : 0;
        }
        return static_cast<GameInputReadingHandle>(rgReadings[cReadings - 1]);
    }

    if (bPositionIsOwned)
    {
        if (pbOverrun != nullptr)
        {
            *pbOverrun = bOverrun ? 1 : 0;
        }
        return static_cast<GameInputReadingHandle>(pPosition);
    }

    if (pbOverrun != nullptr)
    {
        *pbOverrun = bOverrun ? 1 : 0;
    }
    return nullptr;
}

int GameInputSession::AddReadingCallback(GameInputDeviceKind kind, GameInputDeviceHandle device,
                                         PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext, GameInputCallbackToken* ptToken)
{
    if (ptToken != nullptr)
    {
        *ptToken = GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE;
    }

    if (m_pGameInput == nullptr || pfnReading == nullptr || ptToken == nullptr)
    {
        return 0;
    }

    GameInputCallbackToken token = RegisterGameInputCallback(static_cast<IGameInput*>(m_pGameInput), *this, kind,
                                                             pfnReading, nullptr, device, pvContext);
    if (token == GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE)
    {
        return 0;
    }

    *ptToken = token;
    return 1;
}

int GameInputSession::AddDeviceCallback(GameInputDeviceKind kind, PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice, void* pvContext, GameInputCallbackToken* ptToken)
{
    if (ptToken != nullptr)
    {
        *ptToken = GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE;
    }

    if (m_pGameInput == nullptr || pfnDevice == nullptr || ptToken == nullptr)
    {
        return 0;
    }

    GameInputCallbackToken token = RegisterGameInputCallback(static_cast<IGameInput*>(m_pGameInput), *this, kind,
                                                             nullptr, pfnDevice, nullptr, pvContext);
    if (token == GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE)
    {
        return 0;
    }

    *ptToken = token;
    return 1;
}

void GameInputSession::RemoveCallback(GameInputCallbackToken token)
{
    CallbackMap* ptCallbacks = static_cast<CallbackMap*>(m_pvCallbackMap);

    if (m_pGameInput == nullptr || token == GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE)
    {
        return;
    }

    EnterCriticalSection(&m_recLock);
    ptCallbacks->erase(token);
    LeaveCriticalSection(&m_recLock);

    static_cast<IGameInput*>(m_pGameInput)->UnregisterCallback(token);
}

void GameInputSession::AddCallbackEntry(GameInputCallbackToken token, const RegisteredCallback* ptEntry)
{
    CallbackMap* ptCallbacks = static_cast<CallbackMap*>(m_pvCallbackMap);

    EnterCriticalSection(&m_recLock);
    (*ptCallbacks)[token] = *ptEntry;
    LeaveCriticalSection(&m_recLock);
}

void GameInputSession::FindReadingCallback(GameInputCallbackToken token, PFN_GAMEINPUT_READING_CALLBACK* ppfnReading, GameInputDeviceKind* peKind)
{
    CallbackMap* ptCallbacks = static_cast<CallbackMap*>(m_pvCallbackMap);

    *ppfnReading = nullptr;
    *peKind = GameInputDeviceKindKeyboard;

    EnterCriticalSection(&m_recLock);
    CallbackMap::iterator itCallback = ptCallbacks->find(token);
    if (itCallback != ptCallbacks->end() && itCallback->second.ReadingCallback != nullptr)
    {
        *ppfnReading = itCallback->second.ReadingCallback;
        *peKind = itCallback->second.Kind;
    }
    LeaveCriticalSection(&m_recLock);
}

void GameInputSession::FindDeviceCallback(GameInputCallbackToken token, PFN_GAMEINPUT_DEVICE_CALLBACK* ppfnDevice, GameInputDeviceKind* peKind)
{
    CallbackMap* ptCallbacks = static_cast<CallbackMap*>(m_pvCallbackMap);

    *ppfnDevice = nullptr;
    *peKind = GameInputDeviceKindKeyboard;

    EnterCriticalSection(&m_recLock);
    CallbackMap::iterator itCallback = ptCallbacks->find(token);
    if (itCallback != ptCallbacks->end() && itCallback->second.DeviceCallback != nullptr)
    {
        *ppfnDevice = itCallback->second.DeviceCallback;
        *peKind = itCallback->second.Kind;
    }
    LeaveCriticalSection(&m_recLock);
}


int GameInput_Initialize()
{
    return GameInputSession::Default().AddReference() != 0 ? 1 : 0;
}

void GameInput_Shutdown()
{
    GameInputSession::Default().ReleaseReference();
}

int GameInput_GetReferenceCount()
{
    return GameInputSession::Default().GetReferenceCount();
}

uint64_t GameInput_GetCurrentTimestamp()
{
    return GameInputSession::Default().GetCurrentTimestamp();
}

int GameInput_AcquireDevice(GameInputDeviceKind eKind, const GUID* pvInterfaceClassGuid, GameInputDeviceHandle* ppDevice)
{
    const GUID* pvFallbackClass = pvInterfaceClassGuid;

    if (ppDevice == nullptr)
    {
        return 0;
    }

    if (pvFallbackClass == nullptr && eKind == GameInputDeviceKindKeyboard)
    {
        pvFallbackClass = &recKeyboardDeviceInterfaceClass;
    }

    *ppDevice = GameInputSession::Default().AcquireDevice(eKind, pvFallbackClass);
    return *ppDevice != nullptr ? 1 : 0;
}

void GameInput_ReleaseDevice(GameInputDeviceHandle pDevice)
{
    GameInputSession::Default().ReleaseDevice(pDevice);
}

GameInputDeviceState GameInput_GetDeviceState(GameInputDeviceHandle pDevice)
{
    return GameInputSession::Default().GetDeviceState(pDevice);
}

GameInputReadingHandle GameInput_AcquireCurrentReading(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice)
{
    return GameInputSession::Default().AcquireCurrentReading(eKind, pDevice);
}

GameInputReadingHandle GameInput_AcquireNextReading(GameInputReadingHandle pReading, GameInputDeviceKind eKind, GameInputDeviceHandle pDevice)
{
    return GameInputSession::Default().AcquireNextReading(pReading, eKind, pDevice);
}

GameInputReadingHandle GameInput_AcquirePreviousReading(GameInputReadingHandle pReading, GameInputDeviceKind eKind, GameInputDeviceHandle pDevice)
{
    return GameInputSession::Default().AcquirePreviousReading(pReading, eKind, pDevice);
}

uint64_t GameInput_GetReadingTimestamp(GameInputReadingHandle pReading)
{
    return GameInputSession::Default().GetReadingTimestamp(pReading);
}

void GameInput_ReleaseReading(GameInputReadingHandle pReading)
{
    GameInputSession::Default().ReleaseReading(pReading);
}

uint32_t GameInput_ReadingGetKeyCount(GameInputReadingHandle pReading)
{
    return GameInputSession::Default().ReadingGetKeyCount(pReading);
}

uint32_t GameInput_ReadingGetKeyStates(GameInputReadingHandle pReading, uint32_t cCapacity, GameInputKeyReading* prgKeys)
{
    return GameInputSession::Default().ReadingGetKeyStates(pReading, cCapacity, prgKeys);
}

GameInputDeviceHandle GameInput_ReadingGetDevice(GameInputReadingHandle pReading)
{
    return GameInputSession::Default().ReadingGetDevice(pReading);
}

uint32_t GameInput_ReadingGetControllerAxisCount(GameInputReadingHandle pReading)
{
    return GameInputSession::Default().ReadingGetControllerAxisCount(pReading);
}

uint32_t GameInput_ReadingGetControllerAxisStates(GameInputReadingHandle pReading, uint32_t cCapacity, float* rgflAxisValues)
{
    return GameInputSession::Default().ReadingGetControllerAxisStates(pReading, cCapacity, rgflAxisValues);
}

uint32_t GameInput_ReadingGetControllerButtonCount(GameInputReadingHandle pReading)
{
    return GameInputSession::Default().ReadingGetControllerButtonCount(pReading);
}

uint32_t GameInput_ReadingGetControllerButtonStates(GameInputReadingHandle pReading, uint32_t cCapacity, int* rgButtonStates)
{
    return GameInputSession::Default().ReadingGetControllerButtonStates(pReading, cCapacity, rgButtonStates);
}

int GameInput_ReadingGetGamepadState(GameInputReadingHandle pReading, GameInputGamepadReading* ptState)
{
    return GameInputSession::Default().ReadingGetGamepadState(pReading, ptState);
}

GameInputReadingHandle GameInput_DrainReadings(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice,
                                               GameInputReadingHandle pReferenceReading,
                                               PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext,
                                               int* pbOverrun)
{
    return GameInputSession::Default().DrainReadings(eKind, pDevice, pReferenceReading, pfnReading, pvContext, pbOverrun);
}

int GameInput_AddReadingCallback(GameInputDeviceKind eKind, GameInputDeviceHandle pDevice,
                                 PFN_GAMEINPUT_READING_CALLBACK pfnReading, void* pvContext, GameInputCallbackToken* ptToken)
{
    return GameInputSession::Default().AddReadingCallback(eKind, pDevice, pfnReading, pvContext, ptToken);
}

int GameInput_AddDeviceCallback(GameInputDeviceKind eKind, PFN_GAMEINPUT_DEVICE_CALLBACK pfnDevice, void* pvContext, GameInputCallbackToken* ptToken)
{
    return GameInputSession::Default().AddDeviceCallback(eKind, pfnDevice, pvContext, ptToken);
}

void GameInput_RemoveCallback(GameInputCallbackToken token)
{
    GameInputSession::Default().RemoveCallback(token);
}

