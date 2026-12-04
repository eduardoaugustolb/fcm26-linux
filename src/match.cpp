#include "match.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr int kStartingPlayers = 11;
constexpr int kMaximumSubstitutions = 5;

struct SideState {
    const MatchSide* side{};
    int sideIndex{};
    std::vector<int> active;
    std::vector<int> bench;
    std::vector<double> fatigue;
    std::vector<bool> unavailable;
    int substitutions{};
    int yellowCards{};
    int redCards{};
};

std::string playerName(const MatchSide& side, int playerIndex) {
    if (playerIndex >= 0 && playerIndex < static_cast<int>(side.playerNames.size()) &&
        !side.playerNames[static_cast<std::size_t>(playerIndex)].empty()) {
        return side.playerNames[static_cast<std::size_t>(playerIndex)];
    }
    return "Jogador " + std::to_string(playerIndex + 1);
}

std::string ratingText(const MatchSide& side, int playerIndex) {
    if (playerIndex < 0 || playerIndex >= static_cast<int>(side.playerRatings.size())) {
        return "nota 60";
    }
    return "nota " + std::to_string(side.playerRatings[static_cast<std::size_t>(playerIndex)]);
}

int playerRating(const MatchSide& side, int playerIndex) {
    if (playerIndex < 0 || playerIndex >= static_cast<int>(side.playerRatings.size())) {
        return 60;
    }
    return std::clamp(side.playerRatings[static_cast<std::size_t>(playerIndex)], 1, 99);
}

std::string scoreText(int homeGoals, int awayGoals) {
    return std::to_string(homeGoals) + " x " + std::to_string(awayGoals);
}

double clampProbability(double value) {
    return std::clamp(value, 0.0, 1.0);
}

int weightedPlayer(std::mt19937_64& rng,
                   const MatchSide& side,
                   const SideState& state) {
    if (state.active.empty()) return -1;

    std::vector<double> weights;
    weights.reserve(state.active.size());
    double total = 0.0;
    for (int index : state.active) {
        double weight = static_cast<double>(playerRating(side, index));
        double tiredness = state.fatigue[static_cast<std::size_t>(index)];
        weight *= std::max(0.15, 1.0 - tiredness / 180.0);
        weights.push_back(weight);
        total += weight;
    }

    std::uniform_real_distribution<double> pick(0.0, total);
    double roll = pick(rng);
    for (std::size_t i = 0; i < state.active.size(); ++i) {
        roll -= weights[i];
        if (roll <= 0.0) return state.active[i];
    }
    return state.active.back();
}

int bestBenchPlayer(const MatchSide& side, const SideState& state) {
    int best = -1;
    int bestRating = -1;
    for (int index : state.bench) {
        if (state.unavailable[static_cast<std::size_t>(index)]) continue;
        int rating = playerRating(side, index);
        if (rating > bestRating) {
            bestRating = rating;
            best = index;
        }
    }
    return best;
}

void replacePlayer(SideState& state, int outgoing) {
    auto it = std::find(state.active.begin(), state.active.end(), outgoing);
    if (it != state.active.end()) state.active.erase(it);
}

void addEvent(MatchResult& result,
              int minute,
              int addedMinute,
              MatchEventType type,
              int side,
              int playerIndex,
              std::string detail) {
    result.events.push_back(
        {minute, addedMinute, type, side, playerIndex, std::move(detail)});
}

void makeSubstitution(MatchResult& result,
                       SideState& state,
                       int sideIndex,
                       int minute,
                       int addedMinute,
                       int outgoing,
                       int incoming,
                       const std::string& reason) {
    const MatchSide& side = *state.side;
    replacePlayer(state, outgoing);
    state.active.push_back(incoming);
    state.fatigue[static_cast<std::size_t>(incoming)] = 8.0;
    ++state.substitutions;

    std::ostringstream detail;
    detail << "Substituição: " << playerName(side, outgoing) << " ("
           << ratingText(side, outgoing) << ") por " << playerName(side, incoming)
           << " (" << ratingText(side, incoming) << ") - " << reason;
    addEvent(result, minute, addedMinute, MatchEventType::Substitution,
             sideIndex, outgoing, detail.str());
}

