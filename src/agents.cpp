#include "agents.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <utility>

namespace fcm {

namespace {

constexpr const char* kHeader = "FCM26_AGENTS_V1";

const char* const kFirstNames[] = {
    "Alexandre", "Bruno", "Carlos", "Daniel", "Eduardo", "Felipe", "Gustavo", "Henrique",
    "Igor", "Joao", "Leonardo", "Marcos", "Nuno", "Otavio", "Paulo", "Rafael",
    "Sergio", "Tiago", "Vitor", "Wagner"
};

const char* const kLastNames[] = {
    "Almeida", "Barbosa", "Cardoso", "Dias", "Esteves", "Ferreira", "Gomes", "Henriques",
    "Iniguez", "Jimenez", "Klein", "Lopes", "Macedo", "Nunes", "Oliveira", "Pereira",
    "Quintela", "Ribeiro", "Santos", "Teixeira"
};

const char* const kCountries[] = {
    "Brasil", "Portugal", "Espanha", "Inglaterra", "Alemanha", "Franca", "Italia",
    "Holanda", "Argentina", "Uruguai", "Colombia", "Chile", "Estados Unidos", "Canada"
};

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
        case ',': escaped += "\\c"; break;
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
        case 'c': unescaped += ','; break;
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
            current += line[i];
            continue;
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
    unsigned long long parsed{};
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

std::vector<uint16_t> parseClubList(const std::string& text) {
    std::vector<uint16_t> clubs;
    if (text.empty()) return clubs;
    std::string current;
    for (const char ch : text) {
        if (ch == ',') {
            unsigned long parsed{};
            std::istringstream stream(current);
            stream >> parsed;
            if (!stream.fail() && parsed <= std::numeric_limits<uint16_t>::max()) {
                clubs.push_back(static_cast<uint16_t>(parsed));
            }
            current.clear();
            continue;
        }
        current += ch;
    }
    if (!current.empty()) {
        unsigned long parsed{};
        std::istringstream stream(current);
        stream >> parsed;
        if (!stream.fail() && parsed <= std::numeric_limits<uint16_t>::max()) {
            clubs.push_back(static_cast<uint16_t>(parsed));
        }
    }
    return clubs;
}

} // namespace

std::string agentSpecializationLabel(AgentSpecialization specialization) {
    switch (specialization) {
    case AgentSpecialization::Elite: return "Agente de elite";
    case AgentSpecialization::Mid: return "Agente medio";
    case AgentSpecialization::Standard: return "Agente padrao";
    case AgentSpecialization::Basic: return "Agente basico";
    case AgentSpecialization::Unknown: return "Sem agente";
    }
    return "Sem agente";
}

std::string negotiationResultLabel(NegotiationResult result) {
    switch (result) {
    case NegotiationResult::Accepted: return "Aceita";
    case NegotiationResult::Rejected: return "Recusada";
    case NegotiationResult::CounterOffer: return "Contra-proposta";
    }
    return "Recusada";
}

int treatmentRelationshipDelta(ClubTreatment treatment) {
    switch (treatment) {
    case ClubTreatment::RespectedContract: return 8;
    case ClubTreatment::ShowedInterest: return 5;
    case ClubTreatment::BrokePromise: return -12;
    case ClubTreatment::Neglected: return -8;
    }
    return 0;
}

uint32_t AgentSystem::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int AgentSystem::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

uint64_t AgentSystem::mix(uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

long AgentSystem::estimateValue(int rating, int age) {
    const int safeRating = std::clamp(rating, 1, 99);
    const int safeAge = age > 0 ? std::clamp(age, 16, 45) : 23;
    const int ageFactor = safeAge <= 21 ? 14 : (safeAge <= 27 ? 10 : (safeAge <= 32 ? 6 : 3));
    return static_cast<long>(safeRating) * safeRating * 1000L * ageFactor / 10L;
}

long AgentSystem::deriveValue(const PlayerAgentInput& player) {
    if (player.value > 0) return player.value;
    return estimateValue(player.rating, player.age);
}

AgentSpecialization AgentSystem::chooseSpecialization(const PlayerAgentInput& player,
                                                       uint32_t roll) const {
    const int rating = std::clamp(player.rating, 1, 99);
    const int bucket = static_cast<int>(roll % 100);
    if (rating >= 80) {
        return bucket < 85 ? AgentSpecialization::Elite : AgentSpecialization::Mid;
    }
    if (rating >= 70) {
        if (bucket < 40) return AgentSpecialization::Elite;
        if (bucket < 80) return AgentSpecialization::Mid;
        return AgentSpecialization::Standard;
    }
    if (rating >= 60) {
        if (bucket < 15) return AgentSpecialization::Elite;
        if (bucket < 45) return AgentSpecialization::Mid;
        if (bucket < 85) return AgentSpecialization::Standard;
        return AgentSpecialization::Basic;
    }
    if (rating >= 50) {
        if (bucket < 30) return AgentSpecialization::Mid;
        if (bucket < 80) return AgentSpecialization::Standard;
        return AgentSpecialization::Basic;
    }
    if (rating >= 40) {
        if (bucket < 30) return AgentSpecialization::Basic;
        return AgentSpecialization::Unknown;
    }
    return AgentSpecialization::Unknown;
}

PlayerAgent& AgentSystem::createAgent(AgentSpecialization specialization,
                                       const PlayerAgentInput& player) {
    PlayerAgent agent;
    agent.agentId = nextAgentId_++;
    const uint64_t hash = mix(seed_ ^ (static_cast<uint64_t>(player.id) * 0x9e3779b1ULL) ^
                               static_cast<uint64_t>(specialization));
    agent.name = std::string(kFirstNames[hash % (sizeof(kFirstNames) / sizeof(kFirstNames[0]))]) +
                 " " +
                 kLastNames[(hash >> 8) % (sizeof(kLastNames) / sizeof(kLastNames[0]))];
    agent.country = kCountries[(hash >> 16) % (sizeof(kCountries) / sizeof(kCountries[0]))];
    agent.specialization = specialization;
    switch (specialization) {
    case AgentSpecialization::Elite: agent.influence = rng_.range(16, 20); break;
    case AgentSpecialization::Mid: agent.influence = rng_.range(11, 15); break;
    case AgentSpecialization::Standard: agent.influence = rng_.range(7, 10); break;
    case AgentSpecialization::Basic: agent.influence = rng_.range(4, 6); break;
    case AgentSpecialization::Unknown: agent.influence = rng_.range(1, 2); break;
    }
    agent.influence = std::clamp(agent.influence, 1, 20);
    agent.relationshipWithClub = 0;
    agents_.push_back(std::move(agent));
    return agents_.back();
}

void AgentSystem::refreshAgentRelationship(PlayerAgent& agent) const {
    int total = 0;
    int count = 0;
    for (const AgentClient& client : clients_) {
        if (client.agentId != agent.agentId) continue;
        const auto it = relationships_.find(relationshipKey(agent.agentId, client.clubId));
        const int value = it == relationships_.end() ? 0 : it->second;
        total += value;
        ++count;
    }
    agent.relationshipWithClub = count == 0 ? 0 : std::clamp(total / count, -100, 100);
}

void AgentSystem::assignAgent(AgentClient& client, const PlayerAgentInput& player) {
    const uint64_t hash = mix(seed_ ^ (static_cast<uint64_t>(player.id) * 0x2545f491ULL) ^
                               (static_cast<uint64_t>(player.rating) << 17));
    const uint32_t roll = static_cast<uint32_t>(hash >> 32);
    AgentSpecialization specialization = chooseSpecialization(player, roll);

    // Agentes de elite/midio/etc sao compartilhados por varios jogadores,
    // por isso mantemos um pool pequeno por especializacao.
    if (specialization != AgentSpecialization::Unknown) {
        const PlayerAgent* best = nullptr;
        for (const PlayerAgent& agent : agents_) {
            if (agent.specialization != specialization) continue;
            if (!best || agent.clientsIds.size() < best->clientsIds.size()) best = &agent;
        }
        const std::size_t poolLimit = specialization == AgentSpecialization::Elite ? 6 : 12;
        if (best && best->clientsIds.size() < poolLimit) {
            client.agentId = best->agentId;
        } else {
            client.agentId = createAgent(specialization, player).agentId;
        }
    } else {
        // Jogadores sem agente compartilham o registro "sem representacao".
        const PlayerAgent* unknownAgent = nullptr;
        for (const PlayerAgent& agent : agents_) {
            if (agent.specialization == AgentSpecialization::Unknown) {
                unknownAgent = &agent;
                break;
            }
        }
        if (!unknownAgent) {
            PlayerAgent agent;
            agent.agentId = nextAgentId_++;
            agent.name = "Sem representacao";
            agent.country = "—";
            agent.influence = 1;
            agent.specialization = AgentSpecialization::Unknown;
            agents_.push_back(std::move(agent));
            unknownAgent = &agents_.back();
        }
        client.agentId = unknownAgent->agentId;
    }

    PlayerAgent* agent = findAgent(client.agentId);
    if (agent) agent->clientsIds.push_back(client.playerId);
}

void AgentSystem::assignFreeAgent(AgentClient& client, const PlayerAgentInput& player) {
    AgentSpecialization specialization = player.rating >= 72
                                             ? AgentSpecialization::Elite
                                             : (player.rating >= 58 ? AgentSpecialization::Mid
                                                                   : AgentSpecialization::Standard);
    const PlayerAgent* best = nullptr;
    for (const PlayerAgent& agent : agents_) {
        if (agent.specialization != specialization) continue;
        if (!best || agent.clientsIds.size() < best->clientsIds.size()) best = &agent;
    }
    if (best) {
        client.agentId = best->agentId;
    } else {
        client.agentId = createAgent(specialization, player).agentId;
    }
    PlayerAgent* agent = findAgent(client.agentId);
    if (agent) agent->clientsIds.push_back(client.playerId);

    // O agente do jogador livre procura clubes compativeis com pretensao e
    // orcamento do jogador.
    const long asking = std::max(0L, deriveValue(player) * 5 / 100);
    for (const MarketClub& club : clubs_) {
        if (club.id == client.clubId) continue;
        if (club.reputation + 10 < player.rating) continue;
        if (club.budget < asking) continue;
        client.targetClubs.push_back(club.id);
        if (client.targetClubs.size() >= 5) break;
    }
}

void AgentSystem::initialize(const std::vector<PlayerAgentInput>& players,
                              const std::vector<MarketClub>& clubs,
                              uint32_t seed) {
    agents_.clear();
    clients_.clear();
    clientIndex_.clear();
    clubs_.clear();
    relationships_.clear();
    pending_.clear();
    commissionsPaid_.clear();
    commissionsReceived_.clear();
    contractCommission_.clear();
    seed_ = seed;
    nextAgentId_ = 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) rng_.state = 1;
    rng_.next();

    for (const MarketClub& club : clubs) {
        bool duplicate = false;
        for (const MarketClub& existing : clubs_) {
            if (existing.id == club.id) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) clubs_.push_back(club);
    }

    for (const PlayerAgentInput& player : players) {
        if (player.id <= 0) continue;
        bool knownClub = false;
        for (const MarketClub& club : clubs_) {
            if (club.id == player.clubId) {
                knownClub = true;
                break;
            }
        }
        const bool freeAgent = player.freeAgent || player.clubId == 0 || !knownClub;

        AgentClient client;
        client.playerId = player.id;
        client.playerName = player.name;
        client.position = player.position;
        client.rating = player.rating;
        client.value = deriveValue(player);
        client.clubId = freeAgent ? 0 : player.clubId;
        client.freeAgent = freeAgent;
        client.happiness = freeAgent ? 60 : 70;
        client.agentConsulted = true;

        if (freeAgent) {
            assignFreeAgent(client, player);
        } else {
            assignAgent(client, player);
        }

        clients_.push_back(client);
        clientIndex_[client.playerId] = clients_.size() - 1;

        const PlayerAgent* agent = findAgent(client.agentId);
        if (agent) {
            const int base = agent->specialization == AgentSpecialization::Unknown
                                 ? rng_.range(-20, 5)
                                 : rng_.range(-10, 25);
            setRelationship(client.agentId, client.clubId, base);
        }
        syncClientRelationship(clients_.back());
    }

    for (PlayerAgent& agent : agents_) refreshAgentRelationship(agent);
}

void AgentSystem::initialize(const std::vector<MarketPlayer>& players,
                              const std::vector<MarketClub>& clubs,
                              uint32_t seed) {
    std::vector<PlayerAgentInput> inputs;
    inputs.reserve(players.size());
    for (const MarketPlayer& player : players) {
        PlayerAgentInput input;
        input.id = player.id;
        input.name = player.name;
        input.rating = player.rating;
        input.age = player.age;
        input.clubId = player.clubId;
        input.position = player.position;
        input.freeAgent = player.clubId == 0;
        input.value = player.value > 0 ? player.value : estimateValue(player.rating, player.age);
        inputs.push_back(input);
    }
    initialize(inputs, clubs, seed);
}

const PlayerAgent* AgentSystem::agentById(uint32_t agentId) const {
    return findAgent(agentId);
}

const PlayerAgent* AgentSystem::agentOf(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return nullptr;
    return findAgent(client->agentId);
}

const AgentClient* AgentSystem::clientOf(int playerId) const {
    return findClient(playerId);
}

AgentClient* AgentSystem::clientOf(int playerId) {
    return findClient(playerId);
}

std::vector<AgentClient> AgentSystem::clientsOfAgent(uint32_t agentId) const {
    std::vector<AgentClient> result;
    for (const AgentClient& client : clients_) {
        if (client.agentId == agentId) result.push_back(client);
    }
    return result;
}

std::vector<PlayerAgent> AgentSystem::keyAgents() const {
    std::vector<PlayerAgent> result;
    for (const PlayerAgent& agent : agents_) {
        if (agent.specialization == AgentSpecialization::Unknown) continue;
        if (agent.clientsIds.empty()) continue;
        result.push_back(agent);
    }
    std::sort(result.begin(), result.end(), [](const PlayerAgent& a, const PlayerAgent& b) {
        if (a.influence != b.influence) return a.influence > b.influence;
        return a.agentId < b.agentId;
    });
    if (result.size() > 8) result.resize(8);
    return result;
}

bool AgentSystem::hasAgent(int playerId) const {
    const PlayerAgent* agent = agentOf(playerId);
    return agent && agent->specialization != AgentSpecialization::Unknown;
}

std::string AgentSystem::representationLabel(int playerId) const {
    const PlayerAgent* agent = agentOf(playerId);
    if (!agent) return "Sem agente";
    return agentSpecializationLabel(agent->specialization);
}

double AgentSystem::commissionPercentOf(int playerId) const {
    const auto overrideIt = contractCommission_.find(playerId);
    if (overrideIt != contractCommission_.end() && overrideIt->second > 0.0) {
        return overrideIt->second;
    }
    const PlayerAgent* agent = agentOf(playerId);
    if (!agent || agent->specialization == AgentSpecialization::Unknown) return 0.0;
    double base = 0.0;
    switch (agent->specialization) {
    case AgentSpecialization::Elite: base = 10.0; break;
    case AgentSpecialization::Mid: base = 7.0; break;
    case AgentSpecialization::Standard: base = 5.0; break;
    case AgentSpecialization::Basic: base = 3.0; break;
    case AgentSpecialization::Unknown: base = 0.0; break;
    }
    base += static_cast<double>(agent->influence) * 0.25;
    return std::clamp(base, 0.0, 20.0);
}

bool AgentSystem::setContractCommission(int playerId, double percent) {
    if (!findClient(playerId)) return false;
    if (percent <= 0.0) {
        contractCommission_.erase(playerId);
        return true;
    }
    contractCommission_[playerId] = std::clamp(percent, 0.0, 30.0);
    return true;
}

long AgentSystem::commissionFor(int playerId, long transferValue) const {
    if (transferValue <= 0) return 0;
    const double percent = commissionPercentOf(playerId);
    if (percent <= 0.0) return 0;
    const double raw = static_cast<double>(transferValue) * percent / 100.0;
    return static_cast<long>(raw + 0.5);
}

long AgentSystem::representationFee(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return 0;
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent || agent->specialization == AgentSpecialization::Unknown) return 0;
    const double ratio = 0.005 + static_cast<double>(agent->influence) * 0.001;
    const long fee = static_cast<long>(static_cast<double>(client->value) * ratio);
    return std::max(500L, fee);
}

