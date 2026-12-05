#include "contracts.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_CONTRACTS_V1";

const char* contractTypeName(ContractType type) {
    switch (type) {
    case ContractType::Professional: return "Profissional";
    case ContractType::SemiProfessional: return "Semiprofissional";
    case ContractType::Amateur: return "Amador";
    }
    return "Profissional";
}

} // namespace

std::string contractTypeLabel(ContractType type) {
    return contractTypeName(type);
}

std::string contractStatusLabel(ContractStatus status) {
    switch (status) {
    case ContractStatus::Active: return "Ativo";
    case ContractStatus::Expiring: return "Vencendo";
    case ContractStatus::Expired: return "Expirado";
    case ContractStatus::Negotiation: return "Em negociação";
    }
    return "Ativo";
}

namespace {


bool contractTypeFromName(const std::string& name, ContractType& type) {
    if (name == "Profissional") {
        type = ContractType::Professional;
        return true;
    }
    if (name == "Semiprofissional") {
        type = ContractType::SemiProfessional;
        return true;
    }
    if (name == "Amador") {
        type = ContractType::Amateur;
        return true;
    }
    return false;
}

const char* contractStatusName(ContractStatus status) {
    switch (status) {
    case ContractStatus::Active: return "Ativo";
    case ContractStatus::Expiring: return "Vencendo";
    case ContractStatus::Expired: return "Expirado";
    case ContractStatus::Negotiation: return "Em negociação";
    }
    return "Ativo";
}

bool contractStatusFromName(const std::string& name, ContractStatus& status) {
    if (name == "Ativo") {
        status = ContractStatus::Active;
        return true;
    }
    if (name == "Vencendo") {
        status = ContractStatus::Expiring;
        return true;
    }
    if (name == "Expirado") {
        status = ContractStatus::Expired;
        return true;
    }
    if (name == "Em negociação") {
        status = ContractStatus::Negotiation;
        return true;
    }
    return false;
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped += ch; break;
        }
    }
    return escaped;
}

std::string unescapeField(const std::string& value) {
    std::string unescaped;
    unescaped.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            unescaped += value[i];
            continue;
        }
        ++i;
        switch (value[i]) {
        case '\\': unescaped += '\\'; break;
        case 'p': unescaped += '|'; break;
        case 'n': unescaped += '\n'; break;
        case 'r': unescaped += '\r'; break;
        case 't': unescaped += '\t'; break;
        default:
            unescaped += '\\';
            unescaped += value[i];
            break;
        }
    }
    return unescaped;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            fields.push_back(current);
            current.clear();
            continue;
        }
        if (line[i] == '\\' && i + 1 < line.size()) {
            current += line[i++];
        }
        current += line[i];
    }
    fields.push_back(current);
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseLong(const std::string& text, long& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseUint64(const std::string& text, uint64_t& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "1") {
        value = true;
        return true;
    }
    if (text == "0") {
        value = false;
        return true;
    }
    return false;
}

std::string formatDouble(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2) << value;
    return stream.str();
}

bool parseDouble(const std::string& text, double& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

} // namespace

uint32_t ContractSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int ContractSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

PlayerContract* ContractSystem::findContract(uint16_t playerId) {
    for (PlayerContract& contract : contracts_) {
        if (contract.playerId == playerId) return &contract;
    }
    return nullptr;
}

const PlayerContract* ContractSystem::findContract(uint16_t playerId) const {
    for (const PlayerContract& contract : contracts_) {
        if (contract.playerId == playerId) return &contract;
    }
    return nullptr;
}

ContractSystem::PlayerProfile* ContractSystem::findProfile(uint16_t playerId) {
    for (PlayerProfile& profile : profiles_) {
        if (profile.playerId == playerId) return &profile;
    }
    return nullptr;
}

const ContractSystem::PlayerProfile* ContractSystem::findProfile(uint16_t playerId) const {
    for (const PlayerProfile& profile : profiles_) {
        if (profile.playerId == playerId) return &profile;
    }
    return nullptr;
}

PreContractOffer* ContractSystem::findOffer(uint64_t offerId) {
    for (PreContractOffer& offer : offers_) {
        if (offer.offerId == offerId) return &offer;
    }
    return nullptr;
}

PreContractOffer* ContractSystem::findPendingOffer(uint16_t playerId) {
    for (PreContractOffer& offer : offers_) {
        if (offer.playerId == playerId && offer.status == "Pendente") return &offer;
    }
    return nullptr;
}

