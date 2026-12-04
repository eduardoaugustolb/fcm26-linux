#include "competition.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fcm {

namespace {

constexpr int kDivisionCount = 3;
constexpr int kDivisionSize = 20;

struct Rng {
    uint64_t state{1};

    uint32_t next() {
        state += 0x9e3779b97f4a7c15ULL;
        uint64_t value = state;
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        value ^= value >> 31;
        return static_cast<uint32_t>(value);
    }

    int range(int low, int high) {
        if (high <= low) return low;
        return low + static_cast<int>(next() % static_cast<uint64_t>(high - low + 1));
    }
};

uint64_t mixSeed(uint32_t seed, uint16_t firstClub, uint16_t secondClub) {
    uint64_t value = seed ^ (static_cast<uint64_t>(firstClub) << 32) ^ secondClub;
    value ^= value >> 30;
    value *= 0xbf58476d1ce4e5b9ULL;
    value ^= value >> 27;
    value *= 0x94d049bb133111ebULL;
    value ^= value >> 31;
    return value;
}

std::string escape(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        default: escaped.push_back(character); break;
        }
    }
    return escaped;
}

std::string unescape(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '\\' || index + 1 >= value.size()) {
            result.push_back(value[index]);
            continue;
        }
        ++index;
        switch (value[index]) {
        case '\\': result.push_back('\\'); break;
        case 'p': result.push_back('|'); break;
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        default:
            result.push_back('\\');
            result.push_back(value[index]);
            break;
        }
    }
    return result;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    for (const char character : line) {
        if (character == '|') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(character);
        }
    }
    fields.push_back(field);
    return fields;
}

