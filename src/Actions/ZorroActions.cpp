#include "ZorroActions.h"
#include "../Engine/Json.h"
#include "../Engine/Text.h"
#include "../Version.h"
#include "../WinApi/Controls.h"
#include "../WinApi/System.h"
#include "../WinApi/WindowDiscovery.h"
#include "../Zorro/Archive.h"
#include "../Zorro/ControlMap.h"
#include "../Zorro/Expect.h"
#include "../Zorro/Performance.h"
#include "../Zorro/Report.h"
#include "../Zorro/RunRules.h"
#include "../Zorro/TradeRules.h"
#include "../Zorro/WriteRules.h"
#include "../Zorro/ZorroTarget.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <set>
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
        .Field(L"outil", AutomateZorroIdentity())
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
    txt += L"Outil              : " + AutomateZorroIdentity() + L"\r\n";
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

ActionResult Status(Context& ctx, const Args& a)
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
    if (a.empty()) return ActionResult::Success();

    // État en JSON pour un autre programme (mêmes valeurs, mêmes masquages que le texte).
    auto boolOrNull = [&](JsonWriter& j, int id) -> JsonWriter& {
        auto it = byId.find(id);
        return it == byId.end() ? j.Null() : j.Bool(it->second.info.enabled);
    };
    std::optional<std::wstring> busy;
    for (const auto& [id, name] : { std::pair<int, const wchar_t*>{ zid::Test, L"Test" }, { zid::Train, L"Train" }, { zid::Trade, L"Trade" } }) {
        auto it = byId.find(id);
        if (it == byId.end() || !it->second.readError.empty()) { busy = std::wstring(L"bouton ") + name + L" absent ou illisible : état inconnu"; break; }
        if (auto b = zorro::BusyReason(name, it->second.text)) { busy = b; break; }
    }
    auto buttonLabel = [&](int id) -> std::optional<std::wstring> {
        auto it = byId.find(id);
        if (it == byId.end() || !it->second.readError.empty()) return std::nullopt;
        return it->second.text;
    };
    const zorro::ZorroActivity activity = zorro::ClassifyActivity(buttonLabel(zid::Test), buttonLabel(zid::Train), buttonLabel(zid::Trade));
    JsonWriter j;
    j.BeginObject()
        .Field(L"outil", AutomateZorroIdentity())
        .Field(L"date", win::TimestampIso())
        .Field(L"processus", target->processName)
        .Field(L"pid", target->pid)
        .Field(L"fenetre", target->mainWindow.title);
    j.Key(L"versionZorro");
    if (auto v = zorro::ZorroVersionFromTitle(target->mainWindow.title)) j.String(*v); else j.Null();
    j.Field(L"versionValidee", !zorro::WriteRefusalForTitle(target->mainWindow.title).has_value())
        .Field(L"broker", text(zid::Broker))
        .Field(L"compte", text(zid::Account))
        .Field(L"typeCompte", ToString(AccountKindFromText(text(zid::Account))))
        .Field(L"script", text(zid::Script))
        .Field(L"actif", text(zid::Asset))
        .Field(L"action", text(zid::Action));
    auto trackJson = [&](const wchar_t* key, int label, int track, int edit) {
        j.Key(key).BeginObject();
        if (label) j.Field(L"libelle", text(label));
        auto it = byId.find(track);
        if (it != byId.end() && it->second.track.ok) {
            j.Field(L"position", static_cast<long long>(it->second.track.position))
                .Field(L"minimum", static_cast<long long>(it->second.track.minimum))
                .Field(L"maximum", static_cast<long long>(it->second.track.maximum));
        }
        j.Field(L"valeur", text(edit)).EndObject();
    };
    trackJson(L"period", 0, zid::PeriodSlider, zid::PeriodEdit);
    trackJson(L"slider1", zid::Slider1Label, zid::Slider1, zid::Slider1Edit);
    trackJson(L"slider2", zid::Slider2Label, zid::Slider2, zid::Slider2Edit);
    trackJson(L"slider3", zid::Slider3Label, zid::Slider3, zid::Slider3Edit);
    j.Key(L"boutonsActifs").BeginObject();
    for (const auto& [id, name] : { std::pair<int, const wchar_t*>{ zid::Test, L"Test" }, { zid::Train, L"Train" }, { zid::Trade, L"Trade" },
                                    { zid::Result, L"Result" }, { zid::Edit, L"Edit" } }) {
        j.Key(name);
        boolOrNull(j, id);
    }
    j.EndObject();
    j.Field(L"auRepos", !busy.has_value());
    j.Field(L"activite", zorro::ToString(activity));
    j.Key(L"occupation");
    if (busy) j.String(*busy); else j.Null();
    j.Key(L"lignesMessages");
    if (auto it = byId.find(zid::Messages); it != byId.end() && it->second.list.ok)
        j.Number(static_cast<long long>(it->second.list.count));
    else
        j.Null();
    j.EndObject();
    std::wstring writeError;
    const fs::path file(Trim(a[0]));
    if (file.has_parent_path()) { std::error_code ec; fs::create_directories(file.parent_path(), ec); }
    if (!WriteUtf8File(file, j.Str() + "\n", writeError)) return ActionResult::Failure(writeError);
    return ActionResult::Success(L"état écrit dans " + file.wstring());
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

// ---------------------------------------------------------------------------
// Réglages réversibles : -select, -asset, -slider.
//
// Garde-fous communs, vérifiés juste avant d'écrire :
//  - fenêtre redétectée, version de Zorro validée (titre), contrôle présent, visible et actif ;
//  - Zorro au repos : les boutons Test, Train et Trade affichent leur libellé de repos ;
//  - liste lue en entier (sinon refus) ; entrées spéciales [..] jamais sélectionnées ;
//  - relecture après écriture : l'état affiché doit être celui demandé.
// Aucun clic n'est envoyé ; seules les notifications d'une sélection à la souris le sont.

constexpr double kSettleSeconds = 0.3; // laisse Zorro traiter la notification avant la relecture

struct LiveWindow {
    zorro::Target target;
    std::map<int, win::WindowInfo> byId; // enfants directs de la fenêtre principale
};

std::optional<LiveWindow> Locate(Context& ctx, ActionResult& failure)
{
    auto t = RequireTarget(ctx, failure);
    if (!t) return std::nullopt;
    if (auto refusal = zorro::WriteRefusalForTitle(t->mainWindow.title)) {
        failure = ActionResult::Failure(*refusal);
        return std::nullopt;
    }
    LiveWindow lw{ *t, {} };
    const auto root = t->mainWindow.handle;
    for (const auto& w : win::ChildWindows(root))
        if (w.parent == root && w.controlId > 0 && !lw.byId.count(w.controlId)) lw.byId.emplace(w.controlId, w);
    return lw;
}

const win::WindowInfo* Usable(const LiveWindow& lw, int controlId, const std::wstring& name, const std::wstring& cls,
                              ActionResult& failure)
{
    auto it = lw.byId.find(controlId);
    if (it == lw.byId.end() || !IEquals(it->second.className, cls)) {
        failure = ActionResult::Failure(name + L" (ID " + std::to_wstring(controlId) + L") introuvable dans la fenêtre Zorro.");
        return nullptr;
    }
    if (!it->second.visible) { failure = ActionResult::Failure(name + L" : contrôle invisible, modification refusée."); return nullptr; }
    if (!it->second.enabled) { failure = ActionResult::Failure(name + L" : contrôle inactif, modification refusée."); return nullptr; }
    return &it->second;
}

// Zorro au repos ? Au moindre doute (bouton absent ou illisible), refus.
std::optional<std::wstring> NotIdle(const LiveWindow& lw)
{
    namespace zid = zorro::id;
    const std::pair<int, const wchar_t*> buttons[] = { { zid::Test, L"Test" }, { zid::Train, L"Train" }, { zid::Trade, L"Trade" } };
    for (const auto& [id, label] : buttons) {
        auto it = lw.byId.find(id);
        if (it == lw.byId.end()) return std::wstring(L"bouton ") + label + L" introuvable : état de Zorro inconnu.";
        std::wstring err;
        auto text = win::ReadControlText(it->second.handle, &err);
        if (!text) return std::wstring(L"bouton ") + label + L" illisible (" + err + L") : état de Zorro inconnu.";
        if (auto busy = zorro::BusyReason(label, *text)) return busy;
    }
    return std::nullopt;
}

unsigned NotifyTimeoutMs(const Context& ctx)
{
    double ms = ctx.timeoutSeconds * 1000.0;
    return static_cast<unsigned>(std::clamp(ms, 1000.0, 60000.0));
}

std::wstring Uncertain(const std::wstring& what, const win::MessageResult& r)
{
    return what + L" : " + win::DescribeFailure(r) + L". État incertain : vérifier avec -status.";
}

ActionResult SelectInCombo(Context& ctx, int controlId, const std::wstring& listName, const std::wstring& what,
                           const std::wstring& wanted,
                           const std::function<std::optional<std::wstring>(const std::wstring&)>& guard = {})
{
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* combo = Usable(*lw, controlId, L"La liste " + listName, L"ComboBox", failure);
    if (!combo) return failure;
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Modification refusée.");

    win::ComboState before = win::ReadCombo(combo->handle, kMaxComboItems);
    if (!before.error.empty()) return ActionResult::Failure(L"lecture de la liste " + listName + L" : " + before.error);
    if (before.truncated)
        return ActionResult::Failure(L"la liste " + listName + L" compte " + std::to_wstring(before.count) +
                                     L" entrées, au-delà de la limite de lecture : refus par prudence.");
    zorro::ItemMatch m = zorro::MatchComboItem(before.items, wanted, what);
    if (m.index < 0) return ActionResult::Failure(m.error);
    const std::wstring& target = before.items[static_cast<size_t>(m.index)];
    if (guard)
        if (auto refusal = guard(target)) return ActionResult::Failure(*refusal);
    if (m.index == before.selected) return ActionResult::Success(listName + L" déjà sur « " + target + L" » : rien à faire");

    ctx.log.Info(L"    " + listName + L" : « " + before.selectedText + L" » -> « " + target + L" »");
    win::MessageResult set = win::SetComboSelection(combo->handle, m.index);
    if (!set.ok) return ActionResult::Failure(Uncertain(L"sélection refusée par la liste " + listName, set));
    win::MessageResult notify = win::NotifyComboSelection(lw->target.mainWindow.handle, controlId, combo->handle, NotifyTimeoutMs(ctx));
    if (!notify.ok) return ActionResult::Failure(Uncertain(L"Zorro n'a pas traité le changement de " + listName, notify));

    if (ctx.sleep) ctx.sleep(kSettleSeconds);
    win::ComboState after = win::ReadCombo(combo->handle, kMaxComboItems);
    if (!after.error.empty()) return ActionResult::Failure(L"relecture de la liste " + listName + L" : " + after.error);
    if (after.selected != m.index || after.selectedText != target)
        return ActionResult::Failure(L"Zorro n'a pas conservé la sélection : la liste " + listName + L" affiche « " +
                                     after.selectedText + L" » au lieu de « " + target + L" ».");
    return ActionResult::Success(listName + L" = « " + target + L" »");
}

struct SliderIds { int label, track, edit; };

SliderIds SliderControls(int number)
{
    namespace zid = zorro::id;
    if (number == 1) return { zid::Slider1Label, zid::Slider1, zid::Slider1Edit };
    if (number == 2) return { zid::Slider2Label, zid::Slider2, zid::Slider2Edit };
    return { zid::Slider3Label, zid::Slider3, zid::Slider3Edit };
}

// Texte d'un contrôle enfant direct non sensible (libellé, valeur affichée d'un curseur).
std::wstring ReadDirectText(const LiveWindow& lw, int id)
{
    auto it = lw.byId.find(id);
    if (it == lw.byId.end()) return L"<absent>";
    auto t = win::ReadControlText(it->second.handle);
    return t ? *t : L"<illisible>";
}

// Déplace un curseur : TBM_SETPOS, notification à Zorro, attente, relecture de la position.
// Renvoie un message d'erreur, ou rien si la position relue est celle demandée.
std::optional<std::wstring> MoveTrackBar(Context& ctx, const LiveWindow& lw, const win::WindowInfo& track,
                                         const std::wstring& name, long position)
{
    win::MessageResult set = win::SetTrackBarPosition(track.handle, position);
    if (!set.ok) return Uncertain(L"positionnement du curseur " + name, set);
    win::MessageResult notify = win::NotifyTrackBarPosition(lw.target.mainWindow.handle, track.handle, position,
                                                            win::IsVerticalTrackBar(track.style), NotifyTimeoutMs(ctx));
    if (!notify.ok) return Uncertain(L"Zorro n'a pas traité le déplacement de " + name, notify);
    if (ctx.sleep) ctx.sleep(kSettleSeconds);
    win::TrackBarState after = win::ReadTrackBar(track.handle);
    if (!after.ok) return L"relecture du curseur " + name + L" : " + after.error;
    if (after.position != position)
        return L"Zorro n'a pas conservé la position : " + name + L" est en " + std::to_wstring(after.position) +
               L" au lieu de " + std::to_wstring(position) + L".";
    return std::nullopt;
}

