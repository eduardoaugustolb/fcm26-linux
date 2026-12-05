#include "friendlies.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_FRIENDLIES_V1";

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

// Divide um texto escapado por um delimitador, preservando as sequências de
// escape dentro de cada campo.
std::vector<std::string> splitEscaped(const std::string& text, char delimiter) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            current += text[i++];
            current += text[i];
            continue;
        }
        if (text[i] == delimiter) {
            fields.push_back(current);
            current.clear();
            continue;
        }
        current += text[i];
    }
    fields.push_back(current);
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> value) && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    if (!(stream >> parsed) || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    if (!(stream >> parsed) || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseUint64(const std::string& text, uint64_t& value) {
    unsigned long long parsed{};
    std::istringstream stream(text);
    if (!(stream >> parsed) || !stream.eof()) return false;
    value = parsed;
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "1") {
        value = true;
        return true;
    }
    if (text == "0") {
        value = false;
        return true;
    }
    return false;
}

// --- Datas ISO (YYYY-MM-DD) ------------------------------------------------

bool parseIsoDate(const std::string& text, int& year, int& month, int& day) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    if (!parseInt(text.substr(0, 4), year)) return false;
    if (!parseInt(text.substr(5, 2), month)) return false;
    if (!parseInt(text.substr(8, 2), day)) return false;
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    return true;
}

// Dias desde 1970-01-01 (algoritmo civil).
int daysFromCivil(int year, int month, int day) {
    year -= month <= 2 ? 1 : 0;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(year - era * 400);
    const unsigned doy = static_cast<unsigned>((153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int>(doe) - 719468;
}

void civilFromDays(int days, int& year, int& month, int& day) {
    days += 719468;
    const int era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int y = static_cast<int>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const unsigned d = doy - (153 * mp + 2) / 5 + 1;
    const unsigned m = mp + (mp < 10 ? 3 : -9);
    year = y + (m <= 2 ? 1 : 0);
    month = static_cast<int>(m);
    day = static_cast<int>(d);
}

bool dateToDays(const std::string& text, int& days) {
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseIsoDate(text, year, month, day)) return false;
    days = daysFromCivil(year, month, day);
    return true;
}

std::string daysToDate(int days) {
    int year = 0;
    int month = 0;
    int day = 0;
    civilFromDays(days, year, month, day);
    std::ostringstream out;
    out << (year < 1000 ? "0" : "") << year << '-'
        << (month < 10 ? "0" : "") << month << '-'
        << (day < 10 ? "0" : "") << day;
    return out.str();
}

std::string addDays(const std::string& isoDate, int amount) {
    int days = 0;
    if (!dateToDays(isoDate, days)) return isoDate;
    return daysToDate(days + amount);
}

int differenceInDays(const std::string& from, const std::string& to) {
    int fromDays = 0;
    int toDays = 0;
    if (!dateToDays(from, fromDays) || !dateToDays(to, toDays)) return 0;
    return toDays - fromDays;
}

const char* venueName(FriendlyVenue venue) {
    switch (venue) {
    case FriendlyVenue::Home: return "Home";
    case FriendlyVenue::Away: return "Away";
    case FriendlyVenue::Neutral: return "Neutral";
    }
    return "Home";
}

bool venueFromName(const std::string& name, FriendlyVenue& venue) {
    if (name == "Home") {
        venue = FriendlyVenue::Home;
        return true;
    }
    if (name == "Away") {
        venue = FriendlyVenue::Away;
        return true;
    }
    if (name == "Neutral") {
        venue = FriendlyVenue::Neutral;
        return true;
    }
    return false;
}

} // namespace

// --- Rng -------------------------------------------------------------------

uint32_t FriendliesSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int FriendliesSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

double FriendliesSystem::Rng::unit() {
    return static_cast<double>(next()) / 4294967296.0;
}

// --- FriendlyClub ----------------------------------------------------------

