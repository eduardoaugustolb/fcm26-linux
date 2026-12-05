#include "lineup.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_LINEUP_V1";

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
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
        case 't': unescaped += '\t'; break;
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

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseUint64(const std::string& text, uint64_t& value) {
    unsigned long long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof()) return false;
    value = parsed;
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "0") {
        value = false;
        return true;
    }
    if (text == "1") {
        value = true;
        return true;
    }
    return false;
}

// Afinidade entre a posicao fina do jogador e o slot (0 = incompativel).
int slotAffinity(PlayerPosition fine, LineupSlot slot) {
    switch (slot) {
    case LineupSlot::GK:
        return fine == PlayerPosition::Goalkeeper ? 100 : 0;
    case LineupSlot::LB:
        if (fine == PlayerPosition::LeftBack) return 100;
        if (fine == PlayerPosition::CenterBack) return 70;
        if (fine == PlayerPosition::RightBack) return 45;
        return 0;
    case LineupSlot::CB:
    case LineupSlot::CB2:
        if (fine == PlayerPosition::CenterBack) return 100;
        if (fine == PlayerPosition::LeftBack) return 75;
        if (fine == PlayerPosition::RightBack) return 75;
        if (fine == PlayerPosition::DefensiveMid) return 30;
        return 0;
    case LineupSlot::RB:
        if (fine == PlayerPosition::RightBack) return 100;
        if (fine == PlayerPosition::CenterBack) return 70;
        if (fine == PlayerPosition::LeftBack) return 45;
        return 0;
    case LineupSlot::DM:
        if (fine == PlayerPosition::DefensiveMid) return 100;
        if (fine == PlayerPosition::CentralMid) return 75;
        if (fine == PlayerPosition::OpenMid) return 50;
        if (fine == PlayerPosition::OffensiveMid) return 35;
        if (fine == PlayerPosition::AttackingMid) return 30;
        if (fine == PlayerPosition::CenterBack) return 30;
        return 0;
    case LineupSlot::CM:
        if (fine == PlayerPosition::CentralMid) return 100;
        if (fine == PlayerPosition::OpenMid) return 80;
        if (fine == PlayerPosition::DefensiveMid) return 70;
        if (fine == PlayerPosition::OffensiveMid) return 65;
        if (fine == PlayerPosition::AttackingMid) return 60;
        if (fine == PlayerPosition::RightWinger) return 35;
        if (fine == PlayerPosition::Striker) return 30;
        return 0;
    case LineupSlot::AM:
        if (fine == PlayerPosition::OffensiveMid) return 100;
        if (fine == PlayerPosition::AttackingMid) return 90;
        if (fine == PlayerPosition::OpenMid) return 75;
        if (fine == PlayerPosition::CentralMid) return 65;
        if (fine == PlayerPosition::RightWinger) return 50;
        if (fine == PlayerPosition::Striker) return 40;
        return 0;
    case LineupSlot::LW:
        if (fine == PlayerPosition::Striker) return 65;
        if (fine == PlayerPosition::CenterForward) return 60;
        if (fine == PlayerPosition::RightWinger) return 55;
        if (fine == PlayerPosition::OffensiveMid) return 45;
        if (fine == PlayerPosition::AttackingMid) return 45;
        if (fine == PlayerPosition::OpenMid) return 40;
        if (fine == PlayerPosition::LeftBack) return 30;
        return 0;
    case LineupSlot::RW:
        if (fine == PlayerPosition::RightWinger) return 100;
        if (fine == PlayerPosition::Striker) return 70;
        if (fine == PlayerPosition::CenterForward) return 65;
        if (fine == PlayerPosition::OffensiveMid) return 50;
        if (fine == PlayerPosition::AttackingMid) return 45;
        return 0;
    case LineupSlot::ST:
        if (fine == PlayerPosition::Striker) return 100;
        if (fine == PlayerPosition::CenterForward) return 95;
        if (fine == PlayerPosition::OffensiveMid) return 60;
        if (fine == PlayerPosition::AttackingMid) return 55;
        if (fine == PlayerPosition::RightWinger) return 45;
        return 0;
    case LineupSlot::Count:
        break;
    }
    return 0;
}

// Grupo de linhas usado para calcular chemically entre slots vizinhos.
int slotGroup(LineupSlot slot) {
    switch (slot) {
    case LineupSlot::GK: return 0;
    case LineupSlot::LB:
    case LineupSlot::CB:
    case LineupSlot::CB2:
    case LineupSlot::RB: return 1;
    case LineupSlot::DM: return 2;
    case LineupSlot::CM: return 3;
    case LineupSlot::AM: return 4;
    case LineupSlot::LW:
    case LineupSlot::RW: return 5;
    case LineupSlot::ST: return 6;
    case LineupSlot::Count: break;
    }
    return -1;
}

