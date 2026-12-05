#include "matchprep.hpp"

#include "scouting.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_MATCHPREP_V1";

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
    if (text == "1") {
        value = true;
        return true;
    }
    if (text == "0") {
        value = false;
        return true;
    }
    return false;
}

std::string formatDouble(double value, int precision = 3) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(precision) << value;
    return stream.str();
}

std::string formatPercent(double value) {
    return std::to_string(static_cast<int>(std::lround(value * 100.0))) + "%";
}

} // namespace

const char* prepEmphasisName(PrepEmphasis emphasis) noexcept {
    switch (emphasis) {
    case PrepEmphasis::None: return "Sem enfase especial";
    case PrepEmphasis::MarkStarPlayer: return "Marcar jogador-chave";
    case PrepEmphasis::PressWing: return "Pressionar ala";
    case PrepEmphasis::DefensiveBlock: return "Bloco defensivo";
    case PrepEmphasis::DoubleTeam: return "Marcacao dobrada";
    case PrepEmphasis::StayCompact: return "Linhas compactas";
    case PrepEmphasis::CounterAttack: return "Contra-ataque";
    }
    return "Sem enfase especial";
}

const char* prepEmphasisDescription(PrepEmphasis emphasis) noexcept {
    switch (emphasis) {
    case PrepEmphasis::None:
        return "Nenhuma instrucao adicional antes da partida.";
    case PrepEmphasis::MarkStarPlayer:
        return "Agressao da marcacao ao jogador mais perigoso do adversario.";
    case PrepEmphasis::PressWing:
        return "Pressao alta na ala adversaria, limitando circulacao de bola.";
    case PrepEmphasis::DefensiveBlock:
        return "Recuo do bloco e prioridade para nao sofrer gol.";
    case PrepEmphasis::DoubleTeam:
        return "Segundo homem no meio de campo adversario, com risco de foul.";
    case PrepEmphasis::StayCompact:
        return "Compactacao das linhas para fechar espacos no meio.";
    case PrepEmphasis::CounterAttack:
        return "Exploracao rapida de transitoes eSpaces deixados pelo rival.";
    }
    return "";
}

uint32_t MatchPrepModule::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int MatchPrepModule::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

const MatchPrepClub* MatchPrepModule::findClub(uint16_t clubId) const {
    const auto it = clubs_.find(clubId);
    return it == clubs_.end() ? nullptr : &it->second;
}

