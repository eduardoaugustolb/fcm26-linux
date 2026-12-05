#include "playerattrs.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace fcm {
namespace {

constexpr const char* kSerializationHeader = "FCM26_PLAYER_ATTRIBUTES_V1";
constexpr int kReferenceYear = 2026;
constexpr int kReferenceMonth = 7;
constexpr int kReferenceDay = 1;
constexpr int kMinimumAge = 16;
constexpr int kMaximumAge = 45;

struct JsonValue {
    enum class Type { Null, Boolean, Number, String, Array, Object };

    Type type{Type::Null};
    bool boolean{false};
    double number{0.0};
    std::string string;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;

    const JsonValue* member(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        for (const auto& item : object) {
            if (item.first == key) return &item.second;
        }
        return nullptr;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view text) : text_(text) {}

    bool parse(JsonValue& value) {
        skipWhitespace();
        if (!parseValue(value)) return false;
        skipWhitespace();
        return position_ == text_.size();
    }

private:
    std::string_view text_;
    std::size_t position_{0};

    void skipWhitespace() {
        while (position_ < text_.size()) {
            const char character = text_[position_];
            if (character != ' ' && character != '\t' && character != '\n' && character != '\r') {
                break;
            }
            ++position_;
        }
    }

    bool consume(char expected) {
        if (position_ >= text_.size() || text_[position_] != expected) return false;
        ++position_;
        return true;
    }

    bool parseValue(JsonValue& value) {
        if (position_ >= text_.size()) return false;
        switch (text_[position_]) {
        case '{': return parseObject(value);
        case '[': return parseArray(value);
        case '"': {
            value.type = JsonValue::Type::String;
            return parseString(value.string);
        }
        case 't':
            if (text_.substr(position_, 4) != "true") return false;
            position_ += 4;
            value.type = JsonValue::Type::Boolean;
            value.boolean = true;
            return true;
        case 'f':
            if (text_.substr(position_, 5) != "false") return false;
            position_ += 5;
            value.type = JsonValue::Type::Boolean;
            value.boolean = false;
            return true;
        case 'n':
            if (text_.substr(position_, 4) != "null") return false;
            position_ += 4;
            value.type = JsonValue::Type::Null;
            return true;
        default: return parseNumber(value);
        }
    }

    bool parseObject(JsonValue& value) {
        value.type = JsonValue::Type::Object;
        if (!consume('{')) return false;
        skipWhitespace();
        if (consume('}')) return true;
        while (true) {
            skipWhitespace();
            std::string key;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (!consume(':')) return false;
            skipWhitespace();
            JsonValue child;
            if (!parseValue(child)) return false;
            value.object.emplace_back(std::move(key), std::move(child));
            skipWhitespace();
            if (consume('}')) return true;
            if (!consume(',')) return false;
        }
    }

    bool parseArray(JsonValue& value) {
        value.type = JsonValue::Type::Array;
        if (!consume('[')) return false;
        skipWhitespace();
        if (consume(']')) return true;
        while (true) {
            skipWhitespace();
            JsonValue child;
            if (!parseValue(child)) return false;
            value.array.push_back(std::move(child));
            skipWhitespace();
            if (consume(']')) return true;
            if (!consume(',')) return false;
        }
    }

