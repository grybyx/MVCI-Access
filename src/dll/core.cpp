// Kern: Einstieg, dinput8-Weiterleitung, Pfade, Protokoll, Einstellungen, Hooks, Takt.
#include "mod.h"
#include "../minhook/include/MinHook.h"

WCHAR g_gameDir[520];
WCHAR g_modDir[520];
WCHAR g_binDir[520];
HMODULE g_self;
uptr g_exeBase;
bool g_isGame;
HWND g_gameWnd;
DWORD g_mainThread;
volatile bool g_shutdown;
Settings S;

static const u32 EXPECTED_TIMESTAMP = 0x68425CFB;   // MVCI.exe, Steam, Build 18789511

// ================================================================ xinput1_3-Weiterleitung
typedef DWORD(WINAPI* XInputGetState_t)(DWORD, XINPUT_STATE*);
static HMODULE g_real;
static void load_real() {
    if (g_real) return;
    static const WCHAR* const names[] = {L"\\xinput1_3.dll", L"\\xinput1_4.dll", L"\\xinput9_1_0.dll"};
    for (int i = 0; i < 3 && !g_real; i++) {
        WCHAR p[520]; GetSystemDirectoryW(p, 480); wcat(p, names[i], 520);
        g_real = LoadLibraryW(p);
    }
}
static FARPROC real_proc(const char* name, int ord) {
    load_real();
    if (!g_real) return 0;
    FARPROC f = name ? GetProcAddress(g_real, name) : 0;
    if (!f && ord) f = GetProcAddress(g_real, (LPCSTR)(uptr)ord);
    return f;
}
volatile u64 g_injectBackUntil;
static void mask_pad(XINPUT_STATE* st) {
    if (g_blockGamePad) memset(&st->Gamepad, 0, sizeof(st->Gamepad));
    else {
        st->Gamepad.wButtons &= (WORD)~g_padMask;
        if (g_injectBackUntil && now_ms() < g_injectBackUntil) st->Gamepad.wButtons |= XINPUT_GAMEPAD_BACK;
    }
}
extern "C" DWORD WINAPI XInputGetState(DWORD i, XINPUT_STATE* st) {
    static XInputGetState_t f; if (!f) f = (XInputGetState_t)real_proc("XInputGetState", 2);
    DWORD r = f ? f(i, st) : 1167;
    if (r == 0 && st) mask_pad(st);
    return r;
}
extern "C" DWORD WINAPI XInputGetStateEx(DWORD i, XINPUT_STATE* st) {
    static XInputGetState_t f; if (!f) f = (XInputGetState_t)real_proc(0, 100);
    if (!f) return XInputGetState(i, st);
    DWORD r = f(i, st);
    if (r == 0 && st) mask_pad(st);
    return r;
}
extern "C" DWORD WINAPI XInputSetState(DWORD i, void* v) { typedef DWORD(WINAPI * F)(DWORD, void*); F f = (F)real_proc("XInputSetState", 3); return f ? f(i, v) : 1167; }
extern "C" DWORD WINAPI XInputGetCapabilities(DWORD i, DWORD fl, void* c) { typedef DWORD(WINAPI * F)(DWORD, DWORD, void*); F f = (F)real_proc("XInputGetCapabilities", 4); return f ? f(i, fl, c) : 1167; }
extern "C" void WINAPI XInputEnable(BOOL b) { typedef void(WINAPI * F)(BOOL); F f = (F)real_proc("XInputEnable", 0); if (f) f(b); }
extern "C" DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD i, void* a, void* b) { typedef DWORD(WINAPI * F)(DWORD, void*, void*); F f = (F)real_proc("XInputGetDSoundAudioDeviceGuids", 0); return f ? f(i, a, b) : 1167; }
extern "C" DWORD WINAPI XInputGetBatteryInformation(DWORD i, BYTE t, void* b) { typedef DWORD(WINAPI * F)(DWORD, BYTE, void*); F f = (F)real_proc("XInputGetBatteryInformation", 0); return f ? f(i, t, b) : 1167; }
extern "C" DWORD WINAPI XInputGetKeystroke(DWORD i, DWORD r, void* k) { typedef DWORD(WINAPI * F)(DWORD, DWORD, void*); F f = (F)real_proc("XInputGetKeystroke", 0); return f ? f(i, r, k) : 1167; }
extern "C" DWORD WINAPI XInputWaitForGuideButton(DWORD i, DWORD a, void* b) { typedef DWORD(WINAPI * F)(DWORD, DWORD, void*); F f = (F)real_proc(0, 101); return f ? f(i, a, b) : 1167; }
extern "C" DWORD WINAPI XInputCancelGuideButtonWait(DWORD i) { typedef DWORD(WINAPI * F)(DWORD); F f = (F)real_proc(0, 102); return f ? f(i) : 1167; }
extern "C" DWORD WINAPI XInputPowerOffController(DWORD i) { typedef DWORD(WINAPI * F)(DWORD); F f = (F)real_proc(0, 103); return f ? f(i) : 1167; }
DWORD real_xinput_get_state(DWORD idx, XINPUT_STATE* st) {
    static XInputGetState_t f; static bool tried;
    if (!tried) {
        tried = true;
        WCHAR p[520]; GetSystemDirectoryW(p, 480); wcat(p, L"\\xinput1_4.dll", 520);
        HMODULE m = LoadLibraryW(p);
        if (m) f = (XInputGetState_t)GetProcAddress(m, "XInputGetState");
        if (!f) f = (XInputGetState_t)real_proc("XInputGetState", 2);
        logf("XInput fuer den Mod: %s", f ? "geladen" : "nicht verfuegbar");
    }
    return f ? f(idx, st) : 1167;
}

