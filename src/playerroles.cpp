#include "playerroles.hpp"

#include "game.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <sstream>
#include <utility>

namespace fcm {
namespace {

constexpr const char* kCaptain = "Captain";
constexpr const char* kViceCaptain = "Vice Captain";
constexpr const char* kPenaltyTaker = "Penalty Taker";
constexpr const char* kFreeKickTaker = "Free Kick Taker";
constexpr const char* kCornerTaker = "Corner Taker";
constexpr const char* kLeftBack = "Left Back";
constexpr const char* kRightBack = "Right Back";
constexpr const char* kCentreBack = "Centre Back";
constexpr const char* kSerializationHeader = "FCM26_PLAYER_ROLES_V1";

bool isGoalkeeper(const Player& player) {
    return player.position == Position::Goalkeeper ||
           player.finePosition == PlayerPosition::Goalkeeper;
}

bool isDefender(const Player& player) {
    return player.position == Position::Defender;
}

bool isForwardPlayer(const Player& player) {
    switch (player.finePosition) {
    case PlayerPosition::RightWinger:
    case PlayerPosition::OffensiveMid:
    case PlayerPosition::AttackingMid:
    case PlayerPosition::CenterForward:
    case PlayerPosition::Striker:
        return true;
    default:
        return player.position == Position::Forward;
    }
}

bool isAttackingMidfielder(const Player& player) {
    switch (player.finePosition) {
    case PlayerPosition::OpenMid:
    case PlayerPosition::OffensiveMid:
    case PlayerPosition::AttackingMid:
    case PlayerPosition::RightWinger:
        return true;
    default:
        return false;
    }
}

bool isMidfielder(const Player& player) {
    return player.position == Position::Midfielder;
}

bool isSetPieceCandidate(const Player& player) {
    return !isGoalkeeper(player) && !isDefender(player);
}

bool isPenaltyCandidate(const Player& player) {
    return isSetPieceCandidate(player) &&
           (isForwardPlayer(player) || isAttackingMidfielder(player));
}

bool isFreeKickCandidate(const Player& player) {
    return isSetPieceCandidate(player) &&
           (isMidfielder(player) || isAttackingMidfielder(player) ||
            isForwardPlayer(player));
}

bool isCornerCandidate(const Player& player) {
    return isFreeKickCandidate(player);
}

int leadershipPriority(const Player& player) {
    if (player.position == Position::Midfielder) return 3;
    if (player.position == Position::Defender) return 2;
    if (player.position == Position::Forward) return 1;
    return 0;
}

bool betterCaptain(const Player& candidate, const Player& current) {
    if (candidate.rating != current.rating) return candidate.rating > current.rating;
    if (candidate.age != current.age) return candidate.age > current.age;
    const int candidateLeadership = leadershipPriority(candidate);
    const int currentLeadership = leadershipPriority(current);
    if (candidateLeadership != currentLeadership) {
        return candidateLeadership > currentLeadership;
    }
    return candidate.id < current.id;
}

bool betterSpecialist(const Player& candidate, const Player& current) {
    if (candidate.rating != current.rating) return candidate.rating > current.rating;
    if (candidate.form != current.form) return candidate.form > current.form;
    if (candidate.age != current.age) return candidate.age > current.age;
    return candidate.id < current.id;
}

const Player* bestCaptain(const std::vector<const Player*>& players) {
    const Player* best = nullptr;
    for (const Player* player : players) {
        if (!player || isGoalkeeper(*player)) continue;
        if (!best || betterCaptain(*player, *best)) best = player;
    }
    return best;
}

const Player* bestByRating(const std::vector<const Player*>& players,
                           bool (*eligible)(const Player&)) {
    const Player* best = nullptr;
    for (const Player* player : players) {
        if (!player || !eligible(*player)) continue;
        if (!best || betterSpecialist(*player, *best)) best = player;
    }
    return best;
}

std::vector<const Player*> selectEleven(const std::vector<Player>& squad,
                                        const Formation& formation) {
    std::vector<const Player*> selected;
    std::vector<const Player*> unused;
    unused.reserve(squad.size());
    for (const Player& player : squad) unused.push_back(&player);

    for (Position slot : formation.slots) {
        auto best = unused.end();
        for (auto it = unused.begin(); it != unused.end(); ++it) {
            if ((*it)->position != slot) continue;
            if (best == unused.end() || betterSpecialist(**it, **best)) best = it;
        }
        if (best == unused.end()) continue;
        selected.push_back(*best);
        unused.erase(best);
    }
    return selected;
}

const Player* bestSide(const std::vector<const Player*>& players,
                        PlayerPosition finePosition) {
    const Player* best = nullptr;
    for (const Player* player : players) {
        if (!player || player->finePosition != finePosition || !isDefender(*player) ||
            isGoalkeeper(*player)) {
            continue;
        }
        if (!best || betterSpecialist(*player, *best)) best = player;
    }
    return best;
}

void appendRole(std::vector<PlayerRole>& roles, const Player& player, const char* role) {
    roles.push_back(PlayerRole{player.id, player.name, role});
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char character : value) {
        switch (character) {
        case '%': escaped += "%25"; break;
        case ' ': escaped += "%20"; break;
        case '|': escaped += "%7C"; break;
        case ';': escaped += "%3B"; break;
        case '\t': escaped += "%09"; break;
        case '\n': escaped += "%0A"; break;
        case '\r': escaped += "%0D"; break;
        default: escaped += character; break;
        }
    }
    return escaped;
}

bool decodeHexByte(char high, char low, char& result) {
    auto digit = [](char character) -> int {
        if (character >= '0' && character <= '9') return character - '0';
        if (character >= 'A' && character <= 'F') return character - 'A' + 10;
        if (character >= 'a' && character <= 'f') return character - 'a' + 10;
        return -1;
    };
    const int highValue = digit(high);
    const int lowValue = digit(low);
    if (highValue < 0 || lowValue < 0) return false;
    result = static_cast<char>((highValue << 4) | lowValue);
    return true;
}

std::string unescapeField(const std::string& value) {
    std::string decoded;
    decoded.reserve(value.size());
    for (std::size_t index = 0; index < value.size();) {
        if (value[index] == '%' && index + 2 < value.size()) {
            char byte = '\0';
            if (decodeHexByte(value[index + 1], value[index + 2], byte)) {
                decoded += byte;
                index += 3;
                continue;
            }
        }
        decoded += value[index++];
    }
    return decoded;
}

uint16_t parsePlayerId(const std::string& value) {
    unsigned long parsed = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
        parsed > 65535UL) {
        return 0;
    }
    return static_cast<uint16_t>(parsed);
}

} // namespace

