#include "training.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_map>

namespace fcm {

namespace {

constexpr int kMinFitness = 0;
constexpr int kMaxFitness = 100;
constexpr int kMaxMorale = 100;
constexpr int kMinMorale = 0;
constexpr int kMinConfidence = 0;
constexpr int kMaxConfidence = 100;
constexpr int kRatingCap = 99;

int clamp(int value, int low, int high) {
    return std::max(low, std::min(high, value));
}

struct PositionProfile {
    double physical;
    double technical;
    double tactical;
    double mental;
    double attacking;
    double defending;
    double goalkeeping;
};

PositionProfile profileFor(Position position) noexcept {
    switch (position) {
    case Position::Goalkeeper:
        return {1.00, 0.45, 0.85, 0.90, 0.20, 0.75, 1.60};
    case Position::Defender:
        return {1.05, 0.70, 1.25, 0.90, 0.35, 1.45, 0.10};
    case Position::Midfielder:
        return {0.95, 1.20, 1.00, 1.00, 0.95, 0.90, 0.05};
    case Position::Forward:
        return {0.90, 1.15, 0.65, 0.90, 1.50, 0.35, 0.05};
    }
    return {1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
}

double suitability(TrainingFocus focus, Position position) noexcept {
    switch (focus) {
    case TrainingFocus::Fitness:
        return 1.0;
    case TrainingFocus::Attacking:
        switch (position) {
        case Position::Forward: return 1.35;
        case Position::Midfielder: return 1.15;
        case Position::Defender: return 0.65;
        case Position::Goalkeeper: return 0.45;
        }
        return 1.0;
    case TrainingFocus::Defending:
        switch (position) {
        case Position::Defender: return 1.40;
        case Position::Goalkeeper: return 1.20;
        case Position::Midfielder: return 1.00;
        case Position::Forward: return 0.60;
        }
        return 1.0;
    case TrainingFocus::Passing:
        switch (position) {
        case Position::Midfielder: return 1.25;
        case Position::Forward: return 1.05;
        case Position::Defender: return 1.10;
        case Position::Goalkeeper: return 0.75;
        }
        return 1.0;
    case TrainingFocus::Goalkeeping:
        return position == Position::Goalkeeper ? 1.60 : 0.30;
    case TrainingFocus::Recovery:
        return 1.0;
    }
    return 1.0;
}

double focusQuality(TrainingFocus focus, Position position) noexcept {
    const PositionProfile p = profileFor(position);
    switch (focus) {
    case TrainingFocus::Fitness: return p.physical;
    case TrainingFocus::Attacking: return 0.55 * p.attacking + 0.45 * p.technical;
    case TrainingFocus::Defending: return 0.60 * p.defending + 0.40 * p.tactical;
    case TrainingFocus::Passing: return 0.70 * p.technical + 0.30 * p.mental;
    case TrainingFocus::Goalkeeping: return p.goalkeeping;
    case TrainingFocus::Recovery: return 0.0;
    }
    return 1.0;
}

int ratingCeiling(const TrainablePlayer& player) noexcept {
    if (player.potential > 0) return std::min(player.potential, kRatingCap);
    return kRatingCap;
}

double conditionFactor(const TrainablePlayer& player) noexcept {
    const double fitness = player.fitness / 100.0;
    const double morale = player.morale / 100.0;
    const double confidence = player.confidence / 100.0;
    return 0.60 + 0.22 * fitness + 0.12 * morale + 0.06 * confidence;
}

double effectiveRating(const TrainablePlayer& player) noexcept {
    return player.rating * conditionFactor(player);
}

int positionDistance(Position candidate, Position slot) noexcept {
    if (candidate == slot) return 0;
    switch (slot) {
    case Position::Goalkeeper:
        return 8;
    case Position::Defender:
        if (candidate == Position::Midfielder) return 3;
        return 6;
    case Position::Midfielder:
        if (candidate == Position::Defender) return 2;
        if (candidate == Position::Forward) return 3;
        return 6;
    case Position::Forward:
        if (candidate == Position::Midfielder) return 3;
        return 6;
    }
    return 6;
}

struct InjuryTemplate {
    InjuryType type;
    int minWeeks;
    int maxWeeks;
};

std::uint32_t rollInjuryType(std::mt19937& rng) {
    const std::uint32_t roll = rng() % 100u;
    if (roll < 22) return static_cast<std::uint32_t>(InjuryType::Muscle);
    if (roll < 44) return static_cast<std::uint32_t>(InjuryType::Knee);
    if (roll < 62) return static_cast<std::uint32_t>(InjuryType::Ankle);
    if (roll < 76) return static_cast<std::uint32_t>(InjuryType::Groin);
    if (roll < 91) return static_cast<std::uint32_t>(InjuryType::Back);
    return static_cast<std::uint32_t>(InjuryType::Head);
}

const InjuryTemplate& injuryTemplate(InjuryType type) noexcept {
    static const InjuryTemplate muscle{InjuryType::Muscle, 1, 3};
    static const InjuryTemplate knee{InjuryType::Knee, 3, 7};
    static const InjuryTemplate ankle{InjuryType::Ankle, 1, 4};
    static const InjuryTemplate groin{InjuryType::Groin, 1, 4};
    static const InjuryTemplate back{InjuryType::Back, 2, 5};
    static const InjuryTemplate head{InjuryType::Head, 1, 2};
    static const InjuryTemplate none{InjuryType::None, 0, 0};
    switch (type) {
    case InjuryType::Muscle: return muscle;
    case InjuryType::Knee: return knee;
    case InjuryType::Ankle: return ankle;
    case InjuryType::Groin: return groin;
    case InjuryType::Back: return back;
    case InjuryType::Head: return head;
    case InjuryType::None: break;
    }
    return none;
}

double intensityGain(TrainingIntensity intensity) noexcept {
    switch (intensity) {
    case TrainingIntensity::Light: return 0.55;
    case TrainingIntensity::Normal: return 1.0;
    case TrainingIntensity::Intense: return 1.55;
    }
    return 1.0;
}

int intensityLoad(TrainingIntensity intensity, int roll) noexcept {
    switch (intensity) {
    case TrainingIntensity::Light: return 22 + roll % 8;
    case TrainingIntensity::Normal: return 45 + roll % 13;
    case TrainingIntensity::Intense: return 72 + roll % 21;
    }
    return 45;
}

int intensityFitnessCost(TrainingIntensity intensity, int roll) noexcept {
    switch (intensity) {
    case TrainingIntensity::Light: return 3 + roll % 4;
    case TrainingIntensity::Normal: return 8 + roll % 6;
    case TrainingIntensity::Intense: return 14 + roll % 8;
    }
    return 8;
}

double formationBaseBonus(const std::string& name) noexcept {
    if (name == "4-3-3") return 3.0;
    if (name == "4-4-2") return 2.6;
    if (name == "3-5-2") return 2.4;
    if (name == "4-2-3-1") return 3.4;
    if (name == "3-4-3") return 2.8;
    if (name == "4-1-4-1") return 2.2;
    if (name == "5-3-2") return 1.8;
    if (name == "4-3-1-2") return 2.9;
    return 2.0;
}

double mentalityPositionFactor(Position slot, int mentality) noexcept {
    const double delta = static_cast<double>(mentality - 3);
    switch (slot) {
    case Position::Forward: return 1.0 + delta * 0.035;
    case Position::Midfielder: return 1.0 + delta * 0.015;
    case Position::Defender: return 1.0 - delta * 0.020;
    case Position::Goalkeeper: return 1.0 - delta * 0.005;
    }
    return 1.0;
}

} // namespace

const char* positionName(Position position) noexcept {
    switch (position) {
    case Position::Goalkeeper: return "Goalkeeper";
    case Position::Defender: return "Defender";
    case Position::Midfielder: return "Midfielder";
    case Position::Forward: return "Forward";
    }
    return "Unknown";
}

const char* intensityName(TrainingIntensity intensity) noexcept {
    switch (intensity) {
    case TrainingIntensity::Light: return "Light";
    case TrainingIntensity::Normal: return "Normal";
    case TrainingIntensity::Intense: return "Intense";
    }
    return "Normal";
}

const char* injuryTypeName(InjuryType type) noexcept {
    switch (type) {
    case InjuryType::None: return "None";
    case InjuryType::Muscle: return "Muscle";
    case InjuryType::Knee: return "Knee";
    case InjuryType::Ankle: return "Ankle";
    case InjuryType::Groin: return "Groin";
    case InjuryType::Back: return "Back";
    case InjuryType::Head: return "Head";
    }
    return "None";
}

bool isValidFormation(const Formation& formation) noexcept {
    const int goalkeepers = static_cast<int>(std::count(
        formation.slots.begin(), formation.slots.end(), Position::Goalkeeper));
    return goalkeepers == 1 && formation.slots.size()  == 11 &&
           formation.mentality >= 1 && formation.mentality <= 5 &&
           formation.pressing >= 1 && formation.pressing <= 5 &&
           formation.tempo >= 1 && formation.tempo <= 5;
}

void Squad::add(TrainablePlayer player) {
    if (find(player.id)) {
        *find(player.id) = std::move(player);
        return;
    }
    players_.push_back(std::move(player));
}

void Squad::remove(int id) {
    players_.erase(std::remove_if(players_.begin(), players_.end(),
                                  [id](const TrainablePlayer& p) { return p.id == id; }),
                   players_.end());
}

TrainablePlayer* Squad::find(int id) {
    const auto it = std::find_if(players_.begin(), players_.end(),
                                 [id](const TrainablePlayer& p) { return p.id == id; });
    return it == players_.end() ? nullptr : &*it;
}

const TrainablePlayer* Squad::find(int id) const {
    const auto it = std::find_if(players_.begin(), players_.end(),
                                 [id](const TrainablePlayer& p) { return p.id == id; });
    return it == players_.end() ? nullptr : &*it;
}

std::vector<TrainablePlayer> Squad::lineup(const Formation& formation) const {
    std::vector<TrainablePlayer> selected;
    selected.reserve(formation.slots.size());
    if (!isValidFormation(formation)) return selected;

    std::vector<bool> used(players_.size(), false);
    for (Position slot : formation.slots) {
        int best = -1;
        for (std::size_t i = 0; i < players_.size(); ++i) {
            if (used[i] || players_[i].injured || players_[i].position != slot) continue;
            if (best == -1 || players_[i].rating > players_[best].rating ||
                (players_[i].rating == players_[best].rating &&
                 players_[i].fitness > players_[best].fitness)) {
                best = static_cast<int>(i);
            }
        }
        if (best >= 0) {
            used[static_cast<std::size_t>(best)] = true;
            selected.push_back(players_[static_cast<std::size_t>(best)]);
        }
    }
    return selected;
}

std::vector<TrainablePlayer> Squad::bench() const {
    std::vector<TrainablePlayer> result = players_;
    std::sort(result.begin(), result.end(), [](const TrainablePlayer& a, const TrainablePlayer& b) {
        if (a.rating != b.rating) return a.rating > b.rating;
        return a.id < b.id;
    });
    return result;
}

std::vector<TrainablePlayer> Squad::all() const {
    return players_;
}

void TrainingSystem::trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed) {
    trainWeek(squad, focus, seed, plan_.intensity);
}

void TrainingSystem::trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed,
                                TrainingIntensity intensity) {
    trainWeek(squad, focus, seed, TrainingPlan{intensity});
}

