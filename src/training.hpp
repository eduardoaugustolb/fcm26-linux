#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fcm {

enum class Position { Goalkeeper, Defender, Midfielder, Forward };
enum class TrainingFocus { Fitness, Attacking, Defending, Passing, Goalkeeping, Recovery };
enum class TrainingIntensity { Light, Normal, Intense };
enum class InjuryType { None, Muscle, Knee, Ankle, Groin, Back, Head };

const char* positionName(Position position) noexcept;
const char* intensityName(TrainingIntensity intensity) noexcept;
const char* injuryTypeName(InjuryType type) noexcept;

struct TrainablePlayer {
    int id{};
    std::string name;
    int rating{};
    int fitness{100};
    int morale{70};
    int potential{};
    Position position{Position::Midfielder};
    bool injured{false};
    int injuryWeeksLeft{0};
    InjuryType injuryType{InjuryType::None};
    int injurySeverity{0};
    int confidence{50};
    int minutesPlayed{0};
    int minutesLastWeek{0};
    int weeklyLoad{0};
    double developmentProgress{0.0};
};

struct Formation {
    std::string name{"4-3-3"};
    std::array<Position, 11> slots{
        Position::Goalkeeper,
        Position::Defender, Position::Defender, Position::Defender, Position::Defender,
        Position::Midfielder, Position::Midfielder, Position::Midfielder,
        Position::Forward, Position::Forward, Position::Forward};
    int mentality{1};
    int pressing{1};
    int tempo{1};
};

struct TrainingPlan {
    TrainingIntensity intensity{TrainingIntensity::Normal};
};

bool isValidFormation(const Formation& formation) noexcept;

class Squad {
public:
    void add(TrainablePlayer player);
    void remove(int id);
    TrainablePlayer* find(int id);
    const TrainablePlayer* find(int id) const;

    std::vector<TrainablePlayer> lineup(const Formation& formation) const;
    std::vector<TrainablePlayer> bench() const;
    std::vector<TrainablePlayer> all() const;
    std::size_t size() const noexcept { return players_.size(); }

private:
    std::vector<TrainablePlayer> players_;
};

class TrainingSystem {
public:
    void trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed);
    void trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed, TrainingIntensity intensity);
    void trainWeek(Squad& squad, TrainingFocus focus, uint32_t seed, const TrainingPlan& plan);
    void rest(Squad& squad);
    void applyInjuries(Squad& squad, uint32_t seed);
    void applyMatchOutcome(Squad& squad, bool win, int goalsFor, int goalsAgainst, uint32_t seed);
    void recordMinutes(Squad& squad, const std::vector<std::pair<int, int>>& playerMinutes);

    void setPlan(const TrainingPlan& plan) { plan_ = plan; }
    const TrainingPlan& plan() const noexcept { return plan_; }

private:
    TrainingPlan plan_{};
};

class TacticsSystem {
public:
    double teamStrength(const std::vector<TrainablePlayer>& players,
                        const Formation& formation) const;
    double formationBonus(const Formation& formation) const;
    std::vector<TrainablePlayer> selectStartingXI(const Squad& squad,
                                                  const Formation& formation) const;
};

std::vector<TrainablePlayer> selectStartingXI(const Squad& squad,
                                              const Formation& formation);

} // namespace fcm