int positionAffinity(const LineupPlayer& player, LineupSlot slot) {
    int affinity = slotAffinity(player.finePosition, slot);
    // Posicao geral incoerente com a posicao fina reduz a afinidade.
    if (affinity > 0) {
        if (slot == LineupSlot::GK && player.position != Position::Goalkeeper) affinity -= 40;
        if (player.position == Position::Goalkeeper && slot != LineupSlot::GK) affinity -= 40;
        if (player.position == Position::Defender && slotGroup(slot) >= 4) affinity -= 25;
        if (player.position == Position::Forward && slotGroup(slot) >= 1 && slotGroup(slot) <= 3) {
            affinity -= 15;
        }
    }
    return std::max(0, affinity);
}

} // namespace

const char* lineupSlotName(LineupSlot slot) noexcept {
    switch (slot) {
    case LineupSlot::GK: return "GK";
    case LineupSlot::LB: return "LB";
    case LineupSlot::CB: return "CB";
    case LineupSlot::CB2: return "CB2";
    case LineupSlot::RB: return "RB";
    case LineupSlot::DM: return "DM";
    case LineupSlot::CM: return "CM";
    case LineupSlot::AM: return "AM";
    case LineupSlot::LW: return "LW";
    case LineupSlot::RW: return "RW";
    case LineupSlot::ST: return "ST";
    case LineupSlot::Count: break;
    }
    return "?";
}

bool isGoalkeeperSlot(LineupSlot slot) noexcept {
    return slot == LineupSlot::GK;
}

LineupFormation LineupFormation::formation433() {
    LineupFormation formation;
    formation.name = "4-3-3";
    formation.slots = {LineupSlot::GK, LineupSlot::LB, LineupSlot::CB, LineupSlot::CB2,
                       LineupSlot::RB, LineupSlot::DM, LineupSlot::CM, LineupSlot::AM,
                       LineupSlot::LW, LineupSlot::RW, LineupSlot::ST};
    return formation;
}

LineupFormation LineupFormation::formation4231() {
    LineupFormation formation;
    formation.name = "4-2-3-1";
    formation.slots = {LineupSlot::GK, LineupSlot::LB, LineupSlot::CB, LineupSlot::CB2,
                       LineupSlot::RB, LineupSlot::DM, LineupSlot::CM, LineupSlot::AM,
                       LineupSlot::LW, LineupSlot::RW, LineupSlot::ST};
    return formation;
}

LineupFormation LineupFormation::formation442() {
    LineupFormation formation;
    formation.name = "4-4-2";
    formation.slots = {LineupSlot::GK, LineupSlot::LB, LineupSlot::CB, LineupSlot::CB2,
                       LineupSlot::RB, LineupSlot::DM, LineupSlot::CM, LineupSlot::AM,
                       LineupSlot::LW, LineupSlot::RW, LineupSlot::ST};
    return formation;
}

uint32_t LineupSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int LineupSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

