#include "fansupport.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

const char* ambitionName(FanAmbition ambition) {
    switch (ambition) {
        case FanAmbition::Title: return "titulo";
        case FanAmbition::Promotion: return "promocao";
        case FanAmbition::Survive: return "sobreviver";
    }
    return "sobreviver";
}

FanAmbition parseAmbition(int value) {
    if (value == static_cast<int>(FanAmbition::Title)) return FanAmbition::Title;
    if (value == static_cast<int>(FanAmbition::Promotion)) return FanAmbition::Promotion;
    return FanAmbition::Survive;
}

const char* metricName(CampaignMetric metric) {
    switch (metric) {
        case CampaignMetric::Wins: return "vitorias";
        case CampaignMetric::Goals: return "gols";
        case CampaignMetric::LeaguePosition: return "posicao";
        case CampaignMetric::GoodResults: return "resultados";
    }
    return "resultados";
}

CampaignMetric parseMetric(int value) {
    if (value >= 0 && value <= 3) return static_cast<CampaignMetric>(value);
    return CampaignMetric::GoodResults;
}

const char* goalName(SeasonGoalType type) {
    switch (type) {
        case SeasonGoalType::LeaguePosition: return "posicao";
        case SeasonGoalType::WinGames: return "vitorias";
        case SeasonGoalType::ScoreGoals: return "gols";
        case SeasonGoalType::QualifyForCup: return "copa";
    }
    return "copa";
}

SeasonGoalType parseGoalType(int value) {
    if (value >= 0 && value <= 3) return static_cast<SeasonGoalType>(value);
    return SeasonGoalType::QualifyForCup;
}

const char* statusName(CampaignStatus status) {
    switch (status) {
        case CampaignStatus::Active: return "ativa";
        case CampaignStatus::Completed: return "concluida";
        case CampaignStatus::Failed: return "fracassada";
    }
    return "ativa";
}

CampaignStatus parseStatus(int value) {
    if (value == 1) return CampaignStatus::Completed;
    if (value == 2) return CampaignStatus::Failed;
    return CampaignStatus::Active;
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char c : value) {
        if (c == '\\') escaped += "\\\\";
        else if (c == '\t') escaped += "\\t";
        else if (c == '\n') escaped += "\\n";
        else if (c == '\r') escaped += "\\r";
        else escaped += c;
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

bool parseUnsigned64(const std::string& value, uint64_t& result) {
    unsigned long long parsed = 0;
    try {
        std::size_t consumed = 0;
        parsed = std::stoull(value, &consumed);
        if (consumed != value.size()) return false;
    } catch (...) {
        return false;
    }
    result = static_cast<uint64_t>(parsed);
    return true;
}

bool parseBool(const std::string& value, bool& result) {
    if (value == "1") {
        result = true;
        return true;
    }
    if (value == "0") {
        result = false;
        return true;
    }
    return false;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    std::istringstream stream(line);
    while (std::getline(stream, field, '\t')) fields.push_back(field);
    return fields;
}

int clamp(int low, int value, int high) { return std::clamp(value, low, high); }

} // namespace

uint32_t FanSupportSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int FanSupportSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

void FanSupportSystem::initialize(const std::string& clubName, int clubReputation, uint32_t seed) {
    clubName_ = clubName;
    campaigns_.clear();
    goals_.clear();
    pendingBonus_ = 0;
    bonusEarned_ = 0;
    nextCampaignId_ = 1;
    leagueSize_ = 20;
    winsCount_ = 0;
    goalsCount_ = 0;
    seed_ = seed ? seed : 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed_) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    const int reputation = clamp(1, clubReputation, 100);
    profile_.clubReputation = reputation;
    profile_.supporters = 18000L + static_cast<long>(reputation) * 620L +
                          static_cast<long>(rng_.range(0, 9000));
    profile_.loyalty = clamp(35, 48 + reputation / 2 + rng_.range(-5, 8), 100);
    profile_.mood = clamp(35, 55 + reputation / 4, 100);
    profile_.clubLove = clamp(20, profile_.loyalty - 10, 100);
    profile_.ambition = reputation >= 75 ? FanAmbition::Title
                       : reputation >= 48 ? FanAmbition::Promotion
                                          : FanAmbition::Survive;
    createDefaultSeasonGoals();
}