void processAvailability(MatchResult& result,
                          SideState& state,
                          int minute,
                          int addedMinute,
                          std::mt19937_64& rng) {
    const MatchSide& side = *state.side;
    const int sideIndex = state.sideIndex;

    for (std::size_t i = 0; i < state.active.size(); ++i) {
        int index = state.active[i];
        double& tiredness = state.fatigue[static_cast<std::size_t>(index)];
        tiredness = std::min(100.0, tiredness + 1.0 + (100.0 - playerRating(side, index)) / 100.0);

        int rating = playerRating(side, index);
        double injuryChance = 0.00005 + (rating < 50 ? 0.0008 : 0.0) + tiredness / 100000.0;
        std::uniform_real_distribution<double> injuryRoll(0.0, 1.0);
        if (injuryRoll(rng) < injuryChance) {
            state.unavailable[static_cast<std::size_t>(index)] = true;
            addEvent(result, minute, addedMinute, MatchEventType::Injury, sideIndex, index,
                     "Lesão: " + playerName(side, index) + " (" + ratingText(side, index) + ")");
            replacePlayer(state, index);
            int replacement = bestBenchPlayer(side, state);
            if (replacement >= 0 && state.substitutions < kMaximumSubstitutions) {
                auto benchIt = std::find(state.bench.begin(), state.bench.end(), replacement);
                if (benchIt != state.bench.end()) state.bench.erase(benchIt);
                makeSubstitution(result, state, sideIndex, minute, addedMinute, index, replacement, "lesão");
            }
            break;
        }
    }

    if (state.substitutions >= kMaximumSubstitutions || state.bench.empty()) return;

    int tiredest = -1;
    double worstCondition = 1.0;
    for (int index : state.active) {
        int rating = playerRating(side, index);
        double condition = static_cast<double>(rating) -
                           state.fatigue[static_cast<std::size_t>(index)] * 0.7;
        if (condition < worstCondition) {
            worstCondition = condition;
            tiredest = index;
        }
    }

    if (tiredest < 0) return;
    int rating = playerRating(side, tiredest);
    double fatigueLimit = rating < 60 ? 70.0 + (60 - rating) * 2.0
                                      : 100.0 + (rating - 60) * 0.8;
    if (state.fatigue[static_cast<std::size_t>(tiredest)] >= fatigueLimit &&
        state.fatigue[static_cast<std::size_t>(tiredest)] >= 68.0) {
        int replacement = bestBenchPlayer(side, state);
        if (replacement >= 0) {
            auto benchIt = std::find(state.bench.begin(), state.bench.end(), replacement);
            if (benchIt != state.bench.end()) state.bench.erase(benchIt);
            makeSubstitution(result, state, sideIndex, minute, addedMinute, tiredest, replacement, "cansaço");
        }
    }
}

std::pair<int, int> decideStoppage(std::mt19937_64& rng,
                                   const MatchConfig& cfg,
                                   int goalsInHalf) {
    if (cfg.stoppageMax <= 0) return {0, 0};
    std::uniform_int_distribution<int> added(0, cfg.stoppageMax);
    int first = added(rng);
    int second = added(rng);
    if (goalsInHalf >= 3) {
        first = std::min(cfg.stoppageMax, first + 1);
        second = std::min(cfg.stoppageMax, second + 1);
    }
    return {first, second};
}

} // namespace

