cod2qol - Modernisierung & Komfort fuer Call of Duty 2 (Einzelspieler)
=====================================================================
(English version below)

Voraussetzung: Call of Duty 2 von Steam, Patch 1.3 (aktueller Steam-Stand).
Nur der Einzelspieler (CoD2SP_s.exe) wird veraendert, der Mehrspieler nicht.

FUNKTIONEN (Optionen > Modernisierung)
- Anzeige: jede Aufloesung bis 4K, Ultrawide (21:9, 32:9) mit korrektem
  Sichtfeld (Hor+), randloses Fenster, Sichtfeld-Regler, praezise
  Bildratenbegrenzung (Auto = Bildwiederholrate, 30-240, unbegrenzt), VSync.
- Grafik: "Grafikqualitaet ueberschreiben" mit den Stufen Original (alle
  Optionen des Grafikmenues auf Maximum), Hoch und Maximum (16x AF, 8x MSAA,
  mehr Lichter, volle Modelldetails). Aus = es gilt das Grafikmenue des
  Spiels; dessen Einstellungen bleiben immer erhalten.
- Audio: EAX-Raumklang wieder aktiv (DSOAL + OpenAL Soft), optional
  Kopfhoerer-Surround (HRTF).
- Controller: Xbox-, PlayStation-, Nintendo- und Steam-Deck-Controller (SDL3),
  Menue-Steuerung, analoges Laufen/Zielen (eigene, geringere Empfindlichkeit
  beim Zielen ueber Kimme und Korn), Vibration, Gyro-Zielen (sofern der
  Controller einen Gyro meldet), Controller-Tasten in allen Spielhinweisen.
- Controller-Hilfe (Aus/Leicht/Stark, nur beim Spielen mit Controller):
  geringere Gegner-Treffsicherheit, mehr Gesundheit, weniger Rueckstoss,
  Zielverlangsamung an Gegnern, Einrasten beim Zielen (LT).
- Controller-Belegungen der Xbox-360-Fassung: Stick-Belegung (Standard,
  Linkshaender, Vorgaenger, Vorgaenger - Linkshaender) und Controller-
  Belegung (Standard, Finest Hour).
- Alle Menues ohne Maus und Tastatur bedienbar: Listen (Profile,
  Spielstaende) mit Steuerkreuz/Stick, A = auswaehlen/laden, Tastenbelegung
  per Controller-Taste (Start = abbrechen, View = Belegung loeschen) und eine
  Bildschirmtastatur fuer Profil- und Spielstandnamen:
    A Taste eingeben, X loeschen, Y Gross/klein, LB/RB Cursor,
    Start fertig, B abbrechen.
- Sonstiges: Intro-Videos ueberspringen, FPS-Anzeige.

INSTALLATION - WINDOWS
1. Steam > Call of Duty 2 > Rechtsklick > Verwalten > Lokale Dateien
   durchsuchen. Dieser Ordner ist der Spielordner.
2. Archiv in den Spielordner entpacken (CoD2SP_s.exe liegt dann neben
   install-cod2qol.cmd).
3. install-cod2qol.cmd doppelklicken. Das Skript sichert die originale
   mss32.dll als mss32_orig.dll und installiert die Mod.
   (Meldet Windows "Zugriff verweigert": Rechtsklick > Als Administrator.)

INSTALLATION - STEAM DECK / LINUX
1. In den Desktop-Modus wechseln.
2. Archiv entpacken nach
   ~/.local/share/Steam/steamapps/common/Call of Duty 2
   (bzw. in den Steam-Bibliotheksordner auf der SD-Karte).
3. Im Dateimanager install-cod2qol.sh ausfuehren (Rechtsklick > Ausfuehren)
   oder im Terminal: ./install-cod2qol.sh
4. Zurueck in den Spielmodus und das Spiel normal starten - keine
   Startoptionen oder Proton-Einstellungen noetig.
Steam Input: das Spiel bringt jetzt eigenen Controller-Support mit. Die von
Steam vorgeschlagene Gamepad-Vorlage kann bleiben; Vorlagen, die Sticks auf
Tastatur (WASD) legen, fuehren zu doppelten Eingaben.

NACH "SPIELDATEIEN UEBERPRUEFEN" ODER EINEM STEAM-UPDATE
Steam stellt die originale mss32.dll wieder her - die Mod ist dann inaktiv.
Einfach den Installer erneut ausfuehren.

DEINSTALLATION
uninstall-cod2qol.cmd (Windows) bzw. ./uninstall-cod2qol.sh ausfuehren.

