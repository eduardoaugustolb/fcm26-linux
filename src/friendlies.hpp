#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace fcm {

// --- Modelos ---------------------------------------------------------------

// Jogadorreducedo módulo de amistosos. Conversão a partir de Player é feita
// pelo template buildClubs().
struct FriendlyPlayer {
    uint16_t id{};
    std::string name;
    int rating{50};
    int form{70};
};

// Clube reducedo, com a informação mínima necessária para sorteio, fuerza e
// simulação. A conversão a partir de Club é feita pelo template buildClubs().
struct FriendlyClub {
    uint16_t id{};
    std::string name;
    std::string stadium;
    int leagueTier{1};
    std::vector<FriendlyPlayer> players;

    // Overall médio do melhor XI (rating médio dos 11 mais fortes).
    double overall() const;
    // Força de ataque/defesa normalizada (0..1).
    double attack() const;
    double defence() const;
};

struct FriendlyOpponent {
    uint16_t clubId{};
    std::string name;
    std::string stadium;
    int leagueTier{1};
    double strength{};
};

enum class FriendlyVenue {
    Home,
    Away,
    Neutral
};

// Impacto de um amistoso sobre um jogador.
struct FriendlyImpact {
    uint16_t playerId{};
    std::string playerName;
    int minutes{};
    int fatigueAdded{};
    int moraleDelta{};
};

struct FriendlyResult {
    int homeGoals{};
    int awayGoals{};
    int homePossession{};
    int awayPossession{};
    std::vector<FriendlyImpact> homeImpacts;
    std::vector<FriendlyImpact> awayImpacts;
    // Texto no ponto de vista do clube do usuário ("Venceu 2x1").
    std::string summary;
};

struct FriendlyFixture {
    std::string tournamentName;
    std::string date;
    uint16_t homeClubId{};
    uint16_t awayClubId{};
    std::string homeClubName;
    std::string awayClubName;
    std::string homeStadium;
    std::string awayStadium;
    FriendlyVenue venue{FriendlyVenue::Home};
    bool played{false};
    FriendlyResult result;
};

struct FriendlyScheduleOptions {
    int matchCount{4};                    // 4..8
    std::string tournamentName{"Copa de Pré-temporada"};
    std::string startDate{"2026-07-01"};
    std::string endDate{"2026-07-31"};
    int strengthRangeMin{-1};            // -1 = automático (força do usuário - 10)
    int strengthRangeMax{-1};            // -1 = automático (força do usuário + 10)
    bool sameLeagueOnly{true};
    bool alternateVenues{true};
    int matchMinutes{90};
};

// Bloco de férias / training camp da pré-temporada.
struct TrainingCamp {
    bool enabled{false};
    bool activated{false};
    std::string name{"Pouso de Treinamento"};
    std::string startDate;
    std::string endDate;
    int fatigueReduction{20};
    int moraleBoost{5};
};

// --- Sistema ---------------------------------------------------------------

class FriendliesSystem {
public:
    FriendliesSystem() = default;

    void initialize(const std::vector<FriendlyClub>& clubs, uint16_t userClubId, uint32_t seed);
    void setUserClub(uint16_t clubId) { userClubId_ = clubId; }
    uint16_t userClub() const { return userClubId_; }
    uint32_t seed() const { return seed_; }
    const std::vector<FriendlyClub>& clubs() const { return clubs_; }

    // 1. Calendário de pré-temporada.
    bool generatePreseasonSchedule(const FriendlyScheduleOptions& options);
    const std::vector<FriendlyFixture>& fixtures() const { return fixtures_; }
    const FriendlyFixture* nextFriendly() const;
    const FriendlyFixture* fixtureAt(std::size_t index) const;

    // 2. Escolha de adversário.
    std::vector<FriendlyOpponent> drawOpponents(int count,
                                                int minStrength,
                                                int maxStrength,
                                                bool sameLeagueOnly = true) const;
    bool addOpponent(uint16_t clubId, const std::string& date, FriendlyVenue venue);
    bool replaceOpponent(std::size_t fixtureIndex, uint16_t clubId);

