// Spielanbindung: Auslese je Takt (Schicht aus Echo Stone), Menues und Einblendungen ansagen,
// Sprache des Spiels, unbekannte Bildschirme, F-Tasten.
#include "cap.h"
#include <algorithm>
#include <map>
#include <set>
#include <vector>

using mvci::Address;

std::string u8s(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0);
    std::string s((size_t)(n > 0 ? n : 0), 0);
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0);
    return s;
}
bool cap_read(Address a, void* out, size_t n) { return rd(out, (uptr)a, n); }

static std::optional<int> visibility(Address o) {
    unsigned char v = ((unsigned char(__fastcall*)(Address))(g_exeBase + 0x120f5e0))(o);
    if (v > 4) return {};
    return (int)v;
}
struct Cap {
    mvci::Memory mem; mvci::Unreal ue;
    mvci::MenuCapture menus; mvci::SelectionCapture sel; mvci::CollectionCapture col;
    mvci::MissionCapture mis; mvci::StoryCapture story; mvci::CombatCapture combat;
    mvci::Snapshot snap; mvci::MenuSnapshot sels[2];
    mvci::KeyConfigState keys; bool keyOpen = false;
    u64 at = 0;
    Cap() : ue(mem, g_exeBase), menus(ue, visibility), sel(ue, visibility), col(ue, visibility), mis(ue, visibility), story(ue, visibility), combat(ue) { mem.reader = cap_read; }
};
static Cap* C;
static mvci::CombatSnapshot g_noCombat;
mvci::Unreal* cap_ue() { return C ? &C->ue : 0; }
const mvci::CombatSnapshot& cap_combat() { return C ? C->snap.combat : g_noCombat; }
bool cap_menu_open() { return C && (C->snap.menu.valid || C->snap.menu.blocked); }
u64 cap_time() { return C ? C->at : 0; }
std::wstring flow_class() {
    if (!C) return L"";
    Address sys = 0, fl = 0;
    if (!cap_read(g_exeBase + RVA_FLOWSYS, &sys, 8) || !sys || !cap_read(sys + 0xe8, &fl, 8) || !fl) return L"";
    return C->ue.type(fl);
}

// ------------------------------------------------------------ Bereitschaft
static u64 g_startAt, g_wndSeen, g_readyAt;
static bool g_unsupported;
static void try_ready() {
    if (C || g_unsupported) return;
    u64 t = now_ms();
    if (!g_wndSeen) g_wndSeen = t;
    static u64 next; if (t < next) return; next = t + 200;
    u32 ts = rdd(g_exeBase + rdd(g_exeBase + 0x3c) + 8);
    static const u8 want[16] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xec, 0xf0};
    u8 cur[16]; bool rdOk = ts == 0x68425CFB && rd(cur, g_exeBase + RVA_PE, 16);
    bool match = rdOk && memcmp(cur, want, 16) == 0;
    bool hooked = rdOk && !match && (cur[0] == 0xE9 || cur[0] == 0xFF) && t - g_wndSeen > 5000;
    if (match || hooked) {
        if (hooked) logf("ProcessEvent ist schon von einem anderen Mod abgefangen.");
        Cap* c = new Cap();
        auto n = c->ue.object_count();
        if (!n || *n < 1000) { delete c; if (t - g_wndSeen > 60000) { g_unsupported = true; logf("Objektliste nicht lesbar."); } return; }
        C = c; g_readyAt = t;
        logf("Spiel bereit: %d Objekte, %llu ms nach dem Fenster.", *n, t - g_wndSeen);
        events_hook();
        lookup_start();
        return;
    }
    if (t - g_wndSeen > 45000) {
        g_unsupported = true;
        char hex[40]; int k = 0; for (int i = 0; i < 16; i++) k += fmt(hex + k, 40 - k, "%02x", cur[i]);
        logf("Nicht unterstuetzte Spielversion: Zeitstempel %x, Bytes %s", ts, rdOk ? hex : "-");
        speak(tr("Diese Version des Spiels kennt der Mod noch nicht. Bitte die Daten sammeln und schicken.", "The mod does not know this version of the game yet. Please collect and send the data."), false);
    }
}

