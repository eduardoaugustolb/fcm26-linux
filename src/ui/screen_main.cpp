// Main Hub: composição do prefab "Main Hub" observado no original Android.

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <string>
#include <vector>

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
constexpr int kColumnGap = 24;
constexpr int kRightColumnStart = 520;
constexpr int kDashboardHeight = 628;

// Cores observadas no prefab (Unity linear 0..1 -> sRGB 0..255).
constexpr Color kHubNavy{16, 24, 36};
constexpr Color kHubAmber{222, 171, 71};
constexpr Color kHubAmberDark{232, 237, 244};
constexpr Color kHubOrange{211, 94, 103};
constexpr Color kHubMuted{32, 41, 56};
constexpr Color kHubClubText{232, 237, 244};
constexpr Color kHubGreen{91, 183, 128};
constexpr Color kHubBrown{116, 130, 149};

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
    constexpr int dashboardWidth = 2 * kLogicalWidth + kColumnGap;
    layout.scale = std::min(static_cast<float>(area.w) / dashboardWidth,
                            static_cast<float>(area.h) / kDashboardHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(dashboardWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kDashboardHeight)) / 2;
    return layout;
}

void drawSprite(UiContext& ctx, const char* path, const HubLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
}

void drawCentered(UiContext& ctx, const HubLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = bold ? shellvis::titleWidth(ctx, value, layout.font(size))
                            : ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) shellvis::drawTitle(ctx, value, x, layout.y(y), color, layout.font(size));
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

// --- Datas do calendário ----------------------------------------------------
//
// O original exibe a data do próximo jogo por extenso ("Thursday 23rd March")
// e o mês do calendário ("August 2017"); ambos são calculados a partir da
// data real da rodada (YYYY-MM-DD) devolvida por Game::nextRoundDate().

struct HubDate {
    int year{};
    int month{};
    int day{};
    bool valid{};
};

HubDate parseIsoDate(const std::string& value) {
    HubDate date;
    if (value.size() < 10) return date;
    int year = 0;
    int month = 0;
    int day = 0;
    if (std::sscanf(value.c_str(), "%d-%d-%d", &year, &month, &day) != 3) return date;
    if (month < 1 || month > 12 || day < 1 || day > 31) return date;
    date.year = year;
    date.month = month;
    date.day = day;
    date.valid = true;
    return date;
}

int weekdayIndex(int year, int month, int day) {
    static const int offsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = year;
    if (month < 3) y -= 1;
    int index = (y + y / 4 - y / 100 + y / 400 + offsets[month - 1] + day) % 7;
    if (index < 0) index += 7;
    return index;
}

// Sufixo ordinal em inglês usado na posição exibida no original ("15th").
std::string ordinalSuffix(int value) {
    const int mod100 = value % 100;
    if (mod100 >= 11 && mod100 <= 13) return "th";
    switch (value % 10) {
    case 1: return "st";
    case 2: return "nd";
    case 3: return "rd";
    default: return "th";
    }
}

std::string monthName(int month, bool portuguese) {
    static const char* months[12] = {"January", "February", "March",    "April",
                                     "May",     "June",     "July",     "August",
                                     "September", "October", "November", "December"};
    if (month < 1 || month > 12) return {};
    static const char* meses[] = {"janeiro", "fevereiro", "março", "abril", "maio", "junho",
                                  "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"};
    return (portuguese ? meses : months)[month - 1];
}

std::string longDateLabel(const std::string& iso, bool portuguese) {
    const HubDate date = parseIsoDate(iso);
    if (!date.valid) return iso;
    static const char* weekdays[7] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                      "Thursday", "Friday", "Saturday"};
    if (portuguese) {
        static const char* dias[] = {"domingo", "segunda-feira", "terça-feira", "quarta-feira",
                                     "quinta-feira", "sexta-feira", "sábado"};
        return std::string(dias[weekdayIndex(date.year, date.month, date.day)]) + ", " +
               std::to_string(date.day) + " de " + monthName(date.month, true);
    }
    return std::string(weekdays[weekdayIndex(date.year, date.month, date.day)]) + " " +
           std::to_string(date.day) + ordinalSuffix(date.day) + " " + monthName(date.month, false);
}

std::string monthYearLabel(const std::string& iso, bool portuguese) {
    const HubDate date = parseIsoDate(iso);
    if (!date.valid) return iso;
    return monthName(date.month, portuguese) + (portuguese ? " de " : " ") + std::to_string(date.year);
}

} // namespace

