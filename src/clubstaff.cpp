#include "clubstaff.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_CLUBSTAFF_V1";
constexpr int kMaxSkill = 20;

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
    value = parsed;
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

// Multiplicador salarial por posto.
long postMultiplier(StaffPost post) {
    switch (post) {
    case StaffPost::Manager: return 170L;
    case StaffPost::AssistantManager: return 100L;
    case StaffPost::Scout: return 80L;
    case StaffPost::Physio: return 90L;
    case StaffPost::SetPieceCoach: return 70L;
    case StaffPost::GoalkeepingCoach: return 70L;
    case StaffPost::YouthManager: return 80L;
    case StaffPost::SportsScientist: return 95L;
    }
    return 100L;
}

} // namespace

const char* staffPostName(StaffPost post) noexcept {
    switch (post) {
    case StaffPost::Manager: return "Treinador";
    case StaffPost::AssistantManager: return "Auxiliar técnico";
    case StaffPost::Scout: return "Olheiro";
    case StaffPost::Physio: return "Preparador físico";
    case StaffPost::SetPieceCoach: return "Treinador de bolas paradas";
    case StaffPost::GoalkeepingCoach: return "Treinador de goleiros";
    case StaffPost::YouthManager: return "Treinador da base";
    case StaffPost::SportsScientist: return "Cientista do esporte";
    }
    return "Comissão";
}

const char* staffPostEffect(StaffPost post) noexcept {
    switch (post) {
    case StaffPost::Manager:
        return "Melhora o estilo de jogo, a liderança e a química do elenco";
    case StaffPost::AssistantManager:
        return "Apoia o manager no treino e no desenvolvimento dos jogadores";
    case StaffPost::Scout:
        return "Melhora a descoberta e o conhecimento de jogadores no mercado";
    case StaffPost::Physio:
        return "Reduz o risco de lesões e acelera a recuperação dos jogadores";
    case StaffPost::SetPieceCoach:
        return "Melhora a execução de bolas paradas defensivas e ofensivas";
    case StaffPost::GoalkeepingCoach:
        return "Melhora o treino e a saída de bola dos goleiros";
    case StaffPost::YouthManager:
        return "Melhora a promoção e o desenvolvimento dos juvenis";
    case StaffPost::SportsScientist:
        return "Otimiza carga física, treino e prevenção a lesões";
    }
    return "";
}

int staffPostCapacity(StaffPost post) noexcept {
    switch (post) {
    case StaffPost::Manager: return 1;
    case StaffPost::AssistantManager: return 2;
    case StaffPost::Scout: return 3;
    case StaffPost::Physio: return 2;
    case StaffPost::SetPieceCoach: return 1;
    case StaffPost::GoalkeepingCoach: return 1;
    case StaffPost::YouthManager: return 1;
    case StaffPost::SportsScientist: return 1;
    }
    return 1;
}

bool isStaffPostValid(StaffPost post) noexcept {
    const int raw = static_cast<int>(post);
    return raw >= 0 && raw < kStaffPostCount;
}

StaffPost suggestedPostFor(int rawRole, uint16_t candidateId) noexcept {
    switch (rawRole) {
    case 0: return StaffPost::Manager;
    case 1: return StaffPost::AssistantManager;
    case 2: return StaffPost::Scout;
    default: break;
    }
    // Postos sem equivalente no CSD: distribuição determinística pelo id para
    // que o mesmo candidato sempre sugira o mesmo posto.
    const int extra = static_cast<int>(candidateId % 5u);
    switch (extra) {
    case 0: return StaffPost::Physio;
    case 1: return StaffPost::SetPieceCoach;
    case 2: return StaffPost::GoalkeepingCoach;
    case 3: return StaffPost::YouthManager;
    default: return StaffPost::SportsScientist;
    }
}

int mapCsdSkill(int rawSkill) noexcept {
    const int clamped = std::clamp(rawSkill, 0, 100);
    // 0 -> 1 e 100 -> 20.
    return std::clamp(1 + (clamped * (kMaxSkill - 1) + 50) / 100, 1, kMaxSkill);
}

uint32_t ClubStaffManager::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int ClubStaffManager::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

