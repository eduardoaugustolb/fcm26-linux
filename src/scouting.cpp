#include "scouting.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

const std::vector<std::string>& scoutNames() {
    static const std::vector<std::string> names{
        "Ana Ribeiro", "Bruno Costa", "Carla Mendes", "Diego Almeida"};
    return names;
}

const std::vector<std::string>& defaultScopes() {
    static const std::vector<std::string> scopes{
        "Brazilian forwards", "European midfielders", "Iberian defenders", "Young goalkeepers"};
    return scopes;
}

std::string lowerCase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool containsWord(const std::string& text, const std::string& word) {
    return lowerCase(text).find(lowerCase(word)) != std::string::npos;
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char c : value) {
        if (c == '\\') {
            escaped += "\\\\";
        } else if (c == '\t') {
            escaped += "\\t";
        } else if (c == '\n') {
            escaped += "\\n";
        } else if (c == '\r') {
            escaped += "\\r";
        } else {
            escaped += c;
        }
    }
    return escaped;
}

bool unescapeField(const std::string& value, std::string& result) {
    result.clear();
    result.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\') {
            result += value[i];
            continue;
        }
        if (++i >= value.size()) return false;
        switch (value[i]) {
            case '\\': result += '\\'; break;
            case 't': result += '\t'; break;
            case 'n': result += '\n'; break;
            case 'r': result += '\r'; break;
            default: return false;
        }
    }
    return true;
}

bool parseInt(const std::string& value, int& result) {
    std::istringstream stream(value);
    int parsed = 0;
    char extra = 0;
    if (!(stream >> parsed) || (stream >> extra)) return false;
    result = parsed;
    return true;
}

bool parseLong(const std::string& value, long& result) {
    std::istringstream stream(value);
    long parsed = 0;
    char extra = 0;
    if (!(stream >> parsed) || (stream >> extra)) return false;
    result = parsed;
    return true;
}

bool parseUnsigned16(const std::string& value, uint16_t& result) {
    unsigned long parsed = 0;
    try {
        std::size_t consumed = 0;
        parsed = std::stoul(value, &consumed);
        if (consumed != value.size() || parsed > 65535UL) return false;
    } catch (...) {
        return false;
    }
    result = static_cast<uint16_t>(parsed);
    return true;
}

bool parseUnsigned32(const std::string& value, uint32_t& result) {
    unsigned long parsed = 0;
    try {
        std::size_t consumed = 0;
        parsed = std::stoul(value, &consumed);
        if (consumed != value.size() || parsed > 4294967295UL) return false;
    } catch (...) {
        return false;
    }
    result = static_cast<uint32_t>(parsed);
    return true;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    std::istringstream stream(line);
    while (std::getline(stream, field, '\t')) fields.push_back(field);
    return fields;
}

} // namespace

uint32_t ScoutingSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int ScoutingSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

ScoutingSystem::Scout* ScoutingSystem::findScout(uint16_t scoutId) {
    for (Scout& scout : scouts_) {
        if (scout.id == scoutId) return &scout;
    }
    return nullptr;
}

const ScoutingSystem::Scout* ScoutingSystem::findScout(uint16_t scoutId) const {
    for (const Scout& scout : scouts_) {
        if (scout.id == scoutId) return &scout;
    }
    return nullptr;
}

ScoutingSystem::Observation* ScoutingSystem::findObservation(uint16_t playerId) {
    for (Observation& observation : observations_) {
        if (observation.playerId == playerId) return &observation;
    }
    return nullptr;
}

const ScoutingSystem::Observation* ScoutingSystem::findObservation(uint16_t playerId) const {
    for (const Observation& observation : observations_) {
        if (observation.playerId == playerId) return &observation;
    }
    return nullptr;
}

void ScoutingSystem::createScouts(int count) {
    const int target = std::clamp(count, 2, 4);
    while (static_cast<int>(scouts_.size()) > target) scouts_.pop_back();
    while (static_cast<int>(scouts_.size()) < target) {
        const std::size_t index = scouts_.size();
        Scout scout;
        scout.id = static_cast<uint16_t>(index + 1);
        scout.name = scoutNames()[index % scoutNames().size()];
        scout.scope = defaultScopes()[index % defaultScopes().size()];
        scout.note = "Prioridade normal";
        scouts_.push_back(std::move(scout));
    }
}

