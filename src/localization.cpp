#include "localization.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>
#include <utility>

namespace fcm {

namespace {

const std::vector<Localizer::Language>& knownLanguages() {
    static const std::vector<Localizer::Language> languages{
        {"en", "English"},
        {"fr", "Français"},
        {"it", "Italiano"},
        {"de", "Deutsch"},
        {"en-alt", "English (Alternative)"},
        {"nl", "Nederlands"},
        {"pt", "Português"},
        {"tr", "Türkçe"},
        {"ru", "Русский"},
        {"zh", "中文"},
        {"es", "Español"},
        {"ko", "한국어"},
    };
    return languages;
}

const Localizer::Language* findLanguage(const std::string& code) {
    for (const Localizer::Language& language : knownLanguages()) {
        if (language.code == code) return &language;
    }
    return nullptr;
}

std::string normalizeCode(std::string code) {
    std::transform(code.begin(), code.end(), code.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return code;
}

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

void appendUtf8(std::string& out, std::uint32_t codePoint) {
    if (codePoint <= 0x7F) {
        out += static_cast<char>(codePoint);
    } else if (codePoint <= 0x7FF) {
        out += static_cast<char>(0xC0 | (codePoint >> 6));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else if (codePoint <= 0xFFFF) {
        out += static_cast<char>(0xE0 | (codePoint >> 12));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (codePoint >> 18));
        out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    }
}

bool hexDigit(char c, std::uint32_t& value) {
    if (c >= '0' && c <= '9') {
        value = static_cast<std::uint32_t>(c - '0');
        return true;
    }
    if (c >= 'a' && c <= 'f') {
        value = static_cast<std::uint32_t>(c - 'a' + 10);
        return true;
    }
    if (c >= 'A' && c <= 'F') {
        value = static_cast<std::uint32_t>(c - 'A' + 10);
        return true;
    }
    return false;
}

// Entrada crua da tabela I2Languages: cada item do array "strings" do JSON.
struct RawEntry {
    std::string value;
    std::string context;
    std::string lang;
};

// Parser JSON mínimo, direcionado ao envelope real do arquivo:
// {"sources": [...], "strings": [{value, source, context, screen, lang}], ...}
// Ele percorre o arquivo sem materializar a árvore inteira.
class JsonScanner {
public:
    explicit JsonScanner(const std::string& text) : text_(text) {}

    bool parse(std::vector<RawEntry>& entries) {
        skipWhitespace();
        if (!consume('{')) return false;
        skipWhitespace();
        if (consume('}')) return false;

        while (true) {
            std::string key;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (!consume(':')) return false;
            skipWhitespace();
            if (key == "strings") {
                if (!parseStringsArray(entries)) return false;
            } else if (!skipValue()) {
                return false;
            }
            skipWhitespace();
            if (consume(',')) {
                skipWhitespace();
                continue;
            }
            if (consume('}')) return true;
            return false;
        }
    }

private:
    const std::string& text_;
    std::size_t pos_{0};

    bool atEnd() const { return pos_ >= text_.size(); }
    char peek() const { return atEnd() ? '\0' : text_[pos_]; }

    void skipWhitespace() {
        while (!atEnd()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
                continue;
            }
            break;
        }
    }

    bool consume(char expected) {
        if (peek() != expected) return false;
        ++pos_;
        return true;
    }

    bool parseHex4(std::uint32_t& value) {
        if (pos_ + 4 > text_.size()) return false;
        value = 0;
        for (int i = 0; i < 4; ++i) {
            std::uint32_t digit = 0;
            if (!hexDigit(text_[pos_++], digit)) return false;
            value = (value << 4) | digit;
        }
        return true;
    }

    bool parseString(std::string& out) {
        out.clear();
        if (!consume('"')) return false;
        while (!atEnd()) {
            const char c = text_[pos_++];
            if (c == '"') return true;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (atEnd()) return false;
            const char escaped = text_[pos_++];
            switch (escaped) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    std::uint32_t codePoint = 0;
                    if (!parseHex4(codePoint)) return false;
                    if (codePoint >= 0xD800 && codePoint <= 0xDBFF && pos_ + 1 < text_.size() &&
                        text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
                        const std::size_t saved = pos_;
                        pos_ += 2;
                        std::uint32_t low = 0;
                        if (parseHex4(low) && low >= 0xDC00 && low <= 0xDFFF) {
                            codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                        } else {
                            //(low surrogate inválido): consome o escape e substitui.
                            pos_ = saved + 6;
                            codePoint = 0xFFFD;
                        }
                    } else if (codePoint >= 0xD800 && codePoint <= 0xDFFF) {
                        codePoint = 0xFFFD;
                    }
                    appendUtf8(out, codePoint);
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    }

    bool skipString() {
        std::string discarded;
        return parseString(discarded);
    }

    bool skipLiteral() {
        while (!atEnd()) {
            const char c = text_[pos_];
            if (c == ',' || c == ']' || c == '}' || c == ' ' || c == '\t' || c == '\n' ||
                c == '\r') {
                break;
            }
            ++pos_;
        }
        return true;
    }

    bool skipValue() {
        skipWhitespace();
        const char c = peek();
        if (c == '"') return skipString();
        if (c == '{') {
            ++pos_;
            skipWhitespace();
            if (consume('}')) return true;
            while (true) {
                if (!skipString()) return false;
                skipWhitespace();
                if (!consume(':')) return false;
                if (!skipValue()) return false;
                skipWhitespace();
                if (consume(',')) {
                    skipWhitespace();
                    continue;
                }
                return consume('}');
            }
        }
        if (c == '[') {
            ++pos_;
            skipWhitespace();
            if (consume(']')) return true;
            while (true) {
                if (!skipValue()) return false;
                skipWhitespace();
                if (consume(',')) continue;
                return consume(']');
            }
        }
        if (c == '\0') return false;
        return skipLiteral();
    }

    bool parseEntry(RawEntry& entry) {
        if (!consume('{')) return false;
        skipWhitespace();
        if (consume('}')) return true;
        while (true) {
            std::string key;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (!consume(':')) return false;
            skipWhitespace();
            if (key == "value") {
                if (!parseString(entry.value)) return false;
            } else if (key == "context") {
                if (!parseString(entry.context)) return false;
            } else if (key == "lang") {
                if (!parseString(entry.lang)) return false;
            } else if (!skipValue()) {
                return false;
            }
            skipWhitespace();
            if (consume(',')) {
                skipWhitespace();
                continue;
            }
            return consume('}');
        }
    }

    bool parseStringsArray(std::vector<RawEntry>& entries) {
        if (!consume('[')) return false;
        skipWhitespace();
        if (consume(']')) return true;
        while (true) {
            RawEntry entry;
            if (!parseEntry(entry)) return false;
            entries.push_back(std::move(entry));
            skipWhitespace();
            if (consume(',')) {
                skipWhitespace();
                continue;
            }
            return consume(']');
        }
    }
};

std::string termKeyFromContext(const std::string& context) {
    if (context.rfind("key=", 0) != 0) return {};
    const std::size_t start = 4;
    const std::size_t end = context.find(';', start);
    if (end == std::string::npos) return context.substr(start);
    return context.substr(start, end - start);
}

bool readWholeFile(const std::filesystem::path& path, std::string& contents) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    contents.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    return !input.bad();
}

constexpr const char* kSerializeMagic = "FCMLOC1";

} // namespace

std::vector<Localizer::Language> Localizer::availableLanguages() const {
    return knownLanguages();
}

bool Localizer::loadFromFile(const std::filesystem::path& stringsJson) {
    try {
        std::error_code error;
        if (!std::filesystem::exists(stringsJson, error) || error) return false;
        if (!std::filesystem::is_regular_file(stringsJson, error) || error) return false;

        std::string contents;
        if (!readWholeFile(stringsJson, contents)) return false;

        std::vector<RawEntry> entries;
        JsonScanner scanner(contents);
        if (!scanner.parse(entries)) return false;

        std::map<std::string, std::map<std::string, std::string>> loaded;
        for (const RawEntry& entry : entries) {
            const std::string lang = normalizeCode(entry.lang);
            if (!findLanguage(lang)) continue;
            const std::string key = termKeyFromContext(entry.context);
            if (key.empty() || entry.value.empty()) continue;

            auto& byLanguage = loaded[key];
            // A I2Languages repete algumas chaves (ex.: "Pass" e "Pass %").
            // A primeira ocorrência no arquivo vence, de forma determinística.
            if (byLanguage.find(lang) == byLanguage.end()) byLanguage[lang] = entry.value;
        }

        translations_ = std::move(loaded);
        return true;
    } catch (...) {
        return false;
    }
}

void Localizer::setLanguage(const std::string& code) {
    const std::string normalized = normalizeCode(code);
    if (findLanguage(normalized)) language_ = normalized;
}

std::string Localizer::language() const {
    return language_;
}

std::string Localizer::t(const std::string& key) const {
    const auto term = translations_.find(key);
    if (term == translations_.end()) return key;
    const auto translation = term->second.find(language_);
    if (translation == term->second.end() || translation->second.empty()) return key;
    return translation->second;
}

std::string Localizer::t(const std::string& key, const std::string& fallback) const {
    const auto term = translations_.find(key);
    if (term != translations_.end()) {
        const auto translation = term->second.find(language_);
        if (translation != term->second.end() && !translation->second.empty()) {
            return translation->second;
        }
    }
    if (!fallback.empty()) return fallback;
    return key;
}

bool Localizer::has(const std::string& key) const {
    return translations_.find(key) != translations_.end();
}

std::size_t Localizer::termCount() const {
    return translations_.size();
}

std::size_t Localizer::translatedCount() const {
    std::size_t count = 0;
    for (const auto& term : translations_) {
        if (term.second.find(language_) != term.second.end()) ++count;
    }
    return count;
}

std::vector<std::string> Localizer::summary() const {
    std::vector<std::string> lines;
    const std::vector<Language> languages = knownLanguages();

    std::string list;
    for (std::size_t i = 0; i < languages.size(); ++i) {
        if (i > 0) list += ", ";
        list += languages[i].code + " (" + languages[i].name + ")";
    }
    lines.push_back("Idiomas disponíveis (" + std::to_string(languages.size()) + "): " + list);

    const Language* current = findLanguage(language_);
    const std::string currentName = current ? current->name : language_;
    lines.push_back("Idioma atual: " + language_ + " (" + currentName + ")");
    lines.push_back("Termos carregados: " + std::to_string(termCount()));
    lines.push_back("Termos traduzidos no idioma atual: " + std::to_string(translatedCount()));
    return lines;
}

std::string Localizer::serialize() const {
    std::ostringstream out;
    out << kSerializeMagic << '\n';
    out << "LANG\t" << escapeField(language_) << '\n';
    for (const auto& term : translations_) {
        for (const auto& translation : term.second) {
            out << "TERM\t" << escapeField(term.first) << '\t' << escapeField(translation.first)
                << '\t' << escapeField(translation.second) << '\n';
        }
    }
    return out.str();
}

Localizer Localizer::deserialize(const std::string& serialized) {
    Localizer localizer;
    std::istringstream in(serialized);
    std::string line;
    if (!std::getline(in, line)) return localizer;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != kSerializeMagic) return localizer;

    bool sawLanguage = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::vector<std::string> fields;
        std::string field;
        std::istringstream lineStream(line);
        while (std::getline(lineStream, field, '\t')) fields.push_back(field);
        if (fields.empty()) continue;

        if (fields[0] == "LANG" && fields.size() >= 2) {
            std::string code;
            if (!unescapeField(fields[1], code)) continue;
            const std::string normalized = normalizeCode(code);
            if (findLanguage(normalized)) {
                localizer.language_ = normalized;
                sawLanguage = true;
            }
        } else if (fields[0] == "TERM" && fields.size() >= 4) {
            std::string key;
            std::string lang;
            std::string value;
            if (!unescapeField(fields[1], key) || !unescapeField(fields[2], lang) ||
                !unescapeField(fields[3], value)) {
                continue;
            }
            if (key.empty() || value.empty()) continue;
            const std::string normalized = normalizeCode(lang);
            if (!findLanguage(normalized)) continue;
            auto& byLanguage = localizer.translations_[key];
            if (byLanguage.find(normalized) == byLanguage.end()) byLanguage[normalized] = value;
        }
    }

    if (!sawLanguage) localizer.language_ = "en";
    return localizer;
}

} // namespace fcm
