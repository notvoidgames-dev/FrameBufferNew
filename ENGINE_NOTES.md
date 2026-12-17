# Collision-aware input engine design notes

This is intentionally a design note, not a claim that the engine is already implemented.

1. Capture physical press and release edges once. Do not repeatedly sample a held key and synthesize extra presses.
2. Keep an input record with edge type, original timestamp/update, target player/mode, and a unique sequence number.
3. Predict candidate future states over the configured window using isolated simulation state. Never mutate the live player while predicting.
4. Compare the immediate-input outcome with delayed candidate outcomes. Queue only if the immediate outcome is lethal and a later candidate is non-lethal.
5. Replay the edge exactly once at the first valid candidate update. Preserve release semantics and discard stale queued edges.
6. Reset prediction state on death, respawn, checkpoint restore, practice reset, level transition, and pause/resume as appropriate.
7. Keep per-mode support explicit. Unsupported modes must pass inputs through unchanged.
8. Console events must be emitted from confirmed state transitions, not predictions alone. Include current frame window and queued count.
9. Test deterministic scenarios at 2.2091: orb timing, pads, portals, gravity changes, mode changes, dual, checkpoints, rapid taps, held inputs, death/restart, and FPS variations.

A future implementation should inspect and independently implement the required behavior against the target SDK/API; do not assume 2.208 bindings or addresses are valid on 2.2091.
