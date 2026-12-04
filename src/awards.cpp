#include "awards.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {
namespace {

constexpr const char* kSerializationHeader = "FCM26_AWARDS_V1";

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        default: escaped += ch; break;
        }
    }
    return escaped;
}

std::string unescapeField(const std::string& value) {
    std::string unescaped;
    unescaped.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            unescaped += value[i];
            continue;
        }
        ++i;
        switch (value[i]) {
        case '\\': unescaped += '\\'; break;
        case 'p': unescaped += '|'; break;
        case 'n': unescaped += '\n'; break;
        case 'r': unescaped += '\r'; break;
        default:
            unescaped += '\\';
            unescaped += value[i];
            break;
        }
    }
    return unescaped;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            fields.push_back(current);
            current.clear();
            continue;
        }
        if (line[i] == '\\' && i + 1 < line.size()) {
            current += line[i++];
        }
        current += line[i];
    }
    fields.push_back(current);
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseDouble(const std::string& text, double& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

} // namespace

void AwardsSystem::newSeason() {
    players_.clear();
}

AwardsSystem::PlayerStats& AwardsSystem::player(uint16_t playerId,
                                                std::string playerName,
                                                uint16_t clubId,
                                                std::string clubName) {
    PlayerStats& stats = players_[playerId];
    stats.playerId = playerId;
    if (!playerName.empty()) {
        stats.playerName = std::move(playerName);
    }
    if (!clubName.empty()) {
        stats.clubName = std::move(clubName);
    }
    stats.clubId = clubId;
    return stats;
}

void AwardsSystem::registerGoals(uint16_t playerId,
                                 std::string playerName,
                                 uint16_t clubId,
                                 std::string clubName,
                                 int goals) {
    if (goals > 0) {
        player(playerId, std::move(playerName), clubId, std::move(clubName)).goals += goals;
    }
}

void AwardsSystem::registerAssists(uint16_t playerId,
                                   std::string playerName,
                                   uint16_t clubId,
                                   std::string clubName,
                                   int assists) {
    if (assists > 0) {
        player(playerId, std::move(playerName), clubId, std::move(clubName)).assists += assists;
    }
}

void AwardsSystem::registerAppearances(uint16_t playerId,
                                       std::string playerName,
                                       uint16_t clubId,
                                       std::string clubName,
                                       int apps) {
    if (apps > 0) {
        player(playerId, std::move(playerName), clubId, std::move(clubName)).appearances += apps;
    }
}

void AwardsSystem::registerPlayerRating(uint16_t playerId,
                                        std::string playerName,
                                        uint16_t clubId,
                                        std::string clubName,
                                        double averageRating) {
    if (!std::isfinite(averageRating)) {
        return;
    }
    PlayerStats& stats = player(playerId, std::move(playerName), clubId, std::move(clubName));
    stats.ratingTotal += averageRating;
    ++stats.ratingSamples;
}

void AwardsSystem::registerPlayerAge(uint16_t playerId, int age) {
    if (age >= 0) {
        players_[playerId].age = age;
    }
}

std::vector<PlayerAward> AwardsSystem::compute(int seasonNumber) const {
    std::vector<PlayerAward> awards;
    if (seasonNumber <= 0 || players_.empty()) {
        return awards;
    }

    const PlayerStats* bestRated = nullptr;
    double bestRating = 0.0;
    const PlayerStats* bestScorer = nullptr;
    int bestGoals = 0;
    const PlayerStats* bestAssister = nullptr;
    int bestAssists = 0;
    const PlayerStats* mostUsed = nullptr;
    int mostAppearances = 0;
    const PlayerStats* bestYouth = nullptr;
    double bestYouthRating = 0.0;
    const auto betterPlayer = [](const PlayerStats& candidate, const PlayerStats& incumbent,
                                  double candidateValue, double incumbentValue) {
        if (candidateValue != incumbentValue) {
            return candidateValue > incumbentValue;
        }
        return candidate.playerId < incumbent.playerId;
    };

    for (const auto& [playerId, stats] : players_) {
        (void)playerId;
        const double rating = stats.ratingSamples > 0
                                  ? stats.ratingTotal / static_cast<double>(stats.ratingSamples)
                                  : 0.0;

        if (stats.appearances >= kMinimumAppearancesForAwards && rating > 0.0 &&
            (!bestRated || betterPlayer(stats, *bestRated, rating, bestRating))) {
            bestRated = &stats;
            bestRating = rating;
        }
        if (stats.goals > 0 &&
            (!bestScorer || betterPlayer(stats, *bestScorer, stats.goals, bestGoals))) {
            bestScorer = &stats;
            bestGoals = stats.goals;
        }
        if (stats.assists > 0 &&
            (!bestAssister || betterPlayer(stats, *bestAssister, stats.assists, bestAssists))) {
            bestAssister = &stats;
            bestAssists = stats.assists;
        }
        if (stats.appearances > 0 &&
            (!mostUsed || betterPlayer(stats, *mostUsed, stats.appearances, mostAppearances))) {
            mostUsed = &stats;
            mostAppearances = stats.appearances;
        }
        if (stats.age >= 0 && stats.age <= 21 &&
            stats.appearances >= kMinimumAppearancesForAwards && rating > 0.0 &&
            (!bestYouth || betterPlayer(stats, *bestYouth, rating, bestYouthRating))) {
            bestYouth = &stats;
            bestYouthRating = rating;
        }
    }

    if (bestRated) {
        awards.push_back({"Player of the Year", bestRated->playerId, bestRated->playerName,
                          bestRated->clubName, static_cast<int>(std::lround(bestRating * 100.0))});
    }
    if (bestScorer) {
        awards.push_back({"Top Scorer", bestScorer->playerId, bestScorer->playerName,
                          bestScorer->clubName, bestGoals});
    }
    if (bestAssister) {
        awards.push_back({"Best Assist Provider", bestAssister->playerId,
                          bestAssister->playerName, bestAssister->clubName, bestAssists});
    }
    if (mostUsed) {
        awards.push_back({"Most Appearances", mostUsed->playerId, mostUsed->playerName,
                          mostUsed->clubName, mostAppearances});
    }
    if (bestYouth) {
        awards.push_back({"Youth Player of the Year", bestYouth->playerId,
                          bestYouth->playerName, bestYouth->clubName,
                          static_cast<int>(std::lround(bestYouthRating * 100.0))});
    }
    return awards;
}

