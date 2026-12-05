// Tela HALF TIME.
//
// Layout Based no prefab "HalfTimePanel" observado em
// analysis/ui/screens/half-time.json (referência Unity 524x1136). O painel
// contém o cabeçalho da partida, a tabela de estatísticas, a base de Team
// Talks e o botão Continue.
//
// O placar e os números de cartões, faltas e escanteios vêm do relatório real
// da última partida. As métricas que não são registradas no relatório são
// exibidas como "-", nunca como valores estimados.

#include "screens.hpp"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis
namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr double kStatsWidth = 484.0;
constexpr double kStatsHeight = 300.0;
constexpr double kStatsHeaderHeight = 40.0;
constexpr double kStatsBarWidth = 404.46307;
constexpr double kStatsRowHeight = 23.63636;

constexpr int kTitleFontSize = 50;
constexpr int kTeamFontSize = 12;
constexpr int kTeamNameFontSize = 11;
constexpr int kLabelFontSize = 13;
constexpr int kValueFontSize = 20;
constexpr int kHeaderFontSize = 13;

const char* const kStatsLabels[] = {
    "Shot", "On", "Off", "Corners", "Fouls", "Y", "R#", "Pass", "Poss", "Acc", "XG",
};
constexpr int kStatsRowCount =
    static_cast<int>(sizeof(kStatsLabels) / sizeof(kStatsLabels[0]));

struct HalfTimeLayout {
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
        return std::max(1, static_cast<int>(std::lround(value * scale)));
    }

    SDL_Rect rect(float x, float y, float w, float h) const {
        return SDL_Rect{this->x(x), this->y(y), length(w), length(h)};
    }
};

