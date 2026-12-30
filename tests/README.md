# Initial test plan

These checks are required before the first hardware installation.

## Current implementation stage: rolling capture + triggering

- [ ] Native SDK build succeeds.
- [ ] SDK validator accepts the manifest and both ARM library targets.
- [ ] Host simulator audio-through test completes without FAIL.
- [ ] No input signal: output remains silent and stable.
- [ ] Mix at 0%: clean dry signal.
- [ ] Mix at 100%: captured slice playback is audible after a valid trigger.
- [ ] MPC transport mode retriggers at the selected quarter/eighth/sixteenth/thirty-second grid.
- [ ] Guitar trigger mode responds to a note attack, waits until the captured slice is complete, then replays that attack-containing slice without chatter on a sustained note.
- [ ] Both mode responds to transport and guitar attacks.
- [ ] Freeze stops buffer writes while allowing the captured audio to play.
- [ ] Long-duration run shows no crash or runaway memory.
- [ ] Test at 32, 64, 128, 256 and 512 frame blocks where the simulator permits.

## Not implemented yet

- [ ] Per-step pattern editor and independent step values.
- [ ] Pitch shifting with duration preservation.
- [ ] Key/scale selection and diatonic transposition.
- [ ] Multi-pitch estimation and individual chord-note separation.
- [ ] Reverse playback, ratchets, probability, swing and A/B patterns.
- [ ] Automatic key suggestion.

Do not mark any test complete until it has actually been run and its result recorded.
