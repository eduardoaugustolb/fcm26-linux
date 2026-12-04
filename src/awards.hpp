#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

struct PlayerAward {
    std::string title;
    uint16_t playerId{};
    std::string playerName;
    std::string clubName;
    int value{};
};

// Informations needed to select the Best Manager award. leaguePosition is
// one-based; the club with the best position wins, with skill and club id
// used only as deterministic tie-breakers.
struct ManagerAwardInfo {
    uint16_t clubId{};
    std::string clubName;
    std::string managerName;
    int skill{};
    int leaguePosition{};
};

class AwardsSystem {
public:
    static constexpr int kMinimumAppearancesForAwards = 10;

    void newSeason();
    void registerGoals(uint16_t playerId, std::string playerName, uint16_t clubId,
                       std::string clubName, int goals);
    void registerAssists(uint16_t playerId, std::string playerName, uint16_t clubId,
                         std::string clubName, int assists);
    void registerAppearances(uint16_t playerId, std::string playerName, uint16_t clubId,
                             std::string clubName, int apps);
    void registerPlayerRating(uint16_t playerId, std::string playerName, uint16_t clubId,
                              std::string clubName, double averageRating);
    void registerPlayerAge(uint16_t playerId, int age);

    std::vector<PlayerAward> compute(int seasonNumber) const;
    std::vector<PlayerAward> compute(int seasonNumber,
                                     const std::vector<ManagerAwardInfo>& managers) const;

    std::vector<std::string> summary() const;
    std::vector<std::string> summary(const std::vector<PlayerAward>& awards) const;

    std::string serialize() const;
    static AwardsSystem deserialize(const std::string&);

private:
    struct PlayerStats {
        uint16_t playerId{};
        uint16_t clubId{};
        std::string playerName;
        std::string clubName;
        int goals{};
        int assists{};
        int appearances{};
        double ratingTotal{};
        int ratingSamples{};
        int age{-1};
    };

    std::unordered_map<uint16_t, PlayerStats> players_;

    PlayerStats& player(uint16_t playerId, std::string playerName, uint16_t clubId,
                         std::string clubName);
};

} // namespace fcm
