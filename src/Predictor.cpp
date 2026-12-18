#include "Predictor.hpp"

#include "Settings.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

using namespace geode::prelude;

namespace pib {
    Gamemode gamemodeOf(PlayerObject const* p) {
        if (p->m_isShip) return Gamemode::Ship;
        if (p->m_isBird) return Gamemode::Ufo;
        if (p->m_isBall) return Gamemode::Ball;
        if (p->m_isDart) return Gamemode::Wave;
        if (p->m_isRobot) return Gamemode::Robot;
        if (p->m_isSpider) return Gamemode::Spider;
        if (p->m_isSwing) return Gamemode::Swing;
        return Gamemode::Cube;
    }

    std::string_view gamemodeName(Gamemode mode) {
        switch (mode) {
            case Gamemode::Cube: return "Cube";
            case Gamemode::Ship: return "Ship";
            case Gamemode::Ball: return "Ball";
            case Gamemode::Ufo: return "UFO";
            case Gamemode::Wave: return "Wave";
            case Gamemode::Robot: return "Robot";
            case Gamemode::Spider: return "Spider";
            case Gamemode::Swing: return "Swing";
        }
        return "?";
    }

    bool isHoldMode(Gamemode mode) {
        return mode == Gamemode::Wave || mode == Gamemode::Robot;
    }

    bool isBuffered(Gamemode mode) {
        return mode != Gamemode::Ship && mode != Gamemode::Swing;
    }

    namespace {
        // Gamemodes judged jump by jump: a prediction runs until the player
        // lands or reaches an orb.
        bool isJumpMode(Gamemode mode) {
            return mode == Gamemode::Cube || mode == Gamemode::Robot ||
                mode == Gamemode::Ball || mode == Gamemode::Spider;
        }

        // Exponential averages of the player's own timing, in ticks.
        struct Rhythm {
            double held = 12.0;
            double released = 12.0;
            double pressInterval = 24.0;
            long long lastPress = -1;
            long long lastRelease = -1;
        };

        // Input timing differs between modes. Keep separate learned averages
        // so Cube taps cannot distort Wave/Robot holds or UFO click intervals.
        // Start Wave at one 60-fps frame per edge: this conservative fallback
        // preserves fast wave-spam cadence before enough personal samples exist.
        std::array<Rhythm, 8> g_rhythm = [] {
            std::array<Rhythm, 8> rhythms{};
            auto& wave = rhythms[static_cast<size_t>(Gamemode::Wave)];
            wave.held = 4.0;
            wave.released = 4.0;
            return rhythms;
        }();

        Rhythm& rhythmFor(Gamemode mode) {
            return g_rhythm[static_cast<size_t>(mode)];
        }

        // Ticks a spider keeps being checked after teleporting: enough to catch
        // spikes or saws right at the landing spot.
        constexpr int kSpiderSettleTicks = 10;

        constexpr double kRhythmWeight = 0.3;
        // Longer gaps are pauses between sections, not rhythm.
        constexpr long long kMaxRhythmGap = 120;

        void blend(double& average, long long sample) {
            average += (static_cast<double>(std::max<long long>(sample, 1)) - average) * kRhythmWeight;
        }

        // Ticks from this input until the player's next relevant input, or
        // -1 for jump modes, where the next decision point is the landing.
        int expectedNextInput(Gamemode mode, bool down) {
            auto const& rhythm = rhythmFor(mode);
            double ticks;
            switch (mode) {
                case Gamemode::Wave:
                    ticks = down ? rhythm.held : rhythm.released;
                    break;
                case Gamemode::Ufo:
                    ticks = rhythm.pressInterval;
                    break;
                default:
                    return -1;
            }
            return std::max(1, static_cast<int>(std::lround(ticks)));
        }

