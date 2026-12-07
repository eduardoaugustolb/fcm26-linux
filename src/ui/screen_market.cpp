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

void drawTab(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool active) {
    ctx.card(rect, active);
    if (active) {
        SDL_SetRenderDrawColor(ctx.renderer, kAccent.r, kAccent.g, kAccent.b, 255);
        SDL_Rect marker{rect.x, rect.y, rect.w, 3};
        SDL_RenderFillRect(ctx.renderer, &marker);
    }
    const int textSize = rect.w < 220 ? 11 : 12;
    const int textWidth = ctx.textWidth(label, textSize);
    ctx.textBold(label, rect.x + (rect.w - textWidth) / 2, rect.y + (rect.h - 16) / 2,
                 active ? kText : kTextDim, textSize);
}

} // namespace

void drawMarketScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const bool pt = ctx.game->language() == "pt";
    const auto label = [pt](const char* portuguese, const char* english) {
        return pt ? portuguese : english;
    };

    const int margin = std::max(24, area.w / 12);
    const int headerHeight = 58;
    const SDL_Rect header{margin, area.y + 10, area.w - margin * 2, headerHeight};
    ctx.card(header, true);
    const std::string pageTitle = label("MERCADO DE TRANSFERÊNCIAS", "TRANSFER MARKET");
    ctx.textBold(pageTitle, header.x + (header.w - ctx.textWidth(pageTitle, 24)) / 2,
                 header.y + 16, kText, 24);

    const int pagerWidth = 132;
    const int pagerHeight = 42;
    const SDL_Rect pager{header.x + header.w - pagerWidth - 8, header.y + 8, pagerWidth,
                         pagerHeight};
    ctx.sprite("sprites/Square_9_.png", pager.x, pager.y, pager.w, pager.h);
    ctx.sprite("sprites/backarrow-normal.png", pager.x + 2, pager.y + 2, 38, 38);
    ctx.sprite("sprites/backarrow-normal.png", pager.x + pager.w - 40, pager.y + 2, 38, 38);
    ctx.textBold("-", pager.x + pager.w / 2 - ctx.textWidth("-", 22) / 2, pager.y + 9,
                 kText, 22);

    const int tabsHeight = 132;
    const int summaryHeight = 72;
    const int listTop = header.y + header.h + 12;
    const int listBottom = area.y + area.h - tabsHeight - summaryHeight - 10;
    const int listHeight = std::max(96, listBottom - listTop);
    const SDL_Rect list{area.x + margin, listTop, area.w - margin * 2, listHeight};
    ctx.card(list);

    auto players = ctx.game->availablePlayers();

    // Janela de transferencias fechada: aviso no lugar da lista de compra.
    if (!ctx.game->transferWindowOpen()) {
        const std::string title = label("Mercado de transferências indisponível",
                                        "Transfer market unavailable");
        const std::string detail = label("Você pode assinar e registrar jogadores de julho a maio.",
                                         "You can only sign and register players from July to May");
        ctx.textBold(title, list.x + (list.w - ctx.textWidth(title, 18)) / 2,
                     list.y + list.h / 2 - 28, kText, 18);
        ctx.text(detail, list.x + (list.w - ctx.textWidth(detail, 13)) / 2,
                 list.y + list.h / 2, kTextDim, 13);
    }

    const int rowHeight = 44;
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
        ctx.card(row, hovered);
        if (hovered) {
            SDL_SetRenderDrawColor(ctx.renderer, kAccent.r, kAccent.g, kAccent.b, 255);
            SDL_Rect marker{row.x, row.y, 3, row.h};
            SDL_RenderFillRect(ctx.renderer, &marker);
        }

        const int textLeft = row.x + 12;
        ctx.textBold(player.name, textLeft, row.y + 3, kText, 15);
        std::string details = player.clubName;
        if (!player.position.empty()) {
            if (!details.empty()) details += "  |  ";
            details += player.position;
        }
        details += label("  |  OVR ", "  |  OVR ");
        details += std::to_string(player.rating);
        details += label("  |  Idade ", "  |  Age ");
        details += std::to_string(player.age);
        ctx.text(details, textLeft, row.y + 22, kTextDim, 12);

        const std::string price = formatMoney(fee);
        ctx.textRight(price, row.x + row.w - 12, row.y + 13, affordable ? kGood : kBad, 15);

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
    ctx.card(summary, true);
    ctx.textBold(label("NEGÓCIOS DE TRANSFERÊNCIAS", "TRANSFER DEALINGS"), summary.x + 14,
                 summary.y + 6, kText, 15);

    const int columnWidth = (summary.w - 28) / 3;
    const char* labels[] = {label("Saídas", "Transfers out"), label("Entradas", "Transfers in"),
                            label("Lucro/Prejuízo", "Profit/loss")};
    for (int column = 0; column < 3; ++column) {
        const int columnX = summary.x + 14 + column * columnWidth;
        ctx.text(labels[column], columnX, summary.y + 29, kTextDim, 12);
        ctx.textBold("£000,000", columnX, summary.y + 46, kText, 13);
    }

    const SDL_Rect tabs{area.x + margin, area.y + area.h - tabsHeight, area.w - margin * 2,
                       tabsHeight};
    ctx.card(tabs, true);

    const int topTabWidth = (tabs.w - 12) / 2;
    drawTab(ctx, {tabs.x + 4, tabs.y + 4, topTabWidth, 58}, label("CENTRAL DE OBSERVADORES", "SCOUT HUB"), false);
    drawTab(ctx, {tabs.x + 8 + topTabWidth, tabs.y + 4, topTabWidth, 58},
            label("VER LISTA DE OBSERVADOS", "VIEW SHORTLISTED PLAYERS"), false);

    const int bottomTabWidth = (tabs.w - 16) / 3;
    drawTab(ctx, {tabs.x + 4, tabs.y + 66, bottomTabWidth, 60}, label("EMPRÉSTIMOS", "LOAN OFFERS"), false);
    drawTab(ctx, {tabs.x + 8 + bottomTabWidth, tabs.y + 66, bottomTabWidth, 60},
            label("Mercado de transferências", "Transfer market"), true);
    drawTab(ctx, {tabs.x + 12 + bottomTabWidth * 2, tabs.y + 66, bottomTabWidth, 60},
            label("PEDIDOS DOS CLUBES", "CLUB REQUESTS"), false);
}

} // namespace fcm::ui