double FriendlyClub::overall() const {
    if (players.empty()) return 50.0;
    std::vector<int> ratings;
    ratings.reserve(players.size());
    for (const FriendlyPlayer& player : players) ratings.push_back(player.rating);
    std::sort(ratings.begin(), ratings.end(), std::greater<int>());
    const std::size_t count = std::min<std::size_t>(11, ratings.size());
    double total = 0.0;
    for (std::size_t i = 0; i < count; ++i) total += ratings[i];
    return total / static_cast<double>(count);
}

double FriendlyClub::attack() const {
    return std::clamp(overall() / 100.0, 0.05, 1.0);
}

double FriendlyClub::defence() const {
    return std::clamp(overall() / 100.0, 0.05, 1.0);
}

// --- Inicialização ---------------------------------------------------------

void FriendliesSystem::initialize(const std::vector<FriendlyClub>& clubs,
                                  uint16_t userClubId,
                                  uint32_t seed) {
    clubs_ = clubs;
    userClubId_ = userClubId;
    seed_ = seed;
    fixtures_.clear();
    playerStates_.clear();
    lastImpacts_.clear();
    matchesInSequence_ = 0;
    lastMatchDate_.clear();
    currentDate_.clear();
    camp_ = TrainingCamp{};
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
}

const FriendlyClub* FriendliesSystem::findClub(uint16_t clubId) const {
    for (const FriendlyClub& club : clubs_) {
        if (club.id == clubId) return &club;
    }
    return nullptr;
}

FriendlyClub* FriendliesSystem::findClub(uint16_t clubId) {
    for (FriendlyClub& club : clubs_) {
        if (club.id == clubId) return &club;
    }
    return nullptr;
}

FriendliesSystem::PlayerState& FriendliesSystem::stateFor(uint16_t playerId) {
    return playerStates_[playerId];
}

const FriendliesSystem::PlayerState* FriendliesSystem::findState(uint16_t playerId) const {
    const auto it = playerStates_.find(playerId);
    return it == playerStates_.end() ? nullptr : &it->second;
}

// --- Calendário ------------------------------------------------------------

bool FriendliesSystem::generatePreseasonSchedule(const FriendlyScheduleOptions& options) {
    if (clubs_.size() < 2) return false;
    const FriendlyClub* user = findClub(userClubId_);
    if (!user) return false;

    const int count = std::clamp(options.matchCount, 4, 8);
    int startDays = 0;
    if (!dateToDays(options.startDate, startDays)) return false;

    int endDays = startDays + 7 * (count - 1);
    int parsedEnd = 0;
    if (!options.endDate.empty() && dateToDays(options.endDate, parsedEnd)) {
        endDays = std::max(parsedEnd, startDays + 2 * (count - 1));
    }

    int minStrength = options.strengthRangeMin;
    int maxStrength = options.strengthRangeMax;
    const int userStrength = static_cast<int>(std::lround(user->overall()));
    if (minStrength < 0) minStrength = userStrength - 10;
    if (maxStrength < 0) maxStrength = userStrength + 10;
    if (maxStrength < minStrength) std::swap(minStrength, maxStrength);

    const std::vector<FriendlyOpponent> opponents =
        drawOpponents(count, minStrength, maxStrength, options.sameLeagueOnly);
    if (opponents.empty()) return false;

    const int span = std::max(endDays - startDays, 2 * (count - 1));
    const int step = std::max(2, span / count);

    fixtures_.clear();
    std::string previousDate;
    for (int i = 0; i < count; ++i) {
        const FriendlyOpponent& opponent = opponents[static_cast<std::size_t>(i) % opponents.size()];

        std::string date = daysToDate(startDays + i * step);

        // O bloco de férias (training camp) reserva as datas do intervalo.
        if (camp_.enabled && !camp_.startDate.empty() && !camp_.endDate.empty()) {
            const int campLength = std::max(1, differenceInDays(camp_.startDate, camp_.endDate));
            for (int attempt = 0; attempt < 8; ++attempt) {
                const int fromCamp = differenceInDays(camp_.startDate, date);
                if (fromCamp < 0 || fromCamp > campLength) break;
                date = addDays(date, campLength + 1);
            }
        }

        // Mantém a agenda em ordem cronológica após o desvio do training camp.
        if (!previousDate.empty() && differenceInDays(previousDate, date) < 2) {
            date = addDays(previousDate, 2);
        }
        previousDate = date;

        FriendlyFixture fixture;
        fixture.tournamentName = options.tournamentName.empty() ? "Amistoso de Pré-temporada"
                                                                : options.tournamentName;
        fixture.date = date;
        fixture.played = false;
        fixture.venue = options.alternateVenues
                            ? (i % 2 == 0 ? FriendlyVenue::Away : FriendlyVenue::Home)
                            : FriendlyVenue::Home;

        if (fixture.venue == FriendlyVenue::Home) {
            fixture.homeClubId = userClubId_;
            fixture.awayClubId = opponent.clubId;
            fixture.homeClubName = user->name;
            fixture.awayClubName = opponent.name;
            fixture.homeStadium = user->stadium;
            fixture.awayStadium = opponent.stadium;
        } else {
            fixture.homeClubId = opponent.clubId;
            fixture.awayClubId = userClubId_;
            fixture.homeClubName = opponent.name;
            fixture.awayClubName = user->name;
            fixture.homeStadium = opponent.stadium;
            fixture.awayStadium = user->stadium;
        }
        fixtures_.push_back(std::move(fixture));
    }
    return true;
}

