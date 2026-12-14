#include "pch.h"
#include "CppUnitTest.h"
#include "DosEmulation.h"
#include "WatcomEmulation.h"

#include <stdio.h>
#include <string.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EmulationTest
{
    static const int ciPrinterWrite = 0;
    static const int ciPrinterInit = 1;
    static const int ciPrinterStatus = 2;

    static const int ciStatusTimeout = 0x80;
    static const int ciStatusNotEnabled = 0x08;
    static const int ciStatusOutOfPaper = 0x20;
    static const int ciStatusAcknowledge = 0x10;

    static const int ciStatusEmulatedPrinter = ciStatusTimeout | ciStatusAcknowledge;
    static const int ciStatusNoPrinter = ciStatusTimeout | ciStatusNotEnabled;

    static int ReadPortStatus(int iPort)
    {
        return _bios_printer(static_cast<unsigned int>(ciPrinterStatus), static_cast<unsigned int>(iPort), 0);
    }

    static int FindAvailablePrinter()
    {
        for (int iPort = 0; iPort < 8; iPort++)
        {
            int iInitialize = _bios_printer(static_cast<unsigned int>(ciPrinterInit), static_cast<unsigned int>(iPort), 0);
            int iStatus = ReadPortStatus(iPort);

            if (((iInitialize & ciStatusAcknowledge) != 0) && ((iStatus & ciStatusTimeout) != 0))
            {
                return iPort;
            }
        }

        return -1;
    }

    static void WriteToPort(int iPort, const char* strText)
    {
        for (const char* pCharacter = strText; *pCharacter != 0; pCharacter++)
        {
            _bios_printer(static_cast<unsigned int>(ciPrinterWrite), static_cast<unsigned int>(iPort), static_cast<unsigned int>(*pCharacter));
        }
    }

    static char ragzFileText[256];
    static const char* ReadFileText(const char* strFileName)
    {
        FILE* pFile = fopen(strFileName, "rb");

        if (pFile == nullptr)
        {
            return nullptr;
        }

        size_t iRead = fread(ragzFileText, 1, sizeof(ragzFileText) - 1, pFile);
        ragzFileText[iRead] = 0;
        fclose(pFile);

        return ragzFileText;
    }

    static void PreparePortFile(const char* strFileName, int bCreate)
    {
        remove(strFileName);

        if (!bCreate)
        {
            return;
        }

        FILE* pFile = fopen(strFileName, "wb");

        if (pFile != nullptr)
        {
            fclose(pFile);
        }
    }

    TEST_CLASS(WatcomPrinterTests)
    {
    public:
        TEST_METHOD(UnconfiguredPortAnswersNoPrinter)
        {
            Dos_SetPrinterPortFile(0, nullptr);

            int iStatus = ReadPortStatus(0);

            Assert::AreEqual(ciStatusNoPrinter, iStatus & 0xFF);
            Assert::IsTrue((iStatus & ciStatusAcknowledge) == 0);
            Assert::AreEqual(-1, FindAvailablePrinter());
        }

        TEST_METHOD(ConfiguredPortPassesTheProbe)
        {
            PreparePortFile("WatcomPrinterTests_Configured.txt", 0);
            Dos_SetPrinterPortFile(2, "WatcomPrinterTests_Configured.txt");

            int iInitialize = _bios_printer(ciPrinterInit, 2, 0);
            int iStatus = ReadPortStatus(2);

            Assert::AreEqual(ciStatusEmulatedPrinter, iStatus & 0xFF);
            Assert::IsTrue((iInitialize & ciStatusAcknowledge) != 0);
            Assert::IsTrue((iStatus & ciStatusTimeout) != 0);
            Assert::AreEqual(2, FindAvailablePrinter());

            Dos_SetPrinterPortFile(2, nullptr);
        }

        TEST_METHOD(WriteAppendsCharactersToThePortFile)
        {
            PreparePortFile("WatcomPrinterTests_Write.txt", 1);
            Dos_SetPrinterPortFile(1, "WatcomPrinterTests_Write.txt");

            WriteToPort(1, "Redguard Console Report\n");
            WriteToPort(1, "\n");

            const char* strFileText = ReadFileText("WatcomPrinterTests_Write.txt");

            Assert::IsNotNull(strFileText);
            Assert::AreEqual(std::string("Redguard Console Report\n\n"), std::string(strFileText));

            Dos_SetPrinterPortFile(1, nullptr);
        }

        TEST_METHOD(WriteToUnconfiguredPortWritesNothing)
        {
            PreparePortFile("WatcomPrinterTests_Unconfigured.txt", 0);
            Dos_SetPrinterPortFile(3, nullptr);

            int iAnswer = _bios_printer(ciPrinterWrite, 3, 'A');

            Assert::AreEqual(ciStatusNoPrinter, iAnswer & 0xFF);
            Assert::IsNull(ReadFileText("WatcomPrinterTests_Unconfigured.txt"));
        }

        TEST_METHOD(PrinterPortOutOfRangeAnswersNoPrinter)
        {
            PreparePortFile("WatcomPrinterTests_Range.txt", 1);
            Dos_SetPrinterPortFile(0, "WatcomPrinterTests_Range.txt");

            int iStatus = ReadPortStatus(8);

            Assert::AreEqual(ciStatusNoPrinter, iStatus & 0xFF);
            Assert::IsNull(Dos_GetPrinterPortFile(8));

            WriteToPort(9, "AB");

            const char* strFileText = ReadFileText("WatcomPrinterTests_Range.txt");

            Assert::IsNotNull(strFileText);
            Assert::AreEqual(std::string(""), std::string(strFileText));

            Dos_SetPrinterPortFile(0, nullptr);
        }

        TEST_METHOD(PrintReportWritesTheWholeReport)
        {
            PreparePortFile("WatcomPrinterTests_Report.txt", 1);
            Dos_SetPrinterPortFile(0, "WatcomPrinterTests_Report.txt");

            int iPort = FindAvailablePrinter();

            Assert::AreEqual(0, iPort);

            WriteToPort(iPort, "Redguard Console Report\n\n");
            WriteToPort(iPort, "message one\n");
            WriteToPort(iPort, "message two\n");
            _bios_printer(ciPrinterWrite, static_cast<unsigned int>(iPort), 12);
            _bios_printer(ciPrinterWrite, static_cast<unsigned int>(iPort), 10);

            const char* strFileText = ReadFileText("WatcomPrinterTests_Report.txt");

            Assert::IsNotNull(strFileText);
            Assert::AreEqual(std::string("Redguard Console Report\n\nmessage one\nmessage two\n\x0C\n"), std::string(strFileText));

            Dos_SetPrinterPortFile(0, nullptr);
        }
    };
}
