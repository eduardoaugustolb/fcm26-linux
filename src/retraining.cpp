#include "retraining.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26RETRAIN1";
constexpr int kMaxSpecializationLevel = 20;
constexpr int kMaxRating = 99;

int clamp(int value, int low, int high) {
    return std::max(low, std::min(high, value));
}

std::string toHex(const std::string& text) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() * 2);
    for (unsigned char c : text) {
        out.push_back(kDigits[c >> 4]);
        out.push_back(kDigits[c & 0x0f]);
    }
    return out;
}

bool fromHex(const std::string& hex, std::string& out) {
    if (hex.size() % 2 != 0) return false;
    out.clear();
    out.reserve(hex.size() / 2);
    auto value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int hi = value(hex[i]);
        const int lo = value(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<char>((hi << 4) | lo));
    }
    return true;
}

int positionDistance(Position candidate, Position slot) noexcept {
    if (candidate == slot) return 0;
    switch (slot) {
    case Position::Goalkeeper: return 8;
    case Position::Defender:
        return candidate == Position::Midfielder ? 3 : 6;
    case Position::Midfielder:
        if (candidate == Position::Defender) return 2;
        if (candidate == Position::Forward) return 3;
        return 6;
    case Position::Forward:
        return candidate == Position::Midfielder ? 3 : 6;
    }
    return 6;
}

const char* coarseName(Position position) noexcept {
    switch (position) {
    case Position::Goalkeeper: return "Goleiro";
    case Position::Defender: return "Defensor";
    case Position::Midfielder: return "Meia";
    case Position::Forward: return "Atacante";
    }
    return "Jogador";
}

const char* roleName(Specialization specialization) noexcept {
    switch (specialization) {
    case Specialization::Position: return "Especialista posicional";
    case Specialization::Finishing: return "Finalizador";
    case Specialization::Defending: return "Defensor";
    case Specialization::Physical: return "Atleta";
    case Specialization::Leadership: return "Lider";
    case Specialization::Creativity: return "Criativo";
    }
    return "Jogador";
}

double ageFactor(int age) noexcept {
    if (age <= 21) return 1.30;
    if (age <= 25) return 1.00;
    if (age <= 29) return 0.55;
    return 0.25;
}

} // namespace

const char* specializationName(Specialization specialization) noexcept {
    switch (specialization) {
    case Specialization::Position: return "Position";
    case Specialization::Finishing: return "Finishing";
    case Specialization::Defending: return "Defending";
    case Specialization::Physical: return "Physical";
    case Specialization::Leadership: return "Leadership";
    case Specialization::Creativity: return "Creativity";
    }
    return "Unknown";
}

const char* playerDecisionName(PlayerDecision decision) noexcept {
    switch (decision) {
    case PlayerDecision::None: return "None";
    case PlayerDecision::Accepts: return "Accepts";
    case PlayerDecision::Complains: return "Complains";
    case PlayerDecision::HappyWithSpecialization: return "HappyWithSpecialization";
    case PlayerDecision::WantsMoreMinutes: return "WantsMoreMinutes";
    }
    return "None";
}

uint32_t RetrainingSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    if (state == 0) state = 1;
    return static_cast<uint32_t>(state >> 32);
}

int RetrainingSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

RetrainingSystem::PlayerRecord* RetrainingSystem::findRecord(uint16_t playerId) {
    for (PlayerRecord& record : players_) {
        if (record.id == playerId) return &record;
    }
    return nullptr;
}

const RetrainingSystem::PlayerRecord* RetrainingSystem::findRecord(uint16_t playerId) const {
    for (const PlayerRecord& record : players_) {
        if (record.id == playerId) return &record;
    }
    return nullptr;
}

int RetrainingSystem::specializationIndex(Specialization specialization) const noexcept {
    const int index = static_cast<int>(specialization);
    if (index < 0 || index >= static_cast<int>(kSpecializationCount)) return 0;
    return index;
}

