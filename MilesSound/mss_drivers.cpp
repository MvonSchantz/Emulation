#include "pch.h"
#include "mss.h"
#include "mss_debug.h"
#include "mss_digital.h"

HDIGDRIVER DIG_first;
HMDIDRIVER MDI_first;

IO_PARMS AIL_last_IO_attempt;

S32 cdecl AIL_API_install_DIG_INI(HDIGDRIVER *dig)
{
    return MilesSoundDigital::Default().InstallDigitalDriver(dig);
}

S32 AILEXPORT AIL_install_DIG_INI(HDIGDRIVER *dig)
{
    S32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_install_DIG_INI(0x%X)\r\n", static_cast<unsigned long>((uintptr_t)dig));
        }

    result = AIL_API_install_DIG_INI(dig);

    RESULT
        {
        outresint(static_cast<unsigned long>(result));
        }

    END;
    return result;
}

S32 cdecl AIL_API_install_MDI_INI(HMDIDRIVER *mdi)
{
    return MilesSoundDigital::Default().InstallMidiDriver(mdi);
}

S32 AILEXPORT AIL_install_MDI_INI(HMDIDRIVER *mdi)
{
    S32 result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_install_MDI_INI(0x%X)\r\n", static_cast<unsigned long>((uintptr_t)mdi));
        }

    result = AIL_API_install_MDI_INI(mdi);

    RESULT
        {
        outresint(static_cast<unsigned long>(result));
        }

    END;
    return result;
}
