#include "nationalteam.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_NATIONAL_V1";
constexpr int kWeeksPerYear = 46;
constexpr int kDefaultSquadLimit = 23;
constexpr int kMaxSquadLimit = 26;
constexpr int kInternationalWeekOne = 11;
constexpr int kInternationalWeekTwo = 31;
constexpr int kFatiguePerInternationalMatch = 14;
constexpr int kFatigueRecoveryPerWeek = 4;
constexpr int kUnhappinessPerWeekUncalled = 2;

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
        if (line[i] == '\\' && i + 1 < line.size()) {
            current += line[i++];
        }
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

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseUint64(const std::string& text, uint64_t& value) {
    unsigned long long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof()) return false;
    value = parsed;
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "0") {
        value = false;
        return true;
    }
    if (text == "1") {
        value = true;
        return true;
    }
    return false;
}

std::string positionKey(NationalPosition position) {
    switch (position) {
    case NationalPosition::Goalkeeper: return "GOL";
    case NationalPosition::Defender: return "DEF";
    case NationalPosition::Midfielder: return "MEI";
    case NationalPosition::Forward: return "ATA";
    }
    return "MEI";
}

std::string positionFullName(NationalPosition position) {
    switch (position) {
    case NationalPosition::Goalkeeper: return "Goleiro";
    case NationalPosition::Defender: return "Defensor";
    case NationalPosition::Midfielder: return "Meia";
    case NationalPosition::Forward: return "Atacante";
    }
    return "Meia";
}

int positionRequired(NationalPosition position) {
    switch (position) {
    case NationalPosition::Goalkeeper: return 3;
    case NationalPosition::Defender: return 7;
    case NationalPosition::Midfielder: return 7;
    case NationalPosition::Forward: return 6;
    }
    return 7;
}

} // namespace

const char* nationalPositionName(NationalPosition position) noexcept {
    switch (position) {
    case NationalPosition::Goalkeeper: return "Goleiro";
    case NationalPosition::Defender: return "Defensor";
    case NationalPosition::Midfielder: return "Meia";
    case NationalPosition::Forward: return "Atacante";
    }
    return "Meia";
}

NationalPosition nationalPositionOf(PlayerPosition position) noexcept {
    switch (position) {
    case PlayerPosition::Goalkeeper:
        return NationalPosition::Goalkeeper;
    case PlayerPosition::CenterBack:
    case PlayerPosition::LeftBack:
    case PlayerPosition::RightBack:
        return NationalPosition::Defender;
    case PlayerPosition::CenterForward:
    case PlayerPosition::Striker:
    case PlayerPosition::RightWinger:
        return NationalPosition::Forward;
    default:
        return NationalPosition::Midfielder;
    }
}

uint32_t NationalTeamSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int NationalTeamSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

const NationalPlayer* NationalTeamSystem::findPlayer(uint16_t playerId) const {
    const auto it = playerIndex_.find(playerId);
    if (it == playerIndex_.end()) return nullptr;
    return &players_[it->second];
}

NationalPlayer* NationalTeamSystem::findPlayer(uint16_t playerId) {
    const auto it = playerIndex_.find(playerId);
    if (it == playerIndex_.end()) return nullptr;
    return &players_[it->second];
}

const NationalTeam* NationalTeamSystem::findTeam(uint16_t nationId) const {
    const auto it = teamIndex_.find(nationId);
    if (it == teamIndex_.end()) return nullptr;
    return &teams_[it->second];
}

NationalTeam* NationalTeamSystem::findTeam(uint16_t nationId) {
    const auto it = teamIndex_.find(nationId);
    if (it == teamIndex_.end()) return nullptr;
    return &teams_[it->second];
}

const NationalTeam* NationalTeamSystem::teamForNation(uint16_t nationId) const {
    return findTeam(nationId);
}

int NationalTeamSystem::teamRating(uint16_t nationId) const {
    std::vector<int> ratings;
    for (const NationalPlayer& player : players_) {
        const uint16_t playerNation = player.nationId != 0 ? player.nationId : 0;
        if (playerNation != nationId) continue;
        ratings.push_back(player.rating);
    }
    if (ratings.empty()) return 50;
    std::sort(ratings.begin(), ratings.end(), std::greater<int>());
    const std::size_t used = std::min<std::size_t>(ratings.size(), 18);
    int sum = 0;
    for (std::size_t i = 0; i < used; ++i) sum += ratings[i];
    return sum / static_cast<int>(used);
}

void NationalTeamSystem::buildTeams() {
    teams_.clear();
    teamIndex_.clear();

    std::vector<uint16_t> nationIds;
    for (const NationalClub& club : clubs_) {
        if (club.nationId == 0) continue;
        if (std::find(nationIds.begin(), nationIds.end(), club.nationId) == nationIds.end()) {
            nationIds.push_back(club.nationId);
        }
    }
    for (const NationalPlayer& player : players_) {
        if (player.nationId == 0) continue;
        if (std::find(nationIds.begin(), nationIds.end(), player.nationId) == nationIds.end()) {
            nationIds.push_back(player.nationId);
        }
    }
    std::sort(nationIds.begin(), nationIds.end());

    for (const uint16_t nationId : nationIds) {
        NationalTeam team;
        team.nationId = nationId;
        team.nationName = "Selecao " + std::to_string(nationId);
        team.rating = teamRating(nationId);
        team.squadLimit = kDefaultSquadLimit;
        // Selecionador deterministico por selecao.
        const int skillRoll = rng_.range(35, 75);
        team.coachSkill = std::clamp(skillRoll + (team.rating - 60) / 4, 20, 95);
        team.coachName = "Selecionador de " + team.nationName;
        teamIndex_[nationId] = teams_.size();
        teams_.push_back(std::move(team));
    }
}