ClubStaffCandidate* ClubStaffManager::findCandidate(int staffId) {
    for (ClubStaffCandidate& candidate : candidates_) {
        if (candidate.id == staffId) return &candidate;
    }
    return nullptr;
}

const ClubStaffCandidate* ClubStaffManager::findCandidate(int staffId) const {
    for (const ClubStaffCandidate& candidate : candidates_) {
        if (candidate.id == staffId) return &candidate;
    }
    return nullptr;
}

ClubStaffMember* ClubStaffManager::findStaffMember(int staffId) {
    for (ClubStaffMember& member : staff_) {
        if (member.id == staffId) return &member;
    }
    return nullptr;
}

const ClubStaffMember* ClubStaffManager::findStaffMember(int staffId) const {
    for (const ClubStaffMember& member : staff_) {
        if (member.id == staffId) return &member;
    }
    return nullptr;
}

long ClubStaffManager::baseSalary(StaffPost post, int skill) const {
    const int clampedSkill = std::clamp(skill, 1, kMaxSkill);
    const long base = 12000L + static_cast<long>(clampedSkill) * 4500L;
    return base * postMultiplier(post) / 100L;
}

long ClubStaffManager::expectedSalaryFor(StaffPost post, int skill) const {
    return baseSalary(post, skill);
}

long ClubStaffManager::signingOnFeeFor(StaffPost post, int skill) const {
    return baseSalary(post, skill) * 3L / 4L + 5000L;
}

void ClubStaffManager::initialize(const StaffDirectory& directory,
                                  const MarketClub& userClub,
                                  uint32_t seed) {
    candidates_.clear();
    staff_.clear();
    seed_ = seed;
    season_ = 1;
    userClubId_ = userClub.id;
    budget_ = userClub.budget;
    wageBudget_ = userClub.wageBudget;
    clubReputation_ = std::clamp(userClub.reputation, 0, 100);
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (std::size_t i = 0; i < directory.all.size(); ++i) {
        const StaffMember& source = directory.all[i];
        ClubStaffCandidate candidate;
        candidate.id = static_cast<int>(i) + 1;
        candidate.name = source.name;
        candidate.rawSkill = source.skill;
        candidate.skill = mapCsdSkill(source.skill);
        candidate.rawRole = source.role;
        candidate.clubId = source.clubId;
        candidate.contractYear = source.contractYear;
        candidate.suggestedPost = suggestedPostFor(source.role, candidate.id);
        // Só técnicos sem clube estão imediatamente disponíveis; técnicos de
        // outros clubes continuam vinculados e os do clube do usuário já estão
        // na comissão (available = false até uma dispensa).
        candidate.available = source.clubId == kFreeAgentClubId;
        candidates_.push_back(std::move(candidate));
    }

    assignInitialStaff(directory);
}

void ClubStaffManager::assignInitialStaff(const StaffDirectory& directory) {
    auto it = directory.byClub.find(userClubId_);
    if (it == directory.byClub.end()) return;

    const std::size_t firstCandidateIndex = 0;
    for (const StaffMember& source : it->second) {
        // Localiza o candidato correspondente (mesmo nome e clube).
        ClubStaffCandidate* candidate = nullptr;
        for (std::size_t i = firstCandidateIndex; i < candidates_.size(); ++i) {
            if (candidates_[i].name == source.name && candidates_[i].clubId == source.clubId) {
                candidate = &candidates_[i];
                break;
            }
        }
        if (!candidate) continue;

        StaffPost post = suggestedPostFor(source.role, candidate->id);
        if (staffCount(post) >= staffPostCapacity(post)) {
            // Procura um posto livre com a mesma capacidade.
            bool placed = false;
            for (int raw = 0; raw < kStaffPostCount && !placed; ++raw) {
                const StaffPost alternative = static_cast<StaffPost>(raw);
                if (alternative == StaffPost::Manager) continue;
                if (staffCount(alternative) < staffPostCapacity(alternative)) {
                    post = alternative;
                    placed = true;
                }
            }
            if (!placed) continue;
        }

        ClubStaffMember member;
        member.id = candidate->id;
        member.name = candidate->name;
        member.post = post;
        member.skill = candidate->skill;
        member.salaryAnnual = baseSalary(post, member.skill);
        member.signingOnFee = 0;
        member.contractEndSeason = season_ + 3;
        member.seasonsAtClub = 1;
        member.satisfaction = std::clamp(45 + member.skill + clubReputation_ / 4, 20, 95);
        member.salaryExpectation = member.salaryAnnual;
        member.renewalRequested = false;
        member.previousClubId = candidate->clubId;
        candidate->available = false;
        staff_.push_back(std::move(member));
    }
}

