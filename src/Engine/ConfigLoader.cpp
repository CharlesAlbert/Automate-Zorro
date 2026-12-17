#include "ConfigLoader.h"
#include "Text.h"

#include <cstdint>
#include <fstream>
#include <sstream>

namespace az {

namespace fs = std::filesystem;

namespace {

constexpr std::uintmax_t kMaxConfigSize = 1024 * 1024;

const wchar_t* kOrigCommandLine = L"ligne de commande";

std::wstring IniOrigin(int line)
{
    return L".ini ligne " + std::to_wstring(line);
}

} // namespace

TradeRight TradeLimit(const Context& ctx)
{
    auto r = ParseTradeRight(ctx.Setting(L"trade-limit", L"Real"));
    return r ? *r : TradeRight::None; // valeur validée en amont ; au moindre doute : aucun droit
}

std::optional<std::wstring> LoadConfiguration(Context& ctx, const fs::path& workingDir, const std::wstring& exeStem)
{
    // Réglages déjà fixés par la ligne de commande : prioritaires.
    for (const auto& kv : ctx.settings) ctx.settingOrigin[kv.first] = kOrigCommandLine;

    const std::wstring explicitPath = ctx.Setting(L"config");
    const fs::path path = explicitPath.empty() ? workingDir / (exeStem + L".ini") : fs::path(explicitPath);

    std::error_code ec;
    const bool exists = fs::exists(path, ec);
    if (!exists) {
        if (!explicitPath.empty())
            return L"Fichier de configuration introuvable (-config) : " + path.wstring();
        ctx.config = NoConfiguration();
        ctx.configExpectedPath = fs::absolute(path, ec).wstring();
        return std::nullopt;
    }

    const fs::path full = fs::absolute(path, ec);
    if (!fs::is_regular_file(path, ec))
        return L"Configuration : " + full.wstring() + L" n'est pas un fichier.";
    auto size = fs::file_size(path, ec);
    if (ec || size > kMaxConfigSize)
        return L"Configuration : " + full.wstring() + L" est illisible ou trop volumineux (1 Mo maximum).";

    std::ifstream in(path, std::ios::binary);
    if (!in) return L"Configuration : impossible d'ouvrir " + full.wstring() + L".";
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) return L"Configuration : erreur de lecture de " + full.wstring() + L".";

    Configuration cfg = ParseConfiguration(buffer.str(), full.wstring());
    if (!cfg.valid()) {
        std::wstring msg = L"Configuration invalide : " + full.wstring() + L"\n";
        for (const auto& e : cfg.errors)
            msg += L"    " + (e.line ? L"ligne " + std::to_wstring(e.line) + L" : " : std::wstring()) + e.message + L"\n";
        msg += L"    Corriger le fichier : au moindre doute, AutomateZorro refuse de s'exécuter (et donc de passer des ordres).";
        return msg;
    }

    // Application : défauts < .ini < ligne de commande.
    for (const auto& [key, v] : cfg.options) {
        if (key == L"on-error") {
            ctx.onError = v.value == L"stop" ? ErrorPolicy::Stop : v.value == L"continue" ? ErrorPolicy::Continue : ErrorPolicy::Ask;
            ctx.settingOrigin[key] = IniOrigin(v.line);
        } else if (key == L"timeout") {
            ctx.timeoutSeconds = ParseDouble(v.value).value_or(ctx.timeoutSeconds);
            ctx.settingOrigin[key] = IniOrigin(v.line);
        } else if (key == L"tolerated-errors") {
            ctx.toleratedErrors = ParseErrorCodes(v.value).value_or(std::vector<std::wstring>{});
            ctx.settingOrigin[key] = IniOrigin(v.line);
        } else if (key == L"allowed-actions") {
            ctx.allowedActions.clear();
            size_t start = 0;
            while (true) {
                size_t comma = v.value.find(L',', start);
                ctx.allowedActions.push_back(v.value.substr(start, comma == std::wstring::npos ? std::wstring::npos : comma - start));
                if (comma == std::wstring::npos) break;
                start = comma + 1;
            }
            ctx.settingOrigin[key] = IniOrigin(v.line);
        } else if (key == L"run-timeout") {
            ctx.runTimeoutSeconds = ParseDouble(v.value).value_or(ctx.runTimeoutSeconds);
            ctx.settingOrigin[key] = IniOrigin(v.line);
        } else if (!ctx.settings.count(key)) {
            ctx.settings[key] = v.value;
            ctx.settingOrigin[key] = IniOrigin(v.line);
        }
    }
    ctx.config = std::move(cfg);
    return std::nullopt;
}

