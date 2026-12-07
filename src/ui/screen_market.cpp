// Transfers Main: lista de jogadores compráveis, histórico visual e abas de transferências.
// Somente transferências entre clubes: sem IAP, moedas pagas, VIP ou serviços externos.

#include <algorithm>
#include <string>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
} // namespace shellvis

namespace {

constexpr Color kSpecBlue{65, 92, 151};
constexpr Color kSpecHeaderBlue{19, 83, 171};
constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};

void fillAlpha(SDL_Renderer* renderer, const SDL_Rect& rect, Color color, Uint8 alpha) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(renderer, &rect);
}

void drawTintedSprite(UiContext& ctx, const char* path, const SDL_Rect& rect, Color tint,
                       Uint8 alpha) {
    ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
    fillAlpha(ctx.renderer, rect, tint, alpha);
}

void drawTab(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool active) {
    ctx.sprite("sprites/Square.png", rect.x, rect.y, rect.w, rect.h);
    if (active) fillAlpha(ctx.renderer, rect, kSpecHeaderBlue, 105);
    const int textSize = rect.w < 220 ? 11 : 12;
    const int textWidth = ctx.textWidth(label, textSize);
    ctx.textBold(label, rect.x + (rect.w - textWidth) / 2, rect.y + (rect.h - 16) / 2,
                 kSpecBlack, textSize);
}

} // namespace

void drawMarketScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);

    const int margin = std::max(24, area.w / 12);
    const int headerHeight = 58;
    const SDL_Rect header{margin, area.y + 10, area.w - margin * 2, headerHeight};
    drawTintedSprite(ctx, "sprites/gradientheaderRounded.png", header, kSpecHeaderBlue, 205);
    ctx.textBold("TRANSFER HISTORY", header.x + (header.w - ctx.textWidth("TRANSFER HISTORY", 27)) / 2,
                 header.y + 13, kSpecWhite, 27);

    const int pagerWidth = 132;
    const int pagerHeight = 42;
    const SDL_Rect pager{header.x + header.w - pagerWidth - 8, header.y + 8, pagerWidth,
                         pagerHeight};
    ctx.sprite("sprites/Square_9_.png", pager.x, pager.y, pager.w, pager.h);
    ctx.sprite("sprites/backarrow-normal.png", pager.x + 2, pager.y + 2, 38, 38);
    ctx.sprite("sprites/backarrow-normal.png", pager.x + pager.w - 40, pager.y + 2, 38, 38);
    ctx.textBold("-", pager.x + pager.w / 2 - ctx.textWidth("-", 22) / 2, pager.y + 9,
                 kSpecWhite, 22);

    const int tabsHeight = 132;
    const int summaryHeight = 72;
    const int listTop = header.y + header.h + 12;
    const int listBottom = area.y + area.h - tabsHeight - summaryHeight - 10;
    const int listHeight = std::max(96, listBottom - listTop);
    const SDL_Rect list{area.x + margin, listTop, area.w - margin * 2, listHeight};
    ctx.sprite("sprites/WhiteCard_Transparent90_.png", list.x, list.y, list.w, list.h);

    auto players = ctx.game->availablePlayers();

    // Janela de transferencias fechada: aviso no lugar da lista de compra.
    if (!ctx.game->transferWindowOpen()) {
        constexpr char kWindowWarning[] =
            "Transfer Market Unavailable\n \n You can only sign and register players from July to May";
        (void)kWindowWarning;
        const char* lines[] = {"Transfer Market Unavailable", " ",
                               "You can only sign and register players from July to May"};
        int lineY = list.y + list.h / 2 - 40;
        for (const char* line : lines) {
            const std::string text(line);
            const int textSize = line[0] == '\0' ? 12 : 18;
            ctx.textBold(text, list.x + (list.w - ctx.textWidth(text, textSize)) / 2, lineY,
                         kSpecWhite, textSize);
            lineY += textSize + 14;
        }
    }

    const int rowHeight = 52;
    const int visible = std::max(1, (list.h - 12) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(players.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("market"), 0, maxOffset);
    ctx.setScrollOffset("market", offset);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    int y = list.y + 6;
    for (std::size_t index = static_cast<std::size_t>(offset);
         ctx.game->transferWindowOpen() &&
         index < players.size() && y + rowHeight <= list.y + list.h; ++index, y += rowHeight) {
        const auto& player = players[index];
        const long fee = ctx.game->valuation(player.id);
        const bool affordable = fee <= ctx.game->cash();
        const SDL_Rect row{list.x + 6, y, list.w - 18, rowHeight - 4};
        const bool hovered = mouseX >= row.x && mouseX < row.x + row.w && mouseY >= row.y &&
                            mouseY < row.y + row.h;
        ctx.button(row, "", hovered, affordable);

        const int textLeft = row.x + 12;
        ctx.textBold(player.name, textLeft, row.y + 5, kSpecBlack, 16);
        std::string details = player.clubName;
        if (!player.position.empty()) {
            if (!details.empty()) details += "  |  ";
            details += player.position;
        }
        details += "  |  " + std::to_string(player.rating);
        details += "  |  " + std::to_string(player.age);
        ctx.text(details, textLeft, row.y + 27, kSpecBlack, 13);

        const std::string price = formatMoney(fee);
        ctx.textRight(price, row.x + row.w - 12, row.y + 16, affordable ? kGood : kBad, 17);

        UiButton button;
        button.rect = row;
        button.label = player.name;
        button.action = "buy";
        button.argument = std::to_string(player.id);
        button.playerId = player.id;
        button.hovered = hovered;
        ctx.addButton(button);
    }

    const SDL_Rect scrollArea{list.x, list.y - 44, list.w, list.h + 44};
    ctx.scrollbar(scrollArea, offset, static_cast<int>(players.size()), visible);

    const SDL_Rect summary{area.x + margin, area.y + area.h - tabsHeight - summaryHeight,
                           area.w - margin * 2, summaryHeight};
    ctx.sprite("sprites/Square_7_.png", summary.x, summary.y, summary.w, summary.h);
    ctx.textBold("Transfer Dealings", summary.x + 14, summary.y + 6, kSpecBlack, 17);

    const int columnWidth = (summary.w - 28) / 3;
    const char* labels[] = {"Transfers Out", "Transfer In", "Profit/Loss"};
    for (int column = 0; column < 3; ++column) {
        const int columnX = summary.x + 14 + column * columnWidth;
        ctx.text(labels[column], columnX, summary.y + 31, kSpecBlack, 13);
        ctx.textBold("£000,000", columnX, summary.y + 49, kSpecBlack, 14);
    }

    const SDL_Rect tabs{area.x + margin, area.y + area.h - tabsHeight, area.w - margin * 2,
                       tabsHeight};
    ctx.sprite("sprites/BlackTransparentGRAD.png", tabs.x, tabs.y, tabs.w, tabs.h);
    fillAlpha(ctx.renderer, tabs, kSpecBlack, 225);

    const int topTabWidth = (tabs.w - 12) / 2;
    drawTab(ctx, {tabs.x + 4, tabs.y + 4, topTabWidth, 58}, "SCOUT HUB", false);
    drawTab(ctx, {tabs.x + 8 + topTabWidth, tabs.y + 4, topTabWidth, 58},
            "VIEW SHORTLISTED PLAYERS", false);

    const int bottomTabWidth = (tabs.w - 16) / 3;
    drawTab(ctx, {tabs.x + 4, tabs.y + 66, bottomTabWidth, 60}, "LOAN OFFERS", false);
    drawTab(ctx, {tabs.x + 8 + bottomTabWidth, tabs.y + 66, bottomTabWidth, 60},
            "Transfer Market", true);
    drawTab(ctx, {tabs.x + 12 + bottomTabWidth * 2, tabs.y + 66, bottomTabWidth, 60},
            "Club Requests", false);
}

} // namespace fcm::ui
