#include "match.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fcm {

namespace {

constexpr int kStartingPlayers = 11;
constexpr int kMaximumSubstitutions = 5;
constexpr int kTicksPerMinute = 10;
constexpr int kGoalkeeperIndex = 10;
constexpr double kEpsilon = 1e-9;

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
    if (playerIndex < 0 || playerIndex >= static_cast<int>(side.playerRatings.size())) return 60;
    return std::clamp(side.playerRatings[static_cast<std::size_t>(playerIndex)], 1, 99);
}

std::string scoreText(int homeGoals, int awayGoals) {
    return std::to_string(homeGoals) + " x " + std::to_string(awayGoals);
}

double clampProbability(double value) {
    return std::clamp(value, 0.0, 1.0);
}

int playerLine(int playerIndex) {
    if (playerIndex < 0) return 1;
    if (playerIndex == kGoalkeeperIndex) return 0;
    if (playerIndex <= 3) return 0;
    if (playerIndex <= 7) return 1;
    return 2;
}

struct SideState {
    const MatchSide* side{};
    const MatchSideConfig* config{};
    int sideIndex{};
    std::vector<int> active;
    std::vector<int> bench;
    std::vector<double> fatigue;
    std::vector<bool> unavailable;
    std::vector<MatchPlayerStats> playerStats;
    int substitutions{};
    int yellowCards{};
    int redCards{};
};

struct EngineState {
    MatchResult result;
    std::mt19937_64 rng;
    std::array<SideState, 2> sides;
    std::array<MatchStats, 2> stats{};
    std::array<int, 2> goals{};
    std::array<int, 2> possessionTicks{};
    int teamOnBall{-1};
    BallZone ballZone{BallZone::Middle};
    BallChannel ballChannel{BallChannel::Centre};
    MatchState state{MatchState::KickOff};
    MatchAction action{MatchAction::Possession};
    double ballProgress{40.0};
    int actionTicks{0};
    int currentHalf{1};
    int goalsThisHalf{0};
    int stoppageFirst{0};
    int stoppageSecond{0};
    double homeAdvantage{0.0};
    // Fluxo de partida (MatchEngine +0x38, GoalScored 0x00ee5f88): sobe por
    // faixas de diferenca de gols e e limitado a [0, 5].
    int momentum{0};

    explicit EngineState(std::uint64_t seed) : rng(seed) {}
};

void addEvent(EngineState& engine,
              int minute,
              int addedMinute,
              MatchEventType type,
              int side,
              int playerIndex,
              std::string detail) {
    engine.result.events.push_back(
        {minute, addedMinute, type, side, playerIndex, std::move(detail)});
}

void initializeSide(SideState& state, const MatchSide& side,
                    const MatchSideConfig& config, int sideIndex) {
    state.side = &side;
    state.config = &config;
    state.sideIndex = sideIndex;
    const std::size_t count = std::max<std::size_t>(kStartingPlayers, side.playerRatings.size());
    state.unavailable.assign(count, false);
    state.fatigue.assign(count, 0.0);
    state.playerStats.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
        state.playerStats[i].playerIndex = static_cast<int>(i);
        if (static_cast<int>(i) < kStartingPlayers) state.active.push_back(static_cast<int>(i));
        else state.bench.push_back(static_cast<int>(i));
    }
}

int weightedPlayer(EngineState& engine, int sideIndex, int line = -1,
                   bool preferGoalkeeper = false) {
    SideState& state = engine.sides[static_cast<std::size_t>(sideIndex)];
    if (state.active.empty()) return -1;
    std::vector<double> weights;
    weights.reserve(state.active.size());
    double total = 0.0;
    for (int index : state.active) {
        double weight = static_cast<double>(playerRating(*state.side, index));
        if (line >= 0 && playerLine(index) != line) weight *= 0.08;
        if (preferGoalkeeper && index != kGoalkeeperIndex) weight *= 0.05;
        weight *= std::max(0.15, 1.0 - state.fatigue[static_cast<std::size_t>(index)] / 180.0);
        weights.push_back(weight);
        total += weight;
    }
    std::uniform_real_distribution<double> pick(0.0, std::max(total, kEpsilon));
    double roll = pick(engine.rng);
    for (std::size_t i = 0; i < state.active.size(); ++i) {
        roll -= weights[i];
        if (roll <= 0.0) return state.active[i];
    }
    return state.active.back();
}