std::vector<ClubStaffCandidate> ClubStaffManager::availableCandidates() const {
    std::vector<ClubStaffCandidate> result;
    for (const ClubStaffCandidate& candidate : candidates_) {
        if (candidate.available) result.push_back(candidate);
    }
    return result;
}

std::vector<ClubStaffCandidate> ClubStaffManager::availableCandidates(StaffPost post) const {
    std::vector<ClubStaffCandidate> result;
    for (const ClubStaffCandidate& candidate : candidates_) {
        if (!candidate.available) continue;
        if (isStaffPostValid(post) && candidate.suggestedPost != post) continue;
        result.push_back(candidate);
    }
    return result;
}

const ClubStaffCandidate* ClubStaffManager::candidate(int staffId) const {
    return findCandidate(staffId);
}

StaffActionResult ClubStaffManager::hireCandidate(int staffId, StaffPost post) {
    StaffActionResult result;
    if (!isStaffPostValid(post)) {
        result.message = "Posto inválido para contratação.";
        return result;
    }
    ClubStaffCandidate* candidate = findCandidate(staffId);
    if (!candidate) {
        result.message = "Candidato não encontrado no CSD.";
        return result;
    }
    if (!candidate->available) {
        result.message = candidate->name + " não está disponível para contratação.";
        return result;
    }
    if (staffCount(post) >= staffPostCapacity(post)) {
        result.message = std::string("Não há vaga no posto de ") + staffPostName(post) + ".";
        return result;
    }

    const long salary = baseSalary(post, candidate->skill);
    const long fee = signingOnFeeFor(post, candidate->skill);
    if (fee > budget_) {
        result.message = "Orçamento insuficiente para pagar a signing-on fee (" +
                         std::to_string(fee) + ").";
        return result;
    }

    budget_ -= fee;
    candidate->available = false;

    ClubStaffMember member;
    member.id = candidate->id;
    member.name = candidate->name;
    member.post = post;
    member.skill = candidate->skill;
    member.salaryAnnual = salary;
    member.signingOnFee = fee;
    member.contractEndSeason = season_ + 3;
    member.seasonsAtClub = 1;
    member.satisfaction = std::clamp(60 + candidate->skill / 2 + clubReputation_ / 5, 30, 95);
    member.salaryExpectation = salary;
    member.renewalRequested = false;
    member.previousClubId = candidate->clubId;
    staff_.push_back(std::move(member));

    result.success = true;
    result.cost = fee;
    result.message = candidate->name + " contratado como " + staffPostName(post) +
                     " (salário anual " + std::to_string(salary) + ").";
    if (!payrollWithinBudget()) {
        result.warnings.push_back("A folha salarial da comissão excede o orçamento salarial do clube.");
    }
    if (staff_.size() < static_cast<std::size_t>(kMinimumStaffRequired)) {
        result.warnings.push_back("A comissão está abaixo do número mínimo de técnicos (" +
                                  std::to_string(kMinimumStaffRequired) + ").");
    }
    return result;
}

