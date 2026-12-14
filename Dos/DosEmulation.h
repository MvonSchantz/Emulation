#pragma once

#include <stdint.h>
#include <stdio.h>
#include <Windows.h>

#ifdef __cplusplus
#include <vector>
#endif

#define DOS_API

#define DOS_NOINLINE __declspec(noinline)
#define DOS_NORETURN __declspec(noreturn)

#define DOS_MEMORY_PARAGRAPH_SIZE 16

#pragma pack(push, 1)

struct DosRegisters
{
    uintptr_t Eax;
    uintptr_t Ebx;
    uintptr_t Ecx;
    uintptr_t Edx;
    uintptr_t Esi;
    uintptr_t Edi;
    unsigned int Cflag;
};

struct DosSegments
{
    uintptr_t Es, Cs, Ss, Ds, Fs, Gs;
};

struct dpmi_meminfo_t
{
    int dwTotalPhysicalPages;  // 0x00
    int dwTotalFreePhysicalPages;  // 0x04
    int dwTotalVirtualPages;  // 0x08
    int dwTotalFreeVirtualPages;  // 0x0C
    int dwPageSize;  // 0x10
    int dwRealModeEntryAddress;  // 0x14
    int dwMaxUnlockedLinearRegion;  // 0x18
    int dwMinUnlockedLinearRegion;  // 0x1C
    int dwRealModeEntryInfo;  // 0x20
    int dwReserved1;  // 0x24
    int dwReserved2;  // 0x28
    int dwReserved3;  // 0x2C
};


struct DPMI_REAL_MODE_REGS
{
    uintptr_t EDI;
    uintptr_t ESI;
    uintptr_t EBP;
    uintptr_t reserved_by_system;
    uintptr_t EBX;
    uintptr_t EDX;
    uintptr_t ECX;
    uintptr_t EAX;
    unsigned short flags;
    unsigned short ES;
    unsigned short DS;
    unsigned short FS;
    unsigned short GS;
    unsigned short IP;
    unsigned short CS;
    unsigned short SP;
    unsigned short SS;
};


#pragma pack(pop)


#define DOS_COOPERATIVE_MIN_STACK_SIZE 16384

#define DOS_COOPERATIVE_NAME_SIZE 32

struct DosCooperativeRecord
{
    uintptr_t Ebx;
    uintptr_t Ecx;
    uintptr_t Edx;
    uintptr_t Esi;
    uintptr_t Edi;
    uintptr_t Ebp;
    uintptr_t Esp;
    uintptr_t Eip;
#if defined(_WIN64)
    uintptr_t R12;
    uintptr_t R13;
    uintptr_t R14;
    uintptr_t R15;
#endif
};

struct DosCooperativeContext;

#define _DISK_RESET     0
#define _DISK_STATUS    1
#define _DISK_READ      2
#define _DISK_WRITE     3
#define _DISK_VERIFY    4
#define _DISK_FORMAT    5

#define _PRINTER_WRITE  0
#define _PRINTER_INIT   1
#define _PRINTER_STATUS 2

#define DOS_PRINTER_STATUS_TIMEOUT       0x80
#define DOS_PRINTER_STATUS_NOT_SELECTED  0x40
#define DOS_PRINTER_STATUS_OUT_OF_PAPER  0x20
#define DOS_PRINTER_STATUS_ACKNOWLEDGE   0x10
#define DOS_PRINTER_STATUS_NOT_ENABLED   0x08
#define DOS_PRINTER_STATUS_IO_ERROR      0x04
#define DOS_PRINTER_STATUS_SELECTED      0x02
#define DOS_PRINTER_STATUS_ACK_NEGATIVE  0x01

