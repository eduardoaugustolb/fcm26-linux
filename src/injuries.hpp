#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

// Tipos de lesao suportados pelo modulo medico.
enum class MedicalInjuryType { Muscle, Fracture, Sprain, Bruise, Overload };

// Evolucao clinica de uma lesao.
enum class InjuryStatus { InTreatment, Recovering, Recovered };

std::string medicalInjuryTypeName(MedicalInjuryType type);
std::string injuryStatusName(InjuryStatus status);

// Registro de uma lesao ativa ou ja curada.
struct Injury {
    uint16_t playerId{};
    std::string playerName;
    MedicalInjuryType type{MedicalInjuryType::Muscle};
    int severity{10};        // 1..100
    int weeksOut{};          // semanas previstas de afastamento
    int weeksRemaining{};    // semanas que ainda faltam
    int recurrenceRisk{};    // 0..100
    bool requiresSurgery{false};
    InjuryStatus status{InjuryStatus::Recovered};
    std::string physiotherapistName;
};

// Centro medico do clube do usuario.
struct MedicalCenter {
    int level{1};                            // 1..5
    int treatmentSlots{1};                   // pacientes tratados por semana
    long costPerPatientPerWeek{2000};       // custo semanal por paciente
    std::string physiotherapistName{"Fisioterapeuta"};
};

// Carga semanal de um jogador; o Game monta esse resumo do elenco.
struct PlayerLoad {
    uint16_t playerId{};
    std::string playerName;
    int age{23};
    int rating{60};
    int minutesPlayedLastWeek{};
    int matchesPlayedLastWeek{};
    int intensity{50};                       // 0..100, esforco por jogo
};

// Resumo de uma semana processed pelo centro medico.
struct WeeklyMedicalReport {
    int week{};
    std::vector<std::string> lines;
};

class InjurySystem {
public:
    void initialize(const std::vector<PlayerLoad>& players, uint32_t seed);
    void setUserClub(uint16_t clubId);
    void updatePlayers(const std::vector<PlayerLoad>& players);

    // --- Centro medico ----------------------------------------------------
    void setMedicalCenterLevel(int level);
    bool upgradeMedicalCenter(int level, long investment);
    void setPhysiotherapistName(const std::string& name);
    MedicalCenter medicalCenter() const { return medicalCenter_; }
    int medicalCenterLevel() const { return medicalCenter_.level; }
    int treatmentSlots() const { return medicalCenter_.treatmentSlots; }
    long costPerPatientPerWeek() const { return medicalCenter_.costPerPatientPerWeek; }
    long lastWeekTreatmentCost() const { return lastWeekTreatmentCost_; }

    // --- Lesoes -----------------------------------------------------------
    bool registerInjury(uint16_t playerId, MedicalInjuryType type, int severity);
    // Simula desgaste da semana e devolve as lesoes novos criadas.
    std::vector<Injury> simulateWear(const std::vector<PlayerLoad>& players,
                                     uint32_t seed, int week);
    std::vector<Injury> injuries() const;
    std::vector<Injury> activeInjuries() const;
    Injury injuryOf(uint16_t playerId) const;

    // --- Tempo e carga ----------------------------------------------------
    void advanceWeek(const std::vector<PlayerLoad>& players);
    void applyMatchLoad(const std::vector<PlayerLoad>& players);

    // --- Consultas --------------------------------------------------------
    bool isAvailable(uint16_t playerId) const;
    int performanceModifier(uint16_t playerId) const;
    int fitness(uint16_t playerId) const;
    int injuryRisk(uint16_t playerId) const;
    int weeksOut(uint16_t playerId) const;

    // --- Fila de tratamento ----------------------------------------------
    bool queueTreatment(uint16_t playerId);
    bool removeFromTreatmentQueue(uint16_t playerId);
    std::vector<uint16_t> treatmentQueue() const;
    std::vector<uint16_t> treatedThisWeek() const;

    // --- Relatorios -------------------------------------------------------
    std::vector<std::string> weeklyReport() const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static InjurySystem deserialize(const std::string& serialized);

private:
    struct PlayerState {
        PlayerLoad load;
        int fitness{100};
        int minutesAccumulated{};
        int weeksPlayed{};
        int injuryHistory{};
        int lastInjuryWeek{-1000};
        bool available{true};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
        double unit();
    };

    std::vector<PlayerState> players_;
    std::vector<Injury> injuries_;
    std::vector<uint16_t> treatmentQueue_;
    std::vector<uint16_t> treatedThisWeek_;
    std::vector<std::string> reportLines_;
    MedicalCenter medicalCenter_;
    Rng rng_;
    uint32_t seed_{1};
    uint16_t userClubId_{0};
    int week_{1};
    long lastWeekTreatmentCost_{};

    PlayerState* findPlayer(uint16_t playerId);
    const PlayerState* findPlayer(uint16_t playerId) const;
    Injury* findActiveInjury(uint16_t playerId);
    const Injury* findActiveInjury(uint16_t playerId) const;
    bool hasActiveInjury(uint16_t playerId) const;
    int recoveryRate() const;
    long treatmentCost() const;
    void applyLevelProfile();
    void createInjury(PlayerState& player, MedicalInjuryType type, int severity);
    void updateFitness(PlayerState& player, const PlayerLoad& load, bool injured);
    void finishRecovery(Injury& injury, PlayerState& player);
    void writeReport(const std::vector<std::string>& newInjuries,
                     const std::vector<std::string>& recoveries);
};

} // namespace fcm
