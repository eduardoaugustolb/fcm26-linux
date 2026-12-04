#include "cups.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

namespace fcm {

namespace {


// ---------------------------------------------------------------------------
// RNG determinístico (independente da implementação de std::shuffle)
// ---------------------------------------------------------------------------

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

    double unit() {
        return static_cast<double>(next() >> 11) / static_cast<double>(1ULL << 53);
    }

    template <typename T>
    void shuffle(std::vector<T>& values) {
        for (std::size_t i = values.size(); i > 1; --i) {
            const std::size_t j = static_cast<std::size_t>(next() % i);
            std::swap(values[i - 1], values[j]);
        }
    }

private:
    uint64_t state_;
};

// ---------------------------------------------------------------------------
// Comparadores / seleção
// ---------------------------------------------------------------------------

int effectiveSeed(const CupTeam& team) {
    if (team.seed > 0) return team.seed;
    return std::numeric_limits<int>::max();
}

bool byStrengthThenSeed(const CupTeam& a, const CupTeam& b) {
    if (a.strength != b.strength) return a.strength > b.strength;
    int sa = effectiveSeed(a);
    int sb = effectiveSeed(b);
    if (sa != sb) return sa < sb;
    return a.clubId < b.clubId;
}

bool bySeedThenStrength(const CupTeam& a, const CupTeam& b) {
    int sa = effectiveSeed(a);
    int sb = effectiveSeed(b);
    if (sa != sb) return sa < sb;
    if (a.strength != b.strength) return a.strength > b.strength;
    return a.clubId < b.clubId;
}

std::vector<CupTeam> uniqueTeams(const std::vector<CupTeam>& allTeams) {
    std::vector<CupTeam> teams;
    teams.reserve(allTeams.size());
    for (const auto& team : allTeams) {
        if (team.clubId == 0) continue;
        bool duplicate = false;
        for (const auto& kept : teams) {
            if (kept.clubId == team.clubId) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) teams.push_back(team);
    }
    return teams;
}

// Selects at most count teams. Teams below the threshold are used only to
// fill the places left when the eligible pool is too small.
std::vector<CupTeam> selectTeams(const std::vector<CupTeam>& pool,
                                 double threshold,
                                 int count,
                                 bool seedFirst) {
    std::vector<CupTeam> eligible;
    std::vector<CupTeam> fallback;
    for (const auto& team : pool) {
        if (team.strength >= threshold) {
            eligible.push_back(team);
        } else {
            fallback.push_back(team);
        }
    }

    std::stable_sort(eligible.begin(), eligible.end(),
                     seedFirst ? bySeedThenStrength : byStrengthThenSeed);
    std::stable_sort(fallback.begin(), fallback.end(), byStrengthThenSeed);

    std::vector<CupTeam> selected;
    selected.reserve(static_cast<size_t>(count));
    for (const auto& team : eligible) {
        if (static_cast<int>(selected.size()) == count) break;
        selected.push_back(team);
    }
    for (const auto& team : fallback) {
        if (static_cast<int>(selected.size()) == count) break;
        selected.push_back(team);
    }
    return selected;
}

// Times whose final league position falls inside [bandFirst, bandLast].
std::vector<CupTeam> teamsInBand(const std::vector<CupTeam>& pool,
                                 const LeaguePositionProvider& provider,
                                 int bandFirst,
                                 int bandLast) {
    std::vector<std::pair<int, CupTeam>> ranked;
    for (const auto& team : pool) {
        const int position = provider ? provider(team.clubId) : 0;
        if (position < bandFirst || position > bandLast) continue;
        ranked.emplace_back(position, team);
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first < b.first;
        return byStrengthThenSeed(a.second, b.second);
    });
    std::vector<CupTeam> result;
    result.reserve(ranked.size());
    for (auto& entry : ranked) result.push_back(std::move(entry.second));
    return result;
}

// Clubs outside the domestic league (position 0), strongest first.
std::vector<CupTeam> foreignTeams(const std::vector<CupTeam>& pool,
                                  const LeaguePositionProvider& provider) {
    std::vector<CupTeam> result;
    for (const auto& team : pool) {
        const int position = provider ? provider(team.clubId) : 0;
        if (position == 0) result.push_back(team);
    }
    std::stable_sort(result.begin(), result.end(), byStrengthThenSeed);
    return result;
}

