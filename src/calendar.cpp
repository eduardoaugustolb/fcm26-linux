#include "calendar.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

const char* dayName(int day) {
    static const char* names[] = {"Segunda", "Terça", "Quarta", "Quinta", "Sexta", "Sábado", "Domingo"};
    return (day >= 0 && day < kAgendaDays) ? names[day] : "Dia";
}

const char* slotName(int slot) {
    static const char* names[] = {"Manhã", "Início da tarde", "Tarde", "Fim da tarde", "Noite"};
    return (slot >= 0 && slot < kAgendaSlotsPerDay) ? names[slot] : "Slot";
}

const char* activityName(AgendaActivity activity) {
    switch (activity) {
    case AgendaActivity::Empty: return "Sem atividade";
    case AgendaActivity::Training: return "Treino";
    case AgendaActivity::Rest: return "Descanso";
    case AgendaActivity::TacticalMeeting: return "Reunião tática";
    case AgendaActivity::TeamTalk: return "Team talk";
    case AgendaActivity::Scouting: return "Amparo/Scouting";
    case AgendaActivity::Medical: return "Repor/Medical";
    case AgendaActivity::Visit: return "Visita/Evento";
    case AgendaActivity::LeagueMatch: return "Jogo da liga";
    case AgendaActivity::CupMatch: return "Jogo de copa";
    case AgendaActivity::FriendlyMatch: return "Amistoso";
    case AgendaActivity::Holiday: return "Feriado/férias";
    }
    return "Sem atividade";
}

int activityCode(AgendaActivity activity) { return static_cast<int>(activity); }
bool activityFromCode(int code, AgendaActivity& activity) {
    if (code < 0 || code > static_cast<int>(AgendaActivity::Holiday)) return false;
    activity = static_cast<AgendaActivity>(code);
    return true;
}

bool validPosition(int day, int slot) {
    return day >= 0 && day < kAgendaDays && slot >= 0 && slot < kAgendaSlotsPerDay;
}

bool parseIsoDate(const std::string& text, int& year, int& month, int& day) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    try {
        year = std::stoi(text.substr(0, 4));
        month = std::stoi(text.substr(5, 2));
        day = std::stoi(text.substr(8, 2));
    } catch (...) {
        return false;
    }
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

std::string addDays(const std::string& isoDate, int days) {
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseIsoDate(isoDate, year, month, day)) return isoDate;
    static const int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    while (days > 0) {
        int limit = monthDays[month - 1];
        if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) ++limit;
        if (day < limit) {
            ++day;
            --days;
        } else {
            day = 1;
            ++month;
            if (month > 12) { month = 1; ++year; }
            --days;
        }
    }
    std::ostringstream out;
    out << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2) << month << '-'
        << std::setw(2) << day;
    return out.str();
}

AgendaActivityEffect baseEffect(AgendaActivity activity) {
    AgendaActivityEffect effect;
    switch (activity) {
    case AgendaActivity::Training:
        effect = {4, -1, 1, 0, 10, 1000, 25};
        break;
    case AgendaActivity::Rest:
        effect = {3, 1, 0, 0, -12, 0, 0};
        break;
    case AgendaActivity::TacticalMeeting:
        effect = {0, 2, 2, 4, 3, 200, 0};
        break;
    case AgendaActivity::TeamTalk:
        effect = {0, 4, 3, 1, 2, 0, 0};
        break;
    case AgendaActivity::Scouting:
        effect = {0, 0, 0, 8, 1, 500, 0};
        break;
    case AgendaActivity::Medical:
        effect = {4, 0, 0, 0, -8, 800, 0};
        break;
    case AgendaActivity::Visit:
        effect = {0, 3, 2, 0, 1, 300, 0};
        break;
    case AgendaActivity::LeagueMatch:
    case AgendaActivity::CupMatch:
    case AgendaActivity::FriendlyMatch:
        effect = {-6, 1, 1, 3, 14, 0, 0};
        break;
    case AgendaActivity::Holiday:
        effect = {2, 3, 0, 0, -10, 0, 0};
        break;
    case AgendaActivity::Empty:
        break;
    }
    return effect;
}

} // namespace

uint32_t AgendaSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int AgendaSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

void AgendaSystem::initialize(uint32_t seed, int currentWeek) {
    seed_ = seed == 0 ? 1U : seed;
    currentWeek_ = std::max(1, currentWeek);
    weeks_.clear();
    AgendaWeekPlan plan;
    plan.week = currentWeek_;
    weeks_.emplace(currentWeek_, plan);
}

AgendaWeekPlan& AgendaSystem::planFor(int week) {
    auto found = weeks_.find(week);
    if (found != weeks_.end()) return found->second;
    AgendaWeekPlan plan;
    plan.week = week;
    return weeks_.emplace(week, plan).first->second;
}

