#include "market.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace fcm {

namespace {

uint32_t mix(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return value;
}

uint32_t hashCombine(uint32_t seed, uint32_t value) {
    return mix(seed ^ (value + 0x9e3779b9u + (seed << 6) + (seed >> 2)));
}

// PRNG deterministico e portavel (xorshift32).
struct Rng {
    explicit Rng(uint32_t seed) : state_(seed ? seed : 0x9e3779b9u) {}

    uint32_t next() {
        uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state_ = x;
        return x;
    }

    int range(int low, int high) {
        if (high <= low) return low;
        const uint32_t span = static_cast<uint32_t>(high - low) + 1u;
        return low + static_cast<int>(next() % span);
    }

    uint32_t state_{};
};

long clampPositive(long value) { return value > 0 ? value : 0; }

// Piso de valor de mercado do original (0x1388 = 5000, GetGenericMarketValuation).
constexpr long kMarketValueFloor = 5000;
// Teto semanal da media salarial usada para escalar o valor (200000/semana).
constexpr long kAverageWageWeeklyCap = 200000;
// Referencia de calibracao: media salarial anual de um elenco intermediario
// do port (salario ~ rating * 1000). O original usa outra escala monetaria.
constexpr double kReferenceAverageWage = 65000.0;

} // namespace

void TransferMarket::seed(std::vector<MarketPlayer> players,
                          std::vector<MarketClub> clubs, uint32_t seed) {
    players_ = std::move(players);
    clubs_ = std::move(clubs);
    listed_.clear();
    seed_ = seed ? seed : 1;
}