ActionResult SetSlider(Context& ctx, const Args& a)
{
    std::wstring error;
    auto req = zorro::ParseSliderArgs(a, error);
    if (!req) return ActionResult::Failure(error);
    const SliderIds ids = SliderControls(req->number);
    const std::wstring name = L"Slider" + std::to_wstring(req->number);

    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* track = Usable(*lw, ids.track, L"Le curseur " + name, L"msctls_trackbar32", failure);
    if (!track) return failure;
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Modification refusée.");
    const std::wstring label = ReadDirectText(*lw, ids.label);

    win::TrackBarState before = win::ReadTrackBar(track->handle);
    if (!before.ok) return ActionResult::Failure(L"lecture du curseur " + name + L" : " + before.error);
    if (req->position < before.minimum || req->position > before.maximum)
        return ActionResult::Failure(L"position " + std::to_wstring(req->position) + L" hors de la plage du curseur " + name +
                                     L" (« " + label + L" ») : " + std::to_wstring(before.minimum) + L".." +
                                     std::to_wstring(before.maximum) + L".");
    if (req->position == before.position)
        return ActionResult::Success(name + L" (« " + label + L" ») déjà en position " + std::to_wstring(req->position) +
                                     L", valeur affichée " + ReadDirectText(*lw, ids.edit) + L" : rien à faire");

    ctx.log.Info(L"    " + name + L" (« " + label + L" ») : position " + std::to_wstring(before.position) + L" -> " +
                 std::to_wstring(req->position) + L" (valeur affichée avant : " + ReadDirectText(*lw, ids.edit) + L")");
    if (auto e = MoveTrackBar(ctx, *lw, *track, name, req->position)) return ActionResult::Failure(*e);
    return ActionResult::Success(name + L" = position " + std::to_wstring(req->position) + L", valeur affichée " +
                                 ReadDirectText(*lw, ids.edit));
}

// ---------------------------------------------------------------------------
// -period-scale et -period

constexpr long kMaxScalePositions = 100; // au-delà, curseur inattendu : refus

ActionResult PeriodScaleScan(Context& ctx, const Args&)
{
    namespace zid = zorro::id;
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* track = Usable(*lw, zid::PeriodSlider, L"Le curseur Period", L"msctls_trackbar32", failure);
    if (!track) return failure;
    if (!lw->byId.count(zid::PeriodEdit)) return ActionResult::Failure(L"valeur du curseur Period (ID 1054) introuvable.");
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Relevé refusé.");

    win::TrackBarState before = win::ReadTrackBar(track->handle);
    if (!before.ok) return ActionResult::Failure(L"lecture du curseur Period : " + before.error);
    if (before.maximum < before.minimum || before.maximum - before.minimum + 1 > kMaxScalePositions)
        return ActionResult::Failure(L"plage du curseur Period inattendue (" + std::to_wstring(before.minimum) + L".." +
                                     std::to_wstring(before.maximum) + L") : relevé refusé.");
    const std::wstring originalValue = ReadDirectText(*lw, zid::PeriodEdit);
    ctx.log.Info(L"    Period : position " + std::to_wstring(before.position) + L", valeur " + originalValue +
                 L" ; relevé des positions " + std::to_wstring(before.minimum) + L".." + std::to_wstring(before.maximum));

    std::vector<std::wstring> values;
    std::optional<std::wstring> problem;
    for (long p = before.minimum; p <= before.maximum && !problem; ++p) {
        // Zorro revérifié avant chaque déplacement : un Test lancé pendant le relevé l'interrompt.
        if (auto busy = NotIdle(*lw)) {
            const std::wstring where = p == before.minimum ? std::wstring(L"avant le premier déplacement")
                                                           : L"en position " + std::to_wstring(p - 1);
            return ActionResult::Failure(*busy + L" Relevé interrompu " + where + L" ; le curseur n'est plus déplacé pendant un calcul. Remettre Period à " +
                                         originalValue + L" (position " + std::to_wstring(before.position) +
                                         L") une fois Zorro au repos.");
        }
        problem = MoveTrackBar(ctx, *lw, *track, L"Period", p);
        if (problem) break;
        values.push_back(Trim(ReadDirectText(*lw, zid::PeriodEdit)));
        ctx.log.Info(L"    position " + std::to_wstring(p) + L" : " + values.back());
    }

    // Retour à la position d'origine, même après un échec, si Zorro est toujours au repos.
    if (auto busy = NotIdle(*lw))
        return ActionResult::Failure(*busy + L" Retour à la position d'origine non tenté : remettre Period à " +
                                     originalValue + L" (position " + std::to_wstring(before.position) + L") une fois Zorro au repos.");
    std::optional<std::wstring> restore = MoveTrackBar(ctx, *lw, *track, L"Period", before.position);
    const std::wstring restoredValue = ReadDirectText(*lw, zid::PeriodEdit);
    if (restore)
        return ActionResult::Failure((problem ? *problem + L" " : std::wstring()) + L"Retour à la position d'origine " +
                                     std::to_wstring(before.position) + L" impossible : " + *restore);
    if (!zorro::SameDisplayedValue(restoredValue, originalValue))
        return ActionResult::Failure(L"curseur remis en position " + std::to_wstring(before.position) + L" mais la valeur affichée est " +
                                     restoredValue + L" au lieu de " + originalValue + L" : vérifier Zorro.");
    if (problem) return ActionResult::Failure(*problem + L" Curseur remis en position d'origine.");

    if (auto ambiguous = zorro::ScaleProblem(values)) ctx.log.Warning(L"    " + *ambiguous + L" Elle ne pourra pas être validée en l'état.");
    ctx.log.Info(L"    Échelle (positions " + std::to_wstring(before.minimum) + L".." + std::to_wstring(before.maximum) +
                 L") : " + zorro::FormatPeriodScale(values));
    return ActionResult::Success(L"échelle relevée (" + std::to_wstring(values.size()) + L" positions), Period remis à " +
                                 restoredValue);
}

ActionResult SetPeriod(Context& ctx, const Args& a)
{
    namespace zid = zorro::id;
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* track = Usable(*lw, zid::PeriodSlider, L"Le curseur Period", L"msctls_trackbar32", failure);
    if (!track) return failure;
    if (!lw->byId.count(zid::PeriodEdit)) return ActionResult::Failure(L"valeur du curseur Period (ID 1054) introuvable.");
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Modification refusée.");

    win::TrackBarState before = win::ReadTrackBar(track->handle);
    if (!before.ok) return ActionResult::Failure(L"lecture du curseur Period : " + before.error);
    zorro::PeriodLookup lookup = zorro::PositionForPeriod(zorro::ValidatedPeriodScale(), before.minimum, before.maximum, a[0]);
    if (!lookup.ok) return ActionResult::Failure(lookup.error);

    const std::wstring shownBefore = ReadDirectText(*lw, zid::PeriodEdit);
    if (lookup.position == before.position) {
        if (!zorro::SameDisplayedValue(shownBefore, a[0]))
            return ActionResult::Failure(L"Period en position " + std::to_wstring(before.position) + L" affiche " + shownBefore +
                                         L" au lieu de " + Trim(a[0]) + L" : échelle à revérifier (-period-scale).");
        return ActionResult::Success(L"Period déjà à " + shownBefore + L" : rien à faire");
    }

    ctx.log.Info(L"    Period : " + shownBefore + L" (position " + std::to_wstring(before.position) + L") -> " + Trim(a[0]) +
                 L" (position " + std::to_wstring(lookup.position) + L")");
    if (auto e = MoveTrackBar(ctx, *lw, *track, L"Period", lookup.position)) return ActionResult::Failure(*e);
    const std::wstring shownAfter = ReadDirectText(*lw, zid::PeriodEdit);
    if (!zorro::SameDisplayedValue(shownAfter, a[0])) {
        // Échelle fausse : on remet la position d'origine plutôt que de laisser une valeur inattendue.
        auto restore = MoveTrackBar(ctx, *lw, *track, L"Period", before.position);
        return ActionResult::Failure(L"Period affiche " + shownAfter + L" au lieu de " + Trim(a[0]) + L" : échelle à revérifier (-period-scale). " +
                                     (restore ? L"Retour à la position d'origine impossible : " + *restore
                                              : L"Position d'origine rétablie (" + ReadDirectText(*lw, zid::PeriodEdit) + L")."));
    }
    return ActionResult::Success(L"Period = " + shownAfter);
}

// ---------------------------------------------------------------------------
// -test et -train : clic sur le bouton, attente de la fin du calcul, lignes de messages.
//
// Lecture de la fenêtre de messages (1028) autorisée par le demandeur le 16/12/2026, pour
// les lignes ajoutées pendant le calcul uniquement ; -inspect et -status n'en lisent que le
// nombre de lignes. Aucun clic sur « Stop » : un calcul trop long n'est jamais interrompu.

constexpr double kPollSeconds = 0.5;
constexpr double kStartTimeoutSeconds = 15.0;
constexpr double kHeartbeatSeconds = 30.0;
constexpr int kMaxMessageLines = 1000;

std::set<std::uintptr_t> VisibleTopLevel(unsigned long pid)
{
    std::set<std::uintptr_t> handles;
    for (const auto& w : win::TopLevelWindows({ pid }))
        if (w.visible) handles.insert(w.handle);
    return handles;
}

// Contexte d'un calcul, journalisé et recopié dans le fichier -results.
struct RunContext {
    std::wstring script, asset, period, slider1, slider2, slider3, account;
};

RunContext ReadRunContext(const LiveWindow& lw)
{
    namespace zid = zorro::id;
    auto comboText = [&](int id) {
        auto it = lw.byId.find(id);
        return it == lw.byId.end() ? std::wstring(L"<absent>") : win::ReadCombo(it->second.handle, kMaxComboItems).selectedText;
    };
    RunContext c;
    c.script = comboText(zid::Script);
    c.asset = comboText(zid::Asset);
    c.account = comboText(zid::Account);
    c.period = Trim(ReadDirectText(lw, zid::PeriodEdit));
    c.slider1 = Trim(ReadDirectText(lw, zid::Slider1Edit));
    c.slider2 = Trim(ReadDirectText(lw, zid::Slider2Edit));
    c.slider3 = Trim(ReadDirectText(lw, zid::Slider3Edit));
    return c;
}

struct FollowOptions {
    std::wstring label;              // « Test », « Train », « Action History »...
    std::wstring command;            // nom de la commande, pour le CSV
    double runTimeout = 600;
    double startTimeout = kStartTimeoutSeconds;
    bool noReactionIsSuccess = false; // -action : une action sans calcul (graphique...) n'est pas un échec
};