long AgentSystem::signingOnFee(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return 0;
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent) return 0;
    if (agent->specialization == AgentSpecialization::Unknown) {
        // Sem agente: contratar um agente novo custa uma fortuna.
        return 50000L + static_cast<long>(client->rating) * 1000L;
    }
    long base = 0;
    switch (agent->specialization) {
    case AgentSpecialization::Elite: base = 250000; break;
    case AgentSpecialization::Mid: base = 120000; break;
    case AgentSpecialization::Standard: base = 50000; break;
    case AgentSpecialization::Basic: base = 15000; break;
    case AgentSpecialization::Unknown: base = 0; break;
    }
    base += static_cast<long>(agent->influence) * 2500L;
    base += client->value / 100L;
    return base;
}

long AgentSystem::totalCostForTransfer(int playerId, long transferValue) const {
    return commissionFor(playerId, transferValue) + representationFee(playerId) +
           signingOnFee(playerId);
}

long AgentSystem::askingPriceFor(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return 0;
    const PlayerAgent* agent = findAgent(client->agentId);
    long asking = client->value;
    if (agent && agent->specialization != AgentSpecialization::Unknown) {
        const double multiplier = 1.0 + static_cast<double>(agent->influence) * 0.02;
        asking = static_cast<long>(static_cast<double>(asking) * multiplier);
        const auto it = relationships_.find(relationshipKey(agent->agentId, client->clubId));
        const int relation = it == relationships_.end() ? 0 : it->second;
        // Boa relacao reduz o pedido; relacao ruim aumenta.
        const double adjust = 1.0 - static_cast<double>(relation) / 500.0;
        asking = static_cast<long>(static_cast<double>(asking) * std::clamp(adjust, 0.8, 1.2));
    }
    return std::max(0L, asking);
}