void NationalTeamSystem::initialize(const std::vector<NationalClub>& clubs,
                                     uint16_t userClubId,
                                     uint32_t seed,
                                     int currentWeek) {
    clubs_ = clubs;
    players_.clear();
    playerIndex_.clear();
    playerStates_.clear();
    teams_.clear();
    teamIndex_.clear();
    windows_.clear();
    matches_.clear();
    seed_ = seed ? seed : 1;
    currentWeek_ = std::max(1, currentWeek);
    nextMatchId_ = 1;
    clubMorale_ = 50;
    clubLove_ = 50;
    internationalReputation_ = 50;
    userClubId_ = userClubId;
    userNationId_ = 0;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed_) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const NationalClub& club : clubs_) {
        for (NationalPlayer player : club.players) {
            if (player.id == 0) continue;
            if (playerIndex_.find(player.id) != playerIndex_.end()) continue;
            if (player.clubId == 0) player.clubId = club.id;
            if (player.clubName.empty()) player.clubName = club.name;
            if (player.nationId == 0) player.nationId = club.nationId;
            player.group = nationalPositionOf(player.position);
            playerIndex_[player.id] = players_.size();
            players_.push_back(std::move(player));
        }
    }

    buildTeams();

    for (const NationalClub& club : clubs_) {
        if (club.id != userClubId_) continue;
        userNationId_ = club.nationId;
        break;
    }
    if (userNationId_ == 0) {
        for (const NationalPlayer& player : players_) {
            if (player.clubId == userClubId_) {
                userNationId_ = player.nationId;
                break;
            }
        }
    }

    const int year = (currentWeek_ - 1) / kWeeksPerYear + 1;
    scheduleYear(year);
    scheduleYear(year + 1);
}

void NationalTeamSystem::setUserClub(uint16_t clubId) {
    if (clubId == userClubId_) return;
    userClubId_ = clubId;
    userNationId_ = 0;
    for (const NationalClub& club : clubs_) {
        if (club.id != clubId) continue;
        userNationId_ = club.nationId;
        break;
    }
    if (userNationId_ == 0) {
        for (const NationalPlayer& player : players_) {
            if (player.clubId == clubId) {
                userNationId_ = player.nationId;
                break;
            }
        }
    }
    // As convocacoes do clube anterior nao valem para o novo clube.
    for (NationalTeam& team : teams_) {
        team.callUps.clear();
        team.reserves.clear();
    }
}

bool NationalTeamSystem::setCoach(uint16_t nationId, const std::string& name, int skill) {
    NationalTeam* team = findTeam(nationId);
    if (!team) return false;
    team->coachName = name;
    team->coachSkill = std::clamp(skill, 0, 100);
    return true;
}

bool NationalTeamSystem::setNationName(uint16_t nationId, const std::string& name) {
    NationalTeam* team = findTeam(nationId);
    if (!team || name.empty()) return false;
    team->nationName = name;
    for (InternationalMatch& match : matches_) {
        if (match.nationId == nationId) match.nationName = name;
        if (match.opponentNationId == nationId) match.opponentName = name;
    }
    return true;
}

std::vector<NationalPlayer> NationalTeamSystem::candidatesForNation(uint16_t nationId) const {
    std::vector<NationalPlayer> result;
    if (nationId == 0) return result;
    for (const NationalPlayer& player : players_) {
        if (player.nationId != nationId) continue;
        result.push_back(player);
    }
    std::sort(result.begin(), result.end(), [](const NationalPlayer& a, const NationalPlayer& b) {
        if (a.rating != b.rating) return a.rating > b.rating;
        return a.id < b.id;
    });
    return result;
}

std::vector<NationalPlayer> NationalTeamSystem::userCandidates() const {
    std::vector<NationalPlayer> result;
    const uint16_t nationId = userNationId_;
    for (const NationalPlayer& player : players_) {
        if (player.clubId != userClubId_) continue;
        if (nationId != 0 && player.nationId != nationId) continue;
        result.push_back(player);
    }
    std::sort(result.begin(), result.end(), [](const NationalPlayer& a, const NationalPlayer& b) {
        if (a.rating != b.rating) return a.rating > b.rating;
        return a.id < b.id;
    });
    return result;
}

bool NationalTeamSystem::callUp(uint16_t playerId) {
    const NationalPlayer* player = findPlayer(playerId);
    if (!player) return false;
    if (player->clubId != userClubId_) return false;
    if (player->nationId == 0) return false;
    // O jogador so pode ser convocado se a selecao do seu pais existir.
    NationalTeam* team = findTeam(player->nationId);
    if (!team) return false;

    for (const NationalCallUp& callUp : team->callUps) {
        if (callUp.playerId == playerId) return false;
    }
    for (const NationalCallUp& reserve : team->reserves) {
        if (reserve.playerId == playerId) return false;
    }

    NationalCallUp entry;
    entry.playerId = player->id;
    entry.playerName = player->name;
    entry.clubName = player->clubName;
    entry.clubId = player->clubId;
    entry.nationId = player->nationId;
    entry.rating = player->rating;
    entry.position = player->group;
    entry.weekCalled = currentWeek_;
    const auto stateIt = playerStates_.find(playerId);
    if (stateIt != playerStates_.end()) entry.fatigue = stateIt->second.fatigue;

    if (static_cast<int>(team->callUps.size()) < team->squadLimit) {
        team->callUps.push_back(std::move(entry));
    } else {
        team->reserves.push_back(std::move(entry));
    }
    PlayerState& state = playerStates_[playerId];
    state.unhappiness = std::max(0, state.unhappiness - 5);
    return true;
}

