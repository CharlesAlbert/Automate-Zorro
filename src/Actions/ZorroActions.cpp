#include "ZorroActions.h"
#include "../Engine/Json.h"
#include "../Engine/Text.h"
#include "../Version.h"
#include "../WinApi/Controls.h"
#include "../WinApi/System.h"
#include "../WinApi/WindowDiscovery.h"
#include "../Zorro/ControlMap.h"
#include "../Zorro/ZorroTarget.h"

#include <filesystem>
#include <fstream>
#include <map>

namespace az {

namespace {

namespace fs = std::filesystem;
using zorro::TextPolicy;

constexpr int kMaxComboItems = 250;

// ---------------------------------------------------------------------------
// Lecture d'un contrôle selon la politique de confidentialité.

struct ControlSnapshot {
    win::WindowInfo info;
    std::wstring role;
    TextPolicy policy = TextPolicy::Read;
    std::wstring text;              // vide si masqué
    std::wstring readError;
    bool isCombo = false, isTrackBar = false, isListBox = false, isButton = false;
    win::ComboState combo;
    win::TrackBarState track;
    win::ListBoxState list;
};

ControlSnapshot Snapshot(const win::WindowInfo& w, std::uintptr_t root)
{
    ControlSnapshot s;
    s.info = w;
    std::wstring cls = ToLower(w.className);
    if (w.parent == root) s.role = zorro::RoleOf(w.controlId);
    else if (w.parent != 0 && ToLower(win::DescribeWindow(w.parent).className) == L"combobox")
        s.role = L"(zone d'édition interne d'une ComboBox)";
    s.policy = zorro::TextPolicyFor(w.controlId, w.className, w.parent == root);

    s.isCombo = cls == L"combobox";
    s.isTrackBar = cls == L"msctls_trackbar32";
    s.isListBox = cls == L"listbox";
    s.isButton = cls == L"button";

    // Règle impérative : aucun message de lecture n'est envoyé aux contrôles masqués.
    if (s.policy == TextPolicy::MaskCredential || s.policy == TextPolicy::MaskByDefault) return s;

    if (s.isCombo) {
        s.combo = win::ReadCombo(w.handle, kMaxComboItems);
        s.text = s.combo.selectedText;
        s.readError = s.combo.error;
    } else if (s.isTrackBar) {
        s.track = win::ReadTrackBar(w.handle);
        s.readError = s.track.error;
    } else if (s.isListBox) {
        s.list = win::ReadListBoxCount(w.handle);
        s.readError = s.list.error;
    } else {
        std::wstring err;
        if (auto t = win::ReadControlText(w.handle, &err)) s.text = *t;
        else s.readError = err;
    }
    return s;
}

std::wstring DisplayText(const ControlSnapshot& s)
{
    if (s.policy == TextPolicy::MaskCredential || s.policy == TextPolicy::MaskByDefault) return Redacted();
    if (s.isListBox) return s.list.ok ? L"<" + std::to_wstring(s.list.count) + L" ligne(s), contenu non lu>" : L"";
    return s.text;
}

std::wstring Hex(unsigned long v)
{
    wchar_t b[16];
    swprintf(b, 16, L"0x%08lX", v);
    return b;
}

std::optional<zorro::Target> RequireTarget(Context& ctx, ActionResult& failure)
{
    std::wstring error;
    auto t = zorro::FindTarget(ctx, error);
    if (!t) failure = ActionResult::Failure(error);
    return t;
}

std::wstring ElevationText(std::optional<bool> e)
{
    return !e ? L"inconnu" : (*e ? L"oui" : L"non");
}

bool WriteUtf8File(const fs::path& path, const std::string& content, std::wstring& error)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (f) f << "\xEF\xBB\xBF" << content;
    if (!f) { error = L"écriture impossible : " + path.wstring(); return false; }
    return true;
}

fs::path OutputDirectory(const Context& ctx, const Args& a)
{
    if (!a.empty()) return fs::path(a[0]);
    std::wstring d = ctx.Setting(L"log-dir");
    return d.empty() ? win::ExecutableDirectory() / L"Logs" : fs::path(d);
}

// ---------------------------------------------------------------------------
// -inspect

ActionResult Inspect(Context& ctx, const Args& a)
{
    ActionResult failure;
    auto target = RequireTarget(ctx, failure);
    if (!target) return failure;

    const auto& mainWnd = target->mainWindow;
    std::vector<ControlSnapshot> controls;
    for (const auto& w : win::ChildWindows(mainWnd.handle)) controls.push_back(Snapshot(w, mainWnd.handle));

    const bool selfElevated = win::IsCurrentProcessElevated();
    const auto zorroElevated = win::IsProcessElevated(target->pid);
    const std::wstring capturedAt = win::TimestampIso();

    fs::path dir = OutputDirectory(ctx, a);
    std::error_code ec;
    fs::create_directories(dir, ec);
    // Nom unique (millisecondes, PID, suffixe si besoin) : "-inspect -inspect" n'écrase rien.
    const fs::path jsonPath = win::UniquePath(dir, L"AutomateZorro-Inspect-" + win::TimestampForFile(), L".json");
    const fs::path csvPath = fs::path(jsonPath).replace_extension(L".csv");
    const fs::path txtPath = fs::path(jsonPath).replace_extension(L".txt");

    int readErrors = 0, masked = 0, credentials = 0;
    for (const auto& c : controls) {
        if (!c.readError.empty()) ++readErrors;
        if (c.policy == TextPolicy::MaskCredential) ++credentials;
        if (c.policy == TextPolicy::MaskCredential || c.policy == TextPolicy::MaskByDefault) ++masked;
    }

    // --- JSON
    JsonWriter j;
    j.BeginObject()
        .Field(L"outil", std::wstring(AUTOMATEZORRO_NAME) + L" " + AUTOMATEZORRO_VERSION)
        .Field(L"dateCapture", capturedAt)
        .Field(L"processus", target->processName)
        .Field(L"pid", target->pid)
        .Field(L"automateEleve", selfElevated)
        .Field(L"zorroEleve", ElevationText(zorroElevated))
        .Key(L"fenetrePrincipale").BeginObject()
            .Field(L"titre", mainWnd.title)
            .Field(L"classe", mainWnd.className)
            .Field(L"handle", win::HandleText(mainWnd.handle))
            .Field(L"x", mainWnd.rect.x).Field(L"y", mainWnd.rect.y)
            .Field(L"largeur", mainWnd.rect.width).Field(L"hauteur", mainWnd.rect.height)
            .Field(L"style", Hex(mainWnd.style))
        .EndObject()
        .Key(L"autresFenetres").BeginArray();
    for (const auto& w : target->otherWindows) {
        j.BeginObject()
            .Field(L"titre", w.title).Field(L"classe", w.className)
            .Field(L"visible", w.visible).Field(L"handle", win::HandleText(w.handle))
        .EndObject();
    }
    j.EndArray()
        .Key(L"confidentialite").BeginObject()
            .Key(L"identifiantsJamaisLus").BeginArray().Number(1000LL).Number(1001LL).EndArray()
            .Key(L"editionsLues").BeginArray()
                .Number(static_cast<long long>(zorro::id::PeriodEdit)).Number(static_cast<long long>(zorro::id::Slider1Edit))
                .Number(static_cast<long long>(zorro::id::Slider2Edit)).Number(static_cast<long long>(zorro::id::Slider3Edit))
            .EndArray()
            .Field(L"regle", L"Zones de saisie masquées par défaut ; contenu des ListBox non lu.")
        .EndObject()
        .Field(L"nombreControles", static_cast<long long>(controls.size()))
        .Field(L"erreursLecture", readErrors)
        .Key(L"controles").BeginArray();
    int index = 0;
    for (const auto& c : controls) {
        j.BeginObject()
            .Field(L"index", ++index)
            .Field(L"profondeur", c.info.depth)
            .Field(L"controlId", c.info.controlId)
            .Field(L"role", c.role)
            .Field(L"classe", c.info.className)
            .Field(L"texte", DisplayText(c))
            .Field(L"politiqueTexte", zorro::ToString(c.policy))
            .Field(L"visible", c.info.visible)
            .Field(L"actif", c.info.enabled)
            .Field(L"x", c.info.rect.x).Field(L"y", c.info.rect.y)
            .Field(L"largeur", c.info.rect.width).Field(L"hauteur", c.info.rect.height)
            .Field(L"handle", win::HandleText(c.info.handle))
            .Field(L"parent", win::HandleText(c.info.parent))
            .Field(L"style", Hex(c.info.style));
        if (!c.readError.empty()) j.Field(L"erreurLecture", c.readError);
        if (c.isCombo && c.combo.error.empty() && c.policy == TextPolicy::Read) {
            j.Key(L"comboBox").BeginObject()
                .Field(L"nombreElements", c.combo.count)
                .Field(L"indexSelectionne", c.combo.selected)
                .Field(L"texteSelectionne", c.combo.selectedText)
                .Field(L"tronque", c.combo.truncated)
                .Key(L"elements").BeginArray();
            for (const auto& item : c.combo.items) j.String(item);
            j.EndArray().EndObject();
        }
        if (c.isTrackBar && c.track.ok) {
            j.Key(L"trackBar").BeginObject()
                .Field(L"minimum", c.track.minimum).Field(L"maximum", c.track.maximum)
                .Field(L"position", c.track.position)
            .EndObject();
        }
        j.EndObject();
    }
    j.EndArray().EndObject();
    std::wstring writeError;
    if (!WriteUtf8File(jsonPath, j.Str() + "\n", writeError)) return ActionResult::Failure(writeError);

    // --- CSV
    std::wstring csv = L"Index;Profondeur;ControlId;Role;Classe;Texte;PolitiqueTexte;Visible;Actif;X;Y;Largeur;Hauteur;Handle;Parent;Style;Detail;ErreurLecture\r\n";
    index = 0;
    for (const auto& c : controls) {
        std::wstring detail;
        if (c.isCombo && c.policy == TextPolicy::Read && c.combo.error.empty())
            detail = L"Elements=" + std::to_wstring(c.combo.count) + L"; Selection=" + std::to_wstring(c.combo.selected);
        if (c.isTrackBar && c.track.ok)
            detail = L"Plage=" + std::to_wstring(c.track.minimum) + L".." + std::to_wstring(c.track.maximum) +
                     L"; Position=" + std::to_wstring(c.track.position);
        std::vector<std::wstring> f = {
            std::to_wstring(++index), std::to_wstring(c.info.depth), std::to_wstring(c.info.controlId), c.role,
            c.info.className, DisplayText(c), zorro::ToString(c.policy),
            c.info.visible ? L"oui" : L"non", c.info.enabled ? L"oui" : L"non",
            std::to_wstring(c.info.rect.x), std::to_wstring(c.info.rect.y),
            std::to_wstring(c.info.rect.width), std::to_wstring(c.info.rect.height),
            win::HandleText(c.info.handle), win::HandleText(c.info.parent), Hex(c.info.style), detail, c.readError
        };
        for (size_t i = 0; i < f.size(); ++i) csv += (i ? L";" : L"") + CsvField(f[i]);
        csv += L"\r\n";
    }
    if (!WriteUtf8File(csvPath, ToUtf8(csv), writeError)) return ActionResult::Failure(writeError);

    // --- TXT
    std::wstring txt;
    txt += L"AUTOMATEZORRO - INVENTAIRE NATIF DE LA FENÊTRE ZORRO\r\n";
    txt += L"Outil              : " + std::wstring(AUTOMATEZORRO_NAME) + L" " + AUTOMATEZORRO_VERSION + L"\r\n";
    txt += L"Date               : " + capturedAt + L"\r\n";
    txt += L"Processus          : " + target->processName + L" (PID " + std::to_wstring(target->pid) + L")\r\n";
    txt += L"Fenêtre            : " + mainWnd.title + L"\r\n";
    txt += L"Classe fenêtre     : " + mainWnd.className + L"\r\n";
    txt += L"Élévation          : automate " + std::wstring(selfElevated ? L"oui" : L"non") +
           L", Zorro " + ElevationText(zorroElevated) + L"\r\n";
    txt += L"Contrôles enfants  : " + std::to_wstring(controls.size()) + L"\r\n";
    txt += L"Textes masqués     : " + std::to_wstring(masked) + L", dont " + std::to_wstring(credentials) +
           L" identifiant(s) de connexion (IDs 1000/1001 enfants directs, jamais lus) ; les autres sont des saisies hors liste blanche\r\n";
    txt += L"Erreurs de lecture : " + std::to_wstring(readErrors) + L"\r\n";
    txt += L"Autres fenêtres    : " + std::to_wstring(target->otherWindows.size()) + L"\r\n\r\n";
    for (const auto& c : controls) {
        wchar_t head[160];
        swprintf(head, 160, L"%lsID=%-5d %-18ls %-8ls ", std::wstring(static_cast<size_t>(std::max(0, c.info.depth - 1)) * 2, L' ').c_str(),
                 c.info.controlId, c.info.className.c_str(), c.info.enabled ? L"actif" : L"inactif");
        std::wstring line = head;
        if (!c.role.empty()) line += L"[" + c.role + L"] ";
        line += L"Texte=" + DisplayText(c);
        if (c.isCombo && c.policy == TextPolicy::Read && c.combo.error.empty())
            line += L" | Éléments=" + std::to_wstring(c.combo.count) + L", Sélection=" + std::to_wstring(c.combo.selected);
        if (c.isTrackBar && c.track.ok)
            line += L" | Plage=" + std::to_wstring(c.track.minimum) + L".." + std::to_wstring(c.track.maximum) +
                    L", Position=" + std::to_wstring(c.track.position);
        if (!c.info.visible) line += L" | invisible";
        if (!c.readError.empty()) line += L" | ERREUR : " + c.readError;
        txt += line + L"\r\n";
    }
    txt += L"\r\nJSON : " + jsonPath.wstring() + L"\r\nCSV  : " + csvPath.wstring() + L"\r\n";
    if (!WriteUtf8File(txtPath, ToUtf8(txt), writeError)) return ActionResult::Failure(writeError);

    ctx.log.Info(L"    Fenêtre : " + mainWnd.title + L" (PID " + std::to_wstring(target->pid) + L")");
    ctx.log.Info(L"    Contrôles : " + std::to_wstring(controls.size()) + L", textes masqués : " + std::to_wstring(masked) +
                 L", erreurs de lecture : " + std::to_wstring(readErrors));
    ctx.log.Info(L"    JSON : " + jsonPath.wstring());
    ctx.log.Info(L"    CSV  : " + csvPath.wstring());
    ctx.log.Info(L"    TXT  : " + txtPath.wstring());
    if (readErrors) ctx.log.Warning(L"    Certaines lectures ont échoué : voir le rapport.");
    return ActionResult::Success(L"inventaire écrit");
}

// ---------------------------------------------------------------------------
// -status

ActionResult Status(Context& ctx, const Args&)
{
    ActionResult failure;
    auto target = RequireTarget(ctx, failure);
    if (!target) return failure;
    const auto root = target->mainWindow.handle;

    std::map<int, ControlSnapshot> byId;
    for (const auto& w : win::ChildWindows(root))
        if (w.parent == root && w.controlId > 0 && !byId.count(w.controlId)) byId.emplace(w.controlId, Snapshot(w, root));

    auto text = [&](int id) -> std::wstring {
        auto it = byId.find(id);
        if (it == byId.end()) return L"<absent>";
        if (!it->second.readError.empty()) return L"<erreur : " + it->second.readError + L">";
        return DisplayText(it->second);
    };
    auto slider = [&](const wchar_t* name, int label, int track, int edit) {
        std::wstring line = std::wstring(name) + L" : ";
        auto it = byId.find(track);
        if (it == byId.end()) return line + L"<absent>";
        if (label) line += L"libellé=\"" + text(label) + L"\" ";
        if (it->second.track.ok)
            line += L"position=" + std::to_wstring(it->second.track.position) + L" (plage " +
                    std::to_wstring(it->second.track.minimum) + L".." + std::to_wstring(it->second.track.maximum) + L")";
        line += L" valeur affichée=" + text(edit);
        if (!it->second.info.visible) line += L" [invisible]";
        return line;
    };
    auto button = [&](const wchar_t* name, int id) {
        auto it = byId.find(id);
        if (it == byId.end()) return std::wstring(name) + L"=<absent>";
        return std::wstring(name) + L"=" + (it->second.info.enabled ? L"actif" : L"inactif");
    };

    namespace zid = zorro::id;
    std::vector<std::wstring> lines = {
        L"Fenêtre  : " + target->mainWindow.title + L" (PID " + std::to_wstring(target->pid) + L")",
        L"Broker   : " + text(zid::Broker),
        L"Account  : " + text(zid::Account) + L" (type : " + ToString(AccountKindFromText(text(zid::Account))) + L")",
        L"Script   : " + text(zid::Script),
        L"Asset    : " + text(zid::Asset),
        L"Action   : " + text(zid::Action),
        slider(L"Period ", 0, zid::PeriodSlider, zid::PeriodEdit),
        slider(L"Slider1", zid::Slider1Label, zid::Slider1, zid::Slider1Edit),
        slider(L"Slider2", zid::Slider2Label, zid::Slider2, zid::Slider2Edit),
        slider(L"Slider3", zid::Slider3Label, zid::Slider3, zid::Slider3Edit),
        L"Boutons  : " + button(L"Test", zid::Test) + L", " + button(L"Train", zid::Train) + L", " +
            button(L"Trade", zid::Trade) + L", " + button(L"Result", zid::Result) + L", " + button(L"Edit", zid::Edit),
        L"Messages : " + text(zid::Messages),
    };
    for (const auto& l : lines) ctx.log.Info(L"    " + l);
    return ActionResult::Success();
}

// ---------------------------------------------------------------------------
// -find

ActionResult Find(Context& ctx, const Args&)
{
    ActionResult failure;
    auto target = RequireTarget(ctx, failure);
    if (!target) return failure;
    const auto& w = target->mainWindow;
    return ActionResult::Success(L"\"" + w.title + L"\" PID " + std::to_wstring(target->pid) + L", HWND " +
                                 win::HandleText(w.handle) + L", classe " + w.className);
}

} // namespace

