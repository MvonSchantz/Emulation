
#include "pch.h"
#include "KeyboardEmulation.h"

#include <Windows.h>
#include <commctrl.h>
#include <string.h>

#pragma comment(lib, "user32")
#pragma comment(lib, "comctl32")

#define KEYBOARD_RAW_INPUT_USAGE_PAGE 0x01
#define KEYBOARD_RAW_INPUT_USAGE 0x06

#define KEYBOARD_RAW_INPUT_SUBCLASS_ID 0x524B

KeyboardEmulator::KeyboardEmulator()
{
    m_iReferenceCount = 0;
    m_bHasAttachedBlock = 0;
    m_pRegisteredTargetWindow = nullptr;
    m_pSubclassWindow = nullptr;
    m_pOriginalWindowProcedure = nullptr;

    memset(&m_recBlock, 0, sizeof(m_recBlock));
    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));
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
    m_iReferenceCount++;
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
        Detach();
        RemoveTargetSubclass();

        if (m_pRegisteredTargetWindow != nullptr)
        {
            RAWINPUTDEVICE recRawInputDevice;

            memset(&recRawInputDevice, 0, sizeof(recRawInputDevice));
            recRawInputDevice.usUsagePage = KEYBOARD_RAW_INPUT_USAGE_PAGE;
            recRawInputDevice.usUsage = KEYBOARD_RAW_INPUT_USAGE;
            recRawInputDevice.dwFlags = RIDEV_REMOVE;
            recRawInputDevice.hwndTarget = nullptr;

            (void)RegisterRawInputDevices(&recRawInputDevice, 1, sizeof(recRawInputDevice));
            m_pRegisteredTargetWindow = nullptr;
        }
    }
}

void KeyboardEmulator::InstallTargetSubclass(HWND pTargetWindow)
{
    if (m_pSubclassWindow != nullptr && m_pSubclassWindow == static_cast<void*>(pTargetWindow))
    {
        return;
    }

    RemoveTargetSubclass();

    m_pOriginalWindowProcedure = reinterpret_cast<void*>(
        GetWindowLongPtrW(pTargetWindow, GWLP_WNDPROC));

    if (SetWindowSubclass(pTargetWindow, &KeyboardEmulator::RawInputSubclassProc,
                          KEYBOARD_RAW_INPUT_SUBCLASS_ID, reinterpret_cast<DWORD_PTR>(this)) == 0)
    {
        m_pOriginalWindowProcedure = nullptr;
        return;
    }

    m_pSubclassWindow = static_cast<void*>(pTargetWindow);
}

void KeyboardEmulator::RemoveTargetSubclass()
{
    if (m_pSubclassWindow == nullptr)
    {
        return;
    }

    (void)RemoveWindowSubclass(static_cast<HWND>(m_pSubclassWindow), &KeyboardEmulator::RawInputSubclassProc,
                               KEYBOARD_RAW_INPUT_SUBCLASS_ID);
    m_pSubclassWindow = nullptr;
    m_pOriginalWindowProcedure = nullptr;
}

LRESULT CALLBACK KeyboardEmulator::RawInputSubclassProc(HWND pWindow, UINT uMessage, WPARAM wParam,
                                                        LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRef)
{
    (void)uIdSubclass;

    KeyboardEmulator* pEmulator = reinterpret_cast<KeyboardEmulator*>(dwRef);

    if (uMessage == WM_INPUT && pEmulator != nullptr)
    {
        pEmulator->ApplyRawInputMessage(reinterpret_cast<void*>(lParam));
        return DefWindowProcW(pWindow, uMessage, wParam, lParam);
    }

    if (pEmulator != nullptr && pEmulator->m_pOriginalWindowProcedure != nullptr)
    {
        return CallWindowProcW(reinterpret_cast<WNDPROC>(pEmulator->m_pOriginalWindowProcedure),
                               pWindow, uMessage, wParam, lParam);
    }

    return DefWindowProcW(pWindow, uMessage, wParam, lParam);
}

