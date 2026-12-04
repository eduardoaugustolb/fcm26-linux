// Select DataSet recriado a partir do prefab "SelectDataSetPanel" observado.

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

#include "screens.hpp"

namespace fcm::ui {

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecBlack{0, 0, 0};

struct LogicalLayout {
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

LogicalLayout makeLayout(const SDL_Rect& area) {
    LogicalLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const LogicalLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const LogicalLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const LogicalLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) {
        ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    } else {
        ctx.text(value, x, layout.y(y), color, layout.font(size));
    }
}

UiButton makeButton(const SDL_Rect& rect, const std::string& label, const std::string& action,
                    const std::string& argument) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    return button;
}

struct DatasetCounts {
    int clubs{0};
    int players{0};
};

DatasetCounts loadCounts(const fcm::Game& game, fcm::DataSetChoice choice) {
    static std::unordered_map<int, DatasetCounts> cache;
    const int key = choice == fcm::DataSetChoice::First ? 0 : 1;

    const auto it = cache.find(key);
    if (it != cache.end()) {
        DatasetCounts counts = it->second;
        counts.clubs = static_cast<int>(game.clubs().size());
        return counts;
    }

    DatasetCounts counts;
    counts.clubs = static_cast<int>(game.clubs().size());
    counts.players = static_cast<int>(
        fcm::loadPlayersFrom(fcm::defaultDataDirectory(), choice).size());
    cache.emplace(key, counts);
    return counts;
}

void drawDatasetCard(UiContext& ctx, const LogicalLayout& layout, const SDL_Rect& logicalRect,
                     const std::string& title, const std::string& date,
                     const DatasetCounts& counts, bool active, const std::string& actionArgument) {
    drawSprite(ctx, "sprites/Square_3_.png", layout, logicalRect.x, logicalRect.y,
               logicalRect.w, logicalRect.h);
    drawCentered(ctx, layout, title, kLogicalWidth / 2.0f, logicalRect.y + 21, kSpecWhite, 30,
                 true);
    drawCentered(ctx, layout, date, kLogicalWidth / 2.0f, logicalRect.y + 76, kSpecWhite, 24,
                 true);
    drawCentered(ctx, layout,
                 std::to_string(counts.clubs) + " clubs  |  " + std::to_string(counts.players) +
                     " players",
                 kLogicalWidth / 2.0f, logicalRect.y + 108, kSpecWhite, 18);

    if (active) {
        drawSprite(ctx, "sprites/tick.png", layout, logicalRect.x + logicalRect.w - 36,
                   logicalRect.y + 8, 28, 28);
    }

    const SDL_Rect buttonRect = layout.rect(logicalRect.x, logicalRect.y, logicalRect.w,
                                            logicalRect.h);
    ctx.addButton(makeButton(buttonRect, title, "dataset-switch", actionArgument));
}

} // namespace

void drawSelectDatasetScreen(UiContext& ctx, const SDL_Rect& area) {
    const LogicalLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const DatasetCounts first = loadCounts(game, fcm::DataSetChoice::First);
    const DatasetCounts second = loadCounts(game, fcm::DataSetChoice::Second);

    fillRect(ctx, layout, 0, 0, kLogicalWidth, kLogicalHeight, kSpecBlack);

    // Duas opções ocupam 440 x 147, centradas como no prefab observado.
    drawDatasetCard(ctx, layout, SDL_Rect{42, 406, 440, 147}, "LAUNCH DATA", "31/12/2025", first,
                    game.dataset() == fcm::DataSetChoice::First, "0");
    drawDatasetCard(ctx, layout, SDL_Rect{42, 595, 440, 147}, "Latest Transfer Data",
                    "30/01/2026", second, game.dataset() == fcm::DataSetChoice::Second, "1");

    drawCentered(ctx, layout, "SELECT GAME DATA", kLogicalWidth / 2.0f, 741, kSpecWhite, 38,
                 true);
    drawCentered(ctx, layout,
                 std::string("CURRENT: ") + game.datasetName() + "  |  " +
                     std::to_string(game.selectableClubs().size()) + " selectable clubs  |  " +
                     std::to_string(game.squad().size()) + " squad players",
                 kLogicalWidth / 2.0f, 790, kSpecWhite, 18);

    const SDL_Rect continueRect = layout.rect(142, 855, 240, 74);
    ctx.button(continueRect, "CONTINUE", false);
    drawCentered(ctx, layout, "CONTINUE", kLogicalWidth / 2.0f, 870, kSpecWhite, 30, true);
    ctx.addButton(makeButton(continueRect, "CONTINUE", "tab", "main"));

    const SDL_Rect backRect = layout.rect(12, 1003, 500, 105);
    drawSprite(ctx, "sprites/Square.png", layout, 12, 1003, 500, 105);
    drawCentered(ctx, layout, "Back", kLogicalWidth / 2.0f, 1035, kSpecBlack, 36, true);
    ctx.addButton(makeButton(backRect, "Back", "tab", "main"));
}

} // namespace fcm::ui
