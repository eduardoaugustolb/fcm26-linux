#pragma once

// Modulo de competicoes continentais do FCM26: Super Cup, Winners Cup,
// Conference Cup e Champions Cup (Liga dos Campeoes).
//
// O modulo e autocontido: nao depende de Game, match.cpp ou de qualquer
// biblioteca externa. Os participantes sao Clubs reais do CSD (informados
// pelo Game com id, nome, pais e forca), o sorteio usa um RNG deterministico
// proprio e as partidas sao simuladas internamente (inclusive a disputa de
// penaltis).

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

// Identificador estavel de cada competicao continental.
enum class ContinentalCupId {
    SuperCup = 0,
    WinnersCup = 1,
    ConferenceCup = 2,
    ChampionsCup = 3,
};

// Formato do confronto no mata-mate.
enum class ContinentalCupFormat {
    SingleLeg = 0, // jogo unico (com penaltis em caso de empate)
    TwoLegs = 1,   // ida e volta; desempate por saldo agregado
};

// Situacao atual da competicao.
enum class ContinentalCupStatus {
    NotStarted = 0,
    GroupStage = 1,
    Knockout = 2,
    Finished = 3,
};

// Estagio: 0 = fase de grupos, 1 = 16 avos (32 times), 2 = oitavas,
// 3 = quartas, 4 = semis, 5 = final.
inline constexpr int kContinentalGroupStage = 0;
inline constexpr int kContinentalFinalStage = 5;

// Clube candidato a participar das competicoes continentais.
struct ContinentalClub {
    uint16_t clubId{};
    std::string name;
    uint16_t nationId{};
    double strength{50.0};
    int reputation{50};
    int seed{};    // posicao no sorteio (1 = mais forte)
    int pot{};     // pote do sorteio (1 = mais forte)
    int tier{3};   // forca do pais (1 = potencia continental maxima)
    bool userClub{false};
};

// Confronto de uma competicao continental.
struct ContinentalCupFixture {
    int id{};
    int stage{kContinentalGroupStage};
    int round{};      // rodada dentro do estagio (matchday ou perna)
    int week{};       // semana do calendario
    std::string date; // data formatada (dd/mm/aaaa)
    int group{-1};    // grupo na fase de grupos (-1 no mata-mate)
    uint16_t home{};
    uint16_t away{};
    int homeGoals{-1};
    int awayGoals{-1};
    int homePens{-1};
    int awayPens{-1};
    bool played{false};
    int leg{1};
};

// Linha de tabela (grupo ou classificacao geral).
struct ContinentalCupRow {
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

// Tabela completa de um grupo.
struct ContinentalCupGroup {
    int index{};
    std::string name;
    std::vector<ContinentalCupRow> rows;
};

// Estado completo de uma competicao continental.
struct ContinentalCupCompetition {
    int id{};
    ContinentalCupId type{ContinentalCupId::SuperCup};
    std::string name;
    std::vector<ContinentalClub> teams;
    std::vector<ContinentalCupFixture> fixtures;
    // Grupos da fase de grupos: indice -> clubIds.
    std::vector<std::vector<uint16_t>> groupTeams;
    // Classificados da ultima fase concluida (ordem do chaveamento).
    std::vector<uint16_t> qualified;
    uint16_t champion{};
    bool finished{false};
    ContinentalCupFormat format{ContinentalCupFormat::SingleLeg};
    uint32_t seed{};
    long prizeMoney{};
    int reputationImpact{};
    int currentStage{kContinentalGroupStage};
    int currentRound{};
    int weekCursor{1};
    int nextFixtureId{1};
    ContinentalCupStatus status{ContinentalCupStatus::NotStarted};
};

// Configuracao de montagem de uma competicao continental.
struct ContinentalCupConfig {
    ContinentalCupId type{ContinentalCupId::SuperCup};
    std::string name;
    int teamCount{32};
    bool useGroups{true};
    ContinentalCupFormat format{ContinentalCupFormat::TwoLegs};
    long prizeMoney{};
    int reputationImpact{};
    // Participantes explicitos (campeoes de copas anteriores, por exemplo).
    std::vector<uint16_t> qualified;
};

// Nivel continental do pais (1 = potencia maxima, 4 = fora da Europa).
int continentalNationTier(uint16_t nationId);

// Nome padrao da competicao.
const char* continentalCupName(ContinentalCupId type);

// Gerenciador das quatro competicoes continentais.
class ContinentalCupManager {
public:
    ContinentalCupManager() = default;

    // Cria as quatro competicoes a partir dos clubes reais do CSD.
    // O clube do usuario (userClubId) e sempre incluido em todas elas.
    void initialize(const std::vector<ContinentalClub>& clubs,
                    uint16_t userClubId,
                    uint32_t seed);

    // --- Configuracao (usar antes do inicio das competicoes) ----------------
    void setQualified(ContinentalCupId type, const std::vector<uint16_t>& clubIds);
    void setQualifiedClubs(ContinentalCupId type, const std::vector<ContinentalClub>& clubs);
    void setSuperCupTeams(uint16_t championClub, uint16_t runnerUpClub);
    void setTeamCount(ContinentalCupId type, int teamCount);
    void setFormat(ContinentalCupId type, ContinentalCupFormat format);
    void setPrizeMoney(ContinentalCupId type, long amount);
    void setReputationImpact(ContinentalCupId type, int impact);
    void setStartWeek(int week);
    // Refaz o sorteio da competicao (descarta o andamento anterior).
    void rebuildCup(ContinentalCupId type);