int ContractSystem::monthsUntil(int year, int month) const {
    return (year - currentYear_) * 12 + (month - currentMonth_);
}

int ContractSystem::contractYearsFor(const ContractPlayerData& player) const {
    if (player.knownContractYears > 0) {
        return std::clamp(player.knownContractYears, 1, 5);
    }
    const int age = player.age > 0 ? player.age : 23;
    if (age <= 21) return 4;
    if (age <= 25) return 3;
    if (age <= 29) return 3;
    if (age <= 32) return 2;
    return 1;
}

long ContractSystem::derivedWage(const ContractPlayerData& player) {
    const int rating = std::clamp(player.rating, 30, 95);
    const int potential = std::clamp(player.potential > 0 ? player.potential : rating, rating, 99);
    const int age = player.age > 0 ? player.age : 23;

    long base = static_cast<long>(rating) * 1200L;
    double factor = 1.0;
    if (age <= 20) factor *= 0.85;
    else if (age <= 24) factor *= 1.0;
    else if (age <= 29) factor *= 1.08;
    else if (age <= 33) factor *= 0.9;
    else factor *= 0.7;
    factor *= 1.0 + std::min(0.30, (potential - rating) * 0.02);
    factor *= 0.96 + static_cast<double>(rng_.range(0, 8)) / 100.0;

    long wage = static_cast<long>(static_cast<double>(base) * factor);
    return std::max(1000L, wage);
}

long ContractSystem::derivedReleaseFee(const ContractPlayerData& player, long annualWage) const {
    long fee = 0;
    if (player.value > 0) {
        fee = static_cast<long>(static_cast<double>(player.value) * 1.2);
    } else {
        const int rating = std::clamp(player.rating, 30, 95);
        fee = annualWage * (6L + rating / 6L);
    }
    return std::max(fee, annualWage * 2L);
}

int ContractSystem::computeAmbition(const ContractPlayerData& player) const {
    const int rating = std::clamp(player.rating, 30, 95);
    const int potential = std::clamp(player.potential > 0 ? player.potential : rating, rating, 99);
    const int age = player.age > 0 ? player.age : 23;
    int ambition = (potential - rating) * 4 + rating / 3;
    if (age <= 21) ambition += 8;
    if (age >= 31) ambition -= 12;
    return std::clamp(ambition, 0, 60);
}

ContractType ContractSystem::contractTypeFor(const ContractPlayerData& player) const {
    const int rating = std::clamp(player.rating, 30, 95);
    const int age = player.age > 0 ? player.age : 23;
    if (rating >= 72 || age <= 21) return ContractType::Professional;
    if (rating >= 58) return ContractType::SemiProfessional;
    return ContractType::Amateur;
}

void ContractSystem::refreshExpectation(PlayerProfile& profile) const {
    const PlayerContract* contract = findContract(profile.playerId);
    long base = contract ? contract->annualWage : 0;
    if (base <= 0) {
        const int rating = std::clamp(profile.rating, 30, 95);
        base = static_cast<long>(rating) * 1200L;
    }
    double factor = 1.0 + profile.ambition / 100.0;
    if (profile.age >= 32) factor *= 0.85;
    if (profile.age <= 21) factor *= 0.95;
    profile.expectedWage = std::max(1000L, static_cast<long>(static_cast<double>(base) * factor));
}

void ContractSystem::refreshStatus(PlayerContract& contract) const {
    if (contract.status == ContractStatus::Expired) return;
    if (contract.monthsRemaining <= 0) {
        contract.status = ContractStatus::Expired;
        contract.yearsRemaining = 0;
        contract.expiryWarningMonths = 0;
        return;
    }
    if (contract.status == ContractStatus::Negotiation && contract.isPreContract) return;
    if (contract.monthsRemaining <= 12) {
        contract.status = ContractStatus::Expiring;
        if (contract.monthsRemaining <= 3) contract.expiryWarningMonths = 3;
        else if (contract.monthsRemaining <= 6) contract.expiryWarningMonths = 6;
        else contract.expiryWarningMonths = 12;
        return;
    }
    contract.status = ContractStatus::Active;
    contract.expiryWarningMonths = 0;
}

