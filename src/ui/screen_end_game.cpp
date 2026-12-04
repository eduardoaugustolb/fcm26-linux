// Tela de encerramento de temporada/carreira.
//
// Layout Based no prefab "End Game Screen" observado em
// analysis/ui/screens/end-game.json (referência Unity 524x1136).
// A tela usa somente resultados da temporada, prêmios e metas já calculados.

#include "ui.hpp"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fcm::ui {
namespace {

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecDarkText{31, 31, 31};
constexpr Color kSpecMutedText{108, 108, 108};
constexpr Color kSpecTitleBlue{27, 47, 142};
constexpr Color kSpecHeaderBlue{42, 96, 219};
constexpr Color kSpecStarGold{235, 201, 57};
constexpr Color kSpecGood{41, 166, 0};
constexpr Color kSpecBad{154, 14, 0};

class ReferenceCanvas {
public:
    explicit ReferenceCanvas(const SDL_Rect& area) {
        scale_ = std::min(static_cast<float>(area.w) / kReferenceWidth,
                          static_cast<float>(area.h) / kReferenceHeight);
        originX_ = area.x + (area.w - static_cast<int>(kReferenceWidth * scale_)) / 2;
        originY_ = area.y + (area.h - static_cast<int>(kReferenceHeight * scale_)) / 2;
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
        ctx.textBold(value, this->x(x), this->y(y), color, font(size));
    }