void* KeyboardEmulator::GetRegisteredTargetWindow() const
{
    return m_pRegisteredTargetWindow;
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

    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));

    return TRUE;
}

void KeyboardEmulator::Detach()
{
    memset(&m_recBlock, 0, sizeof(m_recBlock));
    m_bHasAttachedBlock = 0;

    memset(m_rgullKeyScanCode, 0, sizeof(m_rgullKeyScanCode));
}

void KeyboardEmulator::DrainReadings()
{
    MSG recMessage;
    HWND pTargetWindow = GetForegroundWindow();
    DWORD dwForegroundProcessId = 0;
    DWORD dwCreatingThreadId = GetWindowThreadProcessId(pTargetWindow, &dwForegroundProcessId);

    if (pTargetWindow == nullptr || dwForegroundProcessId != GetCurrentProcessId())
    {
        return;
    }

    if (dwCreatingThreadId != GetCurrentThreadId())
    {
        return;
    }

    if (m_pRegisteredTargetWindow != nullptr && !IsWindow(static_cast<HWND>(m_pRegisteredTargetWindow)))
    {
        m_pRegisteredTargetWindow = nullptr;
        RemoveTargetSubclass();
    }

    if (pTargetWindow != m_pRegisteredTargetWindow)
    {
        InstallTargetSubclass(pTargetWindow);

        RAWINPUTDEVICE recRawInputDevice;

        memset(&recRawInputDevice, 0, sizeof(recRawInputDevice));
        recRawInputDevice.usUsagePage = KEYBOARD_RAW_INPUT_USAGE_PAGE;
        recRawInputDevice.usUsage = KEYBOARD_RAW_INPUT_USAGE;
        recRawInputDevice.dwFlags = 0;
        recRawInputDevice.hwndTarget = pTargetWindow;

        if (RegisterRawInputDevices(&recRawInputDevice, 1, sizeof(recRawInputDevice)) == 0)
        {
            RemoveTargetSubclass();
            return;
        }

        m_pRegisteredTargetWindow = pTargetWindow;
    }

    while (PeekMessageW(&recMessage, pTargetWindow, WM_INPUT, WM_INPUT, PM_REMOVE))
    {
        ApplyRawInputMessage(reinterpret_cast<void*>(recMessage.lParam));
        (void)DefWindowProcW(pTargetWindow, recMessage.message, recMessage.wParam, recMessage.lParam);
    }
}

void KeyboardEmulator::Pump()
{
    DrainReadings();
}

void KeyboardEmulator::ApplyRawInputMessage(void* pvRawInputHandle)
{
    HRAWINPUT pRawInputHandle = static_cast<HRAWINPUT>(pvRawInputHandle);
    UINT cbSize = 0;
    BYTE rgData[sizeof(RAWINPUT)];
    RAWINPUT* pRawInput = reinterpret_cast<RAWINPUT*>(rgData);

    if (GetRawInputData(pRawInputHandle, RID_INPUT, nullptr, &cbSize, (UINT)sizeof(RAWINPUTHEADER)) != 0)
    {
        return;
    }

    if (cbSize == 0 || cbSize > sizeof(rgData))
    {
        return;
    }

    if (GetRawInputData(pRawInputHandle, RID_INPUT, rgData, &cbSize, (UINT)sizeof(RAWINPUTHEADER)) != cbSize)
    {
        return;
    }

    if (pRawInput->header.dwType == RIM_TYPEKEYBOARD)
    {
        ApplyKeyboardEvent(pRawInput->data.keyboard.MakeCode, pRawInput->data.keyboard.Flags);
    }
}