const MatchPrepPlayer* MatchPrepModule::findPlayer(uint16_t clubId, uint16_t playerId) const {
    const MatchPrepClub* club = findClub(clubId);
    if (!club) return nullptr;
    for (const MatchPrepPlayer& player : club->players) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

const MatchPrepPlayer* MatchPrepModule::findSquadPlayer(uint16_t playerId) const {
    for (const MatchPrepPlayer& player : squad_) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

int MatchPrepModule::knowledgeOf(uint16_t playerId) const {
    if (!scouting_) return 0;
    return std::clamp(scouting_->knowledgeOf(playerId), 0, 100);
}

std::string MatchPrepModule::positionLabel(const MatchPrepPlayer& player) const {
    std::string label = playerPositionName(player.finePosition);
    if (label.empty() || label == "N/A") label = positionName(player.position);
    return label;
}

void MatchPrepModule::initialize(const std::vector<MatchPrepClub>& clubs, uint32_t seed) {
    initialize(clubs, {}, seed);
}

void MatchPrepModule::initialize(const std::vector<MatchPrepClub>& clubs,
                                 const std::vector<MatchPrepPlayer>& squad,
                                 uint32_t seed) {
    clubs_.clear();
    reports_.clear();
    plans_.clear();
    recentResults_.clear();
    squad_ = squad;
    seed_ = seed;
    round_ = 0;
    activeOpponentId_ = 0;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const MatchPrepClub& club : clubs) {
        if (club.id == 0) continue;
        clubs_[club.id] = club;
    }
}

void MatchPrepModule::setSquad(const std::vector<MatchPrepPlayer>& squad) {
    squad_ = squad;
}

void MatchPrepModule::setClubs(const std::vector<MatchPrepClub>& clubs) {
    for (const MatchPrepClub& club : clubs) {
        if (club.id == 0) continue;
        const auto existing = clubs_.find(club.id);
        if (existing == clubs_.end() || existing->second.players.size() != club.players.size()) {
            reports_.erase(club.id);
        }
        clubs_[club.id] = club;
    }
}

void MatchPrepModule::advanceRound() {
    ++round_;
}

void MatchPrepModule::recordResult(uint16_t clubId, bool win, bool draw, int goalsFor, int goalsAgainst) {
    if (clubId == 0) return;
    std::vector<RecentResult>& results = recentResults_[clubId];
    RecentResult result;
    result.win = win;
    result.draw = draw;
    result.goalsFor = std::max(0, goalsFor);
    result.goalsAgainst = std::max(0, goalsAgainst);
    results.push_back(result);
    if (results.size() > 5) results.erase(results.begin());
}

OpponentReport MatchPrepModule::buildReport(const MatchPrepClub& club) const {
    OpponentReport report;
    report.clubId = club.id;
    report.clubName = club.name;
    report.roundsObserved = round_;

    std::vector<const MatchPrepPlayer*> squad;
    squad.reserve(club.players.size());
    for (const MatchPrepPlayer& player : club.players) squad.push_back(&player);
    if (squad.empty()) {
        report.confidence = 0;
        report.strengths.push_back("Sem informacoes sobre o elenco adversario.");
        report.weaknesses.push_back("Elenco desconhecido pelo departamento de scouting.");
        report.patterns.push_back("Nenhum padrao identificado.");
        return report;
    }

    std::sort(squad.begin(), squad.end(), [](const MatchPrepPlayer* left, const MatchPrepPlayer* right) {
        if (left->rating != right->rating) return left->rating > right->rating;
        return left->id < right->id;
    });

    int knowledgeSum = 0;
    int knowledgeCount = 0;
    for (const MatchPrepPlayer* player : squad) {
        const int knowledge = knowledgeOf(player->id);
        if (knowledge > 0) {
            knowledgeSum += knowledge;
            ++knowledgeCount;
        }
    }
    report.averageKnowledge = knowledgeCount == 0 ? 0 : knowledgeSum / knowledgeCount;

    const int baseConfidence = std::min(35, 10 + round_ * 3);
    report.confidence = std::clamp(baseConfidence + report.averageKnowledge * 3 / 5, 0, 100);

    int defenders = 0;
    int midfielders = 0;
    int forwards = 0;
    int goalkeepers = 0;
    int ratingSum = 0;
    int formSum = 0;
    int youngCount = 0;
    std::vector<const MatchPrepPlayer*> attackers;
    const MatchPrepPlayer* goalkeeper = nullptr;
    int wingRatingSum = 0;
    int wingCount = 0;

    for (const MatchPrepPlayer* player : squad) {
        ratingSum += player->rating;
        formSum += player->form;
        if (player->age > 0 && player->age <= 21) ++youngCount;
        switch (player->position) {
        case Position::Goalkeeper:
            ++goalkeepers;
            if (!goalkeeper || player->rating > goalkeeper->rating) goalkeeper = player;
            break;
        case Position::Defender:
            ++defenders;
            break;
        case Position::Midfielder:
            ++midfielders;
            break;
        case Position::Forward:
            ++forwards;
            attackers.push_back(player);
            break;
        }
        if (player->finePosition == PlayerPosition::RightWinger ||
            player->finePosition == PlayerPosition::AttackingMid ||
            player->finePosition == PlayerPosition::OffensiveMid) {
            wingRatingSum += player->rating;
            ++wingCount;
        }
    }

    const int squadSize = static_cast<int>(squad.size());
    const int averageRating = ratingSum / std::max(1, squadSize);
    const int averageForm = formSum / std::max(1, squadSize);

    // Sistema tatico provavel a partir da distribuicao do elenco.
    if (forwards <= 2 && midfielders >= 4) {
        report.probableSystem = defenders >= 5 ? "3-5-2" : "4-4-2";
    } else if (forwards >= 3 && midfielders <= 3) {
        report.probableSystem = defenders >= 4 ? "4-3-3" : "3-4-3";
    } else if (forwards <= 1 && midfielders >= 4) {
        report.probableSystem = defenders >= 5 ? "5-3-2" : "4-2-3-1";
    } else {
        report.probableSystem = "4-3-3";
    }

    // Jogadores chave.
    for (std::size_t i = 0; i < squad.size() && i < 6; ++i) {
        const MatchPrepPlayer* player = squad[i];
        OpponentKeyPlayer key;
        key.playerId = player->id;
        key.name = player->name;
        key.rating = player->rating;
        key.form = player->form;
        key.goals = player->goals;
        key.age = player->age;
        key.position = positionLabel(*player);
        key.knowledge = knowledgeOf(player->id);
        key.goalkeeper = player->position == Position::Goalkeeper;
        key.attacker = player->position == Position::Forward;
        report.keyPlayers.push_back(key);
    }

    if (goalkeeper) {
        OpponentKeyPlayer key;
        key.playerId = goalkeeper->id;
        key.name = goalkeeper->name;
        key.rating = goalkeeper->rating;
        key.form = goalkeeper->form;
        key.goals = goalkeeper->goals;
        key.age = goalkeeper->age;
        key.position = positionLabel(*goalkeeper);
        key.knowledge = knowledgeOf(goalkeeper->id);
        key.goalkeeper = true;
        report.goalkeeper.push_back(key);
    }

    std::sort(attackers.begin(), attackers.end(), [](const MatchPrepPlayer* left, const MatchPrepPlayer* right) {
        if (left->rating != right->rating) return left->rating > right->rating;
        return left->id < right->id;
    });
    for (std::size_t i = 0; i < attackers.size() && i < 3; ++i) {
        const MatchPrepPlayer* player = attackers[i];
        OpponentKeyPlayer key;
        key.playerId = player->id;
        key.name = player->name;
        key.rating = player->rating;
        key.form = player->form;
        key.goals = player->goals;
        key.age = player->age;
        key.position = positionLabel(*player);
        key.knowledge = knowledgeOf(player->id);
        key.attacker = true;
        report.keyAttackers.push_back(key);
    }

    // Pontos fortes (informacoes basicas sempre disponiveis).
    if (averageRating >= 72) {
        report.strengths.push_back("Elenco tecnicamente superior (media " +
                                   std::to_string(averageRating) + ").");
    } else if (averageRating >= 66) {
        report.strengths.push_back("Elenco equilibrado (media " + std::to_string(averageRating) + ").");
    } else {
        report.strengths.push_back("Elenco de media baixa (media " + std::to_string(averageRating) + ").");
    }
    if (goalkeepers > 0 && goalkeeper && goalkeeper->rating >= 72) {
        report.strengths.push_back("Goleiro de referencia: " + goalkeeper->name + " (" +
                                   positionLabel(*goalkeeper) + ", rating " +
                                   std::to_string(goalkeeper->rating) + ").");
    }
    if (!attackers.empty() && attackers.front()->rating >= 74) {
        report.strengths.push_back("Ataque marcado por " + attackers.front()->name + " (rating " +
                                   std::to_string(attackers.front()->rating) + ").");
    }
    if (wingCount > 0 && wingRatingSum / wingCount >= 72) {
        report.strengths.push_back("Forca pelas alas (media " +
                                   std::to_string(wingRatingSum / wingCount) + " nos extremidades).");
    }
    if (youngCount >= 4) {
        report.strengths.push_back("Elenco jovem com " + std::to_string(youngCount) +
                                   " jogadores de at most 21 anos.");
    }

    // Fraquezas e padroes dependem do nivel de informacao disponivel.
    if (report.confidence >= 20) {
        if (averageRating < 68) {
            report.weaknesses.push_back("Media de elenco abaixo da media da liga (" +
                                        std::to_string(averageRating) + ").");
        }
        if (defenders > 0) {
            int defenderSum = 0;
            for (const MatchPrepPlayer* player : squad) {
                if (player->position == Position::Defender) defenderSum += player->rating;
            }
            const int defenderMean = defenderSum / defenders;
            if (defenderMean < 66) {
                report.weaknesses.push_back("Linha defensiva com qualidade limitada (media " +
                                            std::to_string(defenderMean) + ").");
            }
        }
        if (midfielders == 0) {
            report.weaknesses.push_back("Ausencia de meias pode limitar a saida de bola.");
        }
        if (averageForm < 60) {
            report.weaknesses.push_back("Forma recente do elenco irregular (media " +
                                        std::to_string(averageForm) + ").");
        }
        if (attackers.size() >= 2) {
            const int gap = attackers.front()->rating - attackers[1]->rating;
            if (gap >= 8) {
                report.weaknesses.push_back("Dependencia de um atacante: " + attackers.front()->name +
                                            " concentra o potencial ofensivo.");
            }
        }
        if (report.weaknesses.empty()) {
            report.weaknesses.push_back("Nenhuma fragilidade evidente com o nivel de informacao atual.");
        }
    }

    if (report.confidence >= 35) {
        if (forwards <= 2) {
            report.patterns.push_back("Formacao defensiva: apenas " + std::to_string(forwards) +
                                      " atacantes no elenco.");
        }
        if (attackers.size() >= 2 &&
            attackers.front()->rating - attackers[1]->rating >= 8) {
            report.patterns.push_back("Time depende de um atacante principal (" +
                                      attackers.front()->name + ").");
        }
        if (wingCount >= 2) {
            report.patterns.push_back("Ataque com presenca forte dos extremos.");
        }
        if (report.confidence >= 60) {
            report.patterns.push_back("Sistema provavelmente " + report.probableSystem +
                                      ", com dependencia de " +
                                      (attackers.empty() ? std::string("setor ofensivo")
                                                         : attackers.front()->name) + ".");
        }
        if (report.patterns.empty()) {
            report.patterns.push_back("Nenhum padrao claro ainda identificado.");
        }
    } else {
        report.patterns.push_back("Informacoes insuficientes para identificar padroes.");
    }

    // Forma recente.
    const auto resultsIt = recentResults_.find(club.id);
    if (resultsIt != recentResults_.end() && !resultsIt->second.empty()) {
        int wins = 0;
        int draws = 0;
        int losses = 0;
        int goalsFor = 0;
        int goalsAgainst = 0;
        int index = 1;
        for (const RecentResult& result : resultsIt->second) {
            const char* label = result.win ? "V" : (result.draw ? "E" : "D");
            report.recentForm.push_back("J" + std::to_string(index++) + ": " + label + " " +
                                        std::to_string(result.goalsFor) + "-" +
                                        std::to_string(result.goalsAgainst));
            if (result.win) ++wins;
            else if (result.draw) ++draws;
            else ++losses;
            goalsFor += result.goalsFor;
            goalsAgainst += result.goalsAgainst;
        }
        report.recentForm.push_back("Ultimos " + std::to_string(wins + draws + losses) +
                                    " jogos: " + std::to_string(wins) + "V " +
                                    std::to_string(draws) + "E " + std::to_string(losses) + "D, " +
                                    std::to_string(goalsFor) + " gols marcados e " +
                                    std::to_string(goalsAgainst) + " sofridos.");
    } else {
        if (averageForm >= 72) {
            report.recentForm.push_back("Forma do elenco excelente (media " +
                                        std::to_string(averageForm) + ").");
        } else if (averageForm >= 62) {
            report.recentForm.push_back("Forma do elenco razoavel (media " +
                                        std::to_string(averageForm) + ").");
        } else {
            report.recentForm.push_back("Elenco em momento irregular (media " +
                                        std::to_string(averageForm) + ").");
        }
        report.recentForm.push_back("Sem resultados detalhados registrados pelo Game.");
    }

    if (report.confidence >= 70) {
        for (const OpponentKeyPlayer& key : report.keyAttackers) {
            report.patterns.push_back("Numeros de " + key.name + ": " + std::to_string(key.goals) +
                                      " gol(s) na temporada, rating " + std::to_string(key.rating) +
                                      ", forma " + std::to_string(key.form) + ".");
        }
    }

    return report;
}

OpponentReport MatchPrepModule::analyzeOpponent(uint16_t opponentClubId) {
    const MatchPrepClub* club = findClub(opponentClubId);
    if (!club) return OpponentReport{};
    OpponentReport report = buildReport(*club);
    reports_[opponentClubId] = report;
    return report;
}

OpponentReport MatchPrepModule::reportOf(uint16_t opponentClubId) const {
    const auto it = reports_.find(opponentClubId);
    if (it != reports_.end()) return it->second;
    const MatchPrepClub* club = findClub(opponentClubId);
    return club ? buildReport(*club) : OpponentReport{};
}

bool MatchPrepModule::hasReport(uint16_t opponentClubId) const {
    return reports_.find(opponentClubId) != reports_.end();
}

void MatchPrepModule::clearReport(uint16_t opponentClubId) {
    reports_.erase(opponentClubId);
}

bool MatchPrepModule::setPlan(uint16_t opponentClubId, const MatchPlan& plan) {
    const MatchPrepClub* club = findClub(opponentClubId);
    if (!club) return false;
    if (plan.pressingIntensity < TacticsModule::kMinValue ||
        plan.pressingIntensity > TacticsModule::kMaxValue) {
        return false;
    }
    if (plan.defensiveLine < TacticsModule::kMinValue ||
        plan.defensiveLine > TacticsModule::kMaxValue) {
        return false;
    }
    if (plan.focusOpponentPlayerId != 0 && !findPlayer(opponentClubId, plan.focusOpponentPlayerId)) {
        return false;
    }

    MatchPlan stored = plan;
    stored.opponentClubId = opponentClubId;
    stored.pressingIntensity = std::clamp(stored.pressingIntensity, TacticsModule::kMinValue,
                                           TacticsModule::kMaxValue);
    stored.defensiveLine = std::clamp(stored.defensiveLine, TacticsModule::kMinValue,
                                       TacticsModule::kMaxValue);
    stored.markings.clear();
    for (const MarkingInstruction& marking : plan.markings) {
        const MatchPrepPlayer* our = findSquadPlayer(marking.ourPlayerId);
        const MatchPrepPlayer* opponent = findPlayer(opponentClubId, marking.opponentPlayerId);
        if (!our || !opponent) continue;
        MarkingInstruction normalized = marking;
        normalized.ourPlayerName = our->name;
        normalized.opponentPlayerName = opponent->name;
        if (normalized.role.empty()) normalized.role = "Marcação";
        stored.markings.push_back(std::move(normalized));
    }
    plans_[opponentClubId] = std::move(stored);
    activeOpponentId_ = opponentClubId;
    return true;
}

bool MatchPrepModule::adjustPlan(uint16_t opponentClubId,
                                 PrepEmphasis emphasis,
                                 uint16_t focusOpponentPlayerId,
                                 int pressingIntensity,
                                 int defensiveLine) {
    const auto it = plans_.find(opponentClubId);
    if (it == plans_.end()) return false;
    if (focusOpponentPlayerId != 0 && !findPlayer(opponentClubId, focusOpponentPlayerId)) {
        return false;
    }
    it->second.emphasis = emphasis;
    it->second.focusOpponentPlayerId = focusOpponentPlayerId;
    it->second.pressingIntensity = std::clamp(pressingIntensity, TacticsModule::kMinValue,
                                               TacticsModule::kMaxValue);
    it->second.defensiveLine = std::clamp(defensiveLine, TacticsModule::kMinValue,
                                           TacticsModule::kMaxValue);
    activeOpponentId_ = opponentClubId;
    return true;
}

bool MatchPrepModule::addMarking(uint16_t opponentClubId,
                                 uint16_t ourPlayerId,
                                 uint16_t opponentPlayerId,
                                 const std::string& role) {
    const auto it = plans_.find(opponentClubId);
    if (it == plans_.end()) return false;
    const MatchPrepPlayer* our = findSquadPlayer(ourPlayerId);
    const MatchPrepPlayer* opponent = findPlayer(opponentClubId, opponentPlayerId);
    if (!our || !opponent) return false;

    for (MarkingInstruction& marking : it->second.markings) {
        if (marking.ourPlayerId == ourPlayerId) {
            marking.opponentPlayerId = opponentPlayerId;
            marking.opponentPlayerName = opponent->name;
            marking.ourPlayerName = our->name;
            marking.role = role.empty() ? "Marcação" : role;
            marking.enabled = true;
            activeOpponentId_ = opponentClubId;
            return true;
        }
    }

    MarkingInstruction marking;
    marking.ourPlayerId = ourPlayerId;
    marking.ourPlayerName = our->name;
    marking.opponentPlayerId = opponentPlayerId;
    marking.opponentPlayerName = opponent->name;
    marking.role = role.empty() ? "Marcação" : role;
    marking.enabled = true;
    it->second.markings.push_back(std::move(marking));
    activeOpponentId_ = opponentClubId;
    return true;
}

bool MatchPrepModule::removeMarking(uint16_t opponentClubId, uint16_t ourPlayerId) {
    const auto it = plans_.find(opponentClubId);
    if (it == plans_.end()) return false;
    const std::size_t before = it->second.markings.size();
    it->second.markings.erase(
        std::remove_if(it->second.markings.begin(), it->second.markings.end(),
                       [ourPlayerId](const MarkingInstruction& marking) {
                           return marking.ourPlayerId == ourPlayerId;
                       }),
        it->second.markings.end());
    return it->second.markings.size() != before;
}

bool MatchPrepModule::setPlanNote(uint16_t opponentClubId, const std::string& note) {
    const auto it = plans_.find(opponentClubId);
    if (it == plans_.end()) return false;
    it->second.note = note;
    return true;
}

MatchPlan MatchPrepModule::planFor(uint16_t opponentClubId) const {
    const auto it = plans_.find(opponentClubId);
    return it == plans_.end() ? MatchPlan{} : it->second;
}

bool MatchPrepModule::hasPlan(uint16_t opponentClubId) const {
    return plans_.find(opponentClubId) != plans_.end();
}

void MatchPrepModule::clearPlan(uint16_t opponentClubId) {
    plans_.erase(opponentClubId);
    if (activeOpponentId_ == opponentClubId) activeOpponentId_ = 0;
}

MatchPrepEffects MatchPrepModule::effectsFor(const MatchPlan& plan) const {
    MatchPrepEffects effects;
    if (plan.opponentClubId == 0) return effects;

    const double pressingScale = 1.0 + (plan.pressingIntensity - 10) * 0.012;
    const double lineScale = 1.0 + (plan.defensiveLine - 10) * 0.010;

    switch (plan.emphasis) {
    case PrepEmphasis::None:
        break;
    case PrepEmphasis::MarkStarPlayer:
        effects.opponentAttack *= 1.0 - 0.035 * pressingScale;
        effects.ourDefence *= 1.0 + 0.025 * pressingScale;
        effects.ourMidfield *= 1.0 + 0.010 * pressingScale;
        effects.chemistryBonus += 2;
        effects.notes.push_back("Marcacao do jogador-chave reduz o risco de gol do adversario.");
        break;
    case PrepEmphasis::PressWing:
        effects.opponentAttack *= 1.0 - 0.045 * pressingScale;
        effects.opponentMidfield *= 1.0 - 0.020 * pressingScale;
        effects.ourDefence *= 1.0 + 0.010 * pressingScale;
        effects.chemistryBonus += 1;
        effects.notes.push_back("Pressao na ala adversaria limita a criacao de jogadas pelas laterais.");
        break;
    case PrepEmphasis::DefensiveBlock:
        effects.ourDefence *= 1.0 + 0.030 * lineScale;
        effects.ourMidfield *= 1.0 + 0.015 * lineScale;
        effects.ourAttack *= 1.0 - 0.030 * lineScale;
        effects.opponentAttack *= 1.0 - 0.015;
        effects.chemistryBonus += 1;
        effects.notes.push_back("Bloco defensivo prioriza nao sofrer gol, reduzindo o volume de ataque.");
        break;
    case PrepEmphasis::DoubleTeam:
        effects.opponentMidfield *= 1.0 - 0.050 * pressingScale;
        effects.ourMidfield *= 1.0 + 0.030 * pressingScale;
        effects.ourDefence *= 1.0 - 0.010;
        effects.foulRiskMultiplier *= 1.0 + 0.25 * pressingScale;
        effects.cardRiskMultiplier *= 1.0 + 0.20 * pressingScale;
        effects.chemistryBonus += 2;
        effects.notes.push_back("Marcacao dobrada pressiona o meio, mas aumenta o risco de foul e cartao.");
        break;
    case PrepEmphasis::StayCompact:
        effects.ourDefence *= 1.0 + 0.020 * lineScale;
        effects.ourMidfield *= 1.0 + 0.020 * lineScale;
        effects.ourAttack *= 1.0 - 0.015;
        effects.opponentMidfield *= 1.0 - 0.015;
        effects.chemistryBonus += 1;
        effects.notes.push_back("Linhas compactas fecham espacos, com leve custo no ataque.");
        break;
    case PrepEmphasis::CounterAttack:
        effects.ourAttack *= 1.0 + 0.040 * pressingScale;
        effects.ourDefence *= 1.0 - 0.010;
        effects.opponentDefence *= 1.0 + 0.010;
        effects.chemistryBonus += 1;
        effects.notes.push_back("Contra-ataque valoriza as transicoes rapidas do nosso time.");
        break;
    }

    for (const MarkingInstruction& marking : plan.markings) {
        if (!marking.enabled) continue;
        const int knowledge = knowledgeOf(marking.opponentPlayerId);
        const double effectiveness = 0.5 + knowledge / 200.0;
        effects.opponentAttack *= 1.0 - 0.020 * effectiveness;
        effects.markerMoraleDelta += 4;
        effects.foulRiskMultiplier *= 1.0 + 0.08;
        effects.cardRiskMultiplier *= 1.0 + 0.05;
        effects.chemistryBonus += 1;
        effects.markerPlayerIds.push_back(marking.ourPlayerId);
        effects.notes.push_back(marking.ourPlayerName + " marca " + marking.opponentPlayerName +
                                " (" + marking.role + ").");
    }

    effects.opponentAttack = std::max(0.5, effects.opponentAttack);
    effects.opponentDefence = std::max(0.5, effects.opponentDefence);
    effects.opponentMidfield = std::max(0.5, effects.opponentMidfield);
    effects.ourAttack = std::max(0.5, effects.ourAttack);
    effects.ourDefence = std::max(0.5, effects.ourDefence);
    effects.ourMidfield = std::max(0.5, effects.ourMidfield);
    effects.foulRiskMultiplier = std::max(1.0, effects.foulRiskMultiplier);
    effects.cardRiskMultiplier = std::max(1.0, effects.cardRiskMultiplier);
    return effects;
}

MatchPrepEffects MatchPrepModule::planApplyEffects() const {
    if (activeOpponentId_ == 0) return MatchPrepEffects{};
    return effectsFor(planFor(activeOpponentId_));
}

MatchPrepEffects MatchPrepModule::planApplyEffects(uint16_t opponentClubId) const {
    return effectsFor(planFor(opponentClubId));
}

std::vector<std::string> MatchPrepModule::reportSummary(uint16_t opponentClubId) const {
    const OpponentReport report = reportOf(opponentClubId);
    std::vector<std::string> lines;
    if (report.clubId == 0) {
        lines.push_back("Relatorio indisponivel: adversario desconhecido.");
        return lines;
    }
    lines.push_back("Relatorio do adversario: " + report.clubName);
    lines.push_back("Confianca da informacao: " + std::to_string(report.confidence) + "%" +
                    " (conhecimento medio " + std::to_string(report.averageKnowledge) + "%)");
    lines.push_back("Sistema tatico provavel: " + report.probableSystem);

    if (!report.strengths.empty()) {
        lines.push_back("Pontos fortes:");
        for (const std::string& strength : report.strengths) lines.push_back(" - " + strength);
    }
    if (!report.weaknesses.empty()) {
        lines.push_back("Pontos fracos:");
        for (const std::string& weakness : report.weaknesses) lines.push_back(" - " + weakness);
    }
    if (!report.keyPlayers.empty()) {
        lines.push_back("Jogadores-chave:");
        for (const OpponentKeyPlayer& key : report.keyPlayers) {
            lines.push_back(" - " + key.name + " (" + key.position + ", rating " +
                            std::to_string(key.rating) + ", conhecimento " +
                            std::to_string(key.knowledge) + "%)");
        }
    }
    if (!report.goalkeeper.empty()) {
        const OpponentKeyPlayer& key = report.goalkeeper.front();
        lines.push_back("Goleiro: " + key.name + " (rating " + std::to_string(key.rating) +
                        ", forma " + std::to_string(key.form) + ", conhecimento " +
                        std::to_string(key.knowledge) + "%)");
    }
    if (!report.keyAttackers.empty()) {
        lines.push_back("Ataque adversario:");
        for (const OpponentKeyPlayer& key : report.keyAttackers) {
            lines.push_back(" - " + key.name + " (" + key.position + ", rating " +
                            std::to_string(key.rating) + ", " + std::to_string(key.goals) +
                            " gol(s), forma " + std::to_string(key.form) + ")");
        }
    }
    if (!report.recentForm.empty()) {
        lines.push_back("Forma recente:");
        for (const std::string& line : report.recentForm) lines.push_back(" - " + line);
    }
    if (!report.patterns.empty()) {
        lines.push_back("Padroes de jogo:");
        for (const std::string& pattern : report.patterns) lines.push_back(" - " + pattern);
    }
    return lines;
}

std::vector<std::string> MatchPrepModule::planSummary(uint16_t opponentClubId) const {
    const MatchPlan plan = planFor(opponentClubId);
    std::vector<std::string> lines;
    if (!hasPlan(opponentClubId)) {
        lines.push_back("Nenhum plano definido para este adversario.");
        return lines;
    }
    lines.push_back("Plano de jogo: " + std::string(prepEmphasisName(plan.emphasis)));
    lines.push_back(prepEmphasisDescription(plan.emphasis));
    if (plan.focusOpponentPlayerId != 0) {
        const MatchPrepPlayer* opponent = findPlayer(opponentClubId, plan.focusOpponentPlayerId);
        lines.push_back("Alvo da enfase: " +
                        (opponent ? opponent->name : std::to_string(plan.focusOpponentPlayerId)));
    }
    lines.push_back("Intensidade de pressao (eixo Pressing): " +
                    std::to_string(plan.pressingIntensity) + "; altura da linha defensiva "
                    "(eixo DefenceLine): " + std::to_string(plan.defensiveLine));
    for (const MarkingInstruction& marking : plan.markings) {
        lines.push_back(" - " + marking.ourPlayerName + " marca " + marking.opponentPlayerName +
                        " (" + marking.role + (marking.enabled ? "" : ", desativada") + ")");
    }
    if (!plan.note.empty()) lines.push_back("Observacao: " + plan.note);

    const MatchPrepEffects effects = effectsFor(plan);
    lines.push_back("Efeitos: ataque adversario " + formatPercent(effects.opponentAttack) +
                    ", defesa adversaria " + formatPercent(effects.opponentDefence) +
                    ", meio adversario " + formatPercent(effects.opponentMidfield));
    lines.push_back("Nosso ataque " + formatPercent(effects.ourAttack) + ", defesa " +
                    formatPercent(effects.ourDefence) + ", meio " + formatPercent(effects.ourMidfield));
    lines.push_back("Moral dos marcadores: " + std::to_string(effects.markerMoraleDelta) +
                    "; risco de foul x" + formatDouble(effects.foulRiskMultiplier, 2) +
                    "; risco de cartao x" + formatDouble(effects.cardRiskMultiplier, 2) +
                    "; bonus de quimica +" + std::to_string(effects.chemistryBonus));
    for (const std::string& note : effects.notes) lines.push_back(" - " + note);
    return lines;
}

std::vector<std::string> MatchPrepModule::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Preparacao de partida: " + std::to_string(reports_.size()) + " relatorio(s), " +
                    std::to_string(plans_.size()) + " plano(s)");
    lines.push_back("Rodadas observadas: " + std::to_string(round_) +
                    "; confianca base " + std::to_string(std::min(35, 10 + round_ * 3)) + "%");
    for (const auto& entry : reports_) {
        lines.push_back(entry.second.clubName + ": confianca " +
                        std::to_string(entry.second.confidence) + "%, sistema " +
                        entry.second.probableSystem);
    }
    for (const auto& entry : plans_) {
        lines.push_back("Plano contra " + std::to_string(entry.first) + ": " +
                        prepEmphasisName(entry.second.emphasis) + " (" +
                        std::to_string(entry.second.markings.size()) + " marcacao(oes))");
    }
    return lines;
}

