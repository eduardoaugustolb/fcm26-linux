#pragma once

// Módulo de gestão da comissão técnica do FCM26.
//
// Trabalha sobre o StaffDirectory carregado do CSD (técnicos reais do jogo) e
// sobre o MarketClub do usuário (budget / wageBudget). O módulo é autossuficiente:
// não depende de estado do Game e pode ser integrado em qualquer ponto.

#include <cstdint>
#include <string>
#include <vector>

#include "market.hpp"
#include "staff.hpp"

namespace fcm {

// Postos da comissão técnica. Manager representa o Manager/Head Coach.
enum class StaffPost {
    Manager = 0,
    AssistantManager = 1,
    Scout = 2,
    Physio = 3,
    SetPieceCoach = 4,
    GoalkeepingCoach = 5,
    YouthManager = 6,
    SportsScientist = 7,
};

constexpr int kStaffPostCount = 8;

// Número mínimo de pessoas na comissão para o clube ser considerado completo.
constexpr int kMinimumStaffRequired = 3;

const char* staffPostName(StaffPost post) noexcept;
// Efeito principal do posto (texto curto, usado na UI e no summary()).
const char* staffPostEffect(StaffPost post) noexcept;
// Quantas pessoas podem ocupar o posto simultaneamente.
int staffPostCapacity(StaffPost post) noexcept;
bool isStaffPostValid(StaffPost post) noexcept;
// Posto sugerido a partir do role bruto do CSD (desempate determinístico pelo id).
StaffPost suggestedPostFor(int rawRole, uint16_t candidateId) noexcept;
// Converte a habilidade bruta do CSD (0..100) para a escala interna 1..20.
int mapCsdSkill(int rawSkill) noexcept;

// Candidato disponível no mercado de técnicos (oriundo do CSD).
struct ClubStaffCandidate {
    int id{};                  // id estável (índice + 1 no StaffDirectory::all)
    std::string name;
    int skill{1};              // 1..20
    int rawSkill{};            // 0..100 (valor bruto do CSD)
    int rawRole{};             // role bruto do CSD
    uint16_t clubId{};         // kFreeAgentClubId = sem clube
    int contractYear{};        // ano de contrato no CSD (0 = desconhecido)
    bool available{true};
    StaffPost suggestedPost{StaffPost::AssistantManager};
};

// Técnico contratado, com o posto realmente ocupado.
struct ClubStaffMember {
    int id{};                  // id do candidato CSD
    std::string name;
    StaffPost post{StaffPost::AssistantManager};
    int skill{1};              // 1..20
    long salaryAnnual{};
    long signingOnFee{};
    int contractEndSeason{};   // temporada em que o contrato termina
    int seasonsAtClub{};
    int satisfaction{60};      // 0..100
    long salaryExpectation{};  // expectativa salarial do técnico
    bool renewalRequested{};
    uint16_t previousClubId{};
};

// Resultado de uma ação da comissão (contratar, dispensar, negociar).
struct StaffActionResult {
    bool success{false};
    long cost{};               // custo já debitado (fee / multa)
    std::string message;
    std::vector<std::string> warnings;
};

class ClubStaffManager {
public:
    // Carrega candidatos (técnicos sem clube do CSD + técnicos do clube do
    // usuário) e monta a comissão inicial a partir do CSD do clube.
    void initialize(const StaffDirectory& directory, const MarketClub& userClub,
                    uint32_t seed);

    // --- Candidatos --------------------------------------------------------
    const std::vector<ClubStaffCandidate>& candidates() const { return candidates_; }
    std::vector<ClubStaffCandidate> availableCandidates() const;
    std::vector<ClubStaffCandidate> availableCandidates(StaffPost post) const;
    const ClubStaffCandidate* candidate(int staffId) const;

    // --- Ações -------------------------------------------------------------
    // Contrata um candidato disponível, paga a signing-on fee e o aloca no posto.
    StaffActionResult hireCandidate(int staffId, StaffPost post);
    // Dispensa um técnico, calculando a multa (severance) e avisando se a
    // comissão ficar abaixo do mínimo.
    StaffActionResult dismissStaff(int staffId);
    // Negociação salarial: a diretoria/stakeholders aceitam ou recusam.
    StaffActionResult requestSalaryIncrease(int staffId, long annualSalary);
    // Renova o contrato por `years` temporadas, sujeito à aceitação da proposta.
    StaffActionResult renewContract(int staffId, int years, long annualSalary);
    // Início de temporada: pedidos de renovação e novas expectativas salariais.
    std::vector<std::string> newSeason(int season);
    // Avanço semanal: pequeno ajuste de satisfação e de registros de renovação.
    std::vector<std::string> advanceWeek();

    // --- Consultas ---------------------------------------------------------
    const std::vector<ClubStaffMember>& staff() const { return staff_; }
    const ClubStaffMember* findStaff(int staffId) const;
    int staffCount() const;
    int staffCount(StaffPost post) const;
    int filledPosts() const;
    bool hasPost(StaffPost post) const;

    long salaryAnnual(int staffId) const;
    long payrollTotal() const;
    long budget() const { return budget_; }
    long wageBudget() const { return wageBudget_; }
    bool payrollWithinBudget() const;
    long payrollOverage() const;
    long signingOnFeeFor(StaffPost post, int skill) const;
    long expectedSalaryFor(StaffPost post, int skill) const;

    int season() const { return season_; }
    uint16_t userClubId() const { return userClubId_; }
    std::vector<std::string> warnings() const;

    // --- Reputação e impacto no jogo --------------------------------------
    int staffReputation() const;
    int averageSatisfaction() const;
    int moraleEffect() const;               // efeito na moral do elenco (-20..20)
    int boardConfidenceEffect() const;      // efeito na confiança da diretoria
    int scoutingQuality() const;            // melhora a descoberta de jogadores
    int injuryRiskReduction() const;        // reduz risco de lesões (%)
    int trainingEffect() const;             // melhora o treino (pontos)
    int chemistryEffect() const;            // melhora a química do grupo
    int youthDevelopmentEffect() const;     // efeito no desenvolvimento da base
    int playerDevelopmentEffect() const;    // efeito no desenvolvimento dos jogadores
    int goalkeepingEffect() const;          // efeito nos goleiros
    int setPieceEffect() const;             // efeito em bolas paradas

    // --- Persistência e apresentação ---------------------------------------
    std::vector<std::string> summary() const;
    std::string serialize() const;
    static ClubStaffManager deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::vector<ClubStaffCandidate> candidates_;
    std::vector<ClubStaffMember> staff_;
    Rng rng_{};
    uint32_t seed_{1};
    int season_{1};
    uint16_t userClubId_{0};
    long budget_{};
    long wageBudget_{};
    int clubReputation_{50};

    ClubStaffCandidate* findCandidate(int staffId);
    const ClubStaffCandidate* findCandidate(int staffId) const;
    ClubStaffMember* findStaffMember(int staffId);
    const ClubStaffMember* findStaffMember(int staffId) const;
    void assignInitialStaff(const StaffDirectory& directory);
    long baseSalary(StaffPost post, int skill) const;
    void refreshRenewalRequests(int season);
};

} // namespace fcm
