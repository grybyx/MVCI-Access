// Kampf: Positionen und Energie aus der Kampfanzeige des Spiels (Aufbau nach Echo Stone, GPL-3.0),
// Peilton, Seitenwechsel, Figurenwechsel, K.O., Leisten, Infinity Storm, Status.
#include "cap.h"
#include <cmath>
#include <vector>

using mvci::Address;
static const uptr RVA_HUD = 0x3476150, RVA_HUD_VT = 0x28eec88, RVA_HUD_PTR = 0x34760f0, RVA_CINE = 0x33e219c;
enum { FLOW_READY = 3, FLOW_NOW = 4 };

struct Unit { bool ok; int slot, chara; float x, h; int hp, hpMax; bool vis; };
struct Team { Unit cur; Unit mem[3]; int slot; };
static int g_axis = 1;                 // -1: die Kampfkoordinate x laeuft auf dem Bildschirm nach links
static int axis() { return S.toneSide == 1 ? 1 : S.toneSide == 2 ? -1 : g_axis; }

static uptr hud() {
    uptr h = g_exeBase + RVA_HUD, v = 0, p = 0;
    if (!rd(&v, h, 8) || v != g_exeBase + RVA_HUD_VT) return 0;
    if (!rd(&p, g_exeBase + RVA_HUD_PTR, 8) || p != h) return 0;
    return h;
}
static int flow_now(uptr h) { return h ? rdb(h + 0x5bc) : -1; }
static void read_unit(uptr h, int team, int slot, Unit* u) {
    memset(u, 0, sizeof(*u));
    u->slot = slot; u->chara = -1;
    uptr r = h + (uptr)(team + 2 * slot) * 0xe8;
    u8 b[0xe8];
    if (!rd(b, r, sizeof(b))) return;
    if (*(i32*)(b + 0x10) != team || b[0x18] >= 47 || b[0x38] != 1 || b[0x43] != 0) return;
    u->chara = b[0x18];
    u->x = *(float*)(b + 0x44) * axis(); u->h = *(float*)(b + 0x4c);
    u->hp = *(i32*)(b + 0x80); u->hpMax = *(i32*)(b + 0x84);
    u->vis = !b[0x39] && !b[0x3c];
    if (!(u->x > -100000 && u->x < 100000) || !(u->h > -100000 && u->h < 100000)) return;
    if (u->hpMax <= 0 || u->hpMax > 10000000 || u->hp < 0 || u->hp > u->hpMax) return;
    u->ok = true;
}
static bool read_team(uptr h, int t, Team* o) {
    memset(o, 0, sizeof(*o));
    o->slot = (signed char)rdb(h + 0x584 + t * 4);
    for (int s = 0; s < 3; s++) read_unit(h, t, s, &o->mem[s]);
    if (o->slot < 0 || o->slot > 2) return false;
    o->cur = o->mem[o->slot];
    return o->cur.ok;
}
static float frac(const Unit& u) { return u.hpMax > 0 ? clampf((float)u.hp / u.hpMax, 0, 1) : 0; }
static int pct(const Unit& u) { int p = (int)(frac(u) * 100 + 0.5f); return u.hp > 0 && p == 0 ? 1 : p; }

static std::string chara_name(int id) {
    mvci::Unreal* u = cap_ue();
    if (!u || id < 0) return "";
    static std::string cache[48]; static u64 at[48];
    if (id < 47 && !cache[id].empty() && now_ms() - at[id] < 60000) return cache[id];
    Address gs = 0, data = 0, asset = 0; int num = 0;
    if (!cap_read(g_exeBase + RVA_GAMESETTING, &gs, 8) || !gs || !u->is_a(gs, L"GameSetting")) return "";
    cap_read(gs + 0x28, &data, 8); cap_read(gs + 0x30, &num, 4);
    if (!data || id >= num || num > 4096 || !cap_read(data + (Address)id * 8, &asset, 8) || !asset || !u->is_a(asset, L"DuckCharaAttrDataAsset")) return "";
    auto n = u->text_field(asset, L"CharaName");
    if (!n || n->empty() || n->rfind(L"msg_", 0) == 0) return "";
    if (id < 47) { cache[id] = u8s(*n); at[id] = now_ms(); }
    return u8s(*n);
}

// ------------------------------------------------------------ Online
static bool g_online; static u64 g_onlineAt;
bool battle_online() {
    if (!cap_ue()) return false;
    if (g_onlineAt && now_ms() - g_onlineAt < 1000) return g_online;
    g_onlineAt = now_ms();
    std::wstring f = flow_class();
    bool on = false;
    for (auto k : {L"Lobby", L"Online", L"Network", L"Rank", L"Casual", L"AutoMatch", L"Spectat", L"Rookie"})
        if (f.find(k) != std::wstring::npos) on = true;
    if (!on && g_bp[BP_ONLINE].ready) {
        std::vector<u8> fr;
        if (bp_call(g_bp[BP_ONLINE], {}, fr)) { const BpParam* p = bp_param(g_bp[BP_ONLINE], L"ReturnValue"); if (p && fr[p->off]) on = true; }
    }
    if (on != g_online) { g_online = on; logf("Online-Bereich: %s (Ablauf %s)", on ? "ja" : "nein", u8s(f).c_str()); }
    return on;
}

