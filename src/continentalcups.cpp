#include "continentalcups.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace fcm {
namespace {

constexpr uint64_t kGolden = 0x9E3779B97F4A7C15ULL;

uint64_t xsNext(uint64_t& state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

double xsUnit(uint64_t& state) {
    return static_cast<double>(xsNext(state) >> 11) * (1.0 / 9007199254740992.0);
}

uint64_t mixSeed(uint32_t seed, uint64_t salt) {
    uint64_t x = static_cast<uint64_t>(seed) ^ (salt * kGolden);
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

std::string escapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 4);
    for (const char c : value) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '|': out += "\\p"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

std::string unescapeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 >= value.size()) {
            out.push_back(value[i]);
            continue;
        }
        ++i;
        switch (value[i]) {
        case '\\': out.push_back('\\'); break;
        case 'p': out.push_back('|'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        default:
            out.push_back('\\');
            out.push_back(value[i]);
            break;
        }
    }
    return out;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    for (const char c : line) {
        if (c == '|') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(c);
        }
    }
    fields.push_back(field);
    return fields;
}

std::vector<uint16_t> splitIds(const std::string& text) {
    std::vector<uint16_t> ids;
    uint16_t current = 0;
    bool has = false;
    for (const char c : text) {
        if (c >= '0' && c <= '9') {
            current = static_cast<uint16_t>(current * 10 + (c - '0'));
            has = true;
        } else if (c == ',') {
            if (has) ids.push_back(current);
            current = 0;
            has = false;
        }
    }
    if (has) ids.push_back(current);
    return ids;
}

std::string joinIds(const std::vector<uint16_t>& ids) {
    std::string out;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i) out.push_back(',');
        out += std::to_string(ids[i]);
    }
    return out;
}

int stageForTeams(int teamCount) {
    // Chave de 64 -> rodada 0, 32 -> 1, 16 -> 2, 8 -> 3, 4 -> 4, 2 -> final (5).
    int count = 1;
    int rounds = 0;
    while (count < teamCount) {
        count <<= 1;
        ++rounds;
    }
    return 6 - rounds;
}

long long daysFromCivil(int y, int m, int d) {
    y -= m <= 2 ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + static_cast<unsigned>(d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<long long>(era) * 146097 + static_cast<long long>(doe) - 719468;
}

void civilFromDays(long long z, int& y, int& m, int& d) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp + (mp < 10 ? 3 : -9));
    y = static_cast<int>(yoe + era * 400) + (m <= 2 ? 1 : 0);
}

std::string formatDate(int week) {
    const long long base = daysFromCivil(2025, 7, 1);
    const long long day = base + static_cast<long long>(week - 1) * 7;
    int y = 0;
    int m = 0;
    int d = 0;
    civilFromDays(day, y, m, d);
    auto pad = [](int value, int width) {
        std::string text = std::to_string(value);
        while (static_cast<int>(text.size()) < width) text.insert(text.begin(), '0');
        return text;
    };
    return pad(d, 2) + "/" + pad(m, 2) + "/" + pad(y, 4);
}

int sampleGoals(double expected, uint64_t& state) {
    if (expected < 0.05) return 0;
    const int base = static_cast<int>(expected);
    const double fraction = expected - static_cast<double>(base);
    return base + (xsUnit(state) < fraction ? 1 : 0);
}

void penaltyShootout(double homeStrength, double awayStrength, uint64_t& state, int& homePens,
                     int& awayPens) {
    double homeChance = 0.74 + (homeStrength - awayStrength) * 0.012;
    double awayChance = 0.74 + (awayStrength - homeStrength) * 0.012;
    homeChance = std::min(0.92, std::max(0.55, homeChance));
    awayChance = std::min(0.92, std::max(0.55, awayChance));
    int home = 0;
    int away = 0;
    for (int kick = 0; kick < 5; ++kick) {
        if (xsUnit(state) < homeChance) ++home;
        if (xsUnit(state) < awayChance) ++away;
    }
    while (home == away) {
        const bool homeScores = xsUnit(state) < homeChance;
        const bool awayScores = xsUnit(state) < awayChance;
        if (homeScores) ++home;
        if (awayScores) ++away;
    }
    homePens = home;
    awayPens = away;
}

bool rowBetter(const ContinentalCupRow& a, const ContinentalCupRow& b) {
    if (a.points != b.points) return a.points > b.points;
    if (a.goalDifference != b.goalDifference) return a.goalDifference > b.goalDifference;
    if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
    return a.clubId < b.clubId;
}

} // namespace

// ---------------------------------------------------------------- Rng interno

uint64_t ContinentalCupManager::Rng::next() { return xsNext(state); }

int ContinentalCupManager::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint64_t>(high - low + 1));
}

double ContinentalCupManager::Rng::unit() {
    return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
}

template <typename T>
void ContinentalCupManager::Rng::shuffle(std::vector<T>& values) {
    for (std::size_t i = values.size(); i > 1; --i) {
        const std::size_t j = static_cast<std::size_t>(range(0, static_cast<int>(i) - 1));
        std::swap(values[i - 1], values[j]);
    }
}

// ------------------------------------------------------------- funções globais

int effectiveTier(const ContinentalClub& club) {
    if (club.nationId != 0) {
        const int nationTier = continentalNationTier(club.nationId);
        if (nationTier >= 1 && nationTier <= 4) return nationTier;
    }
    if (club.tier >= 1 && club.tier <= 4) return club.tier;
    return 3;
}

int continentalNationTier(uint16_t nationId) {
    switch (nationId) {
    // Fora da Europa: America do Sul, MLS, Asia, Africa e Oriente Medio.
    case 1: case 3: case 109: case 112: case 201: case 403: case 404: case 405:
    case 507: case 510: case 512: case 527: case 530: case 702: case 703:
    case 711: case 712: case 713: case 812: case 823: case 830: case 832:
    case 836: case 849: case 856: case 861: case 866: case 869:
        return 4;
    // Potencias continentais: Inglaterra, Espanha, Italia, Alemanha, Franca,
    // Portugal e Holanda.
    case 10: case 11: case 13:
    case 311: case 313: case 320: case 326: case 329: case 336:
        return 1;
    // Grandes potentados: divisões inferiores da Inglaterra, Belgica, Austria,
    // Dinamarca, Grecia, Turquia, Croacia, Irlanda, Scotland, Russia e Ucrania.
    case 2: case 4: case 5: case 6: case 7: case 8: case 9: case 12:
    case 217: case 219: case 220: case 301: case 302: case 304: case 307:
    case 315: case 330: case 332:
        return 2;
    default:
        // Demais paises: Suica, Sueca, Polonia, Servia, Republica Tcheca,
        // Romania, Finlandia, Chipre, Noruega, Pais de Gales, Israel e
        // Cazaquistan.
        return 3;
    }
}

const char* continentalCupName(ContinentalCupId type) {
    switch (type) {
    case ContinentalCupId::SuperCup: return "Super Cup";
    case ContinentalCupId::WinnersCup: return "Winners Cup";
    case ContinentalCupId::ConferenceCup: return "Conference Cup";
    case ContinentalCupId::ChampionsCup: return "Champions Cup";
    }
    return "Copa Continental";
}

// ------------------------------------------------------------------(configs)

const ContinentalCupManager::Config* ContinentalCupManager::configFor(ContinentalCupId type) const {
    for (const Config& config : configs_) {
        if (config.type == type) return &config;
    }
    return nullptr;
}

