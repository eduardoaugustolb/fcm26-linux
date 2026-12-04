#pragma once

#include <string>
#include <vector>

namespace fcm {

struct MatchSide {
    std::string clubName;
    double attack{};
    double defence{};
    double midfield{};
    std::vector<int> playerRatings;
    std::vector<std::string> playerNames;
};

enum class MatchEventType {
    Goal,
    OwnGoal,
    YellowCard,
    RedCard,
    Substitution,
    Injury,
    Foul,
    Corner,
    HalfTime,
    FullTime,
    PenaltyMiss
};

struct MatchEvent {
    int minute{};
    int addedMinute{};
    MatchEventType type{};
    int side{-1};
    int playerIndex{-1};
    std::string detail;
};

struct MatchStats {
    int shots{};
    int shotsOnTarget{};
    int possession{};
    int corners{};
    int fouls{};
    int yellowCards{};
    int redCards{};
};

struct MatchResult {
    int homeGoals{};
    int awayGoals{};
    std::vector<MatchEvent> events;
    MatchStats homeStats;
    MatchStats awayStats;
};

struct MatchConfig {
    int halfMinutes = 45;
    int stoppageMax = 5;
    double homeAdvantage = 0.12;
    int seed = 0;
};

MatchResult simulateMatch(const MatchSide& home,
                          const MatchSide& away,
                          const MatchConfig& cfg);

} // namespace fcm