const FriendlyFixture* FriendliesSystem::nextFriendly() const {
    for (const FriendlyFixture& fixture : fixtures_) {
        if (!fixture.played) return &fixture;
    }
    return nullptr;
}

const FriendlyFixture* FriendliesSystem::fixtureAt(std::size_t index) const {
    if (index >= fixtures_.size()) return nullptr;
    return &fixtures_[index];
}

// --- Escolha de adversário -------------------------------------------------

std::vector<FriendlyOpponent> FriendliesSystem::drawOpponents(int count,
                                                              int minStrength,
                                                              int maxStrength,
                                                              bool sameLeagueOnly) const {
    std::vector<FriendlyOpponent> pool;
    if (count <= 0) return pool;

    const FriendlyClub* user = findClub(userClubId_);
    const int userTier = user ? user->leagueTier : 0;

    auto buildPool = [&](bool tierFilter, bool strengthFilter) {
        std::vector<FriendlyOpponent> candidates;
        for (const FriendlyClub& club : clubs_) {
            if (club.id == userClubId_) continue;
            if (club.players.empty()) continue;
            const int strength = static_cast<int>(std::lround(club.overall()));
            if (strengthFilter && (strength < minStrength || strength > maxStrength)) continue;
            if (tierFilter && club.leagueTier != userTier) continue;
            FriendlyOpponent opponent;
            opponent.clubId = club.id;
            opponent.name = club.name;
            opponent.stadium = club.stadium;
            opponent.leagueTier = club.leagueTier;
            opponent.strength = club.overall();
            candidates.push_back(std::move(opponent));
        }
        return candidates;
    };

    pool = buildPool(sameLeagueOnly, true);
    if (pool.empty()) pool = buildPool(sameLeagueOnly, false);
    if (pool.empty()) pool = buildPool(false, true);
    if (pool.empty()) pool = buildPool(false, false);
    if (pool.empty()) return pool;

    // Shuffle determinístico (Fisher-Yates com o RNG próprio).
    for (std::size_t i = pool.size(); i > 1; --i) {
        const std::size_t j = static_cast<std::size_t>(rng_.next() % i);
        std::swap(pool[i - 1], pool[j]);
    }

    std::vector<FriendlyOpponent> chosen;
    for (const FriendlyOpponent& candidate : pool) {
        if (static_cast<int>(chosen.size()) >= count) break;
        chosen.push_back(candidate);
    }
    // Pool menor que o pedido: completa repetindo clubes elegíveis.
    for (std::size_t i = 0; static_cast<int>(chosen.size()) < count && !pool.empty(); ++i) {
        chosen.push_back(pool[i % pool.size()]);
    }
    return chosen;
}

