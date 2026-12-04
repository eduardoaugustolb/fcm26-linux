// Tela pré-jogo: confronto, escalação no campo, reservas e ações da partida.

#include "screens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_set>
#include <vector>

namespace fcm::ui {
namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr Color kPitchBase{7, 25, 37};
constexpr Color kPitchLines{57, 79, 139};
constexpr Color kOppositionBlue{21, 52, 130};
constexpr Color kHeaderBlue{7, 122, 253};
constexpr Color kScoutBlue{58, 104, 209};
constexpr Color kDarkPanel{36, 33, 33};

struct PreMatchLayout {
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

PreMatchLayout makeLayout(const SDL_Rect& area) {
    PreMatchLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const PreMatchLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
}

void drawCentered(UiContext& ctx, const PreMatchLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void addButton(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
               const std::string& label, const std::string& action, const std::string& argument) {
    UiButton button;
    button.rect = layout.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;
    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

int averageRating(const std::vector<fcm::TrainablePlayer>& players, fcm::Position position) {
    int total = 0;
    int count = 0;
    for (const auto& player : players) {
        if (player.position == position) {
            total += player.rating;
            ++count;
        }
    }
    return count == 0 ? 0 : (total + count / 2) / count;
}

int averageRating(const std::vector<fcm::Player>& players, fcm::Position position) {
    int total = 0;
    int count = 0;
    for (const auto& player : players) {
        if (player.position == position) {
            total += player.rating;
            ++count;
        }
    }
    return count == 0 ? 0 : (total + count / 2) / count;
}

const fcm::Club* findOpponent(const fcm::Game& game) {
    const std::string opponentName = game.nextOpponent();
    if (opponentName.empty()) return nullptr;
    for (const auto& club : game.league()) {
        if (club.name == opponentName) return &club;
    }
    return nullptr;
}

void drawRatingRow(UiContext& ctx, const PreMatchLayout& layout, float centerX, float y,
                   const char* label, int homeRating, int awayRating) {
    const std::string values = std::to_string(homeRating) + "  -  " + std::to_string(awayRating);
    drawCentered(ctx, layout, label, centerX, y, kTextDim, 12, true);
    drawCentered(ctx, layout, values, centerX, y + 18, kText, 17, true);
}

void drawPlayerToken(UiContext& ctx, const PreMatchLayout& layout, float x, float y,
                     const fcm::TrainablePlayer& player, fcm::Position position) {
    constexpr float tokenWidth = 92.0f;
    constexpr float tokenHeight = 96.0f;
    fillRect(ctx, layout, x, y, tokenWidth, tokenHeight, kPanel);
    ctx.panel(layout.rect(x, y, tokenWidth, tokenHeight), kPanel, kPanelBorder);
    drawSprite(ctx, "sprites/Button_blank.png", layout, x + 26, y + 4, 40, 40);
    drawCentered(ctx, layout, std::to_string(player.rating), x + tokenWidth / 2, y + 11,
                 kText, 18, true);
    drawCentered(ctx, layout, clippedText(ctx, player.name, 88, 11), x + tokenWidth / 2,
                 y + 48, kText, 11, true);
    drawCentered(ctx, layout, fcm::positionName(position), x + tokenWidth / 2, y + 68,
                 kTextDim, 9);
    fillRect(ctx, layout, x + 30, y + 82, 32, 14, kDarkPanel);
    drawCentered(ctx, layout, std::to_string(player.fitness), x + tokenWidth / 2, y + 83,
                 player.fitness >= 80 ? kGood : kBad, 9, true);
}

void drawFormation(UiContext& ctx, const PreMatchLayout& layout,
                   const std::vector<fcm::TrainablePlayer>& xi,
                   const fcm::Formation& formation) {
    const SDL_Rect field = layout.rect(10, 147, 504, 626);
    fillRect(ctx, layout, 10, 147, 504, 626, kPitchBase);
    ctx.panel(field, kPitchBase, kPanelBorder);
    drawSprite(ctx, "sprites/gradientheader.png", layout, 10, 147, 504, 38);
    drawCentered(ctx, layout, "PREDICTED LINE UP", 262, 158, kText, 12, true);

    drawSprite(ctx, "sprites/Square_6_.png", layout, 344, 151, 158, 36);
    drawCentered(ctx, layout, formation.name, 423, 160, kText, 18, true);

    drawSprite(ctx, "sprites/Badge7b.png", layout, 18, 151, 50, 50);
    drawSprite(ctx, "sprites/Info_002_Icon.png", layout, 27, 160, 32, 32);
    addButton(ctx, layout, 18, 151, 50, 50, "Effective rating", "effective-rating-info",
              "pre-match");

    drawSprite(ctx, "sprites/grassnolines.png", layout, 82, 190, 360, 570);
    drawSprite(ctx, "sprites/_pitch_lines.png", layout, 82, 190, 360, 570);
    drawSprite(ctx, "sprites/centrecircle_0.png", layout, 162, 375, 200, 200);
    fillRect(ctx, layout, 82, 485, 360, 3, kPitchLines);

    struct Row {
        fcm::Position position;
        float y;
    };
    const std::array<Row, 4> rows{{
        {fcm::Position::Forward, 210},
        {fcm::Position::Midfielder, 330},
        {fcm::Position::Defender, 470},
        {fcm::Position::Goalkeeper, 640},
    }};

    for (const auto& row : rows) {
        std::vector<int> indexes;
        for (std::size_t i = 0; i < xi.size(); ++i) {
            const fcm::Position position = i < formation.slots.size()
                                               ? formation.slots[i]
                                               : xi[i].position;
            if (position == row.position) indexes.push_back(static_cast<int>(i));
        }
        if (indexes.empty()) continue;
        const float spacing = 360.0f / static_cast<float>(indexes.size());
        for (std::size_t slot = 0; slot < indexes.size(); ++slot) {
            const int index = indexes[slot];
            const fcm::Position position = index < static_cast<int>(formation.slots.size())
                                               ? formation.slots[static_cast<std::size_t>(index)]
                                               : xi[static_cast<std::size_t>(index)].position;
            const float x = 82 + spacing * static_cast<float>(slot) + (spacing - 92.0f) / 2;
            drawPlayerToken(ctx, layout, x, row.y, xi[static_cast<std::size_t>(index)], position);
        }
    }
}

void drawBackupColumn(UiContext& ctx, const PreMatchLayout& layout, float x, float y,
                      float w, float h, const std::string& title,
                      const std::vector<std::string>& names,
                      const std::vector<std::string>& details,
                      const std::string& scrollKey) {
    fillRect(ctx, layout, x, y, w, h, kPanelAlt);
    ctx.panel(layout.rect(x, y, w, h), kPanelAlt, kPanelBorder);
    fillRect(ctx, layout, x, y, w, 30, kHeaderBlue);
    ctx.textBold(title, layout.x(x + 10), layout.y(y + 8), kText, layout.font(14));

    const int rowHeight = 25;
    const int visible = std::max(1, static_cast<int>(std::lround((h - 38) / rowHeight)));
    const int maxOffset = std::max(0, static_cast<int>(names.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(scrollKey), 0, maxOffset);
    ctx.setScrollOffset(scrollKey, offset);

    int rowY = static_cast<int>(std::lround(y + 36));
    for (std::size_t i = static_cast<std::size_t>(offset); i < names.size(); ++i) {
        if (rowY + rowHeight > static_cast<int>(std::lround(y + h - 4))) break;
        const std::string name = clippedText(ctx, names[i], static_cast<int>(std::lround(w * 0.58f)), 11);
        ctx.text(name, layout.x(x + 9), layout.y(rowY), kText, layout.font(11));
        ctx.textRight(details[i], layout.x(x + w - 9), layout.y(rowY), kTextDim, layout.font(11));
        rowY += rowHeight;
    }

    ctx.scrollbar(layout.rect(x + 4, y + 32, w - 8, h - 36), offset,
                  static_cast<int>(names.size()), visible);
}

} // namespace

void drawPreMatchScreen(UiContext& ctx, const SDL_Rect& area) {
    const PreMatchLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const auto& league = game.league();
    const int userClubIndex = std::clamp(game.userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& ownClub = league[static_cast<std::size_t>(userClubIndex)];
    const fcm::Club* opponent = findOpponent(game);
    const auto xi = game.startingXI();
    const auto& formation = game.formation();

    fillRect(ctx, layout, 0, 0, kLogicalWidth, kLogicalHeight, kBackground);

    fillRect(ctx, layout, 0, 0, 524, 99, kDarkPanel);
    ctx.panel(layout.rect(0, 0, 524, 99), kDarkPanel, kPanelBorder);

    fillRect(ctx, layout, 0, 0, 262, 99, kPitchBase);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 18, 6, 60, 60);
    ctx.kitStrip(layout.x(33), layout.y(21), layout.length(30), layout.length(30), ownClub.kitColors);
    drawCentered(ctx, layout, clippedText(ctx, ownClub.name, 170, 15), 170, 10, kText, 15, true);

    if (opponent != nullptr) {
        fillRect(ctx, layout, 262, 0, 262, 99, kOppositionBlue);
        drawSprite(ctx, "sprites/Button_blank.png", layout, 446, 6, 60, 60);
        ctx.kitStrip(layout.x(461), layout.y(21), layout.length(30), layout.length(30), opponent->kitColors);
        drawCentered(ctx, layout, clippedText(ctx, opponent->name, 170, 15), 354, 10, kText, 15, true);
    } else {
        fillRect(ctx, layout, 262, 0, 262, 99, kOppositionBlue);
        drawCentered(ctx, layout, game.nextOpponent().empty() ? "SEM OPONENTE" : game.nextOpponent(),
                     354, 18, kText, 15, true);
    }

    drawCentered(ctx, layout, "VS", 262, 24, kText, 17, true);
    const std::string roundLabel = game.nextRoundLabel();
    const std::string dateLabel = game.nextRoundDate();
    if (!roundLabel.empty()) drawCentered(ctx, layout, roundLabel, 130, 49, kTextDim, 11);
    if (!dateLabel.empty()) drawCentered(ctx, layout, dateLabel, 394, 49, kTextDim, 11);

    const int ownDef = averageRating(xi, fcm::Position::Defender);
    const int ownMid = averageRating(xi, fcm::Position::Midfielder);
    const int ownAtt = averageRating(xi, fcm::Position::Forward);
    int awayDef = 0;
    int awayMid = 0;
    int awayAtt = 0;
    if (opponent != nullptr) {
        awayDef = averageRating(opponent->players, fcm::Position::Defender);
        awayMid = averageRating(opponent->players, fcm::Position::Midfielder);
        awayAtt = averageRating(opponent->players, fcm::Position::Forward);
    }
    drawRatingRow(ctx, layout, 130, 65, "DEF", ownDef, awayDef);
    drawRatingRow(ctx, layout, 262, 65, "MID", ownMid, awayMid);
    drawRatingRow(ctx, layout, 394, 65, "ATT", ownAtt, awayAtt);

    fillRect(ctx, layout, 0, 99, 524, 48, kBar);
    const float tacticsTabWidth = 168.0f;
    const char* tacticsTabs[] = {"Set as default tactics", "Last Game Tactics"};
    for (int i = 0; i < 2; ++i) {
        const float x = 158.0f + static_cast<float>(i) * tacticsTabWidth;
        ctx.button(layout.rect(x, 104, 160, 38), tacticsTabs[i], false);
        addButton(ctx, layout, x, 104, 160, 38, tacticsTabs[i],
                  i == 0 ? "set-default-tactics" : "last-game-tactics", "pre-match");
    }

    drawFormation(ctx, layout, xi, formation);

    std::vector<std::string> remainingNames;
    std::vector<std::string> remainingDetails;
    std::unordered_set<int> startingIds;
    for (const auto& player : xi) startingIds.insert(player.id);

    std::unordered_set<int> substituteIds;
    for (const auto& player : game.trainingSquad().bench()) substituteIds.insert(player.id);

    for (const auto& player : game.squad()) {
        if (startingIds.count(player.id) != 0 || substituteIds.count(player.id) != 0) continue;
        remainingNames.push_back(player.name);
        remainingDetails.push_back(std::to_string(player.rating) + "  " +
                                   fcm::positionName(player.position));
    }

    std::vector<std::string> substituteNames;
    std::vector<std::string> substituteDetails;
    for (const auto& player : game.trainingSquad().bench()) {
        substituteNames.push_back(player.name);
        substituteDetails.push_back(std::to_string(player.rating) + "  " +
                                    fcm::positionName(player.position));
    }

    const SDL_Rect scoutRect = layout.rect(10, 779, 246, 28);
    ctx.button(scoutRect, "Scout Report", false);
    addButton(ctx, layout, 10, 779, 246, 28, "Scout Report", "scout-report", "pre-match");
    const SDL_Rect managerRect = layout.rect(268, 779, 246, 28);
    ctx.button(managerRect, "MANAGERS REPORT", false);
    addButton(ctx, layout, 268, 779, 246, 28, "MANAGERS REPORT", "managers-report", "pre-match");

    drawBackupColumn(ctx, layout, 10, 811, 246, 245, "Remaining Players",
                     remainingNames, remainingDetails, "pre-match-remaining");
    drawBackupColumn(ctx, layout, 268, 811, 246, 245, "Substitutes",
                     substituteNames, substituteDetails, "pre-match-substitutes");

    const std::array<const char*, 4> actionLabels{"Team Selection", "Tactics", "Auto Pick", "Submit Team"};
    for (int i = 0; i < 4; ++i) {
        const float x = 8.0f + static_cast<float>(i) * 129.0f;
        ctx.button(layout.rect(x, 1066, 121, 58), actionLabels[i], false);
        if (i == 0) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "team-selection", "pre-match");
        } else if (i == 1) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "tab", "tactics");
        } else if (i == 2) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "auto-pick", "pre-match");
        } else {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "play", "");
        }
    }

    const auto& lastResult = game.lastResult();
    if (lastResult.home >= 0 && lastResult.away >= 0) {
        const std::string score = "Última partida: " + std::to_string(lastResult.homeGoals) + " x " +
                                  std::to_string(lastResult.awayGoals);
        drawCentered(ctx, layout, score, 262, 1128, kTextDim, 11);
    }
}

} // namespace fcm::ui
