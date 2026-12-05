#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

// Classificação final do clube em uma temporada.
struct SeasonRecord {
    int seasonNumber{};
    std::string year;
    int leaguePosition{};
    int leaguePoints{};
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int goalsFor{};
    int goalsAgainst{};
    std::string managerName;
    std::string clubName;
};

// Participação do clube em uma competição de uma temporada.
struct TrophyRecord {
    std::string competition;
    std::string year;
    std::string clubName;
    bool won{};
    int roundsReached{};
    std::string runnerUp;
};

// Artilharia de uma temporada.
struct ScorerRecord {
    std::string playerName;
    int season{};
    std::string clubName;
    int goals{};
    int appearances{};
};

// Carreira acumulada de um jogador no clube.
struct PlayerCareerRecord {
    std::string playerName;
    int appearances{};
    int goals{};
    int assists{};
    int averageRating{};
    int yellowCards{};
    int redCards{};
    std::vector<std::string> honors;
};

// Parcela de estatísticas de jogador somada à carreira.
// appearances representa quantos jogos foram somados no lote; a nota média
// entra ponderada por esse número (mínimo de uma amostra).
struct PlayerMatchRecord {
    std::string playerName;
    int appearances{};
    int goals{};
    int assists{};
    int averageRating{};
    int yellowCards{};
    int redCards{};
    std::string honor;
};

// Títulos conquistados por competição.
struct CompetitionTitleCount {
    std::string competition;
    int titles{};
    int runnerUpFinishes{};
};

// Recordes e totais históricos do clube.
struct ClubMilestone {
    std::string clubName;
    int matches{};
    int wins{};
    int draws{};
    int losses{};
    int goalsFor{};
    int goalsAgainst{};
    int titles{};
    int bestLeaguePosition{};
    int worstLeaguePosition{};
};

// Slot visual da vitrine de troféus.
struct TrophySlot {
    std::string competition;
    std::string year;
    std::string icon;
    bool filled{};
};

// Vitrine de troféus conquistados pelo clube.
class TrophyCabinet {
public:
    TrophyCabinet() = default;

    void add(const TrophyRecord& trophy);
    void clear();

    const std::vector<TrophyRecord>& trophies() const { return trophies_; }
    int total() const { return static_cast<int>(trophies_.size()); }
    std::vector<CompetitionTitleCount> countsByCompetition() const;
    std::vector<TrophySlot> displaySlots(int maxSlots = 12) const;

private:
    std::vector<TrophyRecord> trophies_;
};

// Histórico multi-temporada do clube.
class SeasonHistory {
public:
    SeasonHistory() = default;

    // Registro/atualização por chave (temporada + clube).
    void recordSeason(const SeasonRecord& season);
    void recordTrophy(const TrophyRecord& trophy);
    // Registro/atualização por chave (jogador + temporada + clube).
    void recordScorer(const ScorerRecord& scorer);
    // Soma uma parcela de estatísticas à carreira acumulada do jogador.
    void recordPlayerMatch(const PlayerMatchRecord& match);

    const std::vector<SeasonRecord>& seasonRecords() const { return seasons_; }
    const std::vector<TrophyRecord>& trophies() const { return trophies_; }
    std::vector<ScorerRecord> topScorers(int limit) const;
    const PlayerCareerRecord* playerRecord(const std::string& name) const;
    std::vector<CompetitionTitleCount> championships() const;
    std::vector<std::string> personalities() const;
    std::vector<ClubMilestone> milestones() const;

    std::string summary() const;
    std::string seasonHistorySummary(int lastN) const;

    TrophyCabinet& trophyCabinet() { return cabinet_; }
    const TrophyCabinet& trophyCabinet() const { return cabinet_; }

    std::string serialize() const;
    static SeasonHistory deserialize(const std::string& serialized);

private:
    struct PlayerCareerState {
        PlayerCareerRecord record;
        long long ratingTotal{};
        int ratingSamples{};
    };

    std::vector<SeasonRecord> seasons_;
    std::vector<TrophyRecord> trophies_;
    std::vector<ScorerRecord> scorers_;
    std::unordered_map<std::string, PlayerCareerState> players_;
    TrophyCabinet cabinet_;
};

} // namespace fcm