void FanSupportSystem::setLeagueSize(int leagueSize) {
    leagueSize_ = std::max(2, leagueSize);
}

void FanSupportSystem::createDefaultSeasonGoals() {
    goals_.clear();
    int positionTarget = 8;
    int winsTarget = 16;
    int goalsTarget = 32;
    if (profile_.ambition == FanAmbition::Title) {
        positionTarget = 1;
        winsTarget = 28;
        goalsTarget = 48;
    } else if (profile_.ambition == FanAmbition::Promotion) {
        positionTarget = 3;
        winsTarget = 22;
        goalsTarget = 40;
    }
    addSeasonGoal(SeasonGoalType::LeaguePosition, positionTarget,
                  "Terminar a temporada na posicao " + std::to_string(positionTarget));
    addSeasonGoal(SeasonGoalType::WinGames, winsTarget,
                  "Vencer " + std::to_string(winsTarget) + " jogos");
    addSeasonGoal(SeasonGoalType::ScoreGoals, goalsTarget,
                  "Marcar " + std::to_string(goalsTarget) + " gols");
    addSeasonGoal(SeasonGoalType::QualifyForCup, 1, "Classificar para a copa");
}

bool FanSupportSystem::addSeasonGoal(SeasonGoalType type, int target, const std::string& description) {
    if (target <= 0) return false;
    for (const SeasonGoal& goal : goals_) {
        if (goal.type == type) return false;
    }
    SeasonGoal goal;
    goal.type = type;
    goal.target = target;
    goal.description = description;
    goals_.push_back(std::move(goal));
    return true;
}

bool FanSupportSystem::launchCampaign(const std::string& objective,
                                      CampaignMetric metric,
                                      int target,
                                      int weeks,
                                      const std::string& reward,
                                      long cost,
                                      long rewardValue,
                                      int reputationAtRisk) {
    if (objective.empty() || target <= 0 || weeks <= 0 || cost < 0 || rewardValue < 0) return false;
    for (const FanCampaign& campaign : campaigns_) {
        if (campaign.status == CampaignStatus::Active) return false;
    }
    FanCampaign campaign;
    campaign.id = nextCampaignId_++;
    campaign.objective = objective;
    campaign.metric = metric;
    campaign.target = target;
    campaign.weeksRemaining = weeks;
    campaign.initialWeeks = weeks;
    campaign.reward = reward;
    campaign.cost = cost;
    campaign.rewardValue = rewardValue;
    campaign.reputationAtRisk = clamp(0, reputationAtRisk, 30);
    campaign.status = CampaignStatus::Active;
    campaigns_.push_back(std::move(campaign));
    applyMood(-2);
    return true;
}

bool FanSupportSystem::cancelCampaign(uint16_t campaignId) {
    for (FanCampaign& campaign : campaigns_) {
        if (campaign.id != campaignId || campaign.status != CampaignStatus::Active) continue;
        campaign.status = CampaignStatus::Failed;
        applyMood(-2);
        return true;
    }
    return false;
}

void FanSupportSystem::applyMood(int delta) {
    profile_.mood = clamp(0, profile_.mood + delta, 100);
}