// Déclenche (trigger), suit le calcul jusqu'à sa fin, journalise les lignes de messages ajoutées,
// le résultat chiffré, et ajoute une ligne au fichier -results s'il est défini.
ActionResult FollowRun(Context& ctx, const LiveWindow& lw, const RunContext& rc, const FollowOptions& opt,
                       const std::function<std::optional<std::wstring>()>& trigger)
{
    namespace zid = zorro::id;
    const auto root = lw.target.mainWindow.handle;
    const unsigned long pid = lw.target.pid;
    const std::wstring& label = opt.label;

    // État de la fenêtre de messages avant le déclenchement.
    const win::WindowInfo* messages = nullptr;
    if (auto it = lw.byId.find(zid::Messages); it != lw.byId.end()) messages = &it->second;
    int countBefore = 0;
    std::optional<std::wstring> lastBefore;
    if (messages) {
        win::ListBoxState st = win::ReadListBoxCount(messages->handle);
        if (st.ok) {
            countBefore = st.count;
            if (countBefore > 0) lastBefore = win::ReadListBoxLine(messages->handle, countBefore - 1);
        }
    } else {
        ctx.log.Warning(L"    Fenêtre de messages (ID 1028) introuvable : le résultat ne pourra pas être lu.");
    }
    const std::set<std::uintptr_t> windowsBefore = VisibleTopLevel(pid);

    // Relevé des fichiers du script dans Log (et Data pour -train avec -archive) juste avant le
    // lancement : après le calcul, seuls les fichiers nouveaux ou modifiés (date ou taille) sont
    // archivés, et le rapport Log\<script>.txt n'est lu que s'il a été réécrit.
    const std::wstring archiveDir = ctx.Setting(L"archive");
    const std::wstring startStamp = win::TimestampForFile();
    std::optional<fs::path> zorroDir;
    std::vector<fs::path> watchedDirs;
    std::vector<zorro::FileSnapshot> snapshotsBefore;
    if (auto image = win::ProcessImagePath(pid); image && image->has_parent_path()) {
        zorroDir = image->parent_path();
        // Log et Data dans le dossier de l'exécutable ou dans son parent (Zorro64.exe peut être
        // dans un sous-dossier Zorro64 et écrire dans le Log du dossier de Zorro).
        for (const auto& dir : zorro::ZorroRootCandidates(*zorroDir)) {
            std::error_code ec;
            if (fs::is_directory(dir / L"Log", ec)) watchedDirs.push_back(dir / L"Log");
            if (!archiveDir.empty() && opt.command == L"train" && fs::is_directory(dir / L"Data", ec))
                watchedDirs.push_back(dir / L"Data");
        }
        for (const auto& d : watchedDirs) snapshotsBefore.push_back(zorro::SnapshotScriptFiles(d, rc.script));
        // Dossiers surveillés : une ligne au premier calcul (diagnostic), puis seulement s'ils changent.
        static std::wstring lastWatched;
        std::vector<std::wstring> names;
        for (const auto& d : watchedDirs) names.push_back(d.wstring());
        const std::wstring watched = names.empty() ? std::wstring(L"aucun (ni Log ni Data près de ") + zorroDir->wstring() + L")"
                                                   : Join(names, L" ; ");
        if (watched != lastWatched) {
            ctx.log.Info(L"    Dossiers de Zorro surveillés : " + watched);
            lastWatched = watched;
        }
    }

    if (auto problem = trigger()) return ActionResult::Failure(*problem);

    // Suivi : Zorro est au repos quand les trois boutons de lancement affichent leur libellé.
    zorro::RunMonitor monitor(std::min(opt.startTimeout, opt.runTimeout), opt.runTimeout);
    const auto t0 = std::chrono::steady_clock::now();
    double nextHeartbeat = kHeartbeatSeconds;
    std::wstring dialogTitle;
    std::set<std::uintptr_t> seenWindows;
    int prevCount = countBefore;
    std::optional<std::wstring> prevLast = lastBefore;
    zorro::RunState state = zorro::RunState::WaitingStart;
    while (true) {
        win::SleepSeconds(kPollSeconds);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (!win::IsWindowAlive(root)) return ActionResult::Failure(L"la fenêtre de Zorro a disparu pendant " + label + L".");

        zorro::RunObservation o;
        o.elapsed = elapsed;
        o.buttonIdle = !NotIdle(lw).has_value();
        if (messages) {
            win::ListBoxState st = win::ReadListBoxCount(messages->handle);
            if (st.ok) {
                std::optional<std::wstring> lastNow = st.count > 0 ? win::ReadListBoxLine(messages->handle, st.count - 1) : std::nullopt;
                o.messagesChanged = st.count != countBefore || lastNow != lastBefore;
                o.messagesMoved = st.count != prevCount || lastNow != prevLast;
                prevCount = st.count;
                prevLast = lastNow;
            }
        }
        // Seule une boîte de dialogue (#32770) arrête le suivi ; les autres nouvelles fenêtres
        // (infobulle, graphique...) sont journalisées une fois.
        for (const auto& w : win::TopLevelWindows({ pid })) {
            if (!w.visible || w.handle == root || windowsBefore.count(w.handle) || seenWindows.count(w.handle)) continue;
            if (w.className == L"#32770") {
                o.newDialog = true;
                dialogTitle = w.title;
                break;
            }
            seenWindows.insert(w.handle);
            ctx.log.Info(L"    Nouvelle fenêtre de Zorro (classe " + w.className + L", « " + w.title + L" ») : ignorée.");
        }
        state = monitor.Feed(o);
        if (state != zorro::RunState::WaitingStart && state != zorro::RunState::Running) break;
        if (elapsed >= nextHeartbeat) {
            ctx.log.Info(L"    " + label + L" " + zorro::ToString(state) + L" (" + std::to_wstring(static_cast<long long>(elapsed)) + L" s)");
            nextHeartbeat += kHeartbeatSeconds;
        }
    }
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    // Lignes ajoutées pendant le calcul.
    int errors = 0, warnings = 0, tolerated = 0;
    std::wstring firstError;
    std::vector<std::wstring> newLines;
    if (messages) {
        win::ListBoxState st = win::ReadListBoxCount(messages->handle);
        std::optional<std::wstring> lineNow;
        if (st.ok && countBefore > 0 && st.count >= countBefore) lineNow = win::ReadListBoxLine(messages->handle, countBefore - 1);
        const int start = st.ok ? zorro::NewLinesStart(countBefore, lastBefore, st.count, lineNow) : 0;
        win::ListBoxLines lines = win::ReadListBoxLines(messages->handle, messages->style, start, kMaxMessageLines);
        if (!lines.ok || !lines.error.empty()) {
            ctx.log.Warning(L"    Messages de Zorro illisibles : " + lines.error);
        } else {
            if (start == 0 && countBefore > 0) ctx.log.Info(L"    (fenêtre de messages vidée ou renouvelée : toutes les lignes sont reprises)");
            ctx.log.Info(L"    Messages de Zorro (" + std::to_wstring(lines.lines.size()) + L" ligne(s)) :");
            for (const auto& line : lines.lines) {
                switch (zorro::ClassifyMessage(line, ctx.toleratedErrors)) {
                case zorro::MessageKind::Error:
                    ++errors;
                    if (firstError.empty()) firstError = line;
                    ctx.log.Error(L"    | " + line);
                    break;
                case zorro::MessageKind::Warning: ++warnings; ctx.log.Warning(L"    | " + line); break;
                case zorro::MessageKind::ToleratedError:
                    ++tolerated;
                    ctx.log.Warning(L"    | " + line + L"   [erreur tolérée : ErreursTolerees]");
                    break;
                default: ctx.log.Info(L"    | " + line); break;
                }
            }
            if (lines.truncated) ctx.log.Warning(L"    (au-delà de " + std::to_wstring(kMaxMessageLines) + L" lignes, la suite n'est pas reprise)");
            newLines = lines.lines;
        }
    }
    zorro::Performance perf = zorro::ParsePerformance(newLines);

    // Fichiers du script modifiés pendant le calcul.
    std::vector<fs::path> changedFiles;
    for (size_t i = 0; i < watchedDirs.size(); ++i) {
        auto changed = zorro::ChangedFiles(snapshotsBefore[i], zorro::SnapshotScriptFiles(watchedDirs[i], rc.script));
        changedFiles.insert(changedFiles.end(), changed.begin(), changed.end());
    }

    // Rapport complet de Zorro (Log\<script>.txt), après un Test seulement.
    std::vector<std::wstring> reportValues;
    if (opt.command == L"test" && state == zorro::RunState::Finished) {
        const auto found = zorro::FindReportFile(changedFiles, rc.script);
        const fs::path reportFile = found ? *found : fs::path();
        std::vector<std::wstring> logDirs;
        for (const auto& d : watchedDirs) if (IEquals(d.filename().wstring(), L"Log")) logDirs.push_back(d.wstring());
        if (!zorroDir) {
            ctx.log.Warning(L"    Rapport de Zorro non lu : dossier de Zorro introuvable (chemin du processus illisible).");
        } else if (logDirs.empty()) {
            ctx.log.Warning(L"    Rapport de Zorro non lu : aucun dossier Log près de " + zorroDir->wstring() + L".");
        } else if (!found) {
            ctx.log.Warning(L"    Rapport de Zorro non mis à jour pendant le Test : " + rc.script + L".txt non réécrit dans " +
                            Join(logDirs, L" ni ") + L".");
        } else {
            std::wstring readError;
            if (auto lines = zorro::ReadReportLines(reportFile, readError)) {
                const zorro::Report report = zorro::ParseReport(*lines);
                if (!report.found) {
                    ctx.log.Warning(L"    Rapport " + reportFile.wstring() + L" sans valeur reconnue.");
                } else {
                    reportValues = zorro::ReportRowValues(report);
                    const int added = zorro::FillFromReport(perf, report);
                    ctx.log.Info(L"    Rapport lu : " + reportFile.wstring() + L" (" + std::to_wstring(report.values.size()) +
                                 L" valeur(s)" + (added ? L", " + std::to_wstring(added) + L" reprise(s) dans la synthèse" : std::wstring()) +
                                 L")");
                    if (report.Value(L"Number of trades").empty())
                        ctx.log.Info(L"    (rapport sans statistiques de trades : aucun trade pendant le Test ?)");
                }
            } else {
                ctx.log.Warning(L"    Rapport de Zorro illisible : " + readError);
            }
        }
    }
    if (perf.found) ctx.log.Info(L"    Résultat : " + perf.Summary());

    const std::wstring duration = std::to_wstring(static_cast<long long>(elapsed + 0.5)) + L" s";
    ActionResult result;
    std::wstring csvStatus; // vide : OK / ÉCHEC selon le résultat
    switch (state) {
    case zorro::RunState::Finished:
        if (errors)
            result = ActionResult::Failure(label + L" terminé en " + duration + L" avec " + std::to_wstring(errors) +
                                           L" erreur(s) signalée(s) par Zorro : " + firstError);
        else
            result = ActionResult::Success(label + L" terminé en " + duration + L", " + std::to_wstring(newLines.size()) +
                                           L" ligne(s) de messages" +
                                           (warnings ? L", " + std::to_wstring(warnings) + L" avertissement(s)" : std::wstring()) +
                                           (tolerated ? L", " + std::to_wstring(tolerated) + L" erreur(s) tolérée(s)" : std::wstring()));
        break;
    case zorro::RunState::NoReaction:
        if (opt.noReactionIsSuccess) {
            // Décision du demandeur : statut distinct, code de sortie inchangé (0).
            ctx.log.Warning(L"    " + label + L" : aucun calcul ni message dans Zorro en " + duration +
                            L" ; issue inconnue (action lente ou sans trace). Vérifier dans Zorro.");
            result = ActionResult::Success(label + L" lancée, sans suivi");
            csvStatus = zorro::kStatusUntracked;
        } else {
            result = ActionResult::Failure(L"Zorro n'a pas réagi à " + label + L" en " + duration + L".");
        }
        break;
    case zorro::RunState::TimedOut:
        result = ActionResult::Failure(label + L" toujours en cours après " + duration +
                                       L" : calcul NON interrompu. Attendre sa fin ou l'arrêter dans Zorro ; augmenter le délai.");
        break;
    case zorro::RunState::Dialog:
        result = ActionResult::Failure(L"Zorro a ouvert un dialogue pendant " + label + L" (« " + dialogTitle +
                                       L" ») : intervention requise dans Zorro.");
        break;
    default:
        result = ActionResult::Failure(L"état inattendu du suivi de " + label + L".");
        break;
    }

    // Archivage des fichiers de Zorro (-archive), avant le CSV qui en note le dossier.
    std::wstring archiveError, archiveFolder;
    if (!archiveDir.empty()) {
        if (!zorroDir) {
            archiveError = L"dossier de Zorro introuvable (chemin du processus illisible).";
            archiveFolder = L"ÉCHEC : " + archiveError;
        } else {
            std::wstring context;
            context += L"Date      : " + win::TimestampIso() + L"\r\n";
            context += L"Commande  : " + opt.command + L"\r\n";
            context += L"Issue     : " + std::wstring(result.ok ? L"OK" : L"ÉCHEC") + L" : " + result.message + L"\r\n";
            context += L"Script    : " + rc.script + L"\r\nActif     : " + rc.asset + L"\r\nPeriod    : " + rc.period + L"\r\n";
            context += L"Sliders   : " + rc.slider1 + L" ; " + rc.slider2 + L" ; " + rc.slider3 + L"\r\n";
            context += L"Compte    : " + rc.account + L"\r\n";
            context += L"Zorro     : " + zorroDir->wstring() + L"\r\n";
            context += L"Outil     : " + AutomateZorroIdentity() + L"\r\n";
            if (perf.found) context += L"Résultat  : " + perf.Summary() + L"\r\n";
            const zorro::ArchiveOutcome a = zorro::ArchiveFiles(
                fs::path(archiveDir), zorro::ArchiveFolderName(startStamp, opt.command, rc.script, rc.asset, rc.period),
                changedFiles, context);
            archiveFolder = zorro::ArchiveColumnValue(a);
            if (!a.folder.empty()) {
                ctx.log.Info(L"    Archivé dans " + a.folder.wstring() + L" : " +
                             (a.copied.empty() ? std::wstring(L"aucun fichier de Zorro mis à jour, contexte seul")
                                               : std::to_wstring(a.copied.size()) + L" fichier(s) (" + Join(a.copied, L", ") + L")"));
            }
            // -action : une action n'écrit pas forcément de fichier au nom du script ; pas d'avertissement.
            if (a.copied.empty() && a.error.empty() && result.ok && opt.command.rfind(L"action", 0) != 0)
                ctx.log.Warning(L"    Aucun fichier de " + rc.script + L" mis à jour dans les dossiers Log (et Data) de Zorro.");
            archiveError = a.error;
        }
    }

    // Archive incomplète (décision du demandeur) : simple avertissement, le calcul garde son
    // issue ; la colonne Archive du CSV le signale (« (incomplète) » ou « ÉCHEC : … »).
    if (!archiveError.empty()) {
        if (result.ok) ctx.log.Warning(L"    Archivage incomplet (le calcul reste réussi) : " + archiveError);
        else ctx.log.Error(L"    Archivage incomplet : " + archiveError);
    }

    // Résultat retenu pour -expect : indicateurs de la synthèse et du rapport, nommés comme dans le CSV.
    ctx.lastResult.clear();
    ctx.lastResultLabel = label + L" (" + (result.ok ? std::wstring(L"OK") : std::wstring(L"ÉCHEC")) + L")";
    ctx.lastResult[L"Duree_s"] = std::to_wstring(static_cast<long long>(elapsed + 0.5));
    for (const auto& k : zorro::PerformanceKeys())
        ctx.lastResult[k + zorro::PerformanceUnitSuffix(k)] = csvStatus.empty() ? perf.Get(k) : std::wstring();
    const auto& reportCols = zorro::ReportColumns();
    for (size_t i = 0; i < reportCols.size(); ++i)
        ctx.lastResult[reportCols[i]] = csvStatus.empty() && i < reportValues.size() ? reportValues[i] : std::wstring();

    // Fichier de résultats (-results).
    const std::wstring resultsFile = ctx.Setting(L"results");
    if (!resultsFile.empty()) {
        zorro::ResultRow row;
        row.date = win::TimestampIso();
        row.command = opt.command;
        row.status = !csvStatus.empty() ? csvStatus : (result.ok ? zorro::kStatusOk : zorro::kStatusFailed);
        row.durationSeconds = std::to_wstring(static_cast<long long>(elapsed + 0.5));
        row.script = rc.script; row.asset = rc.asset; row.period = rc.period;
        row.slider1 = rc.slider1; row.slider2 = rc.slider2; row.slider3 = rc.slider3; row.account = rc.account;
        if (csvStatus.empty()) { row.perf = perf; row.report = reportValues; } // sans suivi : aucune performance
        row.archive = archiveFolder;
        row.message = result.message;
        std::wstring writeError;
        if (!zorro::AppendResult(fs::path(resultsFile), row, writeError)) {
            if (result.ok) result = ActionResult::Failure(label + L" réussi, mais résultat non enregistré : " + writeError);
            else ctx.log.Error(L"    Résultat non enregistré : " + writeError);
        } else {
            ctx.log.Info(L"    Résultat ajouté à " + resultsFile);
        }
    }

    return result;
}

