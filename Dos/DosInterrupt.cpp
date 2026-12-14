#include "pch.h"
#include "DosEmulation.h"

#include <string.h>

#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")


static constexpr unsigned short ciFlatSelector = 0x2B;

static constexpr int ciVectorCount = 256;

static constexpr int ciPrinterPortCount = 4;

static unsigned char LowByte(uintptr_t dwValue)
{
    return static_cast<unsigned char>(dwValue & 0xFF);
}

static unsigned char HighByte(uintptr_t dwValue)
{
    return static_cast<unsigned char>((dwValue >> 8) & 0xFF);
}

static unsigned int SetLowWord(uintptr_t dwValue, unsigned short wValue)
{
    return (dwValue & 0xFFFF0000u) | wValue;
}

static unsigned int SetLowByte(uintptr_t dwValue, unsigned char bValue)
{
    return (dwValue & 0xFFFFFF00u) | bValue;
}

static unsigned int SetHighByte(uintptr_t dwValue, unsigned char bValue)
{
    return (dwValue & 0xFFFF00FFu) | (static_cast<unsigned int>(bValue) << 8);
}

static int LowWord(uintptr_t dwValue)
{
    return static_cast<int>(dwValue & 0xFFFF);
}

int DosMachine::DiskInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs)
{
    unsigned int drive = LowByte(inregs->Edx);

    switch (HighByte(inregs->Eax))
    {
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    {
        unsigned char status;
        if (drive >= 0x80)
        {
            status = GetVerifyStatus(static_cast<int>(drive) - 0x80);
        }
        else
        {
            status = GetFloppyPresent(static_cast<int>(drive)) ? 0x00 : 0x20;
        }

        outregs->Eax = SetLowWord(outregs->Eax, static_cast<unsigned short>((status << 8) | 0x00));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x10:
    {
        outregs->Eax = SetLowWord(outregs->Eax, static_cast<unsigned short>((drive >= 0x80 ? 0x04 : 0x01) << 8));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x15:
    {
        unsigned char status = GetFloppyPresent(static_cast<int>(drive)) ? 0x08 : 0x00;
        outregs->Eax = SetLowWord(outregs->Eax, static_cast<unsigned short>((status << 8) | 0x00));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    default:
    {
        outregs->Eax = SetLowWord(outregs->Eax, 0x0100);
        outregs->Cflag = 1;
        return 0x0100;
    }
    }
}

FILE* DosMachine::OpenPrinterPortFile(int iPort)
{
    if ((iPort < 0) || (iPort >= ciPrinterPortCount))
    {
        return nullptr;
    }

    if (rgstrPrinterPortFile[iPort] == nullptr)
    {
        return nullptr;
    }

    if (rgpPrinterPortFile[iPort] == nullptr)
    {
        rgpPrinterPortFile[iPort] = fopen(rgstrPrinterPortFile[iPort], "ab");
    }

    return rgpPrinterPortFile[iPort];
}

int DosMachine::PrinterInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs)
{
    int iPort = LowByte(inregs->Edx);
    FILE* pPrinterFile = OpenPrinterPortFile(iPort);

    unsigned char bStatus = (pPrinterFile != nullptr) ? 0x90 : 0x88;

    switch (HighByte(inregs->Eax))
    {
    case 0x00:
    {
        if (pPrinterFile != nullptr)
        {
            fputc(LowByte(inregs->Eax), pPrinterFile);
            fflush(pPrinterFile);
        }
        break;
    }

    case 0x01:
    case 0x02:
    {
        break;
    }

    default:
    {
        break;
    }
    }

    outregs->Eax = SetHighByte(outregs->Eax, bStatus);
    outregs->Cflag = 0;
    return bStatus;
}

int DosMachine::DosInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs)
{
    int major;
    int minor;

    switch (HighByte(inregs->Eax))
    {
    case 0x0E:
    {
        outregs->Eax = SetLowWord(outregs->Eax, 0x0019);
        outregs->Cflag = 0;
        return 0x0019;
    }

    case 0x25:
    {
        SetInterruptVector(LowByte(inregs->Edx), static_cast<int>(inregs->Edx), static_cast<unsigned short>(inregs->Edx >> 16));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x2A:
    {
        SYSTEMTIME systemTime;
        GetLocalTime(&systemTime);

        outregs->Ecx = SetLowWord(outregs->Ecx, static_cast<unsigned short>((systemTime.wMonth << 8) | systemTime.wDay));
        outregs->Edx = SetLowWord(outregs->Edx, systemTime.wYear);
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x2C:
    {
        SYSTEMTIME systemTime;
        GetLocalTime(&systemTime);

        outregs->Ecx = SetLowWord(outregs->Ecx, static_cast<unsigned short>((systemTime.wMinute << 8) | systemTime.wSecond));
        outregs->Edx = SetLowWord(outregs->Edx, static_cast<unsigned short>((systemTime.wHour << 8) | (systemTime.wMilliseconds / 10)));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x30:
    {
        GetDosVersion(&major, &minor);
        outregs->Eax = SetLowWord(outregs->Eax, static_cast<unsigned short>((major << 8) | minor));
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x33:
    {
        if (LowByte(inregs->Eax) == 0x05)
        {
            outregs->Edx = SetLowByte(outregs->Edx, GetCountryCode());
            outregs->Cflag = 0;
            return LowWord(outregs->Eax);
        }

        outregs->Cflag = 1;
        return LowWord(outregs->Eax);
    }

    case 0x35:
    {
        int offset;
        unsigned short segment;
        GetInterruptVector(LowByte(inregs->Edx), &offset, &segment);

        outregs->Edx = static_cast<unsigned int>(offset);
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x48:
	{
        outregs->Eax = reinterpret_cast<uintptr_t>(_aligned_malloc(DOS_MEMORY_PARAGRAPH_SIZE * inregs->Ebx, DOS_MEMORY_PARAGRAPH_SIZE)) / DOS_MEMORY_PARAGRAPH_SIZE;
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
	}

    case 0x49:
    {
        auto ptr = reinterpret_cast<void*>((DOS_MEMORY_PARAGRAPH_SIZE * segregs->Es));
        size_t ptrSizeBlocks = _aligned_msize(ptr, DOS_MEMORY_PARAGRAPH_SIZE, 0) / DOS_MEMORY_PARAGRAPH_SIZE;

        if (inregs->Ebx == 0)
        {
            _aligned_free(ptr);
            outregs->Ebx = 0;
            outregs->Cflag = 0;
            return LowWord(outregs->Eax);
        }
        else if (inregs->Ebx <= ptrSizeBlocks)
        {
            outregs->Ebx = ptrSizeBlocks;
            outregs->Cflag = 0;
            return LowWord(outregs->Eax);
        } else
        {
            outregs->Cflag = 1;
            outregs->Eax = 8;
            outregs->Ebx = ptrSizeBlocks;
            return LowWord(outregs->Eax);
        }
    }

    default:
    {
#if defined(_DEBUG)
        __debugbreak();
#endif

        outregs->Cflag = 1;
        return LowWord(outregs->Eax);
    }
    }
}

int DosMachine::ExtendedInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs)
{
    switch (inregs->Eax & 0xFFFF)
    {
    case 0x1600:
    {
        outregs->Eax = SetLowByte(outregs->Eax, GetInstalledDos());
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x3000:
    {
        outregs->Eax = SetLowByte(outregs->Eax, GetInstalledDos());
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    case 0x7A00:
    {
        outregs->Eax = SetLowByte(outregs->Eax, GetNetworkRedirector() ? 0xFF : 0x00);
        outregs->Cflag = 0;
        return LowWord(outregs->Eax);
    }

    default:
    {
        outregs->Eax = SetLowByte(outregs->Eax, 0x00);
        outregs->Cflag = 1;
        return LowWord(outregs->Eax);
    }
    }
}

int DosMachine::DpmiInterrupt(struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs)
{
    int major;
    int minor;
    int present;

    (void)segregs;

    switch (inregs->Eax & 0xFFFF)
    {
		case 0x0300:
        {
	        auto pRealModeRegs = reinterpret_cast<DPMI_REAL_MODE_REGS*>(inregs->Edi);

            DosRegisters realModeInRegs;
            realModeInRegs.Eax = pRealModeRegs->EAX;
            realModeInRegs.Ebx = pRealModeRegs->EBX;
            realModeInRegs.Ecx = pRealModeRegs->ECX;
            realModeInRegs.Edx = pRealModeRegs->EDX;
            realModeInRegs.Esi = pRealModeRegs->ESI;
            realModeInRegs.Edi = pRealModeRegs->EDI;
            realModeInRegs.Cflag = pRealModeRegs->flags;

            DosSegments realModeSegs;
            realModeSegs.Es = pRealModeRegs->ES;
			realModeSegs.Cs = pRealModeRegs->CS;
            realModeSegs.Ss = pRealModeRegs->SS;
            realModeSegs.Ds = pRealModeRegs->DS;
            realModeSegs.Fs = pRealModeRegs->FS;
            realModeSegs.Gs = pRealModeRegs->GS;

            Interrupt(static_cast<int>(inregs->Ebx) & 0xFFFF, &realModeInRegs, outregs, &realModeSegs);

            pRealModeRegs->EAX = outregs->Eax;
            pRealModeRegs->EBX = outregs->Ebx;
            pRealModeRegs->ECX = outregs->Ecx;
            pRealModeRegs->EDX = outregs->Edx;
            pRealModeRegs->ESI = outregs->Esi;
            pRealModeRegs->EDI = outregs->Edi;
            pRealModeRegs->flags = static_cast<unsigned short>(outregs->Cflag);

            pRealModeRegs->ES = static_cast<unsigned short>(realModeSegs.Es);
            pRealModeRegs->CS = static_cast<unsigned short>(realModeSegs.Cs);
            pRealModeRegs->SS = static_cast<unsigned short>(realModeSegs.Ss);
            pRealModeRegs->DS = static_cast<unsigned short>(realModeSegs.Ds);
            pRealModeRegs->FS = static_cast<unsigned short>(realModeSegs.Fs);
            pRealModeRegs->GS = static_cast<unsigned short>(realModeSegs.Gs);

            return LowWord(outregs->Eax);
		}
	    case 0x0400:
	    {
	        GetDpmiVersion(&major, &minor, &present);
	        if (!present)
	        {
	            outregs->Cflag = 1;
	            return LowWord(outregs->Eax);
	        }

	        outregs->Eax = SetLowWord(outregs->Eax, static_cast<unsigned short>((major << 8) | minor));
	        outregs->Cflag = 0;
	        return LowWord(outregs->Eax);
	    }
		case 0x0500:
		{
            reinterpret_cast<dpmi_meminfo_t*>(outregs->Edi)->dwRealModeEntryAddress = dwRealModeEntryAddress;
            reinterpret_cast<dpmi_meminfo_t*>(outregs->Edi)->dwRealModeEntryInfo = dwRealModeEntryInfo;
            outregs->Cflag = 0;
            return LowWord(outregs->Eax);
		}

	    default:
	    {
	        outregs->Cflag = 1;
	        return LowWord(outregs->Eax);
	    }
    }
}

int DosMachine::Interrupt(int intNo, struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs)
{
    struct DosRegisters in = *inregs;
    struct DosRegisters out = *inregs;
    struct DosSegments seg;
    if (segregs != nullptr)
    {
        seg = *segregs;
    } else
    {
        memset(&seg, 0, sizeof(seg));
    }

    switch (intNo)
    {
    case 0x11:
    {
        out.Eax = SetLowWord(out.Eax, GetEquipmentList());
        out.Cflag = 0;
        break;
    }

    case 0x13:
    {
        DiskInterrupt(&in, &out);
        break;
    }

    case 0x15:
    {
        if (HighByte(in.Eax) == 0x84)
        {
            int present;
            int leftX;
            int leftY;
            int rightX;
            int rightY;
            GetJoystick(&present, &leftX, &leftY, &rightX, &rightY);

            if (!present)
            {
                out.Cflag = 1;
                break;
            }

            out.Eax = SetLowWord(out.Eax, static_cast<unsigned short>(leftX));
            out.Ecx = SetLowWord(out.Ecx, static_cast<unsigned short>(leftY));
            out.Edx = SetLowWord(out.Edx, static_cast<unsigned short>(rightX));
            out.Esi = SetLowWord(out.Esi, static_cast<unsigned short>(rightY));
            out.Cflag = 0;
        }
        else
        {
            out.Cflag = 1;
        }
        break;
    }

    case 0x16:
    {
        if (HighByte(in.Eax) == 0x1A)
        {
            out.Eax = SetLowByte(out.Eax, GetPs2DeviceId());
            out.Cflag = 0;
        }
        else
        {
            out.Cflag = 1;
        }
        break;
    }

    case 0x17:
    {
        PrinterInterrupt(&in, &out);
        break;
    }

    case 0x21:
    {
        DosInterrupt(&in, &out, &seg);
        break;
    }

    case 0x2F:
    {
        ExtendedInterrupt(&in, &out);
        break;
    }

    case 0x31:
    {
        DpmiInterrupt(&in, &out, &seg);
        break;
    }

    case 0x33:
    {
        if ((in.Eax & 0xFFFF) == 0x0000)
        {
            out.Eax = SetLowWord(out.Eax, GetMouseDriver() ? 0xFFFF : 0x0000);
            out.Ebx = SetLowWord(out.Ebx, 0x0007);
            out.Cflag = 0;
        }
        else
        {
            out.Cflag = 0;
        }
        break;
    }

    default:
    {
        out.Cflag = 1;
        break;
    }
    }

    *outregs = out;
    return LowWord(out.Eax);
}

void DosMachine::ReadSegments(struct DosSegments* segregs)
{
    segregs->Es = ciFlatSelector;
    segregs->Cs = ciFlatSelector;
    segregs->Ss = ciFlatSelector;
    segregs->Ds = ciFlatSelector;
    segregs->Fs = ciFlatSelector;
    segregs->Gs = ciFlatSelector;
}


void DosMachine::SetInterruptContext(int iVector, void (*pHandler)(), unsigned int uiStackSize)
{
    if (iVector < 0 || iVector >= ciVectorCount || pHandler == nullptr)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    if (rgpInterruptContext[iVector] != nullptr)
    {
        DosCooperative::TerminateContext(rgpInterruptContext[iVector]);
        rgpInterruptContext[iVector] = nullptr;
    }

    DosCooperativeContext* pContext = DosCooperative::CreateContext(pHandler, uiStackSize, nullptr);
    if (pContext == nullptr)
    {
#if defined(_DEBUG)
        __debugbreak();
#endif
        return;
    }

    rgpInterruptContext[iVector] = pContext;
    DosCooperative::MarkInterruptContext(pContext);
    InterlockedExchange(reinterpret_cast<LONG*>(&rguiPendingInterruptTicks[iVector]), 0);

    SetInterruptVector(iVector, (int)(uintptr_t)pHandler, ciFlatSelector);
}

DosCooperativeContext* DosMachine::ClearInterruptContext(int iVector)
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return nullptr;
    }

    DosCooperativeContext* pContext = rgpInterruptContext[iVector];
    if (pContext == nullptr)
    {
        return nullptr;
    }

    rgpInterruptContext[iVector] = nullptr;
    InterlockedExchange(reinterpret_cast<LONG*>(&rguiPendingInterruptTicks[iVector]), 0);
    SetInterruptVector(iVector, 0, 0);

    return pContext;
}

DosCooperativeContext* DosMachine::GetInterruptContext(int iVector) const
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return nullptr;
    }

    return rgpInterruptContext[iVector];
}

void DosMachine::RaiseInterrupt(int iVector)
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return;
    }

    InterlockedIncrement(reinterpret_cast<LONG*>(&rguiPendingInterruptTicks[iVector]));
}

unsigned int DosMachine::GetPendingInterruptTicks(int iVector) const
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return 0;
    }

    return static_cast<unsigned int>(InterlockedCompareExchange(
        reinterpret_cast<LONG*>(const_cast<unsigned int*>(&rguiPendingInterruptTicks[iVector])), 0, 0));
}

