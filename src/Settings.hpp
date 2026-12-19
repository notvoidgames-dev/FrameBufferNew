#pragma once
#include <functional>
#include <string>

namespace pib {
    struct Settings {
        int maxDelay = 40;
        int maxAllowedDelay = 40;
        bool enabled = true;
        bool bufferReleases = true;
        bool showStatus = true;
        bool showMobileControls = true;
        bool logSaves = true;
        int jumpHorizon = 120;
        int holdHorizon = 40;
        bool selfCheck = false;
        bool ignoreTwoPlayer = false;
    };
    Settings const& settings();
    std::string currentModeName();
    void adjustBuffer(int amount);
    void toggleBuffer();
    void resetBuffer();
    void adjustMaximumBuffer(int amount);
    void adjustJumpHorizon(int amount);
    void adjustHoldHorizon(int amount);
    void toggleBufferReleases();
    void toggleLogging();
    void toggleStatus();
    void toggleMobileControls();
    void toggleSelfCheck();
    void initSettings(std::function<void()> onChanged);
}