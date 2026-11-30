# STRING-R · the riff deck for the AYN Thor

A small, friendly DAW for the Thor's two screens, laid out the way the PlayStation music-maker games were: **your riffs down the left, the song as channels of bars, bar numbers underneath**. You load your own loops and one-shots; the app measures them, matches them to the song's tempo and key, and you paste them onto the grid.

Alpha 0.20. Every push builds an APK; get it under **Releases → latest → StringerMax.apk**, open it on the Thor and install. This version has been tested on a computer against the real audio engine, not yet on a Thor: expect things to fix.

The earlier app (the Ring, the forge, the rice room) ends at commit `5983ef6`.

## The top screen: the song. No touch, just the buttons

| Button | In the song | In the riff list |
|---|---|---|
| D-pad | move the cursor: channels up and down, bars left and right. Left from bar 1 goes to the riff list | choose a riff. Right goes back to the song |
| A | paste the chosen riff at the cursor. The cursor moves on by the riff's length, so A A A A lays four in a row | the riff's menu (or load a sample into an empty slot) |
| B | delete the block under the cursor | back to the song |
| X | pick up the riff under the cursor (it becomes the chosen one). On an empty bar: hear the chosen riff | hear the riff |
| Y | the menu | the riff's menu |
| L1 / R1 | previous / next riff | the same |
| START | play from the cursor's bar / stop | the same |
| SELECT | between the song and the riff list | the same |
| Left stick click | cursor to bar 1, or to the end of the song | |
| Right stick click | undo | |
| L2 / R2 | four bars back / on | four riffs up / down |

**The menu (Y)** is worked with the d-pad: ▲▼ to move, ◀▶ to change a value (L1 R1 change tempo, transpose and level in big steps), A to choose, B to go back. It holds: load a sample, this riff's settings, play from bar 1, tempo, key, major or minor, swing, loop from the cursor (1 to 16 bars), metronome, bars (copy, paste, insert, remove, clear a channel), undo and redo, the song (save, open, new, export) and fitting the picture to the screen.

**Loading a sample:** Y → LOAD A SAMPLE. Folders open with A, B goes back up, X plays the file under the bar, A loads it. It goes into the chosen slot if that is empty, otherwise into the first empty one. There are 16 slots. A folder of **starter sounds** (loops at 130 BPM in A minor and a few one-shots, all made for this app) comes with it.

## What happens when a sample is loaded

- **How long it is.** A sound shorter than about a second is a **one-shot**. Anything else is a **loop**, and its length is rounded to 1, 2, 4, 8 or 16 bars at the song's tempo. The first loop into an empty song sets the song's tempo (a number in the file's name, like `Break 170.wav`, is believed first). Later loops are stretched to the song.
- **What key it is in.** The app listens to which of the twelve notes sound in the sample. A key written in the file's name (`Am`, `F#m`, `C maj`, `D minor`) is believed if the sound agrees with it. Drums (by name: kick, snare, hat, clap, perc, break …) and sounds with no clear pitch get no key and are never moved. The first sample with a key sets the song's key.
- **Its level.** Quiet samples are brought up, hot ones down.

After that, **changing the song's tempo or key moves every riff with it**. A riff whose key was *heard* is fitted to the song's key by its notes; a riff whose key was *told* (by its name or by you) is moved the textbook distance. Each riff can instead keep its own key, be transposed by hand, play at **tape** speed (pitch follows tempo) rather than **stretch** (pitch stays), be reversed, be a loop or a one-shot whatever the app guessed, and be 1 to 16 bars long.

A loop that already fits the tempo and needs no key change is played untouched. Starting the song in the middle of a long loop picks the loop up where it would have been.

## The bottom screen: the chosen riff. Touch

- **RIFF** the wave, replace the sample, loop or one-shot, length ÷2 ×2, its key, song key or own key, transpose, stretch or tape, colour, level, pan, gain, start and end trim, fades, reverse, mute, solo.
- **STEPS** (one-shots) sixteen steps in a bar, four patterns A to D for each one-shot. Tap to put a hit, tap a hit to select it and set its pitch and how hard it hits. LOOP IT plays the pattern round while you work. The pattern you are on is the one A pastes.
- **EFFECTS** on the chosen riff: low cut, high cut, resonance, drive, crush, pitch shift, three-band EQ, echo and reverb sends, auto-tune to the song key, and ducking under another riff (choose which, usually the kick).
- **MIXER** all sixteen riffs: level, mute, solo.
- **MASTER** one-tap finishes for the whole song, loudness in LUFS, the echo and the room every riff sends to, export.
- **SONG** name, save, open, new, tempo (with tap), key, swing, export the song or each riff as its own WAV (24-bit, to Music / StringerMax).

If the picture is cut off at an edge of either screen, a gold frame appears the first time: on the top screen press ▼ until all four sides show, then A; on the bottom screen tap SMALLER, then DONE.

## Building and testing

- `.github/workflows/build.yml` builds the APK on every push to `main` and publishes it to the `latest` release.
- The audio engine is plain C++ in `app/src/main/cpp/engine` and also runs on a computer:
  `g++ -std=c++17 -O2 -Iapp/src/main/cpp/engine enginetest/host.cpp -o /tmp/smhost`
- `node tools/dev.js` serves the two screens at `http://localhost:8377/top.html` and `/bottom.html` against that engine; the starter sounds are loaded for real, other files are pretend.
- `python3 tools/deck_check.py` listens to the engine: stretched loops stay in time and in pitch, moved riffs land on the right note, a loop joined half-way sounds at once.
- `python3 tools/layout_check.py [worst]` opens every screen and pop-up and reports text that is cut off, off the screen or overlapping.
- `enginetest/fuzz.cpp` throws random commands at the engine under the address sanitizer.
- `node tools/make_deck.js` writes the empty song; `python3 tools/make_starter.py` makes the starter sounds.

The interface is `app/src/main/assets/ui`: `deck.js` (what both screens share: measuring samples, keys, tempo), `deck_top.js`, `deck_bottom.js`, `deck.css`, on top of `core.js` (the bridge to the engine).
