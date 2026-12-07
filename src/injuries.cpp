#include "injuries.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_INJURIES_V1";

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped += ch; break;
        }
    }
    return escaped;
}

std::string unescapeField(const std::string& value) {
    std::string unescaped;
    unescaped.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            unescaped += value[i];
            continue;
        }
        ++i;
        switch (value[i]) {
        case '\\': unescaped += '\\'; break;
        case 'p': unescaped += '|'; break;
        case 'n': unescaped += '\n'; break;
        case 'r': unescaped += '\r'; break;
        case 't': unescaped += '\t'; break;
        default:
            unescaped += '\\';
            unescaped += value[i];
            break;
        }
    }
    return unescaped;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '|') {
            fields.push_back(current);
            current.clear();
            continue;
        }
        if (line[i] == '\\' && i + 1 < line.size()) {
            current += line[i++];
        }
        current += line[i];
    }
    fields.push_back(current);
    return fields;
}

bool parseInt(const std::string& text, int& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseLong(const std::string& text, long& value) {
    std::istringstream stream(text);
    stream >> value;
    return !stream.fail() && stream.eof();
}

bool parseUint16(const std::string& text, uint16_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint16_t>::max()) {
        return false;
    }
    value = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUint32(const std::string& text, uint32_t& value) {
    unsigned long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof() || parsed > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    value = static_cast<uint32_t>(parsed);
    return true;
}

bool parseUint64(const std::string& text, uint64_t& value) {
    unsigned long long parsed{};
    std::istringstream stream(text);
    stream >> parsed;
    if (stream.fail() || !stream.eof()) return false;
    value = static_cast<uint64_t>(parsed);
    return true;
}

bool parseBool(const std::string& text, bool& value) {
    if (text == "0") {
        value = false;
        return true;
    }
    if (text == "1") {
        value = true;
        return true;
    }
    return false;
}

int clampInt(int value, int low, int high) {
    return std::clamp(value, low, high);
}

} // namespace

std::string medicalInjuryTypeName(MedicalInjuryType type) {
    switch (type) {
    case MedicalInjuryType::Muscle: return "Lesao muscular";
    case MedicalInjuryType::Fracture: return "Fratura";
    case MedicalInjuryType::Sprain: return "Entorse";
    case MedicalInjuryType::Bruise: return "Contusao";
    case MedicalInjuryType::Overload: return "Sobrecarga";
    }
    return "Lesao muscular";
}

std::string injuryStatusName(InjuryStatus status) {
    switch (status) {
    case InjuryStatus::InTreatment: return "Em tratamento";
    case InjuryStatus::Recovering: return "Em recuperação";
    case InjuryStatus::Recovered: return "Recuperado";
    }
    return "Recuperado";
}

uint32_t InjurySystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int InjurySystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

double InjurySystem::Rng::unit() {
    return static_cast<double>(next()) / 4294967296.0;
}

InjurySystem::PlayerState* InjurySystem::findPlayer(uint16_t playerId) {
    for (PlayerState& player : players_) {
        if (player.load.playerId == playerId) return &player;
    }
    return nullptr;
}

const InjurySystem::PlayerState* InjurySystem::findPlayer(uint16_t playerId) const {
    for (const PlayerState& player : players_) {
        if (player.load.playerId == playerId) return &player;
    }
    return nullptr;
}

Injury* InjurySystem::findActiveInjury(uint16_t playerId) {
    Injury* best = nullptr;
    for (Injury& injury : injuries_) {
        if (injury.playerId != playerId) continue;
        if (injury.status == InjuryStatus::Recovered) continue;
        if (!best || injury.weeksRemaining > best->weeksRemaining) best = &injury;
    }
    return best;
}

const Injury* InjurySystem::findActiveInjury(uint16_t playerId) const {
    return const_cast<InjurySystem*>(this)->findActiveInjury(playerId);
}

bool InjurySystem::hasActiveInjury(uint16_t playerId) const {
    return findActiveInjury(playerId) != nullptr;
}

int InjurySystem::recoveryRate() const {
    switch (medicalCenter_.level) {
    case 1: return 1;
    case 2: return 1;
    case 3: return 2;
    case 4: return 2;
    default: return 3;
    }
}

