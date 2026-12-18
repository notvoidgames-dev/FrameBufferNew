# FrameBuffer

Windows Geode mod for Geometry Dash 2.2091 / Geode 6.1.0.

This branch integrates a collision-aware predictive input engine adapted from
[ZakME/GDPredictiveInputModGeode](https://github.com/ZakME/GDPredictiveInputModGeode).
The upstream project is GPL-3.0; see the included LICENSE. The engine is not
claimed to be fully tested in this repository yet.

## Controls
- **Shift:** increase the prediction window by one physics tick (1/240 second).
- **Ctrl:** decrease it by one physics tick.
- **F7:** toggle predictive buffering.
- **F8:** reset to 40 ticks (10 frames).
- Default maximum: 40 ticks (10 frames). Change **Maximum buffer window**
  in Geode settings up to 80 ticks (20 frames) to allow a custom larger range.

## Support and limitations
The reference predictor supports Cube, Ball, UFO, Wave, Robot and Spider.
Ship and Swing inputs pass through unchanged. Inputs around unsupported portals,
teleports, speed/mirror changes and uncertain situations are not delayed.
Moving objects and complex dual-mode interactions may not be predicted perfectly.
Unknown predictions are never treated as safe.

Disable Click Between Frames while testing. This is a gameplay assist and should
not be used for leaderboard/list submissions unless their rules explicitly allow it.
