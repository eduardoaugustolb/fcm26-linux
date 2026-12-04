#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "data.hpp"
#include "training.hpp"

namespace fcm {

struct Player;
struct Club;

struct YouthPlayer {
    uint16_t id{};
    std::string name;
    int age{};
    int rating{};
    int potential{};
    Position position{Position::Midfielder};
    PlayerPosition finePosition{PlayerPosition::CentralMid};
    int yearOfBirth{};
    bool promoted{};
};

struct Academy {
    uint16_t clubId{};
    std::string clubName;
    int quality{};
    int reputation{};
    std::vector<YouthPlayer> players;
};

class YouthSystem {
public:
    YouthSystem() = default;

    void initialize(const std::vector<Club>& clubs, uint32_t seed);

    void newSeason();

    std::vector<YouthPlayer> promotionsReady() const;

    bool promote(uint16_t youthPlayerId, const Player& templatePlayer);
    Player materialize(const YouthPlayer& youthPlayer) const;
    std::optional<Player> promotedPlayer(uint16_t youthPlayerId) const;

    const std::vector<Academy>& academies() const { return academies_; }
    const Academy* academyFor(uint16_t clubId) const;
    std::vector<YouthPlayer> playersOf(uint16_t clubId) const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static YouthSystem deserialize(const std::string& data);

private:
    struct Rng {
        uint32_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct PromotionRecord {
        uint16_t youthId{};
        uint16_t clubId{};
        int contractYear{};
    };

    std::vector<Academy> academies_;
    std::vector<YouthPlayer> graduated_;
    std::vector<PromotionRecord> promotedRecords_;
    std::vector<std::pair<uint16_t, uint16_t>> clubOwners_;
    uint32_t seed_{0};
    uint16_t nextYouthId_{1};
    uint32_t seasonCounter_{0};
    Rng seasonRng_{};

    void generateAcademy(Academy& academy, uint32_t seed);
    uint16_t clubOf(uint16_t youthId) const;
    const YouthPlayer* findGraduated(uint16_t youthId) const;
};

} // namespace fcm