ContinentalCupManager::Config* ContinentalCupManager::configFor(ContinentalCupId type) {
    for (Config& config : configs_) {
        if (config.type == type) return &config;
    }
    return nullptr;
}

ContinentalCupCompetition* ContinentalCupManager::findCompetition(int competitionId) {
    for (ContinentalCupCompetition& cup : competitions_) {
        if (cup.id == competitionId) return &cup;
    }
    return nullptr;
}

const ContinentalCupCompetition* ContinentalCupManager::findCompetition(int competitionId) const {
    for (const ContinentalCupCompetition& cup : competitions_) {
        if (cup.id == competitionId) return &cup;
    }
    return nullptr;
}

const ContinentalClub* ContinentalCupManager::clubById(const ContinentalCupCompetition& cup,
                                                        uint16_t clubId) const {
    for (const ContinentalClub& club : cup.teams) {
        if (club.clubId == clubId) return &club;
    }
    for (const ContinentalClub& club : clubs_) {
        if (club.clubId == clubId) return &club;
    }
    return nullptr;
}

int ContinentalCupManager::seedOf(const ContinentalClub& club) const { return club.seed; }

double ContinentalCupManager::adjustedStrength(const ContinentalClub& club) const {
    int tier = effectiveTier(club);
    if (tier < 1) tier = 1;
    if (tier > 4) tier = 4;
    const double tierBonus = static_cast<double>(5 - tier) * 2.0;
    const double reputationBonus = static_cast<double>(club.reputation - 50) * 0.20;
    const double value = club.strength + tierBonus + reputationBonus;
    return value < 5.0 ? 5.0 : value;
}

// -------------------------------------------------------------- inicialização

void ContinentalCupManager::initialize(const std::vector<ContinentalClub>& clubs,
                                       uint16_t userClubId, uint32_t seed) {
    clubs_ = clubs;
    userClubId_ = userClubId;
    seed_ = seed == 0 ? 1u : seed;
    startWeek_ = 2;
    superCupChampion_ = 0;
    superCupRunnerUp_ = 0;
    rng_.state = mixSeed(seed_, 0xC0FFEEULL);

    configs_.clear();
    Config superCup;
    superCup.type = ContinentalCupId::SuperCup;
    superCup.name = continentalCupName(ContinentalCupId::SuperCup);
    superCup.teamCount = 2;
    superCup.useGroups = false;
    superCup.format = ContinentalCupFormat::SingleLeg;
    superCup.prizeMoney = 5000000;
    superCup.reputationImpact = 10;
    configs_.push_back(superCup);

    Config winners;
    winners.type = ContinentalCupId::WinnersCup;
    winners.name = continentalCupName(ContinentalCupId::WinnersCup);
    winners.teamCount = 16;
    winners.useGroups = true;
    winners.format = ContinentalCupFormat::TwoLegs;
    winners.prizeMoney = 20000000;
    winners.reputationImpact = 15;
    configs_.push_back(winners);

    Config conference;
    conference.type = ContinentalCupId::ConferenceCup;
    conference.name = continentalCupName(ContinentalCupId::ConferenceCup);
    conference.teamCount = 32;
    conference.useGroups = true;
    conference.format = ContinentalCupFormat::TwoLegs;
    conference.prizeMoney = 10000000;
    conference.reputationImpact = 10;
    configs_.push_back(conference);

    Config champions;
    champions.type = ContinentalCupId::ChampionsCup;
    champions.name = continentalCupName(ContinentalCupId::ChampionsCup);
    champions.teamCount = 32;
    champions.useGroups = false;
    champions.format = ContinentalCupFormat::TwoLegs;
    champions.prizeMoney = 100000000;
    champions.reputationImpact = 25;
    configs_.push_back(champions);

    competitions_.clear();
    for (std::size_t i = 0; i < configs_.size(); ++i) {
        ContinentalCupCompetition cup;
        cup.id = static_cast<int>(i);
        cup.type = configs_[i].type;
        cup.name = configs_[i].name;
        cup.seed = static_cast<uint32_t>(mixSeed(seed_, static_cast<uint64_t>(i) + 17ULL));
        cup.finished = false;
        cup.format = configs_[i].format;
        cup.prizeMoney = configs_[i].prizeMoney;
        cup.reputationImpact = configs_[i].reputationImpact;
        cup.currentStage = kContinentalGroupStage;
        cup.currentRound = 0;
        cup.weekCursor = startWeek_;
        cup.nextFixtureId = 1;
        cup.status = ContinentalCupStatus::NotStarted;
        competitions_.push_back(cup);
    }

    for (std::size_t i = 0; i < configs_.size(); ++i) {
        buildCup(configs_[i].type, {});
    }
}

void ContinentalCupManager::setQualified(ContinentalCupId type,
                                         const std::vector<uint16_t>& clubIds) {
    Config* config = configFor(type);
    if (!config) return;
    config->qualified = clubIds;
    rebuildCup(type);
}

void ContinentalCupManager::setQualifiedClubs(ContinentalCupId type,
                                              const std::vector<ContinentalClub>& clubs) {
    Config* config = configFor(type);
    if (!config) return;
    for (const ContinentalClub& club : clubs) {
        bool found = false;
        for (ContinentalClub& known : clubs_) {
            if (known.clubId == club.clubId) {
                known = club;
                found = true;
                break;
            }
        }
        if (!found) clubs_.push_back(club);
    }
    config->qualified.clear();
    for (const ContinentalClub& club : clubs) config->qualified.push_back(club.clubId);
    rebuildCup(type);
}

void ContinentalCupManager::setSuperCupTeams(uint16_t championClub, uint16_t runnerUpClub) {
    superCupChampion_ = championClub;
    superCupRunnerUp_ = runnerUpClub;
    Config* config = configFor(ContinentalCupId::SuperCup);
    if (!config) return;
    config->qualified.clear();
    if (championClub != 0) config->qualified.push_back(championClub);
    if (runnerUpClub != 0 && runnerUpClub != championClub) config->qualified.push_back(runnerUpClub);
    rebuildCup(ContinentalCupId::SuperCup);
}

void ContinentalCupManager::setTeamCount(ContinentalCupId type, int teamCount) {
    Config* config = configFor(type);
    if (!config) return;
    if (teamCount < 2) teamCount = 2;
    config->teamCount = teamCount;
    ContinentalCupCompetition* cup = findCompetition(static_cast<int>(type));
    if (cup && cup->fixtures.empty()) rebuildCup(type);
}

void ContinentalCupManager::setFormat(ContinentalCupId type, ContinentalCupFormat format) {
    Config* config = configFor(type);
    if (!config) return;
    config->format = format;
    ContinentalCupCompetition* cup = findCompetition(static_cast<int>(type));
    if (cup) cup->format = format;
    if (cup && cup->fixtures.empty()) rebuildCup(type);
}

void ContinentalCupManager::setPrizeMoney(ContinentalCupId type, long amount) {
    Config* config = configFor(type);
    if (!config) return;
    config->prizeMoney = amount;
    ContinentalCupCompetition* cup = findCompetition(static_cast<int>(type));
    if (cup) cup->prizeMoney = amount;
}

void ContinentalCupManager::setReputationImpact(ContinentalCupId type, int impact) {
    Config* config = configFor(type);
    if (!config) return;
    config->reputationImpact = impact;
    ContinentalCupCompetition* cup = findCompetition(static_cast<int>(type));
    if (cup) cup->reputationImpact = impact;
}

