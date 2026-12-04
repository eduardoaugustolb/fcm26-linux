#include "loans.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_LOANS_V1";
constexpr const char* kPending = "Pendente";
constexpr const char* kActive = "Ativo";
constexpr const char* kRejected = "Recusado";
constexpr const char* kCancelled = "Cancelado";
constexpr const char* kExpired = "Expirado";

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
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseUint64(const std::string& text, uint64_t& value) {
    unsigned long long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof()) {
        return false;
    }
    value = static_cast<uint64_t>(parsed);
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "0") {
        value = false;
        return true;
    }
    if (text == "1") {
        value = true;
        return true;
    }
    return false;
}

} // namespace

uint32_t LoanSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int LoanSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

LoanSystem::Candidate* LoanSystem::findCandidate(uint16_t playerId) {
    for (Candidate& candidate : candidates_) {
        if (static_cast<uint16_t>(candidate.player.id) == playerId) {
            return &candidate;
        }
    }
    return nullptr;
}

const LoanSystem::Candidate* LoanSystem::findCandidate(uint16_t playerId) const {
    for (const Candidate& candidate : candidates_) {
        if (static_cast<uint16_t>(candidate.player.id) == playerId) {
            return &candidate;
        }
    }
    return nullptr;
}

const MarketClub* LoanSystem::findClub(uint16_t clubId) const {
    for (const MarketClub& club : clubs_) {
        if (club.id == clubId) return &club;
    }
    return nullptr;
}

LoanSystem::LoanRecord* LoanSystem::findRecord(uint16_t loanId) {
    for (LoanRecord& record : records_) {
        if (record.loanId == loanId) return &record;
    }
    return nullptr;
}

const LoanSystem::LoanRecord* LoanSystem::findRecord(uint16_t loanId) const {
    for (const LoanRecord& record : records_) {
        if (record.loanId == loanId) return &record;
    }
    return nullptr;
}

long LoanSystem::valuationFor(const MarketPlayer& player) const {
    if (player.value > 0) return player.value;
    const long ratingValue = static_cast<long>(std::max(1, player.rating)) * 100000L;
    const int ageFactor = player.age > 0 ? std::max(1, 36 - player.age) : 10;
    return std::max(1L, ratingValue * ageFactor / 10L);
}

int LoanSystem::termForMonth(int month) const {
    const int monthOfYear = ((month - 1) % 12 + 12) % 12 + 1;
    return monthOfYear <= 6 ? 11 : 6;
}

bool LoanSystem::clubCanFund(const MarketClub& club,
                             long monthlyContribution,
                             int months) const {
    if (monthlyContribution <= 0 || months <= 0) return false;
    const long annualContribution = monthlyContribution * 12L;
    const long totalCost = monthlyContribution * static_cast<long>(months);
    if (club.budget <= 0 || club.wageBudget <= 0) return false;
    if (totalCost > club.budget) return false;
    return club.currentWageBill + annualContribution <= club.wageBudget;
}

void LoanSystem::setAvailability(uint16_t playerId, bool available) {
    Candidate* candidate = findCandidate(playerId);
    if (candidate) candidate->available = available;
}

void LoanSystem::initialize(const std::vector<MarketPlayer>& players,
                             const std::vector<MarketClub>& clubs,
                             uint32_t seed) {
    candidates_.clear();
    clubs_.clear();
    records_.clear();
    seed_ = seed;
    nextLoanId_ = 1;
    currentMonth_ = 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const MarketClub& club : clubs) {
        if (findClub(club.id)) continue;
        clubs_.push_back(club);
    }
    if (userClubId_ == 0 && !clubs_.empty()) userClubId_ = clubs_.front().id;

    for (const MarketPlayer& player : players) {
        if (player.id <= 0 || player.id > std::numeric_limits<uint16_t>::max()) continue;
        if (player.name.empty() || player.rating < 40 || player.rating > 92) continue;
        if (player.age < 16 || player.age > 42) continue;
        if (!findClub(player.clubId)) continue;
        const int contractYears = std::max(player.contractYearsLeft, player.contract.yearsRemaining);
        if (contractYears <= 0) continue;

        Candidate candidate;
        candidate.player = player;
        candidate.valuation = valuationFor(player);
        candidate.available = true;
        candidates_.push_back(std::move(candidate));
    }
}

