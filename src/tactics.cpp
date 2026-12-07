#include "tactics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

#include "game.hpp"

namespace fcm {

namespace {

constexpr const char* kTacticsHeader = "FCM26_TACTICS_V1";
constexpr const char* kTeamTalkHeader = "FCM26_TEAMTALK_V1";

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
    return static_cast<bool>(stream >> value) && stream.eof();
}

bool parseUint64(const std::string& text, uint64_t& value) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> value) && stream.eof();
}

bool parseUint32(const std::string& text, uint32_t& value) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> value) && stream.eof();
}

bool parseDouble(const std::string& text, double& value) {
    std::istringstream stream(text);
    return static_cast<bool>(stream >> value) && stream.eof();
}

std::string formatDouble(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2) << value;
    return stream.str();
}

std::string formatSigned(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2);
    if (value >= 0.0) stream << '+';
    stream << value;
    return stream.str();
}

int clampAxisValue(int value) {
    return std::clamp(value, TacticsModule::kMinValue, TacticsModule::kMaxValue);
}

int clampMorale(int value) { return std::clamp(value, 0, 100); }
int clampConfidence(int value) { return std::clamp(value, 0, 100); }

struct PresetDefinition {
    const char* name;
    std::array<int, kTacticalAxisCount> values;
};

const std::array<PresetDefinition, 6>& presetTable() {
    static const std::array<PresetDefinition, 6> presets{{
        {"Posse", {12, 8, 8, 18, 12, 10, 12, 18}},
        {"Contra-ataque", {6, 14, 16, 8, 6, 6, 8, 10}},
        {"Equilibrado", {10, 10, 10, 10, 10, 10, 10, 10}},
        {"Defensivo", {4, 10, 6, 8, 16, 5, 16, 8}},
        {"Ofensivo", {17, 12, 16, 14, 6, 13, 6, 12}},
        {"Pressão alta", {13, 19, 14, 10, 12, 14, 10, 10}},
    }};
    return presets;
}

const char* roleNameFor(Position position) noexcept {
    switch (position) {
    case Position::Goalkeeper: return "Goleiro";
    case Position::Defender: return "Zagueiro";
    case Position::Midfielder: return "Meia";
    case Position::Forward: return "Atacante";
    }
    return "Jogador";
}

} // namespace

const char* tacticalAxisName(TacticalAxis axis) noexcept {
    switch (axis) {
    case TacticalAxis::Mentality: return "Mentalidade";
    case TacticalAxis::Pressing: return "Pressao";
    case TacticalAxis::Tempo: return "Ritmo";
    case TacticalAxis::TeamWidth: return "Largura da equipe";
    case TacticalAxis::DefenceWidth: return "Dimensao da defesa";
    case TacticalAxis::DefenceLine: return "Linha de defesa";
    case TacticalAxis::DefensiveBalance: return "Balanco defensivo";
    case TacticalAxis::Distribution: return "Distribuicao";
    case TacticalAxis::Count: break;
    }
    return "Eixo";
}

const char* tacticalAxisDescription(TacticalAxis axis) noexcept {
    switch (axis) {
    case TacticalAxis::Mentality:
        return "Equilíbrio entre atacar e recuar: valores altos empurram o time para o ataque.";
    case TacticalAxis::Pressing:
        return "Intensidade da marcação e da recuperação de bola no campo do adversário.";
    case TacticalAxis::Tempo:
        return "Velocidade com que o time conduz o jogo e ataca a defesa adversária.";
    case TacticalAxis::TeamWidth:
        return "Abertura lateral das linhas: mais largura cria mais espaço e mais passes.";
    case TacticalAxis::DefenceWidth:
        return "Abertura lateral da defesa: protege o centro e cede os flancos.";
    case TacticalAxis::DefenceLine:
        return "Altura da linha defensiva: linhas altas pressionam e deixam espaco atras.";
    case TacticalAxis::DefensiveBalance:
        return "Equilibrio do bloco defensivo entre antecipacao e recuo.";
    case TacticalAxis::Distribution:
        return "Forma como a bola sai do goleiro e circula entre os setores do time.";
    case TacticalAxis::Count: break;
    }
    return "";
}

const char* teamTalkMomentName(TeamTalkMoment moment) noexcept {
    switch (moment) {
    case TeamTalkMoment::PreMatch: return "Pre-jogo";
    case TeamTalkMoment::PostMatch: return "Pos-jogo";
    }
    return "Reuniao";
}

const char* teamTalkOptionName(TeamTalkOption option) noexcept {
    switch (option) {
    case TeamTalkOption::DemandMore: return "Exigir mais";
    case TeamTalkOption::Praise: return "Elogiar";
    case TeamTalkOption::Grumble: return "Resmungar";
    case TeamTalkOption::SetGoals: return "Estabelecer metas";
    }
    return "Reuniao";
}

