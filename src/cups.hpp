#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace fcm {

inline constexpr int kCupGroupCount = 8;
inline constexpr int kCupGroupSize = 4;
inline constexpr int kCupTeamCount = 32;
inline constexpr int kCupGroupStage = 0;

// Continental strength thresholds used to select the teams of each cup.
// When a pool does not contain enough teams above a threshold, the strongest
// remaining clubs fill the vacant places.
inline constexpr double kChampionsLeagueThreshold = 70.0;
inline constexpr double kEuropaLeagueThreshold = 60.0;
inline constexpr double kCopaLibertadoresThreshold = 50.0;

// Faixas da classificação final da liga (posição 1-based) que alimentam cada
// copa. Clubes fora da liga (posição 0) preenchem as vagas restantes por força.
inline constexpr int kChampionsLeagueBandFirst = 1;
inline constexpr int kChampionsLeagueBandLast = 8;
inline constexpr int kEuropaLeagueBandFirst = 9;
inline constexpr int kEuropaLeagueBandLast = 14;
inline constexpr int kCopaLibertadoresBandFirst = 15;
inline constexpr int kCopaLibertadoresBandLast = 20;

enum class CupStage {
    RoundOf32 = 1,
    RoundOf16 = 2,
    QuarterFinal = 3,
    SemiFinal = 4,
    Final = 5,
};

// Formato do mata-mate.
enum class KnockoutFormat {
    SingleLeg, // um jogo por confronto (comportamento histórico)
    TwoLegs,   // ida e volta; desempate pelo saldo agregado
};

struct CupTeam {
    uint16_t clubId{};
    std::string name;
    double strength{};
    int seed{};
};

struct CupFixture {
    int stage{};
    int matchday{};
    int home{};
    int away{};
    int homeGoals{-1};
    int awayGoals{-1};
    bool played{false};
    // 1 = primeira perna, 2 = segunda perna (usado apenas em mata-mate ida e volta).
    int leg{1};
    // Disputa de pênaltis (mata-mate): -1 quando não houve.
    int homePens{-1};
    int awayPens{-1};
};

struct ContinentalCup {
    std::string name;
    std::vector<CupTeam> teams;
    std::vector<CupFixture> fixtures;
    std::vector<uint16_t> qualified;
    // Formato do mata-mate usado por esta copa.
    KnockoutFormat knockoutFormat{KnockoutFormat::SingleLeg};
    // Semente usada no sorteio (reprodutibilidade).
    uint32_t seed{0};
    // Grupos da fase de grupos: índice do grupo -> índices em `teams`.
    std::vector<std::vector<int>> groups;
};

// --- APIs existentes (semântica preservada) ---------------------------------------------

ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams, uint32_t seed);
ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams, uint32_t seed);
ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams, uint32_t seed,
                                     KnockoutFormat format);
ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams, uint32_t seed);

// Returns the fixtures of the stage that follows the current results.
// An empty vector means that the current stage is incomplete or the cup is
// already finished. The returned fixtures are not added to the cup.
std::vector<CupFixture> nextRound(const ContinentalCup& cup);

// Returns the teams advancing from the last completed stage. For a completed
// group stage this is the 16 group qualifiers, ordered in knockout bracket
// pairs; for a knockout stage it is the winners of that stage.
std::vector<uint16_t> cupQualifiers(const ContinentalCup& cup);

// --- APIs aditivas -------------------------------------------------------------------------

// Linha da tabela de um grupo da fase de grupos.
struct CupGroupRow {
    int teamIndex{};
    uint16_t clubId{};
    std::string name;
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int points{};
    int goalsFor{};
    int goalsAgainst{};
    int goalDifference{};
};

// Tabela completa de um grupo (linhas já ordenadas).
struct CupGroup {
    int index{};
    std::vector<CupGroupRow> rows;
};

