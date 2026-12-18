// ProcessEvent-Hook (Hinweise fuer die Objektsuche, Ereignisprotokoll), Klassenliste, Blueprint-Funktionen.
#include "cap.h"
#include <atomic>
#include <set>

using mvci::Address;
ProcessEvent_t g_origPE;
Address g_textBlockClass;
BpFn g_bp[BP_COUNT] = {
    {L"UIFightBPLib", L"GetWinTeamNo"}, {L"UIFightBPLib", L"GetFinishType"}, {L"UIFightBPLib", L"GetTimer"},
    {L"UIFightBPLib", L"GetPlayerWaistPosFight"}, {L"OSSDuckUtil", L"IsOnlineBattleNow"},
    {L"UIFightBPLib", L"GetPlayerPosFight"}, {L"UIFightBPLib", L"GetPlayerIdFight"}, {L"GameSetting", L"GetSelectChara_TeamCPU"},
    {L"PlayerController", L"ProjectWorldLocationToScreen"}, {L"SkinnedMeshComponent", L"GetNumBones"}, {L"SkinnedMeshComponent", L"GetBoneName"},
    {L"SceneComponent", L"GetSocketLocation"}, {L"SceneComponent", L"K2_GetComponentLocation"},
};

// ------------------------------------------------------------ Ereignisprotokoll
struct EvSlot { void* fn; u16 n; };
static EvSlot g_ev[16384];
static int g_evLines;
static void ev_log(void* obj, void* fn) {
    u32 h = (u32)(((uptr)fn >> 4) * 2654435761u) >> 18;
    for (int k = 0; k < 24; k++) {
        EvSlot& e = g_ev[(h + k) & 16383];
        if (e.fn && e.fn != fn) continue;
        if (!e.fn) { e.fn = fn; e.n = 0; }
        if (e.n >= 2 || g_evLines > 40000) return;
        e.n++; g_evLines++;
        mvci::Unreal* u = cap_ue();
        if (!u) return;
        std::string a = u8s(u->type((Address)obj)), b = u8s(u->name((Address)fn)), c = u8s(u->name((Address)obj, true));
        plog("ereignisse", "%s.%s  (%s)", a.c_str(), b.c_str(), c.c_str());
        return;
    }
}
static int g_depth;
static void __fastcall hk_ProcessEvent(void* obj, void* fn, void* parms) {
    bool mine = g_mainThread && GetCurrentThreadId() == g_mainThread && !g_shutdown;
    g_origPE(obj, fn, parms);
    if (!mine || g_shutdown) return;
    mvci::Unreal* u = cap_ue();
    if (!u) return;
    u->observe_event((Address)obj);
    if (S.verbose) ev_log(obj, fn);
}
void events_hook() {
    if (!core_hook((void*)(g_exeBase + RVA_PE), (void*)hk_ProcessEvent, (void**)&g_origPE, "ProcessEvent")) g_origPE = 0;
    if (!g_origPE) g_origPE = (ProcessEvent_t)(g_exeBase + RVA_PE);
}

// ------------------------------------------------------------ Aufzaehlen (eigene Instanz, fuer Hintergrundthreads)
struct Walker {
    mvci::Memory mem; mvci::Unreal ue;
    Walker() : ue(mem, g_exeBase) { mem.reader = cap_read; }
    template <class F> void each(F fn) {
        Reg r{};
        if (!cap_read(g_exeBase + RVA_OBJECTS + 0x10, &r, sizeof(r)) || r.count < 0 || r.count > 4000000) return;
        for (int i = 0; i < r.count && !g_shutdown; i++) {
            RItem it{}; UHead h{};
            if (!cap_read(r.data + (Address)i * 24, &it, sizeof(it)) || !it.object || (it.flags & 0x30000000)) continue;
            if (!cap_read(it.object, &h, sizeof(h)) || h.index != i) continue;
            if (!fn(it.object, h)) return;
        }
    }
    std::wstring clsname(Address cls) { return ue.name(cls); }
    std::wstring package(Address a) {
        std::wstring last;
        for (int k = 0; a && k < 12; k++) { UHead h{}; if (!cap_read(a, &h, sizeof(h))) break; last = ue.name(a); a = h.outer; }
        return last;
    }
    void params(Address func, std::vector<BpParam>& out) {
        Address c = 0; cap_read(func + 0x38, &c, 8);
        for (int k = 0; c && k < 64; k++) {
            BpParam p; u64 fl = 0; int off = 0, size = 0;
            cap_read(c + 0x38, &fl, 8); cap_read(c + 0x50, &off, 4); cap_read(c + 0x34, &size, 4);
            p.name = ue.name(c); p.kind = ue.type(c); p.off = off; p.size = size; p.flags = fl;
            if (fl & 0x80) out.push_back(p);
            Address n = 0; if (!cap_read(c + 0x28, &n, 8)) break; c = n;
        }
    }
};

