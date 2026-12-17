#include "Config.h"
#include "Text.h"

#include <algorithm>

namespace az {

const wchar_t* ToString(TradeRight r)
{
    switch (r) {
    case TradeRight::None: return L"Non";
    case TradeRight::Demo: return L"Demo";
    case TradeRight::Real: return L"Real";
    }
    return L"?";
}

std::optional<TradeRight> ParseTradeRight(const std::wstring& s)
{
    std::wstring v = ToLower(Trim(s));
    if (v == L"non") return TradeRight::None;
    if (v == L"demo") return TradeRight::Demo;
    if (v == L"real") return TradeRight::Real;
    return std::nullopt;
}

const wchar_t* ToString(AccountKind k)
{
    switch (k) {
    case AccountKind::Demo: return L"démo";
    case AccountKind::Real: return L"réel";
    case AccountKind::Unknown: return L"indéterminé (traité comme réel)";
    }
    return L"?";
}

AccountKind AccountKindFromText(const std::wstring& text)
{
    std::wstring v = ToLower(Trim(text));
    if (v == L"demo") return AccountKind::Demo;
    if (v == L"real") return AccountKind::Real;
    return AccountKind::Unknown;
}

bool RightPermits(TradeRight right, AccountKind kind)
{
    switch (right) {
    case TradeRight::Real: return true;
    case TradeRight::Demo: return kind == AccountKind::Demo; // Unknown est traité comme Real
    case TradeRight::None: return false;
    }
    return false;
}

namespace {

// Noms de clés admis pour les listes de [Trade] : singulier et pluriel, synonymes (décision du demandeur).
struct ListKey { const wchar_t* singular; const wchar_t* plural; };
const ListKey kScriptKey{ L"script", L"scripts" };
const ListKey kBrokerKey{ L"broker", L"brokers" };

bool Is(const std::wstring& key, const ListKey& k) { return key == k.singular || key == k.plural; }

// Liste séparée par des virgules ; un élément vide est une erreur.
std::optional<std::vector<std::wstring>> SplitList(const std::wstring& value)
{
    std::vector<std::wstring> items;
    size_t start = 0;
    while (true) {
        size_t comma = value.find(L',', start);
        std::wstring item = Trim(value.substr(start, comma == std::wstring::npos ? std::wstring::npos : comma - start));
        if (item.empty()) return std::nullopt;
        items.push_back(item);
        if (comma == std::wstring::npos) break;
        start = comma + 1;
    }
    return items;
}

bool Matches(const std::vector<std::wstring>& list, const std::wstring& value)
{
    if (list.empty()) return true; // clé absente : tous
    // Comparaison exacte, insensible à la casse, sans joker (décision du demandeur).
    const std::wstring v = ToLower(Trim(value));
    return std::any_of(list.begin(), list.end(), [&](const std::wstring& x) { return ToLower(x) == v; });
}

void ParseGeneral(const IniSection& s, Configuration& c)
{
    for (const auto& e : s.entries) {
        std::wstring key = ToLower(e.key);
        auto err = [&](const std::wstring& m) { c.errors.push_back({ e.line, m }); };
        if (key == L"onerror") {
            std::wstring v = ToLower(e.value);
            if (v != L"stop" && v != L"continue" && v != L"ask") { err(L"OnError : valeur '" + e.value + L"' inconnue (stop, continue ou ask)."); continue; }
            c.options[L"on-error"] = { v, e.line };
        } else if (key == L"timeout") {
            auto d = ParseDouble(e.value);
            if (!d || *d < 0 || *d > 86400) { err(L"Timeout : '" + e.value + L"' n'est pas une durée en secondes (0 à 86400)."); continue; }
            c.options[L"timeout"] = { Trim(e.value), e.line };
        } else if (key == L"runtimeout") {
            auto d = ParseDouble(e.value);
            if (!d || !(*d > 0) || *d > 86400) { err(L"RunTimeout : '" + e.value + L"' n'est pas une durée en secondes (supérieure à 0, au plus 86400)."); continue; }
            c.options[L"run-timeout"] = { Trim(e.value), e.line };
        } else if (key == L"erreurstolerees") {
            auto codes = ParseErrorCodes(e.value);
            if (!codes) { err(L"ErreursTolerees : '" + e.value + L"' n'est pas une liste de codes d'erreur Zorro (ex. 047, 048)."); continue; }
            c.options[L"tolerated-errors"] = { Join(*codes, L","), e.line };
        } else if (key == L"actionsautorisees") {
            auto items = SplitList(e.value);
            if (!items) { err(L"ActionsAutorisees : liste vide ou élément vide (ex. History, Download)."); continue; }
            c.options[L"allowed-actions"] = { Join(*items, L","), e.line };
        } else if (key == L"demononfiable") {
            auto items = SplitList(e.value);
            if (!items) { err(L"DemoNonFiable : liste vide ou élément vide (ex. CA-Bourse). Pour aucun, supprimer la clé."); continue; }
            c.demoUnreliableBrokers = *items;
            c.demoUnreliableLine = e.line;
        } else if (key == L"logdir") {
            if (e.value.empty()) { err(L"LogDir : valeur vide."); continue; }
            c.options[L"log-dir"] = { e.value, e.line };
        } else if (key == L"process") {
            if (e.value.empty()) { err(L"Process : valeur vide."); continue; }
            c.options[L"process"] = { e.value, e.line };
        } else {
            err(L"Clé '" + e.key + L"' inconnue dans [AutomateZorro] (OnError, Timeout, RunTimeout, ErreursTolerees, ActionsAutorisees, DemoNonFiable, LogDir, Process).");
        }
    }
}

void ParseTrade(const IniSection& s, Configuration& c)
{
    TradeRule rule;
    rule.line = s.line;
    bool hasRight = false, seenScript = false, seenBroker = false;
    for (const auto& e : s.entries) {
        std::wstring key = ToLower(e.key);
        auto err = [&](const std::wstring& m) { c.errors.push_back({ e.line, m }); };
        auto list = [&](bool& seen, std::vector<std::wstring>& target, const wchar_t* label) {
            if (seen) { err(std::wstring(label) + L" : défini deux fois dans la même section (singulier et pluriel)."); return; }
            seen = true;
            auto items = SplitList(e.value);
            if (!items) { err(std::wstring(label) + L" : liste vide ou élément vide. Pour « tous », supprimer la clé."); return; }
            target = *items;
        };
        if (key == L"trade") {
            auto r = ParseTradeRight(e.value);
            if (!r) { err(L"Trade : valeur '" + e.value + L"' inconnue (Non, Demo ou Real)."); continue; }
            rule.right = *r;
            hasRight = true;
        } else if (Is(key, kScriptKey)) {
            list(seenScript, rule.scripts, L"Script");
        } else if (Is(key, kBrokerKey)) {
            list(seenBroker, rule.brokers, L"Broker");
        } else if (key == L"compte" || key == L"comptes") {
            err(L"Clé '" + e.key + L"' supprimée : les comptes ne sont pas visibles dans Zorro "
                L"(le type Demo/Real est lu dans la liste Account). Retirer cette ligne.");
        } else {
            err(L"Clé '" + e.key + L"' inconnue dans [Trade] (Trade, Script(s), Broker(s)).");
        }
    }
    if (!hasRight) {
        c.errors.push_back({ s.line, L"Section [Trade] sans clé Trade= (Non, Demo ou Real)." });
        return;
    }
    c.tradeRules.push_back(std::move(rule));
}

void ParseTrain(const IniSection& s, Configuration& c)
{
    TrainRule rule;
    rule.line = s.line;
    bool hasRight = false, seenScript = false;
    for (const auto& e : s.entries) {
        std::wstring key = ToLower(e.key);
        auto err = [&](const std::wstring& m) { c.errors.push_back({ e.line, m }); };
        if (key == L"train") {
            std::wstring v = ToLower(Trim(e.value));
            if (v != L"non" && v != L"oui") { err(L"Train : valeur '" + e.value + L"' inconnue (Non ou Oui)."); continue; }
            rule.allowed = v == L"oui";
            hasRight = true;
        } else if (Is(key, kScriptKey)) {
            if (seenScript) { err(L"Script : défini deux fois dans la même section (singulier et pluriel)."); continue; }
            seenScript = true;
            auto items = SplitList(e.value);
            if (!items) { err(L"Script : liste vide ou élément vide. Pour « tous », supprimer la clé."); continue; }
            rule.scripts = *items;
        } else {
            err(L"Clé '" + e.key + L"' inconnue dans [Train] (Train, Script(s)).");
        }
    }
    if (!hasRight) {
        c.errors.push_back({ s.line, L"Section [Train] sans clé Train= (Non ou Oui)." });
        return;
    }
    c.trainRules.push_back(std::move(rule));
}

} // namespace

bool IsActionAllowed(const std::vector<std::wstring>& allowed, const std::wstring& item)
{
    const std::wstring t = Trim(item);
    if (t.empty()) return false;
    return std::any_of(allowed.begin(), allowed.end(), [&](const std::wstring& x) { return IEquals(Trim(x), t); });
}

std::optional<std::vector<std::wstring>> ParseErrorCodes(const std::wstring& value)
{
    auto items = SplitList(value);
    if (!items) return std::nullopt;
    std::vector<std::wstring> codes;
    for (const auto& item : *items) {
        if (item.empty() || item.size() > 3) return std::nullopt;
        for (wchar_t ch : item)
            if (ch < L'0' || ch > L'9') return std::nullopt;
        std::wstring code = std::wstring(3 - item.size(), L'0') + item;
        if (std::find(codes.begin(), codes.end(), code) == codes.end()) codes.push_back(code);
    }
    return codes;
}

Configuration NoConfiguration()
{
    return Configuration{};
}

Configuration ParseConfiguration(const std::string& bytes, const std::wstring& path)
{
    Configuration c;
    c.path = path;
    c.fileFound = true;
    IniDocument doc = ParseIni(bytes);
    c.errors = doc.errors;
    bool generalSeen = false;
    for (const auto& s : doc.sections) {
        std::wstring name = ToLower(s.name);
        if (name == L"automatezorro") {
            if (generalSeen) { c.errors.push_back({ s.line, L"Section [AutomateZorro] répétée." }); continue; }
            generalSeen = true;
            ParseGeneral(s, c);
        } else if (name == L"trade") {
            ParseTrade(s, c);
        } else if (name == L"train") {
            ParseTrain(s, c);
        } else {
            c.errors.push_back({ s.line, L"Section [" + s.name + L"] inconnue ([AutomateZorro], [Trade] ou [Train])." });
        }
    }
    std::stable_sort(c.errors.begin(), c.errors.end(), [](const IniError& a, const IniError& b) { return a.line < b.line; });
    if (!c.errors.empty()) {
        // Au moindre doute : aucune option et aucun droit ne sont retenus.
        c.options.clear();
        c.tradeRules.clear();
        c.trainRules.clear();
    }
    return c;
}

TradeDecision Configuration::EvaluateTrade(const std::wstring& script, const std::wstring& broker,
                                           TradeRight limit) const
{
    TradeDecision d;
    if (!fileFound) { d.reason = L"aucun fichier de configuration : ordres refusés"; return d; }
    if (!valid()) { d.reason = L"configuration invalide (" + path + L") : ordres refusés"; return d; }
    // Au moindre doute : une entité vide ou illisible ne doit pas correspondre à une liste « tous ».
    if (Trim(script).empty() || Trim(broker).empty()) {
        d.reason = L"script ou broker vide ou illisible dans Zorro : ordres refusés";
        return d;
    }

    for (const auto& r : tradeRules) {
        if (Matches(r.scripts, script) && Matches(r.brokers, broker)) {
            d.right = r.right;
            d.ruleLine = r.line;
        }
    }
    if (d.ruleLine == 0) {
        d.reason = L"aucune section [Trade] ne correspond à script=" + script + L", broker=" + broker +
                   L" : ordres refusés";
        return d;
    }
    d.reason = L"section [Trade] ligne " + std::to_wstring(d.ruleLine) + L" : Trade=" + ToString(d.right);
    if (static_cast<int>(limit) < static_cast<int>(d.right)) {
        d.right = limit;
        d.reason += std::wstring(L", restreint à ") + ToString(limit) + L" par -trade-limit";
    }
    return d;
}

TrainDecision Configuration::EvaluateTrain(const std::wstring& script) const
{
    TrainDecision d;
    if (!fileFound) { d.reason = L"aucun fichier de configuration : Train refusé"; return d; }
    if (!valid()) { d.reason = L"configuration invalide (" + path + L") : Train refusé"; return d; }
    if (Trim(script).empty()) { d.reason = L"script vide ou illisible dans Zorro : Train refusé"; return d; }
    for (const auto& r : trainRules) {
        if (Matches(r.scripts, script)) {
            d.allowed = r.allowed;
            d.ruleLine = r.line;
        }
    }
    if (d.ruleLine == 0) {
        d.reason = L"aucune section [Train] ne correspond au script " + script + L" : Train refusé";
        return d;
    }
    d.reason = L"section [Train] ligne " + std::to_wstring(d.ruleLine) + L" : Train=" + (d.allowed ? L"Oui" : L"Non");
    return d;
}

OrderDecision Configuration::EvaluateOrder(const std::wstring& script, const std::wstring& broker,
                                           AccountKind kind, TradeRight limit) const
{
    TradeDecision t = EvaluateTrade(script, broker, limit);
    OrderDecision o;
    o.right = t.right;
    std::wstring account = std::wstring(L" ; compte ") + ToString(kind);
    if (kind == AccountKind::Demo && IsDemoUnreliable(broker)) {
        kind = AccountKind::Real;
        account += L" traité comme réel (broker " + Trim(broker) + L" dans DemoNonFiable, ligne " +
                   std::to_wstring(demoUnreliableLine) + L")";
    }
    o.allowed = RightPermits(t.right, kind);
    o.reason = t.reason + account + (o.allowed ? L" : ordre autorisé" : L" : ordre refusé");
    return o;
}

bool Configuration::IsDemoUnreliable(const std::wstring& broker) const
{
    const std::wstring b = Trim(broker);
    if (b.empty()) return false;
    return std::any_of(demoUnreliableBrokers.begin(), demoUnreliableBrokers.end(),
                       [&](const std::wstring& x) { return IEquals(Trim(x), b); });
}

} // namespace az