Position RetrainingSystem::coarseFor(PlayerPosition fine) noexcept {
    switch (fine) {
    case PlayerPosition::Goalkeeper: return Position::Goalkeeper;
    case PlayerPosition::CenterBack:
    case PlayerPosition::LeftBack:
    case PlayerPosition::RightBack: return Position::Defender;
    case PlayerPosition::CentralMid:
    case PlayerPosition::DefensiveMid:
    case PlayerPosition::OpenMid:
    case PlayerPosition::RightWinger:
    case PlayerPosition::OffensiveMid:
    case PlayerPosition::AttackingMid: return Position::Midfielder;
    case PlayerPosition::CenterForward:
    case PlayerPosition::Striker: return Position::Forward;
    }
    return Position::Midfielder;
}

void RetrainingSystem::initialize(const std::vector<RetrainingPlayerState>& players, uint32_t seed) {
    players_.clear();
    seed_ = seed;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const RetrainingPlayerState& player : players) {
        if (player.id == 0) continue;
        PlayerRecord record;
        record.id = player.id;
        record.name = player.name;
        record.rating = player.rating;
        record.potential = player.potential > 0 ? player.potential : player.rating;
        record.morale = player.morale;
        record.age = player.age;
        record.position = player.position;
        record.finePosition = player.finePosition;
        record.lastUsedPosition = player.position;
        record.minutesPlayed = player.minutesPlayed;
        players_.push_back(std::move(record));
    }
}

bool RetrainingSystem::startRetraining(uint16_t playerId, Position target, PlayerPosition targetFine,
                                        int weeks, long budget) {
    PlayerRecord* record = findRecord(playerId);
    if (!record || weeks < 1 || weeks > 52) return false;
    if (record->retrainWeeksLeft > 0) return false;

    const Position targetCoarse = target;
    const int distance = positionDistance(record->position, targetCoarse) +
                         (coarseFor(targetFine) == targetCoarse ? 0 : 1);
    const long upfront = static_cast<long>(1000 + record->rating * 300) * weeks +
                         static_cast<long>(distance) * 500L * weeks;
    const long weekly = 200L + static_cast<long>(record->rating) * 20L;
    if (budget >= 0 && upfront > budget) return false;

    record->retrainTarget = targetCoarse;
    record->retrainFineTarget = targetFine;
    record->retrainWeeksTotal = weeks;
    record->retrainWeeksLeft = weeks;
    record->retrainProgress = 0.0;
    record->upfrontCost = upfront;
    record->weeklyCost = weekly;

    const int roll = rng_.range(1, 100);
    if (roll <= 30 && record->morale < 55) {
        record->lastDecision = PlayerDecision::Complains;
        record->morale = clamp(record->morale - 8, 0, 100);
        record->lastReaction = record->name + " reclama da mudanca para " +
                               coarseName(targetCoarse) + " e pede para ser listenado.";
    } else if (roll <= 45 && record->minutesPlayed < 180) {
        record->lastDecision = PlayerDecision::WantsMoreMinutes;
        record->morale = clamp(record->morale - 2, 0, 100);
        record->lastReaction = record->name + " aceita a nova posicao, mas quer ser usado mais.";
    } else {
        record->lastDecision = PlayerDecision::Accepts;
        record->morale = clamp(record->morale + 2, 0, 100);
        record->lastReaction = record->name + " aceita treinar na nova posicao.";
    }
    return true;
}

bool RetrainingSystem::cancelRetraining(uint16_t playerId) {
    PlayerRecord* record = findRecord(playerId);
    if (!record || record->retrainWeeksLeft <= 0) return false;
    record->retrainWeeksTotal = 0;
    record->retrainWeeksLeft = 0;
    record->retrainProgress = 0.0;
    record->upfrontCost = 0;
    record->weeklyCost = 0;
    return true;
}

bool RetrainingSystem::hasRetrainingPlan(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record && record->retrainWeeksLeft > 0;
}

RetrainingPlan RetrainingSystem::planFor(uint16_t playerId) const {
    RetrainingPlan plan;
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return plan;
    plan.playerId = record->id;
    plan.playerName = record->name;
    plan.fromPosition = record->position;
    plan.targetPosition = record->retrainTarget;
    plan.targetFinePosition = record->retrainFineTarget;
    plan.weeksTotal = record->retrainWeeksTotal;
    plan.weeksLeft = record->retrainWeeksLeft;
    plan.progress = record->retrainProgress;
    plan.upfrontCost = record->upfrontCost;
    plan.weeklyCost = record->weeklyCost;
    plan.active = record->retrainWeeksLeft > 0;
    return plan;
}

