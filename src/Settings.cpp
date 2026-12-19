#include "Settings.hpp"
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <algorithm>
#include <fmt/format.h>
using namespace geode::prelude;
namespace pib {
namespace {
    Settings g_settings;
    std::function<void()> g_onChanged;

    void notifyChanged() {
        if (g_onChanged) g_onChanged();
    }

    void reload() {
        auto mod = Mod::get();
        g_settings.maxAllowedDelay = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("maximum-buffer-ticks")), 0, 80);
        g_settings.maxDelay = std::clamp(mod->getSavedValue<int>("buffer-ticks", 40), 0, g_settings.maxAllowedDelay);
        g_settings.enabled = mod->getSettingValue<bool>("buffer-enabled");
        g_settings.bufferReleases = mod->getSettingValue<bool>("buffer-releases");
        g_settings.showStatus = mod->getSettingValue<bool>("show-status");
        g_settings.showMobileControls = mod->getSettingValue<bool>("show-mobile-controls");
        g_settings.logSaves = mod->getSettingValue<bool>("log-saves");
        g_settings.jumpHorizon = static_cast<int>(mod->getSettingValue<int64_t>("jump-horizon"));
        g_settings.holdHorizon = static_cast<int>(mod->getSettingValue<int64_t>("hold-horizon"));
        g_settings.selfCheck = mod->getSettingValue<bool>("self-check");
        g_settings.ignoreTwoPlayer = false;
        mod->setSavedValue<int>("buffer-ticks", g_settings.maxDelay);
    }
}
Settings const& settings() { return g_settings; }
std::string currentModeName() {
    auto const& s = settings();
    return fmt::format("{} ticks / {:.2f} frames{}", s.maxDelay, s.maxDelay / 4.0, s.enabled ? "" : " (OFF)");
}
void adjustBuffer(int amount) {
    auto mod = Mod::get();
    auto next = std::clamp(settings().maxDelay + amount, 0, settings().maxAllowedDelay);
    if (next == settings().maxDelay) {
        log::info("[FrameBuffer] Buffer limit reached: {} ticks", next);
        return;
    }
    mod->setSavedValue<int>("buffer-ticks", next);
    reload();
    notifyChanged();
    log::info("[FrameBuffer] Buffer set to {} ticks ({:.2f} frames)", next, next / 4.0);
}
void toggleBuffer() {
    Mod::get()->setSettingValue<bool>("buffer-enabled", !settings().enabled);
    reload();
    notifyChanged();
    log::info("[FrameBuffer] {}", settings().enabled ? "Buffer enabled" : "Buffer disabled");
}
void resetBuffer() {
    Mod::get()->setSavedValue<int>("buffer-ticks", std::min(40, settings().maxAllowedDelay));
    reload();
    notifyChanged();
    log::info("[FrameBuffer] Buffer reset to {} ticks", settings().maxDelay);
}
void adjustMaximumBuffer(int amount) {
    auto mod = Mod::get();
    auto next = std::clamp(settings().maxAllowedDelay + amount, 0, 80);
    mod->setSettingValue<int64_t>("maximum-buffer-ticks", next);
    reload();
    notifyChanged();
    log::info("[FrameBuffer] Maximum buffer window set to {} ticks", settings().maxAllowedDelay);
}
void adjustJumpHorizon(int amount) {
    auto mod = Mod::get();
    auto next = std::clamp(settings().jumpHorizon + amount, 16, 240);
    mod->setSettingValue<int64_t>("jump-horizon", next);
    reload();
    notifyChanged();
    log::info("[FrameBuffer] Jump prediction horizon set to {} ticks", settings().jumpHorizon);
}
void adjustHoldHorizon(int amount) {
    auto mod = Mod::get();
    auto next = std::clamp(settings().holdHorizon + amount, 4, 60);
    mod->setSettingValue<int64_t>("hold-horizon", next);
    reload();
    notifyChanged();
    log::info("[FrameBuffer] Hold prediction horizon set to {} ticks", settings().holdHorizon);
}
void toggleBufferReleases() {
    auto mod = Mod::get();
    mod->setSettingValue<bool>("buffer-releases", !settings().bufferReleases);
    reload();
    notifyChanged();
}
void toggleLogging() {
    auto mod = Mod::get();
    mod->setSettingValue<bool>("log-saves", !settings().logSaves);
    reload();
    notifyChanged();
}
void toggleStatus() {
    auto mod = Mod::get();
    mod->setSettingValue<bool>("show-status", !settings().showStatus);
    reload();
    notifyChanged();
}
void toggleSelfCheck() {
    auto mod = Mod::get();
    mod->setSettingValue<bool>("self-check", !settings().selfCheck);
    reload();
    notifyChanged();
}
void toggleMobileControls() {
    auto mod = Mod::get();
    mod->setSettingValue<bool>("show-mobile-controls", !settings().showMobileControls);
    reload();
    notifyChanged();
}
void initSettings(std::function<void()> onChanged) {
    g_onChanged = std::move(onChanged);
    reload();
    listenForAllSettingChanges([](std::string_view, std::shared_ptr<SettingV3>) {
        reload();
        notifyChanged();
    });
}
}