    bool parseString(std::string& output) {
        if (!consume('"')) return false;
        output.clear();
        while (position_ < text_.size()) {
            const char character = text_[position_++];
            if (character == '"') return true;
            if (character != '\\') {
                output.push_back(character);
                continue;
            }
            if (position_ >= text_.size()) return false;
            const char escaped = text_[position_++];
            switch (escaped) {
            case '"': output.push_back('"'); break;
            case '\\': output.push_back('\\'); break;
            case '/': output.push_back('/'); break;
            case 'b': output.push_back('\b'); break;
            case 'f': output.push_back('\f'); break;
            case 'n': output.push_back('\n'); break;
            case 'r': output.push_back('\r'); break;
            case 't': output.push_back('\t'); break;
            case 'u': {
                unsigned int codepoint = 0;
                if (!parseHex4(codepoint)) return false;
                if (codepoint >= 0xD800U && codepoint <= 0xDBFFU) {
                    if (position_ + 2 > text_.size() || text_[position_] != '\\' ||
                        text_[position_ + 1] != 'u') {
                        return false;
                    }
                    position_ += 2;
                    unsigned int low = 0;
                    if (!parseHex4(low) || low < 0xDC00U || low > 0xDFFFU) return false;
                    codepoint = 0x10000U + ((codepoint - 0xD800U) << 10U) + (low - 0xDC00U);
                }
                appendUtf8(codepoint, output);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    bool parseHex4(unsigned int& result) {
        if (position_ + 4 > text_.size()) return false;
        result = 0;
        for (int index = 0; index < 4; ++index) {
            const char character = text_[position_++];
            result <<= 4U;
            if (character >= '0' && character <= '9') result |= static_cast<unsigned int>(character - '0');
            else if (character >= 'a' && character <= 'f') result |= static_cast<unsigned int>(character - 'a' + 10);
            else if (character >= 'A' && character <= 'F') result |= static_cast<unsigned int>(character - 'A' + 10);
            else return false;
        }
        return true;
    }

    static void appendUtf8(unsigned int codepoint, std::string& output) {
        if (codepoint <= 0x7FU) {
            output.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7FFU) {
            output.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
            output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else if (codepoint <= 0xFFFFU) {
            output.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
            output.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
            output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else {
            output.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
            output.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
            output.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
            output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        }
    }

    bool parseNumber(JsonValue& value) {
        const std::size_t start = position_;
        if (position_ < text_.size() && (text_[position_] == '-' || text_[position_] == '+')) {
            ++position_;
        }
        while (position_ < text_.size()) {
            const char character = text_[position_];
            const bool numeric = (character >= '0' && character <= '9') || character == '.' ||
                                 character == 'e' || character == 'E' || character == '+' ||
                                 character == '-';
            if (!numeric) break;
            ++position_;
        }
        if (start == position_) return false;
        const std::string token(text_.substr(start, position_ - start));
        try {
            std::size_t consumed = 0;
            value.number = std::stod(token, &consumed);
            if (consumed != token.size() || !std::isfinite(value.number)) return false;
        } catch (...) {
            return false;
        }
        value.type = JsonValue::Type::Number;
        return true;
    }
};

bool readJson(const std::filesystem::path& path, JsonValue& value) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::ostringstream buffer;
    buffer << input.rdbuf();
    const std::string text = buffer.str();
    JsonParser parser(text);
    return parser.parse(value);
}

const JsonValue* firstMember(const JsonValue& value,
                             const std::vector<std::string>& keys) {
    for (const std::string& key : keys) {
        const JsonValue* member = value.member(key);
        if (member) return member;
    }
    return nullptr;
}

int integerValue(const JsonValue* value) {
    if (!value || value->type != JsonValue::Type::Number) return 0;
    return static_cast<int>(std::llround(value->number));
}

std::string stringValue(const JsonValue* value) {
    return value && value->type == JsonValue::Type::String ? value->string : std::string();
}

std::uint32_t decodeUtf8(std::string_view text, std::size_t& position) {
    const unsigned char first = static_cast<unsigned char>(text[position++]);
    if (first < 0x80U) return first;
    std::uint32_t codepoint = 0;
    int continuation = 0;
    if ((first & 0xE0U) == 0xC0U) {
        codepoint = first & 0x1FU;
        continuation = 1;
    } else if ((first & 0xF0U) == 0xE0U) {
        codepoint = first & 0x0FU;
        continuation = 2;
    } else if ((first & 0xF8U) == 0xF0U) {
        codepoint = first & 0x07U;
        continuation = 3;
    } else {
        return 0xFFFDU;
    }
    for (int index = 0; index < continuation; ++index) {
        if (position >= text.size()) return 0xFFFDU;
        const unsigned char next = static_cast<unsigned char>(text[position++]);
        if ((next & 0xC0U) != 0x80U) return 0xFFFDU;
        codepoint = (codepoint << 6U) | (next & 0x3FU);
    }
    return codepoint;
}

std::string normalizeName(const std::string& value) {
    static const auto replacements = std::to_array<std::pair<std::uint32_t, std::string_view>>({
        {0x00E1U, "a"}, {0x00E0U, "a"}, {0x00E2U, "a"}, {0x00E3U, "a"}, {0x00E4U, "a"},
        {0x00E9U, "e"}, {0x00E8U, "e"}, {0x00EAU, "e"}, {0x00EBU, "e"},
        {0x00EDU, "i"}, {0x00ECU, "i"}, {0x00EEU, "i"}, {0x00EFU, "i"},
        {0x00F3U, "o"}, {0x00F2U, "o"}, {0x00F4U, "o"}, {0x00F5U, "o"}, {0x00F6U, "o"},
        {0x00FAU, "u"}, {0x00F9U, "u"}, {0x00FBU, "u"}, {0x00FCU, "u"},
        {0x00F1U, "n"}, {0x00E7U, "c"}, {0x00DFU, "ss"}, {0x00FEU, "n"},
        {0x00C1U, "a"}, {0x00C9U, "e"}, {0x00CDU, "i"}, {0x00D3U, "o"}, {0x00DAU, "u"},
    });

    std::string normalized;
    normalized.reserve(value.size());
    std::size_t position = 0;
    while (position < value.size()) {
        const unsigned char ascii = static_cast<unsigned char>(value[position]);
        if (ascii < 0x80U) {
            ++position;
            if (ascii >= 'A' && ascii <= 'Z') normalized.push_back(static_cast<char>(ascii + 32));
            else if (!std::isspace(ascii)) normalized.push_back(static_cast<char>(ascii));
            continue;
        }
        const std::uint32_t codepoint = decodeUtf8(value, position);
        bool replaced = false;
        for (const auto& replacement : replacements) {
            if (replacement.first == codepoint) {
                normalized.append(replacement.second);
                replaced = true;
                break;
            }
        }
        if (!replaced && codepoint >= 0x0300U && codepoint <= 0x036FU) continue;
        if (!replaced && codepoint < 0x80U) normalized.push_back(static_cast<char>(codepoint));
    }
    return normalized;
}

bool parseIsoDate(const std::string& text, int& year, int& month, int& day) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    const auto read = [&text](std::size_t start, std::size_t length) {
        int result = 0;
        for (std::size_t index = start; index < start + length; ++index) {
            if (text[index] < '0' || text[index] > '9') return -1;
            result = result * 10 + (text[index] - '0');
        }
        return result;
    };
    year = read(0, 4);
    month = read(5, 2);
    day = read(8, 2);
    return year > 0 && month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

int ageOnReferenceDate(const std::string& birthDate) {
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseIsoDate(birthDate, year, month, day)) return 0;
    int age = kReferenceYear - year;
    if (kReferenceMonth < month || (kReferenceMonth == month && kReferenceDay < day)) --age;
    return age;
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '\t': escaped += "\\t"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\x1f': escaped += "\\x1f"; break;
        default: escaped += character; break;
        }
    }
    return escaped;
}

bool unescapeField(const std::string& value, std::string& result) {
    result.clear();
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '\\') {
            result.push_back(value[index]);
            continue;
        }
        if (++index >= value.size()) return false;
        switch (value[index]) {
        case '\\': result.push_back('\\'); break;
        case 't': result.push_back('\t'); break;
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        case 'x':
            if (index + 2 >= value.size() || value[index + 1] != '1' || value[index + 2] != 'f') {
                return false;
            }
            result.push_back('\x1f');
            index += 2;
            break;
        default: return false;
        }
    }
    return true;
}

bool parseInteger(const std::string& value, int& result) {
    if (value.empty()) return false;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}

bool parseUnsigned16(const std::string& value, uint16_t& result) {
    int parsed = 0;
    if (!parseInteger(value, parsed) || parsed < 0 || parsed > 65535) return false;
    result = static_cast<uint16_t>(parsed);
    return true;
}

std::vector<const JsonValue*> recordArrays(const JsonValue& root) {
    std::vector<const JsonValue*> arrays;
    const auto appendNamedArray = [&arrays](const JsonValue& parent) {
        for (const char* key : {"jogadores", "players", "records", "registros"}) {
            const JsonValue* candidate = parent.member(key);
            if (candidate && candidate->type == JsonValue::Type::Array) {
                arrays.push_back(candidate);
                return;
            }
        }
    };

    if (root.type == JsonValue::Type::Array) {
        arrays.push_back(&root);
    } else if (root.type == JsonValue::Type::Object) {
        appendNamedArray(root);
        for (const char* key : {"potencial", "potential", "data_nascimento", "dados"}) {
            const JsonValue* section = root.member(key);
            if (section && section->type == JsonValue::Type::Object) appendNamedArray(*section);
        }
    }
    return arrays;
}

std::uint64_t hashName(const std::string& value) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (unsigned char character : value) {
        hash ^= character;
        hash *= 1099511628211ULL;
    }
    return hash;
}

