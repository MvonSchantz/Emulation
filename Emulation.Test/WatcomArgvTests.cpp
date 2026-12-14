#include "pch.h"
#include "CppUnitTest.h"
#include "WatcomEmulation.h"

#include <string>
#include <vector>
#include <cstring>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std;

namespace EmulationTest
{
    TEST_CLASS(WatcomArgvTests)
    {
    public:

        static vector<string> SplitParameters(const string& strCommandLine)
        {
            vector<char> rgBuffer(strCommandLine.begin(), strCommandLine.end());
            vector<char*> rgPublishedParameters;
            vector<string> Parameters;
            char* pParmsEnd = NULL;
            unsigned int NumberOfParameters;
            unsigned int Parameter;

            rgBuffer.push_back('\0');
            rgPublishedParameters.resize(rgBuffer.size());
            NumberOfParameters = WatcomDosSplitParms(rgBuffer.data(), rgPublishedParameters.data(), &pParmsEnd);
            for (Parameter = 0; Parameter < NumberOfParameters; ++Parameter)
            {
                Parameters.push_back(string(rgPublishedParameters[Parameter]));
            }
            return Parameters;
        }

        static string SplitParametersAsText(const string& strCommandLine)
        {
            string ParametersAsText;
            vector<string> Parameters = SplitParameters(strCommandLine);

            for (size_t Parameter = 0; Parameter < Parameters.size(); ++Parameter)
            {
                if (Parameter != 0)
                {
                    ParametersAsText += "|";
                }
                ParametersAsText += Parameters[Parameter];
            }
            return ParametersAsText;
        }

        TEST_METHOD(SplitOnWhiteSpaces)
        {
            Assert::AreEqual(string("/c2|/d1"), SplitParametersAsText("/c2 /d1"));
            Assert::AreEqual(string("/c2|/d1"), SplitParametersAsText("  /c2  \t /d1  "));
            Assert::AreEqual(string(""), SplitParametersAsText(""));
            Assert::AreEqual(string(""), SplitParametersAsText("   \t  "));
        }

        TEST_METHOD(QuotesGroupWhiteSpacesAndAreDropped)
        {
            Assert::AreEqual(string("a b|c"), SplitParametersAsText("\"a b\" c"));
            Assert::AreEqual(string("a b|c d"), SplitParametersAsText("\"a b\" \"c d\""));
        }

        TEST_METHOD(QuoteInsideAParameterIsACharacterOfIt)
        {
            Assert::AreEqual(string("a\"b|c\"d"), SplitParametersAsText("a\"b c\"d"));
        }

        TEST_METHOD(BackslashEscapesAQuoteEverywhereAndABackslashInsideQuotes)
        {
            Assert::AreEqual(string("a\"b|x"), SplitParametersAsText("a\\\"b x"));
            Assert::AreEqual(string("a\"b|c"), SplitParametersAsText("\"a\\\"b\" c"));
            Assert::AreEqual(string("a\\b|c"), SplitParametersAsText("\"a\\\\b\" c"));
            Assert::AreEqual(string("a\\\\b|c"), SplitParametersAsText("a\\\\b c"));
        }

        TEST_METHOD(UnterminatedQuoteRunsToTheEndOfTheCommandline)
        {
            Assert::AreEqual(string("unterminated tail"), SplitParametersAsText("\"unterminated tail"));
            Assert::AreEqual(string(""), SplitParametersAsText("\"\""));
        }

        TEST_METHOD(CountingWalkWritesNothingAndReportsTheEndOfTheCommandline)
        {
            string Source = "/c2  \"a b\" /d1";
            vector<char> rgBuffer(Source.begin(), Source.end());
            vector<char> rgUntouched;
            char* pParmsEnd = NULL;
            unsigned int NumberOfParameters;

            rgBuffer.push_back('\0');
            rgUntouched = rgBuffer;
            NumberOfParameters = WatcomDosSplitParms(rgBuffer.data(), NULL, &pParmsEnd);

            Assert::AreEqual((size_t)3, (size_t)NumberOfParameters);
            Assert::IsTrue(memcmp(rgBuffer.data(), rgUntouched.data(), rgBuffer.size()) == 0,
                           L"the counting walk writes nothing to the command line");
            Assert::AreEqual((ptrdiff_t)Source.size(), (ptrdiff_t)(pParmsEnd - rgBuffer.data()),
                             L"the walk stopped at the terminator of the command line");
        }

        TEST_METHOD(ArgumentVectorHoldsTheProgramNameAndTheParameters)
        {
            int Argc = 0;
            char** Argv = NULL;
            void* pBlock = WatcomDosGetArgv("GAMES\\SYS\\ASSAULT.EXE", "/c2  \"a b\" /d1", &Argc, &Argv);

            Assert::IsNotNull(pBlock);
            Assert::IsNotNull(Argv);
            Assert::AreEqual(4, Argc);
            Assert::AreEqual(string("GAMES\\SYS\\ASSAULT.EXE"), string(Argv[0]));
            Assert::AreEqual(string("/c2"), string(Argv[1]));
            Assert::AreEqual(string("a b"), string(Argv[2]));
            Assert::AreEqual(string("/d1"), string(Argv[3]));
            Assert::IsNull(Argv[4]);

            free(pBlock);
        }

        TEST_METHOD(ParametersPointIntoTheBlockTheVectorIsBuiltIn)
        {
            int Argc = 0;
            char** Argv = NULL;
            void* pBlock = WatcomDosGetArgv("ASSAULT.EXE", "/c2 /d1", &Argc, &Argv);

            Assert::IsNotNull(pBlock);
            Assert::AreEqual(3, Argc);
            Assert::IsTrue(Argv[1] >= (char*)pBlock, L"the first parameter points into the block");
            Assert::IsTrue(Argv[2] > Argv[1], L"the parameters point at the command line copy in order");
            Assert::IsTrue(Argv[0] > Argv[2], L"the program name copy sits behind the parameters");

            free(pBlock);
        }

        TEST_METHOD(EmptyCommandlineAnswersTheProgramNameAlone)
        {
            int Argc = 0;
            char** Argv = NULL;
            void* pBlock = WatcomDosGetArgv("ASSAULT.EXE", "   ", &Argc, &Argv);

            Assert::IsNotNull(pBlock);
            Assert::AreEqual(1, Argc);
            Assert::AreEqual(string("ASSAULT.EXE"), string(Argv[0]));
            Assert::IsNull(Argv[1]);

            free(pBlock);
        }

        TEST_METHOD(ProgramNameDropsTheDriveSpecifierAndTheLeadingBackslash)
        {
            char rgProgramName[260];

            Assert::IsNotNull(WatcomDosProgramName("D:\\GAMES\\SYS\\ASSAULT.EXE", rgProgramName, 260));
            Assert::AreEqual(string("GAMES\\SYS\\ASSAULT.EXE"), string(rgProgramName));

            Assert::IsNotNull(WatcomDosProgramName("ASSAULT.EXE", rgProgramName, 260));
            Assert::AreEqual(string("ASSAULT.EXE"), string(rgProgramName));

            Assert::IsNotNull(WatcomDosProgramName("D:\\A\\B.C.D.EXE", rgProgramName, 260));
            Assert::AreEqual(string("A\\B.C.D.EXE"), string(rgProgramName));
        }

        TEST_METHOD(ProgramNameIsRefusedWhenItDoesNotFitTheBuffer)
        {
            char rgProgramName[8];

            Assert::IsNull(WatcomDosProgramName("D:\\GAMES\\SYS\\ASSAULT.EXE", rgProgramName, 8));
            Assert::IsNotNull(WatcomDosProgramName("D:\\EXE", rgProgramName, 8));
            Assert::AreEqual(string("EXE"), string(rgProgramName));
        }
    };
}