// ------------------------------------------------------------ Zustand
static int g_flow = -1;
static bool g_live, g_begun;            // Steuerung frei / Kampf hat begonnen
static u64 g_session;
static u64 g_beganAt, g_lastTone, g_cineUntil, g_sideAt;
static float g_startDist, g_groundY;
static int g_me = -1, g_score[2], g_side;
static float g_prevX[2]; static u64 g_prevXAt;
static bool g_lowSaid[2][3], g_weakSaid[3], g_dead[2][3], g_seen[2][3], g_resultSaid;
static int g_lastSlot[2] = {-1, -1};
static int g_bars = -1; static int g_inf = -1; static int g_storm[2] = {-1, -1};
static u64 g_wonAt; static int g_winTeam = -1;
static Team g_t[2]; static bool g_tok;

static int me() { return S.playerSide == 1 ? 0 : S.playerSide == 2 ? 1 : g_me >= 0 ? g_me : 0; }
bool battle_fighting() { return g_live; }
bool battle_active() { return g_flow >= 1 && g_flow <= FLOW_NOW; }

static void reset_match() {
    g_begun = false; g_resultSaid = false; g_startDist = 0; g_side = 0; g_winTeam = -1; g_wonAt = 0;
    memset(g_lowSaid, 0, sizeof(g_lowSaid)); memset(g_weakSaid, 0, sizeof(g_weakSaid));
    memset(g_dead, 0, sizeof(g_dead)); memset(g_seen, 0, sizeof(g_seen));
    g_lastSlot[0] = g_lastSlot[1] = -1; g_bars = g_inf = -1; g_storm[0] = g_storm[1] = -1;
    g_prevXAt = 0;
}

static bool g_axisKnown; static u64 g_axisTryAt;
static bool g_meCpu; static u64 g_cpuTryAt;
static void side_reset() { g_meCpu = false; g_cpuTryAt = 0; g_me = -1; g_score[0] = g_score[1] = 0; g_prevXAt = 0; }
// Wer wird vom Spiel selbst gesteuert? Genau ein CPU-Team: dann ist die andere Seite die eigene.
static void cpu_side() {
    if (S.playerSide != 0 || !g_bp[BP_TEAMCPU].ready) return;
    Address gs = 0; if (!cap_read(g_exeBase + RVA_GAMESETTING, &gs, 8) || !gs || !cap_ue()->is_a(gs, L"GameSetting")) return;
    int v[2] = {-1, -1};
    for (int i = 0; i < 2; i++) {
        std::vector<u8> fr; if (!bp_call(g_bp[BP_TEAMCPU], {{L"teamNo", i}}, fr, gs)) return;
        const BpParam* p = bp_param(g_bp[BP_TEAMCPU], L"ReturnValue"); if (!p) return;
        v[i] = fr[p->off] ? 1 : 0;
    }
    static int last = -1; int code = v[0] * 2 + v[1];
    if (code != last) { last = code; plog("kampf", "CPU-Teams laut Spiel: %d/%d", v[0], v[1]); }
    if (v[0] != v[1]) {
        int me = v[0] ? 1 : 0;
        if (!g_meCpu || g_me != me) { logf("Kampf: eigene Seite laut Spiel: Spieler %d.", me + 1); plog("kampf", "Eigene Seite laut Spiel: Spieler %d", me + 1); }
        if (g_me != me) g_side = 0;      // neue Blickrichtung ohne Seitenwechsel-Glocken
        g_me = me; g_meCpu = true;
    }
}
static void learn_side(Team* t) {
    if (S.playerSide != 0) return;
    if (!g_meCpu && now_ms() - g_cpuTryAt > 1000) { g_cpuTryAt = now_ms(); cpu_side(); }   // Spieldaten gehen vor
    if (g_me >= 0) return;
    if (!g_axisKnown && S.toneSide == 0 && now_ms() - g_beganAt < 4000) return;    // erst links und rechts klaeren
    u64 n = now_ms();
    if (n - g_prevXAt < 120) return;
    float lx = pad_raw_lx();
    int dir = lx > 0.6f ? 1 : lx < -0.6f ? -1 : 0;
    if (key_down(VK_LEFT)) dir = -1; else if (key_down(VK_RIGHT)) dir = 1;
    static int lastDir; static u64 dirAt;
    if (dir != lastDir) { lastDir = dir; dirAt = n; }
    if (g_prevXAt && n - dirAt > 250 && g_startDist > 0) {
        float th = g_startDist * 0.004f, mx = g_startDist * 0.5f;
        int mv[2];      // Bewegung zur Stickrichtung: 1 mit, -1 dagegen, 2 bei losgelassenem Stick, 0 keine
        for (int i = 0; i < 2; i++) {
            float dx = t[i].cur.x - g_prevX[i];
            if (dir) dx *= dir;
            mv[i] = fabsf_(dx) >= mx || fabsf_(dx) <= th ? 0 : !dir ? 2 : dx > 0 ? 1 : -1;
        }
        // Nur werten, wenn sich die Figuren verschieden verhalten: Beim Blocken kommt auch der Gegner in Stickrichtung.
        if (mv[0] != mv[1]) for (int i = 0; i < 2; i++) {
            if (mv[i] == 1 && mv[1 - i] != 0) g_score[i]++;
            else if (mv[i] == 1) g_score[i] += fabsf_(t[0].cur.x - t[1].cur.x) > g_startDist * 0.3f ? 1 : 0;
            else if (mv[i] == -1 || mv[i] == 2) g_score[i]--;
        }
        int lead = g_score[0] - g_score[1];
        if (lead >= 6 || lead <= -14) {        // Spieler 1 ist der Normalfall
            g_me = lead > 0 ? 0 : 1; g_side = 0;
            logf("Kampf: eigene Seite erkannt: Spieler %d (Punkte %d/%d).", g_me + 1, g_score[0], g_score[1]);
            plog("kampf", "Eigene Seite: Spieler %d (Punkte %d/%d)", g_me + 1, g_score[0], g_score[1]);
        }
    }
    g_prevX[0] = t[0].cur.x; g_prevX[1] = t[1].cur.x; g_prevXAt = n;
}

