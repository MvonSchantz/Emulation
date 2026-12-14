
#include "pch.h"
#include "mss.h"
#include "mss_extension.h"

#include <windows.h>

static LARGE_INTEGER AIL_clockFrequency;

static LARGE_INTEGER AIL_clockStart;

static int AIL_clockStarted = 0;

void AILCALL AIL_API_startup(void)
{
    AIL_EXT_reset_preferences();
    AIL_API_set_error((char const FAR *)NULL);

    AIL_clockStarted = 0;
}

U32 AILCALL AIL_ms_count(void)
{
    LARGE_INTEGER liNow;
    double dElapsed;

    QueryPerformanceCounter(&liNow);

    if (AIL_clockStarted == 0)
    {
        QueryPerformanceFrequency(&AIL_clockFrequency);
        AIL_clockStart = liNow;
        AIL_clockStarted = 1;
        return 0;
    }

    dElapsed = (double)(liNow.QuadPart - AIL_clockStart.QuadPart) * 1000.0 /
               (double)AIL_clockFrequency.QuadPart;

    return (U32)dElapsed;
}