#define DOS_SHIFT_FLAG_RIGHT_SHIFT  0x01
#define DOS_SHIFT_FLAG_LEFT_SHIFT   0x02
#define DOS_SHIFT_FLAG_CONTROL      0x04
#define DOS_SHIFT_FLAG_ALT          0x08
#define DOS_SHIFT_FLAG_INSERT       0x10
#define DOS_SHIFT_FLAG_CAPS_LOCK    0x20
#define DOS_SHIFT_FLAG_NUM_LOCK     0x40
#define DOS_SHIFT_FLAG_SCROLL_LOCK  0x80

#ifdef __cplusplus

class DosMachine
{
public:
    DosMachine();

    static DosMachine& Default();

    void Reset();

    int Interrupt(int intNo, struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs);

    void ReadSegments(struct DosSegments* segregs);

    void SetEquipmentList(unsigned short word);
    unsigned short GetEquipmentList() const;

    void SetGamePort(int bPresent);
    int GetGamePort() const;

    void SetBiosShiftFlags(unsigned char bFlags);
    unsigned char GetBiosShiftFlags() const;

    void SetBiosLightPenPosition(unsigned short wPosition);
    unsigned short GetBiosLightPenPosition() const;

    void SetDosVersion(int iMajor, int iMinor);
    void GetDosVersion(int* piMajor, int* piMinor) const;

    void SetInstalledDos(unsigned char bAl);
    unsigned char GetInstalledDos() const;

    void SetCountryCode(unsigned char bCode);
    unsigned char GetCountryCode() const;

    void SetDpmiVersion(int iMajor, int iMinor, int bPresent);
    void GetDpmiVersion(int* piMajor, int* iMinor, int* pbPresent) const;

    void SetRealModeInterface(int dwEntryAddress, int dwEntryInfo);
    void GetRealModeInterface(int* pdwEntryAddress, int* pdwEntryInfo) const;

    void SetMouseDriver(int bPresent);
    int GetMouseDriver() const;

    void SetPs2DeviceId(unsigned char bId);
    unsigned char GetPs2DeviceId() const;

    void SetJoystick(int bPresent, int iLeftX, int iLeftY, int iRightX, int iRightY);
    void GetJoystick(int* pbPresent, int* piLeftX, int* piLeftY, int* piRightX, int* piRightY) const;

    void SetPrinterPortFile(int iPort, const char* strFileName);
    const char* GetPrinterPortFile(int iPort) const;

    // 0x00
    // 0x80
    void SetFloppyPresent(int iDrive, int bPresent);
    int GetFloppyPresent(int iDrive) const;

    // 0x80
    // 0x81
    // 0x20
    void SetVerifyStatus(int iDrive, unsigned char bStatus);
    unsigned char GetVerifyStatus(int iDrive) const;

    void SetNetworkRedirector(int bPresent);
    int GetNetworkRedirector() const;

    void SetVideoRom(const unsigned char* pvRom, int iLength);

    int ScanVideoRom(const char* strSignature) const;

    void SetRealModeVector(int iIndex, unsigned short wValue);
    unsigned short GetRealModeVector(int iIndex) const;

    void SetInterruptVector(int iVector, int dwOffset, unsigned short wSegment);
    void GetInterruptVector(int iVector, int* pdwOffset, unsigned short* pwSegment) const;

    void SetCpuMhz(int iMhz);
    int GetCpuMhz() const;

    void SetInterruptContext(int iVector, void (*pHandler)(), unsigned int uiStackSize);

    struct DosCooperativeContext* ClearInterruptContext(int iVector);

    struct DosCooperativeContext* GetInterruptContext(int iVector) const;

    void RaiseInterrupt(int iVector);

    unsigned int GetPendingInterruptTicks(int iVector) const;

