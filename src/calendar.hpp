#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace fcm {

inline constexpr int kAgendaDays = 7;
inline constexpr int kAgendaSlotsPerDay = 5;
inline constexpr int kAgendaTrainingLoadLimit = 100;

enum class AgendaActivity {
    Empty,
    Training,
    Rest,
    TacticalMeeting,
    TeamTalk,
    Scouting,
    Medical,
    Visit,
    LeagueMatch,
    CupMatch,
    FriendlyMatch,
    Holiday
};

enum class AgendaMilestoneType {
    LeagueMatch,
    CupMatch,
    FriendlyMatch,
    TransferWindow,
    Holiday,
    InactiveDay
};

enum class AgendaConflictType {
    DoubleMatch,
    TrainingOnMatchDay,
    TrainingOverload,
    ActivityOnHoliday,
    FixedSlotConflict
};

struct AgendaActivityEffect {
    int fitness{};
    int morale{};
    int chemistry{};
    int opponentKnowledge{};
    int fatigue{};
    long cost{};
    int trainingLoad{};
};

struct AgendaEffects {
    int fitness{};
    int morale{};
    int chemistry{};
    int opponentKnowledge{};
    int fatigue{};
    long cost{};
    int trainingLoad{};
};

struct AgendaSlot {
    AgendaActivity activity{AgendaActivity::Empty};
    bool automatic{false};
    bool locked{false};
    int fixtureRound{-1};
    std::string title;
};

struct AgendaWeekPlan {
    int week{};
    std::string startDate;
    bool transferWindowOpen{false};
    std::array<std::array<AgendaSlot, kAgendaSlotsPerDay>, kAgendaDays> slots{};
};

struct AgendaMilestone {
    AgendaMilestoneType type{AgendaMilestoneType::InactiveDay};
    int week{};
    int day{-1};
    int slot{-1};
    int fixtureRound{-1};
    std::string title;
};

struct AgendaConflict {
    AgendaConflictType type{AgendaConflictType::DoubleMatch};
    int day{-1};
    int slot{-1};
    std::string message;
};

class AgendaSystem {
public:
    AgendaSystem() = default;

    void initialize(uint32_t seed, int currentWeek = 1);
    void beginWeek(int week, const std::string& startDate);

    bool addMilestone(const AgendaMilestone& milestone);
    bool schedule(int day, int slot, AgendaActivity activity);
    bool clearSlot(int day, int slot);
    void setAutomaticActivity(int day, int slot, AgendaActivity activity,
                              const std::string& title = {}, int fixtureRound = -1);
    bool setTransferWindowOpen(bool open);

    AgendaActivity activityAt(int day, int slot) const;
    const AgendaWeekPlan& currentWeekPlan() const;
    const AgendaWeekPlan& weekPlan(int week) const;
    std::vector<AgendaConflict> conflicts() const;
    AgendaEffects evaluateEffects() const;
    AgendaActivityEffect effectFor(AgendaActivity activity) const;

    std::vector<std::string> summary() const;
    std::string serialize() const;
    static AgendaSystem deserialize(const std::string& serialized);

    int currentWeek() const { return currentWeek_; }
    uint32_t seed() const { return seed_; }
    std::string dateForDay(int day) const;

private:
    struct Rng {
        uint32_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    uint32_t seed_{1};
    int currentWeek_{1};
    std::map<int, AgendaWeekPlan> weeks_;

    AgendaWeekPlan& planFor(int week);
    const AgendaWeekPlan* findPlan(int week) const;
    static bool isMatch(AgendaActivity activity);
    static bool isMilestoneMatch(AgendaMilestoneType type);
};

} // namespace fcm
