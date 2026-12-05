#include "epr.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_EPR_V1";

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

int ageMultiplier(int age) {
    if (age <= 18) return 200;
    if (age <= 21) return 175;
    if (age <= 24) return 150;
    if (age <= 27) return 125;
    if (age <= 30) return 100;
    return 75;
}

} // namespace

void EprRules::setClubs(std::vector<ClubEprProfile> clubs) {
    clubs_ = std::move(clubs);
}

void EprRules::setTopDivision(int division) {
    topDivision_ = division;
}

const ClubEprProfile* EprRules::findClub(uint16_t clubId) const {
    for (const ClubEprProfile& club : clubs_) {
        if (club.clubId == clubId) return &club;
    }
    return nullptr;
}

EprEvaluation EprRules::evaluate(uint16_t approachingClubId,
                                 uint16_t playerClubId,
                                 int playerPotential,
                                 int playerAge) const {
    EprEvaluation result;
    result.compensation = compensationFor(playerPotential, playerAge);

    const ClubEprProfile* approaching = findClub(approachingClubId);
    const ClubEprProfile* playerClub = findClub(playerClubId);
    if (!approaching) {
        result.requiresConsent = true;
        result.reason = "Clube abordador nao encontrado; o clube do jogador deve consentir.";
        return result;
    }
    if (!playerClub) {
        result.requiresConsent = true;
        result.reason = "Clube do jogador nao encontrado; o clube do jogador deve consentir.";
        return result;
    }

    const bool approachingIsTop = approaching->division == topDivision_;
    const bool playerClubIsTop = playerClub->division == topDivision_;

    if (approachingIsTop && !playerClubIsTop) {
        result.applies = true;
        result.requiresConsent = false;
        result.reason = "Regra A: o clube abordador esta na divisao principal e o clube do jogador nao.";
        return result;
    }

    if (approachingIsTop && playerClubIsTop &&
        approaching->youthLevel > playerClub->youthLevel) {
        result.applies = true;
        result.requiresConsent = false;
        result.reason = "Regra B: ambos estao na divisao principal e o clube abordador tem nivel de academia maior.";
        return result;
    }

    result.applies = false;
    result.requiresConsent = true;
    result.reason = "A EPR nao se aplica; o clube do jogador pode rejeitar a proposta.";
    return result;
}

bool EprRules::canApproach(uint16_t approachingClubId,
                            uint16_t playerClubId,
                            int playerPotential,
                            int playerAge) const {
    return evaluate(approachingClubId, playerClubId, playerPotential, playerAge).applies;
}

long EprRules::compensationFor(int potential, int age) const {
    const int clampedPotential = std::clamp(potential, 0, 99);
    const int clampedAge = std::clamp(age, 15, 45);
    const long base = 5000L + static_cast<long>(clampedPotential) * clampedPotential * 120L;
    const long multiplier = ageMultiplier(clampedAge);
    return ((base * multiplier + 50L) / 100L) * 100L;
}

std::vector<std::string> EprRules::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Elite Player Rules (EPR): clubes da divisao principal podem abordar jovens de outro clube sem aprovacao nas regras A e B.");
    lines.push_back("Regra A: abordador na divisao principal e clube do jogador fora dela; a EPR se aplica sem consentimento.");
    lines.push_back("Regra B: ambos na divisao principal, mas o abordador tem nivel de academia maior; a EPR se aplica sem consentimento.");
    lines.push_back("Caso contrario, a EPR nao se aplica: o clube do jogador precisa consentir e pode rejeitar a proposta.");
    lines.push_back("Divisao principal configurada: " + std::to_string(topDivision_));
    lines.push_back("Clubes cadastrados: " + std::to_string(clubs_.size()));
    for (const ClubEprProfile& club : clubs_) {
        lines.push_back("Clube " + std::to_string(club.clubId) + " (" + club.clubName +
                        "): divisao " + std::to_string(club.division) +
                        ", nivel de academia " + std::to_string(club.youthLevel) + "/20");
    }
    return lines;
}

std::string EprRules::serialize() const {
    std::ostringstream out;
    out << kHeader << '\n';
    out << "META|" << topDivision_ << '\n';
    for (const ClubEprProfile& club : clubs_) {
        out << "CLUB|" << club.clubId << '|' << escapeField(club.clubName) << '|'
            << club.division << '|' << club.youthLevel << '\n';
    }
    return out.str();
}

EprRules EprRules::deserialize(const std::string& serialized) {
    EprRules rules;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return rules;

    bool sawMeta = false;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 2) return {};
            int topDivision = 0;
            if (!parseInt(fields[1], topDivision)) return {};
            rules.topDivision_ = topDivision;
            sawMeta = true;
        } else if (fields[0] == "CLUB") {
            if (fields.size() != 5) return {};
            ClubEprProfile club;
            int division = 0;
            int youthLevel = 0;
            if (!parseUint16(fields[1], club.clubId) || !parseInt(fields[3], division) ||
                !parseInt(fields[4], youthLevel)) {
                return {};
            }
            club.clubName = unescapeField(fields[2]);
            club.division = division;
            club.youthLevel = std::clamp(youthLevel, 0, 20);
            rules.clubs_.push_back(std::move(club));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return rules;
}

const char* eprDescription() {
    return
        "Elite Player Rules (EPR): Sob estas regras, qualquer clube da divisao principal da liga pode "
        "abordar e assinar um jogador da base de outro clube sem a aprovacao do clube do jogador, desde que: "
        "A) o clube que faz a abordagem esteja na divisao principal e o clube do jogador nao; "
        "B) o clube que faz a abordagem esteja na divisao principal e o clube do jogador tambem esteja, mas o "
        "clube abordador tenha um nivel de academia maior que o clube do jogador. "
        "Se a EPR se aplica, o clube abordador paga a compensacao exigida e o jogador se junta ao clube. "
        "Se a EPR nao se aplica, o clube abordador oferece compensacao e o clube do jogador pode rejeitar a oferta.";
}

} // namespace fcm
