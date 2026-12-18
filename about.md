# FrameBuffer

Collision-aware predictive input buffering for Geometry Dash 2.2091.

**Default controls**
- Shift: increase the prediction window by one physics tick.
- Ctrl: decrease the prediction window by one physics tick.
- F7: toggle predictive buffering.
- F8: reset to 40 ticks (10 frames).

Click Between Frames is optional. FrameBuffer uses its own queue without CBF
and enables CBF Click on Steps temporarily when the supported CBF mod is active.
Wave and Robot release edges are handled as well as press edges.