HalfTimeLayout makeLayout(const SDL_Rect& area) {
    HalfTimeLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

Color specColor(const char* hex, Color fallback) {
    Color color{};
    return parseHexColor(hex, color) ? color : fallback;
}

void fillRect(UiContext& ctx, const HalfTimeLayout& layout, float x, float y, float w, float h,
              Color color, Uint8 alpha = 255) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const HalfTimeLayout& layout, const char* path, float x, float y,
                float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const HalfTimeLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;
    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

std::string clubStadium(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].stadium;
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

struct SideStats {
    int corners{};
    int fouls{};
    int yellows{};
    int reds{};
};

bool hasText(const std::string& value, const char* needle) {
    return value.find(needle) != std::string::npos;
}

SideStats countEvents(const fcm::MatchReport& report, int club) {
    SideStats stats;
    for (const fcm::MatchEventLine& event : report.events) {
        if (event.side != club) continue;
        if (hasText(event.text, "Escanteio")) ++stats.corners;
        if (hasText(event.text, "Falta de")) ++stats.fouls;
        if (hasText(event.text, "Cartão amarelo")) ++stats.yellows;
        if (hasText(event.text, "Cartão vermelho")) ++stats.reds;
    }
    return stats;
}

void drawStatsPanel(UiContext& ctx, const HalfTimeLayout& layout, const fcm::Game& game) {
    const fcm::MatchReport& report = game.lastResult();
    const bool hasMatch = report.home >= 0 && report.away >= 0;
    const Color white = specColor("#FFFFFF", kText);

    constexpr float panelX = 20.0f;
    constexpr float panelY = 270.0f;
    drawSprite(ctx, layout, "sprites/non-interactivebase-frame256px.png", panelX, panelY,
               kStatsWidth, kStatsHeight);

    const float headerHeight = kStatsHeaderHeight;
    const float barWidth = kStatsBarWidth;
    const float barX = panelX + (kStatsWidth - barWidth) / 2.0f;
    const float rowHeight = kStatsRowHeight;

    const std::string homeName = clubName(game, report.home);
    const std::string awayName = clubName(game, report.away);
    const int teamNameSize = layout.font(kTeamNameFontSize);

    drawCentered(ctx, layout, "HOMETEAM", panelX + kStatsWidth / 4.0f,
                 panelY + 3.0f, white, kTeamFontSize, true);
    drawCentered(ctx, layout, "AWAYTEAM", panelX + kStatsWidth * 3.0f / 4.0f,
                 panelY + 3.0f, white, kTeamFontSize, true);

    if (hasMatch) {
        const std::string homeLabel = clippedText(ctx, homeName, layout.length(220.0f), teamNameSize);
        const std::string awayLabel = clippedText(ctx, awayName, layout.length(220.0f), teamNameSize);
        drawCentered(ctx, layout, homeLabel, panelX + kStatsWidth / 4.0f,
                     panelY + 18.0f, white, kTeamNameFontSize);
        drawCentered(ctx, layout, awayLabel, panelX + kStatsWidth * 3.0f / 4.0f,
                     panelY + 18.0f, white, kTeamNameFontSize);
    }

    const SideStats homeStats = countEvents(report, report.home);
    const SideStats awayStats = countEvents(report, report.away);
    const std::string missing = "-";
    const std::string homeValues[kStatsRowCount] = {
        missing, missing, missing,
        hasMatch ? std::to_string(homeStats.corners) : missing,
        hasMatch ? std::to_string(homeStats.fouls) : missing,
        hasMatch ? std::to_string(homeStats.yellows) : missing,
        hasMatch ? std::to_string(homeStats.reds) : missing,
        missing, missing, missing, missing,
    };
    const std::string awayValues[kStatsRowCount] = {
        missing, missing, missing,
        hasMatch ? std::to_string(awayStats.corners) : missing,
        hasMatch ? std::to_string(awayStats.fouls) : missing,
        hasMatch ? std::to_string(awayStats.yellows) : missing,
        hasMatch ? std::to_string(awayStats.reds) : missing,
        missing, missing, missing, missing,
    };

    for (int row = 0; row < kStatsRowCount; ++row) {
        const float barY = panelY + headerHeight + static_cast<float>(row) * rowHeight;
        if (row == kStatsRowCount - 1) {
            drawSprite(ctx, layout, "sprites/gradientheader.png", barX, barY, barWidth, rowHeight);
            fillRect(ctx, layout, barX, barY, barWidth / 2.0f, rowHeight,
                     specColor("#AB0101", kBad), 210);
            fillRect(ctx, layout, barX + barWidth / 2.0f, barY, barWidth / 2.0f, rowHeight,
                     specColor("#298CF5", kAccent), 210);
        } else {
            drawSprite(ctx, layout, "sprites/non-interactivebase-opaque-50-frame-256px.png", barX,
                       barY, barWidth, rowHeight);
        }

        const float labelY = barY + (rowHeight - layout.font(kLabelFontSize)) / 2.0f;
        drawCentered(ctx, layout, kStatsLabels[row], barX + barWidth / 2.0f, labelY, white,
                     kLabelFontSize);

        const float valueY = barY + (rowHeight - layout.font(kValueFontSize)) / 2.0f;
        const float homeRight = barX + barWidth / 2.0f - 6.0f;
        const float awayLeft = barX + barWidth / 2.0f + 6.0f;
        ctx.textRight(homeValues[row], layout.x(homeRight), layout.y(valueY), white,
                      layout.font(kValueFontSize));
        ctx.text(awayValues[row], layout.x(awayLeft), layout.y(valueY), white,
                 layout.font(kValueFontSize));
    }
}

void drawHeader(UiContext& ctx, const HalfTimeLayout& layout, const fcm::Game& game) {
    const fcm::MatchReport& report = game.lastResult();
    const Color black = specColor("#000000", kBackground);
    const Color white = specColor("#FFFFFF", kText);
    const Color headerBlue = specColor("#1C2F8E", kAccent);
    const Color scoreYellow = specColor("#FFE100", kAccent);

    fillRect(ctx, layout, 20.0f, 20.0f, 484.0f, 122.0f, black, 230);
    drawCentered(ctx, layout, "End Of Half", 262.0f, 43.0f, white, kTitleFontSize, true);

    constexpr float headerX = 166.0f;
    constexpr float headerY = 142.0f;
    constexpr float headerWidth = 191.0f;
    constexpr float headerHeight = 80.0f;
    drawSprite(ctx, layout, "sprites/Square_7_.png", headerX, headerY, headerWidth, headerHeight);
    drawSprite(ctx, layout, "sprites/gradientheaderRounded.png", headerX, headerY + 57.0f,
               headerWidth, 23.0f);
    fillRect(ctx, layout, headerX, headerY + 57.0f, headerWidth, 23.0f, headerBlue, 235);

    drawCentered(ctx, layout, "Premier League", 262.0f, headerY + 5.0f, white, kHeaderFontSize,
                 true);
    ctx.text("0", layout.x(headerX + 5.0f), layout.y(headerY + 61.0f), white,
             layout.font(kHeaderFontSize));
    const std::string dateLabel = game.nextRoundDate();
    ctx.textRight(dateLabel.empty() ? "Sat 25th July" : dateLabel,
                  layout.x(headerX + headerWidth - 5.0f),
                  layout.y(headerY + 61.0f), white, layout.font(kHeaderFontSize));

    drawSprite(ctx, layout, "sprites/Square_7_.png", 215.0f, 170.0f, 94.0f, 51.85f);
    fillRect(ctx, layout, 215.0f, 170.0f, 94.0f, 51.85f, scoreYellow, 235);

    const std::string score = std::to_string(report.homeGoals) + " x " +
                              std::to_string(report.awayGoals);
    drawCentered(ctx, layout, score, 262.0f, 182.0f, black, 24, true);

    const std::string ground = clubStadium(game, report.home);
    drawCentered(ctx, layout, ground.empty() ? "Portman Road" : ground, 262.0f, 230.0f, white,
                 kHeaderFontSize);
}

void drawActionButton(UiContext& ctx, const HalfTimeLayout& layout, const char* label,
                      float x, float y, float w, float h, const char* action,
                      const char* argument) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = hoveredRect(mouseX, mouseY, rect);

    if (!ctx.spriteReady("sprites/button-h100---normal.png")) {
        drawSprite(ctx, layout, "sprites/Square.png", x, y, w, h);
    } else {
        drawSprite(ctx, layout, "sprites/button-h100---normal.png", x, y, w, h);
    }
    if (hovered) ctx.selectionBar(rect);
    drawCentered(ctx, layout, label, x + w / 2.0f, y + (h - layout.font(20)) / 2.0f,
                 specColor("#FFFFFF", kText), 20, true);

    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = hovered;
    ctx.addButton(button);
}