bool FriendliesSystem::addOpponent(uint16_t clubId, const std::string& date, FriendlyVenue venue) {
    const FriendlyClub* opponent = findClub(clubId);
    const FriendlyClub* user = findClub(userClubId_);
    if (!opponent || !user || opponent->id == user->id) return false;
    if (date.empty()) return false;

    FriendlyFixture fixture;
    fixture.tournamentName = "Amistoso";
    fixture.date = date;
    fixture.venue = venue;
    fixture.played = false;
    if (venue == FriendlyVenue::Away) {
        fixture.homeClubId = opponent->id;
        fixture.awayClubId = userClubId_;
        fixture.homeClubName = opponent->name;
        fixture.awayClubName = user->name;
        fixture.homeStadium = opponent->stadium;
        fixture.awayStadium = user->stadium;
    } else {
        fixture.homeClubId = userClubId_;
        fixture.awayClubId = opponent->id;
        fixture.homeClubName = user->name;
        fixture.awayClubName = opponent->name;
        fixture.homeStadium = user->stadium;
        fixture.awayStadium = opponent->stadium;
    }
    fixtures_.push_back(std::move(fixture));
    return true;
}

bool FriendliesSystem::replaceOpponent(std::size_t fixtureIndex, uint16_t clubId) {
    if (fixtureIndex >= fixtures_.size()) return false;
    FriendlyFixture& fixture = fixtures_[fixtureIndex];
    if (fixture.played) return false;
    const FriendlyClub* opponent = findClub(clubId);
    if (!opponent || opponent->id == userClubId_) return false;

    if (fixture.homeClubId == userClubId_) {
        fixture.awayClubId = opponent->id;
        fixture.awayClubName = opponent->name;
        fixture.awayStadium = opponent->stadium;
    } else {
        fixture.homeClubId = opponent->id;
        fixture.homeClubName = opponent->name;
        fixture.homeStadium = opponent->stadium;
    }
    return true;
}

// --- Simulação -------------------------------------------------------------

std::vector<FriendlyImpact> FriendliesSystem::buildImpacts(const FriendlyClub& club,
                                                            int moraleBase,
                                                            int matchMinutes) {
    std::vector<FriendlyImpact> impacts;
    if (club.players.empty()) return impacts;

    std::vector<FriendlyPlayer> ordered = club.players;
    std::sort(ordered.begin(), ordered.end(),
              [](const FriendlyPlayer& a, const FriendlyPlayer& b) { return a.rating > b.rating; });

    const std::size_t starters = std::min<std::size_t>(11, ordered.size());

    for (std::size_t i = 0; i < starters; ++i) {
        FriendlyImpact impact;
        impact.playerId = ordered[i].id;
        impact.playerName = ordered[i].name;
        impact.minutes = std::clamp(matchMinutes - rng_.range(0, 25), 30, matchMinutes);
        impact.fatigueAdded = std::clamp(impact.minutes * 6 / 10 + rng_.range(0, 6), 0, 100);
        impact.moraleDelta = moraleBase + (impact.minutes >= 60 ? 1 : 0);
        impacts.push_back(std::move(impact));
    }

    const std::size_t subs = std::min<std::size_t>(5, ordered.size() - starters);
    for (std::size_t i = 0; i < subs; ++i) {
        FriendlyImpact impact;
        impact.playerId = ordered[starters + i].id;
        impact.playerName = ordered[starters + i].name;
        impact.minutes = rng_.range(5, 25);
        impact.fatigueAdded = std::clamp(impact.minutes * 6 / 10, 0, 100);
        impact.moraleDelta = moraleBase > 0 ? 2 : 0;
        impacts.push_back(std::move(impact));
    }
    return impacts;
}

void FriendliesSystem::applyImpacts(uint16_t clubId, const std::vector<FriendlyImpact>& impacts) {
    if (clubId != userClubId_) return;
    for (const FriendlyImpact& impact : impacts) {
        PlayerState& state = stateFor(impact.playerId);
        state.fatigue = std::clamp(state.fatigue + impact.fatigueAdded, 0, 100);
        state.morale = std::clamp(state.morale + impact.moraleDelta, 1, 100);
    }
}

