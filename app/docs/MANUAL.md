# BODHI

BODHI turns the M-VAVE FM-1 into a chanting monk. Its voice is MonkSynth's formant-wave-function (FOF) singer, an
open-source take on AudioNerdz's Delay Lama. It plays one voice: the last key you hold sings, and it glides between
notes. Press a key harder and the vowel opens.

![BODHI singing: the name and preset at the top, the note on the right, the monk with his mouth open, and the VOICE page's four knobs](img/screen-playing.png "BODHI singing")

---

## 1. Install

Install BODHI from [The Firmware Hub](https://thefirmwarehub.com/#fw-bodhifm1) in Chrome or Edge: Connect FM-1,
then Install on its card. The repository's README has the command-line install and what BODHI does with other
firmwares' saved data. To go back, install another firmware from The Firmware Hub, or M-VAVE's official firmware
with their updater.

## 2. The screen

- **The top line** shows BODHI, the preset last loaded and, while a note sings, the note. At rest it shows the octave.
- **The monk** opens his mouth with the sound and rounds it as the vowel moves. Each preset has its own monk:
  RABTEN meditates in saffron, DORJE frowns in maroon, JAMYANG wears sunglasses, NGAWANG's eyes glance about and
  look up for high notes, TINLEY has spiral eyes, a third eye and a rainbow robe, and MONASTARY's abbot wears the
  yellow crested hat and his prayer beads.
- **The stars** fly out of the monk's head. ECHO sets how many there are, and the sound sets how fast they go. With
  ECHO high they keep racing while the echoes ring out.
- **The choir:** with MONKS above 1, the others sing behind him, and a psychedelic aura ripples out around them,
  brighter as they sing louder. SPREAD gives the choir different head sizes.
- **The page** shows the name of the page and its four knobs, K1 to K4. Each knob shows its value from 0 to 100,
  with a bar. A knob you turn is lit for a moment.

## 3. Controls

| Control | What it does |
| --- | --- |
| Keys | Sing. The last key held wins; let it go and the monk returns to the key still held |
| Key pressure | Opens the vowel beyond the VOWEL knob, as far as PRESSURE allows |
| OCT- / OCT+ | The octave, -2 to +2 |
| SELECT | VOWEL, on every page: the original's XY pad, up and down |
| ALGO | HEAD, on every page: the size of the monk's head, from deep to high |
| PRESET | The factory monks: RABTEN, DORJE, JAMYANG, NGAWANG, TINLEY, MONASTARY |
| HOME, EDIT, ENV, FX, GLO | The page that K1 to K4 set (below) |
| SAVE | Store the settings. SAVE is lit while they have changed |
| PLAY | Silence: every note off, the echo emptied |
| MASTER | The volume |

### The pages

| Button | Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| HOME | VOICE | VOWEL | HEAD | GLIDE | ECHO |
| EDIT | BREATH | VIBRATO | VIB RATE | BREATH | PRESSURE |
| ENV | ENVELOPE | ATTACK | DECAY | SUSTAIN | RELEASE |
| FX | ECHO | ECHO | ECHO TIME | LEVEL | HEAD |
| GLO | CHOIR | MONKS | DETUNE | SPREAD | GLIDE |

- **GLIDE** is how slowly the monk slides from one note to the next.
- **BREATH** is the air in the voice.
- **ATTACK, DECAY, RELEASE** take 0 to 5 seconds at 100. With SUSTAIN at 100 and the rest at 0, the voice starts and
  stops at once, as Delay Lama's did.
- **ECHO** is how much goes into the stereo echo. **ECHO TIME** goes from a short slap to about 0.8 seconds.
- **MONKS** is how many sing together (1 to 4). **DETUNE** spreads their pitches by up to 50 cents. **SPREAD**
  gives each one a different head.

## 4. Saving

SAVE stores everything: every knob, the octave, the preset name and the page. The settings come back when the FM-1
is switched on. Loading a preset changes the knobs but saves nothing until you press SAVE.

## 5. MIDI and audio

The keys go out over USB-MIDI on channel 1 as notes and key pressure. BODHI plays what comes in over USB and the TRS
jack, on any channel:

| Message | What it does |
| --- | --- |
| Note on / off | Sings, the same as the keys |
| Pitch bend | The vowel, as Delay Lama mapped its pitch wheel |
| Channel pressure, key pressure | Opens the vowel, the same as key pressure |
| CC 1 | VIBRATO |
| CC 5 | GLIDE |
| CC 7 | LEVEL |
| CC 12 | ECHO |
| CC 13 | HEAD |
| CC 123 | All notes off |

Over USB, the FM-1 is also an audio device: a computer can record BODHI.

## 6. The screen reader

BODHI works with the FM-1 Screen Reader. It reads each change as you make it, and the whole screen when it
starts listening.
