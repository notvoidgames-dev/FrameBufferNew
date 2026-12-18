# Changelog

## 1.1.3
- Preserve the same delay offset for a release that arrives before its queued
  press has fired, preventing a long hold from collapsing into a short tap.
- Clear pending input on death, restart/reset and level exit; reset debug prediction state between levels.
- Keep learned press/hold timing separate for each game mode. This prevents input rhythm from another mode skewing predictions.
- Schedule Wave/UFO follow-up inputs relative to each candidate tick, not the start of the simulation window.
- Treat hold-mode predictions as Unknown unless the expected follow-up edge
  is simulated; require the next UFO tap as well as the Wave flip, and raise
  the default hold horizon to 32 ticks.
- Update project documentation to match the implemented engine and CBF behavior.

## 1.1.2
- Add optional Click Between Frames detection and synchronized Click on Steps path.
- Add Wave and Robot release-edge handling.
- Add automatic version labels to Geode's mod name and Windows build artifacts.
