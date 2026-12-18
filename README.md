# FrameBuffer

Windows Geode mod for Geometry Dash 2.2091 / Geode 6.1.0.

The predictive input engine simulates candidate physics ticks and only delays
an input when the immediate timing is predicted to kill the player and a later
timing is confirmed safe. Unknown predictions pass through immediately.

## In-game control center

Press **F1** to open or close the FrameBuffer control center. It lets you adjust
the current buffer, maximum buffer window, prediction horizons, buffering
enable state, Wave/Robot release handling, HUD visibility and prediction
self-check without leaving the level. The game is paused while the menu is open.

## Controls

- **F1:** open/close the in-game control center.
- **Shift:** increase the prediction window by one physics tick (1/240 second).
- **Ctrl:** decrease it by one physics tick.
- **F7:** toggle predictive buffering.
- **F8:** reset the window to 40 ticks (10 frames).
- Default maximum: 40 ticks (10 frames). Geode settings can raise the maximum
  to 80 ticks (20 frames).
- Hold-mode prediction horizon defaults to 40 ticks. A delayed timing is
  treated as uncertain unless the next Wave flip or full UFO tap/release cycle,
  plus three follow-through physics ticks, fit inside the horizon.

## CBF compatibility

Click Between Frames is optional. FrameBuffer works with its own tick queue
when CBF is not installed. When the supported CBF mod
(`syzzi.click_between_frames`) is loaded and enabled, FrameBuffer temporarily
enables CBF's **Click on Steps** option for synchronized 240-TPS input timing,
then restores the previous setting when the level is exited.

## Supported modes and limits

Cube, Ball, UFO, Wave, Robot and Spider inputs are supported. Wave and Robot
also use press/release timing. Ship and Swing pass through unchanged.
Inputs around unsupported portals, teleports, speed/mirror changes and other
uncertain situations are not delayed. Moving objects and complex dual-mode
interactions may not be predicted perfectly.

Percentage saving is disabled while FrameBuffer is loaded, including a 100%
completion, so assisted attempts do not update level records. Do not use this
mod for leaderboard/list submissions unless those rules explicitly allow it.

The code has successful Windows CI builds, but the latest changes still need
in-game testing across modes and with/without CBF.
