#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

enum class ContractType {
    Professional,
    SemiProfessional,
    Amateur
};

enum class ContractStatus {
    Active,
    Expiring,
    Expired,
    Negotiation
};

// Rotulos em portugues para a interface.
std::string contractTypeLabel(ContractType type);
std::string contractStatusLabel(ContractStatus status);

// Contrato completo de um jogador.
struct PlayerContract {
    uint16_t playerId{};
    std::string playerName;
    uint16_t clubId{};
    long annualWage{};
    int yearsRemaining{};
    int expiresYear{};
    int expiresMonth{12};
    long clauseReleaseFee{};
    long signingBonus{};
    double agentFeePercent{5.0};
    bool isPreContract{};
    uint16_t preContractClubId{};
    ContractType contractType{ContractType::Professional};
    ContractStatus status{ContractStatus::Active};
    int monthsRemaining{};
    // 12, 6 ou 3 meses restantes; 0 fora da janela de alerta.
    int expiryWarningMonths{};
};

// Entrada neutra usada para criar contratos a partir de Player/MarketPlayer.
struct ContractPlayerData {
    uint16_t playerId{};
    std::string playerName;
    uint16_t clubId{};
    int rating{};
    int age{};
    int potential{};
    long value{};
    long knownWage{};
    int knownContractYears{};
    // Ano absoluto de término do contrato (Player::contractYear).
    int knownContractYear{};
};

// Resultado textual de uma negociação de renovação.
struct RenewalOutcome {
    bool accepted{};
    long counterWage{};
    int counterYears{};
    std::string message;
};

// Proposta de pré-contrato feita por um clube rival.
struct PreContractOffer {
    uint64_t offerId{};
    uint16_t playerId{};
    std::string playerName;
    uint16_t clubId{};
    long annualWage{};
    int years{};
    long signingBonus{};
    long releaseFee{};
    int expiresMonth{};
    std::string status;
};

class ContractSystem {
public:
    // Cria contratos para todo o elenco informado (elenco do usuário e mercado).
    void initialize(const std::vector<ContractPlayerData>& players,
                    uint32_t seed,
                    int currentYear = 2026,
                    int currentMonth = 7,
                    uint16_t userClubId = 0);

    // Adaptador genérico para Player/MarketPlayer sem depender de market.hpp.
    template <class T>
    static ContractPlayerData contractDataFrom(const T& source) {
        ContractPlayerData data;
        data.playerId = static_cast<uint16_t>(source.id);
        data.playerName = source.name;
        data.clubId = static_cast<uint16_t>(source.clubId);
        data.rating = source.rating;
        data.age = source.age;
        data.potential = source.potential > 0 ? source.potential : source.rating;
        if constexpr (requires { source.contractYear; }) {
            data.knownContractYear = source.contractYear;
        }
        if constexpr (requires { source.contractYearsLeft; }) {
            const int years = source.contractYearsLeft;
            if (years > data.knownContractYears) data.knownContractYears = years;
        }
        if constexpr (requires { source.contract.yearsRemaining; }) {
            const int years = source.contract.yearsRemaining;
            if (years > data.knownContractYears) data.knownContractYears = years;
        }
        if constexpr (requires { source.value; }) {
            data.value = source.value;
        }
        if constexpr (requires { source.wage; }) {
            data.knownWage = source.wage;
        }
        if constexpr (requires { source.contract.annualWage; }) {
            const long wage = source.contract.annualWage;
            if (wage > data.knownWage) data.knownWage = wage;
        }
        return data;
    }

    // Inicializa a partir de Player (elenco) e MarketPlayer (mercado).
    template <class SquadT, class MarketT>
    void initializeFrom(const std::vector<SquadT>& squad,
                        const std::vector<MarketT>& market,
                        uint32_t seed,
                        int currentYear = 2026,
                        int currentMonth = 7,
                        uint16_t userClubId = 0) {
        std::vector<ContractPlayerData> players;
        players.reserve(squad.size() + market.size());
        for (const SquadT& player : squad) players.push_back(contractDataFrom(player));
        for (const MarketT& player : market) {
            const ContractPlayerData data = contractDataFrom(player);
            bool duplicate = false;
            for (const ContractPlayerData& existing : players) {
                if (existing.playerId == data.playerId) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) players.push_back(data);
        }
        initialize(players, seed, currentYear, currentMonth, userClubId);
    }

