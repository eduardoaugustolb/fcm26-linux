// Tela PROFILE: perfil do diretor, contrato, agent, records e troféus.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "ui.hpp"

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

constexpr Color kProfileBackground{11, 11, 11};
constexpr Color kProfilePanel{26, 26, 26};
constexpr Color kProfilePanelAlt{36, 36, 53};
constexpr Color kProfileBorder{85, 85, 85};
constexpr Color kProfileWhite{255, 255, 255};
constexpr Color kProfileMuted{217, 217, 217};
constexpr Color kProfileBlue{20, 55, 149};
constexpr Color kProfileGreen{5, 159, 19};
constexpr Color kProfileRed{192, 13, 0};

class ProfileCanvas {
public:
    explicit ProfileCanvas(const SDL_Rect& area) {
        scale_ = std::min(static_cast<float>(area.w) / kLogicalWidth,
                          static_cast<float>(area.h) / kLogicalHeight);
        scale_ = std::max(0.1F, scale_);
        originX_ = area.x + (area.w - length(kLogicalWidth)) / 2;
        originY_ = area.y + (area.h - length(kLogicalHeight)) / 2;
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

    void textRight(UiContext& ctx, const std::string& value, int right, int y, Color color,
                   int size) const {
        ctx.textRight(value, this->x(right), this->y(y), color, font(size));
    }

    void textCenter(UiContext& ctx, const std::string& value, int center, int y, Color color,
                    int size) const {
        ctx.text(value, this->x(center) - ctx.textWidth(value, font(size)) / 2, this->y(y),
                 color, font(size));
    }

    void sprite(UiContext& ctx, const std::string& path, int x, int y, int w, int h) const {
        if (ctx.spriteReady(path)) ctx.sprite(path, this->x(x), this->y(y), length(w), length(h));
    }

private:
    float scale_{1.0F};
    int originX_{};
    int originY_{};
};

std::string clipped(UiContext& ctx, const ProfileCanvas& canvas, const std::string& value,
                    int size, int maxWidth) {
    const int limit = canvas.length(maxWidth);
    if (ctx.textWidth(value, canvas.font(size)) <= limit) return value;

    std::string result = value;
    while (!result.empty() && ctx.textWidth(result + "...", canvas.font(size)) > limit) {
        result.pop_back();
    }
    return result.empty() ? "..." : result + "...";
}

void fillRect(UiContext& ctx, const ProfileCanvas& canvas, int x, int y, int w, int h,
              Color color) {
    const SDL_Rect rect = canvas.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void registerButton(UiContext& ctx, const ProfileCanvas& canvas, int x, int y, int w, int h,
                    const std::string& label, const std::string& action,
                    const std::string& argument = {}) {
    UiButton button;
    button.rect = canvas.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

void drawHeader(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game,
                const fcm::Club& club, int leagueIndex) {
    fillRect(ctx, canvas, 4, 0, 516, 50, kProfileBlue);
    canvas.sprite(ctx, "sprites/gradsquaretop-bot.png", 4, 0, 516, 50);
    canvas.sprite(ctx, "sprites/Badge7b.png", 60, 6, 38, 38);
    canvas.sprite(ctx, "sprites/Badge1F.png", 64, 10, 30, 30);
    ctx.kitStrip(canvas.x(492), canvas.y(6), canvas.length(8), canvas.length(38),
                 club.kitColors);

    canvas.textBold(ctx, game.coachName(leagueIndex), 112, 5, kProfileWhite, 18);
    canvas.text(ctx, "DIRECTOR OF SOCCER", 112, 27, kProfileMuted, 11);
    canvas.textRight(ctx, club.name, 474, 5, kProfileWhite, 13);
    canvas.textRight(ctx, "English", 474, 26, kProfileMuted, 10);

    const SDL_Rect ratingRect = canvas.rect(476, 4, 40, 42);
    fillRect(ctx, canvas, 476, 4, 40, 42, kProfilePanelAlt);
    canvas.sprite(ctx, "sprites/Button_blank.png", 476, 4, 40, 42);
    canvas.textCenter(ctx, std::to_string(game.coachSkill(leagueIndex)), 496, 13,
                      kProfileWhite, 18);
    (void)ratingRect;
}

void drawStatistics(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game,
                    const fcm::Club& club) {
    const int x = 21;
    const int width = 482;
    fillRect(ctx, canvas, x, 64, width, 220, kProfilePanel);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent70_.png", x, 64, width, 220);
    canvas.textCenter(ctx, "STATISTICS", 262, 70, {47, 48, 60}, 18);

    const int transferY = 100;
    const int transferWidth = 104;
    canvas.sprite(ctx, "sprites/gradientheader.png", x, transferY, transferWidth, 30);
    canvas.sprite(ctx, "sprites/gradientheader.png", x + 106, transferY, transferWidth, 30);
    canvas.sprite(ctx, "sprites/gradientheader.png", x + 212, transferY, transferWidth, 30);
    canvas.textCenter(ctx, "Transfers Out", x + transferWidth / 2, transferY + 9,
                      kProfileWhite, 10);
    canvas.textCenter(ctx, "Transfer In", x + 106 + transferWidth / 2, transferY + 9,
                      kProfileWhite, 10);
    canvas.textCenter(ctx, "Profit Loss", x + 212 + transferWidth / 2, transferY + 9,
                      kProfileWhite, 10);

    const int statY = 130;
    const int statWidth = 78;
    canvas.sprite(ctx, "sprites/gradientheader.png", x, statY, statWidth, 30);
    canvas.sprite(ctx, "sprites/gradientheader.png", x + 80, statY, statWidth, 30);
    canvas.sprite(ctx, "sprites/gradientheader.png", x + 160, statY, statWidth, 30);
    canvas.sprite(ctx, "sprites/gradientheader.png", x + 240, statY, statWidth, 30);
    canvas.textCenter(ctx, "League Titles", x + statWidth / 2, statY + 9, kProfileWhite, 10);
    canvas.textCenter(ctx, "Cup Wins", x + 80 + statWidth / 2, statY + 9, kProfileWhite, 10);
    canvas.textCenter(ctx, "Promotions", x + 160 + statWidth / 2, statY + 9, kProfileWhite, 10);
    canvas.textCenter(ctx, "Relegations", x + 240 + statWidth / 2, statY + 9, kProfileWhite, 10);

    // Estatisticas reais da carreira: titulos, copas, promocoes e rebaixamentos.
    canvas.textCenter(ctx, std::to_string(game.leagueTitles()), x + statWidth / 2, statY + 34,
                      kProfileWhite, 13);
    canvas.textCenter(ctx, std::to_string(game.cupWins()), x + 80 + statWidth / 2, statY + 34,
                      kProfileWhite, 13);
    canvas.textCenter(ctx, std::to_string(game.promotionsCount()), x + 160 + statWidth / 2,
                      statY + 34, kProfileWhite, 13);
    canvas.textCenter(ctx, std::to_string(game.relegationsCount()), x + 240 + statWidth / 2,
                      statY + 34, kProfileWhite, 13);

    canvas.text(ctx, "Temporada " + std::to_string(game.seasonNumber()), x + 8, 205,
                kProfileWhite, 13);
    canvas.text(ctx, club.stadium.empty() ? "Stadium unavailable" : club.stadium,
                x + 8, 226, kProfileMuted, 12);
    canvas.textRight(ctx, "Elenco " + std::to_string(game.squad().size()), x + width - 8,
                     205, kProfileWhite, 13);
    canvas.textRight(ctx, "Confiança da diretoria " + std::to_string(game.board().confidence()) + "%",
                     x + width - 8, 226, kProfileMuted, 12);
}

void drawContract(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game,
                   const fcm::Club& club, int leagueIndex) {
    const int x = 318;
    const int y = 296;
    const int width = 199;
    const int height = 222;
    fillRect(ctx, canvas, x, y, width, height, kProfilePanel);
    canvas.sprite(ctx, "sprites/Square_11_.png", x, y, width, height);
    canvas.sprite(ctx, "sprites/Badge7b.png", 395, y, 44, 44);
    canvas.sprite(ctx, "sprites/Badge1F.png", 395, y, 44, 44);
    canvas.textCenter(ctx, club.name, x + width / 2, y + 51, kProfileWhite, 14);
    canvas.textCenter(ctx, "CURRENT PHILOSOPHY", x + width / 2, y + 92, kProfileWhite, 11);
    canvas.textCenter(ctx, "Habilidade do técnico " + std::to_string(game.coachSkill(leagueIndex)),
                      x + width / 2, y + 108, kProfileMuted, 11);

    const int infoY = y + 188;
    fillRect(ctx, canvas, 322, infoY, 191, 29, kProfilePanelAlt);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent.png", 322, infoY, 191, 29);
    canvas.sprite(ctx, "sprites/contract-_1_.png", 326, infoY, 26, 26);
    canvas.textCenter(ctx, "—", 424, infoY + 7, kProfileWhite, 14);

    const int detailY = y + 120;
    fillRect(ctx, canvas, 322, detailY, 191, 68, kProfilePanelAlt);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent.png", 322, detailY, 191, 68);
    canvas.sprite(ctx, "sprites/Btn_Token_Ingame.png", 326, detailY + 5, 20, 20);
    canvas.text(ctx, "PER MONTH", 350, detailY + 5, kProfileWhite, 11);
    canvas.sprite(ctx, "sprites/Btn_Token_Ingame.png", 326, detailY + 25, 20, 20);
    canvas.text(ctx, "WIN BONUS", 350, detailY + 25, kProfileWhite, 11);
    canvas.sprite(ctx, "sprites/Btn_Token_Ingame.png", 326, detailY + 45, 20, 20);
    canvas.text(ctx, "Draw Bonus", 350, detailY + 45, kProfileWhite, 11);
    canvas.sprite(ctx, "sprites/Btn_Token_Ingame.png", 450, detailY + 44, 20, 20);
    canvas.text(ctx, "HIT TARGETS", 474, detailY + 44, kProfileWhite, 11);
}

void drawJobActions(UiContext& ctx, const ProfileCanvas& canvas) {
    const int x = 318;
    const int y = 528;
    const int width = 97;
    fillRect(ctx, canvas, x, y, width, 30, kProfileBlue);
    canvas.sprite(ctx, "sprites/Square_6_.png", x, y, width, 30);
    canvas.textCenter(ctx, "View Jobs", x + width / 2, y + 8, kProfileWhite, 12);
    registerButton(ctx, canvas, x, y, width, 30, "View Jobs", "profile-view-jobs");

    fillRect(ctx, canvas, x + 102, y, width, 30, kProfilePanelAlt);
    canvas.sprite(ctx, "sprites/Square_6_.png", x + 102, y, width, 30);
    canvas.textCenter(ctx, "Upgrade", x + 102 + width / 2, y + 8, kProfileWhite, 12);
    registerButton(ctx, canvas, x + 102, y, width, 30, "Upgrade", "profile-upgrade");
}

void drawAgent(UiContext& ctx, const ProfileCanvas& canvas) {
    const int x = 318;
    const int y = 591;
    const int width = 199;
    const int height = 144;
    fillRect(ctx, canvas, x, y, width, height, kProfilePanel);
    canvas.sprite(ctx, "sprites/Square_11_.png", x, y, width, height);
    canvas.textCenter(ctx, "AGENT", x + width / 2, y + 5, kProfileWhite, 14);

    fillRect(ctx, canvas, x + 3, y + 30, width - 6, 108, {43, 45, 53});
    canvas.sprite(ctx, "sprites/gradsquarebot-top.png", x + 3, y + 30, width - 6, 108);
    canvas.sprite(ctx, "sprites/Shadow.png", x + 48, y + 42, 100, 72);

    const int buttonY = y + height - 39;
    fillRect(ctx, canvas, x + 3, buttonY, width - 6, 35, kProfileBlue);
    canvas.sprite(ctx, "sprites/Square_6_.png", x + 3, buttonY, width - 6, 35);
    canvas.textCenter(ctx, "HIRE AGENT", x + width / 2, buttonY + 9, kProfileWhite, 14);
    registerButton(ctx, canvas, x + 3, buttonY, width - 6, 35, "HIRE AGENT",
                   "profile-hire-agent");
}

void drawNameBar(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game,
                 int leagueIndex) {
    const int x = 5;
    const int y = 623;
    const int width = 309;
    fillRect(ctx, canvas, x, y, width, 43, kProfilePanel);
    canvas.sprite(ctx, "sprites/Square_11_.png", x, y, width, 43);
    canvas.sprite(ctx, "sprites/VIP.png", x + 2, y + 2, 32, 32);
    canvas.sprite(ctx, "sprites/CoachingBadge2.png", x + 39, y + 5, 32, 32);
    canvas.text(ctx, "REPUTATION", x + 76, y + 3, kProfileMuted, 10);
    canvas.textBold(ctx, std::to_string(game.clubStaff().staffReputation()), x + 76, y + 13,
                    kProfileWhite, 12);
    canvas.text(ctx, "LEVEL", x + 76, y + 26, kProfileMuted, 10);
    canvas.textBold(ctx, std::to_string(game.coachSkill(leagueIndex)), x + 120, y + 25,
                    kProfileWhite, 12);

    // Edicao do nome do manager (rotulos de acao do original).
    const int editWidth = 84;
    const int editY = y + 5;
    fillRect(ctx, canvas, x + 138, editY, editWidth, 33, kProfileBlue);
    canvas.sprite(ctx, "sprites/Square_6_.png", x + 138, editY, editWidth, 33);
    canvas.textCenter(ctx, "Edit First Name", x + 138 + editWidth / 2, editY + 11,
                      kProfileWhite, 10);
    registerButton(ctx, canvas, x + 138, editY, editWidth, 33, "Edit First Name",
                   "profile-edit-first-name");
    fillRect(ctx, canvas, x + 224, editY, editWidth, 33, kProfileBlue);
    canvas.sprite(ctx, "sprites/Square_6_.png", x + 224, editY, editWidth, 33);
    canvas.textCenter(ctx, "Edit Surname", x + 224 + editWidth / 2, editY + 11,
                      kProfileWhite, 10);
    registerButton(ctx, canvas, x + 224, editY, editWidth, 33, "Edit Surname",
                   "profile-edit-surname");
}

void drawTrophies(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game) {
    const int x = 5;
    const int y = 664;
    const int width = 512;
    const int height = 139;
    fillRect(ctx, canvas, x, y, width, height, kProfilePanel);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent70_.png", x, y, width, height);
    canvas.textBold(ctx, "Trophies", x + 10, y + 5, kProfileWhite, 14);

    // Trofeus da carreira (historico multi-temporada); sem trofeus, os premios
    // da temporada em curso.
    std::vector<std::string> awards;
    for (const auto& trophy : game.seasonHistory().trophies()) {
        awards.push_back(trophy.won ? trophy.competition + " - " + trophy.year + " (Conquistado)"
                                    : trophy.competition + " - " + trophy.year + " (Vice)");
    }
    if (awards.empty()) awards = game.seasonAwards();
    const int listTop = y + 30;
    const int listBottom = y + height - 5;
    const int rowHeight = 21;
    const int visible = std::max(1, (listBottom - listTop) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(awards.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("profile.trophies"), 0, maxOffset);
    ctx.setScrollOffset("profile.trophies", offset);

    if (awards.empty()) {
        canvas.text(ctx, "No awards this season", x + 12, listTop + 4, kProfileMuted, 12);
    } else {
        for (int index = offset; index < static_cast<int>(awards.size()); ++index) {
            const int rowY = listTop + (index - offset) * rowHeight;
            if (rowY + rowHeight > listBottom) break;
            canvas.text(ctx, clipped(ctx, canvas, awards[static_cast<std::size_t>(index)], 12,
                                    width - 40),
                        x + 12, rowY, kProfileWhite, 12);
        }
    }
    ctx.scrollbar(canvas.rect(x + 8, listTop, width - 16, listBottom - listTop), offset,
                  static_cast<int>(awards.size()), visible);
}

// Linha "P {0}   W {1}   D {2}   L {3}  Win Ratio {4}%  {5} Pts Per Game" do
// original: carreira do manager (historico de temporadas + temporada em curso).
std::string managementRecordLine(const fcm::Game& game) {
    int played = 0;
    int won = 0;
    int drawn = 0;
    int lost = 0;
    int points = 0;
    bool currentSeasonRecorded = false;
    for (const fcm::SeasonRecord& season : game.seasonHistory().seasonRecords()) {
        played += season.played;
        won += season.won;
        drawn += season.drawn;
        lost += season.lost;
        points += season.leaguePoints;
        currentSeasonRecorded |= season.seasonNumber == game.seasonNumber();
    }
    if (!currentSeasonRecorded) {
        for (const fcm::TableRow& row : game.standings()) {
            if (row.team != game.userClub()) continue;
            played += row.played;
            won += row.won;
            drawn += row.drawn;
            lost += row.lost;
            points += row.points;
            break;
        }
    }
    const int winRatio = played > 0 ? (won * 100 + played / 2) / played : 0;
    const double pointsPerGame = played > 0 ? static_cast<double>(points) / played : 0.0;
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer),
                  "P %d   W %d   D %d   L %d  Win Ratio %d%%  %.2f Pts Per Game", played, won,
                  drawn, lost, winRatio, pointsPerGame);
    return buffer;
}

void drawRecords(UiContext& ctx, const ProfileCanvas& canvas, const fcm::Game& game) {
    const int x = 5;
    const int y = 806;
    const int width = 512;
    const int height = 270;
    fillRect(ctx, canvas, x, y, width, height, kProfilePanel);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent70_.png", x, y, width, height);
    fillRect(ctx, canvas, x, y, width, 40, kProfilePanelAlt);
    canvas.textBold(ctx, "CLUB RECORDS", x + 10, y + 8, kProfileWhite, 15);

    const int buttonX = x + width - 184;
    fillRect(ctx, canvas, buttonX, y + 2, 180, 36, kProfileBlue);
    canvas.sprite(ctx, "sprites/Square_6_.png", buttonX, y + 2, 180, 36);
    canvas.textCenter(ctx, "DIRECTOR RECORDS", buttonX + 90, y + 9, kProfileWhite, 12);
    registerButton(ctx, canvas, buttonX, y + 2, 180, 36, "DIRECTOR RECORDS",
                   "profile-director-records");

    fillRect(ctx, canvas, x, y + 31, width, 31, {22, 30, 70});
    canvas.text(ctx, managementRecordLine(game), x + 14, y + 38, kProfileWhite, 13);

    std::vector<std::string> rows;
    for (const fcm::Player& player : game.squad()) {
        rows.push_back(player.name + "   " + std::to_string(player.rating));
    }
    rows.push_back("Confiança da diretoria: " + std::to_string(game.board().confidence()) + "%");
    for (const fcm::BoardTarget& target : game.board().targets()) {
        const std::string state = target.achieved ? "Met" : (target.failed ? "Failed" : "Pending");
        rows.push_back("[" + state + "] " + target.description);
    }
    for (const std::string& line : game.discipline().summary()) rows.push_back(line);

    const int listTop = y + 62;
    const int listBottom = y + height - 36;
    const int rowHeight = 20;
    const int visible = std::max(1, (listBottom - listTop) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("profile.records"), 0, maxOffset);
    ctx.setScrollOffset("profile.records", offset);

    for (int index = offset; index < static_cast<int>(rows.size()); ++index) {
        const int rowY = listTop + (index - offset) * rowHeight;
        if (rowY + rowHeight > listBottom) break;
        const std::string& row = rows[static_cast<std::size_t>(index)];
        const Color color = row.find("Failed]") != std::string::npos ? kProfileRed
                          : row.find("Met]") != std::string::npos ? kProfileGreen
                                                                  : kProfileWhite;
        canvas.text(ctx, clipped(ctx, canvas, row, 12, width - 42), x + 14, rowY, color, 12);
    }
    ctx.scrollbar(canvas.rect(x + 8, listTop, width - 16, listBottom - listTop), offset,
                  static_cast<int>(rows.size()), visible);
}

void drawFooter(UiContext& ctx, const ProfileCanvas& canvas) {
    const int actionY = 1000;
    const int actionHeight = 48;
    const int actionWidth = 131;
    const char* labels[] = {"TROPHIES", "ACHIEVEMENTS", "LEADERBOARDS", "ACTION"};
    const char* actions[] = {"profile-trophies", "profile-achievements", "profile-leaderboards",
                             "profile-action"};
    for (int index = 0; index < 4; ++index) {
        const int x = index * actionWidth;
        const int width = index == 3 ? kLogicalWidth - x : actionWidth;
        fillRect(ctx, canvas, x, actionY, width, actionHeight, kProfileBlue);
        canvas.sprite(ctx, "sprites/Square_6_.png", x, actionY, width, actionHeight);
        canvas.textCenter(ctx, labels[index], x + width / 2, actionY + 14, kProfileWhite, 14);
        registerButton(ctx, canvas, x, actionY, width, actionHeight, labels[index],
                       actions[index]);
    }

    fillRect(ctx, canvas, 0, 1048, 524, 88, kProfilePanel);
    canvas.sprite(ctx, "sprites/backarrow-normal.png", 16, 1072, 30, 30);
    registerButton(ctx, canvas, 0, 1048, 62, 88, "BACK", "tab", "main");

    canvas.sprite(ctx, "sprites/Shareic.png", 490, 1077, 24, 24);
    registerButton(ctx, canvas, 476, 1048, 48, 88, "Share", "profile-share");
}

} // namespace

void drawProfileScreen(UiContext& ctx, const SDL_Rect& area) {
    if (!ctx.game) return;

    const ProfileCanvas canvas(area);
    shellvis::drawBackground(ctx, area);
    const auto& league = ctx.game->league();
    if (league.empty()) return;
    const int leagueIndex = std::clamp(ctx.game->userClub(), 0,
                                       static_cast<int>(league.size()) - 1);
    const fcm::Club& club = league[static_cast<std::size_t>(leagueIndex)];

    drawHeader(ctx, canvas, *ctx.game, club, leagueIndex);
    drawStatistics(ctx, canvas, *ctx.game, club);
    drawContract(ctx, canvas, *ctx.game, club, leagueIndex);
    drawJobActions(ctx, canvas);
    drawAgent(ctx, canvas);
    drawNameBar(ctx, canvas, *ctx.game, leagueIndex);
    drawTrophies(ctx, canvas, *ctx.game);
    drawRecords(ctx, canvas, *ctx.game);
    drawFooter(ctx, canvas);
}

} // namespace fcm::ui
