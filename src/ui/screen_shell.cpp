// Shell da UI: barra superior com técnico/clube e navegação inferior com os
// ícones reais do jogo.
//
// Este arquivo também concentra os helpers visuais compartilhados pelas telas
// de shell/entrada (namespace fcm::ui::shellvis): fundo real, painéis,
// cabeçalhos, botões e a fonte de display do original.

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {

void enableBlend(UiContext& ctx) {
    SDL_SetRenderDrawBlendMode(ctx.renderer, SDL_BLENDMODE_BLEND);
}

void drawBackground(UiContext& ctx, const SDL_Rect& area) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/Background.png")) {
        ctx.sprite("sprites/Background.png", area.x, area.y, area.w, area.h);
    }
    if (ctx.spriteReady("sprites/gradsquaretop-bot.png")) {
        ctx.sprite("sprites/gradsquaretop-bot.png", area.x, area.y, area.w, area.h);
    }
    // Véu escuro para manter a leitura do texto sobre o fundo real do jogo.
    SDL_SetRenderDrawColor(ctx.renderer, 9, 13, 21, 214);
    SDL_RenderFillRect(ctx.renderer, &area);
}

void drawTitle(UiContext& ctx, const std::string& value, int x, int y, Color color, int size) {
    ctx.textBold(value, x, y, color, size);
}

int titleWidth(UiContext& ctx, const std::string& value, int size) {
    return ctx.fontBold ? ctx.fontBold->width(value, size) : ctx.textWidth(value, size);
}

void drawTitleCentered(UiContext& ctx, const std::string& value, const SDL_Rect& rect,
                       Color color, int size) {
    const int x = rect.x + (rect.w - titleWidth(ctx, value, size)) / 2;
    const int y = rect.y + (rect.h - size) / 2;
    drawTitle(ctx, value, x, y, color, size);
}

// Painel escuro do original (Square_9_ + véu) para conteúdo sobre fundo claro.
void drawPanel(UiContext& ctx, const SDL_Rect& rect) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/Square_9_.png")) {
        ctx.sprite("sprites/Square_9_.png", rect.x, rect.y, rect.w, rect.h);
        SDL_SetRenderDrawColor(ctx.renderer, 6, 16, 26, 150);
        SDL_RenderFillRect(ctx.renderer, &rect);
    } else {
        ctx.panel(rect, kPanel, kPanelBorder);
    }
}

// Cartão claro do original (WhiteCard_Transparent90_) para textos escuros.
void drawLightPanel(UiContext& ctx, const SDL_Rect& rect) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/WhiteCard_Transparent90_.png")) {
        ctx.sprite("sprites/WhiteCard_Transparent90_.png", rect.x, rect.y, rect.w, rect.h);
    } else {
        ctx.panel(rect, kText, kPanelBorder);
    }
}

// Faixa de cabeçalho do original (header_main_-_frame_256px).
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/header_main_-_frame_256px.png")) {
        ctx.sprite("sprites/header_main_-_frame_256px.png", rect.x, rect.y, rect.w, rect.h);
    } else {
        ctx.panel(rect, kBar, kPanelBorder);
    }
}

Color specDarkText() {
    Color color{};
    parseHexColor("201A12", color);
    return color;
}

// Botão do original: normal amarelo (button-h100---normal), hover clareado
// pela sobreposição real do próprio jogo.
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/button-h100---normal.png")) {
        ctx.sprite("sprites/button-h100---normal.png", rect.x, rect.y, rect.w, rect.h);
        if (hovered && ctx.spriteReady("sprites/WhiteCard_Transparent70_.png")) {
            ctx.sprite("sprites/WhiteCard_Transparent70_.png", rect.x, rect.y, rect.w, rect.h);
        }
    } else {
        ctx.button(rect, label, hovered);
    }
    drawTitleCentered(ctx, label, rect, specDarkText(), 18);
}

// Botão azul do original (Square_3_), com texto claro.
void drawBlueButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered) {
    enableBlend(ctx);
    if (ctx.spriteReady("sprites/Square_3_.png")) {
        ctx.sprite("sprites/Square_3_.png", rect.x, rect.y, rect.w, rect.h);
        if (hovered && ctx.spriteReady("sprites/WhiteCard_Transparent70_.png")) {
            ctx.sprite("sprites/WhiteCard_Transparent70_.png", rect.x, rect.y, rect.w, rect.h);
        }
    } else {
        ctx.button(rect, label, hovered);
    }
    drawTitleCentered(ctx, label, rect, kText, 18);
}

bool isHovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = isHovered(rect);
    ctx.addButton(button);
}

} // namespace shellvis