static void speak_result(int winner, bool byEnergy) {
    if (g_resultSaid || !S.roundInfo) return;
    g_resultSaid = true;
    plog("kampf", "Ergebnis: Sieger Team %d%s, ich Team %d", winner + 1, byEnergy ? " (nach Energie)" : "", me() + 1);
    if (winner < 0) { speak(tr("Unentschieden.", "Draw."), false); return; }
    bool won = winner == me();
    play(won ? SND_ROUND_WON : SND_ROUND_LOST, 0);
    speak(won ? tr("Gewonnen.", "You win.") : tr("Verloren.", "You lose."), false);
}
// ------------------------------------------------------------ Links und rechts auf dem Bildschirm
static bool bp_vec(int id, const std::vector<std::pair<std::wstring, long long>>& in, const wchar_t* out, float* v, Address obj = 0, std::vector<u8>* keep = 0) {
    std::vector<u8> fr;
    if (!bp_call(g_bp[id], in, fr, obj)) return false;
    const BpParam* p = bp_param(g_bp[id], out);
    if (!p || p->size < 12) return false;
    memcpy(v, &fr[p->off], 12);
    for (int i = 0; i < 3; i++) if (!(v[i] > -1e6f && v[i] < 1e6f)) return false;
    if (keep) *keep = fr;
    return true;
}
static Address player_controller() {
    mvci::Unreal* u = cap_ue();
    Address eng = 0, gi = 0;
    if (!cap_read(g_exeBase + 0x36bc348, &eng, 8) || !eng || !cap_read(eng + 0xc80, &gi, 8) || !gi) return 0;
    auto p = u->property(gi, L"LocalPlayers"); if (!p || p->stride != 8) return 0;
    auto a = u->array(gi, *p, 8); if (!a || a->count < 1) return 0;
    Address lp = 0; if (!cap_read(a->data, &lp, 8) || !lp) return 0;
    auto c = u->object_field(lp, L"PlayerController");
    return c ? *c : 0;
}
static bool to_screen(Address pc, const float* w, float* s) {
    std::vector<u8> raw(12), fr; memcpy(raw.data(), w, 12);
    if (!bp_call(g_bp[BP_PROJECT], {{L"bPlayerViewportRelative", 0}}, fr, pc, {{L"WorldLocation", raw}})) return false;
    const BpParam* r = bp_param(g_bp[BP_PROJECT], L"ReturnValue"); const BpParam* o = bp_param(g_bp[BP_PROJECT], L"ScreenLocation");
    if (!r || !o || o->size < 8 || !fr[r->off]) return false;
    memcpy(s, &fr[o->off], 8);
    return s[0] > -1e5f && s[0] < 1e5f;
}
// Vergleicht die Kampfkoordinate beider Figuren mit ihrer Lage auf dem Bildschirm.
static bool axis_tick(Team* t) {     // wahr: Richtung hat sich gerade geaendert
    static int vote, lines;
    u64 n = now_ms();
    if (n - g_axisTryAt < 250) return false;
    g_axisTryAt = n;
    float raw = (t[1].cur.x - t[0].cur.x) * axis();
    if (fabsf_(raw) < g_startDist * 0.15f || !g_bp[BP_POS].ready || !g_bp[BP_PROJECT].ready) return false;
    float w[2][3], s[2][2]; int right[2] = {-1, -1};
    Address pc = player_controller(); if (!pc) return false;
    for (int i = 0; i < 2; i++) {
        std::vector<u8> fr;
        if (!bp_vec(BP_POS, {{L"teamNo", i}, {L"memberId", t[i].slot}}, L"outPos", w[i], 0, &fr)) return false;
        if (const BpParam* p = bp_param(g_bp[BP_POS], L"flgRight")) right[i] = fr[p->off] ? 1 : 0;
        if (!to_screen(pc, w[i], s[i])) { if (lines < 6) { lines++; plog("kampf", "Bildschirmlage: P%d nicht umrechenbar (%.1f/%.1f/%.1f)", i + 1, (double)w[i][0], (double)w[i][1], (double)w[i][2]); } return false; }
    }
    float d = s[1][0] - s[0][0];
    if (fabsf_(d) < 20) return false;
    int v = (d > 0) == (raw > 0) ? 1 : -1;
    vote = clampi(vote + v, -6, 6);
    if (lines < 12) {
        lines++;
        plog("kampf", "Bildschirmlage: P1 x %.1f Welt %.1f/%.1f/%.1f Bild %.0f rechts %d; P2 x %.1f Welt %.1f/%.1f/%.1f Bild %.0f rechts %d -> %d", (double)(t[0].cur.x * axis()), (double)w[0][0], (double)w[0][1], (double)w[0][2], (double)s[0][0], right[0],
             (double)(t[1].cur.x * axis()), (double)w[1][0], (double)w[1][1], (double)w[1][2], (double)s[1][0], right[1], v);
    }
    if (iabs(vote) < 2) return false;
    int a = vote > 0 ? 1 : -1;
    if (!g_axisKnown || a != g_axis) {
        g_axisKnown = true;
        logf("Kampf: Richtung auf dem Bildschirm: %s.", a > 0 ? "wie gemessen" : "vertauscht");
        plog("kampf", "Richtung auf dem Bildschirm: %s", a > 0 ? "wie gemessen" : "vertauscht");
        if (a != g_axis) { g_axis = a; if (S.toneSide == 0) { side_reset(); g_side = 0; cpu_side(); return true; } }
    }
    return false;
}

