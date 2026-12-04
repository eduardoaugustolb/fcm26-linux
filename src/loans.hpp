#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "market.hpp"

namespace fcm {

struct Loan {
    uint16_t playerId{};
    std::string playerName;
    uint16_t fromClub{};
    uint16_t toClub{};
    long wageContribution{};
    int monthsRemaining{};
    bool incoming{};
    bool outgoing{};
    std::string status;
};

// wageContribution e a parcela mensal; incoming/outgoing usam o clube definido por setUserClub.
class LoanSystem {
public:
    void initialize(const std::vector<MarketPlayer>& players,
                    const std::vector<MarketClub>& clubs,
                    uint32_t seed);
    void setUserClub(uint16_t clubId);

    uint16_t requestLoan(int playerId, uint16_t toClub);
    bool acceptLoan(uint16_t loanId);
    bool cancelLoan(uint16_t loanId);
    void expireLoans(int month);
    void advanceMonth(int month);

    std::vector<Loan> loans() const;
    std::vector<Loan> incomingLoans() const;
    std::vector<Loan> outgoingLoans() const;
    Loan loanOf(uint16_t playerId) const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static LoanSystem deserialize(const std::string& serialized);

private:
    struct Candidate {
        MarketPlayer player;
        long valuation{};
        bool available{true};
    };

    struct LoanRecord {
        uint16_t loanId{};
        Loan loan;
        int expiresAtMonth{};
        long valuation{};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::vector<Candidate> candidates_;
    std::vector<MarketClub> clubs_;
    std::vector<LoanRecord> records_;
    Rng rng_;
    uint32_t seed_{1};
    uint16_t nextLoanId_{1};
    uint16_t userClubId_{0};
    int currentMonth_{1};

    Candidate* findCandidate(uint16_t playerId);
    const Candidate* findCandidate(uint16_t playerId) const;
    const MarketClub* findClub(uint16_t clubId) const;
    LoanRecord* findRecord(uint16_t loanId);
    const LoanRecord* findRecord(uint16_t loanId) const;
    long valuationFor(const MarketPlayer& player) const;
    int termForMonth(int month) const;
    bool clubCanFund(const MarketClub& club, long monthlyContribution, int months) const;
    void setAvailability(uint16_t playerId, bool available);
};

} // namespace fcm
