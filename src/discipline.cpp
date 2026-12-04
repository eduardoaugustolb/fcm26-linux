#include "discipline.hpp"

#include <algorithm>
#include <set>
#include <sstream>
#include <utility>

#include "game.hpp"

namespace fcm {

namespace {

constexpr int kYellowsForSuspension = 5;
constexpr int kYellowSuspensionMatches = 1;
constexpr int kRedSuspensionMatches = 2;
constexpr double kFoulYellowChance = 0.06;
constexpr double kFoulRedChance = 0.008;

std::string encodeName(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    for (char c : name) {
        switch (c) {
            case '%': out += "%25"; break;
            case ' ': out += "%20"; break;
            case '\n': out += "%0A"; break;
            case '\r': out += "%0D"; break;
            case '\t': out += "%09"; break;
            default: out += c; break;
        }
    }
    return out;
}

std::string decodeName(const std::string& encoded) {
    std::string out;
    out.reserve(encoded.size());
    for (std::size_t i = 0; i < encoded.size(); ++i) {
        if (encoded[i] != '%' || i + 2 >= encoded.size()) {
            out += encoded[i];
            continue;
        }
        const std::string hex = encoded.substr(i + 1, 2);
        char decoded = '\0';
        if (hex == "25") decoded = '%';
        else if (hex == "20") decoded = ' ';
        else if (hex == "0A") decoded = '\n';
        else if (hex == "0D") decoded = '\r';
        else if (hex == "09") decoded = '\t';
        if (decoded == '\0') {
            out += encoded[i];
            continue;
        }
        out += decoded;
        i += 2;
    }
    return out;
}

const Player* fallbackPlayer(const std::vector<Player>& squad) {
    const Player* best = nullptr;
    for (const Player& p : squad) {
        if (!best || p.rating > best->rating) best = &p;
    }
    return best;
}

// Um cartao gerado pelo simulador tem o mesmo minuto/jogador que a falta que
// o originou; assim evitamos contar a mesma infracao duas vezes.
bool sameIncident(const MatchEvent& foul, const MatchEvent& card) {
    return foul.side == card.side && foul.playerIndex == card.playerIndex &&
           foul.minute == card.minute && foul.addedMinute == card.addedMinute;
}

} // namespace

void DisciplineSystem::newSeason() {
    for (auto& [id, entry] : entries_) {
        entry.yellowCards = 0;
        entry.redCards = 0;
        entry.matchesSuspended = 0;
        entry.yellowAccumulation = 0;
        entry.suspensionStartsNextMatch = false;
    }
    ++round_;
}

DisciplineSystem::Entry& DisciplineSystem::entryFor(uint16_t playerId,
                                                   const std::string& playerName,
                                                   uint16_t clubId) {
    auto it = entries_.find(playerId);
    if (it != entries_.end()) {
        if (it->second.playerName.empty() && !playerName.empty()) {
            it->second.playerName = playerName;
        }
        if (it->second.clubId == 0) it->second.clubId = clubId;
        return it->second;
    }
    Entry entry;
    entry.playerId = playerId;
    entry.playerName = playerName;
    entry.clubId = clubId;
    return entries_.emplace(playerId, std::move(entry)).first->second;
}

const DisciplineSystem::Entry* DisciplineSystem::find(uint16_t playerId) const {
    const auto it = entries_.find(playerId);
    return it == entries_.end() ? nullptr : &it->second;
}

void DisciplineSystem::addSuspension(Entry& entry, int matches) {
    if (matches <= 0) return;
    entry.matchesSuspended += matches;
    entry.matchesRemaining += matches;
    entry.careerMatchesSuspended += matches;
    entry.suspensionStartsNextMatch = true;
}

uint32_t DisciplineSystem::nextRandom() {
    if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

double DisciplineSystem::nextUnit() {
    return static_cast<double>(nextRandom()) / 4294967296.0;
}

void DisciplineSystem::applyMatch(const std::vector<Player>& homeSquad,
                                  const std::vector<Player>& awaySquad,
                                  const MatchResult& result,
                                  uint32_t seed) {
    if (seed != 0) {
        rngState_ = seed ^ (0x9E3779B9u * (round_ + 1u));
        if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    }

    std::vector<const MatchEvent*> cardEvents;
    for (const MatchEvent& event : result.events) {
        if (event.type == MatchEventType::YellowCard || event.type == MatchEventType::RedCard) {
            cardEvents.push_back(&event);
        }
    }

    std::map<uint16_t, int> yellowsThisMatch;

    auto resolvePlayer = [&](int side, int playerIndex, bool& usedFallback) -> const Player* {
        usedFallback = false;
        const std::vector<Player>* squad = nullptr;
        if (side == 0) squad = &homeSquad;
        else if (side == 1) squad = &awaySquad;
        else return nullptr;
        if (squad->empty()) return nullptr;
        if (playerIndex >= 0 && playerIndex < static_cast<int>(squad->size())) {
            return &(*squad)[static_cast<std::size_t>(playerIndex)];
        }
        usedFallback = true;
        return fallbackPlayer(*squad);
    };

    auto registerCard = [&](int side, int playerIndex, bool yellow) {
        bool usedFallback = false;
        const Player* player = resolvePlayer(side, playerIndex, usedFallback);
        if (!player) return;
        Entry& entry = entryFor(player->id, player->name, player->clubId);
        if (usedFallback) ++entry.fallbackEvents;

        if (!yellow) {
            ++entry.redCards;
            ++entry.careerRedCards;
            entry.yellowAccumulation = 0;
            addSuspension(entry, kRedSuspensionMatches);
            return;
        }

        ++entry.yellowCards;
        ++entry.careerYellowCards;
        const int yellows = ++yellowsThisMatch[player->id];
        if (yellows >= 2) {
            // Segundo amarelo na mesma partida: expulsao com dois jogos.
            ++entry.redCards;
            ++entry.careerRedCards;
            entry.yellowAccumulation = 0;
            addSuspension(entry, kRedSuspensionMatches);
            return;
        }
        ++entry.yellowAccumulation;
        if (entry.yellowAccumulation >= kYellowsForSuspension) {
            entry.yellowAccumulation -= kYellowsForSuspension;
            addSuspension(entry, kYellowSuspensionMatches);
        }
    };

    for (const MatchEvent& event : result.events) {
        if (event.type == MatchEventType::YellowCard) {
            registerCard(event.side, event.playerIndex, true);
        } else if (event.type == MatchEventType::RedCard) {
            registerCard(event.side, event.playerIndex, false);
        }
    }

    // Faltas sem cartao explicito podem virar cartao por decisao deterministica.
    for (const MatchEvent& event : result.events) {
        if (event.type != MatchEventType::Foul) continue;
        bool alreadyCarded = false;
        for (const MatchEvent* card : cardEvents) {
            if (sameIncident(event, *card)) {
                alreadyCarded = true;
                break;
            }
        }
        if (alreadyCarded) continue;
        const double roll = nextUnit();
        if (roll < kFoulRedChance) {
            registerCard(event.side, event.playerIndex, false);
        } else if (roll < kFoulRedChance + kFoulYellowChance) {
            registerCard(event.side, event.playerIndex, true);
        }
    }
}

std::vector<Suspension> DisciplineSystem::suspendedPlayers() const {
    std::vector<Suspension> out;
    for (const auto& [id, entry] : entries_) {
        if (entry.matchesRemaining <= 0) continue;
        out.push_back({id, entry.playerName, entry.matchesRemaining});
    }
    std::sort(out.begin(), out.end(), [](const Suspension& a, const Suspension& b) {
        if (a.matchesRemaining != b.matchesRemaining) return a.matchesRemaining > b.matchesRemaining;
        return a.playerName < b.playerName;
    });
    return out;
}

bool DisciplineSystem::isSuspended(uint16_t playerId) const {
    const Entry* entry = find(playerId);
    return entry && entry->matchesRemaining > 0;
}

int DisciplineSystem::suspensionMatchesRemaining(uint16_t playerId) const {
    const Entry* entry = find(playerId);
    return entry ? entry->matchesRemaining : 0;
}

std::vector<CardRecord> DisciplineSystem::table() const {
    std::vector<CardRecord> out;
    out.reserve(entries_.size());
    for (const auto& [id, entry] : entries_) {
        out.push_back({id, entry.playerName, entry.yellowCards, entry.redCards,
                       entry.matchesSuspended});
    }
    std::sort(out.begin(), out.end(), [](const CardRecord& a, const CardRecord& b) {
        const int severityA = a.redCards * 2 + a.yellowCards;
        const int severityB = b.redCards * 2 + b.yellowCards;
        if (severityA != severityB) return severityA > severityB;
        if (a.matchesSuspended != b.matchesSuspended) {
            return a.matchesSuspended > b.matchesSuspended;
        }
        return a.playerName < b.playerName;
    });
    return out;
}

void DisciplineSystem::consumeSuspensions(const std::vector<uint16_t>& participants) {
    std::set<uint16_t> unique(participants.begin(), participants.end());
    for (uint16_t playerId : unique) {
        const auto it = entries_.find(playerId);
        if (it == entries_.end()) continue;
        Entry& entry = it->second;
        if (entry.matchesRemaining <= 0) continue;
        if (entry.suspensionStartsNextMatch) {
            // A suspensao foi conquistada nesta rodada e vale a partir da
            // proxima; o jogo atual ainda nao conta.
            entry.suspensionStartsNextMatch = false;
            continue;
        }
        --entry.matchesRemaining;
    }
}

std::vector<std::string> DisciplineSystem::summary() const {
    std::vector<std::string> lines;
    for (const CardRecord& record : table()) {
        std::string line = record.playerName + ": " + std::to_string(record.yellowCards) +
                           " amarelos, " + std::to_string(record.redCards) + " vermelhos, " +
                           std::to_string(record.matchesSuspended) + " jogo(s) de suspensão";
        const Entry* entry = find(record.playerId);
        if (entry && entry->matchesRemaining > 0) {
            line += " (" + std::to_string(entry->matchesRemaining) + " jogo(s) restante(s))";
        }
        if (entry && entry->fallbackEvents > 0) {
            line += " [" + std::to_string(entry->fallbackEvents) + " registro(s) por fallback]";
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::string DisciplineSystem::serialize() const {
    std::ostringstream out;
    out << "DISC1\n";
    out << "S " << rngState_ << " " << round_ << "\n";
    for (const auto& [id, entry] : entries_) {
        out << "P " << id << " " << entry.clubId << " " << encodeName(entry.playerName) << " "
            << entry.yellowCards << " " << entry.redCards << " " << entry.matchesSuspended << " "
            << entry.matchesRemaining << " " << entry.yellowAccumulation << " "
            << entry.fallbackEvents << " " << entry.careerYellowCards << " "
            << entry.careerRedCards << " " << entry.careerMatchesSuspended << " "
            << (entry.suspensionStartsNextMatch ? 1 : 0) << "\n";
    }
    return out.str();
}

DisciplineSystem DisciplineSystem::deserialize(const std::string& data) {
    DisciplineSystem system;
    std::istringstream in(data);
    std::string tag;
    if (!(in >> tag) || tag != "DISC1") return system;

    while (in >> tag) {
        if (tag == "S") {
            in >> system.rngState_ >> system.round_;
        } else if (tag == "P") {
            Entry entry;
            std::string name;
            int startsNext = 0;
            in >> entry.playerId >> entry.clubId >> name >> entry.yellowCards >>
                entry.redCards >> entry.matchesSuspended >> entry.matchesRemaining >>
                entry.yellowAccumulation >> entry.fallbackEvents >> entry.careerYellowCards >>
                entry.careerRedCards >> entry.careerMatchesSuspended >> startsNext;
            if (!in) return DisciplineSystem{};
            entry.playerName = decodeName(name);
            entry.suspensionStartsNextMatch = startsNext != 0;
            system.entries_.emplace(entry.playerId, std::move(entry));
        } else {
            break;
        }
    }
    return system;
}

} // namespace fcm