// ------------------------------------------------------------ Haltung des Gegners (Kopfhoehe)
static std::wstring fname_at(const u8* p) { UHead h{}; memcpy(&h.name, p, 8); auto u = cap_ue(); return u ? u->name((Address)&h) : L""; }
static struct Stance {
    int team = -1, slot = -1, chara = -1; mvci::ObjectRef actor, mesh; long long bone = 0; bool waist = false; u64 findAt = 0, at = 0; int fails = 0;
    float h = 0; bool low = false; u64 lowAt = 0;
    float pv = 0; u64 pAt = 0;
} g_st;
static float g_standH[2][3]; static int g_standC[2][3];
static void stance_reset() { memset(g_standH, 0, sizeof(g_standH)); memset(g_standC, 0xff, sizeof(g_standC)); g_st.low = false; g_st.lowAt = 0; g_st.pAt = 0; }
static long long head_bone(Address mesh, const char* who) {
    std::vector<u8> fr; if (!bp_call(g_bp[BP_NUMBONES], {}, fr, mesh)) return 0;
    const BpParam* p = bp_param(g_bp[BP_NUMBONES], L"ReturnValue"); if (!p) return 0;
    int num = 0; memcpy(&num, &fr[p->off], 4); if (num <= 0 || num > 2000) return 0;
    const BpParam* q = bp_param(g_bp[BP_BONENAME], L"ReturnValue"); if (!q || q->size != 8) return 0;
    long long best = 0; int rank = 0; std::wstring bestName; std::string all;
    for (int i = 0; i < num; i++) {
        if (!bp_call(g_bp[BP_BONENAME], {{L"BoneIndex", i}}, fr, mesh)) return 0;
        std::wstring nm = fname_at(&fr[q->off]), l = nm;
        for (auto& c : l) if (c >= L'A' && c <= L'Z') c += 32;
        if (all.size() < 3500) all += " " + u8s(nm);
        bool bad = false;
        for (auto x : {L"end", L"nub", L"top", L"eye", L"jaw", L"ik", L"hair", L"dummy", L"look"}) if (l.find(x) != std::wstring::npos) bad = true;
        int r = 0; size_t k = l.find(L"head");
        if (k != std::wstring::npos) r = l == L"head" ? 6 : l.size() - k == 4 ? 5 : 3;
        else if (l.size() >= 4 && l.compare(l.size() - 4, 4, L"neck") == 0) r = 1;
        if (bad && r > 2) r = 2;
        if (r > rank) { rank = r; bestName = nm; memcpy(&best, &fr[q->off], 8); }
    }
    static int lines; if (lines < 4) { lines++; plog("kampf", "Knochen von %s (%d):%s", who, num, all.c_str()); }
    plog("kampf", "Kopf von %s: %s", who, rank ? u8s(bestName).c_str() : "nicht gefunden");
    return best;
}
static void stance_find(int team, int slot, int chara) {
    u64 n = now_ms(); mvci::Unreal* u = cap_ue();
    bool same = g_st.team == team && g_st.slot == slot && g_st.chara == chara;
    if (same && u->alive(g_st.actor) && u->alive(g_st.mesh)) return;
    if (same && n - g_st.findAt < (g_st.fails > 5 ? 5000u : 500u)) return;
    int f = same ? g_st.fails + 1 : 0;
    g_st = Stance(); g_st.team = team; g_st.slot = slot; g_st.chara = chara; g_st.findAt = n; g_st.fails = f;
    if (!g_bp[BP_NUMBONES].ready || !g_bp[BP_BONENAME].ready || !g_bp[BP_SOCKET].ready || !g_bp[BP_COMPLOC].ready) return;
    int id = team + 2 * slot;
    { std::vector<u8> fr; if (bp_call(g_bp[BP_PLID], {{L"teamNo", team}, {L"memberId", slot}}, fr)) if (const BpParam* p = bp_param(g_bp[BP_PLID], L"ReturnValue")) memcpy(&id, &fr[p->off], 4); }
    std::string seen;
    for (auto& o : u->instances(L"DuckCharaMotion")) {
        if (!u->alive(o) || u->is_a(o.address, L"ProjectileDoublePlayer")) continue;
        auto pl = u->integer(o.address, L"plID"), ch = u->integer(o.address, L"charaID");
        auto hid = u->boolean(o.address, L"bHidden");
        if (seen.size() < 900) seen += " " + u8s(u->type(o.address)) + " plID " + std::to_string(pl ? *pl : -99) + " charaID " + std::to_string(ch ? *ch : -99) + (hid && *hid ? " versteckt;" : ";");
        if (g_st.mesh.address || !pl || *pl != id || (hid && *hid)) continue;
        auto m = u->object_field(o.address, L"SkeletalMeshComponent");
        auto r = m && *m ? u->object(*m) : std::nullopt;
        if (!r) continue;
        g_st.actor = o; g_st.mesh = *r;
    }
    static int lines; if (lines < 10) { lines++; plog("kampf", "Haltung: suche Team %d Platz %d Figur %d (plID %d):%s", team + 1, slot, chara, id, seen.c_str()); }
    if (g_st.mesh.address) g_st.bone = head_bone(g_st.mesh.address, chara_name(chara).c_str());
}
// Gegner geduckt? Standhoehe = hoechste Kopfhoehe, die am Boden 0,35 s ruhig gehalten wurde.
static bool stance_tick(int team, Team& t, bool ground) {
    if (!S.oppLow) return false;
    u64 n = now_ms();
    if (n - g_st.at < 33) return g_st.low;
    int s = t.slot;
    stance_find(team, s, t.cur.chara);
    g_st.at = n;
    if (g_standC[team][s] != t.cur.chara) { g_standC[team][s] = t.cur.chara; g_standH[team][s] = 0; }
    float h = 0; bool ok = false;
    if (g_st.mesh.address && g_st.bone) {
        float a[3], b[3];
        ok = bp_vec(BP_SOCKET, {{L"InSocketName", g_st.bone}}, L"ReturnValue", a, g_st.mesh.address) && bp_vec(BP_COMPLOC, {}, L"ReturnValue", b, g_st.mesh.address);
        if (ok) h = a[2] - b[2];
    }
    g_st.waist = false;
    if (!ok && !(g_st.mesh.address && g_st.bone)) {      // Ausweg: Huefte ueber den Fuessen
        g_st.waist = true;
        float a[3], b[3];
        ok = bp_vec(BP_WAIST, {{L"teamNo", team}, {L"memberId", s}}, L"outPos", a) && bp_vec(BP_POS, {{L"teamNo", team}, {L"memberId", s}}, L"outPos", b);
        if (ok) h = a[2] - b[2];
    }
    if (!ok || h < 1) { g_st.low = false; g_st.h = 0; return false; }
    g_st.h = h;
    if (!ground) { g_st.low = false; g_st.lowAt = 0; g_st.pAt = 0; return false; }
    float& stand = g_standH[team][s];
    if (!g_st.pAt || fabsf_(h - g_st.pv) > 0.08f * (stand > h ? stand : h)) { g_st.pv = h; g_st.pAt = n; }
    else if (n - g_st.pAt >= 350 && h > stand) stand = h;
    if (stand <= 0) return g_st.low = false;
    float r = h / stand;
    if (!g_st.low) {
        // Kopf: geduckt 42-74 %. Huefte (gemessen): stehend um 100, geduckt 34-56, liegend unter 20.
        float lo = g_st.waist ? 0.24f : 0.42f;
        if (r < 0.74f && r > lo) { if (!g_st.lowAt) g_st.lowAt = n; if (n - g_st.lowAt >= 60) { g_st.low = true; plog("kampf", "Gegner duckt sich (Höhe %.1f, Stand %.1f)", (double)h, (double)stand); } }
        else g_st.lowAt = 0;
    } else if (r > 0.82f || r < (g_st.waist ? 0.22f : 0.40f)) { g_st.low = false; g_st.lowAt = 0; plog("kampf", "Gegner steht (Höhe %.1f, Stand %.1f)", (double)h, (double)stand); }
    return g_st.low;
}