// ------------------------------------------------------------ Auslese
static u64 g_readReq, g_hudShot;     // F2: Anzeigen mitlesen
static bool g_capFailed;
static bool g_keyDiag;                       // naechste Auslese mit Einzelheiten zur Tasten-Zuordnung
static void key_snapshot(const mvci::KeyConfigState& k, mvci::MenuSnapshot& m);
static void capture(void*) {
    g_capFailed = true;
    u64 now = now_ms();
    mvci::LanguageScope scope(mod_lang() == LANG_DE ? mvci::Language::German : mvci::Language::English);
    mvci::Snapshot s; mvci::MenuSnapshot sels[2]; mvci::KeyConfigState keys; bool keyOpen = false;
    bool hudWanted = g_readReq != 0;
    try {
        mvci::Unreal::refresh_ms = battle_fighting() ? 3000 : 600;
        bool ready = C->ue.prepare_capture(now);
        if (ready) {
            s.menu = C->menus.sample(now);
            auto none = [&] { return !s.menu.valid && !s.menu.blocked; };
            if (!s.menu.modal) {
                // Tasten-Zuordnung: liegt ueber allen anderen Menues
                keys = C->sel.key_state(g_keyDiag);
                keyOpen = !keys.forms.empty() || !keys.waiting.empty();
                if (keyOpen) { key_snapshot(keys, s.menu); sels[0] = sels[1] = mvci::MenuSnapshot(); }
            }
            if (none()) s.menu = C->col.sample(now);
            mvci::MissionBattleSnapshot mb;
            if (!s.menu.modal) {
                mb = C->mis.battle(none(), hudWanted);
                if (mb.menu.valid || mb.menu.blocked) s.menu = std::move(mb.menu);
            }
            if (none()) s.menu = C->mis.sample(now);
            auto st = C->story.sample(now, hudWanted);
            s.story = std::move(st.story);
            if (none()) s.menu = std::move(st.menu);
            if (mb.hud_identity && none() && !s.story.loading.visible) {
                if (mb.objective.valid) { s.story.valid = true; s.story.captions[2] = std::move(mb.objective); }
                if (mb.commands.valid) { s.story.valid = true; s.story.subtitle = std::move(mb.commands); }
            }
            if (none()) for (int t = 0; t < 2; t++) sels[t] = C->sel.sample(now, t);
            s.combat = C->combat.sample(now, s.menu.valid || s.menu.blocked || sels[0].valid || sels[1].valid);
        }
        g_capFailed = false;      // nicht bereit (Laden) ist kein Fehler: leerer Zustand
    } catch (...) {}
    s.observed_ms = now;
    if (!g_capFailed) { C->snap = std::move(s); C->sels[0] = std::move(sels[0]); C->sels[1] = std::move(sels[1]); C->keys = std::move(keys); C->keyOpen = keyOpen; g_keyDiag = false; C->at = now; if (hudWanted) g_hudShot = now; }
}

// ------------------------------------------------------------ Menues ansagen
static std::vector<std::wstring> segments(const std::wstring& h) {
    std::vector<std::wstring> v; size_t p = 0;
    while (p < h.size()) {
        size_t q = h.find(L". ", p);
        std::wstring x = h.substr(p, q == std::wstring::npos ? std::wstring::npos : q - p);
        while (!x.empty() && (x.back() == L'.' || x.back() == L' ')) x.pop_back();
        if (!x.empty()) v.push_back(x);
        if (q == std::wstring::npos) break;
        p = q + 2;
    }
    return v;
}
static std::wstring join(const std::vector<std::wstring>& v) { std::wstring o; for (auto& x : v) { if (!o.empty()) o += L". "; o += x; } return o; }

struct Chan {
    bool have = false;
    u64 id = 0; std::wstring screen, label, value; int pos = 0;
    std::wstring key, pend; u64 pendAt = 0, seenAt = 0;
    std::vector<std::wstring> help;
    void reset() { *this = Chan(); }
};
static Chan g_ch[2];
static std::wstring menu_key(const mvci::MenuSnapshot& m) {
    return std::to_wstring(m.identity) + L"|" + m.screen + L"|" + m.label + L"|" + m.value + L"|" + (m.enabled ? L"1" : L"0") + std::to_wstring(m.position) + L"/" + std::to_wstring(m.count);
}
static std::wstring menu_line(const mvci::MenuSnapshot& m, const Chan* c, bool onlyValue) {
    std::wstring t;
    if (!onlyValue) {
        if (!m.screen.empty() && (!c || !c->have || c->screen != m.screen)) t = m.screen + L". ";
        t += m.label;
        if (!m.value.empty()) t += L": " + m.value;
    } else t = m.value.empty() ? m.label : m.value;
    if (!m.enabled) t += mod_lang() == LANG_DE ? L", nicht verfügbar" : L", unavailable";
    if (!onlyValue && m.position > 0 && m.count > 1)
        t += L". " + std::to_wstring(m.position) + (mod_lang() == LANG_DE ? L" von " : L" of ") + std::to_wstring(m.count);
    return t;
}
static void announce(Chan& c, const mvci::MenuSnapshot& m) {
    u64 t = now_ms();
    if (!m.valid || m.label.empty()) {
        if (c.have && !m.blocked && t - c.seenAt > 500) c.reset();
        return;
    }
    c.seenAt = t;
    std::wstring k = menu_key(m);
    if (k != c.pend) { c.pend = k; c.pendAt = t; }
    if (t - c.pendAt < 40) return;
    std::vector<std::wstring> help = segments(m.help);
    bool nav = t - input_last_nav() < 1200;
    if (k != c.key) {
        bool same = c.have && c.id == m.identity && c.screen == m.screen;
        bool onlyValue = same && c.label == m.label && c.pos == m.position && c.value != m.value && !m.modal;
        std::string line = u8s(menu_line(m, &c, onlyValue));
        speak_game(line.c_str(), nav || m.modal);
        plog("menue", "%s%s", line.c_str(), m.help.empty() ? "" : (" | " + u8s(m.help)).c_str());
        if ((S.readHelp || m.modal) && !onlyValue) {
            std::vector<std::wstring> add;
            for (auto& h : help) if (!same || std::find(c.help.begin(), c.help.end(), h) == c.help.end()) add.push_back(h);
            if (!add.empty()) speak_game(u8s(join(add)).c_str(), false);
        }
        c.have = true; c.id = m.identity; c.screen = m.screen; c.label = m.label; c.value = m.value; c.pos = m.position; c.key = k; c.help = help;
    } else if (help != c.help) {
        // Beschreibung kommt manchmal einen Moment nach dem Eintrag
        if (S.readHelp) {
            std::vector<std::wstring> add;
            for (auto& h : help) if (std::find(c.help.begin(), c.help.end(), h) == c.help.end()) add.push_back(h);
            if (!add.empty()) speak_game(u8s(join(add)).c_str(), false);
        }
        c.help = help;
    }
}
static const mvci::MenuSnapshot* main_menu() {
    if (!C) return 0;
    if (C->snap.menu.valid || C->snap.menu.blocked) return &C->snap.menu;
    int s = S.playerSide == 2 ? 1 : 0;
    if (C->sels[s].valid) return &C->sels[s];
    if (C->sels[1 - s].valid) return &C->sels[1 - s];
    return &C->snap.menu;
}