const AgendaWeekPlan* AgendaSystem::findPlan(int week) const {
    const auto found = weeks_.find(week);
    return found == weeks_.end() ? nullptr : &found->second;
}

void AgendaSystem::beginWeek(int week, const std::string& startDate) {
    if (week < 1) return;
    currentWeek_ = week;
    AgendaWeekPlan& plan = planFor(week);
    plan.week = week;
    plan.startDate = startDate;
}

bool AgendaSystem::isMatch(AgendaActivity activity) {
    return activity == AgendaActivity::LeagueMatch || activity == AgendaActivity::CupMatch ||
           activity == AgendaActivity::FriendlyMatch;
}

bool AgendaSystem::isMilestoneMatch(AgendaMilestoneType type) {
    return type == AgendaMilestoneType::LeagueMatch || type == AgendaMilestoneType::CupMatch ||
           type == AgendaMilestoneType::FriendlyMatch;
}

bool AgendaSystem::addMilestone(const AgendaMilestone& milestone) {
    if (milestone.week < 1) return false;
    AgendaWeekPlan& plan = planFor(milestone.week);
    plan.week = milestone.week;

    if (milestone.type == AgendaMilestoneType::TransferWindow) {
        plan.transferWindowOpen = true;
        return true;
    }
    if (!validPosition(milestone.day, milestone.slot)) return false;

    if (isMilestoneMatch(milestone.type)) {
        AgendaSlot& slot = plan.slots[static_cast<std::size_t>(milestone.day)]
                                   [static_cast<std::size_t>(milestone.slot)];
        if (slot.activity != AgendaActivity::Empty) return false;
        slot.activity = milestone.type == AgendaMilestoneType::LeagueMatch
                            ? AgendaActivity::LeagueMatch
                            : (milestone.type == AgendaMilestoneType::CupMatch
                                   ? AgendaActivity::CupMatch
                                   : AgendaActivity::FriendlyMatch);
        slot.automatic = true;
        slot.locked = true;
        slot.fixtureRound = milestone.fixtureRound;
        slot.title = milestone.title;
        return true;
    }

    for (AgendaSlot& slot : plan.slots[static_cast<std::size_t>(milestone.day)]) {
        if (slot.activity != AgendaActivity::Empty) return false;
    }
    for (AgendaSlot& slot : plan.slots[static_cast<std::size_t>(milestone.day)]) {
        slot.activity = milestone.type == AgendaMilestoneType::Holiday ? AgendaActivity::Holiday
                                                                       : AgendaActivity::Empty;
        slot.automatic = true;
        slot.locked = true;
        slot.title = milestone.title.empty() ? (milestone.type == AgendaMilestoneType::Holiday
                                                    ? "Feriado/férias"
                                                    : "Dia sem atividade")
                                             : milestone.title;
    }
    return true;
}

bool AgendaSystem::schedule(int day, int slot, AgendaActivity activity) {
    if (!validPosition(day, slot) || activity == AgendaActivity::Empty || isMatch(activity)) {
        return false;
    }
    AgendaWeekPlan& plan = planFor(currentWeek_);
    AgendaSlot& target = plan.slots[static_cast<std::size_t>(day)][static_cast<std::size_t>(slot)];
    if (target.locked) return false;
    target.activity = activity;
    target.automatic = false;
    target.fixtureRound = -1;
    target.title = activityName(activity);
    return true;
}

bool AgendaSystem::clearSlot(int day, int slot) {
    if (!validPosition(day, slot)) return false;
    AgendaWeekPlan& plan = planFor(currentWeek_);
    AgendaSlot& target = plan.slots[static_cast<std::size_t>(day)][static_cast<std::size_t>(slot)];
    if (target.locked) return false;
    target = AgendaSlot{};
    return true;
}

void AgendaSystem::setAutomaticActivity(int day, int slot, AgendaActivity activity,
                                        const std::string& title, int fixtureRound) {
    if (!validPosition(day, slot)) return;
    AgendaWeekPlan& plan = planFor(currentWeek_);
    AgendaSlot& target = plan.slots[static_cast<std::size_t>(day)][static_cast<std::size_t>(slot)];
    target.activity = activity;
    target.automatic = true;
    target.locked = true;
    target.fixtureRound = fixtureRound;
    target.title = title.empty() ? activityName(activity) : title;
}

bool AgendaSystem::setTransferWindowOpen(bool open) {
    AgendaWeekPlan& plan = planFor(currentWeek_);
    plan.transferWindowOpen = open;
    return true;
}

AgendaActivity AgendaSystem::activityAt(int day, int slot) const {
    const AgendaWeekPlan* plan = findPlan(currentWeek_);
    if (!plan || !validPosition(day, slot)) return AgendaActivity::Empty;
    return plan->slots[static_cast<std::size_t>(day)][static_cast<std::size_t>(slot)].activity;
}