TransferNegotiation AgentSystem::initiateTransfer(int playerId, uint16_t fromClub,
                                                   uint16_t toClub) {
    TransferNegotiation negotiation;
    const AgentClient* client = findClient(playerId);
    if (!client) {
        negotiation.message = "Jogador desconhecido";
        return negotiation;
    }
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent) {
        negotiation.message = "Jogador sem agente";
        return negotiation;
    }

    negotiation.valid = true;
    negotiation.playerId = playerId;
    negotiation.agentId = agent->agentId;
    negotiation.agentName = agent->name;
    negotiation.fromClub = fromClub;
    negotiation.toClub = toClub;
    negotiation.playerValue = client->value;
    negotiation.askingPrice = askingPriceFor(playerId);
    negotiation.commissionPercent = commissionPercentOf(playerId);
    negotiation.commission = commissionFor(playerId, negotiation.askingPrice);
    negotiation.representationFee = representationFee(playerId);
    negotiation.signingOnFee = signingOnFee(playerId);

    PendingNegotiation pending;
    pending.fromClub = fromClub;
    pending.toClub = toClub;
    pending.askingPrice = negotiation.askingPrice;
    pending_[playerId] = pending;

    if (agent->specialization == AgentSpecialization::Unknown) {
        negotiation.message = "Jogador sem agente: o preco e o valor de mercado";
    } else {
        negotiation.message = agent->name + " (" + agentSpecializationLabel(agent->specialization) +
                              ") pede " + std::to_string(negotiation.askingPrice);
    }
    return negotiation;
}

