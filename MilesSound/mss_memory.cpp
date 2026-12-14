
#include "pch.h"
#include "mss.h"
#include "mss_debug.h"

#include <stdlib.h>

void FAR *cdecl AIL_API_mem_alloc_lock(U32 size)
{
    return malloc((size_t)size);
}

void FAR *AILEXPORT AIL_mem_alloc_lock(U32 size)
{
    void FAR *result;

    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_mem_alloc_lock(%li)\r\n", size);
        }

    result = AIL_API_mem_alloc_lock(size);

    RESULT
        {
        outreshex(static_cast<unsigned long>((uintptr_t)result));
        }

    END;
    return result;
}

void cdecl AIL_API_mem_free_lock(void FAR *ptr)
{
    free(ptr);
}

void AILEXPORT AIL_mem_free_lock(void FAR *ptr)
{
    START
        {
        AIL_fprintf(AIL_debugfile, "AIL_mem_free_lock(0x%lX)\r\n", static_cast<unsigned long>((uintptr_t)ptr));
        }

    AIL_API_mem_free_lock(ptr);

    END;
}