int clamp(int value, int low, int high) {
    return std::max(low, std::min(high, value));
}

} // namespace

uint32_t PlayerAttributes::Rng::next() {
    state ^= state >> 12U;
    state ^= state << 25U;
    state ^= state >> 27U;
    state *= 2685821657736338717ULL;
    return static_cast<uint32_t>(state >> 32U);
}

int PlayerAttributes::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

std::size_t PlayerAttributes::findPlayer(const std::string& normalizedName) const {
    const auto found = nameIndex_.find(normalizedName);
    return found == nameIndex_.end() ? players_.size() : found->second;
}

std::size_t PlayerAttributes::findPlayer(uint16_t playerId) const {
    const auto found = idIndex_.find(playerId);
    return found == idIndex_.end() ? players_.size() : found->second;
}

std::size_t PlayerAttributes::mergePlayer(const std::string& name,
                                          bool hasPlayerId,
                                          uint16_t playerId,
                                          const std::vector<std::string>& aliases) {
    const std::string normalized = normalizeName(name);
    std::size_t index = findPlayer(normalized);
    if (index == players_.size()) {
        PlayerRecord record;
        record.name = name;
        record.normalizedName = normalized;
        players_.push_back(std::move(record));
        index = players_.size() - 1;
    }

    PlayerRecord& record = players_[index];
    if (!record.name.empty()) record.name = name;
    for (const std::string& alias : aliases) {
        const std::string normalizedAlias = normalizeName(alias);
        if (normalizedAlias.empty()) continue;
        if (normalizedAlias != record.normalizedName &&
            std::find(record.aliases.begin(), record.aliases.end(), normalizedAlias) ==
                record.aliases.end()) {
            record.aliases.push_back(normalizedAlias);
        }
    }
    if (hasPlayerId) {
        record.playerId = playerId;
        record.hasPlayerId = true;
    }
    updateIndexes(index);
    return index;
}