// -wait-idle : attend que les trois boutons de lancement affichent leur libellé de repos
// (deux relevés de suite). N'interrompt jamais rien.
ActionResult WaitIdle(Context& ctx, const Args& a)
{
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const double limit = zorro::RunTimeoutSeconds(a, ctx.runTimeoutSeconds);
    const auto t0 = std::chrono::steady_clock::now();
    double nextHeartbeat = kHeartbeatSeconds;
    int idlePolls = 0;
    bool wasBusy = false;
    std::wstring lastReason;
    while (true) {
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (!win::IsWindowAlive(lw->target.mainWindow.handle)) return ActionResult::Failure(L"la fenêtre de Zorro a disparu.");
        if (auto busy = NotIdle(*lw)) {
            // Bouton absent ou illisible : état inconnu, inutile d'attendre.
            if (busy->find(L"état de Zorro inconnu") != std::wstring::npos) return ActionResult::Failure(*busy);
            idlePolls = 0;
            wasBusy = true;
            lastReason = *busy;
        } else if (++idlePolls >= 2) {
            if (!wasBusy) return ActionResult::Success(L"Zorro déjà au repos");
            return ActionResult::Success(L"Zorro au repos après " + std::to_wstring(static_cast<long long>(elapsed + 0.5)) + L" s");
        }
        if (elapsed >= limit)
            return ActionResult::Failure(L"Zorro toujours occupé après " + std::to_wstring(static_cast<long long>(limit)) + L" s (" +
                                         lastReason + L") : rien n'a été interrompu.");
        if (elapsed >= nextHeartbeat) {
            ctx.log.Info(L"    attente du repos de Zorro (" + std::to_wstring(static_cast<long long>(elapsed)) + L" s)");
            nextHeartbeat += kHeartbeatSeconds;
        }
        win::SleepSeconds(kPollSeconds);
    }
}

// -launch : démarre Zorro (sans aucun paramètre) s'il n'est pas déjà ouvert, puis attend sa
// fenêtre et son repos.
ActionResult Launch(Context& ctx, const Args& a)
{
    const fs::path exe(Trim(a[0]));
    if (auto refusal = zorro::LaunchRefusal(exe.filename().wstring(), ctx.Setting(L"process", L"Zorro64")))
        return ActionResult::Failure(*refusal);
    {
        std::wstring error;
        if (auto t = zorro::FindTarget(ctx, error))
            return ActionResult::Success(L"Zorro déjà lancé (PID " + std::to_wstring(t->pid) +
                                         L", instance déjà ouverte, quel que soit son dossier) : rien à faire");
    }
    std::error_code ec;
    if (!fs::is_regular_file(exe, ec)) return ActionResult::Failure(L"fichier introuvable : " + exe.wstring());
    const double limit = a.size() > 1 ? zorro::RunTimeoutSeconds(Args(a.begin() + 1, a.end()), 60) : 60.0;

    // Dossier de travail : celui de l'exe, ou son parent s'il est le seul à contenir Strategy
    // (sur la VM, Zorro64.exe est dans <Zorro>\Zorro64\ et travaille dans <Zorro>).
    fs::path workDir = fs::absolute(exe, ec).parent_path();
    if (!fs::is_directory(workDir / L"Strategy", ec) && fs::is_directory(workDir.parent_path() / L"Strategy", ec))
        workDir = workDir.parent_path();
    ctx.log.Info(L"    Lancement de " + exe.wstring() + L" (sans paramètre), dossier de travail " + workDir.wstring());
    std::wstring launchError;
    auto pid = win::LaunchProcess(fs::absolute(exe, ec), workDir, launchError);
    if (!pid) return ActionResult::Failure(L"lancement impossible : " + launchError);

    const auto t0 = std::chrono::steady_clock::now();
    while (true) {
        win::SleepSeconds(kPollSeconds);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::wstring error;
        if (auto t = zorro::FindTarget(ctx, error)) {
            ActionResult r = WaitIdle(ctx, { std::to_wstring(static_cast<long long>(std::max(5.0, limit - elapsed))) });
            if (!r.ok) return r;
            return ActionResult::Success(L"Zorro lancé (PID " + std::to_wstring(t->pid) + L") en " +
                                         std::to_wstring(static_cast<long long>(elapsed + 0.5)) + L" s, au repos");
        }
        if (elapsed >= limit)
            return ActionResult::Failure(L"fenêtre de Zorro introuvable " + std::to_wstring(static_cast<long long>(limit)) +
                                         L" s après le lancement (PID " + std::to_wstring(*pid) +
                                         L") : un dialogue attend peut-être une réponse dans Zorro.");
    }
}

// Un calcul qui échoue avant d'avoir un résultat ne laisse pas -expect juger le précédent.
void ResetLastResult(Context& ctx, const std::wstring& label)
{
    ctx.lastResult.clear();
    ctx.lastResultLabel = label + L" (ÉCHEC, sans résultat)";
}

ActionResult RunButton(Context& ctx, int buttonId, const std::wstring& label, const Args& a)
{
    namespace zid = zorro::id;
    ResetLastResult(ctx, label);
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* button = Usable(*lw, buttonId, L"Le bouton " + label, L"Button", failure);
    if (!button) return failure;
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Lancement refusé.");

    const double runTimeout = zorro::RunTimeoutSeconds(a, ctx.runTimeoutSeconds);
    const RunContext rc = ReadRunContext(*lw);
    ctx.log.Info(L"    " + label + L" : script « " + rc.script + L" », actif « " + rc.asset + L" », Period " + rc.period +
                 L", compte " + rc.account + L" (" + ToString(AccountKindFromText(rc.account)) + L"), délai " +
                 std::to_wstring(static_cast<long long>(runTimeout)) + L" s");
    if (buttonId == zid::Train) {
        // Autorisation du .ini pour le script lu juste avant le clic (décision du demandeur).
        TrainDecision d = ctx.config.EvaluateTrain(rc.script);
        ctx.log.Info(L"    Autorisation Train : " + d.reason);
        if (!d.allowed) return ActionResult::Failure(L"Train non autorisé : " + d.reason + L".");
        ctx.log.Warning(L"    Train réécrit les paramètres entraînés du script (fichiers de Zorro) : non réversible.");
    }

    FollowOptions opt;
    opt.label = label;
    opt.command = ToLower(label);
    opt.runTimeout = runTimeout;
    const std::uintptr_t root = lw->target.mainWindow.handle;
    const std::uintptr_t handle = button->handle;
    return FollowRun(ctx, *lw, rc, opt, [&]() -> std::optional<std::wstring> {
        win::MessageResult click = win::PostButtonClick(root, buttonId, handle);
        if (!click.ok) return L"clic sur " + label + L" impossible : " + win::DescribeFailure(click);
        ctx.log.Info(L"    Clic sur " + label + L" envoyé ; attente de la fin du calcul.");
        return std::nullopt;
    });
}

// ---------------------------------------------------------------------------
// -action : élément de la liste Action (1023), qui lance la commande dès la sélection.
// Autorisé seulement si l'élément figure dans la clé ActionsAutorisees du .ini.

constexpr double kActionStartTimeoutSeconds = 5.0;

ActionResult RunAction(Context& ctx, const Args& a)
{
    namespace zid = zorro::id;
    ResetLastResult(ctx, L"Action " + Trim(a[0]));
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* combo = Usable(*lw, zid::Action, L"La liste Action", L"ComboBox", failure);
    if (!combo) return failure;
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Lancement refusé.");

    win::ComboState list = win::ReadCombo(combo->handle, kMaxComboItems);
    if (!list.error.empty()) return ActionResult::Failure(L"lecture de la liste Action : " + list.error);
    if (list.truncated) return ActionResult::Failure(L"liste Action trop longue pour être lue en entier : refus par prudence.");
    zorro::ItemMatch m = zorro::MatchComboItem(list.items, a[0], L"action");
    if (m.index < 0) return ActionResult::Failure(m.error);
    const std::wstring item = Trim(list.items[static_cast<size_t>(m.index)]);

    // Autorisation : liste explicite du .ini (sans fichier : aucune action).
    if (!ctx.config.fileFound) return ActionResult::Failure(L"action « " + item + L" » refusée : aucun fichier de configuration (clé ActionsAutorisees).");
    // Revérifié ici sur le libellé réel de la liste (le contrôle préalable porte sur le paramètre).
    if (!IsActionAllowed(ctx.allowedActions, item))
        return ActionResult::Failure(L"action « " + item + L" » non autorisée : l'ajouter à ActionsAutorisees dans [AutomateZorro] (autorisées : " +
                                     (ctx.allowedActions.empty() ? std::wstring(L"aucune") : Join(ctx.allowedActions, L", ")) + L").");

    const RunContext rc = ReadRunContext(*lw);
    ctx.log.Info(L"    Action « " + item + L" » : script « " + rc.script + L" », actif « " + rc.asset + L" », compte " + rc.account +
                 L" (" + ToString(AccountKindFromText(rc.account)) + L")");

    FollowOptions opt;
    opt.label = L"Action " + item;
    opt.command = L"action " + item;
    opt.runTimeout = zorro::RunTimeoutSeconds(Args(a.begin() + 1, a.end()), ctx.runTimeoutSeconds);
    opt.startTimeout = kActionStartTimeoutSeconds;
    opt.noReactionIsSuccess = true;
    const std::uintptr_t root = lw->target.mainWindow.handle;
    const std::uintptr_t handle = combo->handle;
    const int index = m.index;
    return FollowRun(ctx, *lw, rc, opt, [&]() -> std::optional<std::wstring> {
        win::MessageResult set = win::SetComboSelection(handle, index);
        if (!set.ok) return L"sélection de l'action refusée : " + win::DescribeFailure(set);
        win::MessageResult notify = win::NotifyComboSelection(root, zid::Action, handle, NotifyTimeoutMs(ctx));
        if (!notify.ok) return Uncertain(L"Zorro n'a pas traité l'action « " + item + L" »", notify);
        ctx.log.Info(L"    Action « " + item + L" » sélectionnée ; suivi de Zorro.");
        return std::nullopt;
    });
}


