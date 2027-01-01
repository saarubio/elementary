# Elementary listening checks

Use the technical transition fixes as A and this branch as B. Keep the channel gain and bus routing identical. Start with monitoring headroom, as some A renders exceed digital full scale. Match RMS when listening for colour, then compare at the original gain when checking accents or mix balance. Check the stereo image on headphones and sum to mono.

## How to audition the changes

| Check | Setup | Listen for |
| --- | --- | --- |
| Pad | Start at Pad Init. Set Movement to 95% over two bars at 120 BPM. Hold a minor seventh chord. | The choir opens an eighth of a cycle after the strings. Unlink Vowel, then Cutoff separately. Each manual control should stay put. |
| Random modulation | Route S&H to Cutoff at an eighth note. Toggle FLOW. Then use two slots at that rate. | With FLOW off, the original steps remain. With FLOW on, values meet smoothly at the beat and different slots have independent curves. Seek and replay the same bars. |
| Unison | Hold a saw with 13 cents of detune. Change the count through 1, 9, 3, 7, 2, 10 and 1. | Follow the fundamental across changes. Repeat with a mono fold and a sustained low note. |
| Osc mix | Sweep from one saw to a square an octave up with a triangle LFO. Start with levels 1 and 0. | The midpoint has less of a dip. The correction assumes unrelated waves. Try phase-locked waves to check the actual sum. |
| Sub | Hold A2 with a sine sub one octave down. Set cutoff to 80 Hz. Toggle the sub filter send every quarter second. | The send fades over 10 ms. On a reset saw, sweep the phase across 180 degrees between hits and check the sub polarity. |
| Chorus | Use one mono saw, 50% Mix, 64% Depth, 0.65 Hz. | The return opens in stereo. At higher rates check pitch steadiness. Switch to Ensemble and back, including at zero Mix. |
| Delay | Use a wide seven-voice stab shorter than 150 ms. Set 120 BPM, eighth notes, 62% Mix and 69% Feedback. | Straight repeats retain stereo spread. Ping-pong begins on the left. Switch divisions during the tail. The new tap fades in over 30 ms. |
| Plate | Hold a chord and jump from 60% to 90% Size during the note. | Listen for a smooth transition, then check how much of the decay survives a mono fold. |
| Distortion | Set 90% Mix. Step through the six types every half second. | A 15 ms handoff keeps the old circuit running while the new one starts. Static waveshaping curves are unchanged. |
| Acid | Set Squelch and Accent to 100%, Dirt to 50%. Play MIDI note 36 at velocity 127. | More peak margin at high settings. Compare at matched level to hear the envelope, then compare raw output gain. |

## Offline verification

Build the Dev target with copying disabled. The optional CTest suite exercises the actual engine at 44.1, 48, 96 and 192 kHz. It includes live control changes, a start between modulation grid cells, antiphase impulse tests, first-note attacks, muted tails and long ADSR stages.

```sh
cmake -S . -B build-review -DCMAKE_BUILD_TYPE=Release -DELEMENTARY_COPY_AFTER_BUILD=OFF -DELEMENTARY_BUILD_STABLE=OFF -DELEMENTARY_BUILD_DEV=ON -DELEMENTARY_BUILD_DSP_TESTS=ON
cmake --build build-review --target ElementaryDspTests ElementaryDev_VST3
ctest --test-dir build-review --output-on-failure
```

Additional offline processor renders on Apple silicon used 48 kHz, 145 BPM, the five initial sounds and the same MIDI events in both builds. Each three-second capture starts with a two-second hold. The Pad uses four notes. Within B, repeating the renders at 64, 333, 512 and 4096 frames gave identical samples for each sound. The Kick render also matched A sample for sample.

| Init | Change in full-clip RMS, B minus A | B sample peak | B mono fold relative to stereo RMS |
| --- | ---: | ---: | ---: |
| Bassline | −0.03 dB | −27.26 dBFS | 0.00 dB |
| Acid | −0.02 dB | −8.11 dBFS | 0.00 dB |
| Lead | +0.18 dB | −8.87 dBFS | −0.39 dB |
| Pad | +0.38 dB | −13.42 dBFS | −1.34 dB |
| Kick | 0.00 dB | −9.39 dBFS | 0.00 dB |

For the separate Acid stress test, load Goa Acid Init, switch off the pattern and render a single note at full velocity from a freshly prepared engine for 500 ms at 48 kHz, 145 BPM, 240 frames per block. Leave the master at −6 dB and retain Slide and Evolve. Combine every entry in each row.

| Grid | Squelch | Accent | Dirt | MIDI note |
| --- | --- | --- | --- | --- |
| Reference | 0, 50, 65, 85, 100 | 0, 55, 100 | 0, 35, 50, 100 | 24, 36, 48, 60 |
| Additional | 10, 37, 77, 93, 98 | 25, 65, 90 | 20, 45, 55, 80 | 28, 39, 46, 57 |

On the reference grid, 32 of 240 A renders exceeded 0 dBFS and the maximum was +5.06 dBFS. B reached −1.56 dBFS on the reference grid and −2.56 dBFS on the additional grid. These are sample peaks. The engine has no new limiter. Different patches, intersample peaks, velocity patterns and downstream gain can still overload a signal chain.

## Before release

- Audition saved projects and favourite patches in Cubase. Check first attacks, automation recall, loop boundaries, offline export and tempo changes.
- Check dense chords, short buffers, multiple instances and repeated effect switches on each supported machine. A distortion type transition temporarily runs two shapers.
- Listen to the bottom octave with an external kick. A 5 Hz DC blocker on the synth bus shifts phase slightly near the bottom. The dry kick stays outside that stage.
- Verify both mono and stereo translation. On the initial Pad the stereo image opens and the mono fold loses about 0.22 dB more than in A.