// ================================================================ Speicher sicher lesen
// Kopie in Assembler; ein Zugriffsfehler darin wird vom Ausnahmehandler auf "fehlgeschlagen" umgelenkt.
extern "C" int mvci_safe_copy(void* dst, const void* src, size_t n);
extern "C" char mvci_safe_copy_ip[], mvci_safe_copy_fail[];
__asm__(
    ".text\n.globl mvci_safe_copy\nmvci_safe_copy:\n"
    "  pushq %rsi\n  pushq %rdi\n  movq %rcx,%rdi\n  movq %rdx,%rsi\n  movq %r8,%rcx\n  cld\n"
    ".globl mvci_safe_copy_ip\nmvci_safe_copy_ip:\n  rep movsb\n"
    "  movl $1,%eax\n  popq %rdi\n  popq %rsi\n  ret\n"
    ".globl mvci_safe_copy_fail\nmvci_safe_copy_fail:\n"
    "  xorl %eax,%eax\n  popq %rdi\n  popq %rsi\n  ret\n");
static DWORD g_guardThread; static volatile bool g_guarded; static void* g_jb[5]; static volatile u32 g_guardCode; static volatile uptr g_guardRip;
static volatile LONG g_faults;
static void guard_landing() { __builtin_longjmp(g_jb, 1); }
static const char* where(uptr rip, char* b, int cap) {
    HMODULE m = 0;
    if (GetModuleHandleExW(6, (LPCWSTR)rip, &m) && m) fmt(b, cap, "%s+%llx", m == g_self ? "M" : (uptr)m == g_exeBase ? "S" : "fremd", (u64)(rip - (uptr)m));
    else fmt(b, cap, "%llx", (u64)rip);
    return b;
}
static LONG CALLBACK veh(EXCEPTION_POINTERS* e) {
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != 0xC0000005 && c != 0xC0000006) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* x = e->ContextRecord;
    if (x->Rip == (u64)(uptr)mvci_safe_copy_ip) { x->Rip = (u64)(uptr)mvci_safe_copy_fail; return EXCEPTION_CONTINUE_EXECUTION; }
    if (g_guarded && GetCurrentThreadId() == g_guardThread) {
        g_guarded = false; g_guardCode = c; g_guardRip = x->Rip;
        x->Rip = (u64)(uptr)guard_landing;
        x->Rsp = ((x->Rsp - 0x400) & ~15ull) - 8;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (InterlockedIncrement(&g_faults) <= 12) {
        char b[64]; logf("Zugriffsfehler an %s, Adresse %llx (Thread %u)", where(x->Rip, b, 64), (u64)e->ExceptionRecord->ExceptionInformation[1], (unsigned)GetCurrentThreadId());
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
__attribute__((noinline)) static bool guarded_call(void (*fn)(void*), void* arg) {
    if (__builtin_setjmp(g_jb) == 0) {
        g_guardThread = GetCurrentThreadId(); g_guarded = true;
        fn(arg);
        g_guarded = false;
        return true;
    }
    g_guarded = false;
    return false;
}
bool run_guarded(void (*fn)(void*), void* arg, const char* what) {
    if (g_guarded) { fn(arg); return true; }
    if (guarded_call(fn, arg)) return true;
    static int n;
    if (n++ < 30) { char b[64]; logf("Abgefangener Zugriffsfehler in %s an %s", what, where(g_guardRip, b, 64)); }
    return false;
}
bool rd(void* dst, uptr src, size_t n) {
    if (src < 0x10000 || src > 0x7FFFFFFF0000ull || !mvci_safe_copy(dst, (const void*)src, n)) { memset(dst, 0, n); return false; }
    return true;
}
bool readable(uptr a, size_t n) { u8 b[16]; return rd(b, a, n < 16 ? n : 16) && (n <= 16 || rd(b, a + n - 1, 1)); }
u32 rdd(uptr a) { u32 v = 0; rd(&v, a, 4); return v; }
u16 rdw(uptr a) { u16 v = 0; rd(&v, a, 2); return v; }
u8 rdb(uptr a) { u8 v = 0; rd(&v, a, 1); return v; }
float rdf(uptr a) { float v = 0; rd(&v, a, 4); return v; }

// ================================================================ Pfade
static bool dir_writable(const WCHAR* dir) {
    CreateDirectoryW(dir, 0);
    WCHAR t[600]; wcopy(t, dir, 600); wcat(t, L"schreibtest.tmp", 600);
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h); DeleteFileW(t);
    return true;
}
void paths_init() {
    GetModuleFileNameW(0, g_gameDir, 500);
    size_t n = wlen(g_gameDir);
    while (n && g_gameDir[n - 1] != L'\\' && g_gameDir[n - 1] != L'/') n--;
    g_gameDir[n] = 0;
    wcopy(g_binDir, g_gameDir, 520); wcat(g_binDir, L"MvCInfiniteAccess\\", 520);
    wcopy(g_modDir, g_binDir, 520);
    if (!dir_writable(g_modDir)) {
        WCHAR la[400];
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, 390)) {
            wcopy(g_modDir, la, 520); wcat(g_modDir, L"\\MvCInfiniteAccess\\", 520);
            CreateDirectoryW(g_modDir, 0);
        }
    }
    WCHAR p[600]; wcopy(p, g_modDir, 600); wcat(p, L"Protokolle", 600); CreateDirectoryW(p, 0);
}