void ContractSystem::initialize(const std::vector<ContractPlayerData>& players,
                                uint32_t seed,
                                int currentYear,
                                int currentMonth,
                                uint16_t userClubId) {
    contracts_.clear();
    profiles_.clear();
    offers_.clear();
    lastNegotiationMessage_.clear();
    seed_ = seed;
    currentYear_ = currentYear;
    currentMonth_ = currentMonth;
    userClubId_ = userClubId;
    nextOfferId_ = 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const ContractPlayerData& data : players) {
        if (data.playerId == 0) continue;
        if (findContract(data.playerId)) continue;

        PlayerContract contract;
        contract.playerId = data.playerId;
        contract.playerName = data.playerName;
        contract.clubId = data.clubId;
        contract.contractType = contractTypeFor(data);
        contract.annualWage = data.knownWage > 0 ? data.knownWage : derivedWage(data);
        contract.clauseReleaseFee = derivedReleaseFee(data, contract.annualWage);
        contract.signingBonus = std::max(1L, contract.annualWage * (10 + rng_.range(0, 20)) / 100L);
        contract.agentFeePercent = 5.0 + static_cast<double>(rng_.range(0, 100)) / 10.0;

        const int years = contractYearsFor(data);
        contract.yearsRemaining = years;
        contract.expiresYear = currentYear_ + years;
        contract.expiresMonth = 12;
        if (data.knownContractYear > currentYear_) {
            contract.expiresYear = data.knownContractYear;
            contract.yearsRemaining = std::max(1, data.knownContractYear - currentYear_);
        }
        contract.monthsRemaining = monthsUntil(contract.expiresYear, contract.expiresMonth);
        if (contract.monthsRemaining <= 0) {
            contract.monthsRemaining = years * 12;
            contract.expiresYear = currentYear_ + years;
        }
        refreshStatus(contract);
        contracts_.push_back(contract);

        PlayerProfile profile;
        profile.playerId = data.playerId;
        profile.clubId = data.clubId;
        profile.rating = data.rating;
        profile.age = data.age;
        profile.potential = data.potential > 0 ? data.potential : data.rating;
        profile.value = data.value;
        profile.ambition = computeAmbition(data);
        refreshExpectation(profile);
        profiles_.push_back(profile);
    }
}

void ContractSystem::setCurrentDate(int year, int month) {
    currentYear_ = year;
    currentMonth_ = month;
}

const PlayerContract* ContractSystem::contractOf(uint16_t playerId) const {
    return findContract(playerId);
}

PlayerContract* ContractSystem::contractOf(uint16_t playerId) {
    return findContract(playerId);
}

std::vector<PlayerContract> ContractSystem::contractsOfClub(uint16_t clubId) const {
    std::vector<PlayerContract> result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.clubId == clubId) result.push_back(contract);
    }
    return result;
}

long ContractSystem::expectedWage(uint16_t playerId) const {
    const PlayerProfile* profile = findProfile(playerId);
    return profile ? profile->expectedWage : 0;
}

int ContractSystem::ambitionOf(uint16_t playerId) const {
    const PlayerProfile* profile = findProfile(playerId);
    return profile ? profile->ambition : 0;
}

RenewalOutcome ContractSystem::negotiateRenewal(uint16_t playerId, long newWage, int newYears) {
    RenewalOutcome outcome;
    PlayerContract* contract = findContract(playerId);
    const PlayerProfile* profile = findProfile(playerId);
    if (!contract || !profile) {
        outcome.message = "Jogador sem contrato localizado";
        lastNegotiationMessage_ = outcome.message;
        return outcome;
    }
    if (contract->status == ContractStatus::Expired) {
        outcome.message = contract->playerName + ": contrato expirado, contratação livre";
        lastNegotiationMessage_ = outcome.message;
        return outcome;
    }
    if (newYears <= 0) newYears = 1;
    if (newYears > 5) newYears = 5;

    // O jogador exige mais por contratos curtos.
    double durationFactor = 3.0 / static_cast<double>(newYears);
    durationFactor = std::clamp(durationFactor, 0.75, 2.0);
    long askingPrice = static_cast<long>(static_cast<double>(profile->expectedWage) * durationFactor);
    askingPrice = std::max(askingPrice, 1000L);
    outcome.counterWage = askingPrice;
    outcome.counterYears = newYears;

    // Contrato perto do fim dá poder de negociação ao clube.
    double threshold = 1.0;
    if (contract->monthsRemaining <= 6) threshold = 0.75;
    else if (contract->monthsRemaining <= 12) threshold = 0.85;
    threshold += profile->ambition / 300.0;

    if (newYears < 2 && profile->age <= 23) threshold += 0.15;

    if (newWage < 0) newWage = 0;
    const double offeredRatio = static_cast<double>(newWage) / static_cast<double>(askingPrice);

    if (offeredRatio >= threshold) {
        contract->annualWage = newWage;
        contract->yearsRemaining = newYears;
        contract->expiresYear = currentYear_ + newYears;
        contract->expiresMonth = 12;
        contract->monthsRemaining = newYears * 12;
        contract->signingBonus = std::max(1L, newWage * (10 + rng_.range(0, 20)) / 100L);
        contract->clauseReleaseFee = std::max(contract->clauseReleaseFee, newWage * 4L);
        contract->isPreContract = false;
        contract->preContractClubId = 0;
        contract->status = ContractStatus::Active;
        contract->expiryWarningMonths = 0;
        outcome.accepted = true;
        outcome.message = contract->playerName + " aceita a renovação por " + std::to_string(newWage) +
                          " por " + std::to_string(newYears) + " ano(s)";
        lastNegotiationMessage_ = outcome.message;
        return outcome;
    }

    outcome.accepted = false;
    outcome.message = contract->playerName + " rejeita: salário abaixo da expectativa. Preço pedido: " +
                      std::to_string(askingPrice);
    lastNegotiationMessage_ = outcome.message;
    return outcome;
}