void drawMainScreen(UiContext& ctx, const SDL_Rect& area) {
    HubLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const bool portuguese = game.language() == "pt";
    const auto label = [portuguese](const char* pt, const char* en) {
        return portuguese ? pt : en;
    };
    const auto& league = game.league();
    const int userClub = std::clamp(game.userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& club = league[static_cast<std::size_t>(userClub)];

    shellvis::enableBlend(ctx);
    shellvis::drawBackground(ctx, area);

    // "Manager name base" do prefab original. No capture original o técnico era
    // "J.Macdonald" e o clube "Ipswich Town"; aqui ambos vêm dos dados reais
    // do motor (coachName e league()).
    fillRect(ctx, layout, 10, 12, 504, 66, kHubNavy);
    drawSprite(ctx, "sprites/Square_9_.png", layout, 10, 12, 504, 66);
    drawCentered(ctx, layout, game.coachName(userClub), 272, 20, kText, 22, true);
    drawCentered(ctx, layout, label("Diretor de futebol", "Director of soccer"), 272, 47, kHubMuted, 15);
    drawSprite(ctx, "sprites/FCM26logo.png", layout, 16, 16, 132, 36);
    if (game.vip()) drawSprite(ctx, "sprites/VIP.png", layout, 152, 20, 25, 26);

    // "Overall Rating", "Rep" e "XP" da barra do técnico.
    fillRect(ctx, layout, 454, 20, 48, 48, kPanelAlt);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 454, 20, 48, 48);
    drawCentered(ctx, layout, std::to_string(averageRating(game)), 478, 29, kText, 20, true);
    fillRect(ctx, layout, 32, 66, 184, 3, kPanelBorder);
    fillRect(ctx, layout, 32, 66, 126, 3, kGood);
    fillRect(ctx, layout, 32, 71, 184, 2, kPanelBorder);
    fillRect(ctx, layout, 32, 71, 104, 2, kAccent);

    // "Header Fixture"/"Next match base" e o bloco preexistente PROXIMO JOGO.
    fillRect(ctx, layout, 10, 90, 504, 244, kHubMuted);
    drawSprite(ctx, "sprites/Square_7_.png", layout, 10, 90, 504, 244);
    drawSprite(ctx, "sprites/gradientheader.png", layout, 10, 90, 504, 42);
    drawCentered(ctx, layout, label("PRÓXIMO JOGO", "NEXT MATCH"), 262, 102, kHubAmber, 18, true);
    const std::string opponent = game.nextOpponent();
    if (opponent.empty()) {
        drawCentered(ctx, layout, label("Temporada encerrada", "Season complete"), 262, 174, kHubClubText, 18, true);
    } else {
        drawCentered(ctx, layout, club.name, 138, 158, kHubClubText, 17, true);
        const auto venue = opponent.rfind(" (");
        std::string opponentLabel = opponent;
        if (!portuguese && venue != std::string::npos) {
            opponentLabel.replace(venue, std::string::npos,
                                  opponent.ends_with(" (casa)") ? " (home)" : " (away)");
        }
        drawCentered(ctx, layout, opponentLabel, 386, 158, kHubClubText, 17, true);
        drawCentered(ctx, layout, "×", 262, 175, kHubClubText, 18);
        const SDL_Rect clubKit = layout.rect(119, 179, 38, 34);
        ctx.kitStrip(clubKit.x, clubKit.y, clubKit.w, clubKit.h, club.kitColors);
        const bool atHome = opponent.ends_with(" (casa)");
        const auto opponentClub = std::find_if(league.begin(), league.end(), [&](const auto& team) {
            return team.name + (atHome ? " (casa)" : " (fora)") == opponent;
        });
        if (opponentClub != league.end()) {
            const SDL_Rect opponentKit = layout.rect(367, 179, 38, 34);
            ctx.kitStrip(opponentKit.x, opponentKit.y, opponentKit.w, opponentKit.h, opponentClub->kitColors);
        }
    }
    const std::string nextDate = game.nextRoundDate();
    if (!nextDate.empty()) {
        // Mês do calendário (MonthText) e data por extenso, como no original.
        drawCentered(ctx, layout, monthYearLabel(nextDate, portuguese), 262, 220, kHubClubText, 12);
        drawCentered(ctx, layout, longDateLabel(nextDate, portuguese), 262, 240, kHubClubText, 13);
    }
    fillRect(ctx, layout, 142, 258, 240, 48, kButton);
    drawCentered(ctx, layout, "Advancing", 262, 250, kHubMuted, 11);
    drawCentered(ctx, layout, label("JOGOS E RESULTADOS", "FIXTURES/RESULTS"), 262, 272, kText, 15, true);
    addTab(ctx, layout, SDL_Rect{142, 258, 240, 48}, label("JOGOS E RESULTADOS", "FIXTURES/RESULTS"), "fixtures-results");

    // "ÚLTIMA PARTIDA", preservado do hub anterior.
    shellvis::drawPanel(ctx, layout.rect(10, 344, 504, 166));
    shellvis::drawTitle(ctx, label("ÚLTIMA PARTIDA", "LAST MATCH"), layout.x(24), layout.y(356), kHubAmber, layout.font(18));
    const auto& result = game.lastResult();
    if (result.home < 0) {
        ctx.text(label("Sem partidas do seu clube ainda.", "Your club has not played yet."), layout.x(24), layout.y(390),
                 kTextDim, layout.font(15));
    } else {
        const auto& home = league[static_cast<std::size_t>(result.home)];
        const auto& away = league[static_cast<std::size_t>(result.away)];
        ctx.text(home.name, layout.x(24), layout.y(390), kText, layout.font(15));
        drawSprite(ctx, "sprites/scorepanel.png", layout, 186, 372, 152, 74);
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

    layout.offsetX += layout.length(kLogicalWidth + kColumnGap);
    layout.offsetY -= layout.length(kRightColumnStart - 12);

    // "Objectives", "Sponsor Offers" e "Boosts holder" observados no prefab.
    fillRect(ctx, layout, 10, 520, 236, 126, kHubMuted);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 10, 520, 236, 126);
    drawCentered(ctx, layout, label("DESAFIOS", "CHALLENGES"), 128, 531, kHubAmberDark, 15, true);
    drawCentered(ctx, layout, label("Novo desafio", "New challenge"), 128, 558, kHubAmberDark, 12, true);
    drawSprite(ctx, "sprites/star-_grey_.png", layout, 24, 580, 18, 18);
    fillRect(ctx, layout, 46, 584, 174, 7, kPanelBorder);
    fillRect(ctx, layout, 46, 584, 88, 7, kHubGreen);
    drawCentered(ctx, layout, label("Disponível", "Available"), 128, 608, kHubAmberDark, 10);
    // "COLLECT": recolhimento do desafio disponível (leva ao cofre de recompensas).
    const SDL_Rect collectRect{154, 600, 83, 30};
    ctx.button(layout.rect(collectRect.x, collectRect.y, collectRect.w, collectRect.h), label("Coletar", "Collect"), false);
    addTab(ctx, layout, collectRect, label("Coletar", "Collect"), "vault");

    fillRect(ctx, layout, 256, 520, 258, 126, kHubMuted);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 256, 520, 258, 126);
    drawCentered(ctx, layout, label("Ofertas", "Offers"), 385, 531, kHubAmberDark, 15, true);
    drawCentered(ctx, layout, label("Patrocínio", "Sponsorship"), 385, 554, kHubAmberDark, 10);
    drawSprite(ctx, "sprites/coin_stack_01-512.png", layout, 362, 575, 46, 46);
    drawSprite(ctx, "sprites/Info_002_Icon.png", layout, 486, 532, 16, 16);
    drawCentered(ctx, layout, formatMoney(game.cash()), 385, 620, kHubAmberDark, 11, true);
    addTab(ctx, layout, SDL_Rect{256, 520, 258, 126}, label("Patrocínio", "Sponsorship"), "finance");

    fillRect(ctx, layout, 10, 656, 158, 92, kHubMuted);
    drawSprite(ctx, "sprites/Square_7_.png", layout, 10, 656, 158, 92);
    drawSprite(ctx, "sprites/SquadRecoveryCamp.png", layout, 42, 682, 93, 44);
    drawCentered(ctx, layout, label("Bônus", "Boosts"), 89, 662, kHubAmberDark, 14, true);
    drawCentered(ctx, layout, label("Disponível", "Available"), 89, 682, kHubAmberDark, 9);
    addTab(ctx, layout, SDL_Rect{10, 656, 158, 92}, label("Bônus", "Boosts"), "vault");

    // "Confidences": Health, Fans Confidence, Board Confidence, Training, League e Staff.
    struct ConfidenceCard {
        float x;
        float y;
        float w;
        float h;
        const char* english;
        const char* portuguese;
        const char* icon;
        const char* target;
    };
    const ConfidenceCard cards[] = {
        {10, 758, 158, 78, "Health", "Condição", "sprites/fhealth.png", "finance"},
        {183, 758, 158, 78, "Fans Confidence", "Torcida", "sprites/Supporters.png", "staff"},
        {356, 758, 158, 78, "Board Confidence", "Diretoria", "sprites/Board_Icon.png", "staff"},
        {10, 846, 158, 78, "Training", "Treino", "sprites/Training_Icon.png", "training"},
        {183, 846, 158, 78, "League", "Liga", "sprites/football-icon-53581.png", "league"},
        {356, 846, 158, 78, "Staff", "Comissão", "sprites/Staff2_Icon.png", "staff"},
    };

    const int health = averageFitness(game);
    const int fans = std::clamp(50 + (result.homeGoals - result.awayGoals) * 8, 0, 100);
    const int board = std::clamp(
        45 + (static_cast<int>(league.size()) - leaguePosition(game)) * 5, 0, 100);
    for (const auto& card : cards) {
        fillRect(ctx, layout, card.x, card.y, card.w, card.h, kPanelAlt);
        ctx.panel(layout.rect(card.x, card.y, card.w, card.h), kPanelAlt, kPanelBorder);
        drawSprite(ctx, card.icon, layout, card.x + 9, card.y + 13, 34, 34);
        const std::string caption = label(card.portuguese, card.english);
        shellvis::drawTitle(ctx, caption, layout.x(card.x + 48), layout.y(card.y + 12), kText, layout.font(14));
        int value = 50;
        if (card.english == std::string("Health")) value = health;
        else if (card.english == std::string("Fans Confidence")) value = fans;
        else if (card.english == std::string("Board Confidence")) value = board;
        fillRect(ctx, layout, card.x + 48, card.y + 44, 96, 7, kPanelBorder);
        const Color barColor = value >= 60 ? kGood : (value >= 35 ? kHubAmber : kBad);
        fillRect(ctx, layout, card.x + 48, card.y + 44, 96 * value / 100, 7, barColor);
        ctx.textRight(std::to_string(value), layout.x(card.x + card.w - 10),
                      layout.y(card.y + 53), kTextDim, layout.font(11));
        addTab(ctx, layout, SDL_Rect{static_cast<int>(card.x), static_cast<int>(card.y),
                                     static_cast<int>(card.w), static_cast<int>(card.h)},
               caption, card.target);
    }

    // "Team Bar" e "New Form" na base da composição original.
    fillRect(ctx, layout, 10, 934, 504, 76, kHubMuted);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 10, 934, 504, 76);
    const SDL_Rect teamKit = layout.rect(18, 946, 30, 30);
    ctx.kitStrip(teamKit.x, teamKit.y, teamKit.w, teamKit.h, club.kitColors);
    drawCentered(ctx, layout, label("Seu clube", "Your club"), 82, 938, kHubClubText, 12);
    shellvis::drawTitle(ctx, club.name, layout.x(54), layout.y(958), kHubClubText, layout.font(18));
    fillRect(ctx, layout, 432, 940, 40, 40, kPanelAlt);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 432, 940, 40, 40);
    drawCentered(ctx, layout, std::to_string(averageRating(game)), 452, 947, kText, 18, true);
    const int position = leaguePosition(game);
    ctx.textRight(std::to_string(position) + (portuguese ? "º" : ordinalSuffix(position)), layout.x(422),
                  layout.y(966), kTextDim, layout.font(11));
    const std::string date = game.nextRoundDate();
    if (!date.empty()) drawCentered(ctx, layout, longDateLabel(date, portuguese), 262, 987, kHubClubText, 13);
    for (int i = 0; i < 6; ++i) {
        drawSprite(ctx, "sprites/gradientbottotop.png", layout,
                   24 + i * 34, 1002, 32, 12);
    }

    // "ELENCO — MELHORES", bloco preexistente recolocado na nova composição.
    shellvis::drawPanel(ctx, layout.rect(10, 1020, 504, 106));
    shellvis::drawTitle(ctx, label("DESTAQUES DO ELENCO", "SQUAD HIGHLIGHTS"), layout.x(24), layout.y(1030), kHubAmber, layout.font(16));
    auto best = game.squad();
    std::sort(best.begin(), best.end(), [](const fcm::Player& a, const fcm::Player& b) {
        return a.rating > b.rating;
    });
    int rowY = 1057;
    int shown = 0;
    for (const auto& player : best) {
        if (shown++ >= 3) break;
        ctx.text(player.name, layout.x(24), layout.y(rowY), kText, layout.font(13));
        ctx.textRight(std::string(label("GER ", "OVR ")) + std::to_string(player.rating), layout.x(500),
                      layout.y(rowY), kHubMuted, layout.font(13));
        rowY += 22;
    }
}

} // namespace fcm::ui