    void textRight(UiContext& ctx, const std::string& value, int right, int y, Color color,
                   int size) const {
        ctx.textRight(value, this->x(right), this->y(y), color, font(size));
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
        ctx.textBold(value, this->x(center) - ctx.textWidth(value, fontSize) / 2, this->y(y),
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

std::vector<std::string> wrappedLines(UiContext& ctx, const ReferenceCanvas& canvas,
                                      const std::string& value, int fontSize, int maxWidth) {
    std::vector<std::string> lines;
    std::string current;
    std::istringstream stream(value);
    std::string word;
    while (stream >> word) {
        const std::string candidate = current.empty() ? word : current + " " + word;
        if (!current.empty() && ctx.textWidth(candidate, canvas.font(fontSize)) > maxWidth) {
            lines.push_back(current);
            current = word;
        } else {
            current = candidate;
        }
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}

std::pair<std::string, std::string> starPlayer(const std::vector<std::string>& awards) {
    const std::string prefix = "Player of the Year: ";
    for (const std::string& award : awards) {
        if (award.compare(0, prefix.size(), prefix) != 0) continue;
        std::string value = award.substr(prefix.size());
        const std::size_t open = value.rfind(" (");
        if (open == std::string::npos || value.empty() || value.back() != ')') {
            return {value, {}};
        }
        return {value.substr(0, open), value.substr(open + 2, value.size() - open - 3)};
    }
    return {};
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, bool hovered) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = hovered;
    ctx.addButton(button);
}

void drawFooterButton(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int w,
                      const std::string& label, const std::string& action,
                      const std::string& argument, bool enabled) {
    const SDL_Rect rect = canvas.rect(x, y, w, 90);
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = enabled && hoveredRect(mouseX, mouseY, rect);

    canvas.sprite(ctx, "sprites/Square.png", x, y, w, 90);
    if (hovered) ctx.selectionBar(rect);

    const int textSize = label.size() > 10 ? 20 : 26;
    canvas.textCenterBold(ctx, label, x + w / 2, y + (90 - textSize) / 2,
                          enabled ? kSpecDarkText : kSpecMutedText, textSize);
    addButton(ctx, rect, label, action, argument, hovered);
}

void drawStandings(UiContext& ctx, const ReferenceCanvas& canvas, const fcm::Game& game) {
    const auto& rows = game.standings();
    const auto& league = game.league();
    const int x = 20;
    const int y = 150;
    const int width = 484;
    const int height = 320;
    const int headerHeight = 44;
    const int rowHeight = 28;

    fillRect(ctx, canvas, x, y, width, height, kSpecWhite);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent90_.png", x, y, width, height);
    canvas.sprite(ctx, "sprites/gradientheaderRounded.png", x, y, width, headerHeight);
    fillRect(ctx, canvas, x, y, width, headerHeight, kSpecTitleBlue);

    const std::string leagueName = "Premier League";
    canvas.textCenterBold(ctx, leagueName, x + width / 2, y + 10, kSpecWhite, 18);
    canvas.textRight(ctx, "Season " + std::to_string(game.seasonNumber()), x + width - 12,
                     y + 12, kSpecWhite, 13);

    const int tableY = y + headerHeight;
    const int tableHeight = height - headerHeight;
    const int visible = std::max(1, (tableHeight - 8) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("end-game.standings"), 0, maxOffset);
    ctx.setScrollOffset("end-game.standings", offset);

    const int positionX = x + 12;
    const int clubX = x + 46;
    const int playedX = x + width - 156;
    const int differenceX = x + width - 96;
    const int pointsX = x + width - 20;

    canvas.textBold(ctx, "Pos", positionX, tableY + 4, kSpecMutedText, 12);
    canvas.textBold(ctx, "Club", clubX, tableY + 4, kSpecMutedText, 12);
    canvas.textBold(ctx, "Pl", playedX, tableY + 4, kSpecMutedText, 12);
    canvas.textBold(ctx, "+/-", differenceX, tableY + 4, kSpecMutedText, 12);
    canvas.textBold(ctx, "Pts", pointsX, tableY + 4, kSpecMutedText, 12);

    int rowY = tableY + 24;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < rows.size() && rowY + rowHeight <= y + height - 4; ++index) {
        const fcm::TableRow& row = rows[index];
        if (row.team < 0 || row.team >= static_cast<int>(league.size())) continue;
        const fcm::Club& club = league[static_cast<std::size_t>(row.team)];
        const bool mine = row.team == game.userClub();
        if (mine) ctx.selectionBar(canvas.rect(x + 4, rowY - 2, width - 8, rowHeight));

        const Color textColor = mine ? kSpecTitleBlue : kSpecDarkText;
        canvas.textBold(ctx, std::to_string(index + 1), positionX, rowY, textColor, 14);
        const SDL_Rect kit = canvas.rect(clubX, rowY + 2, 18, 18);
        ctx.kitStrip(kit.x, kit.y, kit.w, kit.h, club.kitColors);
        canvas.text(ctx, club.name, clubX + 24, rowY, textColor, 14);
        canvas.text(ctx, std::to_string(row.played), playedX, rowY, textColor, 14);

        const int difference = row.goalsFor - row.goalsAgainst;
        const std::string differenceText = (difference > 0 ? "+" : "") + std::to_string(difference);
        canvas.text(ctx, differenceText, differenceX, rowY, textColor, 14);
        canvas.textBold(ctx, std::to_string(row.points), pointsX, rowY, textColor, 14);
        rowY += rowHeight;
    }

    ctx.scrollbar(canvas.rect(x, tableY, width, tableHeight), offset,
                  static_cast<int>(rows.size()), visible);
}

void drawAwards(UiContext& ctx, const ReferenceCanvas& canvas, const fcm::Game& game) {
    const int x = 20;
    const int y = 482;
    const int width = 484;
    const int height = 184;
    fillRect(ctx, canvas, x, y, width, height, kSpecWhite);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent90_.png", x, y, width, height);
    canvas.textCenterBold(ctx, "SEASON AWARDS", x + width / 2, y + 12, kSpecTitleBlue, 20);

    const auto& awards = game.lastSeasonAwards();
    if (awards.empty()) {
        canvas.textCenter(ctx, "No awards", x + width / 2, y + 76, kSpecMutedText, 16);
        return;
    }

    int rowY = y + 48;
    for (const std::string& award : awards) {
        if (rowY + 22 > y + height - 8) break;
        const std::size_t separator = award.find(": ");
        if (separator == std::string::npos) {
            canvas.text(ctx, award, x + 18, rowY, kSpecDarkText, 14);
        } else {
            canvas.textBold(ctx, award.substr(0, separator), x + 18, rowY, kSpecDarkText, 14);
            canvas.text(ctx, award.substr(separator + 2), x + 180, rowY, kSpecDarkText, 14);
        }
        rowY += 22;
    }
}

void drawBoard(UiContext& ctx, const ReferenceCanvas& canvas, const fcm::Game& game) {
    const int x = 20;
    const int y = 678;
    const int width = 484;
    const int height = 250;
    fillRect(ctx, canvas, x, y, width, height, kSpecWhite);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent90_.png", x, y, width, height);
    canvas.textCenterBold(ctx, "BOARD", x + width / 2, y + 12, kSpecTitleBlue, 20);
    canvas.textRight(ctx, std::to_string(game.board().confidence()) + "%", x + width - 18,
                     y + 14, kSpecTitleBlue, 15);
    canvas.textRight(ctx, formatMoney(game.cash()), x + width - 18, y + 36, kSpecDarkText, 15);

    const auto summary = game.board().summary();
    int rowY = y + 50;
    for (const std::string& line : summary) {
        if (rowY + 18 > y + height - 8) break;
        Color color = kSpecDarkText;
        if (line.compare(0, 9, "Board conf") == 0) {
            color = kSpecTitleBlue;
        } else if (line.compare(0, 5, "[Met]") == 0) {
            color = kSpecGood;
        } else if (line.compare(0, 8, "[Failed]") == 0) {
            color = kSpecBad;
        }

        const auto lines = wrappedLines(ctx, canvas, line, 13, width - 36);
        for (const std::string& part : lines) {
            if (rowY + 17 > y + height - 8) break;
            canvas.text(ctx, part, x + 18, rowY, color, 13);
            rowY += 17;
        }
    }
}

void drawStarPlayer(UiContext& ctx, const ReferenceCanvas& canvas, const fcm::Game& game) {
    const auto star = starPlayer(game.lastSeasonAwards());
    if (star.first.empty()) return;

    const int center = 262;
    const int y = 944;
    canvas.sprite(ctx, "sprites/star.png", center - 200, y + 8, 40, 40);
    canvas.sprite(ctx, "sprites/star.png", center + 160, y + 8, 40, 40);
    canvas.textCenter(ctx, star.first + (star.second.empty() ? "" : " (" + star.second + ")"),
                      center, y + 8, kSpecWhite, 24);
    canvas.textCenterBold(ctx, "Star Player", center, y + 40, kSpecStarGold, 20);
}

} // namespace

void drawEndGameScreen(UiContext& ctx, const SDL_Rect& area) {
    const ReferenceCanvas canvas(area);
    const fcm::Game& game = *ctx.game;

    fillRect(ctx, canvas, 0, 0, kReferenceWidth, kReferenceHeight, kSpecBlack);

    fillRect(ctx, canvas, 0, 0, kReferenceWidth, 145, kSpecBlack);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent90_.png", 0, 0, kReferenceWidth, 145);
    canvas.textCenterBold(ctx, "Full Time", kReferenceWidth / 2, 30, kSpecWhite, 68);

    const int headerX = 167;
    const int headerY = 92;
    const int headerWidth = 190;
    const int headerHeight = 80;
    canvas.sprite(ctx, "sprites/Square_7_.png", headerX, headerY, headerWidth, headerHeight);
    canvas.sprite(ctx, "sprites/gradientheaderRounded.png", headerX, headerY + 57,
                  headerWidth, 23);
    fillRect(ctx, canvas, headerX, headerY + 57, headerWidth, 23, kSpecTitleBlue);
    canvas.textCenterBold(ctx, "Premier League", kReferenceWidth / 2, headerY + 59, kSpecWhite, 13);

    drawStandings(ctx, canvas, game);
    drawAwards(ctx, canvas, game);
    drawBoard(ctx, canvas, game);
    drawStarPlayer(ctx, canvas, game);

    drawFooterButton(ctx, canvas, 0, 1046, 262, "CONTINUE", "tab", "main", true);
    drawFooterButton(ctx, canvas, 262, 1046, 262, "NEW SEASON", "new-season", "",
                     game.seasonFinished());
}

} // namespace fcm::ui