bool NationalTeamSystem::releasePlayer(uint16_t playerId) {
    bool released = false;
    for (NationalTeam& team : teams_) {
        auto callIt = std::find_if(team.callUps.begin(), team.callUps.end(),
                                   [playerId](const NationalCallUp& c) { return c.playerId == playerId; });
        if (callIt != team.callUps.end()) {
            team.callUps.erase(callIt);
            released = true;
        }
        auto reserveIt = std::find_if(team.reserves.begin(), team.reserves.end(),
                                      [playerId](const NationalCallUp& c) { return c.playerId == playerId; });
        if (reserveIt != team.reserves.end()) {
            team.reserves.erase(reserveIt);
            released = true;
        }
    }
    if (released) {
        PlayerState& state = playerStates_[playerId];
        state.unhappiness = std::min(100, state.unhappiness + 10);
        clubLove_ = std::max(0, clubLove_ - 1);
    }
    return released;
}

bool NationalTeamSystem::isCalledUp(uint16_t playerId) const {
    for (const NationalTeam& team : teams_) {
        for (const NationalCallUp& entry : team.callUps) {
            if (entry.playerId == playerId) return true;
        }
        for (const NationalCallUp& entry : team.reserves) {
            if (entry.playerId == playerId) return true;
        }
    }
    return false;
}

std::vector<NationalCallUp> NationalTeamSystem::callUps() const {
    return callUpsForNation(userNationId_);
}

std::vector<NationalCallUp> NationalTeamSystem::reserves() const {
    const NationalTeam* team = findTeam(userNationId_);
    if (!team) return {};
    std::vector<NationalCallUp> result = team->reserves;
    for (NationalCallUp& reserve : result) reserve.fatigue = playerFatigue(reserve.playerId);
    return result;
}

std::vector<NationalCallUp> NationalTeamSystem::callUpsForNation(uint16_t nationId) const {
    const NationalTeam* team = findTeam(nationId);
    if (!team) return {};
    std::vector<NationalCallUp> result = team->callUps;
    for (NationalCallUp& callUp : result) callUp.fatigue = playerFatigue(callUp.playerId);
    return result;
}

std::vector<NationalCallUp> NationalTeamSystem::userClubCallUps() const {
    std::vector<NationalCallUp> result;
    for (const NationalTeam& team : teams_) {
        for (const NationalCallUp& callUp : team.callUps) {
            if (callUp.clubId != userClubId_) continue;
            NationalCallUp entry = callUp;
            entry.fatigue = playerFatigue(callUp.playerId);
            result.push_back(std::move(entry));
        }
    }
    std::sort(result.begin(), result.end(), [](const NationalCallUp& a, const NationalCallUp& b) {
        return a.playerId < b.playerId;
    });
    return result;
}

std::vector<PositionRequirement> NationalTeamSystem::positionRequirements(uint16_t nationId) const {
    std::vector<PositionRequirement> requirements;
    const NationalTeam* team = findTeam(nationId);
    const NationalPosition groups[] = {NationalPosition::Goalkeeper, NationalPosition::Defender,
                                       NationalPosition::Midfielder, NationalPosition::Forward};
    for (const NationalPosition group : groups) {
        PositionRequirement requirement;
        requirement.position = group;
        requirement.required = positionRequired(group);
        requirement.count = 0;
        if (team) {
            for (const NationalCallUp& callUp : team->callUps) {
                if (callUp.position == group) ++requirement.count;
            }
        }
        requirements.push_back(requirement);
    }
    return requirements;
}

bool NationalTeamSystem::positionRequirementsMet(uint16_t nationId) const {
    for (const PositionRequirement& requirement : positionRequirements(nationId)) {
        if (requirement.count < requirement.required) return false;
    }
    return true;
}

int NationalTeamSystem::squadLimit() const {
    const NationalTeam* team = findTeam(userNationId_);
    return team ? team->squadLimit : kDefaultSquadLimit;
}

void NationalTeamSystem::setSquadLimit(int limit) {
    NationalTeam* team = findTeam(userNationId_);
    if (!team) return;
    team->squadLimit = std::clamp(limit, 1, kMaxSquadLimit);
}

int NationalTeamSystem::windowWeekOfYear(int index) {
    return index == 0 ? kInternationalWeekOne : kInternationalWeekTwo;
}

void NationalTeamSystem::scheduleFriendly(InternationalWindow& window, int index) {
    if (teams_.size() < 2) return;
    const std::size_t count = teams_.size();
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t home = (i + static_cast<std::size_t>(index)) % count;
        const std::size_t away = (home + 1) % count;
        if (home == away) continue;
        InternationalMatch match;
        match.id = nextMatchId_++;
        match.nationId = teams_[home].nationId;
        match.opponentNationId = teams_[away].nationId;
        match.nationName = teams_[home].nationName;
        match.opponentName = teams_[away].nationName;
        match.kind = InternationalMatchKind::Friendly;
        match.competition = "Amistoso Internacional";
        match.week = window.week;
        match.month = window.month;
        matches_.push_back(std::move(match));
    }
}

