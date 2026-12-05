#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct Club;

enum class FacilityId : uint8_t {
    Stadium,
    TrainingCentre,
    Academy,
    MedicalCentre,
    Physiotherapy,
    Retail,
    Restaurant,
    Hostel
};

inline constexpr int kFacilityCount = 8;
inline constexpr int kMinFacilityLevel = 1;
inline constexpr int kMaxFacilityLevel = 20;

struct Facility {
    FacilityId id{FacilityId::Stadium};
    std::string name;
    int level{1};
    int condition{100};
    int capacity{};
};

// Infraestrutura do clube do usuario. O modulo nao possui dinheiro proprio:
// custos sao calculados aqui e cobrados pelo Game via Finance.
class FacilitiesSystem {
public:
    FacilitiesSystem() = default;

    void initialize(const Club& club, uint32_t seed);
    void initialize(const std::vector<Club>& clubs, uint16_t clubId, uint32_t seed);

    const std::vector<Facility>& facilities() const { return facilities_; }
    const Facility* find(FacilityId id) const;
    int levelOf(FacilityId id) const;
    int conditionOf(FacilityId id) const;
    static const char* facilityName(FacilityId id);

    // Upgrade: aplica `levels` niveis e cobra do orcamento informado.
    // Retorna false se os argumentos forem invalidos ou o custo exceder o
    // orcamento disponivel (nenhuma alteracao e feita nesse caso).
    long upgradeCost(FacilityId id, int levels) const;
    bool upgradeFacility(FacilityId id, int levels, long availableBudget);

    // Manutencao e operacao.
    long weeklyMaintenanceCost() const;
    long monthlyMaintenanceCost() const;
    long totalMonthlyCost() const;
    bool canFundMaintenance(long availableBudget) const;
    // Aplica o efeito do que foi pago: restauracao da condicao das
    // instalacoes conforme a proporcao entre o pago e o custo semanal.
    void applyMaintenance(long amountPaid);
    // Decaimento de condicao com o uso; chamado a cada semana do calendario.
    void advanceWeek(uint32_t seed);
    void recordTrainingUse(int players);
    void recordMatchDay(int attendance);

    // Consultas de impacto no jogo.
    int stadiumCapacity() const;
    long averageTicketPrice() const;
    long gateReceipt() const;
    long gateReceipt(int attendance) const;
    long matchDayRevenue() const;
    int trainingQuality() const;
    int medicalQuality() const;
    int academyQuality() const;
    // Pontos de potencial que a base ganha com a academia do clube.
    int academyPotentialBonus() const;
    // Percentual de reducao do risco de lesao (0..55).
    int injuryRiskReduction() const;
    // Percentual residual de risco de lesao (100 - reducao).
    int injuryRiskPercent() const;
    // Efeito sobre a moral do elenco (-10..+15).
    int moraleEffect() const;
    // Apoio do torcedor (0..100).
    int supporterSupport() const;
    int averageCondition() const;
    long totalSpent() const { return totalSpent_; }

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static FacilitiesSystem deserialize(const std::string& data);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::vector<Facility> facilities_;
    uint32_t seed_{1};
    long totalSpent_{};
    int weekCounter_{};
    int baseCapacity_{10000};
    int clubReputation_{50};
    Rng rng_{};

    void refreshStadiumCapacity();
    static long upgradeBaseCost(FacilityId id);
    static long weeklyBaseCost(FacilityId id);
    static long operatingBaseCost(FacilityId id);
    static int decayPerWeek(FacilityId id);
};

} // namespace fcm
