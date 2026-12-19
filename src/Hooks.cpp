#include "FrameBufferPopup.hpp"
#include "InputQueue.hpp"
#include "Predictor.hpp"
#include "Settings.hpp"
#include "Simulator.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/label_nodes/CCLabelBMFont.h>
#include <Geode/cocos/layers_scenes_transitions_nodes/CCLayer.h>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/Loader.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace geode::prelude;
using namespace pib;

namespace {
    std::string lastSave;
    int g_saves = 0;

    // CBF replays timestamped inputs immediately before processCommands.
    // When it is present, temporarily use its 240-TPS Click on Steps mode so
    // FrameBuffer's physics-tick queue and CBF's step queue share one clock.
    Mod* g_cbfMod = nullptr;
    bool g_cbfOriginalClickOnSteps = false;
    bool g_cbfCompatibility = false;

    bool cbfTimingActive() {
        return g_cbfCompatibility && g_cbfMod &&
            (!g_cbfMod->hasSetting("soft-toggle") ||
                !g_cbfMod->getSettingValue<bool>("soft-toggle"));
    }

    void enableCbfCompatibility() {
        auto cbf = Loader::get()->getLoadedMod("syzzi.click_between_frames");
        if (!cbf || !cbf->hasSetting("click-on-steps") ||
            (cbf->hasSetting("soft-toggle") && cbf->getSettingValue<bool>("soft-toggle"))) {
            g_cbfMod = nullptr;
            g_cbfCompatibility = false;
            return;
        }

        g_cbfMod = cbf;
        g_cbfOriginalClickOnSteps = cbf->getSettingValue<bool>("click-on-steps");
        g_cbfCompatibility = true;

        if (!g_cbfOriginalClickOnSteps) {
            cbf->setSettingValue<bool>("click-on-steps", true);
        }

        log::info(
            "[FrameBuffer] CBF detected; temporarily using CBF Click on Steps for synchronized 240-TPS input timing."
        );
    }

    void restoreCbfCompatibility() {
        if (!g_cbfCompatibility) return;

        // Restore only if the value is still the one FrameBuffer set. This
        // avoids overwriting a change the user made while playing.
        if (g_cbfMod && !g_cbfOriginalClickOnSteps &&
            g_cbfMod->getSettingValue<bool>("click-on-steps"))
        {
            g_cbfMod->setSettingValue<bool>("click-on-steps", false);
        }

        g_cbfMod = nullptr;
        g_cbfCompatibility = false;
    }

    // The level being played. PlayLayer::get() can't be used: it reads
    // GameManager::m_playLayer, which is misplaced in the 2.2091 bindings.
    // Deliberately a raw pointer: Geode's WeakRef retains the layer and frees
    // it later from whatever code next locks it, which crashes GD. It is
    // cleared in onQuit and when the layer's fields are destroyed.
    PlayLayer* g_playLayer = nullptr;

    PlayLayer* currentPlayLayer() {
        return g_playLayer;
    }

    // A real jump input reached the game during the current tick.
    bool g_inputThisTick = false;

    // Prediction self-check: compares a 30-tick no-input prediction with what
    // the real player actually does.
    constexpr int kCheckTicks = 30;
    struct PendingCheck {
        bool pending = false;
        long long dueTick = 0;
        float x = 0.f;
        float y = 0.f;
        bool predictedDeath = false;
        Gamemode mode = Gamemode::Cube;
    } g_check;
    struct CheckStats {
        int samples = 0;
        double sumError = 0.0;
        double maxError = 0.0;
        int deathsAgreed = 0;
        int deathsMissed = 0;
        int deathsFalse = 0;
    } g_stats;

    void logCheckSummary() {
        log::info(
            "self-check: {} samples, mean error {:.3f}, max error {:.3f} units; deaths predicted+happened {}, "
            "happened but not predicted {}, predicted but didn't happen {}; inputs saved {}",
            g_stats.samples, g_stats.samples ? g_stats.sumError / g_stats.samples : 0.0, g_stats.maxError,
            g_stats.deathsAgreed, g_stats.deathsMissed, g_stats.deathsFalse, g_saves
        );
    }
}

class $modify(PIBPlayLayer, PlayLayer) {
    struct Fields {
        Ref<CCLayer> simContainer;
        Ref<PlayerObject> simPlayer;
        Ref<CCNode> statusContainer;
        Ref<CCMenu> mobileMenu;
        Ref<cocos2d::CCLabelBMFont> status;
        Ref<CCSprite> statusBackground;
        PlayLayer* owner = nullptr;

