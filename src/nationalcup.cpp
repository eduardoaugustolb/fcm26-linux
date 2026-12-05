#include "nationalcup.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <utility>

#include "cups.hpp"

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_NATIONALCUP_V1";

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped += ch; break;
        }
    }
    return escaped;
}

std::string unescapeField(const std::string& value) {
    std::string unescaped;
    unescaped.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            unescaped += value[i];
            continue;
        }
        ++i;
        switch (value[i]) {
        case '\\': unescaped += '\\'; break;
        case 'p': unescaped += '|'; break;
        case 'n': unescaped += '\n'; break;
        case 'r': unescaped += '\r'; break;
        case 't': unescaped += '\t'; break;
        default:
            unescaped += '\\';
            unescaped += value[i];
            break;
        }
    }
    return unescaped;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            fields.push_back(current);
            current.clear();
            continue;
        }
        if (line[i] == '\\' && i + 1 < line.size()) current += line[i++];
        current += line[i];
    }
    fields.push_back(current);
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseLong(const std::string& text, long& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) return false;
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) return false;
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "0") { value = false; return true; }
    if (text == "1") { value = true; return true; }
    return false;
}

std::vector<std::string> splitIds(const std::string& text) {
    std::vector<std::string> result;
    if (text.empty()) return result;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t pos = text.find(',', start);
        if (pos == std::string::npos) {
            result.push_back(text.substr(start));
            break;
        }
        result.push_back(text.substr(start, pos - start));
        start = pos + 1;
    }
    return result;
}

int powerOfTwoFloor(int value) {
    int result = 1;
    while (result * 2 <= value) result *= 2;
    return result;
}

