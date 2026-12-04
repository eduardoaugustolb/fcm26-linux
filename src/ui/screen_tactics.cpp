// Tela de táticas: mentalidade, pressão, ritmo, formação e effectiveness tática.

#include "screens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace fcm::ui {
namespace {

struct TacticTile {
    const char* label;
    const char* sprite;
};

constexpr std::array<TacticTile, 11> kTacticTiles{{
    {"Shooting and Finishing", "shootingfinishing.png"},
    {"Attacking Set Plays", "attsetplays.png"},
    {"Attacking From Crosses", "attcrosses.png"},
    {"Attacking from Wide Areas", "attwide.png"},
    {"Attacking Centrally", "attcentral.png"},
    {"Defending Set Plays", "defsetplays.png"},
    {"Defending Crosses", "defcrosses.png"},
    {"Defending in Wide areas", "defendingwide.png"},
    {"Defending Centrally", "defendingcentrally.png"},
    {"Defending the Penalty Box", "defthebox.png"},
    {"High Press", "HighPress.png"},
}};

void drawCentered(UiContext& ctx, const std::string& value, int centerX, int y, Color color,
                  int size) {
    ctx.text(value, centerX - ctx.textWidth(value, size) / 2, y, color, size);
}

void drawSprite(UiContext& ctx, const std::string& sprite, int x, int y, int w, int h) {
    if (ctx.spriteReady(sprite)) ctx.sprite(sprite, x, y, w, h);
}

void drawTacticCard(UiContext& ctx, const TacticTile& tile, const SDL_Rect& rect) {
    ctx.panel(rect, kPanel, kPanelBorder);
    const int iconSize = std::max(28, std::min(rect.w / 3, rect.h - 30));
    drawSprite(ctx, std::string("sprites/") + tile.sprite, rect.x + (rect.w - iconSize) / 2,
               rect.y + 6, iconSize, iconSize);
    const SDL_Rect footer{rect.x, rect.y + rect.h - 27, rect.w, 27};
    ctx.panel(footer, kBackground, kBackground);
    drawCentered(ctx, tile.label, rect.x + rect.w / 2, rect.y + rect.h - 23, kText, 11);
}

} // namespace

void drawTacticsScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto formation = ctx.game->formation();
    const int selected = ctx.selected("tactics");

    const SDL_Rect header{area.x, area.y, area.w, 52};
    ctx.panel(header, kButton, kPanelBorder);

    const SDL_Rect back{area.x + 12, area.y + 8, 112, 36};
    ctx.button(back, "BACK", false);
    ctx.addButton(UiButton{back, "BACK", "tab", "main", -1, false});

    drawCentered(ctx, "Tactical Effectiveness", area.x + area.w / 2, area.y + 13, kText, 22);
    drawSprite(ctx, "sprites/Tactics.png", area.x + area.w - 46, area.y + 6, 38, 38);

    const int contentTop = area.y + 64;
    const int contentHeight = std::max(180, area.h - 76);
    const int sideWidth = std::clamp(area.w / 3, 340, 440);
    const SDL_Rect side{area.x + 12, contentTop, sideWidth, contentHeight};
    ctx.panel(side, kBackground, kPanelBorder);

    ctx.textBold("Tactical", side.x + 16, side.y + 12, kAccent, 18);
    const std::array<const char*, 3> labels{"Mentality", "High Pressing", "Playing Style"};
    const std::array<const char*, 3> icons{
        "MentalityIcon.png", "BehaviourIcon.png", "PlayingStyleIcon.png"};
    const std::array<int, 3> values{formation.mentality, formation.pressing, formation.tempo};

    int rowY = side.y + 46;
    for (int i = 0; i < 3; ++i) {
        const SDL_Rect row{side.x + 8, rowY - 5, side.w - 16, 50};
        if (i == selected) ctx.selectionBar(row);
        drawSprite(ctx, std::string("sprites/") + icons[static_cast<std::size_t>(i)], row.x + 8,
                   row.y + 4, 34, 40);
        ctx.text(labels[static_cast<std::size_t>(i)], row.x + 52, row.y + 5,
                 i == selected ? kAccent : kText, 15);
        const int value = std::clamp(values[static_cast<std::size_t>(i)], 1, 5);
        const int barX = row.x + 52;
        const int barY = row.y + 29;
        const int step = 31;
        for (int level = 1; level <= 5; ++level) {
            const SDL_Rect cell{barX + (level - 1) * step, barY, 25, 9};
            ctx.panel(cell, level <= value ? kAccent : kPanelAlt, kPanelBorder);
        }
        ctx.textRight(std::to_string(value), row.x + row.w - 10, row.y + 6,
                      i == selected ? kAccent : kText, 15);
        rowY += 55;
    }

    const SDL_Rect formationCard{side.x + 8, rowY + 2, side.w - 16, 106};
    ctx.panel(formationCard, kPanel, kPanelBorder);
    ctx.textBold("Formation", formationCard.x + 14, formationCard.y + 10, kAccent, 16);
    drawSprite(ctx, "sprites/Formation.png", formationCard.x + 14, formationCard.y + 38, 56, 56);
    ctx.textBold(formation.name, formationCard.x + 82, formationCard.y + 40, kText, 17);
    ctx.text("Tactical", formationCard.x + 82, formationCard.y + 67, kTextDim, 13);
    ctx.textRight(std::to_string(static_cast<int>(std::lround(ctx.game->teamStrength()))),
                  formationCard.x + formationCard.w - 14, formationCard.y + 66, kText, 15);

    const int playstyleY = formationCard.y + formationCard.h + 14;
    ctx.textBold("Playing Style", side.x + 16, playstyleY, kAccent, 16);
    const std::array<const char*, 4> playstyleNames{
        "Build Play", "Direct", "Long Ball", "Counter Attack"};
    const std::array<const char*, 4> playstyleSprites{
        "attcentral.png", "directplay.png", "longball.png", "attwide.png"};
    const int stripY = playstyleY + 30;
    const int cellWidth = (side.w - 24) / 4;
    for (int i = 0; i < 4; ++i) {
        const int cellX = side.x + 12 + i * cellWidth;
        drawSprite(ctx, std::string("sprites/") + playstyleSprites[static_cast<std::size_t>(i)],
                   cellX + (cellWidth - 42) / 2, stripY, 42, 42);
        drawCentered(ctx, playstyleNames[static_cast<std::size_t>(i)], cellX + cellWidth / 2,
                     stripY + 46, kTextDim, 10);
    }

    const SDL_Rect pitch{side.x + side.w + 12, contentTop,
                         std::max(320, area.w - sideWidth - 36), contentHeight};
    ctx.panel(pitch, kBackground, kPanelBorder);
    const SDL_Rect field{pitch.x + 8, pitch.y + 8, pitch.w - 16, pitch.h - 16};
    for (int y = field.y; y < field.y + field.h; y += 128) {
        for (int x = field.x; x < field.x + field.w; x += 128) {
            drawSprite(ctx, "sprites/grassnolines.png", x, y,
                       std::min(128, field.x + field.w - x), std::min(128, field.y + field.h - y));
        }
    }
    drawSprite(ctx, "sprites/_pitch_lines.png", field.x, field.y, field.w, field.h);
    drawSprite(ctx, "sprites/centrecircle_0.png", field.x + (field.w - 190) / 2,
               field.y + (field.h - 190) / 2, 190, 190);

    constexpr int gapX = 12;
    constexpr int gapY = 12;
    const int cardWidth = (field.w - gapX * 4) / 3;
    const int cardHeight = (field.h - gapY * 5) / 4;
    const std::array<int, 11> cells{0, 1, 2, 4, 3, 5, 6, 7, 8, 9, 10};
    for (int i = 0; i < static_cast<int>(cells.size()); ++i) {
        const int column = i % 3;
        const int row = i / 3;
        const SDL_Rect card{field.x + gapX + column * (cardWidth + gapX),
                            field.y + gapY + row * (cardHeight + gapY), cardWidth, cardHeight};
        drawTacticCard(ctx, kTacticTiles[static_cast<std::size_t>(cells[static_cast<std::size_t>(i)])],
                       card);
    }
}

} // namespace fcm::ui
