# HANDOFF – SYSTEMFEHLER

## Stand (26.12.2026, Branch `sf/first-version`, PR mit `test` + `hold`)
Erste komplette Version nach Vorbild des Roland SYSTEM-8 (Handbücher: Reference, Owner's Manual, MIDI-Tabelle, JP-8- und
JUNO-106-Entsprechungen). Lokal grün unter Linux: Engine-, Programm-, Standard-Test, KnobTest, pluginval 8, ASan/UBSan (Engine).

- `dsp/` Engine ohne JUCE: `Osc.h` (24 Wellen), `Filter.h` (8 Filter), `Fx.h`, `Engine.*`, `Params.*` (IDs nach dem Release nie ändern)
- **Panel: kompakt im Format von PROBLEM 6 (1560 x 640), eigener Look (Wunsch 26.12.2026)**: jede Sektion eine eigene Platte aus
  geschliffenem Stahl (`drawPlate`), schmale gefräste Metallregler mit breitem, glühendem Lichtring, Metallkappen auf den Fadern, Alu-Wangen. Nie quadratisch, kein
  Holz, keine Teile aus PROBLEM 6. Kein 1:1-Nachbau des Roland-Panels, auch nicht mit leicht geänderter Anordnung.
- Bauteile sind 3D-gerendert: `tools/parts/render_parts.py` (`pip install bpy`, `SAMPLES=110`), Bilder in `res/parts`. Nichts von Hand zeichnen.
- `src/PluginEditor.cpp`, `Panel::build`: Reihen über `row(...)`, Abstände verteilt es selbst. Neue Bedienelemente nur dort eintragen.
- Kleine Bildschirme (`Screen`, `Panel::probe`): Wellen und Filterkurve kommen aus einer eigenen Engine, nichts ist gemalt.
- Bilder: `-DSYSTEMFEHLER_SNAPSHOT=ON`, `SystemfehlerShot out.png scale seite [x y w h]` unter xvfb (3840x2160), SF_SET/SF_ZOOM/SF_WELCOME siehe Kopf.
- Tests: `-DSYSTEMFEHLER_PTEST=ON`, `-DSWTD_STANDARD=ON`, `-DSWTD_KNOBS=ON`.

## Entschieden
- Name SYSTEMFEHLER, nie mit einer 8 dahinter; in Titeln immer „synth“ dazu (sonst findet die Suche Absturzhilfen).
- Licht unter den Reglern und in den Tasten: dunkles Giftgrün (geändert am 26.12.2026, vorher Cyan), Panel fast schwarz. Farbe: `CY` in render_parts.py, `glow`/`light`/`oled` in Look.h.
- Ordnung im Panel: Lämpchenliste = Auswahl, Regler = Menge, ein Raster (`GK`). 4 LFOs (`lfoP(k, p)`), eine Sektion mit Wahltasten; 8/16/32/64 Stimmen.

## Eigene Zutaten
ERROR (Wackelkontakt, bleibt in der Tonart), MODEL ACHTER und SECHSER statt der Plug-outs, UPPER/LOWER mit eigenen Effekten.

## Nicht drin
Step-Sequencer mit 16 Tasten, Vocoder, MTS-ESP.

## Geschätzt – braucht Aufnahmen vom echten Gerät
COLOR je Welle (von Roland nicht beschrieben) · mittlerer Bereich der Hüllkurven- und Cutoff-Kurven (Endwerte belegt) ·
Resonanz-Charakter der Filter 3 bis 5 · Effekt-Charaktere · FM-Tiefen.

## Offen vor dem ersten Release
1. Abnahme von Klang und Panel, Entscheidung zum Sequencer; danach `test` und `hold` weg
2. Homepage: Manual (`tools/manuals/content.py`, danach TipsText.h/ManualText.h von dort), Karte, Bild
3. Icon-Farbe in `common/tools/icon/colours.txt` eintragen: `SYSTEMFEHLER #4ab518 SYSFHLR`
