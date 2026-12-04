#include <algorithm>
#include <cmath>
#include <string>

#include "ui.hpp"

namespace fcm::ui {

namespace {

constexpr double kReferenceWidth = 188.0;
constexpr double kReferenceHeight = 196.31689;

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
                  int size, bool bold = false) {
    const int x = rect.x + (rect.w - ctx.textWidth(value, size)) / 2;
    const int y = rect.y + (rect.h - size) / 2;
    if (bold) {
        ctx.textBold(value, x, y, color, size);
    } else {
        ctx.text(value, x, y, color, size);
    }
}

void drawSpriteButton(UiContext& ctx, const SDL_Rect& rect, const std::string& sprite) {
    if (ctx.spriteReady(sprite)) {
        ctx.sprite(sprite, rect.x, rect.y, rect.w, rect.h);
    } else {
        ctx.panel(rect, kPanelAlt, kPanelBorder);
    }
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action) {
    ctx.addButton(UiButton{rect, label, action, "", -1, hovered(rect)});
}

} // namespace

void drawHelpScreen(UiContext& ctx, const SDL_Rect& area);

void drawHelpScreen(UiContext& ctx, const SDL_Rect& area) {
    const double availableWidth = std::max(1.0, static_cast<double>(area.w - 32));
    const double availableHeight = std::max(1.0, static_cast<double>(area.h - 32));
    const double scale = std::min(availableWidth / kReferenceWidth, availableHeight / kReferenceHeight);
    const int panelWidth = static_cast<int>(std::lround(kReferenceWidth * scale));
    const int panelHeight = static_cast<int>(std::lround(kReferenceHeight * scale));
    const SDL_Rect panel{area.x + (area.w - panelWidth) / 2,
                         area.y + (area.h - panelHeight) / 2,
                         panelWidth,
                         panelHeight};

    auto referenceRect = [panel, scale](double x, double y, double width, double height) {
        return SDL_Rect{panel.x + static_cast<int>(std::lround(x * scale)),
                        panel.y + static_cast<int>(std::lround(y * scale)),
                        static_cast<int>(std::lround(width * scale)),
                        static_cast<int>(std::lround(height * scale))};
    };

    const Color white = specColor("#FFFFFF", kText);
    if (ctx.spriteReady("sprites/Square_9_.png")) {
        ctx.sprite("sprites/Square_9_.png", panel.x, panel.y, panel.w, panel.h);
    } else {
        ctx.panel(panel, kPanel, kPanelBorder);
    }

    const SDL_Rect title = referenceRect(0.0, 0.0, 188.0, 42.0);
    centeredText(ctx, "Need Help? - Get in touch!", title, white,
                 std::max(1, static_cast<int>(std::lround(20.0 * scale))), true);

    const SDL_Rect contact = referenceRect(4.0, 94.31689, 90.0, 60.0);
    drawSpriteButton(ctx, contact, "sprites/Square_3_.png");
    const SDL_Rect contactIcon = referenceRect(9.90002, 101.71689, 40.0, 40.0);
    if (ctx.spriteReady("sprites/messages-icon---active.png")) {
        ctx.sprite("sprites/messages-icon---active.png", contactIcon.x, contactIcon.y,
                   contactIcon.w, contactIcon.h);
    }
    const SDL_Rect contactLabel{contact.x + static_cast<int>(std::lround(46.0 * scale)),
                                contact.y,
                                contact.w - static_cast<int>(std::lround(46.0 * scale)),
                                contact.h};
    centeredText(ctx, "Contact Support", contactLabel, white,
                 std::max(1, static_cast<int>(std::lround(16.0 * scale))), true);
    addButton(ctx, contact, "Contact Support", "help-contact-support");

    const SDL_Rect privacy = referenceRect(94.0, 94.31689, 90.0, 60.0);
    drawSpriteButton(ctx, privacy, "sprites/Square_3_.png");
    centeredText(ctx, "Privacy Policy", privacy, white,
                 std::max(1, static_cast<int>(std::lround(16.0 * scale))), true);
    addButton(ctx, privacy, "Privacy Policy", "help-privacy-policy");

    const SDL_Rect socialStrip = referenceRect(0.0, 131.18579, 188.0, 65.1311);
    const SDL_Rect twitter = referenceRect(0.0, 131.18579, 62.04, 39.8193);
    const SDL_Rect facebook = referenceRect(62.04, 131.18579, 62.04, 39.8193);
    const SDL_Rect forums = referenceRect(124.08, 131.18579, 63.92, 39.8193);
    drawSpriteButton(ctx, twitter, "sprites/Btn_Twitter.png");
    drawSpriteButton(ctx, facebook, "sprites/Btn_Facebook.png");
    drawSpriteButton(ctx, forums, "sprites/FCMAppIcon512.png");
    addButton(ctx, twitter, "@clubsoccergame", "help-twitter");
    addButton(ctx, facebook, "Facebook", "help-facebook");
    addButton(ctx, forums, "Forums", "help-forums");

    const int labelSize = std::max(1, static_cast<int>(std::lround(14.0 * scale)));
    const SDL_Rect twitterLabel{socialStrip.x,
                                socialStrip.y + socialStrip.h - static_cast<int>(std::lround(25.0 * scale)),
                                twitter.w,
                                static_cast<int>(std::lround(30.0 * scale))};
    const SDL_Rect facebookLabel{facebook.x, twitterLabel.y, facebook.w, twitterLabel.h};
    const SDL_Rect forumsLabel{forums.x, twitterLabel.y, forums.w, twitterLabel.h};
    centeredText(ctx, "@clubsoccergame", twitterLabel, white, labelSize);
    centeredText(ctx, "Facebook", facebookLabel, white, labelSize);
    centeredText(ctx, "Forums", forumsLabel, white, labelSize);
}

} // namespace fcm::ui
