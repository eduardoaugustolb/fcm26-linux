// Tela TEAM: elenco do clube e visão geral das informações da equipe.

#include <algorithm>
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

constexpr int kRowHeight = 36;

const fcm::PlayerRole* roleFor(const fcm::PlayerRoles& roles, uint16_t playerId) {
    return roles.roleFor(playerId);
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

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;
    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

int positionCount(const std::vector<const fcm::Player*>& players, fcm::Position position) {
    return static_cast<int>(std::count_if(players.begin(), players.end(),
                                          [position](const fcm::Player* player) {
                                              return player->position == position;
                                          }));
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, int playerId = -1) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.playerId = playerId;
    ctx.addButton(button);
}

void drawFilterTabs(UiContext& ctx, const SDL_Rect& bar, int selected) {
    const struct Filter {
        const char* label;
        const char* action;
    } filters[] = {
        {"Todos", "all"},
        {"Elenco principal", "first-team"},
        {"Sub-21", "u21"},
    };
    int x = bar.x;
    for (int i = 0; i < 3; ++i) {
        const int width = ctx.textWidth(filters[i].label, 13) + 34;
        const SDL_Rect tab{x, bar.y + 6, width, 30};
        const bool active = i == selected;
        ctx.button(tab, filters[i].label, false, true,
                   active ? ButtonStyle::Primary : ButtonStyle::Ghost);
        addButton(ctx, tab, filters[i].label, "team-filter", filters[i].action);
        x += width + 8;
    }
}

void drawTopBar(UiContext& ctx, const SDL_Rect& area, const std::string& clubName,
                const std::string& stadium, int squadSize, int view) {
    const SDL_Rect back{area.x + 14, area.y + 12, 40, 34};
    ctx.button(back, "", false, true, ButtonStyle::Secondary);
    ctx.sprite("sprites/backarrow-normal.png", back.x + 9, back.y + 5, 22, 22);
    addButton(ctx, back, "Voltar", "tab", "main");

    ctx.textBold("Elenco", area.x + 68, area.y + 8, kText, 22);
    ctx.text(clippedText(ctx, clubName, area.w / 2, 13), area.x + 68, area.y + 34, kTextDim, 13);

    const std::string summary = std::to_string(squadSize) + " jogadores" +
                                (stadium.empty() ? std::string() : "  ·  " + stadium);
    ctx.textRight(summary, area.x + area.w - 190, area.y + 18, kTextDim, 13);

    const SDL_Rect toggle{area.x + area.w - 166, area.y + 12, 152, 34};
    ctx.button(toggle, view == 1 ? "Lista de jogadores" : "Painel do clube", false, true,
               ButtonStyle::Secondary);
    addButton(ctx, toggle, "Alternar visão", "team-view", "toggle");

    const SDL_Rect nav{area.x + area.w - 468, area.y + 12, 286, 34};
    const struct NavItem {
        const char* label;
        const char* action;
        const char* argument;
    } items[] = {
        {"Visão geral", "tab", "team"},
        {"Empréstimos", "team-section", "loan-watch"},
        {"Relatório do elenco", "tab", "squad"},
    };
    int x = nav.x;
    for (const NavItem& item : items) {
        const int width = ctx.textWidth(item.label, 12) + 22;
        const SDL_Rect button{x, nav.y, width, nav.h};
        ctx.button(button, item.label, false, true, ButtonStyle::Secondary);
        addButton(ctx, button, item.label, item.action, item.argument);
        x += width + 8;
    }
}

struct SquadColumns {
    int number;
    int name;
    int position;
    int role;
    int form;
    int age;
    int rating;
    int status;
};

SquadColumns squadColumns(const SDL_Rect& panel) {
    SquadColumns columns{};
    columns.number = panel.x + 16;
    columns.name = panel.x + 66;
    columns.position = panel.x + 340;
    columns.role = panel.x + 520;
    columns.form = panel.x + 700;
    columns.age = panel.x + panel.w - 330;
    columns.rating = panel.x + panel.w - 260;
    columns.status = panel.x + panel.w - 120;
    return columns;
}

void drawSquadHeader(UiContext& ctx, const SDL_Rect& header, const SDL_Rect& panel) {
    ctx.panel(header, kSurfaceRaised, kPanelBorder);
    const SquadColumns columns = squadColumns(panel);
    const int y = header.y + (header.h - 12) / 2;
    ctx.textRight("#", columns.number + 18, y, kTextDim, 12);
    ctx.text("Jogador", columns.name, y, kTextDim, 12);
    ctx.text("Posição", columns.position, y, kTextDim, 12);
    ctx.text("Perfil", columns.role, y, kTextDim, 12);
    ctx.textRight("Forma", columns.form + 44, y, kTextDim, 12);
    ctx.textRight("Idade", columns.age + 30, y, kTextDim, 12);
    ctx.textRight("OVR", columns.rating + 30, y, kTextDim, 12);
    ctx.text("Situação", columns.status, y, kTextDim, 12);
}