void NationalTeamSystem::scheduleTournament(InternationalWindow& window) {
    if (teams_.empty()) return;
    std::vector<const NationalTeam*> ranked;
    for (const NationalTeam& team : teams_) ranked.push_back(&team);
    std::sort(ranked.begin(), ranked.end(), [](const NationalTeam* a, const NationalTeam* b) {
        if (a->rating != b->rating) return a->rating > b->rating;
        return a->nationId < b->nationId;
    });
    const std::size_t participants = std::min<std::size_t>(ranked.size(), 16);
    ranked.resize(participants);

    const std::string competition = window.tournament ? "Copa das Nacoes" : "Eliminatorias";
    // Metodo do circulo: cada rodada emparelha as selecoes de forma
    // cruzada. Usa ate tres rodadas por janela para a tabela de
    // classificacao ter informacao util.
    std::vector<std::size_t> order;
    order.reserve(participants);
    for (std::size_t i = 0; i < participants; ++i) order.push_back(i);
    if (participants % 2 == 1 && !order.empty()) {
        // Folga: a ultima selecao fica de fora desta rodada.
        order.pop_back();
    }
    const std::size_t count = order.size();
    if (count < 2) return;
    constexpr int kTournamentRounds = 3;
    for (int round = 0; round < kTournamentRounds; ++round) {
        for (std::size_t i = 0; i < count / 2; ++i) {
            const std::size_t a = order[i];
            const std::size_t b = order[count - 1 - i];
            if (a == b) continue;
            InternationalMatch match;
            match.id = nextMatchId_++;
            match.nationId = ranked[a]->nationId;
            match.opponentNationId = ranked[b]->nationId;
            match.nationName = ranked[a]->nationName;
            match.opponentName = ranked[b]->nationName;
            match.kind = InternationalMatchKind::Tournament;
            match.competition = competition;
            match.week = window.week;
            match.month = window.month;
            matches_.push_back(std::move(match));
        }
        // Rotaciona os elementos, mantendo o primeiro fixo.
        if (count > 2) {
            const std::size_t last = order.back();
            order.pop_back();
            order.insert(order.begin() + 1, last);
        }
    }
}

void NationalTeamSystem::scheduleYear(int year) {
    const int baseWeek = (year - 1) * kWeeksPerYear;
    for (int index = 0; index < 2; ++index) {
        const int week = baseWeek + windowWeekOfYear(index);
        const bool exists = std::any_of(windows_.begin(), windows_.end(),
                                        [week](const InternationalWindow& w) { return w.week == week; });
        if (exists) continue;
        InternationalWindow window;
        window.week = week;
        window.year = year;
        window.month = ((week - 1) / 4) + 1;
        window.tournament = index == 1;
        window.label = window.tournament ? "Janela Internacional - Copa" : "Janela Internacional - Eliminatorias";
        windows_.push_back(window);
        InternationalWindow& stored = windows_.back();
        scheduleFriendly(stored, index);
        scheduleTournament(stored);
    }
    std::sort(windows_.begin(), windows_.end(),
              [](const InternationalWindow& a, const InternationalWindow& b) { return a.week < b.week; });
}

void NationalTeamSystem::flushInternationalCalendar(int year) {
    const int targetYear = year > 0 ? year : ((currentWeek_ - 1) / kWeeksPerYear + 1);
    windows_.erase(std::remove_if(windows_.begin(), windows_.end(),
                                   [targetYear](const InternationalWindow& w) { return w.year == targetYear; }),
                   windows_.end());
    matches_.erase(std::remove_if(matches_.begin(), matches_.end(),
                                   [targetYear](const InternationalMatch& m) {
                                       return ((m.week - 1) / kWeeksPerYear + 1) == targetYear;
                                   }),
                   matches_.end());
    scheduleYear(targetYear);
    scheduleYear(targetYear + 1);
}

std::vector<InternationalWindow> NationalTeamSystem::internationalWindows() const {
    return windows_;
}

bool NationalTeamSystem::isInternationalWeek(int week) const {
    for (const InternationalWindow& window : windows_) {
        if (window.week == week) return true;
    }
    return false;
}

int NationalTeamSystem::nextInternationalWeek() const {
    int best = -1;
    for (const InternationalWindow& window : windows_) {
        if (window.week < currentWeek_) continue;
        if (best < 0 || window.week < best) best = window.week;
    }
    return best;
}

void NationalTeamSystem::simulateMatch(InternationalMatch& match) {
    const int homeStrength = teamRating(match.nationId);
    const int awayStrength = teamRating(match.opponentNationId);
    const int advantage = homeStrength + 3 - awayStrength;

    int homeGoals = rng_.range(0, 4);
    int awayGoals = rng_.range(0, 3);
    if (advantage > 18) homeGoals += 1;
    if (advantage > 35) homeGoals += 1;
    if (advantage < -18) awayGoals += 1;
    if (advantage < -35) awayGoals += 1;

    match.goalsFor = homeGoals;
    match.goalsAgainst = awayGoals;
    match.played = true;
    match.won = homeGoals > awayGoals;
    match.drawn = homeGoals == awayGoals;
    match.lost = homeGoals < awayGoals;
}

void NationalTeamSystem::applyMatchImpact(const InternationalMatch& match) {
    if (match.nationId != userNationId_ && match.opponentNationId != userNationId_) return;

    const bool userWon = match.nationId == userNationId_ ? match.won : match.lost;
    const bool userLost = match.nationId == userNationId_ ? match.lost : match.won;
    const bool userDrew = match.drawn;

    if (userWon) {
        clubMorale_ = std::min(100, clubMorale_ + 4);
        internationalReputation_ = std::min(100, internationalReputation_ + 3);
        clubLove_ = std::min(100, clubLove_ + 1);
    } else if (userDrew) {
        clubMorale_ = std::min(100, clubMorale_ + 1);
        internationalReputation_ = std::min(100, internationalReputation_ + 1);
    } else if (userLost) {
        clubMorale_ = std::max(0, clubMorale_ - 3);
        internationalReputation_ = std::max(0, internationalReputation_ - 2);
        clubLove_ = std::max(0, clubLove_ - 1);
    }

    // Fadiga e gio de jogo sao aplicados uma vez por janela (em
    // applyWindowFatigue), nao por jogo, para nao contar dobrado.
}

