// Tela TUTORIAL do prefab Tutorial observado no Unity.
//
// Layout based em analysis/ui/screens/tutorial.json (referência 524x1136).
// A tela é um overlay com fundo em gradiente, uma faixa branca de mensagem e
// as ações "Decline" e "Club Overview".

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

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

constexpr int kOverlayWidth = 504;
constexpr int kOverlayHeight = 262;
constexpr int kOverlayTop = 488;

constexpr int kBarWidth = 484;
constexpr int kMessageBarHeight = 96;
constexpr int kActionBarHeight = 40;
constexpr int kMessageBarTop = 555;
constexpr int kActionBarTop = 651;

constexpr int kButtonWidth = 242;
constexpr int kButtonHeight = 40;

constexpr int kMessageX = 122;
constexpr int kMessageWidth = 352;
constexpr int kMessageHeight = 86;

constexpr int kIconSize = 40;
constexpr int kIconX = 294;
constexpr int kIconY = 39;

constexpr int kStandaloneImageSize = 100;
constexpr int kStandaloneImageX = 128;
constexpr int kStandaloneImageY = 955;

Color specColor(const char* hex, Color fallback) {
    Color color{};
    return parseHexColor(hex, color) ? color : fallback;
}

bool hovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void centeredText(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size) {
    const int x = rect.x + (rect.w - ctx.textWidth(value, size)) / 2;
    const int y = rect.y + (rect.h - size) / 2;
    shellvis::drawTitle(ctx, value, x, y, color, size);
}

void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                const std::string& action, bool isHovered) {
    shellvis::drawButton(ctx, rect, label, isHovered);
    ctx.addButton(UiButton{rect, label, action, "", -1, isHovered});
}

} // namespace

void drawTutorialScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const Color white = specColor("#FFFFFF", kText);
    const Color black = specColor("#000000", kText);
    const Color iconGray = specColor("#272727", kPanelAlt);

    const int referenceCenterY = kReferenceHeight / 2;
    const int groupCenterY = area.y + area.h / 2 + kOverlayTop + kOverlayHeight / 2 -
                             referenceCenterY;
    const int groupLeft = area.x + (area.w - kOverlayWidth) / 2;
    const int barLeft = area.x + (area.w - kBarWidth) / 2;

    const SDL_Rect overlay{groupLeft, groupCenterY - kOverlayHeight / 2, kOverlayWidth,
                           kOverlayHeight};
    if (ctx.spriteReady("sprites/BlackTransparentGRAD.png")) {
        ctx.sprite("sprites/BlackTransparentGRAD.png", overlay.x, overlay.y, overlay.w,
                   overlay.h);
    } else {
        SDL_SetRenderDrawColor(ctx.renderer, black.r, black.g, black.b, 210);
        SDL_RenderFillRect(ctx.renderer, &overlay);
    }

    const SDL_Rect messageBar{barLeft,
                              groupCenterY - kOverlayHeight / 2 +
                                  (kMessageBarTop - kOverlayTop),
                              kBarWidth, kMessageBarHeight};
    const SDL_Rect actionBar{barLeft,
                              groupCenterY - kOverlayHeight / 2 +
                                  (kActionBarTop - kOverlayTop),
                              kBarWidth, kActionBarHeight};

    if (ctx.spriteReady("sprites/WhiteCard_512x512.png")) {
        ctx.sprite("sprites/WhiteCard_512x512.png", messageBar.x, messageBar.y, messageBar.w,
                   messageBar.h);
    } else {
        ctx.panel(messageBar, white, black);
    }
    SDL_SetRenderDrawColor(ctx.renderer, black.r, black.g, black.b, 255);
    SDL_RenderDrawRect(ctx.renderer, &messageBar);

    const SDL_Rect topImage{messageBar.x, messageBar.y, messageBar.w, kIconSize};
    SDL_SetRenderDrawColor(ctx.renderer, white.r, white.g, white.b, 255);
    SDL_RenderFillRect(ctx.renderer, &topImage);

    const SDL_Rect message{messageBar.x + kMessageX, messageBar.y + 5, kMessageWidth,
                           kMessageHeight};
    centeredText(ctx, "Tutorial messages will go here", message, black, 18);

    const SDL_Rect decline{actionBar.x, actionBar.y, kButtonWidth, kButtonHeight};
    const SDL_Rect clubOverview{actionBar.x + kButtonWidth, actionBar.y,
                                kBarWidth - kButtonWidth, kButtonHeight};
    drawButton(ctx, decline, "Decline", "tutorial-decline", hovered(decline));
    drawButton(ctx, clubOverview, "Club Overview", "tutorial-club-overview",
               hovered(clubOverview));

    const SDL_Rect icon{messageBar.x + kIconX, messageBar.y + kIconY, kIconSize, kIconSize};
    if (ctx.spriteReady("sprites/Info_002_Icon.png")) {
        ctx.sprite("sprites/Info_002_Icon.png", icon.x, icon.y, icon.w, icon.h);
    } else {
        SDL_SetRenderDrawColor(ctx.renderer, iconGray.r, iconGray.g, iconGray.b, 255);
        SDL_RenderFillRect(ctx.renderer, &icon);
    }

    const SDL_Rect standaloneImage{
        area.x + (area.w - kReferenceWidth) / 2 + kStandaloneImageX,
        area.y + area.h - (kReferenceHeight - kStandaloneImageY),
        kStandaloneImageSize, kStandaloneImageSize};
    if (ctx.spriteReady("sprites/FCM26logo.png")) {
        ctx.sprite("sprites/FCM26logo.png", standaloneImage.x - 10, standaloneImage.y + 10,
                   standaloneImage.w, standaloneImage.h);
    }
}

} // namespace fcm::ui