    // --- Simulacao -----------------------------------------------------------
    // Simula a proxima rodada de todas as competicoes. Retorna true se
    // alguma competicao avancou.
    bool advanceWeek();
    // Simula a proxima rodada de uma competicao (grupo ou perna do mata-mate).
    bool advanceRound(int competitionId);

    // --- Consultas ------------------------------------------------------------
    int competitionCount() const { return static_cast<int>(competitions_.size()); }
    const std::vector<ContinentalCupCompetition>& competitions() const { return competitions_; }
    const ContinentalCupCompetition& competition(int competitionId) const;
    ContinentalCupCompetition& competition(int competitionId);

    // Tabela de um grupo. Com groupIndex < 0 devolve a classificacao geral
    // (flatten dos grupos ou tabela consolidada do mata-mate).
    std::vector<ContinentalCupRow> table(int competitionId, int groupIndex = -1) const;
    // Tabelas de todos os grupos da fase de grupos.
    std::vector<ContinentalCupGroup> standings(int competitionId) const;
    // Todos os confrontos ja criados.
    std::vector<ContinentalCupFixture> fixtures(int competitionId) const;
    // Semanaas com jogos (calendario da competicao).
    std::vector<int> rounds(int competitionId) const;
    // Confrontos de uma semana.
    std::vector<ContinentalCupFixture> round(int competitionId, int week) const;
    // Proxima semana com jogos (0 quando a competicao terminou).
    int nextWeek(int competitionId) const;

    uint16_t champion(int competitionId) const;
    bool isFinished(int competitionId) const;
    ContinentalCupStatus status(int competitionId) const;
    std::string statusText(int competitionId) const;

    // Premio total da competicao.
    long prizeMoney(int competitionId) const;
    // Premio conquistado pelo clube do usuario.
    long userPrizeMoney(int competitionId) const;
    // Impacto de reputacao do clube do usuario na competicao.
    int reputationImpact(int competitionId) const;
    int userReputationChange(int competitionId) const;
    // Impacto financeiro do clube do usuario (premio + receitas de participacao).
    long userFinanceImpact(int competitionId) const;

    // Potes do sorteio (1 = pote mais forte).
    std::vector<std::vector<ContinentalClub>> pots(int competitionId) const;

    std::vector<std::string> summary() const;
    std::vector<std::string> summary(int competitionId) const;

    // --- Save ------------------------------------------------------------------
    std::string serialize() const;
    static ContinentalCupManager deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint64_t next();
        int range(int low, int high);
        double unit();
        template <typename T>
        void shuffle(std::vector<T>& values);
    };

    struct Config {
        ContinentalCupId type{ContinentalCupId::SuperCup};
        std::string name;
        int teamCount{32};
        bool useGroups{true};
        ContinentalCupFormat format{ContinentalCupFormat::TwoLegs};
        long prizeMoney{};
        int reputationImpact{};
        std::vector<uint16_t> qualified;
    };

    std::vector<ContinentalClub> clubs_;
    std::vector<Config> configs_;
    std::vector<ContinentalCupCompetition> competitions_;
    uint16_t userClubId_{0};
    uint32_t seed_{1};
    int startWeek_{2};
    uint16_t superCupChampion_{0};
    uint16_t superCupRunnerUp_{0};
    Rng rng_{};

    // Auxiliares internos.
    const Config* configFor(ContinentalCupId type) const;
    Config* configFor(ContinentalCupId type);
    ContinentalCupCompetition* findCompetition(int competitionId);
    const ContinentalCupCompetition* findCompetition(int competitionId) const;
    const ContinentalClub* clubById(const ContinentalCupCompetition& cup, uint16_t clubId) const;
    int seedOf(const ContinentalClub& club) const;
    double adjustedStrength(const ContinentalClub& club) const;

    void buildCup(ContinentalCupId type, const std::vector<uint16_t>& excluded);
    std::vector<ContinentalClub> selectParticipants(const Config& config,
                                                     const std::vector<uint16_t>& excluded) const;
    void assignPots(std::vector<ContinentalClub>& teams, int groupCount) const;
    void drawGroups(ContinentalCupCompetition& cup, int groupCount);
    void buildGroupFixtures(ContinentalCupCompetition& cup);
    void buildKnockoutFixtures(ContinentalCupCompetition& cup,
                                const std::vector<uint16_t>& orderedClubIds,
                                int stage);
    void createNextKnockoutStage(ContinentalCupCompetition& cup);
    void simulateFixture(ContinentalCupCompetition& cup,
                         ContinentalCupFixture& fixture,
                         int fixtureIndex);
    std::vector<ContinentalCupRow> groupRows(const ContinentalCupCompetition& cup, int group) const;
    std::vector<uint16_t> groupQualifiers(const ContinentalCupCompetition& cup) const;
    bool groupStageComplete(const ContinentalCupCompetition& cup) const;
    bool knockoutStageComplete(const ContinentalCupCompetition& cup, int stage) const;
    std::vector<uint16_t> knockoutWinners(const ContinentalCupCompetition& cup, int stage) const;
    uint16_t winnerOfTie(const ContinentalCupCompetition& cup, int stage,
                         uint16_t a, uint16_t b) const;
    int furthestStageOf(const ContinentalCupCompetition& cup, uint16_t clubId) const;
    void updateStatus(ContinentalCupCompetition& cup);
};

} // namespace fcm