void TrainingSystem::trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed,
                                const TrainingPlan& plan) {
    std::mt19937 rng(seed);
    std::vector<TrainablePlayer> players = squad.all();
    const TrainingIntensity intensity = plan.intensity;
    const double gainMultiplier = intensityGain(intensity);

    for (TrainablePlayer& player : players) {
        if (player.injured) {
            player.morale = clamp(player.morale - 2, kMinMorale, kMaxMorale);
            player.confidence = clamp(player.confidence - 1, kMinConfidence, kMaxConfidence);
            player.weeklyLoad = clamp(player.weeklyLoad / 2, 0, 100);
            const int healChance = focus == TrainingFocus::Recovery ? 35 : 12;
            if (player.injuryWeeksLeft > 0 && static_cast<int>(rng() % 100u) < healChance) {
                --player.injuryWeeksLeft;
            }
            continue;
        }

        const int ceiling = ratingCeiling(player);
        const int gap = std::max(0, ceiling - player.rating);

        if (focus == TrainingFocus::Recovery) {
            const int recovery = intensity == TrainingIntensity::Light ? 26
                                 : intensity == TrainingIntensity::Intense ? 13 : 20;
            player.fitness = clamp(player.fitness + recovery, kMinFitness, kMaxFitness);
            player.morale = clamp(player.morale + 2, kMinMorale, kMaxMorale);
            player.confidence = clamp(player.confidence + 1, kMinConfidence, kMaxConfidence);
            player.weeklyLoad = clamp(player.weeklyLoad / 2, 0, 100);
            continue;
        }

        const double quality = focusQuality(focus, player.position) * suitability(focus, player.position);
        const double condition = conditionFactor(player);
        const double moraleFactor = 0.75 + 0.25 * (player.morale / 100.0);
        const double effectiveQuality = quality * gainMultiplier * condition * moraleFactor;

        if (player.rating > ceiling) {
            if (static_cast<int>(rng() % 100u) < 18) {
                --player.rating;
                player.developmentProgress = 0.0;
            }
        } else if (gap > 0) {
            const double base = 0.10 + 0.020 * static_cast<double>(gap);
            player.developmentProgress += base * effectiveQuality;
            while (player.developmentProgress >= 1.0 && player.rating < ceiling) {
                player.developmentProgress -= 1.0;
                ++player.rating;
            }
            if (player.rating >= ceiling) player.developmentProgress = 0.0;
        }

        const bool wellMatched = suitability(focus, player.position) >= 1.0;
        int cost = intensityFitnessCost(intensity, static_cast<int>(rng() % 100u));
        if (focus == TrainingFocus::Fitness) cost = std::max(2, cost / 2);
        if (!wellMatched) cost += 2;
        if (player.fitness < 45) cost += 3;
        int fitnessDelta = -cost;
        if (focus == TrainingFocus::Fitness && player.fitness < 70) fitnessDelta = 4;
        player.fitness = clamp(player.fitness + fitnessDelta, kMinFitness, kMaxFitness);

        int load = intensityLoad(intensity, static_cast<int>(rng() % 100u));
        if (!wellMatched) load += 8;
        if (player.fitness < 45) load += 10;
        if (player.fitness > 85) load -= 5;
        player.weeklyLoad = clamp(player.weeklyLoad / 2 + load, 0, 100);

        int moraleDelta = wellMatched ? 1 : -1;
        if (intensity == TrainingIntensity::Intense) moraleDelta -= 1;
        if (player.fitness < 40) moraleDelta -= 2;
        if (player.fitness > 85) moraleDelta += 1;
        player.morale = clamp(player.morale + moraleDelta, kMinMorale, kMaxMorale);

        int confidenceDelta = 0;
        if (wellMatched && player.fitness > 60) confidenceDelta = 1;
        else if (!wellMatched) confidenceDelta = -1;
        if (intensity == TrainingIntensity::Intense && player.fitness < 50) confidenceDelta -= 1;
        player.confidence = clamp(player.confidence + confidenceDelta, kMinConfidence, kMaxConfidence);
    }

    for (TrainablePlayer& player : players) {
        if (TrainablePlayer* destination = squad.find(player.id)) {
            *destination = std::move(player);
        }
    }
}

