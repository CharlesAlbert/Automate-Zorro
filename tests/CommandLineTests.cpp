#include "TestFramework.h"
#include "../src/Engine/CommandLine.h"

using namespace az;

TEST(StripProgramName_Quoted)
{
    CHECK(StripProgramName(L"\"C:\\Program Files\\AZ\\AutomateZorro.exe\"  -test") == L"-test");
}

TEST(StripProgramName_Plain)
{
    CHECK(StripProgramName(L"AutomateZorro.exe -wait 5") == L"-wait 5");
    CHECK(StripProgramName(L"AutomateZorro.exe") == L"");
}

TEST(Parse_Empty)
{
    auto r = ParseCommandSequence(L"   ");
    CHECK(r.ok());
    CHECK(r.commands.empty());
}

TEST(Parse_SequenceKeepsOrderAndDuplicates)
{
    auto r = ParseCommandSequence(L"-open -wait 5 -test -wait 5 -screenshot \"result.png\"");
    CHECK(r.ok());
    CHECK_EQ(r.commands.size(), 5u);
    CHECK(r.commands[0].name == L"open");
    CHECK(r.commands[0].args.empty());
    CHECK(r.commands[1].name == L"wait");
    CHECK(r.commands[1].args.size() == 1 && r.commands[1].args[0] == L"5");
    CHECK(r.commands[3].name == L"wait");
    CHECK(r.commands[4].args[0] == L"result.png");
    CHECK_EQ(r.commands[4].index, 5u);
}

TEST(Parse_CommaSeparatedParameters)
{
    auto r = ParseCommandSequence(L"-slider 1, 50 -slider 2,75");
    CHECK(r.ok());
    CHECK(r.commands.size() == 2);
    CHECK(r.commands[0].args.size() == 2);
    CHECK(r.commands[0].args[0] == L"1");
    CHECK(r.commands[0].args[1] == L"50");
    CHECK(r.commands[1].args[1] == L"75");
}

TEST(Parse_CaseInsensitiveNames)
{
    auto r = ParseCommandSequence(L"-Wait-Ready 30");
    CHECK(r.ok());
    CHECK(r.commands[0].name == L"wait-ready");
    CHECK(r.commands[0].spelledName == L"-Wait-Ready");
}

TEST(Parse_NegativeNumbersAreParameters)
{
    auto r = ParseCommandSequence(L"-slider 1, -5 -offset -0.5");
    CHECK(r.ok());
    CHECK(r.commands.size() == 2);
    CHECK(r.commands[0].args[1] == L"-5");
    CHECK(r.commands[1].args.size() == 1 && r.commands[1].args[0] == L"-0.5");
}

TEST(Parse_QuotedCommasAndDashes)
{
    auto r = ParseCommandSequence(L"-type \"a, b\", \"-not-a-command\" -next");
    CHECK(r.ok());
    CHECK(r.commands.size() == 2);
    CHECK(r.commands[0].args.size() == 2);
    CHECK(r.commands[0].args[0] == L"a, b");
    CHECK(r.commands[0].args[1] == L"-not-a-command");
}

TEST(Parse_DoubledQuoteIsLiteral)
{
    auto r = ParseCommandSequence(L"-type \"il a dit \"\"bonjour\"\"\"");
    CHECK(r.ok());
    CHECK(r.commands[0].args[0] == L"il a dit \"bonjour\"");
}

TEST(Parse_BackslashIsLiteral)
{
    auto r = ParseCommandSequence(L"-log-dir \"C:\\Temp\\Zorro Logs\\\"");
    CHECK(r.ok());
    CHECK(r.commands[0].args[0] == L"C:\\Temp\\Zorro Logs\\");
}

TEST(Parse_InnerSpacesKeptOuterTrimmed)
{
    auto r = ParseCommandSequence(L"-asset   EUR/USD  ,  CA Screener   -x");
    CHECK(r.ok());
    CHECK(r.commands[0].args[0] == L"EUR/USD");
    CHECK(r.commands[0].args[1] == L"CA Screener");
}

TEST(Parse_ExplicitEmptyString)
{
    auto r = ParseCommandSequence(L"-type \"\"");
    CHECK(r.ok());
    CHECK(r.commands[0].args.size() == 1 && r.commands[0].args[0].empty());
}

TEST(Parse_ErrorEmptyParameter)
{
    auto r = ParseCommandSequence(L"-slider 1,,2");
    CHECK(!r.ok());
    CHECK_EQ(r.error->offset, 10u);
}

TEST(Parse_ErrorTrailingComma)
{
    auto r = ParseCommandSequence(L"-slider 1, -test");
    CHECK(!r.ok());
}

TEST(Parse_ErrorUnterminatedQuote)
{
    auto r = ParseCommandSequence(L"-select \"abc -test");
    CHECK(!r.ok());
    CHECK_EQ(r.error->offset, 8u);
}

TEST(Parse_ErrorParameterBeforeCommand)
{
    auto r = ParseCommandSequence(L"5 -wait 2");
    CHECK(!r.ok());
    CHECK_EQ(r.error->offset, 0u);
}

TEST(Parse_ErrorBadNameCharacter)
{
    auto r = ParseCommandSequence(L"-wait,5");
    CHECK(!r.ok());
    CHECK_EQ(r.error->offset, 5u);
}

TEST(Parse_DashInsideWordIsNotCommand)
{
    auto r = ParseCommandSequence(L"-select CA-Screener-SRD");
    CHECK(r.ok());
    CHECK(r.commands.size() == 1);
    CHECK(r.commands[0].args[0] == L"CA-Screener-SRD");
}