PreContractOffer ContractSystem::generatePreContractOffer(uint16_t playerId, uint16_t rivalClubId) {
    PreContractOffer offer;
    PlayerContract* contract = findContract(playerId);
    const PlayerProfile* profile = findProfile(playerId);
    if (!contract || !profile) return offer;

    offer.offerId = nextOfferId_++;
    offer.playerId = playerId;
    offer.playerName = contract->playerName;
    offer.clubId = rivalClubId;
    offer.years = std::clamp(3 + rng_.range(0, 2), 2, 5);
    offer.annualWage = static_cast<long>(static_cast<double>(profile->expectedWage) * 1.15);
    offer.annualWage = std::max(offer.annualWage, contract->annualWage + 1L);
    offer.signingBonus = std::max(1L, offer.annualWage * (15 + rng_.range(0, 15)) / 100L);
    offer.releaseFee = std::max(contract->clauseReleaseFee, offer.annualWage * 8L);
    offer.expiresMonth = currentMonth_ + 6;
    offer.status = "Pendente";
    offers_.push_back(offer);
    lastNegotiationMessage_ = offer.playerName + ": pré-contrato ofertado por um clube rival";
    return offer;
}

bool ContractSystem::acceptPreContract(uint16_t playerId) {
    PreContractOffer* offer = findPendingOffer(playerId);
    PlayerContract* contract = findContract(playerId);
    if (!offer || !contract) return false;
    if (contract->status == ContractStatus::Expired) return false;

    offer->status = "Aceito";
    contract->isPreContract = true;
    contract->preContractClubId = offer->clubId;
    contract->status = ContractStatus::Negotiation;
    contract->expiryWarningMonths = 0;
    lastNegotiationMessage_ = offer->playerName + " assinou pré-contrato e está em negociação";
    return true;
}

bool ContractSystem::rejectPreContract(uint16_t playerId) {
    PreContractOffer* offer = findPendingOffer(playerId);
    if (!offer) return false;
    offer->status = "Recusado";
    return true;
}

std::vector<PreContractOffer> ContractSystem::preContractOffers() const {
    return offers_;
}

PreContractOffer ContractSystem::pendingPreContract(uint16_t playerId) const {
    for (const PreContractOffer& offer : offers_) {
        if (offer.playerId == playerId && offer.status == "Pendente") return offer;
    }
    return PreContractOffer{};
}

void ContractSystem::advanceMonth(int month) {
    const int elapsed = std::max(1, month - currentMonth_);
    currentMonth_ = month;
    for (PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        contract.monthsRemaining = std::max(0, contract.monthsRemaining - elapsed);
        contract.yearsRemaining = (contract.monthsRemaining + 11) / 12;
        refreshStatus(contract);
    }
    for (PreContractOffer& offer : offers_) {
        if (offer.status != "Pendente") continue;
        if (offer.expiresMonth > currentMonth_) continue;
        offer.status = "Expirado";
    }
}

void ContractSystem::advanceSeason(int year) {
    const int elapsedMonths = std::max(12, (year - currentYear_) * 12);
    currentYear_ = year;
    currentMonth_ = 1;
    for (PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        contract.monthsRemaining = std::max(0, contract.monthsRemaining - elapsedMonths);
        contract.yearsRemaining = (contract.monthsRemaining + 11) / 12;
        refreshStatus(contract);
    }
    for (PreContractOffer& offer : offers_) {
        if (offer.status != "Pendente") continue;
        offer.status = "Expirado";
    }
}