StaffActionResult ClubStaffManager::dismissStaff(int staffId) {
    StaffActionResult result;
    ClubStaffMember* member = findStaffMember(staffId);
    if (!member) {
        result.message = "Técnico não encontrado na comissão.";
        return result;
    }

    const int remaining = std::max(0, member->contractEndSeason - season_);
    long severance = member->salaryAnnual * static_cast<long>(remaining);
    if (remaining == 0) severance = member->salaryAnnual / 2;

    const std::string name = member->name;
    const bool wasManager = member->post == StaffPost::Manager;
    auto memberIt = std::find_if(staff_.begin(), staff_.end(),
                                 [staffId](const ClubStaffMember& entry) {
                                     return entry.id == staffId;
                                 });
    if (memberIt == staff_.end()) {
        result.message = "Técnico não encontrado na comissão.";
        return result;
    }

    if (severance > budget_) {
        result.warnings.push_back("A multa de " + std::to_string(severance) +
                                  " excede o orçamento disponível; o clube ficou no negativo.");
        budget_ = 0;
        result.cost = severance;
    } else {
        budget_ -= severance;
        result.cost = severance;
    }

    // O técnico volta para o mercado de disponíveis.
    if (ClubStaffCandidate* candidate = findCandidate(staffId)) {
        candidate->available = true;
        candidate->clubId = kFreeAgentClubId;
    }
    staff_.erase(memberIt);

    result.success = true;
    result.message = name + " dispensado. Multa: " + std::to_string(severance) + ".";

    if (staff_.size() < static_cast<std::size_t>(kMinimumStaffRequired)) {
        result.warnings.push_back("A comissão ficou abaixo do número mínimo de técnicos (" +
                                  std::to_string(kMinimumStaffRequired) + ").");
    }
    if (wasManager && !hasPost(StaffPost::Manager)) {
        result.warnings.push_back("O clube ficou sem Manager/Head Coach.");
    }
    if (!payrollWithinBudget()) {
        result.warnings.push_back("A folha salarial da comissão continua acima do orçamento salarial.");
    }
    return result;
}

StaffActionResult ClubStaffManager::requestSalaryIncrease(int staffId, long annualSalary) {
    StaffActionResult result;
    ClubStaffMember* member = findStaffMember(staffId);
    if (!member) {
        result.message = "Técnico não encontrado na comissão.";
        return result;
    }
    if (annualSalary <= member->salaryAnnual) {
        result.message = "O novo salário deve ser maior que o salário atual.";
        return result;
    }

    const long expectation = std::max(member->salaryExpectation, member->salaryAnnual);
    const long gap = annualSalary - expectation;
    int chance = 55 + clubReputation_ / 2 + member->satisfaction / 4;
    if (gap <= 0) {
        chance = 100;
    } else {
        const long reference = std::max<long>(1, expectation);
        const int gapPercent = static_cast<int>(std::min<long>(99, (gap * 100L) / reference));
        chance -= gapPercent;
        chance += rng_.range(-10, 10);
    }
    // A diretoria só topa ultrapassar o orçamento salarial ememergency.
    if (payrollTotal() - member->salaryAnnual + annualSalary > wageBudget_) {
        chance -= 20;
    }
    chance = std::clamp(chance, 0, 100);

    const bool accepted = rng_.range(1, 100) <= chance;
    if (!accepted) {
        member->satisfaction = std::clamp(member->satisfaction - 8, 0, 100);
        result.message = member->name + " recusou o aumento para " + std::to_string(annualSalary) +
                         " (esperativa: " + std::to_string(expectation) + ").";
        return result;
    }

    const long previous = member->salaryAnnual;
    member->salaryAnnual = annualSalary;
    member->salaryExpectation = annualSalary;
    member->satisfaction = std::clamp(member->satisfaction + 5, 0, 100);
    result.success = true;
    result.cost = annualSalary - previous;
    result.message = member->name + " aceitou o novo salário de " + std::to_string(annualSalary) + ".";
    if (!payrollWithinBudget()) {
        result.warnings.push_back("A folha salarial da comissão excede o orçamento salarial do clube.");
    }
    return result;
}