        // Runs while GD destroys the level.
        ~Fields() {
            if (owner && g_playLayer == owner) {
                g_playLayer = nullptr;
                restoreCbfCompatibility();
            }
        }
    };

    void resetForInit() {
        inputQueue().reset();
        resetRhythm();
        lastSave.clear();
        g_check.pending = false;
        g_inputThisTick = false;
    }

#if defined(GEODE_IS_ANDROID)
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        resetForInit();
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        return finishInit();
    }
#else
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        resetForInit();
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        return finishInit();
    }
#endif

    bool finishInit() {
        g_playLayer = this;
        m_fields->owner = this;
        enableCbfCompatibility();

        // The simulated player and everything it spawns (particles, trails)
        // live in an invisible layer that shares the object layer's space.
        auto container = CCLayer::create();
        container->setVisible(false);
        m_objectLayer->addChild(container);
        auto sim = PlayerObject::create(1, 1, this, container, true);
        sim->setVisible(false);
        container->addChild(sim);
        m_fields->simContainer = container;
        m_fields->simPlayer = sim;

        auto winSize = CCDirector::get()->getWinSize();

        // Keep the status in its own top-right HUD container. This avoids
        // Geometry Dash's FPS/attempt text and keeps the background aligned
        // with the label instead of positioning two independent PlayLayer nodes.
        auto statusRoot = CCNode::create();
        statusRoot->setAnchorPoint({ 1.f, 1.f });
        statusRoot->setPosition({ winSize.width - 18.f, winSize.height - 16.f });
        statusRoot->setZOrder(100000);
        this->addChild(statusRoot);
        m_fields->statusContainer = statusRoot;

        // Minimal text-only HUD: no button sprite or decorative frame.
        m_fields->statusBackground = nullptr;

        auto label = cocos2d::CCLabelBMFont::create("", "chatFont.fnt");
        label->setAnchorPoint({ 1.f, 1.f });
        label->setPosition({ 0.f, 0.f });
        auto hudScale = std::clamp(winSize.width / 1280.f, 0.76f, 1.f);
        label->setScale(0.48f * hudScale);
        label->setColor({ 105, 210, 245 });
        label->setOpacity(255);
        label->setZOrder(2);
        statusRoot->addChild(label);
        m_fields->status = label;
        this->refreshStatus();
        return true;
    }

    PlayerObject* simPlayer() {
        return m_fields->simPlayer;
    }

    void mobileBufferDown(CCObject*) {
        adjustBuffer(-1);
        refreshStatus();
    }

    void mobileBufferUp(CCObject*) {
        adjustBuffer(1);
        refreshStatus();
    }

    void mobileToggleBuffer(CCObject*) {
        toggleBuffer();
        refreshStatus();
    }

    void mobileOpenMenu(CCObject*) {
        FrameBufferPopup::toggle();
    }

    void refreshMobileControls() {
#if defined(GEODE_IS_ANDROID)
        auto visible = settings().showMobileControls;
        auto menu = m_fields->mobileMenu.data();

        if (visible && !menu) {
            auto winSize = CCDirector::get()->getWinSize();
            menu = CCMenu::create();
            menu->setPosition({ winSize.width - 66.f, winSize.height - 148.f });
            menu->setZOrder(100001);

            auto addButton = [&](char const* text, auto selector, CCPoint position) {
                auto sprite = ButtonSprite::create(text, "goldFont.fnt", "GJ_button_04.png", 0.82f);
                auto item = CCMenuItemSpriteExtra::create(sprite, this, selector);
                item->setPosition(position);
                menu->addChild(item);
            };

            // Place the touch controls near the upper-right edge, away from
            // the main gameplay tap area. MENU opens the regular settings.
            addButton("-", menu_selector(PIBPlayLayer::mobileBufferDown), { 0.f, 42.f });
            addButton("+", menu_selector(PIBPlayLayer::mobileBufferUp), { 0.f, 2.f });
            addButton("ON/OFF", menu_selector(PIBPlayLayer::mobileToggleBuffer), { 0.f, -38.f });
            addButton("MENU", menu_selector(PIBPlayLayer::mobileOpenMenu), { 0.f, -80.f });

            this->addChild(menu);
            m_fields->mobileMenu = menu;
        }
        else if (menu) {
            menu->setVisible(visible);
        }
#endif
    }

    void refreshStatus() {
        auto label = m_fields->status.data();
        if (!label) return;
        auto enabled = settings().enabled;
        auto visible = settings().showStatus;
        auto container = m_fields->statusContainer.data();
        auto background = m_fields->statusBackground.data();
        if (container) container->setVisible(visible);
        this->refreshMobileControls();

        auto text = fmt::format("FB: {:.2f} FRAMES{}", settings().maxDelay / 4.0, enabled ? "" : "  OFF");
        label->setString(text.c_str());

        label->setColor(enabled ? ccColor3B{ 105, 210, 245 } : ccColor3B{ 155, 165, 175 });
    }

    void clearSavedToast() {
        lastSave.clear();
        refreshStatus();
    }

    void showSavedToast() {
        constexpr int kToastActionTag = 0xFB03;
        this->stopActionByTag(kToastActionTag);
        auto action = CCSequence::create(
            CCDelayTime::create(0.5f),
            CCCallFunc::create(this, callfunc_selector(PIBPlayLayer::clearSavedToast)),
            nullptr
        );
        action->setTag(kToastActionTag);
        this->runAction(action);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (Simulator::get().isSimPlayer(player)) {
            Simulator::get().markDead();
            return;
        }
        if (g_check.pending && player == m_player1 && !player->m_isDead) {
            g_check.pending = false;
            if (g_check.predictedDeath) {
                g_stats.deathsAgreed++;
            }
            else {
                g_stats.deathsMissed++;
                log::warn("self-check: died in {} but the prediction survived", gamemodeName(g_check.mode));
            }
        }
        if (player == m_player1 || player == m_player2) {
            // Never let a delayed press/release leak into the death animation
            // or a later attempt. A restart will initialize the tick clock.
            inputQueue().reset();
            g_inputThisTick = false;
            g_check.pending = false;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void playEndAnimationToPos(CCPoint position) {
        if (Simulator::get().active()) {
            Simulator::get().markUnknown();
            return;
        }
        PlayLayer::playEndAnimationToPos(position);
    }

    void resetLevel() {
        inputQueue().flush(this);
        resetRhythm();
        g_check.pending = false;
        PlayLayer::resetLevel();
    }

    void onQuit() {
        inputQueue().reset();
        resetRhythm();
        g_check.pending = false;
        g_inputThisTick = false;
        restoreCbfCompatibility();
        if (g_playLayer == this) g_playLayer = nullptr;
        PlayLayer::onQuit();
    }
};

namespace {
    void refreshStatus() {
        if (auto layer = currentPlayLayer()) static_cast<PIBPlayLayer*>(layer)->refreshStatus();
    }

    bool shouldIntercept(GJBaseGameLayer* layer, int button) {
        if (button != 1) return false;
        if (!settings().enabled || settings().maxDelay <= 0) return false;
        if (InputQueue::isFiring() || Simulator::get().active()) return false;
        auto play = currentPlayLayer();
        if (!play || play != layer) return false;
        if (layer->m_useReplay || layer->m_playbackMode != PlaybackMode::Not) return false;
        if (!static_cast<PIBPlayLayer*>(play)->simPlayer()) return false;
        return true;
    }

    // Players a jump input reaches, following GJBaseGameLayer::handleButton.
    std::vector<PlayerObject*> affectedPlayers(GJBaseGameLayer* layer, bool isPlayer1) {
        std::vector<PlayerObject*> players;
        bool twoPlayer = layer->m_levelSettings && layer->m_levelSettings->m_twoPlayerMode;
        bool dual = layer->m_gameState.m_isDualMode;
        auto add = [&](PlayerObject* p) {
            if (p && !p->m_isDead && !p->m_isLocked && !p->m_controlsDisabled) players.push_back(p);
        };
        if (!twoPlayer || isPlayer1) add(layer->m_player1);
        if (dual && (!twoPlayer || !isPlayer1)) add(layer->m_player2);
        return players;
    }

    // Clears the level's 2-player flag while an input is handled, so it
    // reaches both players like in a normal dual. Restored on scope exit.
    struct TwoPlayerOverride {
        LevelSettingsObject* settings = nullptr;

        explicit TwoPlayerOverride(GJBaseGameLayer* layer) {
            if (!pib::settings().ignoreTwoPlayer) return;
            auto levelSettings = layer->m_levelSettings;
            if (!levelSettings || !levelSettings->m_twoPlayerMode) return;
            settings = levelSettings;
            settings->m_twoPlayerMode = false;
        }
        ~TwoPlayerOverride() {
            if (settings) settings->m_twoPlayerMode = true;
        }
    };

    void finishSelfCheck(GJBaseGameLayer* layer, long long tick) {
        if (!g_check.pending || tick < g_check.dueTick) return;
        g_check.pending = false;
        auto player = layer->m_player1;
        if (!player) return;
        if (g_check.predictedDeath) {
            g_stats.deathsFalse++;
            log::warn("self-check: predicted a death in {} that didn't happen", gamemodeName(g_check.mode));
            return;
        }
        auto dx = player->getPositionX() - g_check.x;
        auto dy = player->getPositionY() - g_check.y;
        auto error = std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy);
        g_stats.samples++;
        g_stats.sumError += error;
        g_stats.maxError = std::max(g_stats.maxError, error);
        log::debug("self-check {}: predicted ({:.2f}, {:.2f}) actual ({:.2f}, {:.2f}) error {:.3f}",
            gamemodeName(g_check.mode), g_check.x, g_check.y, player->getPositionX(), player->getPositionY(), error);
        if (g_stats.samples % 10 == 0) logCheckSummary();
    }

    void startSelfCheck(PlayLayer* play, PlayerObject* sim, long long tick) {
        if (!settings().selfCheck) return;
        if (g_check.pending || g_inputThisTick || !inputQueue().empty() || tick % kCheckTicks != 0) return;
        auto player = play->m_player1;
        if (!player || player->m_isDead || !sim) return;

        SimRequest request;
        request.source = player;
        request.horizon = kCheckTicks;
        request.stopOnNewOrb = false;
        auto outcome = Simulator::get().run(play, sim, request).outcome;
        if (outcome == SimOutcome::Unknown) return;

        g_check.pending = true;
        g_check.dueTick = tick + kCheckTicks;
        g_check.x = Simulator::get().finalX();
        g_check.y = Simulator::get().finalY();
        g_check.predictedDeath = outcome == SimOutcome::Died;
        g_check.mode = gamemodeOf(player);
    }
}

