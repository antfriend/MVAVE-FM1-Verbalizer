# Verbalizer phonemes TTDB

Every sound the Verbalizer's voice is given: the phonemes a PHONEME knob reaches, the sounds the added consonants and words are made of, and the 24 words of Words mode. This file is the source of `engine/voice_tables.h`: change a value here and run `python tools/phonemes.py`, which checks the file and writes the header. Never edit the header.

On the globe the vowels, glides and liquids sit in the north, placed by their formants as on a vowel chart (close vowels north, front vowels west); the consonants sit in the south in rows by manner and columns by place; the words run along the equator. A record keeps the place it was given when it was made, even if its sound is retuned later (TTDB-RFC-0004 §4).

```mmpdb
db_id: ttdb:verbalizer:phonemes:v1
db_name: "Verbalizer phonemes"
coord_increment:
  lat: 1
  lon: 1
collision_policy: southeast_step
timestamp_kind: unix_utc
umwelt:
  umwelt_id: umwelt:verbalizer:voice:v1
  role: phoneme_table
  perspective: "The Verbalizer's voice: the targets its vocal tract is given, as the engine sends them."
  scope: "The phonemes on a PHONEME knob (0-36), the sounds the added consonants and words are made of, and the words of Words mode. Not the tract itself (engine/vocal_tract.c), nor the knobs' other meanings (docs/controls.md)."
  constraints:
    - "This file is the source of engine/voice_tables.h, which tools/phonemes.py writes from it. Edit here, run the tool, never edit the header."
    - "Values are as authored: formants and the nasal notch in Hz (HZ() makes the tract's 19.53 Hz units), frication in Hz (HZ2(), 39.06 Hz units), levels as the engine uses them. Table vowels stay in Hz; voice.c converts them."
    - "Machine lines start with a bold kind: **PHONEME**, **VOWEL**, **TABLE_VOWEL**, **SOUND**, **WORD**, **STEP**; each then has key:value fields. Everything else is prose."
    - "values:code marks a sound made by voice.c's code (silence, FORMANT, noise, blah, sustained ah): it is described here and its numbers are in the code."
    - "[ew] conf says how settled a sound is by ear: 230 as the original instrument had it; 200 the original's values with the port's correction, or the port's own and checked on the FM-1; 110 added in the port, checked on spectrograms and balanced for loudness, not yet tuned by ear; 90 added and not yet heard on the FM-1."
  globe:
    frame: "vowel_chart"
    origin: "No sound: F1 800 Hz, F2 1500 Hz, at the centre of the vowel chart's bottom edge."
    mapping: "Vowels, glides and liquids: lat = floor((800 - F1) / 10), lon = floor((1500 - F2) / 10), F1 and F2 in Hz. Consonants: lat by manner (nasal -20, stop -35, fricative -50, breath -65, silence -80), lon by place (labial -40, labiodental -25, alveolar 0, postalveolar 15, velar 35, glottal 55, none 70). Words: lat 0, lon = -120 + 10 x the word's number. Silence at lat -85, FORMANT at lat 85."
    note: "A record keeps its place when its sound is retuned (TTDB-RFC-0004 §4). Collisions step north-east (southeast_step)."
cursor_policy:
  max_preview_chars: 240
  max_nodes: 24
typed_edges:
  enabled: true
  syntax: "type>@TARGET_ID"
  note: "uses>: a word is made of that sound (one edge per sound, whatever the number of steps). derived_from>: the sound has the target's formants, value for value."
```

```cursor
selected:
  - @LAT0LON-120
preview:
  @LAT0LON-120: "blah: the original instrument's one word, phoneme 34 and Words mode's word 0."
```

---

@LAT-85LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## silence

*The voice, breath and hiss off. The formants stay where they were.*

**PHONEME** number:0,2 enum:SILENCE screen:OFF values:code

- **Class:** silence
- Phonemes 0 and 2; 1 was a silence too in the original. Also the fade that ends every release.
- Made in `voice.c` (`bEEt_to_silence`).

---

@LAT85LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## FORMANT

*Whatever the Formant pages make: f1–f4, breath, the nasal branch and frication from the Formants mode's knobs.*

**PHONEME** number:1 enum:FORMANT screen:FORMANT values:code

- **Class:** pass-through
- Added in the port (1.4.0), where the original had a second silence. The FM-1 lists it last, after G; with no Formants knobs (on the desktop) it is the neutral vowel.
- Made in `voice.c` (`formant_shape`). Checked on the FM-1, 2026-12-14.

