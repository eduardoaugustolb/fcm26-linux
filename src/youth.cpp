#include "youth.hpp"

#include <algorithm>
#include <array>
#include <iomanip>
#include <optional>
#include <sstream>
#include <utility>

#include "game.hpp"

namespace fcm {
namespace {

constexpr uint16_t kYouthIdOffset = 60000;
constexpr int kYouthBaseYear = 2026;

constexpr std::array<const char*, 40> kFirstNames = {
    "Aaron", "Adam", "Alex", "Andrew", "Ben", "Callum", "Charlie", "Daniel",
    "David", "Declan", "Dominic", "Elliot", "Ethan", "Finley", "George", "Harry",
    "Isaac", "Jack", "Jacob", "Jamie", "Jordan", "Joseph", "Kyle", "Lewis",
    "Liam", "Logan", "Luke", "Mason", "Matthew", "Nathan", "Oliver", "Oscar",
    "Reuben", "Riley", "Robert", "Ryan", "Samuel", "Thomas", "Tyler", "William"};

constexpr std::array<const char*, 40> kLastNames = {
    "Adams", "Allen", "Anderson", "Armstrong", "Bailey", "Baker", "Bennett", "Brooks",
    "Brown", "Campbell", "Carter", "Chapman", "Clarke", "Cole", "Collins", "Cooper",
    "Davies", "Davis", "Edwards", "Evans", "Fletcher", "Foster", "Gibson", "Graham",
    "Green", "Hall", "Harris", "Hill", "Holland", "Hughes", "Jackson", "Johnson",
    "Jones", "Kelly", "King", "Lewis", "Martin", "Mitchell", "Morris", "Turner"};

constexpr std::array<PlayerPosition, 13> kFinePositions = {
    PlayerPosition::Goalkeeper,
    PlayerPosition::CenterBack,
    PlayerPosition::CenterBack,
    PlayerPosition::LeftBack,
    PlayerPosition::RightBack,
    PlayerPosition::CentralMid,
    PlayerPosition::CentralMid,
    PlayerPosition::DefensiveMid,
    PlayerPosition::OpenMid,
    PlayerPosition::RightWinger,
    PlayerPosition::OffensiveMid,
    PlayerPosition::AttackingMid,
    PlayerPosition::Striker};

uint32_t mixSeed(uint32_t seed, uint32_t salt) noexcept {
    uint64_t hash = 1469598103934665603ULL;
    hash ^= static_cast<uint64_t>(seed);
    hash *= 1099511628211ULL;
    hash ^= static_cast<uint64_t>(salt) + 0x9e3779b97f4a7c15ULL;
    hash *= 1099511628211ULL;
    hash ^= hash >> 29;
    hash *= 0xbf58476d1ce4e5b9ULL;
    hash ^= hash >> 32;
    return static_cast<uint32_t>(hash | 1ULL);
}

std::string toHex(const std::string& text) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() * 2);
    for (unsigned char c : text) {
        out.push_back(kDigits[c >> 4]);
        out.push_back(kDigits[c & 0x0f]);
    }
    return out;
}

bool fromHex(const std::string& hex, std::string& out) {
    if (hex.size() % 2 != 0) {
        return false;
    }
    out.clear();
    out.reserve(hex.size() / 2);
    auto value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int hi = value(hex[i]);
        const int lo = value(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out.push_back(static_cast<char>((hi << 4) | lo));
    }
    return true;
}

uint16_t materializedId(uint16_t youthId) noexcept {
    const uint32_t id = static_cast<uint32_t>(kYouthIdOffset) + static_cast<uint32_t>(youthId);
    return static_cast<uint16_t>(id & 0xffffu);
}

} // namespace