// ------------------------------------------------------------ Tasten-Zuordnung (Controller- und Tastatur-Einstellungen)
static u64 g_keyForm; static int g_keyFocus = -2; static u64 g_keyFocusAt, g_keySeen, g_keyHelpAt;
static std::map<int, std::wstring> g_keyVal; static bool g_keyPanel;
static std::wstring g_keyHelp, g_keyHelpPend, g_keyWait, g_keyNote, g_keyBind; static u64 g_keyNoteAt;
static bool g_keyTold;
static const mvci::KeyForm* key_form(const mvci::KeyConfigState& k) {
    if (k.forms.empty()) return 0;
    for (auto& f : k.forms) if (f.identity == g_keyForm) return &f;
    size_t i = S.playerSide == 2 && k.forms.size() > 1 ? 1 : 0;
    return &k.forms[i];
}
static const mvci::KeyRow* key_row(const mvci::KeyForm& f) { for (auto& r : f.rows) if (r.id == f.focus) return &r; return 0; }
static std::wstring key_value(const mvci::KeyRow& r) {
    if (r.binding && r.value == L"-") return mod_lang() == LANG_DE ? L"nicht belegt" : L"not assigned";
    return r.value;
}
static std::wstring key_line(const mvci::KeyRow& r) { auto v = key_value(r); return v.empty() ? r.label : r.label + L": " + v; }
static void key_snapshot(const mvci::KeyConfigState& k, mvci::MenuSnapshot& m) {
    m = mvci::MenuSnapshot();
    const auto* f = key_form(k);
    if (!f) { m.valid = true; m.label = k.waiting[0]; return; }
    const auto* r = key_row(*f);
    m.identity = f->identity; m.screen = f->caption; m.help = f->help;
    if (!f->bind.empty()) m.label = f->bind;
    else if (r) { m.label = r->label; m.value = key_value(*r); }
    else m.label = f->help;
    m.valid = !m.label.empty(); m.blocked = !m.valid;
}
static std::wstring key_all(const mvci::KeyForm& f) {
    std::wstring o = f.caption;
    for (auto& r : f.rows) { if (!o.empty()) o += L". "; o += key_line(r); }
    return o;
}
static void key_tick() {
    u64 t = now_ms(); bool de = mod_lang() == LANG_DE;
    const auto& k = C->keys;
    if (!C->keyOpen) {
        if (g_keySeen && t - g_keySeen > 400) { plog("menue", "Tasten-Zuordnung geschlossen."); g_keySeen = 0; g_keyForm = 0; g_keyFocus = -2; g_keyVal.clear(); g_keyHelp.clear(); g_keyHelpPend.clear(); g_keyWait.clear(); g_keyNote.clear(); g_keyBind.clear(); }
        return;
    }
    bool opened = !g_keySeen; g_keySeen = t;
    if (opened) g_keyDiag = true;
    const auto* f = key_form(k);
    // Ein zweiter Spieler bewegt sein Feld: dorthin wechseln
    static std::map<u64, int> focusOf;
    for (auto& x : k.forms) { auto it = focusOf.find(x.identity); if (it != focusOf.end() && it->second != x.focus && f && f->identity != x.identity && f->focus == g_keyFocus) f = &x; focusOf[x.identity] = x.focus; }
    if (focusOf.size() > 40) focusOf.clear();
    if (!f) {
        if (!k.waiting.empty() && k.waiting[0] != g_keyWait) { g_keyWait = k.waiting[0]; plog("menue", "Tasten-Zuordnung wartet: %s", u8s(g_keyWait).c_str()); speak_game(u8s(g_keyWait).c_str(), true); }
        g_keyForm = 0; g_keyFocus = -2;
        return;
    }
    g_keyWait.clear();
    bool fresh = f->identity != g_keyForm;
    if (fresh) {
        g_keyForm = f->identity; g_keyFocus = -2; g_keyVal.clear(); g_keyHelp.clear(); g_keyHelpPend.clear(); g_keyBind.clear(); g_keyPanel = f->main;
        plog("menue", "Tasten-Zuordnung offen%s: %s", f->keyboard ? " (Tastatur)" : "", u8s(key_all(*f)).c_str());
        std::string s = u8s(f->caption);
        if (!s.empty()) s += ". ";
        if (!g_keyTold && !f->keyboard) {
            g_keyTold = true;
            s += de ? "Achtung: In den Zeilen mit Spielaktionen wird jede Taste, die du drückst, sofort neu zugeordnet, auch A und B. Bewege dich nur mit dem Steuerkreuz. Die Zeile Verlassen speichert, die Zeile Standardeinstellungen setzt alles zurück. F2 liest alle Zuordnungen."
                    : "Careful: on rows with game actions, every button you press is assigned at once, including A and B. Move with the D-pad only. The Exit row saves, the Default Settings row resets everything. F2 reads all assignments.";
        }
        if (!s.empty()) speak(s.c_str(), true);
    }
    // geaenderte Werte: alle Zeilen vergleichen, nicht nur die gewaehlte
    std::vector<const mvci::KeyRow*> changed;
    for (auto& r : f->rows) {
        auto it = g_keyVal.find(r.id);
        if (it != g_keyVal.end() && it->second != r.value) changed.push_back(&r);
        g_keyVal[r.id] = r.value;
    }
    bool said = fresh;
    if (!changed.empty()) {
        std::wstring x;
        for (auto* r : changed) { plog("menue", "Zuordnung: %s", u8s(key_line(*r)).c_str()); }
        if (changed.size() > 3) x = de ? L"Mehrere Zuordnungen geändert" : L"Several assignments changed";
        else for (auto* r : changed) { if (!x.empty()) x += L". "; x += (changed.size() == 1 && !r->binding && r->id == f->focus) ? key_value(*r) : r->label + (de ? L" jetzt " : L" now ") + key_value(*r); }
        speak_game(u8s(x).c_str(), !said && (f->focus != g_keyFocus || t - g_keyFocusAt > 900));
        said = true;
    }
    // Eingabeaufforderung der Tastatur-Zuordnung
    if (f->bind != g_keyBind) { g_keyBind = f->bind; if (!g_keyBind.empty()) { speak_game(u8s(g_keyBind).c_str(), true); plog("menue", "Zuordnung: %s", u8s(g_keyBind).c_str()); said = true; } else g_keyFocus = -2; }
    if (g_keyBind.empty() && f->focus != g_keyFocus) {
        g_keyFocus = f->focus; g_keyFocusAt = t; g_keyHelp = f->help; g_keyHelpPend = f->help; g_keyHelpAt = t;
        if (const auto* r = key_row(*f)) {
            auto l = u8s(key_line(*r));
            plog("menue", "Tasten-Zuordnung %d: %s | %s", f->focus, l.c_str(), u8s(f->help).c_str());
            speak_game(l.c_str(), !said);
            g_keyHelp.clear();
        } else {
            plog("menue", "Tasten-Zuordnung: unbekannte Zeile %d | %s", f->focus, u8s(f->help).c_str());
            g_keyHelp.clear(); g_keyDiag = true;
        }
    }
    // Hilfezeile (folgt der Zeile mit etwas Abstand)
    if (f->help != g_keyHelpPend) { g_keyHelpPend = f->help; g_keyHelpAt = t; }
    const auto* r = key_row(*f);
    if (g_keyHelpPend != g_keyHelp && t - g_keyHelpAt > 250 && t - g_keyFocusAt > 250) {
        g_keyHelp = g_keyHelpPend;
        // Bei Spielaktionen wiederholt die Hilfe nur den Namen: dort nur auf F4
        if (!g_keyHelp.empty() && (!r || (S.readHelp && !r->binding))) speak_game(u8s(g_keyHelp).c_str(), false);
    }
    // Fehlermeldung
    std::wstring note; for (auto& x : k.notes) { if (!note.empty()) note += L". "; note += x; }
    if (!note.empty()) { if (note != g_keyNote) { plog("menue", "Tasten-Zuordnung, Meldung: %s", u8s(note).c_str()); speak_game(u8s(note).c_str(), true); } g_keyNote = note; g_keyNoteAt = t; }
    else if (t - g_keyNoteAt > 300) g_keyNote.clear();
}

