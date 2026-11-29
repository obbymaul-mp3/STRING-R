# STRING-R · Stringer Max for the AYN Thor

A pocket ring sequencer for the Thor's two screens, built to sit beside an M-Vave FM-1 (or a KO II, or a microphone) plugged into the USB-C port.

Alpha 0.10. Every push builds an APK; get it under **Releases → latest → StringerMax.apk**, open it on the Thor and install. It has not been run on a real Thor yet: expect things to fix.

## The ring

STRING-R is a pattern sequencer, not a timeline. The top screen is a chamber with **sixteen standing stones round a heart**: one bar, sixteen steps. The bottom screen is **sixteen pads**. There are **eight tracks** (KICK, CLAP, HAT, PERC and four voices: BASS, LEAD, ARP, STAB) and **eight scenes** (eight different bars you can switch between or chain).

- **How long:** each track is 16, 32, 64 or 128 steps (the buttons beside the pads). The top screen changes with it: 16 is the ring of stones, 32 the village (houses light up), 64 the castle's ring wall seen from above (a torch on every merlon), 128 the citadel on its hill (eight towers of sixteen windows, climbing). Tracks of different lengths run side by side; the scene loops at the longest. The pads show sixteen steps at a time: tap WHICH SIXTEEN, or hold A and press ◀▶.
- **Light a stone** by tapping a pad (or the stone). The step is then "in hand": the d-pad enchants it. ▲▼ octave, ▶ repeats (×2 ×3 ×4 inside the step), ◀ chance (75, 50, 25 %). B removes it.
- **Dice** (Y) writes a pattern that suits the track. **♥ DRUMS** writes all four drums at once.
- **Keys and capture:** A turns the pads into keys (the scale of the song; for drums, the four drums). Play over the loop, on the pads or on the FM-1's own keys, and press X: whatever you played in the last bar lands on the stones.
- **Scenes:** L1 / R1 (or the row of eight) change scene at the next bar line. COPY SCENE copies this bar to the next empty scene and takes you there. CHAIN plays the filled scenes one after another.
- **Your own samples:** SONG · SAMPLES on the top screen, pick a file, pick the track, LOAD. A drum track holds one sample; a voice track plays the sample across the scale. SOUND on the bottom screen has the same door (LOAD MY SAMPLE / MY SAMPLE).
- **Each voice** can be the Thor's synth, your sample, or **the FM-1** over USB MIDI (SOUND page). With a step in hand, a key on the FM-1 names its note.
- **The forge** (FORGE page): Crystallise from Nice Crystal 333, standing on its own. Put a sample on its anvil (a file, or one already in the song), choose what it becomes (the song's key or its own, 1 to 8 bars, depth 1 to 6) and strike: the hammer comes down and the sample becomes a loop in the song's key and tempo, built from one to three layers of grains with their own sequences. HEAR IT plays the loop, in step with the ring if it is running. Nothing touches your tracks until you choose PUT ON A TRACK. HAMMER makes a new loop, DEEPER a stranger one, RESHAPE keeps the loop and applies the dials (filter, grain size, attack, body, space, drive, bass, sub, punch, gate). Every strike works from the anvil's sample and is kept as a file in the takes folder. **One bar at a time:** tap a bar under the forge (or BAR 1…8 on the bottom screen) and the dials are that bar's alone: grains, grain size, pitch, filter, space, drive, level, reverse, freeze, or silence it. A dial that says AUTO is left to the forge; bars you have not touched keep what the forge rolled. RESHAPE renders the same loop with your bars changed.
- **Heartstring** (♥ ROOM): the chain-reaction groove machine. SEND writes its four bars onto the stones as 64 steps of kick, clap, hat, perc, bass and stab.
- **The rice bag** (RICE page): the grain engine of Nice Crystal 333. LIVE listens to the FM-1 over USB and keeps the last seconds on a tape; the window (POSITION, LENGTH) picks a slice and grains are thrown from it. Tap to GRAB what was just played, or LOAD a sample. The FM-1's keys play the grains as eight voices. New here: IN TIME (grains per beat, locked to the tempo), IN KEY (random pitch jumps in octaves only), and DUCK to the kick. The top screen is the granary: the sound runs out of the great sack along the floor as heaps of rice, the window is roped off in gold, every grain sounding is a grain of rice in the air, and the rice looks finer or coarser with SIZE. Drag along it to slide the window.
- **If a screen is cut off:** tap FIT on the top screen (it also appears by itself the first time). A gold frame is drawn at the very edge of the picture; tap SMALLER until you can see all four sides.
- **GROOVE page:** swing, tempo, key and scale, a level for every track, and the sidechain: DUCK ALL TO KICK, or choose track by track, choose how deep, and choose which track the others duck to.
- **FX and MASTER pages:** the effects of the selected track, and the master with its loudness meter and export.

| Button | Does |
|---|---|
| D-pad ▲▼ | next / previous track (with a step in hand: octave) |
| D-pad ◀▶ | the note new steps get (with a step in hand: chance / repeats) |
| A | pads are steps / pads are keys (hold A + ◀▶: the next or last sixteen steps) |
| B | remove the step in hand, otherwise mute the track |
| X | capture the last bar you played |
| Y | dice |
| L1 / R1 | previous / next scene, at the bar line |
| L2 / R2 | filter and stutter while held |
| START | play / stop |
| SELECT | the bottom screen's next page: PADS, SOUND, GROOVE, FX, FORGE, RICE, MASTER (there the d-pad picks and turns dials, B resets one) |
| Left stick click | the click (metronome) |
| Right stick click | undo |
| Left stick + A | a pointer for anything on the top screen |

How it is stored: a ring song is an ordinary song file. Scene s lives in bars s×8 to s×8+8. Track t, scene s is block s of track t (1, 2, 4 or 8 bars), laid end to end to fill those bars; a scene plays as a loop as long as its longest track. Export plays each scene that has anything in it once, in order. Repeats are several notes inside one step; chance is a fifth number on a note. Songs made before the ring still open, in the old timeline view.

## Getting your samples on
Plug the Thor into the Mac, copy sample folders into the Thor's `Music` folder, then open SONG · SAMPLES on the top screen. WAV, AIFF, MP3, FLAC, OGG and M4A load.

## Layout
- `app/src/main/cpp/engine` — the audio engine (C++): instruments, sequencer, effects, master, the grain engine (`sm_crystal.h`) and the forge (`sm_forge.h`)
- `app/src/main/cpp/native.cpp` — audio in and out (Oboe) and the bridge to the app
- `app/src/main/java` — the app: screens, buttons, MIDI, files, projects, export
- `app/src/main/assets/ui` — what the two screens show
- `app/src/main/assets/*.smx` — the demo song and the blank song (made by `tools/make_ring.js`)
- `enginetest/host.cpp` — runs the engine on a computer: `host test song.smx out.wav`
- `tools/dev.js` — previews both screens in a browser against the real engine
- `tools/layout_check.py` — opens every screen and reports clipped, off-screen or overlapping text
