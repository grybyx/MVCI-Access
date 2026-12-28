// Zugriff auf den Spielzustand (Auslese-Schicht aus Echo Stone, GPL-3.0, (c) buu420) fuer game.cpp, fight.cpp, dump.cpp
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "mvci/model.hpp"
#include "mvci/unreal.hpp"
#include "mvci/combat.hpp"
#include "mvci/selection.hpp"
#include "mvci/collection.hpp"
#include "mvci/mission.hpp"
#include "mvci/story.hpp"
#include "mvci/game_language.hpp"
#include "mod.h"
#include <string>

struct Reg { mvci::Address data; int cap, count; };
struct RItem { mvci::Address object; u32 flags; int cluster, serial, pad; };
struct UHead { mvci::Address vt; u32 flags; int index; mvci::Address cls; int name, number; mvci::Address outer; };
static const uptr RVA_OBJECTS = 0x35d36f0, RVA_PE = 0xabd2b0, RVA_FLOWSYS = 0x348cb40, RVA_GAMESETTING = 0x348cb48;

mvci::Unreal* cap_ue();                     // 0, solange das Spiel nicht bereit ist (nur Spielthread!)
bool cap_read(mvci::Address a, void* out, size_t n);
const mvci::CombatSnapshot& cap_combat();
bool cap_menu_open();
u64 cap_time();                             // Zeitpunkt der letzten Auslese
std::string u8s(const std::wstring& w);
std::wstring flow_class();                  // Klasse des aktuellen Spielablaufs (GF_...)

// dump.cpp
typedef void(__fastcall* ProcessEvent_t)(void*, void*, void*);
extern ProcessEvent_t g_origPE;
void events_hook();                         // ProcessEvent abfangen (Hinweise und Protokoll)
void lookup_start();                        // Hintergrundsuche nach Klassen und Funktionen
void dump_classes_async(const char* tag);   // Klassen in Protokolle\klassen_<tag>.txt
extern mvci::Address g_textBlockClass;
struct BpParam { std::wstring name, kind; int off, size; u64 flags; };
struct BpFn { const wchar_t* cls; const wchar_t* fn; volatile bool ready; mvci::Address cdo, func; int size; std::vector<BpParam> params; bool refused; };
enum { BP_WINTEAM, BP_FINISH, BP_TIMER, BP_WAIST, BP_ONLINE, BP_POS, BP_PLID, BP_TEAMCPU, BP_PROJECT, BP_NUMBONES, BP_BONENAME, BP_SOCKET, BP_COMPLOC, BP_COUNT };
extern BpFn g_bp[BP_COUNT];
// Ruft eine statische Blueprint-Funktion des Spiels. in: Name -> Ganzzahl. frame: Parameterpuffer danach.
bool bp_call(BpFn& f, const std::vector<std::pair<std::wstring, long long>>& in, std::vector<u8>& frame,
             mvci::Address obj = 0, const std::vector<std::pair<std::wstring, std::vector<u8>>>& raw = {});
const BpParam* bp_param(const BpFn& f, const wchar_t* name);
namespace mvci { extern std::vector<std::wstring> guide_log; }
