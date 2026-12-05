# mpc-vst-vfilter

V-Filter: a filter "towards the Virus" as a VST2 **insert effect** for the Akai MPC OS plugin host
(Force, MPC Live/One/X/Key). Made to push the Waldorf Microwave II/XT emulation (or any other
track) in the direction of an Access Virus filter section. Not an emulation: an insert sits
behind the summed voices, so it shapes filter and saturation character, not the oscillators.

Signal path (`vst/vfilter_core.h`): vowel filter (optional) -> pre-emphasis -> filter 1 -> drive + saturation -> filter 2 ->
de-emphasis -> output warmth -> stereo chorus.

- **CUTOFF** (20 Hz .. 18 kHz), **RESONANCE**: two 2-pole low-pass filters in series
- **FILTER 2**: the second filter's offset against the first, -24..+24 semitones
- **DRIVE** (0..30 dB) and **SATURATION** between the filters: OFF, SOFT, HARD, FOLD
- **EMPHASIS**: treble lift into the filter block, taken out again behind it
- **ENV AMOUNT** (-48..+48 semitones), **ATTACK**, **DECAY**, **THRESHOLD**: an insert gets no
  notes, so the input level triggers an attack/decay envelope on the cutoff. 0 = off. Good on
  bass and lead lines; legato notes and chords do not retrigger.
- **WARMTH** (output saturation), **WIDTH** (stereo chorus, 0 = mono-compatible), **OUTPUT**

Vowel / formant filter (tab VOWEL), in front of everything else, for "talking" leads:

- **VOWEL**: morphs A - E - I - O - U (three parallel band-pass filters on the formants F1..F3)
- **FORMANT** (-12..+12 semitones): moves all three formants together, up = smaller, more alien,
  down = bigger and darker
- **FOCUS**: how sharp the formants are (wide and soft .. narrow and nasal)
- **VOWEL MIX**: dry .. vowel filter only. 0 = off, the stage is skipped and costs nothing
- **VOWEL ENV** (-100..+100): the envelope of the ENV tab (ATTACK, DECAY, THRESHOLD) also moves
  the vowel, so every new note says "wow" or "yoi". Works with ENV AMOUNT at 0
- **LFO RATE** (0.1..20 Hz, free-running), **LFO DEPTH**, **LFO SHAPE**: TRI, RANDOM (gliding
  random values) or STEP (a new random vowel per period)

Step sequencer (tabs SEQ, STEPS 1-8, STEPS 9-16, since 0.3.0) - the vowel filter no longer static:

- 16 steps on the Force's beat grid: the step comes from MPC's song position (ppqPos), so the
  pattern sits on the beat however a clip starts; while MPC stands it runs on at its tempo
- **RATE**: 1/4, 1/8, 1/8T, 1/16, 1/16T, **1/32**, 1/32T, **1/64** - up to four times as fast as the
  Force's 1/16 grid. **STEPS** (1..16): the pattern's length
- per step a **VOWEL** (A-E-I-O-U, top row of the STEPS tabs, on the Q-Links) and a **LEVEL**
  (bottom row)
- **SEQ VOWEL** (0..100): how far the steps pull the vowel from the VOWEL knob to their own
- **SEQ GATE** (0..100): the level ducks the signal (a trancegate, 1.5 ms edges, no clicks)
- **SEQ FILTER** (-48..+48 st): the level opens (or closes) the low-pass CUTOFF - with CUTOFF low
  and SEQ FILTER up, quiet steps are dark and loud ones bright
- **GLIDE** (0..100): slides vowel and filter between the steps (a share of the step length)
- **RANDOM** writes a new pattern (vowels mostly on A E I O U, an accent on the one, a few rests),
  **RESET** brings back the start pattern: the step LFO of the Serum preset "Formant Gate" by
  ultramarinedist (closed steps U/O, open ones E/I)
