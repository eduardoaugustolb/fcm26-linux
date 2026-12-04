#include "season.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace fcm {
namespace season {

namespace {

uint64_t splitmix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

class Rng {
public:
    explicit Rng(uint64_t seed) : state_(splitmix64(seed + 0x243f6a8885a308d3ULL)) {}

    uint64_t next() {
        state_ += 0x9e3779b97f4a7c15ULL;
        uint64_t z = state_;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    int range(int low, int high) {
        if (high <= low) return low;
        return low + static_cast<int>(next() % static_cast<uint64_t>(high - low + 1));
    }

    bool coin() { return (next() & 1ULL) != 0ULL; }

private:
    uint64_t state_;
};

void shuffleDeterministic(std::vector<int>& values, Rng& rng) {
    for (std::size_t i = values.size(); i > 1; --i) {
        std::size_t j = static_cast<std::size_t>(rng.next() % i);
        std::swap(values[i - 1], values[j]);
    }
}

// Sorteio determinístico e estável para desempates de classificação (semente fixa).
uint64_t drawValue(int team) {
    return splitmix64(static_cast<uint64_t>(team) * 0x9e3779b97f4a7c15ULL +
                      0x632be59bd9b4e019ULL);
}

// Sorteio determinístico com semente explícita.
uint64_t seededDrawValue(uint64_t seed, int team) {
    uint64_t x = seed ^ (static_cast<uint64_t>(team) * 0x9e3779b97f4a7c15ULL +
                         0x632be59bd9b4e019ULL);
    return splitmix64(x);
}

int nextPowerOfTwo(int value) {
    int result = 1;
    while (result < value) result <<= 1;
    return result;
}

struct BracketPlan {
    std::vector<std::vector<Fixture>> rounds;
    std::vector<int> qualified;
};

// Simula uma partida de mata-mate. Empate é resolvido por sorteio determinístico.
Fixture playKnockoutMatch(int round, int home, int away, Rng& rng) {
    Fixture fixture;
    fixture.round = round;
    fixture.home = home;
    fixture.away = away;
    fixture.played = true;
    fixture.homeGoals = rng.range(0, 4);
    fixture.awayGoals = rng.range(0, 4);
    if (fixture.homeGoals == fixture.awayGoals) {
        fixture.tieBreakWinner = rng.coin() ? home : away;
    } else {
        fixture.tieBreakWinner = fixture.homeGoals > fixture.awayGoals ? home : away;
    }
    return fixture;
}

BracketPlan buildKnockoutPlan(const std::vector<TeamInfo>& teams, int seed) {
    BracketPlan plan;
    const int count = static_cast<int>(teams.size());
    if (count == 0) return plan;
    if (count == 1) {
        plan.qualified.push_back(teams.front().id);
        return plan;
    }

    const int slots = nextPowerOfTwo(count);
    const int pairCount = slots / 2;
    const int byes = slots - count; // pares com apenas 1 time (folga)

    std::vector<int> ids;
    ids.reserve(count);
    for (const auto& team : teams) ids.push_back(team.id);
    Rng shuffleRng(static_cast<uint64_t>(seed));
    shuffleDeterministic(ids, shuffleRng);

    // Distribui as folgas por pares distintos, espalhadas pelo chaveamento.
    std::vector<bool> byePair(pairCount, false);
    for (int b = 0; b < byes; ++b) {
        const int pair = (byes == 1) ? 0 : static_cast<int>((static_cast<long long>(b) * pairCount) / byes);
        byePair[pair] = true;
    }

    std::vector<int> board(slots, -1);
    std::size_t nextTeam = 0;
    for (int pair = 0; pair < pairCount; ++pair) {
        if (byePair[pair]) {
            board[2 * pair] = ids[nextTeam++];
        } else {
            board[2 * pair] = ids[nextTeam++];
            board[2 * pair + 1] = ids[nextTeam++];
        }
    }

    Rng matchRng(static_cast<uint64_t>(seed) * 0x100000001b3ULL + 0x9e3779b9ULL);

    int roundIndex = 0;
    while (board.size() > 1) {
        std::vector<Fixture> roundFixtures;
        std::vector<int> next;
        next.reserve(board.size() / 2);

        for (std::size_t i = 0; i + 1 < board.size(); i += 2) {
            const int a = board[i];
            const int b = board[i + 1];
            if (a >= 0 && b >= 0) {
                roundFixtures.push_back(playKnockoutMatch(roundIndex, a, b, matchRng));
            } else if (a >= 0 || b >= 0) {
                next.push_back(a >= 0 ? a : b); // folga: avança sem jogar
            }
        }

        if (roundFixtures.empty()) break;
        for (const auto& fixture : roundFixtures) next.push_back(fixture.tieBreakWinner);
        plan.rounds.push_back(std::move(roundFixtures));

        board = std::move(next);
        ++roundIndex;
    }

    if (!board.empty()) plan.qualified.push_back(board.front());
    return plan;
}

// --- Calendário: aritmética de datas (civil <-> dias) sem dependências ----------------------

// Algoritmo de Howard Hinnant (dias desde 1970-01-01) para datas civis.
long long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<long long>(era) * 146097 + static_cast<long long>(doe) - 719468;
}

void civilFromDays(long long z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long yy = static_cast<long long>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y = static_cast<int>(yy + (m <= 2));
}

bool parseIsoDate(const std::string& text, int& y, unsigned& m, unsigned& d) {
    if (text.size() < 10) return false;
    if (text[4] != '-' || text[7] != '-') return false;
    auto digits = [&](size_t pos, size_t count, int& out) {
        out = 0;
        for (size_t i = 0; i < count; ++i) {
            const char c = text[pos + i];
            if (!std::isdigit(static_cast<unsigned char>(c))) return false;
            out = out * 10 + (c - '0');
        }
        return true;
    };
    int mm = 0;
    int dd = 0;
    if (!digits(0, 4, y) || !digits(5, 2, mm) || !digits(8, 2, dd)) return false;
    if (mm < 1 || mm > 12 || dd < 1 || dd > 31) return false;
    m = static_cast<unsigned>(mm);
    d = static_cast<unsigned>(dd);
    return true;
}

std::string formatIsoDate(int y, unsigned m, unsigned d) {
    std::ostringstream out;
    out << std::setfill('0') << std::setw(4) << y << '-' << std::setw(2) << m << '-' << std::setw(2) << d;
    return out.str();
}

} // namespace

std::vector<Fixture> generateRoundRobin(const std::vector<TeamInfo>& teams) {
    std::vector<Fixture> fixtures;
    const int count = static_cast<int>(teams.size());
    if (count < 2) return fixtures;

    const bool odd = (count % 2) != 0;
    const int slots = odd ? count + 1 : count;
    const int ghost = count; // posição do "bye" quando o número de times é ímpar

    std::vector<int> order(slots);
    std::iota(order.begin(), order.end(), 0);

    // Os ids reais substituem os índices internos do círculo.
    std::vector<int> teamIds(slots, -1);
    for (int i = 0; i < count; ++i) teamIds[i] = teams[i].id;

    const int halfRounds = slots - 1;
    std::vector<std::vector<std::pair<int, int>>> firstHalf(halfRounds);

    for (int r = 0; r < halfRounds; ++r) {
        for (int i = 0; i < slots / 2; ++i) {
            const int a = order[i];
            const int b = order[slots - 1 - i];
            if (a == ghost || b == ghost) continue; // bye
            // Mando de campo alternado entre rodadas e dentro de cada rodada.
            const bool flip = ((r + i) % 2) != 0;
            firstHalf[r].emplace_back(teamIds[flip ? b : a], teamIds[flip ? a : b]);
        }
        if (slots > 2) {
            std::rotate(order.begin() + 1, order.begin() + 2, order.end());
        }
    }

    fixtures.reserve(static_cast<std::size_t>(halfRounds) * slots);
    for (int r = 0; r < halfRounds; ++r) {
        for (const auto& [home, away] : firstHalf[r]) {
            fixtures.push_back({r, home, away, false, -1, -1, -1});
        }
    }
    // Segunda volta: mesmos confrontos com mando de campo invertido.
    for (int r = 0; r < halfRounds; ++r) {
        for (const auto& [home, away] : firstHalf[r]) {
            fixtures.push_back({halfRounds + r, away, home, false, -1, -1, -1});
        }
    }
    return fixtures;
}

LeagueTable::LeagueTable(const std::vector<TeamInfo>& teams) {
    rows_.reserve(teams.size());
    for (const auto& team : teams) {
        TableRow row;
        row.team = team.id;
        rows_.push_back(row);
    }
}

void LeagueTable::apply(const Fixture& fixture) {
    if (!fixture.played || fixture.homeGoals < 0 || fixture.awayGoals < 0) return;
    if (fixture.home == fixture.away) return;

    TableRow* home = nullptr;
    TableRow* away = nullptr;
    for (auto& row : rows_) {
        if (row.team == fixture.home) home = &row;
        if (row.team == fixture.away) away = &row;
    }
    if (!home || !away) return;

    home->played++;
    away->played++;
    home->goalsFor += fixture.homeGoals;
    home->goalsAgainst += fixture.awayGoals;
    away->goalsFor += fixture.awayGoals;
    away->goalsAgainst += fixture.homeGoals;

    if (fixture.homeGoals > fixture.awayGoals) {
        home->won++;
        away->lost++;
        home->points += 3;
    } else if (fixture.homeGoals < fixture.awayGoals) {
        away->won++;
        home->lost++;
        away->points += 3;
    } else {
        home->drawn++;
        away->drawn++;
        home->points++;
        away->points++;
    }

    home->goalDifference = home->goalsFor - home->goalsAgainst;
    away->goalDifference = away->goalsFor - away->goalsAgainst;
}

namespace {

// Ordena a cópia das linhas conforme os critérios da liga.
std::vector<TableRow> sortRows(const std::vector<TableRow>& rows,
                                bool useSeed,
                                uint64_t seed) {
    std::vector<TableRow> sorted = rows;
    std::sort(sorted.begin(), sorted.end(), [useSeed, seed](const TableRow& a, const TableRow& b) {
        if (a.points != b.points) return a.points > b.points;
        const int gdA = a.goalsFor - a.goalsAgainst;
        const int gdB = b.goalsFor - b.goalsAgainst;
        if (gdA != gdB) return gdA > gdB;
        if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
        const uint64_t drawA = useSeed ? seededDrawValue(seed, a.team) : drawValue(a.team);
        const uint64_t drawB = useSeed ? seededDrawValue(seed, b.team) : drawValue(b.team);
        if (drawA != drawB) return drawA < drawB;
        return a.team < b.team;
    });
    return sorted;
}

} // namespace

std::vector<TableRow> LeagueTable::standings() const {
    if (hasTieBreakSeed_) return sortRows(rows_, true, tieBreakSeed_);
    return sortRows(rows_, false, 0);
}

std::vector<TableRow> LeagueTable::sortedRows(uint64_t seed) const {
    return sortRows(rows_, true, seed);
}

void LeagueTable::setTieBreakSeed(uint64_t seed) {
    tieBreakSeed_ = seed;
    hasTieBreakSeed_ = true;
}

// --- Serializer ------------------------------------------------------------------------------

namespace {

std::string rowName(const TableRow& row, const TeamNameLookup& nameOf) {
    if (nameOf) {
        const std::string name = nameOf(row.team);
        if (!name.empty()) return name;
    }
    return "#" + std::to_string(row.team);
}

std::string serializeRowsImpl(const std::vector<TableRow>& rows,
                              const TeamNameLookup& nameOf,
                              const TableSerializerOptions& options) {
    std::vector<std::string> names;
    names.reserve(rows.size());
    std::size_t nameWidth = 5; // "Clube"
    for (const auto& row : rows) {
        names.push_back(rowName(row, nameOf));
        nameWidth = std::max(nameWidth, names.back().size());
    }

    const int posWidth = std::max(3, options.positionColumnWidth);
    auto line = [&](const std::string& pos, const std::string& name, const std::string& j,
                    const std::string& v, const std::string& e, const std::string& d,
                    const std::string& gp, const std::string& gc, const std::string& sg,
                    const std::string& pts) {
        std::ostringstream out;
        out << std::left << std::setw(posWidth) << pos << "  " << std::left << std::setw(static_cast<int>(nameWidth))
            << name << "  " << std::right << std::setw(3) << j << " " << std::setw(3) << v << " " << std::setw(3)
            << e << " " << std::setw(3) << d << " " << std::setw(4) << gp << " " << std::setw(4) << gc << " "
            << std::setw(4) << sg << " " << std::setw(4) << pts;
        return out.str();
    };

    std::ostringstream out;
    if (options.showTitle && !options.title.empty()) {
        out << options.title << "\n";
    }
    if (options.showHeader) {
        out << line("Pos", "Clube", "J", "V", "E", "D", "GP", "GC", "SG", "Pts") << "\n";
    }
    int position = 1;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const TableRow& row = rows[i];
        out << line(std::to_string(position++), names[i], std::to_string(row.played),
                    std::to_string(row.won), std::to_string(row.drawn), std::to_string(row.lost),
                    std::to_string(row.goalsFor), std::to_string(row.goalsAgainst),
                    std::to_string(row.goalsFor - row.goalsAgainst), std::to_string(row.points))
            << "\n";
    }
    return out.str();
}

} // namespace