const MarketPlayer* TransferMarket::findPlayer(int playerId) const {
    for (const auto& player : players_) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

MarketPlayer* TransferMarket::findPlayer(int playerId) {
    for (auto& player : players_) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

const MarketClub* TransferMarket::findClub(uint16_t clubId) const {
    for (const auto& club : clubs_) {
        if (club.id == clubId) return &club;
    }
    return nullptr;
}

MarketClub* TransferMarket::findClub(uint16_t clubId) {
    for (auto& club : clubs_) {
        if (club.id == clubId) return &club;
    }
    return nullptr;
}

std::vector<MarketPlayer> TransferMarket::available() const {
    std::vector<MarketPlayer> result;
    result.reserve(players_.size());
    for (const auto& player : players_) {
        if (player.clubId == userClubId_) continue;
        if (listed_.count(player.id) != 0) continue;
        result.push_back(player);
    }
    return result;
}

long TransferMarket::clubReputation(uint16_t clubId) const {
    const auto* club = findClub(clubId);
    if (!club) return 50;
    return std::clamp(club->reputation, 1, 99);
}

long TransferMarket::valuation(const MarketPlayer& player) const {
    // Reproduz GetGenericMarketValuation (0x01075f34): faixas de base por
    // idade/rating/potencial, multiplicador com teto 1.3 e piso 5000, com o
    // valor final escalado pela media salarial do clube do jogador
    // (FinanceController::GetAverageWageForValuations, 0x00f3bd9c:
    // folha / ((elenco + 20) * 52), teto 200000 semanal).
    const int rating = std::clamp(player.rating, 1, 99);
    const int potential = player.potential > rating ? player.potential : rating;
    const int age = player.age > 0 ? player.age : 24;

    long base = 0;
    if (age < 22) {
        const int b = (rating + potential) / 2;
        if (b > 81) {
            base = 10000000L + static_cast<long>(b - 81) * 1000000L;
        } else if (b > 69) {
            base = 1000000L + static_cast<long>(b - 69) * 1000000L;
        } else if (b < 59) {
            base = static_cast<long>(b - 45) * 50000L;
        } else {
            base = std::max(10000L + static_cast<long>(b - 46) * 25000L, kMarketValueFloor);
        }
    } else if (rating > 69) {
        base = 1000000L + static_cast<long>(rating - 69) * 1000000L;
    } else if (rating >= 59) {
        base = std::max(10000L + static_cast<long>(rating - 46) * 25000L, kMarketValueFloor);
    } else {
        base = static_cast<long>(rating - 45) * 50000L;
    }

    // Multiplicador: jovens (ate 30) puxam pelo potencial; veteranos decaem
    // por (30 - idade). Teto 1.3 do literal pool do original.
    const int clubQuality = static_cast<int>(clubReputation(player.clubId));
    const double youthTerm = age <= 30 ? static_cast<double>(potential)
                                       : static_cast<double>(30 - age);
    double multiplier = 1.0 + 0.05 * ((rating + 2.0 * potential) / 3.0 - clubQuality) +
                        0.15 * youthTerm;
    multiplier = std::clamp(multiplier, 0.1, 1.3);

    // Media salarial do clube do jogador (com o amortecimento +20 do original).
    long bill = 0;
    int squadCount = 0;
    for (const auto& p : players_) {
        if (p.clubId != player.clubId) continue;
        bill += p.wage > 0 ? p.wage
                           : static_cast<long>(std::clamp(p.rating, 1, 99)) * 1000L;
        ++squadCount;
    }
    long averageWage = 0;
    if (squadCount > 0) {
        averageWage = std::min(bill / (static_cast<long>(squadCount) + 20L),
                               kAverageWageWeeklyCap * 52L);
    }
    const double wageFactor =
        std::clamp(static_cast<double>(averageWage) / kReferenceAverageWage, 0.25, 3.0);

    const double value = static_cast<double>(base) * multiplier * wageFactor;
    return std::max(static_cast<long>(value), kMarketValueFloor);
}

long TransferMarket::expectedWage(const MarketPlayer& player) const {
    long current = player.contract.annualWage > 0 ? player.contract.annualWage
                                                   : player.wage;
    if (current <= 0) current = static_cast<long>(std::clamp(player.rating, 1, 99)) * 1000L;
    const long marketWage = valuation(player) / 20L + 1000L;
    return std::max(current, marketWage);
}

TransferOffer TransferMarket::makeOffer(int playerId, uint16_t toClub,
                                        long fee, long wage) const {
    TransferOffer offer;
    offer.playerId = playerId;
    if (const auto* player = findPlayer(playerId)) offer.fromClub = player->clubId;
    offer.toClub = toClub;
    offer.fee = std::max(0L, fee);
    offer.annualWage = std::max(0L, wage);
    offer.season = season_;
    return offer;
}

TransferOffer TransferMarket::proposeTransfer(int playerId, uint16_t toClub,
                                              long fee, long wage) const {
    TransferOffer offer = makeOffer(playerId, toClub, fee, wage);
    offer.negotiationId = offerHash(offer);
    return offer;
}

TransferOffer TransferMarket::counterOffer(const TransferOffer& offer, long fee,
                                           long wage) const {
    TransferOffer counter;
    counter.playerId = offer.playerId;
    // Na contraproposta o comprador original passa a ser fromClub.
    counter.fromClub = offer.toClub;
    counter.toClub = offer.fromClub;
    counter.fee = std::max(0L, fee);
    counter.annualWage = std::max(0L, wage);
    counter.season = offer.season;
    counter.counterOffer = true;
    counter.negotiationId = hashCombine(offerHash(offer), 0x5bf03635u);
    return counter;
}

int TransferMarket::buyerRating(uint16_t clubId) const {
    int sum = 0;
    int count = 0;
    for (const auto& player : players_) {
        if (player.clubId == clubId) {
            sum += std::clamp(player.rating, 1, 99);
            ++count;
        }
    }
    return count > 0 ? sum / count : 50;
}

uint32_t TransferMarket::offerHash(const TransferOffer& offer) const {
    uint32_t hash = seed_;
    hash = hashCombine(hash, static_cast<uint32_t>(offer.playerId));
    hash = hashCombine(hash, offer.fromClub);
    hash = hashCombine(hash, offer.toClub);
    hash = hashCombine(hash, static_cast<uint32_t>(offer.fee));
    hash = hashCombine(hash, static_cast<uint32_t>(offer.annualWage));
    hash = hashCombine(hash, static_cast<uint32_t>(offer.season));
    hash = hashCombine(hash, offer.counterOffer ? 1u : 0u);
    return hash;
}

bool TransferMarket::clubCanAfford(const MarketClub& club, long fee,
                                   long wage) const {
    return fee >= 0 && wage >= 0 && fee <= club.budget && wage <= club.wageBudget;
}

OfferStatus TransferMarket::evaluate(const TransferOffer& offer) const {
    if (offer.counterOffer) {
        // fromClub = comprador original, toClub = clube dono do jogador
        const auto* player = findPlayer(offer.playerId);
        const auto* payer = findClub(offer.fromClub);
        const auto* seller = findClub(offer.toClub);
        if (!player || !payer || !seller) return OfferStatus::Rejected;
        if (player->clubId != offer.toClub) return OfferStatus::Rejected;
        if (payer->id == seller->id) return OfferStatus::Rejected;
        if (offer.fee < 0 || offer.annualWage < 0) return OfferStatus::Rejected;
        if (!clubCanAfford(*payer, offer.fee, offer.annualWage))
            return OfferStatus::Rejected;

        const long value = valuation(*player);
        const long ratio = value > 0 ? offer.fee * 100L / value : 0;
        if (ratio < 55) return OfferStatus::Rejected;
        if (ratio <= 105) return OfferStatus::Accepted;

        // Acima de 105% do valor o comprador ainda pode aceitar, com risco.
        int chance = 90 - static_cast<int>(ratio - 105);
        chance = std::clamp(chance, 5, 90);
        const uint32_t roll = offerHash(offer) % 100u;
        return roll < static_cast<uint32_t>(chance) ? OfferStatus::Accepted
                                                    : OfferStatus::Rejected;
    }

    const auto* player = findPlayer(offer.playerId);
    if (!player || offer.toClub == offer.fromClub) return OfferStatus::Rejected;
    if (player->clubId == userClubId_) return OfferStatus::Rejected;
    if (offer.fee < 0 || offer.annualWage < 0) return OfferStatus::Rejected;

    const auto* buyer = findClub(offer.toClub);
    const auto* seller = findClub(offer.fromClub);
    if (!buyer || !seller || buyer->id == seller->id) return OfferStatus::Rejected;
    if (!clubCanAfford(*buyer, offer.fee, offer.annualWage))
        return OfferStatus::Rejected;

    // Clausula de rescisao: o valor e obrigatorio, sem discusses.
    if (player->contract.releaseClause > 0 &&
        offer.fee >= player->contract.releaseClause) {
        return OfferStatus::Accepted;
    }

    const long value = valuation(*player);
    if (offer.fee >= value) return OfferStatus::Accepted;

    const long ratio = value > 0 ? offer.fee * 100L / value : 0;
    if (ratio < 55) return OfferStatus::Rejected;

    // Salario: o vendedor nao aceita proposta muito abaixo do que o jogador
    // ganha hoje e o comprador nao deve offers blindly um salario absurdo.
    const long currentWage = expectedWage(*player);
    if (offer.annualWage < currentWage / 2L) return OfferStatus::Rejected;
    if (offer.annualWage > currentWage * 4L + 5000L) return OfferStatus::Rejected;

    int strength = buyerRating(offer.toClub);
    strength = std::clamp(strength, 1, 99);
    int chance = (ratio - 55) * 3 + (strength - 50) / 3;
    if (offer.annualWage >= currentWage) chance += 5;
    // Vendedor com caixa apertado aceita propostas menores.
    if (seller->budget < 20000000L) chance += 8;
    chance = std::clamp(chance, 5, 95);
    const uint32_t roll = offerHash(offer) % 100u;
    return roll < static_cast<uint32_t>(chance) ? OfferStatus::Accepted
                                                : OfferStatus::Rejected;
}

bool TransferMarket::listPlayer(int playerId) {
    const auto* player = findPlayer(playerId);
    if (!player || player->clubId == userClubId_) return false;
    listed_.insert(playerId);
    return true;
}

bool TransferMarket::listPlayerForSale(int playerId) {
    if (!findPlayer(playerId)) return false;
    listed_.insert(playerId);
    return true;
}

bool TransferMarket::unlistPlayer(int playerId) {
    return listed_.erase(playerId) != 0;
}

bool TransferMarket::execute(const TransferOffer& offer) {
    if (evaluate(offer) != OfferStatus::Accepted) return false;

    // Em uma contraproposta os papeis de comprador/vendedor sao invertidos.
    const uint16_t buyerId = offer.counterOffer ? offer.fromClub : offer.toClub;
    const uint16_t sellerId = offer.counterOffer ? offer.toClub : offer.fromClub;

    auto* player = findPlayer(offer.playerId);
    auto* buyer = findClub(buyerId);
    auto* seller = findClub(sellerId);
    if (!player || !buyer || !seller) return false;

    if (!clubCanAfford(*buyer, offer.fee, offer.annualWage)) return false;
    if (player->clubId != sellerId) return false;

    buyer->budget -= offer.fee;
    buyer->wageBudget -= offer.annualWage;
    buyer->currentWageBill += offer.annualWage;
    seller->budget += offer.fee;
    seller->wageBudget = std::max(0L, seller->wageBudget - std::max(0L, player->wage));
    seller->currentWageBill = std::max(0L, seller->currentWageBill - player->wage);
    player->clubId = buyer->id;
    player->clubName = buyer->name;
    listed_.insert(player->id);
    return true;
}

bool TransferMarket::renewContract(int playerId, int years, long annualWage,
                                   long releaseClause) {
    auto* player = findPlayer(playerId);
    if (!player || years <= 0 || annualWage < 0 || releaseClause < 0) return false;
    player->contract.yearsRemaining = years;
    player->contract.annualWage = annualWage;
    player->contract.releaseClause = releaseClause;
    player->contractYearsLeft = years;
    player->wage = annualWage;
    return true;
}

bool TransferMarket::setReleaseClause(int playerId, long releaseClause) {
    auto* player = findPlayer(playerId);
    if (!player || releaseClause < 0) return false;
    player->contract.releaseClause = releaseClause;
    return true;
}

MarketPlayerContract TransferMarket::contractOf(int playerId) const {
    const auto* player = findPlayer(playerId);
    if (!player) return MarketPlayerContract{};
    MarketPlayerContract contract = player->contract;
    if (contract.yearsRemaining <= 0) contract.yearsRemaining = player->contractYearsLeft;
    if (contract.annualWage <= 0) contract.annualWage = player->wage;
    return contract;
}

TransferOffer TransferMarket::aiOfferFor(int playerId, uint16_t buyerClub,
                                         uint32_t seed) const {
    TransferOffer invalid;
    invalid.playerId = playerId;
    invalid.toClub = buyerClub;
    invalid.fee = -1;
    invalid.annualWage = -1;

    const auto* player = findPlayer(playerId);
    const auto* buyer = findClub(buyerClub);
    if (!player || !buyer) return invalid;
    if (player->clubId == buyerClub) return invalid;

    Rng rng(hashCombine(seed, static_cast<uint32_t>(playerId * 131u + buyerClub)));
    const long value = valuation(*player);
    const int spread = rng.range(-12, 15);
    long fee = value * (100L + spread) / 100L;
    fee = (fee / 1000L) * 1000L;
    long wage = fee / 20L + 1000L;

    if (!clubCanAfford(*buyer, fee, wage)) {
        // Tenta o valor exato sem margem.
        fee = value;
        wage = fee / 20L + 1000L;
        if (!clubCanAfford(*buyer, fee, wage)) return invalid;
    }

    return makeOffer(playerId, buyerClub, fee, wage);
}

std::vector<TransferOffer> TransferMarket::simulateWindow(uint32_t seed, int weeks) {
    std::vector<TransferOffer> completed;
    if (weeks <= 0) return completed;

    Rng rng(hashCombine(seed ? seed : seed_, static_cast<uint32_t>(season_ + 7919u)));

    // 1) Clubes da IA com caixa apertado colocam o melhor jogador a venda.
    for (const auto& club : clubs_) {
        if (club.id == userClubId_) continue;
        const bool tightCash = club.budget < 30000000L;
        const bool tightWages = club.wageBudget < 2000000L;
        if (!tightCash && !tightWages) continue;

        const MarketPlayer* best = nullptr;
        long bestValue = 0;
        for (const auto& player : players_) {
            if (player.clubId != club.id) continue;
            if (listed_.count(player.id) != 0) continue;
            const long value = valuation(player);
            if (value > bestValue) {
                bestValue = value;
                best = &player;
            }
        }
        if (best) listed_.insert(best->id);
    }

    // 2) Semanas de janela: clubes da IA compram os jogadores listados.
    for (int week = 0; week < weeks; ++week) {
        std::vector<int> candidates;
        for (const auto& player : players_) {
            if (listed_.count(player.id) == 0) continue;
            candidates.push_back(player.id);
        }
        if (candidates.empty()) break;

        for (int playerId : candidates) {
            const auto* player = findPlayer(playerId);
            if (!player) continue;
            const uint16_t sellerId = player->clubId;

            // Compradores candidatos: caixa suficiente e reputacao relevante.
            std::vector<uint16_t> buyers;
            std::vector<long> weights;
            long totalWeight = 0;
            for (const auto& club : clubs_) {
                if (club.id == sellerId) continue;
                if (club.id == userClubId_) continue;
                if (club.budget < 10000000L) continue;
                if (club.wageBudget < 1000000L) continue;
                buyers.push_back(club.id);
                const long weight = static_cast<long>(std::clamp(club.reputation, 1, 99));
                weights.push_back(weight);
                totalWeight += weight;
            }
            if (buyers.empty()) continue;

            // Sorteio ponderado pela reputacao do clube comprador.
            long pick = rng.range(1, static_cast<int>(totalWeight));
            std::size_t chosen = 0;
            for (std::size_t i = 0; i < buyers.size(); ++i) {
                pick -= weights[i];
                if (pick <= 0) {
                    chosen = i;
                    break;
                }
            }
            const uint16_t buyerId = buyers[chosen];
            const auto* buyer = findClub(buyerId);

            // Clubes mais reputados estao mais ativos na janela.
            const int chance = buyer ? 25 + std::clamp(buyer->reputation, 1, 99) / 2 : 40;
            if (rng.range(1, 100) > chance) continue;

            TransferOffer offer = aiOfferFor(playerId, buyerId, rng.next());
            if (offer.fee < 0) continue;
            if (evaluate(offer) != OfferStatus::Accepted) continue;
            if (!execute(offer)) continue;
            listed_.erase(playerId);
            completed.push_back(offer);
        }
    }

    return completed;
}

// --- Financas ----------------------------------------------------------------

void Finance::setBudget(long balance, long wageBudget) {
    balance_ = std::max(0L, balance);
    wageBudget_ = std::max(0L, wageBudget);
    wageBill_ = 0;
    ticketRevenue_ = 0;
    sponsorshipRevenue_ = 0;
    bonusRevenue_ = 0;
    otherRevenue_ = 0;
    transferSpend_ = 0;
    maintenanceSpend_ = 0;
    wageSpend_ = 0;
}

bool Finance::canAfford(long fee, long wage) const {
    return fee >= 0 && wage >= 0 && fee <= balance_ &&
           wageBill_ + wage <= wageBudget_;
}

bool Finance::payTransfer(long fee, long wage) {
    if (!canAfford(fee, wage)) return false;
    balance_ -= fee;
    wageBill_ += wage;
    return true;
}

void Finance::registerWage(long wage) {
    if (wage > 0) wageBill_ += wage;
}

void Finance::collectMatchRevenue(long revenue) {
    if (revenue > 0) {
        balance_ += revenue;
        otherRevenue_ += revenue;
    }
}

long Finance::ticketRevenue(long attendance, long averageTicketPrice, bool home) {
    const long people = clampPositive(attendance);
    const long price = clampPositive(averageTicketPrice);
    const long gross = people * price;
    if (home) return gross;
    // Fora de casa o clube visitante recebe apenas a cota de bilheteria.
    return gross * 35L / 100L;
}

long Finance::sponsorshipRevenue(long baseSponsorship, int performancePercent) {
    const long base = clampPositive(baseSponsorship);
    const int performance = std::clamp(performancePercent, 0, 100);
    return base * (50L + performance) / 100L;
}

long Finance::bonusRevenue(int goals, int assists, long goalBonus,
                           long assistBonus) {
    const long g = goals > 0 ? goals : 0;
    const long a = assists > 0 ? assists : 0;
    return g * clampPositive(goalBonus) + a * clampPositive(assistBonus);
}

void Finance::collectTicketRevenue(long revenue) {
    if (revenue > 0) {
        balance_ += revenue;
        ticketRevenue_ += revenue;
    }
}

void Finance::collectSponsorshipRevenue(long revenue) {
    if (revenue > 0) {
        balance_ += revenue;
        sponsorshipRevenue_ += revenue;
    }
}

void Finance::collectBonusRevenue(long revenue) {
    if (revenue > 0) {
        balance_ += revenue;
        bonusRevenue_ += revenue;
    }
}

bool Finance::payPlayerPurchase(long fee, long annualWage) {
    if (!payTransfer(fee, annualWage)) return false;
    transferSpend_ += clampPositive(fee);
    return true;
}

bool Finance::paySquadMaintenance(long cost) {
    if (cost < 0) return false;
    // A manutencao e paga mesmo sem caixa; o deficit e sinalizado por
    // inDeficit()/financialAlert().
    balance_ -= cost;
    maintenanceSpend_ += cost;
    return true;
}

bool Finance::payWeeklyWages(int weeks, long weeklyWageTotal) {
    if (weeks < 0 || weeklyWageTotal < 0) return false;
    const long amount = static_cast<long>(weeks) * weeklyWageTotal;
    balance_ -= amount;
    wageSpend_ += amount;
    return true;
}

bool Finance::payScheduledWages(int weeks) {
    if (weeks < 0) return false;
    const long weekly = (wageBill_ + 51L) / 52L;
    return payWeeklyWages(weeks, weekly);
}

void Finance::applyBalanceDelta(long delta) {
    balance_ += delta;
    if (delta > 0) otherRevenue_ += delta;
}

std::string Finance::financialAlert() const {
    std::string alert;
    if (balance_ < 0) {
        alert = "Deficit de " + std::to_string(-balance_) + " no caixa";
    }
    if (wageBill_ > wageBudget_) {
        if (!alert.empty()) alert += "; ";
        alert += "Folha salarial acima do teto";
    }
    return alert;
}

FinanceSnapshot Finance::snapshot() const {
    FinanceSnapshot snap;
    snap.balance = balance_;
    snap.wageBill = wageBill_;
    snap.wageBudget = wageBudget_;
    snap.ticketRevenue = ticketRevenue_;
    snap.sponsorshipRevenue = sponsorshipRevenue_;
    snap.bonusRevenue = bonusRevenue_;
    snap.otherRevenue = otherRevenue_;
    snap.transferSpend = transferSpend_;
    snap.maintenanceSpend = maintenanceSpend_;
    snap.wageSpend = wageSpend_;
    return snap;
}

} // namespace fcm
