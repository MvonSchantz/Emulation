#include "pch.h"
#include "MicrosoftEmulation.h"

#include <string.h>

unsigned short _bios_disk(unsigned int cmd, struct diskinfo_t* diskinfo)
{
    union REGS regs;

    memset(&regs, 0, sizeof(regs));

    regs.h.ah = static_cast<unsigned char>(cmd);
    regs.h.dl = static_cast<unsigned char>(diskinfo->drive);

    return static_cast<unsigned short>(int86(0x13, &regs, &regs));
}

unsigned short _bios_equiplist()
{
    return Dos_GetEquipmentList();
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

void* _dos_getvect(unsigned int intNo)
{
    int dwOffset;
    unsigned short wSegment;

    Dos_GetInterruptVector(static_cast<int>(intNo), &dwOffset, &wSegment);

    return (void*)(uintptr_t)((static_cast<unsigned long long>(wSegment) << 16) | static_cast<unsigned int>((unsigned short)dwOffset));
}

void _dos_setvect(unsigned int intNo, void* handler)
{
    uintptr_t address = (uintptr_t)handler;

    Dos_SetInterruptVector(static_cast<int>(intNo), (int)static_cast<short>((unsigned short)(address & 0xFFFFu)), static_cast<unsigned short>((address >> 16) & 0xFFFFu));
}

void _harderr(void (*handler)(void))
{
    _dos_setvect(0x24, (void*)handler);
}