void ContinentalCupManager::setStartWeek(int week) {
    if (week < 1) week = 1;
    startWeek_ = week;
    for (std::size_t i = 0; i < competitions_.size(); ++i) {
        bool played = false;
        for (const ContinentalCupFixture& fixture : competitions_[i].fixtures) {
            if (fixture.played) {
                played = true;
                break;
            }
        }
        if (!played) buildCup(competitions_[i].type, {});
    }
}

void ContinentalCupManager::rebuildCup(ContinentalCupId type) {
    buildCup(type, {});
}

// ------------------------------------------------------------- construção do mata-mate

std::vector<ContinentalClub> ContinentalCupManager::selectParticipants(
    const Config& config, const std::vector<uint16_t>& excluded) const {
    std::vector<ContinentalClub> selected;
    std::vector<ContinentalClub> pool;

    auto findClub = [this](uint16_t clubId, ContinentalClub& out) -> bool {
        for (const ContinentalClub& club : clubs_) {
            if (club.clubId == clubId) {
                out = club;
                return true;
            }
        }
        return false;
    };

    auto eligible = [this](const ContinentalClub& club) -> bool {
        return effectiveTier(club) <= 3;
    };

    if (config.type == ContinentalCupId::SuperCup) {
        ContinentalClub club;
        if (superCupChampion_ != 0 && findClub(superCupChampion_, club)) selected.push_back(club);
        if (superCupRunnerUp_ != 0 && findClub(superCupRunnerUp_, club)) selected.push_back(club);
        for (const uint16_t clubId : config.qualified) {
            bool already = false;
            for (const ContinentalClub& chosen : selected) {
                if (chosen.clubId == clubId) {
                    already = true;
                    break;
                }
            }
            if (already) continue;
            if (findClub(clubId, club)) selected.push_back(club);
        }
    } else {
        for (const uint16_t clubId : config.qualified) {
            ContinentalClub club;
            if (findClub(clubId, club)) selected.push_back(club);
        }
    }

    for (const ContinentalClub& candidate : clubs_) {
        if (!eligible(candidate)) continue;
        if (std::find(excluded.begin(), excluded.end(), candidate.clubId) != excluded.end()) continue;
        bool already = false;
        for (const ContinentalClub& chosen : selected) {
            if (chosen.clubId == candidate.clubId) {
                already = true;
                break;
            }
        }
        if (!already) pool.push_back(candidate);
    }

    std::sort(pool.begin(), pool.end(), [this](const ContinentalClub& a, const ContinentalClub& b) {
        return adjustedStrength(a) > adjustedStrength(b);
    });

    if (config.type == ContinentalCupId::SuperCup) {
        if (selected.empty() && !pool.empty()) selected.push_back(pool.front());
        if (selected.size() < 2 && pool.size() > 1) {
            for (const ContinentalClub& candidate : pool) {
                bool already = false;
                for (const ContinentalClub& chosen : selected) {
                    if (chosen.clubId == candidate.clubId) {
                        already = true;
                        break;
                    }
                }
                if (!already) {
                    selected.push_back(candidate);
                    break;
                }
            }
        }
    } else {
        const int quota = config.teamCount >= 48 ? 3 : 2;
        for (const ContinentalClub& candidate : pool) {
            if (static_cast<int>(selected.size()) >= config.teamCount) break;
            int used = 0;
            for (const ContinentalClub& chosen : selected) {
                if (chosen.nationId == candidate.nationId) ++used;
            }
            if (used >= quota) continue;
            selected.push_back(candidate);
        }
        for (const ContinentalClub& candidate : pool) {
            if (static_cast<int>(selected.size()) >= config.teamCount) break;
            bool already = false;
            for (const ContinentalClub& chosen : selected) {
                if (chosen.clubId == candidate.clubId) {
                    already = true;
                    break;
                }
            }
            if (!already) selected.push_back(candidate);
        }
    }

    // O clube do usuario participa de todas as copas.
    if (userClubId_ != 0) {
        bool present = false;
        for (const ContinentalClub& chosen : selected) {
            if (chosen.clubId == userClubId_) {
                present = true;
                break;
            }
        }
        if (!present) {
            ContinentalClub userClub;
            if (findClub(userClubId_, userClub)) {
                if (static_cast<int>(selected.size()) >= config.teamCount && !selected.empty()) {
                    std::size_t weakest = 0;
                    double weakestValue = adjustedStrength(selected.front());
                    for (std::size_t i = 1; i < selected.size(); ++i) {
                        const double value = adjustedStrength(selected[i]);
                        if (value < weakestValue) {
                            weakestValue = value;
                            weakest = i;
                        }
                    }
                    selected[weakest] = userClub;
                } else {
                    selected.push_back(userClub);
                }
            }
        }
    }

    return selected;
}

void ContinentalCupManager::assignPots(std::vector<ContinentalClub>& teams, int groupCount) const {
    if (teams.empty()) return;
    std::sort(teams.begin(), teams.end(), [this](const ContinentalClub& a, const ContinentalClub& b) {
        return adjustedStrength(a) > adjustedStrength(b);
    });
    const int potCount = std::min(4, static_cast<int>(teams.size()));
    const int potSize = (static_cast<int>(teams.size()) + potCount - 1) / potCount;
    for (std::size_t i = 0; i < teams.size(); ++i) {
        teams[i].seed = static_cast<int>(i) + 1;
        teams[i].pot = std::min(potCount, static_cast<int>(i) / potSize + 1);
    }
    (void)groupCount;
}

void ContinentalCupManager::drawGroups(ContinentalCupCompetition& cup, int groupCount) {
    cup.groupTeams.assign(static_cast<std::size_t>(groupCount), {});
    if (groupCount <= 0) return;

    std::vector<std::vector<ContinentalClub>> potsByIndex;
    int maxPot = 0;
    for (const ContinentalClub& club : cup.teams) maxPot = std::max(maxPot, club.pot);
    potsByIndex.assign(static_cast<std::size_t>(std::max(1, maxPot)), {});
    for (const ContinentalClub& club : cup.teams) {
        const int index = std::max(0, std::min(static_cast<int>(potsByIndex.size()) - 1, club.pot - 1));
        potsByIndex[static_cast<std::size_t>(index)].push_back(club);
    }

    for (std::size_t pot = 0; pot < potsByIndex.size(); ++pot) {
        std::vector<ContinentalClub> shuffled = potsByIndex[pot];
        Rng rng;
        rng.state = mixSeed(cup.seed, 100ULL + pot);
        rng.shuffle(shuffled);
        std::size_t cursor = 0;
        for (int group = 0; group < groupCount; ++group) {
            if (cursor >= shuffled.size()) break;
            std::size_t chosen = cursor;
            for (std::size_t i = cursor; i < shuffled.size(); ++i) {
                bool nationClash = false;
                for (const uint16_t existing : cup.groupTeams[static_cast<std::size_t>(group)]) {
                    for (const ContinentalClub& member : cup.teams) {
                        if (member.clubId == existing && member.nationId == shuffled[i].nationId) {
                            nationClash = true;
                            break;
                        }
                    }
                    if (nationClash) break;
                }
                if (!nationClash) {
                    chosen = i;
                    break;
                }
            }
            cup.groupTeams[static_cast<std::size_t>(group)].push_back(shuffled[chosen].clubId);
            if (chosen != cursor) std::swap(shuffled[chosen], shuffled[cursor]);
            ++cursor;
        }
    }
}

