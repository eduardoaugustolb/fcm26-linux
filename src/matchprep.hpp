#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "data.hpp"
#include "tactics.hpp"
#include "training.hpp"

namespace fcm {

class ScoutingSystem;

// Estruturas de visao do elenco usadas pelo modulo de preparacao.
// Espelham fcm::Player e fcm::Club para que o Game possa alimentar o modulo
// sem acoplar os headers (ver toMatchPrepPlayer/toMatchPrepClub).
struct MatchPrepPlayer {
    uint16_t id{};
    std::string name;
    int rating{};
    int form{70};
    int goals{};
    int age{23};
    Position position{Position::Midfielder};
    PlayerPosition finePosition{PlayerPosition::CentralMid};
};

struct MatchPrepClub {
    uint16_t id{};
    std::string name;
    std::vector<MatchPrepPlayer> players;
};

// Adaptadores genericos: aceitam fcm::Player/fcm::Club ou qualquer tipo
// com os mesmos campos, sem exigir a definicao completa no cabecalho.
template <typename PlayerLike>
MatchPrepPlayer toMatchPrepPlayer(const PlayerLike& player) {
    MatchPrepPlayer result;
    result.id = player.id;
    result.name = player.name;
    result.rating = player.rating;
    result.form = player.form;
    result.goals = player.goals;
    result.age = player.age;
    result.position = player.position;
    result.finePosition = player.finePosition;
    return result;
}

template <typename ClubLike>
MatchPrepClub toMatchPrepClub(const ClubLike& club) {
    MatchPrepClub result;
    result.id = club.id;
    result.name = club.name;
    result.players.reserve(club.players.size());
    for (const auto& player : club.players) result.players.push_back(toMatchPrepPlayer(player));
    return result;
}

// Enfase tatica escolhida na tela de preparacao de partida.
enum class PrepEmphasis {
    None = 0,
    MarkStarPlayer,   // Marcar o jogador-chave do adversario.
    PressWing,        // Pressionar a ala adversaria.
    DefensiveBlock,   // Bloco defensivo / recuo.
    DoubleTeam,       // Marcacao dobrada no meio adversario.
    StayCompact,      // Linhas compactas, fechar espacos.
    CounterAttack     // Contra-ataque e transicoes rapidas.
};

const char* prepEmphasisName(PrepEmphasis emphasis) noexcept;
const char* prepEmphasisDescription(PrepEmphasis emphasis) noexcept;

// Instrucao de marcacao: um jogador do nosso time responsavel por um adversario.
struct MarkingInstruction {
    uint16_t ourPlayerId{};
    std::string ourPlayerName;
    uint16_t opponentPlayerId{};
    std::string opponentPlayerName;
    std::string role{"Marcação"};
    bool enabled{true};
};

// Plano ajustavel antes do jogo.
struct MatchPlan {
    uint16_t opponentClubId{};
    PrepEmphasis emphasis{PrepEmphasis::None};
    uint16_t focusOpponentPlayerId{};
    int pressingIntensity{10};   // escala 1..20 (mesma escala dos eixos taticos)
    int defensiveLine{10};       // escala 1..20 (mesma escala dos eixos taticos)
    std::vector<MarkingInstruction> markings;
    std::string note;
};

// Jogador destacado no relatorio do adversario.
struct OpponentKeyPlayer {
    uint16_t playerId{};
    std::string name;
    int rating{};
    int form{};
    int goals{};
    int age{};
    std::string position;
    int knowledge{};
    bool goalkeeper{false};
    bool attacker{false};
};

// Relatorio pre-jogo do adversario.
struct OpponentReport {
    uint16_t clubId{};
    std::string clubName;
    int confidence{};          // 0..100
    int averageKnowledge{};    // 0..100 (scouting)
    int roundsObserved{};
    std::vector<std::string> strengths;
    std::vector<std::string> weaknesses;
    std::string probableSystem{"4-3-3"};
    std::vector<OpponentKeyPlayer> keyPlayers;
    std::vector<OpponentKeyPlayer> goalkeeper;
    std::vector<OpponentKeyPlayer> keyAttackers;
    std::vector<std::string> recentForm;
    std::vector<std::string> patterns;
};

// Modificadores produzidos pelo plano, aplicados pelo Game na partida.
struct MatchPrepEffects {
    double opponentAttack{1.0};
    double opponentDefence{1.0};
    double opponentMidfield{1.0};
    double opponentGoalkeeper{1.0};
    double ourAttack{1.0};
    double ourDefence{1.0};
    double ourMidfield{1.0};
    double ourGoalkeeper{1.0};
    int markerMoraleDelta{};
    double foulRiskMultiplier{1.0};
    double cardRiskMultiplier{1.0};
    int chemistryBonus{};
    std::vector<uint16_t> markerPlayerIds;
    std::vector<std::string> notes;
};

class MatchPrepModule {
public:
    void initialize(const std::vector<MatchPrepClub>& clubs, uint32_t seed);
    void initialize(const std::vector<MatchPrepClub>& clubs,
                    const std::vector<MatchPrepPlayer>& squad,
                    uint32_t seed);

