// Tela de processamento: composição local do prefab "Processing Screen".

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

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

constexpr Color kProcessingOrange{255, 141, 42};
constexpr Color kProcessingLegal{217, 217, 217};

struct ProcessingLayout {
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

ProcessingLayout makeLayout(const SDL_Rect& area) {
    ProcessingLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void drawSprite(UiContext& ctx, const char* path, const ProcessingLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const ProcessingLayout& layout,
                  const std::string& value, float centerX, float y,
                  Color color, int size) {
    const int width = ctx.textWidth(value, layout.font(size));
    ctx.text(value, layout.x(centerX) - width / 2, layout.y(y), color, layout.font(size));
}

std::vector<std::string> wrapParagraph(UiContext& ctx, const std::string& paragraph,
                                       int maxWidth, int size) {
    std::vector<std::string> lines;
    std::string line;
    std::istringstream words(paragraph);
    std::string word;

    while (words >> word) {
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && ctx.textWidth(candidate, size) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::vector<std::string> wrapText(UiContext& ctx, const std::string& value,
                                  int maxWidth, int size) {
    std::vector<std::string> lines;
    std::size_t start = 0;

    while (start <= value.size()) {
        const std::size_t end = value.find('\n', start);
        const std::string paragraph = value.substr(
            start, end == std::string::npos ? std::string::npos : end - start);
        const auto wrapped = wrapParagraph(ctx, paragraph, maxWidth, size);
        if (wrapped.empty()) {
            lines.emplace_back();
        } else {
            lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return lines;
}

} // namespace

void drawProcessingScreen(UiContext& ctx, const SDL_Rect& area) {
    const ProcessingLayout layout = makeLayout(area);

    shellvis::drawBackground(ctx, area);
    drawSprite(ctx, "sprites/WhiteCard_Transparent70_.png", layout,
               0, 0, kLogicalWidth, kLogicalHeight);

    // "Logo": FCM26logo, 500 x 125, ancorado no topo da tela.
    drawSprite(ctx, "sprites/FCM26logo.png", layout, 12, 97, 500, 125);

    // "Text (1)" do painel Image: aviso legal com quebra de linha no prefab.
    const std::string legal =
        "Football Club Management allows users to take part in a real world soccer environment and recreate events in a real world soccer environment.\n  \n"
        "Third party names are used only to describe actual involvement in such events and for no other reason. No third party (player, club, organisation or other) endorses or is associated with Football Club Management and Go Play Games Ltd makes no representation of any kind.\n  \n"
        "No proprietary image or likeness of any third party (player, club, organisation, stadium or other) is intentionally used in this software product and any similarity with any graphical element of this software product is co-incidental and does not imply any endorsement or association with Football Club Management. \n  \n"
        "All third party trademarks are the property of their respective owners and Go Play Games Ltd makes no warranty or representations in respect of them.";
    const int legalSize = layout.font(22);
    const auto legalLines = wrapText(ctx, legal, layout.length(500), legalSize);
    int legalY = 240;
    for (const auto& line : legalLines) {
        drawCentered(ctx, layout, line, 262, static_cast<float>(legalY), kProcessingLegal, 22);
        legalY += static_cast<int>(std::lround(26.0f * layout.scale));
    }

    // Textos de carregamento ancorados à parte inferior da tela.
    shellvis::drawTitle(ctx, "LOADING GAME...",
                        layout.x(262) - shellvis::titleWidth(ctx, "LOADING GAME...", layout.font(32)) / 2,
                        layout.y(867), kProcessingOrange, layout.font(32));
    const std::string loadingNote =
        "Please note: Loading times can take longer on older devices.";
    const auto loadingNoteLines = wrapText(ctx, loadingNote, layout.length(484), layout.font(24));
    int loadingNoteY = 934;
    for (const auto& line : loadingNoteLines) {
        drawCentered(ctx, layout, line, 262, static_cast<float>(loadingNoteY), kText, 24);
        loadingNoteY += static_cast<int>(std::lround(29.0f * layout.scale));
    }

    // Rodapé original: logo de 60 x 60 e aviso de copyright.
    drawSprite(ctx, "sprites/logo_512_.png", layout, 8, 1059, 60, 60);
    const std::string copyrightText =
        "Copyright 2025 Go Play Games Ltd. Football Club Management is a trademark of Go Play Games Ltd. All Rights Reserved";
    const auto copyrightLines = wrapText(ctx, copyrightText, layout.length(440), layout.font(12));
    int copyrightY = 1080;
    for (const auto& line : copyrightLines) {
        drawCentered(ctx, layout, line, 262, static_cast<float>(copyrightY), kText, 12);
        copyrightY += static_cast<int>(std::lround(14.0f * layout.scale));
    }

    // Botão local de escape para a tela principal.
    const SDL_Rect continueRect = layout.rect(182, 986, 160, 40);
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = mouseX >= continueRect.x && mouseX < continueRect.x + continueRect.w &&
                         mouseY >= continueRect.y && mouseY < continueRect.y + continueRect.h;
    shellvis::drawButton(ctx, continueRect, "CONTINUE", hovered);

    UiButton continueButton;
    continueButton.rect = continueRect;
    continueButton.label = "CONTINUE";
    continueButton.action = "tab";
    continueButton.argument = "main";
    continueButton.hovered = hovered;
    ctx.addButton(continueButton);
}

} // namespace fcm::ui
