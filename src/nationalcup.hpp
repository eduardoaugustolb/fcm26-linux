#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

enum class NationalCupStage : int {
    First64 = 1,     // 64 -> 32 (apenas em copas com 64 clubes)
    FirstRound = 2,  // 32 -> 16
    RoundOf16 = 3,   // 16 -> 8
    QuarterFinal = 4,
    SemiFinal = 5,
    Final = 6,
};

const char* nationalCupStageLabel(NationalCupStage stage);

// Dados minimos de um clube fornecidos pelo Game (mesmos campos de fcm::Club).
struct NationalCupClub {
    uint16_t clubId{};
    std::string name;
    std::string stadium;
    std::array<std::string, 3> kitColors{};
    uint16_t nationId{};
    double strength{50.0};
};

struct NationalCupOptions {
    std::string name{"Copa Nacional"};
    int teamCount{32};                 // 32 ou 64 (usa o menor numero par de clubes disponivel)
    bool twoLegsEarlyStages{true};     // ida e volta nas fases iniciais
    int calendarStartRound{1};         // rodada 1-based do calendario da temporada
    int totalRounds{38};               // rodadas do calendario da temporada
    long prizeMoney{5000000};
};

struct NationalCupFixture {
    NationalCupStage stage{NationalCupStage::Final};
    int round{};          // rodada 1-based do calendario da temporada
    int leg{1};           // 1 = ida, 2 = volta
    uint16_t home{};
    uint16_t away{};
    int homeGoals{-1};
    int awayGoals{-1};
    int homePens{-1};
    int awayPens{-1};
    bool played{false};
};

struct NationalCupStanding {
    uint16_t clubId{};
    std::string name;
    int stageReached{};
    int played{};
    int won{};
    int drawn{};
    int lost{};
    int goalsFor{};
    int goalsAgainst{};
};

// Copa nacional (FA Cup/Coppa/Copa do Pais). O chaveamento usa a posicao final
// da liga como seed e sorteia dentro de potes. As fases sao disparadas pelo
// calendario da temporada: advanceRound() simula a rodada corrente.
class NationalCup {
public:
    NationalCup() = default;

    // clubs: clubes reais da liga do usuario (id, nome, estádio, cores, país, força).
    // leagueOrder: classificados da liga em ordem final (posição 1-based); usedo como seed.
    // O clube do usuario e sempre inscrito, mesmo se ausente em clubs.
    void initialize(const std::vector<NationalCupClub>& clubs,
                    const NationalCupClub& userClub,
                    const std::vector<uint16_t>& leagueOrder,
                    uint32_t seed,
                    const NationalCupOptions& options = {});

    void setRound(int round);
    void setTotalRounds(int rounds);
    int currentRound() const { return currentRound_; }

    // Simula todos os jogos pendentes da rodada corrente e avança a rodada.
    std::vector<NationalCupFixture> advanceRound();

    std::vector<NationalCupFixture> fixturesForRound(int round) const;
    std::vector<NationalCupFixture> results() const;
    std::vector<NationalCupStanding> standings() const;

    uint16_t champion() const { return championId_; }
    uint16_t runnerUp() const { return runnerUpId_; }
    const NationalCupFixture* finalFixture() const;
    long prizeMoney() const { return options_.prizeMoney; }
    long winnerPrize() const { return options_.prizeMoney; }
    long prizeForClub(uint16_t clubId) const;

    bool userInCup() const;
    bool userEliminated() const { return userEliminated_; }
    bool finished() const { return championId_ != 0; }
    const std::vector<NationalCupClub>& clubs() const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static NationalCup deserialize(const std::string& serialized);

private:
    struct ClubInfo {
        NationalCupClub club;
        int position{}; // posição final na liga (0 = fora da liga)
    };

    struct StageDef {
        NationalCupStage stage{NationalCupStage::Final};
        std::string label;
        int teamsIn{};
        int teamsOut{};
        bool early{};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
        double unit();
    };

    std::vector<ClubInfo> clubs_;
    std::vector<NationalCupClub> clubList_;
    std::vector<StageDef> stages_;
    std::vector<NationalCupFixture> fixtures_;
    std::vector<NationalCupStanding> standings_;
    std::vector<uint16_t> participants_;
    std::vector<uint16_t> eliminated_;
    std::vector<int> turnRounds_;

    NationalCupOptions options_;
    uint32_t seed_{1};
    uint16_t userClubId_{0};
    uint16_t championId_{0};
    uint16_t runnerUpId_{0};
    int stageIndex_{0};
    int currentRound_{1};
    bool userEliminated_{false};

    const NationalCupClub* info(uint16_t clubId) const;
    std::string nameOf(uint16_t clubId) const;
    int positionOf(uint16_t clubId) const;
    bool betterSeed(uint16_t a, uint16_t b) const;
    void buildStages(int teamCount);
    void buildSchedule();
    void createStageFixtures(int stageIndex, const std::vector<uint16_t>& participants);
    int legsFor(const StageDef& stage) const;
    int turnOffsetFor(int stageIndex) const;
    bool stageComplete(int stageIndex) const;
    void completeStage(int stageIndex);
    void simulateFixture(NationalCupFixture& fixture, int fixtureIndex);
    void shootout(const NationalCupFixture& fixture, Rng& rng, int& homePens, int& awayPens);
    void updateStanding(const NationalCupFixture& fixture);
    NationalCupStanding* standingFor(uint16_t clubId);
};

} // namespace fcm
