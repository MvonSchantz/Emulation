#include "pch.h"
#include "WatcomEmulation.h"

void WatcomDosMachine::ToDosRegisters(const union REGS* regs, struct DosRegisters* dosRegs)
{
    dosRegs->Eax = regs->x.eax;
    dosRegs->Ebx = regs->x.ebx;
    dosRegs->Ecx = regs->x.ecx;
    dosRegs->Edx = regs->x.edx;
    dosRegs->Esi = regs->x.esi;
    dosRegs->Edi = regs->x.edi;
    dosRegs->Cflag = regs->x.cflag;
}

void WatcomDosMachine::FromDosRegisters(const struct DosRegisters* dosRegs, union REGS* regs)
{
    regs->x.eax = dosRegs->Eax;
    regs->x.ebx = dosRegs->Ebx;
    regs->x.ecx = dosRegs->Ecx;
    regs->x.edx = dosRegs->Edx;
    regs->x.esi = dosRegs->Esi;
    regs->x.edi = dosRegs->Edi;
    regs->x.cflag = dosRegs->Cflag;
}

void WatcomDosMachine::ToDosSegments(const struct SREGS* segregs, struct DosSegments* dosSegs)
{
    dosSegs->Es = segregs->es;
    dosSegs->Cs = segregs->cs;
    dosSegs->Ss = segregs->ss;
    dosSegs->Ds = segregs->ds;
    dosSegs->Fs = segregs->fs;
    dosSegs->Gs = segregs->gs;
}

void WatcomDosMachine::FromDosSegments(const struct DosSegments* dosSegs, struct SREGS* segregs)
{
    segregs->es = dosSegs->Es;
    segregs->cs = dosSegs->Cs;
    segregs->ss = dosSegs->Ss;
    segregs->ds = dosSegs->Ds;
    segregs->fs = dosSegs->Fs;
    segregs->gs = dosSegs->Gs;
}

int WatcomDosMachine::Interrupt(int intNo, const union REGS* inregs, union REGS* outregs, const struct SREGS* segregs)
{
    struct DosRegisters in;
    struct DosRegisters out;
    struct DosSegments segs;

    ToDosRegisters(inregs, &in);
    if (segregs != nullptr)
    {
        ToDosSegments(segregs, &segs);
    }

    int ax = DosMachine::Interrupt(intNo, &in, &out, segregs != nullptr ? &segs : nullptr);

    FromDosRegisters(&out, outregs);
    return ax;
}
