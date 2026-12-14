#pragma once

#include "DosEmulation.h"

#define MICROSOFTDOS_API

#pragma pack(push, 2)

struct WORDREGS
{
    unsigned short ax;
    unsigned short bx;
    unsigned short cx;
    unsigned short dx;
    unsigned short si;
    unsigned short di;
    unsigned short cflag;
};

struct BYTEREGS
{
    unsigned char al, ah;
    unsigned char bl, bh;
    unsigned char cl, ch;
    unsigned char dl, dh;
};

union REGS
{
    struct WORDREGS x;
    struct BYTEREGS h;
};

struct SREGS
{
    unsigned short es, cs, ss, ds;
};

struct diskinfo_t
{
    unsigned short drive;
    unsigned short head;
    unsigned short track;
    unsigned short sector;
    unsigned short nsectors;
    void* buffer;
};

struct dosdate_t
{
    unsigned char day;
    unsigned char month;
    unsigned short year;
    unsigned char dayofweek;
};

struct dostime_t
{
    unsigned char hour;
    unsigned char minute;
    unsigned char second;
    unsigned char hsecond;
};

#pragma pack(pop)

#define FP_OFF(p) ((unsigned short)(uintptr_t)(p))
#define FP_SEG(p) ((unsigned short)(((unsigned long long)(uintptr_t)(p)) >> 16))

#ifdef __cplusplus

class MicrosoftDosMachine : public DosMachine
{
public:
    int Interrupt(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs);

    static void ToDosRegisters(const union REGS* regs, struct DosRegisters* dosRegs);

    static void FromDosRegisters(const struct DosRegisters* dosRegs, union REGS* regs);

    static void ToDosSegments(const struct SREGS* segregs, struct DosSegments* dosSegs);

    static void FromDosSegments(const struct DosSegments* dosSegs, struct SREGS* segregs);
};

extern "C" {
#endif


MICROSOFTDOS_API int int86(int intNo, union REGS* inregs, union REGS* outregs);
MICROSOFTDOS_API int int86x(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs);

MICROSOFTDOS_API int intdos(union REGS* inregs, union REGS* outregs);
MICROSOFTDOS_API int intdosx(union REGS* inregs, union REGS* outregs, struct SREGS* segregs);

MICROSOFTDOS_API void segread(struct SREGS* segregs);


MICROSOFTDOS_API unsigned short _bios_disk(unsigned int cmd, struct diskinfo_t* diskinfo);

MICROSOFTDOS_API unsigned short _bios_equiplist(void);


MICROSOFTDOS_API void _dos_getdate(struct dosdate_t* date);
MICROSOFTDOS_API void _dos_gettime(struct dostime_t* time);

MICROSOFTDOS_API void _dos_setdrive(unsigned int drive, unsigned int* drives);

MICROSOFTDOS_API void* _dos_getvect(unsigned int intNo);
MICROSOFTDOS_API void _dos_setvect(unsigned int intNo, void* handler);

MICROSOFTDOS_API void _harderr(void (*handler)(void));

#ifdef __cplusplus
}
#endif