OfferResponse AgentSystem::negotiateOffer(int playerId, long offerValue) {
    const AgentClient* client = findClient(playerId);
    const uint16_t offeringClub = client ? client->clubId : userClubId_;
    return negotiateOffer(playerId, offerValue, offeringClub);
}

OfferResponse AgentSystem::negotiateOffer(int playerId, long offerValue,
                                           uint16_t offeringClub) {
    OfferResponse response;
    AgentClient* client = findClient(playerId);
    if (!client) {
        response.message = "Jogador desconhecido";
        return response;
    }
    PlayerAgent* agent = findAgent(client->agentId);
    if (!agent) {
        response.message = "Jogador sem agente";
        return response;
    }

    const auto pendingIt = pending_.find(playerId);
    const long asking = pendingIt != pending_.end() ? pendingIt->second.askingPrice
                                                    : askingPriceFor(playerId);
    response.requiredValue = asking;

    if (agent->specialization == AgentSpecialization::Unknown) {
        // Sem agente: o clube negocia direto pelo valor de mercado.
        if (offerValue >= asking) {
            response.result = NegotiationResult::Accepted;
            response.message = "Aceito sem intervencao de agente";
        } else {
            response.result = NegotiationResult::Rejected;
            response.message = "Valor abaixo do valor de mercado";
        }
        return response;
    }

    const auto relationIt = relationships_.find(relationshipKey(agent->agentId, client->clubId));
    const int relation = relationIt == relationships_.end() ? 0 : relationIt->second;

    double tolerance = 0.03 + static_cast<double>(agent->influence) * 0.004;
    tolerance += static_cast<double>(relation + 100) / 100.0 * 0.03;
    if (!client->agentConsulted) tolerance -= 0.02;
    tolerance = std::clamp(tolerance, 0.0, 0.15);

    const long acceptAt = static_cast<long>(static_cast<double>(asking) * (1.0 - tolerance));
    const long counterAt = static_cast<long>(static_cast<double>(asking) * 0.55);

    if (offerValue >= std::max(0L, acceptAt)) {
        response.result = NegotiationResult::Accepted;
        response.message = agent->name + " aceita a proposta";
        setRelationship(agent->agentId, offeringClub,
                        std::clamp(relation + 5, -100, 100));
        response.relationshipChange = 5;
        client->happiness = std::min(100, client->happiness + 5);
        syncClientRelationship(*client);
    } else if (offerValue >= counterAt) {
        response.result = NegotiationResult::CounterOffer;
        response.counterValue = asking;
        response.message = agent->name + " responde com contraproposta de " +
                           std::to_string(asking);
        setRelationship(agent->agentId, offeringClub,
                        std::clamp(relation + 1, -100, 100));
        response.relationshipChange = 1;
    } else {
        response.result = NegotiationResult::Rejected;
        response.message = agent->name + " recusa a proposta por ser baixa demais";
        setRelationship(agent->agentId, offeringClub,
                        std::clamp(relation - 8, -100, 100));
        response.relationshipChange = -8;
        client->happiness = std::max(0, client->happiness - 5);
        syncClientRelationship(*client);
    }

    if (agent) refreshAgentRelationship(*agent);
    return response;
}