const char* teamTalkOptionDescription(TeamTalkOption option) noexcept {
    switch (option) {
    case TeamTalkOption::DemandMore:
        return "Pressionar o elenco por um esforco maior: aumenta a confianca, mas desgasta o moral.";
    case TeamTalkOption::Praise:
        return "Elogiar o desempenho recente: moral, confianca e quimica sobem.";
    case TeamTalkOption::Grumble:
        return "Criticar o time em voz alta: moral e confianca caem, a quimica piora.";
    case TeamTalkOption::SetGoals:
        return "Estabelecer metas coletivas: foco, confianca e quimica melhoram.";
    }
    return "";
}

// ---------------------------------------------------------------------------
// TeamTalkSystem
// ---------------------------------------------------------------------------

uint32_t TeamTalkSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int TeamTalkSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

void TeamTalkSystem::initialize(uint32_t seed) {
    members_.clear();
    groups_.clear();
    history_.clear();
    seed_ = seed;
    nextMeetingId_ = 1;
    tactics_.fill(TacticsModule::kNeutralValue);
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
}

void TeamTalkSystem::setSquad(const std::vector<Player>& squad) {
    members_.clear();
    members_.reserve(squad.size());
    for (const Player& player : squad) {
        Member member;
        member.id = static_cast<int>(player.id);
        member.name = player.name;
        member.position = player.position;
        member.rating = player.rating;
        member.role = roleNameFor(player.position);
        member.moraleCoefficient = 1.0;
        members_.push_back(std::move(member));
    }
}

void TeamTalkSystem::setPlayerRoles(const std::vector<PlayerRole>& roles) {
    for (const PlayerRole& role : roles) {
        for (Member& member : members_) {
            if (member.id != static_cast<int>(role.playerId)) continue;
            if (!role.role.empty()) member.role = role.role;
            member.moraleCoefficient = member.role.find("Capit") != std::string::npos ? 1.4 : 1.0;
        }
    }
}

void TeamTalkSystem::setMoraleCoefficient(int playerId, double coefficient) {
    for (Member& member : members_) {
        if (member.id != playerId) continue;
        member.moraleCoefficient = std::clamp(coefficient, 0.25, 2.5);
    }
}

void TeamTalkSystem::setTactics(const std::array<int, kTacticalAxisCount>& values) {
    for (std::size_t i = 0; i < kTacticalAxisCount; ++i) {
        tactics_[i] = clampAxisValue(values[i]);
    }
}

const char* TeamTalkSystem::resultGroupName(int result) noexcept {
    switch (result) {
    case 1: return "Vitorias";
    case 2: return "Empates";
    case 3: return "Derrotas";
    default: break;
    }
    return "Todos";
}

void TeamTalkSystem::recordMatchParticipants(bool win, bool draw, const std::vector<int>& playerIds) {
    const int result = win ? 1 : (draw ? 2 : 3);
    for (int playerId : playerIds) {
        for (Member& member : members_) {
            if (member.id == playerId) {
                member.lastResult = result;
                break;
            }
        }
    }
}

std::vector<TeamTalkGroup> TeamTalkSystem::groups() const {
    if (!groups_.empty()) return groups_;

    std::vector<TeamTalkGroup> result;
    TeamTalkGroup all;
    all.name = "Elenco";
    for (const Member& member : members_) {
        all.playerIds.push_back(member.id);
        all.playerNames.push_back(member.name);
    }
    result.push_back(std::move(all));

    for (int code : {1, 2, 3}) {
        TeamTalkGroup group;
        group.name = resultGroupName(code);
        for (const Member& member : members_) {
            if (member.lastResult != code) continue;
            group.playerIds.push_back(member.id);
            group.playerNames.push_back(member.name);
        }
        if (!group.playerIds.empty()) result.push_back(std::move(group));
    }
    return result;
}

void TeamTalkSystem::setGroups(std::vector<TeamTalkGroup> groups) {
    groups_ = std::move(groups);
}

std::vector<int> TeamTalkSystem::playersInGroup(const std::string& groupName) const {
    for (const TeamTalkGroup& group : groups()) {
        if (group.name == groupName) return group.playerIds;
    }
    std::vector<int> all;
    all.reserve(members_.size());
    for (const Member& member : members_) all.push_back(member.id);
    return all;
}

const TeamTalkSystem::Member* TeamTalkSystem::findMember(int playerId) const {
    for (const Member& member : members_) {
        if (member.id == playerId) return &member;
    }
    return nullptr;
}