StaffActionResult ClubStaffManager::renewContract(int staffId, int years, long annualSalary) {
    StaffActionResult result;
    ClubStaffMember* member = findStaffMember(staffId);
    if (!member) {
        result.message = "Técnico não encontrado na comissão.";
        return result;
    }
    if (years <= 0) {
        result.message = "A renovação deve ter ao menos uma temporada.";
        return result;
    }

    const long proposed = annualSalary > 0 ? annualSalary : member->salaryAnnual;
    if (proposed <= member->salaryAnnual) {
        // Renovação sem aumento: aceita automaticamente.
        member->contractEndSeason = season_ + years;
        member->renewalRequested = false;
        member->satisfaction = std::clamp(member->satisfaction + 2, 0, 100);
        result.success = true;
        result.message = member->name + " renovou o contrato por " + std::to_string(years) +
                         " temporada(s) com salário de " + std::to_string(proposed) + ".";
        return result;
    }

    const StaffActionResult negotiation = requestSalaryIncrease(staffId, proposed);
    result.warnings = negotiation.warnings;
    if (!negotiation.success) {
        result.message = negotiation.message +
                         " O contrato não foi renovado e o técnico pode pedir para sair.";
        member->renewalRequested = true;
        member->satisfaction = std::clamp(member->satisfaction - 5, 0, 100);
        return result;
    }

    member->contractEndSeason = season_ + years;
    member->renewalRequested = false;
    result.success = true;
    result.cost = negotiation.cost;
    result.message = member->name + " renovou o contrato por " + std::to_string(years) +
                     " temporada(s) com salário de " + std::to_string(proposed) + ".";
    return result;
}

void ClubStaffManager::refreshRenewalRequests(int season) {
    for (ClubStaffMember& member : staff_) {
        if (member.contractEndSeason - season <= 1) member.renewalRequested = true;
    }
}

std::vector<std::string> ClubStaffManager::newSeason(int season) {
    season_ = std::max(1, season);
    std::vector<std::string> events;
    refreshRenewalRequests(season_);

    const bool payrollOk = payrollWithinBudget();
    for (ClubStaffMember& member : staff_) {
        member.seasonsAtClub += 1;
        // Expectativa salarial: sobe com o tempo, sobe mais se o técnico está
        // insatisfeito e um pouco mais quando a folha está apertada.
        int growth = 5 + rng_.range(0, 8);
        if (member.satisfaction < 50) growth += 4;
        if (!payrollOk) growth += 3;
        const long expectation = member.salaryAnnual * (100L + growth) / 100L;
        member.salaryExpectation = std::max(expectation, member.salaryAnnual + 1000L);

        if (member.renewalRequested) {
            events.push_back(member.name + " (" + staffPostName(member.post) +
                             ") pediu renovação de contrato; nova expectativa salarial: " +
                             std::to_string(member.salaryExpectation) + ".");
        }

        // Satisfação evolui lentamente conforme a folha salarial.
        if (payrollOk) {
            member.satisfaction = std::clamp(member.satisfaction + 2, 0, 100);
        } else {
            member.satisfaction = std::clamp(member.satisfaction - 4, 0, 100);
        }
    }
    if (events.empty()) {
        events.push_back("Nenhum técnico pediu renovação de contrato nesta temporada.");
    }
    return events;
}

std::vector<std::string> ClubStaffManager::advanceWeek() {
    std::vector<std::string> events;
    if (!staff_.empty() && !payrollWithinBudget()) {
        for (ClubStaffMember& member : staff_) {
            member.satisfaction = std::clamp(member.satisfaction - 1, 0, 100);
        }
        events.push_back("A folha salarial acima do orçamento está reduzindo a satisfação da comissão.");
    }
    return events;
}

const ClubStaffMember* ClubStaffManager::findStaff(int staffId) const {
    return findStaffMember(staffId);
}

int ClubStaffManager::staffCount() const {
    return static_cast<int>(staff_.size());
}

int ClubStaffManager::staffCount(StaffPost post) const {
    int count = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == post) ++count;
    }
    return count;
}

int ClubStaffManager::filledPosts() const {
    int filled = 0;
    for (int raw = 0; raw < kStaffPostCount; ++raw) {
        if (staffCount(static_cast<StaffPost>(raw)) > 0) ++filled;
    }
    return filled;
}

bool ClubStaffManager::hasPost(StaffPost post) const {
    return staffCount(post) > 0;
}

long ClubStaffManager::salaryAnnual(int staffId) const {
    const ClubStaffMember* member = findStaffMember(staffId);
    return member ? member->salaryAnnual : 0;
}

