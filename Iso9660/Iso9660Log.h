#pragma once


#include <cstdarg>

#if defined(_DEBUG) && defined(ISO9660_CALL_LOG)

#ifndef ISO9660_LOG_PATH
#define ISO9660_LOG_PATH L"Iso9660.log"
#endif

void Iso9660LogCall(const char* pszName, unsigned int dwArgumentCount, ...);

void Iso9660LogEvent(const char* pszText);

void Iso9660LogClose();

#define ISO9660_LOG_NAME(functionName) \
    Iso9660LogCall(functionName, 0u)
#define ISO9660_LOG_CALL(functionName, argumentCount, ...) \
    Iso9660LogCall(functionName, (unsigned int)(argumentCount), __VA_ARGS__)
#define ISO9660_LOG_EVENT(text) \
    Iso9660LogEvent(text)

#else

#define ISO9660_LOG_NAME(functionName)
#define ISO9660_LOG_CALL(functionName, argumentCount, ...)
#define ISO9660_LOG_EVENT(text)

#endif
