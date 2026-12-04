#pragma once

// Módulo de técnicos (staff) do FCM26.
//
// Carrega StaffBinary.csd de DataSet1/DataSet2 e modela o elenco técnico
// de cada clube. Layout do registro (offsets a partir do fim do nome):
//   +4  role (função), +5/+6 clubId (uint16 LE), +21 skill (0-100),
//   +30/+31 comprimento do ano de contrato, +32.. ano de contrato (ASCII).

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace fcm {

enum class StaffRole { HeadCoach = 0, Assistant = 1, Scout = 2, Other = 3 };

struct StaffMember {
    std::string name;
    int skill{};
    int role{};        // valor bruto do CSD (0 = técnico principal)
    uint16_t clubId{};
    int contractYear{};
};

struct StaffDirectory {
    std::vector<StaffMember> all;
    std::unordered_map<uint16_t, std::vector<StaffMember>> byClub;
};

// clubId reservado pelo CSD para técnicos sem vínculo com clube.
constexpr uint16_t kFreeAgentClubId = 5000;

// Traduz o valor bruto de role para a taxonomia acima; valores desconhecidos
// viram StaffRole::Other (o bruto continua em StaffMember::role).
StaffRole classifyStaffRole(int rawRole);

// Carrega e mescla DataSet1/StaffBinary.csd e DataSet2/StaffBinary.csd.
// DataSet2 tem os dados mais novos e sobrescreve DataSet1 na chave
// (clubId, name). Registros malformados são ignorados.
StaffDirectory loadStaff(const std::filesystem::path& assetsDir);

// Técnico principal (role == 0) do clube, ou nullptr se não houver.
const StaffMember* headCoach(const StaffDirectory& directory, uint16_t clubId);

// Técnicos sem clube (clubId == kFreeAgentClubId).
std::vector<StaffMember> freeAgentStaff(const StaffDirectory& directory);

} // namespace fcm