std::string MatchPrepModule::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << round_ << '|' << activeOpponentId_ << '\n';
    for (const auto& entry : clubs_) {
        const MatchPrepClub& club = entry.second;
        output << "CLUB|" << club.id << '|' << escapeField(club.name) << '|' << club.players.size() << '\n';
        for (const MatchPrepPlayer& player : club.players) {
            output << "PLAYER|" << club.id << '|' << player.id << '|' << escapeField(player.name) << '|'
                   << player.rating << '|' << player.form << '|' << player.goals << '|' << player.age << '|'
                   << static_cast<int>(player.position) << '|' << static_cast<int>(player.finePosition)
                   << '\n';
        }
    }
    for (const MatchPrepPlayer& player : squad_) {
        output << "SQUAD|" << player.id << '|' << escapeField(player.name) << '|' << player.rating << '|'
               << static_cast<int>(player.position) << '\n';
    }
    for (const auto& entry : recentResults_) {
        for (const RecentResult& result : entry.second) {
            output << "RESULT|" << entry.first << '|' << (result.win ? 1 : 0) << '|'
                   << (result.draw ? 1 : 0) << '|' << result.goalsFor << '|' << result.goalsAgainst << '\n';
        }
    }
    for (const auto& entry : plans_) {
        const MatchPlan& plan = entry.second;
        output << "PLAN|" << plan.opponentClubId << '|' << static_cast<int>(plan.emphasis) << '|'
               << plan.focusOpponentPlayerId << '|' << plan.pressingIntensity << '|'
               << plan.defensiveLine << '|' << escapeField(plan.note) << '|'
               << plan.markings.size() << '\n';
        for (const MarkingInstruction& marking : plan.markings) {
            output << "MARK|" << plan.opponentClubId << '|' << marking.ourPlayerId << '|'
                   << marking.opponentPlayerId << '|' << escapeField(marking.ourPlayerName) << '|'
                   << escapeField(marking.opponentPlayerName) << '|' << escapeField(marking.role) << '|'
                   << (marking.enabled ? 1 : 0) << '\n';
        }
    }
    return output.str();
}