void NationalTeamSystem::applyWindowFatigue(int week) {
    // Vale para todo convocado do clube do usuario, inclusive jogadores
    // estrangeiros convocados por outra selecao.
    for (const NationalTeam& team : teams_) {
        for (const NationalCallUp& callUp : team.callUps) {
            if (callUp.clubId != userClubId_) continue;
            const uint16_t nation = callUp.nationId != 0 ? callUp.nationId : team.nationId;
            bool played = false;
            for (const InternationalMatch& match : matches_) {
                if (match.week != week || !match.played) continue;
                if (match.nationId == nation || match.opponentNationId == nation) {
                    played = true;
                    break;
                }
            }
            if (!played) continue;
            PlayerState& state = playerStates_[callUp.playerId];
            state.fatigue = std::min(100, state.fatigue + kFatiguePerInternationalMatch);
            ++state.caps;
            state.lastDutyWeek = week;
            state.unhappiness = std::max(0, state.unhappiness - 3);
        }
    }
}

void NationalTeamSystem::recoverPlayers() {
    for (auto& entry : playerStates_) {
        entry.second.fatigue = std::max(0, entry.second.fatigue - kFatigueRecoveryPerWeek);
    }
}

void NationalTeamSystem::updateUnhappiness() {
    for (const NationalPlayer& player : players_) {
        if (player.clubId != userClubId_) continue;
        bool called = false;
        for (const NationalTeam& team : teams_) {
            for (const NationalCallUp& entry : team.callUps) {
                if (entry.playerId == player.id) called = true;
            }
        }
        if (called) continue;
        PlayerState& state = playerStates_[player.id];
        state.unhappiness = std::min(100, state.unhappiness + kUnhappinessPerWeekUncalled);
    }
}

void NationalTeamSystem::advanceWeek(int week) {
    if (week < 1) return;
    const bool international = isInternationalWeek(week);
    if (international) {
        for (InternationalMatch& match : matches_) {
            if (match.week != week || match.played) continue;
            simulateMatch(match);
            applyMatchImpact(match);
        }
        applyWindowFatigue(week);
    } else {
        recoverPlayers();
    }
    updateUnhappiness();
    currentWeek_ = week;
}

std::vector<InternationalMatch> NationalTeamSystem::upcomingMatches(int count) const {
    std::vector<InternationalMatch> result;
    for (const InternationalMatch& match : matches_) {
        if (match.played) continue;
        if (match.week < currentWeek_) continue;
        result.push_back(match);
    }
    std::sort(result.begin(), result.end(), [](const InternationalMatch& a, const InternationalMatch& b) {
        if (a.week != b.week) return a.week < b.week;
        return a.id < b.id;
    });
    if (count > 0 && static_cast<int>(result.size()) > count) {
        result.resize(static_cast<std::size_t>(count));
    }
    return result;
}

std::vector<InternationalMatch> NationalTeamSystem::userNationMatches() const {
    std::vector<InternationalMatch> result;
    for (const InternationalMatch& match : matches_) {
        if (match.nationId == userNationId_ || match.opponentNationId == userNationId_) {
            result.push_back(match);
        }
    }
    std::sort(result.begin(), result.end(), [](const InternationalMatch& a, const InternationalMatch& b) {
        if (a.week != b.week) return a.week < b.week;
        return a.id < b.id;
    });
    return result;
}

std::vector<NationalTeamStanding> NationalTeamSystem::tournamentStandings(uint16_t nationId) const {
    std::vector<NationalTeamStanding> table;
    std::string competition;
    int latestWeek = -1;
    for (const InternationalMatch& match : matches_) {
        if (match.kind != InternationalMatchKind::Tournament || !match.played) continue;
        if (match.nationId != nationId && match.opponentNationId != nationId) continue;
        if (match.week > latestWeek) {
            latestWeek = match.week;
            competition = match.competition;
        }
    }
    if (competition.empty()) return table;

    for (const InternationalMatch& match : matches_) {
        if (match.kind != InternationalMatchKind::Tournament) continue;
        if (match.competition != competition || !match.played) continue;
        auto ensure = [&table, &competition](uint16_t id, const std::string& name) -> NationalTeamStanding& {
            for (NationalTeamStanding& row : table) {
                if (row.nationId == id) return row;
            }
            NationalTeamStanding row;
            row.nationId = id;
            row.nationName = name;
            table.push_back(row);
            return table.back();
        };
        NationalTeamStanding& home = ensure(match.nationId, match.nationName);
        NationalTeamStanding& away = ensure(match.opponentNationId, match.opponentName);
        ++home.played;
        ++away.played;
        home.goalsFor += match.goalsFor;
        home.goalsAgainst += match.goalsAgainst;
        away.goalsFor += match.goalsAgainst;
        away.goalsAgainst += match.goalsFor;
        if (match.won) {
            ++home.won;
            ++away.lost;
            home.points += 3;
        } else if (match.lost) {
            ++away.won;
            ++home.lost;
            away.points += 3;
        } else {
            ++home.drawn;
            ++away.drawn;
            ++home.points;
            ++away.points;
        }
    }
    std::sort(table.begin(), table.end(), [](const NationalTeamStanding& a, const NationalTeamStanding& b) {
        if (a.points != b.points) return a.points > b.points;
        const int aGd = a.goalsFor - a.goalsAgainst;
        const int bGd = b.goalsFor - b.goalsAgainst;
        if (aGd != bGd) return aGd > bGd;
        if (a.goalsFor != b.goalsFor) return a.goalsFor > b.goalsFor;
        return a.nationId < b.nationId;
    });
    return table;
}

