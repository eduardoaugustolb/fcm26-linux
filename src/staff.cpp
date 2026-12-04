#include "staff.hpp"

#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "csd.hpp"

namespace fcm {

namespace {

// Cabeçalho do registro: [id_le16][len_le16][nome...].
constexpr size_t kHeaderBytes = 4;
// Bytes fixos entre o fim do nome e o início do ano de contrato.
constexpr size_t kFieldsAfterName = 32;
// Bytes fixos depois da string do ano de contrato, até o próximo registro.
constexpr size_t kFixedTailBytes = 39;
// Tamanho total = kHeaderBytes + nameLen + kFieldsAfterName + yearLen
//                 + kFixedTailBytes.
constexpr size_t kRecordFixedBytes =
    kHeaderBytes + kFieldsAfterName + kFixedTailBytes;

// Offsets a partir do fim do nome (name_end).
constexpr size_t kRoleOffset = 4;
constexpr size_t kClubOffset = 5;
constexpr size_t kSkillOffset = 21;
constexpr size_t kYearLengthOffset = 30;
constexpr size_t kYearOffset = 32;

constexpr size_t kMaxNameLength = 255; // decodeRecordName usa uint8_t
constexpr size_t kMaxYearLength = 4;
constexpr int kMaxSkill = 100;

uint16_t readLe16(const std::string& data, size_t offset) {
    return static_cast<uint16_t>(
        static_cast<unsigned char>(data[offset]) |
        (static_cast<unsigned char>(data[offset + 1]) << 8));
}

bool hasLetter(const std::string& text) {
    for (unsigned char c : text) {
        if (c >= 0x80) return true;
        if (std::isalpha(c)) return true;
    }
    return false;
}

// Ano de contrato: string ASCII de dígitos; qualquer conteúdo inesperado
// vira 0 (sem contrato conhecido), sem invalidar o registro.
int parseContractYear(const std::string& data, size_t offset, size_t length) {
    if (length == 0) return 0;
    int year = 0;
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = static_cast<unsigned char>(data[offset + i]);
        if (!std::isdigit(c)) return 0;
        year = year * 10 + static_cast<int>(c - '0');
    }
    return year;
}

// Tenta interpretar um registro no offset informado.
// recordSize recebe o tamanho do registro quando a leitura é válida.
bool parseRecord(const std::string& data, size_t offset, StaffMember& member,
                 size_t& recordSize) {
    if (offset + kHeaderBytes > data.size()) return false;

    size_t nameLength = readLe16(data, offset + 2);
    if (nameLength == 0 || nameLength > kMaxNameLength) return false;

    size_t nameStart = offset + kHeaderBytes;
    size_t nameEnd = nameStart + nameLength;
    if (nameEnd + kFieldsAfterName > data.size()) return false;

    // Dois bytes zero entre o resíduo do nome e o role: marcador do layout.
    if (data[nameEnd + 2] != 0 || data[nameEnd + 3] != 0) return false;

    size_t yearLength = readLe16(data, nameEnd + kYearLengthOffset);
    if (yearLength > kMaxYearLength) return false;

    size_t size = kRecordFixedBytes + nameLength + yearLength;
    if (offset + size > data.size()) return false;

    unsigned char skill = static_cast<unsigned char>(data[nameEnd + kSkillOffset]);
    if (skill > kMaxSkill) return false;

    std::string name = decodeRecordName(data, nameStart,
                                        static_cast<uint8_t>(nameLength));
    if (name.empty() || !hasLetter(name)) return false;

    member.name = std::move(name);
    member.skill = static_cast<int>(skill);
    member.role = static_cast<unsigned char>(data[nameEnd + kRoleOffset]);
    member.clubId = readLe16(data, nameEnd + kClubOffset);
    member.contractYear = parseContractYear(data, nameEnd + kYearOffset, yearLength);
    recordSize = size;
    return true;
}

// Procura o próximo registro válido a partir de `from`.
// Prefere o registro cujo id é o esperado (os ids são sequenciais no CSD);
// se não houver, aceita o primeiro registro estruturalmente válido.
size_t findNextRecord(const std::string& data, size_t from, uint16_t expectedId) {
    size_t firstValid = std::string::npos;
    for (size_t offset = from; offset + kHeaderBytes <= data.size(); ++offset) {
        StaffMember member;
        size_t size = 0;
        if (!parseRecord(data, offset, member, size)) continue;
        if (firstValid == std::string::npos) firstValid = offset;
        if (readLe16(data, offset) == expectedId) return offset;
    }
    return firstValid;
}

std::vector<StaffMember> parseStaffFile(const std::filesystem::path& file) {
    std::vector<StaffMember> members;
    std::ifstream in(file, std::ios::binary);
    if (!in) return members;

    std::string data((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());

    size_t offset = 0;
    uint16_t expectedId = 1;
    while (offset + kHeaderBytes < data.size()) {
        StaffMember member;
        size_t size = 0;
        if (parseRecord(data, offset, member, size)) {
            members.push_back(std::move(member));
            ++expectedId;
            offset += size;
            continue;
        }
        // Registro malformado: ressincroniza procurando o próximo válido.
        size_t next = findNextRecord(data, offset + 1, expectedId);
        if (next == std::string::npos) break;
        offset = next;
    }
    return members;
}

std::filesystem::path findDatasetFile(const std::filesystem::path& assetsDir,
                                      const std::string& dataset) {
    std::error_code ec;
    std::filesystem::path direct = assetsDir / dataset / "StaffBinary.csd";
    if (std::filesystem::is_regular_file(direct, ec)) return direct;

    if (!std::filesystem::is_directory(assetsDir, ec)) return {};
    for (std::filesystem::recursive_directory_iterator it(
             assetsDir, std::filesystem::directory_options::skip_permission_denied, ec),
         end;
         it != end; it.increment(ec)) {
        if (ec) break;
        std::error_code fileEc;
        if (!it->is_regular_file(fileEc) || fileEc) continue;
        if (it->path().filename() != "StaffBinary.csd") continue;
        if (it->path().parent_path().filename() == dataset) return it->path();
    }
    return {};
}

} // namespace

StaffRole classifyStaffRole(int rawRole) {
    switch (rawRole) {
        case 0: return StaffRole::HeadCoach;
        case 1: return StaffRole::Assistant;
        case 2: return StaffRole::Scout;
        default: return StaffRole::Other;
    }
}

StaffDirectory loadStaff(const std::filesystem::path& assetsDir) {
    StaffDirectory directory;

    // Chave de mesclagem: (clubId, name). DataSet2 sobrescreve DataSet1.
    struct Key {
        uint16_t clubId{};
        std::string name;
        bool operator==(const Key& other) const {
            return clubId == other.clubId && name == other.name;
        }
    };
    struct KeyHash {
        size_t operator()(const Key& key) const {
            size_t h = std::hash<uint16_t>{}(key.clubId) * 1099511628211ull;
            for (unsigned char c : key.name) {
                h ^= c;
                h *= 1099511628211ull;
            }
            return h;
        }
    };

    std::unordered_map<Key, size_t, KeyHash> index;
    const char* datasets[] = {"DataSet1", "DataSet2"};

    for (const char* dataset : datasets) {
        std::filesystem::path file = findDatasetFile(assetsDir, dataset);
        if (file.empty()) continue;

        for (StaffMember& member : parseStaffFile(file)) {
            Key key{member.clubId, member.name};
            auto it = index.find(key);
            if (it == index.end()) {
                index.emplace(std::move(key), directory.all.size());
                directory.all.push_back(std::move(member));
            } else {
                directory.all[it->second] = std::move(member);
            }
        }
    }

    for (const StaffMember& member : directory.all) {
        directory.byClub[member.clubId].push_back(member);
    }
    return directory;
}

const StaffMember* headCoach(const StaffDirectory& directory, uint16_t clubId) {
    auto it = directory.byClub.find(clubId);
    if (it == directory.byClub.end()) return nullptr;
    for (const StaffMember& member : it->second) {
        if (member.role == static_cast<int>(StaffRole::HeadCoach)) return &member;
    }
    return nullptr;
}

std::vector<StaffMember> freeAgentStaff(const StaffDirectory& directory) {
    std::vector<StaffMember> free;
    for (const StaffMember& member : directory.all) {
        if (member.clubId == kFreeAgentClubId) free.push_back(member);
    }
    return free;
}

} // namespace fcm
