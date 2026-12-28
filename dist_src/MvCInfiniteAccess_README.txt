MvCInfiniteAccess 0.1.5 - accessibility mod for Marvel vs. Capcom: Infinite
===========================================================================
(Deutsche Anleitung weiter unten)

ENGLISH

New in version 0.1.5
- Button hints now name the button in all menus, for example "RB: Skip" when a movie is paused.

New in version 0.1.4
- Story movies are described: short sentences about who is shown and what happens, mostly in gaps between the dialogue (469 descriptions in all 80 story movies). Switch: mod menu, Reading, "Describe movies".

New in version 0.1.3
- Your own side is now taken from the game (which team the computer controls). In version 0.1.1 the mod sometimes mixed you up with the opponent, so left and right were swapped and "Lost" was announced after a win.
- The opponent tone and the side switch bells use the same, steadier side; fewer bells when the fighters overlap.
- "2. Kampf" and similar texts are no longer read twice.

New in version 0.1.2
- Left and right of the fight tones are checked against the game's camera. In the mod menu under Fight you can also swap them by hand.
- Different opponent tone (clearly lower and rougher) while the opponent is crouching.
- Your own side is detected more reliably.

New in version 0.1.1
- The button settings (Options, Controller Settings and Keyboard Settings) are read: row, assigned button, changes, error messages. F2 reads all assignments.
- Unknown screens no longer read out the menus behind them.
- The first start menu uses the language the game had last time.

New in version 0.1.0 (first test version)
- Spoken mod menu with all switches, shown before the game on the first start. Fully usable with the controller.
- Reads menus, options with values, character, stone and stage selection, missions, collection, dialogs, the command list and on-screen captions.
- Mod language and voice follow the game language (English or German; other languages: English).
- In a fight:
  - Opponent tone: side = direction, faster = closer, lower = less health, clearly higher = in the air.
  - Three bright bells from the new direction when the opponent switches sides.
  - Tone when the fight starts, low health warning, weak opponent, K.O., win or loss.
  - Hyper combo bars, Infinity Storm ready, active and over, also for the opponent.
  - Name of the opponent's new fighter after a tag.
  - F5 or L3: health of all fighters, hyper combo, Infinity gauge, direction and distance.

About the game
Marvel vs. Capcom: Infinite is a two-on-two tag fighting game. You switch between two fighters at any time and use one of six Infinity Stones.
Steam page: https://store.steampowered.com/app/493840/

Requirements: Steam version, build 18789511 (2025).

Installation
1. Open the game folder: in Steam right-click the game, Manage, Browse local files.
2. Extract the ZIP into this folder and keep the folders as they are. Then MVCI\Binaries\Win64 contains xinput1_3.dll and the folder MvCInfiniteAccess.
3. Start the game through Steam. Before the game a small setup window appears with the spoken mod menu. Choose Save (or press F11 or Start) to start the game.
Uninstall: delete xinput1_3.dll and the folder MvCInfiniteAccess in MVCI\Binaries\Win64.
Do not use it together with the mod Echo Stone, both would speak at the same time.

Keys
Ctrl (alone)      stop speech (F10 too)
F2                read the screen
F3                repeat the selected entry
F4                description and button hints (Shift+F4: keys of the mod)
F5                fight status
F7 / Shift+F7     speech rate faster / slower
F9                repeat last announcement
F11               mod menu (the game is paused; locked online)
F12 / Ctrl+F12    write a marker to the log
Controller (can be changed in the mod menu): View + R3 mod menu, L3 fight status, R3 repeat.

Mod menu
Keyboard: arrow keys choose and change, Enter switches or opens, F1 explains, Backspace goes back, F11 saves and closes.
Controller: D-pad or left stick chooses and changes, A switches, Y explains, B goes back, Start saves and closes.
Speech output can be SAPI voices (default), OneCore voices or your screen reader (NVDA, JAWS and others).
"Play all tones" explains every tone.

Changing the button layout in the game
Options, Controller Settings. Move with the D-pad only: on rows with game actions, every button you press is assigned to that row at once, including A and B. Choose the Exit row and press A to save. The Default Settings row restores the original layout. L3 and R3 belong to the mod; switch that off in the mod menu if the game should get them.

