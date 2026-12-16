// Seuils de -expect, sans Windows.

#include "TestFramework.h"
#include "../src/Zorro/Expect.h"

using namespace az::zorro;

TEST(Expect_AnalyseDesConditions)
{
    std::wstring err;
    auto c = ParseCondition(L" PF > 1.5 ", err);
    CHECK(c && c->key == L"PF" && c->op == L">" && c->value == 1.5);
    c = ParseCondition(L"DD<=50", err);
    CHECK(c && c->op == L"<=" && c->value == 50);
    c = ParseCondition(L"Trades!=0", err);
    CHECK(c && c->op == L"!=");
    c = ParseCondition(L"Profit=-325", err);
    CHECK(c && c->op == L"=" && c->value == -325);
    CHECK(!ParseCondition(L"PF", err));
    CHECK(!ParseCondition(L">1", err));
    CHECK(!ParseCondition(L"PF>abc", err));
    CHECK(!ParseCondition(L"PF>>1", err));
    CHECK(!ParseCondition(L"PF=>1", err));
}

TEST(Expect_Evaluation)
{
    const std::map<std::wstring, std::wstring> r = {
        { L"PF", L"0.89" }, { L"DD_%", L"699.2" }, { L"Trades", L"254" }, { L"Commission_$", L"-916" }, { L"SR", L"" }
    };
    std::wstring err;
    auto ev = [&](const wchar_t* t) { return Evaluate(*ParseCondition(t, err), r); };
    CHECK(!ev(L"PF>1").ok);
    CHECK(ev(L"pf<1").ok);
    CHECK(ev(L"DD<700").ok);          // sans unité
    CHECK(ev(L"DD_%>=699.2").ok);     // avec unité, égalité en bord
    CHECK(ev(L"Trades=254").ok);
    CHECK(ev(L"commission<0").ok);
    CHECK(!ev(L"Inconnu>0").ok);
    CHECK(ev(L"Inconnu>0").message.find(L"inconnu") != std::wstring::npos);
    CHECK(!ev(L"SR>0").ok);
    CHECK(ev(L"SR>0").message.find(L"absente") != std::wstring::npos);
    CHECK(ev(L"PF>1").message.find(L"NON respecté") != std::wstring::npos);
}