long ClubStaffManager::payrollTotal() const {
    long total = 0;
    for (const ClubStaffMember& member : staff_) total += member.salaryAnnual;
    return total;
}

bool ClubStaffManager::payrollWithinBudget() const {
    if (wageBudget_ <= 0) return payrollTotal() <= 0;
    return payrollTotal() <= wageBudget_;
}

long ClubStaffManager::payrollOverage() const {
    const long total = payrollTotal();
    if (wageBudget_ <= 0) return std::max(0L, total);
    return std::max(0L, total - wageBudget_);
}

std::vector<std::string> ClubStaffManager::warnings() const {
    std::vector<std::string> result;
    if (staff_.size() < static_cast<std::size_t>(kMinimumStaffRequired)) {
        result.push_back("Comissão técnica abaixo do mínimo de " +
                         std::to_string(kMinimumStaffRequired) + " técnicos.");
    }
    if (!hasPost(StaffPost::Manager)) {
        result.push_back("Não há Manager/Head Coach na comissão.");
    }
    if (!payrollWithinBudget()) {
        result.push_back("Folha salarial da comissão excede o orçamento salarial em " +
                         std::to_string(payrollOverage()) + ".");
    }
    if (budget_ < 0) {
        result.push_back("O orçamento do clube está negativo após custos com a comissão.");
    }
    for (const ClubStaffMember& member : staff_) {
        if (member.renewalRequested) {
            result.push_back(member.name + " solicitou renovação de contrato.");
        }
        if (member.satisfaction < 35) {
            result.push_back(member.name + " está muito insatisfeito (satisfação " +
                             std::to_string(member.satisfaction) + ").");
        }
    }
    return result;
}

int ClubStaffManager::averageSatisfaction() const {
    if (staff_.empty()) return 0;
    int total = 0;
    for (const ClubStaffMember& member : staff_) total += member.satisfaction;
    return total / static_cast<int>(staff_.size());
}

int ClubStaffManager::staffReputation() const {
    if (staff_.empty()) return 0;
    int skillTotal = 0;
    for (const ClubStaffMember& member : staff_) skillTotal += member.skill;
    const int averageSkill = skillTotal / static_cast<int>(staff_.size());
    const int completeness = filledPosts();
    const double completenessFactor = 0.6 + 0.4 * (static_cast<double>(completeness) /
                                                    static_cast<double>(kStaffPostCount));
    const double reputation = (static_cast<double>(averageSkill) * 5.0 * 0.7 +
                                static_cast<double>(averageSatisfaction()) * 0.3) *
                               completenessFactor;
    return std::clamp(static_cast<int>(reputation), 0, 100);
}

int ClubStaffManager::moraleEffect() const {
    if (staff_.empty()) return -20;
    const int satisfactionEffect = (averageSatisfaction() - 55) / 4;
    const int completeness = filledPosts();
    const int leadership = hasPost(StaffPost::Manager) ? 3 : -6;
    const int completenessEffect = (completeness - 3) * 2;
    return std::clamp(satisfactionEffect + leadership + completenessEffect, -20, 20);
}

int ClubStaffManager::boardConfidenceEffect() const {
    if (staff_.empty()) return -25;
    const int satisfactionEffect = (averageSatisfaction() - 50) / 5;
    const int managerBonus = hasPost(StaffPost::Manager) ? 5 : -8;
    const int budgetPenalty = payrollWithinBudget() ? 0 : -10;
    return std::clamp(satisfactionEffect + managerBonus + budgetPenalty, -25, 25);
}

int ClubStaffManager::scoutingQuality() const {
    int quality = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == StaffPost::Scout) quality += member.skill * 3;
        else if (member.post == StaffPost::AssistantManager) quality += member.skill;
    }
    return std::clamp(quality, 0, 100);
}

int ClubStaffManager::injuryRiskReduction() const {
    int reduction = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == StaffPost::Physio) reduction += member.skill * 2;
        else if (member.post == StaffPost::SportsScientist) reduction += member.skill;
    }
    return std::clamp(reduction, 0, 60);
}

