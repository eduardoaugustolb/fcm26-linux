// Tela REWARDS.
//
// Layout Based no prefab "Rewards Screen" observado em
// analysis/ui/screens/rewards.json (referência Unity 524x1136). Os itens do
// Depósito são entregues localmente pela ação "grant", sem pagamento e sem
// serviços externos.

#include "screens.hpp"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <string>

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

constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecDarkText{34, 32, 32};
constexpr Color kSpecLightGray{243, 243, 243};
constexpr Color kSpecGray{190, 190, 190};
constexpr Color kSpecDarkGray{70, 70, 70};
constexpr Color kSpecAttendance{125, 125, 125};
constexpr Color kSpecResultRed{219, 0, 0};
constexpr Color kSpecHeaderBlue{43, 85, 166};
constexpr Color kSpecTweetBackground{11, 16, 29};

constexpr double kReferenceWidth = 524.0;
constexpr double kReferenceHeight = 1136.0;

int scaled(double value, double scale) {
    return std::max(1, static_cast<int>(std::lround(value * scale)));
}

SDL_Rect referenceRect(double x, double y, double width, double height, double scale,
                       int originX, int originY) {
    return {originX + scaled(x, scale), originY + scaled(y, scale), scaled(width, scale),
            scaled(height, scale)};
}

