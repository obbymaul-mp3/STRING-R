# STRING-R · Stringer Max for the AYN Thor

A pocket ring sequencer for the Thor's two screens, built to sit beside an M-Vave FM-1 (or a KO II, or a microphone) plugged into the USB-C port.

Alpha 0.6. Every push builds an APK; get it under **Releases → latest → StringerMax.apk**, open it on the Thor and install. It has not been run on a real Thor yet: expect things to fix.

## The ring

STRING-R is a pattern sequencer, not a timeline. The top screen is a chamber with **sixteen standing stones round a heart**: one bar, sixteen steps. The bottom screen is **sixteen pads**. There are **eight tracks** (KICK, CLAP, HAT, PERC and four voices: BASS, LEAD, ARP, STAB) and **eight scenes** (eight different bars you can switch between or chain).

- **Light a stone** by tapping a pad (or the stone). The step is then "in hand": the d-pad enchants it. ▲▼ octave, ▶ repeats (×2 ×3 ×4 inside the step), ◀ chance (75, 50, 25 %). B removes it.
- **Dice** (Y) writes a pattern that suits the track. **♥ DRUMS** writes all four drums at once.
- **Keys and capture:** A turns the pads into keys (the scale of the song; for drums, the four drums). Play over the loop, on the pads or on the FM-1's own keys, and press X: whatever you played in the last bar lands on the stones.
- **Scenes:** L1 / R1 (or the row of eight) change scene at the next bar line. COPY SCENE copies this bar to the next empty scene and takes you there. CHAIN plays the filled scenes one after another.
- **Your own samples:** SONG · SAMPLES on the top screen, pick a file, pick the track, LOAD. A drum track holds one sample; a voice track plays the sample across the scale. SOUND on the bottom screen has the same door (LOAD MY SAMPLE / MY SAMPLE).
- **Each voice** can be the Thor's synth, your sample, or **the FM-1** over USB MIDI (SOUND page). With a step in hand, a key on the FM-1 names its note.
- **GROOVE page:** swing, tempo, key and scale, a level for every track, and the sidechain: DUCK ALL TO KICK, or choose track by track, choose how deep, and choose which track the others duck to.
- **FX and MASTER pages:** the effects of the selected track, and the master with its loudness meter and export.

| Button | Does |
|---|---|
| D-pad ▲▼ | next / previous track (with a step in hand: octave) |
| D-pad ◀▶ | the note new steps get (with a step in hand: chance / repeats) |
| A | pads are steps / pads are keys |
| B | remove the step in hand, otherwise mute the track |
| X | capture the last bar you played |
| Y | dice |
| L1 / R1 | previous / next scene, at the bar line |
| L2 / R2 | filter and stutter while held |
| START | play / stop |
| SELECT | the bottom screen's next page: PADS, SOUND, GROOVE, FX, MASTER (there the d-pad picks and turns dials, B resets one) |
| Left stick click | the click (metronome) |
| Right stick click | undo |
| Left stick + A | a pointer for anything on the top screen |

How it is stored: a ring song is an ordinary song file. Track t, scene s is block s of track t, one bar long, placed at bar s; a scene plays as a one-bar loop. Repeats are several notes inside one step; chance is a fifth number on a note. Songs made before the ring still open, in the old timeline view.

## Getting your samples on
Plug the Thor into the Mac, copy sample folders into the Thor's `Music` folder, then open SONG · SAMPLES on the top screen. WAV, AIFF, MP3, FLAC, OGG and M4A load.

## Layout
- `app/src/main/cpp/engine` — the audio engine (C++): instruments, sequencer, effects, master
- `app/src/main/cpp/native.cpp` — audio in and out (Oboe) and the bridge to the app
- `app/src/main/java` — the app: screens, buttons, MIDI, files, projects, export
- `app/src/main/assets/ui` — what the two screens show
- `app/src/main/assets/*.smx` — the demo song and the blank song (made by `tools/make_ring.js`)
- `enginetest/host.cpp` — runs the engine on a computer: `host test song.smx out.wav`
- `tools/dev.js` — previews both screens in a browser against the real engine
- `tools/layout_check.py` — opens every screen and reports clipped, off-screen or overlapping text