bool FriendliesSystem::simulateFriendly(std::size_t fixtureIndex) {
    if (fixtureIndex >= fixtures_.size()) return false;
    FriendlyFixture& fixture = fixtures_[fixtureIndex];
    if (fixture.played) return false;

    const FriendlyClub* home = findClub(fixture.homeClubId);
    const FriendlyClub* away = findClub(fixture.awayClubId);
    if (!home || !away || home->id == away->id) return false;

    const double homeAttack = home->attack() * 1.10;
    const double awayAttack = away->attack();
    const double homeDefence = home->defence();
    const double awayDefence = away->defence();

    auto expectedGoals = [](double attack, double defence) {
        return std::clamp(1.25 * (attack / std::max(0.30, defence)), 0.10, 4.20);
    };

    const double homeLambda = expectedGoals(homeAttack, awayDefence);
    const double awayLambda = expectedGoals(awayAttack, homeDefence);

    auto poisson = [&](double lambda) {
        const double limit = std::exp(-lambda);
        double product = 1.0;
        int count = 0;
        while (product > limit) {
            product *= rng_.unit();
            ++count;
            if (count > 12) break;
        }
        return count - 1;
    };

    const int homeGoals = std::max(0, poisson(homeLambda));
    const int awayGoals = std::max(0, poisson(awayLambda));

    const int homePossession = std::clamp(
        static_cast<int>(std::lround(50.0 + (homeAttack - awayAttack) * 45.0)), 30, 70);
    const int awayPossession = 100 - homePossession;

    const bool userIsHome = home->id == userClubId_;
    const bool userWon = userIsHome ? homeGoals > awayGoals : awayGoals > homeGoals;
    const bool userDrew = homeGoals == awayGoals;

    const int matchMinutes = 90;
    const int homeMorale = homeGoals > awayGoals ? 3 : (homeGoals == awayGoals ? 0 : -2);
    const int awayMorale = awayGoals > homeGoals ? 3 : (homeGoals == awayGoals ? 0 : -2);

    const std::vector<FriendlyImpact> homeImpacts = buildImpacts(*home, homeMorale, matchMinutes);
    const std::vector<FriendlyImpact> awayImpacts = buildImpacts(*away, awayMorale, matchMinutes);

    applyImpacts(home->id, homeImpacts);
    applyImpacts(away->id, awayImpacts);

    fixture.played = true;
    fixture.result.homeGoals = homeGoals;
    fixture.result.awayGoals = awayGoals;
    fixture.result.homePossession = homePossession;
    fixture.result.awayPossession = awayPossession;
    fixture.result.homeImpacts = homeImpacts;
    fixture.result.awayImpacts = awayImpacts;

    std::ostringstream summary;
    if (userDrew) {
        summary << "Empatou " << homeGoals << "x" << awayGoals;
    } else if (userWon) {
        summary << "Venceu " << (userIsHome ? homeGoals : awayGoals) << "x"
                << (userIsHome ? awayGoals : homeGoals);
    } else {
        summary << "Perdeu " << (userIsHome ? homeGoals : awayGoals) << "x"
                << (userIsHome ? awayGoals : homeGoals);
    }
    fixture.result.summary = summary.str();

    lastImpacts_.clear();
    const std::vector<FriendlyImpact>& userImpacts = userIsHome ? homeImpacts : awayImpacts;
    lastImpacts_ = userImpacts;

    ++matchesInSequence_;
    lastMatchDate_ = fixture.date;
    currentDate_ = fixture.date;
    return true;
}

bool FriendliesSystem::simulateNextFriendly() {
    for (std::size_t i = 0; i < fixtures_.size(); ++i) {
        if (!fixtures_[i].played) return simulateFriendly(i);
    }
    return false;
}

// --- Impacto / sequência ----------------------------------------------------

int FriendliesSystem::playerFatigue(uint16_t playerId) const {
    const PlayerState* state = findState(playerId);
    return state ? state->fatigue : 0;
}

int FriendliesSystem::playerMorale(uint16_t playerId) const {
    const PlayerState* state = findState(playerId);
    return state ? state->morale : 70;
}