// ---------------------------------------------------------------------------
// -trade et -stop (docs/Trade.md). Au moindre doute, refus ; aucune réponse à un dialogue
// imprévu ; rien n'est jamais arrêté sur un échec du suivi.

constexpr double kTradeStartTimeoutSeconds = 15.0;

bool EndsWithPeriod(const std::wstring& s)
{
    return !s.empty() && s.back() == L'.';
}

std::optional<std::wstring> ButtonLabel(const LiveWindow& lw, int id)
{
    auto it = lw.byId.find(id);
    if (it == lw.byId.end()) return std::nullopt;
    return win::ReadControlText(it->second.handle);
}

zorro::ZorroActivity Activity(const LiveWindow& lw)
{
    namespace zid = zorro::id;
    return zorro::ClassifyActivity(ButtonLabel(lw, zid::Test), ButtonLabel(lw, zid::Train), ButtonLabel(lw, zid::Trade));
}

std::wstring ComboText(const LiveWindow& lw, int id)
{
    auto it = lw.byId.find(id);
    return it == lw.byId.end() ? std::wstring() : win::ReadCombo(it->second.handle, kMaxComboItems).selectedText;
}

// Valeurs relues juste avant un clic de -trade ou -stop.
struct TradeView {
    std::wstring script, broker, account, asset;
    bool operator==(const TradeView& o) const
    {
        return script == o.script && broker == o.broker && account == o.account && asset == o.asset;
    }
};

TradeView ReadTradeView(const LiveWindow& lw)
{
    namespace zid = zorro::id;
    return { ComboText(lw, zid::Script), ComboText(lw, zid::Broker), ComboText(lw, zid::Account), ComboText(lw, zid::Asset) };
}

// Contenu d'un dialogue : textes des Static et identifiants des boutons (handles conservés pour le clic).
zorro::DialogContent ReadDialog(const win::WindowInfo& dialog, std::map<int, std::uintptr_t>& buttons)
{
    zorro::DialogContent d;
    d.title = dialog.title;
    for (const auto& w : win::ChildWindows(dialog.handle)) {
        if (w.parent != dialog.handle) continue;
        if (IEquals(w.className, L"Static")) {
            if (auto t = win::ReadControlText(w.handle); t && !Trim(*t).empty()) d.texts.push_back(Trim(*t));
        } else if (IEquals(w.className, L"Button")) {
            d.buttonIds.push_back(w.controlId);
            buttons[w.controlId] = w.handle;
        }
    }
    return d;
}

// Lignes de la fenêtre de messages ajoutées depuis un repère (nombre et dernière ligne). La liste
// est recherchée dans la fenêtre relue à chaque fois. Constat VM du 17/12/2026 : messages et compte
// illisibles juste après le clic sur Trade, alors que les handles de la fenêtre, de 1028 et de 1062
// restent les mêmes (comparés en Debug) : Zorro ne répond pas pendant la connexion du plugin.
// Une liste recréée serait entièrement nouvelle.
struct MessagesMark {
    int count = 0;
    std::optional<std::wstring> last;
};

const win::WindowInfo* MessagesList(const LiveWindow& lw)
{
    auto it = lw.byId.find(zorro::id::Messages);
    return it == lw.byId.end() ? nullptr : &it->second;
}

MessagesMark MarkMessages(const LiveWindow& lw)
{
    MessagesMark m;
    if (const auto* list = MessagesList(lw)) {
        win::ListBoxState st = win::ReadListBoxCount(list->handle);
        if (st.ok) {
            m.count = st.count;
            if (m.count > 0) m.last = win::ReadListBoxLine(list->handle, m.count - 1);
        }
    }
    return m;
}

std::optional<std::vector<std::wstring>> LinesSince(const std::optional<LiveWindow>& lw, const MessagesMark& m)
{
    const auto* list = lw ? MessagesList(*lw) : nullptr;
    if (!list) return std::nullopt;
    win::ListBoxState st = win::ReadListBoxCount(list->handle);
    if (!st.ok) return std::nullopt;
    std::optional<std::wstring> lineNow;
    if (m.count > 0 && st.count >= m.count) lineNow = win::ReadListBoxLine(list->handle, m.count - 1);
    const int start = zorro::NewLinesStart(m.count, m.last, st.count, lineNow);
    win::ListBoxLines lines = win::ReadListBoxLines(list->handle, list->style, start, kMaxMessageLines);
    if (!lines.ok || !lines.error.empty()) return std::nullopt;
    return lines.lines;
}

// Fenêtre de Zorro relue (contrôles par identifiant, handles à jour), du même processus. Lecture
// seule, processus déjà validé avant le clic : la barrière de version n'est pas réappliquée (un
// titre modifié pendant la session ne doit pas rendre l'état illisible).
std::optional<LiveWindow> Relocate(Context& ctx, unsigned long pid)
{
    ActionResult ignored;
    auto t = RequireTarget(ctx, ignored);
    if (!t || t->pid != pid) return std::nullopt;
    LiveWindow lw{ *t, {} };
    const auto root = t->mainWindow.handle;
    for (const auto& w : win::ChildWindows(root))
        if (w.parent == root && w.controlId > 0 && !lw.byId.count(w.controlId)) lw.byId.emplace(w.controlId, w);
    return lw;
}

std::wstring HandleOf(const std::optional<LiveWindow>& lw, int id)
{
    if (!lw) return L"?";
    auto it = lw->byId.find(id);
    return it == lw->byId.end() ? std::wstring(L"absent") : win::HandleText(it->second.handle);
}

// Décision B : nombre de lignes, plus les erreurs et la ligne « Trade: ».
void LogTradeMessages(Context& ctx, const std::optional<std::vector<std::wstring>>& lines)
{
    if (!lines) {
        ctx.log.Warning(L"    Messages de Zorro illisibles.");
        return;
    }
    const auto shown = zorro::TradeLinesToShow(*lines, ctx.toleratedErrors);
    ctx.log.Info(L"    Messages de Zorro : " + std::to_wstring(lines->size()) + L" ligne(s), contenu non recopié" +
                 (shown.empty() ? std::wstring() : L" sauf :"));
    for (const auto& line : shown) {
        if (zorro::ClassifyMessage(line, ctx.toleratedErrors) == zorro::MessageKind::Error) ctx.log.Error(L"    | " + line);
        else ctx.log.Info(L"    | " + line);
    }
}

std::vector<std::wstring> NewDialogs(unsigned long pid, std::uintptr_t root, const std::set<std::uintptr_t>& before,
                                     std::set<std::uintptr_t>& handled, std::vector<win::WindowInfo>& out)
{
    std::vector<std::wstring> titles;
    for (const auto& w : win::TopLevelWindows({ pid })) {
        if (!w.visible || w.handle == root || before.count(w.handle) || handled.count(w.handle)) continue;
        if (w.className != L"#32770") continue;
        out.push_back(w);
        titles.push_back(w.title);
    }
    return titles;
}

// -broker : choisit le broker dans la liste Broker (réglage réversible, mêmes garde-fous que
// -select). Observé sur la VM (17/12/2026, à la souris) : seul le broker change, aucun message ni
// dialogue ; Zorro ne se connecte qu'au clic sur Trade. Un autre plugin pourrait réagir autrement
// au changement. D'où une observation de kBrokerObserveSeconds
// après le changement : Account (contenu et sélection) et Script relus, Zorro brièvement muet toléré,
// tout nouveau dialogue = échec sans réponse (laissé à l'humain). Messages : nombre seul.
constexpr double kBrokerObserveSeconds = 3.0;
constexpr double kBrokerUnreadableLimitSeconds = 20.0;

zorro::BrokerSideView ReadBrokerSide(const std::optional<LiveWindow>& lw)
{
    namespace zid = zorro::id;
    zorro::BrokerSideView v;
    if (!lw) { v.readable = false; return v; }
    auto acc = lw->byId.find(zid::Account);
    auto scr = lw->byId.find(zid::Script);
    if (acc == lw->byId.end() || scr == lw->byId.end()) { v.readable = false; return v; }
    win::ComboState a = win::ReadCombo(acc->second.handle, kMaxComboItems);
    win::ComboState s = win::ReadCombo(scr->second.handle, kMaxComboItems);
    if (!a.error.empty() || !s.error.empty() || a.truncated) { v.readable = false; return v; }
    v.accountItems = a.items;
    v.account = a.selectedText;
    v.script = s.selectedText;
    return v;
}

std::optional<int> MessageCount(const std::optional<LiveWindow>& lw)
{
    const auto* list = lw ? MessagesList(*lw) : nullptr;
    if (!list) return std::nullopt;
    win::ListBoxState st = win::ReadListBoxCount(list->handle);
    if (!st.ok) return std::nullopt;
    return st.count;
}

ActionResult SelectBroker(Context& ctx, const Args& a)
{
    namespace zid = zorro::id;
    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const unsigned long pid = lw->target.pid;
    const std::uintptr_t root = lw->target.mainWindow.handle;
    const zorro::BrokerSideView before = ReadBrokerSide(lw);
    if (!before.readable) return ActionResult::Failure(L"listes Account et Script illisibles : modification refusée.");
    const std::optional<int> countBefore = MessageCount(lw);
    const std::set<std::uintptr_t> windowsBefore = VisibleTopLevel(pid);
    const std::wstring brokerBefore = ComboText(*lw, zid::Broker);

    // « Rien à faire » décidé avant toute écriture : SelectInCombo n'envoie alors rien. Dès qu'un
    // changement est envoyé, l'observation a toujours lieu.
    const bool alreadyThere = IEquals(Trim(a[0]), Trim(brokerBefore));
    ActionResult r = SelectInCombo(ctx, zid::Broker, L"Broker", L"broker", a[0]);
    if (!r.ok || alreadyThere) return r;

    // Observation : au moins kBrokerObserveSeconds, prolongée tant que Zorro ne répond pas.
    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::uintptr_t> handled;
    std::optional<LiveWindow> last;
    double elapsed = 0;
    while (true) {
        win::SleepSeconds(kPollSeconds);
        elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto cur = Relocate(ctx, pid);
        if (!cur && !win::IsWindowAlive(root)) return ActionResult::Failure(r.message + L", mais la fenêtre de Zorro a disparu.");
        std::vector<win::WindowInfo> dialogs;
        if (!NewDialogs(pid, cur ? cur->target.mainWindow.handle : root, windowsBefore, handled, dialogs).empty())
            return ActionResult::Failure(r.message + L", mais un dialogue « " + dialogs.front().title +
                                         L" » s'est ouvert après le changement de broker : aucune réponse envoyée, dialogue laissé à l'humain.");
        const bool readable = ReadBrokerSide(cur).readable;
        if (readable) last = cur;
        if (elapsed >= kBrokerObserveSeconds && readable) break;
        if (elapsed >= kBrokerUnreadableLimitSeconds)
            return ActionResult::Failure(r.message + L", mais Zorro ne répond plus depuis " +
                                         std::to_wstring(static_cast<long long>(elapsed)) + L" s : vérifier avec -status.");
    }
    if (const std::wstring brokerNow = last ? ComboText(*last, zid::Broker) : std::wstring(); !IEquals(Trim(brokerNow), Trim(a[0])))
        return ActionResult::Failure(r.message + L", mais la liste Broker affiche maintenant « " + brokerNow + L" » : vérifier avec -status.");
    if (auto change = zorro::BrokerSideEffect(before, ReadBrokerSide(last)))
        return ActionResult::Failure(r.message + L", mais " + *change + L" : vérifier avec -status.");
    const std::optional<int> countAfter = MessageCount(last);
    std::wstring messages = L"messages de Zorro illisibles";
    if (countBefore && countAfter)
        messages = *countAfter >= *countBefore ? std::to_wstring(*countAfter - *countBefore) + L" nouvelle(s) ligne(s) de messages, contenu non recopié"
                                               : std::wstring(L"liste des messages raccourcie");
    r.message += L" ; observé " + std::to_wstring(static_cast<long long>(elapsed + 0.5)) + L" s : Account « " + before.account +
                 L" » et Script inchangés, aucun dialogue ; " + messages;
    return r;
}