class $modify(PIBGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        // CBF must finish dispatching its step-timed inputs before our queue
        // advances the shared physics-tick clock.
        (void) self.setHookPriority("GJBaseGameLayer::processCommands", Priority::VeryLate);
    }

    // Every input reaches this from processQueuedButtons, inside the tick it
    // takes effect on.
    void handleButton(bool down, int button, bool isPlayer1) {
        TwoPlayerOverride twoPlayerOverride(this);
        auto& queue = inputQueue();
        if (cbfTimingActive() && !InputQueue::isFiring()) {
            queue.alignIncomingToNextTick();
        }
        if (button == 1 && !Simulator::get().active()) {
            g_inputThisTick = true;
            g_check.pending = false;
            // Learn timing separately for every mode affected by this edge.
            // Deduplicate equal modes in dual so one physical edge is counted once.
            if (!InputQueue::isFiring()) {
                std::vector<Gamemode> notedModes;
                for (auto player : affectedPlayers(this, isPlayer1)) {
                    auto mode = gamemodeOf(player);
                    if (std::find(notedModes.begin(), notedModes.end(), mode) == notedModes.end()) {
                        noteInput(down, queue.currentTick(), mode);
                        notedModes.push_back(mode);
                    }
                }
            }
        }
        if (!shouldIntercept(this, button)) {
            if (button == 1 && !InputQueue::isFiring() && queue.empty()) {
                queue.noteImmediate(down, button, isPlayer1);
            }
            return GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }

        // Inputs already queued reach the game first. An opposite input needs
        // at least one tick after the last one so the two don't cancel out on
        // the same tick.
        auto now = queue.currentTick();
        int earliest = 0;
        std::vector<SimInput> queued;
        for (auto const& pending : queue.pending()) {
            queued.push_back({ static_cast<int>(pending.fireTick - now), pending.down });
        }
        if (!queue.empty()) {
            auto const& last = queue.pending().back();
            earliest = std::max(0, static_cast<int>(last.fireTick - now) + (last.down != down ? 1 : 0));
            // Keep the same input-to-game offset for every event in a held
            // sequence. Otherwise a release arriving while its delayed press
            // is still queued can catch up to that press and collapse a long
            // physical hold into a one-tick tap.
            earliest = std::max(earliest, queue.chainDelay());
        }

        auto players = affectedPlayers(this, isPlayer1);
        // One button drives both players in dual, so if either is in ship or
        // swing the input is left alone.
        bool relevant = !players.empty() && std::all_of(players.begin(), players.end(),
            [](PlayerObject* p) { return isBuffered(gamemodeOf(p)); });
        if (relevant && !down) {
            // Releases matter in modes where the duration of a hold changes
            // player physics (Wave and Robot).
            relevant = settings().bufferReleases && std::any_of(players.begin(), players.end(),
                [](PlayerObject* p) { return isHoldMode(gamemodeOf(p)); });

            // If the press has already fired, carry its original delay onto
            // the release. This preserves the exact held duration.
            if (relevant && queue.empty()) {
                earliest = std::max(earliest, queue.heldDelay(isPlayer1));
            }
        }

        int fireTick = earliest;
        if (!relevant && !queue.empty()) {
            // Not judged (e.g. a cube release): keep it the same distance
            // behind the queued press so the press length is preserved.
            fireTick = std::max(earliest, queue.chainDelay());
        }
        else if (relevant) {
            auto sim = static_cast<PIBPlayLayer*>(currentPlayLayer())->simPlayer();
            auto decision = chooseFireTick(this, sim, down, players, earliest, settings().maxDelay, queued);
            fireTick = decision.fireTick;

            if (fireTick > earliest) {
                auto mode = gamemodeName(gamemodeOf(players.front()));
                g_saves++;
                lastSave = fmt::format("+{}t {}", fireTick, down ? "press" : "release");
                if (settings().logSaves) {
                    log::info(
                        "*** SAVED +{} TICK{} ({:.2f} frames @ 60fps) {} in {}! (tick {} -> {}) [Limit: {}] [{} us] ***",
                        fireTick, fireTick == 1 ? "" : "S", fireTick / 4.0, down ? "PRESS" : "RELEASE", mode,
                        now, now + fireTick, settings().maxDelay, decision.micros
                    );
                }
                refreshStatus();
                static_cast<PIBPlayLayer*>(currentPlayLayer())->showSavedToast();
            }
            else {
                log::debug("{} checked in {} us: no delay", down ? "press" : "release", decision.micros);
            }
        }

        if (fireTick > 0) {
            queue.push(down, button, isPlayer1, fireTick);
            return;
        }
        queue.noteImmediate(down, button, isPlayer1);
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto play = currentPlayLayer();
        if (play && static_cast<GJBaseGameLayer*>(play) == this) {
            auto& queue = inputQueue();
            auto tick = queue.nextTick();
            if (!isHalfTick) {
                g_inputThisTick = false;
                finishSelfCheck(this, tick);
            }
            queue.beginTick(this, isHalfTick);
            if (!isHalfTick) {
                startSelfCheck(play, static_cast<PIBPlayLayer*>(play)->simPlayer(), tick);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

#if defined(GEODE_IS_ANDROID)
    void collisionCheckObjects(PlayerObject* player, gd::vector<GameObject*>* objects, int count, float dt) {
        auto& sim = Simulator::get();
        if (!sim.isSimPlayer(player) || !objects) {
            return GJBaseGameLayer::collisionCheckObjects(player, objects, count, dt);
        }

        // Android 2.2081 bindings use gd::vector; the simulator's filtering
        // helper uses std::vector internally, so bridge between the two.
        std::vector<GameObject*> standardObjects;
        standardObjects.reserve(objects->size());
        for (auto* object : *objects) standardObjects.push_back(object);

        std::vector<GameObject*> filtered;
        sim.filterObjects(player, standardObjects, count, filtered);

        gd::vector<GameObject*> gameObjects;
        for (auto* object : filtered) gameObjects.push_back(object);
        GJBaseGameLayer::collisionCheckObjects(
            player, &gameObjects, static_cast<int>(gameObjects.size()), dt
        );
    }
#else
    void collisionCheckObjects(PlayerObject* player, std::vector<GameObject*>* objects, int count, float dt) {
        auto& sim = Simulator::get();
        if (!sim.isSimPlayer(player) || !objects) {
            return GJBaseGameLayer::collisionCheckObjects(player, objects, count, dt);
        }
        std::vector<GameObject*> filtered;
        sim.filterObjects(player, *objects, count, filtered);
        GJBaseGameLayer::collisionCheckObjects(player, &filtered, static_cast<int>(filtered.size()), dt);
    }
#endif

    void flipGravity(PlayerObject* player, bool flip, bool noEffects) {
        // The layer-level version also flashes the screen and plays effects.
        if (Simulator::get().isSimPlayer(player)) {
            player->flipGravity(flip, true);
            return;
        }
        GJBaseGameLayer::flipGravity(player, flip, noEffects);
    }
};

// Do not record progress from attempts while FrameBuffer is loaded.
// This intentionally blocks percentage saving for the whole session, including
// a completion, so a run assisted by the mod cannot update a level record.
class $modify(PIBGJGameLevel, GJGameLevel) {
    void savePercentage(int percent, bool practiceMode, int clicks, int attempts, bool valid) {
        // Deliberately do not call the original savePercentage.
    }
};

class $modify(PIBPlayerObject, PlayerObject) {
    void update(float dt) {
        auto layer = currentPlayLayer();
        if (layer && this == layer->m_player1 && !Simulator::get().active()) {
            Simulator::get().recordTickDelta(dt);
        }
        PlayerObject::update(dt);
    }

    void playSpiderDashEffect(CCPoint from, CCPoint to) {
        if (Simulator::get().isSimPlayer(this)) return;
        PlayerObject::playSpiderDashEffect(from, to);
    }

    void incrementJumps() {
        if (Simulator::get().isSimPlayer(this)) return;
        PlayerObject::incrementJumps();
    }
};

class $modify(PIBGameObject, GameObject) {
    void playShineEffect() {
        if (Simulator::get().active()) return;
        GameObject::playShineEffect();
    }
};

class $modify(PIBEffectGameObject, EffectGameObject) {
#if defined(GEODE_IS_ANDROID)
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, gd::vector<int> const* remapKeys) {
        if (Simulator::get().active()) return;
        EffectGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
#else
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, std::vector<int> const* remapKeys) {
        if (Simulator::get().active()) return;
        EffectGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
#endif
};

namespace {
#if defined(GEODE_IS_WINDOWS)
    // This address is specific to the Windows 2.2091 executable. Never reuse
    // it for Android, where the executable and target GD version are different.
    constexpr uintptr_t kGameEventTriggered = 0x33ac80;
    using GameEventFn = void (*)(GJBaseGameLayer*, int, int, int);

    void gameEventTriggeredHook(GJBaseGameLayer* self, int event, int material, int playerID) {
        if (Simulator::get().active()) return;
        reinterpret_cast<GameEventFn>(base::get() + kGameEventTriggered)(self, event, material, playerID);
    }
#endif
}

$on_mod(Loaded) {
    initSettings([] { refreshStatus(); });

#if defined(GEODE_IS_WINDOWS)
    auto hooked = Mod::get()->hook(
        reinterpret_cast<void*>(base::get() + kGameEventTriggered),
        &gameEventTriggeredHook,
        "GJBaseGameLayer::gameEventTriggered"
    );
    if (!hooked) log::error("Failed to hook gameEventTriggered: {}", hooked.unwrapErr());
#elif defined(GEODE_IS_ANDROID)
    // Do not install the Windows 2.2091 absolute address on Android 2.2081.
    // Simulation-side effect suppression is separately handled by the
    // EffectGameObject hook; validate this Android path in-game before release.
    log::info("[FrameBuffer] Android build: skipped Windows-only GameEvent address hook.");
#endif

    log::info("Predictive Input Buffer loaded. Mode: {}", currentModeName());
}


$on_game(Loaded) {
    listenForKeybindSettingPresses("open-menu", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return false;
        FrameBufferPopup::toggle();
        return true;
    });
    listenForKeybindSettingPresses("increase-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return false;
        adjustBuffer(1);
        refreshStatus();
        return true;
    });
    listenForKeybindSettingPresses("decrease-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return false;
        adjustBuffer(-1);
        refreshStatus();
        return true;
    });
    listenForKeybindSettingPresses("toggle-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return false;
        toggleBuffer();
        refreshStatus();
        return true;
    });
    listenForKeybindSettingPresses("reset-buffer", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return false;
        resetBuffer();
        refreshStatus();
        return true;
    });
}

// Public accessor used by the settings popup in another translation unit.
PlayLayer* getFrameBufferPlayLayer() {
    return g_playLayer;
}
