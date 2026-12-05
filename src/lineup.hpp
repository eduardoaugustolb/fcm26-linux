#pragma once

// Modulo de escalacao manual, formacao e substituicoes.
//
// O modulo e independente de game.hpp para evitar ciclo de inclusao: o Game
// converte os jogadores do elenco (fcm::Player) para LineupPlayer e chama
// esta API.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data.hpp"      // PlayerPosition
#include "training.hpp"  // Position

namespace fcm {

// Slot posicional da formacao. CB e CB2 sao os dois zagueiros centrais; os
// demais nomes seguem o vocabulario do jogo original.
enum class LineupSlot : uint8_t {
    GK = 0,
    LB,
    CB,
    CB2,
    RB,
    DM,
    CM,
    AM,
    LW,
    RW,
    ST,
    Count
};

inline constexpr std::size_t kLineupSlotCount = 11;
inline constexpr std::size_t kLineupBenchSize = 7;
inline constexpr int kMaxSubstitutions = 5;
inline constexpr int kMaxSubstitutionsPerWindow = 3;

// Janelas de substituicao de 15 minutos (1-15, 16-30, ...).
inline constexpr int kSubstitutionWindows = 6;

const char* lineupSlotName(LineupSlot slot) noexcept;
bool isGoalkeeperSlot(LineupSlot slot) noexcept;

// Formacao tática com 11 slots posicionais.
struct LineupFormation {
    std::string name{"4-3-3"};
    std::array<LineupSlot, kLineupSlotCount> slots{
        LineupSlot::GK,
        LineupSlot::LB,
        LineupSlot::CB,
        LineupSlot::CB2,
        LineupSlot::RB,
        LineupSlot::DM,
        LineupSlot::CM,
        LineupSlot::AM,
        LineupSlot::LW,
        LineupSlot::RW,
        LineupSlot::ST};

    static LineupFormation formation433();
    static LineupFormation formation442();
    static LineupFormation formation4231();
    static LineupFormation formation352();
};

// Jogador visto pelo modulo de escalacao.
struct LineupPlayer {
    uint16_t id{};
    std::string name;
    int rating{};
    int form{70};
    int fitness{100};
    int age{23};
    int potential{};
    int minutesLastWeek{};
    bool injured{false};
    Position position{Position::Midfielder};
    PlayerPosition finePosition{PlayerPosition::CentralMid};
};

// Substituicao planejada para o pre-jogo.
struct SubstitutionPlan {
    int minute{60};
    uint16_t playerIn{};
    uint16_t playerOut{};
    std::string reason;
};

// Sugestao automatica de substituicao (cansaco/lesao/minutos).
struct SubstitutionSuggestion {
    uint16_t playerOut{};
    uint16_t playerIn{};
    LineupSlot slot{LineupSlot::GK};
    int priority{};
    std::string reason;
};

// Substituicao efetivamente realizada em partida.
struct MatchSubstitution {
    int minute{};
    uint16_t playerIn{};
    uint16_t playerOut{};
    LineupSlot slot{LineupSlot::GK};
    std::string reason;
};

class LineupSystem {
public:
    void initialize(const std::vector<LineupPlayer>& players, uint32_t seed);

    const LineupFormation& formation() const noexcept { return formation_; }
    void setFormation(const LineupFormation& formation);

    // Escalacao automatica: escolhe o melhor XI para a formacao e completa o
    // banco com 7 reservas. Slots fixados manualmente sao preservados.
    bool autoPick(const std::vector<LineupPlayer>& players);
    bool autoPick(const std::vector<LineupPlayer>& players, bool preserveManual);
    bool autoPick();

    // Escalacao manual.
    bool setLineup(uint16_t playerId, LineupSlot slot);
    bool clearLineup();
    bool swapPositions(LineupSlot a, LineupSlot b);
    bool setBench(uint16_t playerId);
    bool removeFromBench(uint16_t playerId);
    bool setGK(uint16_t playerId);
    void clearManualOverrides();

    // Posse e ordem.
    bool setCaptain(uint16_t playerId);
    bool setViceCaptain(uint16_t playerId);
    uint16_t captain() const noexcept { return captain_; }
    uint16_t viceCaptain() const noexcept { return viceCaptain_; }

    // Consultas para o motor.
    std::vector<uint16_t> startingXI() const;
    std::vector<uint16_t> bench() const;
    bool isSelected(uint16_t playerId) const;
    uint16_t playerAtSlot(LineupSlot slot) const;
    int slotOfPlayer(uint16_t playerId) const;
    int chemistryScore() const;

    // Substituicoes.
    bool planSubstitution(int minute, uint16_t playerIn, uint16_t playerOut,
                          const std::string& reason = {});
    bool cancelSubstitution(uint16_t playerIn);
    std::vector<SubstitutionPlan> substitutionPlan() const;
    std::vector<SubstitutionSuggestion> autoSubstitutionsNeeded(
        const std::vector<LineupPlayer>& players) const;
    bool autoSubstitute(int minute, const std::vector<LineupPlayer>& players);
    bool substitute(int minute, uint16_t playerIn, uint16_t playerOut,
                    const std::string& reason = {});
    bool canSubstitute(int minute, uint16_t playerIn, uint16_t playerOut) const;
    int subsUsed() const noexcept { return static_cast<int>(substitutions_.size()); }
    int subsInWindow(int window) const;
    const std::vector<MatchSubstitution>& substitutions() const noexcept {
        return substitutions_;
    }
    void resetMatchState();

    // Texto e persistencia.
    std::vector<std::string> summary() const;
    std::string serialize() const;
    static LineupSystem deserialize(const std::string& serialized);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::array<uint16_t, kLineupSlotCount> xi_{};
    std::vector<uint16_t> bench_;
    std::array<bool, kLineupSlotCount> locked_{};
    std::vector<LineupPlayer> players_;
    std::vector<SubstitutionPlan> plan_;
    std::vector<MatchSubstitution> substitutions_;
    std::vector<uint16_t> usedSubs_;
    LineupFormation formation_{};
    uint16_t captain_{};
    uint16_t viceCaptain_{};
    uint32_t seed_{1};
    Rng rng_{};

    const LineupPlayer* findPlayer(uint16_t playerId) const;
    LineupPlayer* findPlayer(uint16_t playerId);
    bool knownPlayer(uint16_t playerId) const;
    int slotIndex(LineupSlot slot) const noexcept;
    bool positionCompatible(const LineupPlayer& player, LineupSlot slot) const;
    void removeFromXI(uint16_t playerId);
    bool addToBench(uint16_t playerId);
    bool removeFromBenchInternal(uint16_t playerId);
    bool wasUsedAsSubstitute(uint16_t playerId) const;
    void markUsedAsSubstitute(uint16_t playerId);
    int windowForMinute(int minute) const;
};

} // namespace fcm