std::vector<int> TeamTalkSystem::participantsFor(const std::string& groupName,
                                                 TeamTalkMoment moment) const {
    if (!groupName.empty()) return playersInGroup(groupName);

    if (moment == TeamTalkMoment::PostMatch) {
        int bestResult = 0;
        std::size_t bestCount = 0;
        for (int code : {1, 2, 3}) {
            std::size_t count = 0;
            for (const Member& member : members_) {
                if (member.lastResult == code) ++count;
            }
            if (count > bestCount) {
                bestCount = count;
                bestResult = code;
            }
        }
        if (bestResult != 0 && bestCount > 0) {
            std::vector<int> ids;
            for (const Member& member : members_) {
                if (member.lastResult == bestResult) ids.push_back(member.id);
            }
            return ids;
        }
    }

    std::vector<int> all;
    all.reserve(members_.size());
    for (const Member& member : members_) all.push_back(member.id);
    return all;
}

int TeamTalkSystem::moraleDeltaFor(TeamTalkOption option, const Member& member) const {
    int base = 0;
    switch (option) {
    case TeamTalkOption::DemandMore: base = -3; break;
    case TeamTalkOption::Praise: base = 4; break;
    case TeamTalkOption::Grumble: base = -2; break;
    case TeamTalkOption::SetGoals: base = 1; break;
    }

    double delta = static_cast<double>(base) * member.moraleCoefficient;
    if (base < 0 && member.rating < 62) delta -= 0.5;
    if (base > 0 && member.rating >= 75) delta += 0.5;
    return static_cast<int>(std::lround(delta));
}

int TeamTalkSystem::chemistryDeltaFor(TeamTalkOption option, const Member& member) const {
    int base = 0;
    switch (option) {
    case TeamTalkOption::DemandMore: base = -1; break;
    case TeamTalkOption::Praise: base = 2; break;
    case TeamTalkOption::Grumble: base = -1; break;
    case TeamTalkOption::SetGoals: base = 3; break;
    }
    const double scale = std::min(member.moraleCoefficient, 1.5);
    return static_cast<int>(std::lround(static_cast<double>(base) * scale));
}

int TeamTalkSystem::confidenceDeltaFor(TeamTalkOption option, const Member& member) const {
    int base = 0;
    switch (option) {
    case TeamTalkOption::DemandMore: base = 1; break;
    case TeamTalkOption::Praise: base = 3; break;
    case TeamTalkOption::Grumble: base = -2; break;
    case TeamTalkOption::SetGoals: base = 2; break;
    }
    if (option == TeamTalkOption::SetGoals && member.rating >= 72) base += 1;
    return base;
}

std::string TeamTalkSystem::buildConversation(TeamTalkMoment moment,
                                              TeamTalkOption option,
                                              const std::vector<int>& participants) const {
    std::ostringstream text;
    std::vector<std::string> names;
    for (int playerId : participants) {
        const Member* member = findMember(playerId);
        if (!member) continue;
        names.push_back(member->name + " (" + member->role + ")");
    }

    std::string roster;
    for (std::size_t i = 0; i < names.size() && i < 3; ++i) {
        if (i > 0) roster += ", ";
        roster += names[i];
    }
    if (names.size() > 3) roster += " e mais " + std::to_string(names.size() - 3) + " jogador(es)";

    switch (option) {
    case TeamTalkOption::DemandMore:
        text << (moment == TeamTalkMoment::PreMatch ? "Pre-jogo: " : "Pos-jogo: ");
        text << "exijo mais de " << roster << ". Nao satisfeitos, vamos pressionar mais alto.";
        break;
    case TeamTalkOption::Praise:
        text << (moment == TeamTalkMoment::PreMatch ? "Pre-jogo: " : "Pos-jogo: ");
        text << "parabens a " << roster << ". O comportamento de hoje foi excelso.";
        break;
    case TeamTalkOption::Grumble:
        text << (moment == TeamTalkMoment::PreMatch ? "Pre-jogo: " : "Pos-jogo: ");
        text << "nao gostei do que vi de " << roster << ". Podem fazer muito melhor.";
        break;
    case TeamTalkOption::SetGoals:
        text << (moment == TeamTalkMoment::PreMatch ? "Pre-jogo: " : "Pos-jogo: ");
        text << "a meta de hoje e clara: " << roster << " deve buscar o objetivo do time.";
        break;
    }
    return text.str();
}

