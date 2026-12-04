// Login recriado a partir do prefab "Login Screen" observado.
// A entrada é local: não há integração com Google, Play Games ou serviços externos.

#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace fcm::ui {

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr char kLegalText[] =
    "Football Club Management allows users to take part in a real world soccer environment and "
    "recreate events in a real world soccer environment.\n  \n"
    "Third party names are used only to describe actual involvement in such events and for no "
    "other reason. No third party (player, club, organisation or other) endorses or is associated "
    "with Football Club Management and Go Play Games Ltd makes no representation of any kind.\n  \n"
    "No proprietary image or likeness of any third party (player, club, organisation, stadium or "
    "other) is intentionally used in this software product and any similarity with any graphical "
    "element of this software product is co-incidental and does not imply any endorsement or "
    "association with Football Club Management. \n  \n"
    "All third party trademarks are the property of their respective owners and Go Play Games Ltd "
    "makes no warranty or representations in respect of them.";

struct LoginLayout {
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

LoginLayout makeLayout(const SDL_Rect& area) {
    LoginLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const SDL_Rect& rect, Color color) {
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const LoginLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const LoginLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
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

} // namespace

void drawLoginScreen(UiContext& ctx, const SDL_Rect& area) {
    const LoginLayout layout = makeLayout(area);

    fillRect(ctx, area, kBackground);
    drawSprite(ctx, "sprites/WhiteCard_Transparent70_.png", layout,
               0.0f, 0.0f, kLogicalWidth, kLogicalHeight);

    // "Logo": RectTransform observado no topo da tela.
    drawSprite(ctx, "sprites/FCM26logo.png", layout,
               0.0f, 85.75488f, kLogicalWidth, 121.0f);

    // Texto legal observado em "Login Screen/Image (1)/Text (1)".
    Color legalColor{kTextDim};
    parseHexColor("D9D9D9", legalColor);
    const int legalFont = layout.font(18);
    const int legalWidth = layout.length(504);
    const int legalLineHeight = layout.length(20);
    const auto legalLines = wrapText(ctx, kLegalText, legalWidth, legalFont);
    int legalY = layout.y(520);
    for (const std::string& line : legalLines) {
        if (legalY + legalLineHeight > layout.y(1020)) break;
        if (!line.empty()) {
            drawCentered(ctx, layout, line, 262.0f,
                         static_cast<float>(legalY - layout.offsetY) / layout.scale,
                         legalColor, 18);
        }
        legalY += legalLineHeight;
    }

    // O slot ativo original ("Button - Skip"/"Continue") recebe a entrada local.
    // O prefab externo de login e o painel de compra VIP não são portados.
    const SDL_Rect continueRect = layout.rect(10.0f, 1036.0f, 504.0f, 100.0f);
    ctx.button(continueRect, "", false);
    drawSprite(ctx, "sprites/Square.png", layout,
               10.0f, 1036.0f, 504.0f, 100.0f);
    drawCentered(ctx, layout, "CONTINUE AS GUEST", 262.0f, 1066.0f,
                 Color{0, 0, 0}, 32, true);

    UiButton button;
    button.rect = continueRect;
    button.label = "CONTINUE AS GUEST";
    button.action = "tab";
    button.argument = "start-game";
    ctx.addButton(button);
}

} // namespace fcm::ui
