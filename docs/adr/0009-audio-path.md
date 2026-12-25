# 0009 Audio path without MCLK and without full duplex

Status: accepted
Date: 2026-12-21

## Context
On the Adv, microphone and speaker share the ES8311 codec on one I²S bus without an MCLK line (M5Unified). The
NS4150B amplifier has no control pin. Tests showed: the codec did not start, push-to-talk aborted, answers clipped,
playback sounded distorted, and every playback start pops.

## Decision
- **32 bits per channel:** without MCLK the codec clocks from BCLK. At 16 bits (512 kHz) ESPHome's table has no
  entry and the codec fails; 32 bits (1.024 MHz) works.
- **No full duplex:** microphone and speaker never run at the same time. The talk key pauses playback, waits until the mixer
  inputs have stopped, stops the speaker and then starts the microphone. `full_duplex` would force both onto one
  slot configuration (distorted sound) and costs RAM.
- **End of recording:** `voice_assistant.stop` aborts the pipeline in Home Assistant. Releasing the talk key therefore mutes the
  microphone, and Home Assistant's voice activity detection ends the recording (about 1 s).
- **Levels:** `mic_gain: 6DB`. The speaker component sets the codec to +32 dB at start, so the "Maximum volume"
  entity (65 %) sets the level after boot.
- **Muted while idle:** the DAC is muted whenever no source plays, so the bus starting and stopping (the codec's
  clock) happens while muted. This removed the pops before and after playback.
- **Battery over silence:** the speaker turns off 10 s after playback. Running it permanently would avoid pops but
  keep the CPU awake.

## Consequences
No pops left in normal use; the codec still pops once when the device boots. No stereo over headphones, the ES8311 has one DAC.