---

@LAT27LON55 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## soap

*The vowel in soap.*

**PHONEME** number:3 enum:SOAP screen:SOAP
**VOWEL** f1_hz:530 f2_hz:950 f3_hz:2400 f4_hz:3200 aa:0

- **Class:** vowel
- As `Voice.spin` has it.

---

@LAT49LON-50 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## beet

*The vowel in beet, breathy.*

**PHONEME** number:4 enum:BEET screen:BEET
**VOWEL** f1_hz:310 f2_hz:2000 f3_hz:3100 f4_hz:3700 aa:3

- **Class:** vowel
- As `Voice.spin` has it.

---

@LAT7LON-20 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## hat

*The vowel in hat.*

**PHONEME** number:5 enum:HAT screen:HAT
**VOWEL** f1_hz:730 f2_hz:1700 f3_hz:2500 f4_hz:3400 aa:0

- **Class:** vowel
- As `Voice.spin` has it.

---

@LAT5LON45 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## hot

*The vowel in hot.*

**PHONEME** number:6 enum:HOT screen:HOT
**VOWEL** f1_hz:750 f2_hz:1050 f3_hz:2400 f4_hz:3200 aa:0

- **Class:** vowel
- As `Voice.spin` has it.

---

@LAT22LON30 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## borrow

*The rr in borrow.*

**PHONEME** number:7 enum:BORROW screen:RR
**VOWEL** f1_hz:580 f2_hz:1200 f3_hz:1500 f4_hz:4700 aa:0

- **Class:** liquid
- As `Voice.spin` has it.

---

@LAT24LON65 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## ball

*The ll in ball.*

**PHONEME** number:8 enum:BALL screen:BALL
**VOWEL** f1_hz:560 f2_hz:850 f3_hz:2600 f4_hz:3600 aa:0

- **Class:** liquid
- As `Voice.spin` has it.

---

@LAT52LON-54 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## ee

*ee as the original's vowel table has it.*

**PHONEME** number:9 enum:EE screen:EE
**TABLE_VOWEL** index:0 f1_hz:280 f2_hz:2040 f3_hz:3040 f4_hz:3600

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT35LON-56 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## i

*i as the original's vowel table has it.*

**PHONEME** number:10 enum:I screen:I
**TABLE_VOWEL** index:1 f1_hz:450 f2_hz:2060 f3_hz:2700 f4_hz:3570

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT25LON-45 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## e

*e as the original's vowel table has it.*

**PHONEME** number:11 enum:E screen:E
**TABLE_VOWEL** index:2 f1_hz:550 f2_hz:1950 f3_hz:2600 f4_hz:3400

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT10LON-30 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## a

*a as the original's vowel table has it.*

**PHONEME** number:12 enum:A screen:A
**TABLE_VOWEL** index:3 f1_hz:700 f2_hz:1800 f3_hz:2550 f4_hz:3400

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT2LON40 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## o

*o as the original's vowel table has it.*

**PHONEME** number:13 enum:O screen:O
**TABLE_VOWEL** index:4 f1_hz:775 f2_hz:1100 f3_hz:2500 f4_hz:3500

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT22LON60 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## oh

*oh as the original's vowel table has it.*

**PHONEME** number:14 enum:OH screen:OH
**TABLE_VOWEL** index:5 f1_hz:575 f2_hz:900 f3_hz:2450 f4_hz:3500

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT37LON50 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## foot

*foot as the original's vowel table has it.*

**PHONEME** number:15 enum:FOOT screen:FOOT
**TABLE_VOWEL** index:6 f1_hz:425 f2_hz:1000 f3_hz:2400 f4_hz:3500

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT52LON65 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## boot

*boot as the original's vowel table has it.*

**PHONEME** number:16 enum:BOOT screen:BOOT
**TABLE_VOWEL** index:7 f1_hz:275 f2_hz:850 f3_hz:2400 f4_hz:3500

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT24LON30 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## r

*r as the original's vowel table has it.*

**PHONEME** number:17 enum:R screen:R
**TABLE_VOWEL** index:8 f1_hz:560 f2_hz:1200 f3_hz:1500 f4_hz:3050

- **Class:** liquid
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT24LON68 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## l

*l as the original's vowel table has it.*