int FriendliesSystem::daysSinceLastMatch() const {
    if (lastMatchDate_.empty() || currentDate_.empty()) return 0;
    return std::max(0, differenceInDays(lastMatchDate_, currentDate_));
}

int FriendliesSystem::advanceDays(int days) {
    if (currentDate_.empty()) currentDate_ = "2026-07-01";
    if (days <= 0) return 0;
    currentDate_ = addDays(currentDate_, days);
    return days;
}

int FriendliesSystem::recoveryDays() const {
    if (lastImpacts_.empty()) return 3;
    int totalFatigue = 0;
    for (const FriendlyImpact& impact : lastImpacts_) totalFatigue += impact.fatigueAdded;
    const int average = totalFatigue / static_cast<int>(lastImpacts_.size());
    return std::clamp(2 + average / 12, 2, 10);
}

// --- Training camp ---------------------------------------------------------

bool FriendliesSystem::activateTrainingCamp() {
    if (!camp_.enabled || camp_.activated) return false;
    const FriendlyClub* user = findClub(userClubId_);
    if (!user) return false;
    for (const FriendlyPlayer& player : user->players) {
        PlayerState& state = stateFor(player.id);
        state.fatigue = std::clamp(state.fatigue - std::max(0, camp_.fatigueReduction), 0, 100);
        state.morale = std::clamp(state.morale + camp_.moraleBoost, 1, 100);
    }
    camp_.activated = true;
    return true;
}

// --- Summary ----------------------------------------------------------------

std::vector<std::string> FriendliesSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Amistosos / pré-temporada");
    lines.push_back("Torneio: " + (fixtures_.empty() ? std::string("(sem calendário)")
                                                       : fixtures_.front().tournamentName));
    lines.push_back("Partidas agendadas: " + std::to_string(fixtures_.size()));

    int played = 0;
    int wins = 0;
    int draws = 0;
    int losses = 0;
    int goalsFor = 0;
    int goalsAgainst = 0;
    for (const FriendlyFixture& fixture : fixtures_) {
        if (!fixture.played) continue;
        ++played;
        const bool userIsHome = fixture.homeClubId == userClubId_;
        const int scored = userIsHome ? fixture.result.homeGoals : fixture.result.awayGoals;
        const int conceded = userIsHome ? fixture.result.awayGoals : fixture.result.homeGoals;
        goalsFor += scored;
        goalsAgainst += conceded;
        if (scored > conceded) ++wins;
        else if (scored == conceded) ++draws;
        else ++losses;
    }

    lines.push_back("Agenda e resultados:");
    for (const FriendlyFixture& fixture : fixtures_) {
        std::string line = fixture.date + " | " + fixture.homeClubName + " x " + fixture.awayClubName;
        line += " | " + std::string(venueName(fixture.venue));
        if (fixture.played) {
            line += " | " + std::to_string(fixture.result.homeGoals) + "x" +
                    std::to_string(fixture.result.awayGoals) + " | " + fixture.result.summary;
        } else {
            line += " | a jogar";
        }
        lines.push_back(std::move(line));
    }

    lines.push_back("Amistosos disputados: " + std::to_string(played) + ", vitórias: " +
                    std::to_string(wins) + ", empates: " + std::to_string(draws) +
                    ", derrotas: " + std::to_string(losses));
    lines.push_back("Gols marcados: " + std::to_string(goalsFor) + ", gols sofridos: " +
                    std::to_string(goalsAgainst));
    lines.push_back("Sequência de jogos: " + std::to_string(matchesInSequence_) +
                    ", dias de recuperação sugeridos: " + std::to_string(recoveryDays()));
    lines.push_back(camp_.enabled ? (camp_.activated ? "Pouso de treinamento: ativado"
                                                     : "Pouso de treinamento: disponível")
                                  : "Pouso de treinamento: desativado");
    return lines;
}

// --- Serialização ------------------------------------------------------------

