
#include "pch.h"
#include "mss.h"

#include <stdio.h>

S32 AILCALL AIL_vmm_lock_range(void *p1, void *p2)
{
    (void)p1;
    (void)p2;
    return 0;
}

S32 AILCALL AIL_vmm_unlock_range(void *p1, void *p2)
{
    (void)p1;
    (void)p2;
    return 0;
}

S32 AILCALL AIL_vmm_lock(void *start, U32 size)
{
    return AIL_vmm_lock_range(start, static_cast<char*>(start) + size - 1);
}

S32 AILCALL AIL_vmm_unlock(void *start, U32 size)
{
    return AIL_vmm_unlock_range(start, static_cast<char*>(start) + size - 1);
}

namespace
{
    FILE *rgScriptFiles[8];

    FILE *ScriptFileFromHandle(U32 hand)
    {
        if (hand == 0 || hand > (U32)(sizeof(rgScriptFiles) / sizeof(rgScriptFiles[0])))
        {
            return NULL;
        }

        return rgScriptFiles[hand - 1];
    }
}

U32 cdecl AIL_fappend(char const *dest)
{
    if (dest == NULL)
    {
        return static_cast<unsigned long>(-1);
    }

    for (size_t iSlot = 0; iSlot < (sizeof(rgScriptFiles) / sizeof(rgScriptFiles[0])); iSlot++)
    {
        if (rgScriptFiles[iSlot] != NULL)
        {
            continue;
        }

        FILE *pFile = fopen(dest, "ab");
        if (pFile == NULL)
        {
            return static_cast<unsigned long>(-1);
        }

        rgScriptFiles[iSlot] = pFile;

        return static_cast<U32>(iSlot + 1);
    }

    return static_cast<unsigned long>(-1);
}

U32 cdecl AIL_fwrite(U32 hand, void const *dest, U32 bytes)
{
    FILE *pFile = ScriptFileFromHandle(hand);

    if (pFile == NULL || dest == NULL || bytes == 0)
    {
        return 0;
    }

    U32 cWritten = static_cast<U32>(fwrite(dest, 1, static_cast<size_t>(bytes), pFile));

    fflush(pFile);

    return cWritten;
}

void cdecl AIL_fclose(U32 hand)
{
    FILE *pFile = ScriptFileFromHandle(hand);

    if (pFile == NULL)
    {
        return;
    }

    fclose(pFile);
    rgScriptFiles[hand - 1] = NULL;
}
