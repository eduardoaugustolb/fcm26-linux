#include "chemistry.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {
namespace {

constexpr const char* kSerializationHeader = "CHEMISTRY1";

const std::vector<std::string>& formations() {
    static const std::vector<std::string> values{"4-3-3", "4-4-2", "3-5-2"};
    return values;
}

std::vector<Position> formationSlots(const std::string& formation) {
    if (formation == "4-4-2") {
        return {Position::Goalkeeper,
                Position::Defender, Position::Defender, Position::Defender, Position::Defender,
                Position::Midfielder, Position::Midfielder, Position::Midfielder, Position::Midfielder,
                Position::Forward, Position::Forward};
    }
    if (formation == "3-5-2") {
        return {Position::Goalkeeper,
                Position::Defender, Position::Defender, Position::Defender,
                Position::Midfielder, Position::Midfielder, Position::Midfielder, Position::Midfielder, Position::Midfielder,
                Position::Forward, Position::Forward};
    }
    return {Position::Goalkeeper,
            Position::Defender, Position::Defender, Position::Defender, Position::Defender,
            Position::Midfielder, Position::Midfielder, Position::Midfielder,
            Position::Forward, Position::Forward, Position::Forward};
}

int compatibilityCost(Position player, Position slot) {
    if (player == slot) return 0;
    if (player == Position::Goalkeeper || slot == Position::Goalkeeper) return 100;
    if ((player == Position::Defender && slot == Position::Midfielder) ||
        (player == Position::Midfielder && slot == Position::Defender) ||
        (player == Position::Midfielder && slot == Position::Forward) ||
        (player == Position::Forward && slot == Position::Midfielder)) {
        return 12;
    }
    return 40;
}

struct Selection {
    std::string formation;
    std::vector<int> starters;
    std::vector<int> reserves;
    std::vector<int> slotCosts;
    int exact{0};
    int totalCost{0};
    int ratingTotal{0};
};

bool betterCandidate(const TrainablePlayer& candidate, const TrainablePlayer& current,
                     int candidateIndex, int currentIndex) {
    if (candidate.rating != current.rating) return candidate.rating > current.rating;
    if (candidate.id != current.id) return candidate.id < current.id;
    return candidateIndex < currentIndex;
}

Selection selectForFormation(const std::vector<TrainablePlayer>& squad,
                              const std::string& formation) {
    Selection selection;
    selection.formation = formation;
    const std::vector<Position> slots = formationSlots(formation);
    std::vector<int> unused;
    unused.reserve(squad.size());
    for (int index = 0; index < static_cast<int>(squad.size()); ++index) unused.push_back(index);

    std::vector<int> assignment(slots.size(), -1);
    std::vector<int> slotCost(slots.size(), 100);

    for (std::size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex) {
        auto candidate = unused.end();
        for (auto it = unused.begin(); it != unused.end(); ++it) {
            if (squad[static_cast<std::size_t>(*it)].position != slots[slotIndex]) continue;
            if (candidate == unused.end() ||
                betterCandidate(squad[static_cast<std::size_t>(*it)],
                                squad[static_cast<std::size_t>(*candidate)], *it, *candidate)) {
                candidate = it;
            }
        }
        if (candidate == unused.end()) continue;
        assignment[slotIndex] = *candidate;
        slotCost[slotIndex] = 0;
        unused.erase(candidate);
    }

    std::vector<std::size_t> openSlots;
    for (std::size_t slotIndex = 0; slotIndex < slots.size(); ++slotIndex) {
        if (assignment[slotIndex] < 0) openSlots.push_back(slotIndex);
    }
    std::stable_sort(openSlots.begin(), openSlots.end(), [&](std::size_t left, std::size_t right) {
        const auto countCandidates = [&](std::size_t slotIndex) {
            return std::count_if(unused.begin(), unused.end(), [&](int playerIndex) {
                return compatibilityCost(squad[static_cast<std::size_t>(playerIndex)].position,
                                         slots[slotIndex]) < 40;
            });
        };
        return countCandidates(left) < countCandidates(right);
    });

    for (std::size_t slotIndex : openSlots) {
        auto candidate = unused.end();
        int candidateCost = 40;
        for (auto it = unused.begin(); it != unused.end(); ++it) {
            const int cost = compatibilityCost(squad[static_cast<std::size_t>(*it)].position,
                                               slots[slotIndex]);
            if (cost >= 40) continue;
            if (candidate == unused.end() || cost < candidateCost ||
                (cost == candidateCost &&
                 betterCandidate(squad[static_cast<std::size_t>(*it)],
                                 squad[static_cast<std::size_t>(*candidate)], *it, *candidate))) {
                candidate = it;
                candidateCost = cost;
            }
        }
        if (candidate == unused.end()) continue;
        assignment[slotIndex] = *candidate;
        slotCost[slotIndex] = candidateCost;
        unused.erase(candidate);
    }

    std::vector<bool> selected(squad.size(), false);
    for (int playerIndex : assignment) {
        if (playerIndex >= 0) selected[static_cast<std::size_t>(playerIndex)] = true;
    }
    for (int index = 0; index < static_cast<int>(squad.size()); ++index) {
        if (selected[static_cast<std::size_t>(index)]) {
            selection.starters.push_back(index);
            selection.ratingTotal += squad[static_cast<std::size_t>(index)].rating;
        } else {
            selection.reserves.push_back(index);
        }
    }
    selection.slotCosts = std::move(slotCost);
    for (int cost : selection.slotCosts) {
        selection.totalCost += cost;
        if (cost == 0) ++selection.exact;
    }
    return selection;
}

std::string canonicalTrait(const std::string& trait) {
    if (trait == "Líder" || trait == "Lider") return "Líder";
    if (trait == "Ambicioso") return "Ambicioso";
    if (trait == "Profissional") return "Profissional";
    if (trait == "Explosivo") return "Explosivo";
    if (trait == "VETERANO") return "VETERANO";
    if (trait == "Jovem") return "Jovem";
    return {};
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '\t': escaped += "\\t"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        default: escaped += character; break;
        }
    }
    return escaped;
}