    // Elenco do usuario (usado para validar as instrucoes de marcacao).
    void setSquad(const std::vector<MatchPrepPlayer>& squad);

    // Atualiza os elencos (transferencias, emprestimos, lesoes) e invalida
    // os relatorios em cache dos clubes alterados.
    void setClubs(const std::vector<MatchPrepClub>& clubs);

    // Ponteiro do modulo de scouting: permanece valido enquanto o Game existir.
    void attachScouting(const ScoutingSystem* scouting) { scouting_ = scouting; }
    void detachScouting() { scouting_ = nullptr; }

    // Nova rodada observada: melhora a confianca dos relatorios.
    void advanceRound();

    // Relatorio do adversario (recalculado com o conhecimento atual).
    OpponentReport analyzeOpponent(uint16_t opponentClubId);
    OpponentReport reportOf(uint16_t opponentClubId) const;
    bool hasReport(uint16_t opponentClubId) const;
    void clearReport(uint16_t opponentClubId);

    // Preparacao de partida.
    bool setPlan(uint16_t opponentClubId, const MatchPlan& plan);
    bool adjustPlan(uint16_t opponentClubId,
                    PrepEmphasis emphasis,
                    uint16_t focusOpponentPlayerId,
                    int pressingIntensity,
                    int defensiveLine);
    bool addMarking(uint16_t opponentClubId,
                    uint16_t ourPlayerId,
                    uint16_t opponentPlayerId,
                    const std::string& role = "Marcação");
    bool removeMarking(uint16_t opponentClubId, uint16_t ourPlayerId);
    bool setPlanNote(uint16_t opponentClubId, const std::string& note);
    MatchPlan planFor(uint16_t opponentClubId) const;
    bool hasPlan(uint16_t opponentClubId) const;
    void clearPlan(uint16_t opponentClubId);

    // Efeitos do plano ativo (ou de um adversario especifico).
    MatchPrepEffects planApplyEffects() const;
    MatchPrepEffects planApplyEffects(uint16_t opponentClubId) const;

    // Resultados recentes do adversario, usados no relatorio.
    void recordResult(uint16_t clubId, bool win, bool draw, int goalsFor, int goalsAgainst);

    std::vector<std::string> summary() const;
    std::vector<std::string> reportSummary(uint16_t opponentClubId) const;
    std::vector<std::string> planSummary(uint16_t opponentClubId) const;

    std::string serialize() const;
    static MatchPrepModule deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct RecentResult {
        bool win{};
        bool draw{};
        int goalsFor{};
        int goalsAgainst{};
    };

    const MatchPrepClub* findClub(uint16_t clubId) const;
    const MatchPrepPlayer* findPlayer(uint16_t clubId, uint16_t playerId) const;
    const MatchPrepPlayer* findSquadPlayer(uint16_t playerId) const;
    int knowledgeOf(uint16_t playerId) const;
    std::string positionLabel(const MatchPrepPlayer& player) const;
    OpponentReport buildReport(const MatchPrepClub& club) const;
    MatchPrepEffects effectsFor(const MatchPlan& plan) const;

    std::map<uint16_t, MatchPrepClub> clubs_;
    std::vector<MatchPrepPlayer> squad_;
    std::map<uint16_t, OpponentReport> reports_;
    std::map<uint16_t, MatchPlan> plans_;
    std::map<uint16_t, std::vector<RecentResult>> recentResults_;
    const ScoutingSystem* scouting_{nullptr};
    uint16_t activeOpponentId_{0};
    uint32_t seed_{1};
    int round_{0};
    Rng rng_{};
};

} // namespace fcm
