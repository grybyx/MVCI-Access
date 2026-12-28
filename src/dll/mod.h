// MvCInfiniteAccess - gemeinsame Deklarationen
#pragma once
#include "rt.h"

#define MOD_NAME "MvCInfiniteAccess"
#define MOD_VERSION "0.1.5"
#define MENU_VERSION 3
#define CONTROLS_VERSION 1

typedef uintptr_t uptr;

// ------------------------------------------------------------ Pfade und Protokoll
extern WCHAR g_gameDir[520];   // Spielordner mit abschliessendem Backslash
extern WCHAR g_modDir[520];    // Datenordner des Mods mit Backslash
extern WCHAR g_binDir[520];    // Programmordner des Mods (MvCInfiniteAccess\) mit Backslash
extern HMODULE g_self;
extern uptr g_exeBase;
extern bool g_isGame;          // nur im Spielprozess aktiv

void paths_init();
void log_init();
void logf(const char* f, ...);
void plog(const char* proto, const char* f, ...);   // Protokolle/<proto>_<Datum>.txt
void plog_raw(const char* proto, const char* text);
void log_flush();
void plog_flush();

// ------------------------------------------------------------ Einstellungen
struct Settings {
    int modLang;          // 0 automatisch, 1 Deutsch, 2 Englisch
    int rate;             // -10..10
    int volume;           // 0..100
    int duckSpeech;       // 0/1
    int duckTones;        // 0/1
    int duckLevel;        // 10..90 Prozent
    int readTexts;        // Menues, Auswahlen und Rueckfragen vorlesen
    int readHelp;         // Beschreibungen und Tastenhinweise vorlesen
    int readStory;        // Einblendungen (Ort, Laden, Ergebnis, Missionsziel)
    int readSubs;         // Untertitel vorlesen
    int movieDesc;        // kurze Beschreibungen der Story-Filme
    int readOther;        // neue Texte auf unbekannten Bildschirmen vorlesen
    int menuTones;        // Toene im Mod-Menue vorspielen
    int toneVolume;       // 0..100
    // Kampf
    int oppTone;          // Peilton zum Gegner
    int oppLow;           // eigener Ton, wenn der Gegner sich duckt
    int toneSide;         // Richtung der Toene: 0 automatisch, 1 wie gemessen, 2 vertauscht
    int oppToneVol;       // 0..200 Prozent
    int sideSwitch;       // 0 aus, 1 Glockentoene, 2 Glockentoene und Sprache
    int lowHealth;        // Warnung bei wenig eigener Energie
    int oppWeak;          // Gegner geschwaecht ansagen
    int roundInfo;        // Runde/Kampf gewonnen oder verloren ansagen
    int meterInfo;        // Hyper-Combo-Balken ansagen
    int infinityInfo;     // Infinity Storm bereit/aktiv ansagen
    int tagInfo;          // Wechsel ansagen: 0 aus, 1 Gegner, 2 beide
    int fightStartTone;   // Ton, wenn der Kampf beginnt (Steuerung frei)
    int playerSide;       // 0 automatisch, 1 Spieler 1 (links), 2 Spieler 2 (rechts)
    // Controller
    int padMenuButton;    // 0 aus, 1 Ansicht + R3, 2 Ansicht lange halten
    int padL3Status;      // L3: Status
    int padR3Repeat;      // R3: Wiederholen
    int ctrlStops;        // Strg stoppt Sprache
    int verbose;          // ausfuehrliches Protokoll
    int menuEveryStart;   // Mod-Menue bei jedem Start
    int firstStartDone;
    int menuVersion;
    int lastGameLang;     // zuletzt erkannte Spielsprache (-1 unbekannt), gilt schon fuer das Erststart-Menue
    int controlsVersion;
    int output;           // 0 SAPI (32 Bit), 1 OneCore (Prism), 2 Screenreader (Prism)
    char voiceDe[160];
    char voiceEn[160];
    char voiceDeOC[160];
    char voiceEnOC[160];
};
extern Settings S;
void settings_defaults(Settings* s);
void settings_load();
void settings_save();

// ------------------------------------------------------------ Sprache
enum { LANG_EN = 0, LANG_DE = 1 };
int game_lang();      // Sprache des Spiels (stabil), Standard: Windows-Sprache
int mod_lang();       // effektive Sprache der Mod-Texte
const char* tr(const char* de, const char* en);
const char* lang_code(int l);