Online play
The mod changes no game files and no fight values. It only reads values and plays tones. The only input it touches is L3 and R3, which it keeps for its own functions (switch this off in the mod menu under Controller). Capcom treats mods as cheating in general, so online play is at your own risk. The mod menu is locked online because it pauses the game.

If something does not work
Press F12 when something is odd. Afterwards double-click MvCInfiniteAccess_Daten_sammeln.bat in the game folder. It puts a ZIP on the desktop; please send it with one sentence about what happened.

Links
Donation: https://buymeacoffee.com/blindretrogamer/
Accessibility Mods by Grybyx: https://github.com/grybyx/

License
GNU General Public License v3.0, see MVCI\Binaries\Win64\MvCInfiniteAccess\LICENSE.txt. The part that reads menus and the fight display is based on Echo Stone by buu420 (GPL-3.0, https://github.com/buu420/echo-stone), modified. Other components: see THIRD_PARTY_NOTICES.txt there. The game belongs to Capcom and Marvel; the mod contains none of its files.


DEUTSCH

Neu in Version 0.1.5
- Tastenhinweise nennen jetzt in allen Menüs die Taste, zum Beispiel "RB: Überspringen", wenn ein Film pausiert ist.

Neu in Version 0.1.4
- Die Filme im Story-Modus werden beschrieben: kurze Sätze, wer zu sehen ist und was passiert, meist in Sprechpausen (469 Beschreibungen in allen 80 Story-Filmen). Schalter: Mod-Menü, Vorlesen, "Filme beschreiben".

Neu in Version 0.1.3
- Deine eigene Seite kommt jetzt aus dem Spiel (welches Team der Computer steuert). In Version 0.1.1 hat der Mod dich manchmal mit dem Gegner verwechselt; dann waren links und rechts vertauscht, und nach einem Sieg kam "Verloren".
- Peilton und Seitenwechsel-Glocken nutzen dieselbe, ruhigere Seite; weniger Glocken, wenn die Kämpfer sich überlappen.
- "2. Kampf" und ähnliche Texte werden nicht mehr doppelt gelesen.

Neu in Version 0.1.2
- Links und rechts der Kampftöne werden an der Kamera des Spiels geprüft. Im Mod-Menü unter Kampf lassen sie sich auch von Hand tauschen.
- Eigener Peilton (deutlich tiefer und rauer), solange der Gegner geduckt ist.
- Die eigene Seite wird zuverlässiger erkannt.

Neu in Version 0.1.1
- Die Tasten-Zuordnung (Optionen, Controller-Einstellungen und Tastatur-Einstellungen) wird vorgelesen: Zeile, zugeordnete Taste, Änderungen, Fehlermeldungen. F2 liest alle Zuordnungen.
- Auf unbekannten Bildschirmen werden die Menüs im Hintergrund nicht mehr mitgelesen.
- Das Menü beim ersten Start spricht die Sprache, die das Spiel zuletzt hatte.

Neu in Version 0.1.0 (erste Testversion)
- Gesprochenes Mod-Menü mit allen Schaltern, beim ersten Start vor dem Spiel. Komplett mit dem Controller bedienbar.
- Liest Menüs, Optionen mit Werten, Figuren-, Stein- und Stage-Auswahl, Missionen, Sammlung, Rückfragen, die Befehlsliste und Einblendungen.
- Sprache des Mods und Stimme folgen der Spielsprache (Deutsch oder Englisch; andere Sprachen: Englisch).
- Im Kampf:
  - Peilton zum Gegner: Seite = Richtung, schneller = näher, tiefer = weniger Energie, deutlich höher = in der Luft.
  - Drei helle Glockentöne aus der neuen Richtung, wenn der Gegner die Seite wechselt.
  - Ton bei Kampfbeginn, Warnung bei wenig Energie, Gegner geschwächt, K.O., gewonnen oder verloren.
  - Hyper-Combo-Balken; Infinity Storm bereit, läuft und vorbei, auch beim Gegner.
  - Name der neuen Figur, wenn der Gegner wechselt.
  - F5 oder L3: Energie aller Figuren, Hyper Combo, Infinity-Leiste, Richtung und Entfernung.

Über das Spiel
Marvel vs. Capcom: Infinite ist ein Kampfspiel mit Zweierteams. Du wechselst jederzeit zwischen zwei Figuren und nutzt einen von sechs Infinity-Steinen.
Steam-Seite: https://store.steampowered.com/app/493840/

Voraussetzung: Steam-Version, Build 18789511 (2025).

Installation
1. Spielordner öffnen: in Steam Rechtsklick auf das Spiel, Verwalten, Lokale Dateien durchsuchen.
2. Die ZIP-Datei in diesen Ordner entpacken und die Ordner so lassen, wie sie sind. Danach liegen in MVCI\Binaries\Win64 die Datei xinput1_3.dll und der Ordner MvCInfiniteAccess.
3. Das Spiel über Steam starten. Vor dem Spiel erscheint ein kleines Einrichtungsfenster mit dem gesprochenen Mod-Menü. "Speichern" (oder F11 oder Start) startet das Spiel.
Deinstallation: in MVCI\Binaries\Win64 die Datei xinput1_3.dll und den Ordner MvCInfiniteAccess löschen.
Nicht zusammen mit dem Mod Echo Stone benutzen, sonst sprechen beide gleichzeitig.

Tasten
Strg (allein)     Sprache stoppen (auch F10)
F2                Bildschirm vorlesen
F3                gewählten Eintrag wiederholen
F4                Beschreibung und Tastenhinweise (Umschalt+F4: Tasten des Mods)
F5                Kampfstatus
F7 / Umschalt+F7  Sprechtempo schneller / langsamer
F9                letzte Ansage wiederholen
F11               Mod-Menü (das Spiel steht still; online gesperrt)
F12 / Strg+F12    Markierung ins Protokoll schreiben
Controller (im Mod-Menü änderbar): Ansicht + R3 Mod-Menü, L3 Kampfstatus, R3 Wiederholen.

Mod-Menü
Tastatur: Pfeiltasten wählen und ändern, Eingabe schaltet um oder öffnet, F1 erklärt, Rücktaste geht zurück, F11 speichert und schließt.
Controller: Steuerkreuz oder linker Stick wählt und ändert, A schaltet um, Y erklärt, B geht zurück, Start speichert und schließt.
Als Sprachausgabe gibt es SAPI-Stimmen (Standard), OneCore-Stimmen oder deinen Screenreader (NVDA, JAWS und andere).
"Alle Töne vorspielen" erklärt jeden Ton.

Tastenbelegung im Spiel ändern
Optionen, Controller-Einstellungen. Bewege dich nur mit dem Steuerkreuz: In den Zeilen mit Spielaktionen wird jede gedrückte Taste sofort dieser Zeile zugeordnet, auch A und B. Zum Speichern die Zeile "Verlassen" wählen und A drücken. Die Zeile "Standardeinstellungen" stellt die ursprüngliche Belegung wieder her. L3 und R3 gehören dem Mod; wenn das Spiel sie bekommen soll, schalte das im Mod-Menü ab.

Online spielen
Der Mod ändert keine Spieldateien und keine Kampfwerte. Er liest nur Werte und spielt Töne. Die einzige Eingabe, die er anfasst, sind L3 und R3: Die behält er für seine eigenen Funktionen (abschaltbar im Mod-Menü unter Controller). Capcom wertet Mods allgemein als Cheats, online spielst du auf eigenes Risiko. Das Mod-Menü ist online gesperrt, weil es das Spiel anhält.

Wenn etwas nicht funktioniert
Drücke F12, wenn etwas auffällt. Danach im Spielordner MvCInfiniteAccess_Daten_sammeln.bat doppelklicken. Sie legt eine ZIP-Datei auf den Desktop; bitte mit einem Satz schicken, was passiert ist.

Links
Donation: https://buymeacoffee.com/blindretrogamer/
Accessibility Mods by Grybyx: https://github.com/grybyx/

Lizenz
GNU General Public License v3.0, siehe MVCI\Binaries\Win64\MvCInfiniteAccess\LICENSE.txt. Der Teil, der Menüs und Kampfanzeige ausliest, beruht auf Echo Stone von buu420 (GPL-3.0, https://github.com/buu420/echo-stone) und wurde verändert. Weitere Bestandteile stehen dort in THIRD_PARTY_NOTICES.txt. Das Spiel gehört Capcom und Marvel; der Mod enthält keine Spieldateien.