bool unescapeField(const std::string& value, std::string& result) {
    result.clear();
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '\\') {
            result += value[index];
            continue;
        }
        if (++index >= value.size()) return false;
        switch (value[index]) {
        case '\\': result += '\\'; break;
        case 't': result += '\t'; break;
        case 'n': result += '\n'; break;
        case 'r': result += '\r'; break;
        default: return false;
        }
    }
    return true;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    for (std::size_t index = 0; index < line.size(); ++index) {
        if (line[index] == '\t') {
            fields.push_back(std::move(field));
            field.clear();
            continue;
        }
        if (line[index] == '\\' && index + 1 < line.size()) {
            field += line[index++];
        }
        field += line[index];
    }
    fields.push_back(std::move(field));
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> value) && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    if (!(stream >> parsed) || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    if (!(stream >> parsed) || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseDouble(const std::string& text, double& value) {
    std::istringstream stream(text);
    if (!(stream >> value) || !stream.eof() || !std::isfinite(value)) return false;
    return true;
}

int averageTraitAffinity(const std::vector<TrainablePlayer>& squad,
                         const Selection& selection,
                         const std::map<uint16_t, std::set<std::string>>& traits) {
    if (selection.reserves.empty() || selection.starters.empty()) return 50;
    std::set<std::string> starterTraits;
    for (int index : selection.starters) {
        const auto found = traits.find(static_cast<uint16_t>(squad[static_cast<std::size_t>(index)].id));
        if (found == traits.end()) continue;
        starterTraits.insert(found->second.begin(), found->second.end());
    }
    if (starterTraits.empty()) return 50;

    int matchingReserves = 0;
    for (int index : selection.reserves) {
        const auto found = traits.find(static_cast<uint16_t>(squad[static_cast<std::size_t>(index)].id));
        if (found == traits.end()) continue;
        for (const std::string& trait : found->second) {
            if (starterTraits.count(trait) > 0) {
                ++matchingReserves;
                break;
            }
        }
    }
    return 100 * matchingReserves / static_cast<int>(selection.reserves.size());
}

int experienceScore(const std::vector<TrainablePlayer>& squad,
                    const std::map<uint16_t, std::set<std::string>>& traits) {
    int veterans = 0;
    int youngsters = 0;
    for (const TrainablePlayer& player : squad) {
        const auto found = traits.find(static_cast<uint16_t>(player.id));
        if (found == traits.end()) continue;
        if (found->second.count("VETERANO") > 0) ++veterans;
        if (found->second.count("Jovem") > 0) ++youngsters;
    }
    if (veterans == 0 && youngsters == 0) return 50;
    if (veterans == 0 || youngsters == 0) return 65;
    const int difference = std::abs(veterans - youngsters);
    return std::max(50, 100 - difference * 2);
}

int leadershipScore(const std::vector<TrainablePlayer>& squad,
                    const Selection& selection,
                    uint16_t captainId,
                    const std::map<uint16_t, std::set<std::string>>& traits) {
    const bool captainInSquad = std::any_of(squad.begin(), squad.end(), [&](const TrainablePlayer& player) {
        return static_cast<uint16_t>(player.id) == captainId;
    });
    if (captainId != 0 && captainInSquad) return 100;

    for (int index : selection.starters) {
        const TrainablePlayer& player = squad[static_cast<std::size_t>(index)];
        const auto found = traits.find(static_cast<uint16_t>(player.id));
        if (found != traits.end() && found->second.count("Líder") > 0) return 90;
    }

    const TrainablePlayer* fallbackCaptain = nullptr;
    for (int index : selection.starters) {
        const TrainablePlayer& player = squad[static_cast<std::size_t>(index)];
        if (player.position == Position::Goalkeeper) continue;
        if (!fallbackCaptain || betterCandidate(player, *fallbackCaptain, player.id, fallbackCaptain->id)) {
            fallbackCaptain = &player;
        }
    }
    return fallbackCaptain ? 65 : 30;
}

} // namespace

uint32_t TeamChemistry::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int TeamChemistry::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

void TeamChemistry::initialize(const std::vector<TrainablePlayer>& squad, uint32_t seed) {
    traits_.clear();
    seed_ = seed;
    captainId_ = 0;
    chemistry_ = 0;
    bonus_ = 1.0;
    traitAffinity_ = 50;
    breakdown_ = {};
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
    evaluate(squad);
}

void TeamChemistry::setPlayerTraits(uint16_t playerId, const std::string& trait) {
    if (playerId == 0) return;
    const std::string canonical = canonicalTrait(trait);
    if (canonical.empty()) return;
    traits_[playerId].insert(canonical);
}

void TeamChemistry::setCaptain(uint16_t playerId) {
    captainId_ = playerId;
}

void TeamChemistry::setFormation(const std::string& formation) {
    if (std::find(formations().begin(), formations().end(), formation) != formations().end()) {
        formation_ = formation;
    }
}

void TeamChemistry::setSquadName(const std::string& squadName) {
    squadName_ = squadName.empty() ? "Elenco" : squadName;
}

int TeamChemistry::evaluate(const std::vector<TrainablePlayer>& squad) {
    if (squad.empty()) {
        chemistry_ = 0;
        bonus_ = 0.94;
        traitAffinity_ = 50;
        breakdown_ = {};
        return 0;
    }

    Rng localRng = rng_;
    localRng.state ^= static_cast<uint64_t>(seed_) + 0x94d049bb133111ebULL;
    if (localRng.state == 0) localRng.state = 1;

    const std::vector<std::string> availableFormations = formations();
    std::vector<Selection> candidates;
    for (const std::string& formation : availableFormations) {
        candidates.push_back(selectForFormation(squad, formation));
    }
    const bool forcedFormation = std::find(availableFormations.begin(), availableFormations.end(),
                                           formation_) != availableFormations.end();
    std::vector<int> eligible;
    for (int index = 0; index < static_cast<int>(candidates.size()); ++index) {
        if (!forcedFormation || candidates[static_cast<std::size_t>(index)].formation == formation_) {
            eligible.push_back(index);
        }
    }

    Selection best = candidates[static_cast<std::size_t>(eligible.front())];
    for (int candidateIndex : eligible) {
        const Selection& candidate = candidates[static_cast<std::size_t>(candidateIndex)];
        if (candidate.exact != best.exact) {
            if (candidate.exact > best.exact) best = candidate;
            continue;
        }
        if (candidate.totalCost != best.totalCost) {
            if (candidate.totalCost < best.totalCost) best = candidate;
            continue;
        }
        if (candidate.ratingTotal != best.ratingTotal) {
            if (candidate.ratingTotal > best.ratingTotal) best = candidate;
            continue;
        }
        if (localRng.range(0, 1) == 1) best = candidate;
    }
    formation_ = best.formation;

    int moraleTotal = 0;
    int fitnessTotal = 0;
    for (const TrainablePlayer& player : squad) {
        moraleTotal += std::clamp(player.morale, 0, 100);
        fitnessTotal += std::clamp(player.fitness, 0, 100);
    }
    const int morale = moraleTotal / static_cast<int>(squad.size());
    const int fitness = fitnessTotal / static_cast<int>(squad.size());

    int rolePoints = 0;
    for (int cost : best.slotCosts) {
        if (cost == 0) rolePoints += 100;
        else if (cost < 40) rolePoints += 70;
        else rolePoints += 25;
    }
    const int roles = rolePoints / static_cast<int>(best.slotCosts.size());
    const int experience = experienceScore(squad, traits_);
    const int leadership = leadershipScore(squad, best, captainId_, traits_);
    traitAffinity_ = averageTraitAffinity(squad, best, traits_);

    const int overall = static_cast<int>(std::lround(
        leadership * 0.20 + morale * 0.15 + fitness * 0.15 + roles * 0.20 +
        experience * 0.10 + traitAffinity_ * 0.20));
    chemistry_ = std::clamp(overall, 0, 100);
    bonus_ = std::round((0.94 + chemistry_ * 0.0012) * 100.0) / 100.0;
    breakdown_ = Breakdown{leadership, morale, fitness, roles, experience, chemistry_};
    return chemistry_;
}

int TeamChemistry::chemistry() const {
    return chemistry_;
}

TeamChemistry::Breakdown TeamChemistry::breakdown() const {
    return breakdown_;
}

double TeamChemistry::bonus() const {
    return bonus_;
}

std::vector<std::string> TeamChemistry::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Química do elenco " + squadName_ + ": " + std::to_string(chemistry_) + "/100");
    lines.push_back("Formação adotada: " + formation_);
    lines.push_back("Liderança: " + std::to_string(breakdown_.leadership) + "/100");
    lines.push_back("Moral média: " + std::to_string(breakdown_.morale) + "/100");
    lines.push_back("Condicionamento médio: " + std::to_string(breakdown_.fitness) + "/100");
    lines.push_back("Compatibilidade de posições: " + std::to_string(breakdown_.roles) + "/100");
    lines.push_back("Coesão entre veteranos e jovens: " + std::to_string(breakdown_.experience) + "/100");
    lines.push_back("Afinidade de traits entre titulares e reservas: " +
                    std::to_string(traitAffinity_) + "/100");
    lines.push_back("Bônus de força: " + std::to_string(static_cast<int>(std::lround(bonus_ * 100.0))) + "%");
    return lines;
}

