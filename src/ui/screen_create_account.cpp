// Tela CREATE ACCOUNT: criação local de conta, com escolha do clube inicial.
// Layout conforme analysis/ui/screens/create-account.json (referência 524x1136).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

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

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

// Cores observadas no prefab Unity.
constexpr Color kCard{0, 0, 0};
constexpr Color kHeaderTint{55, 55, 55};
constexpr Color kFieldText{50, 50, 50};
constexpr Color kFieldTextDim{110, 110, 110};
constexpr Color kButtonText{0, 0, 0};

// Retângulos lógicos observados no prefab (relativos à referência 524x1136).
constexpr int kCardX = 3;
constexpr int kCardY = 40;
constexpr int kCardW = 518;
constexpr int kCardH = 1050;

constexpr int kLogoX = 22;
constexpr int kLogoY = 78;
constexpr int kLogoW = 480;
constexpr int kLogoH = 120;

constexpr int kHeaderY = 238;
constexpr int kHeaderH = 56;

constexpr int kPromptY = 312;
constexpr int kErrorY = 750;

constexpr int kListX = 13;
constexpr int kListY = 372;
constexpr int kListW = 498;
constexpr int kListH = 350;
constexpr int kRowH = 60;

constexpr int kCreateButtonY = 900;
constexpr int kButtonH = 80;

constexpr const char* kSelectionKey = "create-account.club";
constexpr const char* kScrollKey = "create-account.clubs";

struct CreateAccountLayout {
    float scale{1.0f};
    int offsetX{0};
    int offsetY{0};

    int x(float value) const {
        return offsetX + static_cast<int>(std::lround(value * scale));
    }

    int y(float value) const {
        return offsetY + static_cast<int>(std::lround(value * scale));
    }

    int length(float value) const {
        return static_cast<int>(std::lround(value * scale));
    }

    int font(int value) const {
        return std::max(8, static_cast<int>(std::lround(value * scale)));
    }

    SDL_Rect rect(float x, float y, float w, float h) const {
        return SDL_Rect{this->x(x), this->y(y), length(w), length(h)};
    }
};