MatchPrepModule MatchPrepModule::deserialize(const std::string& serialized) {
    MatchPrepModule module;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return module;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;

        if (fields[0] == "META") {
            if (fields.size() != 5) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int round = 0;
            uint16_t active = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], round) || !parseUint16(fields[4], active)) {
                return {};
            }
            module.rng_.state = state == 0 ? 1 : state;
            module.seed_ = seed;
            module.round_ = std::max(0, round);
            module.activeOpponentId_ = active;
            sawMeta = true;
        } else if (fields[0] == "CLUB") {
            if (fields.size() != 4) return {};
            uint16_t clubId = 0;
            int playerCount = 0;
            if (!parseUint16(fields[1], clubId) || !parseInt(fields[3], playerCount) || playerCount < 0) {
                return {};
            }
            MatchPrepClub club;
            club.id = clubId;
            club.name = unescapeField(fields[2]);
            module.clubs_[clubId] = std::move(club);
        } else if (fields[0] == "PLAYER") {
            if (fields.size() != 10) return {};
            uint16_t clubId = 0;
            uint16_t playerId = 0;
            MatchPrepPlayer player;
            int position = 0;
            int finePosition = 0;
            if (!parseUint16(fields[1], clubId) || !parseUint16(fields[2], playerId) ||
                !parseInt(fields[4], player.rating) || !parseInt(fields[5], player.form) ||
                !parseInt(fields[6], player.goals) || !parseInt(fields[7], player.age) ||
                !parseInt(fields[8], position) || !parseInt(fields[9], finePosition)) {
                return {};
            }
            player.id = playerId;
            player.name = unescapeField(fields[3]);
            player.position = static_cast<Position>(std::clamp(position, 0, 3));
            player.finePosition = static_cast<PlayerPosition>(std::clamp(finePosition, 0, 13));
            const auto clubIt = module.clubs_.find(clubId);
            if (clubIt == module.clubs_.end()) return {};
            clubIt->second.players.push_back(std::move(player));
        } else if (fields[0] == "SQUAD") {
            if (fields.size() != 5) return {};
            uint16_t playerId = 0;
            MatchPrepPlayer player;
            int position = 0;
            if (!parseUint16(fields[1], playerId) || !parseInt(fields[3], player.rating) ||
                !parseInt(fields[4], position)) {
                return {};
            }
            player.id = playerId;
            player.name = unescapeField(fields[2]);
            player.position = static_cast<Position>(std::clamp(position, 0, 3));
            module.squad_.push_back(std::move(player));
        } else if (fields[0] == "RESULT") {
            if (fields.size() != 6) return {};
            uint16_t clubId = 0;
            bool win = false;
            bool draw = false;
            RecentResult result;
            if (!parseUint16(fields[1], clubId) || !parseBool(fields[2], win) ||
                !parseBool(fields[3], draw) || !parseInt(fields[4], result.goalsFor) ||
                !parseInt(fields[5], result.goalsAgainst)) {
                return {};
            }
            result.win = win;
            result.draw = draw;
            module.recentResults_[clubId].push_back(result);
        } else if (fields[0] == "PLAN") {
            if (fields.size() != 8) return {};
            MatchPlan plan;
            int emphasis = 0;
            int markingsCount = 0;
            if (!parseUint16(fields[1], plan.opponentClubId) || !parseInt(fields[2], emphasis) ||
                !parseUint16(fields[3], plan.focusOpponentPlayerId) ||
                !parseInt(fields[4], plan.pressingIntensity) ||
                !parseInt(fields[5], plan.defensiveLine) || !parseInt(fields[7], markingsCount)) {
                return {};
            }
            plan.emphasis = static_cast<PrepEmphasis>(std::clamp(emphasis, 0, 6));
            plan.note = unescapeField(fields[6]);
            module.plans_[plan.opponentClubId] = std::move(plan);
            (void)markingsCount;
        } else if (fields[0] == "MARK") {
            if (fields.size() != 8) return {};
            uint16_t clubId = 0;
            MarkingInstruction marking;
            bool enabled = false;
            if (!parseUint16(fields[1], clubId) || !parseUint16(fields[2], marking.ourPlayerId) ||
                !parseUint16(fields[3], marking.opponentPlayerId) ||
                !parseBool(fields[7], enabled)) {
                return {};
            }
            marking.ourPlayerName = unescapeField(fields[4]);
            marking.opponentPlayerName = unescapeField(fields[5]);
            marking.role = unescapeField(fields[6]);
            marking.enabled = enabled;
            const auto planIt = module.plans_.find(clubId);
            if (planIt == module.plans_.end()) return {};
            planIt->second.markings.push_back(std::move(marking));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return module;
}

} // namespace fcm