const LineupPlayer* LineupSystem::findPlayer(uint16_t playerId) const {
    for (const LineupPlayer& player : players_) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

LineupPlayer* LineupSystem::findPlayer(uint16_t playerId) {
    for (LineupPlayer& player : players_) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

bool LineupSystem::knownPlayer(uint16_t playerId) const {
    return findPlayer(playerId) != nullptr;
}

int LineupSystem::slotIndex(LineupSlot slot) const noexcept {
    const int index = static_cast<int>(slot);
    if (index < 0 || index >= static_cast<int>(kLineupSlotCount)) return -1;
    return index;
}

bool LineupSystem::positionCompatible(const LineupPlayer& player, LineupSlot slot) const {
    return positionAffinity(player, slot) > 0;
}

void LineupSystem::removeFromXI(uint16_t playerId) {
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (xi_[i] == playerId) {
            xi_[i] = 0;
            locked_[i] = false;
        }
    }
    if (captain_ == playerId) captain_ = 0;
    if (viceCaptain_ == playerId) viceCaptain_ = 0;
}

bool LineupSystem::removeFromBenchInternal(uint16_t playerId) {
    const auto it = std::find(bench_.begin(), bench_.end(), playerId);
    if (it == bench_.end()) return false;
    bench_.erase(it);
    return true;
}

bool LineupSystem::addToBench(uint16_t playerId) {
    if (playerId == 0) return false;
    if (std::find(bench_.begin(), bench_.end(), playerId) != bench_.end()) return true;
    if (bench_.size() >= kLineupBenchSize) return false;
    bench_.push_back(playerId);
    return true;
}

bool LineupSystem::wasUsedAsSubstitute(uint16_t playerId) const {
    return std::find(usedSubs_.begin(), usedSubs_.end(), playerId) != usedSubs_.end();
}

void LineupSystem::markUsedAsSubstitute(uint16_t playerId) {
    if (!wasUsedAsSubstitute(playerId)) usedSubs_.push_back(playerId);
}

int LineupSystem::windowForMinute(int minute) const {
    const int clamped = std::clamp(minute, 1, 90);
    return (clamped - 1) / 15;
}

void LineupSystem::initialize(const std::vector<LineupPlayer>& players, uint32_t seed) {
    players_.clear();
    players_ = players;
    seed_ = seed;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
    xi_.fill(0);
    locked_.fill(false);
    bench_.clear();
    plan_.clear();
    substitutions_.clear();
    usedSubs_.clear();
    captain_ = 0;
    viceCaptain_ = 0;
}

void LineupSystem::setFormation(const LineupFormation& formation) {
    // A formacao precisa usar cada slot uma unica vez.
    std::array<int, kLineupSlotCount> seen{};
    seen.fill(0);
    for (const LineupSlot slot : formation.slots) {
        const int index = slotIndex(slot);
        if (index < 0) return;
        ++seen[static_cast<std::size_t>(index)];
    }
    for (const int count : seen) {
        if (count != 1) return;
    }
    formation_ = formation;
}

void LineupSystem::clearManualOverrides() {
    locked_.fill(false);
}

bool LineupSystem::autoPick(const std::vector<LineupPlayer>& players) {
    return autoPick(players, true);
}

bool LineupSystem::autoPick() {
    return autoPick(players_, true);
}

bool LineupSystem::autoPick(const std::vector<LineupPlayer>& players, bool preserveManual) {
    if (!players.empty()) {
        for (const LineupPlayer& player : players) {
            LineupPlayer* known = findPlayer(player.id);
            if (known) {
                *known = player;
            } else {
                players_.push_back(player);
            }
        }
    }
    if (players_.size() < kLineupSlotCount) return false;

    // Slots fixados manualmente sao preservados.
    std::array<bool, kLineupSlotCount> keep{};
    keep.fill(false);
    if (preserveManual) {
        for (std::size_t i = 0; i < xi_.size(); ++i) {
            if (!locked_[i]) continue;
            if (xi_[i] == 0 || !knownPlayer(xi_[i])) continue;
            const LineupPlayer* player = findPlayer(xi_[i]);
            if (!player || player->injured) continue;
            if (!positionCompatible(*player, static_cast<LineupSlot>(i))) continue;
            keep[i] = true;
        }
    } else {
        xi_.fill(0);
        locked_.fill(false);
    }
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (!keep[i]) {
            xi_[i] = 0;
            locked_[i] = false;
        }
    }

    std::vector<uint16_t> used;
    used.reserve(kLineupSlotCount);
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (keep[i]) used.push_back(xi_[i]);
    }

    std::vector<LineupSlot> order;
    order.reserve(kLineupSlotCount);
    for (const LineupSlot slot : formation_.slots) {
        const int index = slotIndex(slot);
        if (index >= 0 && !keep[static_cast<std::size_t>(index)]) {
            order.push_back(slot);
        }
    }

    while (!order.empty()) {
        LineupSlot bestSlot = order.front();
        const LineupPlayer* bestPlayer = nullptr;
        double bestScore = -1e9;
        int bestAffinity = 0;

        for (const LineupSlot slot : order) {
            const int affinitySlot = slotIndex(slot);
            for (const LineupPlayer& player : players_) {
                if (player.injured) continue;
                if (std::find(used.begin(), used.end(), player.id) != used.end()) continue;
                const int affinity = positionAffinity(player, slot);
                double score = affinity * 10.0 + player.rating + player.form * 0.1 +
                               player.fitness * 0.05;
                // Chemical: vizinho de linha com posicao natural e bonus.
                const int group = slotGroup(slot);
                for (std::size_t i = 0; i < xi_.size(); ++i) {
                    if (xi_[i] == 0 || keep[i] == false && xi_[i] == 0) continue;
                    if (std::find(used.begin(), used.end(), xi_[i]) == used.end()) continue;
                    const LineupSlot otherSlot = static_cast<LineupSlot>(i);
                    if (std::abs(slotGroup(otherSlot) - group) != 1) continue;
                    const LineupPlayer* other = findPlayer(xi_[i]);
                    if (!other) continue;
                    const int otherAffinity = positionAffinity(*other, otherSlot);
                    const int playerAffinity = affinitySlot >= 0 ? affinity : 0;
                    if (playerAffinity >= 90 && otherAffinity >= 90) score += 4.0;
                    else if (playerAffinity < 70 || otherAffinity < 70) score -= 3.0;
                    else score += 1.0;
                }
                // Desempate deterministico pelo RNG do modulo.
                const int jitter = rng_.range(0, 4);
                score += jitter * 0.01;
                if (score > bestScore) {
                    bestScore = score;
                    bestSlot = slot;
                    bestPlayer = &player;
                    bestAffinity = affinity;
                }
            }
        }
        if (!bestPlayer) break;
        const int index = slotIndex(bestSlot);
        if (index < 0) break;
        xi_[static_cast<std::size_t>(index)] = bestPlayer->id;
        locked_[static_cast<std::size_t>(index)] = false;
        used.push_back(bestPlayer->id);
        order.erase(std::find(order.begin(), order.end(), bestSlot));
        (void)bestAffinity;
    }

    // Banco: reservas disponiveis, com goleiro reserva primeiro.
    std::vector<uint16_t> existingBench;
    for (const uint16_t id : bench_) {
        if (std::find(used.begin(), used.end(), id) != used.end()) continue;
        const LineupPlayer* player = findPlayer(id);
        if (!player || player->injured) continue;
        existingBench.push_back(id);
    }

    std::vector<LineupPlayer> reserves;
    for (const LineupPlayer& player : players_) {
        if (player.injured) continue;
        if (std::find(used.begin(), used.end(), player.id) != used.end()) continue;
        if (std::find(existingBench.begin(), existingBench.end(), player.id) != existingBench.end()) {
            continue;
        }
        reserves.push_back(player);
    }
    std::stable_sort(reserves.begin(), reserves.end(), [](const LineupPlayer& a, const LineupPlayer& b) {
        return a.rating > b.rating;
    });

    bench_.clear();
    for (const uint16_t id : existingBench) {
        if (bench_.size() >= kLineupBenchSize) break;
        bench_.push_back(id);
    }
    for (const LineupPlayer& player : reserves) {
        if (bench_.size() >= kLineupBenchSize) break;
        bench_.push_back(player.id);
    }
    // Goleiro reserva entra primeiro quando houver.
    for (std::size_t i = 0; i < bench_.size(); ++i) {
        const LineupPlayer* player = findPlayer(bench_[i]);
        if (!player || player->finePosition != PlayerPosition::Goalkeeper) continue;
        std::rotate(bench_.begin(), bench_.begin() + static_cast<std::ptrdiff_t>(i), bench_.begin() +
                                                                                   static_cast<std::ptrdiff_t>(i) + 1);
        break;
    }

    if (captain_ == 0 || slotOfPlayer(captain_) < 0) {
        captain_ = startingXI().empty() ? 0 : startingXI().front();
    }
    if (viceCaptain_ == 0 || slotOfPlayer(viceCaptain_) < 0) {
        const std::vector<uint16_t> xi = startingXI();
        viceCaptain_ = xi.size() > 1 ? xi[1] : 0;
    }
    return true;
}