// Callback que devolve a posição final do clube na liga (1-based) ou 0 quando
// o clube não disputa a liga (ex.: clubes estrangeiros).
using LeaguePositionProvider = std::function<int(uint16_t)>;

// Constrói um provider a partir da classificação final da liga (lista de
// clubIds ordenada da 1ª posição para a última).
LeaguePositionProvider leaguePositionProviderFromOrder(const std::vector<uint16_t>& leagueOrder);

// Classificação de todos os grupos da fase de grupos (vazio se a copa não tem grupos).
std::vector<CupGroup> cupGroupStandings(const ContinentalCup& cup);

// Refaz o sorteio da fase de grupos de uma copa, mantendo participantes,
// formato de mata-mate e semente. Usado quando a participação de um clube
// muda depois da geração da copa.
void redrawCupGroups(ContinentalCup& cup);

// Classificados da fase de grupos (2 por grupo), na ordem do chaveamento.
std::vector<uint16_t> cupGroupQualifiers(const ContinentalCup& cup);

// Sorteio determinístico por cabeça de chave (strength/seed).
std::vector<CupTeam> cupDrawBySeed(const std::vector<CupTeam>& teams, uint32_t seed);

// Sorteio em potes (4 por pote) formando os grupos; devolve os grupos na ordem.
std::vector<std::vector<CupTeam>> cupGroupDraw(const std::vector<CupTeam>& teams, uint32_t seed);

// Copas continentais definidas pela posição final da liga (faixas 1-8 / 9-14 / 15-20).
// Times fora da liga (posição 0) preenchem as vagas restantes por força.
ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams,
                                        uint32_t seed,
                                        const LeaguePositionProvider& leaguePosition);
ContinentalCup generateChampionsLeague(const std::vector<CupTeam>& allTeams,
                                        uint32_t seed,
                                        const LeaguePositionProvider& leaguePosition,
                                        KnockoutFormat format);
ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams,
                                     uint32_t seed,
                                     const LeaguePositionProvider& leaguePosition);
ContinentalCup generateEuropaLeague(const std::vector<CupTeam>& allTeams,
                                     uint32_t seed,
                                     const LeaguePositionProvider& leaguePosition,
                                     KnockoutFormat format);
ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams,
                                         uint32_t seed,
                                         const LeaguePositionProvider& leaguePosition);
ContinentalCup generateCopaLibertadores(const std::vector<CupTeam>& allTeams,
                                         uint32_t seed,
                                         const LeaguePositionProvider& leaguePosition,
                                         KnockoutFormat format);

// As três copas geradas em conjunto: nenhum clube se repete entre as copas.
struct ContinentalCupSet {
    ContinentalCup champions;
    ContinentalCup europa;
    ContinentalCup libertadores;
};

ContinentalCupSet generateContinentalCups(const std::vector<CupTeam>& allTeams,
                                          uint32_t seed,
                                          const LeaguePositionProvider& leaguePosition);
ContinentalCupSet generateContinentalCups(const std::vector<CupTeam>& allTeams,
                                          uint32_t seed,
                                          const LeaguePositionProvider& leaguePosition,
                                          KnockoutFormat format);

// Próxima rodada da copa, com o formato de mata-mate explicitado.
// O formato da copa (cup.knockoutFormat) é usado quando `format` é omitido.
std::vector<CupFixture> nextRound(const ContinentalCup& cup, KnockoutFormat format);

// Próximo turno jogável da copa (rodada da fase de grupos ou perna pendente do
// mata-mate). Não altera a copa.
std::vector<CupFixture> nextCupTurn(const ContinentalCup& cup);

// Simula (de forma determinística) o próximo turno inteiro da copa: todos os
// jogos da rodada de grupos pendente ou da perna pendente do mata-mate.
// Os jogos são marcados como disputados em `cup`.
std::vector<CupFixture> simulateCupTurn(ContinentalCup& cup, uint32_t seed);

} // namespace fcm
