// Tela de treino: planner, foco, intensidade e estado dos jogadores.

#include <algorithm>
#include <array>
#include <string>

#include "screens.hpp"

namespace fcm::ui {
namespace {

constexpr Color kPlannerGreen{19, 151, 23};
constexpr Color kPlannerDark{29, 29, 29};
constexpr Color kPlannerButton{254, 199, 1};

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

void drawSpriteButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label) {
    if (ctx.spriteReady("sprites/button-h100---normal.png")) {
        ctx.sprite("sprites/button-h100---normal.png", rect.x, rect.y, rect.w, rect.h);
    } else {
        ctx.panel(rect, kPlannerButton, kPanelBorder);
    }
    centeredText(ctx, label, rect, kPlannerDark, 15, true);
}

void drawKeyCap(UiContext& ctx, const std::string& key, int x, int y) {
    const int width = std::max(22, ctx.textWidth(key, 12) + 12);
    SDL_Rect cap{x, y, width, 22};
    ctx.panel(cap, kPanelAlt, kPanelBorder);
    centeredText(ctx, key, cap, kText, 12, true);
}

const char* focusName(fcm::TrainingFocus focus) {
    switch (focus) {
    case fcm::TrainingFocus::Fitness: return "Fitness";
    case fcm::TrainingFocus::Attacking: return "Attacking";
    case fcm::TrainingFocus::Defending: return "Defending";
    case fcm::TrainingFocus::Passing: return "Passing";
    case fcm::TrainingFocus::Goalkeeping: return "Goalkeeping";
    case fcm::TrainingFocus::Recovery: return "Recovery";
    }
    return "Fitness";
}

} // namespace