TeamTalkResult TeamTalkSystem::conduct(TeamTalkMoment moment,
                                        TeamTalkOption option,
                                        Squad& squad,
                                        const std::string& groupName) {
    TeamTalkResult result;
    result.meetingId = nextMeetingId_++;
    result.moment = moment;
    result.option = option;
    result.groupName = groupName.empty() ? std::string("Elenco") : groupName;

    const std::vector<int> participants = participantsFor(groupName, moment);
    if (participants.empty()) return result;

    int moraleTotal = 0;
    int chemistryTotal = 0;
    for (int playerId : participants) {
        const Member* member = findMember(playerId);
        if (!member) continue;

        const TrainablePlayer* current = squad.find(playerId);
        const int currentMorale = current ? current->morale : 70;

        int moraleDelta = moraleDeltaFor(option, *member);
        if (moraleDelta < 0 && currentMorale < 40) moraleDelta = static_cast<int>(std::lround(moraleDelta * 1.25));
        if (moraleDelta > 0 && currentMorale > 80) moraleDelta = static_cast<int>(std::lround(moraleDelta * 0.6));

        const int chemistryDelta = chemistryDeltaFor(option, *member);
        const int confidenceDelta = confidenceDeltaFor(option, *member);

        TeamTalkEffect effect;
        effect.playerId = member->id;
        effect.playerName = member->name;
        effect.role = member->role;
        effect.moraleDelta = moraleDelta;
        effect.chemistryDelta = chemistryDelta;
        effect.confidenceDelta = confidenceDelta;
        effect.moraleCoefficient = member->moraleCoefficient;

        if (TrainablePlayer* destination = squad.find(playerId)) {
            destination->morale = clampMorale(destination->morale + moraleDelta);
            destination->confidence = clampConfidence(destination->confidence + confidenceDelta);
        }

        moraleTotal += moraleDelta;
        chemistryTotal += chemistryDelta;
        result.effects.push_back(std::move(effect));
    }

    if (result.effects.empty()) return result;

    result.applied = true;
    result.chemistryDelta = static_cast<int>(std::lround(
        static_cast<double>(chemistryTotal) / static_cast<double>(result.effects.size())));
    result.averageMoraleDelta = static_cast<int>(std::lround(
        static_cast<double>(moraleTotal) / static_cast<double>(result.effects.size())));
    result.text = buildConversation(moment, option, participants);
    history_.push_back(result);
    return result;
}

std::vector<TeamTalkResult> TeamTalkSystem::history() const {
    return history_;
}

std::vector<std::string> TeamTalkSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Team Talk: " + std::to_string(history_.size()) + " reuniao(oes) registrada(s)");
    for (const TeamTalkGroup& group : groups()) {
        lines.push_back("Grupo " + group.name + ": " + std::to_string(group.playerIds.size()) +
                        " jogador(es)" +
                        (group.playerNames.empty() ? "" : " (" + group.playerNames.front() + ")"));
    }
    for (const TeamTalkResult& entry : history_) {
        lines.push_back(std::string(teamTalkMomentName(entry.moment)) + " / " +
                        teamTalkOptionName(entry.option) + " / " + entry.groupName + ": " +
                        entry.text + " [moral " +
                        (entry.averageMoraleDelta >= 0 ? "+" : "") +
                        std::to_string(entry.averageMoraleDelta) + ", quimica " +
                        (entry.chemistryDelta >= 0 ? "+" : "") +
                        std::to_string(entry.chemistryDelta) + "]");
    }
    return lines;
}

std::string TeamTalkSystem::serialize() const {
    std::ostringstream output;
    output << kTeamTalkHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << nextMeetingId_ << '\n';
    output << "TACTICS";
    for (std::size_t i = 0; i < kTacticalAxisCount; ++i) output << '|' << tactics_[i];
    output << '\n';
    for (const Member& member : members_) {
        output << "MEMBER|" << member.id << '|' << escapeField(member.name) << '|'
               << static_cast<int>(member.position) << '|'
               << member.rating << '|' << member.lastResult << '|' << escapeField(member.role) << '|'
               << formatDouble(member.moraleCoefficient) << '\n';
    }
    for (const TeamTalkGroup& group : groups_) {
        output << "GROUP|" << escapeField(group.name);
        for (int playerId : group.playerIds) output << '|' << playerId;
        output << '\n';
    }
    for (const TeamTalkResult& entry : history_) {
        output << "TALK|" << entry.meetingId << '|' << static_cast<int>(entry.moment) << '|'
               << static_cast<int>(entry.option) << '|' << escapeField(entry.groupName) << '|'
               << entry.chemistryDelta << '|' << entry.averageMoraleDelta << '|'
               << escapeField(entry.text) << '\n';
        for (const TeamTalkEffect& effect : entry.effects) {
            output << "EFFECT|" << entry.meetingId << '|' << effect.playerId << '|'
                   << escapeField(effect.playerName) << '|' << escapeField(effect.role) << '|'
                   << effect.moraleDelta << '|' << effect.chemistryDelta << '|'
                   << effect.confidenceDelta << '|' << formatDouble(effect.moraleCoefficient) << '\n';
        }
    }
    return output.str();
}