int AgentSystem::relationshipWithClub(int playerId, uint16_t clubId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return 0;
    const auto it = relationships_.find(relationshipKey(client->agentId, clubId));
    return it == relationships_.end() ? 0 : it->second;
}

int AgentSystem::recordTreatment(int playerId, uint16_t clubId, ClubTreatment treatment) {
    AgentClient* client = findClient(playerId);
    if (!client) return 0;
    PlayerAgent* agent = findAgent(client->agentId);
    if (!agent) return 0;

    const auto it = relationships_.find(relationshipKey(agent->agentId, clubId));
    const int current = it == relationships_.end() ? 0 : it->second;
    const int delta = treatmentRelationshipDelta(treatment);
    const int updated = std::clamp(current + delta, -100, 100);
    setRelationship(agent->agentId, clubId, updated);

    switch (treatment) {
    case ClubTreatment::RespectedContract:
    case ClubTreatment::ShowedInterest:
        client->happiness = std::min(100, client->happiness + 4);
        break;
    case ClubTreatment::BrokePromise:
    case ClubTreatment::Neglected:
        client->happiness = std::max(0, client->happiness - 6);
        // O clube deixou o agente de fora, o jogador fica insatisfeito.
        client->agentConsulted = false;
        break;
    }
    syncClientRelationship(*client);
    refreshAgentRelationship(*agent);
    return updated;
}

int AgentSystem::playerHappiness(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return 0;
    int happiness = client->happiness;
    if (!client->agentConsulted) happiness -= 30;
    if (client->recommendsNoRenewal) happiness -= 10;
    const auto it = relationships_.find(relationshipKey(client->agentId, client->clubId));
    const int relation = it == relationships_.end() ? 0 : it->second;
    if (relation < -30) happiness -= 10;
    else if (relation > 40) happiness += 5;
    return std::clamp(happiness, 0, 100);
}

bool AgentSystem::isPlayerHappy(int playerId) const {
    return playerHappiness(playerId) >= 50;
}

