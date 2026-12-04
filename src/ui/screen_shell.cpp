// Shell da UI em retrato (524x1136, resolução de referência do original):
// barra superior com técnico/clube e navegação inferior com os ícones reais.

#include "screens.hpp"

namespace fcm::ui {

namespace {

struct NavEntry {
    const char* label;
    const char* icon;
    const char* id;
};

constexpr NavEntry kNavRow1[] = {
    {"Home", "sprites/home_icon__1_.png", "main"},
    {"Elenco", "sprites/squad_icon.png", "squad"},
    {"Transfer", "sprites/team_icon__2_.png", "market"},
    {"Treino", "sprites/Training_Icon.png", "training"},
    {"Calendário", "sprites/NewCalender.png", "calendar"},
};
constexpr NavEntry kNavRow2[] = {
    {"Táticas", "sprites/Tactics.png", "tactics"},
    {"Liga", "sprites/football-icon-53581.png", "league"},
    {"Copas", "sprites/FACupF.png", "cups"},
    {"Staff", "sprites/Staff2_Icon.png", "staff"},
    {"Finanças", "sprites/Dollar_Icon.png", "finance"},
};

constexpr int kNavHeight = 120;
constexpr int kNavRows = 2;

void drawNavRow(UiContext& ctx, const NavEntry* entries, int count, int y, int height,
                const std::string& activeId) {
    const int slot = kWindowWidth / count;
    for (int i = 0; i < count; ++i) {
        const SDL_Rect rect{i * slot, y, slot, height};
        const bool active = entries[i].id == activeId;
        if (active) {
            SDL_SetRenderDrawColor(ctx.renderer, kSelection.r, kSelection.g, kSelection.b, 255);
            SDL_RenderFillRect(ctx.renderer, &rect);
        }
        const int iconSize = 34;
        ctx.sprite(entries[i].icon, rect.x + (slot - iconSize) / 2, rect.y + 8, iconSize, iconSize);
        const std::string label = entries[i].label;
        ctx.text(label, rect.x + (slot - ctx.textWidth(label, 12)) / 2, rect.y + height - 22,
                 active ? kAccent : kTextDim, 12);
        UiButton button;
        button.rect = rect;
        button.label = label;
        button.action = "tab";
        button.argument = entries[i].id;
        ctx.addButton(button);
    }
}

} // namespace

void drawTopBar(UiContext& ctx) {
    SDL_Rect bar{0, 0, kWindowWidth, kTopBarHeight};
    SDL_SetRenderDrawColor(ctx.renderer, kBar.r, kBar.g, kBar.b, 255);
    SDL_RenderFillRect(ctx.renderer, &bar);

    // Linha 1: técnico (nome + cargo), como no "Manager name base" do original.
    const auto& league = ctx.game->league();
    const auto& user = league[static_cast<std::size_t>(ctx.game->userClub())];
    ctx.text(ctx.game->coachName(ctx.game->userClub()), 16, 10, kText, 17);
    ctx.text("Director of soccer", 16, 32, kTextDim, 13);
    if (ctx.spriteReady("sprites/FCM26logo.png")) {
        ctx.sprite("sprites/FCM26logo.png", kWindowWidth - 96, 8, 84, 30);
    }

    // Linha 2: clube + escudo (cores do uniforme) + data e saldo.
    ctx.kitStrip(16, 60, 20, 20, user.kitColors);
    ctx.text(user.name, 44, 60, kText, 15);
    const std::string date = ctx.game->nextRoundDate();
    if (!date.empty()) ctx.textRight(date, kWindowWidth - 16, 60, kTextDim, 13);
    ctx.textRight(formatMoney(ctx.game->cash()) + "  |  moedas " + std::to_string(ctx.game->coins()),
                  kWindowWidth - 16, 78, kTextDim, 13);
    SDL_Rect divider{0, kTopBarHeight - 2, kWindowWidth, 2};
    SDL_SetRenderDrawColor(ctx.renderer, kPanelBorder.r, kPanelBorder.g, kPanelBorder.b, 255);
    SDL_RenderFillRect(ctx.renderer, &divider);
}

void drawBottomBar(UiContext& ctx) {
    const std::string active = ctx.activeScreen.empty() ? "main" : ctx.activeScreen;
    SDL_Rect bar{0, kWindowHeight - kNavHeight, kWindowWidth, kNavHeight};
    SDL_SetRenderDrawColor(ctx.renderer, kBar.r, kBar.g, kBar.b, 255);
    SDL_RenderFillRect(ctx.renderer, &bar);
    const int rowHeight = kNavHeight / kNavRows;
    drawNavRow(ctx, kNavRow1, 5, kWindowHeight - kNavHeight, rowHeight, active);
    drawNavRow(ctx, kNavRow2, 5, kWindowHeight - kNavHeight + rowHeight, rowHeight, active);
    const std::string status = ctx.status.empty() ? ctx.game->nextOpponent() : ctx.status;
    ctx.text(status, 8, kWindowHeight - kNavHeight - 20, kAccent, 13);
}

} // namespace fcm::ui
