

#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/SettingV3.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace FrameBuffer {

    constexpr int MIN_FRAMES = 0;
    constexpr int MAX_FRAMES = 60;

    int bufferFrames = 0;

    void logStatus(char const* message) {
        log::info(
            "[FrameBuffer] {} | Buffer: {}/{} frames",
            message,
            bufferFrames,
            MAX_FRAMES
        );
    }

    void saveBuffer() {
        Mod::get()->setSavedValue<int>(
            "buffer-frames",
            bufferFrames
        );
    }

    void changeBuffer(int amount) {
        const int oldValue = bufferFrames;

        bufferFrames = std::clamp(
            bufferFrames + amount,
            MIN_FRAMES,
            MAX_FRAMES
        );

        if (oldValue == bufferFrames) {
            logStatus(
                amount > 0
                    ? "Maximum buffer reached"
                    : "Minimum buffer reached"
            );
            return;
        }

        saveBuffer();

        logStatus(
            amount > 0
                ? "Buffer increased"
                : "Buffer decreased"
        );
    }

    void loadBuffer() {
        bufferFrames = Mod::get()->getSavedValue<int>(
            "buffer-frames",
            0
        );

        bufferFrames = std::clamp(
            bufferFrames,
            MIN_FRAMES,
            MAX_FRAMES
        );

        logStatus("FrameBuffer loaded");
    }

    void registerKeybinds() {

        // SHIFT: Increase buffer by one frame.
        listenForKeybindSettingPresses(
            "increase-buffer",
            [](Keybind const&, bool down, bool repeat, double) {
                if (!down || repeat) {
                    return;
                }

                changeBuffer(1);
            }
        );

        // CTRL: Decrease buffer by one frame.
        listenForKeybindSettingPresses(
            "decrease-buffer",
            [](Keybind const&, bool down, bool repeat, double) {
                if (!down || repeat) {
                    return;
                }

                changeBuffer(-1);
            }
        );
    }
}

$on_game(Loaded) {
    FrameBuffer::loadBuffer();
    FrameBuffer::registerKeybinds();
}
