#pragma once

#include <cstdint>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "market.hpp"

namespace fcm {

// Perfil do agente. Unknown representa um jogador sem representacao formal:
// existe um registro de agente para fins de bookkeeping, mas nenhuma
// negociacao real em nome do jogador.
enum class AgentSpecialization {
    Unknown,
    Basic,
    Standard,
    Mid,
    Elite
};

std::string agentSpecializationLabel(AgentSpecialization specialization);

// Agente que representa jogadores.
struct PlayerAgent {
    uint32_t agentId{};
    std::string name;
    std::string country;
    int influence{1}; // 1..20
    AgentSpecialization specialization{AgentSpecialization::Unknown};
    std::vector<int> clientsIds;
    int relationshipWithClub{0}; // -100..100
};

// Resultado de uma oferta apresentada ao agente do jogador.
enum class NegotiationResult {
    Accepted,
    Rejected,
    CounterOffer
};

std::string negotiationResultLabel(NegotiationResult result);

// Como o clube tratou o jogador (ou o agente). Afeta a relacao com o clube.
enum class ClubTreatment {
    RespectedContract,
    ShowedInterest,
    BrokePromise,
    Neglected
};

// Variacao de relacao aplicada por um tratamento.
int treatmentRelationshipDelta(ClubTreatment treatment);

// Dados minimos de um jogador usados para montar a distribuicao de agentes.
struct PlayerAgentInput {
    int id{};
    std::string name;
    int rating{};
    int age{23};
    long value{};
    uint16_t clubId{};
    std::string position;
    bool freeAgent{false};
};

// Negociacao aberta para um jogador.
struct TransferNegotiation {
    bool valid{};
    int playerId{};
    uint32_t agentId{};
    std::string agentName;
    uint16_t fromClub{};
    uint16_t toClub{};
    long playerValue{};
    long askingPrice{};
    double commissionPercent{};
    long commission{};
    long representationFee{};
    long signingOnFee{};
    std::string message;
};

// Resposta do agente a uma proposta.
struct OfferResponse {
    NegotiationResult result{NegotiationResult::Rejected};
    long counterValue{};
    long requiredValue{};
    int relationshipChange{};
    std::string message;
};

// Estado do jogador frente ao seu agente e ao clube.
struct AgentClient {
    int playerId{};
    std::string playerName;
    std::string position;
    int rating{};
    long value{};
    uint16_t clubId{};
    uint32_t agentId{};
    int relationship{}; // relacao do agente com o clube atual, -100..100
    int happiness{70};
    bool agentConsulted{true};
    bool recommendsNoRenewal{false};
    bool freeAgent{false};
    // Clubes que o agente do jogador livre esta tentando jogar.
    std::vector<uint16_t> targetClubs;
};

// Candidato a jogador livre oferecido por um agente.
struct FreeAgentCandidate {
    int playerId{};
    std::string playerName;
    std::string position;
    long askingPrice{};
    uint32_t agentId{};
    std::string agentName;
    std::vector<uint16_t> targetClubs;
};

// Sistema de agentes, representacao e negociacao.
class AgentSystem {
public:
    // Inicializacao principal a partir de jogadores do mercado.
    void initialize(const std::vector<MarketPlayer>& players,
                    const std::vector<MarketClub>& clubs,
                    uint32_t seed);

    // Inicializacao a partir de uma lista neutra de jogadores.
    void initialize(const std::vector<PlayerAgentInput>& players,
                    const std::vector<MarketClub>& clubs,
                    uint32_t seed);

    // Adaptador para elenco + mercado sem depender de tipos concretos.
    template <class SquadT, class MarketT>
    void initializeFrom(const std::vector<SquadT>& squad,
                        const std::vector<MarketT>& market,
                        const std::vector<MarketClub>& clubs,
                        uint32_t seed) {
        std::vector<PlayerAgentInput> inputs;
        inputs.reserve(squad.size() + market.size());
        for (const SquadT& player : squad) inputs.push_back(inputFrom(player));
        for (const MarketT& player : market) {
            PlayerAgentInput input = inputFrom(player);
            input.freeAgent = input.clubId == 0;
            inputs.push_back(input);
        }
        initialize(inputs, clubs, seed);
    }

    void setUserClub(uint16_t clubId) { userClubId_ = clubId; }
    uint16_t userClub() const { return userClubId_; }

    const std::vector<PlayerAgent>& agents() const { return agents_; }
    const std::vector<AgentClient>& clients() const { return clients_; }

    const PlayerAgent* agentById(uint32_t agentId) const;
    const PlayerAgent* agentOf(int playerId) const;
    const AgentClient* clientOf(int playerId) const;
    AgentClient* clientOf(int playerId);
    std::vector<AgentClient> clientsOfAgent(uint32_t agentId) const;
    std::vector<PlayerAgent> keyAgents() const;

    // true somente quando o jogador tem agente de verdade (nao Unknown).
    bool hasAgent(int playerId) const;
    std::string representationLabel(int playerId) const;