// Einblendungen: 0 Ort, 1 Datum, 2 Tipp oder Missionsziel, 3 Laden, 4 Ergebnis
static std::map<std::wstring, u64> g_otherSaid; static u64 g_quietSince; static bool g_sliceDone;
static struct { std::wstring key, pend; u64 pendAt, seenAt, saidAt; } g_cap[5];
static std::wstring g_subKey;
static void announce_story() {
    const auto& st = C->snap.story; u64 t = now_ms();
    for (int i = 0; i < 5; i++) {
        auto& g = g_cap[i]; const auto& x = st.captions[i];
        if (!st.valid || !x.valid || x.text.empty()) { if (!g.key.empty() && t - g.seenAt > 1500) g.key.clear(); continue; }
        g.seenAt = t;
        std::wstring k = std::to_wstring(x.identity) + L"|" + x.text;
        if (k != g.pend) { g.pend = k; g.pendAt = t; }
        if (k == g.key || t - g.pendAt < 120) continue;
        if (i == 3 && t - g.saidAt < 20000) { g.key = k; continue; }
        g.key = k; g.saidAt = t;
        plog("menue", "Einblendung %d: %s", i, u8s(x.text).c_str());
        // Hat der Leser fuer unbekannte Bildschirme den Text gerade gesagt (z. B. "2. Kampf"), nicht noch einmal
        auto said = g_otherSaid.find(x.text); bool dup = said != g_otherSaid.end() && t - said->second < 15000;
        g_otherSaid[x.text] = t;
        if (S.readStory && !cap_menu_open() && !dup) speak_game(u8s(x.text).c_str(), false);
    }
    if (st.valid && st.subtitle.valid && !st.subtitle.text.empty() && st.movie.valid) {
        std::wstring k = std::to_wstring(st.subtitle.identity) + L"|" + st.subtitle.text;
        if (k != g_subKey) { g_subKey = k; if (S.readSubs) speak_game(u8s(st.subtitle.text).c_str(), false); }
    }
}