// ================================================================ Protokoll
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_logCs;
static bool g_logCsInit;
static void file_append(HANDLE h, const char* s, int n) { DWORD w; WriteFile(h, s, n, &w, 0); }

void log_init() {
    InitializeCriticalSection(&g_logCs); g_logCsInit = true;
    WCHAR p[600], q[600];
    wcopy(p, g_modDir, 600); wcat(p, L"MvCInfiniteAccess.log", 600);
    wcopy(q, g_modDir, 600); wcat(q, L"MvCInfiniteAccess_vorher.log", 600);
    MoveFileExW(p, q, MOVEFILE_REPLACE_EXISTING);
    g_log = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
}
static void stamp(char* b, int cap) {
    SYSTEMTIME t; GetLocalTime(&t);
    fmt(b, cap, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}
void logf(const char* f, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char buf[2048]; stamp(buf, 32); int k = (int)strlen(buf);
    va_list ap; va_start(ap, f); int r = fmt_v(buf + k, sizeof(buf) - k - 3, f, ap); va_end(ap);
    int n = k + r; if (n > (int)sizeof(buf) - 3) n = sizeof(buf) - 3;
    buf[n++] = '\r'; buf[n++] = '\n';
    if (g_logCsInit) EnterCriticalSection(&g_logCs);
    file_append(g_log, buf, n);
    if (g_logCsInit) LeaveCriticalSection(&g_logCs);
}
void log_flush() { if (g_log != INVALID_HANDLE_VALUE) FlushFileBuffers(g_log); }

// Protokolle werden gepuffert und hoechstens alle 1,5 s geschrieben (kein Ruckeln durch Dateizugriffe).
struct PBuf { char name[24]; Str s; };
static PBuf g_pb[12]; static int g_npb;
static void plog_write(PBuf& b) {
    if (!b.s.n) return;
    SYSTEMTIME t; GetLocalTime(&t);
    char name[128]; fmt(name, sizeof(name), "Protokolle\\%s_%04u-%02u-%02u.txt", b.name, t.wYear, t.wMonth, t.wDay);
    WCHAR* wn = utf8_to_w(name);
    WCHAR p[700]; wcopy(p, g_modDir, 700); wcat(p, wn, 700); mem_free(wn);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) {
        SetFilePointer(h, 0, 0, FILE_END);
        file_append(h, b.s.c(), b.s.n);
        CloseHandle(h);
    }
    b.s.clear();
}
void plog_flush() {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    for (int i = 0; i < g_npb; i++) plog_write(g_pb[i]);
    LeaveCriticalSection(&g_logCs);
}
void plog_raw(const char* proto, const char* text) {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    int i = 0; while (i < g_npb && str_cmp(g_pb[i].name, proto) != 0) i++;
    if (i == g_npb && g_npb < 12) { g_npb++; fmt(g_pb[i].name, 24, "%s", proto); g_pb[i].s.init(); }
    if (i < g_npb) {
        char st[32]; stamp(st, sizeof(st));
        g_pb[i].s.add(st); g_pb[i].s.add(text); g_pb[i].s.add("\r\n");
        if (g_pb[i].s.n > 48000) plog_write(g_pb[i]);
    }
    LeaveCriticalSection(&g_logCs);
}
void plog(const char* proto, const char* f, ...) {
    char* buf = (char*)mem_alloc(8192);
    va_list ap; va_start(ap, f); fmt_v(buf, 8192, f, ap); va_end(ap);
    plog_raw(proto, buf);
    mem_free(buf);
}