const AgendaWeekPlan& AgendaSystem::currentWeekPlan() const {
    const AgendaWeekPlan* plan = findPlan(currentWeek_);
    if (plan) return *plan;
    static const AgendaWeekPlan empty;
    return empty;
}

const AgendaWeekPlan& AgendaSystem::weekPlan(int week) const {
    const AgendaWeekPlan* plan = findPlan(week);
    if (plan) return *plan;
    static const AgendaWeekPlan empty;
    return empty;
}

std::string AgendaSystem::dateForDay(int day) const {
    const AgendaWeekPlan& plan = currentWeekPlan();
    if (plan.startDate.empty() || day < 0 || day >= kAgendaDays) return {};
    return addDays(plan.startDate, day);
}

std::vector<AgendaConflict> AgendaSystem::conflicts() const {
    std::vector<AgendaConflict> result;
    const AgendaWeekPlan& plan = currentWeekPlan();
    int weeklyLoad = 0;

    for (int day = 0; day < kAgendaDays; ++day) {
        int matches = 0;
        int matchSlot = -1;
        bool training = false;
        bool holiday = false;
        for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
            const AgendaSlot& entry = plan.slots[static_cast<std::size_t>(day)]
                                           [static_cast<std::size_t>(slot)];
            if (isMatch(entry.activity)) {
                ++matches;
                if (matchSlot < 0) matchSlot = slot;
            }
            if (entry.activity == AgendaActivity::Training) training = true;
            if (entry.activity == AgendaActivity::Holiday) holiday = true;
            weeklyLoad += baseEffect(entry.activity).trainingLoad;
        }
        if (matches > 1) {
            result.push_back({AgendaConflictType::DoubleMatch, day, matchSlot,
                              std::string(dayName(day)) + ": dois jogos no mesmo dia"});
        }
        if (training && matches > 0) {
            result.push_back({AgendaConflictType::TrainingOnMatchDay, day, matchSlot,
                              std::string(dayName(day)) + ": treino no dia do jogo"});
        }
        if (holiday) {
            for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
                const AgendaActivity activity = plan.slots[static_cast<std::size_t>(day)]
                                                       [static_cast<std::size_t>(slot)].activity;
                if (activity != AgendaActivity::Empty && activity != AgendaActivity::Holiday) {
                    result.push_back({AgendaConflictType::ActivityOnHoliday, day, slot,
                                      std::string(dayName(day)) + ": atividade em feriado/férias"});
                }
            }
        }
    }
    if (weeklyLoad > kAgendaTrainingLoadLimit) {
        result.push_back({AgendaConflictType::TrainingOverload, -1, -1,
                          "Sobrecarga de treino: " + std::to_string(weeklyLoad) + "/" +
                              std::to_string(kAgendaTrainingLoadLimit)});
    }
    return result;
}

AgendaActivityEffect AgendaSystem::effectFor(AgendaActivity activity) const {
    return baseEffect(activity);
}

AgendaEffects AgendaSystem::evaluateEffects() const {
    AgendaEffects total;
    const AgendaWeekPlan& plan = currentWeekPlan();
    Rng rng{seed_ ^ static_cast<uint32_t>(currentWeek_ * 2654435761U)};
    for (int day = 0; day < kAgendaDays; ++day) {
        for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
            const AgendaActivity activity = plan.slots[static_cast<std::size_t>(day)]
                                                   [static_cast<std::size_t>(slot)].activity;
            const AgendaActivityEffect effect = baseEffect(activity);
            total.fitness += effect.fitness;
            total.morale += effect.morale;
            total.chemistry += effect.chemistry;
            total.opponentKnowledge += effect.opponentKnowledge;
            total.fatigue += effect.fatigue;
            total.cost += effect.cost;
            total.trainingLoad += effect.trainingLoad;
            if (activity == AgendaActivity::Training) total.morale += rng.range(-1, 1);
        }
    }
    return total;
}

