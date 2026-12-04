#include "vault.hpp"

#include <algorithm>

namespace fcm {

namespace {

const std::vector<VaultItem>& items() {
    static const std::vector<VaultItem> kItems{
        {"fcm26cashbundles1", "Pacote de Dinheiro 1", ItemKind::CashBundle, 0, 1000, 0, false},
        {"fcm26cashbundles2", "Pacote de Dinheiro 2", ItemKind::CashBundle, 0, 5000, 0, false},
        {"fcm26cashbundles3", "Pacote de Dinheiro 3", ItemKind::CashBundle, 0, 10000, 0, false},

        {"fcm26coinpack1", "Pacote de Moedas 1", ItemKind::CoinPack, 500, 0, 0, false},
        {"fcm26coinpack2", "Pacote de Moedas 2", ItemKind::CoinPack, 1000, 0, 0, false},
        {"fcm26coinpack3", "Pacote de Moedas 3", ItemKind::CoinPack, 2500, 0, 0, false},
        {"fcm26coinpack4", "Pacote de Moedas 4", ItemKind::CoinPack, 5000, 0, 0, false},
        {"fcm26coinpack5", "Pacote de Moedas 5", ItemKind::CoinPack, 10000, 0, 0, false},
        {"fcm26coinpack6", "Pacote de Moedas 6", ItemKind::CoinPack, 25000, 0, 0, false},

        {"fcm26manpack", "Pack de Técnico", ItemKind::ManagerPack, 1000, 0, 1, false},
        {"fcm26megapack", "Mega Pack", ItemKind::MegaPack, 5000, 0, 10, false},
        {"fcm26starterpack", "Pack Inicial", ItemKind::StarterPack, 500, 0, 3, false},
        {"fcm26ultpack", "Pack Ultimate", ItemKind::UltimatePack, 15000, 5000, 20, false},
        {"fcm26vip_pass", "Passe VIP", ItemKind::VipPass, 2000, 0, 0, true},

        {"fcm26uefa2", "Pack UEFA 2", ItemKind::UefaPack, 500, 0, 2, false},
        {"fcm26uefaa", "Pack UEFA A", ItemKind::UefaPack, 1000, 0, 3, false},
        {"fcm26uefab", "Pack UEFA B", ItemKind::UefaPack, 1500, 0, 4, false},
        {"fcm26uefad", "Pack UEFA D", ItemKind::UefaPack, 1800, 0, 5, false},
        {"fcm26uefapro", "Pack UEFA Pro", ItemKind::UefaPack, 2000, 0, 5, false},
        {"fcm26uefaprocon", "Pack UEFA Pro Contratado", ItemKind::UefaPack, 2500, 0, 6, false},
        {"fcm26uefaprocon2", "Pack UEFA Pro Contratado 2", ItemKind::UefaPack, 4000, 0, 8, false},
        {"fcm26uefaprocond", "Pack UEFA Pro Condicional", ItemKind::UefaPack, 3500, 0, 7, false},
        {"fcm26uefaprod", "Pack UEFA Pro Deluxe", ItemKind::UefaPack, 6000, 0, 10, false},
    };
    return kItems;
}

const VaultItem* findItem(const std::string& sku) {
    const auto& all = items();
    const auto it = std::find_if(all.begin(), all.end(),
                                 [&sku](const VaultItem& item) { return item.sku == sku; });
    return it == all.end() ? nullptr : &*it;
}

std::string formatNumber(long value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.push_back('.');
        out.push_back(*it);
        ++count;
    }
    if (value < 0) out.push_back('-');
    std::reverse(out.begin(), out.end());
    return out;
}

std::string joinParts(const std::vector<std::string>& parts) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " + ";
        out += parts[i];
    }
    return out;
}

} // namespace

std::vector<VaultItem> Vault::catalog() const { return items(); }

bool Vault::grant(const std::string& sku, long& coins, long& cash, bool& vip,
                  int& playersGranted, int& freeAgentsLeft) const {
    playersGranted = 0;

    const VaultItem* item = findItem(sku);
    if (item == nullptr) return false;

    coins += item->coins;
    cash += item->cash;
    if (item->vip) vip = true;
    playersGranted = item->playersGranted;
    freeAgentsLeft += playersGranted;
    return true;
}

std::string Vault::describe(const VaultItem& item) const {
    std::vector<std::string> parts;
    if (item.playersGranted > 0) {
        parts.push_back(std::to_string(item.playersGranted) +
                        (item.playersGranted == 1 ? " jogador" : " jogadores"));
    }
    if (item.coins > 0) parts.push_back(formatNumber(item.coins) + " moedas");
    if (item.cash > 0) parts.push_back(formatNumber(item.cash) + " de dinheiro");
    if (item.vip) parts.push_back("acesso VIP");

    if (parts.empty()) return item.label;
    return item.label + ": " + joinParts(parts);
}

} // namespace fcm