uint32_t YouthSystem::Rng::next() {
    uint32_t x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

int YouthSystem::Rng::range(int low, int high) {
    if (high <= low) {
        return low;
    }
    const uint32_t span = static_cast<uint32_t>(high - low + 1);
    return low + static_cast<int>(next() % span);
}

void YouthSystem::initialize(const std::vector<Club>& clubs, uint32_t seed) {
    academies_.clear();
    graduated_.clear();
    promotedRecords_.clear();
    clubOwners_.clear();
    seed_ = seed;
    nextYouthId_ = 1;
    seasonCounter_ = 0;

    academies_.reserve(clubs.size());
    for (const Club& club : clubs) {
        Academy academy;
        academy.clubId = club.id;
        academy.clubName = club.name;
        generateAcademy(academy, mixSeed(seed_, club.id));
        academies_.push_back(std::move(academy));
    }
}

void YouthSystem::generateAcademy(Academy& academy, uint32_t seed) {
    Rng rng{seed};
    academy.quality = rng.range(25, 90);
    academy.reputation = rng.range(15, 95);
    academy.players.clear();

    const int count = rng.range(8, 14);
    academy.players.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        YouthPlayer youth;
        youth.id = nextYouthId_++;
        youth.age = rng.range(16, 21);
        youth.yearOfBirth = kYouthBaseYear - youth.age;
        youth.rating = rng.range(28, 52);
        youth.potential = youth.rating + rng.range(8, 25);

        if (i == 0) {
            youth.finePosition = PlayerPosition::Goalkeeper;
        } else if (i == 1) {
            youth.finePosition = PlayerPosition::Striker;
        } else {
            const int index = rng.range(0, static_cast<int>(kFinePositions.size()) - 1);
            youth.finePosition = kFinePositions[static_cast<std::size_t>(index)];
        }
        youth.position = static_cast<Position>(coarsePosition(youth.finePosition));

        for (int attempt = 0; attempt < 8; ++attempt) {
            const int firstIndex = rng.range(0, static_cast<int>(kFirstNames.size()) - 1);
            const int lastIndex = rng.range(0, static_cast<int>(kLastNames.size()) - 1);
            youth.name = std::string(kFirstNames[static_cast<std::size_t>(firstIndex)]) + " " +
                         kLastNames[static_cast<std::size_t>(lastIndex)];
            const bool duplicate = std::any_of(academy.players.begin(), academy.players.end(),
                                              [&youth](const YouthPlayer& other) { return other.name == youth.name; });
            if (!duplicate) {
                break;
            }
        }

        clubOwners_.emplace_back(youth.id, academy.clubId);
        academy.players.push_back(std::move(youth));
    }
}

void YouthSystem::newSeason() {
    seasonRng_.state = mixSeed(seed_, seasonCounter_++);

    std::vector<YouthPlayer> graduated;
    for (Academy& academy : academies_) {
        std::vector<YouthPlayer> remaining;
        remaining.reserve(academy.players.size());
        for (YouthPlayer& youth : academy.players) {
            ++youth.age;
            if (youth.rating < youth.potential) {
                youth.rating = std::min(youth.potential, youth.rating + seasonRng_.range(1, 3));
            }
            if (youth.age >= 23 || youth.rating >= youth.potential) {
                youth.promoted = true;
                graduated.push_back(youth);
            } else {
                remaining.push_back(youth);
            }
        }
        academy.players = std::move(remaining);
    }

    for (YouthPlayer& youth : graduated) {
        graduated_.push_back(std::move(youth));
    }
}

uint16_t YouthSystem::clubOf(uint16_t youthId) const {
    for (const auto& owner : clubOwners_) {
        if (owner.first == youthId) {
            return owner.second;
        }
    }
    return 0;
}

const YouthPlayer* YouthSystem::findGraduated(uint16_t youthId) const {
    auto it = std::find_if(graduated_.begin(), graduated_.end(),
                           [youthId](const YouthPlayer& youth) { return youth.id == youthId; });
    if (it == graduated_.end()) {
        return nullptr;
    }
    return &*it;
}

std::vector<YouthPlayer> YouthSystem::promotionsReady() const {
    std::vector<YouthPlayer> ready;
    for (const YouthPlayer& youth : graduated_) {
        const bool alreadyPromoted = std::any_of(promotedRecords_.begin(), promotedRecords_.end(),
                                                 [&youth](const PromotionRecord& record) {
                                                     return record.youthId == youth.id;
                                                 });
        if (!alreadyPromoted) {
            ready.push_back(youth);
        }
    }
    return ready;
}

