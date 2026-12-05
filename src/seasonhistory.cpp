#include "seasonhistory.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_SEASON_HISTORY_V1";
constexpr int kSerializeVersion = 1;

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

bool parseLongLong(const std::string& text, long long& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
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

std::string trophyIcon(const std::string& competition) {
    std::string normalized = competition;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    if (normalized.find("liga") != std::string::npos ||
        normalized.find("campeonato") != std::string::npos) {
        return "liga";
    }
    if (normalized.find("copa") != std::string::npos ||
        normalized.find("cup") != std::string::npos) {
        return "copa";
    }
    return "trofeu";
}

std::string seasonKey(const SeasonRecord& season) {
    return std::to_string(season.seasonNumber) + '\x1f' + season.clubName;
}

std::string scorerKey(const ScorerRecord& scorer) {
    return scorer.playerName + '\x1f' + std::to_string(scorer.season) + '\x1f' + scorer.clubName;
}

} // namespace

void TrophyCabinet::add(const TrophyRecord& trophy) {
    if (!trophy.won) return;
    const auto found = std::find_if(trophies_.begin(), trophies_.end(), [&](const TrophyRecord& item) {
        return item.competition == trophy.competition && item.year == trophy.year &&
               item.clubName == trophy.clubName;
    });
    if (found != trophies_.end()) {
        *found = trophy;
        return;
    }
    trophies_.push_back(trophy);
}

void TrophyCabinet::clear() {
    trophies_.clear();
}

std::vector<CompetitionTitleCount> TrophyCabinet::countsByCompetition() const {
    std::map<std::string, CompetitionTitleCount> counts;
    for (const TrophyRecord& trophy : trophies_) {
        CompetitionTitleCount& count = counts[trophy.competition];
        count.competition = trophy.competition;
        ++count.titles;
    }
    std::vector<CompetitionTitleCount> result;
    result.reserve(counts.size());
    for (const auto& [name, count] : counts) {
        result.push_back(count);
    }
    std::sort(result.begin(), result.end(), [](const CompetitionTitleCount& a,
                                              const CompetitionTitleCount& b) {
        if (a.titles != b.titles) return a.titles > b.titles;
        return a.competition < b.competition;
    });
    return result;
}

std::vector<TrophySlot> TrophyCabinet::displaySlots(int maxSlots) const {
    std::vector<TrophySlot> slots;
    if (maxSlots <= 0) return slots;
    slots.reserve(static_cast<std::size_t>(maxSlots));
    for (const TrophyRecord& trophy : trophies_) {
        TrophySlot slot;
        slot.competition = trophy.competition;
        slot.year = trophy.year;
        slot.icon = trophyIcon(trophy.competition);
        slot.filled = true;
        slots.push_back(std::move(slot));
        if (static_cast<int>(slots.size()) >= maxSlots) break;
    }
    while (static_cast<int>(slots.size()) < maxSlots) {
        TrophySlot slot;
        slot.icon = "vazio";
        slot.filled = false;
        slots.push_back(std::move(slot));
    }
    return slots;
}

void SeasonHistory::recordSeason(const SeasonRecord& season) {
    const std::string key = seasonKey(season);
    const auto found = std::find_if(seasons_.begin(), seasons_.end(), [&](const SeasonRecord& item) {
        return seasonKey(item) == key;
    });
    if (found != seasons_.end()) {
        *found = season;
        return;
    }
    seasons_.push_back(season);
    std::stable_sort(seasons_.begin(), seasons_.end(), [](const SeasonRecord& a,
                                                         const SeasonRecord& b) {
        if (a.seasonNumber != b.seasonNumber) return a.seasonNumber < b.seasonNumber;
        return a.clubName < b.clubName;
    });
}

void SeasonHistory::recordTrophy(const TrophyRecord& trophy) {
    const auto found = std::find_if(trophies_.begin(), trophies_.end(), [&](const TrophyRecord& item) {
        return item.competition == trophy.competition && item.year == trophy.year &&
               item.clubName == trophy.clubName;
    });
    if (found != trophies_.end()) {
        *found = trophy;
    } else {
        trophies_.push_back(trophy);
    }
    cabinet_.add(trophy);
}