void TrainingSystem::rest(Squad& squad) {
    std::vector<TrainablePlayer> players = squad.all();
    std::mt19937 rng(0x9e3779b9u);
    for (TrainablePlayer& player : players) {
        if (player.injured) {
            player.fitness = clamp(player.fitness + 6, kMinFitness, kMaxFitness);
            player.morale = clamp(player.morale + 1, kMinMorale, kMaxMorale);
            player.weeklyLoad = clamp(player.weeklyLoad / 2, 0, 100);
            if (player.injuryWeeksLeft > 0 && static_cast<int>(rng() % 100u) < 18) {
                --player.injuryWeeksLeft;
            }
            continue;
        }
        player.fitness = clamp(player.fitness + 24, kMinFitness, kMaxFitness);
        player.morale = clamp(player.morale + 2, kMinMorale, kMaxMorale);
        player.confidence = clamp(player.confidence + 1, kMinConfidence, kMaxConfidence);
        player.weeklyLoad = clamp(player.weeklyLoad - 55, 0, 100);
    }
    for (TrainablePlayer& player : players) {
        if (TrainablePlayer* destination = squad.find(player.id)) {
            *destination = std::move(player);
        }
    }
}

void TrainingSystem::applyInjuries(Squad& squad, uint32_t seed) {
    std::mt19937 rng(seed);
    std::vector<TrainablePlayer> players = squad.all();
    for (TrainablePlayer& player : players) {
        if (player.injured) {
            if (player.injuryWeeksLeft > 0) --player.injuryWeeksLeft;
            if (player.injuryWeeksLeft <= 0) {
                player.injured = false;
                player.injuryType = InjuryType::None;
                player.injurySeverity = 0;
                player.confidence = clamp(player.confidence + 2, kMinConfidence, kMaxConfidence);
            }
            continue;
        }

        int risk = 1 + player.weeklyLoad / 20;
        if (player.fitness < 35) risk += 8;
        else if (player.fitness < 60) risk += 3;
        if (player.morale < 35) risk += 2;

        if (static_cast<int>(rng() % 100u) < risk) {
            const InjuryType type = static_cast<InjuryType>(rollInjuryType(rng));
            const InjuryTemplate& tmpl = injuryTemplate(type);
            const int severity = 1 + static_cast<int>(rng() % 3u);
            const int span = std::max(1, tmpl.maxWeeks - tmpl.minWeeks + 1);
            int weeks = tmpl.minWeeks + static_cast<int>(rng() % static_cast<std::uint32_t>(span));
            weeks += severity / 2;
            player.injured = true;
            player.injuryType = type;
            player.injurySeverity = severity;
            player.injuryWeeksLeft = std::max(1, weeks);
            player.morale = clamp(player.morale - 4 - severity, kMinMorale, kMaxMorale);
            player.confidence = clamp(player.confidence - 4, kMinConfidence, kMaxConfidence);
        }
    }
    for (TrainablePlayer& player : players) {
        if (TrainablePlayer* destination = squad.find(player.id)) {
            *destination = std::move(player);
        }
    }
}