bool LineupSystem::setLineup(uint16_t playerId, LineupSlot slot) {
    const int index = slotIndex(slot);
    if (index < 0 || playerId == 0) return false;
    const LineupPlayer* player = findPlayer(playerId);
    if (!player) return false;
    if (player->injured) return false;
    if (!positionCompatible(*player, slot)) return false;
    // Sem duplicidade: o jogador nao pode estar em outro slot.
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (xi_[i] == playerId && static_cast<int>(i) != index) return false;
    }

    const uint16_t previous = xi_[static_cast<std::size_t>(index)];
    xi_[static_cast<std::size_t>(index)] = playerId;
    locked_[static_cast<std::size_t>(index)] = true;
    removeFromBenchInternal(playerId);
    if (previous != 0 && previous != playerId) {
        // O jogador anterior vai para o banco; a titularidade continua em 11.
        addToBench(previous);
    }
    if (captain_ == previous) captain_ = playerId;
    if (viceCaptain_ == previous) viceCaptain_ = playerId;
    return true;
}

bool LineupSystem::clearLineup() {
    xi_.fill(0);
    locked_.fill(false);
    captain_ = 0;
    viceCaptain_ = 0;
    return true;
}

bool LineupSystem::swapPositions(LineupSlot a, LineupSlot b) {
    const int first = slotIndex(a);
    const int second = slotIndex(b);
    if (first < 0 || second < 0 || first == second) return false;
    std::swap(xi_[static_cast<std::size_t>(first)], xi_[static_cast<std::size_t>(second)]);
    locked_[static_cast<std::size_t>(first)] = true;
    locked_[static_cast<std::size_t>(second)] = true;
    return true;
}