void SeasonHistory::recordScorer(const ScorerRecord& scorer) {
    const std::string key = scorerKey(scorer);
    const auto found = std::find_if(scorers_.begin(), scorers_.end(), [&](const ScorerRecord& item) {
        return scorerKey(item) == key;
    });
    if (found != scorers_.end()) {
        *found = scorer;
        return;
    }
    scorers_.push_back(scorer);
}

void SeasonHistory::recordPlayerMatch(const PlayerMatchRecord& match) {
    if (match.playerName.empty()) return;
    PlayerCareerState& state = players_[match.playerName];
    state.record.playerName = match.playerName;
    state.record.appearances += std::max(0, match.appearances);
    state.record.goals += std::max(0, match.goals);
    state.record.assists += std::max(0, match.assists);
    state.record.yellowCards += std::max(0, match.yellowCards);
    state.record.redCards += std::max(0, match.redCards);
    if (match.averageRating > 0) {
        const int samples = std::max(1, match.appearances);
        state.ratingTotal += static_cast<long long>(match.averageRating) * samples;
        state.ratingSamples += samples;
        state.record.averageRating = static_cast<int>(
            (state.ratingTotal + state.ratingSamples / 2) / state.ratingSamples);
    }
    if (!match.honor.empty() &&
        std::find(state.record.honors.begin(), state.record.honors.end(), match.honor) ==
            state.record.honors.end()) {
        state.record.honors.push_back(match.honor);
    }
}

std::vector<ScorerRecord> SeasonHistory::topScorers(int limit) const {
    if (limit <= 0) return {};
    std::vector<ScorerRecord> result = scorers_;
    std::sort(result.begin(), result.end(), [](const ScorerRecord& a, const ScorerRecord& b) {
        if (a.goals != b.goals) return a.goals > b.goals;
        if (a.appearances != b.appearances) return a.appearances > b.appearances;
        if (a.season != b.season) return a.season > b.season;
        return a.playerName < b.playerName;
    });
    if (static_cast<int>(result.size()) > limit) result.resize(static_cast<std::size_t>(limit));
    return result;
}

const PlayerCareerRecord* SeasonHistory::playerRecord(const std::string& name) const {
    const auto found = players_.find(name);
    if (found == players_.end()) return nullptr;
    return &found->second.record;
}

std::vector<CompetitionTitleCount> SeasonHistory::championships() const {
    std::map<std::string, CompetitionTitleCount> counts;
    for (const TrophyRecord& trophy : trophies_) {
        CompetitionTitleCount& count = counts[trophy.competition];
        count.competition = trophy.competition;
        if (trophy.won) {
            ++count.titles;
        } else {
            ++count.runnerUpFinishes;
        }
    }
    std::vector<CompetitionTitleCount> result;
    result.reserve(counts.size());
    for (const auto& [name, count] : counts) {
        result.push_back(count);
    }
    std::sort(result.begin(), result.end(), [](const CompetitionTitleCount& a,
                                              const CompetitionTitleCount& b) {
        if (a.titles != b.titles) return a.titles > b.titles;
        return a.competition < b.competition;
    });
    return result;
}

std::vector<std::string> SeasonHistory::personalities() const {
    std::vector<std::string> result;
    result.reserve(trophies_.size());
    for (const TrophyRecord& trophy : trophies_) {
        std::string line = trophy.competition + " (" + trophy.year + "): ";
        line += trophy.won ? "campeão" : "vice-campeão";
        if (!trophy.clubName.empty()) line += " - " + trophy.clubName;
        if (!trophy.runnerUp.empty()) line += ", adversário final: " + trophy.runnerUp;
        result.push_back(std::move(line));
    }
    return result;
}