std::vector<RetrainingPlan> RetrainingSystem::activePlans() const {
    std::vector<RetrainingPlan> plans;
    for (const PlayerRecord& record : players_) {
        if (record.retrainWeeksLeft <= 0) continue;
        RetrainingPlan plan;
        plan.playerId = record.id;
        plan.playerName = record.name;
        plan.fromPosition = record.position;
        plan.targetPosition = record.retrainTarget;
        plan.targetFinePosition = record.retrainFineTarget;
        plan.weeksTotal = record.retrainWeeksTotal;
        plan.weeksLeft = record.retrainWeeksLeft;
        plan.progress = record.retrainProgress;
        plan.upfrontCost = record.upfrontCost;
        plan.weeklyCost = record.weeklyCost;
        plan.active = true;
        plans.push_back(std::move(plan));
    }
    return plans;
}

long RetrainingSystem::retrainingUpfrontCost(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->upfrontCost : 0L;
}

long RetrainingSystem::retrainingWeeklyCost(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->weeklyCost : 0L;
}

long RetrainingSystem::totalWeeklyCost() const {
    long total = 0;
    for (const PlayerRecord& record : players_) {
        if (record.retrainWeeksLeft > 0) total += record.weeklyCost;
        for (int level : record.specialization) total += 100L * level;
    }
    return total;
}

bool RetrainingSystem::specialize(uint16_t playerId, Specialization specialization, int level) {
    PlayerRecord* record = findRecord(playerId);
    if (!record) return false;
    if (level < 1 || level > kMaxSpecializationLevel) return false;
    const int index = specializationIndex(specialization);
    record->specialization[index] = level;
    record->morale = clamp(record->morale + 3, 0, 100);
    record->lastDecision = PlayerDecision::HappyWithSpecialization;
    record->lastReaction = record->name + " esta feliz com a especializacao em " +
                           specializationName(specialization) + " (nivel " + std::to_string(level) + ").";
    return true;
}

int RetrainingSystem::specializationLevel(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 0;
    int total = 0;
    for (int level : record->specialization) total += level;
    return total;
}

int RetrainingSystem::specializationLevel(uint16_t playerId, Specialization specialization) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 0;
    return record->specialization[specializationIndex(specialization)];
}

Specialization RetrainingSystem::strongestSpecialization(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return Specialization::Position;
    Specialization best = Specialization::Position;
    int bestLevel = record->specialization[0];
    for (int index = 1; index < static_cast<int>(kSpecializationCount); ++index) {
        if (record->specialization[index] > bestLevel) {
            bestLevel = record->specialization[index];
            best = static_cast<Specialization>(index);
        }
    }
    return best;
}

bool RetrainingSystem::setDevelopmentFocus(uint16_t playerId, Specialization focus) {
    PlayerRecord* record = findRecord(playerId);
    if (!record) return false;
    record->developmentFocus = focus;
    return true;
}

Specialization RetrainingSystem::developmentFocus(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->developmentFocus : Specialization::Position;
}

double RetrainingSystem::developmentProgress(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->developmentProgress : 0.0;
}

void RetrainingSystem::recordUsage(uint16_t playerId, Position usedPosition, int minutes) {
    PlayerRecord* record = findRecord(playerId);
    if (!record) return;
    record->lastUsedPosition = usedPosition;
    record->lastUsedMinutes = std::max(0, minutes);
    if (record->lastUsedMinutes == 0) {
        ++record->unusedWeeks;
    } else {
        record->unusedWeeks = 0;
    }
}

