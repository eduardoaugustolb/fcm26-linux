#include "facilities.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

#include "game.hpp"

namespace fcm {
namespace {

uint32_t mixSeed(uint32_t seed, uint32_t salt) noexcept {
    uint64_t hash = 1469598103934665603ULL;
    hash ^= static_cast<uint64_t>(seed);
    hash *= 1099511628211ULL;
    hash ^= static_cast<uint64_t>(salt) + 0x9e3779b97f4a7c15ULL;
    hash *= 1099511628211ULL;
    hash ^= hash >> 29;
    hash *= 0xbf58476d1ce4e5b9ULL;
    hash ^= hash >> 32;
    return static_cast<uint32_t>(hash | 1ULL);
}

int clampLevel(int value) noexcept {
    return std::clamp(value, kMinFacilityLevel, kMaxFacilityLevel);
}

int conditionFactor(int condition) noexcept {
    return std::clamp(condition, 0, 100);
}

} // namespace

uint32_t FacilitiesSystem::Rng::next() {
    uint64_t x = state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    state = x;
    return static_cast<uint32_t>(x >> 32);
}

int FacilitiesSystem::Rng::range(int low, int high) {
    if (high <= low) {
        return low;
    }
    const uint32_t span = static_cast<uint32_t>(high - low + 1);
    return low + static_cast<int>(next() % span);
}

const char* FacilitiesSystem::facilityName(FacilityId id) {
    switch (id) {
    case FacilityId::Stadium: return "Estadio";
    case FacilityId::TrainingCentre: return "Centro de Treino";
    case FacilityId::Academy: return "Academia / Base";
    case FacilityId::MedicalCentre: return "Centro Medico";
    case FacilityId::Physiotherapy: return "Fisioterapia";
    case FacilityId::Retail: return "Retail";
    case FacilityId::Restaurant: return "Restaurante";
    case FacilityId::Hostel: return "Hostel";
    }
    return "Instalacao";
}

long FacilitiesSystem::upgradeBaseCost(FacilityId id) {
    switch (id) {
    case FacilityId::Stadium: return 750000L;
    case FacilityId::TrainingCentre: return 220000L;
    case FacilityId::Academy: return 180000L;
    case FacilityId::MedicalCentre: return 260000L;
    case FacilityId::Physiotherapy: return 140000L;
    case FacilityId::Retail: return 120000L;
    case FacilityId::Restaurant: return 110000L;
    case FacilityId::Hostel: return 90000L;
    }
    return 100000L;
}

long FacilitiesSystem::weeklyBaseCost(FacilityId id) {
    switch (id) {
    case FacilityId::Stadium: return 4000L;
    case FacilityId::TrainingCentre: return 3500L;
    case FacilityId::Academy: return 2500L;
    case FacilityId::MedicalCentre: return 3000L;
    case FacilityId::Physiotherapy: return 1500L;
    case FacilityId::Retail: return 1200L;
    case FacilityId::Restaurant: return 1200L;
    case FacilityId::Hostel: return 900L;
    }
    return 1000L;
}

long FacilitiesSystem::operatingBaseCost(FacilityId id) {
    switch (id) {
    case FacilityId::Stadium: return 6000L;
    case FacilityId::TrainingCentre: return 3000L;
    case FacilityId::Academy: return 2500L;
    case FacilityId::MedicalCentre: return 3500L;
    case FacilityId::Physiotherapy: return 1500L;
    case FacilityId::Retail: return 1800L;
    case FacilityId::Restaurant: return 1800L;
    case FacilityId::Hostel: return 1200L;
    }
    return 1500L;
}

int FacilitiesSystem::decayPerWeek(FacilityId id) {
    switch (id) {
    case FacilityId::Stadium: return 1;
    case FacilityId::TrainingCentre: return 2;
    case FacilityId::Academy: return 1;
    case FacilityId::MedicalCentre: return 1;
    case FacilityId::Physiotherapy: return 1;
    case FacilityId::Retail: return 1;
    case FacilityId::Restaurant: return 1;
    case FacilityId::Hostel: return 1;
    }
    return 1;
}

void FacilitiesSystem::initialize(const Club& club, uint32_t seed) {
    facilities_.clear();
    facilities_.reserve(kFacilityCount);
    seed_ = seed;
    totalSpent_ = 0;
    weekCounter_ = 0;
    rng_.state = mixSeed(seed, 0x46414331u);

    const std::size_t squadSize = club.players.size();
    int ratingSum = 0;
    for (const Player& player : club.players) {
        ratingSum += player.rating;
    }
    const int reputation = squadSize > 0 ? ratingSum / static_cast<int>(squadSize) : 50;
    clubReputation_ = std::clamp(reputation, 1, 99);

    const int size = static_cast<int>(squadSize);
    const int baseLevels[kFacilityCount] = {
        clampLevel(3 + clubReputation_ / 9 + size / 8),
        clampLevel(2 + clubReputation_ / 11 + size / 10),
        clampLevel(2 + clubReputation_ / 13 + size / 12),
        clampLevel(2 + clubReputation_ / 14 + size / 14),
        clampLevel(1 + clubReputation_ / 15 + size / 16),
        clampLevel(1 + clubReputation_ / 18 + size / 18),
        clampLevel(1 + clubReputation_ / 18 + size / 18),
        clampLevel(1 + clubReputation_ / 20 + size / 20)};

    for (int i = 0; i < kFacilityCount; ++i) {
        const FacilityId id = static_cast<FacilityId>(i);
        Facility facility;
        facility.id = id;
        facility.name = facilityName(id);
        facility.level = baseLevels[i];
        facility.condition = rng_.range(82, 100);
        facilities_.push_back(std::move(facility));
    }

    baseCapacity_ = 4000 + size * 600 + clubReputation_ * 150;
    refreshStadiumCapacity();
}

void FacilitiesSystem::initialize(const std::vector<Club>& clubs, uint16_t clubId, uint32_t seed) {
    const auto it = std::find_if(clubs.begin(), clubs.end(),
                                 [clubId](const Club& club) { return club.id == clubId; });
    if (it != clubs.end()) {
        initialize(*it, seed);
        return;
    }
    initialize(Club{}, seed);
}

void FacilitiesSystem::refreshStadiumCapacity() {
    for (Facility& facility : facilities_) {
        if (facility.id != FacilityId::Stadium) {
            continue;
        }
        facility.capacity = static_cast<int>(static_cast<long>(baseCapacity_) *
                                            (100 + (facility.level - 1) * 8) / 100);
        facility.capacity = std::max(facility.capacity, 1000);
    }
}

const Facility* FacilitiesSystem::find(FacilityId id) const {
    const auto it = std::find_if(facilities_.begin(), facilities_.end(),
                                 [id](const Facility& facility) { return facility.id == id; });
    return it == facilities_.end() ? nullptr : &*it;
}

int FacilitiesSystem::levelOf(FacilityId id) const {
    const Facility* facility = find(id);
    return facility != nullptr ? facility->level : 0;
}

int FacilitiesSystem::conditionOf(FacilityId id) const {
    const Facility* facility = find(id);
    return facility != nullptr ? facility->condition : 0;
}

long FacilitiesSystem::upgradeCost(FacilityId id, int levels) const {
    const Facility* facility = find(id);
    if (facility == nullptr || levels <= 0) {
        return 0;
    }
    const int current = facility->level;
    if (current >= kMaxFacilityLevel) {
        return 0;
    }
    const int target = std::min(current + levels, kMaxFacilityLevel);
    const long base = upgradeBaseCost(id);
    long total = 0;
    for (int level = current + 1; level <= target; ++level) {
        total += base * level * (20 + level) / 20;
    }
    return total;
}

bool FacilitiesSystem::upgradeFacility(FacilityId id, int levels, long availableBudget) {
    Facility* facility = nullptr;
    for (Facility& candidate : facilities_) {
        if (candidate.id == id) {
            facility = &candidate;
            break;
        }
    }
    if (facility == nullptr || levels <= 0) {
        return false;
    }
    if (facility->level >= kMaxFacilityLevel) {
        return false;
    }
    const long cost = upgradeCost(id, levels);
    if (cost <= 0 || cost > availableBudget) {
        return false;
    }

    facility->level = std::min(facility->level + levels, kMaxFacilityLevel);
    facility->condition = std::min(100, facility->condition + 15);
    totalSpent_ += cost;
    if (id == FacilityId::Stadium) {
        refreshStadiumCapacity();
    }
    return true;
}

long FacilitiesSystem::weeklyMaintenanceCost() const {
    long total = 0;
    for (const Facility& facility : facilities_) {
        const long base = weeklyBaseCost(facility.id);
        total += base * facility.level * (20 + facility.level) / 20;
    }
    return total;
}

long FacilitiesSystem::monthlyMaintenanceCost() const {
    return weeklyMaintenanceCost() * 13 / 3;
}

long FacilitiesSystem::totalMonthlyCost() const {
    long operating = 0;
    for (const Facility& facility : facilities_) {
        operating += operatingBaseCost(facility.id) * facility.level;
    }
    return monthlyMaintenanceCost() + operating;
}

bool FacilitiesSystem::canFundMaintenance(long availableBudget) const {
    return availableBudget >= weeklyMaintenanceCost();
}

void FacilitiesSystem::applyMaintenance(long amountPaid) {
    const long cost = weeklyMaintenanceCost();
    if (cost <= 0 || amountPaid <= 0) {
        return;
    }
    const int restored = static_cast<int>(std::min<long>(12, 12 * amountPaid / cost));
    if (restored <= 0) {
        return;
    }
    for (Facility& facility : facilities_) {
        facility.condition = std::min(100, facility.condition + restored);
    }
}

void FacilitiesSystem::advanceWeek(uint32_t seed) {
    ++weekCounter_;
    rng_.state = mixSeed(static_cast<uint32_t>(rng_.state ^ seed), weekCounter_);
    for (Facility& facility : facilities_) {
        const int wear = decayPerWeek(facility.id) + rng_.range(0, 1);
        facility.condition = std::max(0, facility.condition - wear);
    }
}

void FacilitiesSystem::recordTrainingUse(int players) {
    const int load = std::clamp(players / 10, 0, 4);
    for (Facility& facility : facilities_) {
        if (facility.id == FacilityId::TrainingCentre || facility.id == FacilityId::Academy) {
            facility.condition = std::max(0, facility.condition - load);
        }
    }
}

void FacilitiesSystem::recordMatchDay(int attendance) {
    const int capacity = stadiumCapacity();
    const int wear = capacity > 0 ? std::clamp(attendance * 2 / capacity, 0, 3) : 0;
    for (Facility& facility : facilities_) {
        if (facility.id == FacilityId::Stadium) {
            facility.condition = std::max(0, facility.condition - 1 - wear);
        } else if (facility.id == FacilityId::Retail || facility.id == FacilityId::Restaurant) {
            facility.condition = std::max(0, facility.condition - 1);
        }
    }
}

int FacilitiesSystem::stadiumCapacity() const {
    const Facility* facility = find(FacilityId::Stadium);
    return facility != nullptr ? facility->capacity : 0;
}

long FacilitiesSystem::averageTicketPrice() const {
    const Facility* stadium = find(FacilityId::Stadium);
    if (stadium == nullptr) {
        return 0;
    }
    const double condition = conditionFactor(stadium->condition) / 100.0;
    const double price = (12.0 + stadium->level * 1.6) * (0.75 + 0.25 * condition);
    return std::max(1L, static_cast<long>(price));
}

long FacilitiesSystem::gateReceipt() const {
    const int capacity = stadiumCapacity();
    if (capacity <= 0) {
        return 0;
    }
    const int fill = std::clamp(75 + supporterSupport() / 4, 70, 100);
    const long attendance = static_cast<long>(capacity) * fill / 100;
    return gateReceipt(static_cast<int>(attendance));
}

long FacilitiesSystem::gateReceipt(int attendance) const {
    const int capacity = stadiumCapacity();
    if (capacity <= 0 || attendance <= 0) {
        return 0;
    }
    const long sold = std::min<long>(attendance, capacity);
    return sold * averageTicketPrice();
}

long FacilitiesSystem::matchDayRevenue() const {
    const long gate = gateReceipt();
    const int attendance = static_cast<int>(gate / std::max(1L, averageTicketPrice()));
    long revenue = gate;

    const Facility* retail = find(FacilityId::Retail);
    if (retail != nullptr && retail->level > 0) {
        const double condition = conditionFactor(retail->condition) / 100.0;
        revenue += static_cast<long>(attendance / 50 * retail->level * 8.0 * condition);
    }
    const Facility* restaurant = find(FacilityId::Restaurant);
    if (restaurant != nullptr && restaurant->level > 0) {
        const double condition = conditionFactor(restaurant->condition) / 100.0;
        revenue += static_cast<long>(attendance / 100 * restaurant->level * 12.0 * condition);
    }
    const Facility* hostel = find(FacilityId::Hostel);
    if (hostel != nullptr && hostel->level > 0) {
        const double condition = conditionFactor(hostel->condition) / 100.0;
        revenue += static_cast<long>(hostel->level * 1500.0 * condition);
    }
    return revenue;
}

int FacilitiesSystem::trainingQuality() const {
    const Facility* training = find(FacilityId::TrainingCentre);
    if (training == nullptr) {
        return 0;
    }
    const double condition = 0.5 + conditionFactor(training->condition) / 200.0;
    const int quality = static_cast<int>((20.0 + training->level * 4.0) * condition);
    return std::clamp(quality, 0, 100);
}

int FacilitiesSystem::medicalQuality() const {
    const Facility* medical = find(FacilityId::MedicalCentre);
    const Facility* physio = find(FacilityId::Physiotherapy);
    if (medical == nullptr) {
        return 0;
    }
    const double medicalCondition = 0.5 + conditionFactor(medical->condition) / 200.0;
    const double physioCondition =
        physio != nullptr ? 0.5 + conditionFactor(physio->condition) / 200.0 : 0.5;
    double quality = (25.0 + medical->level * 3.5) * medicalCondition;
    if (physio != nullptr) {
        quality += physio->level * 0.75 * physioCondition;
    }
    return std::clamp(static_cast<int>(quality), 0, 100);
}

int FacilitiesSystem::academyQuality() const {
    const Facility* academy = find(FacilityId::Academy);
    if (academy == nullptr) {
        return 0;
    }
    const double condition = 0.5 + conditionFactor(academy->condition) / 200.0;
    const int quality = static_cast<int>((18.0 + academy->level * 4.0) * condition);
    return std::clamp(quality, 0, 100);
}

int FacilitiesSystem::academyPotentialBonus() const {
    const Facility* academy = find(FacilityId::Academy);
    if (academy == nullptr) {
        return 0;
    }
    const double condition = 0.5 + conditionFactor(academy->condition) / 200.0;
    return std::clamp(static_cast<int>((academy->level - 1) * 2.0 * condition), 0, 38);
}

int FacilitiesSystem::injuryRiskReduction() const {
    const int medical = medicalQuality();
    const Facility* physio = find(FacilityId::Physiotherapy);
    int reduction = static_cast<int>(medical * 0.40);
    if (physio != nullptr) {
        reduction += static_cast<int>(physio->level * 0.5 *
                                      (0.5 + conditionFactor(physio->condition) / 200.0));
    }
    return std::clamp(reduction, 0, 55);
}

int FacilitiesSystem::injuryRiskPercent() const {
    return std::clamp(100 - injuryRiskReduction(), 45, 100);
}

int FacilitiesSystem::moraleEffect() const {
    int effect = 0;
    const Facility* stadium = find(FacilityId::Stadium);
    if (stadium != nullptr) {
        effect += static_cast<int>((stadium->level - 10) *
                                   (0.5 + conditionFactor(stadium->condition) / 200.0));
    }
    const Facility* restaurant = find(FacilityId::Restaurant);
    if (restaurant != nullptr) {
        effect += static_cast<int>(restaurant->level / 4.0 *
                                   (0.5 + conditionFactor(restaurant->condition) / 200.0));
    }
    const Facility* hostel = find(FacilityId::Hostel);
    if (hostel != nullptr) {
        effect += static_cast<int>(hostel->level / 5.0 *
                                   (0.5 + conditionFactor(hostel->condition) / 200.0));
    }
    return std::clamp(effect, -10, 15);
}

int FacilitiesSystem::supporterSupport() const {
    const Facility* stadium = find(FacilityId::Stadium);
    if (stadium == nullptr) {
        return 0;
    }
    const double condition = conditionFactor(stadium->condition) / 100.0;
    int support = static_cast<int>(stadium->level * 3.2 * (0.6 + 0.4 * condition));
    support += (clubReputation_ - 50) / 3;
    return std::clamp(support, 0, 100);
}

int FacilitiesSystem::averageCondition() const {
    if (facilities_.empty()) {
        return 0;
    }
    long sum = 0;
    for (const Facility& facility : facilities_) {
        sum += facility.condition;
    }
    return static_cast<int>(sum / facilities_.size());
}

std::vector<std::string> FacilitiesSystem::summary() const {
    std::vector<std::string> lines;
    lines.reserve(facilities_.size() + 5);
    for (const Facility& facility : facilities_) {
        std::string line = facility.name + ": nível " + std::to_string(facility.level) +
                           "/20, condição " + std::to_string(facility.condition) + "%";
        if (facility.id == FacilityId::Stadium) {
            line += ", capacidade " + std::to_string(facility.capacity) +
                    ", bilheteira media " + std::to_string(averageTicketPrice());
        }
        line += ", manutencao semanal " + std::to_string(weeklyBaseCost(facility.id) *
                                                         facility.level * (20 + facility.level) / 20);
        lines.push_back(std::move(line));
    }
    lines.push_back("Custo semanal de manutencao: " + std::to_string(weeklyMaintenanceCost()));
    lines.push_back("Custo mensal total (manutencao + operacao): " + std::to_string(totalMonthlyCost()));
    lines.push_back("Receita estimada de bilheteria por jogo: " + std::to_string(gateReceipt()));
    lines.push_back("Condicao media das instalacoes: " + std::to_string(averageCondition()) + "%");
    return lines;
}

std::string FacilitiesSystem::serialize() const {
    std::ostringstream out;
    out << "FCM26FAC1\n";
    out << "S " << seed_ << ' ' << totalSpent_ << ' ' << weekCounter_ << ' ' << baseCapacity_ << ' '
        << clubReputation_ << '\n';
    for (const Facility& facility : facilities_) {
        out << "F " << static_cast<int>(facility.id) << ' ' << facility.level << ' '
            << facility.condition << ' ' << facility.capacity << '\n';
    }
    out << "E\n";
    return out.str();
}

FacilitiesSystem FacilitiesSystem::deserialize(const std::string& data) {
    FacilitiesSystem system;
    std::istringstream in(data);
    std::string line;
    if (!std::getline(in, line) || line != "FCM26FAC1") {
        return system;
    }

    std::vector<Facility> facilities;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "E") {
            break;
        }
        if (tag == "S") {
            row >> system.seed_ >> system.totalSpent_ >> system.weekCounter_ >> system.baseCapacity_
                >> system.clubReputation_;
            continue;
        }
        if (tag == "F") {
            int id = 0;
            Facility facility;
            row >> id >> facility.level >> facility.condition >> facility.capacity;
            if (id < 0 || id >= kFacilityCount) {
                continue;
            }
            facility.id = static_cast<FacilityId>(id);
            facility.name = facilityName(facility.id);
            facility.level = clampLevel(facility.level);
            facility.condition = std::clamp(facility.condition, 0, 100);
            facility.capacity = std::max(0, facility.capacity);
            facilities.push_back(std::move(facility));
        }
    }

    if (facilities.size() == kFacilityCount) {
        system.facilities_ = std::move(facilities);
    } else {
        // Save incompleto ou de outra versao: mantem o estado vazio para o Game
        // reconstruir as instalacoes em newCareer.
        system.facilities_.clear();
    }
    system.rng_.state = mixSeed(system.seed_, 0x46414331u);
    return system;
}

} // namespace fcm