std::vector<std::wstring> DescribeConfiguration(const Context& ctx)
{
    std::vector<std::wstring> lines;
    const Configuration& c = ctx.config;
    auto origin = [&](const std::wstring& key) {
        auto it = ctx.settingOrigin.find(key);
        return it == ctx.settingOrigin.end() ? std::wstring(L"défaut") : it->second;
    };
    auto value = [&](const std::wstring& key, const std::wstring& def) { return ctx.Setting(key, def); };

    lines.push_back(L"Configuration effective :");
    lines.push_back(L"  OnError  = " + std::wstring(ToString(ctx.onError)) + L"   (" + origin(L"on-error") +
                    L" ; un -on-error de la séquence s'applique à partir de sa position)");
    std::wostringstream t;
    t << ctx.timeoutSeconds;
    lines.push_back(L"  Timeout  = " + t.str() + L" s   (" + origin(L"timeout") + L" ; idem pour -timeout)");
    std::wostringstream rt;
    rt << ctx.runTimeoutSeconds;
    lines.push_back(L"  RunTimeout = " + rt.str() + L" s   (" + origin(L"run-timeout") + L" ; délai de -test/-train sans paramètre)");
    lines.push_back(L"  ErreursTolerees = " + (ctx.toleratedErrors.empty() ? std::wstring(L"aucune") : Join(ctx.toleratedErrors, L", ")) +
                    L"   (" + origin(L"tolerated-errors") + L" ; erreurs Zorro qui ne font pas échouer -test/-train)");
    lines.push_back(L"  ActionsAutorisees = " + (ctx.allowedActions.empty() ? std::wstring(L"aucune") : Join(ctx.allowedActions, L", ")) +
                    L"   (" + origin(L"allowed-actions") + L")");
    lines.push_back(L"  DemoNonFiable = " + (c.demoUnreliableBrokers.empty() ? std::wstring(L"aucun") : Join(c.demoUnreliableBrokers, L", ")) +
                    (c.demoUnreliableBrokers.empty() ? std::wstring(L"   (défaut)")
                                                     : L"   (.ini ligne " + std::to_wstring(c.demoUnreliableLine) + L" ; compte Demo traité comme réel pour ces brokers)"));
    lines.push_back(L"  LogDir   = " + value(L"log-dir", L"Logs à côté de l'exécutable") + L"   (" + origin(L"log-dir") + L")");
    lines.push_back(L"  Process  = " + value(L"process", L"Zorro64") + L"   (" + origin(L"process") + L")");
    if (ctx.settings.count(L"pid")) lines.push_back(L"  Pid      = " + value(L"pid", L"") + L"   (" + origin(L"pid") + L")");
    lines.push_back(L"  -trade-limit = " + std::wstring(ToString(TradeLimit(ctx))) + L"   (" +
                    (ctx.settings.count(L"trade-limit") ? std::wstring(kOrigCommandLine) : std::wstring(L"défaut : aucune restriction")) + L")");
    if (!c.fileFound) {
        lines.push_back(L"  Ordres : refusés (aucun fichier de configuration)");
    } else if (c.tradeRules.empty()) {
        lines.push_back(L"  Ordres : refusés (aucune section [Trade])");
    } else {
        lines.push_back(L"  Sections [Trade], dans l'ordre (la dernière qui correspond gagne ; droit initial Non) :");
        for (const auto& r : c.tradeRules) {
            auto list = [](const std::vector<std::wstring>& l) { return l.empty() ? std::wstring(L"tous") : Join(l, L","); };
            lines.push_back(L"    ligne " + std::to_wstring(r.line) + L" : Trade=" + ToString(r.right) +
                            L"  Script=" + list(r.scripts) + L"  Broker=" + list(r.brokers));
        }
    }
    if (!c.fileFound) {
        lines.push_back(L"  Train  : refusé (aucun fichier de configuration)");
    } else if (c.trainRules.empty()) {
        lines.push_back(L"  Train  : refusé (aucune section [Train])");
    } else {
        lines.push_back(L"  Sections [Train], dans l'ordre (la dernière qui correspond gagne ; défaut Non) :");
        for (const auto& r : c.trainRules)
            lines.push_back(L"    ligne " + std::to_wstring(r.line) + L" : Train=" + (r.allowed ? L"Oui" : L"Non") +
                            L"  Script=" + (r.scripts.empty() ? std::wstring(L"tous") : Join(r.scripts, L",")));
    }
    return lines;
}

} // namespace az
