// Tela Options recriada a partir do prefab "Options" observado.

#include <algorithm>
#include <string>

#include "screens.hpp"

namespace fcm::ui {
namespace {

constexpr Color kOptionsLabel{229, 223, 223};

void centeredText(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size, bool bold = false) {
    const int x = rect.x + std::max(0, (rect.w - ctx.textWidth(value, size)) / 2);
    const int y = rect.y + std::max(0, (rect.h - size) / 2);
    if (bold) {
        ctx.textBold(value, x, y, color, size);
    } else {
        ctx.text(value, x, y, color, size);
    }
}

void drawSprite(UiContext& ctx, const std::string& path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
    }
}

void addOptionButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                     const std::string& action) {
    ctx.button(rect, label, false);
    drawSprite(ctx, "sprites/Square_3_.png", rect);
    ctx.addButton(UiButton{rect, label, action, "", -1, false});
}

} // namespace

void drawOptionsScreen(UiContext& ctx, const SDL_Rect& area) {
    // Os retângulos abaixo são as posições observadas, convertidas para o
    // canto superior esquerdo e expressas em relação à raiz Options.
    constexpr int kRootWidth = 188;
    constexpr int kRootHeight = 96;
    constexpr int kVisibleLeft = -324;
    constexpr int kVisibleWidth = 706;

    const int rootX = area.x + (area.w - kVisibleWidth) / 2 - kVisibleLeft;
    const int rootY = area.y + std::max(0, (area.h - kRootHeight) / 2);
    const SDL_Rect root{rootX, rootY, kRootWidth, kRootHeight};

    if (ctx.spriteReady("sprites/Square_9_.png")) {
        ctx.sprite("sprites/Square_9_.png", root.x, root.y, root.w, root.h);
    } else {
        ctx.panel(root, kPanel, kPanelBorder);
    }

    const SDL_Rect title{root.x - 74, root.y, 148, 42};
    centeredText(ctx, "Options", title, kText, 20, true);

    const SDL_Rect highlights{root.x - 90, root.y + 35, 234, 57};
    const SDL_Rect gameSpeed{root.x + 148, root.y + 35, 234, 57};
    const SDL_Rect audio{root.x + 227, root.y + 35, 155, 57};
    addOptionButton(ctx, highlights, "Highlights", "options.highlights");
    addOptionButton(ctx, gameSpeed, "Game Speed", "options.game_speed");
    addOptionButton(ctx, audio, "Audio", "options.audio");

    const SDL_Rect highlightsLabel{root.x - 207, root.y + 63, 234, 22};
    const SDL_Rect gameSpeedLabel{root.x + 31, root.y + 63, 234, 22};
    centeredText(ctx, "Highlights", highlightsLabel, kOptionsLabel, 12, true);
    centeredText(ctx, "Game Speed", gameSpeedLabel, kOptionsLabel, 12, true);

    const SDL_Rect audioLabel{root.x + 150, root.y + 66, 155, 26};
    centeredText(ctx, "Audio", audioLabel, kOptionsLabel, 12, true);
    drawSprite(ctx, "sprites/audiooff.png",
               SDL_Rect{root.x + 290, root.y + 39, 30, 30});

    const SDL_Rect highlightsOption{root.x - 324, root.y + 43, 234, 20};
    const SDL_Rect gameSpeedOption{root.x - 86, root.y + 43, 234, 20};
    centeredText(ctx, "Options\n", highlightsOption, kText, 15, true);
    centeredText(ctx, "Options\n", gameSpeedOption, kText, 15, true);
}

} // namespace fcm::ui
