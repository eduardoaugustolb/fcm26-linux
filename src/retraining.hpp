#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "data.hpp"
#include "training.hpp"

namespace fcm {

enum class Specialization : uint8_t {
    Position = 0,
    Finishing = 1,
    Defending = 2,
    Physical = 3,
    Leadership = 4,
    Creativity = 5
};

inline constexpr std::size_t kSpecializationCount = 6;

const char* specializationName(Specialization specialization) noexcept;

// Cópia leve do jogador usada pelo módulo; o Game converte Player <-> este tipo.
struct RetrainingPlayerState {
    uint16_t id{};
    std::string name;
    int rating{};
    int potential{};
    int morale{70};
    int age{23};
    Position position{Position::Midfielder};
    PlayerPosition finePosition{PlayerPosition::CentralMid};
    int minutesLastWeek{};
    int minutesPlayed{};
    bool injured{false};
};

enum class PlayerDecision : uint8_t {
    None = 0,
    Accepts = 1,
    Complains = 2,
    HappyWithSpecialization = 3,
    WantsMoreMinutes = 4
};

const char* playerDecisionName(PlayerDecision decision) noexcept;

struct PlayerReaction {
    uint16_t playerId{};
    std::string playerName;
    PlayerDecision decision{PlayerDecision::None};
    int moraleChange{};
    std::string text;
};

struct RetrainingPlan {
    uint16_t playerId{};
    std::string playerName;
    Position fromPosition{Position::Midfielder};
    Position targetPosition{Position::Midfielder};
    PlayerPosition targetFinePosition{PlayerPosition::CentralMid};
    int weeksTotal{};
    int weeksLeft{};
    double progress{};
    long upfrontCost{};
    long weeklyCost{};
    bool active{false};
};

class RetrainingSystem {
public:
    RetrainingSystem() = default;

    void initialize(const std::vector<RetrainingPlayerState>& players, uint32_t seed);

    // --- Retraining ---------------------------------------------------------
    // budget < 0 aceita qualquer custo; caso contrario exige saldo suficiente.
    bool startRetraining(uint16_t playerId, Position target, PlayerPosition targetFine,
                         int weeks, long budget = -1);
    bool cancelRetraining(uint16_t playerId);
    bool hasRetrainingPlan(uint16_t playerId) const;
    RetrainingPlan planFor(uint16_t playerId) const;
    std::vector<RetrainingPlan> activePlans() const;
    long retrainingUpfrontCost(uint16_t playerId) const;
    long retrainingWeeklyCost(uint16_t playerId) const;
    long totalWeeklyCost() const;

    // --- Especializacao -----------------------------------------------------
    bool specialize(uint16_t playerId, Specialization specialization, int level);
    int specializationLevel(uint16_t playerId) const;
    int specializationLevel(uint16_t playerId, Specialization specialization) const;
    Specialization strongestSpecialization(uint16_t playerId) const;

    // --- Evolucao -----------------------------------------------------------
    bool setDevelopmentFocus(uint16_t playerId, Specialization focus);
    Specialization developmentFocus(uint16_t playerId) const;
    double developmentProgress(uint16_t playerId) const;

    // Uso em campo: posicao realmente exercida e minutos na ultima semana.
    void recordUsage(uint16_t playerId, Position usedPosition, int minutes);

    // Avanca uma semana: aplica treino, evolucao, rebaixamento de potencial e
    // posicao; devolve as reacoes de moral dos jogadores.
    std::vector<PlayerReaction> advanceWeek(std::vector<RetrainingPlayerState>& squad);

    // --- Consultas de impacto (TrainingSystem / FORMATION / PlayerRoles) -----
    Position preferredPosition(uint16_t playerId) const;
    PlayerPosition preferredFinePosition(uint16_t playerId) const;
    double positionSuitability(uint16_t playerId, Position slot) const;
    double ratingModifier(uint16_t playerId) const;
    double trainingFocusEffect(uint16_t playerId, TrainingFocus focus) const;
    std::string roleFor(uint16_t playerId) const;
    int leadershipRating(uint16_t playerId) const;
    std::string lastReaction(uint16_t playerId) const;
    PlayerDecision lastDecision(uint16_t playerId) const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static RetrainingSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct PlayerRecord {
        uint16_t id{};
        std::string name;
        int rating{};
        int potential{};
        int morale{70};
        int age{23};
        Position position{Position::Midfielder};
        PlayerPosition finePosition{PlayerPosition::CentralMid};
        int specialization[kSpecializationCount]{};
        Specialization developmentFocus{Specialization::Position};
        double developmentProgress{};
        Position retrainTarget{Position::Midfielder};
        PlayerPosition retrainFineTarget{PlayerPosition::CentralMid};
        int retrainWeeksTotal{};
        int retrainWeeksLeft{};
        double retrainProgress{};
        long upfrontCost{};
        long weeklyCost{};
        Position lastUsedPosition{Position::Midfielder};
        int lastUsedMinutes{};
        int minutesPlayed{};
        int unusedWeeks{};
        PlayerDecision lastDecision{PlayerDecision::None};
        std::string lastReaction;
    };

    std::vector<PlayerRecord> players_;
    Rng rng_{};
    uint32_t seed_{1};

    PlayerRecord* findRecord(uint16_t playerId);
    const PlayerRecord* findRecord(uint16_t playerId) const;
    int specializationIndex(Specialization specialization) const noexcept;
    static Position coarseFor(PlayerPosition fine) noexcept;
};

} // namespace fcm