void TrainingSystem::applyMatchOutcome(Squad& squad, bool win, int goalsFor,
                                        int goalsAgainst, uint32_t seed) {
    std::mt19937 rng(seed);
    std::vector<TrainablePlayer> players = squad.all();
    const int goalDifference = goalsFor - goalsAgainst;

    for (TrainablePlayer& player : players) {
        int moraleDelta = 0;
        int confidenceDelta = 0;
        if (win) {
            moraleDelta = 7;
            confidenceDelta = 5;
        } else if (goalDifference == 0) {
            moraleDelta = 2;
            confidenceDelta = 1;
        } else {
            moraleDelta = -6;
            confidenceDelta = -5;
        }

        const int margin = std::abs(goalDifference);
        moraleDelta += clamp(margin - 2, -2, 3);
        confidenceDelta += win ? clamp(margin - 1, 0, 3) : -clamp(margin - 2, 0, 2);

        if (player.minutesLastWeek >= 45) {
            moraleDelta += 2;
            confidenceDelta += 1;
        } else if (player.minutesLastWeek > 0 && player.minutesLastWeek < 20) {
            moraleDelta -= 2;
            confidenceDelta -= 2;
        } else if (player.minutesLastWeek == 0) {
            moraleDelta -= 3;
            confidenceDelta -= 3;
        }

        if (player.injured) {
            moraleDelta -= 3;
            confidenceDelta -= 2;
        }

        const int variance = static_cast<int>(rng() % 3u);
        player.morale = clamp(player.morale + moraleDelta + variance, kMinMorale, kMaxMorale);
        player.confidence = clamp(player.confidence + confidenceDelta, kMinConfidence, kMaxConfidence);
        player.minutesLastWeek = 0;
    }

    for (TrainablePlayer& player : players) {
        if (TrainablePlayer* destination = squad.find(player.id)) {
            *destination = std::move(player);
        }
    }
}