bool containsClub(const std::vector<CupTeam>& teams, uint16_t clubId) {
    for (const auto& team : teams) {
        if (team.clubId == clubId) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Fase de grupos
// ---------------------------------------------------------------------------

struct GroupRow {
    int teamIndex{};
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int points{};
    int goalsFor{};
    int goalsAgainst{};
    int seed{};
};

// Índice do grupo de um time, a partir de cup.groups (ou blocos de 4).
int groupOfTeam(const ContinentalCup& cup, int teamIndex) {
    if (!cup.groups.empty()) {
        for (std::size_t g = 0; g < cup.groups.size(); ++g) {
            for (int member : cup.groups[g]) {
                if (member == teamIndex) return static_cast<int>(g);
            }
        }
        return -1;
    }
    if (teamIndex < 0 || static_cast<std::size_t>(teamIndex) >= cup.teams.size()) return -1;
    return teamIndex / kCupGroupSize;
}

std::vector<const CupFixture*> groupFixturesOf(const ContinentalCup& cup, int group) {
    std::vector<const CupFixture*> result;
    for (const auto& fixture : cup.fixtures) {
        if (fixture.stage != kCupGroupStage) continue;
        const int homeGroup = groupOfTeam(cup, fixture.home);
        const int awayGroup = groupOfTeam(cup, fixture.away);
        if (homeGroup == group && awayGroup == group) result.push_back(&fixture);
    }
    return result;
}

std::vector<GroupRow> groupStandings(const ContinentalCup& cup, int group) {
    const auto fixtures = groupFixturesOf(cup, group);
    if (fixtures.empty()) return {};

    std::vector<int> members;
    for (const auto* fixture : fixtures) {
        if (std::find(members.begin(), members.end(), fixture->home) == members.end()) {
            members.push_back(fixture->home);
        }
        if (std::find(members.begin(), members.end(), fixture->away) == members.end()) {
            members.push_back(fixture->away);
        }
    }

    std::vector<GroupRow> rows;
    rows.reserve(members.size());
    for (int member : members) {
        GroupRow row;
        row.teamIndex = member;
        if (member >= 0 && static_cast<std::size_t>(member) < cup.teams.size()) {
            row.seed = effectiveSeed(cup.teams[static_cast<std::size_t>(member)]);
        }
        rows.push_back(row);
    }

    auto findRow = [&](int teamIndex) -> GroupRow& {
        for (auto& row : rows) {
            if (row.teamIndex == teamIndex) return row;
        }
        return rows.front();
    };

    for (const auto* fixture : fixtures) {
        if (!fixture->played && fixture->homeGoals < 0) continue;
        GroupRow& home = findRow(fixture->home);
        GroupRow& away = findRow(fixture->away);
        home.played++;
        away.played++;
        home.goalsFor += fixture->homeGoals;
        home.goalsAgainst += fixture->awayGoals;
        away.goalsFor += fixture->awayGoals;
        away.goalsAgainst += fixture->homeGoals;
        if (fixture->homeGoals > fixture->awayGoals) {
            home.points += 3;
            home.won++;
            away.lost++;
        } else if (fixture->homeGoals < fixture->awayGoals) {
            away.points += 3;
            away.won++;
            home.lost++;
        } else {
            ++home.points;
            ++away.points;
            home.drawn++;
            away.drawn++;
        }
    }

    std::sort(rows.begin(), rows.end(), [](const GroupRow& a, const GroupRow& b) {
        if (a.points != b.points) return a.points > b.points;
        int gdA = a.goalsFor - a.goalsAgainst;
        int gdB = b.goalsFor - b.goalsAgainst;
        if (gdA != gdB) return gdA > gdB;
        if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
        if (a.seed != b.seed) return a.seed < b.seed;
        return a.teamIndex < b.teamIndex;
    });
    return rows;
}

// Team indices advancing from the groups, ordered as knockout pairs:
// winner of group 0 against runner-up of group 1, and so on.
std::vector<int> groupQualifierIndices(const ContinentalCup& cup) {
    const int groupCount = cup.groups.empty() ? kCupGroupCount : static_cast<int>(cup.groups.size());
    if (groupCount < 2 || (groupCount % 2) != 0) return {};

    std::vector<int> qualifiers;
    qualifiers.reserve(static_cast<std::size_t>(groupCount) * 2);
    for (int pair = 0; pair < groupCount / 2; ++pair) {
        const int g1 = pair * 2;
        const int g2 = pair * 2 + 1;
        const auto rows1 = groupStandings(cup, g1);
        const auto rows2 = groupStandings(cup, g2);
        if (rows1.size() < 2 || rows2.size() < 2) return {};
        qualifiers.push_back(rows1[0].teamIndex);
        qualifiers.push_back(rows2[1].teamIndex);
        qualifiers.push_back(rows2[0].teamIndex);
        qualifiers.push_back(rows1[1].teamIndex);
    }
    return qualifiers;
}

// ---------------------------------------------------------------------------
// Mata-mate
// ---------------------------------------------------------------------------

bool stageComplete(const std::vector<CupFixture>& fixtures, int stage) {
    bool found = false;
    for (const auto& fixture : fixtures) {
        if (fixture.stage != stage) continue;
        found = true;
        if (!fixture.played && fixture.homeGoals < 0) return false;
    }
    return found;
}

const CupTeam* findTeam(const ContinentalCup& cup, int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= cup.teams.size()) return nullptr;
    return &cup.teams[static_cast<std::size_t>(index)];
}

// Empate resolvido pela melhor cabeça de chave (menor seed).
int betterSeedWinner(const ContinentalCup& cup, int a, int b) {
    const CupTeam* teamA = findTeam(cup, a);
    const CupTeam* teamB = findTeam(cup, b);
    if (!teamA || !teamB) return a;
    int seedA = effectiveSeed(*teamA);
    int seedB = effectiveSeed(*teamB);
    if (seedA != seedB) return seedA < seedB ? a : b;
    return a < b ? a : b;
}

// Um confronto do mata-mate (pode ter duas pernas).
struct Tie {
    int teamA{};
    int teamB{};
    int goalsA{};
    int goalsB{};
    int awayGoalsA{};
    int awayGoalsB{};
    int pensA{-1}; // pênaltis disputados (mata-mate)
    int pensB{-1};
    int firstFixture{-1}; // índice em cup.fixtures da primeira perna
};

std::vector<Tie> stageTies(const ContinentalCup& cup, int stage) {
    std::vector<Tie> ties;
    for (std::size_t i = 0; i < cup.fixtures.size(); ++i) {
        const CupFixture& fixture = cup.fixtures[i];
        if (fixture.stage != stage) continue;
        const int low = std::min(fixture.home, fixture.away);
        const int high = std::max(fixture.home, fixture.away);
        Tie* target = nullptr;
        for (auto& tie : ties) {
            if (std::min(tie.teamA, tie.teamB) == low && std::max(tie.teamA, tie.teamB) == high) {
                target = &tie;
                break;
            }
        }
        if (!target) {
            Tie tie;
            tie.teamA = low;
            tie.teamB = high;
            tie.firstFixture = static_cast<int>(i);
            ties.push_back(tie);
            target = &ties.back();
        }
        const int homeGoals = std::max(0, fixture.homeGoals);
        const int awayGoals = std::max(0, fixture.awayGoals);
        if (fixture.home == target->teamA) {
            target->goalsA += homeGoals;
            target->goalsB += awayGoals;
            target->awayGoalsB += awayGoals;
            if (fixture.homePens >= 0) target->pensA = fixture.homePens;
            if (fixture.awayPens >= 0) target->pensB = fixture.awayPens;
        } else {
            target->goalsB += homeGoals;
            target->goalsA += awayGoals;
            target->awayGoalsA += awayGoals;
            if (fixture.homePens >= 0) target->pensB = fixture.homePens;
            if (fixture.awayPens >= 0) target->pensA = fixture.awayPens;
        }
    }
    return ties;
}

std::vector<int> knockoutWinners(const ContinentalCup& cup, int stage) {
    std::vector<int> winners;
    for (const auto& tie : stageTies(cup, stage)) {
        if (tie.goalsA > tie.goalsB) {
            winners.push_back(tie.teamA);
        } else if (tie.goalsB > tie.goalsA) {
            winners.push_back(tie.teamB);
        } else if (tie.awayGoalsA != tie.awayGoalsB) {
            winners.push_back(tie.awayGoalsA > tie.awayGoalsB ? tie.teamA : tie.teamB);
        } else if (tie.pensA >= 0 && tie.pensB >= 0 && tie.pensA != tie.pensB) {
            winners.push_back(tie.pensA > tie.pensB ? tie.teamA : tie.teamB);
        } else {
            winners.push_back(betterSeedWinner(cup, tie.teamA, tie.teamB));
        }
    }
    return winners;
}

void assignHome(CupFixture& fixture, const ContinentalCup& cup) {
    const CupTeam* home = findTeam(cup, fixture.home);
    const CupTeam* away = findTeam(cup, fixture.away);
    bool swap = false;
    if (home && away) {
        if (home->strength < away->strength) {
            swap = true;
        } else if (home->strength == away->strength) {
            int homeSeed = effectiveSeed(*home);
            int awaySeed = effectiveSeed(*away);
            if (homeSeed > awaySeed) swap = true;
        }
    }
    if (swap) std::swap(fixture.home, fixture.away);
}

std::vector<CupFixture> buildKnockoutFixtures(const ContinentalCup& cup,
                                              const std::vector<int>& orderedTeams,
                                              int stage,
                                              KnockoutFormat format) {
    std::vector<CupFixture> fixtures;
    fixtures.reserve(orderedTeams.size() / 2 * (format == KnockoutFormat::TwoLegs ? 2 : 1));
    for (std::size_t i = 0; i + 1 < orderedTeams.size(); i += 2) {
        CupFixture fixture{stage, 0, orderedTeams[i], orderedTeams[i + 1], -1, -1, false, 1, -1, -1};
        assignHome(fixture, cup);
        fixtures.push_back(fixture);
        if (format == KnockoutFormat::TwoLegs) {
            CupFixture second{stage, 1, fixture.away, fixture.home, -1, -1, false, 2};
            fixtures.push_back(second);
        }
    }
    return fixtures;
}

std::vector<CupTeam> drawBySeed(const std::vector<CupTeam>& teams, uint32_t seed);

// ---------------------------------------------------------------------------
// Sorteio
// ---------------------------------------------------------------------------

// Cabeças de chave: ordena por seed e sorteia dentro de cada seed.
std::vector<CupTeam> drawBySeed(const std::vector<CupTeam>& teams, uint32_t seed) {
    std::vector<CupTeam> ranked = teams;
    std::stable_sort(ranked.begin(), ranked.end(), bySeedThenStrength);

    Rng rng(static_cast<uint64_t>(seed) * 0x9e3779b97f4a7c15ULL + 0x123456789ULL);
    std::vector<CupTeam> result;
    result.reserve(ranked.size());
    std::size_t index = 0;
    while (index < ranked.size()) {
        std::size_t end = index + 1;
        const int currentSeed = effectiveSeed(ranked[index]);
        while (end < ranked.size() && effectiveSeed(ranked[end]) == currentSeed) ++end;
        std::vector<CupTeam> bucket(ranked.begin() + static_cast<std::ptrdiff_t>(index),
                                    ranked.begin() + static_cast<std::ptrdiff_t>(end));
        rng.shuffle(bucket);
        for (auto& team : bucket) result.push_back(std::move(team));
        index = end;
    }
    return result;
}

// Sorteio em potes (blocos de G times ordenados por força) formando os
// grupos: cada grupo recebe exatamente um time de cada pote, em zigue-zague.
// Exige um número par de grupos (para que os classificados formem pares) e
// grupos completos de 4 times. Devolve lista vazia quando não é possível.
std::vector<std::vector<CupTeam>> drawGroups(const std::vector<CupTeam>& teams, uint32_t seed) {
    std::vector<CupTeam> ranked = teams;
    std::stable_sort(ranked.begin(), ranked.end(), byStrengthThenSeed);

    const int count = static_cast<int>(ranked.size());
    if (count < 4) return {};
    const int groupCount = count / kCupGroupSize;
    if ((groupCount % 2) != 0 || groupCount < 2) return {};
    const int used = groupCount * kCupGroupSize;
    if (used != count) return {};

    Rng rng(static_cast<uint64_t>(seed) * 0x100000001b3ULL + 0x9e3779b9ULL);

    // Cada bloco (pote) tem G times; embaralhamos dentro do pote.
    std::vector<std::vector<CupTeam>> pots;
    for (int start = 0; start < count; start += groupCount) {
        std::vector<CupTeam> pot;
        for (int i = start; i < std::min(count, start + groupCount); ++i) {
            pot.push_back(ranked[static_cast<std::size_t>(i)]);
        }
        rng.shuffle(pot);
        pots.push_back(std::move(pot));
    }

    std::vector<std::vector<CupTeam>> groups(static_cast<std::size_t>(groupCount));
    for (std::size_t pot = 0; pot < pots.size(); ++pot) {
        const auto& members = pots[pot];
        for (std::size_t i = 0; i < members.size(); ++i) {
            int group = static_cast<int>(i);
            if (group >= groupCount) group = groupCount - 1;
            if (pot % 2 == 1) group = groupCount - 1 - group;
            groups[static_cast<std::size_t>(group)].push_back(members[i]);
        }
    }
    return groups;
}

// Estágio do mata-mate correspondente a um número de classificados.
int knockoutStageForTeamCount(int teams) {
    switch (teams) {
    case 32:
        return static_cast<int>(CupStage::RoundOf32);
    case 16:
        return static_cast<int>(CupStage::RoundOf16);
    case 8:
        return static_cast<int>(CupStage::QuarterFinal);
    case 4:
        return static_cast<int>(CupStage::SemiFinal);
    case 2:
        return static_cast<int>(CupStage::Final);
    default:
        return -1;
    }
}

// Rodadas de um round-robin simples (método do círculo) dentro de um grupo.
std::vector<std::vector<std::pair<int, int>>> roundRobinRounds(int size) {
    std::vector<std::vector<std::pair<int, int>>> rounds;
    if (size < 2) return rounds;

    std::vector<int> order(static_cast<std::size_t>(size));
    std::iota(order.begin(), order.end(), 0);
    if (size % 2 != 0) order.push_back(-1); // bye

    const int slots = static_cast<int>(order.size());
    const int roundCount = slots - 1;
    for (int r = 0; r < roundCount; ++r) {
        std::vector<std::pair<int, int>> pairs;
        for (int i = 0; i < slots / 2; ++i) {
            const int a = order[static_cast<std::size_t>(i)];
            const int b = order[static_cast<std::size_t>(slots - 1 - i)];
            if (a < 0 || b < 0) continue;
            pairs.emplace_back(a, b);
        }
        rounds.push_back(std::move(pairs));
        if (slots > 2) {
            std::rotate(order.begin() + 1, order.begin() + 2, order.end());
        }
    }
    return rounds;
}

// Monta a fase de grupos: reordena cup.teams para que os grupos fiquem
// consecutivos e cria os confrontos (ida e volta). Cada rodada (matchday)
// contém uma perna dos confrontos, de forma que o Game possa simular uma
// perna por chamada.
std::vector<CupFixture> buildGroupFixtures(ContinentalCup& cup, uint32_t seed) {
    auto groups = drawGroups(cup.teams, seed);

    std::vector<CupTeam> orderedTeams;
    orderedTeams.reserve(cup.teams.size());
    cup.groups.clear();
    for (std::size_t g = 0; g < groups.size(); ++g) {
        std::vector<int> members;
        for (const auto& team : groups[g]) {
            members.push_back(static_cast<int>(orderedTeams.size()));
            orderedTeams.push_back(team);
        }
        cup.groups.push_back(std::move(members));
    }
    cup.teams = std::move(orderedTeams);

    std::vector<CupFixture> fixtures;
    for (std::size_t group = 0; group < cup.groups.size(); ++group) {
        const std::vector<int>& members = cup.groups[group];
        const int size = static_cast<int>(members.size());
        const auto rounds = roundRobinRounds(size);
        const int roundCount = static_cast<int>(rounds.size());

        // Ida: rodada r usa o matchday r.
        for (int r = 0; r < roundCount; ++r) {
            for (const auto& [a, b] : rounds[static_cast<std::size_t>(r)]) {
                CupFixture fixture{kCupGroupStage, r,
                                   members[static_cast<std::size_t>(a)],
                                   members[static_cast<std::size_t>(b)], -1, -1, false, 1, -1, -1};
                assignHome(fixture, cup);
                fixtures.push_back(fixture);
            }
        }
        // Volta: mesma rodada invertendo o mando de campo.
        for (int r = 0; r < roundCount; ++r) {
            for (const auto& [a, b] : rounds[static_cast<std::size_t>(r)]) {
                CupFixture fixture{kCupGroupStage, roundCount + r,
                                   members[static_cast<std::size_t>(b)],
                                   members[static_cast<std::size_t>(a)], -1, -1, false, 1, -1, -1};
                assignHome(fixture, cup);
                fixtures.push_back(fixture);
            }
        }
    }
    return fixtures;
}

// ---------------------------------------------------------------------------
// Geração de copas
// ---------------------------------------------------------------------------

ContinentalCup makeCup(const std::string& name,
                        const std::vector<CupTeam>& participants,
                        uint32_t seed,
                        KnockoutFormat format,
                        bool withGroups) {
    ContinentalCup cup;
    cup.name = name;
    cup.teams = participants;
    cup.seed = seed;
    cup.knockoutFormat = format;
    if (withGroups) {
        cup.fixtures = buildGroupFixtures(cup, seed);
    } else {
        auto drawn = drawBySeed(cup.teams, seed);
        cup.teams = std::move(drawn);
        std::vector<int> order;
        order.reserve(cup.teams.size());
        for (std::size_t i = 0; i < cup.teams.size(); ++i) order.push_back(static_cast<int>(i));
        const int stage = static_cast<int>(CupStage::RoundOf32);
        cup.fixtures = buildKnockoutFixtures(cup, order, stage, format);
    }
    return cup;
}

// ---------------------------------------------------------------------------
// Turnos
// ---------------------------------------------------------------------------

// Índices (em cup.fixtures) dos jogos do próximo turno jogável.
std::vector<std::size_t> nextTurnIndices(const ContinentalCup& cup) {
    // 1) fase de grupos: próxima rodada (matchday) com jogos pendentes.
    int matchday = -1;
    for (const auto& fixture : cup.fixtures) {
        if (fixture.stage == kCupGroupStage && !fixture.played) {
            if (matchday < 0 || fixture.matchday < matchday) matchday = fixture.matchday;
        }
    }
    if (matchday >= 0) {
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < cup.fixtures.size(); ++i) {
            const auto& fixture = cup.fixtures[i];
            if (fixture.stage == kCupGroupStage && fixture.matchday == matchday && !fixture.played) {
                indices.push_back(i);
            }
        }
        if (!indices.empty()) return indices;
    }

    // 2) mata-mate: menor estágio pendente e, dentro dele, a perna pendente.
    int stage = -1;
    for (const auto& fixture : cup.fixtures) {
        if (fixture.stage == kCupGroupStage) continue;
        if (!fixture.played && (stage < 0 || fixture.stage < stage)) stage = fixture.stage;
    }
    if (stage >= 0) {
        int leg = -1;
        for (const auto& fixture : cup.fixtures) {
            if (fixture.stage != stage || fixture.played) continue;
            if (leg < 0 || fixture.leg < leg) leg = fixture.leg;
        }
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < cup.fixtures.size(); ++i) {
            const auto& fixture = cup.fixtures[i];
            if (fixture.stage == stage && fixture.leg == leg && !fixture.played) {
                indices.push_back(i);
            }
        }
        if (!indices.empty()) return indices;
    }
    return {};
}

