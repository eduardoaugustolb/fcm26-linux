// Tela CREATE ACCOUNT: criação local de conta, com escolha do clube inicial.
// Layout conforme analysis/ui/screens/create-account.json (referência 524x1136).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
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
    const int x = layout.x(centerX) - ctx.textWidth(value, layout.font(size)) / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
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

void drawCard(UiContext& ctx, const CreateAccountLayout& layout) {
    fillRect(ctx, layout, 0, 0, kLogicalWidth, kLogicalHeight, kBackground);
    fillRect(ctx, layout, kCardX, kCardY, kCardW, kCardH, kCard);
    drawSprite(ctx, "sprites/FCM26logo.png", layout, kLogoX, kLogoY, kLogoW, kLogoH);
}

void drawHeader(UiContext& ctx, const CreateAccountLayout& layout) {
    fillRect(ctx, layout, kCardX, kHeaderY, kCardW, kHeaderH, kHeaderTint);
    drawSprite(ctx, "sprites/header_main_-_frame_256px.png", layout, kCardX, kHeaderY, kCardW,
               kHeaderH);
    drawCentered(ctx, layout, "CREATE ACCOUNT", 262, kHeaderY + 14, kText, 28, true);
    drawCentered(ctx, layout, "Enter Your Email Address And Password", 262, kPromptY, kText, 18);
}

void drawClubList(UiContext& ctx, const CreateAccountLayout& layout,
                   const std::vector<ClubEntry>& clubs, int selected) {
    const int visible = std::max(1, kListH / kRowH);
    const int maxOffset = std::max(0, static_cast<int>(clubs.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(kScrollKey), 0, maxOffset);
    ctx.setScrollOffset(kScrollKey, offset);

    if (clubs.empty()) {
        fillRect(ctx, layout, kListX, kListY, kListW, 100, kPanel);
        drawCentered(ctx, layout, "No clubs available", 262, kListY + 38, kTextDim, 18);
        return;
    }

    for (int i = offset; i < static_cast<int>(clubs.size()); ++i) {
        const float y = kListY + static_cast<float>(i - offset) * kRowH;
        if (y + kRowH > kListY + kListH) break;

        const ClubEntry& entry = clubs[static_cast<std::size_t>(i)];
        const bool isSelected = i == selected;
        fillRect(ctx, layout, kListX, y, kListW, kRowH - 4, kText);
        drawSprite(ctx, "sprites/InputFieldBackground.png", layout, kListX, y, kListW, kRowH - 4);
        if (isSelected) ctx.selectionBar(layout.rect(kListX, y, 6, kRowH - 4));

        ctx.textBold(entry.club->name, layout.x(kListX + 16), layout.y(y + 6), kFieldText,
                     layout.font(16));
        ctx.text(entry.coach, layout.x(kListX + 16), layout.y(y + 28), kFieldTextDim,
                 layout.font(12));
        ctx.textRight("Nation ID: " + std::to_string(entry.club->nationId), layout.x(kListX + kListW - 12),
                      layout.y(y + 8), kFieldTextDim, layout.font(11));
        ctx.textRight(std::to_string(entry.players) + " players", layout.x(kListX + kListW - 12),
                      layout.y(y + 28), kFieldTextDim, layout.font(11));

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

void drawActions(UiContext& ctx, const CreateAccountLayout& layout, int selected) {
    fillRect(ctx, layout, kListX, kCreateButtonY, kListW, kButtonH, kButtonText);
    drawSprite(ctx, "sprites/Square.png", layout, kListX, kCreateButtonY, kListW, kButtonH);
    drawCentered(ctx, layout, "CREATE ACCOUNT", 262, kCreateButtonY + 27, kButtonText, 26, true);
    addButton(ctx, layout, kListX, kCreateButtonY, kListW, kButtonH, "CREATE ACCOUNT",
              "account-create", std::to_string(selected));

    const float backY = kCreateButtonY + kButtonH + 30;
    fillRect(ctx, layout, kListX, backY, kListW, kButtonH, kButtonText);
    drawSprite(ctx, "sprites/Square.png", layout, kListX, backY, kListW, kButtonH);
    drawCentered(ctx, layout, "BACK", 262, backY + 29, kButtonText, 24, true);
    addButton(ctx, layout, kListX, backY, kListW, kButtonH, "BACK", "tab", "main");
}

} // namespace

void drawCreateAccountScreen(UiContext& ctx, const SDL_Rect& area) {
    if (!ctx.game) return;

    const CreateAccountLayout layout = makeLayout(area);
    const std::vector<ClubEntry> clubs = collectClubs(*ctx.game);

    int selected = ctx.selected(kSelectionKey);
    if (selected < 0 || selected >= static_cast<int>(clubs.size())) selected = 0;
    ctx.setSelected(kSelectionKey, selected);

    drawCard(ctx, layout);
    drawHeader(ctx, layout);
    drawClubList(ctx, layout, clubs, selected);
    drawError(ctx, layout);
    drawActions(ctx, layout, selected);
}

} // namespace fcm::ui