void DosMachine::ServicePendingInterrupts()
{
    if (bServicingInterrupts != 0)
    {
        return;
    }

    bServicingInterrupts = 1;

    for (int iVector = 0; iVector < ciVectorCount; iVector++)
    {
        DosCooperativeContext* pContext = rgpInterruptContext[iVector];
        if (pContext == nullptr)
        {
            continue;
        }

        while (InterlockedCompareExchange(
                   reinterpret_cast<LONG*>(&rguiPendingInterruptTicks[iVector]), 0, 0) != 0)
        {
            InterlockedDecrement(reinterpret_cast<LONG*>(&rguiPendingInterruptTicks[iVector]));

            DosCooperative::SetReturnTarget(pContext, DosCooperative::CurrentContext());
            DosCooperative::SwitchTo(pContext);
        }
    }

    bServicingInterrupts = 0;
}


int Dos_Interrupt(int intNo, struct DosRegisters* inregs, struct DosRegisters* outregs, struct DosSegments* segregs)
{
    return DosMachine::Default().Interrupt(intNo, inregs, outregs, segregs);
}

void Dos_ReadSegments(struct DosSegments* segregs)
{
    DosMachine::Default().ReadSegments(segregs);
}

void Dos_SetInterruptContext(int iVector, void (*pHandler)(), unsigned int uiStackSize)
{
    DosMachine::Default().SetInterruptContext(iVector, pHandler, uiStackSize);
}