bool NationalTeamSystem::isPlayerOnInternationalDuty(uint16_t playerId) const {
    uint16_t dutyNation = 0;
    for (const NationalTeam& team : teams_) {
        for (const NationalCallUp& entry : team.callUps) {
            if (entry.playerId != playerId) continue;
            dutyNation = entry.nationId != 0 ? entry.nationId : team.nationId;
        }
    }
    if (dutyNation == 0) return false;
    // O jogador fica fora do clube na semana em que a sua selecao joga.
    for (const InternationalMatch& match : matches_) {
        if (match.week != currentWeek_) continue;
        if (match.nationId != dutyNation && match.opponentNationId != dutyNation) continue;
        return true;
    }
    // Semana seguinte a uma partida internacional: retorno ao clube, ainda
    // com a fadiga acumulada.
    const auto it = playerStates_.find(playerId);
    if (it != playerStates_.end() && it->second.lastDutyWeek > 0 &&
        it->second.lastDutyWeek + 1 == currentWeek_) {
        return true;
    }
    return false;
}

bool NationalTeamSystem::playerAvailableForClub(uint16_t playerId) const {
    return !isPlayerOnInternationalDuty(playerId);
}

int NationalTeamSystem::playerFatigue(uint16_t playerId) const {
    const auto it = playerStates_.find(playerId);
    return it == playerStates_.end() ? 0 : it->second.fatigue;
}

int NationalTeamSystem::playerUnhappiness(uint16_t playerId) const {
    const auto it = playerStates_.find(playerId);
    return it == playerStates_.end() ? 0 : it->second.unhappiness;
}

std::vector<std::string> NationalTeamSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Selecoes nacionais");
    lines.push_back("Selecoes disponiveis: " + std::to_string(teams_.size()) +
                    "; nacao do usuario: " + std::to_string(userNationId_));
    lines.push_back("Moral do clube: " + std::to_string(clubMorale_) +
                    "; amor do clube: " + std::to_string(clubLove_) +
                    "; reputacao internacional: " + std::to_string(internationalReputation_));

    const NationalTeam* team = findTeam(userNationId_);
    if (team) {
        lines.push_back("Selecao " + team->nationName + " - tecnico: " + team->coachName +
                        " (habilidade " + std::to_string(team->coachSkill) +
                        "), rating " + std::to_string(team->rating));
        lines.push_back("Convocados: " + std::to_string(team->callUps.size()) + "/" +
                        std::to_string(team->squadLimit) + "; reservas: " +
                        std::to_string(team->reserves.size()));
        for (const PositionRequirement& requirement : positionRequirements(userNationId_)) {
            lines.push_back("  " + positionFullName(requirement.position) + ": " +
                            std::to_string(requirement.count) + "/" +
                            std::to_string(requirement.required) + " (" +
                            positionKey(requirement.position) + ")");
        }
        for (const NationalCallUp& callUp : team->callUps) {
            lines.push_back("  Convocado: " + callUp.playerName + " (" +
                            nationalPositionName(callUp.position) + ", rating " +
                            std::to_string(callUp.rating) + ", fadiga " +
                            std::to_string(callUp.fatigue) + ")");
        }
        for (const NationalCallUp& reserve : team->reserves) {
            lines.push_back("  Reserva: " + reserve.playerName + " (" +
                            nationalPositionName(reserve.position) + ", rating " +
                            std::to_string(reserve.rating) + ")");
        }
    } else {
        lines.push_back("Sem selecao para o pais do clube do usuario.");
    }

    std::vector<std::pair<int, std::string>> unhappy;
    for (const NationalPlayer& player : players_) {
        if (player.clubId != userClubId_) continue;
        const int value = playerUnhappiness(player.id);
        if (value <= 0) continue;
        unhappy.emplace_back(value, player.name);
    }
    std::sort(unhappy.begin(), unhappy.end(), std::greater<std::pair<int, std::string>>());
    for (std::size_t i = 0; i < unhappy.size() && i < 5; ++i) {
        lines.push_back("Insatisfeito por falta de convocacao: " + unhappy[i].second + " (" +
                        std::to_string(unhappy[i].first) + ")");
    }

    const int nextWindow = nextInternationalWeek();
    if (nextWindow > 0) {
        lines.push_back("Proxima janela internacional: semana " + std::to_string(nextWindow));
    } else {
        lines.push_back("Sem janelas internacionais futuras agendadas.");
    }
    for (const InternationalMatch& match : upcomingMatches(5)) {
        lines.push_back("Proximo jogo internacional (semana " + std::to_string(match.week) + "): " +
                        match.nationName + " vs " + match.opponentName + " (" + match.competition + ")");
    }
    return lines;
}

