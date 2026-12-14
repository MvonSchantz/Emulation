#include "pch.h"
#include "WatcomEmulation.h"

#include <direct.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

unsigned short _bios_disk(unsigned int cmd, struct diskinfo_t* diskinfo)
{
    union REGS regs;

    memset(&regs, 0, sizeof(regs));

    regs.h.ah = static_cast<unsigned char>(cmd);
    regs.h.dl = static_cast<unsigned char>(diskinfo->drive);

    return static_cast<unsigned short>(int386(0x13, &regs, &regs));
}

unsigned short _bios_equiplist()
{
    return Dos_GetEquipmentList();
}

unsigned short _bios_printer(unsigned int cmd, unsigned int port, unsigned int data)
{
    union REGS regs;

    memset(&regs, 0, sizeof(regs));

    regs.h.ah = static_cast<unsigned char>(cmd);
    regs.h.al = static_cast<unsigned char>(data);
    regs.x.edx = port;

    int386(0x17, &regs, &regs);

    return regs.h.ah;
}

void _dos_getdate(struct dosdate_t* date)
{
    int year;
    int month;
    int day;
    int dayofweek;

    Dos_GetDate(&year, &month, &day, &dayofweek);

    date->day = static_cast<unsigned char>(day);
    date->month = static_cast<unsigned char>(month);
    date->year = static_cast<unsigned short>(year);
    date->dayofweek = static_cast<unsigned char>(dayofweek);
}

void _dos_gettime(struct dostime_t* time)
{
    int hour;
    int minute;
    int second;
    int hsecond;

    Dos_GetTime(&hour, &minute, &second, &hsecond);

    time->hour = static_cast<unsigned char>(hour);
    time->minute = static_cast<unsigned char>(minute);
    time->second = static_cast<unsigned char>(second);
    time->hsecond = static_cast<unsigned char>(hsecond);
}

void _dos_setdrive(unsigned int drive, unsigned int* drives)
{
    Dos_SetDrive(drive, drives);
}

static unsigned short ClampClusterCount(DWORD dwClusterCount)
{
    if (dwClusterCount > 0xFFFF)
    {
        return 0xFFFF;
    }

    return static_cast<unsigned short>(dwClusterCount);
}

unsigned int _dos_getdiskfree(unsigned int drive, struct _diskfree_t* diskspace)
{
    char strRootPath[4];
    DWORD dwSectorsPerCluster;
    DWORD dwBytesPerSector;
    DWORD dwNumberOfFreeClusters;
    DWORD dwTotalNumberOfClusters;

    if (drive == 0)
    {
        drive = static_cast<unsigned int>(_getdrive());
    }

    strRootPath[0] = static_cast<char>('A' + drive - 1);
    strRootPath[1] = ':';
    strRootPath[2] = '\\';
    strRootPath[3] = '\0';

    if (GetDriveTypeA(strRootPath) == DRIVE_CDROM)
    {
        diskspace->total_clusters = 0;
        diskspace->avail_clusters = 0;
        diskspace->sectors_per_cluster = 0;
        diskspace->bytes_per_sector = 0;
        return 0;
    }

    if (GetDiskFreeSpaceA(strRootPath, &dwSectorsPerCluster, &dwBytesPerSector,
                          &dwNumberOfFreeClusters, &dwTotalNumberOfClusters) != 0)
    {
        diskspace->total_clusters = ClampClusterCount(dwTotalNumberOfClusters);
        diskspace->avail_clusters = ClampClusterCount(dwNumberOfFreeClusters);
        diskspace->sectors_per_cluster = static_cast<unsigned short>(dwSectorsPerCluster);
        diskspace->bytes_per_sector = static_cast<unsigned short>(dwBytesPerSector);
        return 0;
    }

    errno = EINVAL;
    return static_cast<unsigned int>(-1);
}

void* _dos_getvect(int intNo)
{
    int dwOffset;
    unsigned short wSegment;

    Dos_GetInterruptVector(intNo, &dwOffset, &wSegment);

    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<unsigned int>(dwOffset)));
}

void _dos_setvect(int intNo, void* handler)
{
    uintptr_t address = reinterpret_cast<uintptr_t>(handler);

    Dos_SetInterruptVector(intNo, static_cast<int>((unsigned int)address), static_cast<unsigned short>(address >> 16));
}

void _harderr(int (*handler)(unsigned int uDeviceError, unsigned int uErrorCode, unsigned int* puDeviceHeader))
{
    _dos_setvect(0x24, (void*)handler);
}

int atoi_(const char* strValue)
{
    if (strValue == nullptr)
    {
        return 0;
    }

    return atoi(strValue);
}

long atol_(const char* strValue)
{
    if (strValue == nullptr)
    {
        return 0;
    }

    return atol(strValue);
}

static unsigned long ulRandNext = 1;

static unsigned long* initrandnext()
{
    return &ulRandNext;
}

int rand_()
{
    unsigned long* pRandNext = initrandnext();

    if (pRandNext == nullptr)
    {
        return 0;
    }

    *pRandNext = *pRandNext * 1103515245 + 12345;

    return (int)((*pRandNext >> 16) & 0x7FFF);
}

void srand_(unsigned int uiSeed)
{
    unsigned long* pRandNext = initrandnext();

    if (pRandNext != nullptr)
    {
        *pRandNext = uiSeed;
    }
}