struct DosCooperativeContext* Dos_ClearInterruptContext(int iVector)
{
    return DosMachine::Default().ClearInterruptContext(iVector);
}

struct DosCooperativeContext* Dos_GetInterruptContext(int iVector)
{
    return DosMachine::Default().GetInterruptContext(iVector);
}

void Dos_RaiseInterrupt(int iVector)
{
    DosMachine::Default().RaiseInterrupt(iVector);
}

unsigned int Dos_GetPendingInterruptTicks(int iVector)
{
    return DosMachine::Default().GetPendingInterruptTicks(iVector);
}

void Dos_ServicePendingInterrupts(void)
{
    DosMachine::Default().ServicePendingInterrupts();
}


static constexpr int ciTickerResolutionMs = 1;

static UINT rguiTickerEvent[ciVectorCount];

static LONG rglTickerLive[ciVectorCount];

static int giTickerCount = 0;

static void CALLBACK DosInterruptTickerCallback(UINT uTimerId, UINT uMsg,
                                                DWORD dwUser, DWORD dw1)
{
    UNREFERENCED_PARAMETER(uTimerId);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(dw1);

    int iVector = static_cast<int>(dwUser);
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return;
    }

    if (InterlockedCompareExchange(&rglTickerLive[iVector], 0, 0) == 0)
    {
        return;
    }

    Dos_RaiseInterrupt(iVector);
}