- SEQ VOWEL, SEQ GATE and SEQ FILTER at 0 = sequencer off (the start state: old projects sound as
  before). VOWEL MIX is on the SEQ tab too: the vowel steps need it above 0

The Formant Gate on a bright synth: VOWEL MIX 100, SEQ VOWEL 100, SEQ GATE 70-80, CUTOFF around
1 kHz, SEQ FILTER +36, RATE 1/16 or 1/32, GLIDE 10-30. Delay 1/8 behind it.

Note lane (tabs NOTES, NOTES 1-8, NOTES 9-16, since 0.4.0) - the sequencer plays a synth as well:

- per step a **NOTE** (a scale step from ROOT, -14..+14, shown as the note: C3 = MIDI 60, Akai's
  naming) and a **TRIG**: REST, NOTE, ACC (velocity 127 instead of 96), SLIDE (held into the next
  step: the next note starts before this one ends, for legato/glide; the same pitch is simply held),
  ACC SLD
- **NOTES** OFF/ON, **ROOT**, **SCALE** (CHROM, MAJOR, MINOR, DORIAN, PHRYG, GOA = phrygian dominant,
  HARM MIN, PENT MIN), **NOTE RANGE** (1..3 octaves for RND NOTES), **NOTE LENGTH** (10..100 % of a
  step), **MIDI CHANNEL**
- the notes run on the same grid and the same steps as vowel, level and filter (RATE, STEPS), only
  while MPC plays; a stop, a loop jump or NOTES OFF ends the sounding note
- **RND NOTES** writes a Goa line in the scale (the root often, octave jumps, rests where the level
  lane is closed, accents and slides now and then); the SEQ tab's **RANDOM** now rolls the notes too,
  **RESET** sets one held note (every sounding step slides), as the Formant Gate in Serum
- MIDI out: MPC OS ignores a plugin's VST MIDI output, so the notes leave through the plugin's own
  ALSA port **"V-Filter"** ("V-Filter 2", ... for more instances) - the way of Acid FX. On the Force:
  V-Filter as an insert on the synth track, that track's MIDI input set to "V-Filter". The port is
  there from the moment the plugin is inserted (MPC finds it without a restart); with NOTES OFF it
  stays silent. The build links libasound (the device has it); the offline test builds with -DNO_ALSA
  and checks the notes themselves.
- a synth's own step sequences restart with every note it gets: with Okto's TALK, notes that slide
  keep its pattern running (LEGATO), short notes start it again

FLOW (tab FLOW, since 0.5.0) - the sequence as an endless line instead of a fixed pattern:

- like a rope swung up and down: a slow wave in time with the song is the middle of a corridor, and
  every step picks a note near it - chord tones (root, third, fifth of the scale) and small steps from
  the last note preferred, an octave jump now and then. In key, never chaotic, never the same twice
- **SPEED** (1..16 bars): one up-and-down of the wave. **HEIGHT** (0..14 scale steps): how far it swings.
  **WIDTH** (0..7): how far a note may lie off the curve. **DRIFT** (0..100 %): how much the wave itself
  wanders (phase and swing), so no two passes are alike. **DENSITY** (0..100 %): notes against rests.
  SCALE and ROOT are on the tab as well
- FLOW writes each step's note, trigger and level one step ahead - the filter, the gate and the note lane
  follow; the vowels stay as they are. The NOTES 1-8 / 9-16 and STEPS pages show what it wrote
- FLOW OFF keeps what it wrote last as the pattern ("freeze"): you like what is running, switch it off
- without NOTES it moves only the levels (filter and gate); while MPC stands it runs on its own clock
- every time FLOW is switched on it starts a new line (seeded from the clock; the test fixes the seed)

## Force-Look (Version 0.7.0)

