# BODHI

BODHI turns the M-VAVE FM-1 into a chanting monk. Its voice is MonkSynth's formant-wave-function (FOF) singer, an
open-source take on AudioNerdz's Delay Lama. It plays one voice: the last key you hold sings, and it glides between
notes. Press a key harder and the vowel opens.

Behind him, other monks hold a **drone** on the scale's root, and **scale lock** keeps every key in a scale: the
pentatonics, Japan's *in* and *yo*, ragas and maqam Hijaz. A monastery's **ritual percussion** keeps time, sparsely:
the big *nga* drum, the *silnyen* cymbals and the *drilbu* bell. Play the chant over the drone and the ritual.

![BODHI singing: the name and preset at the top, the note on the right, the monk with his mouth open between two drone monks, and the VOICE page's four knobs](img/screen-playing.png "BODHI singing")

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
- **The drone's monks** hum behind him while the drone is on, and the aura breathes slowly with them. They rise in
  and sink away as the drone swells and fades.
- **The ritual:** each drum stroke sends a saffron shockwave out of the monk, each clash of the cymbals a white ring
  and a rush of stars, and the bell a slow ring of golden sparks round his head.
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
| HOME, EDIT, ENV, FX, GLO, LFO, ARP, REC | The page that K1 to K4 set (below) |
| SAVE | Store the settings. SAVE is lit while they have changed |
| PLAY | The ceremony, the drone and the ritual together: press to stop it (the drone fades out, the ritual closes with a cadence) or start it again. PLAY is lit while it plays. Hold PLAY for silence: every note off, the echo emptied |
| SEL + PLAY | HOLD: hold SEL and press PLAY. The note stays after you let go of its key, and the next key takes over. SEL is lit while HOLD is on; SEL + PLAY again lets the note go. Holding PLAY for silence also ends a held note |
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
| REC | RITUAL | PATTERN | TEMPO | ROLL | PERC |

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

### The ritual

In a Tibetan monastery, only drums and cymbals play while the monks chant: the cymbals lead, the drum follows, and
the hand bell marks the start of a section. BODHI synthesizes three of them:

- **The nga**, the large double-headed frame drum, struck with a curved stick.
- **The silnyen**, the flatter cymbals of the Nyingma and Kagyu schools, struck horizontally. A soft stroke swells
  instead of crashing.
- **The drilbu**, the hand bell. Its two lowest partials beat slowly as it rings.

The ritual isn't a drum machine's grid. It plays in cycles of 16 beats, mostly with single strokes, **cadences** (a
clash of the cymbals with the drum) and **rolls**: the cymbals struck faster and softer, like a bouncing ball,
closing a cycle and landing on the next one's cadence. Nothing is quite on the beat or quite as loud as the last
stroke, and it is kept sparse so the monks stay in front.

| PATTERN | What it plays |
| --- | --- |
| OFF | Nothing: the drone alone |
| CADENCE | The sparest: a cadence opens each cycle, and the drum strikes once at its middle |
| PULSE | The drum every second beat, a soft swell of the cymbals halfway |
| HEARTBEAT | The drum's double beat every four beats, the second softer and sooner |
| ROLLS | The drum every four beats, and a roll of the cymbals closing every cycle |
| BELL | The bell opens each cycle and rings again halfway, the drum softly between |

**TEMPO** is 30 to 90 beats a minute: ritual music is slow. **ROLL** is how often a roll closes a cycle, and how long
it is (ROLLS always has one). **PERC** is the percussion's volume. PLAY starts the ritual with the drone, and
stopping it plays a last cadence. The drone and the ritual have their own settings: DRONE OFF leaves the ritual alone,
PATTERN OFF the drone alone.

## 4. Saving

SAVE stores everything: every knob (the scale and the drone too), the octave, the preset name and the page. The settings come back when the FM-1
is switched on. Loading a preset changes the knobs but saves nothing until you press SAVE. Each preset has its own
scale, drone and ritual: RABTEN sings raga Malkauns over a low fifth to slow cadences, DORJE a minor pentatonic over
a deep root to a heartbeat, JAMYANG the *yo* scale on D with the bell, NGAWANG the *in* scale on E over a fourth
with rolls, TINLEY raga Yaman to a pulse, and MONASTARY raga Bhairav with rolls. Settings saved by BODHI 0.1 and 0.2
are kept, with what they didn't have taken from their preset.

## 5. MIDI and audio

The keys go out over USB-MIDI on channel 1 as notes and key pressure. BODHI plays what comes in over USB and the TRS
jack, on any channel but 10:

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
| CC 123 | All notes off, and the echo emptied (as holding PLAY) |

Notes on **channel 10** play the ritual's instruments, by the General MIDI drum map, with their velocity: 35, 36,
41 and 43 the nga; 49, 52, 55 and 57 a clash of the silnyen; 51 and 59 a soft stroke of the silnyen; 53, 80 and 81
the drilbu.

Over USB, the FM-1 is also an audio device: a computer can record BODHI. It is not a speaker for the computer:
plugging it in never sends the computer's sound to it.

## 6. The screen reader

BODHI works with the FM-1 Screen Reader. It reads each change as you make it, and the whole screen when it
starts listening.
