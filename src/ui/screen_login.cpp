// Login recriado a partir do prefab "Login Screen" observado.
// A entrada é local: não há integração com Google, Play Games ou serviços externos.

#include "ui.hpp"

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
    if (bold) shellvis::drawTitle(ctx, value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void drawLeft(UiContext& ctx, const LoginLayout& layout, const std::string& value,
              float x, float y, Color color, int size) {
    ctx.text(value, layout.x(x), layout.y(y), color, layout.font(size));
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

    shellvis::drawBackground(ctx, area);
    drawSprite(ctx, "sprites/WhiteCard_Transparent70_.png", layout,
               0.0f, 0.0f, kLogicalWidth, kLogicalHeight);
    const SDL_Rect veil = layout.rect(0.0f, 0.0f, kLogicalWidth, kLogicalHeight);
    SDL_SetRenderDrawColor(ctx.renderer, 10, 14, 22, 150);
    SDL_RenderFillRect(ctx.renderer, &veil);

    // "Logo": RectTransform observado no topo da tela.
    drawSprite(ctx, "sprites/FCM26logo.png", layout,
               0.0f, 85.75488f, kLogicalWidth, 121.0f);

    // Rótulos de benefícios observados em "Login Screen/No VIP/Ticks".
    constexpr Color kBenefitColor{232, 236, 255};
    drawSprite(ctx, "sprites/tick.png", layout, 30.0f, 430.0f, 22.0f, 22.0f);
    drawLeft(ctx, layout, "EDIT GAME DATA", 60.0f, 436.0f, kBenefitColor, 13);
    drawSprite(ctx, "sprites/tick.png", layout, 30.0f, 458.0f, 22.0f, 22.0f);
    drawLeft(ctx, layout, "HIGHER WAGES", 60.0f, 464.0f, kBenefitColor, 13);

    // "ErrorMsg" do prefab: estado de falha do login local, exibido em vermelho.
    constexpr Color kLoginFailedColor{255, 40, 40};
    const bool loginFailed = ctx.game == nullptr || ctx.game->clubs().empty();
    if (loginFailed) {
        drawCentered(ctx, layout, "Login Failed", 262.0f, 492.0f, kLoginFailedColor, 24);
    }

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
    drawCentered(ctx, layout, "Log In with", 262.0f, 392.0f, kBenefitColor, 18, true);
    const SDL_Rect createRect = layout.rect(10.0f, 966.0f, 504.0f, 56.0f);
    shellvis::drawButton(ctx, createRect, "CREATE ACCOUNT", shellvis::isHovered(createRect));
    UiButton createButton;
    createButton.rect = createRect;
    createButton.label = "CREATE ACCOUNT";
    createButton.action = "tab";
    createButton.argument = "create-account";
    ctx.addButton(createButton);

    const SDL_Rect continueRect = layout.rect(10.0f, 1036.0f, 504.0f, 100.0f);
    shellvis::drawButton(ctx, continueRect, "CONTINUE AS GUEST", shellvis::isHovered(continueRect));

    UiButton button;
    button.rect = continueRect;
    button.label = "CONTINUE AS GUEST";
    button.action = "tab";
    button.argument = "start-game";
    ctx.addButton(button);
}

} // namespace fcm::ui
