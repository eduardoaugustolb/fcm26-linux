// Tela MATCH STATS.
//
// Recriação do painel observado em analysis/ui/screens/match-stats.json
// (prefab Unity "Match Stats", referência 524x1136). O painel tem 11 linhas
// com barra central, rótulo no meio e os valores da casa e do visitante nas
// extremidades.
//
// Os dados vêm exclusivamente de Game::lastResult(). As estatísticas que não
// existem no relatório (chutes, posse, passes, precisão e xG) são exibidas
// como "-" em vez de valores inventados. Cartões, faltas e escanteios são
// contados a partir dos textos reais dos eventos da partida.

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr Color kSpecWhite{255, 255, 255};

// Geometria do prefab original, em pixels da resolução de referência.
constexpr double kRefScreenWidth = 524.0;
constexpr double kRefPanelWidth = 484.0;
constexpr double kRefPanelHeight = 300.0;
constexpr double kRefHeaderHeight = 40.0;
constexpr double kRefBarWidth = 404.46307;
constexpr double kRefRowHeight = 23.63636;
constexpr double kRefFooterHeight = 60.0;

constexpr int kRefTeamFontSize = 12;
constexpr int kRefLabelFontSize = 13;
constexpr int kRefValueFontSize = 20;

const char* const kRowLabels[] = {
    "Shots", "On", "Off", "Corners", "Fouls", "Yellows", "Reds", "Passes",
    "Possession", "Pass %", "Xg",
};
constexpr int kRowCount = static_cast<int>(sizeof(kRowLabels) / sizeof(kRowLabels[0]));

struct SideStats {
    int corners{};
    int fouls{};
    int yellows{};
    int reds{};
};

bool hasText(const std::string& value, const char* needle) {
    return value.find(needle) != std::string::npos;
}

// Conta apenas os eventos realmente presentes em MatchReport::events.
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

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

int scaledSize(double scale, int referenceSize) {
    return std::max(1, static_cast<int>(std::lround(referenceSize * scale)));
}

void drawTextCentered(UiContext& ctx, const std::string& value, int centerX, int y, Color color,
                      int size) {
    ctx.text(value, centerX - ctx.textWidth(value, size) / 2, y, color, size);
}

// A linha "Xg" do original usa gradientheader: vermelho na casa e azul no
// visitante. As demais linhas usam a base semitransparente branca.
void drawBar(UiContext& ctx, const SDL_Rect& bar, bool expectedGoals) {
    if (expectedGoals) {
        ctx.sprite("sprites/gradientheader.png", bar.x, bar.y, bar.w, bar.h);
        SDL_SetRenderDrawColor(ctx.renderer, 171, 1, 1, 210);
        SDL_Rect homeHalf{bar.x, bar.y, bar.w / 2, bar.h};
        SDL_RenderFillRect(ctx.renderer, &homeHalf);
        SDL_SetRenderDrawColor(ctx.renderer, 41, 140, 245, 210);
        SDL_Rect awayHalf{bar.x + bar.w / 2, bar.y, bar.w - bar.w / 2, bar.h};
        SDL_RenderFillRect(ctx.renderer, &awayHalf);
        return;
    }
    ctx.sprite("sprites/non-interactivebase-opaque-50-frame-256px.png", bar.x, bar.y, bar.w,
               bar.h);
}

} // namespace

void drawMatchStatsScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const fcm::Game& game = *ctx.game;
    const fcm::MatchReport& last = game.lastResult();

    // Escala uniforme das medidas de referência para a área do shell.
    const double scale = std::min(area.w / kRefScreenWidth, area.h / (kRefPanelHeight + kRefFooterHeight));
    const int panelWidth = static_cast<int>(std::lround(kRefPanelWidth * scale));
    const int panelHeight = static_cast<int>(std::lround(kRefPanelHeight * scale));
    const int panelX = area.x + (area.w - panelWidth) / 2;
    const int panelY = area.y + (area.h - static_cast<int>(std::lround(
                                   (kRefPanelHeight + kRefFooterHeight) * scale))) / 2;

    const int barWidth = static_cast<int>(std::lround(kRefBarWidth * scale));
    const int barX = panelX + static_cast<int>(std::lround((kRefPanelWidth - kRefBarWidth) * scale / 2.0));
    const int rowHeight = static_cast<int>(std::lround(kRefRowHeight * scale));
    const int headerHeight = static_cast<int>(std::lround(kRefHeaderHeight * scale));

    const int labelSize = scaledSize(scale, kRefLabelFontSize);
    const int valueSize = scaledSize(scale, kRefValueFontSize);
    const int teamSize = scaledSize(scale, kRefTeamFontSize);

    const std::string homeName = clubName(game, last.home);
    const std::string awayName = clubName(game, last.away);
    const bool hasMatch = last.home >= 0 && last.away >= 0;

    // Cabeçalho com os nomes dos clubes (HOMETEAM/AWAYTEAM no prefab).
    const int headerTextY = panelY + (headerHeight - teamSize) / 2;
    drawTextCentered(ctx, hasMatch ? homeName : "-", panelX + panelWidth / 4, headerTextY,
                     kSpecWhite, teamSize);
    drawTextCentered(ctx, hasMatch ? awayName : "-", panelX + panelWidth * 3 / 4, headerTextY,
                     kSpecWhite, teamSize);
    if (hasMatch) {
        const std::string score = std::to_string(last.homeGoals) + " x " +
                                  std::to_string(last.awayGoals);
        drawTextCentered(ctx, score, panelX + panelWidth / 2,
                         panelY + (headerHeight - valueSize) / 2, kSpecWhite, valueSize);
    }

    const SideStats homeStats = countEvents(last, last.home);
    const SideStats awayStats = countEvents(last, last.away);

    const std::string missing = "-";
    const std::string homeValues[kRowCount] = {
        missing, missing, missing,
        hasMatch ? std::to_string(homeStats.corners) : missing,
        hasMatch ? std::to_string(homeStats.fouls) : missing,
        hasMatch ? std::to_string(homeStats.yellows) : missing,
        hasMatch ? std::to_string(homeStats.reds) : missing,
        missing, missing, missing, missing,
    };
    const std::string awayValues[kRowCount] = {
        missing, missing, missing,
        hasMatch ? std::to_string(awayStats.corners) : missing,
        hasMatch ? std::to_string(awayStats.fouls) : missing,
        hasMatch ? std::to_string(awayStats.yellows) : missing,
        hasMatch ? std::to_string(awayStats.reds) : missing,
        missing, missing, missing, missing,
    };

    for (int row = 0; row < kRowCount; ++row) {
        const int barY = panelY + headerHeight + row * rowHeight;
        const SDL_Rect bar{barX, barY, barWidth, rowHeight};
        drawBar(ctx, bar, row == kRowCount - 1);

        const int labelY = barY + (rowHeight - labelSize) / 2;
        drawTextCentered(ctx, kRowLabels[row], bar.x + bar.w / 2, labelY, kSpecWhite, labelSize);

        const int valueY = barY + (rowHeight - valueSize) / 2;
        const int homeRight = bar.x + bar.w / 2 - static_cast<int>(std::lround(6 * scale));
        const int awayLeft = bar.x + bar.w / 2 + static_cast<int>(std::lround(6 * scale));
        ctx.textRight(homeValues[row], homeRight, valueY, kSpecWhite, valueSize);
        ctx.text(awayValues[row], awayLeft, valueY, kSpecWhite, valueSize);
    }

    // Botão "CONTINUE" observado no painel de intervalo do original.
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const int buttonWidth = static_cast<int>(std::lround(220 * scale));
    const int buttonHeight = static_cast<int>(std::lround(44 * scale));
    const int buttonY = panelY + panelHeight + static_cast<int>(std::lround(20 * scale));
    const SDL_Rect continueRect{area.x + (area.w - buttonWidth) / 2, buttonY, buttonWidth,
                                 buttonHeight};
    const bool continueHovered = hoveredRect(mouseX, mouseY, continueRect);
    shellvis::drawButton(ctx, continueRect, "CONTINUE", continueHovered);

    UiButton continueButton;
    continueButton.rect = continueRect;
    continueButton.label = "CONTINUE";
    continueButton.action = "tab";
    continueButton.argument = "main";
    continueButton.hovered = continueHovered;
    ctx.addButton(continueButton);
}

} // namespace fcm::ui