// ------------------------------------------------------------ Suche im Hintergrund
static DWORD WINAPI lookup_thread(void*) {
    try {
        Walker w;
        Address cls[BP_COUNT] = {0};
        w.each([&](Address a, const UHead& h) {
            std::wstring n = w.ue.name(a);
            if (n == L"TextBlock" && w.clsname(h.cls) == L"Class") g_textBlockClass = a;
            for (int i = 0; i < BP_COUNT; i++) {
                if (n == g_bp[i].cls && w.clsname(h.cls) == L"Class") cls[i] = a;
                else if (n.size() > 9 && n.compare(0, 9, L"Default__") == 0 && n.compare(9, std::wstring::npos, g_bp[i].cls) == 0) g_bp[i].cdo = a;
            }
            return true;
        });
        for (int i = 0; i < BP_COUNT; i++) {
            BpFn& f = g_bp[i];
            Address c = 0; if (cls[i]) cap_read(cls[i] + 0x38, &c, 8);
            for (int k = 0; c && k < 2000; k++) {
                if (w.ue.name_is(c, f.fn)) { f.func = c; break; }
                Address n = 0; if (!cap_read(c + 0x28, &n, 8)) break; c = n;
            }
            if (f.func && f.cdo) {
                int sz = 0; cap_read(f.func + 0x40, &sz, 4);
                w.params(f.func, f.params);
                f.size = sz > 0 && sz < 4096 ? sz : 512;
                for (auto& p : f.params) if (p.off + p.size > f.size) f.size = p.off + p.size;
                std::string d;
                for (auto& p : f.params) d += " " + u8s(p.name) + ":" + u8s(p.kind) + "@" + std::to_string(p.off) + "/" + std::to_string(p.size) + ((p.flags & 0x400) ? "=R" : (p.flags & 0x100) ? "=O" : "");
                logf("Funktion %s.%s gefunden:%s", u8s(f.cls).c_str(), u8s(f.fn).c_str(), d.c_str());
                f.ready = true;
            } else logf("Funktion %s.%s nicht gefunden (Klasse %d, CDO %d).", u8s(f.cls).c_str(), u8s(f.fn).c_str(), cls[i] ? 1 : 0, f.cdo ? 1 : 0);
        }
        logf("TextBlock-Klasse: %s", g_textBlockClass ? "gefunden" : "FEHLT");
    } catch (...) { logf("Hintergrundsuche abgebrochen."); }
    return 0;
}
void lookup_start() { CloseHandle(CreateThread(0, 0, lookup_thread, 0, 0, 0)); }

const BpParam* bp_param(const BpFn& f, const wchar_t* name) {
    for (auto& p : f.params) if (p.name == name) return &p;
    return 0;
}
struct PeArgs { void* o; void* f; void* p; };
static void pe_call(void* a) { PeArgs* x = (PeArgs*)a; g_origPE(x->o, x->f, x->p); }
bool bp_call(BpFn& f, const std::vector<std::pair<std::wstring, long long>>& in, std::vector<u8>& frame,
             Address obj, const std::vector<std::pair<std::wstring, std::vector<u8>>>& raw) {
    if (!f.ready || f.refused || !g_origPE || !cap_ue()) return false;
    frame.assign((size_t)f.size + 64, 0);
    for (auto& p : f.params) {
        if (p.flags & 0x500) continue;      // Rueckgabe oder Ausgabe
        bool ok = false;
        for (auto& v : in) if (v.first == p.name && p.size <= 8) { memcpy(&frame[p.off], &v.second, p.size); ok = true; }
        for (auto& v : raw) if (v.first == p.name && (int)v.second.size() == p.size) { memcpy(&frame[p.off], v.second.data(), v.second.size()); ok = true; }
        if (!ok && p.name == L"WorldContextObject") { auto w = cap_ue()->current_world(); if (w) { Address a = *w; memcpy(&frame[p.off], &a, 8); ok = true; } }
        if (!ok) { f.refused = true; logf("Funktion %s: unbekannter Parameter %s - wird nicht benutzt.", u8s(f.fn).c_str(), u8s(p.name).c_str()); return false; }
    }
    if (!obj) obj = f.cdo;
    if (!cap_ue()->object(obj)) return false;
    PeArgs a = {(void*)obj, (void*)f.func, frame.data()};
    if (!run_guarded(pe_call, &a, "Spielfunktion")) { f.refused = true; return false; }
    return true;
}

