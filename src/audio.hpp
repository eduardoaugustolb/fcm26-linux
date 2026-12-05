#pragma once

#include <cstddef>
#include <filesystem>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

enum class AudioCategory {
    Ambience,
    Crowd,
    Commentary,
    Whistle,
    Goal,
    BallAction,
    Match,
    Celebration,
    UI,
    Reward,
    Notification,
    Transition,
    Music,
    Training,
    Call,
    Unknown,
    Count
};

enum class AudioEvent {
    None,
    MatchKickOff,
    MatchGoal,
    MatchOwnGoal,
    MatchPenaltyAwarded,
    MatchPenaltyMissed,
    MatchPenaltySaved,
    MatchShotOnTarget,
    MatchShotOffTarget,
    MatchSave,
    MatchPost,
    MatchFoul,
    MatchYellowCard,
    MatchRedCard,
    MatchCorner,
    MatchHalfTime,
    MatchFullTime,
    MatchTackle,
    MatchPass,
    MatchCrowdAmbient,
    MatchRain,
    MatchWind,
    MatchCelebration,
    UIHover,
    UIClick,
    UIConfirm,
    UIBack,
    UIError,
    UIMatchStart,
    UIIntro,
    UISave,
    UILoad,
    Count
};

enum class CrowdLevel {
    Baixo,
    Medio,
    Alto
};

struct AudioAsset {
    std::filesystem::path path;
    std::string relativePath;
    std::string fileName;
    AudioCategory category = AudioCategory::Unknown;
    double durationSeconds = 0.0;
    bool loopable = false;
};

struct AudioCue {
    std::filesystem::path path;
    float gainDb = 0.0F;
    bool loop = false;
    int priority = 0;
    double durationSeconds = 0.0;
    float chance = 1.0F;
    AudioEvent event = AudioEvent::None;
};

struct AmbientContext {
    int minute = 0;
    int homeGoals = 0;
    int awayGoals = 0;
    int corners = 0;
    bool redCard = false;
    bool rain = false;
    bool wetGrass = false;
    CrowdLevel crowd = CrowdLevel::Medio;
};

class AudioCatalog {
public:
    explicit AudioCatalog(std::filesystem::path root = ".");

    bool initialize(const std::filesystem::path& root);
    bool setRoot(const std::filesystem::path& root);
    void clear();

    const std::filesystem::path& root() const { return root_; }
    const std::filesystem::path& audioDirectory() const { return audioDirectory_; }
    const std::vector<AudioAsset>& assets() const { return assets_; }
    const std::vector<AudioAsset>& byCategory(AudioCategory category) const;
    std::size_t count(AudioCategory category) const;
    std::size_t size() const { return assets_.size(); }

    const AudioAsset* find(const std::string& fileName) const;
    std::filesystem::path resolve(const std::string& relativePath) const;
    std::string summary() const;

private:
    std::filesystem::path root_;
    std::filesystem::path audioDirectory_;
    std::vector<AudioAsset> assets_;
    std::unordered_map<std::string, std::size_t> byFileName_;
    std::unordered_map<AudioCategory, std::vector<AudioAsset>> byCategory_;

    void index();
};

class AudioDirector {
public:
    static AudioDirector& audio();

    bool initialize(const std::filesystem::path& root = ".");
    bool setRoot(const std::filesystem::path& root);
    void setSeed(unsigned int seed);

    AudioCatalog& catalog() { return catalog_; }
    const AudioCatalog& catalog() const { return catalog_; }

    std::vector<AudioCue> candidatesFor(AudioEvent event) const;
    std::vector<AudioCue> cueFor(AudioEvent event) const;
    std::vector<AudioCue> ambientFor(const AmbientContext& context) const;
    std::vector<AudioCue> matchTick(const AmbientContext& context, AudioEvent event) const;

private:
    AudioDirector() = default;

    AudioCatalog catalog_;
    mutable std::mt19937 random_{0xFC26U};
};

const char* categoryName(AudioCategory category);
const char* eventName(AudioEvent event);

} // namespace fcm
