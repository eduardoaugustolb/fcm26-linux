#include "transferwindow.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr int kStandardLeagueWeeks = 38;
constexpr int kPreSeasonWeeks = 4;
constexpr int kWinterBreakWeeks = 3;
constexpr int kPostSeasonWeeks = 5;
constexpr int kOffSeasonWeeks = 2;

const char* phaseName(WindowPhase phase) {
    switch (phase) {
    case WindowPhase::PreSeason:
        return "PreSeason";
    case WindowPhase::SeasonFirstHalf:
        return "SeasonFirstHalf";
    case WindowPhase::WinterBreak:
        return "WinterBreak";
    case WindowPhase::SeasonSecondHalf:
        return "SeasonSecondHalf";
    case WindowPhase::PostSeason:
        return "PostSeason";
    case WindowPhase::OffSeason:
        return "OffSeason";
    }
    return "OffSeason";
}

bool phaseFromName(const std::string& name, WindowPhase& phase) {
    if (name == "PreSeason") {
        phase = WindowPhase::PreSeason;
    } else if (name == "SeasonFirstHalf") {
        phase = WindowPhase::SeasonFirstHalf;
    } else if (name == "WinterBreak") {
        phase = WindowPhase::WinterBreak;
    } else if (name == "SeasonSecondHalf") {
        phase = WindowPhase::SeasonSecondHalf;
    } else if (name == "PostSeason") {
        phase = WindowPhase::PostSeason;
    } else if (name == "OffSeason") {
        phase = WindowPhase::OffSeason;
    } else {
        return false;
    }
    return true;
}

std::string phaseLabel(WindowPhase phase) {
    switch (phase) {
    case WindowPhase::PreSeason:
        return "Pré-temporada";
    case WindowPhase::SeasonFirstHalf:
        return "Primeira metade";
    case WindowPhase::WinterBreak:
        return "Intervalo de inverno";
    case WindowPhase::SeasonSecondHalf:
        return "Segunda metade";
    case WindowPhase::PostSeason:
        return "Pós-temporada";
    case WindowPhase::OffSeason:
        return "Fora de temporada";
    }
    return "Fora de temporada";
}

void appendPhase(std::vector<WeekPlan>& plans,
                 int count,
                 WindowPhase phase,
                 bool transferWindowOpen,
                 bool fixturesPlayable,
                 const std::string& label) {
    for (int i = 0; i < count; ++i) {
        WeekPlan plan;
        plan.week = static_cast<int>(plans.size()) + 1;
        plan.phase = phase;
        plan.transferWindowOpen = transferWindowOpen;
        plan.fixturesPlayable = fixturesPlayable;
        plan.label = label;
        plans.push_back(std::move(plan));
    }
}

} // namespace

void TransferCalendar::initialize(int totalWeeks, uint32_t seed) {
    plans_.clear();

    if (totalWeeks <= 0) {
        leagueWeeks_ = kStandardLeagueWeeks;
    } else if (totalWeeks >= 30) {
        leagueWeeks_ = kStandardLeagueWeeks;
    } else {
        leagueWeeks_ = std::max(2, totalWeeks);
    }

    const int firstHalfWeeks = (leagueWeeks_ + 1) / 2;
    const int secondHalfWeeks = leagueWeeks_ - firstHalfWeeks;

    appendPhase(plans_, kPreSeasonWeeks, WindowPhase::PreSeason, true, false, "Pré-temporada");
    appendPhase(plans_, firstHalfWeeks, WindowPhase::SeasonFirstHalf, false, true, "Primeira metade");
    // Janela de inverno: aberta durante o intervalo (TransferMarket::IsOpen do
    // original modela janelas explicitas de verao e inverno).
    appendPhase(plans_, kWinterBreakWeeks, WindowPhase::WinterBreak, true, true, "Intervalo de inverno");
    appendPhase(plans_, secondHalfWeeks, WindowPhase::SeasonSecondHalf, false, true, "Segunda metade");
    appendPhase(plans_, kPostSeasonWeeks, WindowPhase::PostSeason, true, true, "Pós-temporada");
    appendPhase(plans_, kOffSeasonWeeks, WindowPhase::OffSeason, false, false, "Fora de temporada");

    totalWeeks_ = static_cast<int>(plans_.size());
    seed_ = seed;
}

WeekPlan TransferCalendar::weekPlan(int week) const {
    if (week < 1 || week > totalWeeks_) return WeekPlan{};
    return plans_[static_cast<std::size_t>(week - 1)];
}