void FanSupportSystem::onMatchResult(int goalsFor,
                                     int goalsAgainst,
                                     int leaguePosition,
                                     int leagueSize,
                                     bool cupQualified,
                                     bool finalRound) {
    if (leagueSize > 0) leagueSize_ = std::max(2, leagueSize);
    const int scored = std::max(0, goalsFor);
    const int conceded = std::max(0, goalsAgainst);
    goalsCount_ += scored;
    const bool won = scored > conceded;
    const bool drawn = scored == conceded;
    if (won) ++winsCount_;

    int moodDelta = won ? 5 : drawn ? 1 : -5;
    moodDelta += clamp(0, scored - 1, 3);
    if (!won && conceded > scored + 1) moodDelta -= 2;
    applyMood(moodDelta);
    profile_.clubLove = clamp(0, profile_.clubLove + (won ? 1 : drawn ? 0 : -1), 100);

    int expectedPosition = leagueSize_ / 2;
    if (profile_.ambition == FanAmbition::Title) expectedPosition = 2;
    else if (profile_.ambition == FanAmbition::Promotion) expectedPosition = 4;
    if (leaguePosition > 0 && leaguePosition <= expectedPosition) applyMood(3);
    else if (leaguePosition > 0 && leaguePosition > leagueSize_ / 2) applyMood(-3);

    for (FanCampaign& campaign : campaigns_) {
        if (campaign.status != CampaignStatus::Active) continue;
        if (campaign.bestPosition == 0 || (leaguePosition > 0 && leaguePosition < campaign.bestPosition)) {
            campaign.bestPosition = leaguePosition;
        }
        const int before = campaign.goals;
        campaign.goals = before + scored;
        if (campaign.metric == CampaignMetric::Goals) {
            campaign.progress = clamp(0, campaign.goals * 100 / campaign.target, 100);
        } else if (campaign.metric == CampaignMetric::Wins) {
            if (won) ++campaign.wins;
            campaign.progress = clamp(0, campaign.wins * 100 / campaign.target, 100);
        } else if (campaign.metric == CampaignMetric::LeaguePosition) {
            const int expected = std::max(campaign.target + 1, leagueSize_ / 2);
            if (leaguePosition > 0 && leaguePosition <= campaign.target) campaign.progress = 100;
            else if (leaguePosition > 0) campaign.progress = clamp(0, (expected - leaguePosition) * 100 / (expected - campaign.target), 100);
        } else {
            campaign.progress = clamp(0, campaign.progress + (won ? 25 : drawn ? 8 : -12), 100);
        }
        if (campaign.progress >= 100) {
            campaign.status = CampaignStatus::Completed;
            pendingBonus_ += campaign.rewardValue;
            bonusEarned_ += campaign.rewardValue;
            profile_.clubReputation = clamp(0, profile_.clubReputation + 3, 100);
            profile_.clubLove = clamp(0, profile_.clubLove + 2, 100);
            applyMood(8);
        }
    }

    evaluateSeasonGoals(leaguePosition, leagueSize_, cupQualified, finalRound);
}

void FanSupportSystem::onManagerDecision(ManagerDecision decision) {
    switch (decision) {
        case ManagerDecision::VeryDefensiveStyle:
            applyMood(-4);
            profile_.clubLove = clamp(0, profile_.clubLove - 1, 100);
            break;
        case ManagerDecision::VeryAttackingStyle:
            applyMood(3);
            profile_.clubLove = clamp(0, profile_.clubLove + 1, 100);
            break;
        case ManagerDecision::PlayerSold:
            applyMood(-7);
            profile_.loyalty = clamp(0, profile_.loyalty - 2, 100);
            profile_.clubLove = clamp(0, profile_.clubLove - 3, 100);
            break;
        case ManagerDecision::BoardSatisfied:
            applyMood(4);
            profile_.clubReputation = clamp(0, profile_.clubReputation + 1, 100);
            break;
        case ManagerDecision::BoardUnhappy:
            applyMood(-6);
            profile_.clubReputation = clamp(0, profile_.clubReputation - 1, 100);
            break;
    }
}

void FanSupportSystem::advanceWeek() {
    for (FanCampaign& campaign : campaigns_) {
        if (campaign.status != CampaignStatus::Active) continue;
        --campaign.weeksRemaining;
        if (campaign.weeksRemaining > 0) continue;
        campaign.status = CampaignStatus::Failed;
        profile_.clubReputation = clamp(0, profile_.clubReputation - campaign.reputationAtRisk, 100);
        profile_.clubLove = clamp(0, profile_.clubLove - 1, 100);
        applyMood(-6);
    }
    profile_.loyalty += profile_.clubLove > profile_.loyalty ? 1 : -1;
    profile_.loyalty = clamp(0, profile_.loyalty, 100);
}

