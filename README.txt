FRAMEBUFFER - README
====================

WHAT THIS PROJECT IS
--------------------
FrameBuffer is a Windows Geode mod project targeting Geometry Dash 2.2091
and the Geode 6.1.0 SDK line.

The mod metadata and logo are included so that, after it is successfully
built and installed, it appears in Geode's installed-mod list with the name
"FrameBuffer", its own icon, and a View page like the example screenshot.

CURRENT FUNCTIONALITY
---------------------
- Opens a Windows diagnostic console when Geometry Dash loads the mod.
- SHIFT increases the selected frame-window counter by one.
- CTRL decreases the counter by one.
- The counter is clamped from 0 to 60 frames.
- The selected counter is saved between sessions.
- Geode's keybind settings allow the two keys to be remapped.
- Console and Geode logs report the selected counter.

IMPORTANT LIMITATION
--------------------
This build is NOT yet a working collision-aware input-buffer mod. The code
currently provides the discoverable Geode mod, adjustable frame counter,
persistence, keybinds, and diagnostic console. It does not yet predict player
physics, decide whether an early click would be lethal, or replay that click
on a later safe frame. The console deliberately prints
"input engine: NOT IMPLEMENTED" so it never pretends a click was buffered.

A real Monster-style implementation needs a 2.2091-specific prediction
system that safely simulates future player states without changing the live
player, then queues and replays only inputs whose later predicted state is
safe. That part needs dedicated in-game testing and is not claimed complete.

PROJECT FILES
-------------
mod.json          Geode mod identity, target versions, and keybind settings.
logo.png          Icon shown in Geode's mod list and View page.
src/main.cpp      Mod startup, console, keybind handlers, and saved counter.
CMakeLists.txt    Geode SDK build configuration.
README.txt        This file.
INSTALL.txt       Windows build/install instructions.
ENGINE_STATUS.txt Detailed status and remaining input-engine work.
about.md          Description displayed by Geode.

See INSTALL.txt before building.