std::string NationalTeamSystem::serialize() const {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "META|" << rng_.state << '|' << seed_ << '|' << currentWeek_ << '|' << nextMatchId_ << '|'
        << userClubId_ << '|' << userNationId_ << '|' << clubMorale_ << '|' << clubLove_ << '|'
        << internationalReputation_ << '\n';
    for (const NationalClub& club : clubs_) {
        out << "CLUB|" << club.id << '|' << escapeField(club.name) << '|' << club.nationId << '\n';
    }
    for (const NationalPlayer& player : players_) {
        const auto stateIt = playerStates_.find(player.id);
        const int fatigue = stateIt == playerStates_.end() ? 0 : stateIt->second.fatigue;
        const int unhappiness = stateIt == playerStates_.end() ? 0 : stateIt->second.unhappiness;
        const int caps = stateIt == playerStates_.end() ? 0 : stateIt->second.caps;
        const int dutyWeek = stateIt == playerStates_.end() ? 0 : stateIt->second.lastDutyWeek;
        out << "PLAYER|" << player.id << '|' << player.clubId << '|' << player.nationId << '|'
            << escapeField(player.name) << '|' << escapeField(player.clubName) << '|' << player.rating << '|'
            << player.age << '|' << static_cast<int>(player.position) << '|'
            << static_cast<int>(player.group) << '|' << fatigue << '|' << unhappiness << '|' << caps << '|'
            << dutyWeek << '\n';
    }
    for (const NationalTeam& team : teams_) {
        out << "TEAM|" << team.nationId << '|' << escapeField(team.nationName) << '|'
            << escapeField(team.coachName) << '|' << team.coachSkill << '|' << team.rating << '|'
            << team.squadLimit << '\n';
        for (const NationalCallUp& callUp : team.callUps) {
            out << "CALL|" << team.nationId << '|' << callUp.playerId << '|' << escapeField(callUp.playerName)
                << '|' << escapeField(callUp.clubName) << '|' << callUp.clubId << '|' << callUp.rating << '|'
                << static_cast<int>(callUp.position) << '|' << callUp.weekCalled << '|' << callUp.fatigue << '|'
                << callUp.nationId << '\n';
        }
        for (const NationalCallUp& reserve : team.reserves) {
            out << "RESERVE|" << team.nationId << '|' << reserve.playerId << '|'
                << escapeField(reserve.playerName) << '|' << escapeField(reserve.clubName) << '|'
                << reserve.clubId << '|' << reserve.rating << '|' << static_cast<int>(reserve.position) << '|'
                << reserve.weekCalled << '|' << reserve.fatigue << '|' << reserve.nationId << '\n';
        }
    }
    for (const InternationalWindow& window : windows_) {
        out << "WINDOW|" << window.week << '|' << window.month << '|' << window.year << '|'
            << (window.tournament ? 1 : 0) << '|' << escapeField(window.label) << '\n';
    }
    for (const InternationalMatch& match : matches_) {
        out << "MATCH|" << match.id << '|' << match.nationId << '|' << match.opponentNationId << '|'
            << escapeField(match.nationName) << '|' << escapeField(match.opponentName) << '|'
            << escapeField(match.competition) << '|' << static_cast<int>(match.kind) << '|' << match.week << '|'
            << match.month << '|' << (match.played ? 1 : 0) << '|' << match.goalsFor << '|'
            << match.goalsAgainst << '|' << (match.won ? 1 : 0) << '|' << (match.drawn ? 1 : 0) << '|'
            << (match.lost ? 1 : 0) << '\n';
    }
    return out.str();
}