int bestBenchPlayer(const MatchSide& side, SideState& state) {
    int best = -1;
    int bestRating = -1;
    for (int index : state.bench) {
        if (state.unavailable[static_cast<std::size_t>(index)]) continue;
        const int rating = playerRating(side, index);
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

void makeSubstitution(EngineState& engine, SideState& state, int minute,
                       int addedMinute, int outgoing, int incoming,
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
    addEvent(engine, minute, addedMinute, MatchEventType::Substitution,
             state.sideIndex, outgoing, detail.str());
}

void processAvailability(EngineState& engine, SideState& state,
                          int minute, int addedMinute) {
    const MatchSide& side = *state.side;
    for (std::size_t i = 0; i < state.active.size(); ++i) {
        const int index = state.active[i];
        double& tiredness = state.fatigue[static_cast<std::size_t>(index)];
        tiredness = std::min(100.0, tiredness + 1.0 + (100.0 - playerRating(side, index)) / 100.0);
        const int rating = playerRating(side, index);
        const double injuryChance = 0.00005 + (rating < 50 ? 0.0008 : 0.0) +
                                    tiredness / 100000.0;
        std::uniform_real_distribution<double> roll(0.0, 1.0);
        if (roll(engine.rng) < injuryChance) {
            state.unavailable[static_cast<std::size_t>(index)] = true;
            addEvent(engine, minute, addedMinute, MatchEventType::Injury,
                     state.sideIndex, index,
                     "Lesão: " + playerName(side, index) + " (" + ratingText(side, index) + ")");
            replacePlayer(state, index);
            const int replacement = bestBenchPlayer(side, state);
            if (replacement >= 0 && state.substitutions < kMaximumSubstitutions) {
                auto benchIt = std::find(state.bench.begin(), state.bench.end(), replacement);
                if (benchIt != state.bench.end()) state.bench.erase(benchIt);
                makeSubstitution(engine, state, minute, addedMinute, index, replacement, "lesão");
            }
            break;
        }
    }
    if (state.substitutions >= kMaximumSubstitutions || state.bench.empty()) return;
    int tiredest = -1;
    double worstCondition = 1.0;
    for (int index : state.active) {
        const double condition = static_cast<double>(playerRating(side, index)) -
                                 state.fatigue[static_cast<std::size_t>(index)] * 0.7;
        if (condition < worstCondition) {
            worstCondition = condition;
            tiredest = index;
        }
    }
    if (tiredest < 0) return;
    const int rating = playerRating(side, tiredest);
    const double fatigueLimit = rating < 60 ? 70.0 + (60 - rating) * 2.0
                                              : 100.0 + (rating - 60) * 0.8;
    if (state.fatigue[static_cast<std::size_t>(tiredest)] >= fatigueLimit &&
        state.fatigue[static_cast<std::size_t>(tiredest)] >= 68.0) {
        const int replacement = bestBenchPlayer(side, state);
        if (replacement >= 0) {
            auto benchIt = std::find(state.bench.begin(), state.bench.end(), replacement);
            if (benchIt != state.bench.end()) state.bench.erase(benchIt);
            makeSubstitution(engine, state, minute, addedMinute, tiredest, replacement, "cansaço");
        }
    }
}

double modifierForPlayer(const SideState& state, int index, double base) {
    if (!state.config) return base;
    for (const MatchPlayerModifiers& modifier : state.config->playerModifiers) {
        if (modifier.playerIndex == index) {
            if (playerLine(index) == 0) return base * modifier.defence * modifier.goalkeeper;
            if (playerLine(index) == 1) return base * modifier.midfield;
            return base * modifier.attack;
        }
    }
    return base;
}

double squadModifier(const SideState& state, int line) {
    double total = 0.0;
    int count = 0;
    for (int index : state.active) {
        if (playerLine(index) != line) continue;
        total += modifierForPlayer(state, index, playerRating(*state.side, index));
        ++count;
    }
    if (count == 0) return 1.0;
    return total / count / 60.0;
}

double tacticalEffectiveness(const MatchTactics& tactics, const MatchTactics& opponent,
                             bool attacking) {
    const int mental = attacking ? tactics.mentality : opponent.mentality;
    const int press = attacking ? opponent.pressing : tactics.pressing;
    const int tempo = attacking ? tactics.tempo : opponent.tempo;
    const int balance = attacking ? opponent.defensiveBalance : tactics.defensiveBalance;
    const int width = attacking ? tactics.teamWidth : opponent.defenceWidth;
    const int line = attacking ? tactics.defenceLine : opponent.defenceLine;
    const double value = 1.0 + (mental - 10) * 0.018 + (tempo - 10) * 0.008 +
                         (width - 10) * 0.006 + (line - 10) * 0.008 +
                         (press - 10) * 0.010 + (balance - 10) * 0.008;
    return std::max(0.55, value);
}

MatchAction chooseAction(EngineState& engine, int attackingSide) {
    const MatchTactics& tactics = engine.sides[static_cast<std::size_t>(attackingSide)].config->tactics;
    const MatchTactics& opponent = engine.sides[static_cast<std::size_t>(1 - attackingSide)].config->tactics;
    const double effectiveness = tacticalEffectiveness(tactics, opponent, true);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const double roll = unit(engine.rng);
    if (engine.ballZone == BallZone::Defensive) {
        if (roll < 0.42 + (tactics.distribution - 10) * 0.01) return MatchAction::Possession;
        return MatchAction::Defense;
    }
    if (engine.ballZone == BallZone::Middle) {
        if (roll < 0.20 + (tactics.tempo - 10) * 0.012) return MatchAction::AttackingMid;
        if (roll < 0.42 + (tactics.mentality - 10) * 0.012) return MatchAction::Penetrate;
        if (roll < 0.58) return MatchAction::AttackingLong;
        return MatchAction::Possession;
    }
    if (roll < 0.18 + (tactics.teamWidth - 10) * 0.012) {
        return (roll < 0.09 + (tactics.teamWidth - 10) * 0.005) ? MatchAction::CrossLong
                                                                 : MatchAction::CrossShort;
    }
    if (roll < 0.28 && effectiveness > 1.02) return MatchAction::CrossMax;
    if (roll < 0.52) return MatchAction::AttackingShort;
    if (roll < 0.64) return MatchAction::AttackingMid;
    return MatchAction::Shooting;
}

void switchPossession(EngineState& engine, int newTeam) {
    if (engine.teamOnBall >= 0 && newTeam != engine.teamOnBall) {
        engine.action = MatchAction::Defense;
        engine.actionTicks = 0;
    }
    engine.teamOnBall = newTeam;
    engine.ballProgress = 28.0;
    engine.ballZone = BallZone::Defensive;
    engine.state = MatchState::BallInPlay;
    if (newTeam >= 0) {
        std::uniform_int_distribution<int> channel(0, 2);
        engine.ballChannel = static_cast<BallChannel>(channel(engine.rng));
        engine.action = chooseAction(engine, newTeam);
    }
}

void recordPlayerPass(EngineState& engine, int sideIndex) {
    const int index = weightedPlayer(engine, sideIndex, 1);
    if (index >= 0) {
        auto& stats = engine.sides[static_cast<std::size_t>(sideIndex)].playerStats[static_cast<std::size_t>(index)];
        ++stats.passes;
    }
}

void awardCorner(EngineState& engine, int attackingSide, int minute, int addedMinute) {
    ++engine.stats[static_cast<std::size_t>(attackingSide)].corners;
    engine.ballZone = BallZone::Attacking;
    engine.ballProgress = 88.0;
    engine.action = MatchAction::CrossMax;
    engine.state = MatchState::Corner;
    addEvent(engine, minute, addedMinute, MatchEventType::Corner, attackingSide, -1,
             "Escanteio para " + engine.sides[static_cast<std::size_t>(attackingSide)].side->clubName);
}

void goalScored(EngineState& engine, int attackingSide, int scorer, bool ownGoal,
                int minute, int addedMinute) {
    const int creditedSide = ownGoal ? 1 - attackingSide : attackingSide;
    ++engine.goals[static_cast<std::size_t>(creditedSide)];
    ++engine.goalsThisHalf;
    const MatchSide& side = *engine.sides[static_cast<std::size_t>(creditedSide)].side;
    const std::string detail = ownGoal
        ? "Gol contra de " + playerName(side, scorer) + " (" + ratingText(side, scorer) + ")"
        : "Gol de " + playerName(side, scorer) + " (" + ratingText(side, scorer) + ")";
    addEvent(engine, minute, addedMinute, ownGoal ? MatchEventType::OwnGoal : MatchEventType::Goal,
             creditedSide, scorer, detail);
    if (scorer >= 0) {
        auto& stats = engine.sides[static_cast<std::size_t>(creditedSide)].playerStats[static_cast<std::size_t>(scorer)];
        ++stats.goals;
    }
    engine.state = MatchState::Goal;
    engine.teamOnBall = -1;
    // Momentum por diferenca de gols (GoalScored 0x00ee5f88): diferenca <= 4
    // soma +2, <= 10 soma +1, <= 15 mantem, acima disso zera. Limitado a
    // [0, 5] pelo original.
    const int diff = std::abs(engine.goals[0] - engine.goals[1]);
    if (diff <= 4) engine.momentum += 2;
    else if (diff <= 10) engine.momentum += 1;
    else if (diff > 15) engine.momentum = 0;
    engine.momentum = std::clamp(engine.momentum, 0, 5);
}

void keeperSave(EngineState& engine, int attackingSide, int minute, int addedMinute) {
    const int defendingSide = 1 - attackingSide;
    const int keeper = weightedPlayer(engine, defendingSide, 0, true);
    const MatchSide& side = *engine.sides[static_cast<std::size_t>(defendingSide)].side;
    if (keeper >= 0) {
        auto& stats = engine.sides[static_cast<std::size_t>(defendingSide)].playerStats[static_cast<std::size_t>(keeper)];
        ++stats.saves;
    }
    addEvent(engine, minute, addedMinute, MatchEventType::Save, defendingSide, keeper,
             "Defesa do goleiro " + playerName(side, keeper));
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    if (unit(engine.rng) < 0.45) {
        awardCorner(engine, attackingSide, minute, addedMinute);
    } else {
        switchPossession(engine, defendingSide);
    }
}

void shoot(EngineState& engine, int attackingSide, int minute, int addedMinute) {
    const int defendingSide = 1 - attackingSide;
    const MatchSide& attacker = *engine.sides[static_cast<std::size_t>(attackingSide)].side;
    const MatchSide& defender = *engine.sides[static_cast<std::size_t>(defendingSide)].side;
    SideState& attackerState = engine.sides[static_cast<std::size_t>(attackingSide)];
    SideState& defenderState = engine.sides[static_cast<std::size_t>(defendingSide)];
    const int shooter = weightedPlayer(engine, attackingSide, 2);
    ++engine.stats[static_cast<std::size_t>(attackingSide)].shots;
    if (shooter >= 0) {
        ++attackerState.playerStats[static_cast<std::size_t>(shooter)].shots;
    }
    const double attackQuality = (attacker.attack - defender.defence) / 350.0 +
                                 (attacker.midfield - defender.midfield) / 500.0 +
                                 (attackerState.config->modifiers.attack - 1.0) * 0.15 +
                                 (defenderState.config->modifiers.defence - 1.0) * 0.15 +
                                 (attackingSide == 0 ? engine.homeAdvantage * 0.35 : 0.0) +
                                 engine.momentum * 0.012;
    const double keeperRating = static_cast<double>(playerRating(defender, kGoalkeeperIndex)) *
                                defenderState.config->modifiers.goalkeeper;
    const double onTargetChance = clampProbability(0.36 + attackQuality - (70.0 - keeperRating) / 500.0);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const bool onTarget = unit(engine.rng) < onTargetChance;
    if (!onTarget) {
        addEvent(engine, minute, addedMinute, MatchEventType::Shot, attackingSide, shooter,
                 "Chute para fora de " + playerName(attacker, shooter));
        if (unit(engine.rng) < 0.15) awardCorner(engine, attackingSide, minute, addedMinute);
        else switchPossession(engine, defendingSide);
        return;
    }
    ++engine.stats[static_cast<std::size_t>(attackingSide)].shotsOnTarget;
    if (shooter >= 0) ++attackerState.playerStats[static_cast<std::size_t>(shooter)].shotsOnTarget;
    const double keeperSaveChance = clampProbability(0.52 + (70.0 - keeperRating) / 220.0 -
                                                      defenderState.config->modifiers.defence * 0.03);
    if (unit(engine.rng) < keeperSaveChance) {
        keeperSave(engine, attackingSide, minute, addedMinute);
        return;
    }
    const bool ownGoal = unit(engine.rng) < 0.025;
    const int scorer = ownGoal ? weightedPlayer(engine, attackingSide, 0) : shooter;
    goalScored(engine, attackingSide, scorer, ownGoal, minute, addedMinute);
}

void foul(EngineState& engine, int defendingSide, int attackingSide, int minute, int addedMinute) {
    SideState& defender = engine.sides[static_cast<std::size_t>(defendingSide)];
    const int offender = weightedPlayer(engine, defendingSide,
        engine.ballZone == BallZone::Attacking ? 0 : 1);
    ++engine.stats[static_cast<std::size_t>(defendingSide)].fouls;
    addEvent(engine, minute, addedMinute, MatchEventType::Foul, defendingSide, offender,
             "Falta de " + playerName(*defender.side, offender));
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const double cardRoll = unit(engine.rng);
    const double cardRisk = defender.config->modifiers.cardRisk;
    const bool alreadyBooked = offender >= 0 && defender.playerStats[static_cast<std::size_t>(offender)].yellowCards > 0;
    const bool directRed = cardRoll < 0.008 * cardRisk;
    const bool yellowCard = !directRed && cardRoll < 0.10 * cardRisk;
    if (directRed || (yellowCard && alreadyBooked)) {
        ++engine.stats[static_cast<std::size_t>(defendingSide)].redCards;
        ++defender.redCards;
        if (offender >= 0) ++defender.playerStats[static_cast<std::size_t>(offender)].redCards;
        addEvent(engine, minute, addedMinute, MatchEventType::RedCard, defendingSide, offender,
                 (yellowCard && alreadyBooked)
                     ? "Segundo cartão amarelo: expulsão de " + playerName(*defender.side, offender)
                     : "Cartão vermelho para " + playerName(*defender.side, offender));
        if (offender >= 0) {
            defender.unavailable[static_cast<std::size_t>(offender)] = true;
            replacePlayer(defender, offender);
        }
    } else if (yellowCard) {
        ++engine.stats[static_cast<std::size_t>(defendingSide)].yellowCards;
        ++defender.yellowCards;
        if (offender >= 0) ++defender.playerStats[static_cast<std::size_t>(offender)].yellowCards;
        addEvent(engine, minute, addedMinute, MatchEventType::YellowCard, defendingSide, offender,
                 "Cartão amarelo para " + playerName(*defender.side, offender));
    }
    const double penaltyChance = 0.012 + (defender.config->modifiers.foulRisk - 1.0) * 0.004;
    if (unit(engine.rng) < penaltyChance) {
        engine.state = MatchState::Penalty;
        addEvent(engine, minute, addedMinute, MatchEventType::Penalty, attackingSide, -1,
                 "Pênalti para " + engine.sides[static_cast<std::size_t>(attackingSide)].side->clubName);
        const int taker = weightedPlayer(engine, attackingSide, 2);
        const bool scored = unit(engine.rng) < 0.76;
        if (scored) {
            ++engine.goals[static_cast<std::size_t>(attackingSide)];
            ++engine.goalsThisHalf;
            addEvent(engine, minute, addedMinute, MatchEventType::Goal, attackingSide, taker,
                     "Gol de pênalti de " + playerName(*engine.sides[static_cast<std::size_t>(attackingSide)].side, taker));
        } else {
            addEvent(engine, minute, addedMinute, MatchEventType::PenaltyMiss, attackingSide, taker,
                     "Pênalti perdido por " + playerName(*engine.sides[static_cast<std::size_t>(attackingSide)].side, taker));
        }
        engine.state = MatchState::BallInPlay;
        switchPossession(engine, attackingSide);
    } else {
        engine.state = MatchState::Foul;
        switchPossession(engine, defendingSide);
    }
}

void processChallenge(EngineState& engine, int attackingSide, int minute, int addedMinute) {
    const int defendingSide = 1 - attackingSide;
    SideState& attacker = engine.sides[static_cast<std::size_t>(attackingSide)];
    SideState& defender = engine.sides[static_cast<std::size_t>(defendingSide)];
    const int line = engine.ballZone == BallZone::Attacking ? 2 :
                     (engine.ballZone == BallZone::Middle ? 1 : 0);
    const double attack = attacker.config->modifiers.attackTactics *
                          attacker.config->modifiers.midfield *
                          tacticalEffectiveness(attacker.config->tactics, defender.config->tactics, true) *
                          squadModifier(attacker, line);
    const double defence = defender.config->modifiers.defenceTactics *
                           defender.config->modifiers.midfield *
                           tacticalEffectiveness(defender.config->tactics, attacker.config->tactics, false) *
                           squadModifier(defender, line);
    const double channelPressure = engine.ballChannel == BallChannel::Centre ? 1.0 : 0.92;
    const double challengeChance = clampProbability(0.075 +
        (defender.config->tactics.pressing - attacker.config->tactics.pressing) * 0.006 +
        (defender.config->tactics.defensiveBalance - attacker.config->tactics.defensiveBalance) * 0.004 +
        (defence - attack) * 0.45);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    if (unit(engine.rng) >= challengeChance) return;
    const bool attackerWins = unit(engine.rng) < clampProbability(0.48 + (attack - defence) * 1.5) * channelPressure;
    if (attackerWins) {
        const int tackler = weightedPlayer(engine, defendingSide, line);
        if (tackler >= 0) ++defender.playerStats[static_cast<std::size_t>(tackler)].tackles;
        engine.ballProgress = std::min(99.0, engine.ballProgress + 3.0);
    } else {
        const int defenderIndex = weightedPlayer(engine, defendingSide, line);
        const int attackerIndex = weightedPlayer(engine, attackingSide, line);
        if (defenderIndex >= 0) ++defender.playerStats[static_cast<std::size_t>(defenderIndex)].interceptions;
        if (attackerIndex >= 0) ++attacker.playerStats[static_cast<std::size_t>(attackerIndex)].clearances;
        const double foulChance = clampProbability(0.22 + (defender.config->modifiers.foulRisk - 1.0) * 0.05);
        if (unit(engine.rng) < foulChance) {
            foul(engine, defendingSide, attackingSide, minute, addedMinute);
        } else {
            engine.ballProgress = 15.0;
            switchPossession(engine, defendingSide);
        }
    }
}

void applyAction(EngineState& engine, int attackingSide, int minute, int addedMinute) {
    const MatchTactics& tactics = engine.sides[static_cast<std::size_t>(attackingSide)].config->tactics;
    const double tempo = 0.7 + tactics.tempo * 0.06;
    double advance = 1.4 * tempo;
    switch (engine.action) {
    case MatchAction::Defense: advance = 0.3; break;
    case MatchAction::Possession: advance = 2.0; break;
    case MatchAction::Penetrate: advance = 3.0; break;
    case MatchAction::AttackingLong: advance = 5.0; break;
    case MatchAction::AttackingMid: advance = 3.8; break;
    case MatchAction::CrossLong: advance = 4.5; break;
    case MatchAction::AttackingShort: advance = 2.5; break;
    case MatchAction::CrossShort: advance = 3.2; break;
    case MatchAction::CrossMax: advance = 4.8; break;
    case MatchAction::Shooting: advance = 0.0; break;
    }
    if (engine.action == MatchAction::CrossLong || engine.action == MatchAction::CrossShort ||
        engine.action == MatchAction::CrossMax) {
        recordPlayerPass(engine, attackingSide);
        std::uniform_real_distribution<double> crossRoll(0.0, 1.0);
        if (crossRoll(engine.rng) < 0.30) {
            const int crosser = weightedPlayer(engine, attackingSide, 2);
            addEvent(engine, minute, addedMinute, MatchEventType::Cross, attackingSide, crosser,
                     "Cruzamento de " + playerName(*engine.sides[static_cast<std::size_t>(attackingSide)].side, crosser));
        }
        if (engine.action == MatchAction::CrossMax || engine.action == MatchAction::CrossLong) {
            std::uniform_real_distribution<double> unit(0.0, 1.0);
            if (unit(engine.rng) < 0.06) {
                awardCorner(engine, attackingSide, minute, addedMinute);
                return;
            }
        }
    } else if (engine.action != MatchAction::Defense) {
        recordPlayerPass(engine, attackingSide);
    }
    engine.ballProgress = std::clamp(engine.ballProgress + advance, 0.0, 100.0);
    if (engine.ballProgress < 35.0) engine.ballZone = BallZone::Defensive;
    else if (engine.ballProgress < 72.0) engine.ballZone = BallZone::Middle;
    else engine.ballZone = BallZone::Attacking;
    if (engine.ballProgress >= 92.0 && engine.ballZone == BallZone::Attacking &&
        engine.action == MatchAction::Shooting) {
        shoot(engine, attackingSide, minute, addedMinute);
    }
}

void tickMatch(EngineState& engine, int minute, int addedMinute) {
    if (engine.state == MatchState::HalfTime || engine.state == MatchState::MatchEnded) return;
    if (engine.teamOnBall < 0) {
        switchPossession(engine, 0);
    }
    const int attackingSide = engine.teamOnBall;
    ++engine.possessionTicks[static_cast<std::size_t>(attackingSide)];
    ++engine.actionTicks;
    if (engine.actionTicks >= (engine.action == MatchAction::Defense ? 3 : 6)) {
        engine.action = chooseAction(engine, attackingSide);
        engine.actionTicks = 0;
    }
    processChallenge(engine, attackingSide, minute, addedMinute);
    if (engine.teamOnBall != attackingSide) return;
    applyAction(engine, attackingSide, minute, addedMinute);
    if (engine.state == MatchState::Goal) {
        engine.state = MatchState::BallInPlay;
        switchPossession(engine, 1 - attackingSide);
    }
    for (int index : engine.sides[0].active) engine.sides[0].playerStats[static_cast<std::size_t>(index)].minutesPlayed += 0.1;
    for (int index : engine.sides[1].active) engine.sides[1].playerStats[static_cast<std::size_t>(index)].minutesPlayed += 0.1;
}

void decideStoppage(EngineState& engine, const MatchConfig& cfg) {
    if (cfg.stoppageMax <= 0) return;
    std::uniform_int_distribution<int> added(0, cfg.stoppageMax);
    engine.stoppageFirst = added(engine.rng);
    engine.stoppageSecond = added(engine.rng);
    if (engine.goalsThisHalf >= 3) {
        engine.stoppageFirst = std::min(cfg.stoppageMax, engine.stoppageFirst + 1);
        engine.stoppageSecond = std::min(cfg.stoppageMax, engine.stoppageSecond + 1);
    }
}

void applyManualSubstitutions(EngineState& engine, const MatchConfig& cfg, int minute) {
    for (const MatchSubstitutionRequest& request : cfg.manualSubstitutions) {
        if (request.minute != minute || request.side < 0 || request.side > 1) continue;
        SideState& state = engine.sides[static_cast<std::size_t>(request.side)];
        if (state.substitutions >= kMaximumSubstitutions) continue;
        if (request.outgoingPlayerIndex < 0 || request.incomingPlayerIndex < 0) continue;
        if (request.outgoingPlayerIndex >= static_cast<int>(state.playerStats.size()) ||
            request.incomingPlayerIndex >= static_cast<int>(state.playerStats.size())) continue;
        if (std::find(state.active.begin(), state.active.end(), request.outgoingPlayerIndex) == state.active.end()) continue;
        if (std::find(state.active.begin(), state.active.end(), request.incomingPlayerIndex) != state.active.end()) continue;
        if (state.unavailable[static_cast<std::size_t>(request.incomingPlayerIndex)]) continue;
        auto benchIt = std::find(state.bench.begin(), state.bench.end(), request.incomingPlayerIndex);
        if (benchIt != state.bench.end()) state.bench.erase(benchIt);
        makeSubstitution(engine, state, minute, 0, request.outgoingPlayerIndex,
                         request.incomingPlayerIndex, request.reason);
    }
}

void penaltyShootout(EngineState& engine, int minute) {
    engine.state = MatchState::PenaltyShootout;
    engine.result.penaltyShootoutPlayed = true;
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    int home = 0;
    int away = 0;
    int round = 0;
    while (round < 5 || home == away) {
        for (int side = 0; side < 2; ++side) {
            const int taker = weightedPlayer(engine, side, 2);
            const int keeper = weightedPlayer(engine, 1 - side, 0, true);
            const double takerRating = taker >= 0 ? playerRating(*engine.sides[static_cast<std::size_t>(side)].side, taker) : 60.0;
            const double keeperRating = keeper >= 0 ? playerRating(*engine.sides[static_cast<std::size_t>(1 - side)].side, keeper) : 60.0;
            const double scoredChance = clampProbability(0.78 + (takerRating - keeperRating) / 300.0);
            const bool scored = unit(engine.rng) < scoredChance;
            if (scored) {
                if (side == 0) ++home; else ++away;
                if (taker >= 0) ++engine.sides[static_cast<std::size_t>(side)].playerStats[static_cast<std::size_t>(taker)].goals;
                addEvent(engine, minute, 0, MatchEventType::PenaltyScored, side, taker,
                         "Pênalti convertido por " + playerName(*engine.sides[static_cast<std::size_t>(side)].side, taker));
            } else {
                addEvent(engine, minute, 0, MatchEventType::PenaltyMiss, side, taker,
                         "Pênalti perdido/defendido por " + playerName(*engine.sides[static_cast<std::size_t>(side)].side, taker));
            }
        }
        ++round;
        if (round > 30) break;
    }
    engine.result.homePenaltyShootoutGoals = home;
    engine.result.awayPenaltyShootoutGoals = away;
    engine.state = MatchState::MatchEnded;
}

} // namespace

const char* matchActionName(MatchAction action) noexcept {
    switch (action) {
    case MatchAction::Defense: return "Defesa";
    case MatchAction::Possession: return "Posse";
    case MatchAction::Penetrate: return "Penetração";
    case MatchAction::AttackingLong: return "Ataque longo";
    case MatchAction::AttackingMid: return "Ataque pelo meio";
    case MatchAction::CrossLong: return "Cruzamento longo";
    case MatchAction::AttackingShort: return "Ataque curto";
    case MatchAction::CrossShort: return "Cruzamento curto";
    case MatchAction::CrossMax: return "Cruzamento máximo";
    case MatchAction::Shooting: return "Finalização";
    }
    return "Ação";
}

const char* matchStateName(MatchState state) noexcept {
    switch (state) {
    case MatchState::KickOff: return "Saída de bola";
    case MatchState::BallInPlay: return "Bola em jogo";
    case MatchState::Goal: return "Gol";
    case MatchState::Foul: return "Falta";
    case MatchState::Corner: return "Escanteio";
    case MatchState::Penalty: return "Pênalti";
    case MatchState::HalfTime: return "Intervalo";
    case MatchState::MatchEnded: return "Fim de jogo";
    case MatchState::PenaltyShootout: return "Disputa de pênaltis";
    }
    return "Estado";
}

const char* ballZoneName(BallZone zone) noexcept {
    switch (zone) {
    case BallZone::Defensive: return "terço defensivo";
    case BallZone::Middle: return "terço médio";
    case BallZone::Attacking: return "terço ofensivo";
    }
    return "zona";
}

const char* ballChannelName(BallChannel channel) noexcept {
    switch (channel) {
    case BallChannel::Left: return "canal esquerdo";
    case BallChannel::Centre: return "canal central";
    case BallChannel::Right: return "canal direito";
    }
    return "canal";
}

MatchResult simulateMatch(const MatchSide& home,
                          const MatchSide& away,
                          const MatchConfig& cfg) {
    EngineState engine(static_cast<std::uint64_t>(cfg.seed));
    initializeSide(engine.sides[0], home, cfg.home, 0);
    initializeSide(engine.sides[1], away, cfg.away, 1);
    engine.homeAdvantage = cfg.homeAdvantage;

    const int halfMinutes = std::max(1, cfg.halfMinutes);
    const int totalMinutes = halfMinutes * 2;
    engine.state = MatchState::KickOff;
    engine.teamOnBall = 0;

    for (int minute = 1; minute <= totalMinutes; ++minute) {
        processAvailability(engine, engine.sides[0], minute, 0);
        processAvailability(engine, engine.sides[1], minute, 0);
        applyManualSubstitutions(engine, cfg, minute);
        for (int tick = 0; tick < kTicksPerMinute; ++tick) {
            tickMatch(engine, minute, 0);
        }
        if (minute == halfMinutes) {
            decideStoppage(engine, cfg);
            for (int added = 1; added <= engine.stoppageFirst; ++added) {
                for (int tick = 0; tick < kTicksPerMinute; ++tick) tickMatch(engine, minute, added);
            }
            engine.goalsThisHalf = 0;
            engine.state = MatchState::HalfTime;
            addEvent(engine, minute, engine.stoppageFirst, MatchEventType::HalfTime, -1, -1,
                     "Intervalo - " + scoreText(engine.goals[0], engine.goals[1]));
            engine.state = MatchState::BallInPlay;
        }
    }
    for (int added = 1; added <= engine.stoppageSecond; ++added) {
        for (int tick = 0; tick < kTicksPerMinute; ++tick) tickMatch(engine, totalMinutes, added);
    }
    engine.state = MatchState::MatchEnded;
    addEvent(engine, totalMinutes, engine.stoppageSecond, MatchEventType::FullTime, -1, -1,
             "Fim de jogo - " + scoreText(engine.goals[0], engine.goals[1]));

    if (cfg.penaltyShootout && engine.goals[0] == engine.goals[1]) {
        penaltyShootout(engine, totalMinutes);
    }

    engine.result.homeGoals = engine.goals[0];
    engine.result.awayGoals = engine.goals[1];
    engine.result.homeStats = engine.stats[0];
    engine.result.awayStats = engine.stats[1];
    const int totalPossession = engine.possessionTicks[0] + engine.possessionTicks[1];
    if (totalPossession > 0) {
        engine.result.homeStats.possession = (engine.possessionTicks[0] * 100 + totalPossession / 2) / totalPossession;
    } else {
        engine.result.homeStats.possession = 50;
    }
    engine.result.awayStats.possession = 100 - engine.result.homeStats.possession;
    engine.result.homePlayerStats = engine.sides[0].playerStats;
    engine.result.awayPlayerStats = engine.sides[1].playerStats;
    engine.result.events.shrink_to_fit();
    return engine.result;
}

} // namespace fcm
