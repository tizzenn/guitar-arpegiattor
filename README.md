# Guitar Arpeggiator

A real-time audio effect for Akai MPC standalone hardware. It captures incoming guitar audio in a continuously rolling buffer, slices and replays it in tempo-synchronised patterns, and applies scale-aware pitch transformations. The long-term goal includes polyphonic note analysis and independent note transposition inside captured guitar chords.

**Project status:** initial MPC effect scaffold committed. Rolling capture, slice playback and trigger foundation are present; tonal and polyphonic engines remain future implementation stages.  
**Target:** Akai MPC Live II, MPC OS 3.10.1 or later.  
**Plugin type:** audio effect (stereo in / stereo out), built with the official inMusic MPC Plugin Builder SDK.  
**License:** GPL-3.0.

## Product definition

Guitar Arpeggiator is not a conventional MIDI arpeggiator. It is an audio-domain pattern processor:

1. Continuously capture the recent input in a rolling circular buffer.
2. Detect attacks and maintain useful audio slices.
3. Trigger and sequence slices using the MPC transport, guitar attacks, or both.
4. Repeat, gate, ratchet, reverse and rearrange slices.
5. Transpose the captured audio according to a selected key and scale.
6. In the advanced polyphonic engine, estimate individual notes in a chord and process them independently before reconstruction.

The effect does not generate or send MIDI. Its patterns are rendered directly as audio.

## Approved user decisions

- Capture mode: **Rolling** (continuous circular buffer; no manual record step required).
- Core result: **Both** rhythmic audio repetition and tonal/melodic transposition.
- Harmony: transpositions are governed by the selected musical key and scale, not only arbitrary semitone offsets.
- Chord handling: **individual-note processing** is the desired advanced behaviour, rather than only shifting the complete chord.
- Pattern start: **both** MPC transport synchronisation and guitar-attack triggering. A hybrid mode should also be available.
- Target hardware: **Akai MPC Live II**.
- Minimum target firmware: **MPC OS 3.10.1**.
- Implementation preference: official MPC Plugin Builder SDK; standalone MPC effect first. Desktop build is useful for validation where supported by the SDK.
- License: **GPL-3.0**.
- Product interface philosophy: simple and progressive; essential controls visible, advanced controls in secondary pages; useful presets and Q-Link mappings.

## Functional requirements

### Rolling capture and slice management

- Continuously write input audio into a preallocated circular buffer.
- Read/play captured material independently while the write head continues moving.
- Configurable capture window and slice length.
- Transient/attack detection with adjustable sensitivity and retrigger protection.
- Trigger-safe slice boundaries, short fades and click prevention.
- Freeze/hold mode to preserve a captured region.
- Stereo capture; preserve stereo image unless a mode explicitly changes it.
- No allocation, locks, logging or file I/O in the real-time audio callback.

### Pattern sequencer

- Pattern lengths: 1, 2, 4, 8, 16 and 32 steps.
- Musical divisions from whole notes to 1/64, including triplets and dotted values where host timing permits.
- Per-step enable/mute, slice selection, pitch target, octave, gate, repeat/ratchet, reverse, level, probability and pan.
- Pattern directions: forward, reverse, ping-pong, random and user-programmed.
- A/B variations, pattern reset and quantised transitions.
- Swing and controlled timing humanisation.
- Deterministic pattern playback from host transport position; do not use wall-clock time for musical timing.

### Trigger and transport modes

- **MPC Sync:** follow host transport, tempo and musical position when exposed by the SDK.
- **Guitar Trigger:** detect input attacks and launch/retrigger at a configurable quantisation boundary.
- **Hybrid:** host transport supplies the clock while guitar attacks can start, reset or switch patterns.
- Trigger hysteresis, minimum retrigger interval and threshold controls to prevent false starts.

### Key, scale and harmony

- Twelve root notes.
- Major, natural minor, harmonic minor, melodic minor, major/minor pentatonic, blues and the seven church modes.
- User-defined scales as a later extension.
- Manual key/scale selection is authoritative.
- Optional automatic key suggestion; never silently change the active key during playback.
- Per-step transposition by scale degree and octave, plus chromatic semitone mode.
- Quantisation modes:
  - **Strict Scale:** map generated pitches to valid scale tones.
  - **Preserve Intervals:** retain source intervals where possible while choosing scale-compatible targets.
  - **Creative:** allow controlled chromatic tension.
