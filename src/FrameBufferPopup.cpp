#include "FrameBufferPopup.hpp"

#include "Settings.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/label_nodes/CCLabelBMFont.h>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/loader/Loader.hpp>

using namespace geode::prelude;
using namespace pib;

namespace {
    FrameBufferPopup* g_openPopup = nullptr;
    bool g_pausedGameForPopup = false;

    void resumeGamePausedByPopup() {
        if (!g_pausedGameForPopup) return;
        g_pausedGameForPopup = false;

        // PauseLayer::onResume removes the native pause layer and resumes the
        // exact gameplay pause created when this popup was opened. Queue it so
        // the FrameBuffer popup can finish closing before the pause layer exits.
        Ref<PlayLayer> pausedLayer = PlayLayer::get();
        Loader::get()->queueInMainThread([pausedLayer] {
            if (auto scene = CCScene::get()) {
                if (auto pause = scene->getChildByType<PauseLayer>(0)) {
                    pause->onResume(pause);
                    return;
                }
            }

            // Fallback for an unusual case where GD paused the PlayLayer but
            // did not leave a PauseLayer in the scene.
            if (pausedLayer && pausedLayer->m_isPaused) {
                pausedLayer->resume();
            }
        });
    }

    constexpr int BUFFER_DOWN = 1;
    constexpr int BUFFER_UP = 2;
    constexpr int MAXIMUM_DOWN = 3;
    constexpr int MAXIMUM_UP = 4;
    constexpr int JUMP_DOWN = 5;
    constexpr int JUMP_UP = 6;
    constexpr int HOLD_DOWN = 7;
    constexpr int HOLD_UP = 8;
    constexpr int TOGGLE_BUFFER = 9;
    constexpr int TOGGLE_RELEASES = 10;
    constexpr int TOGGLE_HUD = 11;
    constexpr int TOGGLE_SELF_CHECK = 12;
    constexpr int RESET_BUFFER = 13;
    constexpr int TOGGLE_LOGGING = 14;

    cocos2d::CCLabelBMFont* makeMenuLabel(CCNode* parent, float x, float y, float scale) {
        auto label = cocos2d::CCLabelBMFont::create("", "bigFont.fnt");
        label->setScale(scale);
        label->setPosition({ x, y });
        parent->addChild(label);
        return label;
    }
}

FrameBufferPopup::~FrameBufferPopup() {
    if (g_openPopup == this) {
        g_openPopup = nullptr;
        resumeGamePausedByPopup();
    }
}

FrameBufferPopup* FrameBufferPopup::create() {
    auto ret = new FrameBufferPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void FrameBufferPopup::toggle() {
    if (g_openPopup) {
        g_openPopup->onClose(nullptr);
        return;
    }

    auto popup = FrameBufferPopup::create();
    if (!popup) {
        log::error("[FrameBuffer] Failed to create settings menu");
        return;
    }

    // Pause only the active level, never the Cocos director. The director must
    // keep running so the popup can animate, accept input and close normally.
    if (auto play = PlayLayer::get(); play && !play->m_isPaused &&
        !play->m_hasCompletedLevel)
    {
        play->pauseGame(false);
        g_pausedGameForPopup = play->m_isPaused;
    }

    g_openPopup = popup;
    popup->show();
}

void FrameBufferPopup::onClose(CCObject* sender) {
    if (g_openPopup == this) g_openPopup = nullptr;
    Popup::onClose(sender);
    resumeGamePausedByPopup();
}

bool FrameBufferPopup::init() {
    if (!Popup::init(460.f, 400.f)) return false;

    setTitle("FrameBuffer Settings", "goldFont.fnt", 0.68f);

    auto note = cocos2d::CCLabelBMFont::create(
        "F1 closes this menu  |  Shift/Ctrl: buffer  |  F7: toggle  |  F8: reset",
        "chatFont.fnt"
    );
    note->setScale(0.42f);
    note->setColor({ 190, 215, 230 });
    note->setPosition({ 230.f, 352.f });
    m_mainLayer->addChild(note);

    auto compatibility = cocos2d::CCLabelBMFont::create("", "chatFont.fnt");
    compatibility->setScale(0.42f);
    compatibility->setPosition({ 230.f, 332.f });
    compatibility->setColor({ 170, 210, 190 });
    bool cbfLoaded = Loader::get()->getLoadedMod("syzzi.click_between_frames") != nullptr;
    compatibility->setString(cbfLoaded
        ? "CBF detected - automatic compatibility enabled"
        : "CBF optional - standalone input buffering ready");
    m_mainLayer->addChild(compatibility);

    m_bufferValue = makeMenuLabel(m_mainLayer, 230.f, 307.f, 0.48f);
    m_maximumValue = makeMenuLabel(m_mainLayer, 230.f, 272.f, 0.48f);
    m_jumpValue = makeMenuLabel(m_mainLayer, 230.f, 237.f, 0.48f);
    m_holdValue = makeMenuLabel(m_mainLayer, 230.f, 202.f, 0.48f);

    // Three compact behavior toggles across the first row, then display/debug options below.
    m_bufferState = makeMenuLabel(m_mainLayer, 80.f, 112.f, 0.34f);
    m_releaseState = makeMenuLabel(m_mainLayer, 230.f, 112.f, 0.34f);
    m_loggingState = makeMenuLabel(m_mainLayer, 380.f, 112.f, 0.34f);
    m_hudState = makeMenuLabel(m_mainLayer, 120.f, 54.f, 0.42f);
    m_selfCheckState = makeMenuLabel(m_mainLayer, 340.f, 54.f, 0.42f);

    auto menu = CCMenu::create();
    menu->setContentSize({ 460.f, 400.f });
    menu->ignoreAnchorPointForPosition(false);
    menu->setPosition({ 230.f, 200.f });
    m_mainLayer->addChild(menu);

    addActionButton(menu, "-1", BUFFER_DOWN, { 90.f, 286.f });
    addActionButton(menu, "+1", BUFFER_UP, { 370.f, 286.f });
    addActionButton(menu, "-4", MAXIMUM_DOWN, { 90.f, 251.f });
    addActionButton(menu, "+4", MAXIMUM_UP, { 370.f, 251.f });
    addActionButton(menu, "-4", JUMP_DOWN, { 90.f, 216.f });
    addActionButton(menu, "+4", JUMP_UP, { 370.f, 216.f });
    addActionButton(menu, "-4", HOLD_DOWN, { 90.f, 181.f });
    addActionButton(menu, "+4", HOLD_UP, { 370.f, 181.f });

    addActionButton(menu, "Reset 40", RESET_BUFFER, { 230.f, 150.f });
    addActionButton(menu, "Toggle", TOGGLE_BUFFER, { 80.f, 86.f });
    addActionButton(menu, "Toggle", TOGGLE_RELEASES, { 230.f, 86.f });
    addActionButton(menu, "Toggle", TOGGLE_LOGGING, { 380.f, 86.f });
    addActionButton(menu, "Toggle", TOGGLE_HUD, { 120.f, 28.f });
    addActionButton(menu, "Toggle", TOGGLE_SELF_CHECK, { 340.f, 28.f });

    refreshValues();
    return true;
}

void FrameBufferPopup::addActionButton(CCMenu* menu, char const* text, int tag, CCPoint position) {
    auto sprite = ButtonSprite::create(text, "goldFont.fnt", "GJ_button_04.png", 0.68f);
    auto item = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(FrameBufferPopup::onAction));
    item->setTag(tag);
    item->setPosition(position);
    menu->addChild(item);
}

