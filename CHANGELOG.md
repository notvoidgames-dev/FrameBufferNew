# Changelog

## 1.1.4
- Add an F1-toggled in-game control center for buffer, prediction horizons,
  release handling, HUD visibility and self-check settings.
- Keep F7/F8 and Shift/Ctrl shortcuts available.
- Pause gameplay while the control center is open and restore the prior pause state when it closes.

## 1.1.3
- Preserve the same delay offset for a release that arrives before its queued
  press has fired, preventing a long hold from collapsing into a short tap.
- Clear pending input on death, restart/reset and level exit; reset debug prediction and rhythm timestamps between levels.
- Keep learned press/hold timing separate for each game mode. This prevents input rhythm from another mode skewing predictions.
- Schedule Wave/UFO follow-up inputs relative to each candidate tick, not the start of the simulation window.
- Treat hold-mode predictions as Unknown unless the next Wave flip or full
  UFO tap/release cycle and three follow-through physics ticks are simulated;
  default horizon is 40 ticks.
- Update project documentation to match the implemented engine and CBF behavior.
- Keep CBF optional; the standalone input queue remains the fallback when CBF is absent.
- Mark the exact required Wave/UFO follow-up event so a same-tick queued input cannot satisfy the safety check by accident.

## 1.1.2
- Add optional Click Between Frames detection and synchronized Click on Steps path.
- Add Wave and Robot release-edge handling.
- Add automatic version labels to Geode's mod name and Windows build artifacts.