Player YouthSystem::materialize(const YouthPlayer& youthPlayer) const {
    Player player;
    player.id = materializedId(youthPlayer.id);
    player.clubId = clubOf(youthPlayer.id);
    player.name = youthPlayer.name;
    player.rating = youthPlayer.rating;
    player.form = 70;
    player.goals = 0;
    player.age = youthPlayer.age;
    player.contractYear = kYouthBaseYear + 3;
    player.potential = youthPlayer.potential;
    player.shirtNumber = 0;
    player.position = youthPlayer.position;
    player.finePosition = youthPlayer.finePosition;
    return player;
}

bool YouthSystem::promote(uint16_t youthPlayerId, const Player& templatePlayer) {
    const YouthPlayer* youth = findGraduated(youthPlayerId);
    if (youth == nullptr) {
        return false;
    }
    const bool alreadyPromoted = std::any_of(promotedRecords_.begin(), promotedRecords_.end(),
                                             [youthPlayerId](const PromotionRecord& record) {
                                                 return record.youthId == youthPlayerId;
                                             });
    if (alreadyPromoted) {
        return false;
    }

    PromotionRecord record;
    record.youthId = youthPlayerId;
    record.clubId = templatePlayer.clubId != 0 ? templatePlayer.clubId : clubOf(youthPlayerId);
    record.contractYear = templatePlayer.contractYear != 0 ? templatePlayer.contractYear : (kYouthBaseYear + 3);
    promotedRecords_.push_back(record);
    return true;
}

std::optional<Player> YouthSystem::promotedPlayer(uint16_t youthPlayerId) const {
    const YouthPlayer* youth = findGraduated(youthPlayerId);
    if (youth == nullptr) {
        return std::nullopt;
    }
    auto it = std::find_if(promotedRecords_.begin(), promotedRecords_.end(),
                           [youthPlayerId](const PromotionRecord& record) {
                               return record.youthId == youthPlayerId;
                           });
    if (it == promotedRecords_.end()) {
        return std::nullopt;
    }
    Player player = materialize(*youth);
    player.clubId = it->clubId;
    player.contractYear = it->contractYear;
    player.shirtNumber = 0;
    return player;
}

const Academy* YouthSystem::academyFor(uint16_t clubId) const {
    auto it = std::find_if(academies_.begin(), academies_.end(),
                           [clubId](const Academy& academy) { return academy.clubId == clubId; });
    if (it == academies_.end()) {
        return nullptr;
    }
    return &*it;
}

std::vector<YouthPlayer> YouthSystem::playersOf(uint16_t clubId) const {
    const Academy* academy = academyFor(clubId);
    if (academy == nullptr) {
        return {};
    }
    return academy->players;
}

std::vector<std::string> YouthSystem::summary() const {
    std::vector<std::string> lines;
    lines.reserve(academies_.size() + 2);
    std::size_t total = 0;
    for (const Academy& academy : academies_) {
        total += academy.players.size();
        lines.push_back(academy.clubName + ": " + std::to_string(academy.players.size()) +
                        " juvenis (qualidade " + std::to_string(academy.quality) +
                        ", reputacao " + std::to_string(academy.reputation) + ")");
    }
    lines.push_back("Total de juvenis: " + std::to_string(total));
    lines.push_back("Prontos para promocao: " + std::to_string(promotionsReady().size()));
    return lines;
}

std::string YouthSystem::serialize() const {
    std::ostringstream out;
    out << "FCM26YOUTH1\n";
    out << "S " << seed_ << ' ' << nextYouthId_ << ' ' << seasonCounter_ << '\n';

    for (const Academy& academy : academies_) {
        out << "A " << academy.clubId << ' ' << academy.quality << ' ' << academy.reputation << ' '
            << toHex(academy.clubName) << ' ' << academy.players.size() << '\n';
        for (const YouthPlayer& youth : academy.players) {
            out << "P " << youth.id << ' ' << youth.age << ' ' << youth.rating << ' ' << youth.potential << ' '
                << static_cast<int>(youth.position) << ' ' << static_cast<int>(youth.finePosition) << ' '
                << youth.yearOfBirth << ' ' << (youth.promoted ? 1 : 0) << ' ' << toHex(youth.name) << '\n';
        }
    }

    out << "R " << graduated_.size() << '\n';
    for (const YouthPlayer& youth : graduated_) {
        out << "X " << youth.id << ' ' << youth.age << ' ' << youth.rating << ' ' << youth.potential << ' '
            << static_cast<int>(youth.position) << ' ' << static_cast<int>(youth.finePosition) << ' '
            << youth.yearOfBirth << ' ' << (youth.promoted ? 1 : 0) << ' ' << toHex(youth.name) << '\n';
    }

    out << "T " << promotedRecords_.size() << '\n';
    for (const PromotionRecord& record : promotedRecords_) {
        out << "W " << record.youthId << ' ' << record.clubId << ' ' << record.contractYear << '\n';
    }

    out << "C " << clubOwners_.size() << '\n';
    for (const auto& owner : clubOwners_) {
        out << "O " << owner.first << ' ' << owner.second << '\n';
    }

    out << "E\n";
    return out.str();
}