TeamTalkSystem TeamTalkSystem::deserialize(const std::string& serialized) {
    TeamTalkSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kTeamTalkHeader) return system;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;

        if (fields[0] == "META") {
            if (fields.size() != 4) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            uint64_t meetingId = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseUint64(fields[3], meetingId)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.nextMeetingId_ = meetingId == 0 ? 1 : meetingId;
            sawMeta = true;
        } else if (fields[0] == "TACTICS") {
            if (fields.size() != kTacticalAxisCount + 1) return {};
            for (std::size_t i = 0; i < kTacticalAxisCount; ++i) {
                int value = 0;
                if (!parseInt(fields[i + 1], value)) return {};
                system.tactics_[i] = clampAxisValue(value);
            }
        } else if (fields[0] == "MEMBER") {
            if (fields.size() != 8) return {};
            Member member;
            int id = 0;
            int position = 0;
            int rating = 0;
            int lastResult = 0;
            double coefficient = 1.0;
            if (!parseInt(fields[1], id) || !parseInt(fields[3], position) ||
                !parseInt(fields[4], rating) || !parseInt(fields[5], lastResult) ||
                !parseDouble(fields[7], coefficient)) {
                return {};
            }
            member.id = id;
            member.name = unescapeField(fields[2]);
            member.position = position == 0   ? Position::Goalkeeper
                              : position == 1 ? Position::Defender
                              : position == 2 ? Position::Midfielder
                                              : Position::Forward;
            member.rating = rating;
            member.lastResult = lastResult;
            member.role = unescapeField(fields[6]);
            member.moraleCoefficient = coefficient;
            system.members_.push_back(std::move(member));
        } else if (fields[0] == "GROUP") {
            if (fields.size() < 2) return {};
            TeamTalkGroup group;
            group.name = unescapeField(fields[1]);
            for (std::size_t i = 2; i < fields.size(); ++i) {
                int playerId = 0;
                if (!parseInt(fields[i], playerId)) return {};
                group.playerIds.push_back(playerId);
                const Member* member = system.findMember(playerId);
                group.playerNames.push_back(member ? member->name : std::string());
            }
            system.groups_.push_back(std::move(group));
        } else if (fields[0] == "TALK") {
            if (fields.size() != 8) return {};
            TeamTalkResult entry;
            uint64_t meetingId = 0;
            int moment = 0;
            int option = 0;
            if (!parseUint64(fields[1], meetingId) || !parseInt(fields[2], moment) ||
                !parseInt(fields[3], option) || !parseInt(fields[5], entry.chemistryDelta) ||
                !parseInt(fields[6], entry.averageMoraleDelta)) {
                return {};
            }
            entry.meetingId = meetingId;
            entry.moment = static_cast<TeamTalkMoment>(std::clamp(moment, 0, 1));
            entry.option = static_cast<TeamTalkOption>(std::clamp(option, 0, 3));
            entry.groupName = unescapeField(fields[4]);
            entry.text = unescapeField(fields[7]);
            entry.applied = true;
            system.history_.push_back(std::move(entry));
        } else if (fields[0] == "EFFECT") {
            if (fields.size() != 9) return {};
            uint64_t meetingId = 0;
            int playerId = 0;
            TeamTalkEffect effect;
            double coefficient = 1.0;
            if (!parseUint64(fields[1], meetingId) || !parseInt(fields[2], playerId) ||
                !parseInt(fields[5], effect.moraleDelta) || !parseInt(fields[6], effect.chemistryDelta) ||
                !parseInt(fields[7], effect.confidenceDelta) || !parseDouble(fields[8], coefficient)) {
                return {};
            }
            effect.playerId = playerId;
            effect.playerName = unescapeField(fields[3]);
            effect.role = unescapeField(fields[4]);
            effect.moraleCoefficient = coefficient;
            for (TeamTalkResult& entry : system.history_) {
                if (entry.meetingId != meetingId) continue;
                entry.effects.push_back(std::move(effect));
                break;
            }
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

// ---------------------------------------------------------------------------
// TacticsModule
// ---------------------------------------------------------------------------

uint32_t TacticsModule::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int TacticsModule::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

std::string TacticsModule::roleFor(Position position) const {
    return roleNameFor(position);
}

void TacticsModule::initialize(uint32_t seed) {
    seed_ = seed;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0x94d049bb133111ebULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();
    members_.clear();
    values_ = presetValues("Equilibrado");
    teamTalk_.initialize(seed);
    rebuildTeamTalkTactics();
}

void TacticsModule::initialize(const std::vector<Player>& squad, uint32_t seed) {
    initialize(seed);
    setSquad(squad);
}

void TacticsModule::setSquad(const std::vector<Player>& squad) {
    members_.clear();
    members_.reserve(squad.size());
    for (const Player& player : squad) {
        Member member;
        member.id = static_cast<int>(player.id);
        member.name = player.name;
        member.position = player.position;
        member.rating = player.rating;
        member.role = roleFor(player.position);

        int baseMentality = 10;
        int basePressing = 10;
        switch (player.position) {
        case Position::Goalkeeper:
            baseMentality = 7;
            basePressing = 7;
            break;
        case Position::Defender:
            baseMentality = 7;
            basePressing = 13;
            break;
        case Position::Midfielder:
            baseMentality = 10;
            basePressing = 10;
            break;
        case Position::Forward:
            baseMentality = 14;
            basePressing = 8;
            break;
        }

        const int ratingTilt = std::clamp((player.rating - 65) / 5, -2, 3);
        member.preferredMentality = clampAxisValue(baseMentality + ratingTilt + rng_.range(-2, 2));
        member.preferredPressing = clampAxisValue(basePressing - ratingTilt / 2 + rng_.range(-2, 2));
        member.moraleCoefficient = 1.0;
        members_.push_back(std::move(member));
    }
    teamTalk_.setSquad(squad);
}

void TacticsModule::setPlayerRoles(const std::vector<PlayerRole>& roles) {
    for (const PlayerRole& role : roles) {
        for (Member& member : members_) {
            if (member.id != static_cast<int>(role.playerId)) continue;
            if (!role.role.empty()) member.role = role.role;
            member.moraleCoefficient = member.role.find("Capit") != std::string::npos ? 1.4 : 1.0;
        }
    }
    teamTalk_.setPlayerRoles(roles);
}

int TacticsModule::get(TacticalAxis axis) const {
    const std::size_t index = static_cast<std::size_t>(axis);
    if (index >= kTacticalAxisCount) return kNeutralValue;
    return values_[index];
}

void TacticsModule::set(TacticalAxis axis, int value) {
    const std::size_t index = static_cast<std::size_t>(axis);
    if (index >= kTacticalAxisCount) return;
    values_[index] = clampAxisValue(value);
    rebuildTeamTalkTactics();
}

void TacticsModule::setAll(const std::array<int, kTacticalAxisCount>& values) {
    for (std::size_t i = 0; i < kTacticalAxisCount; ++i) {
        values_[i] = clampAxisValue(values[i]);
    }
    rebuildTeamTalkTactics();
}

void TacticsModule::rebuildTeamTalkTactics() {
    teamTalk_.setTactics(values_);
}

bool TacticsModule::applyPreset(const std::string& presetName) {
    for (const PresetDefinition& preset : presetTable()) {
        if (presetName != preset.name) continue;
        values_ = preset.values;
        rebuildTeamTalkTactics();
        return true;
    }
    return false;
}

std::vector<std::string> TacticsModule::presetNames() const {
    std::vector<std::string> names;
    names.reserve(presetTable().size());
    for (const PresetDefinition& preset : presetTable()) names.emplace_back(preset.name);
    return names;
}

std::array<int, kTacticalAxisCount> TacticsModule::presetValues(const std::string& presetName) {
    for (const PresetDefinition& preset : presetTable()) {
        if (presetName == preset.name) return preset.values;
    }
    return presetValues("Equilibrado");
}

TacticsModifiers TacticsModule::modifiers() const {
    TacticsModifiers modifiers;
    const auto delta = [&](TacticalAxis axis) {
        return static_cast<double>(get(axis) - kNeutralValue);
    };

    const double mentality = delta(TacticalAxis::Mentality);
    modifiers.attack += 0.85 * mentality;
    modifiers.defence -= 0.70 * mentality;
    modifiers.midfield += 0.15 * mentality;
    modifiers.goalkeeper -= 0.18 * mentality;
    modifiers.physicalWear += 0.12 * mentality;
    modifiers.injuryRisk += 0.0008 * std::max(0.0, mentality);

    const double pressing = delta(TacticalAxis::Pressing);
    modifiers.defence += 0.70 * pressing;
    modifiers.midfield += 0.55 * pressing;
    modifiers.attack += 0.20 * pressing;
    modifiers.goalkeeper -= 0.08 * pressing;
    modifiers.physicalWear += 0.45 * pressing;
    modifiers.injuryRisk += 0.0035 * std::max(0.0, pressing);
    modifiers.chemistry -= 0.05 * std::abs(pressing);

    const double tempo = delta(TacticalAxis::Tempo);
    modifiers.attack += 0.55 * tempo;
    modifiers.midfield += 0.45 * tempo;
    modifiers.defence -= 0.30 * tempo;
    modifiers.physicalWear += 0.30 * tempo;
    modifiers.injuryRisk += 0.0018 * std::max(0.0, tempo);
    modifiers.chemistry += 0.03 * tempo;

    const double width = delta(TacticalAxis::TeamWidth);
    modifiers.attack += 0.30 * width;
    modifiers.midfield += 0.25 * width;
    modifiers.defence -= 0.20 * width;
    modifiers.goalkeeper -= 0.12 * width;
    modifiers.physicalWear += 0.12 * width;

    const double defenceWidth = delta(TacticalAxis::DefenceWidth);
    modifiers.defence += 0.45 * defenceWidth;
    modifiers.midfield += 0.20 * defenceWidth;
    modifiers.attack -= 0.15 * defenceWidth;
    modifiers.goalkeeper += 0.12 * defenceWidth;
    modifiers.chemistry += 0.02 * defenceWidth;

    const double defenceLine = delta(TacticalAxis::DefenceLine);
    modifiers.attack += 0.25 * defenceLine;
    modifiers.midfield += 0.20 * defenceLine;
    modifiers.defence -= 0.25 * defenceLine;
    modifiers.goalkeeper -= 0.30 * defenceLine;
    modifiers.injuryRisk += 0.0012 * std::max(0.0, defenceLine);
    modifiers.chemistry += 0.02 * defenceLine;

    const double balance = delta(TacticalAxis::DefensiveBalance);
    modifiers.defence += 0.65 * balance;
    modifiers.midfield += 0.30 * balance;
    modifiers.attack -= 0.25 * balance;
    modifiers.physicalWear += 0.10 * balance;
    modifiers.chemistry += 0.04 * balance;

    const double distribution = delta(TacticalAxis::Distribution);
    modifiers.midfield += 0.55 * distribution;
    modifiers.attack += 0.30 * distribution;
    modifiers.defence += 0.15 * distribution;
    modifiers.physicalWear -= 0.10 * distribution;
    modifiers.chemistry += 0.05 * distribution;

    return modifiers;
}

const TacticsModule::Member* TacticsModule::findMember(int playerId) const {
    for (const Member& member : members_) {
        if (member.id == playerId) return &member;
    }
    return nullptr;
}

TacticsPlayerImpact TacticsModule::playerImpact(int playerId) const {
    TacticsPlayerImpact impact;
    impact.playerId = playerId;

    const Member* member = findMember(playerId);
    if (!member) return impact;

    impact.playerName = member->name;
    impact.role = member->role;
    impact.preferredMentality = member->preferredMentality;
    impact.preferredPressing = member->preferredPressing;
    impact.mentalityDistance = std::abs(get(TacticalAxis::Mentality) - member->preferredMentality);
    impact.pressingDistance = std::abs(get(TacticalAxis::Pressing) - member->preferredPressing);

    const int totalDistance = impact.mentalityDistance + impact.pressingDistance;
    impact.aligned = totalDistance <= 5;
    if (impact.aligned) {
        impact.moraleDelta = 0;
        impact.performanceModifier = 1.0;
    } else {
        const int excess = totalDistance - 5;
        impact.moraleDelta = std::max(-12, -excess * 2);
        impact.performanceModifier = std::max(0.82, 1.0 - 0.02 * static_cast<double>(excess));
    }
    return impact;
}

std::vector<TacticsPlayerImpact> TacticsModule::squadImpact() const {
    std::vector<TacticsPlayerImpact> impacts;
    impacts.reserve(members_.size());
    for (const Member& member : members_) impacts.push_back(playerImpact(member.id));
    return impacts;
}

void TacticsModule::applySquadImpact(Squad& squad) const {
    for (const Member& member : members_) {
        const TacticsPlayerImpact impact = playerImpact(member.id);
        if (impact.moraleDelta == 0) continue;
        if (TrainablePlayer* destination = squad.find(member.id)) {
            destination->morale = clampMorale(destination->morale + impact.moraleDelta);
        }
    }
}

double TacticsModule::teamPerformanceModifier() const {
    if (members_.empty()) return 1.0;
    double total = 0.0;
    for (const Member& member : members_) total += playerImpact(member.id).performanceModifier;
    return total / static_cast<double>(members_.size());
}

std::vector<std::string> TacticsModule::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Tatica: oito eixos configurados (1 a 20)");
    for (std::size_t i = 0; i < kTacticalAxisCount; ++i) {
        const TacticalAxis axis = static_cast<TacticalAxis>(i);
        lines.push_back(std::string(tacticalAxisName(axis)) + ": " + std::to_string(get(axis)) +
                        "/20 - " + tacticalAxisDescription(axis));
    }

    const TacticsModifiers modifiers = this->modifiers();
    lines.push_back("Efeitos: ataque " + formatSigned(modifiers.attack) + ", defesa " +
                    formatSigned(modifiers.defence) + ", meio-campo " + formatSigned(modifiers.midfield) +
                    ", goleiro " + formatSigned(modifiers.goalkeeper));
    lines.push_back("Fisico: desgaste " + formatSigned(modifiers.physicalWear) + ", risco de lesao " +
                    formatSigned(modifiers.injuryRisk) + ", quimica " + formatSigned(modifiers.chemistry));

    const double aggression = (static_cast<double>(get(TacticalAxis::Mentality)) +
                                static_cast<double>(get(TacticalAxis::Pressing)) +
                                static_cast<double>(get(TacticalAxis::Tempo))) / 3.0;
    if (aggression <= 8.0) {
        lines.push_back("Recomendacao: um time mais agressivo em mentalidade e pressao tende a "
                        "explorar os erros do adversário.");
    } else if (aggression >= 14.0) {
        lines.push_back("Recomendacao: time muito agressivo; considere reduzir o ritmo ou a "
                        "pressao para poupar o elenco.");
    } else {
        lines.push_back("Recomendacao: o equilibrio atual entre ataque e defesa e adequado; "
                        "ajuste apenas um eixo por vez.");
    }
    if (get(TacticalAxis::DefenceLine) >= 15 && get(TacticalAxis::DefensiveBalance) <= 8) {
        lines.push_back("Aviso: linha de defesa alta sem equilibrio defensivo; recue a linha ou "
                        "aumente a pressao.");
    }

    int aligned = 0;
    int misaligned = 0;
    std::vector<std::string> unhappy;
    for (const Member& member : members_) {
        const TacticsPlayerImpact impact = playerImpact(member.id);
        if (impact.aligned) {
            ++aligned;
        } else {
            ++misaligned;
            unhappy.push_back(member.name + " (" + member.role + ", moral " +
                              std::to_string(impact.moraleDelta) + ")");
        }
    }
    lines.push_back("Aderencia do elenco: " + std::to_string(aligned) + " alinhado(s), " +
                    std::to_string(misaligned) + " em desacordo com a tatica atual");
    for (const std::string& name : unhappy) lines.push_back("Desacordo: " + name);

    for (const std::string& line : teamTalk_.summary()) lines.push_back(line);
    return lines;
}

