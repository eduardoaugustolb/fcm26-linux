// Tela de elenco: cartão de dinâmica do elenco e lista completa do squad.

#include <algorithm>
#include <string>

#include "screens.hpp"

namespace fcm::ui {
namespace {

constexpr const char* kHeaderSprite = "sprites/header_main_-_frame_256px.png";

void centeredText(UiContext& ctx, const std::string& value, int centerX, int y, Color color,
                  int size, bool bold = false) {
    const int x = centerX - ctx.textWidth(value, size) / 2;
    if (bold) {
        ctx.textBold(value, x, y, color, size);
    } else {
        ctx.text(value, x, y, color, size);
    }
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;

    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

} // namespace

void drawSquadScreen(UiContext& ctx, const SDL_Rect& area) {
    // Squad Dynamic: os anchors observados cobrem 32% da largura da tela de
    // referência. O resolvedRect da extração ficou corrompido pelo pai com
    // sizeDelta negativo; por isso o cartao usa a largura de ancora observada.
    constexpr int cardWidth = 168;
    constexpr int cardHeight = 46;
    const int cardX = area.x + (area.w - cardWidth) / 2;
    const int cardY = area.y + 4;
    const SDL_Rect card{cardX, cardY, cardWidth, cardHeight};

    if (ctx.spriteReady(kHeaderSprite)) {
        ctx.sprite(kHeaderSprite, card.x, card.y, card.w, card.h);
    } else {
        ctx.panel(card, kBar, kPanelBorder);
    }

    centeredText(ctx, "Squad Dynamic", card.x + card.w / 2, card.y + 4, kText, 12);
    centeredText(ctx, "Supportive", card.x + card.w / 2, card.y + 21, kText, 18, true);

    const auto& squad = ctx.game->squad();
    const int tableTop = area.y + 70;
    const int rowHeight = 32;
    const int tableBottom = area.y + area.h - 18;
    const int visible = std::max(1, (tableBottom - tableTop - 26) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(squad.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("squad"), 0, maxOffset);
    ctx.setScrollOffset("squad", offset);

    const int tableX = area.x + 24;
    const int nameX = tableX;
    const int positionX = tableX + 320;
    const int shirtX = tableX + 520;
    const int ovrX = tableX + 590;
    const int ageX = tableX + 680;
    const int contractX = tableX + 770;
    const int listedX = tableX + 930;

    ctx.text("Player", nameX, tableTop, kTextDim, 13);
    ctx.text("Position", positionX, tableTop, kTextDim, 13);
    ctx.text("#", shirtX, tableTop, kTextDim, 13);
    ctx.text("OVR", ovrX, tableTop, kTextDim, 13);
    ctx.text("Age", ageX, tableTop, kTextDim, 13);
    ctx.text("Contract Expiry", contractX, tableTop, kTextDim, 13);

    int y = tableTop + 26;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < squad.size() && y + rowHeight <= tableBottom; ++index, y += rowHeight) {
        const auto& player = squad[index];
        const bool selected = static_cast<int>(index) == ctx.selected("squad");
        const bool listed = ctx.game->market().isListed(player.id);
        const SDL_Rect row{tableX - 8, y - 4, area.w - 48, rowHeight - 2};
        if (selected) ctx.selectionBar(row);

        const Color nameColor = selected ? kAccent : kText;
        ctx.textBold(clippedText(ctx, player.name, 300, 15), nameX, y, nameColor, 15);
        ctx.text(clippedText(ctx, fcm::playerPositionName(player.finePosition), 190, 14),
                 positionX, y + 1, kTextDim, 14);
        ctx.text("#" + std::to_string(player.shirtNumber), shirtX, y + 1, kText, 14);
        ctx.textBold(std::to_string(player.rating), ovrX, y, selected ? kAccent : kText, 15);
        ctx.text(std::to_string(player.age), ageX, y + 1, kTextDim, 14);
        ctx.text(std::to_string(player.contractYear), contractX, y + 1, kTextDim, 14);
        if (listed) {
            ctx.text("Transfer Listed", listedX, y + 1, kGood, 13);
        }
    }

    ctx.scrollbar(area, offset, static_cast<int>(squad.size()), visible);
}

} // namespace fcm::ui