void RegisterZorroActions(Registry& r)
{
    const std::wstring global = L"1. Moteur";
    const std::wstring diag = L"2. Diagnostic Zorro (lecture seule)";
    {
        CommandSpec s;
        s.name = L"process"; s.category = global; s.syntax = L"-process <nom>";
        s.summary = L"Nom du processus Zorro à piloter (défaut : Zorro64).";
        s.kind = CommandKind::Global; s.minArgs = s.maxArgs = 1;
        s.run = [](Context& c, const Args& a) { c.settings[L"process"] = a[0]; return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"pid"; s.category = global; s.syntax = L"-pid <numéro>";
        s.summary = L"Choisit l'instance de Zorro quand plusieurs sont ouvertes.";
        s.kind = CommandKind::Global; s.minArgs = s.maxArgs = 1;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            auto v = ParseInt(a[0]);
            if (!v || *v <= 0 || *v > 0xFFFFFFFFLL) return L"'" + a[0] + L"' n'est pas un PID valide.";
            return std::nullopt;
        };
        s.run = [](Context& c, const Args& a) { c.settings[L"pid"] = Trim(a[0]); return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"find"; s.category = diag; s.syntax = L"-find";
        s.summary = L"Localise la fenêtre principale de Zorro ; échoue si elle est introuvable.";
        s.run = Find;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"status"; s.category = diag; s.syntax = L"-status";
        s.summary = L"Affiche l'état des contrôles connus (stratégie, actif, curseurs, boutons).";
        s.run = Status;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"inspect"; s.category = diag; s.syntax = L"-inspect [répertoire]";
        s.summary = L"Inventaire complet des contrôles (JSON, CSV, TXT), données sensibles masquées.";
        s.details =
            L"    Écrit AutomateZorro-Inspect-<date>.json/.csv/.txt dans le répertoire indiqué,\n"
            L"    ou à défaut dans le répertoire des journaux.\n"
            L"    Les champs 1000 (Login) et 1001 (code secret) ne reçoivent aucun message de lecture.\n"
            L"    Les autres zones de saisie sont masquées sauf Period et Slider1-3 ; le contenu de la\n"
            L"    liste des messages n'est pas lu (seul le nombre de lignes l'est).";
        s.maxArgs = 1;
        s.run = Inspect;
        r.Add(s);
    }
}

} // namespace az
