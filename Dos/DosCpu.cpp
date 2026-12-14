#include "pch.h"
#include "DosEmulation.h"

#include <intrin.h>

static int MeasureHostMhz()
{
    LARGE_INTEGER start;
    LARGE_INTEGER stop;
    LARGE_INTEGER frequency;
    unsigned __int64 tickStart;
    unsigned __int64 tickStop;

    QueryPerformanceFrequency(&frequency);
    tickStart = __rdtsc();
    QueryPerformanceCounter(&start);

    for (int i = 0; i < 40; i++)
    {
        tickStop = __rdtsc();
        QueryPerformanceCounter(&stop);
    }

    long long elapsedTicks = stop.QuadPart - start.QuadPart;
    if (elapsedTicks <= 0 || frequency.QuadPart <= 0)
    {
        return 0;
    }

    unsigned __int64 elapsed = tickStop - tickStart;
    double fMhz = static_cast<double>(elapsed) * (static_cast<double>(frequency.QuadPart) / 1000000.0) / static_cast<double>(elapsedTicks);

    return static_cast<int>(fMhz + 0.5);
}

int Dos_GetCpuMhz()
{
    DosMachine& machine = DosMachine::Default();
    int iMhz = machine.GetCpuMhz();

    if (iMhz == 0)
    {
        iMhz = MeasureHostMhz();
        machine.SetCpuMhz(iMhz);
    }

    return iMhz;
}