// Fichiers du script dans les dossiers Log de Zorro (pour -archive).
struct ScriptFilesWatch {
    std::optional<fs::path> zorroDir;
    std::vector<fs::path> dirs;
    std::vector<zorro::FileSnapshot> before;
};

ScriptFilesWatch WatchScriptFiles(unsigned long pid, const std::wstring& script)
{
    ScriptFilesWatch w;
    if (auto image = win::ProcessImagePath(pid); image && image->has_parent_path()) {
        w.zorroDir = image->parent_path();
        for (const auto& root : zorro::ZorroRootCandidates(*w.zorroDir)) {
            std::error_code ec;
            if (fs::is_directory(root / L"Log", ec)) w.dirs.push_back(root / L"Log");
        }
        for (const auto& d : w.dirs) w.before.push_back(zorro::SnapshotScriptFiles(d, script));
    }
    return w;
}

void ArchiveTrade(Context& ctx, const ScriptFilesWatch& w, const std::wstring& startStamp, const TradeView& v,
                  const ActionResult& result)
{
    const std::wstring archiveDir = ctx.Setting(L"archive");
    if (archiveDir.empty()) return;
    std::wstring error;
    if (!w.zorroDir) {
        error = L"dossier de Zorro introuvable (chemin du processus illisible).";
    } else {
        std::vector<fs::path> changed;
        for (size_t i = 0; i < w.dirs.size(); ++i) {
            auto c = zorro::ChangedFiles(w.before[i], zorro::SnapshotScriptFiles(w.dirs[i], v.script));
            changed.insert(changed.end(), c.begin(), c.end());
        }
        std::wstring context;
        context += L"Date      : " + win::TimestampIso() + L"\r\n";
        context += L"Commande  : trade (état à la fin du suivi du démarrage ; la session peut continuer)\r\n";
        context += L"Issue     : " + std::wstring(result.ok ? L"OK" : L"ÉCHEC") + L" : " + result.message + L"\r\n";
        context += L"Script    : " + v.script + L"\r\nBroker    : " + v.broker + L"\r\nActif     : " + v.asset + L"\r\n";
        context += L"Compte    : " + v.account + L"\r\n";
        context += L"Zorro     : " + w.zorroDir->wstring() + L"\r\n";
        context += L"Outil     : " + AutomateZorroIdentity() + L"\r\n";
        const zorro::ArchiveOutcome a = zorro::ArchiveFiles(
            fs::path(archiveDir), zorro::ArchiveFolderName(startStamp, L"trade", v.script, v.asset, L""), changed, context);
        if (!a.folder.empty())
            ctx.log.Info(L"    Archivé dans " + a.folder.wstring() + L" : " +
                         (a.copied.empty() ? std::wstring(L"aucun fichier de Zorro mis à jour, contexte seul")
                                           : std::to_wstring(a.copied.size()) + L" fichier(s) (" + Join(a.copied, L", ") + L")") +
                         L". Journaux du mode Trade : ne jamais les commiter.");
        error = a.error;
    }
    if (!error.empty()) ctx.log.Warning(L"    Archivage incomplet : " + error);
}

ActionResult Trade(Context& ctx, const Args& a)
{
    namespace zid = zorro::id;
    ResetLastResult(ctx, L"Trade");
    const std::wstring expectedScript = Trim(a[0]);
    const std::wstring expectedBroker = Trim(a[1]);
    const double follow = zorro::OptionalSeconds(a, 2, zorro::kDefaultTradeFollowSeconds);

    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    const win::WindowInfo* button = Usable(*lw, zid::Trade, L"Le bouton Trade", L"Button", failure);
    if (!button) return failure;
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Trade refusé.");

    // Archives d'une session Trade : jamais dans un dépôt git (journaux du mode Trade).
    if (const std::wstring archiveDir = ctx.Setting(L"archive"); !archiveDir.empty())
        if (auto repo = zorro::GitRepositoryContaining(fs::path(archiveDir)))
            return ActionResult::Failure(L"dossier -archive « " + archiveDir + L" » situé dans le dépôt git " + repo->wstring() +
                                         L" : refusé avec -trade (les journaux du mode Trade ne doivent jamais être commités).");

    const TradeRight limit = zorro::TradeLimitFromSetting(ctx.Setting(L"trade-limit"));
    const TradeView view = ReadTradeView(*lw);
    const zorro::TradeCheck check = zorro::EvaluateTradeStart(ctx.config, expectedScript, expectedBroker, view.script,
                                                              view.broker, view.account, limit);
    ctx.log.Info(L"    Trade : script « " + view.script + L" », broker « " + view.broker + L" », actif « " + view.asset +
                 L" », compte " + view.account + L" (" + ToString(AccountKindFromText(view.account)) + L"), suivi " +
                 std::to_wstring(static_cast<long long>(follow)) + L" s");
    ctx.log.Info(L"    Autorisation Trade : " + check.reason);
    if (!check.allowed) return ActionResult::Failure(L"Trade refusé : " + check.reason + (EndsWithPeriod(check.reason) ? L"" : L"."));

    const std::uintptr_t root = lw->target.mainWindow.handle;
    const unsigned long pid = lw->target.pid;
    const MessagesMark mark = MarkMessages(*lw);
    const std::set<std::uintptr_t> windowsBefore = VisibleTopLevel(pid);
    const std::wstring startStamp = win::TimestampForFile();
    const ScriptFilesWatch watch = WatchScriptFiles(pid, view.script);

    // Relecture au plus près du clic : rien ne doit avoir changé depuis la décision.
    if (!(ReadTradeView(*lw) == view)) return ActionResult::Failure(L"script, broker, actif ou compte modifié dans Zorro pendant les contrôles : Trade refusé.");
    if (auto busy = NotIdle(*lw)) return ActionResult::Failure(*busy + L" Trade refusé.");
    const std::wstring handlesBefore = L"fenêtre " + win::HandleText(root) + L", messages " + HandleOf(lw, zid::Messages) +
                                       L", Trade " + HandleOf(lw, zid::Trade);
    win::MessageResult click = win::PostButtonClick(root, zid::Trade, button->handle);
    if (!click.ok) return ActionResult::Failure(L"clic sur Trade impossible : " + win::DescribeFailure(click));
    ctx.log.Warning(L"    Clic sur Trade envoyé (compte " + view.account + L") ; suivi du démarrage, aucun dialogue ne sera répondu.");

    zorro::TradeStartMonitor monitor(kTradeStartTimeoutSeconds, follow);
    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::uintptr_t> handled;
    std::wstring dialogTitle;
    bool startLine = false, errorLine = false, barLine = false;
    std::wstring firstError;
    zorro::TradeStartState state = zorro::TradeStartState::WaitingStart;
    while (!zorro::IsFinal(state)) {
        win::SleepSeconds(kPollSeconds);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto cur = Relocate(ctx, pid);
        if (!cur && !win::IsWindowAlive(root)) return ActionResult::Failure(L"la fenêtre de Zorro a disparu pendant le démarrage du Trade.");
        zorro::TradeObservation o;
        o.elapsed = elapsed;
        const auto label = cur ? ButtonLabel(*cur, zid::Trade) : std::nullopt;
        o.buttonUnreadable = !label;
        o.tradeButtonBusy = label && !zorro::IsIdleLabel(*label, L"Trade");
        std::vector<win::WindowInfo> dialogs;
        const std::uintptr_t mainNow = cur ? cur->target.mainWindow.handle : root;
        if (!NewDialogs(pid, mainNow, windowsBefore, handled, dialogs).empty()) {
            o.newDialog = true;
            dialogTitle = dialogs.front().title;
        }
        if (auto lines = LinesSince(cur, mark)) {
            for (const auto& line : *lines) {
                startLine = startLine || zorro::IsTradeStartLine(line);
                barLine = barLine || zorro::IsBarLine(line);
                if (zorro::ClassifyMessage(line, ctx.toleratedErrors) == zorro::MessageKind::Error) {
                    if (!errorLine) firstError = line;
                    errorLine = true;
                }
            }
        }
        o.startLineSeen = startLine;
        o.errorSeen = errorLine;
        state = monitor.Feed(o);
    }
    const double followed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    ctx.log.Info(L"    Suivi : " + std::wstring(zorro::ToString(state)) + L" en " +
                 std::to_wstring(static_cast<long long>(followed + 0.5)) + L" s" + (startLine ? L" (ligne « Trade: » vue)" : L""));
    // Compte relu après le démarrage (Zorro peut ne pas répondre quelques secondes : jusqu'à 10 s
    // d'essais). Changé ou illisible : échec, sans rien arrêter.
    std::optional<std::wstring> accountAfter;
    std::optional<LiveWindow> after;
    for (int attempt = 0; attempt < 20 && !accountAfter; ++attempt) {
        if (attempt) win::SleepSeconds(kPollSeconds);
        after = Relocate(ctx, pid);
        if (!after) continue;
        auto it = after->byId.find(zid::Account);
        if (it == after->byId.end()) continue;
        win::ComboState account = win::ReadCombo(it->second.handle, kMaxComboItems);
        if (account.error.empty() && account.selected >= 0) accountAfter = account.selectedText;
    }
    ctx.log.Debug(L"    Handles avant le clic : " + handlesBefore + L" ; après le suivi : fenêtre " +
                  (after ? win::HandleText(after->target.mainWindow.handle) : std::wstring(L"?")) + L", messages " +
                  HandleOf(after, zid::Messages) + L", Trade " + HandleOf(after, zid::Trade));
    LogTradeMessages(ctx, LinesSince(after, mark));
    ActionResult result;
    using S = zorro::TradeStartState;
    if (!accountAfter) {
        result = ActionResult::Failure(L"compte illisible après le démarrage du Trade (Zorro ne répond pas ?) : vérifier Zorro (rien n'a été arrêté).");
    } else if (*accountAfter != view.account) {
        ctx.log.Error(L"    Compte modifié pendant le démarrage : « " + view.account + L" » -> « " + *accountAfter + L" ».");
        result = ActionResult::Failure(L"le compte affiché a changé pendant le démarrage du Trade : vérifier Zorro (rien n'a été arrêté).");
    } else {
        switch (state) {
        case S::Started:
            result = ActionResult::Success(L"session Trade démarrée (" + view.script + L", " + view.broker + L", compte " + view.account +
                                           (barLine ? L"), première barre traitée" : L"), en attente de la première barre (délai variable : BarPeriod, marché fermé)") +
                                           L" ; Zorro continue seul. Arrêt : -stop garder.");
            break;
        case S::EndedByItself:
            result = ActionResult::Success(L"session Trade terminée d'elle-même pendant le suivi, sans erreur.");
            break;
        case S::EndedWithoutStart:
            result = ActionResult::Failure(L"session Trade terminée sans avoir démarré (aucune ligne « Trade: ») : le script s'est arrêté ?");
            break;
        case S::NotConfirmed:
            result = ActionResult::Failure(L"démarrage du Trade non confirmé en " + std::to_wstring(static_cast<long long>(follow)) +
                                           L" s (aucune ligne « Trade: ») : vérifier Zorro, rien n'a été arrêté.");
            break;
        case S::Error:
            result = ActionResult::Failure(L"erreur signalée par Zorro au démarrage du Trade : " + firstError + L" (rien n'a été arrêté).");
            break;
        case S::Dialog:
            result = ActionResult::Failure(L"Zorro a ouvert un dialogue au démarrage du Trade (« " + dialogTitle +
                                           L" ») : aucune réponse envoyée, intervention requise dans Zorro.");
            break;
        case S::NoReaction:
            result = ActionResult::Failure(L"Zorro n'a pas réagi au clic sur Trade.");
            break;
        case S::Unknown:
            result = ActionResult::Failure(L"état du bouton Trade illisible : vérifier Zorro (rien n'a été arrêté).");
            break;
        default:
            result = ActionResult::Failure(L"état inattendu du suivi du Trade.");
            break;
        }
    }
    ArchiveTrade(ctx, watch, startStamp, view, result);
    return result;
}