void drawTrainingScreen(UiContext& ctx, const SDL_Rect& area) {
    const int panelWidth = std::min(760, area.w - 36);
    const int panelHeight = std::min(area.h - 12, 900);
    SDL_Rect panel{area.x + (area.w - panelWidth) / 2, area.y + 6, panelWidth, panelHeight};

    if (ctx.spriteReady("sprites/non-interactivebase-opaque-50-frame-256px.png")) {
        ctx.sprite("sprites/non-interactivebase-opaque-50-frame-256px.png", panel.x, panel.y,
                   panel.w, panel.h);
    } else {
        ctx.panel(panel, kPanel, kPanelBorder);
    }

    SDL_Rect header{panel.x + 8, panel.y + 6, panel.w - 16, 50};
    if (ctx.spriteReady("sprites/header_main_-_frame_256px.png")) {
        ctx.sprite("sprites/header_main_-_frame_256px.png", header.x, header.y, header.w,
                   header.h);
    } else {
        ctx.panel(header, kBar, kPanelBorder);
    }
    centeredText(ctx, "Training Planner", header, kText, 22, true);
    if (ctx.spriteReady("sprites/Training_Icon.png")) {
        ctx.sprite("sprites/Training_Icon.png", header.x + header.w - 54, header.y + 5, 48, 30);
    }

    SDL_Rect planner{panel.x + 18, header.y + header.h + 12, panel.w - 36, 122};
    ctx.panel(planner, kPanel, kPanelBorder);
    if (ctx.spriteReady("sprites/gradientheader.png")) {
        ctx.sprite("sprites/gradientheader.png", planner.x + 1, planner.y + 1, planner.w - 2, 28);
    }
    ctx.textBold("Training Intensity", planner.x + 12, planner.y + 7, kPlannerDark, 15);
    drawKeyCap(ctx, "I", planner.x + planner.w - 36, planner.y + 5);

    const std::array<fcm::TrainingIntensity, 3> intensities{
        fcm::TrainingIntensity::Light, fcm::TrainingIntensity::Normal,
        fcm::TrainingIntensity::Intense};
    const int intensityWidth = 118;
    for (std::size_t i = 0; i < intensities.size(); ++i) {
        SDL_Rect item{planner.x + 12 + static_cast<int>(i) * (intensityWidth + 8),
                      planner.y + 34, intensityWidth, 28};
        const bool selected = intensities[i] == ctx.game->trainingIntensity();
        ctx.panel(item, selected ? kPlannerGreen : kPanelAlt, kPanelBorder);
        centeredText(ctx, fcm::intensityName(intensities[i]), item,
                     selected ? kText : kTextDim, 14, selected);
    }

    ctx.textBold("Training Focus", planner.x + planner.w - 172, planner.y + 7, kPlannerDark, 15);
    drawKeyCap(ctx, "1-6", planner.x + planner.w - 44, planner.y + 5);

    const std::array<fcm::TrainingFocus, 6> focuses{
        fcm::TrainingFocus::Fitness, fcm::TrainingFocus::Attacking,
        fcm::TrainingFocus::Defending, fcm::TrainingFocus::Passing,
        fcm::TrainingFocus::Goalkeeping, fcm::TrainingFocus::Recovery};
    const int focusWidth = (planner.w - 24 - 5 * 6) / 6;
    for (std::size_t i = 0; i < focuses.size(); ++i) {
        SDL_Rect item{planner.x + 12 + static_cast<int>(i) * (focusWidth + 6), planner.y + 66,
                      focusWidth, 40};
        const bool selected = focuses[i] == ctx.game->trainingFocus();
        if (selected) {
            ctx.selectionBar(item);
        } else {
            ctx.panel(item, kPanelAlt, kPanelBorder);
        }
        centeredText(ctx, focusName(focuses[i]), item, selected ? kText : kTextDim, 13, selected);
    }

    const int footerHeight = 58;
    SDL_Rect footer{panel.x + 1, panel.y + panel.h - footerHeight - 1, panel.w - 2, footerHeight};
    if (ctx.spriteReady("sprites/gradientheader.png")) {
        ctx.sprite("sprites/gradientheader.png", footer.x, footer.y, footer.w, footer.h);
    } else {
        ctx.panel(footer, kBar, kPanelBorder);
    }

    const int backWidth = 68;
    const int submitWidth = (footer.w - backWidth) * 45 / 100;
    const int tacticalWidth = footer.w - backWidth - submitWidth;
    SDL_Rect back{footer.x, footer.y, backWidth, footer.h};
    SDL_Rect tactical{back.x + backWidth, footer.y, tacticalWidth, footer.h};
    SDL_Rect submit{tactical.x + tacticalWidth, footer.y, submitWidth, footer.h};
    drawSpriteButton(ctx, back, "");
    if (ctx.spriteReady("sprites/backarrow-normal.png")) {
        ctx.sprite("sprites/backarrow-normal.png", back.x + 14, back.y + 9, 40, 40);
    }
    drawSpriteButton(ctx, tactical, "Tactical Effectiveness");
    drawSpriteButton(ctx, submit, "Submit");
    drawKeyCap(ctx, "Enter", submit.x + submit.w - 54, submit.y + 18);
    ctx.addButton(UiButton{back, "", "tab", "main", -1, false});

    const int listTop = planner.y + planner.h + 10;
    const int listBottom = footer.y - 8;
    SDL_Rect list{panel.x + 12, listTop, panel.w - 24, std::max(40, listBottom - listTop)};
    ctx.panel(list, kPlannerDark, kPanelBorder);
    ctx.textBold("Squad", list.x + 10, list.y + 6, kText, 15);
    drawKeyCap(ctx, "R", list.x + list.w - 62, list.y + 3);
    ctx.text("descanso", list.x + list.w - 35, list.y + 7, kTextDim, 12);

    const int columnY = list.y + 32;
    const int rowHeight = 21;
    const int visible = std::max(1, (list.h - 38) / rowHeight);
    const auto& squad = ctx.game->trainingSquad().all();
    const int maxOffset = std::max(0, static_cast<int>(squad.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("training"), 0, maxOffset);
    ctx.setScrollOffset("training", offset);

    const int nameX = list.x + 10;
    const int ovrX = list.x + 260;
    const int potentialX = list.x + 322;
    const int fitnessX = list.x + 402;
    const int moraleX = list.x + 478;
    const int injuryX = list.x + list.w - 38;
    ctx.text("OVR", ovrX, columnY, kTextDim, 12);
    ctx.text("POT", potentialX, columnY, kTextDim, 12);
    ctx.text("Fitness", fitnessX, columnY, kTextDim, 12);
    ctx.text("Morale", moraleX, columnY, kTextDim, 12);

    for (std::size_t i = static_cast<std::size_t>(offset); i < squad.size(); ++i) {
        const int y = columnY + 18 + static_cast<int>(i - static_cast<std::size_t>(offset)) * rowHeight;
        if (y + rowHeight > list.y + list.h) break;
        const auto& player = squad[i];
        ctx.text(player.name, nameX, y, player.injured ? kBad : kText, 14);
        ctx.text(std::to_string(player.rating), ovrX, y, kText, 14);
        ctx.text(std::to_string(player.potential), potentialX, y, kText, 14);
        ctx.text(std::to_string(player.fitness), fitnessX, y, kText, 14);
        ctx.text(std::to_string(player.morale), moraleX, y, kText, 14);
        if (player.injured) {
            if (ctx.spriteReady("sprites/injuredicon.png")) {
                ctx.sprite("sprites/injuredicon.png", injuryX, y - 4, 28, 24);
            }
            ctx.text(std::string(fcm::injuryTypeName(player.injuryType)), injuryX - 92, y,
                     kBad, 12);
        }
    }
    ctx.scrollbar(list, offset, static_cast<int>(squad.size()), visible);
}

} // namespace fcm::ui