// Atualiza apenas os indices do registro alterado: reconstruir todos os
// indices a cada insercao tornava o carregamento quadratico (26 mil jogadores).
void PlayerAttributes::updateIndexes(std::size_t index) {
    if (index >= players_.size()) return;
    PlayerRecord& record = players_[index];
    const auto keepFirst = [&nameIndex = nameIndex_](const std::string& key, std::size_t value) {
        if (nameIndex.find(key) == nameIndex.end()) nameIndex.emplace(key, value);
    };
    keepFirst(record.normalizedName, index);
    for (const std::string& alias : record.aliases) keepFirst(alias, index);
    if (record.hasPlayerId) idIndex_[record.playerId] = index;
}

void PlayerAttributes::rebuildIndexes() {
    nameIndex_.clear();
    idIndex_.clear();
    for (std::size_t index = 0; index < players_.size(); ++index) {
        const PlayerRecord& record = players_[index];
        nameIndex_.emplace(record.normalizedName, index);
        for (const std::string& alias : record.aliases) nameIndex_.emplace(alias, index);
        if (record.hasPlayerId) idIndex_[record.playerId] = index;
    }
}

bool PlayerAttributes::loadFromAnalysis(const std::filesystem::path& extraFieldsJson,
                                        const std::filesystem::path& ageReferenceJson) {
    bool loadedRealPlayer = false;

    JsonValue extraRoot;
    if (readJson(extraFieldsJson, extraRoot)) {
        for (const JsonValue* array : recordArrays(extraRoot)) {
            for (const JsonValue& item : array->array) {
                if (item.type != JsonValue::Type::Object) continue;
                const std::string name = stringValue(firstMember(item, {"nome", "name", "playerName", "jogador"}));
                if (name.empty()) continue;
                const JsonValue* idValue = firstMember(item, {"id", "playerId", "player_id"});
                const JsonValue* potentialValue = firstMember(item, {"potential", "potencial"});
                const JsonValue* ageValue = firstMember(item, {"age", "idade"});
                const int id = integerValue(idValue);
                const int potential = integerValue(potentialValue);
                const int age = integerValue(ageValue);
                const std::size_t index = mergePlayer(name, id > 0 && id <= 65535,
                                                     static_cast<uint16_t>(id));
                PlayerRecord& record = players_[index];
                if (potentialValue && potentialValue->type == JsonValue::Type::Number &&
                    potential >= 1 && potential <= 200) {
                    record.potential = potential;
                    record.hasPotential = true;
                    record.fromRealData = true;
                }
                if (ageValue && ageValue->type == JsonValue::Type::Number && age >= 1) {
                    record.age = age;
                    record.hasAge = true;
                    record.fromRealData = true;
                }
                loadedRealPlayer = loadedRealPlayer || record.fromRealData;
            }
        }
    }

    JsonValue ageRoot;
    if (readJson(ageReferenceJson, ageRoot)) {
        for (const JsonValue* array : recordArrays(ageRoot)) {
            for (const JsonValue& item : array->array) {
                if (item.type != JsonValue::Type::Object) continue;
                const std::string name = stringValue(firstMember(item, {"nome", "name", "playerName", "jogador"}));
                if (name.empty()) continue;
                const std::string fullName = stringValue(firstMember(item, {"nomeCompleto", "fullName"}));
                const std::vector<std::string> aliases = fullName.empty() || fullName == name
                                                            ? std::vector<std::string>{}
                                                            : std::vector<std::string>{fullName};
                const std::size_t index = mergePlayer(name, false, 0, aliases);
                PlayerRecord& record = players_[index];
                const std::string birthDate = stringValue(firstMember(item, {"nascimento", "birthDate", "dateOfBirth"}));
                const JsonValue* ageValue = firstMember(item, {"age", "idade"});
                const int age = ageValue ? integerValue(ageValue) : ageOnReferenceDate(birthDate);
                if (age >= 1) {
                    record.age = age;
                    record.hasAge = true;
                    record.fromRealData = true;
                    loadedRealPlayer = true;
                }
            }
        }
    }

    return loadedRealPlayer;
}

