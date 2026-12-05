// Login por e-mail recriado a partir do prefab "Login Screen (email)" observado.
// O formulário é decorativo e local: não há servidor, Google ou Play Games.

#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>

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

constexpr Color kCard{0, 0, 0};
constexpr Color kHeaderTint{58, 58, 58};
constexpr Color kPlaceholder{153, 153, 153};
constexpr Color kErrorRed{255, 0, 0};
constexpr Color kBackText{0, 0, 0};

class ReferenceCanvas {
public:
    explicit ReferenceCanvas(const SDL_Rect& area) {
        scale_ = std::min(static_cast<float>(area.w) / kLogicalWidth,
                          static_cast<float>(area.h) / kLogicalHeight);
        scale_ = std::max(0.1F, scale_);
        originX_ = area.x + (area.w - length(kLogicalWidth)) / 2;
        originY_ = area.y + (area.h - length(kLogicalHeight)) / 2;
    }

    int x(int value) const { return originX_ + static_cast<int>(std::lround(value * scale_)); }
    int y(int value) const { return originY_ + static_cast<int>(std::lround(value * scale_)); }
    int length(int value) const { return static_cast<int>(std::lround(value * scale_)); }
    int font(int size) const { return std::max(8, static_cast<int>(std::lround(size * scale_))); }

    SDL_Rect rect(int x, int y, int w, int h) const {
        return SDL_Rect{this->x(x), this->y(y), length(w), length(h)};
    }

    void text(UiContext& ctx, const std::string& value, int x, int y, Color color,
              int size) const {
        ctx.text(value, this->x(x), this->y(y), color, font(size));
    }

    void textBold(UiContext& ctx, const std::string& value, int x, int y, Color color,
                  int size) const {
        shellvis::drawTitle(ctx, value, this->x(x), this->y(y), color, font(size));
    }

    void textCenter(UiContext& ctx, const std::string& value, int centerX, int y, Color color,
                    int size, bool bold = false) const {
        const int textX = this->x(centerX) - ctx.textWidth(value, font(size)) / 2;
        if (bold) {
            shellvis::drawTitle(ctx, value, textX, this->y(y), color, font(size));
        } else {
            ctx.text(value, textX, this->y(y), color, font(size));
        }
    }

    void sprite(UiContext& ctx, const std::string& path, int x, int y, int w, int h) const {
        if (ctx.spriteReady(path)) ctx.sprite(path, this->x(x), this->y(y), length(w), length(h));
    }

private:
    float scale_{1.0F};
    int originX_{};
    int originY_{};
};

bool hovered(const SDL_Rect& rect) {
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
    button.hovered = hovered(rect);
    ctx.addButton(button);
}

void drawInputField(UiContext& ctx, const ReferenceCanvas& canvas, int y,
                    const std::string& placeholder) {
    constexpr int x = 32;
    constexpr int width = 460;
    constexpr int height = 100;
    canvas.sprite(ctx, "sprites/InputFieldBackground.png", x, y, width, height);
    canvas.textCenter(ctx, placeholder, 262, y + 38, kPlaceholder, 24);
}

} // namespace

void drawLoginEmailScreen(UiContext& ctx, const SDL_Rect& area) {
    const ReferenceCanvas canvas(area);

    shellvis::drawBackground(ctx, area);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent70_.png", 0, 0, kLogicalWidth, kLogicalHeight);
    canvas.sprite(ctx, "sprites/FCM26logo.png", 22, 92, 480, 120);

    // Faixa do titulo e texto auxiliar observados no prefab.
    shellvis::drawHeaderBand(ctx, canvas.rect(0, 226, kLogicalWidth, 59));
    canvas.textCenter(ctx, "LOG IN TO FCM VIP ACCOUNT", 262, 247, kText, 24, true);
    canvas.textCenter(ctx, "Enter Your Email Address And Password", 262, 312, kText, 20);

    // Os dois campos do original sao apenas decorativos: nao coletam texto.
    drawInputField(ctx, canvas, 382, "Email Address");
    drawInputField(ctx, canvas, 499, "Password");

    const SDL_Rect logInRect = canvas.rect(22, 644, 480, 80);
    shellvis::drawBlueButton(ctx, logInRect, "LOG IN", shellvis::isHovered(logInRect));
    addButton(ctx, logInRect, "LOG IN", "tab", "create-account");

    const SDL_Rect resetRect = canvas.rect(22, 754, 480, 80);
    shellvis::drawBlueButton(ctx, resetRect, "RESET PASSWORD", shellvis::isHovered(resetRect));
    addButton(ctx, resetRect, "RESET PASSWORD", "login-email-reset-password", "");

    canvas.textCenter(ctx, "Login Failed", 262, 934, kErrorRed, 28);

    const SDL_Rect backRect = canvas.rect(10, 1011, 504, 90);
    canvas.sprite(ctx, "sprites/Square.png", 10, 1011, 504, 90);
    canvas.sprite(ctx, "sprites/backarrow-normal.png", 44, 1028, 40, 40);
    canvas.textCenter(ctx, "BACK", 282, 1043, kBackText, 26, true);
    addButton(ctx, backRect, "BACK", "tab", "login");
}

} // namespace fcm::ui