int poissonSample(Rng& rng, double lambda) {
    if (lambda <= 0.0) return 0;
    if (lambda > 8.0) lambda = 8.0;
    const double limit = std::exp(-lambda);
    double product = rng.unit();
    int k = 0;
    while (product > limit) {
        ++k;
        product *= rng.unit();
        if (k > 12) break;
    }
    return k;
}

} // namespace

// ---------------------------------------------------------------------------
// API pública
// ---------------------------------------------------------------------------

ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams, uint32_t seed) {
    ContinentalCup cup;
    cup.name = "UEFA Champions League";
    cup.teams = selectTeams(uniqueTeams(allTeams), kChampionsLeagueThreshold,
                            kCupTeamCount, false);
    cup.seed = seed;
    cup.knockoutFormat = KnockoutFormat::SingleLeg;
    cup.fixtures = buildGroupFixtures(cup, seed);
    return cup;
}

ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams, uint32_t seed) {
    return generateEuropaLeague(allTeams, seed, KnockoutFormat::SingleLeg);
}

ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams,
                                     uint32_t seed,
                                     KnockoutFormat format) {
    ContinentalCup cup;
    cup.name = "UEFA Europa League";
    cup.teams = selectTeams(uniqueTeams(allTeams), kEuropaLeagueThreshold,
                            kCupTeamCount, true);
    cup.seed = seed;
    cup.knockoutFormat = format;
    auto drawn = drawBySeed(cup.teams, seed);
    cup.teams = std::move(drawn);
    std::vector<int> order;
    order.reserve(cup.teams.size());
    for (std::size_t i = 0; i < cup.teams.size(); ++i) order.push_back(static_cast<int>(i));
    cup.fixtures = buildKnockoutFixtures(cup, order, static_cast<int>(CupStage::RoundOf32), format);
    return cup;
}

ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams, uint32_t seed) {
    ContinentalCup cup;
    cup.name = "Copa Libertadores";
    cup.teams = selectTeams(uniqueTeams(allTeams), kCopaLibertadoresThreshold,
                            kCupTeamCount, false);
    cup.seed = seed;
    cup.knockoutFormat = KnockoutFormat::SingleLeg;
    cup.fixtures = buildGroupFixtures(cup, seed);
    return cup;
}