void FanSupportSystem::endSeason(int finalPosition, int leagueSize, bool cupQualified) {
    if (leagueSize > 0) leagueSize_ = std::max(2, leagueSize);
    evaluateSeasonGoals(finalPosition, leagueSize_, cupQualified, true);
}

SeasonGoal* FanSupportSystem::findGoal(SeasonGoalType type) {
    for (SeasonGoal& goal : goals_) {
        if (goal.type == type) return &goal;
    }
    return nullptr;
}

void FanSupportSystem::evaluateSeasonGoals(int position,
                                           int leagueSize,
                                           bool cupQualified,
                                           bool finalRound) {
    const int size = leagueSize > 0 ? leagueSize : leagueSize_;
    for (SeasonGoal& goal : goals_) {
        if (goal.achieved || goal.failed) continue;
        switch (goal.type) {
            case SeasonGoalType::LeaguePosition: {
                const int expected = std::max(goal.target + 1, size / 2);
                if (position > 0 && position <= goal.target) goal.progress = 100;
                else if (position > 0) goal.progress = clamp(0, (expected - position) * 100 / (expected - goal.target), 100);
                if (finalRound) {
                    goal.achieved = position > 0 && position <= goal.target;
                    goal.failed = !goal.achieved;
                }
                break;
            }
            case SeasonGoalType::WinGames:
                goal.progress = clamp(0, winsCount_ * 100 / goal.target, 100);
                if (winsCount_ >= goal.target) goal.achieved = true;
                if (finalRound && !goal.achieved) goal.failed = true;
                break;
            case SeasonGoalType::ScoreGoals:
                goal.progress = clamp(0, goalsCount_ * 100 / goal.target, 100);
                if (goalsCount_ >= goal.target) goal.achieved = true;
                if (finalRound && !goal.achieved) goal.failed = true;
                break;
            case SeasonGoalType::QualifyForCup:
                goal.progress = cupQualified ? 100 : 0;
                if (cupQualified) goal.achieved = true;
                if (finalRound && !goal.achieved) goal.failed = true;
                break;
        }
    }
}

const FanProfile& FanSupportSystem::profile() const { return profile_; }
const std::vector<FanCampaign>& FanSupportSystem::campaigns() const { return campaigns_; }
const std::vector<SeasonGoal>& FanSupportSystem::seasonGoals() const { return goals_; }
int FanSupportSystem::wins() const { return winsCount_; }
int FanSupportSystem::goals() const { return goalsCount_; }

std::vector<FanCampaign> FanSupportSystem::activeCampaigns() const {
    std::vector<FanCampaign> result;
    for (const FanCampaign& campaign : campaigns_) {
        if (campaign.status == CampaignStatus::Active) result.push_back(campaign);
    }
    return result;
}

long FanSupportSystem::weeklyTicketRevenue() const {
    const long base = profile_.supporters * (30 + profile_.mood) / 1000;
    const long loyaltyFactor = 80 + profile_.loyalty * 2;
    return std::max(0L, base * loyaltyFactor / 100);
}

long FanSupportSystem::weeklyShopRevenue() const {
    if (profile_.mood < 25) return 0;
    const long base = profile_.supporters * (profile_.mood - 10) / 2500;
    const long loveFactor = 70 + profile_.clubLove * 2;
    return std::max(0L, base * loveFactor / 100);
}

long FanSupportSystem::totalWeeklyRevenue() const {
    return weeklyTicketRevenue() + weeklyShopRevenue();
}

long FanSupportSystem::pendingCampaignBonus() const { return pendingBonus_; }

long FanSupportSystem::collectCampaignBonus() {
    const long value = pendingBonus_;
    pendingBonus_ = 0;
    return value;
}