// ================================================================ Einstellungen (INI)
void settings_defaults(Settings* s) {
    memset(s, 0, sizeof(*s));
    s->modLang = 0; s->rate = 0; s->volume = 100;
    s->duckSpeech = 1; s->duckTones = 0; s->duckLevel = 60;
    s->readTexts = 1; s->readHelp = 1; s->readStory = 1; s->readSubs = 0; s->movieDesc = 1; s->readOther = 1;
    s->menuTones = 1; s->toneVolume = 70;
    s->oppTone = 1; s->oppLow = 1; s->toneSide = 0; s->oppToneVol = 100; s->sideSwitch = 1; s->lowHealth = 1; s->oppWeak = 1;
    s->roundInfo = 1; s->meterInfo = 1; s->infinityInfo = 1; s->tagInfo = 1; s->fightStartTone = 1; s->playerSide = 0;
    s->padMenuButton = 1; s->padL3Status = 1; s->padR3Repeat = 1;
    s->ctrlStops = 1; s->verbose = 1; s->menuEveryStart = 0;   // 0.1.x: ausfuehrliches Protokoll an (Entwicklung)
    s->firstStartDone = 0; s->menuVersion = 0; s->controlsVersion = 0;
    s->output = 0; s->lastGameLang = -1;
}
struct IniKey { const char* key; int* val; };
static IniKey* ini_keys(int* n) {
    static IniKey k[] = {
        {"ModLang", &S.modLang}, {"Rate", &S.rate}, {"Volume", &S.volume},
        {"DuckSpeech", &S.duckSpeech}, {"DuckTones", &S.duckTones}, {"DuckLevel", &S.duckLevel},
        {"ReadTexts", &S.readTexts}, {"ReadHelp", &S.readHelp}, {"ReadStory", &S.readStory}, {"ReadSubtitles", &S.readSubs}, {"MovieDescriptions", &S.movieDesc}, {"ReadOther", &S.readOther},
        {"MenuTones", &S.menuTones}, {"ToneVolume", &S.toneVolume},
        {"OpponentTone", &S.oppTone}, {"OpponentCrouchTone", &S.oppLow}, {"ToneSide", &S.toneSide}, {"OpponentToneVolume", &S.oppToneVol}, {"SideSwitch", &S.sideSwitch},
        {"LowHealth", &S.lowHealth}, {"OpponentWeak", &S.oppWeak}, {"RoundInfo", &S.roundInfo},
        {"MeterInfo", &S.meterInfo}, {"InfinityInfo", &S.infinityInfo}, {"TagInfo", &S.tagInfo}, {"FightStartTone", &S.fightStartTone}, {"PlayerSide", &S.playerSide},
        {"PadMenuButton", &S.padMenuButton}, {"PadL3Status", &S.padL3Status}, {"PadR3Repeat", &S.padR3Repeat},
        {"CtrlStopsSpeech", &S.ctrlStops}, {"VerboseLog", &S.verbose},
        {"MenuEveryStart", &S.menuEveryStart}, {"FirstStartDone", &S.firstStartDone},
        {"MenuVersion", &S.menuVersion}, {"ControlsVersion", &S.controlsVersion},
        {"Output", &S.output}, {"LastGameLanguage", &S.lastGameLang},
    };
    *n = sizeof(k) / sizeof(k[0]);
    return k;
}
static void ini_path(WCHAR* p) { wcopy(p, g_modDir, 600); wcat(p, L"MvCInfiniteAccess.ini", 600); }