int ClubStaffManager::trainingEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        switch (member.post) {
        case StaffPost::Manager: effect += member.skill * 2; break;
        case StaffPost::AssistantManager: effect += member.skill * 2; break;
        case StaffPost::SportsScientist: effect += member.skill * 3; break;
        case StaffPost::Physio: effect += member.skill; break;
        case StaffPost::GoalkeepingCoach: effect += member.skill; break;
        default: break;
        }
    }
    return std::clamp(effect, 0, 100);
}

int ClubStaffManager::chemistryEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        switch (member.post) {
        case StaffPost::Manager: effect += member.skill * 2; break;
        case StaffPost::AssistantManager: effect += member.skill; break;
        case StaffPost::SetPieceCoach: effect += member.skill; break;
        case StaffPost::GoalkeepingCoach: effect += member.skill; break;
        default: break;
        }
    }
    effect += (averageSatisfaction() - 50) / 3;
    return std::clamp(effect, -20, 100);
}

int ClubStaffManager::youthDevelopmentEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == StaffPost::YouthManager) effect += member.skill * 3;
        else if (member.post == StaffPost::SportsScientist) effect += member.skill;
    }
    return std::clamp(effect, 0, 100);
}

int ClubStaffManager::playerDevelopmentEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        switch (member.post) {
        case StaffPost::AssistantManager: effect += member.skill * 2; break;
        case StaffPost::Manager: effect += member.skill; break;
        case StaffPost::SportsScientist: effect += member.skill * 2; break;
        case StaffPost::YouthManager: effect += member.skill * 2; break;
        case StaffPost::Physio: effect += member.skill; break;
        default: break;
        }
    }
    return std::clamp(effect, 0, 100);
}

int ClubStaffManager::goalkeepingEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == StaffPost::GoalkeepingCoach) effect += member.skill * 3;
    }
    return std::clamp(effect, 0, 100);
}

int ClubStaffManager::setPieceEffect() const {
    int effect = 0;
    for (const ClubStaffMember& member : staff_) {
        if (member.post == StaffPost::SetPieceCoach) effect += member.skill * 3;
    }
    return std::clamp(effect, 0, 100);
}

std::vector<std::string> ClubStaffManager::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Comissão técnica: " + std::to_string(staff_.size()) + " técnico(s), " +
                    std::to_string(filledPosts()) + " posto(s) ocupado(s)");
    for (const ClubStaffMember& member : staff_) {
        lines.push_back(member.name + " - " + staffPostName(member.post) + " - habilidade " +
                        std::to_string(member.skill) + "/20 - salário " +
                        std::to_string(member.salaryAnnual) + " - satisfação " +
                        std::to_string(member.satisfaction));
    }
    lines.push_back("Custo anual total da comissão: " + std::to_string(payrollTotal()));
    lines.push_back("Orçamento salarial: " + std::to_string(wageBudget_) +
                    (payrollWithinBudget() ? " (dentro do limite)" : " (EXCEDIDO em " +
                     std::to_string(payrollOverage()) + ")"));
    lines.push_back("Reputação da comissão: " + std::to_string(staffReputation()) + "/100");
    lines.push_back("Impactos: scouting " + std::to_string(scoutingQuality()) +
                    ", lesões -" + std::to_string(injuryRiskReduction()) + "%, treino " +
                    std::to_string(trainingEffect()) + ", química " +
                    std::to_string(chemistryEffect()) + ", base " +
                    std::to_string(youthDevelopmentEffect()) + ", desenvolvimento " +
                    std::to_string(playerDevelopmentEffect()));
    for (const std::string& warning : warnings()) {
        lines.push_back("Aviso: " + warning);
    }
    return lines;
}