std::vector<ClubMilestone> SeasonHistory::milestones() const {
    std::map<std::string, ClubMilestone> byClub;
    for (const SeasonRecord& season : seasons_) {
        ClubMilestone& milestone = byClub[season.clubName];
        milestone.clubName = season.clubName;
        milestone.matches += std::max(0, season.played);
        milestone.wins += std::max(0, season.won);
        milestone.draws += std::max(0, season.drawn);
        milestone.losses += std::max(0, season.lost);
        milestone.goalsFor += std::max(0, season.goalsFor);
        milestone.goalsAgainst += std::max(0, season.goalsAgainst);
        if (season.leaguePosition > 0) {
            if (milestone.bestLeaguePosition == 0 ||
                season.leaguePosition < milestone.bestLeaguePosition) {
                milestone.bestLeaguePosition = season.leaguePosition;
            }
            if (milestone.worstLeaguePosition == 0 ||
                season.leaguePosition > milestone.worstLeaguePosition) {
                milestone.worstLeaguePosition = season.leaguePosition;
            }
        }
    }
    for (const TrophyRecord& trophy : trophies_) {
        if (!trophy.won) continue;
        ClubMilestone& milestone = byClub[trophy.clubName];
        milestone.clubName = trophy.clubName;
        ++milestone.titles;
    }
    std::vector<ClubMilestone> result;
    result.reserve(byClub.size());
    for (const auto& [name, milestone] : byClub) {
        result.push_back(milestone);
    }
    std::sort(result.begin(), result.end(), [](const ClubMilestone& a, const ClubMilestone& b) {
        return a.clubName < b.clubName;
    });
    return result;
}

std::string SeasonHistory::summary() const {
    std::ostringstream out;
    out << "Histórico do clube (" << seasons_.size() << " temporada(s), "
        << trophies_.size() << " registro(s) de competição)\n";
    for (const ClubMilestone& milestone : milestones()) {
        out << "- " << milestone.clubName << ": " << milestone.matches << " jogo(s), "
            << milestone.wins << " vitória(s), " << milestone.goalsFor << " gol(s), "
            << milestone.titles << " título(s)\n";
        if (milestone.bestLeaguePosition > 0) {
            out << "  Melhor posição: " << milestone.bestLeaguePosition
                << "; pior posição: " << milestone.worstLeaguePosition << "\n";
        }
    }
    const std::vector<ScorerRecord> scorers = topScorers(5);
    if (!scorers.empty()) {
        out << "Principais artilheiros:\n";
        for (const ScorerRecord& scorer : scorers) {
            out << "- " << scorer.playerName << ": " << scorer.goals << " gol(s) em "
                << scorer.appearances << " jogo(s)\n";
        }
    }
    const std::vector<std::string> honors = personalities();
    if (!honors.empty()) {
        out << "Patentes e troféus:\n";
        for (const std::string& honor : honors) out << "- " << honor << "\n";
    }
    return out.str();
}

std::string SeasonHistory::seasonHistorySummary(int lastN) const {
    if (seasons_.empty()) return "Nenhuma temporada registrada no histórico.\n";
    if (lastN <= 0) return "Nenhuma temporada selecionada.\n";
    const std::size_t count = std::min(static_cast<std::size_t>(lastN), seasons_.size());
    const std::size_t start = seasons_.size() - count;
    std::ostringstream out;
    out << "Últimas " << count << " temporada(s):\n";
    for (std::size_t i = start; i < seasons_.size(); ++i) {
        const SeasonRecord& season = seasons_[i];
        out << "- Temporada " << season.seasonNumber;
        if (!season.year.empty()) out << " (" << season.year << ")";
        out << ": " << season.leaguePosition << "º na liga, " << season.leaguePoints
            << " ponto(s), " << season.won << "V " << season.drawn << "E " << season.lost
            << "D, " << season.goalsFor << " gol(s) contra " << season.goalsAgainst << "\n";
        if (!season.managerName.empty()) out << "  Técnico: " << season.managerName << "\n";
    }
    return out.str();
}