void LoanSystem::setUserClub(uint16_t clubId) {
    userClubId_ = clubId;
}

uint16_t LoanSystem::requestLoan(int playerId, uint16_t toClub) {
    if (playerId <= 0 || playerId > std::numeric_limits<uint16_t>::max()) return 0;
    const uint16_t normalizedId = static_cast<uint16_t>(playerId);
    Candidate* candidate = findCandidate(normalizedId);
    if (!candidate || !candidate->available) return 0;
    if (toClub == candidate->player.clubId) return 0;
    if (!findClub(toClub)) return 0;
    if (loanOf(normalizedId).status == kActive || loanOf(normalizedId).status == kPending) return 0;

    const int months = termForMonth(currentMonth_);
    const long annualWage = candidate->player.wage > 0
                                ? candidate->player.wage
                                : std::max(1L, candidate->valuation / 20L);
    int contributionPercent = std::clamp(candidate->player.rating / 4, 25, 60);
    contributionPercent = std::clamp(contributionPercent + rng_.range(-5, 5), 20, 70);
    long monthlyContribution = annualWage * contributionPercent / 100L / 12L;
    monthlyContribution = std::min(monthlyContribution, std::max(1L, candidate->valuation / 24L));
    monthlyContribution = std::max(1L, monthlyContribution);

    if (nextLoanId_ == 0) return 0;
    LoanRecord record;
    record.loanId = nextLoanId_++;
    record.loan.playerId = normalizedId;
    record.loan.playerName = candidate->player.name;
    record.loan.fromClub = candidate->player.clubId;
    record.loan.toClub = toClub;
    record.loan.wageContribution = monthlyContribution;
    record.loan.monthsRemaining = months;
    record.loan.incoming = toClub == userClubId_;
    record.loan.outgoing = candidate->player.clubId == userClubId_;
    record.loan.status = kPending;
    record.expiresAtMonth = currentMonth_ + months;
    record.valuation = candidate->valuation;
    records_.push_back(record);
    candidate->available = false;
    return record.loanId;
}

bool LoanSystem::acceptLoan(uint16_t loanId) {
    LoanRecord* record = findRecord(loanId);
    if (!record || record->loan.status != kPending) return false;
    const MarketClub* destination = findClub(record->loan.toClub);
    const Candidate* candidate = findCandidate(record->loan.playerId);
    if (!destination || !candidate) {
        record->loan.status = kRejected;
        setAvailability(record->loan.playerId, true);
        return false;
    }
    if (!clubCanFund(*destination, record->loan.wageContribution, record->loan.monthsRemaining)) {
        record->loan.status = kRejected;
        setAvailability(record->loan.playerId, true);
        return false;
    }

    const int appeal = candidate->player.rating / 2 + candidate->player.reputation / 4;
    const int opportunity = destination->reputation + rng_.range(-20, 20);
    if (opportunity + appeal < candidate->player.reputation + 35) {
        record->loan.status = kRejected;
        setAvailability(record->loan.playerId, true);
        return false;
    }

    record->loan.status = kActive;
    return true;
}

bool LoanSystem::cancelLoan(uint16_t loanId) {
    LoanRecord* record = findRecord(loanId);
    if (!record) return false;
    if (record->loan.status != kPending && record->loan.status != kActive) return false;
    record->loan.status = kCancelled;
    record->loan.monthsRemaining = 0;
    setAvailability(record->loan.playerId, true);
    return true;
}

void LoanSystem::expireLoans(int month) {
    for (LoanRecord& record : records_) {
        if (record.loan.status != kPending && record.loan.status != kActive) continue;
        if (record.expiresAtMonth > month) continue;
        record.loan.status = kExpired;
        record.loan.monthsRemaining = 0;
        setAvailability(record.loan.playerId, true);
    }
}