static std::string bp_int(int id, const std::vector<std::pair<std::wstring, long long>>& in = {}, const wchar_t* out = L"ReturnValue") {
    std::vector<u8> fr;
    if (!bp_call(g_bp[id], in, fr)) return "-";
    const BpParam* p = bp_param(g_bp[id], out);
    if (!p) return "?";
    if (p->kind == L"FloatProperty") return std::to_string(*(float*)&fr[p->off]);
    long long v = 0; memcpy(&v, &fr[p->off], p->size < 8 ? p->size : 8);
    if (p->size == 4) v = (int)v;
    return std::to_string(v);
}
static void hexdump(uptr h) {
    for (int t = 0; t < 2; t++) for (int s = 0; s < 3; s++) {
        u8 b[0xe8]; if (!rd(b, h + (uptr)(t + 2 * s) * 0xe8, sizeof(b))) continue;
        Str o; o.init(); o.addf("Satz Team %d Platz %d:", t + 1, s);
        for (int i = 0; i < 0xe8; i += 4) o.addf("%s%08x", i % 16 ? " " : " | ", *(u32*)(b + i));
        plog_raw("kampf", o.c()); o.free_();
    }
}

void battle_tick() {
    uptr h = cap_ue() ? hud() : 0;
    int fl = flow_now(h);
    const mvci::CombatSnapshot& c = cap_combat();
    u64 n = now_ms();
    Team t[2];
    bool ok = h && fl >= 1 && read_team(h, 0, &t[0]);
    if (ok) ok = read_team(h, 1, &t[1]);
    if (ok) { memcpy(g_t, t, sizeof(t)); }
    g_tok = ok;

    if (fl != g_flow) {
        int from = g_flow; g_flow = fl;
        plog("kampf", "Ablauf %d -> %d (%s), Sitzung %llu", from, fl, u8s(flow_class()).c_str(), (u64)c.session);
        if (fl >= 0 && fl < FLOW_READY) {
            reset_match();
            if (fl <= 1) side_reset();
            stance_reset();
        }
        if (fl > FLOW_NOW && g_begun) {
            plog("kampf", "Kampfende: Siegerteam %s, Art Team 1 %s/%s, Team 2 %s/%s", bp_int(BP_WINTEAM).c_str(),
                 bp_int(BP_FINISH, {{L"TeamID", 0}, {L"WinCount", 0}}).c_str(), bp_int(BP_FINISH, {{L"TeamID", 0}, {L"WinCount", 1}}).c_str(),
                 bp_int(BP_FINISH, {{L"TeamID", 1}, {L"WinCount", 0}}).c_str(), bp_int(BP_FINISH, {{L"TeamID", 1}, {L"WinCount", 1}}).c_str());
            if (!g_resultSaid) {
                if (g_winTeam >= 0) speak_result(g_winTeam, false);
                else if (fl == 5) {
                    // Zeit abgelaufen: Wer mehr Energie hat, gewinnt
                    float e[2] = {0, 0};
                    for (int i = 0; i < 2; i++) for (int s = 0; s < 3; s++) if (g_t[i].mem[s].ok) e[i] += frac(g_t[i].mem[s]);
                    if (fabsf_(e[0] - e[1]) < 0.001f) speak_result(-1, true); else speak_result(e[0] > e[1] ? 0 : 1, true);
                }
            }
        }
        if (fl == FLOW_READY && h) hexdump(h);
    }
    if (c.valid && c.session != g_session) {
        g_session = c.session;
        if (g_begun && fl <= FLOW_NOW) { plog("kampf", "Neue Runde (Sitzung %llu)", (u64)c.session); reset_match(); }
    }
    bool fresh = n - cap_time() < 400;
    bool live = ok && fl == FLOW_NOW && fresh && c.valid && c.playable && !cap_menu_open();
    g_live = live;
    if (!live) return;
    if (rdd(g_exeBase + RVA_CINE) != 0 || c.cinematic) g_cineUntil = n + 400;
    bool cine = n < g_cineUntil;

    int m = me(), o = 1 - m;
    if (!g_begun) {
        g_begun = true; g_beganAt = n;
        if (g_me < 0) cpu_side();
        m = me(); o = 1 - m;
        float d = fabsf_(t[0].cur.x - t[1].cur.x);
        g_startDist = d > 1 ? d : 100;
        g_groundY = t[0].cur.h < t[1].cur.h ? t[0].cur.h : t[1].cur.h;
        g_side = t[o].cur.x >= t[m].cur.x ? 1 : -1;
        if (S.fightStartTone) play(SND_FIGHT, 0);
        plog("kampf", "Kampf beginnt: P1 %s x %.1f h %.1f LP %d/%d; P2 %s x %.1f h %.1f LP %d/%d; Abstand %.1f",
             chara_name(t[0].cur.chara).c_str(), (double)t[0].cur.x, (double)t[0].cur.h, t[0].cur.hp, t[0].cur.hpMax,
             chara_name(t[1].cur.chara).c_str(), (double)t[1].cur.x, (double)t[1].cur.h, t[1].cur.hp, t[1].cur.hpMax, (double)g_startDist);
        hexdump(h);
    }
    if (axis_tick(t)) return;
    learn_side(t);
    m = me(); o = 1 - m;

    // K.O. je Figur
    for (int i = 0; i < 2; i++) {
        bool any = false, alive = false;
        for (int s = 0; s < 3; s++) {
            Unit& u = t[i].mem[s];
            if (u.ok && u.hp > 0) { g_seen[i][s] = true; g_dead[i][s] = false; }
            if (u.ok && u.hp == 0 && g_seen[i][s] && !g_dead[i][s]) {
                g_dead[i][s] = true;
                plog("kampf", "K.O.: Team %d Platz %d", i + 1, s);
                if (S.roundInfo) {
                    play(SND_KO, i == m ? (float)-g_side : (float)g_side);
                    std::string nm = chara_name(u.chara);
                    Str x; x.init();
                    x.add(i == m ? tr("Dein Kämpfer", "Your fighter") : tr("Gegner", "Opponent"));
                    if (!nm.empty()) x.addf(" %s", nm.c_str());
                    x.add(" K.O.");
                    speak(x.c(), false); x.free_();
                }
            }
            if (g_seen[i][s]) { any = true; if (!g_dead[i][s]) alive = true; }
        }
        if (any && !alive && g_winTeam < 0) { g_winTeam = 1 - i; g_wonAt = n; }
    }
    if (g_winTeam >= 0 && !g_resultSaid && n - g_wonAt > 1200) speak_result(g_winTeam, false);

    // Figurenwechsel
    for (int i = 0; i < 2; i++) {
        if (t[i].slot != g_lastSlot[i]) {
            bool first = g_lastSlot[i] < 0;
            g_lastSlot[i] = t[i].slot;
            if (!first) {
                std::string nm = chara_name(t[i].cur.chara);
                plog("kampf", "Wechsel: Team %d jetzt Platz %d (%s)", i + 1, t[i].slot, nm.c_str());
                if (!nm.empty() && ((i == o && S.tagInfo >= 1) || (i == m && S.tagInfo == 2))) {
                    Str x; x.init();
                    if (i == o) x.addf(tr("Gegner: %s", "Opponent: %s"), nm.c_str()); else x.add(nm.c_str());
                    speak(x.c(), false); x.free_();
                }
                g_prevXAt = 0;
            }
        }
    }
    Unit& mine = t[m].cur; Unit& opp = t[o].cur;
    if (opp.h < g_groundY) g_groundY = opp.h;
    if (mine.h < g_groundY) g_groundY = mine.h;
    float dx = opp.x - mine.x, dist = fabsf_(dx);

    // Protokoll fuer die Feinabstimmung
    static u64 lastRaw;
    if (S.verbose && n - lastRaw > 500) {
        lastRaw = n;
        std::string w = "";
        if (g_bp[BP_WAIST].ready && !g_bp[BP_WAIST].refused) {
            for (int i = 0; i < 2; i++) {
                std::vector<u8> fr;
                if (bp_call(g_bp[BP_WAIST], {{L"teamNo", i}, {L"memberId", t[i].slot}}, fr)) {
                    const BpParam* p = bp_param(g_bp[BP_WAIST], L"outPos");
                    if (p && p->size >= 12) { float* v = (float*)&fr[p->off]; char b[96]; fmt(b, sizeof(b), " Huefte%d %.1f/%.1f/%.1f", i + 1, (double)v[0], (double)v[1], (double)v[2]); w += b; }
                }
            }
        }
        plog("kampf", "P1 x %.1f h %.1f LP %d; P2 x %.1f h %.1f LP %d; Film %d; ich P%d, Richtung %d, Kopf %.1f von %.1f%s%s", (double)t[0].cur.x, (double)t[0].cur.h, t[0].cur.hp, (double)t[1].cur.x, (double)t[1].cur.h, t[1].cur.hp, cine ? 1 : 0, m + 1, axis(), (double)g_st.h, (double)g_standH[o][t[o].slot], g_st.low ? " geduckt" : "", w.c_str());
    }

    if (!cine && mine.vis && opp.vis) {
        float hy = g_startDist * 0.08f; if (hy < 15) hy = 15;
        int side = dx > hy ? 1 : dx < -hy ? -1 : g_side;
        if (g_side == 0) side = dx >= 0 ? 1 : -1;
        static int pend; static u64 pendAt;
        if (side != g_side && g_side != 0) {
            if (pend != side) { pend = side; pendAt = n; }
            if (n - pendAt < 150 || n - g_sideAt < 400) side = g_side;
        } else pend = 0;
        if (side != g_side && g_side != 0 && n - g_beganAt > 500 && !cine) {
            g_sideAt = n;
            if (S.sideSwitch >= 1) play(SND_SIDE_BELL, (float)side);
            if (S.sideSwitch == 2) speak(side > 0 ? tr("Gegner rechts", "Opponent right") : tr("Gegner links", "Opponent left"), true);
            plog("kampf", "Seitenwechsel: Gegner %s (dx %.1f)", side > 0 ? "rechts" : "links", (double)dx);
        }
        g_side = side;
        bool air = opp.h - g_groundY > g_startDist * 0.12f;
        bool low = stance_tick(o, t[o], !air);
        if (S.oppTone && !speech_busy()) {
            float rel = g_startDist > 0 ? dist / g_startDist : 1;
            int interval = (int)(60 + 300 * clampf(rel, 0, 2.5f));
            if (n - g_lastTone >= (u64)interval) {
                g_lastTone = n;
                float mag = clampf(rel * 2.0f, 0.45f, 1.0f);
                float k = 0.65f + 1.05f * frac(opp);
                play_ex(air ? SND_OPP_AIR : low ? SND_OPP_LOW : SND_OPP, g_side >= 0 ? mag : -mag, k, S.oppToneVol / 100.0f);
            }
        }
    }

    // Energie
    if (S.lowHealth && !g_lowSaid[m][t[m].slot] && mine.hp > 0 && frac(mine) < 0.25f) {
        g_lowSaid[m][t[m].slot] = true; play(SND_LOW_HEALTH, 0); speak(tr("Wenig Energie", "Low health"), false);
    }
    if (frac(mine) > 0.35f) g_lowSaid[m][t[m].slot] = false;
    if (S.oppWeak && !g_weakSaid[t[o].slot] && opp.hp > 0 && frac(opp) < 0.25f) {
        g_weakSaid[t[o].slot] = true; play(SND_OPP_WEAK, g_side >= 0 ? 0.8f : -0.8f); speak(tr("Gegner geschwächt", "Opponent weak"), false);
    }

    // Leisten und Infinity Storm (nur, was die Anzeige gerade zeigt)
    const auto& f = c.fighters[m];
    if (f.hyper_bars) {
        int b = (int)std::floor(*f.hyper_bars + 0.0001);
        if (g_bars >= 0 && b > g_bars && S.meterInfo) {
            play(SND_METER, 0);
            Str x; x.init();
            if (b >= 4) x.add(tr("Hyper Combo voll", "Hyper combo full")); else x.addf(tr("Hyper Combo %d", "Hyper combo %d"), b);
            speak(x.c(), false); x.free_();
        }
        g_bars = b;
    }
    if (f.infinity_ready) {
        int r = *f.infinity_ready ? 1 : 0;
        if (g_inf == 0 && r == 1 && S.infinityInfo) { play(SND_INF_READY, 0); speak(tr("Infinity Storm bereit", "Infinity Storm ready"), false); }
        g_inf = r;
    }
    for (int i = 0; i < 2; i++) if (c.fighters[i].storm_active) {
        int a = *c.fighters[i].storm_active ? 1 : 0;
        if (g_storm[i] >= 0 && a != g_storm[i] && S.infinityInfo) {
            if (a && i == m) { play(SND_STORM, 0); speak(tr("Infinity Storm läuft", "Infinity Storm active"), false); }
            else if (a) { play(SND_STORM_OPP, dx >= 0 ? 0.9f : -0.9f); speak(tr("Gegner: Infinity Storm", "Opponent Infinity Storm"), false); }
            else if (i == m) speak(tr("Infinity Storm vorbei", "Infinity Storm over"), false);
            else speak(tr("Infinity Storm des Gegners vorbei", "Opponent's Infinity Storm over"), false);
        }
        g_storm[i] = a;
    }
}