long FanSupportSystem::campaignBonusEarned() const { return bonusEarned_; }

std::vector<std::string> FanSupportSystem::summary() const {
    std::vector<std::string> result;
    result.push_back("Torcida de " + clubName_ + ": " + std::to_string(profile_.supporters) + " seguidores");
    result.push_back("Lealdade: " + std::to_string(profile_.loyalty) + " | Amor pelo clube: " +
                     std::to_string(profile_.clubLove));
    result.push_back("Humor: " + std::to_string(profile_.mood) + " | Reputacao do clube: " +
                     std::to_string(profile_.clubReputation));
    result.push_back("Ambicao da temporada: " + std::string(ambitionName(profile_.ambition)));
    result.push_back("Receita semanal extra da torcida: " + std::to_string(totalWeeklyRevenue()) +
                     " (bilheteria " + std::to_string(weeklyTicketRevenue()) + ", loja " +
                     std::to_string(weeklyShopRevenue()) + ")");
    if (campaigns_.empty()) result.push_back("Nenhuma campanha de torcedores");
    for (const FanCampaign& campaign : campaigns_) {
        result.push_back("Campanha " + std::to_string(campaign.id) + " [" +
                         statusName(campaign.status) + "] " + campaign.objective + ": " +
                         std::to_string(campaign.progress) + "% (" +
                         std::string(metricName(campaign.metric)) + " " +
                         std::to_string(campaign.target) + ", " +
                         std::to_string(campaign.weeksRemaining) + " semanas) - recompensa: " +
                         campaign.reward + " (custo " + std::to_string(campaign.cost) +
                         ", reputacao em risco " + std::to_string(campaign.reputationAtRisk) + ")");
    }
    for (const SeasonGoal& goal : goals_) {
        result.push_back("Meta " + std::string(goalName(goal.type)) + ": " + goal.description +
                         " - " + std::to_string(goal.progress) + "%" +
                         (goal.achieved ? " (alcancada)" : goal.failed ? " (fracassada)" : ""));
    }
    return result;
}

std::string FanSupportSystem::serialize() const {
    std::ostringstream stream;
    stream << "FANSUPPORT1\n";
    stream << "R\t" << seed_ << '\t' << rng_.state << '\t' << nextCampaignId_ << '\t'
           << leagueSize_ << '\t' << winsCount_ << '\t' << goalsCount_ << '\t' << pendingBonus_ << '\t'
           << bonusEarned_ << '\n';
    stream << "P\t" << escapeField(clubName_) << '\t' << profile_.supporters << '\t'
           << profile_.loyalty << '\t' << profile_.mood << '\t'
           << static_cast<int>(profile_.ambition) << '\t' << profile_.clubReputation << '\t'
           << profile_.clubLove << '\n';
    stream << "G\t" << goals_.size() << '\n';
    for (const SeasonGoal& goal : goals_) {
        stream << "T\t" << static_cast<int>(goal.type) << '\t' << escapeField(goal.description) << '\t'
               << goal.target << '\t' << goal.progress << '\t' << (goal.achieved ? 1 : 0) << '\t'
               << (goal.failed ? 1 : 0) << '\n';
    }
    stream << "K\t" << campaigns_.size() << '\n';
    for (const FanCampaign& campaign : campaigns_) {
        stream << "C\t" << campaign.id << '\t' << escapeField(campaign.objective) << '\t'
               << static_cast<int>(campaign.metric) << '\t' << campaign.target << '\t'
               << campaign.weeksRemaining << '\t' << campaign.initialWeeks << '\t'
               << escapeField(campaign.reward) << '\t' << campaign.cost << '\t'
               << campaign.rewardValue << '\t' << campaign.reputationAtRisk << '\t'
               << campaign.progress << '\t' << static_cast<int>(campaign.status) << '\t'
               << campaign.wins << '\t' << campaign.goals << '\t' << campaign.bestPosition << '\n';
    }
    return stream.str();
}

