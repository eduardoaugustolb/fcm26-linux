#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "training.hpp"

namespace fcm {

class TeamChemistry {
public:
    struct Breakdown {
        int leadership{};
        int morale{};
        int fitness{};
        int roles{};
        int experience{};
        int overall{};
    };

    void initialize(const std::vector<TrainablePlayer>& squad, uint32_t seed);

    void setPlayerTraits(uint16_t playerId, const std::string& trait);
    void setCaptain(uint16_t playerId);
    void setFormation(const std::string& formation);
    void setSquadName(const std::string& squadName);

    int evaluate(const std::vector<TrainablePlayer>& squad);

    int chemistry() const;
    Breakdown breakdown() const;
    double bonus() const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static TeamChemistry deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::map<uint16_t, std::set<std::string>> traits_;
    std::string squadName_{"Elenco"};
    std::string formation_;
    uint32_t seed_{1};
    uint16_t captainId_{};
    int chemistry_{};
    double bonus_{1.0};
    int traitAffinity_{50};
    Breakdown breakdown_{};
    Rng rng_{};
};

} // namespace fcm
