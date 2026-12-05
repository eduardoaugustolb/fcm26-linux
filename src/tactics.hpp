#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "playerroles.hpp"
#include "training.hpp"

namespace fcm {

struct Player;

// Os oito eios taticos do FCM, expostos como sliders de 1 a 20.
enum class TacticalAxis : std::size_t {
    Mentality = 0,
    Pressing = 1,
    Tempo = 2,
    TeamWidth = 3,
    DefenceWidth = 4,
    DefenceLine = 5,
    DefensiveBalance = 6,
    Distribution = 7,
    Count = 8
};

inline constexpr std::size_t kTacticalAxisCount = 8;

const char* tacticalAxisName(TacticalAxis axis) noexcept;
const char* tacticalAxisDescription(TacticalAxis axis) noexcept;

struct TacticsModifiers {
    double attack{};
    double defence{};
    double midfield{};
    double goalkeeper{};
    double physicalWear{};
    double chemistry{};
    double injuryRisk{};
};

struct TacticsPlayerImpact {
    int playerId{};
    std::string playerName;
    std::string role;
    int preferredMentality{10};
    int preferredPressing{10};
    int mentalityDistance{};
    int pressingDistance{};
    bool aligned{true};
    int moraleDelta{};
    double performanceModifier{1.0};
};

enum class TeamTalkMoment { PreMatch, PostMatch };

enum class TeamTalkOption { DemandMore, Praise, Grumble, SetGoals };

const char* teamTalkMomentName(TeamTalkMoment moment) noexcept;
const char* teamTalkOptionName(TeamTalkOption option) noexcept;
const char* teamTalkOptionDescription(TeamTalkOption option) noexcept;

struct TeamTalkGroup {
    std::string name;
    std::vector<int> playerIds;
    std::vector<std::string> playerNames;
};

struct TeamTalkEffect {
    int playerId{};
    std::string playerName;
    std::string role;
    int moraleDelta{};
    int chemistryDelta{};
    int confidenceDelta{};
    double moraleCoefficient{1.0};
};

struct TeamTalkResult {
    bool applied{};
    uint64_t meetingId{};
    TeamTalkMoment moment{TeamTalkMoment::PreMatch};
    TeamTalkOption option{TeamTalkOption::Praise};
    std::string groupName{"Elenco"};
    std::string text;
    int chemistryDelta{};
    int averageMoraleDelta{};
    std::vector<TeamTalkEffect> effects;
};

class TeamTalkSystem {
public:
    void initialize(uint32_t seed);
    void setSquad(const std::vector<Player>& squad);
    void setPlayerRoles(const std::vector<PlayerRole>& roles);
    void setMoraleCoefficient(int playerId, double coefficient);
    void setTactics(const std::array<int, kTacticalAxisCount>& values);

    // Registra o resultado compartilhado por um grupo de jogadores (wyniki).
    void recordMatchParticipants(bool win, bool draw, const std::vector<int>& playerIds);

    std::vector<TeamTalkGroup> groups() const;
    void setGroups(std::vector<TeamTalkGroup> groups);
    std::vector<int> playersInGroup(const std::string& groupName) const;

    TeamTalkResult conduct(TeamTalkMoment moment,
                           TeamTalkOption option,
                           Squad& squad,
                           const std::string& groupName = "");

    std::vector<TeamTalkResult> history() const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static TeamTalkSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct Member {
        int id{};
        std::string name;
        Position position{Position::Midfielder};
        int rating{60};
        int lastResult{};  // 0 sem jogo, 1 vitoria, 2 empate, 3 derrota
        std::string role;
        double moraleCoefficient{1.0};
    };

    const Member* findMember(int playerId) const;
    std::vector<int> participantsFor(const std::string& groupName, TeamTalkMoment moment) const;
    std::string buildConversation(TeamTalkMoment moment,
                                  TeamTalkOption option,
                                  const std::vector<int>& participants) const;
    int moraleDeltaFor(TeamTalkOption option, const Member& member) const;
    int chemistryDeltaFor(TeamTalkOption option, const Member& member) const;
    int confidenceDeltaFor(TeamTalkOption option, const Member& member) const;
    static const char* resultGroupName(int result) noexcept;

    std::vector<Member> members_;
    std::vector<TeamTalkGroup> groups_;
    std::vector<TeamTalkResult> history_;
    std::array<int, kTacticalAxisCount> tactics_{};
    uint64_t nextMeetingId_{1};
    uint32_t seed_{1};
    Rng rng_{};
};

class TacticsModule {
public:
    static constexpr int kMinValue = 1;
    static constexpr int kMaxValue = 20;
    static constexpr int kNeutralValue = 10;

    void initialize(uint32_t seed);
    void initialize(const std::vector<Player>& squad, uint32_t seed);
    void setSquad(const std::vector<Player>& squad);
    void setPlayerRoles(const std::vector<PlayerRole>& roles);

    int get(TacticalAxis axis) const;
    void set(TacticalAxis axis, int value);
    void setAll(const std::array<int, kTacticalAxisCount>& values);
    std::array<int, kTacticalAxisCount> values() const { return values_; }

    bool applyPreset(const std::string& presetName);
    std::vector<std::string> presetNames() const;
    static std::array<int, kTacticalAxisCount> presetValues(const std::string& presetName);

    TacticsModifiers modifiers() const;

    TacticsPlayerImpact playerImpact(int playerId) const;
    std::vector<TacticsPlayerImpact> squadImpact() const;
    void applySquadImpact(Squad& squad) const;
    double teamPerformanceModifier() const;

    TeamTalkSystem& teamTalk() noexcept { return teamTalk_; }
    const TeamTalkSystem& teamTalk() const noexcept { return teamTalk_; }

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static TacticsModule deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct Member {
        int id{};
        std::string name;
        Position position{Position::Midfielder};
        int rating{60};
        int preferredMentality{10};
        int preferredPressing{10};
        std::string role;
        double moraleCoefficient{1.0};
    };

    const Member* findMember(int playerId) const;
    std::string roleFor(Position position) const;
    void rebuildTeamTalkTactics();

    std::array<int, kTacticalAxisCount> values_{};
    std::vector<Member> members_;
    TeamTalkSystem teamTalk_;
    uint32_t seed_{1};
    Rng rng_{};
};

} // namespace fcm