FEHLERSUCHE
- Protokoll: <Spielordner>\cod2qol\cod2qol.log
- Absturzberichte: <Spielordner>\cod2qol\crash\
- Mod-Einstellungen: <Spielordner>\cod2qol\cod2qol.cfg (loeschen = Standard)
- Konsole (Taste ~): qol_status, qol_display, qol_padstatus, qol_fpsstats
- Erkennt die Mod eine andere Spielversion, schaltet sie sich ab (siehe Log).

LIZENZEN
cod2qol selbst steht unter der MIT-Lizenz (cod2qol\licenses\LICENSE-cod2qol.txt).
Mitgeliefert: MinHook (BSD), SDL3 (zlib), DSOAL und OpenAL Soft (LGPL) -
siehe cod2qol\licenses und cod2qol\dsoal. Call of Duty ist eine Marke von
Activision; diese Mod enthaelt keine Spieldateien.


cod2qol - modernisation & quality of life for Call of Duty 2 (singleplayer)
==========================================================================

Requires: Call of Duty 2 on Steam, patch 1.3 (current Steam version).
Only the singleplayer (CoD2SP_s.exe) is changed; multiplayer is untouched.

FEATURES (Options > Modern Options)
- Display: any resolution up to 4K, ultrawide (21:9, 32:9) with correct
  field of view (Hor+), borderless window, FOV slider, precise frame rate
  limit (auto = refresh rate, 30-240, unlimited), VSync.
- Graphics: "Override graphics quality" with the presets Original (every
  option of the graphics menu at maximum), High and Maximum (16x AF, 8x MSAA,
  more lights, full model detail). Off = the game's graphics menu applies;
  its settings are always kept.
- Audio: EAX environmental audio restored (DSOAL + OpenAL Soft), optional
  headphone surround (HRTF).
- Controller: Xbox, PlayStation, Nintendo and Steam Deck controllers (SDL3),
  menu navigation, analog movement/aiming (separate, lower sensitivity when
  aiming down the sights), rumble, gyro aiming (where the
  controller reports a gyro), controller buttons in all in-game hints.
- Controller assist (Off/Light/Strong, only while playing with a pad):
  lower enemy accuracy, more health, less weapon kick, aim slowdown on
  enemies, aim snap on aiming down sights (LT).
- Controller layouts of the Xbox 360 version: stick layout (Default,
  Southpaw, Legacy, Legacy Southpaw) and button layout (Default, Finest Hour).
- Every menu works without mouse and keyboard: lists (profiles, saves) with
  D-pad/stick, A = select/load, key binding with the controller button
  itself (Start = cancel, View = clear binding), and an on-screen keyboard
  for profile and save names:
    A type key, X delete, Y shift, LB/RB cursor, Start done, B cancel.
- Misc: skip intro videos, FPS counter.

INSTALLATION - WINDOWS
1. Steam > Call of Duty 2 > right click > Manage > Browse local files.
   That folder is the game folder.
2. Extract the archive into the game folder (CoD2SP_s.exe next to
   install-cod2qol.cmd).
3. Double-click install-cod2qol.cmd. It keeps the original mss32.dll as
   mss32_orig.dll and installs the mod.
   ("Access denied": right click > Run as administrator.)

INSTALLATION - STEAM DECK / LINUX
1. Switch to Desktop Mode.
2. Extract the archive into
   ~/.local/share/Steam/steamapps/common/Call of Duty 2
   (or the Steam library folder on the SD card).
3. Run install-cod2qol.sh (file manager: right click > Run, or ./install-cod2qol.sh).
4. Back to Gaming Mode, start the game normally - no launch options or
   Proton settings needed.
Steam Input: the game now has native controller support. Steam's suggested
gamepad template is fine; templates that map the sticks to keyboard keys
(WASD) cause doubled input.

AFTER "VERIFY INTEGRITY OF GAME FILES" OR A STEAM UPDATE
Steam restores the original mss32.dll and the mod is inactive - run the
installer again.

UNINSTALL
Run uninstall-cod2qol.cmd (Windows) or ./uninstall-cod2qol.sh.

TROUBLESHOOTING
- Log: <game folder>\cod2qol\cod2qol.log, crash dumps: cod2qol\crash\
- Mod settings: cod2qol\cod2qol.cfg (delete it to reset)
- Console (~): qol_status, qol_display, qol_padstatus, qol_fpsstats
- If the mod detects a different game version it disables itself (see log).

LICENCES
cod2qol itself is released under the MIT licence (cod2qol\licenses\LICENSE-cod2qol.txt).
Bundled: MinHook (BSD), SDL3 (zlib), DSOAL and OpenAL Soft (LGPL) - see
cod2qol\licenses and cod2qol\dsoal. Call of Duty is a trademark of
Activision; this mod contains no game files.