MatchResult simulateMatch(const MatchSide& home,
                          const MatchSide& away,
                          const MatchConfig& cfg) {
    MatchResult result;
    std::mt19937_64 rng(static_cast<std::uint64_t>(cfg.seed));
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::uniform_int_distribution<int> possessionCount(2, 3);

    const int halfMinutes = std::max(1, cfg.halfMinutes);
    const int totalMinutes = halfMinutes * 2;

    SideState homeState;
    SideState awayState;
    homeState.side = &home;
    homeState.sideIndex = 0;
    awayState.side = &away;
    awayState.sideIndex = 1;

    const std::size_t homePlayerCount = std::max<std::size_t>(1, home.playerRatings.size());
    const std::size_t awayPlayerCount = std::max<std::size_t>(1, away.playerRatings.size());
    homeState.unavailable.assign(homePlayerCount, false);
    awayState.unavailable.assign(awayPlayerCount, false);
    homeState.fatigue.assign(homePlayerCount, 0.0);
    awayState.fatigue.assign(awayPlayerCount, 0.0);

    for (int i = 0; i < static_cast<int>(homePlayerCount); ++i) {
        if (i < kStartingPlayers) homeState.active.push_back(i);
        else homeState.bench.push_back(i);
    }
    for (int i = 0; i < static_cast<int>(awayPlayerCount); ++i) {
        if (i < kStartingPlayers) awayState.active.push_back(i);
        else awayState.bench.push_back(i);
    }

    std::array<SideState*, 2> sides{&homeState, &awayState};
    std::array<MatchStats, 2> stats{};
    std::array<int, 2> possessionUnits{};
    std::array<int, 2> goals{};
    int goalsThisHalf = 0;
    int stoppageFirst = 0;
    int stoppageSecond = 0;

    auto simulateMinute = [&](int minute, int addedMinute) {
        processAvailability(result, homeState, minute, addedMinute, rng);
        processAvailability(result, awayState, minute, addedMinute, rng);

        double homeControl = 0.5 +
                             (home.midfield - away.midfield) / 250.0 +
                             cfg.homeAdvantage * 0.06;
        homeControl = std::clamp(homeControl, 0.20, 0.80);
        int possessions = possessionCount(rng);
        for (int possession = 0; possession < possessions; ++possession) {
            int attackingSide = unit(rng) < homeControl ? 0 : 1;
            possessionUnits[static_cast<std::size_t>(attackingSide)] += 100;

            const MatchSide& attacker = attackingSide == 0 ? home : away;
            const MatchSide& defender = attackingSide == 0 ? away : home;
            SideState& attackerState = *sides[static_cast<std::size_t>(attackingSide)];

            double quality = (attacker.attack - defender.defence) / 350.0 +
                             (attacker.midfield - defender.midfield) / 500.0;
            if (attackingSide == 0) quality += cfg.homeAdvantage * 0.08;
            double shotChance = clampProbability(0.075 + quality);
            if (unit(rng) < shotChance) {
                ++stats[static_cast<std::size_t>(attackingSide)].shots;
                bool onTarget = unit(rng) < 0.42;
                if (onTarget) ++stats[static_cast<std::size_t>(attackingSide)].shotsOnTarget;

                if (onTarget && unit(rng) < 0.30) {
                    bool ownGoal = unit(rng) < 0.025;
                    int creditedSide = attackingSide;
                    int scorer = weightedPlayer(rng, attacker, attackerState);
                    MatchEventType type = MatchEventType::Goal;
                    std::string description;

                    if (ownGoal) {
                        creditedSide = 1 - attackingSide;
                        type = MatchEventType::OwnGoal;
                        const MatchSide& conceding = attacker;
                        SideState& concedingState = *sides[static_cast<std::size_t>(attackingSide)];
                        scorer = weightedPlayer(rng, conceding, concedingState);
                        description = "Gol contra de " + playerName(conceding, scorer) +
                                      " (" + ratingText(conceding, scorer) + ")";
                    } else {
                        description = "Gol de " + playerName(attacker, scorer) +
                                      " (" + ratingText(attacker, scorer) + ")";
                    }

                    ++goals[static_cast<std::size_t>(creditedSide)];
                    ++goalsThisHalf;
                    addEvent(result, minute, addedMinute, type, creditedSide, scorer, description);
                }
            }

            double foulChance = 0.075 + (defender.defence - attacker.attack) / 2500.0;
            if (unit(rng) < clampProbability(foulChance)) {
                const int defendingSide = 1 - attackingSide;
                ++stats[static_cast<std::size_t>(defendingSide)].fouls;
                int offender = weightedPlayer(rng, defender, *sides[static_cast<std::size_t>(defendingSide)]);
                addEvent(result, minute, addedMinute, MatchEventType::Foul,
                         defendingSide, offender,
                         "Falta de " + playerName(defender, offender));
                double cardRoll = unit(rng);
                if (cardRoll < 0.008 && offender >= 0) {
                    ++stats[static_cast<std::size_t>(defendingSide)].redCards;
                    ++(*sides[static_cast<std::size_t>(defendingSide)]).redCards;
                    addEvent(result, minute, addedMinute, MatchEventType::RedCard,
                             defendingSide, offender,
                             "Cartão vermelho para " + playerName(defender, offender));
                    SideState& offenderState = *sides[static_cast<std::size_t>(defendingSide)];
                    offenderState.unavailable[static_cast<std::size_t>(offender)] = true;
                    replacePlayer(offenderState, offender);
                } else if (cardRoll < 0.10) {
                    ++stats[static_cast<std::size_t>(defendingSide)].yellowCards;
                    ++(*sides[static_cast<std::size_t>(defendingSide)]).yellowCards;
                    addEvent(result, minute, addedMinute, MatchEventType::YellowCard,
                             defendingSide, offender,
                             "Cartão amarelo para " + playerName(defender, offender));
                }

                if (unit(rng) < 0.012) {
                    int penaltyTaker = weightedPlayer(rng, attacker, attackerState);
                    if (unit(rng) < 0.76) {
                        ++goals[static_cast<std::size_t>(attackingSide)];
                        ++goalsThisHalf;
                        addEvent(result, minute, addedMinute, MatchEventType::Goal,
                                 attackingSide, penaltyTaker,
                                 "Gol de pênalti de " + playerName(attacker, penaltyTaker));
                    } else {
                        addEvent(result, minute, addedMinute, MatchEventType::PenaltyMiss,
                                 attackingSide, penaltyTaker,
                                 "Pênalti perdido por " + playerName(attacker, penaltyTaker));
                    }
                }
            }

            if (unit(rng) < 0.045) {
                ++stats[static_cast<std::size_t>(attackingSide)].corners;
                addEvent(result, minute, addedMinute, MatchEventType::Corner,
                         attackingSide, -1, "Escanteio");
            }
        }
    };

    for (int minute = 1; minute <= totalMinutes; ++minute) {
        simulateMinute(minute, 0);
        if (minute == halfMinutes) {
            auto stoppages = decideStoppage(rng, cfg, goalsThisHalf);
            stoppageFirst = stoppages.first;
            stoppageSecond = stoppages.second;
            for (int added = 1; added <= stoppageFirst; ++added) {
                simulateMinute(minute, added);
            }
            goalsThisHalf = 0;
            addEvent(result, minute, stoppageFirst, MatchEventType::HalfTime, -1, -1,
                     "Intervalo - " + scoreText(goals[0], goals[1]));
        }
    }

    for (int added = 1; added <= stoppageSecond; ++added) {
        simulateMinute(totalMinutes, added);
    }
    addEvent(result, totalMinutes, stoppageSecond, MatchEventType::FullTime, -1, -1,
             "Fim de jogo - " + scoreText(goals[0], goals[1]));

    result.homeGoals = goals[0];
    result.awayGoals = goals[1];
    result.homeStats = stats[0];
    result.awayStats = stats[1];

    const int totalPossession = possessionUnits[0] + possessionUnits[1];
    if (totalPossession > 0) {
        result.homeStats.possession = (possessionUnits[0] * 100 + totalPossession / 2) /
                                       totalPossession;
    } else {
        result.homeStats.possession = 50;
    }
    result.awayStats.possession = 100 - result.homeStats.possession;
    result.events.shrink_to_fit();
    return result;
}

} // namespace fcm