bool parseInt(std::string_view text, int& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parseUint16(std::string_view text, uint16_t& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

void makeDefaultDivisions(std::vector<Division>& divisions) {
    divisions.clear();
    divisions.resize(kDivisionCount);
    divisions[0] = {0, "Divisão Elite", {}, 1};
    divisions[1] = {1, "Divisão Média", {}, 2};
    divisions[2] = {2, "Divisão Base", {}, 3};
}

} // namespace

void CompetitionStructure::setDivisions(std::vector<Division> divisions) {
    if (divisions.size() != kDivisionCount) return;
    divisions_ = std::move(divisions);
    champions_.clear();
    if (!divisions_.front().clubIds.empty()) champions_.push_back(divisions_.front().clubIds.front());
}

void CompetitionStructure::initialize(const std::vector<uint16_t>& clubs, uint32_t seed) {
    initialize(clubs, seed, {});
}

void CompetitionStructure::initialize(const std::vector<uint16_t>& clubs,
                                      uint32_t seed,
                                      const std::vector<int>& strengths) {
    makeDefaultDivisions(divisions_);
    playoffFixtures_.clear();
    champions_.clear();
    promoted_.clear();
    relegated_.clear();
    seed_ = seed;
    promotionAndRelegationApplied_ = false;

    std::vector<uint16_t> uniqueClubs;
    uniqueClubs.reserve(clubs.size());
    for (const uint16_t clubId : clubs) {
        if (std::find(uniqueClubs.begin(), uniqueClubs.end(), clubId) == uniqueClubs.end()) {
            uniqueClubs.push_back(clubId);
        }
    }

    std::vector<int> ranking;
    ranking.reserve(uniqueClubs.size());
    for (std::size_t index = 0; index < uniqueClubs.size(); ++index) {
        const int strength = index < strengths.size() ? strengths[index] : 0;
        ranking.push_back(strength);
    }

    std::vector<std::size_t> order(uniqueClubs.size());
    for (std::size_t index = 0; index < order.size(); ++index) order[index] = index;
    if (!strengths.empty()) {
        std::stable_sort(order.begin(), order.end(), [&](std::size_t left, std::size_t right) {
            if (ranking[left] != ranking[right]) return ranking[left] > ranking[right];
            return uniqueClubs[left] < uniqueClubs[right];
        });
    }

    if (uniqueClubs.size() >= static_cast<std::size_t>(kDivisionSize * kDivisionCount)) {
        for (int division = 0; division < kDivisionCount; ++division) {
            const std::size_t begin = static_cast<std::size_t>(division * kDivisionSize);
            for (std::size_t offset = 0; offset < static_cast<std::size_t>(kDivisionSize); ++offset) {
                divisions_[static_cast<std::size_t>(division)].clubIds.push_back(
                    uniqueClubs[order[begin + offset]]);
            }
        }
        if (!divisions_[0].clubIds.empty()) champions_.push_back(divisions_[0].clubIds.front());
        return;
    }

    const int total = static_cast<int>(uniqueClubs.size());
    const int baseSize = total / kDivisionCount;
    const int remainder = total % kDivisionCount;
    std::size_t position = 0;
    for (int division = 0; division < kDivisionCount; ++division) {
        const int size = baseSize + (division < remainder ? 1 : 0);
        for (int offset = 0; offset < size; ++offset) {
            divisions_[static_cast<std::size_t>(division)].clubIds.push_back(
                uniqueClubs[order[position++]]);
        }
    }
    if (!divisions_[0].clubIds.empty()) champions_.push_back(divisions_[0].clubIds.front());
}

int CompetitionStructure::divisionOf(uint16_t clubId) const {
    for (const Division& division : divisions_) {
        if (std::find(division.clubIds.begin(), division.clubIds.end(), clubId) !=
            division.clubIds.end()) {
            return division.index;
        }
    }
    return -1;
}

bool CompetitionStructure::playoffRound() {
    if (divisions_.size() != kDivisionCount) return false;
    if (divisions_[1].clubIds.size() < 2 || divisions_[2].clubIds.size() < 2) return false;

    promoted_.clear();
    relegated_.clear();
    promotionAndRelegationApplied_ = false;
    playoffFixtures_.clear();

    const uint16_t tierTwoClub = divisions_[1].clubIds.back();
    const uint16_t tierThreeClub = divisions_[2].clubIds.back();
    Rng rng{mixSeed(seed_, tierTwoClub, tierThreeClub)};

    int tierTwoGoals = 0;
    int tierThreeGoals = 0;
    int tierTwoAwayGoals = 0;
    int tierThreeAwayGoals = 0;

    for (int leg = 1; leg <= 2; ++leg) {
        const bool tierTwoHome = leg == 1;
        const int homeGoals = rng.range(0, 3);
        const int awayGoals = rng.range(0, 3);
        PlayoffFixture fixture;
        fixture.homeClub = tierTwoHome ? tierTwoClub : tierThreeClub;
        fixture.awayClub = tierTwoHome ? tierThreeClub : tierTwoClub;
        fixture.homeGoals = homeGoals;
        fixture.awayGoals = awayGoals;
        fixture.leg = leg;
        playoffFixtures_.push_back(fixture);

        if (tierTwoHome) {
            tierTwoGoals += homeGoals;
            tierThreeGoals += awayGoals;
            tierThreeAwayGoals += awayGoals;
        } else {
            tierThreeGoals += homeGoals;
            tierTwoGoals += awayGoals;
            tierTwoAwayGoals += awayGoals;
        }
    }

    uint16_t winner = 0;
    uint16_t loser = 0;
    if (tierTwoGoals != tierThreeGoals) {
        winner = tierTwoGoals > tierThreeGoals ? tierTwoClub : tierThreeClub;
        loser = winner == tierTwoClub ? tierThreeClub : tierTwoClub;
    } else if (tierTwoAwayGoals != tierThreeAwayGoals) {
        winner = tierTwoAwayGoals > tierThreeAwayGoals ? tierTwoClub : tierThreeClub;
        loser = winner == tierTwoClub ? tierThreeClub : tierTwoClub;
    } else if (rng.range(0, 1) == 0) {
        winner = tierTwoClub;
        loser = tierThreeClub;
    } else {
        winner = tierThreeClub;
        loser = tierTwoClub;
    }

    if (winner == tierThreeClub) {
        promoted_.push_back(winner);
        relegated_.push_back(loser);
    } else {
        promoted_.push_back(loser);
        relegated_.push_back(winner);
    }
    return true;
}

void CompetitionStructure::applyPromotionAndRelegation() {
    if (promotionAndRelegationApplied_) return;
    if (promoted_.size() != 1 || relegated_.size() != 1) return;
    if (divisions_.size() != kDivisionCount) return;

    const uint16_t promotedClub = promoted_.front();
    const uint16_t relegatedClub = relegated_.front();

    const auto promotedInTierThree = std::find(divisions_[2].clubIds.begin(),
                                                divisions_[2].clubIds.end(), promotedClub);
    const auto relegatedInTierTwo = std::find(divisions_[1].clubIds.begin(),
                                               divisions_[1].clubIds.end(), relegatedClub);
    if (promotedInTierThree == divisions_[2].clubIds.end() ||
        relegatedInTierTwo == divisions_[1].clubIds.end()) {
        return;
    }

    const auto promotedPosition = promotedInTierThree - divisions_[2].clubIds.begin();
    const auto relegatedPosition = relegatedInTierTwo - divisions_[1].clubIds.begin();
    divisions_[2].clubIds[promotedPosition] = relegatedClub;
    divisions_[1].clubIds[relegatedPosition] = promotedClub;
    promotionAndRelegationApplied_ = true;
}

std::vector<uint16_t> CompetitionStructure::champions() const {
    if (!champions_.empty()) return champions_;
    if (divisions_.empty() || divisions_.front().clubIds.empty()) return {};
    return {divisions_.front().clubIds.front()};
}

std::vector<uint16_t> CompetitionStructure::promoted() const {
    return promoted_;
}

std::vector<uint16_t> CompetitionStructure::relegated() const {
    return relegated_;
}

std::vector<std::string> CompetitionStructure::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Estrutura de competições: " + std::to_string(divisions_.size()) +
                    " divisão(ões)");
    for (const Division& division : divisions_) {
        lines.push_back(division.name + " (tier " + std::to_string(division.tier) + "): " +
                        std::to_string(division.clubIds.size()) + " clube(s)");
    }
    if (!playoffFixtures_.empty()) {
        lines.push_back("Playoff de acesso: " + std::to_string(playoffFixtures_.size()) +
                        " jogo(s), ida e volta");
    }
    if (!promoted_.empty()) {
        lines.push_back("Acesso: clube " + std::to_string(promoted_.front()) +
                        " promovido para a divisão 2");
    }
    if (!relegated_.empty()) {
        lines.push_back("Rebaixamento: clube " + std::to_string(relegated_.front()) +
                        " rebaixado para a divisão 3");
    }
    return lines;
}

