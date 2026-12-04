#pragma once

#include <string>
#include <vector>

namespace fcm {

enum class ItemKind {
    CashBundle,
    CoinPack,
    ManagerPack,
    MegaPack,
    StarterPack,
    UltimatePack,
    VipPass,
    UefaPack
};

struct VaultItem {
    std::string sku;
    std::string label;
    ItemKind kind{ItemKind::CoinPack};
    long coins{};
    long cash{};
    int playersGranted{};
    bool vip{};
};

class Vault {
public:
    std::vector<VaultItem> catalog() const;

    // Entrega local de um item. Não há rede nem pagamento: o efeito é aplicado
    // diretamente aos acumuladores recebidos.
    //
    // coins/cash: acumuladores in/out (soma o valor do item).
    // vip: acumulador in/out (vira true quando o item concede VIP).
    // playersGranted: quantidade de jogadores entregues por esta chamada.
    // freeAgentsLeft: saldo in/out de agentes livres do clube; a entrega soma
    //                 playersGranted a esse saldo.
    //
    // Retorna false e não altera nenhum acumulador quando o SKU é desconhecido.
    bool grant(const std::string& sku, long& coins, long& cash, bool& vip,
               int& playersGranted, int& freeAgentsLeft) const;

    std::string describe(const VaultItem& item) const;
};

} // namespace fcm