        SimRequest requestFor(PlayerObject* player, bool down, int tick, std::vector<SimInput> const& queued) {
            auto const& cfg = settings();
            auto mode = gamemodeOf(player);
            auto held = averageHoldTicks(mode);

            SimRequest req;
            req.source = player;
            req.inputs = queued;
            req.inputs.push_back({ tick, down });
            req.evaluatedTick = tick;

            switch (mode) {
                case Gamemode::Wave: {
                    // Wave spam is a sequence of alternating press/release
                    // edges, not a single hold followed by one assumed flip.
                    // Forecast several edges using the player's separate held
                    // and released rhythm samples, bounded by the hold horizon.
                    constexpr int kMaxWaveForecastEdges = 8;
                    auto next = tick;
                    auto lastForecastTick = tick;
                    auto previousDown = down;
                    int forecastEdges = 0;

                    for (int edge = 0; edge < kMaxWaveForecastEdges; ++edge) {
                        next += std::max(1, expectedNextInput(mode, previousDown));

                        // Always include the immediate next edge so a short
                        // horizon remains conservative. Add later spam edges
                        // only when their follow-through fits the configured
                        // simulation window.
                        if (edge > 0 && next + 3 >= tick + cfg.holdHorizon) break;

                        previousDown = !previousDown;
                        req.inputs.push_back({ next, previousDown, false });
                        lastForecastTick = next;
                        ++forecastEdges;
                    }

                    // The final forecast edge and its follow-through must be
                    // simulated before a candidate timing can count as safe.
                    if (forecastEdges > 0) req.inputs.back().required = true;
                    req.requiredUntilTick = lastForecastTick + 3;
                    req.horizon = std::max(tick + 2,
                        std::min(lastForecastTick + 4, tick + cfg.holdHorizon));
                    break;
                }
                case Gamemode::Ufo: {
                    auto next = tick + std::max(held + 1, expectedNextInput(mode, down));
                    req.inputs.push_back({ tick + held, false });
                    req.inputs.push_back({ next, true });
                    req.inputs.push_back({ next + held, false, true });
                    req.requiredUntilTick = next + held + 3;
                    req.horizon = std::max(tick + 2, std::min(next + held + 4, tick + cfg.holdHorizon));
                    break;
                }
                default:
                    req.inputs.push_back({ tick + held, false });
                    req.horizon = tick + cfg.jumpHorizon;
                    req.stopOnLanding = true;
                    req.actWindow = held + 2;
                    // A spider click lands instantly on the other side; judge
                    // the landing spot and the next few ticks, not the next
                    // half second.
                    if (mode == Gamemode::Spider) req.settleAfterTeleport = kSpiderSettleTicks;
                    break;
            }
            std::stable_sort(req.inputs.begin(), req.inputs.end(),
                [](SimInput const& a, SimInput const& b) { return a.tick < b.tick; });
            return req;
        }
    }

    void noteInput(bool down, long long tick, Gamemode mode) {
        auto& r = rhythmFor(mode);
        if (down) {
            if (r.lastRelease >= 0 && tick - r.lastRelease <= kMaxRhythmGap) blend(r.released, tick - r.lastRelease);
            if (r.lastPress >= 0 && tick - r.lastPress <= kMaxRhythmGap) blend(r.pressInterval, tick - r.lastPress);
            r.lastPress = tick;
        }
        else {
            if (r.lastPress > r.lastRelease && tick - r.lastPress <= kMaxRhythmGap) blend(r.held, tick - r.lastPress);
            r.lastRelease = tick;
        }
    }

    void resetRhythm() {
        for (auto& rhythm : g_rhythm) {
            rhythm.lastPress = -1;
            rhythm.lastRelease = -1;
        }
    }

    int averageHoldTicks(Gamemode mode) {
        return std::max(1, static_cast<int>(std::lround(rhythmFor(mode).held)));
    }

    Decision chooseFireTick(GJBaseGameLayer* layer, PlayerObject* sim, bool down,
        std::vector<PlayerObject*> const& players, int earliest, int maxDelay,
        std::vector<SimInput> const& queued)
    {
        Decision decision{ earliest, 0 };
        if (players.empty()) return decision;
        auto started = std::chrono::steady_clock::now();
        auto& simulator = Simulator::get();

        // Never hold an input past the point where the player's next one is
        // due: that would cancel the input instead of delaying it.
        int latest = std::max(earliest, maxDelay);
        for (auto player : players) {
            auto next = expectedNextInput(gamemodeOf(player), down);
            if (next > 0) latest = std::min(latest, std::max(earliest, next - 1));
        }

        bool baselineDies = false;
        std::vector<bool> baselineActed;
        for (auto player : players) {
            auto result = simulator.run(layer, sim, requestFor(player, down, earliest, queued));
            baselineDies = baselineDies || result.outcome == SimOutcome::Died;
            baselineActed.push_back(result.acted);
        }

        if (baselineDies) {
            for (int tick = earliest + 1; tick <= latest; ++tick) {
                bool safe = true;
                for (size_t i = 0; i < players.size() && safe; ++i) {
                    auto result = simulator.run(layer, sim, requestFor(players[i], down, tick, queued));
                    // A later timing must be proven safe, and a press that
                    // jumped on time must still jump when delayed (not be
                    // swallowed because the player walked off a ledge).
                    safe = result.outcome == SimOutcome::Survived &&
                        !(down && isJumpMode(gamemodeOf(players[i])) && baselineActed[i] && !result.acted);
                }
                if (safe) {
                    decision.fireTick = tick;
                    break;
                }
            }
        }

        decision.micros = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - started).count();
        return decision;
    }
}
