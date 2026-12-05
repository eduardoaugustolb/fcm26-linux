// Tela Options recriada a partir do prefab "Options" observado.
// Apenas o desenho mudou: as ações ("options.*") continuam as mesmas.

#include <algorithm>
#include <string>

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

constexpr Color kOptionsLabel{229, 223, 223};

void centeredText(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size, bool bold = false) {
    const int x = rect.x + std::max(0, (rect.w - ctx.textWidth(value, size)) / 2);
    const int y = rect.y + std::max(0, (rect.h - size) / 2);
    if (bold) {
        shellvis::drawTitle(ctx, value, x, y, color, size);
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
    shellvis::drawBlueButton(ctx, rect, label, shellvis::isHovered(rect));
    ctx.addButton(UiButton{rect, label, action, "", -1, shellvis::isHovered(rect)});
}

} // namespace

void drawOptionsScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);

    // Painel central com o frame real do jogo.
    const int panelWidth = std::min(760, area.w - 120);
    const int panelHeight = std::min(320, area.h - 120);
    const SDL_Rect panel{area.x + (area.w - panelWidth) / 2, area.y + (area.h - panelHeight) / 2,
                         panelWidth, panelHeight};
    shellvis::drawPanel(ctx, panel);

    // Faixa de título (header_main_-_frame_256px).
    const SDL_Rect header{panel.x, panel.y, panel.w, 56};
    shellvis::drawHeaderBand(ctx, header);
    shellvis::drawTitleCentered(ctx, "Options", header, kText, 24);

    const int gap = 18;
    const int buttonWidth = (panel.w - gap * 4) / 3;
    const int buttonHeight = 64;
    const int buttonY = panel.y + panel.h - buttonHeight - 34;

    const SDL_Rect highlights{panel.x + gap, buttonY, buttonWidth, buttonHeight};
    const SDL_Rect gameSpeed{highlights.x + buttonWidth + gap, buttonY, buttonWidth, buttonHeight};
    const SDL_Rect audio{gameSpeed.x + buttonWidth + gap, buttonY, buttonWidth, buttonHeight};

    addOptionButton(ctx, highlights, "Highlights", "options.highlights");
    addOptionButton(ctx, gameSpeed, "Game Speed", "options.game_speed");
    addOptionButton(ctx, audio, "Audio", "options.audio");

    const SDL_Rect highlightsLabel{highlights.x, highlights.y - 26, highlights.w, 22};
    const SDL_Rect gameSpeedLabel{gameSpeed.x, gameSpeed.y - 26, gameSpeed.w, 22};
    const SDL_Rect audioLabel{audio.x, audio.y - 26, audio.w, 22};
    centeredText(ctx, "Highlights", highlightsLabel, kOptionsLabel, 13, true);
    centeredText(ctx, "Game Speed", gameSpeedLabel, kOptionsLabel, 13, true);
    centeredText(ctx, "Audio", audioLabel, kOptionsLabel, 13, true);

    drawSprite(ctx, "sprites/audiooff.png",
               SDL_Rect{audio.x + audio.w - 40, audio.y + 12, 30, 30});
}

} // namespace fcm::ui