int poissonSample(uint64_t& state, double lambda) {
    if (lambda <= 0.0) return 0;
    lambda = std::min(lambda, 8.0);
    const double limit = std::exp(-lambda);
    state += 0x9e3779b97f4a7c15ULL;
    uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    z ^= z >> 31;
    double product = static_cast<double>(z >> 11) / static_cast<double>(1ULL << 53);
    int k = 0;
    while (product > limit) {
        ++k;
        state += 0x9e3779b97f4a7c15ULL;
        uint64_t z2 = state;
        z2 = (z2 ^ (z2 >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z2 = (z2 ^ (z2 >> 27)) * 0x94d049bb133111ebULL;
        z2 ^= z2 >> 31;
        product *= static_cast<double>(z2 >> 11) / static_cast<double>(1ULL << 53);
        if (k > 12) break;
    }
    return k;
}

} // namespace

const char* nationalCupStageLabel(NationalCupStage stage) {
    switch (stage) {
    case NationalCupStage::First64: return "Fase de 64";
    case NationalCupStage::FirstRound: return "Primeira Fase";
    case NationalCupStage::RoundOf16: return "Oitavas";
    case NationalCupStage::QuarterFinal: return "Quartas";
    case NationalCupStage::SemiFinal: return "Semifinal";
    case NationalCupStage::Final: return "Final";
    }
    return "Fase";
}

uint32_t NationalCup::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int NationalCup::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

double NationalCup::Rng::unit() {
    return static_cast<double>(next() >> 8) / static_cast<double>(1U << 24);
}

const NationalCupClub* NationalCup::info(uint16_t clubId) const {
    for (const ClubInfo& entry : clubs_) {
        if (entry.club.clubId == clubId) return &entry.club;
    }
    return nullptr;
}

std::string NationalCup::nameOf(uint16_t clubId) const {
    const NationalCupClub* club = info(clubId);
    return club ? club->name : std::string("Clube ") + std::to_string(clubId);
}

int NationalCup::positionOf(uint16_t clubId) const {
    for (const ClubInfo& entry : clubs_) {
        if (entry.club.clubId == clubId) return entry.position;
    }
    return 0;
}

bool NationalCup::betterSeed(uint16_t a, uint16_t b) const {
    const int pa = positionOf(a);
    const int pb = positionOf(b);
    const bool validA = pa > 0;
    const bool validB = pb > 0;
    if (validA != validB) return validA;
    if (validA && pa != pb) return pa < pb;
    const NationalCupClub* clubA = info(a);
    const NationalCupClub* clubB = info(b);
    const double sa = clubA ? clubA->strength : 50.0;
    const double sb = clubB ? clubB->strength : 50.0;
    if (sa != sb) return sa > sb;
    return a < b;
}

void NationalCup::buildStages(int teamCount) {
    stages_.clear();
    if (teamCount < 2) return;
    int rounds = 0;
    while ((1 << rounds) < teamCount) ++rounds;
    static const NationalCupStage kAllStages[] = {
        NationalCupStage::First64, NationalCupStage::FirstRound, NationalCupStage::RoundOf16,
        NationalCupStage::QuarterFinal, NationalCupStage::SemiFinal, NationalCupStage::Final,
    };
    static const int kAllStageCount = 6;
    const int first = kAllStageCount - rounds;
    int teamsIn = teamCount;
    for (int i = first; i < kAllStageCount; ++i) {
        StageDef def;
        def.stage = kAllStages[i];
        def.label = nationalCupStageLabel(def.stage);
        def.teamsIn = teamsIn;
        def.teamsOut = teamsIn / 2;
        def.early = static_cast<int>(def.stage) <= static_cast<int>(NationalCupStage::RoundOf16);
        teamsIn = def.teamsOut;
        stages_.push_back(def);
    }
}

void NationalCup::buildSchedule() {
    turnRounds_.clear();
    int turns = 0;
    for (const StageDef& stage : stages_) turns += legsFor(stage);
    if (turns <= 0) return;
    const int start = std::max(1, options_.calendarStartRound);
    const int available = std::max(1, options_.totalRounds - start + 1);
    for (int t = 0; t < turns; ++t) {
        const int round = turns == 1
                              ? start
                              : start + (t * (available - 1)) / (turns - 1);
        turnRounds_.push_back(round);
    }
}

int NationalCup::legsFor(const StageDef& stage) const {
    return options_.twoLegsEarlyStages && stage.early ? 2 : 1;
}

int NationalCup::turnOffsetFor(int stageIndex) const {
    int offset = 0;
    for (int i = 0; i < stageIndex && i < static_cast<int>(stages_.size()); ++i) {
        offset += legsFor(stages_[static_cast<std::size_t>(i)]);
    }
    return offset;
}

void NationalCup::createStageFixtures(int stageIndex, const std::vector<uint16_t>& participants) {
    if (stageIndex < 0 || stageIndex >= static_cast<int>(stages_.size())) return;
    const StageDef& stage = stages_[static_cast<std::size_t>(stageIndex)];
    const int legs = legsFor(stage);
    const int offset = turnOffsetFor(stageIndex);
    for (std::size_t i = 0; i + 1 < participants.size(); i += 2) {
        uint16_t first = participants[i];
        uint16_t second = participants[i + 1];
        if (!betterSeed(first, second)) std::swap(first, second);
        for (int leg = 1; leg <= legs; ++leg) {
            NationalCupFixture fixture;
            fixture.stage = stage.stage;
            fixture.leg = leg;
            fixture.home = leg == 1 ? first : second;
            fixture.away = leg == 1 ? second : first;
            const int turn = offset + leg - 1;
            fixture.round = (turn >= 0 && turn < static_cast<int>(turnRounds_.size()))
                                ? turnRounds_[static_cast<std::size_t>(turn)]
                                : std::max(1, options_.calendarStartRound);
            fixtures_.push_back(fixture);
        }
    }
}

void NationalCup::initialize(const std::vector<NationalCupClub>& clubs,
                              const NationalCupClub& userClub,
                              const std::vector<uint16_t>& leagueOrder,
                              uint32_t seed,
                              const NationalCupOptions& options) {
    clubs_.clear();
    fixtures_.clear();
    standings_.clear();
    participants_.clear();
    eliminated_.clear();
    options_ = options;
    options_.teamCount = options_.teamCount == 64 ? 64 : 32;
    options_.calendarStartRound = std::max(1, options_.calendarStartRound);
    options_.totalRounds = std::max(options_.calendarStartRound, options_.totalRounds);
    seed_ = seed;
    userClubId_ = userClub.clubId;
    championId_ = 0;
    runnerUpId_ = 0;
    stageIndex_ = 0;
    currentRound_ = options_.calendarStartRound;
    userEliminated_ = false;

    auto positionOfInOrder = [&leagueOrder](uint16_t clubId) -> int {
        for (std::size_t i = 0; i < leagueOrder.size(); ++i) {
            if (leagueOrder[i] == clubId) return static_cast<int>(i + 1);
        }
        return 0;
    };

    auto addClub = [this, &positionOfInOrder](const NationalCupClub& club) {
        if (club.clubId == 0) return;
        for (const ClubInfo& entry : clubs_) {
            if (entry.club.clubId == club.clubId) return;
        }
        ClubInfo info;
        info.club = club;
        info.position = positionOfInOrder(club.clubId);
        clubs_.push_back(std::move(info));
    };

    for (const NationalCupClub& club : clubs) addClub(club);
    if (userClub.clubId != 0) {
        bool found = false;
        for (const ClubInfo& entry : clubs_) {
            if (entry.club.clubId == userClub.clubId) { found = true; break; }
        }
        if (!found) addClub(userClub);
    }

    std::stable_sort(clubs_.begin(), clubs_.end(), [](const ClubInfo& a, const ClubInfo& b) {
        const bool validA = a.position > 0;
        const bool validB = b.position > 0;
        if (validA != validB) return validA;
        if (validA && a.position != b.position) return a.position < b.position;
        if (a.club.strength != b.club.strength) return a.club.strength > b.club.strength;
        return a.club.clubId < b.club.clubId;
    });

    const int available = static_cast<int>(clubs_.size());
    const int fieldSize = powerOfTwoFloor(std::min(options_.teamCount, available));
    if (fieldSize < 2) {
        buildStages(0);
        buildSchedule();
        return;
    }

    // O clube do usuario sempre participates: se ficou fora do campo pela
    // posição na liga, ocupa a última vaga disponível.
    if (userClubId_ != 0) {
        for (std::size_t i = 0; i < clubs_.size(); ++i) {
            if (clubs_[i].club.clubId != userClubId_) continue;
            if (i >= static_cast<std::size_t>(fieldSize)) {
                std::swap(clubs_[i], clubs_[static_cast<std::size_t>(fieldSize) - 1]);
            }
            break;
        }
    }
    clubs_.resize(static_cast<std::size_t>(fieldSize));
    clubList_.clear();
    clubList_.reserve(clubs_.size());
    for (const ClubInfo& entry : clubs_) clubList_.push_back(entry.club);

    // Sorteio por potes: a posição final da liga define o pote (seed da copa).
    const int potSize = fieldSize >= 8 ? fieldSize / 4 : std::max(1, fieldSize / 2);
    const int potCount = fieldSize / potSize;
    std::vector<CupTeam> cupTeams;
    cupTeams.reserve(static_cast<std::size_t>(fieldSize));
    for (int i = 0; i < fieldSize; ++i) {
        CupTeam team;
        team.clubId = clubs_[static_cast<std::size_t>(i)].club.clubId;
        team.name = clubs_[static_cast<std::size_t>(i)].club.name;
        team.strength = clubs_[static_cast<std::size_t>(i)].club.strength;
        team.seed = i / potSize + 1; // pote 1..4 (0 é reservado para "sem seed")
        cupTeams.push_back(std::move(team));
    }
    const std::vector<CupTeam> drawn = cupDrawBySeed(cupTeams, seed_);

    std::vector<uint16_t> leaves;
    leaves.reserve(static_cast<std::size_t>(fieldSize));
    auto pot = [&drawn, potSize](int index, int offset) -> uint16_t {
        return drawn[static_cast<std::size_t>(index * potSize + offset)].clubId;
    };
    if (potCount == 4) {
        // Confronto pote 1 x pote 4 e pote 2 x pote 3, alternados para que as
        // oitavas confrontem clubes de potes diferentes.
        for (int i = 0; i < potSize; ++i) {
            leaves.push_back(pot(0, i));
            leaves.push_back(pot(3, i));
            leaves.push_back(pot(1, i));
            leaves.push_back(pot(2, i));
        }
    } else if (potCount == 2) {
        for (int i = 0; i < potSize; ++i) {
            leaves.push_back(pot(0, i));
            leaves.push_back(pot(1, i));
        }
    } else {
        for (const CupTeam& team : drawn) leaves.push_back(team.clubId);
    }

    buildStages(fieldSize);
    buildSchedule();
    participants_ = leaves;
    stageIndex_ = 0;
    createStageFixtures(0, participants_);
}

void NationalCup::setRound(int round) {
    currentRound_ = std::max(1, round);
}

void NationalCup::setTotalRounds(int rounds) {
    options_.totalRounds = std::max(options_.calendarStartRound, rounds);
    buildSchedule();
    for (NationalCupFixture& fixture : fixtures_) {
        int legOffset = 0;
        for (const StageDef& stage : stages_) {
            if (stage.stage == fixture.stage) break;
            legOffset += legsFor(stage);
        }
        const int turn = legOffset + fixture.leg - 1;
        if (turn >= 0 && turn < static_cast<int>(turnRounds_.size())) {
            fixture.round = turnRounds_[static_cast<std::size_t>(turn)];
        }
    }
}

NationalCupStanding* NationalCup::standingFor(uint16_t clubId) {
    for (NationalCupStanding& row : standings_) {
        if (row.clubId == clubId) return &row;
    }
    NationalCupStanding row;
    row.clubId = clubId;
    row.name = nameOf(clubId);
    standings_.push_back(std::move(row));
    return &standings_.back();
}

void NationalCup::updateStanding(const NationalCupFixture& fixture) {
    if (!fixture.played || fixture.homeGoals < 0 || fixture.awayGoals < 0) return;
    standingFor(fixture.home);
    standingFor(fixture.away);
    NationalCupStanding* home = standingFor(fixture.home);
    NationalCupStanding* away = standingFor(fixture.away);
    home->played++;
    away->played++;
    home->goalsFor += fixture.homeGoals;
    home->goalsAgainst += fixture.awayGoals;
    away->goalsFor += fixture.awayGoals;
    away->goalsAgainst += fixture.homeGoals;
    if (fixture.homeGoals > fixture.awayGoals) {
        home->won++;
        away->lost++;
    } else if (fixture.homeGoals < fixture.awayGoals) {
        away->won++;
        home->lost++;
    } else {
        home->drawn++;
        away->drawn++;
    }
    const int stageValue = static_cast<int>(fixture.stage);
    home->stageReached = std::max(home->stageReached, stageValue);
    away->stageReached = std::max(away->stageReached, stageValue);
}

void NationalCup::shootout(const NationalCupFixture& fixture, Rng& rng,
                           int& homePens, int& awayPens) {
    const NationalCupClub* homeClub = info(fixture.home);
    const NationalCupClub* awayClub = info(fixture.away);
    const double homeStrength = homeClub ? homeClub->strength : 50.0;
    const double awayStrength = awayClub ? awayClub->strength : 50.0;
    const double homeProb = std::clamp(0.70 + (homeStrength - awayStrength) / 250.0, 0.55, 0.85);
    const double awayProb = std::clamp(0.70 - (homeStrength - awayStrength) / 250.0, 0.55, 0.85);
    int homeScore = 0;
    int awayScore = 0;
    for (int kick = 0; kick < 5; ++kick) {
        if (rng.unit() < homeProb) ++homeScore;
        if (rng.unit() < awayProb) ++awayScore;
    }
    while (homeScore == awayScore) {
        const int homeKick = rng.unit() < homeProb ? 1 : 0;
        const int awayKick = rng.unit() < awayProb ? 1 : 0;
        if (homeKick == awayKick) continue;
        if (homeKick > awayKick) ++homeScore;
        else ++awayScore;
        break;
    }
    homePens = homeScore;
    awayPens = awayScore;
}

void NationalCup::simulateFixture(NationalCupFixture& fixture, int fixtureIndex) {
    const NationalCupClub* homeClub = info(fixture.home);
    const NationalCupClub* awayClub = info(fixture.away);
    const double homeStrength = homeClub ? homeClub->strength : 50.0;
    const double awayStrength = awayClub ? awayClub->strength : 50.0;
    uint64_t state = static_cast<uint64_t>(seed_) * 0x9e3779b97f4a7c15ULL +
                     static_cast<uint64_t>(fixtureIndex + 1) * 0x100000001b3ULL + 0xabcdefULL;
    const double diff = (homeStrength - awayStrength) / 20.0;
    const double homeLambda = std::clamp(1.35 + diff * 0.25, 0.20, 3.60);
    const double awayLambda = std::clamp(1.15 - diff * 0.25, 0.15, 3.20);
    fixture.homeGoals = poissonSample(state, homeLambda);
    fixture.awayGoals = poissonSample(state, awayLambda);
    fixture.played = true;

    const bool singleLeg = legsFor(stages_[static_cast<std::size_t>(stageIndex_)]) == 1;
    if (singleLeg && fixture.homeGoals == fixture.awayGoals) {
        Rng rng;
        rng.state = state ^ 0x9e3779b97f4a7c15ULL;
        shootout(fixture, rng, fixture.homePens, fixture.awayPens);
    }
    updateStanding(fixture);
}

bool NationalCup::stageComplete(int stageIndex) const {
    if (stageIndex < 0 || stageIndex >= static_cast<int>(stages_.size())) return false;
    const NationalCupStage stage = stages_[static_cast<std::size_t>(stageIndex)].stage;
    bool found = false;
    for (const NationalCupFixture& fixture : fixtures_) {
        if (fixture.stage != stage) continue;
        found = true;
        if (!fixture.played) return false;
    }
    return found;
}

void NationalCup::completeStage(int stageIndex) {
    const StageDef& stage = stages_[static_cast<std::size_t>(stageIndex)];

    struct Pair {
        uint16_t first{};
        uint16_t second{};
        int goalsFirst{};
        int goalsSecond{};
        int lastFixture{-1};
    };
    std::vector<Pair> pairs;
    for (std::size_t i = 0; i < fixtures_.size(); ++i) {
        const NationalCupFixture& fixture = fixtures_[i];
        if (fixture.stage != stage.stage || !fixture.played) continue;
        Pair* target = nullptr;
        for (Pair& candidate : pairs) {
            const bool same = (candidate.first == fixture.home && candidate.second == fixture.away) ||
                              (candidate.first == fixture.away && candidate.second == fixture.home);
            if (same) { target = &candidate; break; }
        }
        if (!target) {
            Pair pair;
            pair.first = fixture.home;
            pair.second = fixture.away;
            pairs.push_back(pair);
            target = &pairs.back();
        }
        if (fixture.home == target->first) {
            target->goalsFirst += fixture.homeGoals;
            target->goalsSecond += fixture.awayGoals;
        } else {
            target->goalsFirst += fixture.awayGoals;
            target->goalsSecond += fixture.homeGoals;
        }
        target->lastFixture = static_cast<int>(i);
    }

    std::vector<uint16_t> winners;
    std::vector<uint16_t> losers;
    for (Pair& pair : pairs) {
        uint16_t winner = pair.first;
        uint16_t loser = pair.second;
        if (pair.goalsFirst < pair.goalsSecond) {
            winner = pair.second;
            loser = pair.first;
        } else if (pair.goalsFirst == pair.goalsSecond) {
            if (pair.lastFixture >= 0) {
                NationalCupFixture& last = fixtures_[static_cast<std::size_t>(pair.lastFixture)];
                if (last.homePens >= 0 && last.awayPens >= 0 && last.homePens != last.awayPens) {
                    const uint16_t pensWinner = last.homePens > last.awayPens ? last.home : last.away;
                    const uint16_t pensLoser = last.homePens > last.awayPens ? last.away : last.home;
                    winner = pensWinner;
                    loser = pensLoser;
                } else if (last.homePens < 0 && last.awayPens < 0) {
                    Rng rng;
                    rng.state = static_cast<uint64_t>(seed_) * 0x2545f4914f6cdd1dULL +
                                static_cast<uint64_t>(pair.lastFixture + 1) * 0x9e3779b97f4a7c15ULL + 7ULL;
                    shootout(last, rng, last.homePens, last.awayPens);
                    winner = last.homePens > last.awayPens ? last.home : last.away;
                    loser = last.homePens > last.awayPens ? last.away : last.home;
                }
            }
        }
        winners.push_back(winner);
        losers.push_back(loser);
        eliminated_.push_back(loser);
        if (loser == userClubId_) userEliminated_ = true;
    }

    if (stageIndex + 1 >= static_cast<int>(stages_.size())) {
        if (!winners.empty()) championId_ = winners.front();
        if (!losers.empty()) runnerUpId_ = losers.back();
        stageIndex_ = static_cast<int>(stages_.size());
        return;
    }

    participants_ = winners;
    stageIndex_ = stageIndex + 1;
    createStageFixtures(stageIndex_, participants_);
}

std::vector<NationalCupFixture> NationalCup::advanceRound() {
    std::vector<NationalCupFixture> simulated;
    if (stages_.empty()) return simulated;

    bool created = true;
    while (created) {
        created = false;
        for (std::size_t i = 0; i < fixtures_.size(); ++i) {
            NationalCupFixture& fixture = fixtures_[i];
            if (fixture.played || fixture.round != currentRound_) continue;
            simulateFixture(fixture, static_cast<int>(i));
            simulated.push_back(fixture);
        }
        if (stageIndex_ < static_cast<int>(stages_.size()) && stageComplete(stageIndex_)) {
            completeStage(stageIndex_);
            created = true;
        }
    }
    ++currentRound_;
    return simulated;
}

std::vector<NationalCupFixture> NationalCup::fixturesForRound(int round) const {
    std::vector<NationalCupFixture> result;
    for (const NationalCupFixture& fixture : fixtures_) {
        if (fixture.round == round) result.push_back(fixture);
    }
    return result;
}

std::vector<NationalCupFixture> NationalCup::results() const {
    std::vector<NationalCupFixture> result;
    for (const NationalCupFixture& fixture : fixtures_) {
        if (fixture.played) result.push_back(fixture);
    }
    return result;
}

std::vector<NationalCupStanding> NationalCup::standings() const {
    std::vector<NationalCupStanding> rows = standings_;
    std::sort(rows.begin(), rows.end(), [](const NationalCupStanding& a, const NationalCupStanding& b) {
        if (a.stageReached != b.stageReached) return a.stageReached > b.stageReached;
        if (a.won != b.won) return a.won > b.won;
        const int gdA = a.goalsFor - a.goalsAgainst;
        const int gdB = b.goalsFor - b.goalsAgainst;
        if (gdA != gdB) return gdA > gdB;
        if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
        return a.name < b.name;
    });
    return rows;
}

const NationalCupFixture* NationalCup::finalFixture() const {
    const NationalCupFixture* result = nullptr;
    for (const NationalCupFixture& fixture : fixtures_) {
        if (fixture.stage != NationalCupStage::Final) continue;
        if (!result || fixture.leg > result->leg) result = &fixture;
    }
    return result;
}

long NationalCup::prizeForClub(uint16_t clubId) const {
    if (clubId == 0) return 0;
    if (championId_ != 0 && clubId == championId_) return options_.prizeMoney;
    if (runnerUpId_ != 0 && clubId == runnerUpId_) return options_.prizeMoney / 4;
    return 0;
}

bool NationalCup::userInCup() const {
    if (userClubId_ == 0) return false;
    for (const ClubInfo& entry : clubs_) {
        if (entry.club.clubId == userClubId_) return !userEliminated_;
    }
    return false;
}

const std::vector<NationalCupClub>& NationalCup::clubs() const {
    return clubList_;
}

std::vector<std::string> NationalCup::summary() const {
    std::vector<std::string> lines;
    lines.push_back(options_.name + ": " + std::to_string(clubs_.size()) + " clubes, semente " +
                    std::to_string(seed_));
    if (stages_.empty()) {
        lines.push_back("Copa não iniciada");
        return lines;
    }
    lines.push_back("Fase atual: " + stages_[static_cast<std::size_t>(std::min<int>(stageIndex_, static_cast<int>(stages_.size()) - 1))].label);
    lines.push_back("Rodada atual: " + std::to_string(currentRound_) + " de " +
                    std::to_string(options_.totalRounds));
    for (const StageDef& stage : stages_) {
        lines.push_back("-- " + stage.label + " --");
        bool any = false;
        for (const NationalCupFixture& fixture : fixtures_) {
            if (fixture.stage != stage.stage) continue;
            any = true;
            std::string line = nameOf(fixture.home) + " x " + nameOf(fixture.away);
            if (fixture.leg > 1) line += " (volta)";
            if (fixture.played) {
                line += ": " + std::to_string(fixture.homeGoals) + " x " + std::to_string(fixture.awayGoals);
                if (fixture.homePens >= 0 && fixture.awayPens >= 0) {
                    line += " (pên. " + std::to_string(fixture.homePens) + " x " +
                            std::to_string(fixture.awayPens) + ")";
                }
            } else {
                line += ": rodada " + std::to_string(fixture.round);
            }
            lines.push_back(line);
        }
        if (!any) lines.push_back("(a definir)");
    }
    if (championId_ != 0) {
        lines.push_back("Campeão: " + nameOf(championId_) + " — prêmio " +
                        std::to_string(options_.prizeMoney));
        if (runnerUpId_ != 0) {
            lines.push_back("Vice: " + nameOf(runnerUpId_) + " — prêmio " +
                            std::to_string(options_.prizeMoney / 4));
        }
    } else {
        lines.push_back("Campeão: a definir");
    }
    lines.push_back(std::string("Clube do usuário: ") + (userEliminated_ ? "eliminado" : "ativo") +
                    (userClubId_ != 0 ? (" (" + nameOf(userClubId_) + ")") : ""));
    return lines;
}

std::string NationalCup::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << seed_ << '|' << currentRound_ << '|' << stageIndex_ << '|' << championId_ << '|'
           << runnerUpId_ << '|' << userClubId_ << '|' << (userEliminated_ ? 1 : 0) << '\n';
    output << "OPT|" << escapeField(options_.name) << '|' << options_.teamCount << '|'
           << (options_.twoLegsEarlyStages ? 1 : 0) << '|' << options_.calendarStartRound << '|'
           << options_.totalRounds << '|' << options_.prizeMoney << '\n';
    for (const ClubInfo& entry : clubs_) {
        output << "CLUB|" << entry.club.clubId << '|' << escapeField(entry.club.name) << '|'
               << escapeField(entry.club.stadium) << '|' << escapeField(entry.club.kitColors[0]) << '|'
               << escapeField(entry.club.kitColors[1]) << '|' << escapeField(entry.club.kitColors[2]) << '|'
               << entry.club.nationId << '|' << entry.club.strength << '|' << entry.position << '\n';
    }
    output << "PART|";
    for (std::size_t i = 0; i < participants_.size(); ++i) {
        if (i > 0) output << ',';
        output << participants_[i];
    }
    output << '\n';
    output << "ELIM|";
    for (std::size_t i = 0; i < eliminated_.size(); ++i) {
        if (i > 0) output << ',';
        output << eliminated_[i];
    }
    output << '\n';
    for (const NationalCupFixture& fixture : fixtures_) {
        output << "FIXTURE|" << static_cast<int>(fixture.stage) << '|' << fixture.round << '|'
               << fixture.leg << '|' << fixture.home << '|' << fixture.away << '|' << fixture.homeGoals
               << '|' << fixture.awayGoals << '|' << fixture.homePens << '|' << fixture.awayPens << '|'
               << (fixture.played ? 1 : 0) << '\n';
    }
    for (const NationalCupStanding& row : standings_) {
        output << "STAND|" << row.clubId << '|' << escapeField(row.name) << '|' << row.stageReached << '|'
               << row.played << '|' << row.won << '|' << row.drawn << '|' << row.lost << '|'
               << row.goalsFor << '|' << row.goalsAgainst << '\n';
    }
    return output.str();
}