std::vector<PlayerAward> AwardsSystem::compute(
    int seasonNumber,
    const std::vector<ManagerAwardInfo>& managers) const {
    std::vector<PlayerAward> awards = compute(seasonNumber);
    const ManagerAwardInfo* bestManager = nullptr;
    for (const ManagerAwardInfo& manager : managers) {
        if (manager.leaguePosition <= 0 || manager.managerName.empty()) {
            continue;
        }
        if (!bestManager || manager.leaguePosition < bestManager->leaguePosition ||
            (manager.leaguePosition == bestManager->leaguePosition &&
             (manager.skill > bestManager->skill ||
              (manager.skill == bestManager->skill && manager.clubId < bestManager->clubId)))) {
            bestManager = &manager;
        }
    }
    if (bestManager) {
        awards.push_back({"Best Manager", bestManager->clubId, bestManager->managerName,
                          bestManager->clubName, bestManager->skill});
    }
    return awards;
}

std::vector<std::string> AwardsSystem::summary() const {
    return summary(compute(1));
}

std::vector<std::string> AwardsSystem::summary(const std::vector<PlayerAward>& awards) const {
    std::vector<std::string> lines;
    lines.reserve(awards.size());
    for (const PlayerAward& award : awards) {
        std::string club = award.clubName;
        if (!club.empty() && club.front() != '(' && club.back() != ')') {
            club = "(" + club + ")";
        }
        lines.push_back(award.title + ": " + award.playerName + " " + club);
    }
    return lines;
}

std::string AwardsSystem::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader << '\n';

    std::vector<uint16_t> ids;
    ids.reserve(players_.size());
    for (const auto& [playerId, stats] : players_) {
        (void)stats;
        ids.push_back(playerId);
    }
    std::sort(ids.begin(), ids.end());

    for (const uint16_t playerId : ids) {
        const PlayerStats& stats = players_.at(playerId);
        output << playerId << '|' << stats.clubId << '|' << stats.age << '|' << stats.goals << '|'
               << stats.assists << '|' << stats.appearances << '|' << stats.ratingTotal << '|'
               << stats.ratingSamples << '|' << escapeField(stats.playerName) << '|'
               << escapeField(stats.clubName) << '\n';
    }
    return output.str();
}

AwardsSystem AwardsSystem::deserialize(const std::string& serialized) {
    AwardsSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line)) {
        return system;
    }
    if (line != kSerializationHeader) {
        return system;
    }

    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        const std::vector<std::string> fields = splitFields(line);
        if (fields.size() != 10) {
            continue;
        }
        uint16_t playerId{};
        uint16_t clubId{};
        int age{};
        int goals{};
        int assists{};
        int appearances{};
        double ratingTotal{};
        int ratingSamples{};
        if (!parseUint16(fields[0], playerId) || !parseUint16(fields[1], clubId) ||
            !parseInt(fields[2], age) || !parseInt(fields[3], goals) ||
            !parseInt(fields[4], assists) || !parseInt(fields[5], appearances) ||
            !parseDouble(fields[6], ratingTotal) || !parseInt(fields[7], ratingSamples)) {
            continue;
        }

        PlayerStats stats;
        stats.playerId = playerId;
        stats.clubId = clubId;
        stats.age = age;
        stats.goals = goals;
        stats.assists = assists;
        stats.appearances = appearances;
        stats.ratingTotal = ratingTotal;
        stats.ratingSamples = ratingSamples;
        stats.playerName = unescapeField(fields[8]);
        stats.clubName = unescapeField(fields[9]);
        system.players_[playerId] = std::move(stats);
    }
    return system;
}

} // namespace fcm