std::vector<std::string> AgendaSystem::summary() const {
    const AgendaWeekPlan& plan = currentWeekPlan();
    std::vector<std::string> lines;
    lines.push_back("Agenda do clube — semana " + std::to_string(currentWeek_));
    if (!plan.startDate.empty()) lines.push_back("Início: " + plan.startDate);
    lines.push_back(plan.transferWindowOpen ? "Janela de transferências aberta" : "Janela de transferências fechada");

    for (int day = 0; day < kAgendaDays; ++day) {
        std::string dayLine = std::string(dayName(day));
        if (!plan.startDate.empty()) dayLine += " (" + addDays(plan.startDate, day) + ")";
        dayLine += ":";
        bool first = true;
        for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
            const AgendaSlot& entry = plan.slots[static_cast<std::size_t>(day)]
                                           [static_cast<std::size_t>(slot)];
            if (entry.activity == AgendaActivity::Empty) continue;
            if (!first) dayLine += ",";
            dayLine += " " + std::string(slotName(slot)) + ": " +
                       (entry.title.empty() ? activityName(entry.activity) : entry.title);
            if (entry.automatic) dayLine += " [automático]";
            first = false;
        }
        if (first) dayLine += " sem atividade";
        lines.push_back(std::move(dayLine));
    }

    const AgendaEffects effects = evaluateEffects();
    lines.push_back("Efeitos: fitness " + std::to_string(effects.fitness) +
                    ", moral " + std::to_string(effects.morale) +
                    ", química " + std::to_string(effects.chemistry) +
                    ", conhecimento do adversário " + std::to_string(effects.opponentKnowledge) +
                    ", cansaço " + std::to_string(effects.fatigue) +
                    ", custo " + std::to_string(effects.cost));
    const std::vector<AgendaConflict> found = conflicts();
    if (found.empty()) {
        lines.push_back("Conflitos: nenhum");
    } else {
        lines.push_back("Conflitos: " + std::to_string(found.size()));
        for (const AgendaConflict& conflict : found) lines.push_back("- " + conflict.message);
    }
    return lines;
}

std::string AgendaSystem::serialize() const {
    std::ostringstream out;
    out << "AGDA1\n";
    out << "M " << seed_ << ' ' << currentWeek_ << ' ' << weeks_.size() << '\n';
    for (const auto& [week, plan] : weeks_) {
        out << "W " << week << ' ' << (plan.transferWindowOpen ? 1 : 0) << ' '
            << plan.startDate.size() << '\n';
        out << plan.startDate << '\n';
        for (int day = 0; day < kAgendaDays; ++day) {
            for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
                const AgendaSlot& entry = plan.slots[static_cast<std::size_t>(day)]
                                               [static_cast<std::size_t>(slot)];
                out << "S " << activityCode(entry.activity) << ' ' << (entry.automatic ? 1 : 0) << ' '
                    << (entry.locked ? 1 : 0) << ' ' << entry.fixtureRound << ' '
                    << entry.title.size() << '\n';
                out << entry.title << '\n';
            }
        }
    }
    return out.str();
}

AgendaSystem AgendaSystem::deserialize(const std::string& serialized) {
    AgendaSystem agenda;
    std::istringstream in(serialized);
    std::string tag;
    if (!(in >> tag) || tag != "AGDA1") return agenda;

    std::string metadataTag;
    std::size_t weekCount = 0;
    if (!(in >> metadataTag) || metadataTag != "M") return AgendaSystem{};
    if (!(in >> agenda.seed_ >> agenda.currentWeek_ >> weekCount)) return AgendaSystem{};
    if (agenda.seed_ == 0 || agenda.currentWeek_ < 1 || weekCount > 1000) return AgendaSystem{};

    for (std::size_t index = 0; index < weekCount; ++index) {
        if (!(in >> tag) || tag != "W") return AgendaSystem{};
        int week = 0;
        int transferWindowOpen = 0;
        std::size_t dateLength = 0;
        if (!(in >> week >> transferWindowOpen >> dateLength) || week < 1 || dateLength > 64) {
            return AgendaSystem{};
        }
        AgendaWeekPlan plan;
        plan.week = week;
        plan.transferWindowOpen = transferWindowOpen != 0;
        in.get();
        plan.startDate.resize(dateLength);
        if (dateLength > 0) {
            in.read(plan.startDate.data(), static_cast<std::streamsize>(dateLength));
            if (!in) return AgendaSystem{};
        }
        for (int day = 0; day < kAgendaDays; ++day) {
            for (int slot = 0; slot < kAgendaSlotsPerDay; ++slot) {
                if (!(in >> tag) || tag != "S") return AgendaSystem{};
                int activity = 0;
                int automatic = 0;
                int locked = 0;
                int fixtureRound = -1;
                std::size_t titleLength = 0;
                if (!(in >> activity >> automatic >> locked >> fixtureRound >> titleLength) ||
                    titleLength > 256) {
                    return AgendaSystem{};
                }
                AgendaSlot& entry = plan.slots[static_cast<std::size_t>(day)]
                                           [static_cast<std::size_t>(slot)];
                if (!activityFromCode(activity, entry.activity)) return AgendaSystem{};
                entry.automatic = automatic != 0;
                entry.locked = locked != 0;
                entry.fixtureRound = fixtureRound;
                in.get();
                entry.title.resize(titleLength);
                if (titleLength > 0) {
                    in.read(entry.title.data(), static_cast<std::streamsize>(titleLength));
                    if (!in) return AgendaSystem{};
                }
            }
        }
        agenda.weeks_[week] = std::move(plan);
    }
    return agenda;
}

} // namespace fcm
