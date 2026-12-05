#pragma once

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace fcm {

// Termos contratuais de um jogador. Todos os campos possuem defaults seguros:
// um contrato sem dados explicitos e sem liberacao contratual.
struct MarketPlayerContract {
    int yearsRemaining{};
    long annualWage{};
    long releaseClause{};
};

struct MarketPlayer {
    int id{};
    std::string name;
    int rating{};
    int age{};
    uint16_t clubId{};
    std::string clubName;
    long value{};
    long wage{};
    int contractYearsLeft{};

    // Campos aditivos (preenchidos opcionalmente pelo Game).
    // potential == 0 significa "usar o rating atual".
    int potential{};
    std::string position;
    int reputation{50};
    MarketPlayerContract contract{};
};

struct MarketClub {
    uint16_t id{};
    std::string name;
    long budget{};
    long wageBudget{};

    // Campos aditivos.
    int reputation{50};
    long currentWageBill{};
};

struct TransferOffer {
    int playerId{};
    uint16_t fromClub{};
    uint16_t toClub{};
    long fee{};
    long annualWage{};
    int season{};

    // Campos aditivos para negociacao.
    // Em uma contraproposta, fromClub passa a ser o clube comprador que faz a
    // oferta e toClub o clube que detem o jogador.
    bool counterOffer{};
    uint64_t negotiationId{};
};

enum class OfferStatus { Pending, Accepted, Rejected, Expired };

class TransferMarket {
public:
    void seed(std::vector<MarketPlayer> players, std::vector<MarketClub> clubs, uint32_t seed);

    std::vector<MarketPlayer> available() const;
    long valuation(const MarketPlayer& player) const;
    TransferOffer makeOffer(int playerId, uint16_t toClub, long fee, long wage) const;
    OfferStatus evaluate(const TransferOffer& offer) const;
    bool execute(const TransferOffer& offer);

    // O user's club is not a market source. It defaults to club id zero.
    void setUserClub(uint16_t clubId) { userClubId_ = clubId; }
    uint16_t userClub() const { return userClubId_; }
    void setSeason(int season) { season_ = season; }
    int season() const { return season_; }

    // Listing is explicit so the caller can decide which squad members are
    // offered to other clubs.
    bool listPlayer(int playerId);
    // API aditiva: permite colocar qualquer jogador a venda, inclusive
    // jogadores do clube do usuario (listPlayer mantem a regra antiga).
    bool listPlayerForSale(int playerId);
    bool unlistPlayer(int playerId);
    bool isListed(int playerId) const { return listed_.count(playerId) != 0; }

    const std::vector<MarketPlayer>& players() const { return players_; }
    const std::vector<MarketClub>& clubs() const { return clubs_; }

    // --- API aditiva: negociacao -------------------------------------------
    // Cria uma proposta do clube comprador para o dono do jogador.
    TransferOffer proposeTransfer(int playerId, uint16_t toClub, long fee,
                                  long wage) const;
    // Cria a contraproposta do clube vendedor (o comprador original passa a
    // ser fromClub e o vendedor toClub).
    TransferOffer counterOffer(const TransferOffer& offer, long fee,
                                long wage) const;
    // Proposta usada pela IA para comprar listados respeitando orcamento e teto
    // salarial. Retorna uma oferta invalida (fee/wage negativos) se nao houver
    // capacidade financeira.
    TransferOffer aiOfferFor(int playerId, uint16_t buyerClub,
                             uint32_t seed) const;

    // --- API aditiva: contratos --------------------------------------------
    bool renewContract(int playerId, int years, long annualWage,
                       long releaseClause);
    bool setReleaseClause(int playerId, long releaseClause);
    MarketPlayerContract contractOf(int playerId) const;

    // --- API aditiva: janela de transferencias ------------------------------
    // Simula semanas de janela: clubes da IA compram listados e clubes com
    // orcamento apertado colocam jogadores para venda. Retorna as propostas
    // efetivamente concluidas (executadas).
    std::vector<TransferOffer> simulateWindow(uint32_t seed, int weeks);

private:
    const MarketPlayer* findPlayer(int playerId) const;
    MarketPlayer* findPlayer(int playerId);
    const MarketClub* findClub(uint16_t clubId) const;
    MarketClub* findClub(uint16_t clubId);
    int buyerRating(uint16_t clubId) const;
    uint32_t offerHash(const TransferOffer& offer) const;
    long expectedWage(const MarketPlayer& player) const;
    long clubReputation(uint16_t clubId) const;
    bool clubCanAfford(const MarketClub& club, long fee, long wage) const;

    std::vector<MarketPlayer> players_;
    std::vector<MarketClub> clubs_;
    std::unordered_set<int> listed_;
    uint32_t seed_{1};
    uint16_t userClubId_{0};
    int season_{0};
};

struct FinanceSnapshot {
    long balance{};
    long wageBill{};
    long wageBudget{};
    long ticketRevenue{};
    long sponsorshipRevenue{};
    long bonusRevenue{};
    long otherRevenue{};
    long transferSpend{};
    long maintenanceSpend{};
    long wageSpend{};
};

class Finance {
public:
    void setBudget(long balance, long wageBudget);
    long balance() const { return balance_; }
    long wageBill() const { return wageBill_; }
    long wageBudget() const { return wageBudget_; }
    bool canAfford(long fee, long wage) const;
    bool payTransfer(long fee, long wage);
    void registerWage(long wage);
    void collectMatchRevenue(long revenue);

    // --- API aditiva: receitas ---------------------------------------------
    // Bilheteria: jogos em casa ficam com 100% da bilheteria, jogos fora ficam
    // com a cota de receita do clube visitante (35%).
    static long ticketRevenue(long attendance, long averageTicketPrice,
                              bool home);
    // Patrocinio por performance: performancePercent em 0..100.
    static long sponsorshipRevenue(long baseSponsorship, int performancePercent);
    // Bonus por gol/assistencia.
    static long bonusRevenue(int goals, int assists, long goalBonus,
                              long assistBonus);
    void collectTicketRevenue(long revenue);
    void collectSponsorshipRevenue(long revenue);
    void collectBonusRevenue(long revenue);

    // --- API aditiva: despesas ---------------------------------------------
    // Compra de jogador: usa a mesma trava de orcamento de payTransfer.
    bool payPlayerPurchase(long fee, long annualWage);
    // Manutencao de elenco (academia, fisio, staff, etc.).
    bool paySquadMaintenance(long cost);
    // Salarios: debita do saldo e pode gerar deficit (o alerta e exposto por
    // inDeficit()/financialAlert()).
    bool payWeeklyWages(int weeks, long weeklyWageTotal);
    // Usa o wageBill registrado como custo anual e debita por semana (1/52).
    bool payScheduledWages(int weeks);
    // Ajuste generico de saldo (positivo credita, negativo debita).
    void applyBalanceDelta(long delta);

    // --- API aditiva: diagnostico ------------------------------------------
    bool inDeficit() const { return balance_ < 0; }
    long deficit() const { return balance_ < 0 ? -balance_ : 0; }
    bool wageBudgetExceeded() const { return wageBill_ > wageBudget_; }
    std::string financialAlert() const;
    FinanceSnapshot snapshot() const;

private:
    long balance_{};
    long wageBudget_{};
    long wageBill_{};
    long ticketRevenue_{};
    long sponsorshipRevenue_{};
    long bonusRevenue_{};
    long otherRevenue_{};
    long transferSpend_{};
    long maintenanceSpend_{};
    long wageSpend_{};
};

} // namespace fcm