LeaguePositionProvider leaguePositionProviderFromOrder(const std::vector<uint16_t>& leagueOrder) {
    return [leagueOrder](uint16_t clubId) -> int {
        for (std::size_t i = 0; i < leagueOrder.size(); ++i) {
            if (leagueOrder[i] == clubId) return static_cast<int>(i + 1);
        }
        return 0;
    };
}

std::vector<CupGroup> cupGroupStandings(const ContinentalCup& cup) {
    std::vector<CupGroup> result;
    const int groupCount = cup.groups.empty() ? kCupGroupCount : static_cast<int>(cup.groups.size());
    for (int g = 0; g < groupCount; ++g) {
        const auto rows = groupStandings(cup, g);
        if (rows.empty()) continue;
        CupGroup group;
        group.index = g;
        for (const auto& row : rows) {
            CupGroupRow out;
            out.teamIndex = row.teamIndex;
            if (row.teamIndex >= 0 && static_cast<std::size_t>(row.teamIndex) < cup.teams.size()) {
                const auto& team = cup.teams[static_cast<std::size_t>(row.teamIndex)];
                out.clubId = team.clubId;
                out.name = team.name;
            }
            out.goalsFor = row.goalsFor;
            out.goalsAgainst = row.goalsAgainst;
            out.goalDifference = row.goalsFor - row.goalsAgainst;
            out.points = row.points;
            out.played = row.played;
            out.won = row.won;
            out.drawn = row.drawn;
            out.lost = row.lost;
            group.rows.push_back(std::move(out));
        }
        result.push_back(std::move(group));
    }
    return result;
}

