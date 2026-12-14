#include "pch.h"
#include "DosEmulation.h"

#include <string.h>

static constexpr int ciRealModeVectorCount = 32;

static constexpr int ciVectorCount = 256;

static constexpr int ciPrinterPortCount = 4;

DosMachine& DosMachine::Default()
{
    static DosMachine machine;
    return machine;
}

void DosMachine::Reset()
{
    wEquipmentList = 0x00A2;

    bBiosShiftFlags = 0x40;

    wBiosLightPenPosition = 0;

    iDosMajor = 7;
    iDosMinor = 10;
    bInstalledDos = 0x01;
    bCountryCode = 1;

    iDpmiMajor = 1;
    iDpmiMinor = 0;
    bDpmiPresent = 1;
    dwRealModeEntryAddress = 0;
    dwRealModeEntryInfo = -1;

    bMouseDriver = 1;
    bPs2DeviceId = 1;
    bJoystickPresent = 1;
    iJoystickLeftX = 0;
    iJoystickLeftY = 0;
    iJoystickRightX = 0;
    iJoystickRightY = 0;

    bFloppyPresent[0] = 0;
    bFloppyPresent[1] = 0;
    bVerifyStatus[0] = 0x20;
    bVerifyStatus[1] = 0x20;
    bNetworkRedirector = 0;

    for (int iPort = 0; iPort < ciPrinterPortCount; iPort++)
    {
        rgstrPrinterPortFile[iPort] = nullptr;

        if (rgpPrinterPortFile[iPort] != nullptr)
        {
            fclose(rgpPrinterPortFile[iPort]);
            rgpPrinterPortFile[iPort] = nullptr;
        }
    }

    rgVideoRom.clear();

    for (int i = 0; i < ciRealModeVectorCount; i++)
    {
        rgRealModeVectors[i] = 0;
    }

    for (int i = 0; i < ciVectorCount; i++)
    {
        rgVectorOffset[i] = 0;
        rgVectorSegment[i] = 0;

        if (rgpInterruptContext[i] != nullptr)
        {
            DosCooperative::TerminateContext(rgpInterruptContext[i]);
            rgpInterruptContext[i] = nullptr;
        }
        rguiPendingInterruptTicks[i] = 0;
    }

    bServicingInterrupts = 0;

    iCpuMhz = 0;
}

DosMachine::DosMachine()
{
    Reset();
}

void DosMachine::SetEquipmentList(unsigned short word)
{
    wEquipmentList = word;
}

unsigned short DosMachine::GetEquipmentList() const
{
    return wEquipmentList;
}

void DosMachine::SetGamePort(int bPresent)
{
    if (bPresent)
    {
        wEquipmentList |= 0x0080;
    }
    else
    {
        wEquipmentList &= static_cast<unsigned short>(~0x0080);
    }
}

int DosMachine::GetGamePort() const
{
    return (wEquipmentList & 0x0080) != 0;
}

void DosMachine::SetBiosShiftFlags(unsigned char bFlags)
{
    bBiosShiftFlags = bFlags;
}

unsigned char DosMachine::GetBiosShiftFlags() const
{
    return bBiosShiftFlags;
}

void DosMachine::SetBiosLightPenPosition(unsigned short wPosition)
{
    wBiosLightPenPosition = wPosition;
}

unsigned short DosMachine::GetBiosLightPenPosition() const
{
    return wBiosLightPenPosition;
}

void DosMachine::SetDosVersion(int iMajor, int iMinor)
{
    iDosMajor = iMajor;
    iDosMinor = iMinor;
}

void DosMachine::GetDosVersion(int* piMajor, int* piMinor) const
{
    *piMajor = iDosMajor;
    *piMinor = iDosMinor;
}

void DosMachine::SetInstalledDos(unsigned char bAl)
{
    bInstalledDos = bAl;
}

unsigned char DosMachine::GetInstalledDos() const
{
    return bInstalledDos;
}

void DosMachine::SetCountryCode(unsigned char bCode)
{
    bCountryCode = bCode;
}

unsigned char DosMachine::GetCountryCode() const
{
    return bCountryCode;
}

void DosMachine::SetDpmiVersion(int iMajor, int iMinor, int bPresent)
{
    iDpmiMajor = iMajor;
    iDpmiMinor = iMinor;
    bDpmiPresent = bPresent;
}

void DosMachine::GetDpmiVersion(int* piMajor, int* piMinor, int* pbPresent) const
{
    *piMajor = iDpmiMajor;
    *piMinor = iDpmiMinor;
    *pbPresent = bDpmiPresent;
}

void DosMachine::SetRealModeInterface(int dwEntryAddress, int dwEntryInfo)
{
    dwRealModeEntryAddress = dwEntryAddress;
    dwRealModeEntryInfo = dwEntryInfo;
}

void DosMachine::GetRealModeInterface(int* pdwEntryAddress, int* pdwEntryInfo) const
{
    *pdwEntryAddress = dwRealModeEntryAddress;
    *pdwEntryInfo = dwRealModeEntryInfo;
}