void settings_load() {
    settings_defaults(&S);
    WCHAR p[600]; ini_path(p);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) { logf("Keine INI gefunden, Standardwerte."); return; }
    DWORD sz = GetFileSize(h, 0);
    if (sz > 200000) sz = 200000;
    char* buf = (char*)mem_alloc(sz + 2);
    DWORD rd_ = 0; ReadFile(h, buf, sz, &rd_, 0); CloseHandle(h);
    buf[rd_] = 0;
    char* s = buf;
    if ((u8)s[0] == 0xEF && (u8)s[1] == 0xBB && (u8)s[2] == 0xBF) s += 3;
    int nk; IniKey* keys = ini_keys(&nk);
    while (*s) {
        char* e = s; while (*e && *e != '\n' && *e != '\r') e++;
        char save = *e; *e = 0;
        char* eq = s; while (*eq && *eq != '=') eq++;
        if (*eq == '=' && *s != ';' && *s != '[') {
            *eq = 0; const char* k = s; const char* v = eq + 1;
            bool found = false;
            for (int i = 0; i < nk; i++) if (str_icmp(k, keys[i].key) == 0) { *keys[i].val = str_to_int(v, *keys[i].val); found = true; }
            if (!found) {
                char* dst = 0;
                if (str_icmp(k, "VoiceDe") == 0) dst = S.voiceDe;
                else if (str_icmp(k, "VoiceEn") == 0) dst = S.voiceEn;
                else if (str_icmp(k, "VoiceDeOneCore") == 0) dst = S.voiceDeOC;
                else if (str_icmp(k, "VoiceEnOneCore") == 0) dst = S.voiceEnOC;
                if (dst) { int i = 0; for (; v[i] && i < 159; i++) dst[i] = v[i]; dst[i] = 0; }
            }
        }
        *e = save;
        s = e; while (*s == '\r' || *s == '\n') s++;
    }
    mem_free(buf);
    S.rate = clampi(S.rate, -10, 10); S.volume = clampi(S.volume, 0, 100);
    S.duckLevel = clampi(S.duckLevel, 10, 90); S.toneVolume = clampi(S.toneVolume, 0, 100);
    S.modLang = clampi(S.modLang, 0, 2); S.padMenuButton = clampi(S.padMenuButton, 0, 2);
    S.lastGameLang = clampi(S.lastGameLang, -1, 1);
    S.output = clampi(S.output, 0, 2); S.oppToneVol = clampi(S.oppToneVol, 0, 200);
    S.sideSwitch = clampi(S.sideSwitch, 0, 2); S.tagInfo = clampi(S.tagInfo, 0, 2); S.toneSide = clampi(S.toneSide, 0, 2); S.playerSide = clampi(S.playerSide, 0, 2);
    if (S.controlsVersion < CONTROLS_VERSION) S.controlsVersion = CONTROLS_VERSION;
    logf("Einstellungen geladen.");
}
void settings_save() {
    Str o; o.init();
    o.add("; MvCInfiniteAccess Einstellungen\r\n[MvCInfiniteAccess]\r\n");
    int nk; IniKey* keys = ini_keys(&nk);
    for (int i = 0; i < nk; i++) o.addf("%s=%d\r\n", keys[i].key, *keys[i].val);
    o.addf("VoiceDe=%s\r\nVoiceEn=%s\r\nVoiceDeOneCore=%s\r\nVoiceEnOneCore=%s\r\n", S.voiceDe, S.voiceEn, S.voiceDeOC, S.voiceEnOC);
    WCHAR p[600]; ini_path(p);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, o.c(), o.n, &w, 0); CloseHandle(h); }
    else logf("INI konnte nicht geschrieben werden (Fehler %u).", (unsigned)GetLastError());
    o.free_();
}