std::string ClubStaffManager::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << season_ << '|' << userClubId_ << '|'
           << budget_ << '|' << wageBudget_ << '|' << clubReputation_ << '\n';
    for (const ClubStaffCandidate& candidate : candidates_) {
        output << "CAND|" << candidate.id << '|' << candidate.name << '|' << candidate.skill << '|'
               << candidate.rawSkill << '|' << candidate.rawRole << '|' << candidate.clubId << '|'
               << candidate.contractYear << '|' << (candidate.available ? 1 : 0) << '|'
               << static_cast<int>(candidate.suggestedPost) << '\n';
    }
    for (const ClubStaffMember& member : staff_) {
        output << "STAFF|" << member.id << '|' << escapeField(member.name) << '|'
               << static_cast<int>(member.post) << '|' << member.skill << '|' << member.salaryAnnual
               << '|' << member.signingOnFee << '|' << member.contractEndSeason << '|'
               << member.seasonsAtClub << '|' << member.satisfaction << '|'
               << member.salaryExpectation << '|' << (member.renewalRequested ? 1 : 0) << '|'
               << member.previousClubId << '\n';
    }
    return output.str();
}

ClubStaffManager ClubStaffManager::deserialize(const std::string& serialized) {
    ClubStaffManager system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 8) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            int season = 0;
            uint16_t userClubId = 0;
            long budget = 0;
            long wageBudget = 0;
            int reputation = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], season) || !parseUint16(fields[4], userClubId) ||
                !parseLong(fields[5], budget) || !parseLong(fields[6], wageBudget) ||
                !parseInt(fields[7], reputation)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.season_ = season;
            system.userClubId_ = userClubId;
            system.budget_ = budget;
            system.wageBudget_ = wageBudget;
            system.clubReputation_ = reputation;
            sawMeta = true;
        } else if (fields[0] == "CAND") {
            if (fields.size() != 10) return {};
            ClubStaffCandidate candidate;
            int id = 0;
            int skill = 0;
            int rawSkill = 0;
            int rawRole = 0;
            uint16_t clubId = 0;
            int contractYear = 0;
            bool available = false;
            int suggested = -1;
            if (!parseInt(fields[1], id) || !parseInt(fields[3], skill) ||
                !parseInt(fields[4], rawSkill) || !parseInt(fields[5], rawRole) ||
                !parseUint16(fields[6], clubId) || !parseInt(fields[7], contractYear) ||
                !parseBool(fields[8], available) || !parseInt(fields[9], suggested)) {
                return {};
            }
            candidate.id = id;
            candidate.name = unescapeField(fields[2]);
            candidate.skill = std::clamp(skill, 1, kMaxSkill);
            candidate.rawSkill = rawSkill;
            candidate.rawRole = rawRole;
            candidate.clubId = clubId;
            candidate.contractYear = contractYear;
            candidate.available = available;
            candidate.suggestedPost = suggested >= 0 && suggested < kStaffPostCount
                                          ? static_cast<StaffPost>(suggested)
                                          : StaffPost::AssistantManager;
            system.candidates_.push_back(std::move(candidate));
        } else if (fields[0] == "STAFF") {
            if (fields.size() != 13) return {};
            ClubStaffMember member;
            int id = 0;
            int post = -1;
            int skill = 0;
            long salary = 0;
            long fee = 0;
            int contractEnd = 0;
            int seasons = 0;
            int satisfaction = 0;
            long expectation = 0;
            bool renewal = false;
            uint16_t previousClub = 0;
            if (!parseInt(fields[1], id) || !parseInt(fields[3], post) ||
                !parseInt(fields[4], skill) || !parseLong(fields[5], salary) ||
                !parseLong(fields[6], fee) || !parseInt(fields[7], contractEnd) ||
                !parseInt(fields[8], seasons) || !parseInt(fields[9], satisfaction) ||
                !parseLong(fields[10], expectation) || !parseBool(fields[11], renewal) ||
                !parseUint16(fields[12], previousClub)) {
                return {};
            }
            if (post < 0 || post >= kStaffPostCount) return {};
            member.id = id;
            member.name = unescapeField(fields[2]);
            member.post = static_cast<StaffPost>(post);
            member.skill = std::clamp(skill, 1, kMaxSkill);
            member.salaryAnnual = salary;
            member.signingOnFee = fee;
            member.contractEndSeason = contractEnd;
            member.seasonsAtClub = seasons;
            member.satisfaction = std::clamp(satisfaction, 0, 100);
            member.salaryExpectation = expectation;
            member.renewalRequested = renewal;
            member.previousClubId = previousClub;
            system.staff_.push_back(std::move(member));
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};
    return system;
}

} // namespace fcm