void redrawCupGroups(ContinentalCup& cup) {
    cup.qualified.clear();
    cup.fixtures = buildGroupFixtures(cup, cup.seed);
}

std::vector<uint16_t> cupGroupQualifiers(const ContinentalCup& cup) {
    std::vector<uint16_t> qualifiers;
    for (int index : groupQualifierIndices(cup)) {
        if (index < 0 || static_cast<std::size_t>(index) >= cup.teams.size()) return {};
        qualifiers.push_back(cup.teams[static_cast<std::size_t>(index)].clubId);
    }
    return qualifiers;
}

std::vector<CupTeam> cupDrawBySeed(const std::vector<CupTeam>& teams, uint32_t seed) {
    return drawBySeed(uniqueTeams(teams), seed);
}

std::vector<std::vector<CupTeam>> cupGroupDraw(const std::vector<CupTeam>& teams, uint32_t seed) {
    return drawGroups(uniqueTeams(teams), seed);
}

namespace {

// Monta uma copa a partir de uma faixa da classificação final da liga.
ContinentalCup cupFromBand(const std::string& name,
                            const std::vector<CupTeam>& pool,
                            uint32_t seed,
                            const LeaguePositionProvider& provider,
                            int bandFirst,
                            int bandLast,
                            KnockoutFormat format,
                            const std::vector<CupTeam>& fillTeams) {
    std::vector<CupTeam> selected = teamsInBand(pool, provider, bandFirst, bandLast);
    for (const auto& team : fillTeams) {
        if (static_cast<int>(selected.size()) >= kCupTeamCount) break;
        if (containsClub(selected, team.clubId)) continue;
        selected.push_back(team);
    }
    return makeCup(name, selected, seed, format, true);
}

} // namespace

ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams,
                                        uint32_t seed,
                                        const LeaguePositionProvider& leaguePosition) {
    return generateChampionsLeague(allTeams, seed, leaguePosition, KnockoutFormat::SingleLeg);
}

ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams,
                                        uint32_t seed,
                                        const LeaguePositionProvider& leaguePosition,
                                        KnockoutFormat format) {
    const auto pool = uniqueTeams(allTeams);
    return cupFromBand("UEFA Champions League", pool, seed, leaguePosition,
                        kChampionsLeagueBandFirst, kChampionsLeagueBandLast, format,
                        foreignTeams(pool, leaguePosition));
}

ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams,
                                     uint32_t seed,
                                     const LeaguePositionProvider& leaguePosition) {
    return generateEuropaLeague(allTeams, seed, leaguePosition, KnockoutFormat::SingleLeg);
}

ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams,
                                     uint32_t seed,
                                     const LeaguePositionProvider& leaguePosition,
                                     KnockoutFormat format) {
    const auto pool = uniqueTeams(allTeams);
    return cupFromBand("UEFA Europa League", pool, seed, leaguePosition,
                        kEuropaLeagueBandFirst, kEuropaLeagueBandLast, format,
                        foreignTeams(pool, leaguePosition));
}

ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams,
                                         uint32_t seed,
                                         const LeaguePositionProvider& leaguePosition) {
    return generateCopaLibertadores(allTeams, seed, leaguePosition, KnockoutFormat::SingleLeg);
}

ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams,
                                         uint32_t seed,
                                         const LeaguePositionProvider& leaguePosition,
                                         KnockoutFormat format) {
    const auto pool = uniqueTeams(allTeams);
    return cupFromBand("Copa Libertadores", pool, seed, leaguePosition,
                        kCopaLibertadoresBandFirst, kCopaLibertadoresBandLast, format,
                        foreignTeams(pool, leaguePosition));
}