void ContinentalCupManager::buildGroupFixtures(ContinentalCupCompetition& cup) {
    int maxMatchdays = 0;
    for (std::size_t group = 0; group < cup.groupTeams.size(); ++group) {
        std::vector<uint16_t> teams = cup.groupTeams[group];
        const int size = static_cast<int>(teams.size());
        if (size < 2) continue;
        std::vector<uint16_t> rotating = teams;
        if (size % 2 != 0) rotating.push_back(0);
        const int count = static_cast<int>(rotating.size());
        const int matchdays = count - 1;
        for (int matchday = 0; matchday < matchdays; ++matchday) {
            for (int i = 0; i < count / 2; ++i) {
                const uint16_t a = rotating[static_cast<std::size_t>(i)];
                const uint16_t b = rotating[static_cast<std::size_t>(count - 1 - i)];
                if (a == 0 || b == 0) continue;
                const bool flip = (matchday + i) % 2 == 1;
                ContinentalCupFixture fixture;
                fixture.id = cup.nextFixtureId++;
                fixture.stage = kContinentalGroupStage;
                fixture.round = matchday;
                fixture.week = startWeek_ + matchday;
                fixture.date = formatDate(fixture.week);
                fixture.group = static_cast<int>(group);
                fixture.home = flip ? b : a;
                fixture.away = flip ? a : b;
                fixture.leg = 1;
                cup.fixtures.push_back(fixture);
            }
            const uint16_t last = rotating[static_cast<std::size_t>(count - 1)];
            for (int i = count - 1; i > 1; --i) {
                rotating[static_cast<std::size_t>(i)] = rotating[static_cast<std::size_t>(i - 1)];
            }
            rotating[1] = last;
        }
        maxMatchdays = std::max(maxMatchdays, matchdays);
    }
    cup.weekCursor = startWeek_ + maxMatchdays;
}

void ContinentalCupManager::buildKnockoutFixtures(ContinentalCupCompetition& cup,
                                                   const std::vector<uint16_t>& orderedClubIds,
                                                   int stage) {
    const int count = static_cast<int>(orderedClubIds.size());
    if (count < 2) return;
    const int week = cup.weekCursor;
    for (int i = 0; i < count / 2; ++i) {
        const uint16_t home = orderedClubIds[static_cast<std::size_t>(i)];
        const uint16_t away = orderedClubIds[static_cast<std::size_t>(count - 1 - i)];
        ContinentalCupFixture first;
        first.id = cup.nextFixtureId++;
        first.stage = stage;
        first.round = 1;
        first.week = week;
        first.date = formatDate(week);
        first.group = -1;
        first.home = home;
        first.away = away;
        first.leg = 1;
        cup.fixtures.push_back(first);

        if (cup.format == ContinentalCupFormat::TwoLegs) {
            ContinentalCupFixture second;
            second.id = cup.nextFixtureId++;
            second.stage = stage;
            second.round = 2;
            second.week = week + 1;
            second.date = formatDate(week + 1);
            second.group = -1;
            second.home = away;
            second.away = home;
            second.leg = 2;
            cup.fixtures.push_back(second);
        }
    }
    cup.weekCursor = week + (cup.format == ContinentalCupFormat::TwoLegs ? 2 : 1);
}

void ContinentalCupManager::buildCup(ContinentalCupId type,
                                     const std::vector<uint16_t>& excluded) {
    Config* config = configFor(type);
    if (!config) return;
    ContinentalCupCompetition* existing = findCompetition(static_cast<int>(type));
    ContinentalCupCompetition cup;
    if (existing) cup = *existing;
    cup.type = type;
    cup.name = config->name;
    cup.format = config->format;
    cup.prizeMoney = config->prizeMoney;
    cup.reputationImpact = config->reputationImpact;
    cup.seed = static_cast<uint32_t>(mixSeed(seed_, static_cast<uint64_t>(type) + 17ULL));
    cup.teams = selectParticipants(*config, excluded);
    cup.fixtures.clear();
    cup.groupTeams.clear();
    cup.qualified.clear();
    cup.champion = 0;
    cup.finished = false;
    cup.nextFixtureId = 1;
    cup.weekCursor = startWeek_;
    cup.currentStage = kContinentalGroupStage;
    cup.currentRound = 0;
    cup.status = ContinentalCupStatus::NotStarted;

    if (cup.teams.size() < 2) {
        if (existing) *existing = cup;
        return;
    }

    assignPots(cup.teams, 0);

    const bool useGroups = config->useGroups && cup.teams.size() >= 4;
    if (useGroups) {
        const int groupCount = static_cast<int>(cup.teams.size()) / 4;
        if (groupCount >= 1) {
            // A fase de grupos usa grupos de 4: excedentes saem (exceto o clube do usuario).
            if (static_cast<int>(cup.teams.size()) != groupCount * 4) {
                std::vector<ContinentalClub> trimmed;
                for (const ContinentalClub& club : cup.teams) {
                    if (club.userClub || club.clubId == userClubId_) {
                        trimmed.push_back(club);
                    }
                }
                int allowed = groupCount * 4 - static_cast<int>(trimmed.size());
                for (const ContinentalClub& club : cup.teams) {
                    if (allowed <= 0) break;
                    if (club.userClub || club.clubId == userClubId_) continue;
                    trimmed.push_back(club);
                    --allowed;
                }
                cup.teams = trimmed;
            }
            assignPots(cup.teams, groupCount);
            drawGroups(cup, groupCount);
            buildGroupFixtures(cup);
            cup.currentStage = kContinentalGroupStage;
            cup.currentRound = 0;
            cup.status = ContinentalCupStatus::GroupStage;
        }
    }

    if (!useGroups) {
        std::vector<uint16_t> ordered;
        for (const ContinentalClub& club : cup.teams) ordered.push_back(club.clubId);
        if (static_cast<int>(ordered.size()) % 2 != 0) ordered.pop_back();
        if (ordered.size() < 2) {
            if (existing) *existing = cup;
            return;
        }
        cup.qualified = ordered;
        const int stage = stageForTeams(static_cast<int>(ordered.size()));
        buildKnockoutFixtures(cup, ordered, stage);
        cup.currentStage = stage;
        cup.currentRound = 1;
        cup.status = ContinentalCupStatus::Knockout;
    }

    if (existing) {
        *existing = cup;
    } else {
        cup.id = static_cast<int>(competitions_.size());
        competitions_.push_back(cup);
    }
}

// ------------------------------------------------------------------- simulação

void ContinentalCupManager::simulateFixture(ContinentalCupCompetition& cup,
                                            ContinentalCupFixture& fixture, int fixtureIndex) {
    const ContinentalClub* homeClub = clubById(cup, fixture.home);
    const ContinentalClub* awayClub = clubById(cup, fixture.away);
    double homeStrength = 50.0;
    double awayStrength = 50.0;
    if (homeClub) homeStrength = adjustedStrength(*homeClub);
    if (awayClub) awayStrength = adjustedStrength(*awayClub);

    uint64_t state = mixSeed(cup.seed, static_cast<uint64_t>(fixture.id) * 2654435761ULL +
                                            static_cast<uint64_t>(fixtureIndex + 1) * 97ULL);
    const double difference = homeStrength - awayStrength;
    double homeExpected = 1.35 + difference * 0.045;
    double awayExpected = 1.05 - difference * 0.045;
    homeExpected = std::min(3.6, std::max(0.35, homeExpected));
    awayExpected = std::min(3.2, std::max(0.25, awayExpected));

    fixture.homeGoals = sampleGoals(homeExpected, state);
    fixture.awayGoals = sampleGoals(awayExpected, state);
    fixture.played = true;

    if (cup.format == ContinentalCupFormat::SingleLeg && fixture.homeGoals == fixture.awayGoals) {
        penaltyShootout(homeStrength, awayStrength, state, fixture.homePens, fixture.awayPens);
    }
}

