# HANDOFF – SYSTEMFEHLER

## Stand (26.12.2026, Branch `sf/first-version`, PR mit `test` + `hold`)
Erste komplette Version nach Vorbild des Roland SYSTEM-8 (Handbücher: Reference, Owner's Manual, MIDI-Tabelle, JP-8- und
JUNO-106-Entsprechungen). Lokal grün unter Linux: Engine-, Programm-, Standard-Test, KnobTest, pluginval 8, ASan/UBSan (Engine).

- `dsp/` Engine ohne JUCE: `Osc.h` (24 Wellen), `Filter.h` (8 Filter), `Fx.h`, `Engine.*`, `Params.*` (IDs nach dem Release nie ändern)
- **Panel im Format und Stil von PROBLEM 6 (Wunsch vom 26.12.2026)**: 1560 x 640, vier Reihen gerahmter Sektionen, Tastenleiste, Nussbaumseiten. Der
  erste Entwurf (1600 x 1116, eigene 3D-Regler mit Leuchtring) ist abgelehnt: nicht dahin zurück, nie quadratisch.
- `src/ui/Look.cpp`, `src/ui/Render.cpp` = Baukasten aus PROBLEM 6 (ohne LCD-Skin). Dazu eigen: `drawFootLight` (Cyan unter den Reglern).
- `src/PluginEditor.cpp`: `Panel::build`, Reihen über `row(...)`, Positionen verteilt es selbst. Neue Bedienelemente nur dort eintragen.
- Kleine Bildschirme (`Screen`, `Panel::probe`): Wellen und Filterkurve kommen aus einer eigenen Engine, nichts ist gemalt.
- ERROR-Taste ist 3D-gerendert: `tools/parts/render_parts.py` (`pip install bpy`), Bilder `res/parts/err0|1.png`.
- Bilder: `-DSYSTEMFEHLER_SNAPSHOT=ON`, `SystemfehlerShot out.png scale seite [x y w h]` unter xvfb (3840x2160), SF_SET/SF_ZOOM/SF_WELCOME siehe Kopf.
- Tests: `-DSYSTEMFEHLER_PTEST=ON`, `-DSWTD_STANDARD=ON`, `-DSWTD_KNOBS=ON`.

## Entschieden
- Name SYSTEMFEHLER, nie mit einer 8 dahinter; in Titeln immer „synth“ dazu (sonst findet die Suche Absturzhilfen).
- Licht unter den Reglern und in den Tasten: Cyan statt Grün, Gehäuse dunkel.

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
3. Icon-Farbe in `common/tools/icon/colours.txt` eintragen: `SYSTEMFEHLER #18c4f4 SYSFHLR`