ContinentalCupSet generateContinentalCups(const std::vector<CupTeam>& allTeams,
                                          uint32_t seed,
                                          const LeaguePositionProvider& leaguePosition) {
    return generateContinentalCups(allTeams, seed, leaguePosition, KnockoutFormat::SingleLeg);
}

ContinentalCupSet generateContinentalCups(const std::vector<CupTeam>& allTeams,
                                          uint32_t seed,
                                          const LeaguePositionProvider& leaguePosition,
                                          KnockoutFormat format) {
    const auto pool = uniqueTeams(allTeams);

    std::vector<CupTeam> champions = teamsInBand(pool, leaguePosition,
                                                  kChampionsLeagueBandFirst,
                                                  kChampionsLeagueBandLast);
    std::vector<CupTeam> europa = teamsInBand(pool, leaguePosition,
                                               kEuropaLeagueBandFirst,
                                               kEuropaLeagueBandLast);
    std::vector<CupTeam> libertadores = teamsInBand(pool, leaguePosition,
                                                     kCopaLibertadoresBandFirst,
                                                     kCopaLibertadoresBandLast);

    // Preenche as vagas restantes com clubes estrangeiros, sem repetir clubes
    // entre as três copas.
    std::vector<CupTeam> fillers = foreignTeams(pool, leaguePosition);
    std::vector<std::vector<CupTeam>*> cups = {&champions, &europa, &libertadores};
    std::size_t nextCup = 0;
    for (const auto& team : fillers) {
        bool placed = false;
        for (std::size_t attempt = 0; attempt < cups.size(); ++attempt) {
            std::vector<CupTeam>& target = *cups[(nextCup + attempt) % cups.size()];
            if (static_cast<int>(target.size()) >= kCupTeamCount) continue;
            if (containsClub(target, team.clubId)) continue;
            if (containsClub(champions, team.clubId) || containsClub(europa, team.clubId) ||
                containsClub(libertadores, team.clubId)) {
                continue;
            }
            target.push_back(team);
            nextCup = (nextCup + attempt + 1) % cups.size();
            placed = true;
            break;
        }
        if (!placed) continue;
    }

    ContinentalCupSet set;
    set.champions = makeCup("UEFA Champions League", champions, seed, format, true);
    set.europa = makeCup("UEFA Europa League", europa, seed, format, true);
    set.libertadores = makeCup("Copa Libertadores", libertadores, seed, format, true);
    return set;
}

