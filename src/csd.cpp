#include "csd.hpp"

#include <cctype>

namespace fcm {

namespace {

bool looksLikeName(const std::string& text) {
    if (text.empty()) return false;
    size_t good = 0;
    for (unsigned char c : text) {
        if (c >= 0x80 || isNameByte(c)) ++good;
    }
    return good * 100 >= text.size() * 85;
}

// Decodifica uma sequência UTF-8 começando em data[i]; retorna o comprimento
// do caractere (2..4) ou 0 se inválida. data[i] >= 0x80.
size_t utf8SequenceLen(const std::string& data, size_t i) {
    unsigned char lead = static_cast<unsigned char>(data[i]);
    // Aceita apenas Latin-1 Supplement / Latin Extended-A (nomes acentuados);
    // outros lead bytes (cirílico etc.) são dados binários.
    if (lead < 0xC2 || lead > 0xC5) return 0;
    size_t len = lead < 0xE0 ? 2 : (lead < 0xF0 ? 3 : 4);
    if (i + len > data.size()) return 0;
    for (size_t k = 1; k < len; ++k) {
        unsigned char c = static_cast<unsigned char>(data[i + k]);
        if ((c & 0xC0) != 0x80) return 0;
    }
    return len;
}

} // namespace

std::vector<CsdField> scanCsdNames(const std::string& data, size_t minLen) {
    std::vector<CsdField> fields;
    const size_t n = data.size();
    size_t i = 0;
    while (i < n) {
        unsigned char b = static_cast<unsigned char>(data[i]);
        if (!isNameByte(b)) {
            ++i;
            continue;
        }
        size_t j = i;
        bool valid = true;
        while (j < n) {
            unsigned char c = static_cast<unsigned char>(data[j]);
            if (c < 0x80) {
                if (!isNameByte(c)) break;
                ++j;
                continue;
            }
            size_t len = utf8SequenceLen(data, j);
            if (len == 0) break;
            j += len;
        }
        if (valid && j > i) {
            std::string text = data.substr(i, j - i);
            if (text.size() >= minLen && looksLikeName(text)) {
                fields.push_back({static_cast<uint32_t>(i),
                                  static_cast<uint32_t>(j - i), std::move(text)});
            }
        }
        i = j > i ? j : i + 1;
    }
    return fields;
}

bool looksLikePerson(const std::string& text) {
    // "X.Sobrenome": inicial maiúscula (ou acentuada), ponto, resto >= 2 chars.
    if (text.size() < 4) return false;
    unsigned char first = static_cast<unsigned char>(text[0]);
    bool firstUpper = (first >= 'A' && first <= 'Z') || first >= 0xC0;
    if (!firstUpper || text[1] != '.') return false;
    for (size_t k = 2; k < text.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(text[k]);
        if (c < 0x20) return false;
    }
    return text.size() <= 42;
}

bool looksLikeClub(const std::string& text) {
    if (text.size() <= 3) return false;
    if (looksLikePerson(text)) return false;
    // Palavras típicas de estádio, não de clube (mesmo filtro do extrator Python).
    for (const char* w : {"Stadio", "Stadium", "Arena", "Estadio", "Park", "Field",
                          "Ground", "Coliseum", "Coliseu", "Stade"}) {
        if (text.find(w) != std::string::npos) return false;
    }
    bool wordStart = true;
    size_t caps = 0, words = 0;
    for (size_t k = 0; k < text.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(text[k]);
        if (c == ' ') {
            wordStart = true;
            continue;
        }
        if (wordStart) {
            ++words;
            if ((c >= 'A' && c <= 'Z') || c >= 0xC0) ++caps;
            wordStart = false;
        }
    }
    return words >= 1 && caps == words;
}

std::string decodeRecordName(const std::string& data, size_t nameStart, uint8_t storedLen) {
    // O registro CSD prefixa o nome com [len, 0]; len é o comprimento em bytes
    // e é autoritativo (o scanner pode incluir byte binário residual ou perder
    // o último caractere). Decodificação tolerante: ASCII e UTF-8 válido.
    std::string out;
    size_t end = std::min(nameStart + storedLen, data.size());
    for (size_t i = nameStart; i < end;) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        if (c < 0x80) {
            out += static_cast<char>(c);
            ++i;
            continue;
        }
        size_t len = utf8SequenceLen(data, i);
        if (len == 0 || i + len > end) {
            ++i; // byte binário residual: descarta
            continue;
        }
        out.append(data, i, len);
        i += len;
    }
    return out;
}

std::string cleanName(const std::string& text) {
    // Bytes binários que caem no alfabeto de nomes aparecem como sufixo
    // maiúsculo/dígito após a última palavra com minúsculas ("HelsinkiV",
    // "Bastia7"). Remove esse sufixo.
    size_t end = text.size();
    while (end > 1) {
        unsigned char c = static_cast<unsigned char>(text[end - 1]);
        bool isUpper = (c >= 'A' && c <= 'Z') || c >= 0xC0;
        bool isDigit = c >= '0' && c <= '9';
        if (!isUpper && !isDigit) break;
        // Só remove se a última palavra tem alguma minúscula antes do sufixo.
        size_t wordStart = text.find_last_of(" .", end - 2);
        wordStart = wordStart == std::string::npos ? 0 : wordStart + 1;
        bool hasLower = false;
        for (size_t k = wordStart; k + 1 < end; ++k) {
            unsigned char w = static_cast<unsigned char>(text[k]);
            if ((w >= 'a' && w <= 'z') || (w >= 0xE0)) hasLower = true;
        }
        if (!hasLower) break;
        --end;
    }
    return text.substr(0, end);
}

bool looksLikeColor(const std::string& text) {
    if (text.size() != 6) return false;
    for (char c : text) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

} // namespace fcm