int Dos_StartInterruptTicker(int iVector, int iRateHz)
{
    if (iVector < 0 || iVector >= ciVectorCount || iRateHz <= 0)
    {
        return 0;
    }

    UINT uiPeriodMs = static_cast<UINT>(1000 / iRateHz);
    if (uiPeriodMs < static_cast<UINT>(ciTickerResolutionMs))
    {
        uiPeriodMs = static_cast<UINT>(ciTickerResolutionMs);
    }

    Dos_StopInterruptTicker(iVector);

    if (giTickerCount == 0)
    {
        timeBeginPeriod(ciTickerResolutionMs);
    }

    InterlockedExchange(&rglTickerLive[iVector], 1);

    UINT uiEvent = timeSetEvent(uiPeriodMs, static_cast<UINT>(ciTickerResolutionMs),
                                (LPTIMECALLBACK)DosInterruptTickerCallback, static_cast<DWORD_PTR>(iVector),
                                TIME_PERIODIC);
    if (uiEvent == 0)
    {
        InterlockedExchange(&rglTickerLive[iVector], 0);
        if (giTickerCount == 0)
        {
            timeEndPeriod(ciTickerResolutionMs);
        }
        return 0;
    }

    rguiTickerEvent[iVector] = uiEvent;
    giTickerCount++;

    return 1;
}

void Dos_StopInterruptTicker(int iVector)
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return;
    }

    if (rguiTickerEvent[iVector] == 0)
    {
        return;
    }

    InterlockedExchange(&rglTickerLive[iVector], 0);
    timeKillEvent(rguiTickerEvent[iVector]);
    rguiTickerEvent[iVector] = 0;

    giTickerCount--;
    if (giTickerCount == 0)
    {
        timeEndPeriod(ciTickerResolutionMs);
    }
}

int Dos_IsInterruptTickerRunning(int iVector)
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        return 0;
    }

    return (rguiTickerEvent[iVector] != 0) ? 1 : 0;
}