std::vector<CupFixture> nextRound(const ContinentalCup& cup, KnockoutFormat format) {
    if (cup.fixtures.empty()) return {};

    int latestStage = kCupGroupStage;
    for (const auto& fixture : cup.fixtures) {
        latestStage = std::max(latestStage, fixture.stage);
    }
    if (!stageComplete(cup.fixtures, latestStage)) return {};

    if (latestStage == kCupGroupStage) {
        std::vector<int> qualifiers = groupQualifierIndices(cup);
        if (qualifiers.size() < 2 || (qualifiers.size() % 2) != 0) return {};
        const int stage = knockoutStageForTeamCount(static_cast<int>(qualifiers.size()));
        if (stage <= 0) return {};
        return buildKnockoutFixtures(cup, qualifiers, stage, format);
    }

    std::vector<int> winners = knockoutWinners(cup, latestStage);
    std::vector<int> pairs;
    switch (latestStage) {
    case static_cast<int>(CupStage::RoundOf32): {
        if (winners.size() != 16) return {};
        pairs = {winners[0], winners[15], winners[1], winners[14], winners[2],
                 winners[13], winners[3], winners[12], winners[4], winners[11],
                 winners[5], winners[10], winners[6], winners[9], winners[7], winners[8]};
        return buildKnockoutFixtures(cup, pairs, static_cast<int>(CupStage::RoundOf16), format);
    }
    case static_cast<int>(CupStage::RoundOf16): {
        if (winners.size() != 8) return {};
        pairs = {winners[0], winners[3], winners[1], winners[2],
                 winners[4], winners[7], winners[5], winners[6]};
        return buildKnockoutFixtures(cup, pairs, static_cast<int>(CupStage::QuarterFinal), format);
    }
    case static_cast<int>(CupStage::QuarterFinal): {
        if (winners.size() != 4) return {};
        pairs = {winners[0], winners[1], winners[2], winners[3]};
        return buildKnockoutFixtures(cup, pairs, static_cast<int>(CupStage::SemiFinal), format);
    }
    case static_cast<int>(CupStage::SemiFinal): {
        if (winners.size() != 2) return {};
        pairs = {winners[0], winners[1]};
        return buildKnockoutFixtures(cup, pairs, static_cast<int>(CupStage::Final), format);
    }
    case static_cast<int>(CupStage::Final):
        return {};
    default:
        return {};
    }
}