std::string FriendliesSystem::serialize() const {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "META|" << rng_.state << '|' << seed_ << '|' << userClubId_ << '|' << matchesInSequence_
        << '|' << escapeField(lastMatchDate_) << '|' << escapeField(currentDate_) << '\n';
    for (const FriendlyClub& club : clubs_) {
        out << "CLUB|" << club.id << '|' << escapeField(club.name) << '|' << escapeField(club.stadium)
            << '|' << club.leagueTier << '\n';
        for (const FriendlyPlayer& player : club.players) {
            out << "PLAYER|" << club.id << '|' << player.id << '|' << escapeField(player.name) << '|'
                << player.rating << '|' << player.form << '\n';
        }
    }
    for (std::size_t index = 0; index < fixtures_.size(); ++index) {
        const FriendlyFixture& fixture = fixtures_[index];
        out << "FIXTURE|" << escapeField(fixture.tournamentName) << '|' << escapeField(fixture.date)
            << '|' << fixture.homeClubId << '|' << fixture.awayClubId << '|'
            << escapeField(fixture.homeClubName) << '|' << escapeField(fixture.awayClubName) << '|'
            << escapeField(fixture.homeStadium) << '|' << escapeField(fixture.awayStadium) << '|'
            << venueName(fixture.venue) << '|' << (fixture.played ? 1 : 0) << '|'
            << fixture.result.homeGoals << '|' << fixture.result.awayGoals << '|'
            << fixture.result.homePossession << '|' << fixture.result.awayPossession << '|'
            << escapeField(fixture.result.summary) << '\n';

        for (const FriendlyImpact& impact : fixture.result.homeImpacts) {
            out << "IMPACT|" << index << "|0|" << impact.playerId << '|' << impact.minutes << '|'
                << impact.fatigueAdded << '|' << impact.moraleDelta << '|'
                << escapeField(impact.playerName) << '\n';
        }
        for (const FriendlyImpact& impact : fixture.result.awayImpacts) {
            out << "IMPACT|" << index << "|1|" << impact.playerId << '|' << impact.minutes << '|'
                << impact.fatigueAdded << '|' << impact.moraleDelta << '|'
                << escapeField(impact.playerName) << '\n';
        }
    }
    for (const auto& entry : playerStates_) {
        out << "STATE|" << entry.first << '|' << entry.second.fatigue << '|' << entry.second.morale
            << '\n';
    }
    out << "CAMP|" << (camp_.enabled ? 1 : 0) << '|' << (camp_.activated ? 1 : 0) << '|'
        << escapeField(camp_.name) << '|' << escapeField(camp_.startDate) << '|'
        << escapeField(camp_.endDate) << '|' << camp_.fatigueReduction << '|' << camp_.moraleBoost
        << '\n';
    return out.str();
}

