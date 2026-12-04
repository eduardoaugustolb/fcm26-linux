#include "sponsorship.hpp"

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

const std::vector<std::string>& sponsorPrefixes() {
    static const std::vector<std::string> prefixes{
        "Nordic", "Vertex", "Harbor", "Aurora", "Cobalt", "Sierra", "Summit",
        "Mariner", "Compass", "Lumen", "Terra", "Falcon", "Atlas", "Meridian",
        "Beacon", "Pioneer"};
    return prefixes;
}

struct Suffix {
    const char* name;
    const char* sector;
};

const std::vector<Suffix>& sponsorSuffixes() {
    static const std::vector<Suffix> suffixes{
        {"Sportswear", "Vestuario Esportivo"},
        {"Beverages", "Alimentos e Bebidas"},
        {"Automotive", "Automotivo"},
        {"Telecom", "Telecomunicacoes"},
        {"Travel", "Viagens"},
        {"Financial", "Servicos Financeiros"},
        {"Energy", "Energia"},
        {"Media", "Midia"},
        {"Hardware", "Hardware"},
        {"Logistics", "Logistica"},
        {"Insurance", "Seguros"},
        {"Fitness", "Fitness"},
        {"Coffee", "Cafe"},
        {"Foods", "Alimentos"}};
    return suffixes;
}

long clampPositive(long value) { return value > 0 ? value : 0; }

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

} // namespace

uint32_t SponsorshipSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int SponsorshipSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

const Sponsor* SponsorshipSystem::findSponsor(uint16_t sponsorId) const {
    for (const Sponsor& sponsor : sponsors_) {
        if (sponsor.id == sponsorId) return &sponsor;
    }
    return nullptr;
}

Sponsor* SponsorshipSystem::findSponsor(uint16_t sponsorId) {
    for (Sponsor& sponsor : sponsors_) {
        if (sponsor.id == sponsorId) return &sponsor;
    }
    return nullptr;
}

const Offer* SponsorshipSystem::findOffer(uint16_t sponsorId) const {
    for (const Offer& offer : offers_) {
        if (offer.sponsorId == sponsorId) return &offer;
    }
    return nullptr;
}

Offer* SponsorshipSystem::findOffer(uint16_t sponsorId) {
    for (Offer& offer : offers_) {
        if (offer.sponsorId == sponsorId) return &offer;
    }
    return nullptr;
}

void SponsorshipSystem::initialize(const std::vector<std::string>& clubNames,
                                   uint32_t seed) {
    sponsors_.clear();
    offers_.clear();
    totalEarned_ = 0;
    seed_ = seed ? seed : 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed_) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    const std::size_t clubCount = clubNames.size();
    const int sponsorCount = std::clamp(8 + static_cast<int>(clubCount) * 2, 8, 32);

    const std::vector<std::string>& prefixes = sponsorPrefixes();
    const std::vector<Suffix>& suffixes = sponsorSuffixes();

    for (int i = 0; i < sponsorCount; ++i) {
        Sponsor sponsor;
        sponsor.id = static_cast<uint16_t>(i + 1);

        const std::size_t combo = static_cast<std::size_t>(i);
        const std::string& prefix = prefixes[combo % prefixes.size()];
        const Suffix& suffix = suffixes[(combo / prefixes.size()) % suffixes.size()];
        sponsor.name = prefix + " " + suffix.name;
        sponsor.sector = suffix.sector;

        sponsor.minimumRank = rng_.range(4, 20);
        long value = 8000L + static_cast<long>(sponsor.minimumRank) * 2200L +
                     static_cast<long>(rng_.range(0, 12000));
        sponsor.baseValue = (value / 500L) * 500L;
        sponsor.active = true;
        sponsors_.push_back(std::move(sponsor));
    }
}