void drawSportsPress(UiContext& ctx, const HalfTimeLayout& layout, const fcm::Game& game) {
    constexpr float panelX = 20.0f;
    constexpr float panelY = 600.0f;
    constexpr float panelWidth = kStatsWidth;
    constexpr float panelHeight = 394.0f;

    drawSprite(ctx, layout, "sprites/non-interactivebase-frame256px.png", panelX, panelY,
               panelWidth, panelHeight);
    drawSprite(ctx, layout, "sprites/gradientbottotop.png", panelX, panelY, panelWidth, 30.0f);
    fillRect(ctx, layout, panelX, panelY, panelWidth, 30.0f, specColor("#3A6687", kAccent), 235);

    const Color white = specColor("#FFFFFF", kText);
    ctx.text("Sports Press", layout.x(panelX + 5.0f), layout.y(panelY + 6.0f), white,
             layout.font(16));
    ctx.textRight("Manager", layout.x(panelX + panelWidth - 5.0f), layout.y(panelY + 6.0f),
                  white, layout.font(16));

    const auto& headlines = game.media().headlines();
    float rowY = panelY + 40.0f;
    int shown = 0;
    for (const fcm::Headline& headline : headlines) {
        if (shown >= 4 || rowY > panelY + panelHeight - 50.0f) break;
        const std::string title = clippedText(ctx, headline.title, layout.length(420.0f),
                                              layout.font(14));
        ctx.textBold(title, layout.x(panelX + 20.0f), layout.y(rowY), white, layout.font(14));
        rowY += 18.0f;
        const std::string body = clippedText(ctx, headline.body, layout.length(420.0f),
                                             layout.font(12));
        ctx.text(body, layout.x(panelX + 20.0f), layout.y(rowY), white, layout.font(12));
        rowY += 26.0f;
        ++shown;
    }
    if (shown == 0) {
        ctx.text("They will feel they deserved more from that half and will come at us second half hoping to put that right, concentrate on the things we have worked on and we will be fine",
                 layout.x(panelX + 20.0f), layout.y(rowY), white, layout.font(13));
    }
}

void drawContinueButton(UiContext& ctx, const HalfTimeLayout& layout) {
    constexpr float buttonWidth = 220.0f;
    constexpr float buttonHeight = 60.0f;
    constexpr float buttonY = 1046.0f;
    const SDL_Rect rect = layout.rect((kLogicalWidth - buttonWidth) / 2.0f, buttonY, buttonWidth,
                                      buttonHeight);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = hoveredRect(mouseX, mouseY, rect);

    drawSprite(ctx, layout, "sprites/Square.png", (kLogicalWidth - buttonWidth) / 2.0f, buttonY,
               buttonWidth, buttonHeight);
    if (hovered) ctx.selectionBar(rect);
    drawCentered(ctx, layout, "Continue", kLogicalWidth / 2.0f, buttonY + 14.0f,
                 specColor("#1A1A1A", kText), 34, true);

    UiButton button;
    button.rect = rect;
    button.label = "Continue";
    button.action = "tab";
    button.argument = "main";
    button.hovered = hovered;
    ctx.addButton(button);
}

} // namespace

void drawHalfTimeScreen(UiContext& ctx, const SDL_Rect& area) {
    const HalfTimeLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;

    shellvis::drawBackground(ctx, area);

    drawHeader(ctx, layout, game);
    drawStatsPanel(ctx, layout, game);

    // Team Talks permanece sem a mensagem do manager porque o ManagerMsg do
    // prefab está inativo; o painel exibe as manchetes reais da Sports Press.
    drawSportsPress(ctx, layout, game);
    drawSprite(ctx, layout, "sprites/FCMTV.png", 20.0f, 850.0f, 15.353f, 133.132f);

    drawActionButton(ctx, layout, "Make Changes", 20.0f, 992.0f, 235.0f, 50.0f, "tab", "team");
    drawActionButton(ctx, layout, "Resume", 269.0f, 992.0f, 235.0f, 50.0f, "tab", "main");

    drawContinueButton(ctx, layout);
}

} // namespace fcm::ui