**PHONEME** number:18 enum:L screen:L
**TABLE_VOWEL** index:9 f1_hz:560 f2_hz:820 f3_hz:2700 f4_hz:3600

- **Class:** liquid
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT10LON20 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:200
rev:0
sal:0
touched:1797465600
[/ew]

## uh

*uh as the original's vowel table has it.*

**PHONEME** number:19 enum:UH screen:UH
**TABLE_VOWEL** index:10 f1_hz:700 f2_hz:1300 f3_hz:2600 f4_hz:3100

- **Class:** vowel
- The table's Hz as `Voice.spin` has them, converted as phonemes 3–8 are. The original divided by 12 and let the byte wrap, so it sounds different from the original instrument (`docs/phonemes.md`).

---

@LAT-50LON70 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## noise

*Hiss at about 7.8 kHz over a neutral vowel.*

**PHONEME** number:20 enum:NOISE screen:NOISE values:code

- **Class:** fricative
- In the original, 20–33 and 36 were all this noise. Made in `voice.c` (`play_the_key`).

---

@LAT-20LON-40 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## m

*Voice, with the nasal notch at 1000 Hz.*

**PHONEME** number:21 enum:M screen:M
**SOUND** id:M slot:0 f1_hz:250 f2_hz:1100 f3_hz:2200 f4_hz:3300 voice:36 aa:0 fa:0 ff_hz:0 na:255 nf_hz:1000

- **Class:** nasal, labial
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-20LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## n

*Voice, with the nasal notch at 1500 Hz.*

**PHONEME** number:22 enum:N screen:N
**SOUND** id:N slot:1 f1_hz:250 f2_hz:1500 f3_hz:2600 f4_hz:3400 voice:36 aa:0 fa:0 ff_hz:0 na:255 nf_hz:1500

- **Class:** nasal, alveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-20LON35 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ng

*Voice, with the nasal notch at 3000 Hz.*

**PHONEME** number:23 enum:NG screen:NG
**SOUND** id:NG slot:2 f1_hz:250 f2_hz:2100 f3_hz:2700 f4_hz:3400 voice:28 aa:0 fa:0 ff_hz:0 na:255 nf_hz:3000

- **Class:** nasal, velar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT51LON89 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## w

*Voice, close and rounded: a glide.*

**PHONEME** number:24 enum:W screen:W
**SOUND** id:W slot:3 f1_hz:290 f2_hz:610 f3_hz:2150 f4_hz:3300 voice:11 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** glide
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT54LON-70 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## y

*Voice, close and front: a glide.*

**PHONEME** number:25 enum:Y screen:Y
**SOUND** id:Y slot:4 f1_hz:260 f2_hz:2200 f3_hz:3100 f4_hz:3700 voice:40 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** glide
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-65LON55 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## h

*Breath only.*

**PHONEME** number:26 enum:H screen:H
**SOUND** id:H slot:5 f1_hz:500 f2_hz:1500 f3_hz:2500 f4_hz:3500 voice:0 aa:30 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** breath, glottal
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-50LON-25 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## f

*A weak hiss at 7500 Hz, with a little breath.*

**PHONEME** number:27 enum:F screen:F
**SOUND** id:F slot:6 f1_hz:400 f2_hz:1100 f3_hz:2400 f4_hz:3500 voice:0 aa:4 fa:7 ff_hz:7500 na:0 nf_hz:0

- **Class:** fricative, labiodental
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-50LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## s

*Hiss at 6200 Hz.*

**PHONEME** number:28 enum:S screen:S
**SOUND** id:S slot:7 f1_hz:300 f2_hz:1700 f3_hz:2600 f4_hz:3500 voice:0 aa:0 fa:13 ff_hz:6200 na:0 nf_hz:0

- **Class:** fricative, alveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-50LON15 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## sh

*Hiss at 2700 Hz.*

**PHONEME** number:29 enum:SH screen:SH
**SOUND** id:SH slot:8 f1_hz:300 f2_hz:2000 f3_hz:2500 f4_hz:3400 voice:0 aa:0 fa:15 ff_hz:2700 na:0 nf_hz:0

- **Class:** fricative, postalveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-49LON-24 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## v

*f with some voice.*

**PHONEME** number:30 enum:V screen:V
**SOUND** id:V slot:9 f1_hz:300 f2_hz:1100 f3_hz:2400 f4_hz:3500 voice:12 aa:3 fa:5 ff_hz:7500 na:0 nf_hz:0

- **Class:** fricative, labiodental
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-49LON1 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## z

