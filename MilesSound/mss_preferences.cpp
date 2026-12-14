
#include "pch.h"
#include "mss.h"
#include "mss_debug.h"

S32 AIL_preference[N_PREFS];

S32 AILCALL AIL_API_set_preference(U32 number, S32 value)
{
    S32 old;

    if (number >= (U32)N_PREFS)
    {
        return 0;
    }

    old = AIL_preference[number];

    AIL_preference[number] = value;

    return old;
}

S32 AILEXPORT AIL_set_preference(U32 number, S32 value)
{
    S32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_preference(%ld,%ld)\r\n", number, value);
        }

    result = AIL_API_set_preference(number, value);

    RESULT
        {
        outresint(static_cast<unsigned long>(result));
        }

    END;
    return result;
}