    void ServicePendingInterrupts();

private:
    int DiskInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs);

    int PrinterInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs);

    FILE* OpenPrinterPortFile(int iPort);

    int DosInterrupt(DosRegisters* inregs, DosRegisters* outregs, DosSegments* segregs);

    int ExtendedInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs);

    int DpmiInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs);

    unsigned short wEquipmentList;
    unsigned char bBiosShiftFlags;
    unsigned short wBiosLightPenPosition;
    int iDosMajor;
    int iDosMinor;
    unsigned char bInstalledDos;
    unsigned char bCountryCode;
    int iDpmiMajor;
    int iDpmiMinor;
    int bDpmiPresent;
    int dwRealModeEntryAddress;
    int dwRealModeEntryInfo;
    int bMouseDriver;
    unsigned char bPs2DeviceId;
    int bJoystickPresent;
    int iJoystickLeftX;
    int iJoystickLeftY;
    int iJoystickRightX;
    int iJoystickRightY;
    int bFloppyPresent[2];
    unsigned char bVerifyStatus[2];
    int bNetworkRedirector;

    const char* rgstrPrinterPortFile[4];
    FILE* rgpPrinterPortFile[4];
    std::vector<unsigned char> rgVideoRom;
    unsigned short rgRealModeVectors[32];
    int rgVectorOffset[256];
    unsigned short rgVectorSegment[256];
    int iCpuMhz;

    struct DosCooperativeContext* rgpInterruptContext[256];
    unsigned int rguiPendingInterruptTicks[256];
    int bServicingInterrupts;
};

class DosCooperative
{
public:
    static struct DosCooperativeContext* HostThread(const char* strName);

    static int IsHosted();

    static struct DosCooperativeContext* CreateContext(void (*pEntry)(), unsigned int uiStackSize, const char* strName);

    static void SwitchTo(struct DosCooperativeContext* pTarget);

    static void RunContext(struct DosCooperativeContext* pTarget);

    static struct DosCooperativeContext* CurrentContext();

    static void TerminateContext(struct DosCooperativeContext* pContext);

    static const char* ContextName(const struct DosCooperativeContext* pContext);
    static unsigned int ContextRunCount(const struct DosCooperativeContext* pContext);

    static DOS_NORETURN void ResumeContext(struct DosCooperativeContext* pTarget, const struct DosCooperativeRecord* pRecord, int iAnswer);

    static void MarkInterruptContext(struct DosCooperativeContext* pContext);

    static void SetReturnTarget(struct DosCooperativeContext* pContext, struct DosCooperativeContext* pReturnContext);

    static DOS_NOINLINE void SetLoopTop(struct DosCooperativeContext* pContext);
};