*s with some voice.*

**PHONEME** number:31 enum:Z screen:Z
**SOUND** id:Z slot:10 f1_hz:300 f2_hz:1700 f3_hz:2600 f4_hz:3500 voice:17 aa:0 fa:9 ff_hz:6200 na:0 nf_hz:0

- **Class:** fricative, alveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-35LON-40 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## b

*A quiet voiced closure.*

**PHONEME** number:32 enum:B screen:B
**SOUND** id:B slot:11 f1_hz:200 f2_hz:800 f3_hz:2200 f4_hz:3300 voice:8 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** stop, labial
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-35LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## d

*A quiet voiced closure.*

**PHONEME** number:33 enum:D screen:D
**SOUND** id:D slot:12 f1_hz:200 f2_hz:1700 f3_hz:2700 f4_hz:3500 voice:13 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** stop, alveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-35LON35 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## g

*A quiet voiced closure.*

**PHONEME** number:36 enum:G screen:G
**SOUND** id:G slot:13 f1_hz:200 f2_hz:2100 f3_hz:2400 f4_hz:3400 voice:12 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** stop, velar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-80LON0 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## quiet

*Silence inside a word: the voice, breath and hiss off, the formants kept.*

**SOUND** id:QUIET slot:14 formants:keep voice:0 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** silence
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT-34LON1 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## t

*The burst of a t: hiss at 4500 Hz, the formants kept.*

**SOUND** id:T slot:15 formants:keep voice:0 aa:0 fa:20 ff_hz:4500 na:0 nf_hz:0

- **Class:** stop, alveolar
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT53LON-53 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT52LON-54
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ee (word)

*ee as the words sing it.*

**SOUND** id:EE slot:16 f1_hz:280 f2_hz:2040 f3_hz:3040 f4_hz:3600 voice:43 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT36LON-55 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT35LON-56
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ih (word)

*ih as the words sing it.*

**SOUND** id:IH slot:17 f1_hz:450 f2_hz:2060 f3_hz:2700 f4_hz:3570 voice:42 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT26LON-44 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT25LON-45
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## eh (word)

*eh as the words sing it.*

**SOUND** id:EH slot:18 f1_hz:550 f2_hz:1950 f3_hz:2600 f4_hz:3400 voice:39 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT11LON-29 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT10LON-30
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ae (word)

*ae as the words sing it.*

**SOUND** id:AE slot:19 f1_hz:700 f2_hz:1800 f3_hz:2550 f4_hz:3400 voice:38 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT5LON40 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ah (word)

*ah as the words sing it.*

**SOUND** id:AH slot:20 f1_hz:750 f2_hz:1100 f3_hz:2500 f4_hz:3500 voice:25 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT23LON61 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT22LON60
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## oh (word)

*oh as the words sing it.*

**SOUND** id:OH slot:21 f1_hz:575 f2_hz:900 f3_hz:2450 f4_hz:3500 voice:22 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT53LON66 | created:1797465600 | updated:1797465600 | relates:derived_from>@LAT52LON65
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## oo (word)

*oo as the words sing it.*

**SOUND** id:OO slot:22 f1_hz:275 f2_hz:850 f3_hz:2400 f4_hz:3500 voice:23 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT35LON30 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## r (word)

*r as the words sing it.*

**SOUND** id:R slot:23 f1_hz:450 f2_hz:1200 f3_hz:1500 f4_hz:3050 voice:11 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** liquid
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT42LON55 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## l (word)

*l as the words sing it.*

**SOUND** id:L slot:24 f1_hz:380 f2_hz:950 f3_hz:2700 f4_hz:3600 voice:19 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** liquid
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT15LON20 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## uh (word)

*uh as the words sing it.*

**SOUND** id:UH slot:25 f1_hz:650 f2_hz:1300 f3_hz:2600 f4_hz:3100 voice:30 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT20LON60 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## aw (word)

*aw as in saw, the vowel said shorter than ball's.*

**SOUND** id:AO slot:26 f1_hz:600 f2_hz:900 f3_hz:2450 f4_hz:3500 voice:24 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT32LON15 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## er (word)

*The vowel in bird.*

**SOUND** id:RR slot:27 f1_hz:480 f2_hz:1350 f3_hz:1650 f4_hz:3200 voice:26 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT36LON45 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## uu (word)

*The vowel in foot, said short.*

