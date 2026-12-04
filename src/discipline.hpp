#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "match.hpp"

namespace fcm {

struct Player;

struct CardRecord {
    uint16_t playerId{};
    std::string playerName;
    int yellowCards{};
    int redCards{};
    int matchesSuspended{};
};

struct Suspension {
    uint16_t playerId{};
    std::string playerName;
    int matchesRemaining{};
};

// Regras: 5 amarelos acumulados = 1 jogo de suspensao; cartao vermelho = 2
// jogos; segundo amarelo na mesma partida = expulsao (2 jogos).
class DisciplineSystem {
public:
    // Zera os contadores da temporada; o historico career e preservado.
    void newSeason();

    // Processa cartoes e faltas da partida. O seed opcional torna as
    // decisoes de cartao para faltas deterministicas e independentes de rand().
    void applyMatch(const std::vector<Player>& homeSquad,
                    const std::vector<Player>& awaySquad,
                    const MatchResult& result,
                    uint32_t seed = 0);

    std::vector<Suspension> suspendedPlayers() const;
    bool isSuspended(uint16_t playerId) const;
    int suspensionMatchesRemaining(uint16_t playerId) const;

    std::vector<CardRecord> table() const;

    // Cada jogador listado perde um jogo de suspensao pendente. Jogadores
    // listados que nao tem suspensao pendente nao sao alterados.
    void consumeSuspensions(const std::vector<uint16_t>& participants);

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static DisciplineSystem deserialize(const std::string&);

private:
    struct Entry {
        uint16_t playerId{};
        uint16_t clubId{};
        std::string playerName;
        int yellowCards{};
        int redCards{};
        int matchesSuspended{};
        int matchesRemaining{};
        int yellowAccumulation{};
        int fallbackEvents{};
        int careerYellowCards{};
        int careerRedCards{};
        int careerMatchesSuspended{};
        // A suspensao conquistada nesta partida vale a partir da proxima.
        bool suspensionStartsNextMatch{false};
    };

    std::map<uint16_t, Entry> entries_;
    uint32_t rngState_{2026u};
    uint32_t round_{};

    Entry& entryFor(uint16_t playerId, const std::string& playerName, uint16_t clubId);
    const Entry* find(uint16_t playerId) const;
    void addSuspension(Entry& entry, int matches);
    uint32_t nextRandom();
    double nextUnit();
};

} // namespace fcm