void PlayerAttributes::registerPlayer(uint16_t playerId, const std::string& playerName) {
    if (playerName.empty()) return;
    const std::size_t byId = findPlayer(playerId);
    if (byId != players_.size()) {
        PlayerRecord& record = players_[byId];
        record.playerId = playerId;
        record.hasPlayerId = true;
        if (record.name.empty()) {
            record.name = playerName;
            record.normalizedName = normalizeName(playerName);
        }
        const std::string normalized = normalizeName(playerName);
        if (normalized != record.normalizedName &&
            std::find(record.aliases.begin(), record.aliases.end(), normalized) == record.aliases.end()) {
            record.aliases.push_back(normalized);
        }
        updateIndexes(byId);
        return;
    }

    mergePlayer(playerName, true, playerId);
}

void PlayerAttributes::setRating(uint16_t playerId, int rating) {
    const std::size_t index = findPlayer(playerId);
    if (index == players_.size()) return;
    players_[index].rating = rating;
    players_[index].hasRating = true;
}

PlayerAttributes::Attributes PlayerAttributes::inferAttributes(const PlayerRecord* record,
                                                                const std::string& playerName,
                                                                int fallbackRating,
                                                                int fallbackAge) const {
    Attributes attributes;
    const std::string normalized = normalizeName(playerName);
    const int rating = clamp(record && record->hasRating ? record->rating : fallbackRating, 1, 99);
    const int age = clamp(record && record->hasAge ? record->age : fallbackAge,
                          kMinimumAge, kMaximumAge);

    Rng rng;
    rng.state = hashName(normalized) ^
                (static_cast<std::uint64_t>(static_cast<std::uint32_t>(rating)) << 16U) ^
                static_cast<std::uint64_t>(static_cast<std::uint32_t>(age));
    if (rng.state == 0) rng.state = 1;

    attributes.age = age;
    attributes.consistency = clamp(58 + rng.range(-20, 32), 1, 99);
    attributes.bigMatch = clamp(48 + rng.range(-18, 43), 1, 99);
    attributes.teamwork = clamp(57 + rng.range(-16, 31), 1, 99);
    attributes.discipline = clamp(54 + rng.range(-14, 38), 1, 99);
    attributes.professionalism = clamp(52 + rng.range(-13, 41), 1, 99);
    attributes.ambition = clamp(49 + rng.range(-17, 42), 1, 99);
    attributes.temperament = clamp(55 + rng.range(-24, 34), 1, 99);

    if (record && record->hasPotential) {
        attributes.potential = clamp(record->potential, 1, 200);
    } else {
        const int youthBonus = age < 21 ? 12 : (age < 24 ? 7 : (age < 27 ? 3 : 0));
        attributes.potential = std::max(rating, std::min(99, rating + youthBonus));
    }
    attributes.fromRealData = record && record->fromRealData;
    attributes.personality = personalityFor(attributes);
    return attributes;
}