// ------------------------------------------------------------ Beschreibungen der Story-Filme
#include "descriptions.inc"
static void desc_tick() {
    static const DescMovie* mv; static std::wstring id; static u64 ctx; static int next; static double last = -1; static bool told;
    const auto& m = C->snap.story.movie;
    if (!C->snap.story.valid || !m.valid || m.id.empty()) return;
    if (m.id != id || m.context != ctx) {
        id = m.id; ctx = m.context; next = 0; last = -1; mv = 0; told = false;
        std::string a = u8s(m.id);
        for (auto& x : g_descMovies) if (a == x.id) mv = &x;
        plog("menue", "Film %s (%s), Beschreibungen: %d", a.c_str(), u8s(flow_class()).c_str(), mv ? mv->count : 0);
    }
    if (!m.movie_seconds || !m.playing || !m.presented) return;
    double now = *m.movie_seconds;
    if (now + 0.5 < last) { next = 0; plog("menue", "Film %s zurueckgesprungen auf %.1f s", u8s(id).c_str(), now); }
    bool jump = last >= 0 && now - last > 2.0;           // vorgespult oder Ladepause: alte Zeilen auslassen
    last = now;
    if (!told) { told = true; plog("menue", "Film %s laeuft, Uhr %.2f s", u8s(id).c_str(), now); }
    if (!mv || !S.movieDesc || m.paused || cap_menu_open()) return;
    bool de = mod_lang() == LANG_DE;
    while (next < mv->count) {
        const auto& c = g_descCues[mv->first + next];
        if (now < c.start) break;
        next++;
        if (jump || now > c.end - 0.4) continue;      // zu spaet, wuerde in den Dialog laufen
        speak_game(de ? c.de : c.en, false);
        break;
    }
}