std::vector<Offer> SponsorshipSystem::availableOffers(int leaguePosition,
                                                       long wageBill) const {
    std::vector<Offer> result;
    if (sponsors_.empty()) return result;

    const int position = std::clamp(leaguePosition, 1, 99);
    const long wages = clampPositive(wageBill);
    const long wageBoost = std::clamp(wages / 5000L, 0L, 150000L);

    for (const Sponsor& sponsor : sponsors_) {
        if (!sponsor.active) continue;
        if (position > sponsor.minimumRank) continue;
        const Offer* current = findOffer(sponsor.id);
        if (current && current->active) continue;

        // Desvio fixo por patrocinador: a posicao mantem a monotonicidade.
        Rng jitterRng;
        jitterRng.state = 0x2545f4914f6cdd1dULL ^
                          (static_cast<uint64_t>(seed_) * 0x100000001b3ULL) ^
                          (static_cast<uint64_t>(sponsor.id) * 0x9e3779b97f4a7c15ULL);
        if (jitterRng.state == 0) jitterRng.state = 1;
        const int jitter = 90 + jitterRng.range(0, 20);

        const int positionFactor = std::clamp(220 - position * 12, 60, 210);
        long weeklyValue = sponsor.baseValue * positionFactor * jitter / 10000L + wageBoost;
        weeklyValue = (weeklyValue / 100L) * 100L;

        Offer offer;
        offer.sponsorId = sponsor.id;
        offer.sponsorName = sponsor.name;
        offer.weeklyValue = weeklyValue;
        offer.bonusPerGoal = std::max(100L, weeklyValue / 60L + sponsor.baseValue / 200L);
        offer.bonusPerWin = std::max(250L, weeklyValue / 6L);
        offer.weeksRemaining = 12 + static_cast<int>(sponsor.id % 15U);
        offer.active = true;
        offer.terms = "Receita semanal de " + std::to_string(offer.weeklyValue) +
                      "; bonus de " + std::to_string(offer.bonusPerGoal) + " por gol e " +
                      std::to_string(offer.bonusPerWin) + " por vitoria; exige posicao " +
                      std::to_string(sponsor.minimumRank) + " ou melhor na liga.";
        result.push_back(std::move(offer));
    }

    std::sort(result.begin(), result.end(), [](const Offer& left, const Offer& right) {
        if (left.weeklyValue != right.weeklyValue) return left.weeklyValue > right.weeklyValue;
        return left.sponsorId < right.sponsorId;
    });
    return result;
}

bool SponsorshipSystem::acceptOffer(const Offer& offer) {
    Sponsor* sponsor = findSponsor(offer.sponsorId);
    if (!sponsor || !sponsor->active) return false;
    if (offer.weeklyValue <= 0 || offer.bonusPerGoal < 0 || offer.bonusPerWin < 0) return false;
    if (offer.weeksRemaining <= 0) return false;

    Offer* existing = findOffer(offer.sponsorId);
    if (existing && existing->active) return false;

    Offer accepted = offer;
    accepted.sponsorName = sponsor->name;
    accepted.active = true;
    accepted.weeksRemaining = offer.weeksRemaining;

    if (existing) {
        *existing = accepted;
    } else {
        offers_.push_back(std::move(accepted));
    }
    sponsor->active = false;
    return true;
}

bool SponsorshipSystem::rejectOffer(uint16_t sponsorId) {
    Sponsor* sponsor = findSponsor(sponsorId);
    if (!sponsor || !sponsor->active) return false;
    sponsor->active = false;
    Offer* existing = findOffer(sponsorId);
    if (existing) existing->active = false;
    return true;
}

long SponsorshipSystem::onMatchResult(int goalsFor, bool win) {
    const long goals = goalsFor > 0 ? goalsFor : 0;
    long gained = 0;
    for (const Offer& offer : offers_) {
        if (!offer.active) continue;
        gained += goals * offer.bonusPerGoal;
        if (win) gained += offer.bonusPerWin;
    }
    totalEarned_ += gained;
    return gained;
}

long SponsorshipSystem::advanceWeek() {
    long collected = 0;
    for (Offer& offer : offers_) {
        if (!offer.active) continue;
        collected += offer.weeklyValue;
        --offer.weeksRemaining;
        if (offer.weeksRemaining <= 0) {
            offer.active = false;
            Sponsor* sponsor = findSponsor(offer.sponsorId);
            if (sponsor) sponsor->active = true;
        }
    }
    totalEarned_ += collected;
    return collected;
}

long SponsorshipSystem::weeklyIncome() const {
    long total = 0;
    for (const Offer& offer : offers_) {
        if (offer.active) total += offer.weeklyValue;
    }
    return total;
}

long SponsorshipSystem::totalEarned() const { return totalEarned_; }

std::vector<Offer> SponsorshipSystem::activeSponsors() const {
    std::vector<Offer> result;
    for (const Offer& offer : offers_) {
        if (offer.active) result.push_back(offer);
    }
    std::sort(result.begin(), result.end(), [](const Offer& left, const Offer& right) {
        if (left.weeklyValue != right.weeklyValue) return left.weeklyValue > right.weeklyValue;
        return left.sponsorId < right.sponsorId;
    });
    return result;
}