std::vector<PlayerReaction> RetrainingSystem::advanceWeek(std::vector<RetrainingPlayerState>& squad) {
    std::vector<PlayerReaction> reactions;
    for (RetrainingPlayerState& state : squad) {
        PlayerRecord* record = findRecord(state.id);
        if (!record) {
            PlayerRecord fresh;
            fresh.id = state.id;
            fresh.name = state.name;
            fresh.rating = state.rating;
            fresh.potential = state.potential > 0 ? state.potential : state.rating;
            fresh.morale = state.morale;
            fresh.age = state.age;
            fresh.position = state.position;
            fresh.finePosition = state.finePosition;
            fresh.lastUsedPosition = state.position;
            fresh.minutesPlayed = state.minutesPlayed;
            players_.push_back(std::move(fresh));
            record = &players_.back();
        }

        record->rating = state.rating;
        record->potential = state.potential > 0 ? state.potential : record->rating;
        record->morale = state.morale;
        record->position = state.position;
        record->finePosition = state.finePosition;
        record->minutesPlayed = state.minutesPlayed;

        if (state.injured) {
            record->morale = clamp(record->morale - 1, 0, 100);
            state.morale = record->morale;
            continue;
        }

        const int focusLevel = record->specialization[specializationIndex(record->developmentFocus)];
        double quality = 0.55 + 0.030 * focusLevel;
        quality += 0.020 * record->specialization[specializationIndex(Specialization::Position)];
        if (record->retrainWeeksLeft > 0) {
            quality *= 0.85 + 0.30 * record->retrainProgress;
        }
        const double moraleFactor = 0.55 + static_cast<double>(record->morale) / 220.0;
        const double age = ageFactor(record->age);
        const int gap = std::max(0, record->potential - record->rating);
        if (gap > 0 && record->rating < kMaxRating) {
            record->developmentProgress += (0.05 + 0.018 * gap) * quality * moraleFactor * age;
            while (record->developmentProgress >= 1.0 && record->rating < record->potential &&
                   record->rating < kMaxRating) {
                record->developmentProgress -= 1.0;
                ++record->rating;
                ++state.rating;
            }
            if (record->rating >= record->potential) record->developmentProgress = 0.0;
        }

        if (record->age <= 23 && record->rating >= record->potential && record->potential < kMaxRating) {
            if (rng_.range(1, 100) <= 8) {
                ++record->potential;
                state.potential = record->potential;
            }
        }

        const bool wrongPosition = record->retrainWeeksLeft == 0 &&
                                   record->lastUsedMinutes >= 45 &&
                                   record->lastUsedPosition != record->position;
        if (wrongPosition && rng_.range(1, 100) <= 12 && record->potential > record->rating) {
            --record->potential;
            state.potential = record->potential;
            record->lastDecision = PlayerDecision::Complains;
            record->lastReaction = record->name + " resentiu ser usado fora da posicao e perdeu parte do potencial.";
        } else if (record->unusedWeeks >= 4 && rng_.range(1, 100) <= 15 && record->potential > record->rating) {
            --record->potential;
            state.potential = record->potential;
            record->lastDecision = PlayerDecision::WantsMoreMinutes;
            record->lastReaction = record->name + " esta sem minutos e o potencial comecou a cair.";
        }
        if (record->rating > record->potential) {
            record->rating = record->potential;
            state.rating = record->rating;
        }

        if (record->retrainWeeksLeft > 0) {
            record->retrainProgress += 1.0 / static_cast<double>(std::max(1, record->retrainWeeksTotal));
            --record->retrainWeeksLeft;
            if (record->retrainWeeksLeft <= 0 || record->retrainProgress >= 1.0) {
                record->retrainProgress = 1.0;
                record->retrainWeeksLeft = 0;
                record->position = record->retrainTarget;
                record->finePosition = record->retrainFineTarget;
                state.position = record->position;
                state.finePosition = record->finePosition;
                if (record->potential <= record->rating) {
                    record->potential = std::min(kMaxRating, record->rating + 2);
                    state.potential = record->potential;
                }
                record->lastReaction = record->name + " terminou o treino de " +
                                       coarseName(record->position) + " e ja atua na nova posicao.";
            }
        }

        if (record->lastUsedMinutes == 0 && record->unusedWeeks >= 2 &&
            record->lastDecision != PlayerDecision::WantsMoreMinutes) {
            record->lastDecision = PlayerDecision::WantsMoreMinutes;
            record->morale = clamp(record->morale - 3, 0, 100);
            state.morale = record->morale;
            record->lastReaction = record->name + " pede para ser usado mais vezes.";
        }

        PlayerReaction reaction;
        reaction.playerId = record->id;
        reaction.playerName = record->name;
        reaction.decision = record->lastDecision;
        reaction.text = record->lastReaction;
        reactions.push_back(std::move(reaction));
    }
    return reactions;
}

Position RetrainingSystem::preferredPosition(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return Position::Midfielder;
    return record->retrainWeeksLeft > 0 ? record->retrainTarget : record->position;
}

PlayerPosition RetrainingSystem::preferredFinePosition(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return PlayerPosition::CentralMid;
    return record->retrainWeeksLeft > 0 ? record->retrainFineTarget : record->finePosition;
}