PlayerAttributes::Attributes PlayerAttributes::attributesFor(const std::string& playerName,
                                                              int fallbackRating,
                                                              int fallbackAge) const {
    const std::string normalized = normalizeName(playerName);
    const std::size_t index = findPlayer(normalized);
    const PlayerRecord* record = index == players_.size() ? nullptr : &players_[index];
    return inferAttributes(record, playerName, fallbackRating, fallbackAge);
}

PlayerAttributes::Attributes PlayerAttributes::attributesFor(uint16_t playerId,
                                                              int fallbackRating,
                                                              int fallbackAge) const {
    const std::size_t index = findPlayer(playerId);
    const PlayerRecord* record = index == players_.size() ? nullptr : &players_[index];
    const std::string key = record ? record->name : "#" + std::to_string(playerId);
    return inferAttributes(record, key, fallbackRating, fallbackAge);
}

std::string PlayerAttributes::personalityFor(const Attributes& attributes) const {
    if (attributes.professionalism >= 78) return "Profissional";
    if (attributes.teamwork >= 76 && attributes.discipline >= 62) return "Líder";
    if (attributes.discipline >= 76 && attributes.professionalism >= 65) return "Voluntarioso";
    if (attributes.ambition >= 78 && attributes.temperament <= 58) return "Explosivo";
    if (attributes.temperament >= 78) return "Explosivo";
    if (attributes.ambition >= 74) return "Ambicioso";
    if (attributes.teamwork >= 70) return "Colaborador";
    return "Equilibrado";
}

std::string PlayerAttributes::personalityFor(const std::string& playerName) const {
    const std::string normalized = normalizeName(playerName);
    const std::size_t index = findPlayer(normalized);
    const PlayerRecord* record = index == players_.size() ? nullptr : &players_[index];
    const int rating = record && record->hasRating ? record->rating : 65;
    const int age = record && record->hasAge ? record->age : 23;
    return personalityFor(inferAttributes(record, playerName, rating, age));
}