std::vector<uint16_t> ContractSystem::expiringPlayers() const {
    std::vector<uint16_t> result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expiring) result.push_back(contract.playerId);
    }
    return result;
}

std::vector<uint16_t> ContractSystem::expiringPlayers(int months) const {
    std::vector<uint16_t> result;
    if (months <= 0) return result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        if (contract.monthsRemaining > months) continue;
        result.push_back(contract.playerId);
    }
    return result;
}

std::vector<uint16_t> ContractSystem::expiredPlayers() const {
    std::vector<uint16_t> result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) result.push_back(contract.playerId);
    }
    return result;
}

long ContractSystem::totalAnnualWage() const {
    long total = 0;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        total += contract.annualWage;
    }
    return total;
}

long ContractSystem::totalMonthlyWage() const {
    return totalAnnualWage() / 12L;
}

long ContractSystem::annualWageForClub(uint16_t clubId) const {
    long total = 0;
    for (const PlayerContract& contract : contracts_) {
        if (contract.clubId != clubId) continue;
        if (contract.status == ContractStatus::Expired) continue;
        total += contract.annualWage;
    }
    return total;
}

long ContractSystem::monthlyWageForClub(uint16_t clubId) const {
    return annualWageForClub(clubId) / 12L;
}

std::unordered_map<uint16_t, long> ContractSystem::wagesByClub() const {
    std::unordered_map<uint16_t, long> result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        result[contract.clubId] += contract.annualWage;
    }
    return result;
}

std::unordered_map<uint16_t, long> ContractSystem::monthlyWagesByClub() const {
    std::unordered_map<uint16_t, long> result;
    for (const PlayerContract& contract : contracts_) {
        if (contract.status == ContractStatus::Expired) continue;
        result[contract.clubId] += contract.annualWage / 12L;
    }
    return result;
}

std::vector<std::string> ContractSystem::summary() const {
    std::vector<std::string> lines;
    int active = 0;
    int expiring = 0;
    int expired = 0;
    int negotiation = 0;
    long annualCost = 0;
    for (const PlayerContract& contract : contracts_) {
        switch (contract.status) {
        case ContractStatus::Active: ++active; break;
        case ContractStatus::Expiring: ++expiring; break;
        case ContractStatus::Expired: ++expired; break;
        case ContractStatus::Negotiation: ++negotiation; break;
        }
        if (contract.status != ContractStatus::Expired) annualCost += contract.annualWage;
    }

    lines.push_back("Contratos: " + std::to_string(contracts_.size()) + " (" +
                    std::to_string(active) + " ativo(s), " + std::to_string(expiring) +
                    " vencendo, " + std::to_string(negotiation) + " em negociação, " +
                    std::to_string(expired) + " expirado(s))");
    lines.push_back("Custo anual da folha: " + std::to_string(annualCost) +
                    "; custo mensal: " + std::to_string(annualCost / 12L));

    for (const PlayerContract& contract : contracts_) {
        if (contract.status != ContractStatus::Expiring) continue;
        lines.push_back("Em risco: " + contract.playerName + " termina em " +
                        std::to_string(contract.expiresYear) + " (" +
                        std::to_string(contract.monthsRemaining) + " mês(es), aviso de " +
                        std::to_string(contract.expiryWarningMonths) + " meses)");
    }
    for (const PlayerContract& contract : contracts_) {
        if (contract.status != ContractStatus::Expired) continue;
        lines.push_back("Livre: " + contract.playerName + " (" + std::to_string(contract.playerId) +
                        ") terminou o contrato em " + std::to_string(contract.expiresYear));
    }
    for (const PreContractOffer& offer : offers_) {
        if (offer.status != "Pendente") continue;
        lines.push_back("Pré-contrato pendente: " + offer.playerName + " pelo clube " +
                        std::to_string(offer.clubId) + " por " + std::to_string(offer.annualWage));
    }
    return lines;
}