FriendliesSystem FriendliesSystem::deserialize(const std::string& serialized) {
    FriendliesSystem system;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return system;

    bool sawMeta = false;
    std::map<uint16_t, std::size_t> clubIndex;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitEscaped(line, '|');
        if (fields.empty()) continue;
        const std::string& tag = fields[0];

        if (tag == "META") {
            if (fields.size() != 7) return FriendliesSystem{};
            uint64_t state = 0;
            uint32_t seed = 0;
            uint16_t userClub = 0;
            int sequence = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseUint16(fields[3], userClub) || !parseInt(fields[4], sequence)) {
                return FriendliesSystem{};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.userClubId_ = userClub;
            system.matchesInSequence_ = sequence;
            system.lastMatchDate_ = unescapeField(fields[5]);
            system.currentDate_ = unescapeField(fields[6]);
            sawMeta = true;
        } else if (tag == "CLUB") {
            if (fields.size() != 5) return FriendliesSystem{};
            FriendlyClub club;
            int tier = 1;
            if (!parseUint16(fields[1], club.id) || !parseInt(fields[4], tier)) {
                return FriendliesSystem{};
            }
            club.name = unescapeField(fields[2]);
            club.stadium = unescapeField(fields[3]);
            club.leagueTier = tier;
            clubIndex[club.id] = system.clubs_.size();
            system.clubs_.push_back(std::move(club));
        } else if (tag == "PLAYER") {
            if (fields.size() != 6) return FriendliesSystem{};
            uint16_t clubId = 0;
            FriendlyPlayer player;
            if (!parseUint16(fields[1], clubId) || !parseUint16(fields[2], player.id) ||
                !parseInt(fields[4], player.rating) || !parseInt(fields[5], player.form)) {
                return FriendliesSystem{};
            }
            player.name = unescapeField(fields[3]);
            const auto it = clubIndex.find(clubId);
            if (it == clubIndex.end()) return FriendliesSystem{};
            system.clubs_[it->second].players.push_back(std::move(player));
        } else if (tag == "FIXTURE") {
            if (fields.size() != 16) return FriendliesSystem{};
            FriendlyFixture fixture;
            if (!parseUint16(fields[3], fixture.homeClubId) ||
                !parseUint16(fields[4], fixture.awayClubId) ||
                !parseBool(fields[10], fixture.played) ||
                !parseInt(fields[11], fixture.result.homeGoals) ||
                !parseInt(fields[12], fixture.result.awayGoals) ||
                !parseInt(fields[13], fixture.result.homePossession) ||
                !parseInt(fields[14], fixture.result.awayPossession)) {
                return FriendliesSystem{};
            }
            fixture.tournamentName = unescapeField(fields[1]);
            fixture.date = unescapeField(fields[2]);
            fixture.homeClubName = unescapeField(fields[5]);
            fixture.awayClubName = unescapeField(fields[6]);
            fixture.homeStadium = unescapeField(fields[7]);
            fixture.awayStadium = unescapeField(fields[8]);
            if (!venueFromName(fields[9], fixture.venue)) return FriendliesSystem{};
            fixture.result.summary = unescapeField(fields[15]);
            system.fixtures_.push_back(std::move(fixture));
        } else if (tag == "IMPACT") {
            if (fields.size() != 8) return FriendliesSystem{};
            int fixtureIndex = 0;
            int side = 0;
            FriendlyImpact impact;
            if (!parseInt(fields[1], fixtureIndex) || !parseInt(fields[2], side) ||
                !parseUint16(fields[3], impact.playerId) || !parseInt(fields[4], impact.minutes) ||
                !parseInt(fields[5], impact.fatigueAdded) || !parseInt(fields[6], impact.moraleDelta)) {
                return FriendliesSystem{};
            }
            if (fixtureIndex < 0 || static_cast<std::size_t>(fixtureIndex) >= system.fixtures_.size()) {
                return FriendliesSystem{};
            }
            impact.playerName = unescapeField(fields[7]);
            if (side == 0) {
                system.fixtures_[static_cast<std::size_t>(fixtureIndex)].result.homeImpacts.push_back(
                    std::move(impact));
            } else {
                system.fixtures_[static_cast<std::size_t>(fixtureIndex)].result.awayImpacts.push_back(
                    std::move(impact));
            }
        } else if (tag == "STATE") {
            if (fields.size() != 4) return FriendliesSystem{};
            uint16_t playerId = 0;
            int fatigue = 0;
            int morale = 70;
            if (!parseUint16(fields[1], playerId) || !parseInt(fields[2], fatigue) ||
                !parseInt(fields[3], morale)) {
                return FriendliesSystem{};
            }
            system.playerStates_[playerId] = PlayerState{fatigue, morale};
        } else if (tag == "CAMP") {
            if (fields.size() != 8) return FriendliesSystem{};
            int fatigueReduction = 0;
            int moraleBoost = 0;
            if (!parseBool(fields[1], system.camp_.enabled) ||
                !parseBool(fields[2], system.camp_.activated) ||
                !parseInt(fields[6], fatigueReduction) || !parseInt(fields[7], moraleBoost)) {
                return FriendliesSystem{};
            }
            system.camp_.name = unescapeField(fields[3]);
            system.camp_.startDate = unescapeField(fields[4]);
            system.camp_.endDate = unescapeField(fields[5]);
            system.camp_.fatigueReduction = fatigueReduction;
            system.camp_.moraleBoost = moraleBoost;
        } else {
            return FriendliesSystem{};
        }
    }
    if (!sawMeta) return FriendliesSystem{};
    return system;
}

} // namespace fcm