std::string serializeTable(const std::vector<TableRow>& rows,
                           const TeamNameLookup& nameOf,
                           const TableSerializerOptions& options) {
    return serializeRowsImpl(rows, nameOf, options);
}

std::string serializeTable(const std::vector<TableRow>& rows,
                           const TableSerializerOptions& options) {
    return serializeRowsImpl(rows, TeamNameLookup{}, options);
}

std::string serializeTable(const LeagueTable& table,
                           const TeamNameLookup& nameOf,
                           const TableSerializerOptions& options) {
    return serializeRowsImpl(table.standings(), nameOf, options);
}

std::string serializeTable(const LeagueTable& table, const TableSerializerOptions& options) {
    return serializeRowsImpl(table.standings(), TeamNameLookup{}, options);
}

// --- Calendário -------------------------------------------------------------------------------

std::string seasonPhaseLabel(SeasonPhase phase) {
    switch (phase) {
    case SeasonPhase::FirstHalf:
        return "Turno A";
    case SeasonPhase::SecondHalf:
        return "Turno B";
    }
    return "Temporada";
}

std::string addDaysToDate(const std::string& isoDate, int days) {
    int y = 0;
    unsigned m = 0;
    unsigned d = 0;
    if (!parseIsoDate(isoDate, y, m, d)) return isoDate;
    const long long base = daysFromCivil(y, m, d);
    int ny = 0;
    unsigned nm = 0;
    unsigned nd = 0;
    civilFromDays(base + days, ny, nm, nd);
    return formatIsoDate(ny, nm, nd);
}