std::vector<std::string> SponsorshipSystem::summary() const {
    std::vector<std::string> result;
    int available = 0;
    for (const Sponsor& sponsor : sponsors_) {
        if (sponsor.active) ++available;
    }
    result.push_back("Patrocinadores no catalogo: " + std::to_string(sponsors_.size()));
    result.push_back("Ofertas disponiveis: " + std::to_string(available));
    result.push_back("Patrocinadores ativos: " + std::to_string(activeSponsors().size()));
    result.push_back("Receita semanal de patrocinio: " + std::to_string(weeklyIncome()));
    result.push_back("Total ja recebido de patrocinio: " + std::to_string(totalEarned_));
    for (const Offer& offer : activeSponsors()) {
        result.push_back(offer.sponsorName + " - " + std::to_string(offer.weeklyValue) +
                         " por semana, bonus de " + std::to_string(offer.bonusPerGoal) +
                         " por gol e " + std::to_string(offer.bonusPerWin) + " por vitoria (" +
                         std::to_string(offer.weeksRemaining) + " semanas restantes)");
    }
    return result;
}

std::string SponsorshipSystem::serialize() const {
    std::ostringstream stream;
    stream << "SPONSORSHIP1\n";
    stream << "R\t" << seed_ << '\t' << rng_.state << '\n';
    stream << "E\t" << totalEarned_ << '\n';
    stream << "P\t" << sponsors_.size() << '\n';
    for (const Sponsor& sponsor : sponsors_) {
        stream << "S\t" << sponsor.id << '\t' << escapeField(sponsor.name) << '\t'
               << escapeField(sponsor.sector) << '\t' << sponsor.baseValue << '\t'
               << sponsor.minimumRank << '\t' << (sponsor.active ? 1 : 0) << '\n';
    }
    stream << "O\t" << offers_.size() << '\n';
    for (const Offer& offer : offers_) {
        stream << "F\t" << offer.sponsorId << '\t' << escapeField(offer.sponsorName) << '\t'
               << offer.weeklyValue << '\t' << offer.bonusPerGoal << '\t'
               << offer.bonusPerWin << '\t' << offer.weeksRemaining << '\t'
               << (offer.active ? 1 : 0) << '\t' << escapeField(offer.terms) << '\n';
    }
    return stream.str();
}

SponsorshipSystem SponsorshipSystem::deserialize(const std::string& serialized) {
    SponsorshipSystem system;
    std::istringstream stream(serialized);
    std::string line;
    if (!std::getline(stream, line) || line != "SPONSORSHIP1") return system;

    bool sawHeader = false;
    while (std::getline(stream, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        const char type = fields[0][0];

        if (type == 'R') {
            if (fields.size() != 3) return {};
            uint32_t seed = 0;
            uint64_t state = 0;
            if (!parseUnsigned32(fields[1], seed) || !parseUnsigned64(fields[2], state)) return {};
            system.seed_ = seed;
            system.rng_.state = state == 0 ? 1 : state;
            sawHeader = true;
        } else if (type == 'E') {
            if (fields.size() != 2) return {};
            long earned = 0;
            if (!parseLong(fields[1], earned)) return {};
            system.totalEarned_ = earned;
        } else if (type == 'P') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0 || count > 1000) return {};
            system.sponsors_.clear();
            system.sponsors_.reserve(static_cast<std::size_t>(count));
        } else if (type == 'S') {
            if (fields.size() != 7) return {};
            Sponsor sponsor;
            int minimumRank = 0;
            bool active = false;
            if (!parseUnsigned16(fields[1], sponsor.id) ||
                !unescapeField(fields[2], sponsor.name) ||
                !unescapeField(fields[3], sponsor.sector) ||
                !parseLong(fields[4], sponsor.baseValue) ||
                !parseInt(fields[5], minimumRank) || !parseBool(fields[6], active)) {
                return {};
            }
            sponsor.minimumRank = minimumRank;
            sponsor.active = active;
            system.sponsors_.push_back(std::move(sponsor));
        } else if (type == 'O') {
            if (fields.size() != 2) return {};
            int count = 0;
            if (!parseInt(fields[1], count) || count < 0 || count > 1000) return {};
            system.offers_.clear();
            system.offers_.reserve(static_cast<std::size_t>(count));
        } else if (type == 'F') {
            if (fields.size() != 9) return {};
            Offer offer;
            bool active = false;
            if (!parseUnsigned16(fields[1], offer.sponsorId) ||
                !unescapeField(fields[2], offer.sponsorName) ||
                !parseLong(fields[3], offer.weeklyValue) ||
                !parseLong(fields[4], offer.bonusPerGoal) ||
                !parseLong(fields[5], offer.bonusPerWin) ||
                !parseInt(fields[6], offer.weeksRemaining) ||
                !parseBool(fields[7], active) || !unescapeField(fields[8], offer.terms)) {
                return {};
            }
            offer.active = active;
            system.offers_.push_back(std::move(offer));
        } else {
            return {};
        }
    }
    if (!sawHeader) return {};
    return system;
}

} // namespace fcm