// ------------------------------------------------------------ Unbekannte Bildschirme: alle sichtbaren Textfelder
struct Block { mvci::ObjectRef ref; };
static int g_scanPos; static std::vector<mvci::ObjectRef> g_blocks; static size_t g_evalPos;
static std::vector<std::wstring> g_found; static std::map<Address, bool> g_isBlock;
static bool scan_class(Address cls) {
    auto it = g_isBlock.find(cls);
    if (it != g_isBlock.end()) return it->second;
    Address c = cls; bool r = false;
    for (int k = 0; c && k < 24; k++) { if (c == g_textBlockClass) { r = true; break; } Address p = 0; if (!cap_read(c + 0x30, &p, 8)) break; c = p; }
    g_isBlock[cls] = r; return r;
}
// Klasse des UserWidgets, zu dem ein Textfeld gehoert (TextBlock -> WidgetTree -> UserWidget)
static std::wstring owner_class(Address block) {
    Address a = block;
    for (int k = 0; k < 6; k++) {
        Address o = 0; if (!cap_read(a + 0x20, &o, 8) || !o || !C->ue.object(o)) return L"";
        std::wstring n = C->ue.type(o);
        if (n.rfind(L"WD_", 0) == 0) return n;
        a = o;
    }
    return L"";
}
// Eintraege, die schon als Menue angesagt werden, aber sichtbar im Hintergrund bleiben
static bool menu_part(const std::wstring& c) {
    for (auto p : {L"WD_OptionItem", L"WD_MainMenu", L"WD_MM", L"WD_MenuOption"}) if (c.rfind(p, 0) == 0) return true;
    return false;
}
static std::map<std::wstring, std::wstring> g_owner; static bool g_scanAll;
static bool readable_text(const std::wstring& x) {
    if (x.size() < 2 || x.size() > 600 || x.rfind(L"msg_", 0) == 0 || mvci::is_umg_default_text(x) || x.rfind(L"Text Block", 0) == 0) return false;
    if (x.find(L"©") != std::wstring::npos || x.find(L"ersion") != std::wstring::npos || x == L"CHARACTER NAME") return false;
    int letters = 0; for (wchar_t c : x) if (iswalpha(c)) letters++;
    return letters >= 2 && letters * 2 >= (int)x.size() / 2;
}
// Ein Abschnitt; true, wenn ein ganzer Durchgang fertig ist (Ergebnis in g_found)
static bool scan_slice(int slots, int evals) {
    Reg r{};
    if (!g_textBlockClass || !cap_read(g_exeBase + RVA_OBJECTS + 0x10, &r, sizeof(r)) || r.count <= 0 || r.count > 4000000) return false;
    if (g_scanPos == 0) { g_blocks.clear(); g_isBlock.clear(); g_evalPos = 0; g_found.clear(); g_owner.clear(); }
    static RItem items[256];
    while (slots > 0 && g_scanPos < r.count) {
        int n = std::min(256, r.count - g_scanPos);
        if (!cap_read(r.data + (Address)g_scanPos * 24, items, (size_t)n * 24)) { g_scanPos = 0; return false; }
        for (int i = 0; i < n; i++) {
            if (!items[i].object || (items[i].flags & 0x30000000)) continue;
            UHead h{}; if (!cap_read(items[i].object, &h, sizeof(h)) || h.index != g_scanPos + i || (h.flags & 0x30)) continue;
            if (scan_class(h.cls)) g_blocks.push_back({items[i].object, h.cls, h.index, items[i].serial, h.flags});
        }
        g_scanPos += n; slots -= n;
    }
    if (g_scanPos < r.count) return false;
    while (evals-- > 0 && g_evalPos < g_blocks.size()) {
        const auto& b = g_blocks[g_evalPos++];
        if (!C->ue.alive(b)) continue;
        auto tx = C->ue.text_field(b.address, L"Text");
        if (!tx || !readable_text(*tx)) continue;
        if (!C->ue.shown(b.address, visibility)) continue;
        std::wstring oc = owner_class(b.address);
        if (!g_scanAll && menu_part(oc)) continue;
        g_owner[*tx] = oc;
        if (std::find(g_found.begin(), g_found.end(), *tx) == g_found.end()) g_found.push_back(*tx);
    }
    if (g_evalPos < g_blocks.size()) return false;
    g_scanPos = 0;
    return true;
}
static void slice_guarded(void* a) { int* p = (int*)a; try { g_sliceDone = scan_slice(p[0], p[1]); } catch (...) { g_scanPos = 0; } }
static void other_tick() {
    u64 t = now_ms();
    const auto& s = C->snap;
    bool known = cap_menu_open() || C->sels[0].valid || C->sels[1].valid || s.combat.valid || s.story.loading.visible || s.story.movie.valid;
    for (auto& x : s.story.captions) if (x.valid) known = true;
    if (known || !foreground_is_ours()) { g_quietSince = t; g_scanPos = 0; return; }
    static u64 blockedUntil;
    if (t - g_quietSince < 1300 || t < blockedUntil) return;
    int a[2] = {5000, 60};
    g_sliceDone = false;
    if (!run_guarded(slice_guarded, a, "Textsuche")) { g_scanPos = 0; blockedUntil = t + 10000; return; }
    if (!g_sliceDone) return;
    std::vector<std::wstring> fresh;
    for (auto& x : g_found) {
        auto it = g_otherSaid.find(x);
        if (it == g_otherSaid.end() || t - it->second > 60000) fresh.push_back(x);
        g_otherSaid[x] = t;
    }
    if (g_otherSaid.size() > 400) g_otherSaid.clear();
    if (fresh.empty()) return;
    std::wstring all = join(fresh);
    std::wstring wo; for (auto& x : fresh) { auto o = g_owner[x]; if (!o.empty() && wo.find(o) == std::wstring::npos) wo += L" " + o; }
    plog("menue", "Unbekannter Bildschirm (%s;%s): %s", u8s(flow_class()).c_str(), u8s(wo).c_str(), u8s(all).c_str());
    if (!S.readOther) return;
    if (fresh.size() > 8) { fresh.resize(8); all = join(fresh) + (mod_lang() == LANG_DE ? L". F2 liest alles" : L". F2 reads everything"); }
    speak_game(u8s(all).c_str(), false);
}

// ------------------------------------------------------------ Sprache des Spiels
static int g_langRaw = -1; static std::wstring g_langTag;
int game_lang_raw() { return g_langRaw; }
static void lang_from_steam() {
    // ...\steamapps\common\<Spiel>\MVCI\Binaries\Win64\ -> ...\steamapps\appmanifest_493840.acf
    WCHAR p[600]; wcopy(p, g_gameDir, 600);
    size_t n = wlen(p); if (n && p[n - 1] == L'\\') p[--n] = 0;
    for (int k = 0; k < 5 && n; k++) { while (n && p[n - 1] != L'\\') n--; if (n) p[--n] = 0; }
    wcat(p, L"\\appmanifest_493840.acf", 600);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) { logf("Steam-Manifest nicht gefunden."); return; }
    std::string b(20000, 0); DWORD r = 0; ReadFile(h, &b[0], 19999, &r, 0); CloseHandle(h); b.resize(r);
    size_t i = b.find("\"language\""); if (i == std::string::npos) return;
    size_t a = b.find('"', i + 10); size_t e = a == std::string::npos ? a : b.find('"', a + 1);
    if (e == std::string::npos) return;
    std::string l = b.substr(a + 1, e - a - 1);
    g_langRaw = l == "german" ? LANG_DE : LANG_EN;
    // Das Spiel hat eine eigene Sprachwahl; die zuletzt erkannte Sprache ist deshalb verlaesslicher.
    if (S.lastGameLang >= 0) g_langRaw = S.lastGameLang;
    logf("Spielsprache laut Steam: %s, zuletzt im Spiel: %s", l.c_str(), S.lastGameLang < 0 ? "-" : lang_code(S.lastGameLang));
}
static void lang_tick() {
    static u64 next, since; static int pend = -1;
    u64 t = now_ms(); if (t < next) return; next = t + 500;
    auto l = mvci::read_game_language(C->mem, g_exeBase);
    if (!l) return;
    int v = *l == mvci::Language::German ? LANG_DE : LANG_EN;
    std::wstring tag(mvci::language_tag(*l));
    if (v != pend) { pend = v; since = t; return; }
    if (t - since < 1200) return;
    if (tag != g_langTag) { logf("Spielsprache: %s", u8s(tag).c_str()); g_langTag = tag; }
    if (v != S.lastGameLang) { S.lastGameLang = v; settings_save(); }
    if (v == g_langRaw) return;
    bool first = g_langRaw < 0; g_langRaw = v;
    if (!first && t - g_readyAt > 8000) {
        char b[96]; fmt(b, sizeof(b), "%s: %s", tr("Sprache des Spiels", "Game language"), v == LANG_DE ? "Deutsch" : "English");
        speak(b, true);
        if (speech_output_running() != 2 && speech_voice_count(v) == 0) speak(tr("Für diese Sprache gibt es keine Stimme.", "There is no voice for this language."), false);
    }
}

