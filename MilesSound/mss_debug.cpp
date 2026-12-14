
#include "pch.h"
#include "mss.h"
#include "mss_debug.h"

#include <stdio.h>

int AIL_didaninit;

U16 AIL_debug;

U16 AIL_sys_debug;

U32 AIL_debugfile;

U32 AIL_indent;

U32 AIL_starttime;

S32 (*AIL_fprintf)(U32 hand, char const *fmt, ...);

char indentspace[16] = "               ";

char indentdot[33];

S32 AILCALL AIL_time_write(void)
{
    U32 dwElapsed = AIL_ms_count() - AIL_starttime;
    U16 wHours, wMinutes, wSeconds, wMilliseconds;

    wHours = static_cast<unsigned short>(dwElapsed / 3600000u);
    wMinutes = static_cast<unsigned short>((dwElapsed / 60000u) % 60u);
    wSeconds = static_cast<unsigned short>((dwElapsed / 1000u) % 60u);
    wMilliseconds = static_cast<unsigned short>(dwElapsed % 1000u);

    if (AIL_indent == 1)
    {
        AIL_fprintf(AIL_debugfile, "[%.02d:%.02d:%.02d.%.03d] %s",
            wHours, wMinutes, wSeconds, wMilliseconds, (char *)&indentdot[33 - AIL_indent]);
    }
    else
    {
        AIL_fprintf(AIL_debugfile, "%s%s", static_cast<char*>(indentspace), (char *)&indentdot[33 - AIL_indent]);
    }
    return 1;
}

void outresint(U32 val)
{
    INDENT;
    AIL_fprintf(AIL_debugfile, "Result = %d\r\n", val);
}

void outreshex(U32 val)
{
    INDENT;
    AIL_fprintf(AIL_debugfile, "Result = 0x%X\r\n", val);
}

S32 AIL_low_background(void)
{
    return 0;
}