void LoanSystem::advanceMonth(int month) {
    const int elapsed = std::max(1, month - currentMonth_);
    for (LoanRecord& record : records_) {
        if (record.loan.status != kPending && record.loan.status != kActive) continue;
        record.loan.monthsRemaining = std::max(0, record.loan.monthsRemaining - elapsed);
    }
    currentMonth_ = month;
    expireLoans(month);
}

std::vector<Loan> LoanSystem::loans() const {
    std::vector<Loan> result;
    result.reserve(records_.size());
    for (const LoanRecord& record : records_) result.push_back(record.loan);
    return result;
}

std::vector<Loan> LoanSystem::incomingLoans() const {
    std::vector<Loan> result;
    for (const LoanRecord& record : records_) {
        if (record.loan.incoming) result.push_back(record.loan);
    }
    return result;
}

std::vector<Loan> LoanSystem::outgoingLoans() const {
    std::vector<Loan> result;
    for (const LoanRecord& record : records_) {
        if (record.loan.outgoing) result.push_back(record.loan);
    }
    return result;
}

Loan LoanSystem::loanOf(uint16_t playerId) const {
    const LoanRecord* latest = nullptr;
    for (const LoanRecord& record : records_) {
        if (record.loan.playerId != playerId) continue;
        if (!latest || record.loanId > latest->loanId) latest = &record;
    }
    return latest ? latest->loan : Loan{};
}

std::vector<std::string> LoanSystem::summary() const {
    std::vector<std::string> lines;
    int active = 0;
    int pending = 0;
    int incoming = 0;
    int outgoing = 0;
    long monthlyCost = 0;
    for (const LoanRecord& record : records_) {
        if (record.loan.status == kActive) {
            ++active;
            monthlyCost += record.loan.wageContribution;
        } else if (record.loan.status == kPending) {
            ++pending;
        }
        if (record.loan.incoming) ++incoming;
        if (record.loan.outgoing) ++outgoing;
    }
    lines.push_back("Empréstimos: " + std::to_string(records_.size()) + " registro(s), " +
                    std::to_string(active) + " ativo(s) e " + std::to_string(pending) + " pendente(s)");
    lines.push_back("Custo mensal dos empréstimos ativos: " + std::to_string(monthlyCost));
    lines.push_back("Movimentações de entrada: " + std::to_string(incoming) +
                    "; de saída: " + std::to_string(outgoing));
    for (const LoanRecord& record : records_) {
        lines.push_back(record.loan.playerName + " (" + std::to_string(record.loan.playerId) +
                        "): " + record.loan.status + ", " +
                        std::to_string(record.loan.monthsRemaining) + " mês(es), contribuição " +
                        std::to_string(record.loan.wageContribution));
    }
    return lines;
}

std::string LoanSystem::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << currentMonth_ << '|' << nextLoanId_ << '|'
           << userClubId_ << '\n';
    for (const Candidate& candidate : candidates_) {
        const MarketPlayer& player = candidate.player;
        output << "PLAYER|" << player.id << '|' << escapeField(player.name) << '|' << player.rating << '|'
               << player.age << '|' << player.clubId << '|' << escapeField(player.clubName) << '|'
               << player.value << '|' << player.wage << '|' << player.contractYearsLeft << '|'
               << player.potential << '|' << escapeField(player.position) << '|' << player.reputation << '|'
               << player.contract.yearsRemaining << '|' << player.contract.annualWage << '|'
               << player.contract.releaseClause << '|' << candidate.valuation << '|'
               << (candidate.available ? 1 : 0) << '\n';
    }
    for (const MarketClub& club : clubs_) {
        output << "CLUB|" << club.id << '|' << escapeField(club.name) << '|' << club.budget << '|'
               << club.wageBudget << '|' << club.reputation << '|' << club.currentWageBill << '\n';
    }
    for (const LoanRecord& record : records_) {
        const Loan& loan = record.loan;
        output << "LOAN|" << record.loanId << '|' << loan.playerId << '|' << escapeField(loan.playerName) << '|'
               << loan.fromClub << '|' << loan.toClub << '|' << loan.wageContribution << '|'
               << loan.monthsRemaining << '|' << (loan.incoming ? 1 : 0) << '|'
               << (loan.outgoing ? 1 : 0) << '|' << escapeField(loan.status) << '|'
               << record.expiresAtMonth << '|' << record.valuation << '\n';
    }
    return output.str();
}

