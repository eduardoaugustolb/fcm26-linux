// Depósito de itens: entrega local imediata, sem pagamento e sem Google Play.

#include <algorithm>

#include "screens.hpp"

namespace fcm::ui {

void drawVaultScreen(UiContext& ctx, const SDL_Rect& area) {
    ctx.text("DEPOSITO DE ITENS — clique para receber", area.x + 14, area.y + 10, kAccent, 18);
    ctx.text("sem pagamento: entrega local imediata", area.x + 420, area.y + 12, kTextDim, 14);
    auto catalog = ctx.game->catalog();
    const int visible = std::max(1, (area.h - 92) / 32);
    const int maxOffset = std::max(0, static_cast<int>(catalog.size()) - visible);
    int offset = std::clamp(ctx.scrollOffset("vault"), 0, maxOffset);
    ctx.setScrollOffset("vault", offset);
    int y = area.y + 46;
    int drawn = 0;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < catalog.size() && drawn < visible; ++index) {
        if (y > area.y + area.h - 30) break;
        const auto& item = catalog[index];
        UiButton button;
        button.rect = {area.x + 14, y - 4, area.w - 28, 28};
        button.label = ctx.game->vault().describe(item);
        button.action = "grant";
        button.argument = item.sku;
        ctx.button(button.rect, button.label, false);
        ctx.addButton(button);
        y += 32;
        ++drawn;
    }
    ctx.scrollbar(area, offset, static_cast<int>(catalog.size()), visible);
    ctx.text("moedas " + std::to_string(ctx.game->coins()) + "   dinheiro " +
                 formatMoney(ctx.game->cash()) + "   VIP " + (ctx.game->vip() ? "sim" : "nao") +
                 "   agentes livres " + std::to_string(ctx.game->freeAgents()),
             area.x + 14, area.y + area.h - 26, kTextDim, 14);
}

} // namespace fcm::ui
