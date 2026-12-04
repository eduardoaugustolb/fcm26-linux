#pragma once

// Módulo de patrocínio e ofertas locais do FCM26.
//
// Substitui anúncios/IAP por ofertas calculadas localmente a partir do
// desempenho do clube (posição na liga e folha salarial). Nenhum pagamento,
// compra, anúncio pago ou serviço externo é utilizado.

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct Sponsor {
    uint16_t id{};
    std::string name;
    std::string sector;
    long baseValue{};
    int minimumRank{};
    bool active{true};
};

struct Offer {
    uint16_t sponsorId{};
    std::string sponsorName;
    long weeklyValue{};
    long bonusPerGoal{};
    long bonusPerWin{};
    int weeksRemaining{};
    bool active{true};
    std::string terms;
};

class SponsorshipSystem {
public:
    void initialize(const std::vector<std::string>& clubNames, uint32_t seed);

    std::vector<Offer> availableOffers(int leaguePosition, long wageBill) const;
    bool acceptOffer(const Offer& offer);
    bool rejectOffer(uint16_t sponsorId);
    long onMatchResult(int goalsFor, bool win);
    long advanceWeek();

    long weeklyIncome() const;
    long totalEarned() const;
    std::vector<Offer> activeSponsors() const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static SponsorshipSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    const Sponsor* findSponsor(uint16_t sponsorId) const;
    Sponsor* findSponsor(uint16_t sponsorId);
    const Offer* findOffer(uint16_t sponsorId) const;
    Offer* findOffer(uint16_t sponsorId);

    std::vector<Sponsor> sponsors_;
    std::vector<Offer> offers_;
    Rng rng_;
    uint32_t seed_{1};
    long totalEarned_{};
};

} // namespace fcm
