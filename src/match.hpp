#pragma once

#include <array>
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
    PenaltyMiss,
    PenaltyScored,
    Shot,
    Save,
    Cross,
    Penalty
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

// Zona e canal da bola, equivalentes ao espaco que o motor original usa
// para escolher cobertura, linha de defesa e acao tatica.
enum class BallZone { Defensive = 0, Middle = 1, Attacking = 2 };
enum class BallChannel { Left = 0, Centre = 1, Right = 2 };

// Acoes táticas presentes no MatchEngine original.
enum class MatchAction {
    Defense,
    Possession,
    Penetrate,
    AttackingLong,
    AttackingMid,
    CrossLong,
    AttackingShort,
    CrossShort,
    CrossMax,
    Shooting
};

enum class MatchState {
    KickOff,
    BallInPlay,
    Goal,
    Foul,
    Corner,
    Penalty,
    HalfTime,
    MatchEnded,
    PenaltyShootout
};

const char* matchActionName(MatchAction action) noexcept;
const char* matchStateName(MatchState state) noexcept;
const char* ballZoneName(BallZone zone) noexcept;
const char* ballChannelName(BallChannel channel) noexcept;

// Os oito eios usados pelo motor original. Todos os valores ficam em 1..20.
struct MatchTactics {
    int mentality{10};
    int pressing{10};
    int tempo{10};
    int teamWidth{10};
    int defenceWidth{10};
    int defenceLine{10};
    int defensiveBalance{10};
    int distribution{10};
};

// Multiplicadores simples para consumir efeitos de preparo, táticas e elenco
// sem acoplar match.hpp aos modulos TacticsModule e MatchPrepModule.
struct MatchTeamModifiers {
    double attack{1.0};
    double defence{1.0};
    double midfield{1.0};
    double goalkeeper{1.0};
    double foulRisk{1.0};
    double cardRisk{1.0};
    double attackTactics{1.0};
    double defenceTactics{1.0};
};

struct MatchPlayerModifiers {
    int playerIndex{-1};
    double attack{1.0};
    double defence{1.0};
    double midfield{1.0};
    double goalkeeper{1.0};
};

struct MatchSideConfig {
    MatchTactics tactics;
    MatchTeamModifiers modifiers;
    std::vector<MatchPlayerModifiers> playerModifiers;
};

struct MatchSubstitutionRequest {
    int side{-1};
    int minute{};
    int outgoingPlayerIndex{-1};
    int incomingPlayerIndex{-1};
    std::string reason{"Substituição planejada"};
};

struct MatchPlayerStats {
    int playerIndex{-1};
    int shots{};
    int shotsOnTarget{};
    int passes{};
    int tackles{};
    int interceptions{};
    int clearances{};
    int saves{};
    int goals{};
    int yellowCards{};
    int redCards{};
    double minutesPlayed{};
};

struct MatchResult {
    int homeGoals{};
    int awayGoals{};
    std::vector<MatchEvent> events;
    MatchStats homeStats;
    MatchStats awayStats;
    std::vector<MatchPlayerStats> homePlayerStats;
    std::vector<MatchPlayerStats> awayPlayerStats;
    bool penaltyShootoutPlayed{false};
    int homePenaltyShootoutGoals{};
    int awayPenaltyShootoutGoals{};
};

struct MatchConfig {
    int halfMinutes = 45;
    int stoppageMax = 5;
    double homeAdvantage = 0.12;
    int seed = 0;
    bool penaltyShootout = false;
    MatchSideConfig home;
    MatchSideConfig away;
    std::vector<MatchSubstitutionRequest> manualSubstitutions;
};

MatchResult simulateMatch(const MatchSide& home,
                          const MatchSide& away,
                          const MatchConfig& cfg);

} // namespace fcm