    // 3. Simulação.
    bool simulateFriendly(std::size_t fixtureIndex);
    bool simulateNextFriendly();

    // 4. Impacto / sequência de jogos.
    int playerFatigue(uint16_t playerId) const;
    int playerMorale(uint16_t playerId) const;
    int matchesInSequence() const { return matchesInSequence_; }
    int daysSinceLastMatch() const;
    int recoveryDays() const;
    const std::vector<FriendlyImpact>& lastImpacts() const { return lastImpacts_; }

    // Data corrente do calendário (YYYY-MM-DD), usada para recuperação.
    void setCurrentDate(const std::string& date) { currentDate_ = date; }
    const std::string& currentDate() const { return currentDate_; }
    // Avança a data corrente e devolve o número de dias avançados.
    int advanceDays(int days);

    // 5. Férias / training camp.
    void setTrainingCamp(const TrainingCamp& camp) { camp_ = camp; }
    void setTrainingCampEnabled(bool enabled) { camp_.enabled = enabled; }
    const TrainingCamp& trainingCamp() const { return camp_; }
    bool activateTrainingCamp();

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static FriendliesSystem deserialize(const std::string& serialized);

    // Converte clubes "genéricos" (Club/Player do projeto) para o modelo
    // reduzido. Requer em cada clube: id, name, stadium e players; e em cada
    // jogador: id, name, rating, form.
    template <typename ClubContainer>
    static std::vector<FriendlyClub> buildClubs(const ClubContainer& clubs) {
        std::vector<FriendlyClub> result;
        result.reserve(clubs.size());
        for (const auto& club : clubs) {
            FriendlyClub converted;
            converted.id = static_cast<uint16_t>(club.id);
            converted.name = club.name;
            converted.stadium = club.stadium;
            converted.leagueTier = 1;
            converted.players.reserve(club.players.size());
            for (const auto& player : club.players) {
                FriendlyPlayer convertedPlayer;
                convertedPlayer.id = static_cast<uint16_t>(player.id);
                convertedPlayer.name = player.name;
                convertedPlayer.rating = player.rating;
                convertedPlayer.form = player.form;
                converted.players.push_back(std::move(convertedPlayer));
            }
            result.push_back(std::move(converted));
        }
        return result;
    }

    // Igual ao anterior, mas com função externa para determinar a divisão.
    template <typename ClubContainer, typename TierProvider>
    static std::vector<FriendlyClub> buildClubs(const ClubContainer& clubs, TierProvider tierOf) {
        std::vector<FriendlyClub> result = buildClubs(clubs);
        std::size_t index = 0;
        for (FriendlyClub& club : result) {
            club.leagueTier = tierOf(index, club.id);
            ++index;
        }
        return result;
    }

private:
    struct PlayerState {
        int fatigue{};
        int morale{70};
    };

    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
        double unit();
    };

    std::vector<FriendlyClub> clubs_;
    std::vector<FriendlyFixture> fixtures_;
    std::map<uint16_t, PlayerState> playerStates_;
    std::vector<FriendlyImpact> lastImpacts_;
    TrainingCamp camp_;
    mutable Rng rng_;
    uint32_t seed_{1};
    uint16_t userClubId_{};
    int matchesInSequence_{};
    std::string lastMatchDate_;
    std::string currentDate_;

    const FriendlyClub* findClub(uint16_t clubId) const;
    FriendlyClub* findClub(uint16_t clubId);
    PlayerState& stateFor(uint16_t playerId);
    const PlayerState* findState(uint16_t playerId) const;
    void applyImpacts(uint16_t clubId, const std::vector<FriendlyImpact>& impacts);
    std::vector<FriendlyImpact> buildImpacts(const FriendlyClub& club, int moraleBase, int matchMinutes);
};

} // namespace fcm