**SOUND** id:UU slot:28 f1_hz:440 f2_hz:1050 f3_hz:2300 f4_hz:3400 voice:27 aa:0 fa:0 ff_hz:0 na:0 nf_hz:0

- **Class:** vowel
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT-34LON-39 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## p (burst)

*The burst of p: a puff of breath with a low hiss.*

**SOUND** id:PP slot:29 formants:keep voice:0 aa:6 fa:14 ff_hz:900 na:0 nf_hz:0

- **Class:** stop
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT-34LON36 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## k (burst)

*The burst of k.*

**SOUND** id:KK slot:30 formants:keep voice:0 aa:0 fa:20 ff_hz:2000 na:0 nf_hz:0

- **Class:** stop
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT-50LON-12 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## th (thin)

*th without voice, as in thin.*

**SOUND** id:TH slot:31 f1_hz:350 f2_hz:1400 f3_hz:2500 f4_hz:3500 voice:0 aa:3 fa:5 ff_hz:6500 na:0 nf_hz:0

- **Class:** fricative
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT-50LON-13 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## dh (this)

*th with voice, as in this.*

**SOUND** id:DH slot:32 f1_hz:300 f2_hz:1400 f3_hz:2500 f4_hz:3500 voice:15 aa:2 fa:3 ff_hz:6500 na:0 nf_hz:0

- **Class:** fricative
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT-50LON16 | created:1798329600 | updated:1798329600 | relates:
[ew]
conf:90
rev:0
sal:0
touched:1798329600
[/ew]

## zh (vision)

*The s in vision; after D, the j in jam.*

**SOUND** id:ZH slot:33 f1_hz:300 f2_hz:2000 f3_hz:2500 f4_hz:3400 voice:14 aa:0 fa:10 ff_hz:2700 na:0 nf_hz:0

- **Class:** fricative
- Added for speech sent over MIDI (`vb_say`, `docs/midi.md`): no built-in word uses it. Not yet tuned by ear.

---

@LAT0LON-120 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## blah

*The original instrument's one word.*

**PHONEME** number:34 enum:BLAH screen:BLAH values:code
**WORD** number:0 screen:BLAH values:code

- **Class:** word
- Phoneme 34 and Words mode's word 0. Made in `voice.c` (`go_blah`), several frames long.

---

@LAT7LON45 | created:1797465600 | updated:1797465600 | relates:
[ew]
conf:230
rev:0
sal:0
touched:1797465600
[/ew]

## sustained ah

*A sustained ah, slightly nasal.*

**PHONEME** number:35 enum:SUSTAIN_AH screen:AH values:code

- **Class:** vowel
- Made in `voice.c` (`go_sustain_ah`).

---

@LAT0LON-110 | created:1797465600 | updated:1797465600 | relates:uses>@LAT54LON-70,uses>@LAT11LON-29,uses>@LAT15LON20
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## yeah

*Words mode's word 1.*

**WORD** number:1 screen:YEAH
**STEP** sound:Y time:25 pitch:0
**STEP** sound:AE time:len50 pitch:0
**STEP** sound:AE time:len40 pitch:0
**STEP** sound:UH time:len40 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-100 | created:1797465600 | updated:1797465600 | relates:uses>@LAT51LON89,uses>@LAT5LON40,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## wow

*Words mode's word 2.*

**WORD** number:2 screen:WOW
**STEP** sound:W time:30 pitch:0
**STEP** sound:AH time:len50 pitch:0
**STEP** sound:AH time:len30 pitch:0
**STEP** sound:OO time:len60 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-90 | created:1797465600 | updated:1797465600 | relates:uses>@LAT51LON89,uses>@LAT5LON40,uses>@LAT36LON-55
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## why

*Words mode's word 3.*

**WORD** number:3 screen:WHY
**STEP** sound:W time:30 pitch:0
**STEP** sound:AH time:len50 pitch:0
**STEP** sound:AH time:len40 pitch:0
**STEP** sound:IH time:len60 pitch:-1

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-80 | created:1797465600 | updated:1797465600 | relates:uses>@LAT54LON-70,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## you

*Words mode's word 4.*

**WORD** number:4 screen:YOU
**STEP** sound:Y time:30 pitch:0
**STEP** sound:OO time:len50 pitch:0
**STEP** sound:OO time:len70 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-70 | created:1797465600 | updated:1797465600 | relates:uses>@LAT23LON61,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## oh

*Words mode's word 5.*

