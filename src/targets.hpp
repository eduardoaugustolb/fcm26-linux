#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "season.hpp"

namespace fcm {

enum class TargetType {
    LeaguePosition,
    WinLeague,
    CupVictory,
    PointsTarget,
    BudgetBalance,
    YouthDevelopment,
    WinPromotion
};

struct BoardTarget {
    TargetType type{TargetType::LeaguePosition};
    std::string description;
    int numericValue{};
    bool achieved{false};
    bool failed{false};
    std::string feedback;
};

class BoardSystem {
public:
    void setTargetsForNewCareer(uint16_t clubId,
                                 std::string clubName,
                                 int reputation,
                                 uint32_t seed);

    const std::vector<BoardTarget>& targets() const;

    void evaluate(const std::vector<TableRow>& table,
                  const std::vector<std::string>& leagueNames,
                  int userPosition,
                  long cash,
                  long wageBill,
                  int youthQuality,
                  bool cupWinner);

    int confidence() const;
    std::vector<std::string> summary() const;
    std::string serialize() const;
    static BoardSystem deserialize(const std::string& serialized);

private:
    std::vector<BoardTarget> targets_;
    std::string clubName_;
};

} // namespace fcm