double RetrainingSystem::positionSuitability(uint16_t playerId, Position slot) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 0.0;
    double modifier = 0.85;
    if (slot == record->position) modifier = 1.00;
    if (slot == preferredPosition(playerId)) modifier = 1.08;
    modifier += 0.010 * record->specialization[specializationIndex(Specialization::Position)];

    const int finishing = record->specialization[specializationIndex(Specialization::Finishing)];
    const int defending = record->specialization[specializationIndex(Specialization::Defending)];
    const int physical = record->specialization[specializationIndex(Specialization::Physical)];
    const int leadership = record->specialization[specializationIndex(Specialization::Leadership)];
    const int creativity = record->specialization[specializationIndex(Specialization::Creativity)];

    if (slot == Position::Forward) modifier += 0.030 * finishing + 0.010 * creativity;
    if (slot == Position::Defender) modifier += 0.030 * defending;
    if (slot == Position::Midfielder) modifier += 0.020 * creativity;
    if (slot == Position::Goalkeeper) modifier += 0.010 * physical;
    modifier += 0.010 * physical + 0.005 * leadership;
    if (record->retrainWeeksLeft > 0) modifier += 0.05 * record->retrainProgress;
    return modifier;
}

double RetrainingSystem::ratingModifier(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 0.0;
    double modifier = 0.02 * static_cast<double>(specializationLevel(playerId));
    if (record->retrainWeeksLeft > 0) modifier += 0.3 * record->retrainProgress;
    if (record->rating >= record->potential) modifier += 0.1;
    return modifier;
}

double RetrainingSystem::trainingFocusEffect(uint16_t playerId, TrainingFocus focus) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 1.0;
    Specialization related = Specialization::Position;
    switch (focus) {
    case TrainingFocus::Attacking: related = Specialization::Finishing; break;
    case TrainingFocus::Defending: related = Specialization::Defending; break;
    case TrainingFocus::Passing: related = Specialization::Creativity; break;
    case TrainingFocus::Fitness: related = Specialization::Physical; break;
    case TrainingFocus::Goalkeeping: related = Specialization::Position; break;
    case TrainingFocus::Recovery: return 1.0;
    }
    const int level = record->specialization[specializationIndex(related)];
    return 0.90 + 0.012 * level;
}

std::string RetrainingSystem::roleFor(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return {};
    const Specialization strongest = strongestSpecialization(playerId);
    const int level = record->specialization[specializationIndex(strongest)];
    if (level <= 0) return coarseName(record->position);
    return std::string(roleName(strongest)) + " (" + coarseName(preferredPosition(playerId)) + ")";
}

int RetrainingSystem::leadershipRating(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    if (!record) return 0;
    int value = 50 + 2 * record->specialization[specializationIndex(Specialization::Leadership)];
    if (record->position == Position::Defender || record->position == Position::Midfielder) value += 5;
    if (record->retrainWeeksLeft > 0) value += static_cast<int>(5.0 * record->retrainProgress);
    return clamp(value, 0, 100);
}

std::string RetrainingSystem::lastReaction(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->lastReaction : std::string{};
}

PlayerDecision RetrainingSystem::lastDecision(uint16_t playerId) const {
    const PlayerRecord* record = findRecord(playerId);
    return record ? record->lastDecision : PlayerDecision::None;
}

