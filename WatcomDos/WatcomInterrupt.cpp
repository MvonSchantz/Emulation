#include "pch.h"
#include "WatcomEmulation.h"

void delay(unsigned int __milliseconds)
{
    Sleep(__milliseconds);
}

int int386(int intNo, union REGS* inregs, union REGS* outregs)
{
    struct DosRegisters in;
    struct DosRegisters out;

    WatcomDosMachine::ToDosRegisters(inregs, &in);
    int ax = DosMachine::Default().Interrupt(intNo, &in, &out, nullptr);
    WatcomDosMachine::FromDosRegisters(&out, outregs);
    return ax;
}

int int386x(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs)
{
    struct DosRegisters in;
    struct DosRegisters out;
    struct DosSegments segs;

    WatcomDosMachine::ToDosRegisters(inregs, &in);
    if (segregs != nullptr)
    {
        WatcomDosMachine::ToDosSegments(segregs, &segs);
    }

    int ax = DosMachine::Default().Interrupt(intNo, &in, &out, segregs != nullptr ? &segs : nullptr);

    WatcomDosMachine::FromDosRegisters(&out, outregs);
    if (segregs != nullptr)
    {
        WatcomDosMachine::FromDosSegments(&segs, segregs);
    }

    return ax;
}

int intdos(union REGS* inregs, union REGS* outregs)
{
    return int386(0x21, inregs, outregs);
}

int intdosx(union REGS* inregs, union REGS* outregs, struct SREGS* segregs)
{
    return int386x(0x21, inregs, outregs, segregs);
}

void segread(struct SREGS* segregs)
{
    struct DosSegments segs;

    DosMachine::Default().ReadSegments(&segs);
    WatcomDosMachine::FromDosSegments(&segs, segregs);
}

void WatcomDosDisableInterrupts()
{
}

void WatcomDosEnableInterrupts()
{
}


void WatcomDosSetExtraSegmentToDataSegment()
{
}

void _chain_intr(void (*handler)())
{
    if (handler != nullptr)
    {
        handler();
    }
}