NationalTeamSystem NationalTeamSystem::deserialize(const std::string& serialized) {
    NationalTeamSystem system;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        const std::string& tag = fields[0];
        if (tag == "META") {
            if (fields.size() != 10) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int currentWeek = 0;
            int nextMatchId = 0;
            uint16_t userClubId = 0;
            uint16_t userNationId = 0;
            int morale = 0;
            int love = 0;
            int reputation = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], currentWeek) || !parseInt(fields[4], nextMatchId) ||
                !parseUint16(fields[5], userClubId) || !parseUint16(fields[6], userNationId) ||
                !parseInt(fields[7], morale) || !parseInt(fields[8], love) ||
                !parseInt(fields[9], reputation)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.currentWeek_ = currentWeek;
            system.nextMatchId_ = nextMatchId;
            system.userClubId_ = userClubId;
            system.userNationId_ = userNationId;
            system.clubMorale_ = std::clamp(morale, 0, 100);
            system.clubLove_ = std::clamp(love, 0, 100);
            system.internationalReputation_ = std::clamp(reputation, 0, 100);
            sawMeta = true;
        } else if (tag == "CLUB") {
            if (fields.size() != 4) return {};
            NationalClub club;
            if (!parseUint16(fields[1], club.id) || !parseUint16(fields[3], club.nationId)) return {};
            club.name = unescapeField(fields[2]);
            system.clubs_.push_back(std::move(club));
        } else if (tag == "PLAYER") {
            if (fields.size() != 14) return {};
            NationalPlayer player;
            uint16_t id = 0;
            uint16_t clubId = 0;
            uint16_t nationId = 0;
            int rating = 0;
            int age = 0;
            int fine = 0;
            int group = 0;
            int fatigue = 0;
            int unhappiness = 0;
            int caps = 0;
            int dutyWeek = 0;
            if (!parseUint16(fields[1], id) || !parseUint16(fields[2], clubId) ||
                !parseUint16(fields[3], nationId) || !parseInt(fields[6], rating) ||
                !parseInt(fields[7], age) || !parseInt(fields[8], fine) || !parseInt(fields[9], group) ||
                !parseInt(fields[10], fatigue) || !parseInt(fields[11], unhappiness) ||
                !parseInt(fields[12], caps) || !parseInt(fields[13], dutyWeek)) {
                return {};
            }
            player.id = id;
            player.clubId = clubId;
            player.nationId = nationId;
            player.name = unescapeField(fields[4]);
            player.clubName = unescapeField(fields[5]);
            player.rating = rating;
            player.age = age;
            if (fine < 0 || fine > static_cast<int>(PlayerPosition::Striker)) return {};
            player.position = static_cast<PlayerPosition>(fine);
            if (group < 0 || group > static_cast<int>(NationalPosition::Forward)) return {};
            player.group = static_cast<NationalPosition>(group);
            system.playerIndex_[player.id] = system.players_.size();
            system.players_.push_back(std::move(player));
            PlayerState state;
            state.fatigue = std::clamp(fatigue, 0, 100);
            state.unhappiness = std::clamp(unhappiness, 0, 100);
            state.caps = std::max(0, caps);
            state.lastDutyWeek = std::max(0, dutyWeek);
            system.playerStates_[id] = state;
        } else if (tag == "TEAM") {
            if (fields.size() != 7) return {};
            NationalTeam team;
            uint16_t nationId = 0;
            int coachSkill = 0;
            int rating = 0;
            int limit = 0;
            if (!parseUint16(fields[1], nationId) || !parseInt(fields[4], coachSkill) ||
                !parseInt(fields[5], rating) || !parseInt(fields[6], limit)) {
                return {};
            }
            team.nationId = nationId;
            team.nationName = unescapeField(fields[2]);
            team.coachName = unescapeField(fields[3]);
            team.coachSkill = std::clamp(coachSkill, 0, 100);
            team.rating = rating;
            team.squadLimit = std::clamp(limit, 1, kMaxSquadLimit);
            system.teamIndex_[nationId] = system.teams_.size();
            system.teams_.push_back(std::move(team));
        } else if (tag == "CALL" || tag == "RESERVE") {
            if (fields.size() != 11) return {};
            uint16_t nationId = 0;
            uint16_t playerId = 0;
            uint16_t clubId = 0;
            int rating = 0;
            int position = 0;
            int weekCalled = 0;
            int fatigue = 0;
            uint16_t playerNation = 0;
            if (!parseUint16(fields[1], nationId) || !parseUint16(fields[2], playerId) ||
                !parseUint16(fields[5], clubId) || !parseInt(fields[6], rating) ||
                !parseInt(fields[7], position) || !parseInt(fields[8], weekCalled) ||
                !parseInt(fields[9], fatigue) || !parseUint16(fields[10], playerNation)) {
                return {};
            }
            if (position < 0 || position > static_cast<int>(NationalPosition::Forward)) return {};
            NationalTeam* team = system.findTeam(nationId);
            if (!team) return {};
            NationalCallUp callUp;
            callUp.playerId = playerId;
            callUp.playerName = unescapeField(fields[3]);
            callUp.clubName = unescapeField(fields[4]);
            callUp.clubId = clubId;
            callUp.rating = rating;
            callUp.position = static_cast<NationalPosition>(position);
            callUp.weekCalled = weekCalled;
            callUp.fatigue = fatigue;
            callUp.nationId = playerNation;
            if (tag == "CALL") {
                team->callUps.push_back(std::move(callUp));
            } else {
                team->reserves.push_back(std::move(callUp));
            }
        } else if (tag == "WINDOW") {
            if (fields.size() != 6) return {};
            InternationalWindow window;
            int week = 0;
            int month = 0;
            int year = 0;
            bool tournament = false;
            if (!parseInt(fields[1], week) || !parseInt(fields[2], month) || !parseInt(fields[3], year) ||
                !parseBool(fields[4], tournament)) {
                return {};
            }
            window.week = week;
            window.month = month;
            window.year = year;
            window.tournament = tournament;
            window.label = unescapeField(fields[5]);
            system.windows_.push_back(std::move(window));
        } else if (tag == "MATCH") {
            if (fields.size() != 16) return {};
            InternationalMatch match;
            int id = 0;
            uint16_t nationId = 0;
            uint16_t opponentId = 0;
            int kind = 0;
            int week = 0;
            int month = 0;
            bool played = false;
            int goalsFor = 0;
            int goalsAgainst = 0;
            bool won = false;
            bool drawn = false;
            bool lost = false;
            if (!parseInt(fields[1], id) || !parseUint16(fields[2], nationId) ||
                !parseUint16(fields[3], opponentId) || !parseInt(fields[7], kind) ||
                !parseInt(fields[8], week) || !parseInt(fields[9], month) || !parseBool(fields[10], played) ||
                !parseInt(fields[11], goalsFor) || !parseInt(fields[12], goalsAgainst) ||
                !parseBool(fields[13], won) || !parseBool(fields[14], drawn) ||
                !parseBool(fields[15], lost)) {
                return {};
            }
            if (kind < 0 || kind > static_cast<int>(InternationalMatchKind::Tournament)) return {};
            match.id = id;
            match.nationId = nationId;
            match.opponentNationId = opponentId;
            match.nationName = unescapeField(fields[4]);
            match.opponentName = unescapeField(fields[5]);
            match.competition = unescapeField(fields[6]);
            match.kind = static_cast<InternationalMatchKind>(kind);
            match.week = week;
            match.month = month;
            match.played = played;
            match.goalsFor = goalsFor;
            match.goalsAgainst = goalsAgainst;
            match.won = won;
            match.drawn = drawn;
            match.lost = lost;
            system.matches_.push_back(std::move(match));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

} // namespace fcm