std::string SeasonHistory::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << kSerializeVersion << '\n';
    for (const SeasonRecord& season : seasons_) {
        output << "SEASON|" << season.seasonNumber << '|' << escapeField(season.year) << '|'
               << season.leaguePosition << '|' << season.leaguePoints << '|' << season.played << '|'
               << season.won << '|' << season.drawn << '|' << season.lost << '|'
               << season.goalsFor << '|' << season.goalsAgainst << '|'
               << escapeField(season.managerName) << '|' << escapeField(season.clubName) << '\n';
    }
    for (const TrophyRecord& trophy : trophies_) {
        output << "TROPHY|" << escapeField(trophy.competition) << '|' << escapeField(trophy.year)
               << '|' << escapeField(trophy.clubName) << '|' << (trophy.won ? 1 : 0) << '|'
               << trophy.roundsReached << '|' << escapeField(trophy.runnerUp) << '\n';
    }
    for (const ScorerRecord& scorer : scorers_) {
        output << "SCORER|" << escapeField(scorer.playerName) << '|' << scorer.season << '|'
               << escapeField(scorer.clubName) << '|' << scorer.goals << '|'
               << scorer.appearances << '\n';
    }
    for (const auto& [name, state] : players_) {
        output << "PLAYER|" << escapeField(state.record.playerName) << '|'
               << state.record.appearances << '|' << state.record.goals << '|'
               << state.record.assists << '|' << state.record.averageRating << '|'
               << state.record.yellowCards << '|' << state.record.redCards << '|'
               << state.ratingTotal << '|' << state.ratingSamples << '\n';
        for (const std::string& honor : state.record.honors) {
            output << "HONOR|" << escapeField(state.record.playerName) << '|'
                   << escapeField(honor) << '\n';
        }
    }
    return output.str();
}

SeasonHistory SeasonHistory::deserialize(const std::string& serialized) {
    SeasonHistory history;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return history;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 2) return {};
            int version = 0;
            if (!parseInt(fields[1], version) || version != kSerializeVersion) return {};
            sawMeta = true;
        } else if (fields[0] == "SEASON") {
            if (fields.size() != 13) return {};
            SeasonRecord season;
            if (!parseInt(fields[1], season.seasonNumber) ||
                !parseInt(fields[3], season.leaguePosition) ||
                !parseInt(fields[4], season.leaguePoints) || !parseInt(fields[5], season.played) ||
                !parseInt(fields[6], season.won) || !parseInt(fields[7], season.drawn) ||
                !parseInt(fields[8], season.lost) || !parseInt(fields[9], season.goalsFor) ||
                !parseInt(fields[10], season.goalsAgainst)) {
                return {};
            }
            season.year = unescapeField(fields[2]);
            season.managerName = unescapeField(fields[11]);
            season.clubName = unescapeField(fields[12]);
            history.recordSeason(season);
        } else if (fields[0] == "TROPHY") {
            if (fields.size() != 7) return {};
            TrophyRecord trophy;
            bool won = false;
            if (!parseBool(fields[4], won) || !parseInt(fields[5], trophy.roundsReached)) {
                return {};
            }
            trophy.competition = unescapeField(fields[1]);
            trophy.year = unescapeField(fields[2]);
            trophy.clubName = unescapeField(fields[3]);
            trophy.won = won;
            trophy.runnerUp = unescapeField(fields[6]);
            history.recordTrophy(trophy);
        } else if (fields[0] == "SCORER") {
            if (fields.size() != 6) return {};
            ScorerRecord scorer;
            if (!parseInt(fields[2], scorer.season) || !parseInt(fields[4], scorer.goals) ||
                !parseInt(fields[5], scorer.appearances)) {
                return {};
            }
            scorer.playerName = unescapeField(fields[1]);
            scorer.clubName = unescapeField(fields[3]);
            history.recordScorer(scorer);
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 10) return {};
            PlayerCareerState state;
            if (!parseInt(fields[2], state.record.appearances) ||
                !parseInt(fields[3], state.record.goals) || !parseInt(fields[4], state.record.assists) ||
                !parseInt(fields[5], state.record.averageRating) ||
                !parseInt(fields[6], state.record.yellowCards) ||
                !parseInt(fields[7], state.record.redCards) ||
                !parseLongLong(fields[8], state.ratingTotal) ||
                !parseInt(fields[9], state.ratingSamples)) {
                return {};
            }
            state.record.playerName = unescapeField(fields[1]);
            history.players_[state.record.playerName] = state;
        } else if (fields[0] == "HONOR") {
            if (fields.size() != 3) return {};
            const std::string playerName = unescapeField(fields[1]);
            const std::string honor = unescapeField(fields[2]);
            const auto found = history.players_.find(playerName);
            if (found == history.players_.end()) return {};
            found->second.record.honors.push_back(honor);
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return history;
}

} // namespace fcm