std::vector<std::string> PlayerAttributes::summary() const {
    std::size_t real = 0;
    std::size_t inferred = 0;
    std::size_t realPotential = 0;
    std::size_t realAge = 0;
    for (const PlayerRecord& record : players_) {
        if (record.fromRealData) ++real;
        else ++inferred;
        if (record.hasPotential) ++realPotential;
        if (record.hasAge) ++realAge;
    }
    return {
        "Atributos ocultos: " + std::to_string(players_.size()) + " jogador(es) indexado(s).",
        "Dados reais: " + std::to_string(real) + "; atributos inferidos: " + std::to_string(inferred) + ".",
        "Potencial real: " + std::to_string(realPotential) + "; idade real: " + std::to_string(realAge) + ".",
        "Idade de referência: 01/07/2026; valores sem dado original são inferidos de forma determinística.",
    };
}

std::string PlayerAttributes::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader;
    for (const PlayerRecord& record : players_) {
        std::string aliases;
        for (std::size_t index = 0; index < record.aliases.size(); ++index) {
            if (index > 0) aliases.push_back('\x1f');
            aliases += record.aliases[index];
        }
        output << ';' << (record.hasPlayerId ? std::to_string(record.playerId) : std::string()) << '|'
               << (record.hasRating ? '1' : '0') << '|'
               << (record.hasRating ? std::to_string(record.rating) : std::string()) << '|'
               << (record.hasPotential ? '1' : '0') << '|'
               << (record.hasPotential ? std::to_string(record.potential) : std::string()) << '|'
               << (record.hasAge ? '1' : '0') << '|'
               << (record.hasAge ? std::to_string(record.age) : std::string()) << '|'
               << escapeField(record.name) << '|' << escapeField(aliases);
    }
    return output.str();
}

PlayerAttributes PlayerAttributes::deserialize(const std::string& serialized) {
    PlayerAttributes result;
    const std::string header(kSerializationHeader);
    if (serialized.compare(0, header.size(), header) != 0) return result;

    std::size_t cursor = header.size();
    while (cursor < serialized.size()) {
        if (serialized[cursor] != ';') break;
        ++cursor;
        const std::size_t recordEnd = serialized.find(';', cursor);
        const std::size_t length = (recordEnd == std::string::npos ? serialized.size() : recordEnd) - cursor;
        const std::string record = serialized.substr(cursor, length);
        cursor += length;
        if (recordEnd == std::string::npos) cursor = serialized.size();

        std::vector<std::string> fields;
        std::size_t start = 0;
        while (true) {
            const std::size_t separator = record.find('|', start);
            fields.push_back(record.substr(start, separator == std::string::npos
                                                       ? std::string::npos
                                                       : separator - start));
            if (separator == std::string::npos) break;
            start = separator + 1;
        }
        if (fields.size() < 9) continue;

        std::string name;
        std::string aliasesText;
        if (!unescapeField(fields[7], name) || !unescapeField(fields[8], aliasesText)) continue;
        if (name.empty()) continue;
        std::vector<std::string> aliases;
        std::size_t aliasStart = 0;
        while (aliasStart <= aliasesText.size()) {
            const std::size_t separator = aliasesText.find('\x1f', aliasStart);
            const std::string alias = aliasesText.substr(aliasStart, separator == std::string::npos
                                                                       ? std::string::npos
                                                                       : separator - aliasStart);
            if (!alias.empty()) aliases.push_back(alias);
            if (separator == std::string::npos) break;
            aliasStart = separator + 1;
        }

        uint16_t playerId = 0;
        const bool hasPlayerId = parseUnsigned16(fields[0], playerId);
        int rating = 0;
        int potential = 0;
        int age = 0;
        const bool hasRating = fields[1] == "1" && parseInteger(fields[2], rating);
        const bool hasPotential = fields[3] == "1" && parseInteger(fields[4], potential);
        const bool hasAge = fields[5] == "1" && parseInteger(fields[6], age);
        const std::size_t index = result.mergePlayer(name, hasPlayerId, playerId, aliases);
        PlayerRecord& player = result.players_[index];
        player.hasRating = hasRating;
        if (hasRating) player.rating = rating;
        player.hasPotential = hasPotential;
        if (hasPotential) player.potential = potential;
        player.hasAge = hasAge;
        if (hasAge) player.age = age;
        player.fromRealData = hasPotential || hasAge;
    }
    return result;
}

} // namespace fcm