bool ContinentalCupManager::groupStageComplete(const ContinentalCupCompetition& cup) const {
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.stage == kContinentalGroupStage && fixture.group >= 0 && !fixture.played) {
            return false;
        }
    }
    return true;
}

bool ContinentalCupManager::knockoutStageComplete(const ContinentalCupCompetition& cup,
                                                   int stage) const {
    bool found = false;
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.stage != stage) continue;
        found = true;
        if (!fixture.played) return false;
    }
    return found;
}

std::vector<ContinentalCupRow> ContinentalCupManager::groupRows(const ContinentalCupCompetition& cup,
                                                                int group) const {
    std::vector<ContinentalCupRow> rows;
    if (group < 0 || group >= static_cast<int>(cup.groupTeams.size())) return rows;
    for (const uint16_t clubId : cup.groupTeams[static_cast<std::size_t>(group)]) {
        ContinentalCupRow row;
        row.clubId = clubId;
        const ContinentalClub* club = clubById(cup, clubId);
        if (club) row.name = club->name;
        rows.push_back(row);
    }
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.stage != kContinentalGroupStage || fixture.group != group || !fixture.played) {
            continue;
        }
        for (int side = 0; side < 2; ++side) {
            const uint16_t clubId = side == 0 ? fixture.home : fixture.away;
            const int goalsFor = side == 0 ? fixture.homeGoals : fixture.awayGoals;
            const int goalsAgainst = side == 0 ? fixture.awayGoals : fixture.homeGoals;
            for (ContinentalCupRow& row : rows) {
                if (row.clubId != clubId) continue;
                ++row.played;
                row.goalsFor += goalsFor;
                row.goalsAgainst += goalsAgainst;
                if (goalsFor > goalsAgainst) {
                    ++row.won;
                    row.points += 3;
                } else if (goalsFor == goalsAgainst) {
                    ++row.drawn;
                    ++row.points;
                } else {
                    ++row.lost;
                }
            }
        }
    }
    for (ContinentalCupRow& row : rows) row.goalDifference = row.goalsFor - row.goalsAgainst;
    std::sort(rows.begin(), rows.end(), rowBetter);
    return rows;
}

std::vector<uint16_t> ContinentalCupManager::groupQualifiers(const ContinentalCupCompetition& cup) const {
    std::vector<uint16_t> winners;
    std::vector<uint16_t> runners;
    for (std::size_t group = 0; group < cup.groupTeams.size(); ++group) {
        const std::vector<ContinentalCupRow> rows = groupRows(cup, static_cast<int>(group));
        if (!rows.empty()) winners.push_back(rows[0].clubId);
        if (rows.size() > 1) runners.push_back(rows[1].clubId);
    }
    std::vector<uint16_t> qualifiers = winners;
    qualifiers.insert(qualifiers.end(), runners.begin(), runners.end());
    while (static_cast<int>(qualifiers.size()) > 2 &&
           static_cast<int>(qualifiers.size()) % 2 != 0) {
        qualifiers.pop_back();
    }
    return qualifiers;
}

uint16_t ContinentalCupManager::winnerOfTie(const ContinentalCupCompetition& cup, int stage,
                                            uint16_t a, uint16_t b) const {
    int goalsA = 0;
    int goalsB = 0;
    int awayA = 0;
    int awayB = 0;
    bool found = false;
    int pensA = -1;
    int pensB = -1;
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.stage != stage || !fixture.played) continue;
        const bool aHome = fixture.home == a && fixture.away == b;
        const bool bHome = fixture.home == b && fixture.away == a;
        if (!aHome && !bHome) continue;
        found = true;
        if (aHome) {
            goalsA += fixture.homeGoals;
            goalsB += fixture.awayGoals;
            awayA += fixture.awayGoals;
            awayB += fixture.homeGoals;
            if (fixture.homePens >= 0 && fixture.awayPens >= 0) {
                pensA = fixture.homePens;
                pensB = fixture.awayPens;
            }
        } else {
            goalsB += fixture.homeGoals;
            goalsA += fixture.awayGoals;
            awayB += fixture.awayGoals;
            awayA += fixture.homeGoals;
            if (fixture.homePens >= 0 && fixture.awayPens >= 0) {
                pensB = fixture.homePens;
                pensA = fixture.awayPens;
            }
        }
    }
    if (!found) return 0;
    if (goalsA != goalsB) return goalsA > goalsB ? a : b;
    if (awayA != awayB) return awayA > awayB ? a : b;
    if (pensA >= 0 && pensB >= 0) return pensA > pensB ? a : b;
    const ContinentalClub* clubA = clubById(cup, a);
    const ContinentalClub* clubB = clubById(cup, b);
    const double strengthA = clubA ? adjustedStrength(*clubA) : 50.0;
    const double strengthB = clubB ? adjustedStrength(*clubB) : 50.0;
    uint64_t state = mixSeed(cup.seed, static_cast<uint64_t>(stage) * 131ULL + a * 17ULL + b);
    int homePens = 0;
    int awayPens = 0;
    penaltyShootout(strengthA, strengthB, state, homePens, awayPens);
    return homePens > awayPens ? a : b;
}

std::vector<uint16_t> ContinentalCupManager::knockoutWinners(const ContinentalCupCompetition& cup,
                                                             int stage) const {
    struct Tie {
        uint16_t first{};
        uint16_t second{};
    };
    std::vector<uint16_t> winners;
    std::vector<Tie> ties;
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.stage != stage) continue;
        bool known = false;
        for (const Tie& tie : ties) {
            if ((tie.first == fixture.home && tie.second == fixture.away) ||
                (tie.first == fixture.away && tie.second == fixture.home)) {
                known = true;
                break;
            }
        }
        if (!known) ties.push_back(Tie{fixture.home, fixture.away});
    }
    for (const Tie& tie : ties) {
        const uint16_t winner = winnerOfTie(cup, stage, tie.first, tie.second);
        if (winner != 0) winners.push_back(winner);
    }
    return winners;
}

void ContinentalCupManager::createNextKnockoutStage(ContinentalCupCompetition& cup) {
    const std::vector<uint16_t> winners = knockoutWinners(cup, cup.currentStage);
    if (winners.size() < 2) return;
    cup.qualified = winners;
    const int stage = stageForTeams(static_cast<int>(winners.size()));
    if (stage <= cup.currentStage) return;
    buildKnockoutFixtures(cup, winners, stage);
    cup.currentStage = stage;
    cup.currentRound = 1;
    cup.status = ContinentalCupStatus::Knockout;
}

int ContinentalCupManager::furthestStageOf(const ContinentalCupCompetition& cup,
                                           uint16_t clubId) const {
    int furthest = -1;
    for (const ContinentalCupFixture& fixture : cup.fixtures) {
        if (fixture.home == clubId || fixture.away == clubId) {
            furthest = std::max(furthest, fixture.stage);
        }
    }
    return furthest;
}