void PlayerRoles::assign(const std::vector<Player>& squad, const Formation& formation) {
    roles_.clear();

    std::vector<const Player*> eleven = selectEleven(squad, formation);
    if (eleven.empty()) {
        eleven.reserve(squad.size());
        for (const Player& player : squad) eleven.push_back(&player);
    }

    std::vector<const Player*> squadPlayers;
    squadPlayers.reserve(squad.size());
    for (const Player& player : squad) squadPlayers.push_back(&player);

    const Player* teamCaptain = bestCaptain(eleven);
    if (!teamCaptain) teamCaptain = bestCaptain(squadPlayers);
    if (teamCaptain) appendRole(roles_, *teamCaptain, kCaptain);

    std::vector<const Player*> viceCandidates;
    for (const Player* player : eleven) {
        if (player && !isGoalkeeper(*player) && (!teamCaptain || player->id != teamCaptain->id)) {
            viceCandidates.push_back(player);
        }
    }
    const Player* vice = bestCaptain(viceCandidates);
    if (!vice) {
        for (const Player* player : squadPlayers) {
            if (player && !isGoalkeeper(*player) && (!teamCaptain || player->id != teamCaptain->id)) {
                viceCandidates.push_back(player);
            }
        }
        vice = bestCaptain(viceCandidates);
    }
    if (vice) appendRole(roles_, *vice, kViceCaptain);

    const Player* penalty = bestByRating(eleven, isPenaltyCandidate);
    if (!penalty) penalty = bestByRating(squadPlayers, isPenaltyCandidate);
    if (penalty) appendRole(roles_, *penalty, kPenaltyTaker);

    const Player* freeKick = bestByRating(eleven, isFreeKickCandidate);
    if (!freeKick) freeKick = bestByRating(squadPlayers, isFreeKickCandidate);
    if (freeKick) appendRole(roles_, *freeKick, kFreeKickTaker);

    const Player* corner = bestByRating(eleven, isCornerCandidate);
    if (!corner) corner = bestByRating(squadPlayers, isCornerCandidate);
    if (corner) appendRole(roles_, *corner, kCornerTaker);

    const int defenderSlots = static_cast<int>(
        std::count(formation.slots.begin(), formation.slots.end(), Position::Defender));
    if (defenderSlots >= 2) {
        const Player* leftBack = bestSide(eleven, PlayerPosition::LeftBack);
        if (!leftBack) leftBack = bestSide(squadPlayers, PlayerPosition::LeftBack);
        if (leftBack) appendRole(roles_, *leftBack, kLeftBack);

        const Player* rightBack = bestSide(eleven, PlayerPosition::RightBack);
        if (!rightBack) rightBack = bestSide(squadPlayers, PlayerPosition::RightBack);
        if (rightBack) appendRole(roles_, *rightBack, kRightBack);
    }

    if (defenderSlots >= 3) {
        const Player* centreBack = bestSide(eleven, PlayerPosition::CenterBack);
        if (!centreBack) centreBack = bestSide(squadPlayers, PlayerPosition::CenterBack);
        if (centreBack) appendRole(roles_, *centreBack, kCentreBack);
    }
}