void ScoutingSystem::initialize(const std::vector<MarketPlayer>& market, uint32_t seed) {
    scouts_.clear();
    candidates_.clear();
    observations_.clear();
    seed_ = seed;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    createScouts(2 + static_cast<int>(rng_.range(0, 2)));
    candidates_ = market;

    const int initialObservations = std::min<int>(
        static_cast<int>(candidates_.size()), static_cast<int>(scouts_.size()) * 4);
    for (int i = 0; i < initialObservations; ++i) {
        const int index = rng_.range(0, static_cast<int>(candidates_.size()) - 1);
        const MarketPlayer& player = candidates_[index];
        const uint16_t playerId = static_cast<uint16_t>(player.id);
        if (findObservation(playerId)) continue;
        Observation observation;
        observation.playerId = playerId;
        observation.playerName = player.name;
        observation.clubName = player.clubName;
        observation.rating = player.rating;
        observation.age = player.age;
        observation.position = player.position.empty() ? "N/A" : player.position;
        observation.knowledge = rng_.range(4, 12);
        observation.weeksObserved = 1;
        observations_.push_back(std::move(observation));
    }
}

ScoutAssignment ScoutingSystem::assignScout(uint16_t scoutId, const std::string& scope) {
    Scout* scout = findScout(scoutId);
    if (!scout) return {};

    scout->scope = scope.empty() ? defaultScopes()[(scoutId - 1) % defaultScopes().size()] : scope;
    scout->note = "Atribuicao ativa";
    return ScoutAssignment{scout->id, scout->name, scout->scope, scout->note};
}

void ScoutingSystem::setScoutCount(int count) {
    createScouts(count);
}

bool ScoutingSystem::matchesScope(const MarketPlayer& player, const std::string& scope) const {
    if (scope.empty()) return true;
    const std::string haystack = player.position + " " + player.clubName + " " + player.name;

    if (containsWord(scope, "forward") || containsWord(scope, "striker") ||
        containsWord(scope, "atacante") || containsWord(scope, "avante")) {
        return containsWord(haystack, "ST") || containsWord(haystack, "CF") ||
               containsWord(haystack, "LW") || containsWord(haystack, "RW") ||
               containsWord(haystack, "AM") || containsWord(haystack, "winger");
    }
    if (containsWord(scope, "midfield") || containsWord(scope, "meio") ||
        containsWord(scope, "midfielder")) {
        return containsWord(haystack, "CM") || containsWord(haystack, "DM") ||
               containsWord(haystack, "AM") || containsWord(haystack, "RM") ||
               containsWord(haystack, "LM") || containsWord(haystack, "mid");
    }
    if (containsWord(scope, "defender") || containsWord(scope, "defesa") ||
        containsWord(scope, "zagueiro")) {
        return containsWord(haystack, "CB") || containsWord(haystack, "LB") ||
               containsWord(haystack, "RB") || containsWord(haystack, "WB");
    }
    if (containsWord(scope, "goalkeeper") || containsWord(scope, "goleiro")) {
        return containsWord(haystack, "GK") || containsWord(haystack, "goalkeeper");
    }
    if (containsWord(scope, "brazil") || containsWord(scope, "brasil")) {
        return containsWord(player.clubName, "Brazil") || containsWord(player.clubName, "Brasil");
    }
    if (containsWord(scope, "european") || containsWord(scope, "europeu")) {
        return !containsWord(player.clubName, "Brazil") && !containsWord(player.clubName, "Brasil");
    }
    return true;
}

void ScoutingSystem::observe(uint16_t playerId) {
    if (findObservation(playerId)) return;
    const auto found = std::find_if(candidates_.begin(), candidates_.end(), [playerId](const MarketPlayer& player) {
        return static_cast<uint16_t>(player.id) == playerId;
    });
    if (found == candidates_.end()) return;

    Observation observation;
    observation.playerId = playerId;
    observation.playerName = found->name;
    observation.clubName = found->clubName;
    observation.rating = found->rating;
    observation.age = found->age;
    observation.position = found->position.empty() ? "N/A" : found->position;
    observation.knowledge = rng_.range(3, 8);
    observation.weeksObserved = 1;
    observations_.push_back(std::move(observation));
}

void ScoutingSystem::advanceWeek() {
    for (Observation& observation : observations_) {
        observation.knowledge = std::min(100, observation.knowledge + rng_.range(1, 4));
        ++observation.weeksObserved;
    }

    const int newObservations = std::max(1, static_cast<int>(scouts_.size()) / 2);
    for (int i = 0; i < newObservations; ++i) {
        const auto& scout = scouts_[static_cast<std::size_t>(rng_.range(0, static_cast<int>(scouts_.size()) - 1))];
        std::vector<int> matching;
        for (std::size_t candidateIndex = 0; candidateIndex < candidates_.size(); ++candidateIndex) {
            const MarketPlayer& player = candidates_[candidateIndex];
            if (findObservation(static_cast<uint16_t>(player.id))) continue;
            if (matchesScope(player, scout.scope)) matching.push_back(static_cast<int>(candidateIndex));
        }
        if (matching.empty()) continue;
        const int selected = matching[static_cast<std::size_t>(rng_.range(0, static_cast<int>(matching.size()) - 1))];
        observe(static_cast<uint16_t>(candidates_[static_cast<std::size_t>(selected)].id));
    }
}

