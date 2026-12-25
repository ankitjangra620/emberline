# Reference track plugin: draft design

**Status:** draft for review, nothing built. "RefTool" is a placeholder name.
This covers how to build the product in the proposal "Reference track plugin: the final product".

## Window

![Draft window](window-draft.svg)

720 x 440, fixed size in version 1, JUCE controls.

| State | What the window shows |
|---|---|
| No song loaded | Waveform area says "Drop a song here"; REFERENCE and Match are disabled |
| Loading | Progress in the slot; audio keeps running |
| Measuring | Match shows "Play your mix…" until it has 10 s of sound |
| Reference or a special listening mode on | Warning strip: "You are not hearing your plain mix. Check before a real-time export." |
| File missing | Slot turns red with "Find file…" |
| Boost limited | "Turned up 3.1 dB (limited to avoid distortion)" |

Nudge is enabled only in Follow my song.

## Signal flow

```
mix in ──┬──> loudness meter (measures only, never changes the audio)
         └──────────────────────┐
                                A/B crossfade ──> listening mode ──> out
reference player ──> match gain ┘
```

**Untouched mix:** when My Mix and Stereo are selected and the crossfade has finished,
`processBlock` returns without writing to the buffer. The same happens when the host reports
an offline export. This makes "your mix is never changed" exact to the bit, and testable.

## Parts

| Part | Job | Thread |
|---|---|---|
| `SongLoader` | Decode WAV, AIFF, FLAC; convert to the project's sample rate | Background |
| `SongSlots` | Hold four decoded songs and hand the active one to the player | Message, read by audio |
| `ReferencePlayer` | Free loop or follow the host position, with fades at loop joins and jumps | Audio |
| `LoudnessMeter` | BS.1770 K-weighting; store energy blocks in a fixed ring | Audio writes |
| `Matcher` | Gate the blocks, compare mix with song, limit the boost | Message |
| `ABSwitch` | Short equal-gain crossfade, about 10 ms | Audio |
| `ListenMode` | Stereo, mono, mid, side | Audio |

The audio thread never allocates, locks or reads files. A newly loaded song is swapped in
through an atomic pointer, and the old one is freed on the message thread.

## Key decisions

**Match.** Mix loudness comes from the last 10 s of audio with signal in it. Song loudness is
measured over the loop region. `gain = mix loudness - song loudness`. A boost is capped so the
song's peak stays at or below -1 dBFS.

**Several songs.** Match stores the *mix* loudness, and each song's gain is worked out from it.
Switching slots then stays matched without pressing Match again. Lock freezes the stored value
and the gains.

**Sample rate.** Songs are converted once, when loaded or when the project rate changes.
JUCE's basic interpolators do not filter when converting downwards, so I suggest the
r8brain-free-src library (check its licence before adding it).

**Memory.** A 5-minute stereo song held as floats is about 115 MB at 48 kHz and 230 MB at
96 kHz, so four songs can reach about 0.9 GB. Acceptable for a first version; streaming from
disk is the fix if it is not.

**Saved with the project.** File paths, loop regions, the matched mix loudness, Lock, play mode,
nudge. A project always reopens on **My Mix** and **Stereo**, so nobody exports the wrong thing
after reopening.

## Tests to write first

- My Mix in Stereo, and any offline export: output equals input, sample for sample.
- Switching 100 times: no step between samples larger than the crossfade allows.
- Meter readings on known test signals are within 0.1 LU of the published values.
- After Match, both sides are within 0.5 LU.
- A boost never takes a song above -1 dBFS.
- A 1 kHz tone keeps its pitch when loaded at 44.1, 48 and 96 kHz.
- Saved state restores; a missing file is reported and does not crash.

## Build order

1. Untouched pass-through and the offline rule.
2. Load one song and loop it.
3. A/B switch. **First point where it is usable.**
4. Loudness meter, then Match and Lock.
5. Four slots and saving.
6. Listening modes.
7. Follow my song and Nudge.
8. pluginval, two music programs on each system, then the musicians' trial.

## Open questions

1. **Mono and Mid sound the same.** Both are (left + right) / 2 sent to both speakers.
   Suggestion: keep Stereo, Mono and Side.
2. **Follow my song, host stopped:** suggested behaviour is silence, like the rest of the project.
3. **Starting point:** the proposal says JUCE controls and the Pamplejuce template. Emberline is
   VST3 only with a React window, so it needs AU added and the web UI removed, or we start
   again from Pamplejuce.
4. **Name and licence** are still undecided.

## Before building

Test Reffrey and Parity, as the proposal says. If one already does switching, matching,
line-up and mid/side well, change the angle before writing code.
