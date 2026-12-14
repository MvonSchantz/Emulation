#include "pch.h"
#include "MicrosoftEmulation.h"

void MicrosoftDosMachine::ToDosRegisters(const union REGS* regs, struct DosRegisters* dosRegs)
{
    dosRegs->Eax = regs->x.ax;
    dosRegs->Ebx = regs->x.bx;
    dosRegs->Ecx = regs->x.cx;
    dosRegs->Edx = regs->x.dx;
    dosRegs->Esi = regs->x.si;
    dosRegs->Edi = regs->x.di;
    dosRegs->Cflag = regs->x.cflag;
}

void MicrosoftDosMachine::FromDosRegisters(const struct DosRegisters* dosRegs, union REGS* regs)
{
    regs->x.ax = static_cast<unsigned short>(dosRegs->Eax);
    regs->x.bx = static_cast<unsigned short>(dosRegs->Ebx);
    regs->x.cx = static_cast<unsigned short>(dosRegs->Ecx);
    regs->x.dx = static_cast<unsigned short>(dosRegs->Edx);
    regs->x.si = static_cast<unsigned short>(dosRegs->Esi);
    regs->x.di = static_cast<unsigned short>(dosRegs->Edi);
    regs->x.cflag = static_cast<unsigned short>(dosRegs->Cflag);
}

void MicrosoftDosMachine::ToDosSegments(const struct SREGS* segregs, struct DosSegments* dosSegs)
{
    dosSegs->Es = segregs->es;
    dosSegs->Cs = segregs->cs;
    dosSegs->Ss = segregs->ss;
    dosSegs->Ds = segregs->ds;
    dosSegs->Fs = 0;
    dosSegs->Gs = 0;
}

void MicrosoftDosMachine::FromDosSegments(const struct DosSegments* dosSegs, struct SREGS* segregs)
{
    segregs->es = static_cast<unsigned short>(dosSegs->Es);
    segregs->cs = static_cast<unsigned short>(dosSegs->Cs);
    segregs->ss = static_cast<unsigned short>(dosSegs->Ss);
    segregs->ds = static_cast<unsigned short>(dosSegs->Ds);
}

int MicrosoftDosMachine::Interrupt(int intNo, union REGS* inregs, union REGS* outregs, struct SREGS* segregs)
{
    struct DosRegisters in;
    struct DosRegisters out;
    struct DosSegments segs;

    ToDosRegisters(inregs, &in);
    if (segregs != 0)
    {
        ToDosSegments(segregs, &segs);
    }

    int ax = DosMachine::Interrupt(intNo, &in, &out, segregs != 0 ? &segs : 0);

    FromDosRegisters(&out, outregs);
    if (segregs != 0)
    {
        ReadSegments(&segs);
        FromDosSegments(&segs, segregs);
    }
    return ax;
}
