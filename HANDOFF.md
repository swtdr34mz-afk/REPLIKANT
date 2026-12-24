# HANDOFF – REPLIKANT

Stand: 16.12.2026 · Branch `first-version` (PR mit `hold`) · Engine fertig + 16 Tests grün, GUI als Hologramm.

## Was es ist
Stereo-Analog-Delay nach Vorbild Walrus Audio Meraki (Red), Blade-Runner-Variante, Standard-Send-Effekt in D4WN.
Engine (dsp/engine.cpp): zwei BBD-Linien L/R (16384 Stufen je Linie: Bandbreite fällt mit der Zeit, 1200 ms ≈ 2,9 kHz),
AA- und Rekonstruktionsfilter, Kompander-Decke (tanh), TONE als Tilt (Mitte flach), LFO (MOD, RATE, WAVE sine/square/random,
PHASE 0/90/180 zwischen den Linien), PATH parallel/ping-pong/serie, DIV je Linie (1/4, 1/8., 1/8), TIME 80–1200 ms,
SYNC = Host-Tempo in Notenwerten (1/16 … 1/1), Tap im Prozessor (tap(): MOD // TIME bestimmt die Linie).
Extras: SMOG (4 Allpässe je Linie im Schreibweg, Laufzeit herausgerechnet → Zeiten bleiben exakt), LIFESPAN (pro Durchgang
dunkler, dünner, Wandern, Flackern, mehr Sättigung), DUCK (Hüllkurve am Eingang), FREEZE (Eingang zu, Schleife verlustfrei),
OSC (Feedback rampt auf 1,12, tanh begrenzt). MIX: Mitte beide voll, rechts nur Wet (Send). TRAILS beim Bypass.
Notnetz −0,3 dBFS, NaN → Neustart, Schlaf nach 0,5 s Stille. CPU < 1 % eines Kerns.

## Analog-Klang (16.12., swtdr34mz' „klingt basic“)
Vorstufe (asymmetrisch, gerade Obertöne) nur in die Linien; BBD-Sample&Hold am Clock (Körnung bei langen Zeiten);
Tape-Stufe auf jeder Wiederholung (Pre-/De-Emphasis 2,8 kHz, Sättigung mit Hysterese, Kopf-Buckel 42–95 Hz),
Wow 0,55/0,61 Hz 0,11 %, Flutter 6,3/6,7 Hz 0,035 %, Rauschen an den Pegel gekoppelt. CPU 1,3 %. Demo-Quelle: sig::stabs.

## Abgleich mit dem Meraki-Handbuch (16.12.)
Übernommen: MIX 50/50 bei ca. 14 Uhr (ganz rechts nur Wet), FEEDBACK ganz auf = Selbstoszillation, MOD // TIME teilt
TIME, MOD, MOD RATE, WAVE (neue Parameter mod_r, rate_r, wave_r; SYNC setzt beide gleich), PHASE gilt bei gleicher Rate,
Kompander 2:1 (NE570-Art) um die Chips (Atmen, Rauschen in Pausen leiser). Anders als das Original (bewusst): RATE/WAVE/PHASE
als eigene Bedienelemente statt Halten von BYPASS; Ping-Pong mit Eingang (Summe) in die linke Linie; Tape-Stufe ist swtdr34mz'
Wunsch (das Original hat kein Band). Expression/MIDI-CCs: über Host-Automation und MIDI Learn.

## GUI (src/PluginEditor.cpp, src/ui/Holo.h)
Meraki-Layout: links THE LINES (FEEDBACK L, MIX mit Skala, FEEDBACK R / MOD, TIME, TONE; Kippschalter DIV L, FEEDBACK PATH,
MOD // TIME, DIV R mit gezeichneten Noten), rechts REPLICANT (Display mit Echo-Scope L/R + PROGRAM-Encoder; SMOG, LIFESPAN,
DUCK, MOD RATE; WAVE, PHASE, SYNC, TRAILS), unten die Platte mit Auge-Emblem, Schriftzug, BYPASS, FREEZE, TAP / OSC.
Knöpfe: sr_metal::goldKnob (getraced: Diamant-Rändel, gezahnter Goldring, gedrehte Oberseite). swtdr34mz' Wunsch 16.12.:
alles als Hologramm wie die D4WN-Assistentin → holo::face (Hintergrund) und holo::part (Teile): Cyan 0x00D4FF, Kanten hell,
Komplett schwarz und durchsichtig (16.12. swtdr34mz' Wunsch): kein Pulverlack, keine Platte, nur Außenlinien, Regler,
Schalter, Schrift und Logo (Auge/Schriftzug tiefer: 676/742/786). Scanlines, Bloom, Doppelbild; Störungen (swtdr34mz' Referenz „Hologram Glitch“): Aussetzer-Flecken, Zeilenrisse, waagerechte
Lichtschlieren, Magenta-Versatz, Staubkörner, Pixelrauschen – keine Sonnenstrahlen (abgelehnt). Logo/Schriftzug mittig (x 700) als
Licht (lightLogo, vor der Projektion gezeichnet). HoloFx: Lichtband alle 7 s, Glitch-Slice alle 8–17 s. Plattenfarben A/B/C (rot/petrol/orange) waren
die Vorschau davor (RPL_PLATE), im Hologramm egal.
? und Ko-fi in einer Lücke der oberen Rahmenlinie rechts von REPLICANT.

## Platte, Regler, Schalter (16.12. nachmittags, swtdr34mz' Wünsche)
Drehregler im Glass Skin von PROBLEM 6 (Segmentring + Balken + Nabe, glassKnob), Kippschalter/LEDs/Fußschalter im Cyberpunk-Stil
aus Licht (chamfer, glowStroke/glowFill), links auf der Platte das LIFESPAN-Display (Gimmick, RPL_GIMMICK 3; 1 Spulen, 2 Pegel,
4 Radar waren die Vorschläge), mittig zwischen BYPASS und Schriftzug.

## RAIN (16.12., swtdr34mz' Wahl aus RAIN/BLOOM/MEMORY/ENHANCE)
Granular-Tropfen aus den Linien (24 Grains, 12–62 ms, Hann, 40 % eine Oktave höher, Pan zu den Seiten), Dichte 3–37/s,
mischt sich ins Wet (Linien × 1−0,65·RAIN) und zu 45 % in die Schleife (jede Runde zerfällt mehr). Param `rain` (letzter).
GUI: fünf Regler im REPLICANT-Bereich (RAIN mittig, darunter kein Schalter). Display-Schrift Chakra Petch (aus D4WN, OFL)
mit Glow und Magenta/Cyan-Versatz (cyberText); Bildschirm-Glas: neonGlass (weich, ohne Kanten).

## Offen
- swtdr34mz' Abnahme Look (Hologramm) + Klang mit seinen WAVs (angefragt), dann `hold` weg → 1.0.0 ([major] steht in CHANGES).
- Homepage: Karte (FX, „in the spirit of the Walrus Audio Meraki“), Manual (tools/manuals/content.py, Slug replikant),
  TipsText.h danach aus dem Manual erzeugen; Homepage-PR mit hold bis alle Release-Dateien da sind.
- Mac-App-Icon erledigt (RPLKNT, #00d4ff).
- D4WN: als Standard-Send einbinden (MIX 100 %).