ActionResult Stop(Context& ctx, const Args& a)
{
    namespace zid = zorro::id;
    const zorro::StopMode mode = *zorro::ParseStopMode(a[0]);
    const double limitSeconds = zorro::OptionalSeconds(a, 1, zorro::kDefaultStopSeconds);

    ActionResult failure;
    auto lw = Locate(ctx, failure);
    if (!lw) return failure;
    switch (Activity(*lw)) {
    case zorro::ZorroActivity::Idle: return ActionResult::Success(L"aucune session Trade en cours : rien à faire");
    case zorro::ZorroActivity::Calculation:
        return ActionResult::Failure(L"un Test ou un Train est en cours, pas une session Trade : -stop refusé (il n'arrête que le Trade).");
    case zorro::ZorroActivity::Unknown: return ActionResult::Failure(L"boutons de Zorro illisibles : état inconnu, -stop refusé.");
    case zorro::ZorroActivity::TradeSession: break;
    }
    const win::WindowInfo* button = Usable(*lw, zid::Trade, L"Le bouton Trade (Stop)", L"Button", failure);
    if (!button) return failure;

    const TradeView view = ReadTradeView(*lw);
    const zorro::TradeCheck check = zorro::EvaluateStop(mode, ctx.config, view.script, view.broker, view.account,
                                                        zorro::TradeLimitFromSetting(ctx.Setting(L"trade-limit")));
    ctx.log.Info(L"    Stop (" + std::wstring(zorro::ToString(mode)) + L") : script « " + view.script + L" », broker « " + view.broker +
                 L" », compte " + view.account + L" ; " + check.reason);
    if (!check.allowed) return ActionResult::Failure(L"-stop refusé : " + check.reason + (EndsWithPeriod(check.reason) ? L"" : L"."));

    const std::uintptr_t root = lw->target.mainWindow.handle;
    const unsigned long pid = lw->target.pid;
    const MessagesMark mark = MarkMessages(*lw);
    const std::set<std::uintptr_t> windowsBefore = VisibleTopLevel(pid);
    if (Activity(*lw) != zorro::ZorroActivity::TradeSession) return ActionResult::Success(L"session Trade terminée entre-temps : rien à faire");
    win::MessageResult click = win::PostButtonClick(root, zid::Trade, button->handle);
    if (!click.ok) return ActionResult::Failure(L"clic sur Stop impossible : " + win::DescribeFailure(click));
    ctx.log.Info(L"    Clic sur Stop (bouton Trade) envoyé.");

    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::uintptr_t> handled;
    bool answered = false;        // « Stop trading? » : Oui envoyé
    bool closeAsked = false;      // « Close open trades? » vu et répondu
    int idlePolls = 0;
    while (true) {
        win::SleepSeconds(kPollSeconds);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto cur = Relocate(ctx, pid);
        if (!cur && !win::IsWindowAlive(root)) return ActionResult::Failure(L"la fenêtre de Zorro a disparu pendant l'arrêt du Trade.");
        std::vector<win::WindowInfo> dialogs;
        NewDialogs(pid, cur ? cur->target.mainWindow.handle : root, windowsBefore, handled, dialogs);
        for (const auto& d : dialogs) {
            handled.insert(d.handle);
            std::map<int, std::uintptr_t> buttons;
            const zorro::DialogContent content = ReadDialog(d, buttons);
            // Ordre observé (étape 2b) : « Close open trades? » puis « Stop trading? ». Chaque dialogue
            // n'est accepté qu'une fois et dans cet ordre ; tout autre cas : aucune réponse, échec.
            const bool isClose = !closeAsked && !answered && zorro::IsCloseTradesDialog(content);
            const bool isStop = !answered && zorro::IsStopTradingDialog(content);
            if (!isClose && !isStop) {
                LogTradeMessages(ctx, LinesSince(cur, mark));
                return ActionResult::Failure(L"dialogue inattendu de Zorro (« " + content.title + L" » : « " + Join(content.texts, L" / ") +
                                             L" ») : aucune réponse envoyée, intervention requise dans Zorro." +
                                             (closeAsked && mode == zorro::StopMode::Close
                                                  ? L" Fermeture déjà demandée à Zorro : vérifier chez le broker."
                                                  : L""));
            }
            if (isClose) {
                const bool close = mode == zorro::StopMode::Close;
                const int id = close ? zorro::kIdYes : zorro::kIdNo;
                win::MessageResult r = win::PostButtonClick(d.handle, id, buttons[id]);
                if (!r.ok) return ActionResult::Failure(L"réponse au dialogue « Close open trades? » impossible : " + win::DescribeFailure(r));
                closeAsked = true;
                ctx.log.Info(close ? L"    Dialogue « Close open trades? » : réponse Oui (IDYES), fermeture demandée à Zorro."
                                   : L"    Dialogue « Close open trades? » : réponse Non (IDNO), trades conservés par Zorro.");
                continue;
            }
            win::MessageResult yes = win::PostButtonClick(d.handle, zorro::kIdYes, buttons[zorro::kIdYes]);
            if (!yes.ok) return ActionResult::Failure(L"réponse au dialogue « Stop trading? » impossible : " + win::DescribeFailure(yes));
            answered = true;
            ctx.log.Info(L"    Dialogue « Stop trading? » : réponse Oui (IDYES).");
        }
        const auto label = cur ? ButtonLabel(*cur, zid::Trade) : std::nullopt;
        if (label && zorro::IsIdleLabel(*label, L"Trade")) {
            if (++idlePolls >= 2) break;
        } else {
            idlePolls = 0;
        }
        if (elapsed >= limitSeconds) {
            LogTradeMessages(ctx, LinesSince(cur, mark));
            return ActionResult::Failure(L"session Trade toujours en cours après " + std::to_wstring(static_cast<long long>(limitSeconds)) +
                                         L" s : vérifier Zorro." +
                                         (closeAsked && mode == zorro::StopMode::Close
                                              ? L" Fermeture déjà demandée à Zorro : vérifier chez le broker."
                                              : L""));
        }
    }
    const auto lines = LinesSince(Relocate(ctx, pid), mark);
    LogTradeMessages(ctx, lines);
    bool logout = false;
    if (lines)
        for (const auto& line : *lines) logout = logout || zorro::IsLogoutLine(line);
    std::wstring text = std::wstring(L"session Trade arrêtée") + (answered ? L" (confirmation Oui)" : L"") +
                        (logout ? L", déconnexion du broker confirmée" : L", déconnexion du broker non vue dans les messages");
    if (mode == zorro::StopMode::Close)
        text += closeAsked ? L" ; fermeture des trades demandée à Zorro (Oui à « Close open trades? ») : vérifier chez le broker"
                           : L" ; aucune question de fermeture posée par Zorro (posée seulement avec des trades réels, d'après les essais 2a et 2b) : rien n'a été fermé";
    else if (closeAsked)
        text += L" ; trades conservés (Non à « Close open trades? ») : Zorro les reprendra au prochain Trade, "
                L"un ordre en attente reste chez le broker selon sa validité";
    return ActionResult::Success(text);
}
} // namespace

