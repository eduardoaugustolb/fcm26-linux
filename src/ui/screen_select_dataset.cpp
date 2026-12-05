// Select DataSet recriado a partir do prefab "SelectDataSetPanel" observado.

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <unordered_map>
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

void drawSprite(UiContext& ctx, const char* path, const LogicalLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const LogicalLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = bold ? shellvis::titleWidth(ctx, value, layout.font(size))
                            : ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) {
        shellvis::drawTitle(ctx, value, x, layout.y(y), color, layout.font(size));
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

std::vector<std::string> wrapParagraph(UiContext& ctx, const std::string& paragraph,
                                       int maxWidth, int fontSize) {
    std::vector<std::string> lines;
    std::istringstream words(paragraph);
    std::string word;
    std::string line;

    while (words >> word) {
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && ctx.textWidth(candidate, fontSize) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::vector<std::string> wrapText(UiContext& ctx, const std::string& text,
                                  int maxWidth, int fontSize) {
    std::vector<std::string> lines;
    std::istringstream paragraphs(text);
    std::string paragraph;

    while (std::getline(paragraphs, paragraph)) {
        if (paragraph.find_first_not_of(" \t") == std::string::npos) {
            lines.emplace_back();
            continue;
        }
        const auto wrapped = wrapParagraph(ctx, paragraph, maxWidth, fontSize);
        lines.insert(lines.end(), wrapped.begin(), wrapped.end());
    }
    return lines;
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
        drawSprite(ctx, "sprites/tick.png", layout, logicalRect.x + logicalRect.w - 40,
                   logicalRect.y + 10, 32, 32);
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

    shellvis::drawBackground(ctx, area);

    // Aviso observado em "SelectDataSetPanel/WHITE  INFO BAR/Image/Text (1)".
    const std::string restartWarning =
        "Starting a new game will reset any reputation and coins you have.\n  \n"
        "If you wish to keep these, then load your game save and use the restart option";
    const int warningFont = layout.font(18);
    const auto warningLines = wrapText(ctx, restartWarning, layout.length(484), warningFont);
    int warningY = 296;
    for (const std::string& line : warningLines) {
        if (!line.empty()) {
            drawCentered(ctx, layout, line, kLogicalWidth / 2.0f,
                         static_cast<float>(warningY), kSpecWhite, 18);
        }
        warningY += layout.length(22);
    }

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
    shellvis::drawButton(ctx, continueRect, "CONTINUE", shellvis::isHovered(continueRect));
    ctx.addButton(makeButton(continueRect, "CONTINUE", "tab", "main"));

    const SDL_Rect backRect = layout.rect(12, 1003, 500, 105);
    drawSprite(ctx, "sprites/Square.png", layout, 12, 1003, 500, 105);
    drawSprite(ctx, "sprites/backarrow-normal.png", layout, 60, 1020, 52, 52);
    drawCentered(ctx, layout, "Back", kLogicalWidth / 2.0f, 1035, kSpecBlack, 36, true);
    ctx.addButton(makeButton(backRect, "Back", "tab", "main"));
}

} // namespace fcm::ui
