#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "market.hpp"

namespace fcm {

struct ScoutAssignment {
    uint16_t scoutId{};
    std::string scoutName;
    std::string scope;
    std::string note;
};

struct ScoutReport {
    uint16_t playerId{};
    std::string playerName;
    std::string clubName;
    int rating{};
    int age{};
    std::string position{};
    int knowledge{};
    std::vector<std::string> notes;
};

class ScoutingSystem {
public:
    void initialize(const std::vector<MarketPlayer>& market, uint32_t seed);

    ScoutAssignment assignScout(uint16_t scoutId, const std::string& scope);
    void setScoutCount(int count);
    std::vector<ScoutReport> reports() const;
    void advanceWeek();
    int knowledgeOf(uint16_t playerId) const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static ScoutingSystem deserialize(const std::string& serialized);

private:
    struct Scout {
        uint16_t id{};
        std::string name;
        std::string scope;
        std::string note;
    };

    struct Observation {
        uint16_t playerId{};
        std::string playerName;
        std::string clubName;
        int rating{};
        int age{};
        std::string position{};
        int knowledge{};
        int weeksObserved{};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::vector<Scout> scouts_;
    std::vector<MarketPlayer> candidates_;
    std::vector<Observation> observations_;
    Rng rng_;
    uint32_t seed_{1};

    Scout* findScout(uint16_t scoutId);
    const Scout* findScout(uint16_t scoutId) const;
    Observation* findObservation(uint16_t playerId);
    const Observation* findObservation(uint16_t playerId) const;
    void createScouts(int count);
    void observe(uint16_t playerId);
    bool matchesScope(const MarketPlayer& player, const std::string& scope) const;
    std::vector<std::string> notesFor(const Observation& observation) const;
};

} // namespace fcm