extern "C" {
#endif


DOS_API int Dos_Interrupt(int intNo, struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs);

DOS_API void Dos_ReadSegments(struct DosSegments* segregs);


DOS_API void Dos_GetDate(int* piYear, int* piMonth, int* piDay, int* piDayOfWeek);
DOS_API void Dos_GetTime(int* piHour, int* piMinute, int* piSecond, int* piHundredths);

DOS_API unsigned int Dos_GetTimerTick(void);

DOS_API void Dos_SetDrive(unsigned int drive, unsigned int* piDrives);


DOS_API int Dos_GetCpuMhz(void);


DOS_API void Dos_SetEquipmentList(unsigned short word);
DOS_API unsigned short Dos_GetEquipmentList(void);
DOS_API void Dos_SetGamePort(int bPresent);
DOS_API int Dos_GetGamePort(void);
DOS_API void Dos_SetBiosShiftFlags(unsigned char bFlags);
DOS_API unsigned char Dos_GetBiosShiftFlags(void);
DOS_API void Dos_SetBiosLightPenPosition(unsigned short wPosition);
DOS_API unsigned short Dos_GetBiosLightPenPosition(void);
DOS_API void Dos_SetDosVersion(int iMajor, int iMinor);
DOS_API void Dos_SetInstalledDos(unsigned char bAl);
DOS_API void Dos_SetCountryCode(unsigned char bCode);
DOS_API void Dos_SetDpmiVersion(int iMajor, int iMinor, int bPresent);
DOS_API void Dos_SetRealModeInterface(int dwEntryAddress, int dwEntryInfo);
DOS_API void Dos_GetRealModeInterface(int* pdwEntryAddress, int* pdwEntryInfo);
DOS_API void Dos_SetMouseDriver(int bPresent);
DOS_API void Dos_SetPs2DeviceId(unsigned char bId);
DOS_API void Dos_SetJoystick(int bPresent, int iLeftX, int iLeftY, int iRightX, int iRightY);
DOS_API void Dos_SetPrinterPortFile(int iPort, const char* strFileName);
DOS_API const char* Dos_GetPrinterPortFile(int iPort);
DOS_API void Dos_SetFloppyPresent(int iDrive, int bPresent);
DOS_API void Dos_SetVerifyStatus(int iDrive, unsigned char bStatus);
DOS_API void Dos_SetNetworkRedirector(int bPresent);
DOS_API void Dos_SetVideoRom(const unsigned char* pvRom, int iLength);
DOS_API int Dos_ScanVideoRom(const char* strSignature);
DOS_API void Dos_SetRealModeVector(int iIndex, unsigned short wValue);
DOS_API unsigned short Dos_GetRealModeVector(int iIndex);
DOS_API void Dos_SetInterruptVector(int iVector, int dwOffset, unsigned short wSegment);
DOS_API void Dos_GetInterruptVector(int iVector, int* pdwOffset, unsigned short* pwSegment);


DOS_API struct DosCooperativeContext* DosCooperativeHostThread(const char* strName);
DOS_API int DosCooperativeIsHosted(void);

DOS_API struct DosCooperativeContext* DosCooperativeCreateContext(void (*pEntry)(), unsigned int uiStackSize, const char* strName);
DOS_API void DosCooperativeSwitchTo(struct DosCooperativeContext* pTarget);
DOS_API void DosCooperativeRunContext(struct DosCooperativeContext* pTarget);
DOS_API struct DosCooperativeContext* DosCooperativeCurrentContext(void);
DOS_API void DosCooperativeTerminateContext(struct DosCooperativeContext* pContext);
DOS_API void DosCooperativeMarkInterruptContext(struct DosCooperativeContext* pContext);
DOS_API void DosCooperativeSetReturnTarget(struct DosCooperativeContext* pContext, struct DosCooperativeContext* pReturnContext);
DOS_API void DosCooperativeSetLoopTop(struct DosCooperativeContext* pContext);
DOS_API const char* DosCooperativeContextName(const struct DosCooperativeContext* pContext);
DOS_API unsigned int DosCooperativeContextRunCount(const struct DosCooperativeContext* pContext);

DOS_API DOS_NOINLINE int DosCooperativeCaptureRecord(struct DosCooperativeRecord* pRecord);
DOS_API DOS_NORETURN void DosCooperativeResumeRecord(const struct DosCooperativeRecord* pRecord, int iAnswer);

DOS_API DOS_NORETURN void DosCooperativeResumeContext(struct DosCooperativeContext* pTarget, const struct DosCooperativeRecord* pRecord, int iAnswer);

DOS_API void* DosCooperativeCurrentStackPointer(void);

DOS_API void Dos_SetInterruptContext(int iVector, void (*pHandler)(), unsigned int uiStackSize);
DOS_API struct DosCooperativeContext* Dos_ClearInterruptContext(int iVector);
DOS_API struct DosCooperativeContext* Dos_GetInterruptContext(int iVector);
DOS_API void Dos_RaiseInterrupt(int iVector);
DOS_API unsigned int Dos_GetPendingInterruptTicks(int iVector);
DOS_API void Dos_ServicePendingInterrupts(void);

DOS_API int Dos_StartInterruptTicker(int iVector, int iRateHz);
DOS_API void Dos_StopInterruptTicker(int iVector);
DOS_API int Dos_IsInterruptTickerRunning(int iVector);

#ifdef __cplusplus
}
#endif