long InjurySystem::treatmentCost() const {
    return medicalCenter_.costPerPatientPerWeek * static_cast<long>(treatedThisWeek_.size());
}

void InjurySystem::applyLevelProfile() {
    medicalCenter_.level = clampInt(medicalCenter_.level, 1, 5);
    switch (medicalCenter_.level) {
    case 1: medicalCenter_.treatmentSlots = 1; break;
    case 2: medicalCenter_.treatmentSlots = 2; break;
    case 3: medicalCenter_.treatmentSlots = 3; break;
    case 4: medicalCenter_.treatmentSlots = 4; break;
    default: medicalCenter_.treatmentSlots = 6; break;
    }
    medicalCenter_.costPerPatientPerWeek = 2000L * medicalCenter_.level * medicalCenter_.level;
}

void InjurySystem::initialize(const std::vector<PlayerLoad>& players, uint32_t seed) {
    players_.clear();
    injuries_.clear();
    treatmentQueue_.clear();
    treatedThisWeek_.clear();
    reportLines_.clear();
    seed_ = seed;
    week_ = 1;
    lastWeekTreatmentCost_ = 0;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
    applyLevelProfile();
    updatePlayers(players);
}

void InjurySystem::setUserClub(uint16_t clubId) {
    userClubId_ = clubId;
}

void InjurySystem::updatePlayers(const std::vector<PlayerLoad>& players) {
    for (const PlayerLoad& load : players) {
        if (load.playerId == 0) continue;
        PlayerState* state = findPlayer(load.playerId);
        if (!state) {
            PlayerState fresh;
            fresh.load = load;
            fresh.fitness = 100;
            players_.push_back(std::move(fresh));
            continue;
        }
        state->load = load;
    }
}

void InjurySystem::setMedicalCenterLevel(int level) {
    medicalCenter_.level = clampInt(level, 1, 5);
    applyLevelProfile();
}

bool InjurySystem::upgradeMedicalCenter(int level, long investment) {
    const int target = clampInt(level, 1, 5);
    if (target <= medicalCenter_.level) return false;
    if (investment < 0) return false;
    medicalCenter_.level = target;
    applyLevelProfile();
    return true;
}

void InjurySystem::setPhysiotherapistName(const std::string& name) {
    medicalCenter_.physiotherapistName = name.empty() ? "Fisioterapeuta" : name;
}

bool InjurySystem::registerInjury(uint16_t playerId, MedicalInjuryType type, int severity) {
    PlayerState* player = findPlayer(playerId);
    if (!player) return false;
    if (hasActiveInjury(playerId)) return false;
    createInjury(*player, type, severity);
    return true;
}

void InjurySystem::createInjury(PlayerState& player, MedicalInjuryType type, int severity) {
    Injury injury;
    injury.playerId = player.load.playerId;
    injury.playerName = player.load.playerName;
    injury.type = type;
    injury.severity = clampInt(severity, 1, 100);
    injury.status = InjuryStatus::InTreatment;
    injury.physiotherapistName = medicalCenter_.physiotherapistName;

    switch (type) {
    case MedicalInjuryType::Muscle:
        injury.weeksOut = 1 + injury.severity / 12;
        break;
    case MedicalInjuryType::Fracture:
        injury.weeksOut = 4 + injury.severity / 8;
        break;
    case MedicalInjuryType::Sprain:
        injury.weeksOut = 1 + injury.severity / 10;
        break;
    case MedicalInjuryType::Bruise:
        injury.weeksOut = std::max(1, injury.severity / 20);
        break;
    case MedicalInjuryType::Overload:
        injury.weeksOut = 1 + injury.severity / 15;
        break;
    }
    injury.weeksRemaining = injury.weeksOut;
    injury.requiresSurgery = (type == MedicalInjuryType::Fracture && injury.severity >= 60) ||
                              (type == MedicalInjuryType::Muscle && injury.severity >= 90);

    int risk = 3 + injury.severity / 4 + (100 - player.fitness) / 4;
    if (player.load.age >= 31) risk += 5;
    if (player.load.age <= 20) risk += 3;
    if (injury.requiresSurgery) risk += 8;
    injury.recurrenceRisk = clampInt(risk, 0, 100);

    player.available = false;
    player.injuryHistory += 1;
    player.lastInjuryWeek = week_;

    injuries_.push_back(injury);
    if (std::find(treatmentQueue_.begin(), treatmentQueue_.end(), player.load.playerId) ==
        treatmentQueue_.end()) {
        treatmentQueue_.push_back(player.load.playerId);
    }
}

