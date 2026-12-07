#pragma once

#include <string>

#include "game.hpp"

namespace fcm {

// Despachante de comandos JSON entre a Web UI e o motor C++20.
class WebBridge {
public:
    explicit WebBridge(Game& game);

    // Processa um comando e um payload JSON, retornando a resposta em JSON.
    std::string handle(const std::string& cmd, const std::string& payload);

private:
    Game& game_;
    bool careerStarted_{false};

    std::string jsonState() const;
    std::string jsonCountries() const;
    std::string jsonClubs(uint16_t nationId, uint16_t division) const;
    std::string jsonLiveMatch() const;
    std::string jsonNegotiation() const;
    std::string jsonExtras() const;
};

} // namespace fcm
