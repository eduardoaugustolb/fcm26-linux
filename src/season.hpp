#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace fcm {
namespace season {

struct TeamInfo {
    int id{};
    std::string name;
};

struct Fixture {
    int round{};
    int home{};
    int away{};
    bool played{false};
    int homeGoals{-1};
    int awayGoals{-1};
    // Time que avança no mata-mate após o desempate por sorteio (-1 se não aplicável).
    int tieBreakWinner{-1};
};

struct TableRow {
    int team{};
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int goalsFor{};
    int goalsAgainst{};
    int points{};
    // Saldo de gols (aditivo: preenchido automaticamente em apply()).
    int goalDifference{};
};

// Tabela da liga com ordenação estável.
// Critérios: pontos, saldo de gols, gols marcados e sorteio determinístico.
// O sorteio usa uma semente fixa por padrão (mesma semântica histórica); use
// setTieBreakSeed() ou sortedRows(seed) para varyar a semente de forma aditiva.
class LeagueTable {
public:
    LeagueTable() = default;
    explicit LeagueTable(const std::vector<TeamInfo>& teams);

    void apply(const Fixture& fixture);
    std::vector<TableRow> standings() const;

    // Ordena usando a semente informada no desempate final (sorteio).
    std::vector<TableRow> sortedRows(uint64_t seed) const;
    // Equivalente a standings().
    std::vector<TableRow> sortedRows() const { return standings(); }

    const std::vector<TableRow>& rows() const { return rows_; }

    // Define a semente usada por standings() para o desempate por sorteio.
    void setTieBreakSeed(uint64_t seed);
    uint64_t tieBreakSeed() const { return tieBreakSeed_; }
    bool hasTieBreakSeed() const { return hasTieBreakSeed_; }

private:
    std::vector<TableRow> rows_;
    uint64_t tieBreakSeed_{0};
    bool hasTieBreakSeed_{false};
};

// --- Serializer da tabela -----------------------------------------------------------------

struct TableSerializerOptions {
    std::string title{"Classificação"};
    bool showTitle{true};
    bool showHeader{true};
    int positionColumnWidth{4};
};

// Resolve o nome exibido de um time (lookup opcional).
using TeamNameLookup = std::function<std::string(int)>;

std::string serializeTable(const std::vector<TableRow>& rows,
                           const TeamNameLookup& nameOf,
                           const TableSerializerOptions& options = {});
std::string serializeTable(const std::vector<TableRow>& rows,
                           const TableSerializerOptions& options = {});
std::string serializeTable(const LeagueTable& table,
                           const TeamNameLookup& nameOf,
                           const TableSerializerOptions& options = {});
std::string serializeTable(const LeagueTable& table,
                           const TableSerializerOptions& options = {});

// --- Calendário / prazos ------------------------------------------------------------------

enum class SeasonPhase {
    FirstHalf, // Turno A
    SecondHalf // Turno B
};

std::string seasonPhaseLabel(SeasonPhase phase);

struct SeasonCalendarOptions {
    std::string startDate{"2026-01-24"}; // data ISO (YYYY-MM-DD) da rodada 1
    int daysBetweenRounds{7};
    int midSeasonBreakDays{14}; // folga inserida entre o turno A e o turno B
    std::string firstHalfLabel{"Turno A"};
    std::string secondHalfLabel{"Turno B"};
};

struct SeasonRound {
    int round{};      // 1-based (rótulo "Rodada 5")
    int roundIndex{}; // 0-based (igual a Fixture::round)
    std::string label; // "Rodada 5"
    std::string date;  // "2026-02-28" (data prevista/limite)
    SeasonPhase phase{SeasonPhase::FirstHalf};
    bool returnLeg{false};
    std::vector<Fixture> fixtures;
};

// Monta o calendário completo da temporada (Turno A + Turno B), com data,
// etiqueta e fase por rodada.
std::vector<SeasonRound> buildSeasonCalendar(const std::vector<TeamInfo>& teams,
                                              const SeasonCalendarOptions& options = {});

// Helpers de calendário.
int totalRounds(const std::vector<Fixture>& fixtures);
std::vector<Fixture> fixturesForRound(const std::vector<Fixture>& fixtures, int roundIndex);
// Adiciona dias a uma data ISO (YYYY-MM-DD) e devolve a nova data ISO.
std::string addDaysToDate(const std::string& isoDate, int days);

struct BracketRound {
    std::vector<std::pair<int, int>> ties;
};

std::vector<Fixture> generateRoundRobin(const std::vector<TeamInfo>& teams);
std::vector<BracketRound> generateKnockout(const std::vector<TeamInfo>& teams, int seed);

struct Cup {
    std::string name;
    std::vector<TeamInfo> teams;
    std::vector<Fixture> rounds;
    std::vector<int> qualified;
};

Cup generateCup(const std::string& name, const std::vector<TeamInfo>& participants, int seed);

} // namespace season

// Reexporta no namespace fcm os nomes usados pelo restante do jogo.
// `Cup` fica apenas em fcm::season para não colidir com fcm::Cup (cups.hpp).
using season::BracketRound;
using season::Fixture;
using season::LeagueTable;
using season::SeasonCalendarOptions;
using season::SeasonPhase;
using season::SeasonRound;
using season::TableRow;
using season::TableSerializerOptions;
using season::TeamInfo;
using season::TeamNameLookup;
using season::addDaysToDate;
using season::buildSeasonCalendar;
using season::fixturesForRound;
using season::generateCup;
using season::generateKnockout;
using season::generateRoundRobin;
using season::seasonPhaseLabel;
using season::serializeTable;
using season::totalRounds;

} // namespace fcm
