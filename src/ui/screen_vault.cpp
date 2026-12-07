// Depósito de itens: entrega local imediata, sem pagamento e sem Google Play.
// A lógica (scroll, seleção e ação "grant") permanece igual; só o desenho foi
// refeito com os sprites reais do jogo.

#include <algorithm>
#include <string>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void enableBlend(UiContext& ctx);
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawTitle(UiContext& ctx, const std::string& value, int x, int y, Color color, int size);
int titleWidth(UiContext& ctx, const std::string& value, int size);
void drawTitleCentered(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                       int size);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawLightPanel(UiContext& ctx, const SDL_Rect& rect);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
void drawBlueButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
bool isHovered(const SDL_Rect& rect);
void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument);
} // namespace shellvis

namespace {

constexpr Color kVaultWhite{255, 255, 255};
constexpr Color kVaultMuted{198, 205, 216};
constexpr Color kVaultDark{32, 28, 24};

} // namespace

void drawVaultScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);

    // Cabeçalho com o frame real do jogo.
    const SDL_Rect header{area.x + 18, area.y + 10, area.w - 36, 62};
    shellvis::drawHeaderBand(ctx, header);
    shellvis::drawTitle(ctx, "DEPOSITO DE ITENS", header.x + 20, header.y + 16, kVaultWhite, 26);
    ctx.text("clique para receber - entrega local imediata", header.x + 20, header.y + 44,
             kVaultMuted, 14);
    if (ctx.spriteReady("sprites/home_icon__1_.png")) {
        ctx.sprite("sprites/home_icon__1_.png", header.x + header.w - 54, header.y + 9, 44, 44);
    }

    const SDL_Rect list{area.x + 18, area.y + 84, area.w - 36, area.h - 152};
    shellvis::drawPanel(ctx, list);

    auto catalog = ctx.game->catalog();
    const int visible = std::max(1, (list.h - 12) / 44);
    const int maxOffset = std::max(0, static_cast<int>(catalog.size()) - visible);
    int offset = std::clamp(ctx.scrollOffset("vault"), 0, maxOffset);
    ctx.setScrollOffset("vault", offset);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);

    int y = list.y + 6;
    int drawn = 0;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < catalog.size() && drawn < visible; ++index) {
        if (y > list.y + list.h - 40) break;
        const auto& item = catalog[index];
        UiButton button;
        button.rect = {list.x + 8, y, list.w - 16, 40};
        button.label = ctx.game->vault().describe(item);
        button.action = "grant";
        button.argument = item.sku;
        button.hovered = mouseX >= button.rect.x && mouseX < button.rect.x + button.rect.w &&
                         mouseY >= button.rect.y && mouseY < button.rect.y + button.rect.h;

        if (ctx.spriteReady("sprites/InputFieldBackground.png")) {
            ctx.sprite("sprites/InputFieldBackground.png", button.rect.x, button.rect.y,
                       button.rect.w, button.rect.h);
        } else {
            ctx.panel(button.rect, kPanelAlt, kPanelBorder);
        }
        if (button.hovered) {
            SDL_SetRenderDrawColor(ctx.renderer, 7, 122, 253, 120);
            SDL_RenderFillRect(ctx.renderer, &button.rect);
        }

        ctx.text(button.label, button.rect.x + 16, button.rect.y + 12, kVaultDark, 15);

        // Botão de recebimento desenhado com o sprite real (a linha inteira
        // continua sendo o alvo do clique).
        const SDL_Rect claim{button.rect.x + button.rect.w - 116, button.rect.y + 5, 108, 30};
        shellvis::drawButton(ctx, claim, "RECEBER", button.hovered);
        ctx.addButton(button);

        y += 44;
        ++drawn;
    }
    ctx.scrollbar(list, offset, static_cast<int>(catalog.size()), visible);

    const SDL_Rect footer{area.x + 18, area.y + area.h - 56, area.w - 36, 40};
    shellvis::drawPanel(ctx, footer);
    ctx.text("moedas " + std::to_string(ctx.game->coins()) + "   dinheiro " +
                 formatMoney(ctx.game->cash()) + "   VIP " + (ctx.game->vip() ? "sim" : "não") +
                 "   agentes livres " + std::to_string(ctx.game->freeAgents()),
             footer.x + 14, footer.y + 12, kVaultMuted, 14);
}

} // namespace fcm::ui