std::vector<PlayerRole> PlayerRoles::roles() const {
    return roles_;
}

const PlayerRole* PlayerRoles::roleFor(uint16_t playerId) const {
    const auto role = std::find_if(roles_.begin(), roles_.end(),
                                   [playerId](const PlayerRole& item) {
                                       return item.playerId == playerId;
                                   });
    return role == roles_.end() ? nullptr : &*role;
}

uint16_t PlayerRoles::captain() const {
    for (const PlayerRole& role : roles_) {
        if (role.role == kCaptain) return role.playerId;
    }
    return 0;
}

uint16_t PlayerRoles::viceCaptain() const {
    for (const PlayerRole& role : roles_) {
        if (role.role == kViceCaptain) return role.playerId;
    }
    return 0;
}

uint16_t PlayerRoles::penaltyTaker() const {
    for (const PlayerRole& role : roles_) {
        if (role.role == kPenaltyTaker) return role.playerId;
    }
    return 0;
}

std::vector<std::string> PlayerRoles::summary() const {
    std::vector<std::string> lines;
    lines.reserve(roles_.size());
    for (const PlayerRole& role : roles_) {
        lines.push_back(role.playerName + " \xE2\x80\x94 " + role.role);
    }
    return lines;
}

std::string PlayerRoles::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader;
    for (const PlayerRole& role : roles_) {
        output << ';' << role.playerId << '|' << escapeField(role.role) << '|'
               << escapeField(role.playerName);
    }
    return output.str();
}

PlayerRoles PlayerRoles::deserialize(const std::string& serialized) {
    PlayerRoles result;
    const std::size_t headerLength = std::string(kSerializationHeader).size();
    if (serialized.compare(0, headerLength, kSerializationHeader) != 0) return result;

    std::size_t cursor = headerLength;
    while (cursor < serialized.size()) {
        if (serialized[cursor] != ';') return result;
        ++cursor;
        const std::size_t recordEnd = serialized.find(';', cursor);
        const std::size_t length = (recordEnd == std::string::npos
                                        ? serialized.size()
                                        : recordEnd) - cursor;
        const std::string record = serialized.substr(cursor, length);
        cursor += length;
        if (recordEnd == std::string::npos) cursor = serialized.size();

        const std::size_t firstSeparator = record.find('|');
        if (firstSeparator == std::string::npos) continue;
        const std::size_t secondSeparator = record.find('|', firstSeparator + 1);
        if (secondSeparator == std::string::npos) continue;

        const uint16_t playerId = parsePlayerId(record.substr(0, firstSeparator));
        if (playerId == 0) continue;
        PlayerRole role;
        role.playerId = playerId;
        role.role = unescapeField(record.substr(firstSeparator + 1,
                                                secondSeparator - firstSeparator - 1));
        role.playerName = unescapeField(record.substr(secondSeparator + 1));
        if (role.role.empty()) continue;
        result.roles_.push_back(std::move(role));
    }
    return result;
}

} // namespace fcm