Neuer Skin wie bei Rattler 1.1 und Fader FX 1.2: große Schrift, große Bedienflächen und eine eigene, bunte Seite
(tiefes Indigo mit dem V-Filter-Rot). Jede Seite hat oben links ihren Namen und darunter zwei Felder mit den Bedienelementen; Auswahllisten mit wenigen Einträgen (LFO SHAPE, NOTES, FLOW) sind große Felder, RANDOM / RESET / RND NOTES große Tasten. Seiten,
Parameter, Q-Links, CCs, Presets und gespeicherte Projekte bleiben unverändert.

Technik: `vst/force_look.py` (aus Rattler übernommen) läuft als `skin_post` von `gen_vst.py` und malt die Bilder des
Generators neu; die Zeilen `#@look`, `#@title`, `#@frame`, `#@text` in `layout.conf` zeichnet es dazu. Der Workflow
nutzt dafür open-mpc/mpc-vst-plugins Stand 1af05b9 (wie Rattler; installiert nach „VST2 Plugins“ ab MPC OS 3.10.1).
Nach dem Installieren die Force einmal neu starten: MPC lädt einen geänderten Skin erst nach einem Neustart.

## TO CLIP (seit 0.8.0): die Notenspur in einen Clip schreiben

Neuer Tab **CLIP**: schreibt die Notenspur als Noten in den Clip, der auf der Force gewählt ist (Clip Matrix), etwa
auf die Spur von Okto oder PolyForce, die der V-Filter spielt. Voraussetzung: **mpc-clip-bridge** (lunarscraper-Fork
1.3.1 mit Force-Profil) ist auf der Force installiert.

1. Auf der Force den Clip wählen (ein leerer Platz bekommt einen neuen Clip).
2. **CLIP LEN** (1, 2, 4, 8 Takte) einstellen und **TO CLIP** drücken (oder CC 67). Das Feld darunter zeigt das
   Ergebnis, z. B. `CLIP: Spur 4 / Clip 2 - 41 Noten, 4 Takte`.

Geschrieben wird, was die Notenspur ab Takt 1 spielt: SEQ RATE, Schrittzahl, NOTE LENGTH, Akzente als Velocity 127,
Slides als überlappende Noten (ein Slide auf dieselbe Tonhöhe bleibt eine lange Note), Pausen. Mit **FLOW** an sind
es die nächsten Takte einer frischen Linie nach den FLOW-Reglern (berechnet auf einer Kopie, die laufende Linie wird
nicht verändert). Die Vokal- und Pegel-Spur bleibt im Plugin – sie ist Filter, keine Note. Die Noten des Clips werden
ersetzt (ein Undo-Schritt auf der Force, dazu einer für die Länge). Um nur den Clip zu hören, NOTES auf OFF stellen.

## Steuerung per MIDI-CC (seit 0.6.0)

Der V-Filter hat neben seinem Ausgang „V-Filter“ einen zweiten MIDI-Port **Control In**. Er verbindet sich
selbst mit allen Hardware-MIDI-Eingängen (USB-Controller wie Faderfox EC4, DIN-In), auch mit später
eingesteckten. Eine MIDI-Spur kann ihn als Output-Port wählen, und CC Map erreicht ihn mit **LINK A**.
Ausgewertet werden nur CCs auf **CONTROL CH** (Tab ENV, OFF / 1–16, Voreinstellung **12**, damit er Acid,
Cadenza, DrumGen und Euclidier auf 13–16 nicht in die Quere kommt; wird mit dem Projekt gespeichert).

0–127 läuft über den ganzen Bereich; Auswahllisten springen auf die nächste Option; RANDOM, RESET und
RND NOTES lösen aus, wenn der Wert über 64 steigt.

