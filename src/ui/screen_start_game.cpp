// Tela START GAME recriada a partir do prefab "Start Game Screen" observado em
// analysis/ui/screens/start-game.json (referência Unity 524x1136).

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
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

constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecDarkText{31, 31, 31};
constexpr Color kSpecMutedText{154, 154, 154};
constexpr Color kSpecGreen{37, 147, 0};
constexpr Color kSpecTickGreen{121, 255, 0};

class ReferenceCanvas {
public:
    explicit ReferenceCanvas(const SDL_Rect& area) {
        scale_ = std::min(static_cast<float>(area.w) / kLogicalWidth,
                          static_cast<float>(area.h) / kLogicalHeight);
        originX_ = area.x + (area.w - static_cast<int>(kLogicalWidth * scale_)) / 2;
        originY_ = area.y + (area.h - static_cast<int>(kLogicalHeight * scale_)) / 2;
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

    void textCenter(UiContext& ctx, const std::string& value, int center, int y, Color color,
                    int size) const {
        const int fontSize = font(size);
        ctx.text(value, this->x(center) - ctx.textWidth(value, fontSize) / 2, this->y(y), color,
                 fontSize);
    }

    void textCenterBold(UiContext& ctx, const std::string& value, int center, int y, Color color,
                        int size) const {
        const int fontSize = font(size);
        shellvis::drawTitle(ctx, value, this->x(center) - ctx.textWidth(value, fontSize) / 2, this->y(y),
                     color, fontSize);
    }

    void sprite(UiContext& ctx, const std::string& path, int x, int y, int w, int h) const {
        if (ctx.spriteReady(path)) ctx.sprite(path, this->x(x), this->y(y), length(w), length(h));
    }

private:
    float scale_{1.0F};
    int originX_{};
    int originY_{};
};

void fillRect(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int w, int h,
              Color color) {
    const SDL_Rect rect = canvas.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void addButton(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int w, int h,
               const std::string& label, const std::string& action,
               const std::string& argument) {
    UiButton button;
    button.rect = canvas.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

std::string ordinal(int position) {
    const int lastTwo = position % 100;
    if (lastTwo >= 11 && lastTwo <= 13) return std::to_string(position) + "th";
    switch (position % 10) {
        case 1: return std::to_string(position) + "st";
        case 2: return std::to_string(position) + "nd";
        case 3: return std::to_string(position) + "rd";
        default: return std::to_string(position) + "th";
    }
}

void drawTeamCard(UiContext& ctx, const ReferenceCanvas& canvas, const fcm::Club& club,
                  bool home, const std::string& label, int position) {
    const int cardX = home ? 4 : 286;
    const int cardWidth = 234;
    const int cardY = 224;
    const int cardHeight = 60;
    const int badgeX = home ? 61 : 331;
    const int badgeY = 236;

    canvas.sprite(ctx, "sprites/Square_7_.png", cardX, cardY, cardWidth, cardHeight);
    fillRect(ctx, canvas, cardX, cardY, cardWidth, cardHeight, kSpecGreen);
    canvas.sprite(ctx, "sprites/gradientheader.png", cardX, cardY, cardWidth, 26);
    canvas.textCenterBold(ctx, label, cardX + cardWidth / 2, cardY + 4, kSpecDarkText, 18);

    canvas.sprite(ctx, "sprites/Badge7b.png", badgeX, badgeY, 120, 120);
    canvas.sprite(ctx, "sprites/Badge1F.png", badgeX, badgeY, 120, 120);
    const SDL_Rect kit = canvas.rect(badgeX + 42, badgeY + 40, 36, 40);
    ctx.kitStrip(kit.x, kit.y, kit.w, kit.h, club.kitColors);
    canvas.textCenterBold(ctx, club.name, cardX + cardWidth / 2, badgeY + 124, kSpecWhite, 17);
    if (position > 0) {
        canvas.textCenterBold(ctx, ordinal(position), cardX + cardWidth / 2, badgeY + 142,
                              kSpecWhite, 14);
    }
}

void drawFooterButton(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int w,
                      const std::string& label, const std::string& action) {
    const SDL_Rect rect = canvas.rect(x, y, w, 90);
    shellvis::drawButton(ctx, rect, label, shellvis::isHovered(rect));
    addButton(ctx, canvas, x, y, w, 90, label, action, action == "tab" ? "main" : "");
}

} // namespace

void drawStartGameScreen(UiContext& ctx, const SDL_Rect& area) {
    const ReferenceCanvas canvas(area);
    const fcm::Game& game = *ctx.game;
    const auto& league = game.league();
    const int userClubIndex = std::clamp(game.userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& homeClub = league[static_cast<std::size_t>(userClubIndex)];
    const std::string opponentName = game.nextOpponent();
    const fcm::Club* awayClub = nullptr;
    for (const auto& club : league) {
        if (club.name == opponentName) {
            awayClub = &club;
            break;
        }
    }

    shellvis::drawBackground(ctx, area);
    shellvis::drawPanel(ctx, canvas.rect(0, 0, kLogicalWidth, 706));
    canvas.sprite(ctx, "sprites/Square_9_.png", 0, 5, kLogicalWidth, 701);

    canvas.sprite(ctx, "sprites/FCMTV.png", 298, 8, 220, 59);
    canvas.textCenterBold(ctx, "Premier League", 262, 28, kSpecWhite, 32);

    const std::string roundLabel = game.nextRoundLabel();
    if (!roundLabel.empty()) canvas.textCenterBold(ctx, roundLabel, 262, 61, kSpecWhite, 20);

    const std::string dateLabel = game.nextRoundDate();
    if (!dateLabel.empty()) canvas.textCenterBold(ctx, dateLabel, 262, 84, kSpecWhite, 24);

    canvas.sprite(ctx, "sprites/Badge9b.png", 212, 112, 100, 100);
    canvas.sprite(ctx, "sprites/LeagueImageF.png", 212, 112, 100, 100);

    const auto standings = game.standings();
    auto positionOf = [&](const fcm::Club& club) {
        for (std::size_t i = 0; i < standings.size(); ++i) {
            const auto& row = standings[i];
            if (row.team >= 0 && row.team < static_cast<int>(league.size()) &&
                league[static_cast<std::size_t>(row.team)].name == club.name) {
                return static_cast<int>(i) + 1;
            }
        }
        return 0;
    };

    drawTeamCard(ctx, canvas, homeClub, true, "HOME TEAM", positionOf(homeClub));
    if (awayClub != nullptr) {
        drawTeamCard(ctx, canvas, *awayClub, false, "AWAY TEAM", positionOf(*awayClub));
    } else {
        fillRect(ctx, canvas, 286, 224, 234, 60, kSpecGreen);
        canvas.sprite(ctx, "sprites/gradientheader.png", 286, 224, 234, 26);
        canvas.textCenterBold(ctx, "AWAY TEAM", 403, 228, kSpecDarkText, 18);
        canvas.textCenterBold(ctx, opponentName.empty() ? "AWAY TEAM" : opponentName,
                              403, 360, kSpecWhite, 17);
    }

    canvas.textCenterBold(ctx, "VS", 262, 280, kSpecWhite, 30);
    if (!homeClub.stadium.empty()) {
        canvas.textCenterBold(ctx, homeClub.stadium, 262, 398, kSpecWhite, 18);
    }

    shellvis::drawLightPanel(ctx, canvas.rect(0, 700, kLogicalWidth, 154));

    const int qualityX = 166;
    const int qualityY = 854;
    const int qualityWidth = 192;
    const int qualityHeight = 172;
    fillRect(ctx, canvas, qualityX, qualityY, qualityWidth, qualityHeight, kPanelAlt);
    canvas.sprite(ctx, "sprites/Square_9_.png", qualityX, qualityY, qualityWidth, qualityHeight);
    canvas.textCenterBold(ctx, "Quality", qualityX + qualityWidth / 2, qualityY + 8,
                          kSpecWhite, 20);

    const int qualitySegments[] = {qualityX, qualityX + 64, qualityX + 128};
    const char* qualityLabels[] = {"Low", "Medium", "High"};
    const char* qualityArguments[] = {"low", "medium", "high"};
    for (int i = 0; i < 3; ++i) {
        const int segmentWidth = i == 1 ? 65 : 64;
        canvas.sprite(ctx, "sprites/Square_6_.png", qualitySegments[i], qualityY + 52,
                      segmentWidth, 46);
        canvas.textCenterBold(ctx, qualityLabels[i], qualitySegments[i] + segmentWidth / 2,
                              qualityY + 67, kSpecWhite, 14);
        canvas.sprite(ctx, "sprites/Outlinbe.png", qualitySegments[i], qualityY + 52,
                      segmentWidth, 46);
        addButton(ctx, canvas, qualitySegments[i], qualityY + 52, segmentWidth, 46,
                  qualityLabels[i], "set-quality", qualityArguments[i]);
    }

    const int highlightsX = qualityX + 10;
    const int highlightsY = qualityY + 149;
    const int highlightsWidth = qualityWidth - 20;
    canvas.sprite(ctx, "sprites/Square_6_.png", highlightsX, highlightsY, highlightsWidth, 40);
    canvas.sprite(ctx, "sprites/Cameraic.png", highlightsX + 10, highlightsY + 3, 34, 34);
    canvas.textCenterBold(ctx, "Highlights", highlightsX + highlightsWidth / 2,
                          highlightsY + 9, kSpecWhite, 20);
    canvas.textCenterBold(ctx, "ON", highlightsX + highlightsWidth - 24, highlightsY + 9,
                          kSpecWhite, 20);
    addButton(ctx, canvas, highlightsX, highlightsY, highlightsWidth, 40, "Highlights",
              "toggle-highlights", "highlights");

    drawFooterButton(ctx, canvas, 0, 1046, 262, "Simulate Match", "play");
    drawFooterButton(ctx, canvas, 262, 1046, 262, "Continue", "tab");
}

} // namespace fcm::ui