std::string CompetitionStructure::serialize() const {
    std::ostringstream output;
    output << "FCM26_COMPETITION_V1\n";
    output << "SEED|" << seed_ << '\n';
    output << "APPLIED|" << (promotionAndRelegationApplied_ ? 1 : 0) << '\n';
    for (const Division& division : divisions_) {
        output << "DIV|" << division.index << '|' << escape(division.name) << '|'
               << division.tier << '\n';
        for (const uint16_t clubId : division.clubIds) {
            output << "CLUB|" << division.index << '|' << clubId << '\n';
        }
    }
    for (const PlayoffFixture& fixture : playoffFixtures_) {
        output << "MATCH|" << fixture.leg << '|' << fixture.homeClub << '|'
               << fixture.awayClub << '|' << fixture.homeGoals << '|' << fixture.awayGoals << '\n';
    }
    for (const uint16_t clubId : champions_) output << "CHAMP|" << clubId << '\n';
    for (const uint16_t clubId : promoted_) output << "PROMOTED|" << clubId << '\n';
    for (const uint16_t clubId : relegated_) output << "RELEGATED|" << clubId << '\n';
    return output.str();
}

CompetitionStructure CompetitionStructure::deserialize(const std::string& serialized) {
    CompetitionStructure competition;
    makeDefaultDivisions(competition.divisions_);
    std::istringstream input(serialized);
    std::string line;
    bool headerFound = false;

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "FCM26_COMPETITION_V1") {
            headerFound = true;
            continue;
        }
        if (!headerFound) continue;

        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;

        if (fields[0] == "SEED" && fields.size() >= 2) {
            int seed = 0;
            if (parseInt(fields[1], seed) && seed >= 0) competition.seed_ = static_cast<uint32_t>(seed);
        } else if (fields[0] == "APPLIED" && fields.size() >= 2) {
            competition.promotionAndRelegationApplied_ = fields[1] == "1";
        } else if (fields[0] == "DIV" && fields.size() >= 4) {
            int index = 0;
            int tier = 0;
            if (!parseInt(fields[1], index) || !parseInt(fields[3], tier)) continue;
            if (index < 0 || index >= static_cast<int>(competition.divisions_.size())) continue;
            Division& division = competition.divisions_[static_cast<std::size_t>(index)];
            division.index = index;
            division.name = unescape(fields[2]);
            division.tier = tier;
        } else if (fields[0] == "CLUB" && fields.size() >= 3) {
            int index = 0;
            uint16_t clubId = 0;
            if (!parseInt(fields[1], index) || !parseUint16(fields[2], clubId)) continue;
            if (index < 0 || index >= static_cast<int>(competition.divisions_.size())) continue;
            competition.divisions_[static_cast<std::size_t>(index)].clubIds.push_back(clubId);
        } else if (fields[0] == "MATCH" && fields.size() >= 6) {
            int leg = 0;
            uint16_t homeClub = 0;
            uint16_t awayClub = 0;
            int homeGoals = 0;
            int awayGoals = 0;
            if (!parseInt(fields[1], leg) || !parseUint16(fields[2], homeClub) ||
                !parseUint16(fields[3], awayClub) || !parseInt(fields[4], homeGoals) ||
                !parseInt(fields[5], awayGoals)) {
                continue;
            }
            competition.playoffFixtures_.push_back(
                {homeClub, awayClub, homeGoals, awayGoals, leg});
        } else if (fields[0] == "CHAMP" && fields.size() >= 2) {
            uint16_t clubId = 0;
            if (parseUint16(fields[1], clubId)) competition.champions_.push_back(clubId);
        } else if (fields[0] == "PROMOTED" && fields.size() >= 2) {
            uint16_t clubId = 0;
            if (parseUint16(fields[1], clubId)) competition.promoted_.push_back(clubId);
        } else if (fields[0] == "RELEGATED" && fields.size() >= 2) {
            uint16_t clubId = 0;
            if (parseUint16(fields[1], clubId)) competition.relegated_.push_back(clubId);
        }
    }
    return competition;
}

} // namespace fcm