// ================================================================ Hooks
// Die Importtabelle des Spiels wird vom Schutz beim Start moeglicherweise neu aufgebaut. Deshalb werden
// PeekMessageW und CreateWindowExW direkt in user32.dll abgefangen (MinHook).
static bool g_mhReady;
bool core_hook(void* target, void* repl, void** orig, const char* name) {
    if (!g_mhReady) { int r = MH_Initialize(); g_mhReady = r == MH_OK || r == MH_ERROR_ALREADY_INITIALIZED; if (!g_mhReady) { logf("MinHook: Initialisierung fehlgeschlagen (%d).", r); return false; } }
    int a = MH_CreateHook(target, repl, orig);
    int b = a == MH_OK ? MH_EnableHook(target) : -1;
    logf("Hook %s an %p: %s (%d/%d)", name, target, a == MH_OK && b == MH_OK ? "ok" : "FEHLT", a, b);
    return a == MH_OK && b == MH_OK;
}

typedef BOOL(WINAPI* PeekMessageW_t)(MSG*, HWND, UINT, UINT, UINT);
typedef HWND(WINAPI* CreateWindowExW_t)(DWORD, const WCHAR*, const WCHAR*, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void*);
static PeekMessageW_t o_PeekMessageW;
static CreateWindowExW_t o_CreateWindowExW;
static bool g_inTick;
static u64 g_lastTick;
static bool g_firstWindow;
static u64 g_gameWndAt;
static bool g_ticked;
extern HWND g_setupWnd;
void setup_window_destroy();

static void watch_msg(const MSG* m) {
    if (g_shutdown || !m) return;
    if (m->message == WM_QUIT) {
        if (g_mainThread && GetCurrentThreadId() == g_mainThread) core_shutdown("WM_QUIT");
        else logf("WM_QUIT im Thread %u ignoriert.", (unsigned)GetCurrentThreadId());
    } else if (m->message == WM_ENDSESSION && m->wParam) core_shutdown("WM_ENDSESSION");
}

static BOOL WINAPI hk_PeekMessageW(MSG* m, HWND h, UINT a, UINT b, UINT r) {
    if (!g_shutdown && !g_inTick && g_mainThread && g_gameWnd && GetCurrentThreadId() == g_mainThread) {
        if (!g_ticked) { g_ticked = true; logf("Erster Mod-Takt im Thread %u.", (unsigned)g_mainThread); }
        u64 t = now_ms();
        if (t - g_lastTick >= 10) {
            g_lastTick = t; g_inTick = true;
            core_tick();
            g_inTick = false;
            g_lastTick = now_ms();
        }
    }
    BOOL ok = o_PeekMessageW(m, h, a, b, r);
    if (ok && (r & PM_REMOVE)) watch_msg(m);
    return ok;
}

static void before_game_window() {
    speech_start();
    bool show = !S.firstStartDone || S.menuEveryStart || S.menuVersion < MENU_VERSION;
    logf("Erststart-Pruefung: FirstStartDone=%d MenuEveryStart=%d MenuVersion=%d -> %s",
         S.firstStartDone, S.menuEveryStart, S.menuVersion, show ? "Mod-Menue vor dem Spiel" : "direkt ins Spiel");
    if (show) modmenu_run(true);
}