void ContinentalCupManager::updateStatus(ContinentalCupCompetition& cup) {
    if (cup.finished) {
        cup.status = ContinentalCupStatus::Finished;
        return;
    }
    const bool hasGroups = !cup.groupTeams.empty();
    if (hasGroups && cup.currentStage == kContinentalGroupStage) {
        cup.status = ContinentalCupStatus::GroupStage;
    } else if (!cup.fixtures.empty()) {
        cup.status = ContinentalCupStatus::Knockout;
    } else {
        cup.status = ContinentalCupStatus::NotStarted;
    }
}

bool ContinentalCupManager::advanceRound(int competitionId) {
    ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup || cup->finished) return false;

    // Fase de grupos.
    if (!cup->groupTeams.empty() && cup->currentStage == kContinentalGroupStage) {
        bool playedAny = false;
        for (std::size_t i = 0; i < cup->fixtures.size(); ++i) {
            ContinentalCupFixture& fixture = cup->fixtures[i];
            if (fixture.stage != kContinentalGroupStage || fixture.group < 0) continue;
            if (fixture.round != cup->currentRound || fixture.played) continue;
            simulateFixture(*cup, fixture, static_cast<int>(i));
            playedAny = true;
        }
        if (!playedAny) return false;
        if (groupStageComplete(*cup)) {
            const std::vector<uint16_t> qualifiers = groupQualifiers(*cup);
            if (qualifiers.size() >= 2) {
                cup->qualified = qualifiers;
                const int stage = stageForTeams(static_cast<int>(qualifiers.size()));
                buildKnockoutFixtures(*cup, qualifiers, stage);
                cup->currentStage = stage;
                cup->currentRound = 1;
                cup->status = ContinentalCupStatus::Knockout;
            }
        } else {
            ++cup->currentRound;
        }
        updateStatus(*cup);
        return true;
    }

    // Mata-mate.
    const int stage = cup->currentStage;
    bool playedAny = false;
    for (std::size_t i = 0; i < cup->fixtures.size(); ++i) {
        ContinentalCupFixture& fixture = cup->fixtures[i];
        if (fixture.stage != stage || fixture.round != cup->currentRound || fixture.played) continue;
        simulateFixture(*cup, fixture, static_cast<int>(i));
        playedAny = true;
    }
    if (!playedAny) return false;

    if (cup->format == ContinentalCupFormat::TwoLegs && cup->currentRound == 1) {
        cup->currentRound = 2;
        updateStatus(*cup);
        return true;
    }

    if (!knockoutStageComplete(*cup, stage)) {
        updateStatus(*cup);
        return true;
    }

    const std::vector<uint16_t> winners = knockoutWinners(*cup, stage);
    if (winners.size() == 1) {
        cup->champion = winners.front();
        cup->finished = true;
        cup->status = ContinentalCupStatus::Finished;
        updateStatus(*cup);
        return true;
    }
    if (winners.size() < 2) {
        updateStatus(*cup);
        return true;
    }
    createNextKnockoutStage(*cup);
    updateStatus(*cup);
    return true;
}

bool ContinentalCupManager::advanceWeek() {
    bool advanced = false;
    for (std::size_t i = 0; i < competitions_.size(); ++i) {
        if (advanceRound(competitions_[i].id)) advanced = true;
    }
    return advanced;
}

// ------------------------------------------------------------------- consultas

const ContinentalCupCompetition& ContinentalCupManager::competition(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    static const ContinentalCupCompetition kEmpty;
    return cup ? *cup : kEmpty;
}

ContinentalCupCompetition& ContinentalCupManager::competition(int competitionId) {
    ContinentalCupCompetition* cup = findCompetition(competitionId);
    static ContinentalCupCompetition kEmpty;
    return cup ? *cup : kEmpty;
}

std::vector<ContinentalCupRow> ContinentalCupManager::table(int competitionId, int groupIndex) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup) return {};
    if (groupIndex >= 0) return groupRows(*cup, groupIndex);

    std::vector<ContinentalCupRow> rows;
    if (!cup->groupTeams.empty()) {
        for (std::size_t group = 0; group < cup->groupTeams.size(); ++group) {
            const std::vector<ContinentalCupRow> groupRowsValue = groupRows(*cup, static_cast<int>(group));
            rows.insert(rows.end(), groupRowsValue.begin(), groupRowsValue.end());
        }
        std::sort(rows.begin(), rows.end(), rowBetter);
        return rows;
    }

    for (const ContinentalClub& club : cup->teams) {
        ContinentalCupRow row;
        row.clubId = club.clubId;
        row.name = club.name;
        rows.push_back(row);
    }
    for (const ContinentalCupFixture& fixture : cup->fixtures) {
        if (!fixture.played) continue;
        for (int side = 0; side < 2; ++side) {
            const uint16_t clubId = side == 0 ? fixture.home : fixture.away;
            const int goalsFor = side == 0 ? fixture.homeGoals : fixture.awayGoals;
            const int goalsAgainst = side == 0 ? fixture.awayGoals : fixture.homeGoals;
            for (ContinentalCupRow& row : rows) {
                if (row.clubId != clubId) continue;
                ++row.played;
                row.goalsFor += goalsFor;
                row.goalsAgainst += goalsAgainst;
                if (goalsFor > goalsAgainst) {
                    ++row.won;
                    row.points += 3;
                } else if (goalsFor == goalsAgainst) {
                    ++row.drawn;
                    ++row.points;
                } else {
                    ++row.lost;
                }
            }
        }
    }
    for (ContinentalCupRow& row : rows) row.goalDifference = row.goalsFor - row.goalsAgainst;
    std::sort(rows.begin(), rows.end(), rowBetter);
    return rows;
}

std::vector<ContinentalCupGroup> ContinentalCupManager::standings(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    std::vector<ContinentalCupGroup> result;
    if (!cup) return result;
    for (std::size_t group = 0; group < cup->groupTeams.size(); ++group) {
        ContinentalCupGroup entry;
        entry.index = static_cast<int>(group);
        entry.name = "Grupo " + std::string(1, static_cast<char>('A' + (group % 26)));
        entry.rows = groupRows(*cup, static_cast<int>(group));
        result.push_back(entry);
    }
    return result;
}

std::vector<ContinentalCupFixture> ContinentalCupManager::fixtures(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup) return {};
    return cup->fixtures;
}

std::vector<int> ContinentalCupManager::rounds(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    std::vector<int> weeks;
    if (!cup) return weeks;
    for (const ContinentalCupFixture& fixture : cup->fixtures) {
        if (std::find(weeks.begin(), weeks.end(), fixture.week) == weeks.end()) {
            weeks.push_back(fixture.week);
        }
    }
    std::sort(weeks.begin(), weeks.end());
    return weeks;
}

std::vector<ContinentalCupFixture> ContinentalCupManager::round(int competitionId, int week) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    std::vector<ContinentalCupFixture> result;
    if (!cup) return result;
    for (const ContinentalCupFixture& fixture : cup->fixtures) {
        if (fixture.week == week) result.push_back(fixture);
    }
    return result;
}

int ContinentalCupManager::nextWeek(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup || cup->finished) return 0;
    int best = 0;
    for (const ContinentalCupFixture& fixture : cup->fixtures) {
        if (fixture.played) continue;
        if (best == 0 || fixture.week < best) best = fixture.week;
    }
    return best;
}

uint16_t ContinentalCupManager::champion(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    return cup ? cup->champion : 0;
}

bool ContinentalCupManager::isFinished(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    return cup ? cup->finished : false;
}

