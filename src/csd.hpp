#pragma once

// Porta C++ do scanner heurístico do formato CSD (tools/parse_csd.py).
// Recupera strings de nome de blobs binários do FCM26 interrompendo no
// primeiro byte fora do alfabeto de nomes ("names_only").

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct CsdField {
    uint32_t offset{};
    uint32_t length{};
    std::string text;
};

inline bool isNameByte(unsigned char b) {
    if (b >= 0x80) return true; // lead/continuation UTF-8 (acentos)
    if (b < 0x20 || b >= 0x7F) return false;
    char c = static_cast<char>(b);
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == ' ' || c == '.' || c == '\'' || c == '-';
}

// Varredura no modo names_only: uma string termina no primeiro byte fora do
// alfabeto de nomes. Sequências UTF-8 multibyte válidas são consumidas inteiras.
std::vector<CsdField> scanCsdNames(const std::string& data, size_t minLen = 2);

// Heurística do extract_roster.py: "X.Sobrenome" (inicial maiúscula + ponto).
bool looksLikePerson(const std::string& text);

// Nome de clube: >= 2 palavras capitalizadas (ex.: "Velez Sarsfield").
bool looksLikeClub(const std::string& text);

// Cor de uniforme em hex RGB (ex.: "FFFFFF", "003366").
bool looksLikeColor(const std::string& text);

// Remove sufixo binário colado ao nome (bytes que caem no alfabeto).
std::string cleanName(const std::string& text);

// Nome via comprimento armazenado no registro ([len, 0] antes do nome),
// com decodificação tolerante de UTF-8.
std::string decodeRecordName(const std::string& data, size_t nameStart, uint8_t storedLen);

} // namespace fcm
