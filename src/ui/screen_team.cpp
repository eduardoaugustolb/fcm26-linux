// Tela TEAM: squad do clube e visão geral das informações da equipe.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

#include "screens.hpp"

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

constexpr Color kTeamBlue{16, 119, 255};
constexpr Color kTeamBlueDark{35, 105, 236};
constexpr Color kTeamPanel{13, 63, 153};
constexpr Color kTeamPanelAlt{20, 75, 174};
constexpr Color kTeamBorder{9, 45, 111};
constexpr Color kTeamGreen{84, 231, 51};
constexpr Color kTeamOrange{255, 74, 30};
constexpr Color kTeamWhite{255, 255, 255};
constexpr Color kTeamBlack{10, 10, 10};

// Textos observados no prefab original do Team Info.
constexpr const char* kMaxSquadLabel = "Max Squad Size {0}";
constexpr const char* kEffectiveRatingTooltip = "The effective rating is the rating of the player with fitness, morale, sharpness and other aspects are considered";
constexpr const char* kLowAvailabilityText = "Available Players For Selection is Low";
constexpr const char* kSquadDepthText =
    "The depth of the squad is not good enough. Injuries and suspensions will impact results";

struct TeamLayout {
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

TeamLayout makeLayout(const SDL_Rect& area) {
    TeamLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const TeamLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const TeamLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
}

void drawCentered(UiContext& ctx, const TeamLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int x = layout.x(centerX) - ctx.textWidth(value, layout.font(size)) / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

std::string clippedText(UiContext& ctx, const TeamLayout& layout, const std::string& value,
                        float maxWidth, int size) {
    const int limit = layout.length(maxWidth);
    if (ctx.textWidth(value, layout.font(size)) <= limit) return value;

    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", layout.font(size)) > limit) {
        clipped.pop_back();
    }
    return clipped + "…";
}

// Substitui o marcador {0} de um rótulo do original pelo valor real.
std::string formatLabel(const std::string& label, const std::string& value) {
    std::string out = label;
    const std::size_t pos = out.find("{0}");
    if (pos != std::string::npos) out.replace(pos, 3, value);
    return out;
}

// Quebra um texto longo em linhas, como os tooltips do original.
void drawWrappedText(UiContext& ctx, const TeamLayout& layout, const std::string& text,
                     float x, float y, float width, Color color, int size, int maxLines) {
    std::string line;
    int lines = 0;
    std::size_t pos = 0;
    const int step = size + 3;
    while (pos < text.size() && lines < maxLines) {
        const std::size_t space = text.find(' ', pos);
        const std::string word = text.substr(pos, space == std::string::npos ? space : space - pos);
        if (!line.empty() &&
            ctx.textWidth(line + " " + word, layout.font(size)) > layout.length(width)) {
            ctx.text(line, layout.x(x), layout.y(y + static_cast<float>(lines) * step), color,
                     layout.font(size));
            ++lines;
            line.clear();
            if (lines == maxLines) break;
        }
        if (!line.empty()) line += " ";
        line += word;
        if (space == std::string::npos) break;
        pos = space + 1;
    }
    if (!line.empty() && lines < maxLines) {
        ctx.text(line, layout.x(x), layout.y(y + static_cast<float>(lines) * step), color,
                 layout.font(size));
    }
}

void addButton(UiContext& ctx, const TeamLayout& layout, const SDL_Rect& logicalRect,
               const std::string& label, const std::string& action,
               const std::string& argument, int playerId = -1) {
    UiButton button;
    button.rect = layout.rect(logicalRect.x, logicalRect.y, logicalRect.w, logicalRect.h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.playerId = playerId;
    ctx.addButton(button);
}

void drawBackButton(UiContext& ctx, const TeamLayout& layout) {
    const SDL_Rect rect{0, 0, 68, 58};
    fillRect(ctx, layout, 0, 0, 68, 58, kTeamPanel);
    drawSprite(ctx, "sprites/backarrow-normal.png", layout, 20, 17, 24, 24);
    addButton(ctx, layout, rect, "BACK", "tab", "main");
}

void drawTopNavigation(UiContext& ctx, const TeamLayout& layout) {
    const struct NavButton {
        float x;
        float w;
        const char* label;
        const char* action;
        const char* argument;
    } buttons[] = {
        {68, 152, "SQUAD OVERVIEW", "tab", "team"},
        {220, 151, "LOAN WATCH", "team-section", "loan-watch"},
        {371, 153, "SQUAD REPORT", "tab", "squad"},
    };

    fillRect(ctx, layout, 0, 0, 524, 58, kTeamPanel);
    for (const NavButton& button : buttons) {
        const SDL_Rect rect{static_cast<int>(button.x), 0, static_cast<int>(button.w), 58};
        fillRect(ctx, layout, button.x, 0, button.w, 58, kTeamPanel);
        drawCentered(ctx, layout, button.label, button.x + button.w / 2, 17, kTeamBlack, 18, true);
        addButton(ctx, layout, rect, button.label, button.action, button.argument);
    }
    drawBackButton(ctx, layout);
}

std::vector<const fcm::Player*> filteredSquad(const UiContext& ctx,
                                               const std::vector<fcm::Player>& squad,
                                               std::unordered_set<int>& firstTeamIds) {
    const int filter = ctx.selected("team.filter");
    std::vector<const fcm::Player*> result;
    result.reserve(squad.size());
    for (const fcm::Player& player : squad) {
        const bool include = filter == 0 ||
                             (filter == 1 && firstTeamIds.count(player.id) != 0) ||
                             (filter == 2 && player.age <= 21);
        if (include) result.push_back(&player);
    }
    return result;
}

int positionCount(const std::vector<const fcm::Player*>& players, fcm::Position position) {
    return static_cast<int>(std::count_if(players.begin(), players.end(),
                                          [position](const fcm::Player* player) {
                                              return player->position == position;
                                          }));
}

const fcm::PlayerRole* roleFor(const fcm::PlayerRoles& roles, uint16_t playerId) {
    return roles.roleFor(playerId);
}

void drawSquadHeader(UiContext& ctx, const TeamLayout& layout, const fcm::Club& club,
                      int squadSize) {
    const SDL_Rect header{52, 58, 420, 53};
    fillRect(ctx, layout, 52, 58, 420, 53, kTeamWhite);
    drawSprite(ctx, "sprites/Square_8_.png", layout, 52, 58, 420, 53);
    drawSprite(ctx, "sprites/Badge7b.png", layout, 55, 60, 48, 48);
    drawSprite(ctx, "sprites/Badge1F.png", layout, 55, 60, 48, 48);
    drawCentered(ctx, layout, "Squad", 272, 61, kTeamWhite, 28, true);
    drawCentered(ctx, layout, club.name, 272, 88, kTeamWhite, 13, true);
    drawCentered(ctx, layout, formatLabel(kMaxSquadLabel, std::to_string(squadSize)), 272, 101,
                 kTeamWhite, 12);
    ctx.kitStrip(layout.x(462), layout.y(61), layout.length(8), layout.length(46), club.kitColors);
    (void)header;
}

void drawFilters(UiContext& ctx, const TeamLayout& layout) {
    struct FilterButton {
        float x;
        float w;
        const char* label;
        const char* argument;
    };
    const FilterButton filters[] = {
        {0, 84, "ALL", "all"},
        {84, 215, "1ST TEAM SQUAD", "first-team"},
        {299, 225, "U21 SQUAD", "u21"},
    };
    const int selected = ctx.selected("team.filter");
    for (int i = 0; i < 3; ++i) {
        const FilterButton& filter = filters[i];
        const SDL_Rect rect{static_cast<int>(filter.x), 111, static_cast<int>(filter.w), 57};
        fillRect(ctx, layout, filter.x, 111, filter.w, 57,
                 i == selected ? kTeamBlueDark : kTeamBlue);
        drawSprite(ctx, "sprites/Square_6_.png", layout, filter.x, 111, filter.w, 57);
        drawCentered(ctx, layout, filter.label, filter.x + filter.w / 2, 119, kTeamWhite, 16, true);
        addButton(ctx, layout, rect, filter.label, "team-filter", filter.argument);
    }
}

void drawToggleButton(UiContext& ctx, const TeamLayout& layout) {
    const SDL_Rect rect{440, 8, 32, 44};
    fillRect(ctx, layout, 440, 8, 32, 44, kTeamPanel);
    drawSprite(ctx, "sprites/menu---normal.png", layout, 432, 10, 50, 42);
    addButton(ctx, layout, rect, "Toggle View", "team-view", "toggle");
}

void drawSquadList(UiContext& ctx, const TeamLayout& layout, const fcm::Game& game,
                    const std::vector<const fcm::Player*>& players,
                    const std::vector<fcm::Suspension>& suspensions) {
    fillRect(ctx, layout, 52, 168, 420, 952, kTeamBlue);
    const float rowHeight = 62;
    const float listTop = 174;
    const float listBottom = 1112;
    const int visible = std::max(1, static_cast<int>((listBottom - listTop) / rowHeight));
    const int maxOffset = std::max(0, static_cast<int>(players.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("team.players"), 0, maxOffset);
    ctx.setScrollOffset("team.players", offset);

    if (players.empty()) {
        drawCentered(ctx, layout, "No players in this squad", 262, 560, kTeamWhite, 18, true);
        return;
    }

    for (int index = offset; index < static_cast<int>(players.size()); ++index) {
        const fcm::Player& player = *players[static_cast<std::size_t>(index)];
        const float y = listTop + static_cast<float>(index - offset) * rowHeight;
        if (y + rowHeight > listBottom) break;

        const SDL_Rect row{56, static_cast<int>(y), 412, 58};
        fillRect(ctx, layout, 56, y, 412, 58, index % 2 == 0 ? kTeamBlue : kTeamBlueDark);
        drawSprite(ctx, "sprites/Square_9_.png", layout, 56, y, 412, 58);

        const bool isSelected = index == ctx.selected("team.player");
        if (isSelected) {
            fillRect(ctx, layout, 56, y, 5, 58, kTeamGreen);
        }
        ctx.kitStrip(layout.x(64), layout.y(y + 8), layout.length(34), layout.length(12),
                     game.league()[static_cast<std::size_t>(game.userClub())].kitColors);
        ctx.textBold(clippedText(ctx, layout, player.name, 190, 15), layout.x(104), layout.y(y + 6),
                     isSelected ? kTeamGreen : kTeamWhite, layout.font(15));

        const fcm::PlayerRole* role = roleFor(game.playerRoles(), player.id);
        const std::string roleText = role ? role->role : "—";
        ctx.text(clippedText(ctx, layout, roleText, 190, 12), layout.x(104), layout.y(y + 27),
                 kTeamWhite, layout.font(12));
        ctx.text(fcm::playerPositionName(player.finePosition), layout.x(104), layout.y(y + 42),
                 kTeamWhite, layout.font(11));

        ctx.text("#" + std::to_string(player.shirtNumber), layout.x(320), layout.y(y + 5),
                 kTeamWhite, layout.font(13));
        ctx.textBold(std::to_string(player.rating), layout.x(320), layout.y(y + 24),
                     isSelected ? kTeamGreen : kTeamWhite, layout.font(19));
        ctx.text("Age " + std::to_string(player.age), layout.x(320), layout.y(y + 44),
                 kTeamWhite, layout.font(11));

        const auto suspension = std::find_if(suspensions.begin(), suspensions.end(),
                                             [player](const fcm::Suspension& item) {
                                                 return item.playerId == player.id;
                                             });
        if (suspension != suspensions.end()) {
            ctx.textRight("SUSPENDED", layout.x(460), layout.y(y + 8), kTeamOrange,
                          layout.font(11));
            ctx.textRight(std::to_string(suspension->matchesRemaining) + " match(es)",
                          layout.x(460), layout.y(y + 27), kTeamWhite, layout.font(11));
        } else {
            ctx.textRight("AVAILABLE", layout.x(460), layout.y(y + 8), kTeamGreen,
                          layout.font(11));
        }

        addButton(ctx, layout, row, player.name, "team-player", std::to_string(player.id),
                  static_cast<int>(player.id));
    }
    ctx.scrollbar(layout.rect(52, 168, 420, 952), offset, static_cast<int>(players.size()), visible);
}

void drawInfoPanel(UiContext& ctx, const TeamLayout& layout, const fcm::Game& game,
                    const fcm::Club& club, int leagueIndex,
                    const std::vector<const fcm::Player*>& players,
                    const std::vector<fcm::Suspension>& suspensions) {
    fillRect(ctx, layout, 10, 64, 504, 1056, kTeamPanel);
    drawSprite(ctx, "sprites/white---frame-256px.png", layout, 10, 64, 504, 1056);

    drawSprite(ctx, "sprites/Badge7b.png", layout, 18, 72, 46, 46);
    drawSprite(ctx, "sprites/Badge1F.png", layout, 18, 72, 46, 46);
    drawCentered(ctx, layout, club.name, 262, 73, kTeamWhite, 24, true);
    drawCentered(ctx, layout, "Squad", 262, 102, kTeamWhite, 18, true);
    ctx.kitStrip(layout.x(462), layout.y(73), layout.length(8), layout.length(44), club.kitColors);

    float y = 132;
    fillRect(ctx, layout, 20, y, 484, 132, kTeamPanelAlt);
    drawSprite(ctx, "sprites/Square_9_.png", layout, 20, y, 484, 132);
    ctx.textBold("CLUB", layout.x(34), layout.y(y + 10), kTeamWhite, layout.font(18));
    ctx.text(club.name, layout.x(34), layout.y(y + 35), kTeamWhite, layout.font(15));
    ctx.text(club.stadium.empty() ? "Stadium unavailable" : club.stadium, layout.x(34),
             layout.y(y + 57), kTeamWhite, layout.font(13));
    ctx.text("Nation ID: " + std::to_string(club.nationId), layout.x(34), layout.y(y + 80),
             kTeamWhite, layout.font(12));
    ctx.textBold("COACH", layout.x(286), layout.y(y + 10), kTeamWhite, layout.font(18));
    ctx.text(game.coachName(leagueIndex), layout.x(286), layout.y(y + 35), kTeamWhite,
             layout.font(15));
    ctx.text("Skill " + std::to_string(game.coachSkill(leagueIndex)), layout.x(286),
             layout.y(y + 57), kTeamWhite, layout.font(13));

    const fcm::StaffMember* headCoach = fcm::headCoach(game.staff(), club.id);
    if (headCoach) {
        ctx.text("Staff: " + headCoach->name, layout.x(286), layout.y(y + 80), kTeamWhite,
                 layout.font(12));
    }

    y += 146;
    ctx.textBold("Position Breakdown", layout.x(24), layout.y(y), kTeamWhite, layout.font(18));
    y += 27;
    const struct PositionCount {
        const char* label;
        fcm::Position position;
    } counts[] = {
        {"GK", fcm::Position::Goalkeeper},
        {"DEF", fcm::Position::Defender},
        {"MID", fcm::Position::Midfielder},
        {"ATT", fcm::Position::Forward},
        {"TOTAL", fcm::Position::Goalkeeper},
    };
    const float countWidth = 92;
    for (int i = 0; i < 5; ++i) {
        const float x = 20 + static_cast<float>(i) * countWidth;
        const int value = i == 4 ? static_cast<int>(players.size())
                                  : positionCount(players, counts[i].position);
        fillRect(ctx, layout, x, y, 88, 54, kTeamBlue);
        drawSprite(ctx, "sprites/Square_6_.png", layout, x, y, 88, 54);
        drawCentered(ctx, layout, counts[i].label, x + 44, y + 7, kTeamWhite, 15, true);
        drawCentered(ctx, layout, std::to_string(value), x + 44, y + 28, kTeamWhite, 18, true);
    }

    y += 70;
    ctx.textBold("Suspensions", layout.x(24), layout.y(y), kTeamWhite, layout.font(18));
    y += 26;
    fillRect(ctx, layout, 20, y, 484, 88, kTeamPanelAlt);
    if (suspensions.empty()) {
        ctx.text("No suspended players", layout.x(34), layout.y(y + 12), kTeamWhite,
                 layout.font(14));
    } else {
        int row = 0;
        for (const fcm::Suspension& suspension : suspensions) {
            if (row == 4) break;
            ctx.text(suspension.playerName + " — " + std::to_string(suspension.matchesRemaining) +
                         " match(es)",
                     layout.x(34), layout.y(y + 8 + static_cast<float>(row) * 19), kTeamWhite,
                     layout.font(12));
            ++row;
        }
    }

    y += 104;
    ctx.textBold("Player Roles", layout.x(24), layout.y(y), kTeamWhite, layout.font(18));
    y += 26;
    fillRect(ctx, layout, 20, y, 484, 126, kTeamPanelAlt);
    const auto& roles = game.playerRoles().roles();
    int row = 0;
    for (const fcm::PlayerRole& role : roles) {
        if (row == 6) break;
        const bool belongsToClub = std::any_of(players.begin(), players.end(),
                                               [&role](const fcm::Player* player) {
                                                   return player->id == role.playerId;
                                               });
        if (!belongsToClub) continue;
        ctx.text(role.playerName + " — " + role.role, layout.x(34),
                 layout.y(y + 8 + static_cast<float>(row) * 19), kTeamWhite, layout.font(12));
        ++row;
    }
    if (row == 0) {
        ctx.text("No player roles assigned", layout.x(34), layout.y(y + 12), kTeamWhite,
                 layout.font(14));
    }

    y += 142;
    const SDL_Rect fullSquad{20, static_cast<int>(y), 236, 52};
    const SDL_Rect expiring{264, static_cast<int>(y), 236, 52};
    fillRect(ctx, layout, 20, y, 236, 52, kTeamBlue);
    fillRect(ctx, layout, 264, y, 236, 52, kTeamBlue);
    drawSprite(ctx, "sprites/Square_6_.png", layout, 20, y, 236, 52);
    drawSprite(ctx, "sprites/Square_6_.png", layout, 264, y, 236, 52);
    drawCentered(ctx, layout, "See Full Squad", 138, y + 14, kTeamWhite, 18, true);
    drawCentered(ctx, layout, "Expiring", 382, y + 14, kTeamWhite, 18, true);
    addButton(ctx, layout, fullSquad, "See Full Squad", "tab", "squad");
    addButton(ctx, layout, expiring, "Expiring", "team-section", "expiring");

    y += 64;
    const SDL_Rect staffRect{20, static_cast<int>(y), 236, 52};
    fillRect(ctx, layout, 20, y, 236, 52, kTeamBlue);
    drawSprite(ctx, "sprites/Square_6_.png", layout, 20, y, 236, 52);
    drawCentered(ctx, layout, "STAFF", 138, y + 14, kTeamWhite, 18, true);
    addButton(ctx, layout, staffRect, "STAFF", "tab", "staff");

    // Diagnóstico do elenco com dados reais: profundidade, jogadores
    // indisponíveis (lesões/suspensões) e o tooltip da avaliação efetiva.
    const auto& allPlayers = game.squad();
    int available = 0;
    for (const fcm::Player& player : allPlayers) {
        if (game.playerAvailable(player.id)) ++available;
    }
    const int needed = static_cast<int>(game.startingXI().size()) + 4;
    float infoY = y + 70;
    if (available < needed) {
        ctx.text(kLowAvailabilityText, layout.x(24), layout.y(infoY), kTeamOrange,
                 layout.font(13));
        infoY += 20;
    }
    if (available < needed + 3) {
        drawWrappedText(ctx, layout, kSquadDepthText, 24, infoY, 480, kTeamOrange, 13, 2);
        infoY += 38;
    }
    drawWrappedText(ctx, layout, kEffectiveRatingTooltip, 24, infoY + 6, 480, kTeamWhite, 12, 3);
}

} // namespace

void drawTeamScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto& league = ctx.game->league();
    if (league.empty()) return;

    const TeamLayout layout = makeLayout(area);
    const int leagueIndex = std::clamp(ctx.game->userClub(), 0, static_cast<int>(league.size()) - 1);
    const fcm::Club& club = league[static_cast<std::size_t>(leagueIndex)];
    // No capture original o clube do usuário era "Ipswich Town"; aqui o nome
    // e os demais dados vêm sempre do elenco real do motor.
    const auto& squad = ctx.game->squad();

    shellvis::drawBackground(ctx, area);
    drawSprite(ctx, "sprites/gradientheader.png", layout, 0, 0, 524, 112);

    drawTopNavigation(ctx, layout);
    drawSquadHeader(ctx, layout, club, static_cast<int>(squad.size()));
    drawFilters(ctx, layout);
    drawToggleButton(ctx, layout);

    std::unordered_set<int> firstTeamIds;
    for (const fcm::TrainablePlayer& player : ctx.game->startingXI()) {
        firstTeamIds.insert(player.id);
    }
    const std::vector<const fcm::Player*> players = filteredSquad(ctx, squad, firstTeamIds);

    std::vector<fcm::Suspension> suspensions;
    for (const fcm::Suspension& suspension : ctx.game->discipline().suspendedPlayers()) {
        const bool belongsToClub = std::any_of(squad.begin(), squad.end(),
                                               [&suspension](const fcm::Player& player) {
                                                   return player.id == suspension.playerId;
                                               });
        if (belongsToClub) suspensions.push_back(suspension);
    }

    const int view = ctx.selected("team.view");
    if (view == 1) {
        drawInfoPanel(ctx, layout, *ctx.game, club, leagueIndex, players, suspensions);
    } else {
        drawSquadList(ctx, layout, *ctx.game, players, suspensions);
    }
}

} // namespace fcm::ui
