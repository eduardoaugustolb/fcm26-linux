#include "targets.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace fcm {
namespace {

class XorShift32 {
public:
    explicit XorShift32(uint32_t seed) : state_(seed != 0 ? seed : 0x9e3779b9u) {}

    uint32_t next() {
        uint32_t value = state_;
        value ^= value << 13;
        value ^= value >> 17;
        value ^= value << 5;
        state_ = value;
        return value;
    }

    int range(int low, int high) {
        if (high <= low) {
            return low;
        }
        const uint32_t span = static_cast<uint32_t>(high - low) + 1u;
        return low + static_cast<int>(next() % span);
    }

private:
    uint32_t state_{};
};

uint32_t mixSeed(uint32_t seed, uint16_t clubId) {
    uint32_t value = seed ^ (static_cast<uint32_t>(clubId) + 0x9e3779b9u);
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return value != 0 ? value : 0x9e3779b9u;
}

std::string ordinal(int value) {
    const long long absolute = std::abs(static_cast<long long>(value));
    const int lastTwo = static_cast<int>(absolute % 100);
    const char* suffix = "th";
    if (lastTwo < 11 || lastTwo > 13) {
        if (absolute % 10 == 1) {
            suffix = "st";
        } else if (absolute % 10 == 2) {
            suffix = "nd";
        } else if (absolute % 10 == 3) {
            suffix = "rd";
        }
    }
    return std::to_string(value) + suffix;
}

std::string money(long value) {
    const bool negative = value < 0;
    unsigned long long magnitude = negative
        ? static_cast<unsigned long long>(-(value + 1)) + 1ull
        : static_cast<unsigned long long>(value);

    std::string digits = std::to_string(magnitude);
    std::string grouped;
    for (std::size_t index = 0; index < digits.size(); ++index) {
        if (index > 0 && (digits.size() - index) % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(digits[index]);
    }
    return negative ? "-£" + grouped : "£" + grouped;
}

std::string escape(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        default: escaped.push_back(character); break;
        }
    }
    return escaped;
}

std::string unescape(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '\\' || index + 1 >= value.size()) {
            result.push_back(value[index]);
            continue;
        }
        ++index;
        switch (value[index]) {
        case '\\': result.push_back('\\'); break;
        case 'p': result.push_back('|'); break;
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        default:
            result.push_back('\\');
            result.push_back(value[index]);
            break;
        }
    }
    return result;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    for (std::size_t index = 0; index < line.size(); ++index) {
        const char character = line[index];
        if (character != '|') {
            field.push_back(character);
            continue;
        }
        fields.push_back(field);
        field.clear();
    }
    fields.push_back(field);
    return fields;
}

bool parseInt(std::string_view text, int& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

const char* targetTypeName(TargetType type) {
    switch (type) {
    case TargetType::LeaguePosition: return "LeaguePosition";
    case TargetType::WinLeague: return "WinLeague";
    case TargetType::CupVictory: return "CupVictory";
    case TargetType::PointsTarget: return "PointsTarget";
    case TargetType::BudgetBalance: return "BudgetBalance";
    case TargetType::YouthDevelopment: return "YouthDevelopment";
    case TargetType::WinPromotion: return "WinPromotion";
    }
    return "LeaguePosition";
}

bool targetTypeFromName(std::string_view name, TargetType& type) {
    if (name == "LeaguePosition") type = TargetType::LeaguePosition;
    else if (name == "WinLeague") type = TargetType::WinLeague;
    else if (name == "CupVictory") type = TargetType::CupVictory;
    else if (name == "PointsTarget") type = TargetType::PointsTarget;
    else if (name == "BudgetBalance") type = TargetType::BudgetBalance;
    else if (name == "YouthDevelopment") type = TargetType::YouthDevelopment;
    else if (name == "WinPromotion") type = TargetType::WinPromotion;
    else return false;
    return true;
}

BoardTarget makeTarget(TargetType type, std::string description, int numericValue) {
    BoardTarget target;
    target.type = type;
    target.description = std::move(description);
    target.numericValue = numericValue;
    return target;
}

std::string leagueContext(const std::vector<std::string>& leagueNames,
                          const std::vector<TableRow>& table,
                          int userPosition) {
    if (leagueNames.empty()) {
        return {};
    }
    if (leagueNames.size() == 1) {
        return " in " + leagueNames.front();
    }
    if (userPosition >= 1 && static_cast<std::size_t>(userPosition) <= table.size()) {
        const int team = table[static_cast<std::size_t>(userPosition - 1)].team;
        if (team >= 0 && static_cast<std::size_t>(team) < leagueNames.size()) {
            return " (" + leagueNames[static_cast<std::size_t>(team)] + ")";
        }
    }
    return {};
}

} // namespace

