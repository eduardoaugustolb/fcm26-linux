// Main Hub: composição do prefab "Main Hub" observado no original Android.

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>
#include <vector>

namespace fcm::ui {

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

// Cores observadas no prefab (Unity linear 0..1 -> sRGB 0..255).
constexpr Color kHubNavy{7, 25, 37};
constexpr Color kHubAmber{241, 178, 35};
constexpr Color kHubAmberDark{132, 73, 4};
constexpr Color kHubOrange{255, 122, 0};
constexpr Color kHubMuted{214, 214, 214};
constexpr Color kHubCharcoal{29, 28, 28};
constexpr Color kHubClubText{51, 51, 51};
constexpr Color kHubGreen{41, 166, 0};
constexpr Color kHubBrown{181, 95, 30};

struct HubLayout {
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

HubLayout makeLayout(const SDL_Rect& area) {
    HubLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void drawSprite(UiContext& ctx, const char* path, const HubLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
}

void drawCentered(UiContext& ctx, const HubLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void addTab(UiContext& ctx, const HubLayout& layout, const SDL_Rect& logicalRect,
            const std::string& label, const std::string& target) {
    UiButton button;
    button.rect = layout.rect(logicalRect.x, logicalRect.y, logicalRect.w, logicalRect.h);
    button.label = label;
    button.action = "tab";
    button.argument = target;
    ctx.addButton(button);
}

void fillRect(UiContext& ctx, const HubLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

int averageRating(const fcm::Game& game) {
    const auto& squad = game.squad();
    if (squad.empty()) return 0;
    int total = 0;
    for (const auto& player : squad) total += player.rating;
    return total / static_cast<int>(squad.size());
}

int leaguePosition(const fcm::Game& game) {
    int position = 0;
    for (const auto& row : game.standings()) {
        ++position;
        if (row.team == game.userClub()) return position;
    }
    return position > 0 ? position : 1;
}

int averageFitness(const fcm::Game& game) {
    const auto& squad = game.trainingSquad().all();
    if (squad.empty()) return 0;
    int total = 0;
    for (const auto& player : squad) total += player.fitness;
    return total / static_cast<int>(squad.size());
}

} // namespace

void drawMainScreen(UiContext& ctx, const SDL_Rect& area) {
    const HubLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const auto& league = game.league();
    const int userClub = std::clamp(game.userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& club = league[static_cast<std::size_t>(userClub)];

    fillRect(ctx, layout, 0, 0, kLogicalWidth, kLogicalHeight, kBackground);

    // "Manager name base" do prefab original.
    fillRect(ctx, layout, 10, 12, 504, 66, kHubNavy);
    drawSprite(ctx, "sprites/Square_9_.png", layout, 10, 12, 504, 66);
    drawCentered(ctx, layout, game.coachName(userClub), 272, 20, kText, 22, true);
    drawCentered(ctx, layout, "Director of soccer", 272, 47, kHubMuted, 15);
    if (game.vip()) drawSprite(ctx, "sprites/VIP.png", layout, 22, 18, 25, 26);

    // "Overall Rating", "Rep" e "XP" da barra do técnico.
    fillRect(ctx, layout, 454, 20, 48, 48, kPanelAlt);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 454, 20, 48, 48);
    drawCentered(ctx, layout, std::to_string(averageRating(game)), 478, 29, kText, 20, true);
    fillRect(ctx, layout, 32, 66, 184, 3, kPanelBorder);
    fillRect(ctx, layout, 32, 66, 126, 3, kGood);
    fillRect(ctx, layout, 32, 71, 184, 2, kPanelBorder);
    fillRect(ctx, layout, 32, 71, 104, 2, kAccent);

    // "Header Fixture"/"Next match base" e o bloco preexistente PROXIMO JOGO.
    fillRect(ctx, layout, 10, 90, 504, 244, kHubNavy);
    drawSprite(ctx, "sprites/Square_7_.png", layout, 10, 90, 504, 244);
    drawSprite(ctx, "sprites/gradientheader.png", layout, 10, 90, 504, 42);
    drawCentered(ctx, layout, "PRXIMO JOGO", 262, 102, kHubAmber, 18, true);
    drawCentered(ctx, layout, "Next Match", 262, 126, kText, 15);
    drawSprite(ctx, "sprites/Badge5B.png", layout, 92, 166, 48, 48);
    drawSprite(ctx, "sprites/Badge3B.png", layout, 384, 166, 50, 50);
    const std::string opponent = game.nextOpponent();
    drawCentered(ctx, layout, club.name, 158, 168, kText, 16, true);
    drawCentered(ctx, layout, opponent.empty() ? "Temporada encerrada" : opponent,
                 366, 168, kText, 16, true);
    drawCentered(ctx, layout, "vs", 262, 178, kHubMuted, 14);
    const std::string nextDate = game.nextRoundDate();
    if (!nextDate.empty()) drawCentered(ctx, layout, nextDate, 262, 227, kText, 15);
    fillRect(ctx, layout, 142, 258, 240, 48, kButton);
    drawSprite(ctx, "sprites/gradientheaderRounded.png", layout, 142, 258, 240, 48);
    drawCentered(ctx, layout, "FIXTURES/RESULTS", 262, 272, kText, 15, true);
    addTab(ctx, layout, SDL_Rect{142, 258, 240, 48}, "FIXTURES/RESULTS", "fixtures-results");

    // "ULTIMA PARTIDA", preservado do hub anterior.
    fillRect(ctx, layout, 10, 344, 504, 166, kPanel);
    ctx.panel(layout.rect(10, 344, 504, 166), kPanel, kPanelBorder);
    ctx.textBold("ULTIMA PARTIDA", layout.x(24), layout.y(356), kHubAmber, layout.font(18));
    const auto& result = game.lastResult();
    if (result.home < 0) {
        ctx.text("Sem partidas do seu clube ainda.", layout.x(24), layout.y(390),
                 kTextDim, layout.font(15));
    } else {
        const auto& home = league[static_cast<std::size_t>(result.home)];
        const auto& away = league[static_cast<std::size_t>(result.away)];
        ctx.text(home.name, layout.x(24), layout.y(390), kText, layout.font(15));
        drawCentered(ctx, layout,
                     std::to_string(result.homeGoals) + " x " + std::to_string(result.awayGoals),
                     262, 386, kHubAmber, 17, true);
        ctx.textRight(away.name, layout.x(500), layout.y(390), kText, layout.font(15));
        int eventY = 420;
        int shown = 0;
        for (const auto& event : result.events) {
            if (shown++ >= 3) break;
            ctx.text(std::to_string(event.minute) + "' " + event.text, layout.x(32),
                     layout.y(eventY), kTextDim, layout.font(13));
            eventY += 24;
        }
    }

    // "Objectives", "Sponsor Offers" e "Boosts holder" observados no prefab.
    fillRect(ctx, layout, 10, 520, 236, 126, kHubAmber);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 10, 520, 236, 126);
    drawCentered(ctx, layout, "CHALLENGES", 128, 531, kHubAmberDark, 15, true);
    drawCentered(ctx, layout, "New Challenge", 128, 558, kHubAmberDark, 12, true);
    drawSprite(ctx, "sprites/star-_grey_.png", layout, 24, 580, 18, 18);
    fillRect(ctx, layout, 46, 584, 174, 7, kHubAmberDark);
    fillRect(ctx, layout, 46, 584, 88, 7, kHubGreen);
    drawCentered(ctx, layout, "Available", 128, 608, kHubAmberDark, 10);

    fillRect(ctx, layout, 256, 520, 258, 126, kHubAmber);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 256, 520, 258, 126);
    drawCentered(ctx, layout, "Offers", 385, 531, kHubAmberDark, 15, true);
    drawCentered(ctx, layout, "Sponsorship", 385, 554, kHubAmberDark, 10);
    drawSprite(ctx, "sprites/coin_stack_01-512.png", layout, 362, 575, 46, 46);
    drawSprite(ctx, "sprites/Info_002_Icon.png", layout, 486, 532, 16, 16);
    drawCentered(ctx, layout, formatMoney(game.cash()), 385, 620, kHubAmberDark, 11, true);
    addTab(ctx, layout, SDL_Rect{256, 520, 258, 126}, "Sponsorship", "finance");

    fillRect(ctx, layout, 10, 656, 158, 92, kHubAmber);
    drawSprite(ctx, "sprites/Square_7_.png", layout, 10, 656, 158, 92);
    drawSprite(ctx, "sprites/SquadRecoveryCamp.png", layout, 42, 682, 93, 44);
    drawCentered(ctx, layout, "Boosts", 89, 662, kHubAmberDark, 14, true);
    drawCentered(ctx, layout, "Available", 89, 682, kHubAmberDark, 9);
    addTab(ctx, layout, SDL_Rect{10, 656, 158, 92}, "Boosts", "vault");

    // "Confidences": Health, Fans Confidence, Board Confidence, Training, League e Staff.
    struct ConfidenceCard {
        float x;
        float y;
        float w;
        float h;
        const char* label;
        const char* icon;
        const char* target;
    };
    const ConfidenceCard cards[] = {
        {10, 758, 158, 78, "Health", "sprites/fhealth.png", "finance"},
        {183, 758, 158, 78, "Fans Confidence", "sprites/Supporters.png", "staff"},
        {356, 758, 158, 78, "Board Confidence", "sprites/Board_Icon.png", "staff"},
        {10, 846, 158, 78, "Training", "sprites/Training_Icon.png", "training"},
        {183, 846, 158, 78, "League", "sprites/football-icon-53581.png", "league"},
        {356, 846, 158, 78, "Staff", "sprites/Staff2_Icon.png", "staff"},
    };

    const int health = averageFitness(game);
    const int fans = std::clamp(50 + (result.homeGoals - result.awayGoals) * 8, 0, 100);
    const int board = std::clamp(
        45 + (static_cast<int>(league.size()) - leaguePosition(game)) * 5, 0, 100);
    for (const auto& card : cards) {
        fillRect(ctx, layout, card.x, card.y, card.w, card.h, kPanelAlt);
        ctx.panel(layout.rect(card.x, card.y, card.w, card.h), kPanelAlt, kPanelBorder);
        drawSprite(ctx, card.icon, layout, card.x + 9, card.y + 13, 34, 34);
        const std::string label = card.label;
        ctx.textBold(label, layout.x(card.x + 48), layout.y(card.y + 12), kText, layout.font(14));
        int value = 50;
        if (card.label == std::string("Health")) value = health;
        else if (card.label == std::string("Fans Confidence")) value = fans;
        else if (card.label == std::string("Board Confidence")) value = board;
        fillRect(ctx, layout, card.x + 48, card.y + 44, 96, 7, kPanelBorder);
        const Color barColor = value >= 60 ? kGood : (value >= 35 ? kHubAmber : kBad);
        fillRect(ctx, layout, card.x + 48, card.y + 44, 96 * value / 100, 7, barColor);
        ctx.textRight(std::to_string(value), layout.x(card.x + card.w - 10),
                      layout.y(card.y + 53), kTextDim, layout.font(11));
        addTab(ctx, layout, SDL_Rect{static_cast<int>(card.x), static_cast<int>(card.y),
                                     static_cast<int>(card.w), static_cast<int>(card.h)},
               label, card.target);
    }

    // "Team Bar" e "New Form" na base da composição original.
    fillRect(ctx, layout, 10, 934, 504, 76, kHubCharcoal);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 10, 934, 504, 76);
    drawSprite(ctx, "sprites/Badge7b.png", layout, 18, 940, 34, 34);
    drawSprite(ctx, "sprites/Badge1F.png", layout, 18, 940, 34, 34);
    drawCentered(ctx, layout, "Your Club", 82, 938, kHubMuted, 12);
    ctx.textBold(club.name, layout.x(54), layout.y(958), kText, layout.font(18));
    fillRect(ctx, layout, 432, 940, 40, 40, kPanelAlt);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 432, 940, 40, 40);
    drawCentered(ctx, layout, std::to_string(averageRating(game)), 452, 947, kText, 18, true);
    ctx.textRight(std::to_string(leaguePosition(game)) + "º", layout.x(430),
                  layout.y(966), kHubMuted, layout.font(11));
    const std::string date = game.nextRoundDate();
    if (!date.empty()) drawCentered(ctx, layout, date, 262, 987, kText, 14);
    for (int i = 0; i < 6; ++i) {
        drawSprite(ctx, "sprites/gradientbottotop.png", layout,
                   24 + i * 34, 1002, 32, 12);
    }

    // "ELENCO — MELHORES", bloco preexistente recolocado na nova composição.
    fillRect(ctx, layout, 10, 1020, 504, 106, kPanel);
    ctx.panel(layout.rect(10, 1020, 504, 106), kPanel, kPanelBorder);
    ctx.textBold("ELENCO — MELHORES", layout.x(24), layout.y(1030), kHubAmber, layout.font(16));
    auto best = game.squad();
    std::sort(best.begin(), best.end(), [](const fcm::Player& a, const fcm::Player& b) {
        return a.rating > b.rating;
    });
    int rowY = 1057;
    int shown = 0;
    for (const auto& player : best) {
        if (shown++ >= 3) break;
        ctx.text(player.name, layout.x(24), layout.y(rowY), kText, layout.font(13));
        ctx.textRight("OVR " + std::to_string(player.rating), layout.x(500),
                      layout.y(rowY), kHubMuted, layout.font(13));
        rowY += 22;
    }
}

} // namespace fcm::ui