void TrainingSystem::recordMinutes(Squad& squad,
                                   const std::vector<std::pair<int, int>>& playerMinutes) {
    for (const auto& [id, minutes] : playerMinutes) {
        if (TrainablePlayer* player = squad.find(id)) {
            player->minutesPlayed += std::max(0, minutes);
            player->minutesLastWeek = std::max(0, minutes);
        }
    }
}

double TacticsSystem::formationBonus(const Formation& formation) const {
    if (!isValidFormation(formation)) return -10.0;
    double bonus = formationBaseBonus(formation.name);

    int defenders = 0;
    int midfielders = 0;
    int forwards = 0;
    for (Position slot : formation.slots) {
        switch (slot) {
        case Position::Defender: ++defenders; break;
        case Position::Midfielder: ++midfielders; break;
        case Position::Forward: ++forwards; break;
        case Position::Goalkeeper: break;
        }
    }

    if (defenders >= 3 && midfielders >= 2 && forwards >= 1) bonus += 1.5;
    if (defenders + midfielders + forwards == 10) bonus += 0.5;

    const int mentalityDelta = formation.mentality - 3;

    bonus += mentalityDelta * 0.8;
    if (formation.mentality <= 2) bonus += defenders * 0.35;
    if (formation.mentality >= 4) bonus += forwards * 0.45;
    if (formation.pressing >= 4) bonus += (defenders + midfielders) * 0.25;
    if (formation.pressing <= 2) bonus += 0.5;
    if (formation.tempo >= 4) bonus += (midfielders + forwards) * 0.20;
    if (formation.tempo <= 2) bonus += 0.4;

    return bonus;
}