void BoardSystem::setTargetsForNewCareer(uint16_t clubId,
                                         std::string clubName,
                                         int reputation,
                                         uint32_t seed) {
    targets_.clear();
    clubName_ = std::move(clubName);

    const int boundedReputation = std::clamp(reputation, 1, 99);
    XorShift32 random(mixSeed(seed, clubId));

    int budgetTarget = 0;
    int youthTarget = 45;
    if (boundedReputation >= 75) {
        budgetTarget = 500000;
        youthTarget = 65;
    } else if (boundedReputation >= 55) {
        budgetTarget = 100000;
        youthTarget = 55;
    } else if (boundedReputation >= 35) {
        budgetTarget = 25000;
        youthTarget = 50;
    }

    targets_.push_back(makeTarget(
        TargetType::BudgetBalance,
        budgetTarget > 0
            ? "Finish the season with a balance of at least " + money(budgetTarget)
            : "Keep the club's balance at or above £0",
        budgetTarget));
    targets_.push_back(makeTarget(
        TargetType::YouthDevelopment,
        "Develop the academy to an average quality of at least " + std::to_string(youthTarget),
        youthTarget));

    if (boundedReputation >= 75) {
        const int leaguePosition = random.range(3, 4);
        targets_.push_back(makeTarget(
            TargetType::LeaguePosition,
            "Finish in the top " + std::to_string(leaguePosition),
            leaguePosition));

        if (random.range(0, 1) == 0) {
            targets_.push_back(makeTarget(
                TargetType::WinLeague,
                "Win the league",
                1));
        } else {
            targets_.push_back(makeTarget(
                TargetType::CupVictory,
                "Win a cup competition",
                1));
        }
    } else if (boundedReputation >= 55) {
        const int leaguePosition = random.range(6, 10);
        targets_.push_back(makeTarget(
            TargetType::LeaguePosition,
            "Finish in the top " + std::to_string(leaguePosition),
            leaguePosition));

        if (random.range(0, 1) == 0) {
            const int points = random.range(65, 75);
            targets_.push_back(makeTarget(
                TargetType::PointsTarget,
                "Finish the league with at least " + std::to_string(points) + " points",
                points));
        }
    } else if (boundedReputation >= 35) {
        const int promotionPlaces = random.range(2, 3);
        targets_.push_back(makeTarget(
            TargetType::WinPromotion,
            "Win promotion",
            promotionPlaces));

        if (random.range(0, 1) == 0) {
            const int points = random.range(60, 70);
            targets_.push_back(makeTarget(
                TargetType::PointsTarget,
                "Finish the league with at least " + std::to_string(points) + " points",
                points));
        }
    } else {
        targets_.push_back(makeTarget(
            TargetType::LeaguePosition,
            "Avoid the relegation zone",
            0));

        if (random.range(0, 1) == 0) {
            const int points = random.range(45, 60);
            targets_.push_back(makeTarget(
                TargetType::PointsTarget,
                "Finish the league with at least " + std::to_string(points) + " points",
                points));
        }
    }
}

const std::vector<BoardTarget>& BoardSystem::targets() const {
    return targets_;
}