**WORD** number:5 screen:OH
**STEP** sound:OH time:20 pitch:0
**STEP** sound:OH time:len60 pitch:0
**STEP** sound:OO time:len50 pitch:-3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-60 | created:1797465600 | updated:1797465600 | relates:uses>@LAT42LON55,uses>@LAT5LON40
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## la

*Words mode's word 6.*

**WORD** number:6 screen:LA
**STEP** sound:L time:35 pitch:0
**STEP** sound:AH time:len35 pitch:0
**STEP** sound:AH time:len90 pitch:0

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-50 | created:1797465600 | updated:1797465600 | relates:uses>@LAT5LON40,uses>@LAT-80LON0,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## ah-oo

*Words mode's word 7.*

**WORD** number:7 screen:AH-OO
**STEP** sound:AH time:20 pitch:0
**STEP** sound:AH time:len60 pitch:0
**STEP** sound:QUIET time:25 pitch:0
**STEP** sound:OO time:20 pitch:5
**STEP** sound:OO time:len90 pitch:5

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-40 | created:1797465600 | updated:1797465600 | relates:uses>@LAT35LON30,uses>@LAT53LON-53,uses>@LAT42LON55
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## really

*Words mode's word 8.*

**WORD** number:8 screen:REALLY
**STEP** sound:R time:35 pitch:0
**STEP** sound:EE time:len40 pitch:0
**STEP** sound:EE time:len30 pitch:0
**STEP** sound:L time:len30 pitch:0
**STEP** sound:EE time:len30 pitch:2
**STEP** sound:EE time:len50 pitch:3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-30 | created:1797465600 | updated:1797465600 | relates:uses>@LAT-20LON-40,uses>@LAT5LON40
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## mama

*Words mode's word 9.*

**WORD** number:9 screen:MAMA
**STEP** sound:M time:40 pitch:0
**STEP** sound:M time:40 pitch:0
**STEP** sound:AH time:len25 pitch:0
**STEP** sound:AH time:len40 pitch:0
**STEP** sound:M time:45 pitch:0
**STEP** sound:AH time:len25 pitch:0
**STEP** sound:AH time:len60 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-20 | created:1797465600 | updated:1797465600 | relates:uses>@LAT-20LON0,uses>@LAT23LON61,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## no

*Words mode's word 10.*

**WORD** number:10 screen:NO
**STEP** sound:N time:45 pitch:0
**STEP** sound:N time:30 pitch:0
**STEP** sound:OH time:len30 pitch:0
**STEP** sound:OH time:len50 pitch:0
**STEP** sound:OO time:len40 pitch:-3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON-10 | created:1797465600 | updated:1797465600 | relates:uses>@LAT-20LON0,uses>@LAT5LON40,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## now

*Words mode's word 11.*

**WORD** number:11 screen:NOW
**STEP** sound:N time:45 pitch:0
**STEP** sound:N time:30 pitch:0
**STEP** sound:AH time:len35 pitch:0
**STEP** sound:AH time:len40 pitch:0
**STEP** sound:OO time:len50 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON0 | created:1797465600 | updated:1797465600 | relates:uses>@LAT51LON89,uses>@LAT15LON20,uses>@LAT-20LON0
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## one

*Words mode's word 12.*

**WORD** number:12 screen:ONE
**STEP** sound:W time:30 pitch:0
**STEP** sound:UH time:len40 pitch:0
**STEP** sound:UH time:len30 pitch:0
**STEP** sound:N time:40 pitch:0
**STEP** sound:N time:60 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON10 | created:1797465600 | updated:1797465600 | relates:uses>@LAT5LON40,uses>@LAT-20LON-40,uses>@LAT26LON-44,uses>@LAT-20LON0
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## amen

*Words mode's word 13.*

**WORD** number:13 screen:AMEN
**STEP** sound:AH time:20 pitch:0
**STEP** sound:AH time:len50 pitch:0
**STEP** sound:M time:40 pitch:0
**STEP** sound:M time:35 pitch:0
**STEP** sound:EH time:len25 pitch:0
**STEP** sound:EH time:len30 pitch:0
**STEP** sound:N time:40 pitch:-3
**STEP** sound:N time:60 pitch:-3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON20 | created:1797465600 | updated:1797465600 | relates:uses>@LAT54LON-70,uses>@LAT26LON-44,uses>@LAT-50LON0
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## yes

*Words mode's word 14.*