LoanSystem LoanSystem::deserialize(const std::string& serialized) {
    LoanSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 6) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int currentMonth = 0;
            uint16_t nextLoanId = 0;
            uint16_t userClubId = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], currentMonth) || !parseUint16(fields[4], nextLoanId) ||
                !parseUint16(fields[5], userClubId)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.currentMonth_ = currentMonth;
            system.nextLoanId_ = nextLoanId;
            system.userClubId_ = userClubId;
            sawMeta = true;
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 18) return {};
            Candidate candidate;
            int id = 0;
            uint16_t clubId = 0;
            bool available = false;
            if (!parseInt(fields[1], id) || id <= 0 || id > std::numeric_limits<uint16_t>::max() ||
                !parseInt(fields[3], candidate.player.rating) || !parseInt(fields[4], candidate.player.age) ||
                !parseUint16(fields[5], clubId) || !parseLong(fields[7], candidate.player.value) ||
                !parseLong(fields[8], candidate.player.wage) ||
                !parseInt(fields[9], candidate.player.contractYearsLeft) ||
                !parseInt(fields[10], candidate.player.potential) ||
                !parseInt(fields[12], candidate.player.reputation) ||
                !parseInt(fields[13], candidate.player.contract.yearsRemaining) ||
                !parseLong(fields[14], candidate.player.contract.annualWage) ||
                !parseLong(fields[15], candidate.player.contract.releaseClause) ||
                !parseLong(fields[16], candidate.valuation) || !parseBool(fields[17], available)) {
                return {};
            }
            candidate.player.id = id;
            candidate.player.name = unescapeField(fields[2]);
            candidate.player.clubId = clubId;
            candidate.player.clubName = unescapeField(fields[6]);
            candidate.player.position = unescapeField(fields[11]);
            candidate.available = available;
            system.candidates_.push_back(std::move(candidate));
        } else if (fields[0] == "CLUB") {
            if (fields.size() != 7) return {};
            MarketClub club;
            if (!parseUint16(fields[1], club.id) || !parseLong(fields[3], club.budget) ||
                !parseLong(fields[4], club.wageBudget) || !parseInt(fields[5], club.reputation) ||
                !parseLong(fields[6], club.currentWageBill)) {
                return {};
            }
            club.name = unescapeField(fields[2]);
            system.clubs_.push_back(std::move(club));
        } else if (fields[0] == "LOAN") {
            if (fields.size() != 13) return {};
            LoanRecord record;
            uint16_t playerId = 0;
            uint16_t fromClub = 0;
            uint16_t toClub = 0;
            bool incoming = false;
            bool outgoing = false;
            if (!parseUint16(fields[1], record.loanId) || !parseUint16(fields[2], playerId) ||
                !parseUint16(fields[4], fromClub) || !parseUint16(fields[5], toClub) ||
                !parseLong(fields[6], record.loan.wageContribution) ||
                !parseInt(fields[7], record.loan.monthsRemaining) ||
                !parseBool(fields[8], incoming) || !parseBool(fields[9], outgoing) ||
                !parseInt(fields[11], record.expiresAtMonth) || !parseLong(fields[12], record.valuation)) {
                return {};
            }
            record.loan.playerId = playerId;
            record.loan.playerName = unescapeField(fields[3]);
            record.loan.fromClub = fromClub;
            record.loan.toClub = toClub;
            record.loan.incoming = incoming;
            record.loan.outgoing = outgoing;
            record.loan.status = unescapeField(fields[10]);
            system.records_.push_back(std::move(record));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

} // namespace fcm