ContinentalCupStatus ContinentalCupManager::status(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    return cup ? cup->status : ContinentalCupStatus::NotStarted;
}

std::string ContinentalCupManager::statusText(int competitionId) const {
    switch (status(competitionId)) {
    case ContinentalCupStatus::NotStarted: return "Nao iniciada";
    case ContinentalCupStatus::GroupStage: return "Fase de grupos";
    case ContinentalCupStatus::Knockout: return "Mata-mate";
    case ContinentalCupStatus::Finished: return "Encerrada";
    }
    return "Desconhecido";
}

long ContinentalCupManager::prizeMoney(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    return cup ? cup->prizeMoney : 0;
}

long ContinentalCupManager::userPrizeMoney(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup || userClubId_ == 0 || cup->teams.empty()) return 0;
    bool participant = false;
    for (const ContinentalClub& club : cup->teams) {
        if (club.clubId == userClubId_) {
            participant = true;
            break;
        }
    }
    if (!participant) return 0;
    if (cup->champion == userClubId_) return cup->prizeMoney;
    const int stage = furthestStageOf(*cup, userClubId_);
    if (stage >= kContinentalFinalStage) return cup->prizeMoney * 40 / 100;
    if (stage >= 4) return cup->prizeMoney * 15 / 100;
    if (stage >= 3) return cup->prizeMoney * 5 / 100;
    return 0;
}

int ContinentalCupManager::reputationImpact(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    return cup ? cup->reputationImpact : 0;
}

int ContinentalCupManager::userReputationChange(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup || userClubId_ == 0) return 0;
    bool participant = false;
    for (const ContinentalClub& club : cup->teams) {
        if (club.clubId == userClubId_) {
            participant = true;
            break;
        }
    }
    if (!participant) return 0;
    if (cup->champion == userClubId_) return cup->reputationImpact;
    const int stage = furthestStageOf(*cup, userClubId_);
    if (stage >= 4) return std::max(1, cup->reputationImpact / 2);
    return std::max(1, cup->reputationImpact / 4);
}

long ContinentalCupManager::userFinanceImpact(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup || userClubId_ == 0) return 0;
    bool participant = false;
    for (const ContinentalClub& club : cup->teams) {
        if (club.clubId == userClubId_) {
            participant = true;
            break;
        }
    }
    if (!participant) return 0;
    const long participation = cup->prizeMoney / 8;
    return userPrizeMoney(competitionId) + participation;
}

std::vector<std::vector<ContinentalClub>> ContinentalCupManager::pots(int competitionId) const {
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    std::vector<std::vector<ContinentalClub>> result;
    if (!cup) return result;
    int maxPot = 0;
    for (const ContinentalClub& club : cup->teams) maxPot = std::max(maxPot, club.pot);
    result.assign(static_cast<std::size_t>(std::max(1, maxPot)), {});
    for (const ContinentalClub& club : cup->teams) {
        const int index = std::max(0, std::min(static_cast<int>(result.size()) - 1, club.pot - 1));
        result[static_cast<std::size_t>(index)].push_back(club);
    }
    for (std::vector<ContinentalClub>& pot : result) {
        std::sort(pot.begin(), pot.end(), [this](const ContinentalClub& a, const ContinentalClub& b) {
            return adjustedStrength(a) > adjustedStrength(b);
        });
    }
    return result;
}

std::vector<std::string> ContinentalCupManager::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Copas continentais: " + std::to_string(competitions_.size()) + " competicao(oes)");
    for (const ContinentalCupCompetition& cup : competitions_) {
        const std::vector<std::string> cupLines = summary(cup.id);
        lines.insert(lines.end(), cupLines.begin(), cupLines.end());
    }
    return lines;
}

std::vector<std::string> ContinentalCupManager::summary(int competitionId) const {
    std::vector<std::string> lines;
    const ContinentalCupCompetition* cup = findCompetition(competitionId);
    if (!cup) return lines;
    lines.push_back(cup->name + ": " + statusText(competitionId) +
                    " (" + std::to_string(cup->teams.size()) + " clubes)");
    lines.push_back(std::string("Formato: ") +
                    (cup->format == ContinentalCupFormat::TwoLegs ? "ida e volta" : "jogo unico") +
                    " | Premio: " + std::to_string(cup->prizeMoney) +
                    " | Reputacao: " + std::to_string(cup->reputationImpact));
    if (!cup->groupTeams.empty()) {
        lines.push_back("Fase de grupos: " + std::to_string(cup->groupTeams.size()) + " grupo(s)");
    }
    const int next = nextWeek(competitionId);
    if (cup->finished) {
        const ContinentalClub* winner = clubById(*cup, cup->champion);
        lines.push_back("Campeao: " + (winner ? winner->name : std::string("desconhecido")));
    } else if (next > 0) {
        lines.push_back("Proxima rodada: semana " + std::to_string(next));
    }
    return lines;
}

// --------------------------------------------------------------------- save/load

std::string ContinentalCupManager::serialize() const {
    std::string out = "FCM26_CONTINENTAL_V1\n";
    out += "META|" + std::to_string(userClubId_) + '|' + std::to_string(seed_) + '|' +
           std::to_string(startWeek_) + '|' + std::to_string(superCupChampion_) + '|' +
           std::to_string(superCupRunnerUp_) + '\n';
    for (const ContinentalClub& club : clubs_) {
        out += "CLUB|" + std::to_string(club.clubId) + '|' + std::to_string(club.nationId) + '|' +
               std::to_string(club.strength) + '|' + std::to_string(club.reputation) + '|' +
               std::to_string(club.seed) + '|' + std::to_string(club.pot) + '|' +
               std::to_string(club.tier) + '|' + (club.userClub ? "1" : "0") + '|' +
               escapeField(club.name) + '\n';
    }
    for (const Config& config : configs_) {
        out += "CFG|" + std::to_string(static_cast<int>(config.type)) + '|' +
               escapeField(config.name) + '|' + std::to_string(config.teamCount) + '|' +
               (config.useGroups ? "1" : "0") + '|' + std::to_string(static_cast<int>(config.format)) +
               '|' + std::to_string(config.prizeMoney) + '|' + std::to_string(config.reputationImpact) +
               '|' + joinIds(config.qualified) + '\n';
    }
    for (const ContinentalCupCompetition& cup : competitions_) {
        out += "CUP|" + std::to_string(cup.id) + '|' + std::to_string(static_cast<int>(cup.type)) + '|' +
               escapeField(cup.name) + '|' + std::to_string(cup.seed) + '|' +
               std::to_string(cup.prizeMoney) + '|' + std::to_string(cup.reputationImpact) + '|' +
               std::to_string(static_cast<int>(cup.format)) + '|' + (cup.finished ? "1" : "0") + '|' +
               std::to_string(cup.champion) + '|' + std::to_string(static_cast<int>(cup.status)) + '|' +
               std::to_string(cup.currentStage) + '|' + std::to_string(cup.currentRound) + '|' +
               std::to_string(cup.weekCursor) + '|' + std::to_string(cup.nextFixtureId) + '\n';
        for (const ContinentalClub& club : cup.teams) {
            out += "TEAM|" + std::to_string(cup.id) + '|' + std::to_string(club.clubId) + '|' +
                   std::to_string(club.nationId) + '|' + std::to_string(club.strength) + '|' +
                   std::to_string(club.reputation) + '|' + std::to_string(club.seed) + '|' +
                   std::to_string(club.pot) + '|' + std::to_string(club.tier) + '|' +
                   (club.userClub ? "1" : "0") + '|' + escapeField(club.name) + '\n';
        }
        for (std::size_t group = 0; group < cup.groupTeams.size(); ++group) {
            out += "GROUP|" + std::to_string(cup.id) + '|' + std::to_string(group) + '|' +
                   joinIds(cup.groupTeams[group]) + '\n';
        }
        out += "QUAL|" + std::to_string(cup.id) + '|' + joinIds(cup.qualified) + '\n';
        for (const ContinentalCupFixture& fixture : cup.fixtures) {
            out += "FIX|" + std::to_string(cup.id) + '|' + std::to_string(fixture.id) + '|' +
                   std::to_string(fixture.stage) + '|' + std::to_string(fixture.round) + '|' +
                   std::to_string(fixture.week) + '|' + escapeField(fixture.date) + '|' +
                   std::to_string(fixture.group) + '|' + std::to_string(fixture.home) + '|' +
                   std::to_string(fixture.away) + '|' + std::to_string(fixture.homeGoals) + '|' +
                   std::to_string(fixture.awayGoals) + '|' + std::to_string(fixture.homePens) + '|' +
                   std::to_string(fixture.awayPens) + '|' + (fixture.played ? "1" : "0") + '|' +
                   std::to_string(fixture.leg) + '\n';
        }
    }
    return out;
}