void KeyboardEmulator::ApplyKeyboardEvent(unsigned short bMakeCode, unsigned short bFlags)
{
    unsigned short bPrefix = 0;
    unsigned short bScanCode;
    int iKeyIndex;

    if (bMakeCode == 0 ||
        bMakeCode == KEYBOARD_OVERRUN_MAKE_CODE ||
        bMakeCode == 0xE0 ||
        bMakeCode == 0xE1)
    {
        return;
    }

    if ((bFlags & RI_KEY_E0) != 0)
    {
        bPrefix = 0xE0;
    }
    else if ((bFlags & RI_KEY_E1) != 0)
    {
        bPrefix = 0xE1;
    }

    bScanCode = (unsigned short)(((unsigned short)bPrefix << 8) | (bMakeCode & 0x7F));

    iKeyIndex = GetKeyIndexFromScanCode(bScanCode);
    if (iKeyIndex < 0)
    {
        return;
    }

    ApplyKeyEdge(iKeyIndex, bScanCode, (bFlags & RI_KEY_BREAK) != 0 ? 0 : 1);
}

void KeyboardEmulator::ApplyKeyEdge(int iKeyIndex, uint32_t ulScanCode, int bDown)
{
    WriteKeyState(iKeyIndex, bDown != FALSE ? KEYBOARD_KEY_STATE_DOWN : KEYBOARD_KEY_STATE_UP);

    if (bDown == FALSE)
    {
        return;
    }

    m_rgullKeyScanCode[iKeyIndex] = ulScanCode;

    if (iKeyIndex == KEYBOARD_CAPS_LOCK_SCAN_CODE)
    {
        if (m_bHasAttachedBlock != 0 && m_recBlock.pbCapsLockState != nullptr)
        {
            *(m_recBlock.pbCapsLockState) = static_cast<unsigned char>(*(m_recBlock.pbCapsLockState) == 0 ? 1 : 0);
        }
    }
    else if (iKeyIndex == KEYBOARD_SCROLL_LOCK_SCAN_CODE)
    {
        if (m_bHasAttachedBlock != 0 && m_recBlock.pbScrollLockState != nullptr)
        {
            *(m_recBlock.pbScrollLockState) = static_cast<unsigned char>(*(m_recBlock.pbScrollLockState) == 0 ? 1 : 0);
        }
    }
    else if (iKeyIndex == KEYBOARD_NUM_LOCK_SCAN_CODE)
    {
        if (m_bHasAttachedBlock != 0 && m_recBlock.pbNumLockState != nullptr)
        {
            *(m_recBlock.pbNumLockState) = static_cast<unsigned char>(*(m_recBlock.pbNumLockState) == 0 ? 1 : 0);
        }
    }

    if (m_bHasAttachedBlock && m_recBlock.pbLastScanCode != nullptr)
    {
        *(m_recBlock.pbLastScanCode) = static_cast<unsigned char>(iKeyIndex);
    }
}

int KeyboardEmulator::InjectKeyState(int iKeyIndex, int bDown)
{
    if (iKeyIndex < 0 || iKeyIndex >= KEYBOARD_MAX_KEY_STATES)
    {
        return 0;
    }

    ApplyKeyEdge(iKeyIndex, static_cast<uint32_t>(iKeyIndex), bDown != 0 ? 1 : 0);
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

int KeyboardEmulator::GetKeyIndexFromScanCode(uint32_t ulScanCode)
{
    switch (ulScanCode)
    {
		case 0xE01C:
    	case 0xE01D:
		case 0xE035:
        case 0xE038:
		case 0xE048:
		case 0xE04B:
		case 0xE04D:
        case 0xE050:
		case 0xE052:
		case 0xE053:
		case 0xE047:
		case 0xE04F:
		case 0xE049:
		case 0xE051:
            return static_cast<int>(ulScanCode & 0xFF);

		case 0xE02A:
			return -1;
    }

    int iKeyIndex = static_cast<int>(ulScanCode & 0xFF);

    if (iKeyIndex == 0 || iKeyIndex >= KEYBOARD_MAX_KEY_STATES)
    {
        return -1;
    }

    return iKeyIndex;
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

int Keyboard_GetKeyIndexFromScanCode(uint32_t ulScanCode)
{
    return KeyboardEmulator::GetKeyIndexFromScanCode(ulScanCode);
}