void DosMachine::SetMouseDriver(int bPresent)
{
    bMouseDriver = bPresent;
}

int DosMachine::GetMouseDriver() const
{
    return bMouseDriver;
}

void DosMachine::SetPs2DeviceId(unsigned char bId)
{
    bPs2DeviceId = bId;
}

unsigned char DosMachine::GetPs2DeviceId() const
{
    return bPs2DeviceId;
}

void DosMachine::SetJoystick(int bPresent, int iLeftX, int iLeftY, int iRightX, int iRightY)
{
    bJoystickPresent = bPresent;
    iJoystickLeftX = iLeftX;
    iJoystickLeftY = iLeftY;
    iJoystickRightX = iRightX;
    iJoystickRightY = iRightY;
}

void DosMachine::GetJoystick(int* pbPresent, int* piLeftX, int* piLeftY, int* piRightX, int* piRightY) const
{
    *pbPresent = bJoystickPresent;
    *piLeftX = iJoystickLeftX;
    *piLeftY = iJoystickLeftY;
    *piRightX = iJoystickRightX;
    *piRightY = iJoystickRightY;
}

void DosMachine::SetPrinterPortFile(int iPort, const char* strFileName)
{
    if ((iPort < 0) || (iPort >= ciPrinterPortCount))
    {
        return;
    }

    if (rgpPrinterPortFile[iPort] != nullptr)
    {
        fclose(rgpPrinterPortFile[iPort]);
        rgpPrinterPortFile[iPort] = nullptr;
    }

    rgstrPrinterPortFile[iPort] = strFileName;
}

const char* DosMachine::GetPrinterPortFile(int iPort) const
{
    if ((iPort < 0) || (iPort >= ciPrinterPortCount))
    {
        return nullptr;
    }

    return rgstrPrinterPortFile[iPort];
}

void DosMachine::SetFloppyPresent(int iDrive, int bPresent)
{
    if (iDrive >= 0 && iDrive < 2)
    {
        bFloppyPresent[iDrive] = bPresent;
    }
}

int DosMachine::GetFloppyPresent(int iDrive) const
{
    if (iDrive < 0 || iDrive >= 2)
    {
        return 0;
    }

    return bFloppyPresent[iDrive];
}

void DosMachine::SetVerifyStatus(int iDrive, unsigned char bStatus)
{
    if (iDrive >= 0 && iDrive < 2)
    {
        bVerifyStatus[iDrive] = bStatus;
    }
}

unsigned char DosMachine::GetVerifyStatus(int iDrive) const
{
    if (iDrive < 0 || iDrive >= 2)
    {
        return 0x20;
    }

    return bVerifyStatus[iDrive];
}

void DosMachine::SetNetworkRedirector(int bPresent)
{
    bNetworkRedirector = bPresent;
}

int DosMachine::GetNetworkRedirector() const
{
    return bNetworkRedirector;
}

void DosMachine::SetVideoRom(const unsigned char* pvRom, int iLength)
{
    rgVideoRom.clear();

    if (pvRom != 0 && iLength > 0)
    {
        rgVideoRom.assign(pvRom, pvRom + iLength);
    }
}

int DosMachine::ScanVideoRom(const char* strSignature) const
{
    int iLength = static_cast<int>(rgVideoRom.size());
    int iSignatureLength = static_cast<int>(strlen(strSignature));

    if (iSignatureLength == 0)
    {
        return iLength > 0;
    }

    if (iSignatureLength > iLength)
    {
        return 0;
    }

    for (int i = 0; i <= iLength - iSignatureLength; i++)
    {
        if (memcmp(&rgVideoRom[i], strSignature, static_cast<size_t>(iSignatureLength)) == 0)
        {
            return 1;
        }
    }

    return 0;
}

void DosMachine::SetRealModeVector(int iIndex, unsigned short wValue)
{
    if (iIndex >= 0 && iIndex < ciRealModeVectorCount)
    {
        rgRealModeVectors[iIndex] = wValue;
    }
}

unsigned short DosMachine::GetRealModeVector(int iIndex) const
{
    if (iIndex < 0 || iIndex >= ciRealModeVectorCount)
    {
        return 0;
    }

    return rgRealModeVectors[iIndex];
}

void DosMachine::SetInterruptVector(int iVector, int dwOffset, unsigned short wSegment)
{
    if (iVector >= 0 && iVector < ciVectorCount)
    {
        rgVectorOffset[iVector] = dwOffset;
        rgVectorSegment[iVector] = wSegment;
    }
}

void DosMachine::GetInterruptVector(int iVector, int* pdwOffset, unsigned short* pwSegment) const
{
    if (iVector < 0 || iVector >= ciVectorCount)
    {
        *pdwOffset = 0;
        *pwSegment = 0;
        return;
    }

    *pdwOffset = rgVectorOffset[iVector];
    *pwSegment = rgVectorSegment[iVector];
}

void DosMachine::SetCpuMhz(int iMhz)
{
    iCpuMhz = iMhz;
}

int DosMachine::GetCpuMhz() const
{
    return iCpuMhz;
}