static void add_team(Str* s, Team& t, const char* head) {
    std::string nm = chara_name(t.cur.chara);
    s->add(head);
    if (!nm.empty()) s->addf(", %s", nm.c_str());
    s->addf(tr(": %d Prozent", ": %d percent"), pct(t.cur));
    for (int i = 0; i < 3; i++) if (i != t.slot && t.mem[i].ok) {
        std::string p = chara_name(t.mem[i].chara);
        if (t.mem[i].hp <= 0) s->addf(tr(", %s K.O.", ", %s K.O."), p.empty() ? "Partner" : p.c_str());
        else s->addf(tr(", %s %d Prozent", ", %s %d percent"), p.empty() ? "Partner" : p.c_str(), pct(t.mem[i]));
    }
}
void battle_status() {
    uptr h = cap_ue() ? hud() : 0; int fl = flow_now(h);
    Team t[2];
    if (!h || fl < FLOW_READY || !read_team(h, 0, &t[0]) || !read_team(h, 1, &t[1])) { speak(tr("Gerade kein Kampf.", "No fight right now."), true); return; }
    int m = me(), o = 1 - m;
    const mvci::CombatSnapshot& c = cap_combat();
    Str s; s.init();
    add_team(&s, t[m], tr("Du", "You"));
    const auto& f = c.fighters[m];
    if (f.hyper_bars) s.addf(tr(". Hyper Combo %d von 4", ". Hyper combo %d of 4"), (int)std::floor(*f.hyper_bars + 0.0001));
    if (f.infinity_fraction) {
        s.addf(tr(", Infinity %d Prozent", ", infinity %d percent"), (int)(*f.infinity_fraction * 100 + 0.5));
        if (f.storm_active && *f.storm_active) s.add(tr(", Storm läuft", ", storm active"));
        else if (f.infinity_ready && *f.infinity_ready) s.add(tr(", Storm bereit", ", storm ready"));
    }
    s.add(". ");
    add_team(&s, t[o], tr("Gegner", "Opponent"));
    float dx = t[o].cur.x - t[m].cur.x, rel = g_startDist > 0 ? fabsf_(dx) / g_startDist : 1;
    s.addf(", %s, %s", dx >= 0 ? tr("rechts", "right") : tr("links", "left"), rel < 0.4f ? tr("nah", "close") : rel < 1.1f ? tr("mittlere Entfernung", "medium distance") : tr("weit weg", "far away"));
    if (t[o].cur.h - g_groundY > g_startDist * 0.12f) s.add(tr(", in der Luft", ", in the air")); else if (g_live && g_st.low && g_st.team == o) s.add(tr(", duckt sich", ", crouching"));
    if (S.playerSide == 0 && g_me < 0) s.add(tr(". Deine Seite ist noch nicht erkannt", ". Your side is not detected yet"));
    s.add(".");
    speak(s.c(), true);
    plog("kampf", "Status: %s (Zeit %s)", s.c(), bp_int(BP_TIMER).c_str());
    s.free_();
}
void battle_mark(Str* o) {
    uptr h = cap_ue() ? hud() : 0;
    const mvci::CombatSnapshot& c = cap_combat();
    o->addf("Kampf: Ablauf %d (%s), laeuft %d, ich P%d (Punkte %d/%d), gueltig %d, spielbar %d, Film %d, Sitzung %llu, Start %.1f, Boden %.1f",
            flow_now(h), u8s(flow_class()).c_str(), g_live, me() + 1, g_score[0], g_score[1], c.valid, c.playable, c.cinematic, (u64)c.session, (double)g_startDist, (double)g_groundY);
    if (h) {
        hexdump(h);
        for (int i = 0; i < 2; i++) {
            Team t; bool ok = read_team(h, i, &t);
            o->addf("; P%d %s Platz %d Figur %d x %.1f h %.1f LP %d/%d", i + 1, ok ? "ok" : "unlesbar", t.slot, t.cur.chara, (double)t.cur.x, (double)t.cur.h, t.cur.hp, t.cur.hpMax);
        }
        u8 b[0x100]; if (rd(b, h + 0x500, 0x100)) { Str x; x.init(); x.add("HUD +500:"); for (int i = 0; i < 0x100; i += 4) x.addf(" %08x", *(u32*)(b + i)); plog_raw("kampf", x.c()); x.free_(); }
    }
}
