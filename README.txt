FRAMEBUFFER - README
====================

FrameBuffer is a Windows Geode mod for Geometry Dash 2.2091 and Geode 6.1.0.
It uses predictive simulation to delay an input only when an immediate input
is predicted to be lethal and a later physics tick is confirmed safe.

CONTROLS
--------
SHIFT = increase prediction window by 1 physics tick (1/240 second)
CTRL  = decrease prediction window by 1 physics tick
F7    = toggle predictive buffering
F8    = reset to 40 ticks (10 frames)

The default window is 40 physics ticks. Geode settings allow a maximum of
80 ticks (20 frames).

CBF
---
Click Between Frames is optional. If syzzi.click_between_frames is installed
and enabled, FrameBuffer temporarily enables CBF's Click on Steps option to
synchronize input timing. The previous setting is restored when leaving the
level. Without CBF, FrameBuffer uses its own input queue.

MODE SUPPORT
------------
Cube, Ball, UFO, Wave, Robot and Spider are supported. Wave and Robot also
handle release edges. Ship and Swing pass through unchanged. Unsupported or
uncertain situations pass through instead of being treated as safe.

Percentage saving is disabled while FrameBuffer is loaded, including 100%
completion. This prevents assisted runs from updating level records.

The source is still subject to in-game testing. A successful build alone does
not prove every level, mode or CBF interaction behaves correctly.