    void setUserClub(uint16_t clubId) { userClubId_ = clubId; }
    uint16_t userClub() const { return userClubId_; }
    void setCurrentDate(int year, int month);

    const std::vector<PlayerContract>& contracts() const { return contracts_; }
    const PlayerContract* contractOf(uint16_t playerId) const;
    PlayerContract* contractOf(uint16_t playerId);
    std::vector<PlayerContract> contractsOfClub(uint16_t clubId) const;

    // Remuneração que o jogador espera receber (preço pedido).
    long expectedWage(uint16_t playerId) const;
    int ambitionOf(uint16_t playerId) const;

    RenewalOutcome negotiateRenewal(uint16_t playerId, long newWage, int newYears);
    const std::string& lastNegotiationMessage() const { return lastNegotiationMessage_; }

    // Proposta rival de pré-contrato, aceitável antes do fim do contrato.
    PreContractOffer generatePreContractOffer(uint16_t playerId, uint16_t rivalClubId);
    bool acceptPreContract(uint16_t playerId);
    bool rejectPreContract(uint16_t playerId);
    std::vector<PreContractOffer> preContractOffers() const;
    PreContractOffer pendingPreContract(uint16_t playerId) const;

    void advanceMonth(int month);
    void advanceSeason(int year);
    void advanceMonth() { advanceMonth(currentMonth_ + 1); }
    void advanceSeason() { advanceSeason(currentYear_ + 1); }
    std::vector<uint16_t> expiringPlayers() const;
    std::vector<uint16_t> expiringPlayers(int months) const;
    std::vector<uint16_t> expiredPlayers() const;
    std::vector<uint16_t> freeAgents() const { return expiredPlayers(); }

    // Consulta financeira para o módulo Finance.
    long totalAnnualWage() const;
    long totalMonthlyWage() const;
    long annualWageForClub(uint16_t clubId) const;
    long monthlyWageForClub(uint16_t clubId) const;
    std::unordered_map<uint16_t, long> wagesByClub() const;
    std::unordered_map<uint16_t, long> monthlyWagesByClub() const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static ContractSystem deserialize(const std::string& serialized);

private:
    struct PlayerProfile {
        uint16_t playerId{};
        uint16_t clubId{};
        int rating{};
        int age{};
        int potential{};
        long value{};
        int ambition{};
        long expectedWage{};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    PlayerContract* findContract(uint16_t playerId);
    const PlayerContract* findContract(uint16_t playerId) const;
    PlayerProfile* findProfile(uint16_t playerId);
    const PlayerProfile* findProfile(uint16_t playerId) const;
    PreContractOffer* findOffer(uint64_t offerId);
    PreContractOffer* findPendingOffer(uint16_t playerId);
    int monthsUntil(int year, int month) const;
    int contractYearsFor(const ContractPlayerData& player) const;
    long derivedWage(const ContractPlayerData& player);
    long derivedReleaseFee(const ContractPlayerData& player, long annualWage) const;
    int computeAmbition(const ContractPlayerData& player) const;
    ContractType contractTypeFor(const ContractPlayerData& player) const;
    void refreshStatus(PlayerContract& contract) const;
    void refreshExpectation(PlayerProfile& profile) const;

    std::vector<PlayerContract> contracts_;
    std::vector<PlayerProfile> profiles_;
    std::vector<PreContractOffer> offers_;
    Rng rng_;
    uint32_t seed_{1};
    uint16_t userClubId_{};
    int currentYear_{2026};
    int currentMonth_{7};
    uint64_t nextOfferId_{1};
    std::string lastNegotiationMessage_;
};

} // namespace fcm