    // Custos: comissao sobre a transferencia, taxa de representacao e o custo
    // de assinar (contratar) um agente para o jogador.
    double commissionPercentOf(int playerId) const;
    // Sobrescreve a comissao padrao do agente (ex.: agentFeePercent vindo do
    // modulo de contratos). Valores <= 0 removem a sobrescrita.
    bool setContractCommission(int playerId, double percent);
    long commissionFor(int playerId, long transferValue) const;
    long representationFee(int playerId) const;
    long signingOnFee(int playerId) const;
    long totalCostForTransfer(int playerId, long transferValue) const;

    // Negociacao.
    long askingPriceFor(int playerId) const;
    TransferNegotiation initiateTransfer(int playerId, uint16_t fromClub, uint16_t toClub);
    OfferResponse negotiateOffer(int playerId, long offerValue);
    OfferResponse negotiateOffer(int playerId, long offerValue, uint16_t offeringClub);

    // Relacao com o clube e tratamento do jogador.
    int relationshipWithClub(int playerId, uint16_t clubId) const;
    int recordTreatment(int playerId, uint16_t clubId, ClubTreatment treatment);

    // Atitude do jogador e conflito entre agente e clube.
    int playerHappiness(int playerId) const;
    bool isPlayerHappy(int playerId) const;
    bool consultAgent(int playerId);
    // Marca se o clube mantém o agente no circuito. Quando o agente não é
    // consultado o jogador fica insatisfeito.
    bool setAgentConsulted(int playerId, bool consulted);
    bool agentRecommendsNoRenewal(int playerId) const;
    bool recommendNonRenewal(int playerId);
    bool renewalRecommended(int playerId) const;

    // Free agents: os agentes procuram clubes e mantem listas de candidatos.
    std::vector<FreeAgentCandidate> freeAgentCandidates() const;
    std::vector<FreeAgentCandidate> freeAgentCandidates(const std::string& position,
                                                         long maxPrice) const;
    bool seekClubForFreeAgent(int playerId, uint16_t clubId);
    bool isFreeAgent(int playerId) const;

    // Registro de comissoes efetivamente pagas/recebidas pelos clubes.
    long clubCommissionPaid(uint16_t clubId) const;
    long clubCommissionReceived(uint16_t clubId) const;
    void recordTransferCompleted(int playerId, uint16_t fromClub, uint16_t toClub, long fee);

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static AgentSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct PendingNegotiation {
        uint16_t fromClub{};
        uint16_t toClub{};
        long askingPrice{};
    };

    static uint64_t mix(uint64_t value);

    template <class T>
    static PlayerAgentInput inputFrom(const T& source) {
        PlayerAgentInput input;
        input.id = static_cast<int>(source.id);
        input.name = source.name;
        input.rating = source.rating;
        if constexpr (requires { source.clubId; }) {
            input.clubId = static_cast<uint16_t>(source.clubId);
        }
        if constexpr (requires { source.age; }) input.age = source.age;
        if constexpr (requires { source.value; }) input.value = source.value;
        if constexpr (requires { source.position; }) {
            if constexpr (std::is_same_v<std::decay_t<decltype(source.position)>, std::string>) {
                input.position = source.position;
            } else if constexpr (requires { positionName(source.position); }) {
                input.position = positionName(source.position);
            } else if constexpr (std::is_enum_v<std::decay_t<decltype(source.position)>>) {
                input.position = std::to_string(static_cast<int>(source.position));
            }
        }
        if (input.value <= 0) input.value = estimateValue(input.rating, input.age);
        return input;
    }

    static long estimateValue(int rating, int age);
    static long deriveValue(const PlayerAgentInput& player);

    AgentSpecialization chooseSpecialization(const PlayerAgentInput& player,
                                             uint32_t roll) const;
    PlayerAgent& createAgent(AgentSpecialization specialization, const PlayerAgentInput& player);
    void assignAgent(AgentClient& client, const PlayerAgentInput& player);
    void assignFreeAgent(AgentClient& client, const PlayerAgentInput& player);
    void refreshAgentRelationship(PlayerAgent& agent) const;

    AgentClient* findClient(int playerId);
    const AgentClient* findClient(int playerId) const;
    PlayerAgent* findAgent(uint32_t agentId);
    const PlayerAgent* findAgent(uint32_t agentId) const;

    uint64_t relationshipKey(uint32_t agentId, uint16_t clubId) const;
    void setRelationship(uint32_t agentId, uint16_t clubId, int value);
    void syncClientRelationship(AgentClient& client);

    std::vector<PlayerAgent> agents_;
    std::vector<AgentClient> clients_;
    std::unordered_map<int, std::size_t> clientIndex_;
    std::vector<MarketClub> clubs_;
    std::unordered_map<uint64_t, int> relationships_;
    std::unordered_map<int, PendingNegotiation> pending_;
    std::unordered_map<uint16_t, long> commissionsPaid_;
    std::unordered_map<uint16_t, long> commissionsReceived_;
    std::unordered_map<int, double> contractCommission_;
    Rng rng_;
    uint32_t seed_{1};
    uint16_t userClubId_{0};
    uint32_t nextAgentId_{1};
};

} // namespace fcm