bool LineupSystem::setBench(uint16_t playerId) {
    if (playerId == 0) return false;
    const LineupPlayer* player = findPlayer(playerId);
    if (!player) return false;
    if (std::find(bench_.begin(), bench_.end(), playerId) != bench_.end()) return true;
    if (bench_.size() >= kLineupBenchSize) return false;

    int previousSlot = -1;
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (xi_[i] == playerId) {
            previousSlot = static_cast<int>(i);
            break;
        }
    }
    if (previousSlot >= 0) {
        xi_[static_cast<std::size_t>(previousSlot)] = 0;
        locked_[static_cast<std::size_t>(previousSlot)] = false;
        if (captain_ == playerId) captain_ = 0;
        if (viceCaptain_ == playerId) viceCaptain_ = 0;
    }
    bench_.push_back(playerId);
    return true;
}

bool LineupSystem::removeFromBench(uint16_t playerId) {
    return removeFromBenchInternal(playerId);
}

bool LineupSystem::setGK(uint16_t playerId) {
    return setLineup(playerId, LineupSlot::GK);
}

bool LineupSystem::setCaptain(uint16_t playerId) {
    if (playerId == 0) {
        captain_ = 0;
        return true;
    }
    if (slotOfPlayer(playerId) < 0) return false;
    captain_ = playerId;
    return true;
}

bool LineupSystem::setViceCaptain(uint16_t playerId) {
    if (playerId == 0) {
        viceCaptain_ = 0;
        return true;
    }
    if (slotOfPlayer(playerId) < 0) return false;
    viceCaptain_ = playerId;
    return true;
}

std::vector<uint16_t> LineupSystem::startingXI() const {
    std::vector<uint16_t> result;
    result.reserve(kLineupSlotCount);
    for (const LineupSlot slot : formation_.slots) {
        const int index = slotIndex(slot);
        if (index < 0) continue;
        const uint16_t id = xi_[static_cast<std::size_t>(index)];
        if (id != 0) result.push_back(id);
    }
    return result;
}

std::vector<uint16_t> LineupSystem::bench() const {
    return bench_;
}

bool LineupSystem::isSelected(uint16_t playerId) const {
    if (playerId == 0) return false;
    for (const uint16_t id : xi_) {
        if (id == playerId) return true;
    }
    return std::find(bench_.begin(), bench_.end(), playerId) != bench_.end();
}

uint16_t LineupSystem::playerAtSlot(LineupSlot slot) const {
    const int index = slotIndex(slot);
    if (index < 0) return 0;
    return xi_[static_cast<std::size_t>(index)];
}

int LineupSystem::slotOfPlayer(uint16_t playerId) const {
    if (playerId == 0) return -1;
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (xi_[i] == playerId) return static_cast<int>(i);
    }
    return -1;
}

int LineupSystem::chemistryScore() const {
    int total = 0;
    int count = 0;
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        if (xi_[i] == 0) continue;
        const LineupPlayer* player = findPlayer(xi_[i]);
        if (!player) continue;
        total += std::min(100, positionAffinity(*player, static_cast<LineupSlot>(i)));
        ++count;
    }
    if (count == 0) return 0;
    return total / count;
}

bool LineupSystem::planSubstitution(int minute, uint16_t playerIn, uint16_t playerOut,
                                    const std::string& reason) {
    if (playerIn == 0 || playerOut == 0 || playerIn == playerOut) return false;
    if (minute < 0 || minute > 120) return false;
    if (!knownPlayer(playerIn) || !knownPlayer(playerOut)) return false;
    for (const SubstitutionPlan& existing : plan_) {
        if (existing.playerIn == playerIn || existing.playerOut == playerOut) return false;
    }
    SubstitutionPlan entry;
    entry.minute = minute;
    entry.playerIn = playerIn;
    entry.playerOut = playerOut;
    entry.reason = reason.empty() ? "Planejada" : reason;
    plan_.push_back(entry);
    std::stable_sort(plan_.begin(), plan_.end(),
                     [](const SubstitutionPlan& a, const SubstitutionPlan& b) {
                         return a.minute < b.minute;
                     });
    return true;
}

bool LineupSystem::cancelSubstitution(uint16_t playerIn) {
    const auto it = std::find_if(plan_.begin(), plan_.end(), [playerIn](const SubstitutionPlan& entry) {
        return entry.playerIn == playerIn || entry.playerOut == playerIn;
    });
    if (it == plan_.end()) return false;
    plan_.erase(it);
    return true;
}

std::vector<SubstitutionPlan> LineupSystem::substitutionPlan() const {
    return plan_;
}