- For a captured chord, distinguish whole-chord transposition from individual-note reassignment. Individual-note mode must not be approximated by simply shifting the whole chord.

### Polyphonic analysis and individual-note processing

This is the principal research and engineering risk. A mono guitar input containing a chord does not provide perfectly separable string signals; harmonics overlap and note fundamentals may be weak or ambiguous.

The engine should:
- Estimate multiple simultaneous fundamentals (multi-F0), with confidence per candidate.
- Track note identities across analysis frames to reduce octave errors and note flicker.
- Distinguish likely fundamentals from their harmonics.
- Maintain bounded voice count and predictable CPU/memory use.
- Expose confidence/quality information to the processing engine.
- Avoid fabricating notes when confidence is low.
- Fall back gracefully to whole-slice playback or whole-chord transposition when individual separation is unreliable.

Candidate techniques include STFT/FFT analysis, harmonic/percussive and harmonic-mask methods, multi-pitch estimation, phase-aware or transient-aware resynthesis, and granular/spectral pitch shifting. These are candidates to benchmark, not preselected claims of perfect source separation.

### Audio processing

- High-quality pitch shifting with duration preservation.
- Independent pitch and timing control.
- Transient-aware processing to preserve pick attack.
- Smooth slice boundaries and parameter transitions.
- Dry/wet mix, output level and peak protection.
- Stereo-aware operation.
- Quality/performance modes only if profiling proves they are useful.
- No unbounded CPU work; graceful fallback under load.

## UI principles

- Main page: capture state, key/scale, pattern length/rate, pattern overview, mix and essential trigger controls.
- Pattern page: step grid and per-step editing.
- Harmony page: root, scale, quantisation mode and octave range.
- Advanced page: detection confidence, voice limits, transient controls, reverse, probability, feedback/creative options.
- Use concise labels and useful defaults. Avoid exposing every DSP parameter on the first screen.
- Map the most useful live performance controls to MPC Q-Links.
- Presets should cover musical arpeggios, rhythmic stutter, octave patterns, ambient motion and experimental/glitch textures.

## Proposed architecture

Keep analysis and real-time audio rendering separated. The audio callback must only consume precomputed, bounded data and process audio; expensive analysis must run in a safe non-audio context supported by the SDK.

Logical modules:

- RollingBuffer: preallocated circular audio capture and safe read windows.
- TransientDetector: attack detection, thresholding and retrigger control.
- SliceManager: stable slice descriptors, boundaries and fades.
- PitchAnalyzer: multi-F0 estimation and confidence.
- VoiceTracker: temporal note identity and harmonic disambiguation.
- ScaleEngine: key, scale, scale-degree mapping and quantisation.
- PatternSequencer: step state, probability, ratchet and pattern direction.
- TriggerEngine: MPC transport and guitar-trigger coordination.
- PitchProcessor: pitch shifting and duration preservation.
- VoiceRenderer: individual-note render/reconstruction when reliable.
- EnvelopeMixer: gate, fades, dry/wet and output protection.
- PresetState: parameter persistence and versioned extra state.

The final source layout should follow the SDK's current effect template and framework conventions rather than inventing a parallel plugin ABI.

## Delivery plan

1. **SDK integration and first build:** use the official MPC Plugin Builder SDK effect scaffold; verify manifest, plugin identity, native build, ARM32 build and validator.
2. **Safe audio-through effect:** stereo pass-through, parameter plumbing, reset/state behaviour and host-simulator test.
3. **Rolling buffer:** capture, independent playback, freeze, safe boundaries and fades.
4. **Slice sequencer:** step patterns, repeats, ratchets, reverse, probability and deterministic host sync.
5. **Trigger modes:** MPC sync, guitar attack trigger and hybrid behaviour.
6. **Tonal transposition:** key/scale tables, scale-degree mapping, chromatic mode and pitch-shift quality evaluation.
7. **Polyphonic analysis:** multi-F0 estimator, voice tracking, confidence and test corpus.
8. **Individual-note rendering:** only enable where separation quality is acceptable; graceful fallback otherwise.
9. **UI, Q-Links and presets:** progressive interface and performance-oriented mappings.
10. **Profiling and device validation:** host simulator first, then MPC Desktop if available, then MPC Live II hardware.