void FrameBufferPopup::refreshValues() {
    auto const& cfg = settings();
    m_bufferValue->setString(fmt::format(
        "Buffer window: {} ticks / {:.2f} frames", cfg.maxDelay, cfg.maxDelay / 4.0
    ).c_str());
    m_maximumValue->setString(fmt::format(
        "Maximum allowed: {} ticks", cfg.maxAllowedDelay
    ).c_str());
    m_jumpValue->setString(fmt::format(
        "Jump prediction horizon: {} ticks", cfg.jumpHorizon
    ).c_str());
    m_holdValue->setString(fmt::format(
        "Hold prediction horizon: {} ticks", cfg.holdHorizon
    ).c_str());

    m_bufferState->setString(fmt::format(
        "Buffer: {}", cfg.enabled ? "ON" : "OFF"
    ).c_str());
    m_releaseState->setString(fmt::format(
        "W/R releases: {}", cfg.bufferReleases ? "ON" : "OFF"
    ).c_str());
    m_loggingState->setString(fmt::format(
        "Input logs: {}", cfg.logSaves ? "ON" : "OFF"
    ).c_str());
    m_hudState->setString(fmt::format(
        "HUD: {}", cfg.showStatus ? "ON" : "OFF"
    ).c_str());
    m_selfCheckState->setString(fmt::format(
        "Self-check: {}", cfg.selfCheck ? "ON" : "OFF"
    ).c_str());
}

void FrameBufferPopup::onAction(CCObject* sender) {
    auto tag = static_cast<CCNode*>(sender)->getTag();
    switch (tag) {
        case BUFFER_DOWN: adjustBuffer(-1); break;
        case BUFFER_UP: adjustBuffer(1); break;
        case MAXIMUM_DOWN: adjustMaximumBuffer(-4); break;
        case MAXIMUM_UP: adjustMaximumBuffer(4); break;
        case JUMP_DOWN: adjustJumpHorizon(-4); break;
        case JUMP_UP: adjustJumpHorizon(4); break;
        case HOLD_DOWN: adjustHoldHorizon(-4); break;
        case HOLD_UP: adjustHoldHorizon(4); break;
        case TOGGLE_BUFFER: toggleBuffer(); break;
        case TOGGLE_RELEASES: toggleBufferReleases(); break;
        case TOGGLE_LOGGING: toggleLogging(); break;
        case TOGGLE_HUD: toggleStatus(); break;
        case TOGGLE_SELF_CHECK: toggleSelfCheck(); break;
        case RESET_BUFFER: resetBuffer(); break;
        default: return;
    }
    refreshValues();
}