bool hoveredRect(int mouseX, int mouseY, const SDL_Rect& rect) {
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void drawSpriteIfReady(UiContext& ctx, const char* path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
}

void fill(UiContext& ctx, const SDL_Rect& rect, Color color, Uint8 alpha = 255) {
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawCentered(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size) {
    shellvis::drawTitle(ctx, value, rect.x + (rect.w - ctx.textWidth(value, size)) / 2,
                 rect.y + (rect.h - size) / 2, color, size);
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, bool hovered) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = hovered;
    ctx.addButton(button);
}

void drawFeedbackPanel(UiContext& ctx, double scale, int originX, int originY) {
    const SDL_Rect panel = referenceRect(38, 140, 448, 503, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/non-interactivebase-frame256px.png", panel);
    fill(ctx, panel, kSpecLightGray, 245);

    const SDL_Rect result = referenceRect(38, 140, 448, 102, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/gradientheader.png", result);
    fill(ctx, result, kSpecResultRed, 225);
    drawCentered(ctx, "DRAW!", result, kSpecWhite, scaled(64, scale));

    const SDL_Rect header = referenceRect(38, 242, 448, 36, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/gradientheader.png", header);
    fill(ctx, header, kSpecHeaderBlue, 230);

    const SDL_Rect tweet = referenceRect(38, 278, 448, 134, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/non-interactivebase-frame256px.png", tweet);
    fill(ctx, tweet, kSpecTweetBackground, 235);
    ctx.text("RELIEF FOR J.SCOTT AS IPSWICH WIN", tweet.x + scaled(36, scale),
             tweet.y + scaled(25, scale), kSpecDarkText, scaled(20, scale));

    const SDL_Rect rewards = referenceRect(38, 412, 448, 119, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/WhiteCard_Transparent90_.png", rewards);
    fill(ctx, rewards, kSpecGray, 235);

    const int tileWidth = rewards.w / 4;
    const char* labels[] = {"Coin image", "XP Reward", "Fans", "Board"};
    for (int index = 0; index < 4; ++index) {
        const SDL_Rect tile{rewards.x + index * tileWidth, rewards.y, tileWidth, rewards.h};
        drawSpriteIfReady(ctx, "sprites/Square_8_.png", tile);
        ctx.text(labels[index], tile.x + scaled(4, scale), tile.y + scaled(43, scale),
                 kSpecDarkText, scaled(13, scale));
    }

    const SDL_Rect footer = referenceRect(38, 531, 448, 112, scale, originX, originY);
    fill(ctx, footer, kSpecDarkGray, 245);
    shellvis::drawTitle(ctx, "Star Man", footer.x + scaled(12, scale), footer.y + scaled(8, scale),
                 kSpecBlack, scaled(24, scale));
    ctx.text("FT", footer.x + footer.w - scaled(24, scale), footer.y + scaled(8, scale),
             kSpecBlack, scaled(12, scale));
}

void drawDepositItems(UiContext& ctx, const SDL_Rect& listRect, double scale) {
    const auto catalog = ctx.game->catalog();
    const int rowHeight = scaled(52, scale);
    const int visible = std::max(1, listRect.h / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(catalog.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("rewards.deposit"), 0, maxOffset);
    ctx.setScrollOffset("rewards.deposit", offset);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const int claimWidth = scaled(72, scale);
    const int claimHeight = scaled(32, scale);

    int y = listRect.y;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < catalog.size() && y + rowHeight <= listRect.y + listRect.h; ++index, y += rowHeight) {
        const auto& item = catalog[index];
        const SDL_Rect row{listRect.x, y, listRect.w, rowHeight - scaled(4, scale)};
        drawSpriteIfReady(ctx, "sprites/Square_8_.png", row);

        const std::string description = ctx.game->vault().describe(item);
        ctx.text(description, row.x + scaled(12, scale), row.y + scaled(15, scale), kSpecDarkText,
                 scaled(13, scale));

        const SDL_Rect claim{row.x + row.w - claimWidth - scaled(8, scale),
                             row.y + (row.h - claimHeight) / 2, claimWidth, claimHeight};
        const bool hovered = hoveredRect(mouseX, mouseY, claim);
        ctx.button(claim, "CLAIM", hovered);
        addButton(ctx, claim, "CLAIM", "grant", item.sku, hovered);
    }

    ctx.scrollbar(listRect, offset, static_cast<int>(catalog.size()), visible);
}

void drawFooterButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                      const std::string& argument, double scale) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = hoveredRect(mouseX, mouseY, rect);
    drawSpriteIfReady(ctx, "sprites/Square.png", rect);
    if (hovered) ctx.selectionBar(rect);
    drawCentered(ctx, label, rect, kSpecDarkText, scaled(22, scale));
    addButton(ctx, rect, label, "tab", argument, hovered);
}

} // namespace

void drawRewardsScreen(UiContext& ctx, const SDL_Rect& area) {
    const double scale = std::min(area.w / kReferenceWidth, area.h / kReferenceHeight);
    const int contentWidth = scaled(kReferenceWidth, scale);
    const int contentHeight = scaled(kReferenceHeight, scale);
    const int originX = area.x + (area.w - contentWidth) / 2;
    const int originY = area.y + (area.h - contentHeight) / 2;

    const SDL_Rect background{originX, originY, contentWidth, contentHeight};
    shellvis::drawBackground(ctx, background);

    const SDL_Rect attendance =
        referenceRect(7, 100, 510, 30, scale, originX, originY);
    fill(ctx, attendance, kSpecAttendance, 255);

    drawFeedbackPanel(ctx, scale, originX, originY);

    const SDL_Rect list = referenceRect(38, 660, 448, 340, scale, originX, originY);
    drawSpriteIfReady(ctx, "sprites/WhiteCard_Transparent90_.png", list);
    drawDepositItems(ctx, list, scale);

    const std::string balances = "VIP " + std::string(ctx.game->vip() ? "sim" : "nao") +
                                 "   agentes livres " + std::to_string(ctx.game->freeAgents()) +
                                 "   moedas " + std::to_string(ctx.game->coins()) + "   dinheiro " +
                                 formatMoney(ctx.game->cash());
    ctx.text(balances, list.x + scaled(10, scale), list.y + list.h + scaled(5, scale),
             kSpecDarkText, scaled(11, scale));

    const int gap = scaled(4, scale);
    const int buttonWidth = (contentWidth - gap * 4) / 3;
    const SDL_Rect home{originX + gap, originY + contentHeight - scaled(90, scale), buttonWidth,
                        scaled(90, scale)};
    const SDL_Rect matchStats{home.x + buttonWidth + gap, home.y, buttonWidth, home.h};
    const SDL_Rect next{home.x + (buttonWidth + gap) * 2, home.y, buttonWidth, home.h};
    drawFooterButton(ctx, home, "Home", "main", scale);
    drawFooterButton(ctx, matchStats, "Match Stats", "match-stats", scale);
    drawFooterButton(ctx, next, "Continue", "main", scale);
}

} // namespace fcm::ui
