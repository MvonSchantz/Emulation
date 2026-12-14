#include "pch.h"
#include "DosEmulation.h"

#include <direct.h>
#include <stdio.h>
#include <time.h>

void Dos_GetDate(int* piYear, int* piMonth, int* piDay, int* piDayOfWeek)
{
    SYSTEMTIME systemTime;

    GetLocalTime(&systemTime);

    *piYear = systemTime.wYear;
    *piMonth = systemTime.wMonth;
    *piDay = systemTime.wDay;
    *piDayOfWeek = systemTime.wDayOfWeek;
}

void Dos_GetTime(int* piHour, int* piMinute, int* piSecond, int* piHundredths)
{
    SYSTEMTIME systemTime;

    GetLocalTime(&systemTime);

    *piHour = systemTime.wHour;
    *piMinute = systemTime.wMinute;
    *piSecond = systemTime.wSecond;
    *piHundredths = systemTime.wMilliseconds / 10;
}

unsigned int Dos_GetTimerTick(void)
{
    SYSTEMTIME systemTime;
    unsigned long long ullMilliseconds;

    GetLocalTime(&systemTime);

    ullMilliseconds = (static_cast<unsigned long long>(systemTime.wHour) * 60u + systemTime.wMinute) * 60000ull
        + static_cast<unsigned long long>(systemTime.wSecond) * 1000ull + systemTime.wMilliseconds;

    return static_cast<unsigned int>(ullMilliseconds * 1193180ull / 65536000ull);
}

static char rgstrDriveDirectory[27][MAX_PATH];

static void RememberDriveDirectory(unsigned int drive)
{
    if (drive < 1 || drive > 26)
    {
        return;
    }

    if (_getcwd(rgstrDriveDirectory[drive], MAX_PATH) == 0)
    {
        rgstrDriveDirectory[drive][0] = 0;
    }
}

static void WriteDriveRootDirectory(unsigned int drive)
{
    char strRoot[8];

    sprintf(strRoot, "%c:\\", static_cast<char>(drive - 1 + 'A'));
    strcpy(rgstrDriveDirectory[drive], strRoot);
}

void Dos_SetDrive(unsigned int drive, unsigned int* piDrives)
{
    unsigned int iCurrentDrive = static_cast<unsigned int>(_getdrive());

    if (drive >= 1 && drive <= 26)
    {
        RememberDriveDirectory(iCurrentDrive);

        if (rgstrDriveDirectory[drive][0] == 0)
        {
            WriteDriveRootDirectory(drive);
        }

        _chdir(rgstrDriveDirectory[drive]);
    }

    if (piDrives != 0)
    {
        DWORD dwDrives = GetLogicalDrives();
        unsigned int iCount = 0;

        for (unsigned int i = 0; i < 26; i++)
        {
            if ((dwDrives & (1u << i)) != 0)
            {
                iCount++;
            }
        }

        *piDrives = iCount;
    }
}


void Dos_SetEquipmentList(unsigned short word)
{
    DosMachine::Default().SetEquipmentList(word);
}

unsigned short Dos_GetEquipmentList()
{
    return DosMachine::Default().GetEquipmentList();
}

void Dos_SetGamePort(int bPresent)
{
    DosMachine::Default().SetGamePort(bPresent);
}

int Dos_GetGamePort()
{
    return DosMachine::Default().GetGamePort();
}

void Dos_SetBiosShiftFlags(unsigned char bFlags)
{
    DosMachine::Default().SetBiosShiftFlags(bFlags);
}

unsigned char Dos_GetBiosShiftFlags()
{
    return DosMachine::Default().GetBiosShiftFlags();
}

void Dos_SetBiosLightPenPosition(unsigned short wPosition)
{
    DosMachine::Default().SetBiosLightPenPosition(wPosition);
}

unsigned short Dos_GetBiosLightPenPosition()
{
    return DosMachine::Default().GetBiosLightPenPosition();
}

void Dos_SetDosVersion(int iMajor, int iMinor)
{
    DosMachine::Default().SetDosVersion(iMajor, iMinor);
}

void Dos_SetInstalledDos(unsigned char bAl)
{
    DosMachine::Default().SetInstalledDos(bAl);
}

void Dos_SetCountryCode(unsigned char bCode)
{
    DosMachine::Default().SetCountryCode(bCode);
}

void Dos_SetDpmiVersion(int iMajor, int iMinor, int bPresent)
{
    DosMachine::Default().SetDpmiVersion(iMajor, iMinor, bPresent);
}

void Dos_SetRealModeInterface(int dwEntryAddress, int dwEntryInfo)
{
    DosMachine::Default().SetRealModeInterface(dwEntryAddress, dwEntryInfo);
}

void Dos_GetRealModeInterface(int* pdwEntryAddress, int* pdwEntryInfo)
{
    DosMachine::Default().GetRealModeInterface(pdwEntryAddress, pdwEntryInfo);
}

void Dos_SetMouseDriver(int bPresent)
{
    DosMachine::Default().SetMouseDriver(bPresent);
}

void Dos_SetPs2DeviceId(unsigned char bId)
{
    DosMachine::Default().SetPs2DeviceId(bId);
}

void Dos_SetJoystick(int bPresent, int iLeftX, int iLeftY, int iRightX, int iRightY)
{
    DosMachine::Default().SetJoystick(bPresent, iLeftX, iLeftY, iRightX, iRightY);
}

void Dos_SetPrinterPortFile(int iPort, const char* strFileName)
{
    DosMachine::Default().SetPrinterPortFile(iPort, strFileName);
}

const char* Dos_GetPrinterPortFile(int iPort)
{
    return DosMachine::Default().GetPrinterPortFile(iPort);
}

void Dos_SetFloppyPresent(int iDrive, int bPresent)
{
    DosMachine::Default().SetFloppyPresent(iDrive, bPresent);
}

void Dos_SetVerifyStatus(int iDrive, unsigned char bStatus)
{
    DosMachine::Default().SetVerifyStatus(iDrive, bStatus);
}

void Dos_SetNetworkRedirector(int bPresent)
{
    DosMachine::Default().SetNetworkRedirector(bPresent);
}

void Dos_SetVideoRom(const unsigned char* pvRom, int iLength)
{
    DosMachine::Default().SetVideoRom(pvRom, iLength);
}

int Dos_ScanVideoRom(const char* strSignature)
{
    return DosMachine::Default().ScanVideoRom(strSignature);
}

void Dos_SetRealModeVector(int iIndex, unsigned short wValue)
{
    DosMachine::Default().SetRealModeVector(iIndex, wValue);
}

unsigned short Dos_GetRealModeVector(int iIndex)
{
    return DosMachine::Default().GetRealModeVector(iIndex);
}

void Dos_SetInterruptVector(int iVector, int dwOffset, unsigned short wSegment)
{
    DosMachine::Default().SetInterruptVector(iVector, dwOffset, wSegment);
}

void Dos_GetInterruptVector(int iVector, int* pdwOffset, unsigned short* pwSegment)
{
    DosMachine::Default().GetInterruptVector(iVector, pdwOffset, pwSegment);
}