bool AgentSystem::consultAgent(int playerId) {
    AgentClient* client = findClient(playerId);
    if (!client) return false;
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent || agent->specialization == AgentSpecialization::Unknown) return false;
    client->agentConsulted = true;
    client->happiness = std::min(100, client->happiness + 10);
    return true;
}

bool AgentSystem::setAgentConsulted(int playerId, bool consulted) {
    AgentClient* client = findClient(playerId);
    if (!client) return false;
    client->agentConsulted = consulted;
    if (!consulted) client->happiness = std::max(0, client->happiness - 15);
    return true;
}

bool AgentSystem::agentRecommendsNoRenewal(int playerId) const {
    const AgentClient* client = findClient(playerId);
    return client && client->recommendsNoRenewal;
}

bool AgentSystem::recommendNonRenewal(int playerId) {
    AgentClient* client = findClient(playerId);
    if (!client) return false;
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent || agent->specialization == AgentSpecialization::Unknown) return false;
    client->recommendsNoRenewal = true;
    client->happiness = std::max(0, client->happiness - 10);
    return true;
}

bool AgentSystem::renewalRecommended(int playerId) const {
    const AgentClient* client = findClient(playerId);
    if (!client) return false;
    if (client->recommendsNoRenewal) return false;
    const auto it = relationships_.find(relationshipKey(client->agentId, client->clubId));
    const int relation = it == relationships_.end() ? 0 : it->second;
    if (relation < -20) return false;
    return playerHappiness(playerId) >= 50;
}

std::vector<FreeAgentCandidate> AgentSystem::freeAgentCandidates() const {
    return freeAgentCandidates("", 0);
}

std::vector<FreeAgentCandidate> AgentSystem::freeAgentCandidates(const std::string& position,
                                                                  long maxPrice) const {
    std::vector<FreeAgentCandidate> result;
    for (const AgentClient& client : clients_) {
        if (!client.freeAgent) continue;
        if (!position.empty() && client.position != position) continue;
        const long asking = std::max(0L, client.value * 5 / 100);
        if (maxPrice > 0 && asking > maxPrice) continue;
        FreeAgentCandidate candidate;
        candidate.playerId = client.playerId;
        candidate.playerName = client.playerName;
        candidate.position = client.position;
        candidate.askingPrice = asking;
        candidate.agentId = client.agentId;
        const PlayerAgent* agent = findAgent(client.agentId);
        candidate.agentName = agent ? agent->name : std::string();
        candidate.targetClubs = client.targetClubs;
        result.push_back(candidate);
    }
    return result;
}

bool AgentSystem::seekClubForFreeAgent(int playerId, uint16_t clubId) {
    AgentClient* client = findClient(playerId);
    if (!client || !client->freeAgent) return false;
    const PlayerAgent* agent = findAgent(client->agentId);
    if (!agent) return false;
    const long asking = std::max(0L, client->value * 5 / 100);
    for (const MarketClub& club : clubs_) {
        if (club.id != clubId) continue;
        if (club.budget < asking) return false;
        if (std::find(client->targetClubs.begin(), client->targetClubs.end(), clubId) ==
            client->targetClubs.end()) {
            client->targetClubs.push_back(clubId);
        }
        return true;
    }
    return false;
}

bool AgentSystem::isFreeAgent(int playerId) const {
    const AgentClient* client = findClient(playerId);
    return client && client->freeAgent;
}

long AgentSystem::clubCommissionPaid(uint16_t clubId) const {
    const auto it = commissionsPaid_.find(clubId);
    return it == commissionsPaid_.end() ? 0 : it->second;
}

long AgentSystem::clubCommissionReceived(uint16_t clubId) const {
    const auto it = commissionsReceived_.find(clubId);
    return it == commissionsReceived_.end() ? 0 : it->second;
}

void AgentSystem::recordTransferCompleted(int playerId, uint16_t fromClub, uint16_t toClub,
                                           long fee) {
    const long commission = commissionFor(playerId, fee);
    if (commission <= 0) return;
    commissionsPaid_[toClub] += commission;
    commissionsReceived_[fromClub] += commission;
}