std::vector<std::string> ScoutingSystem::notesFor(const Observation& observation) const {
    std::vector<std::string> notes;
    if (observation.weeksObserved <= 1) {
        notes.push_back("Primeira avaliacao do jogador");
    } else {
        notes.push_back("Acompanhamento semanal concluido");
    }
    if (observation.rating >= 75) {
        notes.push_back("Potencial tecnico EVALUADO como elevado");
    } else if (observation.rating < 60) {
        notes.push_back("Nivel tecnico abaixo da media observada");
    }
    if (observation.age <= 21) {
        notes.push_back("Jovem com horizonte de desenvolvimento");
    } else if (observation.age >= 31) {
        notes.push_back("Experiencia e consistencia em evidencia");
    }
    if (observation.knowledge >= 50) {
        notes.push_back("Relatorio com informacoes detalhadas");
    } else if (observation.knowledge >= 25) {
        notes.push_back("Relatorio intermediario disponivel");
    }
    return notes;
}

std::vector<ScoutReport> ScoutingSystem::reports() const {
    std::vector<ScoutReport> result;
    result.reserve(observations_.size());
    for (const Observation& observation : observations_) {
        ScoutReport report;
        report.playerId = observation.playerId;
        report.playerName = observation.playerName;
        report.clubName = observation.clubName;
        report.rating = observation.rating;
        report.age = observation.age;
        report.position = observation.position;
        report.knowledge = std::clamp(observation.knowledge, 0, 100);
        report.notes = notesFor(observation);
        result.push_back(std::move(report));
    }
    std::sort(result.begin(), result.end(), [](const ScoutReport& left, const ScoutReport& right) {
        if (left.knowledge != right.knowledge) return left.knowledge > right.knowledge;
        return left.playerId < right.playerId;
    });
    return result;
}

int ScoutingSystem::knowledgeOf(uint16_t playerId) const {
    const Observation* observation = findObservation(playerId);
    return observation ? std::clamp(observation->knowledge, 0, 100) : 0;
}

std::vector<std::string> ScoutingSystem::summary() const {
    std::vector<std::string> result;
    result.push_back("Central de olheiros: " + std::to_string(scouts_.size()) + " olheiros");
    for (const Scout& scout : scouts_) {
        result.push_back(scout.name + " - " + scout.scope + " (" + scout.note + ")");
    }

    int totalKnowledge = 0;
    int highestKnowledge = 0;
    for (const Observation& observation : observations_) {
        totalKnowledge += observation.knowledge;
        highestKnowledge = std::max(highestKnowledge, observation.knowledge);
    }
    const int average = observations_.empty()
                            ? 0
                            : totalKnowledge / static_cast<int>(observations_.size());
    result.push_back("Jogadores observados: " + std::to_string(observations_.size()));
    result.push_back("Conhecimento medio: " + std::to_string(average) + "%");
    result.push_back("Melhor conhecimento: " + std::to_string(highestKnowledge) + "%");

    const std::vector<ScoutReport> currentReports = reports();
    for (std::size_t i = 0; i < std::min<std::size_t>(3, currentReports.size()); ++i) {
        const ScoutReport& report = currentReports[i];
        result.push_back(report.playerName + " (" + report.clubName + "): " +
                         std::to_string(report.knowledge) + "% de conhecimento");
    }
    return result;
}

std::string ScoutingSystem::serialize() const {
    std::ostringstream stream;
    stream << "SCOUTING1\n";
    stream << "R\t" << rng_.state << '\t' << seed_ << '\n';
    stream << "S\t" << scouts_.size() << '\n';
    for (const Scout& scout : scouts_) {
        stream << "A\t" << scout.id << '\t' << escapeField(scout.name) << '\t'
               << escapeField(scout.scope) << '\t' << escapeField(scout.note) << '\n';
    }
    stream << "C\t" << candidates_.size() << '\n';
    for (const MarketPlayer& player : candidates_) {
        stream << "M\t" << player.id << '\t' << escapeField(player.name) << '\t'
               << player.rating << '\t' << player.age << '\t' << player.clubId << '\t'
               << escapeField(player.clubName) << '\t' << player.value << '\t' << player.wage << '\t'
               << player.contractYearsLeft << '\t' << player.potential << '\t'
               << escapeField(player.position) << '\t' << player.reputation << '\t'
               << player.contract.yearsRemaining << '\t' << player.contract.annualWage << '\t'
               << player.contract.releaseClause << '\n';
    }
    stream << "O\t" << observations_.size() << '\n';
    for (const Observation& observation : observations_) {
        stream << "P\t" << observation.playerId << '\t' << escapeField(observation.playerName) << '\t'
               << escapeField(observation.clubName) << '\t' << observation.rating << '\t'
               << observation.age << '\t' << escapeField(observation.position) << '\t'
               << observation.knowledge << '\t' << observation.weeksObserved << '\n';
    }
    return stream.str();
}