**WORD** number:14 screen:YES
**STEP** sound:Y time:25 pitch:0
**STEP** sound:EH time:len40 pitch:0
**STEP** sound:EH time:len40 pitch:0
**STEP** sound:S time:25 pitch:0
**STEP** sound:S time:110 pitch:0

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON30 | created:1797465600 | updated:1797465600 | relates:uses>@LAT-65LON55,uses>@LAT26LON-44,uses>@LAT42LON55,uses>@LAT23LON61,uses>@LAT53LON66
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## hello

*Words mode's word 15.*

**WORD** number:15 screen:HELLO
**STEP** sound:H time:30 pitch:0
**STEP** sound:H time:40 pitch:0
**STEP** sound:EH time:len20 pitch:0
**STEP** sound:EH time:len20 pitch:0
**STEP** sound:L time:len25 pitch:0
**STEP** sound:L time:30 pitch:0
**STEP** sound:OH time:len30 pitch:2
**STEP** sound:OH time:len50 pitch:0
**STEP** sound:OO time:len40 pitch:-3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON40 | created:1797465600 | updated:1797465600 | relates:uses>@LAT35LON30,uses>@LAT23LON61,uses>@LAT-35LON-40,uses>@LAT5LON40,uses>@LAT-80LON0,uses>@LAT-34LON1
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## robot

*Words mode's word 16.*

**WORD** number:16 screen:ROBOT
**STEP** sound:R time:35 pitch:0
**STEP** sound:OH time:len30 pitch:0
**STEP** sound:OH time:len30 pitch:0
**STEP** sound:B time:30 pitch:0
**STEP** sound:B time:25 pitch:0
**STEP** sound:AH time:len20 pitch:-2
**STEP** sound:AH time:len40 pitch:-2
**STEP** sound:QUIET time:35 pitch:-2
**STEP** sound:T time:8 pitch:-2
**STEP** sound:QUIET time:20 pitch:-2

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.

---

@LAT0LON50 | created:1797465600 | updated:1797465600 | relates:uses>@LAT-50LON0,uses>@LAT26LON-44,uses>@LAT-49LON-24,uses>@LAT-20LON0
[ew]
conf:110
rev:0
sal:0
touched:1797465600
[/ew]

## seven

*Words mode's word 17.*

**WORD** number:17 screen:SEVEN
**STEP** sound:S time:25 pitch:0
**STEP** sound:S time:80 pitch:0
**STEP** sound:EH time:len35 pitch:0
**STEP** sound:EH time:len30 pitch:0
**STEP** sound:V time:25 pitch:0
**STEP** sound:V time:30 pitch:-1
**STEP** sound:EH time:len20 pitch:-2
**STEP** sound:N time:40 pitch:-2
**STEP** sound:N time:60 pitch:-3

- **Class:** word
- Added in the port: checked on spectrograms and balanced for loudness, not yet tuned by ear.
- The word Chip Gracey tuned the vocal tract on; the Seven demo sings it (`VB_WORD_SEVEN`).

---

@LAT0LON70 | created:1797465600 | updated:1797724800 | relates:uses>@LAT-35LON0,uses>@LAT53LON66
[ew]
conf:200
rev:2
sal:0
touched:1797724800
[/ew]

## doo

*Words mode's word 18.*

**WORD** number:18 screen:DOO
**STEP** sound:D time:30 pitch:0
**STEP** sound:D time:15 pitch:0
**STEP** sound:OO time:len30 pitch:0
**STEP** sound:OO time:len90 pitch:0

- **Class:** word
- Added in the port, 2026-12-17: checked on spectrograms and balanced for loudness. Checked on the FM-1 by ear the same day: it sounds right.
- Renumbered 2026-12-20, when jah, rasta and babylon were taken out.

---

@LAT0LON80 | created:1797465600 | updated:1797724800 | relates:uses>@LAT-50LON0,uses>@LAT5LON40,uses>@LAT53LON66,uses>@LAT-20LON0,uses>@LAT36LON-55,uses>@LAT-80LON0,uses>@LAT-34LON1,uses>@LAT26LON-44,uses>@LAT-20LON-40
[ew]
conf:200
rev:2
sal:0
touched:1797724800
[/ew]

## sound-system

*Words mode's word 19.*