std::vector<std::string> RetrainingSystem::summary() const {
    std::vector<std::string> lines;
    int active = 0;
    for (const PlayerRecord& record : players_) {
        if (record.retrainWeeksLeft > 0) ++active;
    }
    lines.push_back("Retraining: " + std::to_string(active) + " plano(s) ativo(s), custo semanal " +
                    std::to_string(totalWeeklyCost()));
    for (const PlayerRecord& record : players_) {
        if (record.retrainWeeksLeft <= 0) continue;
        const int percent = static_cast<int>(record.retrainProgress * 100.0 + 0.5);
        lines.push_back(record.name + " (#" + std::to_string(record.id) + "): " +
                        coarseName(record.position) + " -> " + coarseName(record.retrainTarget) +
                        ", " + std::to_string(record.retrainWeeksLeft) + "/" +
                        std::to_string(record.retrainWeeksTotal) + " semana(s), " +
                        std::to_string(percent) + "%");
    }
    for (const PlayerRecord& record : players_) {
        int total = 0;
        std::string details;
        for (int index = 0; index < static_cast<int>(kSpecializationCount); ++index) {
            const int level = record.specialization[index];
            total += level;
            if (level <= 0) continue;
            if (!details.empty()) details += ", ";
            details += std::string(specializationName(static_cast<Specialization>(index))) + " " +
                       std::to_string(level);
        }
        if (total <= 0) continue;
        lines.push_back(record.name + ": especializacoes [" + details + "], papel " + roleFor(record.id));
    }
    for (const PlayerRecord& record : players_) {
        const int percent = static_cast<int>(record.developmentProgress * 100.0 + 0.5);
        lines.push_back(record.name + ": foco " + specializationName(record.developmentFocus) +
                        ", progresso " + std::to_string(percent) + "%, rating " +
                        std::to_string(record.rating) + "/" + std::to_string(record.potential));
    }
    return lines;
}

std::string RetrainingSystem::serialize() const {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "M " << seed_ << ' ' << rng_.state << ' ' << players_.size() << '\n';
    for (const PlayerRecord& record : players_) {
        out << "P " << record.id << ' ' << record.rating << ' ' << record.potential << ' '
            << record.morale << ' ' << record.age << ' ' << static_cast<int>(record.position) << ' '
            << static_cast<int>(record.finePosition);
        for (int level : record.specialization) out << ' ' << level;
        out << ' ' << static_cast<int>(record.developmentFocus) << ' ' << std::setprecision(10)
            << record.developmentProgress << ' ' << static_cast<int>(record.retrainTarget) << ' '
            << static_cast<int>(record.retrainFineTarget) << ' ' << record.retrainWeeksTotal << ' '
            << record.retrainWeeksLeft << ' ' << record.retrainProgress << ' ' << record.upfrontCost
            << ' ' << record.weeklyCost << ' ' << static_cast<int>(record.lastUsedPosition) << ' '
            << record.lastUsedMinutes << ' ' << record.unusedWeeks << ' '
            << static_cast<int>(record.lastDecision) << ' ' << toHex(record.name) << ' '
            << toHex(record.lastReaction) << '\n';
    }
    out << "E\n";
    return out.str();
}

RetrainingSystem RetrainingSystem::deserialize(const std::string& serialized) {
    RetrainingSystem system;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "E") break;
        if (tag == "M") {
            std::size_t count = 0;
            row >> system.seed_ >> system.rng_.state >> count;
            if (system.rng_.state == 0) system.rng_.state = 1;
            sawMeta = true;
            continue;
        }
        if (tag != "P") return RetrainingSystem{};

        PlayerRecord record;
        int position = 0;
        int finePosition = 0;
        int developmentFocus = 0;
        int retrainTarget = 0;
        int retrainFine = 0;
        int lastUsed = 0;
        int decision = 0;
        std::string nameHex;
        std::string reactionHex;
        row >> record.id >> record.rating >> record.potential >> record.morale >> record.age >>
            position >> finePosition;
        for (int& level : record.specialization) row >> level;
        row >> developmentFocus >> record.developmentProgress >> retrainTarget >> retrainFine >>
            record.retrainWeeksTotal >> record.retrainWeeksLeft >> record.retrainProgress >>
            record.upfrontCost >> record.weeklyCost >> lastUsed >> record.lastUsedMinutes >>
            record.unusedWeeks >> decision >> nameHex >> reactionHex;
        if (row.fail()) return RetrainingSystem{};
        record.position = static_cast<Position>(position);
        record.finePosition = static_cast<PlayerPosition>(finePosition);
        record.developmentFocus = static_cast<Specialization>(std::clamp(developmentFocus, 0, 5));
        record.retrainTarget = static_cast<Position>(retrainTarget);
        record.retrainFineTarget = static_cast<PlayerPosition>(retrainFine);
        record.lastUsedPosition = static_cast<Position>(lastUsed);
        record.lastDecision = static_cast<PlayerDecision>(decision);
        fromHex(nameHex, record.name);
        fromHex(reactionHex, record.lastReaction);
        system.players_.push_back(std::move(record));
    }
    if (!sawMeta) return RetrainingSystem{};
    return system;
}

} // namespace fcm