ContinentalCupManager ContinentalCupManager::deserialize(const std::string& serialized) {
    ContinentalCupManager manager;
    std::size_t start = 0;
    bool headerFound = false;
    while (start <= serialized.size()) {
        std::size_t end = serialized.find('\n', start);
        if (end == std::string::npos) end = serialized.size();
        std::string line = serialized.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "FCM26_CONTINENTAL_V1") {
            headerFound = true;
            continue;
        }
        if (!headerFound || line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        const std::string& tag = fields[0];

        if (tag == "META" && fields.size() >= 6) {
            manager.userClubId_ = static_cast<uint16_t>(std::stoul(fields[1]));
            manager.seed_ = static_cast<uint32_t>(std::stoul(fields[2]));
            manager.startWeek_ = std::stoi(fields[3]);
            manager.superCupChampion_ = static_cast<uint16_t>(std::stoul(fields[4]));
            manager.superCupRunnerUp_ = static_cast<uint16_t>(std::stoul(fields[5]));
            manager.rng_.state = mixSeed(manager.seed_, 0xC0FFEEULL);
        } else if (tag == "CLUB" && fields.size() >= 10) {
            ContinentalClub club;
            club.clubId = static_cast<uint16_t>(std::stoul(fields[1]));
            club.nationId = static_cast<uint16_t>(std::stoul(fields[2]));
            club.strength = std::stod(fields[3]);
            club.reputation = std::stoi(fields[4]);
            club.seed = std::stoi(fields[5]);
            club.pot = std::stoi(fields[6]);
            club.tier = std::stoi(fields[7]);
            club.userClub = fields[8] == "1";
            club.name = unescapeField(fields[9]);
            manager.clubs_.push_back(club);
        } else if (tag == "CFG" && fields.size() >= 9) {
            Config config;
            config.type = static_cast<ContinentalCupId>(std::stoi(fields[1]));
            config.name = unescapeField(fields[2]);
            config.teamCount = std::stoi(fields[3]);
            config.useGroups = fields[4] == "1";
            config.format = static_cast<ContinentalCupFormat>(std::stoi(fields[5]));
            config.prizeMoney = std::stol(fields[6]);
            config.reputationImpact = std::stoi(fields[7]);
            config.qualified = splitIds(fields[8]);
            manager.configs_.push_back(config);
        } else if (tag == "CUP" && fields.size() >= 14) {
            ContinentalCupCompetition cup;
            cup.id = std::stoi(fields[1]);
            cup.type = static_cast<ContinentalCupId>(std::stoi(fields[2]));
            cup.name = unescapeField(fields[3]);
            cup.seed = static_cast<uint32_t>(std::stoul(fields[4]));
            cup.prizeMoney = std::stol(fields[5]);
            cup.reputationImpact = std::stoi(fields[6]);
            cup.format = static_cast<ContinentalCupFormat>(std::stoi(fields[7]));
            cup.finished = fields[8] == "1";
            cup.champion = static_cast<uint16_t>(std::stoul(fields[9]));
            cup.status = static_cast<ContinentalCupStatus>(std::stoi(fields[10]));
            cup.currentStage = std::stoi(fields[11]);
            cup.currentRound = std::stoi(fields[12]);
            cup.weekCursor = std::stoi(fields[13]);
            if (fields.size() > 14) cup.nextFixtureId = std::stoi(fields[14]);
            manager.competitions_.push_back(cup);
        } else if (tag == "TEAM" && fields.size() >= 11) {
            const int cupId = std::stoi(fields[1]);
            ContinentalCupCompetition* cup = manager.findCompetition(cupId);
            if (!cup) continue;
            ContinentalClub club;
            club.clubId = static_cast<uint16_t>(std::stoul(fields[2]));
            club.nationId = static_cast<uint16_t>(std::stoul(fields[3]));
            club.strength = std::stod(fields[4]);
            club.reputation = std::stoi(fields[5]);
            club.seed = std::stoi(fields[6]);
            club.pot = std::stoi(fields[7]);
            club.tier = std::stoi(fields[8]);
            club.userClub = fields[9] == "1";
            club.name = unescapeField(fields[10]);
            cup->teams.push_back(club);
        } else if (tag == "GROUP" && fields.size() >= 3) {
            const int cupId = std::stoi(fields[1]);
            ContinentalCupCompetition* cup = manager.findCompetition(cupId);
            if (!cup) continue;
            const int index = std::stoi(fields[2]);
            const std::vector<uint16_t> ids = splitIds(fields[3]);
            if (static_cast<int>(cup->groupTeams.size()) <= index) {
                cup->groupTeams.resize(static_cast<std::size_t>(index) + 1);
            }
            cup->groupTeams[static_cast<std::size_t>(index)] = ids;
        } else if (tag == "QUAL" && fields.size() >= 2) {
            const int cupId = std::stoi(fields[1]);
            ContinentalCupCompetition* cup = manager.findCompetition(cupId);
            if (!cup) continue;
            cup->qualified = splitIds(fields[2]);
        } else if (tag == "FIX" && fields.size() >= 16) {
            const int cupId = std::stoi(fields[1]);
            ContinentalCupCompetition* cup = manager.findCompetition(cupId);
            if (!cup) continue;
            ContinentalCupFixture fixture;
            fixture.id = std::stoi(fields[2]);
            fixture.stage = std::stoi(fields[3]);
            fixture.round = std::stoi(fields[4]);
            fixture.week = std::stoi(fields[5]);
            fixture.date = unescapeField(fields[6]);
            fixture.group = std::stoi(fields[7]);
            fixture.home = static_cast<uint16_t>(std::stoul(fields[8]));
            fixture.away = static_cast<uint16_t>(std::stoul(fields[9]));
            fixture.homeGoals = std::stoi(fields[10]);
            fixture.awayGoals = std::stoi(fields[11]);
            fixture.homePens = std::stoi(fields[12]);
            fixture.awayPens = std::stoi(fields[13]);
            fixture.played = fields[14] == "1";
            fixture.leg = std::stoi(fields[15]);
            cup->fixtures.push_back(fixture);
        }
    }
    return manager;
}

} // namespace fcm