std::string ContractSystem::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << currentYear_ << '|' << currentMonth_ << '|'
           << userClubId_ << '|' << nextOfferId_ << '\n';
    for (const PlayerProfile& profile : profiles_) {
        output << "PROFILE|" << profile.playerId << '|' << profile.clubId << '|' << profile.rating << '|'
               << profile.age << '|' << profile.potential << '|' << profile.value << '|'
               << profile.ambition << '|' << profile.expectedWage << '\n';
    }
    for (const PlayerContract& contract : contracts_) {
        output << "CONTRACT|" << contract.playerId << '|' << escapeField(contract.playerName) << '|'
               << contract.clubId << '|' << contract.annualWage << '|' << contract.yearsRemaining << '|'
               << contract.expiresYear << '|' << contract.expiresMonth << '|'
               << contract.clauseReleaseFee << '|' << contract.signingBonus << '|'
               << formatDouble(contract.agentFeePercent) << '|' << (contract.isPreContract ? 1 : 0) << '|'
               << contract.preContractClubId << '|' << contractTypeName(contract.contractType) << '|'
               << contractStatusName(contract.status) << '|' << contract.monthsRemaining << '|'
               << contract.expiryWarningMonths << '\n';
    }
    for (const PreContractOffer& offer : offers_) {
        output << "OFFER|" << offer.offerId << '|' << offer.playerId << '|'
               << escapeField(offer.playerName) << '|' << offer.clubId << '|' << offer.annualWage << '|'
               << offer.years << '|' << offer.signingBonus << '|' << offer.releaseFee << '|'
               << offer.expiresMonth << '|' << escapeField(offer.status) << '\n';
    }
    return output.str();
}

ContractSystem ContractSystem::deserialize(const std::string& serialized) {
    ContractSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 7) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int currentYear = 0;
            int currentMonth = 0;
            uint16_t userClubId = 0;
            uint64_t nextOfferId = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], currentYear) || !parseInt(fields[4], currentMonth) ||
                !parseUint16(fields[5], userClubId) || !parseUint64(fields[6], nextOfferId)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.currentYear_ = currentYear;
            system.currentMonth_ = currentMonth;
            system.userClubId_ = userClubId;
            system.nextOfferId_ = nextOfferId == 0 ? 1 : nextOfferId;
            sawMeta = true;
        } else if (fields[0] == "PROFILE") {
            if (fields.size() != 9) return {};
            PlayerProfile profile;
            if (!parseUint16(fields[1], profile.playerId) || !parseUint16(fields[2], profile.clubId) ||
                !parseInt(fields[3], profile.rating) || !parseInt(fields[4], profile.age) ||
                !parseInt(fields[5], profile.potential) || !parseLong(fields[6], profile.value) ||
                !parseInt(fields[7], profile.ambition) || !parseLong(fields[8], profile.expectedWage)) {
                return {};
            }
            system.profiles_.push_back(profile);
        } else if (fields[0] == "CONTRACT") {
            if (fields.size() != 17) return {};
            PlayerContract contract;
            bool isPreContract = false;
            if (!parseUint16(fields[1], contract.playerId) ||
                !parseUint16(fields[3], contract.clubId) || !parseLong(fields[4], contract.annualWage) ||
                !parseInt(fields[5], contract.yearsRemaining) || !parseInt(fields[6], contract.expiresYear) ||
                !parseInt(fields[7], contract.expiresMonth) || !parseLong(fields[8], contract.clauseReleaseFee) ||
                !parseLong(fields[9], contract.signingBonus) ||
                !parseDouble(fields[10], contract.agentFeePercent) || !parseBool(fields[11], isPreContract) ||
                !parseUint16(fields[12], contract.preContractClubId)) {
                return {};
            }
            if (!contractTypeFromName(fields[13], contract.contractType)) return {};
            if (!contractStatusFromName(fields[14], contract.status)) return {};
            if (!parseInt(fields[15], contract.monthsRemaining) ||
                !parseInt(fields[16], contract.expiryWarningMonths)) {
                return {};
            }
            contract.playerName = unescapeField(fields[2]);
            contract.isPreContract = isPreContract;
            system.contracts_.push_back(std::move(contract));
        } else if (fields[0] == "OFFER") {
            if (fields.size() != 11) return {};
            PreContractOffer offer;
            if (!parseUint64(fields[1], offer.offerId) || !parseUint16(fields[2], offer.playerId) ||
                !parseUint16(fields[4], offer.clubId) || !parseLong(fields[5], offer.annualWage) ||
                !parseInt(fields[6], offer.years) || !parseLong(fields[7], offer.signingBonus) ||
                !parseLong(fields[8], offer.releaseFee) || !parseInt(fields[9], offer.expiresMonth)) {
                return {};
            }
            offer.playerName = unescapeField(fields[3]);
            offer.status = unescapeField(fields[10]);
            system.offers_.push_back(std::move(offer));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

} // namespace fcm