double TacticsSystem::teamStrength(const std::vector<TrainablePlayer>& players,
                                   const Formation& formation) const {
    if (players.empty()) return 0.0;
    if (!isValidFormation(formation)) return 0.0;

    std::vector<bool> used(players.size(), false);
    double total = 0.0;
    int filledSlots = 0;

    for (Position slot : formation.slots) {
        int best = -1;
        double bestScore = 0.0;
        for (std::size_t i = 0; i < players.size(); ++i) {
            const TrainablePlayer& candidate = players[i];
            if (used[i] || candidate.injured) continue;
            const int distance = positionDistance(candidate.position, slot);
            if (distance > 3) continue;
            double score = effectiveRating(candidate) - static_cast<double>(distance) * 2.5;
            if (candidate.position == slot) score += 2.0;
            if (best < 0 || score > bestScore) {
                best = static_cast<int>(i);
                bestScore = score;
            }
        }
        if (best < 0) continue;
        used[static_cast<std::size_t>(best)] = true;
        const TrainablePlayer& chosen = players[static_cast<std::size_t>(best)];

        double contribution = bestScore;
        contribution *= mentalityPositionFactor(slot, formation.mentality);
        if (slot == Position::Defender || slot == Position::Midfielder) {
            contribution *= 1.0 + 0.02 * (formation.pressing - 3);
        }
        if (slot == Position::Midfielder || slot == Position::Forward) {
            contribution *= 1.0 + 0.015 * (formation.tempo - 3);
        }
        if (chosen.fitness < 50) contribution *= 0.92;
        total += contribution;
        ++filledSlots;
    }

    if (filledSlots == 0) return formationBonus(formation);
    const double average = total / static_cast<double>(filledSlots);
    const double missingPenalty = static_cast<double>(11 - filledSlots) * 4.0;
    return average + formationBonus(formation) - missingPenalty;
}

std::vector<TrainablePlayer> TacticsSystem::selectStartingXI(const Squad& squad,
                                                               const Formation& formation) const {
    return ::fcm::selectStartingXI(squad, formation);
}

std::vector<TrainablePlayer> selectStartingXI(const Squad& squad,
                                               const Formation& formation) {
    std::vector<TrainablePlayer> selected;
    if (!isValidFormation(formation)) return selected;

    const std::vector<TrainablePlayer> players = squad.all();
    std::vector<bool> used(players.size(), false);
    selected.reserve(formation.slots.size());

    for (Position slot : formation.slots) {
        int best = -1;
        double bestScore = 0.0;
        for (std::size_t i = 0; i < players.size(); ++i) {
            const TrainablePlayer& candidate = players[i];
            if (used[i] || candidate.injured || candidate.fitness < 10) continue;
            const int distance = positionDistance(candidate.position, slot);
            if (distance > 3) continue;
            double score = effectiveRating(candidate);
            score -= static_cast<double>(distance) * 2.0;
            if (candidate.position == slot) score += 2.0;
            if (candidate.potential > candidate.rating) score += 0.4;
            score += static_cast<double>(candidate.confidence - 50) * 0.02;
            if (best < 0 || score > bestScore) {
                best = static_cast<int>(i);
                bestScore = score;
            }
        }
        if (best >= 0) {
            used[static_cast<std::size_t>(best)] = true;
            selected.push_back(players[static_cast<std::size_t>(best)]);
        }
    }
    return selected;
}

} // namespace fcm
