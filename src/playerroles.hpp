#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "training.hpp"

namespace fcm {

struct Player;

struct PlayerRole {
    uint16_t playerId{};
    std::string playerName;
    std::string role;
};

class PlayerRoles {
public:
    void assign(const std::vector<Player>& squad, const Formation& formation);

    std::vector<PlayerRole> roles() const;
    const PlayerRole* roleFor(uint16_t playerId) const;

    uint16_t captain() const;
    uint16_t viceCaptain() const;
    uint16_t penaltyTaker() const;

    std::vector<std::string> summary() const;
    std::string serialize() const;
    static PlayerRoles deserialize(const std::string& serialized);

private:
    std::vector<PlayerRole> roles_;
};

} // namespace fcm