WindowPhase TransferCalendar::phaseOf(int week) const {
    if (week < 1 || week > totalWeeks_) return WindowPhase::OffSeason;
    return plans_[static_cast<std::size_t>(week - 1)].phase;
}

bool TransferCalendar::isTransferWindowOpen(int week) const {
    if (week < 1 || week > totalWeeks_) return false;
    return plans_[static_cast<std::size_t>(week - 1)].transferWindowOpen;
}

bool TransferCalendar::areFixturesPlayable(int week) const {
    if (week < 1 || week > totalWeeks_) return false;
    return plans_[static_cast<std::size_t>(week - 1)].fixturesPlayable;
}

int TransferCalendar::nextWindow(int week) const {
    if (plans_.empty()) return -1;

    const int firstWeek = std::max(1, week);
    for (int candidate = firstWeek; candidate <= totalWeeks_; ++candidate) {
        if (isTransferWindowOpen(candidate)) return candidate;
    }

    for (const WeekPlan& plan : plans_) {
        if (plan.transferWindowOpen) return plan.week;
    }
    return -1;
}

std::vector<std::string> TransferCalendar::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Calendário de transferências");
    lines.push_back("Total de semanas: " + std::to_string(totalWeeks_));
    lines.push_back("Semanas de liga: " + std::to_string(leagueWeeks_));

    const std::size_t phaseCount = 6;
    for (std::size_t phaseIndex = 0; phaseIndex < phaseCount; ++phaseIndex) {
        const WindowPhase phase = static_cast<WindowPhase>(phaseIndex);
        int weeks = 0;
        for (const WeekPlan& plan : plans_) {
            if (plan.phase == phase) ++weeks;
        }
        if (weeks == 0) continue;

        std::string line = phaseLabel(phase) + ": " + std::to_string(weeks) + " semana(s)";
        if (phase == WindowPhase::PreSeason || phase == WindowPhase::PostSeason) {
            line += ", transferências abertas";
        } else {
            line += ", transferências fechadas";
        }
        if (phase == WindowPhase::WinterBreak) {
            line += ", jogos de meio de semana";
        } else if (phase == WindowPhase::SeasonFirstHalf || phase == WindowPhase::SeasonSecondHalf) {
            line += ", jogos de liga";
        } else if (phase == WindowPhase::PostSeason) {
            line += ", jogos de acesso e copa";
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::string TransferCalendar::serialize() const {
    std::ostringstream out;
    out << "TRWC1\n";
    out << "M " << totalWeeks_ << ' ' << leagueWeeks_ << ' ' << seed_ << '\n';
    for (const WeekPlan& plan : plans_) {
        out << "W " << plan.week << ' ' << phaseName(plan.phase) << ' '
            << (plan.transferWindowOpen ? 1 : 0) << ' ' << (plan.fixturesPlayable ? 1 : 0) << ' '
            << plan.label.size() << '\n';
        out << plan.label << '\n';
    }
    return out.str();
}

TransferCalendar TransferCalendar::deserialize(const std::string& serialized) {
    TransferCalendar calendar;
    std::istringstream in(serialized);
    std::string tag;
    if (!(in >> tag) || tag != "TRWC1") return calendar;

    std::string metadataTag;
    if (!(in >> metadataTag) || metadataTag != "M") return TransferCalendar{};
    if (!(in >> calendar.totalWeeks_ >> calendar.leagueWeeks_ >> calendar.seed_)) {
        return TransferCalendar{};
    }
    if (calendar.totalWeeks_ < 0 || calendar.leagueWeeks_ < 0) return TransferCalendar{};

    calendar.plans_.reserve(static_cast<std::size_t>(calendar.totalWeeks_));
    while (in >> tag && tag == "W") {
        WeekPlan plan;
        std::string phaseText;
        int transferWindowOpen = 0;
        int fixturesPlayable = 0;
        std::size_t labelLength = 0;
        if (!(in >> plan.week >> phaseText >> transferWindowOpen >> fixturesPlayable >> labelLength)) {
            return TransferCalendar{};
        }
        if (!phaseFromName(phaseText, plan.phase)) return TransferCalendar{};
        plan.transferWindowOpen = transferWindowOpen != 0;
        plan.fixturesPlayable = fixturesPlayable != 0;

        in.get();
        plan.label.resize(labelLength);
        if (labelLength > 0) {
            in.read(plan.label.data(), static_cast<std::streamsize>(labelLength));
            if (!in) return TransferCalendar{};
        }
        calendar.plans_.push_back(std::move(plan));
    }

    if (calendar.plans_.size() != static_cast<std::size_t>(calendar.totalWeeks_)) {
        return TransferCalendar{};
    }
    return calendar;
}

} // namespace fcm