std::vector<CupFixture> nextRound(const ContinentalCup& cup) {
    return nextRound(cup, cup.knockoutFormat);
}

std::vector<uint16_t> cupQualifiers(const ContinentalCup& cup) {
    if (cup.fixtures.empty()) return {};

    int latestStage = kCupGroupStage;
    bool hasGroupStage = false;
    for (const auto& fixture : cup.fixtures) {
        latestStage = std::max(latestStage, fixture.stage);
        if (fixture.stage == kCupGroupStage) hasGroupStage = true;
    }
    if (!stageComplete(cup.fixtures, latestStage)) return {};

    std::vector<uint16_t> qualifiers;
    if (hasGroupStage && latestStage == kCupGroupStage) {
        for (int index : groupQualifierIndices(cup)) {
            qualifiers.push_back(cup.teams[static_cast<std::size_t>(index)].clubId);
        }
        return qualifiers;
    }

    for (int winner : knockoutWinners(cup, latestStage)) {
        qualifiers.push_back(cup.teams[static_cast<std::size_t>(winner)].clubId);
    }
    return qualifiers;
}

std::vector<CupFixture> nextCupTurn(const ContinentalCup& cup) {
    const auto indices = nextTurnIndices(cup);
    std::vector<CupFixture> result;
    result.reserve(indices.size());
    for (std::size_t index : indices) result.push_back(cup.fixtures[index]);
    return result;
}

std::vector<CupFixture> simulateCupTurn(ContinentalCup& cup, uint32_t seed) {
    std::vector<std::size_t> indices = nextTurnIndices(cup);
    if (indices.empty()) {
        // Fase concluída: cria a próxima fase e simula a primeira perna.
        const auto next = nextRound(cup);
        if (next.empty()) return {};
        const std::size_t base = cup.fixtures.size();
        for (const auto& fixture : next) cup.fixtures.push_back(fixture);
        indices = nextTurnIndices(cup);
        if (indices.empty()) {
            indices.reserve(next.size());
            for (std::size_t i = 0; i < next.size(); ++i) indices.push_back(base + i);
        }
    }

    std::vector<CupFixture> simulated;
    simulated.reserve(indices.size());
    for (std::size_t index : indices) {
        CupFixture& fixture = cup.fixtures[index];
        if (fixture.played) continue;
        const CupTeam* home = findTeam(cup, fixture.home);
        const CupTeam* away = findTeam(cup, fixture.away);
        const double homeStrength = home ? home->strength : 50.0;
        const double awayStrength = away ? away->strength : 50.0;

        Rng rng(static_cast<uint64_t>(seed) * 0x9e3779b97f4a7c15ULL +
                static_cast<uint64_t>(index + 1) * 0x100000001b3ULL + 0xabcdefULL);
        const double diff = (homeStrength - awayStrength) / 20.0;
        const double homeLambda = std::clamp(1.35 + diff * 0.25, 0.20, 3.60);
        const double awayLambda = std::clamp(1.15 - diff * 0.25, 0.15, 3.20);
        fixture.homeGoals = poissonSample(rng, homeLambda);
        fixture.awayGoals = poissonSample(rng, awayLambda);
        fixture.played = true;
        simulated.push_back(fixture);
    }
    return simulated;
}

} // namespace fcm