NationalCup NationalCup::deserialize(const std::string& serialized) {
    NationalCup cup;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return cup;

    bool sawMeta = false;
    bool sawOptions = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 8) return {};
            uint32_t seed = 0;
            int currentRound = 0;
            int stageIndex = 0;
            uint16_t champion = 0;
            uint16_t runnerUp = 0;
            uint16_t userClub = 0;
            bool eliminated = false;
            if (!parseUint32(fields[1], seed) || !parseInt(fields[2], currentRound) ||
                !parseInt(fields[3], stageIndex) || !parseUint16(fields[4], champion) ||
                !parseUint16(fields[5], runnerUp) || !parseUint16(fields[6], userClub) ||
                !parseBool(fields[7], eliminated)) {
                return {};
            }
            cup.seed_ = seed;
            cup.currentRound_ = currentRound;
            cup.stageIndex_ = stageIndex;
            cup.championId_ = champion;
            cup.runnerUpId_ = runnerUp;
            cup.userClubId_ = userClub;
            cup.userEliminated_ = eliminated;
            sawMeta = true;
        } else if (fields[0] == "OPT") {
            if (fields.size() != 7) return {};
            int teamCount = 0;
            bool twoLegs = false;
            int startRound = 0;
            int totalRounds = 0;
            long prize = 0;
            if (!parseInt(fields[2], teamCount) || !parseBool(fields[3], twoLegs) ||
                !parseInt(fields[4], startRound) || !parseInt(fields[5], totalRounds) ||
                !parseLong(fields[6], prize)) {
                return {};
            }
            cup.options_.name = unescapeField(fields[1]);
            cup.options_.teamCount = teamCount;
            cup.options_.twoLegsEarlyStages = twoLegs;
            cup.options_.calendarStartRound = startRound;
            cup.options_.totalRounds = totalRounds;
            cup.options_.prizeMoney = prize;
            sawOptions = true;
        } else if (fields[0] == "CLUB") {
            if (fields.size() != 10) return {};
            ClubInfo info;
            uint16_t nation = 0;
            double strength = 0.0;
            int position = 0;
            if (!parseUint16(fields[1], info.club.clubId) || !parseUint16(fields[7], nation) ||
                !parseInt(fields[9], position)) {
                return {};
            }
            std::istringstream strengthStream(fields[8]);
            strengthStream >> strength;
            if (strengthStream.fail()) return {};
            info.club.name = unescapeField(fields[2]);
            info.club.stadium = unescapeField(fields[3]);
            info.club.kitColors[0] = unescapeField(fields[4]);
            info.club.kitColors[1] = unescapeField(fields[5]);
            info.club.kitColors[2] = unescapeField(fields[6]);
            info.club.nationId = nation;
            info.club.strength = strength;
            info.position = position;
            cup.clubs_.push_back(std::move(info));
        } else if (fields[0] == "PART" || fields[0] == "ELIM") {
            std::vector<uint16_t>& target = fields[0] == "PART" ? cup.participants_ : cup.eliminated_;
            target.clear();
            for (const std::string& token : splitIds(fields.size() > 1 ? fields[1] : std::string())) {
                if (token.empty()) continue;
                uint16_t clubId = 0;
                if (!parseUint16(token, clubId)) return {};
                target.push_back(clubId);
            }
        } else if (fields[0] == "FIXTURE") {
            if (fields.size() != 11) return {};
            NationalCupFixture fixture;
            int stage = 0;
            uint16_t home = 0;
            uint16_t away = 0;
            bool played = false;
            if (!parseInt(fields[1], stage) || !parseInt(fields[2], fixture.round) ||
                !parseInt(fields[3], fixture.leg) || !parseUint16(fields[4], home) ||
                !parseUint16(fields[5], away) || !parseInt(fields[6], fixture.homeGoals) ||
                !parseInt(fields[7], fixture.awayGoals) || !parseInt(fields[8], fixture.homePens) ||
                !parseInt(fields[9], fixture.awayPens) || !parseBool(fields[10], played)) {
                return {};
            }
            fixture.stage = static_cast<NationalCupStage>(stage);
            fixture.home = home;
            fixture.away = away;
            fixture.played = played;
            cup.fixtures_.push_back(fixture);
        } else if (fields[0] == "STAND") {
            if (fields.size() != 10) return {};
            NationalCupStanding row;
            uint16_t clubId = 0;
            if (!parseUint16(fields[1], clubId) || !parseInt(fields[3], row.stageReached) ||
                !parseInt(fields[4], row.played) || !parseInt(fields[5], row.won) ||
                !parseInt(fields[6], row.drawn) || !parseInt(fields[7], row.lost) ||
                !parseInt(fields[8], row.goalsFor) || !parseInt(fields[9], row.goalsAgainst)) {
                return {};
            }
            row.clubId = clubId;
            row.name = unescapeField(fields[2]);
            cup.standings_.push_back(std::move(row));
        } else {
            return {};
        }
    }
    if (!sawMeta || !sawOptions) return {};
    cup.clubList_.clear();
    cup.clubList_.reserve(cup.clubs_.size());
    for (const ClubInfo& entry : cup.clubs_) cup.clubList_.push_back(entry.club);
    cup.buildStages(static_cast<int>(cup.clubs_.size()));
    cup.buildSchedule();
    return cup;
}

} // namespace fcm
