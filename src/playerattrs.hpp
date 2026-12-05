#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

class PlayerAttributes {
public:
    struct Attributes {
        int potential{};
        int consistency{};
        int bigMatch{};
        int teamwork{};
        int discipline{};
        int professionalism{};
        int ambition{};
        int temperament{};
        std::string personality;
        int age{};
        bool fromRealData{};
    };

    bool loadFromAnalysis(const std::filesystem::path& extraFieldsJson,
                          const std::filesystem::path& ageReferenceJson);

    Attributes attributesFor(const std::string& playerName,
                             int fallbackRating,
                             int fallbackAge) const;
    Attributes attributesFor(uint16_t playerId,
                             int fallbackRating,
                             int fallbackAge) const;

    void registerPlayer(uint16_t playerId, const std::string& playerName);
    void setRating(uint16_t playerId, int rating);

    std::string personalityFor(const std::string& playerName) const;

    std::vector<std::string> summary() const;
    std::string serialize() const;
    static PlayerAttributes deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct PlayerRecord {
        std::string name;
        std::string normalizedName;
        std::vector<std::string> aliases;
        uint16_t playerId{};
        bool hasPlayerId{false};
        int rating{};
        bool hasRating{false};
        int potential{};
        bool hasPotential{false};
        int age{};
        bool hasAge{false};
        bool fromRealData{false};
    };

    std::vector<PlayerRecord> players_;
    std::unordered_map<std::string, std::size_t> nameIndex_;
    std::unordered_map<uint16_t, std::size_t> idIndex_;

    std::size_t findPlayer(const std::string& normalizedName) const;
    std::size_t findPlayer(uint16_t playerId) const;
    std::size_t mergePlayer(const std::string& name,
                            bool hasPlayerId = false,
                            uint16_t playerId = 0,
                            const std::vector<std::string>& aliases = {});
    void rebuildIndexes();
    void updateIndexes(std::size_t index);
    Attributes inferAttributes(const PlayerRecord* record,
                               const std::string& playerName,
                               int fallbackRating,
                               int fallbackAge) const;
    std::string personalityFor(const Attributes& attributes) const;
};

} // namespace fcm