void RegisterZorroActions(Registry& r)
{
    const std::wstring global = L"1. Moteur";
    const std::wstring diag = L"2. Diagnostic Zorro";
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
        s.name = L"status"; s.category = diag; s.syntax = L"-status [fichier.json]";
        s.summary = L"Affiche l'état des contrôles connus (stratégie, actif, curseurs, boutons).";
        s.details =
            L"    Avec un fichier .json : écrit aussi l'état en JSON (UTF-8) pour un autre\n"
            L"    programme ; un fichier existant est remplacé (c'est un état, pas un historique) :\n"
            L"    version, compte et type, script, actif, Period, sliders, boutons,\n"
            L"    auRepos et occupation, nombre de lignes de messages. Login et code secret ne\n"
            L"    sont jamais lus ; le contenu de la fenêtre de messages n'est pas lu.";
        s.maxArgs = 1;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            if (a.empty()) return std::nullopt;
            const std::wstring t = Trim(a[0]);
            if (t.empty() || !IEquals(fs::path(t).extension().wstring(), L".json")) return L"'" + t + L"' : extension .json attendue.";
            return std::nullopt;
        };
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
    const std::wstring settings = L"3. Réglages Zorro (réversibles)";
    {
        CommandSpec s;
        s.name = L"select"; s.category = settings; s.syntax = L"-select <script>";
        s.summary = L"Choisit le script dans la liste Script de Zorro.";
        s.details =
            L"    Nom exact, insensible à la casse (guillemets si espaces). Les entrées spéciales\n"
            L"    [Change Folder] et [New Script] sont refusées. Refus si Zorro est occupé\n"
            L"    (bouton Test, Train ou Trade hors repos). La sélection est relue après écriture.";
        s.minArgs = s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateItemName(a[0], L"script"); };
        s.run = [](Context& c, const Args& a) { return SelectInCombo(c, zorro::id::Script, L"Script", L"script", a[0]); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"asset"; s.category = settings; s.syntax = L"-asset <actif>";
        s.summary = L"Choisit l'actif dans la liste Asset de Zorro (ex. EUR/USD).";
        s.details =
            L"    Mêmes règles que -select : nom exact, entrées [..] refusées, Zorro au repos,\n"
            L"    relecture après écriture.";
        s.minArgs = s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateItemName(a[0], L"actif"); };
        s.run = [](Context& c, const Args& a) { return SelectInCombo(c, zorro::id::Asset, L"Asset", L"actif", a[0]); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"broker"; s.category = settings; s.syntax = L"-broker <broker>";
        s.summary = L"Choisit le broker dans la liste Broker de Zorro.";
        s.details =
            L"    Mêmes règles que -select : nom exact, entrées [..] refusées, Zorro au repos,\n"
            L"    relecture après écriture. Zorro est ensuite observé 3 s : si la liste Account\n"
            L"    (contenu ou sélection) ou Script change, ou si un dialogue s'ouvre, échec sans\n"
            L"    réponse (vérifier avec -status). Messages : nombre seul.";
        s.minArgs = s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateItemName(a[0], L"broker"); };
        s.run = SelectBroker;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"account"; s.category = settings; s.syntax = L"-account <compte>";
        s.summary = L"Choisit le compte dans la liste Account de Zorro : comptes de démo seulement.";
        s.details =
            L"    Mêmes règles que -select (nom exact, Zorro au repos, relecture). Tant que -trade\n"
            L"    n'est pas défini, seul un compte de type démo (« Demo ») est accepté : passer\n"
            L"    sur un compte réel est refusé.";
        s.minArgs = s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateItemName(a[0], L"compte"); };
        s.run = [](Context& c, const Args& a) {
            return SelectInCombo(c, zorro::id::Account, L"Account", L"compte", a[0], [](const std::wstring& target) -> std::optional<std::wstring> {
                if (AccountKindFromText(target) == AccountKind::Demo) return std::nullopt;
                return L"compte « " + target + L" » refusé : seuls les comptes de démo sont acceptés tant que -trade n'est pas défini.";
            });
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"slider"; s.category = settings; s.syntax = L"-slider <1|2|3>, <position>";
        s.summary = L"Place le curseur Slider1, 2 ou 3 de Zorro sur une position.";
        s.details =
            L"    La position est en unités du curseur (plage affichée par -status) ; la valeur\n"
            L"    affichée par Zorro est relue et journalisée. Refus si le curseur est invisible,\n"
            L"    inactif, si la position est hors plage ou si Zorro est occupé.";
        s.minArgs = s.maxArgs = 2; s.modifiesZorro = true;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            std::wstring e;
            if (!zorro::ParseSliderArgs(a, e)) return e;
            return std::nullopt;
        };
        s.run = SetSlider;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"period"; s.category = settings; s.syntax = L"-period <valeur>";
        s.summary = L"Règle le curseur Period sur une valeur affichée par Zorro (ex. 60).";
        s.details =
            L"    La valeur est convertie en position d'après l'échelle validée (relevée par\n"
            L"    -period-scale), puis relue : si Zorro affiche autre chose, la position d'origine\n"
            L"    est rétablie et la commande échoue.";
        s.minArgs = s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidatePeriodValue(a[0]); };
        s.run = SetPeriod;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"period-scale"; s.category = diag; s.syntax = L"-period-scale";
        s.summary = L"Relève l'échelle du curseur Period ; DÉPLACE temporairement le curseur.";
        s.details =
            L"    Parcourt chaque position du curseur, note la valeur affichée par Zorro, puis\n"
            L"    rétablit la position d'origine et vérifie la valeur. Sert à valider l'échelle\n"
            L"    utilisée par -period pour une version de Zorro. À lancer sur compte Demo,\n"
            L"    script à l'arrêt ; le relevé s'interrompt si Zorro devient occupé.";
        s.modifiesZorro = true;
        s.run = PeriodScaleScan;
        r.Add(s);
    }
    const std::wstring runs = L"4. Calculs Zorro";
    {
        CommandSpec s;
        s.name = L"trade"; s.category = runs; s.syntax = L"-trade <script>, <broker> [, secondes]";
        s.summary = L"Démarre une session Trade (ORDRES potentiellement RÉELS) : droit [Trade] du .ini obligatoire.";
        s.details =
            L"    Double clé : Zorro doit afficher exactement ce script et ce broker. Droit : sections\n"
            L"    [Trade] du .ini (restreint par -trade-limit), confronté au type de compte (liste\n"
            L"    Account ; type incertain = réel ; Demo = réel pour un broker de DemoNonFiable).\n"
            L"    Relecture juste avant le clic.\n"
            L"    Suivi du démarrage (60 s par défaut) puis Zorro continue seul. Aucun dialogue n'est\n"
            L"    répondu ; une erreur fait échouer -trade sans rien arrêter. Messages : nombre seul,\n"
            L"    plus les erreurs et la ligne « Trade: ». Un seul -trade par exécution, jamais dans\n"
            L"    un balayage, rien qui modifie Zorro après (sauf -stop). Voir docs/Trade.md.";
        s.minArgs = 2; s.maxArgs = 3; s.modifiesZorro = true; s.startsTrade = true;
        s.validate = [](const Args& a) { return zorro::ValidateTradeArgs(a); };
        // Droit connu d'avance sur les valeurs de la ligne de commande : sans droit, toute la
        // ligne est refusée avant la première action (y compris en -dry-run).
        s.preflight = [](const Context& c, const Args& a) -> std::optional<std::wstring> {
            const TradeRight limit = zorro::TradeLimitFromSetting(c.Setting(L"trade-limit"));
            TradeDecision d = c.config.EvaluateTrade(Trim(a[0]), Trim(a[1]), limit);
            if (c.dryRun) c.log.Info(L"-trade " + Trim(a[0]) + L", " + Trim(a[1]) + L" : " + d.reason);
            if (d.right == TradeRight::None) return L"-trade " + Trim(a[0]) + L", " + Trim(a[1]) + L" : " + d.reason + L".";
            // Trade=Demo ne peut jamais suffire pour un broker de DemoNonFiable : refus d'avance.
            if (d.right == TradeRight::Demo && c.config.IsDemoUnreliable(a[1]))
                return L"-trade " + Trim(a[0]) + L", " + Trim(a[1]) + L" : " + d.reason + L" ; Trade=Demo ne suffit jamais pour le broker " +
                       Trim(a[1]) + L" de DemoNonFiable (ligne " + std::to_wstring(c.config.demoUnreliableLine) +
                       L") : Trade=Real nécessaire (refus d'avance, compte de Zorro non lu).";
            return std::nullopt;
        };
        s.run = [](Context& c, const Args& a) { return Trade(c, a); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"stop"; s.category = runs; s.syntax = L"-stop garder|fermer [, secondes]";
        s.summary = L"Arrête la session Trade en cours ; garder ou fermer (obligatoire).";
        s.details =
            L"    N'agit que sur une session Trade (bouton Trade sur « Stop ») ; un Test ou un Train est\n"
            L"    refusé ; sans session : rien à faire. Dialogues reconnus par leur texte et leurs boutons :\n"
            L"    « Close open trades? » (posé si Zorro a des trades réels) puis « Stop trading? » (Oui).\n"
            L"    Tout autre dialogue : aucune réponse, échec. Délai : 60 s par défaut.\n"
            L"    garder : Non à « Close open trades? » ; aucun droit requis ; Zorro reprendra les trades.\n"
            L"    fermer : Oui à « Close open trades? » ; peut envoyer des ordres réels (annulation d'un\n"
            L"    ordre en attente, vente au marché d'une position exécutée) : exige Trade=Real sur le script\n"
            L"    et le broker, quel que soit le compte. Résultat à vérifier chez le broker.";
        s.minArgs = 1; s.maxArgs = 2; s.modifiesZorro = true; s.allowedAfterTrade = true;
        s.validate = [](const Args& a) { return zorro::ValidateStopArgs(a); };
        s.run = [](Context& c, const Args& a) { return Stop(c, a); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"test"; s.category = runs; s.syntax = L"-test [secondes]";
        s.summary = L"Clique sur Test, attend la fin du calcul et journalise les messages de Zorro.";
        s.details =
            L"    Délai maximal : le paramètre, sinon RunTimeout du .ini (600 s par défaut). Au-delà,\n"
            L"    échec SANS interrompre le calcul.\n"
            L"    Échec aussi si Zorro ne réagit pas, ouvre un dialogue ou écrit une ligne\n"
            L"    commençant par « Error » (sauf codes de la clé ErreursTolerees du .ini).\n"
            L"    Lancement refusé si Zorro est déjà occupé.";
        s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateRunTimeout(a); };
        s.run = [](Context& c, const Args& a) { return RunButton(c, zorro::id::Test, L"Test", a); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"train"; s.category = runs; s.syntax = L"-train [secondes]";
        s.summary = L"Clique sur Train (réécrit les paramètres entraînés du script), comme -test.";
        s.details =
            L"    Mêmes règles que -test. Exige une section [Train] du .ini autorisant le script\n"
            L"    affiché dans Zorro (Train=Oui) ; sans .ini : refus. ATTENTION : l'entraînement\n"
            L"    réécrit les fichiers de paramètres du script ; ce n'est pas réversible.";
        s.maxArgs = 1; s.modifiesZorro = true;
        s.validate = [](const Args& a) { return zorro::ValidateRunTimeout(a); };
        s.run = [](Context& c, const Args& a) { return RunButton(c, zorro::id::Train, L"Train", a); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"results"; s.category = runs; s.syntax = L"-results <fichier.csv>";
        s.summary = L"Ajoute une ligne par -test/-train/-action suivant (résultat chiffré) à ce fichier CSV.";
        s.details =
            L"    Positionnel : s'applique aux calculs placés après lui. Colonnes : date, commande,\n"
            L"    statut, durée, script, actif, Period, Slider1-3, compte, Profit, MI, DD, Capital,\n"
            L"    Trades, WinRate, Avg, Bars, CAGR, PF, SR, UI, R2, puis, après un Test, 30 valeurs\n"
            L"    du rapport de Zorro (Log\\<script>.txt : coûts, gains et pertes bruts, ROI,\n"
            L"    Sortino...), le dossier d'archive (-archive) et le message. Séparateur « ; »,\n"
            L"    virgule décimale (tableur français). Créé avec en-tête ; un fichier existant\n"
            L"    aux colonnes différentes est refusé.";
        s.minArgs = s.maxArgs = 1;
        s.validate = [](const Args& a) { return zorro::ValidateResultsPath(a[0]); };
        s.run = [](Context& c, const Args& a) {
            c.settings[L"results"] = Trim(a[0]);
            return ActionResult::Success(L"résultats ajoutés à " + Trim(a[0]));
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"wait-idle"; s.category = runs; s.syntax = L"-wait-idle [secondes]";
        s.summary = L"Attend que Zorro soit au repos (boutons Test, Train, Trade sur leur libellé).";
        s.details =
            L"    Délai : paramètre, sinon RunTimeout. Délai dépassé : échec, rien n'est\n"
            L"    interrompu. Utile en début de scénario ou après une action « sans suivi ».";
        s.maxArgs = 1;
        s.validate = [](const Args& a) { return zorro::ValidateRunTimeout(a); };
        s.run = WaitIdle;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"launch"; s.category = runs; s.syntax = L"-launch <chemin de Zorro64.exe> [, secondes]";
        s.summary = L"Démarre Zorro s'il n'est pas ouvert, puis attend sa fenêtre et son repos.";
        s.details =
            L"    Seul Zorro64.exe est accepté (liste fixe ; refus si -process vise un autre\n"
            L"    processus) ; il est lancé sans aucun paramètre (jamais de mode Trade). Une\n"
            L"    instance de Zorro64 déjà ouverte, quel que soit son dossier : rien à faire.\n"
            L"    Dossier de travail : celui de l'exe, ou son parent s'il contient seul Strategy.\n"
            L"    Délai : 60 s par défaut. Il n'existe pas de commande pour fermer Zorro.";
        s.minArgs = 1; s.maxArgs = 2; s.modifiesZorro = true;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            const std::wstring t = Trim(a[0]);
            if (t.empty()) return L"chemin de Zorro64.exe attendu.";
            if (auto refusal = zorro::LaunchRefusal(fs::path(t).filename().wstring(), L"")) return refusal;
            return zorro::ValidateRunTimeout(Args(a.begin() + 1, a.end()));
        };
        s.run = Launch;
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"expect"; s.category = runs; s.syntax = L"-expect <condition> [, condition...]";
        s.summary = L"Vérifie des seuils sur le résultat du calcul précédent (ex. -expect PF>1, DD<50).";
        s.details =
            L"    Condition : indicateur, opérateur (> >= < <= = !=), nombre (décimales avec un\n"
            L"    point). Indicateurs : colonnes du CSV de -results, avec ou sans unité (PF, SR,\n"
            L"    Trades, DD ou DD_%, Profit, Commission, ROI, Duree_s...). Une condition non\n"
            L"    respectée, une valeur absente ou l'absence de calcul précédent est un échec,\n"
            L"    traité par la politique d'erreur (code de sortie 1 ou 2). Ne touche pas Zorro.";
        s.minArgs = 1; s.maxArgs = kUnlimited;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            for (const auto& t : a) {
                std::wstring err;
                if (!zorro::ParseCondition(t, err)) return err;
            }
            return std::nullopt;
        };
        s.run = [](Context& c, const Args& a) {
            if (c.lastResultLabel.empty())
                return ActionResult::Failure(L"aucun calcul avant -expect : placer -expect après -test, -train ou -action.");
            std::vector<std::wstring> failed;
            for (const auto& t : a) {
                std::wstring err;
                const zorro::ConditionOutcome o = zorro::Evaluate(*zorro::ParseCondition(t, err), c.lastResult);
                if (o.ok) c.log.Info(L"    " + o.message);
                else { c.log.Error(L"    " + o.message); failed.push_back(Trim(t)); }
            }
            if (!failed.empty())
                return ActionResult::Failure(std::to_wstring(failed.size()) + L" seuil(s) non respecté(s) sur " + c.lastResultLabel +
                                             L" : " + Join(failed, L", "));
            return ActionResult::Success(std::to_wstring(a.size()) + L" seuil(s) respecté(s) sur " + c.lastResultLabel);
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"archive"; s.category = runs; s.syntax = L"-archive <dossier>";
        s.summary = L"Copie les fichiers écrits par Zorro à chaque -test/-train/-action suivant dans ce dossier.";
        s.details =
            L"    Positionnel : s'applique aux calculs placés après lui. Pour chaque calcul, un\n"
            L"    sous-dossier AAAAMMJJ-HHMMSS_commande_script_actif_Pperiode reçoit contexte.txt\n"
            L"    (réglages, issue, résultat) et les fichiers du dossier Log de Zorro dont le nom\n"
            L"    commence par le script, nouveaux ou modifiés pendant le calcul (rapport...) ;\n"
            L"    pour -train, aussi ceux du dossier Data (paramètres entraînés). Dossier relatif :\n"
            L"    au dossier courant. Rien n'est jamais supprimé ni écrasé.";
        s.minArgs = s.maxArgs = 1;
        s.validate = [](const Args& a) { return zorro::ValidateArchivePath(a[0]); };
        s.run = [](Context& c, const Args& a) {
            c.settings[L"archive"] = Trim(a[0]);
            return ActionResult::Success(L"archivage activé vers " + Trim(a[0]) + L" (calculs suivants)");
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"action"; s.category = runs; s.syntax = L"-action <élément> [, secondes]";
        s.summary = L"Lance un élément de la liste Action de Zorro (History, Download...), si autorisé.";
        s.details =
            L"    Exige que l'élément figure dans ActionsAutorisees ([AutomateZorro] du .ini) ;\n"
            L"    sans .ini : refus. Le choix dans la liste lance la commande dans Zorro, qui est\n"
            L"    ensuite suivi comme pour -test (délai : paramètre, sinon RunTimeout). Une action\n"
            L"    sans calcul ni message en 5 s est « lancée, sans suivi » : avertissement, statut\n"
            L"    distinct dans -results, code de sortie 0.";
        s.minArgs = 1; s.maxArgs = 2; s.modifiesZorro = true;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            if (auto e = zorro::ValidateItemName(a[0], L"action")) return e;
            return zorro::ValidateRunTimeout(Args(a.begin() + 1, a.end()));
        };
        s.preflight = [](const Context& c, const Args& a) -> std::optional<std::wstring> {
            if (!c.config.fileFound) return L"-action exige ActionsAutorisees dans le .ini ; aucun fichier de configuration.";
            if (!IsActionAllowed(c.allowedActions, a[0]))
                return L"action « " + Trim(a[0]) + L" » absente de ActionsAutorisees (autorisées : " +
                       (c.allowedActions.empty() ? std::wstring(L"aucune") : Join(c.allowedActions, L", ")) + L").";
            return std::nullopt;
        };
        s.run = RunAction;
        r.Add(s);
    }
}

} // namespace az
