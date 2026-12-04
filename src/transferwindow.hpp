#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

enum class WindowPhase {
    PreSeason,
    SeasonFirstHalf,
    WinterBreak,
    SeasonSecondHalf,
    PostSeason,
    OffSeason
};

struct WeekPlan {
    int week{};
    WindowPhase phase{WindowPhase::PreSeason};
    bool transferWindowOpen{false};
    bool fixturesPlayable{false};
    std::string label;
};

class TransferCalendar {
public:
    TransferCalendar() = default;

    // Monta um calendario anual. As semanas sao 1-based. Para totalWeeks >= 30,
    // a liga usa o padrao de 38 rodadas (19 no primeiro turno e 19 no segundo).
    // O zero solicita o mesmo padrao de 38 rodadas.
    void initialize(int totalWeeks, uint32_t seed);

    WeekPlan weekPlan(int week) const;
    WindowPhase phaseOf(int week) const;
    bool isTransferWindowOpen(int week) const;
    bool areFixturesPlayable(int week) const;

    // Primeira semana de janela a partir de week (inclusive). Ao terminar o
    // ciclo anual, retorna a primeira semana da proxima edicao.
    int nextWindow(int week) const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static TransferCalendar deserialize(const std::string& serialized);

    int totalWeeks() const { return totalWeeks_; }
    int leagueWeeks() const { return leagueWeeks_; }
    uint32_t seed() const { return seed_; }
    const std::vector<WeekPlan>& plans() const { return plans_; }

private:
    int totalWeeks_{};
    int leagueWeeks_{};
    uint32_t seed_{};
    std::vector<WeekPlan> plans_;
};

} // namespace fcm