**WORD** number:19 screen:SND-SYS
**STEP** sound:S time:25 pitch:0
**STEP** sound:S time:45 pitch:0
**STEP** sound:AH time:len20 pitch:0
**STEP** sound:AH time:len25 pitch:0
**STEP** sound:OO time:len20 pitch:0
**STEP** sound:N time:45 pitch:0
**STEP** sound:S time:25 pitch:0
**STEP** sound:S time:35 pitch:0
**STEP** sound:IH time:len25 pitch:0
**STEP** sound:S time:45 pitch:0
**STEP** sound:QUIET time:15 pitch:0
**STEP** sound:T time:8 pitch:0
**STEP** sound:EH time:len15 pitch:-2
**STEP** sound:EH time:len20 pitch:-2
**STEP** sound:M time:40 pitch:-2
**STEP** sound:M time:50 pitch:-3

- **Class:** word
- Added in the port, 2026-12-17: checked on spectrograms and balanced for loudness. Checked on the FM-1 by ear the same day: it sounds right.
- Renumbered 2026-12-20, when jah, rasta and babylon were taken out.

---

@LAT0LON100 | created:1797465600 | updated:1797724800 | relates:uses>@LAT-80LON0,uses>@LAT-34LON1,uses>@LAT-50LON15,uses>@LAT11LON-29,uses>@LAT-20LON0
[ew]
conf:200
rev:2
sal:0
touched:1797724800
[/ew]

## chant

*Words mode's word 20.*

**WORD** number:20 screen:CHANT
**STEP** sound:QUIET time:10 pitch:0
**STEP** sound:T time:8 pitch:0
**STEP** sound:SH time:12 pitch:0
**STEP** sound:SH time:50 pitch:0
**STEP** sound:AE time:len35 pitch:0
**STEP** sound:AE time:len50 pitch:0
**STEP** sound:N time:40 pitch:0
**STEP** sound:N time:35 pitch:0
**STEP** sound:QUIET time:18 pitch:0
**STEP** sound:T time:8 pitch:0
**STEP** sound:QUIET time:20 pitch:0

- **Class:** word
- Added in the port, 2026-12-17: checked on spectrograms and balanced for loudness. Checked on the FM-1 by ear the same day: it sounds right.
- Renumbered 2026-12-20, when jah, rasta and babylon were taken out.

---

@LAT0LON130 | created:1797724800 | updated:1797724800 | relates:uses>@LAT-65LON55,uses>@LAT53LON-53,uses>@LAT-49LON-24
[ew]
conf:90
rev:0
sal:0
touched:1797724800
[/ew]

## heave

*Words mode's word 21.*

**WORD** number:21 screen:HEAVE
**STEP** sound:H time:30 pitch:0
**STEP** sound:H time:40 pitch:0
**STEP** sound:EE time:len30 pitch:0
**STEP** sound:EE time:len50 pitch:0
**STEP** sound:V time:25 pitch:-1
**STEP** sound:V time:35 pitch:-1

- **Class:** word
- Added in the port, 2026-12-20, for the SHANTY song's crew. Not yet heard on the FM-1.

---

@LAT0LON140 | created:1797724800 | updated:1797724800 | relates:uses>@LAT-65LON55,uses>@LAT23LON61,uses>@LAT53LON66
[ew]
conf:90
rev:0
sal:0
touched:1797724800
[/ew]

## ho

*Words mode's word 22.*

**WORD** number:22 screen:HO
**STEP** sound:H time:30 pitch:0
**STEP** sound:H time:35 pitch:0
**STEP** sound:OH time:len40 pitch:0
**STEP** sound:OH time:len60 pitch:0
**STEP** sound:OO time:len40 pitch:-3

- **Class:** word
- Added in the port, 2026-12-20, for the SHANTY song's crew. Not yet heard on the FM-1.

---

@LAT0LON150 | created:1797724800 | updated:1797724800 | relates:uses>@LAT15LON20,uses>@LAT51LON89,uses>@LAT26LON-44,uses>@LAT53LON-53
[ew]
conf:90
rev:0
sal:0
touched:1797724800
[/ew]

## away

*Words mode's word 23.*

**WORD** number:23 screen:AWAY
**STEP** sound:UH time:len20 pitch:-2
**STEP** sound:W time:30 pitch:0
**STEP** sound:EH time:len30 pitch:0
**STEP** sound:EH time:len40 pitch:0
**STEP** sound:EE time:len40 pitch:-1

- **Class:** word
- Added in the port, 2026-12-20, for the SHANTY song's lead. Not yet heard on the FM-1.
