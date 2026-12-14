#include "pch.h"
#include "WatcomEmulation.h"

#include <intrin.h>

static int gbMathCoprocessor = 0;

int _CPU_type()
{
    unsigned int uFlags = static_cast<unsigned int>(__readeflags());
    int iType;

    gbMathCoprocessor = 0;

    __writeeflags(uFlags & 0xFFFF0000u);
    unsigned int uProbed = static_cast<unsigned int>(__readeflags());
    if ((uProbed & 0xF000u) == 0xF000u)
    {
        iType = 0;
    }
    else
    {
        iType = 6;

        __writeeflags((uProbed & 0xFFFF0000u) | 0x7000u);
        uProbed = static_cast<unsigned int>(__readeflags());
        if ((uProbed & 0x7000u) != 0)
        {
            iType = 7;

            unsigned int uBefore = static_cast<unsigned int>(__readeflags());
            __writeeflags(uBefore ^ 0x40000u);
            unsigned int uAfter = static_cast<unsigned int>(__readeflags());
            __writeeflags(uBefore);
            if (((uBefore ^ uAfter) & 0x40000u) != 0)
            {
                iType = 8;

                uBefore = static_cast<unsigned int>(__readeflags());
                __writeeflags(uBefore ^ 0x200000u);
                uAfter = static_cast<unsigned int>(__readeflags());
                __writeeflags(uBefore);
                if (uBefore != uAfter)
                {
                    iType = 9;

                    int iInfo[4];
                    __cpuid(iInfo, 0);
                    if ((iInfo[1] & 0xFF) == 'G' && (iInfo[3] & 0xFF) == 'i' && (iInfo[2] & 0xFF) == 'n')
                    {
                        __cpuid(iInfo, 1);
                        iType = 2 * (((iInfo[0] >> 8) & 0xF) - 5) + 11;
                    }

                    __cpuid(iInfo, 1);
                    if ((iInfo[3] & 0x800000) != 0)
                    {
                        gbMathCoprocessor = 1;
                        iType += 1;
                    }
                }
            }
        }
    }

    __writeeflags(uFlags);
    return iType;
}

int _CPU_coprocessor()
{
    return gbMathCoprocessor;
}

static constexpr double rgflTicksPerMhz[] =
{
    0.010084049088409102,
    0.017927197545724638,
    0.06990556991898286,
    0.0548336405001087
};

int _CPU_ticks(int cpuType)
{
    double fTicksPerMhz;
    int iMhz = Dos_GetCpuMhz();

    if (cpuType == 6)
    {
        fTicksPerMhz = rgflTicksPerMhz[0];
    }
    else if (cpuType == 7)
    {
        fTicksPerMhz = rgflTicksPerMhz[1];
    }
    else if (cpuType == 8)
    {
        fTicksPerMhz = rgflTicksPerMhz[2];
    }
    else
    {
        fTicksPerMhz = rgflTicksPerMhz[3];
    }

    return static_cast<int>(static_cast<double>(iMhz) * fTicksPerMhz + 0.5);
}