// ------------------------------------------------------------ Klassenliste
static std::atomic<bool> g_dumping{false};
static DWORD WINAPI dump_thread(void* arg) {
    char* tag = (char*)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    try {
        Walker w;
        std::string out; int classes = 0, n = 0;
        w.each([&](Address a, const UHead& h) {
            if (++n % 400 == 0) Sleep(1);
            std::wstring k = w.clsname(h.cls);
            bool cls = k == L"Class" || k.find(L"GeneratedClass") != std::wstring::npos, st = k == L"ScriptStruct" || k == L"UserDefinedStruct", en = k == L"Enum" || k == L"UserDefinedEnum";
            if (!cls && !st && !en) return true;
            std::wstring pkg = w.package(a);
            if (pkg.find(L"/Script/Duck") == std::wstring::npos && pkg.find(L"OnlineSubsystemDuck") == std::wstring::npos && pkg.find(L"/Game/") == std::wstring::npos) return true;
            classes++;
            if (en) {
                out += "ENUM " + u8s(w.ue.name(a)) + " [" + u8s(pkg) + "]\r\n";
                struct { Address d; int n, c; } arr{};
                cap_read(a + 0x40, &arr, sizeof(arr));
                for (int i = 0; i < arr.n && i < 400; i++) {
                    struct { int name, num; i64 v; } e{};
                    if (!cap_read(arr.d + (Address)i * 16, &e, 16)) break;
                    // Name ueber eine nachgebaute Kopfstruktur aufloesen
                    UHead fake{}; fake.name = e.name; fake.number = 0;
                    out += "  " + std::to_string((long long)e.v) + " = " + u8s(w.ue.name((Address)&fake)) + "\r\n";
                }
                return true;
            }
            Address sup = 0; cap_read(a + 0x30, &sup, 8);
            int size = 0; cap_read(a + 0x40, &size, 4);
            out += std::string(st ? "STRUCT " : "CLASS ") + u8s(w.ue.name(a)) + " : " + (sup ? u8s(w.ue.name(sup)) : "-") + " size " + std::to_string(size) + " [" + u8s(pkg) + "]\r\n";
            Address c = 0; cap_read(a + 0x38, &c, 8);
            for (int i = 0; c && i < 3000; i++) {
                std::wstring ck = w.ue.type(c);
                if (ck == L"Function") {
                    std::vector<BpParam> ps; w.params(c, ps);
                    out += "    fn " + u8s(w.ue.name(c)) + "(";
                    for (auto& p : ps) out += u8s(p.name) + ":" + u8s(p.kind) + ((p.flags & 0x400) ? "=R " : (p.flags & 0x100) ? "=O " : " ");
                    out += ")\r\n";
                } else {
                    int off = 0; cap_read(c + 0x50, &off, 4);
                    std::string extra;
                    if (ck == L"ObjectProperty" || ck == L"StructProperty" || ck == L"ByteProperty" || ck == L"ClassProperty") { Address x = 0; if (cap_read(c + 0x78, &x, 8) && x) extra = " <" + u8s(w.ue.name(x)) + ">"; }
                    char b[32]; fmt(b, sizeof(b), "    +%x ", off);
                    out += b + u8s(w.ue.name(c)) + " " + u8s(ck) + extra + "\r\n";
                }
                Address nx = 0; if (!cap_read(c + 0x28, &nx, 8)) break; c = nx;
            }
            return true;
        });
        char name[64]; fmt(name, sizeof(name), "Protokolle\\klassen_%s.txt", tag);
        WCHAR* wn = utf8_to_w(name); WCHAR p[700]; wcopy(p, g_modDir, 700); wcat(p, wn, 700); mem_free(wn);
        HANDLE f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if (f != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(f, out.data(), (DWORD)out.size(), &wr, 0); CloseHandle(f); }
        logf("Klassenliste %s: %d Eintraege, %d Bytes.", name, classes, (int)out.size());
    } catch (...) { logf("Klassenliste abgebrochen."); }
    mem_free(tag);
    g_dumping = false;
    return 0;
}
void dump_classes_async(const char* tag) {
    if (g_dumping.exchange(true)) return;
    size_t n = strlen(tag); char* t = (char*)mem_alloc(n + 1); memcpy(t, tag, n + 1);
    CloseHandle(CreateThread(0, 0, dump_thread, t, 0, 0));
}