// ------------------------------------------------------------ Schnittstelle zum Kern
void game_init() {
    g_startAt = now_ms();
    lang_from_steam();
    if (g_langRaw < 0 && S.lastGameLang >= 0) g_langRaw = S.lastGameLang;
    WCHAR p[600]; wcopy(p, g_gameDir, 600); wcat(p, L"scripts\\MVCIAccess.asi", 600);
    if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) logf("WARNUNG: Echo Stone (scripts\\MVCIAccess.asi) ist ebenfalls installiert.");
    wcopy(p, g_gameDir, 600); wcat(p, L"ue4ss", 600);
    if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) logf("Hinweis: UE4SS ist installiert (vermutlich Infinite & Beyond).");
}

static void maybe_echo_warning() {
    static bool done; if (done) return; done = true;
    WCHAR p[600]; wcopy(p, g_gameDir, 600); wcat(p, L"scripts\\MVCIAccess.asi", 600);
    if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES)
        speak(tr("Achtung, der Mod Echo Stone ist ebenfalls installiert. Beide zusammen sprechen doppelt. Bitte Echo Stone entfernen.",
                 "Warning, the mod Echo Stone is installed as well. Both together speak twice. Please remove Echo Stone."), false);
}

static void read_screen_now();
void game_tick() {
    try_ready();
    if (!C) return;
    maybe_echo_warning();
    u64 t = now_ms();
    static u64 nextCap, pauseUntil; static int fails;
    if (t >= nextCap && t >= pauseUntil) {
        bool ok = run_guarded(capture, 0, "Auslese") && !g_capFailed;
        u64 e = now_ms();
        static u64 maxMs; if (e - t > maxMs && e - t > 15) { maxMs = e - t; logf("Auslese dauerte %llu ms.", maxMs); }
        nextCap = e + 33;
        if (ok) fails = 0;
        else if (++fails > 40) { fails = 0; pauseUntil = e + 3000; logf("Auslese pausiert 3 s (wiederholte Fehler)."); C->snap = mvci::Snapshot(); C->sels[0] = C->sels[1] = mvci::MenuSnapshot(); }
    }
    lang_tick();
    bool fg = foreground_is_ours();
    if (fg) {
        if (S.readTexts) {
            const auto* m = main_menu();
            key_tick();
            if (C->keyOpen) { g_ch[0].reset(); g_ch[1].reset(); }
            else announce(g_ch[0], *m);
            if (!C->keyOpen && C->sels[0].valid && C->sels[1].valid && menu_key(C->sels[0]) != menu_key(C->sels[1])) { const auto* o = m == &C->sels[0] ? &C->sels[1] : &C->sels[0]; announce(g_ch[1], *o); }
            else if (g_ch[1].have && t - g_ch[1].seenAt > 500) g_ch[1].reset();
        }
        announce_story();
        for (auto& x : mvci::guide_log) plog("menue", "Tastenhinweis roh: %s", u8s(x).c_str());
        mvci::guide_log.clear();
    desc_tick();
        if (S.readTexts) other_tick();
    }
    if (g_readReq && (g_hudShot >= g_readReq || t - g_readReq > 600)) { g_readReq = 0; read_screen_now(); }
    battle_tick();
    // Protokolle fuer die Entwicklung
    static std::wstring lastFlow; static u64 flowAt;
    if (t - flowAt > 300) { flowAt = t; auto f = flow_class(); if (f != lastFlow) { lastFlow = f; plog("menue", "Spielablauf: %s", u8s(f).c_str()); logf("Spielablauf: %s", u8s(f).c_str()); } }
    if (!C->keys.diagnostic.empty()) { plog("menue", "Tasten-Zuordnung, Zustand: %s", u8s(C->keys.diagnostic).c_str()); C->keys.diagnostic.clear(); }
    static std::wstring lastRej; if (C->sel.rejection() != lastRej) { lastRej = C->sel.rejection(); if (!lastRej.empty() && lastRej.find(L"no unique select root") == std::wstring::npos) plog("menue", "Auswahl nicht lesbar: %s", u8s(lastRej).c_str()); }
    if (S.verbose) {
        static bool d1, d2; static u64 fightAt;
        if (!d1 && t - g_readyAt > 40000) { d1 = true; dump_classes_async("titel_" MOD_VERSION); }
        if (battle_fighting()) { if (!fightAt) fightAt = t; if (!d2 && t - fightAt > 8000) { d2 = true; dump_classes_async("kampf_" MOD_VERSION); } }
    }
}
void game_on_shutdown() {}

