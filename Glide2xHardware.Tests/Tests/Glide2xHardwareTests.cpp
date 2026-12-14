
#include <windows.h>
#include <string>
#include <vector>

#include <CppUnitTest.h>

#include "glide.h"
#include "glideutl.h"
#include "glideext.h"
#include "glidehardware.h"

extern "C" {
    extern const int DllCallForwardedCount;
    extern const char* const DllCallForwardedNames[];
    extern const void* const DllCallForwardedAddresses[];
}

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace
{
    const unsigned int c_iForwardedEntryPointCount = 121;

    std::string Narrow(const std::wstring& rgWide)
    {
        std::string rgNarrow;
        for (wchar_t wCharacter : rgWide)
        {
            rgNarrow.push_back((char) (unsigned char) wCharacter);
        }
        return rgNarrow;
    }

    std::wstring Wide(const std::string& rgNarrow)
    {
        std::wstring rgWide;
        for (char chCharacter : rgNarrow)
        {
            rgWide.push_back((wchar_t) (unsigned char) chCharacter);
        }
        return rgWide;
    }

    void FailWith(const std::string& rgMessage, const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo* pLineInfo)
    {
        Assert::Fail(Wide(rgMessage).c_str(), pLineInfo);
    }

    void CheckTrue(bool bCondition, const std::string& rgMessage,
                   const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo* pLineInfo)
    {
        Assert::IsTrue(bCondition, Wide(rgMessage).c_str(), pLineInfo);
    }

    void CheckEqual(unsigned int dwExpected, unsigned int dwActual, const std::string& rgMessage,
                    const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo* pLineInfo)
    {
        Assert::AreEqual(dwExpected, dwActual, Wide(rgMessage).c_str(), pLineInfo);
    }

    void CheckNotNull(const void* pvValue, const std::string& rgMessage,
                      const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo* pLineInfo)
    {
        Assert::IsNotNull(pvValue, Wide(rgMessage).c_str(), pLineInfo);
    }

#define CHECK_TRUE(condition, message) \
    CheckTrue((condition), (message), LINE_INFO())
#define CHECK_EQUAL(expected, actual, message) \
    CheckEqual((expected), (actual), (message), LINE_INFO())
#define CHECK_NOT_NULL(pointer, message) \
    CheckNotNull((pointer), (message), LINE_INFO())

    void CheckNoLogFile(const std::wstring& rgLog, const std::string& rgRunName)
    {
        const DWORD dwAttributes = GetFileAttributesW(rgLog.c_str());
        CheckTrue(dwAttributes == INVALID_FILE_ATTRIBUTES,
                  "this build of the layer has no log compiled in, so the run of " + rgRunName
                  + " wrote no log file; the file is at " + Narrow(rgLog),
                  LINE_INFO());
    }

    std::wstring FromAnsi(const char* pText)
    {
        std::wstring rgWide;
        for (const char* pCharacter = pText; *pCharacter != '\0'; pCharacter++)
        {
            rgWide.push_back((wchar_t) (unsigned char) *pCharacter);
        }
        return rgWide;
    }

    const std::wstring& TestRoot()
    {
        static std::wstring s_rgRoot;
        if (s_rgRoot.empty())
        {
            std::wstring rgPath = FromAnsi(__FILE__);
            rgPath = rgPath.substr(0, rgPath.find_last_of(L'\\'));
            rgPath = rgPath.substr(0, rgPath.find_last_of(L'\\'));
            s_rgRoot = rgPath;
        }
        return s_rgRoot;
    }

    const wchar_t* ConfigurationName()
    {
#ifdef _DEBUG
        return L"Debug";
#else
        return L"Release";
#endif
    }

    std::wstring BuiltFile(const wchar_t* pProject, const wchar_t* pFile)
    {
        const wchar_t rgSeparator[] = { L'\\', L'\0' };
        std::wstring rgPath = TestRoot() + rgSeparator + pProject + rgSeparator + L"Win32"
                              + rgSeparator + ConfigurationName() + rgSeparator + pFile;
        wchar_t rgFull[MAX_PATH];
        const DWORD dwLength = GetFullPathNameW(rgPath.c_str(), MAX_PATH, rgFull, nullptr);
        if (dwLength == 0 || dwLength >= MAX_PATH)
        {
            return rgPath;
        }
        return std::wstring(rgFull);
    }

    std::wstring TemporaryLogPath(const wchar_t* pName)
    {
        wchar_t rgTemp[MAX_PATH];
        const DWORD dwLength = GetTempPathW(MAX_PATH, rgTemp);
        if (dwLength == 0)
        {
            return std::wstring(L"glide2x_hardware_tests_") + pName + L".log";
        }
        return std::wstring(rgTemp) + L"glide2x_hardware_tests_" + pName + L".log";
    }

    std::string ReadWholeFile(const std::wstring& rgPath)
    {
        std::string rgText;
        const HANDLE hFile = CreateFileW(rgPath.c_str(), GENERIC_READ,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
        {
            return rgText;
        }
        for (;;)
        {
            char rgBuffer[4096];
            DWORD dwRead = 0;
            if (!ReadFile(hFile, rgBuffer, sizeof(rgBuffer), &dwRead, nullptr) || dwRead == 0)
            {
                break;
            }
            rgText.append(rgBuffer, dwRead);
        }
        CloseHandle(hFile);
        return rgText;
    }

    std::vector<std::string> SplitLines(const std::string& rgText)
    {
        std::vector<std::string> rgLines;
        size_t iStart = 0;
        for (;;)
        {
            const size_t iEnd = rgText.find('\n', iStart);
            if (iEnd == std::string::npos)
            {
                break;
            }
            std::string rgLine = rgText.substr(iStart, iEnd - iStart);
            if (!rgLine.empty() && rgLine.back() == '\r')
            {
                rgLine.pop_back();
            }
            rgLines.push_back(rgLine);
            iStart = iEnd + 1;
        }
        return rgLines;
    }

    std::string ShowLog(const std::string& rgText)
    {
        std::string rgSpelled = "\n";
        for (const std::string& rgLine : SplitLines(rgText))
        {
            rgSpelled += "    " + rgLine + "\n";
        }
        return rgSpelled;
    }

    const std::string* FindLineContaining(const std::vector<std::string>& rgLines,
                                          const std::string& rgNeedle)
    {
        for (const std::string& rgLine : rgLines)
        {
            if (rgLine.find(rgNeedle) != std::string::npos)
            {
                return &rgLine;
            }
        }
        return nullptr;
    }

    bool IsSequenceNumber(const std::string& rgLine)
    {
        if (rgLine.size() < 7 || rgLine[6] != ' ')
        {
            return false;
        }
        for (size_t iIndex = 0; iIndex < 6; iIndex++)
        {
            if (rgLine[iIndex] < '0' || rgLine[iIndex] > '9')
            {
                return false;
            }
        }
        return true;
    }

    std::string FormatSequence(unsigned int dwSequence)
    {
        std::string rgNumber = std::to_string(dwSequence);
        while (rgNumber.size() < 6)
        {
            rgNumber = "0" + rgNumber;
        }
        return rgNumber;
    }

    unsigned int CountCallLines(const std::vector<std::string>& rgLines, const std::string& rgName)
    {
        unsigned int dwCount = 0;
        for (const std::string& rgLine : rgLines)
        {
            if (!IsSequenceNumber(rgLine))
            {
                continue;
            }
            const std::string rgSpelled = rgLine.substr(7);
            if (rgSpelled == rgName)
            {
                dwCount++;
                continue;
            }
            if (rgSpelled.size() > rgName.size() && rgSpelled[rgName.size()] == ' '
                && rgSpelled.compare(0, rgName.size(), rgName) == 0)
            {
                dwCount++;
            }
        }
        return dwCount;
    }

    void RunTestProgram(const std::wstring& rgProgram, const std::wstring& rgTarget,
                        const std::wstring& rgLog, std::string& rgOutput, unsigned int& dwExitCode)
    {
        SetEnvironmentVariableW(L"GLIDE_HARDWARE_TARGET_DLL", rgTarget.c_str());
        SetEnvironmentVariableW(L"GLIDE_HARDWARE_LOG_PATH", rgLog.c_str());

        const std::wstring rgCommand = L"\"" + rgProgram + L"\" --target \"" + rgTarget
                                       + L"\" --log \"" + rgLog + L"\"";

        SECURITY_ATTRIBUTES security;
        security.nLength = sizeof(security);
        security.lpSecurityDescriptor = nullptr;
        security.bInheritHandle = TRUE;

        HANDLE hRead = nullptr;
        HANDLE hWrite = nullptr;
        if (!CreatePipe(&hRead, &hWrite, &security, 0))
        {
            dwExitCode = 0xFFFFFFFFu;
            rgOutput = "the test host could not open a pipe to read the output of the program";
            return;
        }
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW startup;
        ZeroMemory(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        startup.hStdOutput = hWrite;
        startup.hStdError = hWrite;
        startup.dwFlags = STARTF_USESTDHANDLES;

        PROCESS_INFORMATION process;
        ZeroMemory(&process, sizeof(process));
        std::vector<wchar_t> rgCommandBuffer(rgCommand.begin(), rgCommand.end());
        rgCommandBuffer.push_back(L'\0');

        const BOOL bStarted = CreateProcessW(nullptr, rgCommandBuffer.data(), nullptr, nullptr,
                                             TRUE, 0, nullptr, nullptr, &startup, &process);
        CloseHandle(hWrite);

        if (!bStarted)
        {
            dwExitCode = 0xFFFFFFFFu;
            rgOutput = "the test host could not start " + Narrow(rgProgram);
            CloseHandle(hRead);
            return;
        }

        for (;;)
        {
            char rgBuffer[4096];
            DWORD dwRead = 0;
            if (!ReadFile(hRead, rgBuffer, sizeof(rgBuffer), &dwRead, nullptr) || dwRead == 0)
            {
                break;
            }
            rgOutput.append(rgBuffer, dwRead);
        }
        CloseHandle(hRead);

        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD dwProcessExitCode = 0;
        GetExitCodeProcess(process.hProcess, &dwProcessExitCode);
        dwExitCode = dwProcessExitCode;
        CloseHandle(process.hProcess);
        CloseHandle(process.hThread);
    }
}

namespace Glide2xHardwareTest
{
    TEST_CLASS(Glide2xHardwareTests)
    {
    public:

        TEST_METHOD(ForwardedEntryPointTableAnswersEveryEntryPointOfTheHeaders)
        {
            CHECK_EQUAL((unsigned int) DllCallForwardedCount, c_iForwardedEntryPointCount,
                       "the headers declare as many entry points as the layer forwards");
            CHECK_EQUAL(g_iHardwareImportCount, (unsigned int) DllCallForwardedCount,
                       "the import table of the layer has one row per entry point of the headers");

            const std::vector<std::string> rgNames(DllCallForwardedNames,
                                                   DllCallForwardedNames + DllCallForwardedCount);
            for (size_t iIndex = 0; iIndex < rgNames.size(); iIndex++)
            {
                CHECK_NOT_NULL(DllCallForwardedAddresses[iIndex],
                             "the headers declare no address for " + rgNames[iIndex]);
            }
            for (size_t iIndex = 1; iIndex < rgNames.size(); iIndex++)
            {
                CHECK_TRUE(rgNames[iIndex - 1] < rgNames[iIndex],
                          "the entry point table names " + rgNames[iIndex] + " out of order");
            }

            for (const std::string& rgName : rgNames)
            {
                const GlideHardwareImport* pImport = nullptr;
                for (unsigned int iIndex = 0; iIndex < g_iHardwareImportCount; iIndex++)
                {
                    if (rgName == g_rgHardwareImports[iIndex].pName)
                    {
                        pImport = &g_rgHardwareImports[iIndex];
                        break;
                    }
                }
                CHECK_NOT_NULL(pImport, "the layer forwards no entry point named " + rgName);
                CHECK_EQUAL(pImport->dwArgumentBytes % 4, 0u,
                           "the argument byte count of " + rgName + " fills whole 4 byte slots");
                CHECK_NOT_NULL(pImport->ppSlot, "the forwarder of " + rgName + " has no slot");
            }
        }

        TEST_METHOD(StandInDriverLoadsAndAnswersEveryForwardedEntryPoint)
        {
            const std::wstring rgTarget = BuiltFile(L"StandIn", L"glide2x_stand_in.dll");
            const std::wstring rgLog = TemporaryLogPath(L"sequence");
            DeleteFileW(rgLog.c_str());

            std::string rgOutput;
            unsigned int dwExitCode = 0;
            RunTestProgram(BuiltFile(L"Sequence", L"Sequence.exe"), rgTarget, rgLog, rgOutput,
                           dwExitCode);

            CHECK_EQUAL(dwExitCode, 0u, "the sequence program did not pass:\n" + rgOutput);

#if defined(GLIDE_ENABLE_LOGGING)
            const std::string rgLogText = ReadWholeFile(rgLog);
            CHECK_TRUE(!rgLogText.empty(),
                      "the layer wrote no log at " + Narrow(rgLog));

            const std::vector<std::string> rgLines = SplitLines(rgLogText);
            CHECK_TRUE(FindLineContaining(rgLines, "logging to ") != nullptr,
                      "the log opens with the line naming the log file:" + ShowLog(rgLogText));
            CHECK_TRUE(FindLineContaining(rgLines, "loaded ===") != nullptr,
                      "the log records the driver it loaded:" + ShowLog(rgLogText));
            CHECK_TRUE(FindLineContaining(rgLines, "NOT LOADED") == nullptr,
                      "the log says the driver was loaded:" + ShowLog(rgLogText));

            const std::string rgResolvedLine = "entry points resolved: "
                                               + std::to_string(c_iForwardedEntryPointCount) + " of "
                                               + std::to_string(c_iForwardedEntryPointCount)
                                               + ", 0 missing";
            CHECK_TRUE(FindLineContaining(rgLines, rgResolvedLine) != nullptr,
                      "every entry point of the import table resolved in the stand-in driver:"
                      + ShowLog(rgLogText));

            unsigned int dwSequence = 0;
            for (const std::string& rgLine : rgLines)
            {
                if (!IsSequenceNumber(rgLine))
                {
                    continue;
                }
                dwSequence++;
                CHECK_TRUE(rgLine.compare(0, 6, FormatSequence(dwSequence)) == 0,
                          "the call lines are numbered in order, the run of the sequence program "
                          "has " + std::to_string(dwSequence) + " call lines; the line reads: "
                          + rgLine);
            }
            unsigned int dwIssuedCalls = 0;
            const std::string rgIssuedNeedle = "calls issued: ";
            const size_t iIssued = rgOutput.find(rgIssuedNeedle);
            if (iIssued != std::string::npos)
            {
                dwIssuedCalls = (unsigned int) strtoul(rgOutput.c_str() + iIssued
                                                        + rgIssuedNeedle.size(), nullptr, 10);
            }
            CHECK_TRUE(dwIssuedCalls > 0,
                       "the sequence program reports the number of calls it issued in its output:\n"
                       + rgOutput);
            CHECK_EQUAL(dwSequence, dwIssuedCalls,
                        "the log holds one call line for every call the sequence program issued, "
                        "and numbers them in the order of the calls: the log holds "
                        + std::to_string(dwSequence) + " call lines, the program issued "
                        + std::to_string(dwIssuedCalls));

            const char* rgExtensionNames[] = { "gxSetResolutionMode", "gxSetHighResolutionScaling",
                "gxSetWindowMode", "gxSetWindowTitle", "gxSetMemoryMode", "gxEnableLogging",
                "gxExportBoardState", "gxCaptureBoard" };
            for (const char* pName : rgExtensionNames)
            {
                CHECK_EQUAL(CountCallLines(rgLines, pName), 0u,
                            std::string("an extension entry point reached the call log: ") + pName);
            }
#else
            CheckNoLogFile(rgLog, "the sequence program");
#endif
        }

        TEST_METHOD(LogLinesSpellTheCallAndItsArgumentsTheWayTheEmulatorWritesThem)
        {
            const std::wstring rgLog = TemporaryLogPath(L"lines");
            DeleteFileW(rgLog.c_str());
            SetEnvironmentVariableW(L"GLIDE_HARDWARE_TARGET_DLL",
                                    BuiltFile(L"StandIn", L"glide2x_stand_in.dll").c_str());
            SetEnvironmentVariableW(L"GLIDE_HARDWARE_LOG_PATH", rgLog.c_str());

            grGlideInit();
            grSstSelect(0);
            grGammaCorrectionValue(1.0f);
            grClipWindow(0, 0, 639, 479);
            grTexDetailControl(GR_TMU0, 1, 0, 1.5f);
            grSstWinClose();
            gxSetResolutionMode(GX_RESOLUTION_HIGH);

#if defined(GLIDE_ENABLE_LOGGING)
            const std::string rgLogText = ReadWholeFile(rgLog);
            const std::vector<std::string> rgLines = SplitLines(rgLogText);

            CHECK_EQUAL(CountCallLines(rgLines, "grGlideInit"), 1u,
                        "the first call of the run is logged:" + ShowLog(rgLogText));
            CHECK_EQUAL(CountCallLines(rgLines, "grSstWinClose"), 1u, "the last call is logged");
            CHECK_TRUE(FindLineContaining(rgLines, "000003 grGammaCorrectionValue 3f800000")
                          != nullptr,
                      "a float argument logs as the bits that make it up:" + ShowLog(rgLogText));
            CHECK_TRUE(FindLineContaining(rgLines, "000004 grClipWindow 0 0 27f 1df") != nullptr,
                      "integer arguments log as hex words in the order of the declaration:"
                      + ShowLog(rgLogText));
            CHECK_TRUE(FindLineContaining(rgLines, "000005 grTexDetailControl 0 1 0 3fc00000")
                          != nullptr,
                      "a float argument logs its bits, the TMU of the call logs as its own value:"
                      + ShowLog(rgLogText));
            CHECK_EQUAL(CountCallLines(rgLines, "gxSetResolutionMode"), 0u,
                       "an extension entry point is not logged");
#else
            CheckNoLogFile(rgLog, "the in-process sequence of the log lines test");
#endif
        }

        TEST_METHOD(NoDriverIsReportedAndNothingForwardedIsAnswered)
        {
            const wchar_t rgSeparator[] = { L'\\', L'\0' };
            const std::wstring rgTarget = TestRoot() + rgSeparator
                                           + L"no_such_glide2x_driver_on_this_machine.dll";
            const std::wstring rgLog = TemporaryLogPath(L"nodriver");
            DeleteFileW(rgLog.c_str());

            std::string rgOutput;
            unsigned int dwExitCode = 0;
            RunTestProgram(BuiltFile(L"NoDriver", L"NoDriver.exe"), rgTarget, rgLog, rgOutput,
                           dwExitCode);

            CHECK_EQUAL(dwExitCode, 0u, "the no-driver program did not pass:\n" + rgOutput);

#if defined(GLIDE_ENABLE_LOGGING)
            const std::string rgLogText = ReadWholeFile(rgLog);
            const std::vector<std::string> rgLines = SplitLines(rgLogText);
            CHECK_TRUE(FindLineContaining(rgLines, "NOT LOADED") != nullptr,
                      "the log records the driver the layer could not load:" + ShowLog(rgLogText));
            const std::string rgResolvedLine = "entry points resolved: 0 of "
                                               + std::to_string(c_iForwardedEntryPointCount) + ", "
                                               + std::to_string(c_iForwardedEntryPointCount)
                                               + " missing";
            CHECK_TRUE(FindLineContaining(rgLines, rgResolvedLine) != nullptr,
                      "every entry point of the import table is missing from a driver that is not "
                      "there:" + ShowLog(rgLogText));

            const char* rgCalledNames[] = { "grGlideInit", "grSstWinOpen", "grSstScreenWidth",
                "grSstScreenHeight", "guFogTableIndexToW", "guEndianSwapWords",
                "guTexGetMipMapInfo", "grSstQueryHardware", "grGlideGetState", "grBufferSwap",
                "grDrawPoint", "grGlideShutdown", "grGlideGetVersion" };
            for (const char* pName : rgCalledNames)
            {
                CHECK_EQUAL(CountCallLines(rgLines, pName), 1u,
                           std::string("a call with no driver behind it is logged: ") + pName);
            }
            const char* rgExtensionNames[] = { "gxSetResolutionMode", "gxSetHighResolutionScaling",
                "gxSetWindowMode", "gxSetWindowTitle", "gxSetMemoryMode", "gxEnableLogging",
                "gxExportBoardState", "gxCaptureBoard" };
            for (const char* pName : rgExtensionNames)
            {
                CHECK_EQUAL(CountCallLines(rgLines, pName), 0u,
                            std::string("an extension entry point reached the call log: ") + pName);
            }
#else
            CheckNoLogFile(rgLog, "the no-driver program");
#endif
        }
    };
}
