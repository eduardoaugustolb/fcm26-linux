#pragma once

// Modulo de torcida, campanhas de torcedores e metas de temporada.

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

enum class FanAmbition { Survive, Promotion, Title };
enum class PlayingStyle { Defensive, Balanced, Attacking };
enum class CampaignMetric { Wins, Goals, LeaguePosition, GoodResults };
enum class CampaignStatus { Active, Completed, Failed };
enum class SeasonGoalType { LeaguePosition, WinGames, ScoreGoals, QualifyForCup };
enum class ManagerDecision {
    VeryDefensiveStyle,
    VeryAttackingStyle,
    PlayerSold,
    BoardSatisfied,
    BoardUnhappy
};

struct FanProfile {
    long supporters{};
    int loyalty{};
    int mood{};
    FanAmbition ambition{FanAmbition::Survive};
    int clubReputation{};
    int clubLove{};
};

struct FanCampaign {
    uint16_t id{};
    std::string objective;
    CampaignMetric metric{CampaignMetric::GoodResults};
    int target{};
    int weeksRemaining{};
    int initialWeeks{};
    std::string reward;
    long cost{};
    long rewardValue{};
    int reputationAtRisk{};
    int progress{};
    CampaignStatus status{CampaignStatus::Active};
    int wins{};
    int goals{};
    int bestPosition{};
};

struct SeasonGoal {
    SeasonGoalType type{SeasonGoalType::LeaguePosition};
    std::string description;
    int target{};
    int progress{};
    bool achieved{};
    bool failed{};
};

class FanSupportSystem {
public:
    void initialize(const std::string& clubName, int clubReputation, uint32_t seed);
    void setLeagueSize(int leagueSize);
    void createDefaultSeasonGoals();
    bool addSeasonGoal(SeasonGoalType type, int target, const std::string& description);

    bool launchCampaign(const std::string& objective,
                        CampaignMetric metric,
                        int target,
                        int weeks,
                        const std::string& reward,
                        long cost,
                        long rewardValue,
                        int reputationAtRisk);
    bool cancelCampaign(uint16_t campaignId);

    void onMatchResult(int goalsFor,
                       int goalsAgainst,
                       int leaguePosition,
                       int leagueSize,
                       bool cupQualified,
                       bool finalRound = false);
    void onManagerDecision(ManagerDecision decision);
    void advanceWeek();
    void endSeason(int finalPosition, int leagueSize, bool cupQualified);

    const FanProfile& profile() const;
    const std::vector<FanCampaign>& campaigns() const;
    const std::vector<SeasonGoal>& seasonGoals() const;
    std::vector<FanCampaign> activeCampaigns() const;
    int wins() const;
    int goals() const;

    long weeklyTicketRevenue() const;
    long weeklyShopRevenue() const;
    long totalWeeklyRevenue() const;
    long pendingCampaignBonus() const;
    long collectCampaignBonus();
    long campaignBonusEarned() const;

    std::vector<std::string> summary() const;
    std::string serialize() const;
    static FanSupportSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    void applyMood(int delta);
    void evaluateSeasonGoals(int position, int leagueSize, bool cupQualified, bool finalRound);
    SeasonGoal* findGoal(SeasonGoalType type);

    std::string clubName_;
    FanProfile profile_;
    std::vector<FanCampaign> campaigns_;
    std::vector<SeasonGoal> goals_;
    Rng rng_;
    uint32_t seed_{1};
    uint16_t nextCampaignId_{1};
    int leagueSize_{20};
    int winsCount_{};
    int goalsCount_{};
    long pendingBonus_{};
    long bonusEarned_{};
};

} // namespace fcm
