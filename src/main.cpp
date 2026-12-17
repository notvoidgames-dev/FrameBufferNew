#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/SettingV3.hpp>

#include <algorithm>
#include <cstdio>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <Windows.h>
#endif

using namespace geode::prelude;

namespace {
    constexpr int kMinimumFrames = 0;
    constexpr int kMaximumFrames = 60;

    int g_bufferFrames = 0;
    bool g_consoleReady = false;

    void openDiagnosticConsole() {
#ifdef _WIN32
        if (!g_consoleReady) {
            // AllocConsole returns false if a console is already attached.
            // That is not fatal; Geode's own log remains available either way.
            if (AllocConsole()) {
                FILE* output = nullptr;
                freopen_s(&output, "CONOUT$", "w", stdout);
                freopen_s(&output, "CONOUT$", "w", stderr);
            }
            SetConsoleTitleW(L"FrameBuffer - Geometry Dash diagnostics");
            g_consoleReady = true;
        }
#endif
        log::info("[FrameBuffer] Diagnostic console initialized.");
    }

    void printStatus(char const* message) {
        log::info("[FrameBuffer] {} | selected window: {} frame(s) | input engine: NOT IMPLEMENTED", message, g_bufferFrames);
#ifdef _WIN32
        if (g_consoleReady) {
            std::printf("[FrameBuffer] %s | selected window: %d frame(s) | input engine: NOT IMPLEMENTED\n",
                message, g_bufferFrames);
            std::fflush(stdout);
        }
#endif
    }

    void changeFrameWindow(int delta) {
        auto const previous = g_bufferFrames;
        g_bufferFrames = std::clamp(g_bufferFrames + delta, kMinimumFrames, kMaximumFrames);

        if (g_bufferFrames == previous) {
            printStatus(delta > 0 ? "Already at maximum (60)" : "Already at zero");
            return;
        }

        Mod::get()->setSavedValue("buffer-frames", g_bufferFrames);
        printStatus(delta > 0 ? "SHIFT pressed: window increased" : "CTRL pressed: window decreased");
    }
}

$on_game(Loaded) {
    openDiagnosticConsole();

    g_bufferFrames = Mod::get()->getSavedValue<int>("buffer-frames", 0);
    g_bufferFrames = std::clamp(g_bufferFrames, kMinimumFrames, kMaximumFrames);
    printStatus("FrameBuffer loaded");

    listenForKeybindSettingPresses("increase-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) {
            changeFrameWindow(+1);
        }
    });

    listenForKeybindSettingPresses("decrease-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (down && !repeat) {
            changeFrameWindow(-1);
        }
    });
}