FanSupportSystem FanSupportSystem::deserialize(const std::string& serialized) {
    FanSupportSystem system;
    std::istringstream stream(serialized);
    std::string line;
    if (!std::getline(stream, line) || line != "FANSUPPORT1") return system;

    bool sawHeader = false;
    while (std::getline(stream, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        const char type = fields[0][0];
        if (type == 'R') {
            if (fields.size() != 9) return {};
            uint16_t nextId = 0;
            int leagueSize = 0;
            int wins = 0;
            int goals = 0;
            if (!parseUnsigned32(fields[1], system.seed_) || !parseUnsigned64(fields[2], system.rng_.state) ||
                !parseUnsigned16(fields[3], nextId) || !parseInt(fields[4], leagueSize) ||
                !parseInt(fields[5], wins) || !parseInt(fields[6], goals) ||
                !parseLong(fields[7], system.pendingBonus_) || !parseLong(fields[8], system.bonusEarned_)) {
                return {};
            }
            system.rng_.state = system.rng_.state == 0 ? 1 : system.rng_.state;
            system.nextCampaignId_ = nextId;
            system.leagueSize_ = std::max(2, leagueSize);
            system.winsCount_ = wins;
            system.goalsCount_ = goals;
            sawHeader = true;
        } else if (type == 'P') {
            if (fields.size() != 8) return {};
            int ambition = 0;
            if (!unescapeField(fields[1], system.clubName_) || !parseLong(fields[2], system.profile_.supporters) ||
                !parseInt(fields[3], system.profile_.loyalty) || !parseInt(fields[4], system.profile_.mood) ||
                !parseInt(fields[5], ambition) || !parseInt(fields[6], system.profile_.clubReputation) ||
                !parseInt(fields[7], system.profile_.clubLove)) {
                return {};
            }
            system.profile_.ambition = parseAmbition(ambition);
        } else if (type == 'G') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0 || count > 100) return {};
            system.goals_.clear();
            system.goals_.reserve(static_cast<std::size_t>(count));
        } else if (type == 'T') {
            if (fields.size() != 7) return {};
            SeasonGoal goal;
            int goalType = 0;
            bool achieved = false;
            bool failed = false;
            if (!parseInt(fields[1], goalType) || !unescapeField(fields[2], goal.description) ||
                !parseInt(fields[3], goal.target) || !parseInt(fields[4], goal.progress) ||
                !parseBool(fields[5], achieved) || !parseBool(fields[6], failed)) {
                return {};
            }
            goal.type = parseGoalType(goalType);
            goal.achieved = achieved;
            goal.failed = failed;
            system.goals_.push_back(std::move(goal));
        } else if (type == 'K') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0 || count > 1000) return {};
            system.campaigns_.clear();
            system.campaigns_.reserve(static_cast<std::size_t>(count));
        } else if (type == 'C') {
            if (fields.size() != 16) return {};
            FanCampaign campaign;
            int metric = 0;
            int status = 0;
            if (!parseUnsigned16(fields[1], campaign.id) || !unescapeField(fields[2], campaign.objective) ||
                !parseInt(fields[3], metric) || !parseInt(fields[4], campaign.target) ||
                !parseInt(fields[5], campaign.weeksRemaining) || !parseInt(fields[6], campaign.initialWeeks) ||
                !unescapeField(fields[7], campaign.reward) || !parseLong(fields[8], campaign.cost) ||
                !parseLong(fields[9], campaign.rewardValue) || !parseInt(fields[10], campaign.reputationAtRisk) ||
                !parseInt(fields[11], campaign.progress) || !parseInt(fields[12], status) ||
                !parseInt(fields[13], campaign.wins) || !parseInt(fields[14], campaign.goals) ||
                !parseInt(fields[15], campaign.bestPosition)) {
                return {};
            }
            campaign.metric = parseMetric(metric);
            campaign.status = parseStatus(status);
            system.campaigns_.push_back(std::move(campaign));
        } else {
            return {};
        }
    }
    if (!sawHeader) return {};
    return system;
}

} // namespace fcm