| CC | Parameter | CC | Parameter | CC | Parameter |
|---|---|---|---|---|---|
| 20 | Cutoff | 40 | Vowel | 60 | Notes (an/aus) |
| 21 | Resonance | 41 | Formant | 61 | Root |
| 22 | Filter 2 | 42 | Focus | 62 | Scale |
| 23 | Drive | 43 | Vowel Mix | 63 | Note Range |
| 24 | Saturation | 44 | Vowel Env | 64 | Note Length |
| 25 | Emphasis | 45 | LFO Rate | 65 | MIDI Channel |
| 26 | Env Amount | 46 | LFO Depth | 66 | RND NOTES |
| 27 | Attack | 47 | LFO Shape | 70 | Flow (an/aus) |
| 28 | Decay | 50 | Seq Rate | 71 | Flow Speed |
| 29 | Threshold | 51 | Seq Steps | 72 | Flow Height |
| 30 | Warmth | 52 | Seq Vowel | 73 | Flow Width |
| 31 | Width | 53 | Seq Gate | 74 | Flow Drift |
| 32 | Output | 54 | Seq Filter | 75 | Flow Density |
| | | 55 | Glide | 67 | TO CLIP |
| | | 56 | RANDOM | 68 | Clip Len |
| | | 57 | RESET | | |

**CC 80–95** = Vokal der Steps 1–16, **CC 96–111** = Pegel der Steps 1–16 – ideal für die 16 Encoder eines
Faderfox EC4 (eine Gruppe Vokale, eine Gruppe Pegel).

Since 0.5.0 the shell sends at most one UpdateDisplay per 50 ms (FLOW writes steps all the time).

0.3.1: RANDOM and RESET act on every tap (0.3.0 only on the first: the Force sends a tap as a 1 with no 0
after it, and the button waited for one; it now re-arms when it reports its release).

Since 0.3.0 the shell also keeps two host rules of mpc-vst-plugins (tools 2026-10-25, now the
workflow's tools as well): MPC's insert/STOP toggle of parameter 0 (here CUTOFF) is held back
and dropped when it ends where it started, and the trigger buttons are drawn large.

A bright input (saw, pulse, sync) gives the clearest vowels. With CUTOFF low the upper formants
are filtered away again, so open it for speech-like sounds.

Stereo, the nonlinear part 2x oversampled (linear, so heavy DRIVE with FOLD can alias high up).
`vst/test.sh` runs the offline test (clean when everything is off, cutoff/filter 2 darkening,
resonance peak, harmonics per saturation type, envelope, width, channel independence, output
below 0 dBFS, the vowel filter's formants, envelope and LFO, the step sequencer at 1/16, 1/32 and
1/64 on MPC's song position, stopped and without time info, vowel and filter steps, STEPS, RANDOM /
RESET, the note lane (pitch per scale, accent, slide, rests, length, 1/32, stop, loop jump, RND NOTES), FLOW
(swing at the wave's rate, small steps, in key, no repeats, vowels kept, freeze, without notes),
the parameter 0 toggle, project restore) and a benchmark (below 1 % of an x86 core with
everything on).

The plug-in shell (`vst/vfilter_vst.cpp`) is hand-written like `mpc-vst-rat`'s, no wrapper.
Build/deploy workflow: see `open-mpc/mpc-vst-plugins`' `docs/PORTING.md`. License: MIT.
No affiliation with Access Music or Waldorf.

## Zentrale (SeqHub, ab der Fassung vom 29.11.2026)

V-Filter meldet seine Spuren laufend an die gemeinsame Zentrale der Force-Sequencer
(`/dev/shm/forcehub-seq`, Datei `vst/seqhub.h`, gleich in allen beteiligten Repos). Das Plugin
**Matrix** (ab 0.3.0) zeigt sie auf den Clip-Pads (Launch-Taste 2 blättert weiter) und auf dem iPad im
Reiter „Zentrale“. Gemeldet wird der Step-Sequencer (NOTES) mit Tonhöhe, Trigger, Vokal und Pegel je Step und dem Lauflicht. Nur Anzeige: die Zentrale ändert an V-Filter nichts. Ohne Matrix kostet das
praktisch nichts.

## Hinweis

Entwickelt mit Unterstützung von Claude (Anthropic)
