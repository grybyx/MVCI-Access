# MvCInfiniteAccess – accessibility mod for Marvel vs. Capcom: Infinite

*Deutsche Fassung weiter unten.*

## English

MvCInfiniteAccess makes **Marvel vs. Capcom: Infinite** (Steam, PC) playable for blind and visually impaired players. It reads the menus aloud and adds tones that tell you where your opponent is during a fight.

This is a **test version (pre-release)**. Menus and fights work in the real game; some parts are still being tuned.

### About the game

Marvel vs. Capcom: Infinite (Capcom, 2017) is a two-on-two tag fighting game. Heroes and villains from Marvel and Capcom meet in fast team fights: you swap between your two fighters at any moment and pick one of six Infinity Stones, which gives your team an extra special move and a powerful Infinity Storm. Besides a cinematic story mode it offers Arcade, Versus, Training, Missions and online matches.

Steam page: https://store.steampowered.com/app/493840/

### Features

- Spoken mod menu with every switch, shown before the game on the first start (F11 or View + R3 later). Fully usable with the controller.
- Reads menus, options with their values, character, stone and color selection, missions, collection, dialogs, button settings, button hints and on-screen texts.
- Describes all 80 story movies in short sentences, mostly in gaps between the dialogue (can be switched off).
- Language and voice follow the game: German game → German announcements and a German voice, otherwise English.
- Speech output: SAPI voices (default), OneCore voices or your screen reader (NVDA, JAWS and others), with ducking of the game sound.
- In a fight:
  - Opponent tone from the opponent's side: faster = closer, lower = less health, clearly higher = in the air, lower and rougher = crouching.
  - Three bright bells from the new direction when the opponent switches sides.
  - Fight start, low health, weak opponent, K.O., win or loss, the opponent's new fighter after a tag.
  - Hyper combo bars and Infinity Storm (ready, yours, the opponent's).
  - F5 or L3: health of all fighters, gauges, direction and distance.

### Installation

1. In Steam right-click the game, Manage, Browse local files.
2. Extract the release ZIP into this folder (keep the folders). `MVCI\Binaries\Win64` then contains `xinput1_3.dll` and the folder `MvCInfiniteAccess`.
3. Start the game. The spoken mod menu appears first; choose Save (or press Start) to begin.

Uninstall: delete `xinput1_3.dll` and the folder `MvCInfiniteAccess` in `MVCI\Binaries\Win64`.

Requirements: Steam version, build 18789511. A game update can stop the mod from working until it is adapted.

### Online play – please read

- The mod changes **no game files and no fight values**. It only reads values and plays tones. The only input it touches is **L3 and R3**, which it keeps for its own functions (can be switched off in the mod menu under Controller).
- **The mod menu is locked during online play**, because it pauses the game.
- Capcom treats mods as cheating in general. There is no known anti-cheat in this game, but **online play with the mod is at your own risk.**
- Do not use it together with the mod Echo Stone; both would speak at the same time.

### Keys

| Key | Function |
| --- | --- |
| Ctrl (alone) / F10 | stop speech |
| F2 | read the screen |
| F3 | repeat the selected entry |
| F4 | description and button hints |
| F5 | fight status |
| F7 / Shift+F7 | speech rate faster / slower |
| F9 | repeat last announcement |
| F11 | mod menu (locked online) |
| F12 | write a marker to the log |
| View + R3 / L3 / R3 | mod menu / fight status / repeat |

### Building

`build.sh` needs MinGW-w64 (x86_64) and Go. `package.sh` needs Prism 0.18.4 for Windows x64 (environment variable `PRISM`). See `THIRD_PARTY_NOTICES.md`.

### Credits and license

GPL-3.0. The game-reading layer in `src/mvci` and the timing and English texts of the movie descriptions come from [Echo Stone](https://github.com/buu420/echo-stone) by buu420 (GPL-3.0). Also used: Prism (MPL-2.0), MinHook (BSD-2-Clause), Go (BSD-3-Clause). Details in `THIRD_PARTY_NOTICES.md`.

Donation: https://buymeacoffee.com/blindretrogamer/ · Accessibility Mods by Grybyx: https://github.com/grybyx/

---

## Deutsch

MvCInfiniteAccess macht **Marvel vs. Capcom: Infinite** (Steam, PC) für blinde und sehbehinderte Spieler spielbar. Der Mod liest die Menüs vor und spielt im Kampf Töne, die zeigen, wo dein Gegner ist.

Dies ist eine **Testversion (Vorabversion)**. Menüs und Kämpfe funktionieren im echten Spiel; einiges wird noch fein abgestimmt.

### Über das Spiel

Marvel vs. Capcom: Infinite (Capcom, 2017) ist ein Team-Kampfspiel zwei gegen zwei. Helden und Schurken aus Marvel und Capcom treffen in schnellen Teamkämpfen aufeinander: Du wechselst jederzeit zwischen deinen beiden Kämpfern und wählst einen von sechs Infinity-Steinen, der deinem Team eine zusätzliche Spezialattacke und einen mächtigen Infinity Storm gibt. Neben einem filmischen Story-Modus gibt es Arcade, Versus, Training, Missionen und Online-Kämpfe.

Steam-Seite: https://store.steampowered.com/app/493840/

### Funktionen

- Gesprochenes Mod-Menü mit allen Schaltern, beim ersten Start vor dem Spiel (später F11 oder Ansicht + R3). Komplett mit dem Controller bedienbar.
- Liest Menüs, Optionen mit Werten, Figuren-, Stein- und Farbauswahl, Missionen, Sammlung, Rückfragen, Tastenbelegung, Tastenhinweise und Bildschirmtexte.
- Beschreibt alle 80 Story-Filme in kurzen Sätzen, meist in Sprechpausen (abschaltbar).
- Sprache und Stimme folgen dem Spiel: Spiel auf Deutsch → deutsche Ansagen und deutsche Stimme, sonst Englisch.
- Sprachausgabe: SAPI-Stimmen (Standard), OneCore-Stimmen oder dein Screenreader (NVDA, JAWS und andere), Spielton wird beim Sprechen abgesenkt.
- Im Kampf:
  - Peilton von der Seite des Gegners: schneller = näher, tiefer = weniger Energie, deutlich höher = in der Luft, tiefer und rauer = duckt sich.
  - Drei helle Glocken aus der neuen Richtung, wenn der Gegner die Seite wechselt.
  - Kampfbeginn, wenig Energie, Gegner geschwächt, K.O., gewonnen oder verloren, neuer Kämpfer des Gegners nach einem Wechsel.
  - Hyper-Combo-Balken und Infinity Storm (bereit, deiner, der des Gegners).
  - F5 oder L3: Energie aller Kämpfer, Leisten, Richtung und Entfernung.

### Installation

1. In Steam Rechtsklick auf das Spiel, Verwalten, Lokale Dateien durchsuchen.
2. Die Release-ZIP in diesen Ordner entpacken (Ordner beibehalten). In `MVCI\Binaries\Win64` liegen dann `xinput1_3.dll` und der Ordner `MvCInfiniteAccess`.
3. Spiel starten. Zuerst erscheint das gesprochene Mod-Menü; Speichern wählen (oder Start drücken), dann geht es los.

Deinstallieren: `xinput1_3.dll` und den Ordner `MvCInfiniteAccess` in `MVCI\Binaries\Win64` löschen.

Voraussetzung: Steam-Fassung, Build 18789511. Nach einem Spiel-Update kann der Mod ausfallen, bis er angepasst ist.

### Online spielen – bitte lesen

- Der Mod ändert **keine Spieldateien und keine Kampfwerte**. Er liest nur Werte und spielt Töne. Die einzige Eingabe, die er anfasst, sind **L3 und R3**: Die behält er für seine eigenen Funktionen (abschaltbar im Mod-Menü unter Controller).
- **Das Mod-Menü ist online gesperrt**, weil es das Spiel anhält.
- Capcom wertet Mods allgemein als Cheats. Ein Anti-Cheat ist für dieses Spiel nicht bekannt, trotzdem gilt: **Online spielst du mit dem Mod auf eigenes Risiko.**
- Nicht zusammen mit dem Mod Echo Stone verwenden, sonst sprechen beide gleichzeitig.

### Tasten

| Taste | Funktion |
| --- | --- |
| Strg (allein) / F10 | Sprache stoppen |
| F2 | Bildschirm vorlesen |
| F3 | gewählten Eintrag wiederholen |
| F4 | Beschreibung und Tastenhinweise |
| F5 | Kampfstatus |
| F7 / Umschalt+F7 | schneller / langsamer sprechen |
| F9 | letzte Ansage wiederholen |
| F11 | Mod-Menü (online gesperrt) |
| F12 | Markierung ins Protokoll schreiben |
| Ansicht + R3 / L3 / R3 | Mod-Menü / Kampfstatus / wiederholen |

### Selbst bauen

`build.sh` braucht MinGW-w64 (x86_64) und Go. `package.sh` braucht Prism 0.18.4 für Windows x64 (Umgebungsvariable `PRISM`). Siehe `THIRD_PARTY_NOTICES.md`.

### Dank und Lizenz

GPL-3.0. Die Ausleseschicht in `src/mvci` sowie Zeiten und englische Texte der Filmbeschreibungen stammen aus [Echo Stone](https://github.com/buu420/echo-stone) von buu420 (GPL-3.0). Außerdem verwendet: Prism (MPL-2.0), MinHook (BSD-2-Clause), Go (BSD-3-Clause). Einzelheiten in `THIRD_PARTY_NOTICES.md`.

Spenden: https://buymeacoffee.com/blindretrogamer/ · Accessibility Mods by Grybyx: https://github.com/grybyx/