std::vector<Injury> InjurySystem::simulateWear(const std::vector<PlayerLoad>& players,
                                                uint32_t seed, int week) {
    updatePlayers(players);
    rng_.state = 0x9e3779b97f4a7c15ULL ^
                 (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL) ^
                 (static_cast<uint64_t>(week) * 0x94d049bb133111ebULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    std::vector<Injury> created;
    for (PlayerState& player : players_) {
        if (!player.available) continue;
        if (hasActiveInjury(player.load.playerId)) continue;
        const int risk = injuryRisk(player.load.playerId);
        if (risk <= 0) continue;
        if (rng_.range(1, 100) > risk) continue;

        // Tipo sorteado por peso: musculo e sobrecarga sao mais frequentes.
        const int roll = rng_.range(1, 100);
        MedicalInjuryType type = MedicalInjuryType::Muscle;
        if (roll <= 8) type = MedicalInjuryType::Bruise;
        else if (roll <= 28) type = MedicalInjuryType::Sprain;
        else if (roll <= 42) type = MedicalInjuryType::Fracture;
        else if (roll <= 72) type = MedicalInjuryType::Overload;

        const int ageFactor = player.load.age >= 31 ? 8 : (player.load.age <= 20 ? 4 : 0);
        const int severity = clampInt(12 + rng_.range(0, 30) + ageFactor, 1, 100);
        const std::size_t before = injuries_.size();
        createInjury(player, type, severity);
        if (injuries_.size() > before) created.push_back(injuries_.back());
    }
    return created;
}

void InjurySystem::updateFitness(PlayerState& player, const PlayerLoad& load, bool injured) {
    if (injured) {
        const int gain = 8 + medicalCenter_.level * 2;
        player.fitness = clampInt(player.fitness + gain, 0, 100);
        return;
    }
    if (load.matchesPlayedLastWeek <= 0) {
        player.fitness = clampInt(player.fitness + 5, 0, 100);
        return;
    }
    const int wear = load.minutesPlayedLastWeek / 25 + load.matchesPlayedLastWeek;
    player.fitness = clampInt(player.fitness - wear, 0, 100);
}

void InjurySystem::finishRecovery(Injury& injury, PlayerState& player) {
    injury.status = InjuryStatus::Recovered;
    injury.weeksRemaining = 0;
    player.available = true;
    player.fitness = std::max(player.fitness, 40);
}

void InjurySystem::advanceWeek(const std::vector<PlayerLoad>& players) {
    updatePlayers(players);
    ++week_;

    // Seleciona quem entra no tratamento da semana (fila por gravidade).
    treatedThisWeek_.clear();
    std::vector<uint16_t> candidates;
    for (uint16_t playerId : treatmentQueue_) {
        if (hasActiveInjury(playerId)) candidates.push_back(playerId);
    }
    std::stable_sort(candidates.begin(), candidates.end(), [this](uint16_t a, uint16_t b) {
        const Injury* ia = findActiveInjury(a);
        const Injury* ib = findActiveInjury(b);
        const int sa = ia ? ia->severity : 0;
        const int sb = ib ? ib->severity : 0;
        if (sa != sb) return sa > sb;
        const int ra = ia ? ia->weeksRemaining : 0;
        const int rb = ib ? ib->weeksRemaining : 0;
        if (ra != rb) return ra > rb;
        return a < b;
    });
    for (std::size_t i = 0; i < candidates.size() &&
                           i < static_cast<std::size_t>(medicalCenter_.treatmentSlots); ++i) {
        treatedThisWeek_.push_back(candidates[i]);
    }
    lastWeekTreatmentCost_ = treatmentCost();

    std::vector<std::string> newInjuries;
    std::vector<std::string> recoveries;

    for (PlayerState& player : players_) {
        Injury* injury = findActiveInjury(player.load.playerId);
        if (!injury) {
            updateFitness(player, player.load, false);
            continue;
        }
        updateFitness(player, player.load, true);
        if (injury->status == InjuryStatus::InTreatment) {
            injury->status = InjuryStatus::Recovering;
        }
        const bool treated = std::find(treatedThisWeek_.begin(), treatedThisWeek_.end(),
                                       player.load.playerId) != treatedThisWeek_.end();
        int rate = recoveryRate();
        if (treated) ++rate;
        injury->weeksRemaining -= rate;
        if (injury->weeksRemaining > 0) continue;

        const std::string playerName = injury->playerName;
        const MedicalInjuryType type = injury->type;
        const int recurrenceRisk = injury->recurrenceRisk;
        const int oldSeverity = injury->severity;
        finishRecovery(*injury, player);
        recoveries.push_back(playerName + " recuperado de " + medicalInjuryTypeName(type));

        // Chance de recorrencia: nova lesao do mesmo tipo, mais leve.
        if (rng_.range(1, 100) <= recurrenceRisk) {
            const int newSeverity = clampInt(oldSeverity / 2, 1, 100);
            createInjury(player, type, newSeverity);
            newInjuries.push_back(playerName + " recorrencia de " + medicalInjuryTypeName(type));
        }
    }

    // Pacientes tratados saem da fila; os que seguem lesionados voltam ao fim.
    for (uint16_t playerId : treatedThisWeek_) {
        if (!hasActiveInjury(playerId)) {
            treatmentQueue_.erase(std::remove(treatmentQueue_.begin(), treatmentQueue_.end(),
                                              playerId), treatmentQueue_.end());
        } else {
            treatmentQueue_.erase(std::remove(treatmentQueue_.begin(), treatmentQueue_.end(),
                                              playerId), treatmentQueue_.end());
            treatmentQueue_.push_back(playerId);
        }
    }

    const std::vector<Injury> created = simulateWear(players, seed_, week_);
    for (const Injury& injury : created) {
        newInjuries.push_back(injury.playerName + " com " + medicalInjuryTypeName(injury.type) +
                              " (gravidade " + std::to_string(injury.severity) + ", " +
                              std::to_string(injury.weeksOut) + " semana(s))");
    }

    writeReport(newInjuries, recoveries);
}

void InjurySystem::applyMatchLoad(const std::vector<PlayerLoad>& players) {
    updatePlayers(players);
    for (const PlayerLoad& load : players) {
        PlayerState* player = findPlayer(load.playerId);
        if (!player) continue;
        player->minutesAccumulated += std::max(0, load.minutesPlayedLastWeek);
        if (load.matchesPlayedLastWeek > 0) {
            player->weeksPlayed += load.matchesPlayedLastWeek;
            const int wear = load.minutesPlayedLastWeek / 50;
            player->fitness = clampInt(player->fitness - wear, 0, 100);
        }
        if (!player->available) continue;
        if (load.matchesPlayedLastWeek <= 0) continue;
        if (load.minutesPlayedLastWeek < 90 || player->fitness >= 45) continue;
        // Overload: carga alta com condicionamento ruim.
        if (rng_.range(1, 100) <= 8) {
            createInjury(*player, MedicalInjuryType::Overload, clampInt(20 + (50 - player->fitness), 1, 100));
        }
    }
}

bool InjurySystem::isAvailable(uint16_t playerId) const {
    const PlayerState* player = findPlayer(playerId);
    // Jogador nao monitorado pelo modulo nao fica bloqueado.
    if (!player) return true;
    if (!player->available) return false;
    return !hasActiveInjury(playerId);
}

int InjurySystem::performanceModifier(uint16_t playerId) const {
    const PlayerState* player = findPlayer(playerId);
    if (!player) return 0;
    const Injury* injury = findActiveInjury(playerId);
    if (injury) {
        int penalty = 10 + injury->severity * 30 / 100;
        if (injury->requiresSurgery) penalty += 5;
        if (injury->status == InjuryStatus::InTreatment) penalty += 3;
        return -penalty;
    }
    if (player->fitness < 70) return -((70 - player->fitness) / 3);
    if (player->fitness >= 90) return 3;
    return 0;
}

int InjurySystem::fitness(uint16_t playerId) const {
    const PlayerState* player = findPlayer(playerId);
    return player ? player->fitness : 0;
}

int InjurySystem::injuryRisk(uint16_t playerId) const {
    const PlayerState* player = findPlayer(playerId);
    if (!player) return 0;
    if (!player->available || hasActiveInjury(playerId)) return 0;

    double risk = 0.5;
    risk += static_cast<double>(clampInt(player->load.intensity, 0, 100)) * 0.03;
    if (player->load.age >= 31) risk += 1.5;
    else if (player->load.age <= 20) risk += 1.0;
    if (player->fitness < 50) risk += (50 - player->fitness) * 0.12;
    else if (player->fitness < 70) risk += (70 - player->fitness) * 0.05;
    if (player->load.minutesPlayedLastWeek > 90) risk += 1.5;
    const int recent = week_ - player->lastInjuryWeek;
    if (recent >= 0 && recent <= 12) risk += player->injuryHistory * 0.8;
    return clampInt(static_cast<int>(risk * 0.6), 0, 100);
}

int InjurySystem::weeksOut(uint16_t playerId) const {
    const Injury* injury = findActiveInjury(playerId);
    return injury ? injury->weeksRemaining : 0;
}

bool InjurySystem::queueTreatment(uint16_t playerId) {
    if (!hasActiveInjury(playerId)) return false;
    if (std::find(treatmentQueue_.begin(), treatmentQueue_.end(), playerId) !=
        treatmentQueue_.end()) {
        return false;
    }
    treatmentQueue_.push_back(playerId);
    return true;
}

bool InjurySystem::removeFromTreatmentQueue(uint16_t playerId) {
    const auto it = std::find(treatmentQueue_.begin(), treatmentQueue_.end(), playerId);
    if (it == treatmentQueue_.end()) return false;
    treatmentQueue_.erase(it);
    return true;
}

std::vector<uint16_t> InjurySystem::treatmentQueue() const {
    return treatmentQueue_;
}

std::vector<uint16_t> InjurySystem::treatedThisWeek() const {
    return treatedThisWeek_;
}

std::vector<Injury> InjurySystem::injuries() const {
    return injuries_;
}

std::vector<Injury> InjurySystem::activeInjuries() const {
    std::vector<Injury> out;
    for (const Injury& injury : injuries_) {
        if (injury.status == InjuryStatus::Recovered) continue;
        out.push_back(injury);
    }
    std::sort(out.begin(), out.end(), [](const Injury& a, const Injury& b) {
        if (a.severity != b.severity) return a.severity > b.severity;
        if (a.weeksRemaining != b.weeksRemaining) return a.weeksRemaining > b.weeksRemaining;
        return a.playerName < b.playerName;
    });
    return out;
}

Injury InjurySystem::injuryOf(uint16_t playerId) const {
    const Injury* best = nullptr;
    for (const Injury& injury : injuries_) {
        if (injury.playerId != playerId) continue;
        if (!best) {
            best = &injury;
            continue;
        }
        const bool bestActive = best->status != InjuryStatus::Recovered;
        const bool currentActive = injury.status != InjuryStatus::Recovered;
        if (currentActive && !bestActive) {
            best = &injury;
            continue;
        }
        if (currentActive == bestActive && injury.weeksRemaining > best->weeksRemaining) {
            best = &injury;
        }
    }
    return best ? *best : Injury{};
}

void InjurySystem::writeReport(const std::vector<std::string>& newInjuries,
                               const std::vector<std::string>& recoveries) {
    reportLines_.clear();
    reportLines_.push_back("Semana " + std::to_string(week_) + " - Centro médico nível " +
                           std::to_string(medicalCenter_.level));
    for (const std::string& line : newInjuries) {
        reportLines_.push_back("Nova lesao: " + line);
    }
    for (const std::string& line : recoveries) {
        reportLines_.push_back("Alta: " + line);
    }
    reportLines_.push_back("Lesoes ativas: " + std::to_string(activeInjuries().size()));
    reportLines_.push_back("Tratados na semana: " + std::to_string(treatedThisWeek_.size()) +
                           " de " + std::to_string(medicalCenter_.treatmentSlots) + " slot(s)");
    reportLines_.push_back("Custo semanal do tratamento: " + std::to_string(lastWeekTreatmentCost_));
}

std::vector<std::string> InjurySystem::weeklyReport() const {
    return reportLines_;
}

std::vector<std::string> InjurySystem::summary() const {
    std::vector<std::string> lines;
    int active = 0;
    for (const Injury& injury : injuries_) {
        if (injury.status != InjuryStatus::Recovered) ++active;
    }
    lines.push_back("Lesoes: " + std::to_string(injuries_.size()) + " registro(s), " +
                    std::to_string(active) + " ativa(s)");
    lines.push_back("Centro médico: nível " + std::to_string(medicalCenter_.level) + ", " +
                    std::to_string(medicalCenter_.treatmentSlots) + " slot(s) semanal(is), custo " +
                    std::to_string(medicalCenter_.costPerPatientPerWeek) + " por paciente/semana");
    lines.push_back("Fisioterapeuta: " + medicalCenter_.physiotherapistName);
    lines.push_back("Custo do ultimo tratamento: " + std::to_string(lastWeekTreatmentCost_));

    int totalFitness = 0;
    for (const PlayerState& player : players_) totalFitness += player.fitness;
    if (!players_.empty()) {
        lines.push_back("Condicao media do elenco: " +
                        std::to_string(totalFitness / static_cast<int>(players_.size())));
    }

    for (const Injury& injury : activeInjuries()) {
        std::string line = injury.playerName + " (" + std::to_string(injury.playerId) + "): " +
                           medicalInjuryTypeName(injury.type) + ", gravidade " +
                           std::to_string(injury.severity) + ", " +
                           injuryStatusName(injury.status) + ", " +
                           std::to_string(injury.weeksRemaining) + " semana(s) restante(s)";
        if (injury.requiresSurgery) line += ", precisa de cirurgia";
        if (injury.recurrenceRisk > 0) {
            line += ", risco de recorrencia " + std::to_string(injury.recurrenceRisk) + "%";
        }
        lines.push_back(std::move(line));
    }

    if (!treatmentQueue_.empty()) {
        std::string line = "Fila de tratamento:";
        for (uint16_t playerId : treatmentQueue_) {
            const PlayerState* player = findPlayer(playerId);
            line += " " + (player ? player->load.playerName : std::to_string(playerId));
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::string InjurySystem::serialize() const {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "META|" << rng_.state << '|' << seed_ << '|' << week_ << '|' << userClubId_ << '|'
        << lastWeekTreatmentCost_ << '\n';
    out << "MEDICAL|" << medicalCenter_.level << '|' << medicalCenter_.treatmentSlots << '|'
        << medicalCenter_.costPerPatientPerWeek << '|' << escapeField(medicalCenter_.physiotherapistName)
        << '\n';
    for (const PlayerState& player : players_) {
        out << "PLAYER|" << player.load.playerId << '|' << escapeField(player.load.playerName) << '|'
            << player.load.age << '|' << player.load.rating << '|' << player.load.minutesPlayedLastWeek
            << '|' << player.load.matchesPlayedLastWeek << '|' << player.load.intensity << '|'
            << player.fitness << '|' << player.minutesAccumulated << '|' << player.weeksPlayed << '|'
            << player.injuryHistory << '|' << player.lastInjuryWeek << '|' << (player.available ? 1 : 0)
            << '\n';
    }
    for (const Injury& injury : injuries_) {
        out << "INJURY|" << injury.playerId << '|' << escapeField(injury.playerName) << '|'
            << static_cast<int>(injury.type) << '|' << injury.severity << '|' << injury.weeksOut << '|'
            << injury.weeksRemaining << '|' << injury.recurrenceRisk << '|'
            << (injury.requiresSurgery ? 1 : 0) << '|' << static_cast<int>(injury.status) << '|'
            << escapeField(injury.physiotherapistName) << '\n';
    }
    for (uint16_t playerId : treatmentQueue_) {
        out << "QUEUE|" << playerId << '\n';
    }
    for (uint16_t playerId : treatedThisWeek_) {
        out << "TREATED|" << playerId << '\n';
    }
    for (const std::string& line : reportLines_) {
        out << "REPORT|" << escapeField(line) << '\n';
    }
    return out.str();
}

InjurySystem InjurySystem::deserialize(const std::string& serialized) {
    InjurySystem system;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 6) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int week = 0;
            uint16_t userClubId = 0;
            long cost = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], week) || !parseUint16(fields[4], userClubId) ||
                !parseLong(fields[5], cost)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.week_ = week;
            system.userClubId_ = userClubId;
            system.lastWeekTreatmentCost_ = cost;
            sawMeta = true;
        } else if (fields[0] == "MEDICAL") {
            if (fields.size() != 5) return {};
            int level = 0;
            int slots = 0;
            long cost = 0;
            if (!parseInt(fields[1], level) || !parseInt(fields[2], slots) ||
                !parseLong(fields[3], cost)) {
                return {};
            }
            system.medicalCenter_.level = clampInt(level, 1, 5);
            system.medicalCenter_.treatmentSlots = std::max(0, slots);
            system.medicalCenter_.costPerPatientPerWeek = std::max(0L, cost);
            system.medicalCenter_.physiotherapistName = unescapeField(fields[4]);
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 14) return {};
            PlayerState player;
            uint16_t playerId = 0;
            bool available = false;
            if (!parseUint16(fields[1], playerId) || !parseInt(fields[3], player.load.age) ||
                !parseInt(fields[4], player.load.rating) ||
                !parseInt(fields[5], player.load.minutesPlayedLastWeek) ||
                !parseInt(fields[6], player.load.matchesPlayedLastWeek) ||
                !parseInt(fields[7], player.load.intensity) || !parseInt(fields[8], player.fitness) ||
                !parseInt(fields[9], player.minutesAccumulated) ||
                !parseInt(fields[10], player.weeksPlayed) || !parseInt(fields[11], player.injuryHistory) ||
                !parseInt(fields[12], player.lastInjuryWeek) || !parseBool(fields[13], available)) {
                return {};
            }
            player.load.playerId = playerId;
            player.load.playerName = unescapeField(fields[2]);
            player.available = available;
            system.players_.push_back(std::move(player));
        } else if (fields[0] == "INJURY") {
            if (fields.size() != 11) return {};
            Injury injury;
            uint16_t playerId = 0;
            int type = 0;
            bool surgery = false;
            int status = 0;
            if (!parseUint16(fields[1], playerId) || !parseInt(fields[3], type) ||
                !parseInt(fields[4], injury.severity) || !parseInt(fields[5], injury.weeksOut) ||
                !parseInt(fields[6], injury.weeksRemaining) ||
                !parseInt(fields[7], injury.recurrenceRisk) || !parseBool(fields[8], surgery) ||
                !parseInt(fields[9], status)) {
                return {};
            }
            if (type < 0 || type > 4 || status < 0 || status > 2) return {};
            injury.playerId = playerId;
            injury.playerName = unescapeField(fields[2]);
            injury.type = static_cast<MedicalInjuryType>(type);
            injury.severity = clampInt(injury.severity, 1, 100);
            injury.requiresSurgery = surgery;
            injury.status = static_cast<InjuryStatus>(status);
            injury.physiotherapistName = unescapeField(fields[10]);
            system.injuries_.push_back(std::move(injury));
        } else if (fields[0] == "QUEUE") {
            if (fields.size() != 2) return {};
            uint16_t playerId = 0;
            if (!parseUint16(fields[1], playerId)) return {};
            system.treatmentQueue_.push_back(playerId);
        } else if (fields[0] == "TREATED") {
            if (fields.size() != 2) return {};
            uint16_t playerId = 0;
            if (!parseUint16(fields[1], playerId)) return {};
            system.treatedThisWeek_.push_back(playerId);
        } else if (fields[0] == "REPORT") {
            if (fields.size() != 2) return {};
            system.reportLines_.push_back(unescapeField(fields[1]));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

} // namespace fcm
