# Changelog

## 1.1.3
- Preserve the same delay offset for a release that arrives before its queued
  press has fired, preventing a long hold from collapsing into a short tap.
- Clear pending input and debug state when a real player dies or a level exits.
- Update project documentation to match the implemented engine and CBF behavior.

## 1.1.2
- Add optional Click Between Frames detection and synchronized Click on Steps path.
- Add Wave and Robot release-edge handling.
- Add automatic version labels to Geode's mod name and Windows build artifacts.
