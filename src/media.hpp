#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct Headline {
    std::string title;
    std::string body;
    int day{};
    int sentiment{};
    bool aboutUser{};
};

struct PressQuestion {
    std::string topic;
    std::string question;
};

class MediaSystem {
public:
    static constexpr int kMaximumHeadlines = 200;

    void initialize(const std::vector<std::string>& clubNames, uint32_t seed);

    void reportMatch(int homeClub,
                     int awayClub,
                     int homeGoals,
                     int awayGoals,
                     const std::string& homeName,
                     const std::string& awayName,
                     bool userClubInvolved);
    void reportTransfer(const std::string& playerName,
                        const std::string& fromClub,
                        const std::string& toClub,
                        long fee);
    void reportInjury(const std::string& playerName, int weeks);

    std::vector<PressQuestion> pressConferenceQuestions(int count) const;
    std::string pressConferenceAnswer(const std::string& topic, int confidenceDelta);

    const std::vector<Headline>& headlines() const;
    int sentiment() const;
    int boardConfidenceDelta() const;
    std::vector<std::string> summary() const;

    std::string serialize() const;
    static MediaSystem deserialize(const std::string& serialized);

private:
    std::vector<std::string> clubNames_;
    std::vector<Headline> headlines_;
    uint64_t rngState_{1};
    int day_{};
    int boardConfidenceDelta_{};

    void addHeadline(Headline headline);
    std::string clubName(int clubId, const std::string& fallback) const;
};

} // namespace fcm
