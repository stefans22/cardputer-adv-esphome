# Media player

The device appears in Home Assistant as a media player and can be selected in Music Assistant, mainly for podcasts
over headphones or the built-in speaker. Spoken answers from push-to-talk share the speaker through a mixer.

## Limits without PSRAM

- Streams arrive as MP3 at 64 kbit/s, 16 kHz mono, with a buffer of about 4 s. Home Assistant converts every stream
  to that format. Fine for speech, thin for music.
- Large TCP windows are off (`network: enable_high_performance: false`). With them, a paused stream filled the
  network buffers until the heap was gone.
- Free heap during playback is about 91 KB. Don't plan a BLE proxy on top.
- Stereo is not possible, the ES8311 has a single DAC; the headphone jack carries the same mono signal.

## Network

Home Assistant hands ESPHome players a URL on its own configured local address (for Music Assistant: the stream
server's address). If the device cannot reach it, e.g. because Home Assistant is published under an HTTPS name that
only resolves in another network, set `rewrite_stream_urls: "true"` in `cardputer-remote.yaml`. The device then
replaces the host with the IP Home Assistant connects from and uses plain HTTP (ADR 0007). Requirements: the device
reaches Home Assistant on TCP 8123 and Music Assistant's stream port, and Music Assistant runs on the same machine.

## Volume and sounds

- "Player" volume (HA, Music Assistant) is the normal control. It is kept in RTC memory, not flash, so changing it
  causes no flash wear; it survives deep sleep and starts at 50 % after a power loss.
- "Maximum volume" is the codec's base level; 65 % works, higher clips the small speaker.
- The amplifier has no mute pin. The codec's DAC is therefore muted whenever nothing plays, so the audio bus can
  start and stop without a pop. The speaker stays on for 10 s after playback; running it permanently would keep
  the CPU awake.

## Push-to-talk during playback

G0 pauses playback, waits until the mixer inputs have stopped, stops the speaker and then starts the microphone.
After the answer, playback resumes.