std::string TacticsModule::serialize() const {
    std::ostringstream output;
    output << kTacticsHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '\n';
    output << "AXES";
    for (int value : values_) output << '|' << value;
    output << '\n';
    for (const Member& member : members_) {
        output << "PLAYER|" << member.id << '|' << escapeField(member.name) << '|'
               << static_cast<int>(member.position) << '|' << member.rating << '|'
               << member.preferredMentality << '|' << member.preferredPressing << '|'
               << escapeField(member.role) << '|' << formatDouble(member.moraleCoefficient) << '\n';
    }

    std::istringstream talk(teamTalk_.serialize());
    std::string line;
    while (std::getline(talk, line)) {
        if (line.empty()) continue;
        if (line == kTeamTalkHeader) {
            output << "TT|HEADER\n";
            continue;
        }
        output << "TT|" << line << '\n';
    }
    return output.str();
}

TacticsModule TacticsModule::deserialize(const std::string& serialized) {
    TacticsModule module;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kTacticsHeader) return module;

    bool sawMeta = false;
    std::vector<std::string> talkLines;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;

        if (fields[0] == "META") {
            if (fields.size() != 3) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed)) return {};
            module.rng_.state = state == 0 ? 1 : state;
            module.seed_ = seed;
            sawMeta = true;
        } else if (fields[0] == "AXES") {
            if (fields.size() != kTacticalAxisCount + 1) return {};
            for (std::size_t i = 0; i < kTacticalAxisCount; ++i) {
                int value = 0;
                if (!parseInt(fields[i + 1], value)) return {};
                module.values_[i] = clampAxisValue(value);
            }
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 9) return {};
            Member member;
            int id = 0;
            int position = 0;
            int rating = 0;
            int preferredMentality = 0;
            int preferredPressing = 0;
            double coefficient = 1.0;
            if (!parseInt(fields[1], id) || !parseInt(fields[3], position) ||
                !parseInt(fields[4], rating) || !parseInt(fields[5], preferredMentality) ||
                !parseInt(fields[6], preferredPressing) || !parseDouble(fields[8], coefficient)) {
                return {};
            }
            member.id = id;
            member.name = unescapeField(fields[2]);
            member.position = position == 0   ? Position::Goalkeeper
                              : position == 1 ? Position::Defender
                              : position == 2 ? Position::Midfielder
                                              : Position::Forward;
            member.rating = rating;
            member.preferredMentality = clampAxisValue(preferredMentality);
            member.preferredPressing = clampAxisValue(preferredPressing);
            member.role = unescapeField(fields[7]);
            member.moraleCoefficient = coefficient;
            module.members_.push_back(std::move(member));
        } else if (fields[0] == "TT") {
            talkLines.push_back(fields.size() > 1 ? line.substr(line.find('|') + 1) : std::string());
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};

    std::ostringstream talk;
    for (const std::string& talkLine : talkLines) {
        if (talkLine == "HEADER") {
            talk << kTeamTalkHeader << '\n';
            continue;
        }
        talk << talkLine << '\n';
    }
    module.teamTalk_ = TeamTalkSystem::deserialize(talk.str());
    module.rebuildTeamTalkTactics();
    return module;
}

} // namespace fcm