void BoardSystem::evaluate(const std::vector<TableRow>& table,
                           const std::vector<std::string>& leagueNames,
                           int userPosition,
                           long cash,
                           long wageBill,
                           int youthQuality,
                           bool cupWinner) {
    int userPoints = 0;
    if (userPosition >= 1 && static_cast<std::size_t>(userPosition) <= table.size()) {
        userPoints = table[static_cast<std::size_t>(userPosition - 1)].points;
    }

    const std::string context = leagueContext(leagueNames, table, userPosition);
    const std::string position = ordinal(userPosition);

    for (BoardTarget& target : targets_) {
        target.achieved = false;
        target.failed = false;
        target.feedback.clear();

        switch (target.type) {
        case TargetType::LeaguePosition:
            if (target.numericValue == 0) {
                const int safePosition = table.empty()
                    ? 1
                    : std::max(1, static_cast<int>(table.size()) - 2);
                target.achieved = userPosition >= 1 && userPosition <= safePosition;
                target.feedback = target.achieved
                    ? "Objective met: Finished " + position + " and avoided relegation" + context
                    : "Objective failed: needed to avoid relegation, finished " + position + context;
            } else {
                target.achieved = userPosition >= 1 && userPosition <= target.numericValue;
                target.feedback = target.achieved
                    ? "Objective met: Finished " + position + context
                    : "Objective failed: needed top " + std::to_string(target.numericValue)
                        + ", finished " + position + context;
            }
            break;

        case TargetType::WinLeague:
            target.achieved = userPosition == 1;
            target.feedback = target.achieved
                ? "Objective met: Won the league" + context
                : "Objective failed: needed to win the league, finished " + position + context;
            break;

        case TargetType::CupVictory:
            target.achieved = cupWinner;
            target.feedback = target.achieved
                ? "Objective met: Won a cup competition"
                : "Objective failed: needed to win a cup competition";
            break;

        case TargetType::PointsTarget:
            target.achieved = userPoints >= target.numericValue;
            target.feedback = target.achieved
                ? "Objective met: Finished with " + std::to_string(userPoints) + " points"
                : "Objective failed: needed " + std::to_string(target.numericValue)
                    + " points, finished with " + std::to_string(userPoints);
            break;

        case TargetType::BudgetBalance:
            target.achieved = cash >= target.numericValue;
            target.feedback = target.achieved
                ? "Objective met: Balance is " + money(cash)
                    + " (wage bill " + money(wageBill) + ")"
                : "Objective failed: needed a balance of at least " + money(target.numericValue)
                    + ", balance is " + money(cash)
                    + " (wage bill " + money(wageBill) + ")";
            break;

        case TargetType::YouthDevelopment:
            target.achieved = youthQuality >= target.numericValue;
            target.feedback = target.achieved
                ? "Objective met: Academy quality is " + std::to_string(youthQuality)
                : "Objective failed: needed academy quality " + std::to_string(target.numericValue)
                    + ", current quality is " + std::to_string(youthQuality);
            break;

        case TargetType::WinPromotion:
            target.achieved = userPosition >= 1 && userPosition <= target.numericValue;
            target.feedback = target.achieved
                ? "Objective met: Won promotion after finishing " + position + context
                : "Objective failed: needed a top " + std::to_string(target.numericValue)
                    + " finish to win promotion, finished " + position + context;
            break;
        }

        target.failed = !target.achieved;
    }
}

int BoardSystem::confidence() const {
    int value = 50;
    for (const BoardTarget& target : targets_) {
        if (target.achieved) {
            value += 12;
        } else if (target.failed) {
            value -= 18;
        }
    }
    return std::clamp(value, 0, 100);
}

std::vector<std::string> BoardSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Board confidence: " + std::to_string(confidence()) + "%");
    for (const BoardTarget& target : targets_) {
        const std::string state = target.achieved ? "Met" : (target.failed ? "Failed" : "Pending");
        lines.push_back("[" + state + "] " + target.description);
        if (!target.feedback.empty()) {
            lines.push_back(target.feedback);
        }
    }
    return lines;
}

std::string BoardSystem::serialize() const {
    std::ostringstream output;
    output << "FCM26_BOARD_TARGETS_V1\n";
    output << "CLUB|" << escape(clubName_) << '\n';
    for (const BoardTarget& target : targets_) {
        output << "TARGET|" << targetTypeName(target.type)
               << '|' << target.numericValue
               << '|' << (target.achieved ? 1 : 0)
               << '|' << (target.failed ? 1 : 0)
               << '|' << escape(target.description)
               << '|' << escape(target.feedback)
               << '\n';
    }
    return output.str();
}

BoardSystem BoardSystem::deserialize(const std::string& serialized) {
    BoardSystem board;
    std::istringstream input(serialized);
    std::string line;
    bool headerFound = false;

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == "FCM26_BOARD_TARGETS_V1") {
            headerFound = true;
            continue;
        }
        if (!headerFound) {
            continue;
        }

        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) {
            continue;
        }
        if (fields[0] == "CLUB" && fields.size() >= 2) {
            board.clubName_ = unescape(fields[1]);
        } else if (fields[0] == "TARGET" && fields.size() >= 7) {
            BoardTarget target;
            if (!targetTypeFromName(fields[1], target.type)) {
                continue;
            }
            if (!parseInt(fields[2], target.numericValue)) {
                continue;
            }
            target.achieved = fields[3] == "1";
            target.failed = fields[4] == "1";
            target.description = unescape(fields[5]);
            target.feedback = unescape(fields[6]);
            board.targets_.push_back(std::move(target));
        }
    }
    return board;
}

} // namespace fcm
