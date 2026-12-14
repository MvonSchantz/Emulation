#include "pch.h"
#include "MicrosoftEmulation.h"

int int86(int intNo, union REGS* inregs, union REGS* outregs)
{
    struct DosRegisters in;
    struct DosRegisters out;

    MicrosoftDosMachine::ToDosRegisters(inregs, &in);
    int ax = DosMachine::Default().Interrupt(intNo, &in, &out, 0);
    MicrosoftDosMachine::FromDosRegisters(&out, outregs);
    return ax;
}

int int86x(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs)
{
    struct DosRegisters in;
    struct DosRegisters out;
    struct DosSegments segs;

    MicrosoftDosMachine::ToDosRegisters(inregs, &in);
    int ax = DosMachine::Default().Interrupt(intNo, &in, &out, 0);
    MicrosoftDosMachine::FromDosRegisters(&out, outregs);
    if (segregs != 0)
    {
        DosMachine::Default().ReadSegments(&segs);
        MicrosoftDosMachine::FromDosSegments(&segs, segregs);
    }
    return ax;
}

int intdos(union REGS* inregs, union REGS* outregs)
{
    return int86(0x21, inregs, outregs);
}

int intdosx(union REGS* inregs, union REGS* outregs, struct SREGS* segregs)
{
    return int86x(0x21, inregs, outregs, segregs);
}

void segread(struct SREGS* segregs)
{
    struct DosSegments segs;

    DosMachine::Default().ReadSegments(&segs);
    MicrosoftDosMachine::FromDosSegments(&segs, segregs);
}
