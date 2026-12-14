#pragma once

#include <Windows.h>
#include <stdint.h>

#define KEYBOARD_API

#define KEYBOARD_MAX_KEY_STATES 128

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

#ifdef __cplusplus

class KeyboardEmulator
{
public:
    static KeyboardEmulator& Default();

    int AddReference();
    void ReleaseReference();
    int GetReferenceCount() const;

    void* GetRegisteredTargetWindow() const;

    int Attach(const KeyboardStateBlock* ptBlock);
    void Detach();

    void Pump();
    void DrainReadings();

    int InjectKeyState(int iKeyIndex, int bDown);

    void ClearKeyStates() const;

    int GetKeyState(int iKeyIndex) const;

    // 0xE0
    uint64_t GetKeyScanCode(int iKeyIndex) const;

    static int GetKeyIndexFromScanCode(uint32_t ulScanCode);

    KeyboardEmulator(const KeyboardEmulator&) = delete;
    KeyboardEmulator& operator=(const KeyboardEmulator&) = delete;

public:
    KeyboardEmulator();
    ~KeyboardEmulator();

private:
    static LRESULT CALLBACK RawInputSubclassProc(HWND pWindow, UINT uMessage, WPARAM wParam, LPARAM lParam,
                                                  UINT_PTR uIdSubclass, DWORD_PTR dwRef);
    void InstallTargetSubclass(HWND pTargetWindow);
    void RemoveTargetSubclass();

    void ApplyRawInputMessage(void* pvRawInputHandle);

    void ApplyKeyboardEvent(unsigned short bMakeCode, unsigned short bFlags);

    void ApplyKeyEdge(int iKeyIndex, uint32_t ulScanCode, int bDown);

    int WriteKeyState(int iKeyIndex, int iKeyState) const;

    void* m_pRegisteredTargetWindow;

    void* m_pSubclassWindow;

    void* m_pOriginalWindowProcedure;

    int m_iReferenceCount;
    int m_bHasAttachedBlock;
    KeyboardStateBlock m_recBlock;

    uint64_t m_rgullKeyScanCode[KEYBOARD_MAX_KEY_STATES];
};

extern "C" {
#endif


KEYBOARD_API int Keyboard_Initialize(void);
KEYBOARD_API void Keyboard_Shutdown(void);
KEYBOARD_API int Keyboard_GetReferenceCount(void);

KEYBOARD_API int Keyboard_Attach(const KeyboardStateBlock* ptBlock);
KEYBOARD_API void Keyboard_Detach(void);

KEYBOARD_API void Keyboard_Pump(void);
KEYBOARD_API void Keyboard_DrainReadings(void);

KEYBOARD_API int Keyboard_InjectKeyState(int iKeyIndex, int bDown);
KEYBOARD_API void Keyboard_ClearKeyStates(void);
KEYBOARD_API int Keyboard_GetKeyState(int iKeyIndex);
KEYBOARD_API uint64_t Keyboard_GetKeyScanCode(int iKeyIndex);
KEYBOARD_API int Keyboard_GetKeyIndexFromScanCode(uint32_t ulScanCode);

#ifdef __cplusplus
}
#endif