static void read_screen_now() {
    std::wstring o; auto add = [&](const std::wstring& x) { if (x.empty()) return; if (!o.empty()) o += L". "; o += x; };
    const auto* m = main_menu();
    const auto* kf = C->keyOpen ? key_form(C->keys) : 0;
    if (kf) { add(key_all(*kf)); add(kf->help); }
    else if (m->valid) { add(menu_line(*m, 0, false)); add(m->help); }
    const auto& st = C->snap.story;
    for (int i = 0; i < 5; i++) if (st.captions[i].valid) add(st.captions[i].text);
    if (st.subtitle.valid) add(st.subtitle.text);
    if (st.enemies_remaining) add((mod_lang() == LANG_DE ? L"Verbleibende Gegner: " : L"Enemies remaining: ") + std::to_wstring(*st.enemies_remaining));
    if (st.time_seconds) add((mod_lang() == LANG_DE ? L"Zeit: " : L"Time: ") + std::to_wstring(*st.time_seconds));
    if (o.empty()) {
        g_scanPos = 0; int a[2] = {4000000, 100000};
        g_sliceDone = false; g_scanAll = true;
        if (run_guarded(slice_guarded, a, "Textsuche F2") && g_sliceDone) { if (g_found.size() > 40) g_found.resize(40); add(join(g_found)); }
        g_scanPos = 0; g_scanAll = false;
    }
    if (o.empty()) { speak(tr("Kein Text gefunden.", "No text found."), true); return; }
    speak_game(u8s(o).c_str(), true);
}
void game_read_screen() {
    if (!C) { speak(tr("Das Spiel ist noch nicht bereit.", "The game is not ready yet."), true); return; }
    g_readReq = now_ms();
}
void game_repeat_menu() {
    const auto* m = C ? main_menu() : 0;
    if (m && m->valid) speak_game(u8s(menu_line(*m, 0, false) + (m->help.empty() ? L"" : L". " + m->help)).c_str(), true);
    else speak(tr("Gerade kein Menü.", "No menu right now."), true);
}
void game_status() { battle_status(); }
void game_keyhelp() {
    const auto* m = C ? main_menu() : 0;
    if (!shift_down() && m && m->valid && !m->help.empty()) { speak_game(u8s(m->help).c_str(), true); return; }
    speak(tr("Strg: Sprache stoppen. F2: Bildschirm vorlesen. F3: Auswahl wiederholen. F4: Beschreibung und Tastenhinweise, Umschalt F4: diese Hilfe. F5: Kampfstatus. "
             "F7 und Umschalt F7: Tempo. F9: Wiederholen. F11: Mod-Menü. F12: Markierung. "
             "Controller: L3 Kampfstatus, R3 Wiederholen, Ansicht und R3 zusammen: Mod-Menü.",
             "Control: stop speech. F2: read screen. F3: repeat selection. F4: description and button hints, shift F4: this help. F5: fight status. "
             "F7 and shift F7: rate. F9: repeat. F11: mod menu. F12: marker. "
             "Controller: L3 fight status, R3 repeat, View and R3 together: mod menu."), true);
}
void game_mark(bool full) {
    play(SND_MARK, 0);
    static int n; n++;
    logf("==== Markierung %d%s ====", n, full ? " (vollstaendig)" : "");
    if (C) {
        Str s; s.init(); battle_mark(&s);
        logf("%s", s.c()); plog("kampf", "Markierung %d: %s", n, s.c()); s.free_();
        plog("menue", "==== Markierung %d ==== Ablauf %s", n, u8s(flow_class()).c_str());
        for (int i = 0; i < 3; i++) {
            const auto& m = i == 0 ? C->snap.menu : C->sels[i - 1];
            plog("menue", "Menue %d: gueltig %d, gesperrt %d, modal %d, Titel '%s', Eintrag '%s', Wert '%s', %d/%d, Hilfe '%s'", i, m.valid, m.blocked, m.modal,
                 u8s(m.screen).c_str(), u8s(m.label).c_str(), u8s(m.value).c_str(), m.position, m.count, u8s(m.help).c_str());
        }
        g_scanPos = 0; int a[2] = {4000000, 100000}; g_sliceDone = false; g_scanAll = true; g_keyDiag = true;
        if (run_guarded(slice_guarded, a, "Textsuche Marke")) plog("menue", "Alle sichtbaren Texte: %s", u8s(join(g_found)).c_str());
        g_scanPos = 0; g_scanAll = false;
        for (auto& w : C->ue.widgets()) if (C->ue.shown(w.address, visibility)) plog("menue", "Widget sichtbar: %s (%s)", u8s(C->ue.type(w.address)).c_str(), u8s(C->ue.name(w.address, true)).c_str());
        if (full) { char tag[32]; fmt(tag, sizeof(tag), "marke_%d", n); dump_classes_async(tag); }
    }
    plog_flush(); log_flush();
    char b[64]; fmt(b, sizeof(b), "%s %d", tr("Markierung", "Marker"), n);
    speak(b, true);
}