void drawSquadTable(UiContext& ctx, const SDL_Rect& panel, const fcm::Game& game,
                    const std::vector<const fcm::Player*>& players,
                    const std::vector<fcm::Suspension>& suspensions) {
    shellvis::drawPanel(ctx, panel);
    const SDL_Rect header{panel.x + 8, panel.y + 8, panel.w - 16, 30};
    drawSquadHeader(ctx, header, panel);

    const int listTop = panel.y + 44;
    const int listBottom = panel.y + panel.h - 12;
    const int visible = std::max(1, (listBottom - listTop) / kRowHeight);
    const int maxOffset = std::max(0, static_cast<int>(players.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("team.players"), 0, maxOffset);
    ctx.setScrollOffset("team.players", offset);

    if (players.empty()) {
        ctx.text("Nenhum jogador neste elenco.", panel.x + 18, listTop + 16, kTextDim, 14);
        return;
    }

    const auto& club = game.league()[static_cast<std::size_t>(game.userClub())];
    for (int index = offset; index < static_cast<int>(players.size()); ++index) {
        const fcm::Player& player = *players[static_cast<std::size_t>(index)];
        const int y = listTop + (index - offset) * kRowHeight;
        if (y + kRowHeight > listBottom) break;

        const SDL_Rect row{panel.x + 8, y, panel.w - 16, kRowHeight - 2};
        const bool selected = index == ctx.selected("team.player");
        ctx.panel(row, index % 2 == 0 ? kSurface : kPanel, kPanel);
        if (selected) ctx.selectionBar(row);

        const SquadColumns columns = squadColumns(panel);
        const int textY = y + 8;
        ctx.textRight(std::to_string(player.shirtNumber), columns.number + 18, textY, kTextDim, 12);
        ctx.kitStrip(columns.name - 18, y + 10, 14, 14, club.kitColors);
        ctx.textBold(clippedText(ctx, player.name, columns.position - columns.name - 24, 14),
                     columns.name, textY, selected ? kAccent : kText, 14);

        const auto& roles = game.playerRoles();
        const fcm::PlayerRole* role = roleFor(roles, player.id);
        ctx.text(clippedText(ctx, fcm::playerPositionName(player.finePosition),
                            columns.role - columns.position - 12, 12),
                 columns.position, textY, kTextDim, 12);
        ctx.text(clippedText(ctx, role != nullptr ? role->role : "—",
                            columns.age - columns.role - 12, 12),
                 columns.role, textY, kTextDim, 12);
        ctx.textRight(std::to_string(player.form), columns.form + 44, textY, kTextDim, 12);
        ctx.textRight(std::to_string(player.age), columns.age + 30, textY, kTextDim, 12);
        ctx.textBold(std::to_string(player.rating), columns.rating + 30, textY,
                     selected ? kAccent : kText, 14);

        const auto suspension = std::find_if(suspensions.begin(), suspensions.end(),
                                             [&player](const fcm::Suspension& item) {
                                                 return item.playerId == player.id;
                                             });
        if (suspension != suspensions.end()) {
            ctx.text("Suspenso (" + std::to_string(suspension->matchesRemaining) + ")",
                     columns.status, textY, kBad, 12);
        } else if (!game.playerAvailable(player.id)) {
            ctx.text("Indisponível", columns.status, textY, kWarning, 12);
        } else {
            ctx.text("Disponível", columns.status, textY, kGood, 12);
        }

        addButton(ctx, row, player.name, "team-player", std::to_string(player.id),
                  static_cast<int>(player.id));
    }
    ctx.scrollbar(panel, offset, static_cast<int>(players.size()), visible);
}

void drawMetricCard(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                    const std::string& value, Color color) {
    ctx.panel(rect, kSurface, kPanelBorder);
    ctx.text(label, rect.x + 14, rect.y + 10, kTextDim, 12);
    ctx.textBold(value, rect.x + 14, rect.y + 30, color, 17);
}

void drawInfoPanel(UiContext& ctx, const fcm::Game& game, const fcm::Club& club,
                   int leagueIndex, const std::vector<const fcm::Player*>& players,
                   const std::vector<fcm::Suspension>& suspensions, const SDL_Rect& area) {
    const int gap = 14;
    const int columnWidth = std::min(460, std::max(340, area.w / 3));
    const int gridWidth = area.w - columnWidth - gap;
    const SDL_Rect clubPanel{area.x, area.y, gridWidth, 108};
    ctx.panel(clubPanel, kPanel, kPanelBorder);
    ctx.textBold("Clube", clubPanel.x + 16, clubPanel.y + 12, kAccent, 16);
    ctx.textBold(clippedText(ctx, club.name, gridWidth - 40, 16), clubPanel.x + 16,
                 clubPanel.y + 38, kText, 16);
    ctx.text(clippedText(ctx, club.stadium.empty() ? "Estádio não informado" : club.stadium,
                         gridWidth - 40, 12),
             clubPanel.x + 16, clubPanel.y + 62, kTextDim, 12);
    ctx.textRight(std::to_string(players.size()) + " jogadores", clubPanel.x + gridWidth - 16,
                  clubPanel.y + 12, kTextDim, 12);

    const SDL_Rect coachPanel{clubPanel.x + gridWidth + gap, area.y, columnWidth, 108};
    ctx.panel(coachPanel, kPanel, kPanelBorder);
    ctx.textBold("Técnico", coachPanel.x + 16, coachPanel.y + 12, kAccent, 16);
    ctx.text(clippedText(ctx, game.coachName(leagueIndex), columnWidth - 32, 15),
             coachPanel.x + 16, coachPanel.y + 38, kText, 15);
    ctx.text(std::to_string(game.clubStaff().staff().size()) + " membros na comissão",
             coachPanel.x + 16, coachPanel.y + 62, kTextDim, 12);

    const int secondRow = area.y + 120;
    const int tileWidth = (gridWidth - gap * 4) / 5;
    const struct PositionCount {
        const char* label;
        fcm::Position position;
    } counts[] = {
        {"GOL", fcm::Position::Goalkeeper},
        {"DEF", fcm::Position::Defender},
        {"MEI", fcm::Position::Midfielder},
        {"ATA", fcm::Position::Forward},
    };
    for (int i = 0; i < 4; ++i) {
        const SDL_Rect tile{area.x + i * (tileWidth + gap), secondRow, tileWidth, 74};
        drawMetricCard(ctx, tile, counts[i].label,
                       std::to_string(positionCount(players, counts[i].position)), kText);
    }
    const SDL_Rect total{area.x + 4 * (tileWidth + gap), secondRow,
                         gridWidth - 4 * (tileWidth + gap), 74};
    drawMetricCard(ctx, total, "Total", std::to_string(players.size()), kAccent);

    int y = secondRow + 88;
    const int cardHeight = std::max(120, area.y + area.h - y - 132);
    const SDL_Rect suspensionsCard{area.x, y, gridWidth / 2 - gap / 2, cardHeight};
    ctx.panel(suspensionsCard, kPanel, kPanelBorder);
    ctx.textBold("Suspensões", suspensionsCard.x + 16, suspensionsCard.y + 12, kAccent, 15);
    if (suspensions.empty()) {
        ctx.text("Nenhum jogador suspenso.", suspensionsCard.x + 16, suspensionsCard.y + 42,
                 kTextDim, 13);
    } else {
        int row = 0;
        for (const fcm::Suspension& suspension : suspensions) {
            if (row == 6) break;
            const int rowY = suspensionsCard.y + 40 + row * 22;
            ctx.text(clippedText(ctx, suspension.playerName, suspensionsCard.w - 120, 13),
                     suspensionsCard.x + 16, rowY, kText, 13);
            ctx.textRight(std::to_string(suspension.matchesRemaining) + " jogo(s)",
                          suspensionsCard.x + suspensionsCard.w - 16, rowY, kBad, 12);
            ++row;
        }
    }

    const SDL_Rect rolesCard{area.x + gridWidth / 2 + gap / 2, y, gridWidth / 2 - gap / 2,
                             cardHeight};
    ctx.panel(rolesCard, kPanel, kPanelBorder);
    ctx.textBold("Perfis dos jogadores", rolesCard.x + 16, rolesCard.y + 12, kAccent, 15);
    int row = 0;
    for (const fcm::PlayerRole& role : game.playerRoles().roles()) {
        if (row == 6) break;
        const bool belongsToClub = std::any_of(players.begin(), players.end(),
                                               [&role](const fcm::Player* player) {
                                                   return player->id == role.playerId;
                                               });
        if (!belongsToClub) continue;
        const int rowY = rolesCard.y + 40 + row * 22;
        ctx.text(clippedText(ctx, role.playerName, rolesCard.w - 160, 13), rolesCard.x + 16, rowY,
                 kText, 13);
        ctx.textRight(clippedText(ctx, role.role, 120, 12), rolesCard.x + rolesCard.w - 16, rowY,
                      kTextDim, 12);
        ++row;
    }
    if (row == 0) {
        ctx.text("Nenhum perfil atribuído.", rolesCard.x + 16, rolesCard.y + 42, kTextDim, 13);
    }

    const int actionsY = area.y + area.h - 112;
    const int actionWidth = (gridWidth - gap * 2) / 3;
    const struct Action {
        const char* label;
        const char* action;
        const char* argument;
    } actions[] = {
        {"Ver elenco completo", "tab", "squad"},
        {"Contratos a vencer", "team-section", "expiring"},
        {"Comissão técnica", "tab", "staff"},
    };
    for (int i = 0; i < 3; ++i) {
        const SDL_Rect button{area.x + i * (actionWidth + gap), actionsY, actionWidth, 38};
        ctx.button(button, actions[i].label, false, true, ButtonStyle::Secondary);
        addButton(ctx, button, actions[i].label, actions[i].action, actions[i].argument);
    }

    const SDL_Rect diagnostics{area.x, actionsY + 50, gridWidth, 52};
    ctx.panel(diagnostics, kSurface, kPanelBorder);
    int available = 0;
    for (const fcm::Player* player : players) {
        if (game.playerAvailable(player->id)) ++available;
    }
    const int needed = static_cast<int>(game.startingXI().size()) + 4;
    std::string message = std::to_string(available) + " jogadores disponíveis de " +
                          std::to_string(players.size()) + " no elenco.";
    if (available < needed) {
        message += "  ·  Elenco curto: lesões e suspensões afetam os resultados.";
    }
    ctx.text(clippedText(ctx, message, diagnostics.w - 32, 12), diagnostics.x + 16,
             diagnostics.y + 18, available < needed ? kWarning : kTextDim, 12);

    const SDL_Rect right{area.x + gridWidth + gap, secondRow, columnWidth,
                         area.y + area.h - secondRow};
    ctx.panel(right, kPanel, kPanelBorder);
    ctx.textBold("Saúde do elenco", right.x + 16, right.y + 12, kAccent, 15);
    int line = 0;
    const auto card = [&](const std::string& label, const std::string& value, Color color) {
        const int rowY = right.y + 44 + line * 30;
        ctx.text(label, right.x + 16, rowY, kTextDim, 12);
        ctx.textRight(clippedText(ctx, value, right.w - 140, 13), right.x + right.w - 16, rowY,
                      color, 13);
        ++line;
    };
    card("Disponíveis", std::to_string(available) + " / " + std::to_string(players.size()),
         available >= needed ? kGood : kWarning);
    card("Suspensos", std::to_string(suspensions.size()), suspensions.empty() ? kText : kBad);
    card("Média de idade",
         players.empty() ? "—"
                         : std::to_string([&players] {
                               int sum = 0;
                               for (const fcm::Player* player : players) sum += player->age;
                               return sum / static_cast<int>(players.size());
                           }()) + " anos",
         kText);
    int ratingSum = 0;
    for (const fcm::Player* player : players) ratingSum += player->rating;
    card("Média OVR",
         players.empty() ? "—"
                         : std::to_string(ratingSum / static_cast<int>(players.size())),
         kText);
    card("Elenco ideal", std::to_string(needed) + " jogadores", kTextDim);
}

} // namespace

void drawTeamScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto& league = ctx.game->league();
    if (league.empty()) return;

    const int leagueIndex = std::clamp(ctx.game->userClub(), 0, static_cast<int>(league.size()) - 1);
    const fcm::Club& club = league[static_cast<std::size_t>(leagueIndex)];
    const auto& squad = ctx.game->squad();

    shellvis::drawBackground(ctx, area);
    const SDL_Rect inner{area.x + 16, area.y + 10, area.w - 32, area.h - 22};

    drawTopBar(ctx, inner, club.name, club.stadium, static_cast<int>(squad.size()),
               ctx.selected("team.view"));

    const SDL_Rect bar{inner.x, inner.y + 62, inner.w, 42};
    drawFilterTabs(ctx, bar, std::clamp(ctx.selected("team.filter"), 0, 2));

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

    const SDL_Rect content{inner.x, bar.y + bar.h + 10, inner.w, inner.y + inner.h - (bar.y + bar.h + 10)};
    if (ctx.selected("team.view") == 1) {
        drawInfoPanel(ctx, *ctx.game, club, leagueIndex, players, suspensions, content);
    } else {
        drawSquadTable(ctx, content, *ctx.game, players, suspensions);
    }
}

} // namespace fcm::ui