CreateAccountLayout makeLayout(const SDL_Rect& area) {
    CreateAccountLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const CreateAccountLayout& layout, float x, float y, float w,
              float h, Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const CreateAccountLayout& layout, float x,
                float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const CreateAccountLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int x = layout.x(centerX) -
                  (bold ? shellvis::titleWidth(ctx, value, layout.font(size))
                        : ctx.textWidth(value, layout.font(size))) / 2;
    if (bold) shellvis::drawTitle(ctx, value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void addButton(UiContext& ctx, const CreateAccountLayout& layout, float x, float y, float w,
               float h, const std::string& label, const std::string& action,
               const std::string& argument) {
    UiButton button;
    button.rect = layout.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

struct ClubEntry {
    const fcm::Club* club{nullptr};
    std::string coach;
    int players{0};
};

const fcm::Club* findClub(const std::vector<fcm::Club>& clubs, uint16_t id) {
    const auto found = std::find_if(clubs.begin(), clubs.end(),
                                     [id](const fcm::Club& club) { return club.id == id; });
    return found == clubs.end() ? nullptr : &*found;
}

// O índice usado por coachName() é o índice do clube na liga da carreira atual.
std::string coachForClub(const fcm::Game& game, const fcm::Club& club) {
    const auto& league = game.league();
    for (std::size_t i = 0; i < league.size(); ++i) {
        if (league[i].id == club.id) return game.coachName(static_cast<int>(i));
    }
    return "—";
}

int squadSizeFor(const fcm::Game& game, const fcm::Club& club) {
    const auto& league = game.league();
    const int userClub = game.userClub();
    if (userClub >= 0 && userClub < static_cast<int>(league.size()) &&
        league[static_cast<std::size_t>(userClub)].id == club.id) {
        return static_cast<int>(game.squad().size());
    }
    return static_cast<int>(club.players.size());
}

std::vector<ClubEntry> collectClubs(const fcm::Game& game) {
    std::vector<ClubEntry> entries;
    entries.reserve(game.selectableClubs().size());
    for (uint16_t id : game.selectableClubs()) {
        const fcm::Club* club = findClub(game.clubs(), id);
        if (!club) continue;
        entries.push_back(ClubEntry{club, coachForClub(game, *club), squadSizeFor(game, *club)});
    }
    return entries;
}

void drawCard(UiContext& ctx, const CreateAccountLayout& layout, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    shellvis::drawPanel(ctx, layout.rect(kCardX, kCardY, kCardW, kCardH));
    drawSprite(ctx, "sprites/FCM26logo.png", layout, kLogoX, kLogoY, kLogoW, kLogoH);
}

void drawHeader(UiContext& ctx, const CreateAccountLayout& layout, bool choosingClub) {
    shellvis::drawHeaderBand(ctx, layout.rect(kCardX, kHeaderY, kCardW, kHeaderH));
    const bool pt = ctx.game->language() == "pt";
    const char* heading = choosingClub ? (pt ? "ESCOLHA SEU CLUBE" : "CHOOSE YOUR CLUB")
                                      : (pt ? "CRIAR CONTA" : "CREATE ACCOUNT");
    drawCentered(ctx, layout, heading, 262, kHeaderY + 14, kText, 28, true);
    if (!choosingClub) {
        drawCentered(ctx, layout,
                     pt ? "Informe seu e-mail e senha"
                        : "Enter Your Email Address And Password",
                     262, kPromptY, kText, 18);
        drawCentered(ctx, layout, pt ? "Endereço de e-mail" : "Email Address",
                     262, kPromptY + 32, kFieldTextDim, 14);
    }
}

void drawClubList(UiContext& ctx, const CreateAccountLayout& layout,
                   const std::vector<ClubEntry>& clubs, int selected, bool choosingClub) {
    const int visible = std::max(1, kListH / kRowH);
    const int maxOffset = std::max(0, static_cast<int>(clubs.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(kScrollKey), 0, maxOffset);
    ctx.setScrollOffset(kScrollKey, offset);

    if (clubs.empty()) {
        fillRect(ctx, layout, kListX, kListY, kListW, 100, kPanel);
        drawCentered(ctx, layout, ctx.game->language() == "pt" ? "Nenhum clube disponível" : "No clubs available", 262, kListY + 38, kTextDim, 18);
        return;
    }

    for (int i = offset; i < static_cast<int>(clubs.size()); ++i) {
        const float y = kListY + static_cast<float>(i - offset) * kRowH;
        if (y + kRowH > kListY + kListH) break;

        const ClubEntry& entry = clubs[static_cast<std::size_t>(i)];
        const bool isSelected = i == selected;
        if (choosingClub) {
            ctx.panel(layout.rect(kListX, y, kListW, kRowH - 4),
                      isSelected ? kSelection : kPanelAlt, isSelected ? kAccent : kPanelBorder);
        } else {
            drawSprite(ctx, "sprites/InputFieldBackground.png", layout, kListX, y, kListW, kRowH - 4);
        }
        if (isSelected) {
            drawSprite(ctx, "sprites/tick.png", layout, kListX + kListW - 30, y + 10, 22, 22);
        }

        shellvis::drawTitle(ctx, entry.club->name, layout.x(kListX + 16),
                            layout.y(y + (choosingClub ? 17 : 6)),
                            choosingClub ? kText : kFieldText, layout.font(18));
        if (!choosingClub) {
            ctx.text(entry.coach, layout.x(kListX + 16), layout.y(y + 28), kFieldTextDim,
                     layout.font(12));
            ctx.textRight("Nation ID: " + std::to_string(entry.club->nationId),
                          layout.x(kListX + kListW - 12), layout.y(y + 8), kFieldTextDim,
                          layout.font(11));
            ctx.textRight(std::to_string(entry.players) + " players",
                          layout.x(kListX + kListW - 12), layout.y(y + 28), kFieldTextDim,
                          layout.font(11));
        }

        addButton(ctx, layout, kListX, y, kListW, kRowH - 4, entry.club->name, "account-club",
                  std::to_string(i));
    }

    ctx.scrollbar(layout.rect(kListX, kListY, kListW, kListH), offset,
                  static_cast<int>(clubs.size()), visible);
}

void drawError(UiContext& ctx, const CreateAccountLayout& layout) {
    if (ctx.status.empty()) return;
    drawCentered(ctx, layout, "Passwords don't match", 262, kErrorY, kBad, 20);
}

void drawChoosingClubDesktop(UiContext& ctx, const SDL_Rect& area,
                             const std::vector<ClubEntry>& clubs, int selected) {
    shellvis::drawBackground(ctx, area);
    const bool pt = ctx.game->language() == "pt";
    const int margin = std::max(28, area.w / 14);
    const int headerHeight = 64;
    const int footerHeight = 72;
    const SDL_Rect header{area.x + margin, area.y + 18, area.w - margin * 2, headerHeight};
    ctx.card(header, true);
    const std::string title = pt ? "ESCOLHA SEU CLUBE" : "CHOOSE YOUR CLUB";
    ctx.textBold(title, header.x + 20, header.y + 18, kText, 24);

    const int gap = 20;
    const int listWidth = (area.w - margin * 2 - gap) * 55 / 100;
    const int detailWidth = area.w - margin * 2 - gap - listWidth;
    const int contentTop = header.y + header.h + gap;
    const int contentBottom = area.y + area.h - footerHeight - gap;
    const SDL_Rect list{area.x + margin, contentTop, listWidth, contentBottom - contentTop};
    const SDL_Rect detail{list.x + list.w + gap, contentTop, detailWidth, contentBottom - contentTop};
    ctx.card(list);
    ctx.card(detail, true);

    const int rowHeight = 48;
    const int visible = std::max(1, (list.h - 16) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(clubs.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(kScrollKey), 0, maxOffset);
    ctx.setScrollOffset(kScrollKey, offset);
    if (clubs.empty()) {
        ctx.text(pt ? "Nenhum clube disponível" : "No clubs available", list.x + 18,
                 list.y + 24, kTextDim, 14);
    }
    for (int i = offset; i < static_cast<int>(clubs.size()); ++i) {
        const int y = list.y + 8 + (i - offset) * rowHeight;
        if (y + rowHeight > list.y + list.h - 8) break;
        const SDL_Rect row{list.x + 8, y, list.w - 16, rowHeight - 4};
        const bool isSelected = i == selected;
        ctx.card(row, isSelected);
        if (isSelected) {
            SDL_SetRenderDrawColor(ctx.renderer, kAccent.r, kAccent.g, kAccent.b, 255);
            SDL_Rect marker{row.x, row.y, 3, row.h};
            SDL_RenderFillRect(ctx.renderer, &marker);
        }
        ctx.textBold(clubs[static_cast<std::size_t>(i)].club->name, row.x + 14, row.y + 8,
                     isSelected ? kText : kTextDim, 15);
        ctx.textRight(std::to_string(clubs[static_cast<std::size_t>(i)].players) + " jogadores",
                      row.x + row.w - 14, row.y + 12, kTextDim, 11);
        UiButton button{row, clubs[static_cast<std::size_t>(i)].club->name, "account-club",
                        std::to_string(i), -1, shellvis::isHovered(row)};
        ctx.addButton(button);
    }
    ctx.scrollbar(SDL_Rect{list.x, list.y, list.w - 10, list.h}, offset,
                  static_cast<int>(clubs.size()), visible);

    if (selected >= 0 && selected < static_cast<int>(clubs.size())) {
        const ClubEntry& entry = clubs[static_cast<std::size_t>(selected)];
        const int rating = entry.players == 0 ? 0 : [&] {
            int total = 0;
            for (const fcm::Player& player : entry.club->players) total += player.rating;
            return total / entry.players;
        }();
        ctx.textBold(entry.club->name, detail.x + 24, detail.y + 28, kText, 22);
        ctx.kitStrip(detail.x + 24, detail.y + 70, 66, 46, entry.club->kitColors);
        ctx.text(pt ? "Técnico" : "Manager", detail.x + 110, detail.y + 74, kTextDim, 11);
        ctx.text(entry.coach, detail.x + 110, detail.y + 92, kText, 14);
        ctx.text(pt ? "Estádio" : "Stadium", detail.x + 24, detail.y + 144, kTextDim, 11);
        ctx.text(entry.club->stadium, detail.x + 24, detail.y + 162, kText, 14);
        ctx.text(pt ? "Liga" : "League", detail.x + 24, detail.y + 202, kTextDim, 11);
        ctx.text(pt ? "Campeonato nacional" : "National league", detail.x + 24,
                 detail.y + 220, kText, 14);
        ctx.text(pt ? "Força do elenco" : "Squad strength", detail.x + 24,
                 detail.y + 270, kTextDim, 11);
        ctx.textBold(std::to_string(rating), detail.x + 24, detail.y + 290, kAccent, 24);
        ctx.text(pt ? "Efetivo" : "Squad size", detail.x + 150, detail.y + 270,
                 kTextDim, 11);
        ctx.textBold(std::to_string(entry.players), detail.x + 150, detail.y + 290, kText, 24);
    }

    const SDL_Rect action{area.x + margin, area.y + area.h - footerHeight,
                          area.w - margin * 2, footerHeight - 12};
    ctx.button(action, pt ? "INICIAR CARREIRA" : "START CAREER", shellvis::isHovered(action),
               !clubs.empty(), ButtonStyle::Primary);
    UiButton button{action, pt ? "INICIAR CARREIRA" : "START CAREER", "account-create",
                    std::to_string(selected), -1, shellvis::isHovered(action)};
    ctx.addButton(button);
}

void drawActions(UiContext& ctx, const CreateAccountLayout& layout, int selected, bool choosingClub) {
    const SDL_Rect createRect = layout.rect(kListX, kCreateButtonY, kListW, kButtonH);
    const bool pt = ctx.game->language() == "pt";
    const char* label = choosingClub ? (pt ? "INICIAR CARREIRA" : "START CAREER")
                                    : (pt ? "CRIAR CONTA" : "CREATE ACCOUNT");
    shellvis::drawButton(ctx, createRect, label, shellvis::isHovered(createRect));
    addButton(ctx, layout, kListX, kCreateButtonY, kListW, kButtonH, label,
              "account-create", std::to_string(selected));

    if (choosingClub) return;

    const float backY = kCreateButtonY + kButtonH + 30;
    const SDL_Rect backRect = layout.rect(kListX, backY, kListW, kButtonH);
    shellvis::drawButton(ctx, backRect, "BACK", shellvis::isHovered(backRect));
    drawSprite(ctx, "sprites/backarrow-normal.png", layout, kListX + 16, backY + 18, 40, 40);
    addButton(ctx, layout, kListX, backY, kListW, kButtonH, "BACK", "tab", "main");
}

} // namespace

void drawCreateAccountScreen(UiContext& ctx, const SDL_Rect& area, bool choosingClub) {
    if (!ctx.game) return;

    const std::vector<ClubEntry> clubs = collectClubs(*ctx.game);
    int selected = ctx.selected(kSelectionKey);
    if (selected < 0 || selected >= static_cast<int>(clubs.size())) selected = 0;
    ctx.setSelected(kSelectionKey, selected);

    if (choosingClub) {
        drawChoosingClubDesktop(ctx, area, clubs, selected);
        return;
    }

    const CreateAccountLayout layout = makeLayout(area);
    drawCard(ctx, layout, area);
    drawHeader(ctx, layout, choosingClub);
    drawClubList(ctx, layout, clubs, selected, choosingClub);
    drawError(ctx, layout);
    drawActions(ctx, layout, selected, choosingClub);
}

} // namespace fcm::ui