static HWND WINAPI hk_CreateWindowExW(DWORD ex, const WCHAR* cls, const WCHAR* title, DWORD style, int x, int y, int w, int h,
                                      HWND parent, HMENU menu, HINSTANCE inst, void* param) {
    char cname[64] = "?";
    if ((uptr)cls < 0x10000) fmt(cname, sizeof(cname), "#%u", (unsigned)(uptr)cls);
    else { int i = 0; for (; cls[i] && i < 63; i++) cname[i] = cls[i] < 128 ? (char)cls[i] : '?'; cname[i] = 0; }
    bool unreal = str_cmp(cname, "UnrealWindow") == 0;
    if (unreal && !g_firstWindow && !g_shutdown) { g_firstWindow = true; before_game_window(); }
    HWND r = o_CreateWindowExW(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    DWORD err = GetLastError();
    static int logged;
    if (logged < 40 && !(style & WS_CHILD)) { logged++; logf("Fenster erstellt: Klasse %s, Stil %x -> %p (Thread %u)", cname, (unsigned)style, r, (unsigned)GetCurrentThreadId()); }
    if (unreal && r && !g_gameWnd && !(style & WS_CHILD)) {
        g_gameWnd = r; g_mainThread = GetCurrentThreadId(); g_gameWndAt = now_ms();
        logf("Spielfenster erkannt, Takt ueber PeekMessageW im Thread %u.", (unsigned)g_mainThread);
        if (g_setupWnd) setup_window_destroy();
    }
    SetLastError(err);
    return r;
}

static void install_hooks() {
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) u = LoadLibraryW(L"user32.dll");
    core_hook((void*)GetProcAddress(u, "PeekMessageW"), (void*)hk_PeekMessageW, (void**)&o_PeekMessageW, "PeekMessageW");
    core_hook((void*)GetProcAddress(u, "CreateWindowExW"), (void*)hk_CreateWindowExW, (void**)&o_CreateWindowExW, "CreateWindowExW");
}

// ================================================================ Takt
static bool g_hello;
static u64 g_backDown;
static bool g_backUsed;
static u64 g_l3Down, g_r3Down;
static bool g_chordUsed;

bool foreground_is_ours() {
    HWND f = GetForegroundWindow();
    if (!f) return false;
    DWORD pid = 0; GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}

static void update_pad_mask() {
    WORD m = 0;
    if (S.padMenuButton == 2) m |= XINPUT_GAMEPAD_BACK;
    if (S.padL3Status) m |= XINPUT_GAMEPAD_LEFT_THUMB;
    if (S.padR3Repeat || S.padMenuButton == 1) m |= XINPUT_GAMEPAD_RIGHT_THUMB;
    g_padMask = m;
}

