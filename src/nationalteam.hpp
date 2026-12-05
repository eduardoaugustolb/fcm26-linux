#pragma once

// Modulo de selecoes nacionais / convocacoes internacionais.
// Nao depende de src/game.hpp para evitar ciclo de inclusao: o Game
// converte Club/Player para os tipos abaixo na integracao.

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "data.hpp"

namespace fcm {

// Grupo posicional usado nas selecoes.
enum class NationalPosition { Goalkeeper, Defender, Midfielder, Forward };

const char* nationalPositionName(NationalPosition position) noexcept;
// Converte a posicao fina do dataset no grupo posicional da selecao.
NationalPosition nationalPositionOf(PlayerPosition position) noexcept;

// Jogador conhecido pelo modulo (copia leve do Player/Club do Game).
struct NationalPlayer {
    uint16_t id{};
    uint16_t clubId{};
    uint16_t nationId{};  // 0 = usa a nacao do clube
    std::string name;
    std::string clubName;
    int rating{};
    int age{23};
    PlayerPosition position{PlayerPosition::CentralMid};
    NationalPosition group{NationalPosition::Midfielder};
};

// Clube do usuario ou do CSD, usado para montar as selecoes por pais.
struct NationalClub {
    uint16_t id{};
    std::string name;
    uint16_t nationId{};
    std::vector<NationalPlayer> players;
};

enum class InternationalMatchKind { Friendly, Tournament };

struct InternationalMatch {
    int id{};
    uint16_t nationId{};
    uint16_t opponentNationId{};
    std::string nationName;
    std::string opponentName;
    std::string competition;
    InternationalMatchKind kind{InternationalMatchKind::Friendly};
    int week{};
    int month{};
    bool played{false};
    int goalsFor{};
    int goalsAgainst{};
    bool won{false};
    bool drawn{false};
    bool lost{false};
};

// Janela internacional (duas por ano).
struct InternationalWindow {
    int week{};
    int month{};
    int year{};
    bool tournament{false};
    std::string label;
};

// Convocado da selecao.
struct NationalCallUp {
    uint16_t playerId{};
    std::string playerName;
    std::string clubName;
    uint16_t clubId{};
    uint16_t nationId{};
    int rating{};
    NationalPosition position{NationalPosition::Midfielder};
    int weekCalled{};
    int fatigue{};
};

// Posicao exigida e cobertura atual da selecao.
struct PositionRequirement {
    NationalPosition position{NationalPosition::Midfielder};
    int required{};
    int count{};
};

// Linha da tabela de classificacao de um torneio internacional.
struct NationalTeamStanding {
    uint16_t nationId{};
    std::string nationName;
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int goalsFor{};
    int goalsAgainst{};
    int points{};
};

struct NationalTeam {
    uint16_t nationId{};
    std::string nationName;
    std::string coachName;
    int coachSkill{};
    int rating{};
    int squadLimit{23};
    std::vector<NationalCallUp> callUps;
    std::vector<NationalCallUp> reserves;
};

class NationalTeamSystem {
public:
    void initialize(const std::vector<NationalClub>& clubs,
                    uint16_t userClubId,
                    uint32_t seed,
                    int currentWeek = 1);
    void setUserClub(uint16_t clubId);
    void setCurrentWeek(int week) { currentWeek_ = week; }
    int currentWeek() const { return currentWeek_; }

    // --- Selecoes ----------------------------------------------------------
    const std::vector<NationalTeam>& teams() const { return teams_; }
    const NationalTeam* teamForNation(uint16_t nationId) const;
    std::vector<NationalPlayer> candidatesForNation(uint16_t nationId) const;
    std::vector<NationalPlayer> userCandidates() const;
    bool setCoach(uint16_t nationId, const std::string& name, int skill);
    // Nome do pais exibido na UI (ex.: "Brasil"). Sem nome, usa "Selecao <id>".
    bool setNationName(uint16_t nationId, const std::string& name);

    // --- Convocacoes --------------------------------------------------------
    bool callUp(uint16_t playerId);
    bool releasePlayer(uint16_t playerId);
    bool isCalledUp(uint16_t playerId) const;
    std::vector<NationalCallUp> callUps() const;
    std::vector<NationalCallUp> reserves() const;
    std::vector<NationalCallUp> callUpsForNation(uint16_t nationId) const;
    // Todos os convocados do clube do usuario, qualquer que seja a nacao.
    std::vector<NationalCallUp> userClubCallUps() const;
    std::vector<PositionRequirement> positionRequirements(uint16_t nationId) const;
    bool positionRequirementsMet(uint16_t nationId) const;
    int squadLimit() const;
    void setSquadLimit(int limit);

    // --- Calendario e jogos internacionais ---------------------------------
    void flushInternationalCalendar(int year = 0);
    std::vector<InternationalWindow> internationalWindows() const;
    bool isInternationalWeek(int week) const;
    int nextInternationalWeek() const;
    void advanceWeek(int week);
    const std::vector<InternationalMatch>& matches() const { return matches_; }
    std::vector<InternationalMatch> upcomingMatches(int count = 5) const;
    std::vector<InternationalMatch> userNationMatches() const;
    std::vector<NationalTeamStanding> tournamentStandings(uint16_t nationId) const;

    // --- Consulta pelo Game --------------------------------------------------
    bool isPlayerOnInternationalDuty(uint16_t playerId) const;
    bool playerAvailableForClub(uint16_t playerId) const;
    int playerFatigue(uint16_t playerId) const;
    int playerUnhappiness(uint16_t playerId) const;
    int clubMorale() const { return clubMorale_; }
    int clubLove() const { return clubLove_; }
    int internationalReputation() const { return internationalReputation_; }

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static NationalTeamSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    struct PlayerState {
        int fatigue{};
        int unhappiness{};
        int caps{};
        int lastDutyWeek{};
    };

    std::vector<NationalClub> clubs_;
    std::vector<NationalPlayer> players_;
    std::unordered_map<uint16_t, std::size_t> playerIndex_;
    std::unordered_map<uint16_t, PlayerState> playerStates_;
    std::vector<NationalTeam> teams_;
    std::unordered_map<uint16_t, std::size_t> teamIndex_;
    std::vector<InternationalWindow> windows_;
    std::vector<InternationalMatch> matches_;
    uint16_t userClubId_{};
    uint16_t userNationId_{};
    uint32_t seed_{1};
    int currentWeek_{1};
    int nextMatchId_{1};
    int clubMorale_{50};
    int clubLove_{50};
    int internationalReputation_{50};
    Rng rng_;

    void buildTeams();
    void scheduleYear(int year);
    void scheduleFriendly(InternationalWindow& window, int index);
    void scheduleTournament(InternationalWindow& window);
    void simulateMatch(InternationalMatch& match);
    void applyMatchImpact(const InternationalMatch& match);
    void applyWindowFatigue(int week);
    void recoverPlayers();
    void updateUnhappiness();
    int teamRating(uint16_t nationId) const;
    const NationalPlayer* findPlayer(uint16_t playerId) const;
    NationalPlayer* findPlayer(uint16_t playerId);
    const NationalTeam* findTeam(uint16_t nationId) const;
    NationalTeam* findTeam(uint16_t nationId);
    static int windowWeekOfYear(int index);
};

} // namespace fcm