std::vector<SubstitutionSuggestion> LineupSystem::autoSubstitutionsNeeded(
    const std::vector<LineupPlayer>& players) const {
    std::vector<SubstitutionSuggestion> suggestions;
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        const uint16_t id = xi_[i];
        if (id == 0) continue;
        const LineupPlayer* current = findPlayer(id);
        const LineupPlayer* live = current;
        for (const LineupPlayer& player : players) {
            if (player.id == id) {
                live = &player;
                break;
            }
        }
        if (!live) continue;

        int priority = 0;
        std::string reason;
        if (live->injured) {
            priority = 100;
            reason = "Lesionado";
        } else if (live->fitness < 60) {
            priority = 70 - live->fitness;
            reason = "Exausto";
        } else if (live->minutesLastWeek >= 90) {
            priority = 45;
            reason = "Carga de minutos";
        }
        if (priority <= 0) continue;

        const LineupSlot slot = static_cast<LineupSlot>(i);
        uint16_t replacement = 0;
        int bestAffinity = 0;
        for (const uint16_t benchId : bench_) {
            if (benchId == 0 || wasUsedAsSubstitute(benchId)) continue;
            if (std::find(xi_.begin(), xi_.end(), benchId) != xi_.end()) continue;
            const LineupPlayer* reserve = findPlayer(benchId);
            if (!reserve || reserve->injured) continue;
            const int affinity = positionAffinity(*reserve, slot);
            if (affinity > bestAffinity) {
                bestAffinity = affinity;
                replacement = benchId;
            }
        }
        SubstitutionSuggestion suggestion;
        suggestion.playerOut = id;
        suggestion.playerIn = replacement;
        suggestion.slot = slot;
        suggestion.priority = priority;
        suggestion.reason = reason;
        suggestions.push_back(suggestion);
    }
    std::stable_sort(suggestions.begin(), suggestions.end(),
                     [](const SubstitutionSuggestion& a, const SubstitutionSuggestion& b) {
                         return a.priority > b.priority;
                     });
    return suggestions;
}

int LineupSystem::subsInWindow(int window) const {
    int count = 0;
    for (const MatchSubstitution& substitution : substitutions_) {
        if (windowForMinute(substitution.minute) == window) ++count;
    }
    return count;
}

bool LineupSystem::canSubstitute(int minute, uint16_t playerIn, uint16_t playerOut) const {
    if (playerIn == 0 || playerOut == 0 || playerIn == playerOut) return false;
    if (!knownPlayer(playerIn) || !knownPlayer(playerOut)) return false;
    if (subsUsed() >= kMaxSubstitutions) return false;
    if (subsInWindow(windowForMinute(minute)) >= kMaxSubstitutionsPerWindow) return false;
    if (wasUsedAsSubstitute(playerIn)) return false;
    const LineupPlayer* incoming = findPlayer(playerIn);
    if (!incoming || incoming->injured) return false;
    const int outSlot = slotOfPlayer(playerOut);
    if (outSlot < 0) return false;
    const int inSlot = slotOfPlayer(playerIn);
    if (inSlot >= 0 && inSlot == outSlot) return false;
    return true;
}

bool LineupSystem::substitute(int minute, uint16_t playerIn, uint16_t playerOut,
                              const std::string& reason) {
    if (!canSubstitute(minute, playerIn, playerOut)) return false;
    const int outSlot = slotOfPlayer(playerOut);
    if (outSlot < 0) return false;
    const int inSlot = slotOfPlayer(playerIn);

    if (inSlot >= 0) {
        // Troca direta entre dois titulares.
        xi_[static_cast<std::size_t>(inSlot)] = playerOut;
        xi_[static_cast<std::size_t>(outSlot)] = playerIn;
        locked_[static_cast<std::size_t>(inSlot)] = false;
        locked_[static_cast<std::size_t>(outSlot)] = false;
    } else {
        xi_[static_cast<std::size_t>(outSlot)] = playerIn;
        locked_[static_cast<std::size_t>(outSlot)] = false;
        removeFromBenchInternal(playerIn);
        // O jogador que saiu volta para o banco, mas fica marcado como usado:
        // nao pode mais entrar em campo.
        addToBench(playerOut);
    }

    markUsedAsSubstitute(playerIn);
    markUsedAsSubstitute(playerOut);
    if (captain_ == playerOut) captain_ = playerIn;
    if (viceCaptain_ == playerOut) viceCaptain_ = playerIn;

    MatchSubstitution record;
    record.minute = minute;
    record.playerIn = playerIn;
    record.playerOut = playerOut;
    record.slot = static_cast<LineupSlot>(outSlot);
    record.reason = reason.empty() ? "Automatica" : reason;
    substitutions_.push_back(record);
    return true;
}