YouthSystem YouthSystem::deserialize(const std::string& data) {
    YouthSystem system;
    std::istringstream in(data);
    std::string line;
    if (!std::getline(in, line) || line != "FCM26YOUTH1") {
        return system;
    }

    auto parseYouthLine = [](const std::string& text, YouthPlayer& youth) {
        std::istringstream playerRow(text);
        std::string playerTag;
        std::string nameHex;
        int position = 0;
        int finePosition = 0;
        int promoted = 0;
        playerRow >> playerTag >> youth.id >> youth.age >> youth.rating >> youth.potential
                  >> position >> finePosition >> youth.yearOfBirth >> promoted >> nameHex;
        youth.position = static_cast<Position>(position);
        youth.finePosition = static_cast<PlayerPosition>(finePosition);
        youth.promoted = promoted != 0;
        fromHex(nameHex, youth.name);
    };

    Academy current;
    bool hasCurrent = false;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "E") {
            break;
        }
        if (tag == "S") {
            row >> system.seed_ >> system.nextYouthId_ >> system.seasonCounter_;
            continue;
        }
        if (tag == "A") {
            if (hasCurrent) {
                system.academies_.push_back(std::move(current));
            }
            current = Academy{};
            hasCurrent = true;
            std::size_t count = 0;
            std::string nameHex;
            row >> current.clubId >> current.quality >> current.reputation >> nameHex >> count;
            fromHex(nameHex, current.clubName);
            for (std::size_t i = 0; i < count; ++i) {
                std::string playerLine;
                if (!std::getline(in, playerLine)) {
                    break;
                }
                YouthPlayer youth;
                parseYouthLine(playerLine, youth);
                current.players.push_back(std::move(youth));
            }
            continue;
        }
        if (tag == "R") {
            std::size_t count = 0;
            row >> count;
            for (std::size_t i = 0; i < count; ++i) {
                std::string playerLine;
                if (!std::getline(in, playerLine)) {
                    break;
                }
                YouthPlayer youth;
                parseYouthLine(playerLine, youth);
                system.graduated_.push_back(std::move(youth));
            }
            continue;
        }
        if (tag == "T") {
            std::size_t count = 0;
            row >> count;
            for (std::size_t i = 0; i < count; ++i) {
                std::string recordLine;
                if (!std::getline(in, recordLine)) {
                    break;
                }
                std::istringstream recordRow(recordLine);
                std::string recordTag;
                PromotionRecord record;
                recordRow >> recordTag >> record.youthId >> record.clubId >> record.contractYear;
                system.promotedRecords_.push_back(record);
            }
            continue;
        }
        if (tag == "C") {
            std::size_t count = 0;
            row >> count;
            for (std::size_t i = 0; i < count; ++i) {
                std::string ownerLine;
                if (!std::getline(in, ownerLine)) {
                    break;
                }
                std::istringstream ownerRow(ownerLine);
                std::string ownerTag;
                uint16_t youthId = 0;
                uint16_t clubId = 0;
                ownerRow >> ownerTag >> youthId >> clubId;
                system.clubOwners_.emplace_back(youthId, clubId);
            }
            continue;
        }
    }

    if (hasCurrent) {
        system.academies_.push_back(std::move(current));
    }
    return system;
}

} // namespace fcm
