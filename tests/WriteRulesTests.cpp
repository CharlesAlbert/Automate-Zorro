// Règles des commandes -select, -asset et -slider (sans Windows).

#include "TestFramework.h"
#include "../src/Zorro/WriteRules.h"

using namespace az::zorro;

namespace {
const std::vector<std::wstring> kScripts = { L"[Change Folder]", L"[New Script]", L"Workshop4", L"CA_Screener_SRD_Rejeu", L"Alice2a" };
}

TEST(Write_EntreeSpeciale)
{
    CHECK(IsSpecialComboItem(L"[Change Folder]"));
    CHECK(IsSpecialComboItem(L"  [New Script]"));
    CHECK(!IsSpecialComboItem(L"Workshop4"));
    CHECK(!IsSpecialComboItem(L""));
}

TEST(Write_CorrespondanceExacteInsensibleALaCasse)
{
    CHECK_EQ(MatchComboItem(kScripts, L"workshop4", L"script").index, 2);
    CHECK_EQ(MatchComboItem(kScripts, L"  CA_Screener_SRD_Rejeu ", L"script").index, 3);
}

TEST(Write_EntreeSpecialeRefusee)
{
    auto m = MatchComboItem(kScripts, L"[Change Folder]", L"script");
    CHECK_EQ(m.index, -1);
    CHECK(m.error.find(L"spéciale") != std::wstring::npos);
    CHECK(ValidateItemName(L"[New Script]", L"script").has_value());
    CHECK(ValidateItemName(L"  ", L"script").has_value());
    CHECK(!ValidateItemName(L"Workshop4", L"script").has_value());
}

TEST(Write_AbsentAvecSuggestion)
{
    auto m = MatchComboItem(kScripts, L"Workshp4", L"script");
    CHECK_EQ(m.index, -1);
    CHECK(m.error.find(L"« Workshop4 »") != std::wstring::npos);
    // Un préfixe ne suffit pas : pas de sélection approximative.
    CHECK_EQ(MatchComboItem(kScripts, L"Work", L"script").index, -1);
    // Jamais de suggestion vers une entrée spéciale.
    auto s = MatchComboItem(kScripts, L"Change Folder", L"script");
    CHECK(s.error.find(L"[Change Folder]") == std::wstring::npos);
}

TEST(Write_AmbiguiteRefusee)
{
    std::vector<std::wstring> items = { L"EUR/USD", L"eur/usd" };
    auto m = MatchComboItem(items, L"EUR/USD", L"actif");
    CHECK_EQ(m.index, -1);
    CHECK(m.error.find(L"plusieurs") != std::wstring::npos);
}

TEST(Write_ArgumentsSlider)
{
    std::wstring e;
    auto r = ParseSliderArgs({ L"2", L" 75 " }, e);
    CHECK(r.has_value());
    CHECK_EQ(r->number, 2);
    CHECK_EQ(r->position, 75L);
    CHECK(ParseSliderArgs({ L"3", L"-5" }, e).has_value()); // la plage réelle est vérifiée sur le curseur
    CHECK(!ParseSliderArgs({ L"0", L"5" }, e));
    CHECK(!ParseSliderArgs({ L"4", L"5" }, e));
    CHECK(!ParseSliderArgs({ L"1", L"2.5" }, e));
    CHECK(!ParseSliderArgs({ L"1", L"" }, e));
    CHECK(!ParseSliderArgs({ L"1" }, e));
    CHECK(ParseSliderArgs({ L"1", L"32767" }, e).has_value());
    CHECK(ParseSliderArgs({ L"1", L"-32768" }, e).has_value());
    CHECK(!ParseSliderArgs({ L"1", L"32768" }, e));
    CHECK(!ParseSliderArgs({ L"1", L"-32769" }, e));
}

TEST(Write_ZorroOccupe)
{
    CHECK(!BusyReason(L"Test", L"Test").has_value());
    CHECK(!BusyReason(L"Test", L"&Test").has_value());
    CHECK(!BusyReason(L"Trade", L"trade").has_value());
    CHECK(BusyReason(L"Test", L"Stop").has_value());
    CHECK(BusyReason(L"Train", L"").has_value());
}

TEST(Write_VersionDansLeTitre)
{
    CHECK(ZorroVersionFromTitle(L"Zorro64 3.11 - CA_Screener_SRD_Rejeu") == std::optional<std::wstring>(L"Zorro64 3.11"));
    CHECK(ZorroVersionFromTitle(L"Zorro64 3.11") == std::optional<std::wstring>(L"Zorro64 3.11"));
    CHECK(ZorroVersionFromTitle(L"Zorro 2.66 - Z12") == std::optional<std::wstring>(L"Zorro 2.66"));
    CHECK(!ZorroVersionFromTitle(L"Zorro64").has_value());
    CHECK(!ZorroVersionFromTitle(L"Zorro64 3.11b - x").has_value());
    CHECK(!ZorroVersionFromTitle(L"Zorro64 - x").has_value());
    CHECK(!ZorroVersionFromTitle(L"Notepad 3.11 - x").has_value());
    CHECK(!ZorroVersionFromTitle(L"").has_value());
}

TEST(Write_VersionValideeSeulement)
{
    CHECK(!WriteRefusalForTitle(L"Zorro64 3.11 - CA_Screener_SRD_Rejeu").has_value());
    CHECK(!WriteRefusalForTitle(L"zorro64 3.11 - x").has_value());
    auto other = WriteRefusalForTitle(L"Zorro64 3.12 - x");
    CHECK(other.has_value() && other->find(L"-inspect") != std::wstring::npos);
    CHECK(WriteRefusalForTitle(L"Zorro 3.11 - x").has_value());  // 32 bits : non validé
    CHECK(WriteRefusalForTitle(L"Sans titre").has_value());
}
