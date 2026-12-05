// Tela de táticas: mentalidade, pressão, ritmo, formação e effectiveness tática.
//
// Os valores mostrados são os eixos táticos realmente aplicados (1..20), a
// formação/mentalidade do jogo, a química do elenco e os presets disponíveis.

#include "screens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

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

// Rótulos em inglês dos oito eixos táticos (1..20).
constexpr std::array<const char*, 8> kAxisLabels{
    "Mentality", "Pressing", "Tempo", "Team Width",
    "Defence Width", "Defence Line", "Defensive Balance", "Distribution"};

constexpr std::array<fcm::TacticalAxis, 8> kAxes{
    fcm::TacticalAxis::Mentality, fcm::TacticalAxis::Pressing, fcm::TacticalAxis::Tempo,
    fcm::TacticalAxis::TeamWidth, fcm::TacticalAxis::DefenceWidth,
    fcm::TacticalAxis::DefenceLine, fcm::TacticalAxis::DefensiveBalance,
    fcm::TacticalAxis::Distribution};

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

// O shell (sdl_main) só despacha ações que ele próprio conhece, então o
// ajuste dos eixos e a aplicação de presets são detectados aqui.
struct MouseState {
    int x{};
    int y{};
    bool down{};
    bool clicked{};
};

MouseState& mouseState() {
    static MouseState state;
    static bool wasDown = false;
    int x = 0;
    int y = 0;
    const Uint32 buttons = SDL_GetMouseState(&x, &y);
    const bool down = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    state.x = x;
    state.y = y;
    state.down = down;
    state.clicked = down && !wasDown;
    wasDown = down;
    return state;
}

bool hit(const MouseState& mouse, const SDL_Rect& rect) {
    return mouse.x >= rect.x && mouse.x <= rect.x + rect.w && mouse.y >= rect.y &&
           mouse.y <= rect.y + rect.h;
}

} // namespace

void drawTacticsScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    MouseState& mouse = mouseState();
    const auto formation = ctx.game->formation();
    const int selected = ctx.selected("tactics");

    const SDL_Rect header{area.x, area.y, area.w, 52};
    shellvis::drawHeaderBand(ctx, header);

    const SDL_Rect back{area.x + 12, area.y + 8, 112, 36};
    shellvis::drawButton(ctx, back, "BACK", false);
    ctx.addButton(UiButton{back, "BACK", "tab", "main", -1, false});

    drawCentered(ctx, "Tactical Effectiveness", area.x + area.w / 2, area.y + 13, kText, 22);
    drawSprite(ctx, "sprites/Tactics.png", area.x + area.w - 46, area.y + 6, 38, 38);

    // Química real do grupo e do onze escalado.
    const std::string chemistry = "Chemistry " + std::to_string(ctx.game->chemistry().chemistry()) +
                                  "%  |  XI " +
                                  std::to_string(ctx.game->lineup().chemistryScore());
    ctx.textRight(chemistry, area.x + area.w - 56, area.y + 20, kTextDim, 12);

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
        // Valor real do eixo tático correspondente (1..20).
        const int axisValue = ctx.game->tacticsModule().get(kAxes[static_cast<std::size_t>(i)]);
        ctx.text(std::to_string(axisValue) + "/20", barX + 5 * step + 6, barY - 2, kTextDim, 12);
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

    // --- Presets disponíveis (clique para aplicar) ---------------------------
    const int presetX = side.x + 100;
    const int presetRight = side.x + side.w - 16;
    const int presetLineHeight = 14;
    std::vector<std::pair<std::string, SDL_Rect>> presetHits;
    {
        int cursorX = presetX;
        int cursorY = side.y + 14;
        ctx.text("Presets:", cursorX, cursorY, kTextDim, 10);
        cursorX += ctx.textWidth("Presets: ", 10);
        for (const std::string& preset : ctx.game->tacticsModule().presetNames()) {
            const int width = ctx.textWidth(preset, 10);
            if (cursorX + width > presetRight && cursorX > presetX) {
                cursorX = presetX;
                cursorY += presetLineHeight;
            }
            if (cursorY > side.y + 34) break;
            ctx.text(preset, cursorX, cursorY, kAccent, 10);
            presetHits.emplace_back(preset, SDL_Rect{cursorX, cursorY - 2, width, presetLineHeight});
            cursorX += width + ctx.textWidth(" · ", 10);
        }
    }
    for (const auto& [preset, rect] : presetHits) {
        if (!mouse.clicked || !hit(mouse, rect)) continue;
        if (ctx.game->applyTacticalPreset(preset)) {
            ctx.status = "Tactical preset applied: " + preset + ".";
        } else {
            ctx.status = "Could not apply preset: " + preset + ".";
        }
    }

    // --- Eixos táticos (1..20) com ajuste +/- -------------------------------
    const int axesTop = stripY + 62;
    const int panelBottom = side.y + contentHeight;
    const int gridTop = axesTop + 18;
    const int available = panelBottom - gridTop - 4;
    const int rowHeight = std::clamp(available / 4, 14, 20);
    const int columnWidth = (side.w - 32) / 2;

    const SDL_Rect minusButton{side.x + side.w - 16 - 30 * 2 - 6, axesTop - 4, 28, 20};
    const SDL_Rect plusButton{side.x + side.w - 16 - 30, axesTop - 4, 28, 20};
    const bool minusHovered = hit(mouse, minusButton);
    const bool plusHovered = hit(mouse, plusButton);
    ctx.textBold("Tactical Axes", side.x + 16, axesTop, kAccent, 13);
    shellvis::drawButton(ctx, minusButton, "-", minusHovered);
    shellvis::drawButton(ctx, plusButton, "+", plusHovered);
    ctx.addButton(UiButton{minusButton, "-", "tactics-axis-down", "", -1, minusHovered});
    ctx.addButton(UiButton{plusButton, "+", "tactics-axis-up", "", -1, plusHovered});

    const int axisSelection = std::clamp(ctx.selected("tactics.axis"), 0, 7);
    for (int i = 0; i < 8; ++i) {
        const int column = i / 4;
        const int line = i % 4;
        const int x = side.x + 16 + column * columnWidth;
        const int y = gridTop + line * rowHeight;
        const SDL_Rect entry{x, y - 2, columnWidth - 6, rowHeight};
        const bool axisSelected = i == axisSelection;
        if (axisSelected) ctx.selectionBar(entry);
        ctx.text(kAxisLabels[static_cast<std::size_t>(i)], x + 4, y,
                 axisSelected ? kAccent : kTextDim, 12);
        const int value = ctx.game->tacticsModule().get(kAxes[static_cast<std::size_t>(i)]);
        ctx.textRight(std::to_string(value) + "/20", x + columnWidth - 10, y,
                      axisSelected ? kAccent : kText, 12);
        if (mouse.clicked && hit(mouse, entry)) ctx.setSelected("tactics.axis", i);
    }

    if (mouse.clicked && (hit(mouse, minusButton) || hit(mouse, plusButton))) {
        const auto axis = kAxes[static_cast<std::size_t>(axisSelection)];
        const int current = ctx.game->tacticsModule().get(axis);
        const int next = std::clamp(current + (hit(mouse, plusButton) ? 1 : -1),
                                    fcm::TacticsModule::kMinValue, fcm::TacticsModule::kMaxValue);
        if (ctx.game->setTacticalAxis(axis, next)) {
            ctx.status = std::string(kAxisLabels[static_cast<std::size_t>(axisSelection)]) + ": " +
                         std::to_string(current) + " -> " + std::to_string(next) + ".";
        } else {
            ctx.status = "Could not change the tactical axis.";
        }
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
