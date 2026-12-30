# Audio Credits & Provenance

All sounds in this directory are baked into
`src/platform/platform_audio_pcm.h` by `tools/wav2c.c` (`make pcm`).
The checked-in WAVs are the trimmed source recordings; edge fades for
looping are applied by the baker, not in these files.

## Processing chain (identical for every file)

1. Original download (WAV, various rates/channels) from freesound.org —
   originals not checked in (kept out of the repo via `.gitignore`).
2. Trim to the window listed below (Python `wave`, sample-accurate).
3. Stereo → mono (channel average, if applicable).
4. Peak-normalize to −3.0 dBFS (gain in dB listed below).
5. `afconvert -f WAVE -d LEI16@32000 -c 1` → 32 kHz / 16-bit / mono.
6. `tools/wav2c.c`: raised-cosine edge fades — 10 ms on looping beds
   (fire, ambience) for seamless wrap, 1 ms on one-shot cues.

## Sounds

| File | Role | Trim window (source) | Peak gain | Source |
|---|---|---|---|---|
| `fire_crackle.wav` | looping fire bed | 8.0 s from 37.0 s | +4.4 dB | freesound.org, CC0 |
| `night_ambience.wav` | looping night bed | 16.0 s from 5.5 s | +5.4 dB | freesound.org, CC0 |
| `pickup.wav` | one-shot cue (whole) | 0.036 s | +17.1 dB | "far horn" — Roberto Mocci, CC0 (track #0277, *avreference*, 2022; patreon.com/rmocci), via freesound.org |
| `stoke.wav` | one-shot cue | 3.2 s | −2.7 dB | freesound.org, CC0 |
| `enemy_hiss.wav` | one-shot cue (whole) | 2.0 s | +7.5 dB | freesound.org, CC0 |
| `fire_out.wav` | one-shot cue (whole) | 0.99 s | +8.7 dB | freesound.org, CC0 |
| `theft.wav` | one-shot theft cue (M9) | edited excerpt of `enemy_hiss.wav`: 0.16–0.44 s, 1.27x pitch-up (0.218 s), 4 ms attack + exponential decay | +8.9 dB to −3.0 dBFS | derived from `enemy_hiss.wav` (freesound.org, CC0) |

## License

All seven recordings are Creative Commons Zero (CC0 / public domain),
confirmed by the project owner at integration time (downloaded from
freesound.org). CC0 permits any use without attribution; the credits
above are recorded for provenance only. `theft.wav` is derived solely from
the CC0 `enemy_hiss.wav` recording (same trim/peak/afconvert chain, no
third-party asset added) and is a short one-shot cue distinct from the
continuous proximity hiss.