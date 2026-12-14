#ifndef __GLIDELOG_H__
#define __GLIDELOG_H__

#include "glide.h"


#if defined(_DEBUG)

unsigned int GlideLogFloatBits(float value);

void GlideLogRecord(const char *pName, unsigned int dwCount, ...);

void GlideLogRecordOpenName(const char *pName);

#define GLIDE_LOG_NAME(functionName) \
    GlideLogRecord(functionName, 0u)
#define GLIDE_LOG_CALL(functionName, argumentCount, ...) \
    GlideLogRecord(functionName, (unsigned int)(argumentCount), __VA_ARGS__)

#define GLIDE_LOG_DRAW_NAME(functionName) \
    GlideLogRecordOpenName(functionName)

inline constexpr unsigned int GlideLogArgumentCap = 16;



inline constexpr int GlideDrawRecordVertexCap = 4096;

int GlideDrawRecordIsOpen();

void GlideRecordDrawBegin(int iVertexCount, const int *rgiIndexList,
    int iAntialiasMask, int fWriteVertexCount);

void GlideRecordDrawVertex(const GrVertex *pVertex);

void GlideRecordDrawEnd();

#else

#define GLIDE_LOG_NAME(functionName)
#define GLIDE_LOG_CALL(functionName, argumentCount, ...)
#define GLIDE_LOG_DRAW_NAME(functionName)

#endif

#endif
