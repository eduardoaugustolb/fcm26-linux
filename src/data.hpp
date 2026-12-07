#pragma once

// Módulo de dados reais do FCM26: clubes, jogadores, staff e
// agentes livres extraídos dos arquivos .csd em extracted/datasets/assets.
//
// O carregamento é tolerante: registros malformados são descartados e o
// restante do arquivo continua sendo processado.

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "staff.hpp"

namespace fcm {

// clubId reservado pelo dataset para jogadores sem clube.
inline constexpr uint16_t kDataFreeAgentClubId = 5000;

// Posições reais gravadas no registro de jogador (byte +18 do fim do nome).
enum class PlayerPosition : uint8_t {
    Goalkeeper = 0,
    CenterBack = 1,
    LeftBack = 2,
    RightBack = 3,
    CentralMid = 6,
    DefensiveMid = 7,
    OpenMid = 8,
    RightWinger = 9,
    OffensiveMid = 10,
    AttackingMid = 11,
    CenterForward = 12,
    Striker = 13,
};

const char* playerPositionName(PlayerPosition position) noexcept;
// Converte a posição fina do dataset na posição tática usada pelo motor.
int coarsePosition(PlayerPosition position) noexcept;

struct DataPlayer {
    std::string name;
    int rating{};        // overall real do jogo (offset +121)
    int potential{};     // 0 enquanto o campo não estiver decodificado
    int contractYear{};
    uint16_t clubId{};
    PlayerPosition position{PlayerPosition::CentralMid};
    uint8_t shirtNumber{};
    // Data de nascimento: o primeiro u16 do registro e um serial Excel/.NET
    // (dias desde 1899-12-30), validado em 969/969 registros do vault.
    int birthYear{};
    int birthMonth{};
    int birthDay{};
};

struct DataStaff {
    std::string name;
    int skill{};
    int role{};
    uint16_t clubId{};
    int contractYear{};
};

struct DataClub {
    uint16_t id{};
    std::string name;
    std::string stadium;
    std::array<std::string, 3> kitColors{};
    // Id do pais e divisao gravados logo apos o nome do clube no ClubsBinary.csd.
    uint16_t nationId{};
    uint16_t division{};
    std::vector<DataPlayer> players;
    std::vector<DataStaff> staff;
};

struct DataSet {
    std::vector<DataClub> clubs;
    // Todos os jogadores mesclados (DataSet1 + DataSet2), inclusive os que
    // não pertencem a nenhum clube do ClubsBinary.
    std::vector<DataPlayer> players;
    // Todo o staff mesclado (DataSet1 + DataSet2).
    std::vector<DataStaff> staff;
    // Jogadores cujo clubId é kFreeAgentClubId.
    std::vector<DataPlayer> freeAgents;
};

// Lê apenas os clubes: assetsDir/ClubsBinary.csd
std::vector<DataClub> loadClubs(const std::filesystem::path& assetsDir);

// Nomes legiveis de pais e liga/divisao a partir dos IDs do ClubsBinary.csd.
std::string countryName(uint16_t nationId);
std::string leagueName(uint16_t nationId, uint16_t division);

// O jogo original oferece a escolha do dataset carregado (SelectDataSetPanel);
// cada dataset é um mundo completo e independente.
enum class DataSetChoice { First, Second };

// Lê os jogadores de um dataset (DataSet1 ou DataSet2) sem misturar mundos.
std::vector<DataPlayer> loadPlayers(const std::filesystem::path& assetsDir,
                                    DataSetChoice choice = DataSetChoice::First);

// Lê ambos os datasets, preservando a identidade de cada mundo.
std::vector<DataPlayer> loadPlayersFrom(const std::filesystem::path& assetsDir, DataSetChoice choice);
std::vector<DataPlayer> loadPlayersSecond(const std::filesystem::path& assetsDir);

// Carrega o dataset completo, associando jogadores e staff aos clubes e
// preenchendo os agentes livres.
DataSet loadDataSet(const std::filesystem::path& assetsDir);

} // namespace fcm