void core_tick() {
    if (g_shutdown) return;
    if (g_gameWnd && !IsWindow(g_gameWnd)) { core_shutdown("Spielfenster geschlossen"); return; }
    if (!g_hello) {
        g_hello = true;
        char b[96]; fmt(b, sizeof(b), tr("%s Version %s", "%s version %s"), MOD_NAME, MOD_VERSION);
        speak(b, false);
    }
    input_update();
    speech_poll();
    update_pad_mask();
    bool fg = foreground_is_ours();
    u64 t = now_ms();
    static u64 flushAt; if (t - flushAt > 1500) { flushAt = t; plog_flush(); }

    if (fg) {
        bool ctrl = ctrl_down(), shift = shift_down(), alt = alt_down();
        // Strg allein: Sprache stoppen
        if (S.ctrlStops && key_pressed(VK_CONTROL) && !shift && !alt) speech_silence();
        if (key_pressed(VK_F11) && !ctrl && !alt) { modmenu_run(false); return; }
        if (key_pressed(VK_F9) && !alt) speech_repeat();
        if (key_pressed(VK_F10) && !alt) speech_silence();
        if (key_pressed(VK_F2) && !alt) game_read_screen();
        if (key_pressed(VK_F3) && !alt) game_repeat_menu();
        if (key_pressed(VK_F4) && !alt) game_keyhelp();            // nicht Alt+F4
        if (key_pressed(VK_F5) && !alt && !shift) game_status();
        if (key_pressed(VK_F12) && !alt) game_mark(ctrl);
        if (key_pressed(VK_F7) && !alt && !ctrl) {
            int r = S.rate + (shift ? -1 : 1);
            if (r >= -10 && r <= 10) { S.rate = r; speech_apply_settings(); settings_save(); }
            char b[64]; fmt(b, sizeof(b), "%s %d", tr("Tempo", "Rate"), S.rate); speak(b, true);
        }
    }

    if (!fg) {
        g_backDown = 0; g_l3Down = g_r3Down = 0; g_chordUsed = false;
        game_tick();
        return;
    }
    WORD down = pad_buttons(), rel = pad_released();
    bool back = (down & XINPUT_GAMEPAD_BACK) != 0;
    bool l3 = (down & XINPUT_GAMEPAD_LEFT_THUMB) != 0, r3 = (down & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;

    // Mod-Menue am Controller
    if (S.padMenuButton == 1) {
        // Ansicht + R3 zusammen (Ansicht geht weiter an das Spiel, R3 nicht)
        if (back && r3 && !g_chordUsed) {
            g_chordUsed = true; g_r3Down = 0;
            modmenu_run(false);
            return;
        }
    } else if (S.padMenuButton == 2) {
        if (back) {
            if (!g_backDown) { g_backDown = t; g_backUsed = false; }
            else if (!g_backUsed && t - g_backDown >= 700) {
                g_backUsed = true;
                modmenu_run(false);
                g_backDown = 0;
                return;
            }
        } else if (g_backDown) {
            if (!g_backUsed) g_injectBackUntil = t + 90;   // kurzer Druck gehoert dem Spiel
            g_backDown = 0;
        }
    }
    if (!r3 && !back) g_chordUsed = false;

    // L3 und R3: Entscheidung erst beim Loslassen
    if (l3 && !g_l3Down) g_l3Down = t;
    if (r3 && !g_r3Down && !g_chordUsed) g_r3Down = t;
    if ((rel & XINPUT_GAMEPAD_LEFT_THUMB) && g_l3Down) { if (S.padL3Status) game_status(); g_l3Down = 0; }
    if ((rel & XINPUT_GAMEPAD_RIGHT_THUMB) && g_r3Down) { if (S.padR3Repeat && !g_chordUsed && !back) speech_repeat(); g_r3Down = 0; }
    if (g_chordUsed) g_r3Down = 0;

    game_tick();

    // Nach einem Update mit neuen Eintraegen das Menue einmal zeigen
    if (S.firstStartDone && S.menuVersion < MENU_VERSION && g_gameWnd) {
        static u64 shownAt;
        if (!shownAt) shownAt = t;
        else if (shownAt != ~0ull && t - shownAt > 4000 && !battle_online()) { shownAt = ~0ull; modmenu_run(false); }
    }
}

void core_shutdown(const char* why) {
    if (g_shutdown) return;
    g_shutdown = true;
    logf("Spiel wird beendet (%s). Mod stoppt.", why);
    game_on_shutdown();
    plog_flush();
    duck_restore_all();
    speech_stop_server();
    log_flush();
}

// ================================================================ Einstieg
static bool is_game_process() {
    WCHAR p[520]; GetModuleFileNameW(0, p, 500);
    char* u = w_to_utf8(p);
    str_lower_ascii(u);
    bool r = str_ends(u, "\\binaries\\win64\\mvci.exe");
    mem_free(u);
    return r;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = (HMODULE)h;
        if (!is_game_process()) return 1;   // in fremden Prozessen passiv bleiben
        g_isGame = true;
        g_exeBase = (uptr)GetModuleHandleW(0);
        paths_init();
        log_init();
        SYSTEMTIME t; GetLocalTime(&t);
        logf("%s %s gestartet am %02u.%02u.%04u", MOD_NAME, MOD_VERSION, t.wDay, t.wMonth, t.wYear);
        u32 ts = rdd(g_exeBase + rdd(g_exeBase + 0x3c) + 8);
        logf("MVCI.exe Basis %p, Zeitstempel %x (%s)", (void*)g_exeBase, ts,
             ts == EXPECTED_TIMESTAMP ? "bekannte Version" : "UNBEKANNTE Version");
        {
            char* d = w_to_utf8(g_modDir); logf("Datenordner: %s", d); mem_free(d);
        }
        AddVectoredExceptionHandler(1, veh);
        settings_load();
        input_init();
        game_init();
        install_hooks();
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_isGame && !g_shutdown) {
            g_shutdown = true;
            logf("DLL wird entladen.");
            log_flush();
        }
    }
    return 1;
}