void speech_start();
void speech_stop_server();
void speak(const char* text, bool interrupt = true, int lang = -1);
void speak_game(const char* text, bool interrupt);   // Spieltext in Spielsprache
void speech_silence();
bool speech_busy();
void speech_repeat();
void speech_apply_settings();
void tone(float freq, int ms, float pan, float vol, int wave = 0, float endFreq = 0, int delayMs = 0);
const char* speech_last();
int speech_voice_count(int lang);
const char* speech_voice_name(int lang, int idx);
void speech_reload_voices();
void speech_poll();   // Rueckmeldungen des Servers verarbeiten (Spielthread)

// Toene an einer Stelle
enum Sample { SND_CLICK = 0, SND_MENU_EDGE, SND_TOGGLE_ON, SND_TOGGLE_OFF, SND_MARK,
              SND_OPP, SND_OPP_AIR, SND_OPP_LOW, SND_SIDE_BELL, SND_FIGHT, SND_LOW_HEALTH, SND_OPP_WEAK,
              SND_KO, SND_ROUND_WON, SND_ROUND_LOST, SND_METER, SND_INF_READY, SND_STORM, SND_STORM_OPP, SND_COUNT };
void play(Sample s, float pan = 0);
void play_ex(Sample s, float pan, float pitch, float vol);   // pitch: Faktor auf die Grundfrequenz
void speech_restart();
const char* output_name(int o);
int speech_output_running();
bool speech_output_mismatch();
const char* sample_name(Sample s);
const char* sample_desc(Sample s);

// Ducking (Core Audio, eigene Sitzung)
void duck_init();
void duck_set(bool speaking);
void duck_pulse(int ms);
void duck_restore_all();

// ------------------------------------------------------------ Eingabe
enum PadBtn { PB_UP = 0x1, PB_DOWN = 0x2, PB_LEFT = 0x4, PB_RIGHT = 0x8, PB_START = 0x10, PB_BACK = 0x20, PB_L3 = 0x40, PB_R3 = 0x80,
              PB_LB = 0x100, PB_RB = 0x200, PB_A = 0x1000, PB_B = 0x2000, PB_X = 0x4000, PB_Y = 0x8000 };
void input_init();
void input_update();               // einmal je Takt
bool key_down(int vk);
bool key_pressed(int vk);          // Flanke seit letztem Takt
bool key_released(int vk);
bool shift_down();
bool ctrl_down();
bool alt_down();
WORD pad_buttons();                // physisch (aller Controller zusammen)
WORD pad_pressed();                // Flanken
WORD pad_released();
float pad_ly();
float pad_lx();
float pad_raw_lx();                // ohne Totzone, fuer die Seitenerkennung
bool pad_connected();
DWORD real_xinput_get_state(DWORD idx, XINPUT_STATE* st);
extern volatile WORD g_padMask;      // vor dem Spiel verborgene Tasten
extern volatile bool g_blockGamePad; // alle Tasten verbergen (Mod-Menue)
void input_wait_release();

// ------------------------------------------------------------ Mod-Menue
void modmenu_run(bool firstStart);   // modal, blockiert den aufrufenden Thread
bool modmenu_open();
void open_url(const char* url);

// ------------------------------------------------------------ Spiel
void game_init();
void game_tick();          // Spielthread, jeder Takt
void game_on_shutdown();
void game_read_screen();   // F2
void game_repeat_menu();   // F3
void game_status();        // F5 / L3
void game_keyhelp();       // F4
void game_mark(bool full); // F12 / Strg+F12
int game_lang_raw();       // -1 unbekannt, sonst LANG_DE/LANG_EN

// Kampf (fight.cpp)
void battle_tick();
bool battle_fighting();     // Kampf laeuft, Steuerung frei
bool battle_active();
bool battle_online();       // Online: Mod-Menue gesperrt
void battle_status();
void battle_mark(Str* o);

// Speicher sicher lesen
bool rd(void* dst, uptr src, size_t n);
u32 rdd(uptr a);
u16 rdw(uptr a);
u8 rdb(uptr a);
float rdf(uptr a);
bool readable(uptr a, size_t n);

// ------------------------------------------------------------ Kern
extern HWND g_gameWnd;
extern DWORD g_mainThread;
extern volatile bool g_shutdown;
void core_tick();
void core_shutdown(const char* why);
bool core_hook(void* target, void* repl, void** orig, const char* name);   // Inline-Hook (MinHook)
bool run_guarded(void (*fn)(void*), void* arg, const char* what);            // faengt Zugriffsfehler ab
bool foreground_is_ours();
u64 input_last_nav();              // letzte Menue-Eingabe des Spielers (ms)