int totalRounds(const std::vector<Fixture>& fixtures) {
    if (fixtures.empty()) return 0;
    int maxRound = 0;
    for (const auto& fixture : fixtures) maxRound = std::max(maxRound, fixture.round);
    return maxRound + 1;
}

std::vector<Fixture> fixturesForRound(const std::vector<Fixture>& fixtures, int roundIndex) {
    std::vector<Fixture> result;
    for (const auto& fixture : fixtures) {
        if (fixture.round == roundIndex) result.push_back(fixture);
    }
    return result;
}

std::vector<SeasonRound> buildSeasonCalendar(const std::vector<TeamInfo>& teams,
                                              const SeasonCalendarOptions& options) {
    std::vector<SeasonRound> calendar;
    const std::vector<Fixture> fixtures = generateRoundRobin(teams);
    const int rounds = totalRounds(fixtures);
    if (rounds == 0) return calendar;

    // Turno A: metade das rodadas (em liga com n times: n-1 rodadas por turno).
    const int halfRounds = (rounds + 1) / 2;

    calendar.reserve(static_cast<std::size_t>(rounds));
    for (int r = 0; r < rounds; ++r) {
        SeasonRound round;
        round.round = r + 1;
        round.roundIndex = r;
        round.label = "Rodada " + std::to_string(r + 1);
        round.phase = r < halfRounds ? SeasonPhase::FirstHalf : SeasonPhase::SecondHalf;
        round.returnLeg = r >= halfRounds;
        const int offset = r * options.daysBetweenRounds +
                           (round.phase == SeasonPhase::SecondHalf ? options.midSeasonBreakDays : 0);
        round.date = addDaysToDate(options.startDate, offset);
        round.fixtures = fixturesForRound(fixtures, r);
        calendar.push_back(std::move(round));
    }
    return calendar;
}

std::vector<BracketRound> generateKnockout(const std::vector<TeamInfo>& teams, int seed) {
    std::vector<BracketRound> result;
    const BracketPlan plan = buildKnockoutPlan(teams, seed);
    result.reserve(plan.rounds.size());
    for (const auto& round : plan.rounds) {
        BracketRound bracketRound;
        bracketRound.ties.reserve(round.size());
        for (const auto& fixture : round) {
            bracketRound.ties.emplace_back(fixture.home, fixture.away);
        }
        result.push_back(std::move(bracketRound));
    }
    return result;
}

Cup generateCup(const std::string& name, const std::vector<TeamInfo>& participants, int seed) {
    Cup cup;
    cup.name = name;
    cup.teams = participants;

    const BracketPlan plan = buildKnockoutPlan(participants, seed);
    for (const auto& round : plan.rounds) {
        for (const auto& fixture : round) cup.rounds.push_back(fixture);
    }
    cup.qualified = plan.qualified;
    return cup;
}

} // namespace season

} // namespace fcm
