#include "pch.h"
#include "Iso9660Log.h"

#include <cstdarg>
#include <cstdio>

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)

namespace
{
    FILE* m_pLogFile = nullptr;
    unsigned int m_dwLineNumber = 0;

    bool OpenLog()
    {
        if (m_pLogFile != nullptr)
        {
            return true;
        }
        m_pLogFile = _wfopen(ISO9660_LOG_PATH, L"ab");
        return m_pLogFile != nullptr;
    }
}

void Iso9660LogCall(const char* pszName, unsigned int dwArgumentCount, ...)
{
    if (!OpenLog())
    {
        return;
    }

    m_dwLineNumber++;
    fprintf(m_pLogFile, "%06u %s", m_dwLineNumber, pszName);

    va_list Arguments;
    va_start(Arguments, dwArgumentCount);
    for (unsigned int iArgument = 0; iArgument < dwArgumentCount; iArgument++)
    {
        const unsigned long long ullArgument = va_arg(Arguments, unsigned long long);
        fprintf(m_pLogFile, " %llX", ullArgument);
    }
    va_end(Arguments);

    fprintf(m_pLogFile, "\n");
    fflush(m_pLogFile);
}

void Iso9660LogEvent(const char* pszText)
{
    if (!OpenLog())
    {
        return;
    }

    m_dwLineNumber++;
    fprintf(m_pLogFile, "%06u ; %s\n", m_dwLineNumber, pszText);
    fflush(m_pLogFile);
}

void Iso9660LogClose()
{
    if (m_pLogFile == nullptr)
    {
        return;
    }
    fclose(m_pLogFile);
    m_pLogFile = nullptr;
}

#endif