ScoutingSystem ScoutingSystem::deserialize(const std::string& serialized) {
    ScoutingSystem system;
    std::istringstream stream(serialized);
    std::string line;
    if (!std::getline(stream, line) || line != "SCOUTING1") return system;

    bool sawHeader = false;
    while (std::getline(stream, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        const char type = fields[0][0];

        if (type == 'R') {
            if (fields.size() != 3) return {};
            uint64_t state = 0;
            try {
                std::size_t consumed = 0;
                state = std::stoull(fields[1], &consumed);
                if (consumed != fields[1].size()) return {};
                const std::size_t seedConsumed = 0;
                (void)seedConsumed;
            } catch (...) {
                return {};
            }
            uint32_t seed = 0;
            if (!parseUnsigned32(fields[2], seed)) return {};
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            sawHeader = true;
        } else if (type == 'S') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0 || count > 4) return {};
            system.scouts_.clear();
            for (int i = 0; i < count; ++i) {
                Scout scout;
                scout.id = static_cast<uint16_t>(i + 1);
                system.scouts_.push_back(std::move(scout));
            }
        } else if (type == 'A') {
            if (fields.size() != 5) return {};
            Scout scout;
            if (!parseUnsigned16(fields[1], scout.id)) return {};
            if (!unescapeField(fields[2], scout.name) || !unescapeField(fields[3], scout.scope) ||
                !unescapeField(fields[4], scout.note)) {
                return {};
            }
            system.scouts_.push_back(std::move(scout));
        } else if (type == 'C') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0) return {};
            system.candidates_.clear();
            system.candidates_.reserve(static_cast<std::size_t>(count));
        } else if (type == 'M') {
            if (fields.size() != 16) return {};
            MarketPlayer player;
            int id = 0;
            if (!parseInt(fields[1], id) || id < 0) return {};
            player.id = id;
            if (!unescapeField(fields[2], player.name) || !parseInt(fields[3], player.rating) ||
                !parseInt(fields[4], player.age) || !parseUnsigned16(fields[5], player.clubId) ||
                !unescapeField(fields[6], player.clubName)) {
                return {};
            }
            long value = 0;
            long wage = 0;
            int contractYears = 0;
            int potential = 0;
            int reputation = 0;
            int contractRemaining = 0;
            long annualWage = 0;
            long releaseClause = 0;
            if (!parseLong(fields[7], value) || !parseLong(fields[8], wage) ||
                !parseInt(fields[9], contractYears) || !parseInt(fields[10], potential) ||
                !unescapeField(fields[11], player.position) || !parseInt(fields[12], reputation) ||
                !parseInt(fields[13], contractRemaining) || !parseLong(fields[14], annualWage) ||
                !parseLong(fields[15], releaseClause)) {
                return {};
            }
            player.value = value;
            player.wage = wage;
            player.contractYearsLeft = contractYears;
            player.potential = potential;
            player.reputation = reputation;
            player.contract.yearsRemaining = contractRemaining;
            player.contract.annualWage = annualWage;
            player.contract.releaseClause = releaseClause;
            system.candidates_.push_back(std::move(player));
        } else if (type == 'O') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0) return {};
            system.observations_.clear();
        } else if (type == 'P') {
            if (fields.size() != 9) return {};
            Observation observation;
            if (!parseUnsigned16(fields[1], observation.playerId) ||
                !unescapeField(fields[2], observation.playerName) ||
                !unescapeField(fields[3], observation.clubName) ||
                !parseInt(fields[4], observation.rating) || !parseInt(fields[5], observation.age) ||
                !unescapeField(fields[6], observation.position) ||
                !parseInt(fields[7], observation.knowledge) || !parseInt(fields[8], observation.weeksObserved)) {
                return {};
            }
            observation.knowledge = std::clamp(observation.knowledge, 0, 100);
            observation.weeksObserved = std::max(0, observation.weeksObserved);
            system.observations_.push_back(std::move(observation));
        } else {
            return {};
        }
    }
    if (!sawHeader) return {};
    return system;
}

} // namespace fcm