std::string TeamChemistry::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader << '\n';
    output << "M\t" << seed_ << '\t' << escapeField(squadName_) << '\n';
    output << "F\t" << escapeField(formation_) << '\n';
    output << "C\t" << captainId_ << '\n';
    output << "B\t" << chemistry_ << '\t' << std::setprecision(std::numeric_limits<double>::max_digits10)
           << bonus_ << '\t' << breakdown_.leadership << '\t' << breakdown_.morale << '\t'
           << breakdown_.fitness << '\t' << breakdown_.roles << '\t' << breakdown_.experience << '\t'
           << breakdown_.overall << '\t' << traitAffinity_ << '\n';
    output << "T\t" << traits_.size() << '\n';
    for (const auto& [playerId, playerTraits] : traits_) {
        output << "P\t" << playerId << '\t' << playerTraits.size();
        for (const std::string& trait : playerTraits) output << '\t' << escapeField(trait);
        output << '\n';
    }
    return output.str();
}

TeamChemistry TeamChemistry::deserialize(const std::string& serialized) {
    TeamChemistry result;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kSerializationHeader) return result;

    bool sawState = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "M" && fields.size() == 3) {
            std::string name;
            if (!parseUint32(fields[1], result.seed_) || !unescapeField(fields[2], name)) return {};
            result.squadName_ = name.empty() ? "Elenco" : name;
        } else if (fields[0] == "F" && fields.size() == 2) {
            std::string formation;
            if (!unescapeField(fields[1], formation)) return {};
            result.formation_ = formation;
        } else if (fields[0] == "C" && fields.size() == 2) {
            if (!parseUint16(fields[1], result.captainId_)) return {};
        } else if (fields[0] == "B" && fields.size() == 10) {
            if (!parseInt(fields[1], result.chemistry_) || !parseDouble(fields[2], result.bonus_) ||
                !parseInt(fields[3], result.breakdown_.leadership) ||
                !parseInt(fields[4], result.breakdown_.morale) ||
                !parseInt(fields[5], result.breakdown_.fitness) ||
                !parseInt(fields[6], result.breakdown_.roles) ||
                !parseInt(fields[7], result.breakdown_.experience) ||
                !parseInt(fields[8], result.breakdown_.overall) ||
                !parseInt(fields[9], result.traitAffinity_)) {
                return {};
            }
            sawState = true;
        } else if (fields[0] == "T" && fields.size() == 2) {
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0) return {};
        } else if (fields[0] == "P") {
            if (fields.size() < 3) return {};
            uint16_t playerId = 0;
            int count = 0;
            if (!parseUint16(fields[1], playerId) || !parseInt(fields[2], count) || count < 0 ||
                fields.size() != static_cast<std::size_t>(3 + count)) {
                return {};
            }
            for (int index = 0; index < count; ++index) {
                std::string trait;
                if (!unescapeField(fields[static_cast<std::size_t>(3 + index)], trait)) return {};
                const std::string canonical = canonicalTrait(trait);
                if (!canonical.empty()) result.traits_[playerId].insert(canonical);
            }
        } else {
            return {};
        }
    }
    if (!sawState) return {};
    result.rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(result.seed_) * 0xbf58476d1ce4e5b9ULL);
    if (result.rng_.state == 0) result.rng_.state = 1;
    result.rng_.next();
    return result;
}

} // namespace fcm
