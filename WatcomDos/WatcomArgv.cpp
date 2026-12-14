#include "pch.h"
#include "WatcomEmulation.h"

#include <stdlib.h>
#include <string.h>

namespace
{
    constexpr char QuoteNone = 0;
    constexpr char QuoteDelimiter = 1;

    size_t AlignToPointerWidth(size_t uiSize)
    {
        return (uiSize + sizeof(char*) - 1) & ~(sizeof(char*) - 1);
    }
}

unsigned int WatcomDosSplitParms(char* strParms, char** rgParms, char** ppParmsEnd)
{
    char* pParms = strParms;
    char* pParameterStart;
    unsigned int NumberOfParameters = 0;

    for (;;)
    {
        while (*pParms == ' ' || *pParms == '\t')
        {
            ++pParms;
        }
        if (*pParms == '\0')
        {
            break;
        }
        char StateQuote = QuoteNone;
        if (*pParms == '\"')
        {
            ++pParms;
            StateQuote = QuoteDelimiter;
        }
        char* pParameterWrite = pParameterStart = pParms;
        while (!(*pParms == '\"' && StateQuote == QuoteDelimiter))
        {
	        if ((*pParms == ' ' || *pParms == '\t') && StateQuote == QuoteNone)
            {
                break;
            }
            if (*pParms == '\0')
            {
                break;
            }
            if (*pParms == '\\' && (pParms[1] == '\"' || (pParms[1] == '\\' && StateQuote == QuoteDelimiter)))
            {
                ++pParms;
            }
            if (rgParms != nullptr)
            {
                *(pParameterWrite++) = *pParms;
            }
            ++pParms;
        }
        if (rgParms != nullptr)
        {
            rgParms[NumberOfParameters] = pParameterStart;
            ++NumberOfParameters;

            if (*pParms == '\0')
            {
                *pParameterWrite = '\0';
                break;
            }
            *pParameterWrite = '\0';
            ++pParms;
        }
        else
        {
            ++NumberOfParameters;
            if (*pParms == '\0')
            {
                break;
            }
            ++pParms;
        }
    }

    *ppParmsEnd = pParms;
    return NumberOfParameters;
}

void* WatcomDosGetArgv(const char* strProgramName, const char* strCmdLine, int* piArgc, char*** prgArgv)
{
    size_t CmdLineLength = strlen(strCmdLine) + 1;
    size_t ProgramNameLength = strlen(strProgramName) + 1;
    char* pParmsEnd;

    unsigned int MaxNumberOfArguments = WatcomDosSplitParms(const_cast<char*>(strCmdLine), nullptr, &pParmsEnd) + 1;
    size_t ArgumentVectorOffset = AlignToPointerWidth(CmdLineLength);
    size_t ProgramNameOffset = ArgumentVectorOffset + (MaxNumberOfArguments + 1) * sizeof(char*);
    char* pBlock = static_cast<char*>(malloc(ProgramNameOffset + ProgramNameLength));
    if (pBlock == nullptr)
    {
        *piArgc = 0;
        *prgArgv = nullptr;
        return nullptr;
    }

    memcpy(pBlock, strCmdLine, CmdLineLength);
    memcpy(pBlock + ProgramNameOffset, strProgramName, ProgramNameLength);

    char** rgArgv = (char**)(pBlock + ArgumentVectorOffset);
    rgArgv[0] = pBlock + ProgramNameOffset;

    unsigned int NumberOfParameters = WatcomDosSplitParms(pBlock, rgArgv + 1, &pParmsEnd) + 1;
    rgArgv[NumberOfParameters] = nullptr;

    *piArgc = static_cast<int>(NumberOfParameters);
    *prgArgv = rgArgv;
    return pBlock;
}

const char* WatcomDosProgramName(const char* strPath, char* strProgramName, unsigned int uiBufferSize)
{
    const char* pName = strPath;

    if (pName[0] != '\0' && pName[1] == ':')
    {
        pName += 2;
    }
    if (pName[0] == '\\' || pName[0] == '/')
    {
        ++pName;
    }

    if (strlen(pName) + 1 > uiBufferSize)
    {
        return nullptr;
    }
    strcpy(strProgramName, pName);
    return strProgramName;
}
