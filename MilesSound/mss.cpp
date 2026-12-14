
#include "pch.h"
#include "mss.h"
#include "mss_debug.h"

#include <string.h>

static char AIL_error[256];

void AILCALL AIL_API_set_error(char const FAR *error_msg)
{
    if (error_msg == NULL)
    {
        AIL_error[0] = 0;
        return;
    }

    strncpy(AIL_error, error_msg, sizeof(AIL_error) - 1);
    AIL_error[sizeof(AIL_error) - 1] = 0;
}

void AILEXPORT AIL_set_error(char const *error_msg)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_set_error(%s)\r\n", error_msg);
        }

    AIL_API_set_error(error_msg);

    END;
}

char FAR *AILCALL AIL_API_last_error(void)
{
    return AIL_error;
}

char FAR *AILEXPORT AIL_last_error(void)
{
    char FAR *result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_last_error()\r\n");
        }

    result = AIL_API_last_error();

    RESULT
        {
        outresint(static_cast<unsigned long>((uintptr_t)result));
        }

    END;

    return result;
}