std::vector<std::string> AgentSystem::summary() const {
    std::vector<std::string> lines;
    int represented = 0;
    int unrepresented = 0;
    for (const AgentClient& client : clients_) {
        const PlayerAgent* agent = findAgent(client.agentId);
        if (agent && agent->specialization != AgentSpecialization::Unknown) {
            ++represented;
        } else {
            ++unrepresented;
        }
    }
    lines.push_back("Agentes: " + std::to_string(agents_.size()) + " registro(s), " +
                    std::to_string(represented) + " jogador(es) representado(s) e " +
                    std::to_string(unrepresented) + " sem agente");

    const long paid = clubCommissionPaid(userClubId_);
    const long received = clubCommissionReceived(userClubId_);
    lines.push_back("Comissao do clube: paga " + std::to_string(paid) + ", recebida " +
                    std::to_string(received));

    for (const PlayerAgent& agent : keyAgents()) {
        lines.push_back("Agente-chave: " + agent.name + " (" + agent.country + ", " +
                        agentSpecializationLabel(agent.specialization) + ", influencia " +
                        std::to_string(agent.influence) + ") com " +
                        std::to_string(agent.clientsIds.size()) + " cliente(s)");
    }

    int inTreatment = 0;
    for (const AgentClient& client : clients_) {
        if (client.freeAgent) continue;
        const auto it = relationships_.find(relationshipKey(client.agentId, client.clubId));
        const int relation = it == relationships_.end() ? 0 : it->second;
        const bool unhappy = playerHappiness(client.playerId) < 50;
        if (relation < 0 || unhappy || client.recommendsNoRenewal) {
            ++inTreatment;
            lines.push_back("Em tratamento: " + client.playerName + " (relacao " +
                            std::to_string(relation) + ", felicidade " +
                            std::to_string(playerHappiness(client.playerId)) + ")");
        }
    }
    lines.push_back("Jogadores em tratamento: " + std::to_string(inTreatment));

    const std::vector<FreeAgentCandidate> freeAgents = freeAgentCandidates();
    lines.push_back("Jogadores livres: " + std::to_string(freeAgents.size()));
    for (const FreeAgentCandidate& candidate : freeAgents) {
        lines.push_back("Livre: " + candidate.playerName + " (" + candidate.position +
                        ") pedido " + std::to_string(candidate.askingPrice) + ", agente " +
                        candidate.agentName);
    }
    return lines;
}

std::string AgentSystem::serialize() const {
    std::ostringstream output;
    output << kHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << userClubId_ << '|'
           << nextAgentId_ << '\n';
    for (const PlayerAgent& agent : agents_) {
        output << "AGENT|" << agent.agentId << '|' << escapeField(agent.name) << '|'
               << escapeField(agent.country) << '|' << agent.influence << '|'
               << static_cast<int>(agent.specialization) << '|'
               << agent.relationshipWithClub << '\n';
    }
    for (const AgentClient& client : clients_) {
        output << "CLIENT|" << client.playerId << '|' << escapeField(client.playerName) << '|'
               << escapeField(client.position) << '|' << client.rating << '|' << client.value
               << '|' << client.clubId << '|' << client.agentId << '|' << client.relationship
               << '|' << client.happiness << '|' << (client.agentConsulted ? 1 : 0) << '|'
               << (client.recommendsNoRenewal ? 1 : 0) << '|' << (client.freeAgent ? 1 : 0)
               << '|';
        for (std::size_t i = 0; i < client.targetClubs.size(); ++i) {
            if (i > 0) output << ',';
            output << client.targetClubs[i];
        }
        output << '\n';
    }
    for (const auto& entry : relationships_) {
        output << "REL|" << (entry.first >> 16) << '|' << (entry.first & 0xffffULL) << '|'
               << entry.second << '\n';
    }
    for (const auto& entry : commissionsPaid_) {
        output << "COMMISSION_PAID|" << entry.first << '|' << entry.second << '\n';
    }
    for (const auto& entry : commissionsReceived_) {
        output << "COMMISSION_RECEIVED|" << entry.first << '|' << entry.second << '\n';
    }
    for (const auto& entry : contractCommission_) {
        output << "CONTRACT_COMMISSION|" << entry.first << '|' << entry.second << '\n';
    }
    for (const auto& entry : pending_) {
        output << "PENDING|" << entry.first << '|' << entry.second.fromClub << '|'
               << entry.second.toClub << '|' << entry.second.askingPrice << '\n';
    }
    return output.str();
}