namespace {

struct NavEntry {
    const char* portuguese;
    const char* english;
    const char* icon;
    const char* id;
};

constexpr NavEntry kNavRow1[] = {
    {"Início", "Home", "sprites/home_icon__1_.png", "main"},
    {"Elenco", "Squad", "sprites/squad_icon.png", "squad"},
    {"Transferências", "Transfers", "sprites/team_icon__2_.png", "market"},
    {"Treino", "Training", "sprites/Training_Icon.png", "training"},
    {"Calendário", "Calendar", "sprites/NewCalender.png", "calendar"},
};
constexpr NavEntry kNavRow2[] = {
    {"Táticas", "Tactics", "sprites/Tactics.png", "tactics"},
    {"Liga", "League", "sprites/football-icon-53581.png", "league"},
    {"Copas", "Cups", "sprites/FACupF.png", "cups"},
    {"Comissão", "Staff", "sprites/Staff2_Icon.png", "staff"},
    {"Finanças", "Finances", "sprites/Dollar_Icon.png", "finance"},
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
            if (ctx.spriteReady("sprites/gradientheaderRounded.png")) {
                ctx.sprite("sprites/gradientheaderRounded.png", rect.x + 8, rect.y + 4,
                           rect.w - 16, height - 8);
                SDL_SetRenderDrawColor(ctx.renderer, 7, 25, 37, 170);
                SDL_RenderFillRect(ctx.renderer, &rect);
            } else {
                SDL_SetRenderDrawColor(ctx.renderer, kSelection.r, kSelection.g, kSelection.b, 255);
                SDL_RenderFillRect(ctx.renderer, &rect);
            }
        }
        const int iconSize = 34;
        if (ctx.spriteReady(entries[i].icon)) {
            ctx.sprite(entries[i].icon, rect.x + (slot - iconSize) / 2, rect.y + 8, iconSize,
                       iconSize);
        }
        const std::string label = ctx.game->language() == "pt" ? entries[i].portuguese : entries[i].english;
        ctx.text(label, rect.x + (slot - ctx.textWidth(label, 12)) / 2, rect.y + height - 22,
                 active ? kAccent : kTextDim, 12);
        UiButton button;
        button.rect = rect;
        button.label = label;
        button.action = "tab";
        button.argument = entries[i].id;
        button.hovered = shellvis::isHovered(rect);
        ctx.addButton(button);
    }
}

} // namespace

void drawTopBar(UiContext& ctx) {
    shellvis::enableBlend(ctx);

    // Fundo real do jogo cobrindo a janela inteira.
    if (ctx.spriteReady("sprites/Background.png")) {
        ctx.sprite("sprites/Background.png", 0, 0, kWindowWidth, kWindowHeight);
    }

    SDL_Rect bar{0, 0, kWindowWidth, kTopBarHeight};
    if (ctx.spriteReady("sprites/header_main_-_frame_256px.png")) {
        ctx.sprite("sprites/header_main_-_frame_256px.png", bar.x, bar.y, bar.w, bar.h);
    } else {
        ctx.panel(bar, kBar, kPanelBorder);
    }
    SDL_SetRenderDrawColor(ctx.renderer, 4, 12, 22, 150);
    SDL_RenderFillRect(ctx.renderer, &bar);

    // Botão Home no canto, com o sprite real do jogo.
    const SDL_Rect homeRect{8, 8, 52, 52};
    if (ctx.spriteReady("sprites/Button_blank.png")) {
        ctx.sprite("sprites/Button_blank.png", homeRect.x, homeRect.y, homeRect.w, homeRect.h);
    }
    if (ctx.spriteReady("sprites/Home_Btn.png")) {
        ctx.sprite("sprites/Home_Btn.png", homeRect.x + 10, homeRect.y + 10, 32, 32);
    }
    shellvis::addButton(ctx, homeRect, "Home", "tab", "main");

    // Linha 1: técnico (nome + cargo), como no "Manager name base" do original.
    const auto& league = ctx.game->league();
    const auto& user = league[static_cast<std::size_t>(ctx.game->userClub())];
    ctx.text(ctx.game->coachName(ctx.game->userClub()), 72, 10, kText, 17);
    ctx.text(ctx.game->language() == "pt" ? "Diretor de futebol" : "Director of soccer", 72, 32, kTextDim, 13);
    if (ctx.spriteReady("sprites/FCM26logo.png")) {
        ctx.sprite("sprites/FCM26logo.png", kWindowWidth - 156, 8, 140, 40);
    }

    // Linha 2: clube + escudo (cores do uniforme) + data e saldo.
    ctx.kitStrip(72, 60, 20, 20, user.kitColors);
    ctx.text(user.name, 100, 60, kText, 15);
    const std::string date = ctx.game->nextRoundDate();
    if (!date.empty()) ctx.textRight(date, kWindowWidth - 16, 60, kTextDim, 13);
    ctx.textRight(formatMoney(ctx.game->cash()) + (ctx.game->language() == "pt" ? "  |  moedas " : "  |  coins ") + std::to_string(ctx.game->coins()),
                  kWindowWidth - 16, 78, kTextDim, 13);
    SDL_Rect divider{0, kTopBarHeight - 2, kWindowWidth, 2};
    SDL_SetRenderDrawColor(ctx.renderer, kPanelBorder.r, kPanelBorder.g, kPanelBorder.b, 255);
    SDL_RenderFillRect(ctx.renderer, &divider);
}

void drawBottomBar(UiContext& ctx) {
    shellvis::enableBlend(ctx);
    const std::string active = ctx.activeScreen.empty() ? "main" : ctx.activeScreen;
    SDL_Rect bar{0, kWindowHeight - kNavHeight, kWindowWidth, kNavHeight};
    if (ctx.spriteReady("sprites/Square_9_.png")) {
        ctx.sprite("sprites/Square_9_.png", bar.x, bar.y, bar.w, bar.h);
    } else {
        ctx.panel(bar, kBar, kPanelBorder);
    }
    SDL_SetRenderDrawColor(ctx.renderer, 4, 12, 22, 120);
    SDL_RenderFillRect(ctx.renderer, &bar);

    const int rowHeight = kNavHeight / kNavRows;
    drawNavRow(ctx, kNavRow1, 5, kWindowHeight - kNavHeight, rowHeight, active);
    drawNavRow(ctx, kNavRow2, 5, kWindowHeight - kNavHeight + rowHeight, rowHeight, active);
    const std::string status = ctx.status.empty() ? ctx.game->nextOpponent() : ctx.status;
    ctx.text(status, 8, kWindowHeight - kNavHeight - 20, kAccent, 13);
}

} // namespace fcm::ui
