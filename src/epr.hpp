#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct ClubEprProfile {
    uint16_t clubId{};
    std::string clubName;
    int division{};      // 0 = top division
    int youthLevel{};    // nivel da academia (0..20)
};

struct EprEvaluation {
    bool applies{};
    bool requiresConsent{};
    long compensation{};
    std::string reason;
};

// Formula de compensacao (valores monetarios do modulo):
//   potencial = clamp(playerPotential, 0, 99)
//   idade = clamp(playerAge, 15, 45)
//   base = 5000 + potencial * potencial * 120
//   multiplicador de idade: 2.00 (<=18), 1.75 (<=21), 1.50 (<=24),
//                           1.25 (<=27), 1.00 (<=30), 0.75 (>30)
//   compensacao = round(base * multiplicador / 100) * 100
// Portanto, potencial maior aumenta o preco e jogadores mais jovens recebem um adicional.
class EprRules {
public:
    void setClubs(std::vector<ClubEprProfile> clubs);
    void setTopDivision(int division);

    EprEvaluation evaluate(uint16_t approachingClubId,
                            uint16_t playerClubId,
                            int playerPotential,
                            int playerAge) const;
    // Verdadeiro quando a abordagem dispensa o consentimento do clube do jogador (EPR aplicavel).
    bool canApproach(uint16_t approachingClubId,
                     uint16_t playerClubId,
                     int playerPotential,
                     int playerAge) const;
    long compensationFor(int potential, int age) const;
    std::vector<std::string> summary() const;
    std::string serialize() const;
    static EprRules deserialize(const std::string& serialized);

private:
    const ClubEprProfile* findClub(uint16_t clubId) const;

    std::vector<ClubEprProfile> clubs_;
    int topDivision_{0};
};

const char* eprDescription();

} // namespace fcm