bool LineupSystem::autoSubstitute(int minute, const std::vector<LineupPlayer>& players) {
    bool changed = false;

    // Executa as substituicoes planejadas cujo minuto ja chegou.
    std::vector<SubstitutionPlan> due;
    for (const SubstitutionPlan& entry : plan_) {
        if (entry.minute <= minute) due.push_back(entry);
    }
    for (const SubstitutionPlan& entry : due) {
        if (substitute(minute, entry.playerIn, entry.playerOut, entry.reason)) {
            const auto it = std::find_if(plan_.begin(), plan_.end(),
                                         [&entry](const SubstitutionPlan& other) {
                                             return other.playerIn == entry.playerIn;
                                         });
            if (it != plan_.end()) plan_.erase(it);
            changed = true;
        }
    }
    if (changed) return true;

    // Sem plano valido: usa as sugestoes automaticas (lesao/cansaco).
    const std::vector<SubstitutionSuggestion> suggestions = autoSubstitutionsNeeded(players);
    for (const SubstitutionSuggestion& suggestion : suggestions) {
        if (suggestion.playerIn == 0) continue;
        if (substitute(minute, suggestion.playerIn, suggestion.playerOut, suggestion.reason)) {
            return true;
        }
    }
    return false;
}

void LineupSystem::resetMatchState() {
    substitutions_.clear();
    usedSubs_.clear();
}

std::vector<std::string> LineupSystem::summary() const {
    std::vector<std::string> lines;
    const std::vector<uint16_t> xi = startingXI();
    lines.push_back("Escalacao: " + formation_.name + " (" + std::to_string(xi.size()) +
                    " escalados, " + std::to_string(bench_.size()) + " no banco)");
    for (const LineupSlot slot : formation_.slots) {
        const int index = slotIndex(slot);
        if (index < 0) continue;
        const uint16_t id = xi_[static_cast<std::size_t>(index)];
        std::string name = "-";
        const LineupPlayer* player = findPlayer(id);
        if (player) {
            name = player->name + " (" + std::to_string(player->rating) + ")";
            if (player->injured) name += " [lesionado]";
        }
        std::string line = std::string(lineupSlotName(slot)) + ": " + name;
        if (id != 0 && id == captain_) line += " (C)";
        if (id != 0 && id == viceCaptain_) line += " (VC)";
        lines.push_back(line);
    }
    std::string benchLine = "Banco: ";
    if (bench_.empty()) {
        benchLine += "vazio";
    } else {
        bool first = true;
        for (const uint16_t id : bench_) {
            const LineupPlayer* player = findPlayer(id);
            if (!first) benchLine += ", ";
            first = false;
            benchLine += player ? player->name : std::to_string(id);
            if (player) benchLine += " (" + std::to_string(player->rating) + ")";
        }
    }
    lines.push_back(benchLine);
    lines.push_back("Chemical: " + std::to_string(chemistryScore()) + "%");
    lines.push_back("Mudancas em partida: " + std::to_string(subsUsed()) + "/" +
                    std::to_string(kMaxSubstitutions));
    for (const SubstitutionPlan& entry : plan_) {
        const LineupPlayer* incoming = findPlayer(entry.playerIn);
        const LineupPlayer* outgoing = findPlayer(entry.playerOut);
        lines.push_back("Plano " + std::to_string(entry.minute) + "': " +
                        (incoming ? incoming->name : std::to_string(entry.playerIn)) + " por " +
                        (outgoing ? outgoing->name : std::to_string(entry.playerOut)) + " (" +
                        entry.reason + ")");
    }
    return lines;
}

std::string LineupSystem::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << seed_ << '|' << rng_.state << '|' << escapeField(formation_.name) << '|';
    {
        bool first = true;
        for (const LineupSlot slot : formation_.slots) {
            if (!first) output << ',';
            first = false;
            output << static_cast<int>(slot);
        }
    }
    output << '\n';
    for (const LineupPlayer& player : players_) {
        output << "PLAYER|" << player.id << '|' << escapeField(player.name) << '|' << player.rating
               << '|' << player.form << '|' << player.fitness << '|' << player.age << '|'
               << player.potential << '|' << player.minutesLastWeek << '|' << (player.injured ? 1 : 0)
               << '|' << static_cast<int>(player.position) << '|'
               << static_cast<int>(player.finePosition) << '\n';
    }
    for (std::size_t i = 0; i < xi_.size(); ++i) {
        output << "XI|" << i << '|' << xi_[i] << '|' << (locked_[i] ? 1 : 0) << '\n';
    }
    for (const uint16_t id : bench_) {
        output << "BENCH|" << id << '\n';
    }
    output << "ROLE|" << captain_ << '|' << viceCaptain_ << '\n';
    for (const SubstitutionPlan& entry : plan_) {
        output << "PLAN|" << entry.minute << '|' << entry.playerIn << '|' << entry.playerOut << '|'
               << escapeField(entry.reason) << '\n';
    }
    for (const MatchSubstitution& entry : substitutions_) {
        output << "SUB|" << entry.minute << '|' << entry.playerIn << '|' << entry.playerOut << '|'
               << static_cast<int>(entry.slot) << '|' << escapeField(entry.reason) << '\n';
    }
    for (const uint16_t id : usedSubs_) {
        output << "USED|" << id << '\n';
    }
    return output.str();
}