AgentSystem AgentSystem::deserialize(const std::string& serialized) {
    AgentSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line) || line != kHeader) return system;

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) continue;
        if (fields[0] == "META") {
            if (fields.size() != 5) return {};
            uint64_t state = 0;
            uint32_t seed = 0;
            uint16_t userClub = 0;
            uint32_t nextId = 0;
            if (!parseUint64(fields[1], state) || !parseUint32(fields[2], seed) ||
                !parseUint16(fields[3], userClub) || !parseUint32(fields[4], nextId)) {
                return {};
            }
            system.rng_.state = state == 0 ? 1 : state;
            system.seed_ = seed;
            system.userClubId_ = userClub;
            system.nextAgentId_ = nextId == 0 ? 1 : nextId;
            sawMeta = true;
        } else if (fields[0] == "AGENT") {
            if (fields.size() != 7) return {};
            PlayerAgent agent;
            int specialization = 0;
            if (!parseUint32(fields[1], agent.agentId) || !parseInt(fields[4], agent.influence) ||
                !parseInt(fields[5], specialization) ||
                !parseInt(fields[6], agent.relationshipWithClub)) {
                return {};
            }
            if (specialization < 0 || specialization > 4) return {};
            agent.name = unescapeField(fields[2]);
            agent.country = unescapeField(fields[3]);
            agent.influence = std::clamp(agent.influence, 1, 20);
            agent.specialization = static_cast<AgentSpecialization>(specialization);
            system.agents_.push_back(std::move(agent));
        } else if (fields[0] == "CLIENT") {
            if (fields.size() != 14) return {};
            AgentClient client;
            uint16_t clubId = 0;
            uint32_t agentId = 0;
            bool consulted = false;
            bool noRenewal = false;
            bool freeAgent = false;
            if (!parseInt(fields[1], client.playerId) || !parseInt(fields[4], client.rating) ||
                !parseLong(fields[5], client.value) || !parseUint16(fields[6], clubId) ||
                !parseUint32(fields[7], agentId) || !parseInt(fields[8], client.relationship) ||
                !parseInt(fields[9], client.happiness) || !parseBool(fields[10], consulted) ||
                !parseBool(fields[11], noRenewal) || !parseBool(fields[12], freeAgent)) {
                return {};
            }
            client.playerName = unescapeField(fields[2]);
            client.position = unescapeField(fields[3]);
            client.clubId = clubId;
            client.agentId = agentId;
            client.agentConsulted = consulted;
            client.recommendsNoRenewal = noRenewal;
            client.freeAgent = freeAgent;
            client.targetClubs = parseClubList(fields[13]);
            system.clients_.push_back(client);
            system.clientIndex_[client.playerId] = system.clients_.size() - 1;
        } else if (fields[0] == "REL") {
            if (fields.size() != 4) return {};
            uint32_t agentId = 0;
            uint16_t clubId = 0;
            int relation = 0;
            if (!parseUint32(fields[1], agentId) || !parseUint16(fields[2], clubId) ||
                !parseInt(fields[3], relation)) {
                return {};
            }
            system.relationships_[system.relationshipKey(agentId, clubId)] =
                std::clamp(relation, -100, 100);
        } else if (fields[0] == "COMMISSION_PAID") {
            if (fields.size() != 3) return {};
            uint16_t clubId = 0;
            long value = 0;
            if (!parseUint16(fields[1], clubId) || !parseLong(fields[2], value)) return {};
            system.commissionsPaid_[clubId] = value;
        } else if (fields[0] == "COMMISSION_RECEIVED") {
            if (fields.size() != 3) return {};
            uint16_t clubId = 0;
            long value = 0;
            if (!parseUint16(fields[1], clubId) || !parseLong(fields[2], value)) return {};
            system.commissionsReceived_[clubId] = value;
        } else if (fields[0] == "CONTRACT_COMMISSION") {
            if (fields.size() != 3) return {};
            int playerId = 0;
            double percent = 0.0;
            std::istringstream percentStream(fields[2]);
            percentStream >> percent;
            if (!parseInt(fields[1], playerId) || percentStream.fail()) return {};
            system.contractCommission_[playerId] = percent;
        } else if (fields[0] == "PENDING") {
            if (fields.size() != 5) return {};
            int playerId = 0;
            uint16_t fromClub = 0;
            uint16_t toClub = 0;
            long asking = 0;
            if (!parseInt(fields[1], playerId) || !parseUint16(fields[2], fromClub) ||
                !parseUint16(fields[3], toClub) || !parseLong(fields[4], asking)) {
                return {};
            }
            PendingNegotiation pending;
            pending.fromClub = fromClub;
            pending.toClub = toClub;
            pending.askingPrice = asking;
            system.pending_[playerId] = pending;
        } else {
            return {};
        }
    }
    if (!sawMeta) return {};

    // Reconstroi as listas de clientes de cada agente.
    for (PlayerAgent& agent : system.agents_) agent.clientsIds.clear();
    for (const AgentClient& client : system.clients_) {
        PlayerAgent* agent = system.findAgent(client.agentId);
        if (agent) agent->clientsIds.push_back(client.playerId);
    }
    return system;
}

AgentClient* AgentSystem::findClient(int playerId) {
    const auto it = clientIndex_.find(playerId);
    if (it == clientIndex_.end()) return nullptr;
    return &clients_[it->second];
}

const AgentClient* AgentSystem::findClient(int playerId) const {
    const auto it = clientIndex_.find(playerId);
    if (it == clientIndex_.end()) return nullptr;
    return &clients_[it->second];
}

PlayerAgent* AgentSystem::findAgent(uint32_t agentId) {
    for (PlayerAgent& agent : agents_) {
        if (agent.agentId == agentId) return &agent;
    }
    return nullptr;
}

const PlayerAgent* AgentSystem::findAgent(uint32_t agentId) const {
    for (const PlayerAgent& agent : agents_) {
        if (agent.agentId == agentId) return &agent;
    }
    return nullptr;
}

uint64_t AgentSystem::relationshipKey(uint32_t agentId, uint16_t clubId) const {
    return (static_cast<uint64_t>(agentId) << 16) | static_cast<uint64_t>(clubId);
}

void AgentSystem::setRelationship(uint32_t agentId, uint16_t clubId, int value) {
    relationships_[relationshipKey(agentId, clubId)] = std::clamp(value, -100, 100);
}

void AgentSystem::syncClientRelationship(AgentClient& client) {
    const auto it = relationships_.find(relationshipKey(client.agentId, client.clubId));
    client.relationship = it == relationships_.end() ? 0 : it->second;
}

} // namespace fcm
