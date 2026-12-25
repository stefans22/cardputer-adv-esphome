# 0008 Controls with four tabs

Status: superseded by 0016
Date: 2026-12-21

## Context
The first design had six separate views, and Tab only linked favorites and music. In tests the music view was hard
to find, and voice and text input belonged together, as in Home Assistant's Assist.

## Decision
- Four tabs in the status bar as icons: Favorites, Search, Assist, Music. Tab always cycles through them.
- The control view is a sub-view (from favorites or search). There is no separate push-to-talk view: Assist shows
  the phase, the history and an input field; G0 jumps there from any tab.
- The search suggestion is accepted with Fn + → instead of Tab, so Tab stays unambiguous.
- Ctrl + Space is the emergency stop everywhere: playback, spoken answer, speaker and microphone off.
- The status LED is red while the microphone runs and blue during sound output (green is taken by the charge LED).

## Consequences
Fewer modes and one key for navigation. Typed questions (stage 4) are part of the Assist tab.