LineupSystem LineupSystem::deserialize(const std::string& serialized) {
    LineupSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return system;

    bool sawMeta = false;
    std::array<bool, kLineupSlotCount> locked{};
    locked.fill(false);
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 5) return {};
            uint32_t seed = 0;
            uint64_t state = 0;
            if (!parseUint32(fields[1], seed) || !parseUint64(fields[2], state)) return {};
            system.seed_ = seed;
            system.rng_.state = state == 0 ? 1 : state;
            std::string formationName = unescapeField(fields[3]);
            std::array<LineupSlot, kLineupSlotCount> slots{};
            {
                std::vector<std::string> pieces;
                std::string current;
                for (const char ch : fields[4]) {
                    if (ch == ',') {
                        pieces.push_back(current);
                        current.clear();
                    } else {
                        current += ch;
                    }
                }
                pieces.push_back(current);
                if (!pieces.empty() && pieces.back().empty()) pieces.pop_back();
                if (pieces.size() != kLineupSlotCount) return {};
                for (std::size_t i = 0; i < kLineupSlotCount; ++i) {
                    int value = 0;
                    if (!parseInt(pieces[i], value)) return {};
                    if (value < 0 || value >= static_cast<int>(kLineupSlotCount)) return {};
                    slots[i] = static_cast<LineupSlot>(value);
                }
            }
            system.formation_.name = formationName;
            system.formation_.slots = slots;
            sawMeta = true;
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 12) return {};
            LineupPlayer player;
            uint16_t id = 0;
            bool injured = false;
            int position = 0;
            int fine = 0;
            if (!parseUint16(fields[1], id) || !parseInt(fields[3], player.rating) ||
                !parseInt(fields[4], player.form) || !parseInt(fields[5], player.fitness) ||
                !parseInt(fields[6], player.age) || !parseInt(fields[7], player.potential) ||
                !parseInt(fields[8], player.minutesLastWeek) || !parseBool(fields[9], injured) ||
                !parseInt(fields[10], position) || !parseInt(fields[11], fine)) {
                return {};
            }
            player.id = id;
            player.name = unescapeField(fields[2]);
            player.injured = injured;
            player.position = static_cast<Position>(position);
            player.finePosition = static_cast<PlayerPosition>(fine);
            system.players_.push_back(player);
        } else if (fields[0] == "XI") {
            if (fields.size() != 4) return {};
            int index = 0;
            uint16_t id = 0;
            bool lock = false;
            if (!parseInt(fields[1], index) || !parseUint16(fields[2], id) || !parseBool(fields[3], lock)) {
                return {};
            }
            if (index < 0 || index >= static_cast<int>(kLineupSlotCount)) return {};
            system.xi_[static_cast<std::size_t>(index)] = id;
            locked[static_cast<std::size_t>(index)] = lock;
        } else if (fields[0] == "BENCH") {
            if (fields.size() != 2) return {};
            uint16_t id = 0;
            if (!parseUint16(fields[1], id)) return {};
            system.bench_.push_back(id);
        } else if (fields[0] == "ROLE") {
            if (fields.size() != 3) return {};
            if (!parseUint16(fields[1], system.captain_) || !parseUint16(fields[2], system.viceCaptain_)) {
                return {};
            }
        } else if (fields[0] == "PLAN") {
            if (fields.size() != 5) return {};
            SubstitutionPlan entry;
            if (!parseInt(fields[1], entry.minute) || !parseUint16(fields[2], entry.playerIn) ||
                !parseUint16(fields[3], entry.playerOut)) {
                return {};
            }
            entry.reason = unescapeField(fields[4]);
            system.plan_.push_back(entry);
        } else if (fields[0] == "SUB") {
            if (fields.size() != 6) return {};
            MatchSubstitution entry;
            int slot = 0;
            if (!parseInt(fields[1], entry.minute) || !parseUint16(fields[2], entry.playerIn) ||
                !parseUint16(fields[3], entry.playerOut) || !parseInt(fields[4], slot)) {
                return {};
            }
            if (slot < 0 || slot >= static_cast<int>(kLineupSlotCount)) return {};
            entry.slot = static_cast<LineupSlot>(slot);
            entry.reason = unescapeField(fields[5]);
            system.substitutions_.push_back(entry);
        } else if (fields[0] == "USED") {
            if (fields.size() != 2) return {};
            uint16_t id = 0;
            if (!parseUint16(fields[1], id)) return {};
            system.usedSubs_.push_back(id);
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    system.locked_ = locked;
    return system;
}

} // namespace fcm