## Acceptance criteria

- Audio passes cleanly with the effect bypassed or at 0% wet.
- Rolling capture remains stable while playback reads older buffer regions.
- No clicks at slice changes, retriggers or pattern boundaries in the test suite.
- Pattern timing follows host transport without cumulative drift.
- Guitar trigger does not chatter on sustained notes or noisy input.
- Scale-degree transposition produces the expected pitches for every supported root and scale.
- Pitch shifting preserves slice duration within defined tolerances.
- Individual-note mode demonstrates repeatable note tracking on clean single notes and representative dyads/chords; ambiguous cases fall back safely.
- No real-time allocations, locks or file access in the audio callback.
- Build and SDK validator pass for the intended MPC target.
- Long-duration host-simulator and hardware tests show no crashes, stuck voices or runaway memory.

## SDK and licensing notes

The official MPC Plugin Builder SDK is maintained at https://github.com/inmusic-software/mpc-plugin-builder-sdk. It provides the VST2-compatible MPC effect framework, build tools, host simulator and validation tools. The SDK is a separate dependency; this repository should not copy or relicense SDK code.

This project is GPL-3.0. Any third-party DSP dependency must be reviewed for GPL-3.0 compatibility and credited. Signalsmith Stretch and Signalsmith Linear are vendored under their respective MIT licences in `third_party/signalsmith-stretch/`; their copyright and licence texts are retained alongside the source. Do not copy SDK code or third-party algorithms without checking their licences.

## Current implementation status

Permanent plugin identity: plugin name **Guitar Arpeggiator**, manufacturer **Guitar Arpeggiator**, UID `GArp`.

The current plugin source contains a stereo rolling buffer, slice replay, MPC transport and guitar-attack trigger modes, freeze, dry/wet and output controls, short boundary fades, and an MPC red UI. The transport-driven pattern engine is now connected to the audio callback: pattern lengths of 8/16/24/32 steps and forward/reverse/ping-pong/random traversal are selectable; step probability, gate length and 1–4 ratchets affect slice playback. The starter pattern currently supplies a fixed degree contour, but **degree and octave values are not yet rendered as pitch changes**. The allocation-free monophonic YIN-style pitch detector estimates a fundamental and confidence from an analysis frame; CI covers guitar-range fundamentals, harmonic-rich tones, silence, noise, transients and invalid input. It is a standalone analysis module and is **not yet connected to live capture or pattern control**.

The initial granular pitch-shifter prototype was rejected after signal tests exposed audible pitch instability. It has been replaced by Signalsmith Stretch, an MIT-licensed C++ pitch/time library, wrapped by `PitchTimeProcessor` with split-computation enabled. Its standalone tests cover octave-up, octave-down and interval shifts, stereo independence and fixed output sample count. **The wrapper is not yet wired into the live plugin audio path**; a bounded block/FIFO bridge, latency handling and real-time allocation audit are required before enabling it. Signalsmith Stretch pitch-shifts the complete stereo signal; it does not separate individual notes in a chord. True multi-F0 tracking and independent note rendering remain research and implementation work, with a safe whole-slice fallback required when confidence is low.

The latest CI run built the native, ARM32 and ARM64 targets, ran the SDK host simulator, and passed the scale engine, pattern sequencer, monophonic pitch detector and pitch/time processor tests. This is a successful SDK/CI validation, **not an MPC Live II hardware validation**. CPU headroom, latency, long-session stability, and musical behaviour must still be measured on the device.

### Build on Linux

Run `bash scripts/build.sh`. The script clones the official MPC Plugin Builder SDK into the ignored `.sdk/` directory, links this project into its `plugins/` directory, builds the native and ARM32/ARM64 targets, and runs the host simulator if the expected binary is present. Set `BUILD_DESKTOP=1` to request desktop builds as well.

The build script requires Git, Python 3 and network access on the first run. See `tests/README.md` for the acceptance checklist.
