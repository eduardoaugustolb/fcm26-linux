#include "data.hpp"

#include "csd.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <map>
#include <utility>

namespace fcm {

namespace {

using PlayerKey = std::pair<uint16_t, std::string>;

constexpr uint16_t kNoClubId = 0;
constexpr uint16_t kMaxClubId = 30000;
constexpr int kMaxSkill = 100;
constexpr int kMaxRating = 100;
constexpr size_t kMaxNameLength = 60;
constexpr size_t kMinNameLength = 2;
constexpr size_t kClubColorSearchWindow = 96;

bool readBinaryFile(const std::filesystem::path& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

uint16_t readLe16(const std::string& data, size_t offset) {
    return static_cast<uint16_t>(static_cast<unsigned char>(data[offset]) |
                                 (static_cast<unsigned char>(data[offset + 1]) << 8));
}

int16_t readLe16Signed(const std::string& data, size_t offset) {
    return static_cast<int16_t>(readLe16(data, offset));
}

unsigned char byteAt(const std::string& data, size_t offset) {
    return static_cast<unsigned char>(data[offset]);
}

// Sequências UTF-8 aceitas pelo dataset (mesma regra de csd.cpp).
bool isAcceptedLead(unsigned char b) {
    return b >= 0xC2 && b <= 0xC5;
}

// Valida e devolve o texto de um nome stored em [start, start+len).
// Rejeita lixo binário e sequências UTF-8 fora do alfabeto suportado.
bool decodeStrictName(const std::string& data, size_t start, size_t len, std::string& out) {
    if (len < kMinNameLength || len > kMaxNameLength) return false;
    if (start + len > data.size()) return false;
    out.clear();
    size_t i = start;
    const size_t end = start + len;
    while (i < end) {
        const unsigned char c = byteAt(data, i);
        if (c < 0x80) {
            if (c < 0x20 || c == 0x7F) return false;
            if (!isNameByte(c)) return false;
            out += static_cast<char>(c);
            ++i;
            continue;
        }
        if (!isAcceptedLead(c)) return false;
        const size_t seqLen = c < 0xE0 ? 2 : (c < 0xF0 ? 3 : 4);
        if (i + seqLen > end) return false;
        for (size_t k = 1; k < seqLen; ++k) {
            if ((byteAt(data, i + k) & 0xC0) != 0x80) return false;
        }
        out.append(data, i, seqLen);
        i += seqLen;
    }
    return !out.empty();
}

// Nome de pessoa no formato "X.Sobrenome" (mesma heurística dos dados).
bool isPersonName(const std::string& name) {
    if (name.size() < 3) return false;
    const unsigned char first = byteAt(name, 0);
    const bool alpha = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') ||
                       first >= 0xC0;
    return alpha && name[1] == '.';
}

bool isHexDigit(unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

// Procura três cores "RRGGBB" logo após o nome do estádio. Devolve também o
// offset imediatamente apos a terceira cor, onde vem o id de pais/liga.
bool readKitColors(const std::string& data, size_t from, std::array<std::string, 3>& colors,
                   size_t& colorsEnd) {
    size_t found = 0;
    size_t end = from;
    for (size_t i = from; i + 8 <= data.size() && found < colors.size(); ++i) {
        if (byteAt(data, i) != 0x06 || byteAt(data, i + 1) != 0x00) continue;
        bool hex = true;
        for (size_t k = 0; k < 6; ++k) {
            if (!isHexDigit(byteAt(data, i + 2 + k))) {
                hex = false;
                break;
            }
        }
        if (!hex) continue;
        std::string color = data.substr(i + 2, 6);
        if (!looksLikeColor(color)) continue;
        colors[found++] = color;
        i += 7; // pula os 6 dígitos, o laço avança mais 1
        end = i + 1;
        if (i - from > kClubColorSearchWindow) break;
    }
    colorsEnd = end;
    return found == colors.size();
}

std::vector<DataClub> parseClubs(const std::string& data) {
    std::vector<DataClub> clubs;
    std::map<uint16_t, bool> seen;
    const size_t n = data.size();
    for (size_t o = 4; o + 2 <= n; ++o) {
        const uint16_t id = readLe16(data, o - 4);
        if (id == kNoClubId || id > kMaxClubId) continue;
        if (seen.find(id) != seen.end()) continue;
        const uint16_t len = readLe16(data, o - 2);
        std::string name;
        if (!decodeStrictName(data, o, len, name)) continue;
        if (name.size() < 3) continue;

        const size_t afterName = o + len;
        if (afterName + 6 > n) continue;
        const uint16_t nationId = readLe16(data, afterName);
        const uint16_t division = readLe16(data, afterName + 2);
        const uint16_t stadiumLen = readLe16(data, afterName + 4);
        std::string stadium;
        if (!decodeStrictName(data, afterName + 6, stadiumLen, stadium)) continue;
        if (stadium.size() < 3) continue;

        std::array<std::string, 3> colors;
        size_t colorsEnd = 0;
        if (!readKitColors(data, afterName + 6 + stadiumLen, colors, colorsEnd)) continue;

        DataClub club;
        club.id = id;
        club.name = std::move(name);
        club.stadium = std::move(stadium);
        club.kitColors = colors;
        club.nationId = nationId;
        club.division = division;
        seen[id] = true;
        clubs.push_back(std::move(club));
    }
    return clubs;
}

// Converte o serial Excel/.NET (dias desde 1899-12-30) em data civil.
void serialToDate(int serial, int& year, int& month, int& day) {
    long z = static_cast<long>(serial) - 25569; // dias desde 1970-01-01
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const long doe = z - era * 146097;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long y = yoe + era * 400;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    month = static_cast<int>(mp + (mp < 10 ? 3 : -9));
    y += (month <= 2 ? 1 : 0);
    year = static_cast<int>(y);
}

PlayerPosition decodePosition(unsigned char code) noexcept {
    switch (code) {
        case 0: return PlayerPosition::Goalkeeper;
        case 1: return PlayerPosition::CenterBack;
        case 2: return PlayerPosition::LeftBack;
        case 3: return PlayerPosition::RightBack;
        case 6: return PlayerPosition::CentralMid;
        case 7: return PlayerPosition::DefensiveMid;
        case 8: return PlayerPosition::OpenMid;
        case 9: return PlayerPosition::RightWinger;
        case 10: return PlayerPosition::OffensiveMid;
        case 11: return PlayerPosition::AttackingMid;
        case 12: return PlayerPosition::CenterForward;
        case 13: return PlayerPosition::Striker;
        default: return PlayerPosition::CentralMid;
    }
}

std::vector<DataPlayer> parsePlayers(const std::string& data) {
    std::vector<DataPlayer> players;
    const size_t n = data.size();
    for (size_t o = 2; o + 2 <= n; ++o) {
        const uint16_t len = readLe16(data, o - 2);
        std::string name;
        if (!decodeStrictName(data, o, len, name)) continue;
        if (!isPersonName(name)) continue;

        const size_t end = o + len;
        // Layout do registro (offsets a partir do fim do nome), validado
        // contra as tabelas de elenco do vault (969 jogadores rotulados):
        //   +6   clubId (u16 LE)      +16  ano de contrato (u16 LE)
        //   +18  posição (1 byte)    +70  número da camisa (1 byte)
        //   +121 overall (1 byte)
        if (end + 123 > n) continue;

        const uint16_t clubId = readLe16(data, end + 6);
        if (clubId > kMaxClubId) continue;

        const int16_t rawYear = readLe16Signed(data, end + 16);
        const int contractYear = rawYear > 0 ? static_cast<int>(rawYear) : 0;

        const unsigned char rawOverall = byteAt(data, end + 121);
        if (rawOverall == 0) continue;
        const int rating = rawOverall > kMaxRating ? kMaxRating : static_cast<int>(rawOverall);

        DataPlayer player;
        player.name = std::move(name);
        player.rating = rating;
        player.contractYear = contractYear;
        player.clubId = clubId;
        player.position = decodePosition(byteAt(data, end + 18));
        const unsigned char shirt = byteAt(data, end + 70);
        player.shirtNumber = shirt <= 99 ? shirt : 0;
        serialToDate(readLe16(data, end), player.birthYear, player.birthMonth, player.birthDay);
        players.push_back(std::move(player));
    }
    return players;
}

} // namespace

const char* playerPositionName(PlayerPosition position) noexcept {
    switch (position) {
        case PlayerPosition::Goalkeeper: return "Goleiro";
        case PlayerPosition::CenterBack: return "Zagueiro";
        case PlayerPosition::LeftBack: return "Lateral esquerdo";
        case PlayerPosition::RightBack: return "Lateral direito";
        case PlayerPosition::CentralMid: return "Meia central";
        case PlayerPosition::DefensiveMid: return "Meia defensivo";
        case PlayerPosition::OpenMid: return "Meia aberta";
        case PlayerPosition::RightWinger: return "Ponta direita";
        case PlayerPosition::OffensiveMid: return "Meia ofensivo";
        case PlayerPosition::AttackingMid: return "Meia atacante";
        case PlayerPosition::CenterForward: return "Atacante central";
        case PlayerPosition::Striker: return "Centroavante";
    }
    return "Meia central";
}

int coarsePosition(PlayerPosition position) noexcept {
    switch (position) {
        case PlayerPosition::Goalkeeper: return 0;
        case PlayerPosition::CenterBack:
        case PlayerPosition::LeftBack:
        case PlayerPosition::RightBack: return 1;
        case PlayerPosition::CenterForward:
        case PlayerPosition::Striker:
        case PlayerPosition::RightWinger: return 3;
        default: return 2;
    }
}

std::vector<DataClub> loadClubs(const std::filesystem::path& assetsDir) {
    std::string data;
    if (!readBinaryFile(assetsDir / "ClubsBinary.csd", data)) return {};
    return parseClubs(data);
}

std::vector<DataPlayer> loadPlayersFrom(const std::filesystem::path& assetsDir, DataSetChoice choice) {
    const char* folder = choice == DataSetChoice::First ? "DataSet1" : "DataSet2";
    std::string data;
    if (!readBinaryFile(assetsDir / folder / "PlayerBinary.csd", data)) return {};
    return parsePlayers(data);
}

std::vector<DataPlayer> loadPlayers(const std::filesystem::path& assetsDir, DataSetChoice choice) {
    std::vector<DataPlayer> players = loadPlayersFrom(assetsDir, choice);
    if (!players.empty()) return players;
    // Fallback: usa o outro dataset quando o escolhido não existe.
    const DataSetChoice other =
        choice == DataSetChoice::First ? DataSetChoice::Second : DataSetChoice::First;
    return loadPlayersFrom(assetsDir, other);
}

std::vector<DataPlayer> loadPlayersSecond(const std::filesystem::path& assetsDir) {
    return loadPlayersFrom(assetsDir, DataSetChoice::Second);
}

std::vector<DataStaff> loadStaffData(const std::filesystem::path& assetsDir) {
    const StaffDirectory directory = loadStaff(assetsDir);
    std::vector<DataStaff> out;
    out.reserve(directory.all.size());
    for (const StaffMember& member : directory.all) {
        DataStaff data;
        data.name = member.name;
        data.skill = member.skill;
        data.role = member.role;
        data.clubId = member.clubId;
        data.contractYear = member.contractYear;
        out.push_back(std::move(data));
    }
    return out;
}

DataSet loadDataSet(const std::filesystem::path& assetsDir) {
    DataSet dataSet;
    dataSet.clubs = loadClubs(assetsDir);
    dataSet.players = loadPlayers(assetsDir);
    dataSet.staff = loadStaffData(assetsDir);

    // Jogadores que também aparecem no staff não entram no elenco.
    std::map<PlayerKey, bool> staffKeys;
    for (const DataStaff& member : dataSet.staff) staffKeys[{member.clubId, member.name}] = true;

    std::vector<DataPlayer> players;
    players.reserve(dataSet.players.size());
    for (const DataPlayer& player : dataSet.players) {
        if (staffKeys.find({player.clubId, player.name}) != staffKeys.end()) continue;
        players.push_back(player);
    }
    dataSet.players = std::move(players);

    for (const DataPlayer& player : dataSet.players) {
        if (player.clubId == kFreeAgentClubId) dataSet.freeAgents.push_back(player);
    }

    std::map<uint16_t, DataClub*> byId;
    for (DataClub& club : dataSet.clubs) byId[club.id] = &club;
    for (const DataPlayer& player : dataSet.players) {
        auto it = byId.find(player.clubId);
        if (it != byId.end()) it->second->players.push_back(player);
    }
    for (const DataStaff& member : dataSet.staff) {
        auto it = byId.find(member.clubId);
        if (it != byId.end()) it->second->staff.push_back(member);
    }

    return dataSet;
}

std::string countryName(uint16_t nationId) {
    switch (nationId) {
        case 1: return "Argentina";
        case 3: return "Brasil";
        case 109: return "México";
        case 112: return "Estados Unidos";
        case 217: return "Rússia";
        case 219: return "Turquia";
        case 302: return "Bélgica";
        case 308: return "Inglaterra";
        case 311: return "França";
        case 313: return "Alemanha";
        case 320: return "Itália";
        case 326: return "Países Baixos";
        case 329: return "Portugal";
        case 332: return "Escócia";
        case 333: return "Sérvia";
        case 336: return "Espanha";
        case 342: return "Resto da Europa";
        case 900: return "Resto do Mundo";
        default: return nationId == 0 ? "Internacional" : "País " + std::to_string(nationId);
    }
}

std::string leagueName(uint16_t nationId, uint16_t division) {
    switch (nationId) {
        case 1:
            if (division == 1) return "Liga Profesional";
            if (division == 2) return "Primera Nacional";
            break;
        case 3:
            if (division == 1) return "Brasileirão Série A";
            if (division == 2) return "Brasileirão Série B";
            if (division == 3) return "Brasileirão Série C";
            break;
        case 109:
            if (division == 1) return "Liga MX";
            if (division == 2) return "Liga de Expansión";
            break;
        case 112:
            if (division == 1) return "MLS";
            if (division == 2) return "USL Championship";
            break;
        case 217:
            if (division == 1) return "Premier League Russa";
            if (division == 2) return "First League Russa";
            break;
        case 219:
            if (division == 1) return "Süper Lig";
            if (division == 2) return "1. Lig";
            if (division == 3) return "2. Lig";
            break;
        case 302:
            if (division == 1) return "Belgian Pro League";
            if (division == 2) return "Challenger Pro League";
            break;
        case 308:
            if (division == 1) return "Premier League";
            if (division == 2) return "Championship";
            if (division == 3) return "League One";
            if (division == 4) return "League Two";
            if (division == 5) return "National League";
            if (division == 6) return "National League North";
            if (division == 7) return "National League South";
            break;
        case 311:
            if (division == 1) return "Ligue 1";
            if (division == 2) return "Ligue 2";
            if (division == 3) return "National";
            if (division == 4) return "National 2";
            break;
        case 313:
            if (division == 1) return "Bundesliga";
            if (division == 2) return "2. Bundesliga";
            if (division == 3) return "3. Liga";
            if (division == 4) return "Regionalliga";
            break;
        case 320:
            if (division == 1) return "Serie A";
            if (division == 2) return "Serie B";
            if (division == 3) return "Serie C";
            break;
        case 326:
            if (division == 1) return "Eredivisie";
            if (division == 2) return "Eerste Divisie";
            if (division == 3) return "Tweede Divisie";
            break;
        case 329:
            if (division == 1) return "Primeira Liga";
            if (division == 2) return "Liga Portugal 2";
            if (division == 3) return "Liga 3";
            break;
        case 332:
            if (division == 1) return "Scottish Premiership";
            if (division == 2) return "Scottish Championship";
            if (division == 3) return "Scottish League One";
            if (division == 4) return "Scottish League Two";
            break;
        case 333:
            if (division == 1) return "Serbian SuperLiga";
            if (division == 2) return "Serbian First League";
            break;
        case 336:
            if (division == 1) return "La Liga";
            if (division == 2) return "Segunda División";
            if (division == 3) return "Primera Federación";
            break;
        default: break;
    }
    if (nationId == 0) return "Liga Nacional";
    const std::string country = countryName(nationId);
    return division > 0 ? country + " - Divisão " + std::to_string(division) : country;
}

} // namespace fcm
