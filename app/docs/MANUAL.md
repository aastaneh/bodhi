# BODHI

BODHI turns the M-VAVE FM-1 into a chanting monk. Its voice is MonkSynth's formant-wave-function (FOF) singer, an
open-source take on AudioNerdz's Delay Lama. It plays one voice: the last key you hold sings, and it glides between
notes. Press a key harder and the vowel opens.

Behind him, other monks hold a **drone** on the scale's root, and **scale lock** keeps every key in a scale: the
pentatonics, Japan's *in* and *yo*, ragas and maqam Hijaz. Play the chant over the drone.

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
- **The drone's monks** hum behind him while the drone is on, and the aura breathes slowly with them.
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
| HOME, EDIT, ENV, FX, GLO, LFO, ARP | The page that K1 to K4 set (below) |
| SAVE | Store the settings. SAVE is lit while they have changed |
| PLAY | The drone: press to stop it (it fades out) or start it again (it swells in). PLAY is lit while it sings. Hold PLAY for silence: every note off, the echo emptied |
| MASTER | The volume |

### The pages

| Button | Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- |
| HOME | VOICE | VOWEL | HEAD | GLIDE | ECHO |
| EDIT | BREATH | VIBRATO | VIB RATE | BREATH | PRESSURE |
| ENV | ENVELOPE | ATTACK | DECAY | SUSTAIN | RELEASE |
| FX | ECHO | ECHO | ECHO TIME | LEVEL | HEAD |
| GLO | CHOIR | MONKS | DETUNE | SPREAD | GLIDE |
| LFO | SCALE | SCALE | ROOT | DRONE | D.LEVEL |
| ARP | DRONE | DRONE | D.VOWEL | D.OCTAVE | D.LEVEL |

- **GLIDE** is how slowly the monk slides from one note to the next.
- **BREATH** is the air in the voice.
- **ATTACK, DECAY, RELEASE** take 0 to 5 seconds at 100. With SUSTAIN at 100 and the rest at 0, the voice starts and
  stops at once, as Delay Lama's did.
- **ECHO** is how much goes into the stereo echo. **ECHO TIME** goes from a short slap to about 0.8 seconds.
- **MONKS** is how many sing together (1 to 4). **DETUNE** spreads their pitches by up to 50 cents. **SPREAD**
  gives each one a different head.

### Scale lock

**SCALE** picks a scale and **ROOT** its first note. Every key then sings the nearest note of the scale at or below
it, so a key outside the scale repeats the one under it. MIDI notes coming in are locked the same way. OFF plays
every key as it is.

| SCALE | From C | Where it comes from |
| --- | --- | --- |
| MAJ PENT | C D E G A | China's *gong* mode, folk songs across Asia |
| MIN PENT | C E♭ F G B♭ | Tibetan and Himalayan folk songs, the blues |
| IN | C D♭ F G A♭ | Japan: the *miyako-bushi* of the koto and shamisen |
| YO | C D F G A | Japan: folk songs and Buddhist chant |
| BHAIRAV | C D♭ E F G A♭ B | India: the raga of dawn, solemn and devotional |
| MALKAUNS | C E♭ F A♭ B♭ | India: a midnight raga, deep and meditative |
| YAMAN | C D E F♯ G A B | India: an evening raga, luminous |
| BHAIRAVI | C D♭ E♭ F G A♭ B♭ | India: a tender, devotional raga, often the last of a concert |
| HIJAZ | C D♭ E F G A♭ B♭ | The Middle East's maqam Hijaz |

### The drone

The drone is two more monks, singing on ROOT for as long as it is on. **DRONE** is OFF, ROOT (one monk), or the root
with the fifth, the fourth or the octave above it (+5TH, +4TH, +OCT). **D.OCTAVE** puts the root at C2, C3 or C4
(LOW, MID, HIGH). **D.VOWEL** is the drone's own vowel: low for a closed hum under an open chant. **D.LEVEL** is its
volume. It takes the voice's HEAD, BREATH and VIBRATO, comes in and fades out over a few seconds, and goes through
the echo with the voice. Changing ROOT glides it to the new note. PLAY stops and starts it, and it is on when
BODHI starts.

## 4. Saving

SAVE stores everything: every knob (the scale and the drone too), the octave, the preset name and the page. The settings come back when the FM-1
is switched on. Loading a preset changes the knobs but saves nothing until you press SAVE. Each preset has its own
scale and drone: RABTEN sings raga Malkauns over a low fifth, DORJE a minor pentatonic over a deep root, JAMYANG
the *yo* scale on D, NGAWANG the *in* scale on E over a fourth, TINLEY raga Yaman, and MONASTARY raga Bhairav.
Settings saved by BODHI 0.1 are kept, with the preset's scale and drone added.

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
