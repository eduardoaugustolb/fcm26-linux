#include <algorithm>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr int kHeaderHeight = 58;
constexpr int kTabsHeight = 46;
constexpr int kRowHeight = 28;
constexpr int kTableTop = kHeaderHeight + kTabsHeight + 52;
constexpr int kTableBottomPadding = 18;
constexpr int kLeagueInfoHeight = 122;

struct Column {
    int x;
    int width;
    const char* label;
};

void drawSpriteIfReady(UiContext& ctx, const char* path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
}

UiButton makeButton(const SDL_Rect& rect, const std::string& label, const char* action,
                    const std::string& argument) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    return button;
}

void drawInfoRow(UiContext& ctx, int x, int y, int width, const char* label,
                  const std::string& value) {
    ctx.text(label, x, y, kTextDim, 12);
    ctx.textRight(value, x + width, y, kText, 12);
}

// League Header do original: Squad Info, Club Info e as estatísticas da
// temporada (média x total), com valores reais do motor.
void drawLeagueInfoStrip(UiContext& ctx, const SDL_Rect& area, const fcm::Game& game) {
    shellvis::drawPanel(ctx, area);
    const int colWidth = area.w / 3;

    const auto& squad = game.squad();
    int ageTotal = 0;
    for (const fcm::Player& player : squad) ageTotal += player.age;
    const double averageAge = squad.empty() ? 0.0
                                            : static_cast<double>(ageTotal) / squad.size();
    long squadValue = 0;
    for (const fcm::Player& player : squad) squadValue += game.valuation(player.id);
    int fitnessTotal = 0;
    int fitnessCount = 0;
    for (const fcm::TrainablePlayer& player : game.trainingSquad().all()) {
        fitnessTotal += player.fitness;
        ++fitnessCount;
    }
    const int health = fitnessCount == 0 ? 0 : fitnessTotal / fitnessCount;
    const int capacity = game.facilities().stadiumCapacity();
    const long ticket = std::max(1L, game.facilities().averageTicketPrice());
    const int attendance =
        static_cast<int>(game.facilities().gateReceipt() / ticket);

    const int leftX = area.x + 14;
    ctx.textBold("Elenco", leftX, area.y + 8, kAccent, 13);
    drawInfoRow(ctx, leftX, area.y + 28, colWidth - 30, "Tamanho do elenco",
                std::to_string(squad.size()));
    drawInfoRow(ctx, leftX, area.y + 46, colWidth - 30, "Idade média",
                std::to_string(static_cast<int>(averageAge)));
    // O motor não expõe a nacionalidade dos jogadores do elenco.
    drawInfoRow(ctx, leftX, area.y + 64, colWidth - 30, "Estrangeiros", "-");
    drawInfoRow(ctx, leftX, area.y + 82, colWidth - 30, "Valor do elenco", formatMoney(squadValue));

    const int clubX = area.x + colWidth + 14;
    ctx.textBold("Clube", clubX, area.y + 8, kAccent, 13);
    drawInfoRow(ctx, clubX, area.y + 28, colWidth - 30, "Saúde",
                std::to_string(health) + "%");
    drawInfoRow(ctx, clubX, area.y + 46, colWidth - 30, "Saldo em caixa",
                formatMoney(game.finance().balance()));
    drawInfoRow(ctx, clubX, area.y + 64, colWidth - 30, "Capacidade",
                std::to_string(capacity));
    drawInfoRow(ctx, clubX, area.y + 82, colWidth - 30, "Público",
                std::to_string(attendance));

    // Estatísticas da temporada: média por jogo e total acumulado.
    const int statsX = area.x + 2 * colWidth + 14;
    const int statsWidth = colWidth - 30;
    ctx.textBold("Média", statsX, area.y + 8, kAccent, 13);
    ctx.textBold("Temporada", statsX + 66, area.y + 8, kAccent, 13);
    int played = 0;
    int goalsFor = 0;
    int points = 0;
    for (const fcm::TableRow& row : game.standings()) {
        if (row.team != game.userClub()) continue;
        played = row.played;
        goalsFor = row.goalsFor;
        points = row.points;
        break;
    }
    const auto decimalAverage = [](int total, int games) {
        if (games <= 0) return std::string("0.0");
        const int tenths = total * 10 / games;
        return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    };
    const std::string goalsAverage = decimalAverage(goalsFor, played);
    const std::string pointsAverage = decimalAverage(points, played);
    drawInfoRow(ctx, statsX, area.y + 28, statsWidth, "Gols", goalsAverage);
    ctx.textRight(std::to_string(goalsFor), statsX + statsWidth, area.y + 28, kText, 12);
    drawInfoRow(ctx, statsX, area.y + 46, statsWidth, "Pontos", pointsAverage);
    ctx.textRight(std::to_string(points), statsX + statsWidth, area.y + 46, kText, 12);

    // Fase decisiva da copa nacional.
    const fcm::NationalCup& cup = game.nationalCup();
    std::string finalText = "Final";
    if (const fcm::NationalCupFixture* finalFixture = cup.finalFixture()) {
        finalText += ": " + game.clubNameOf(finalFixture->home) + " x " +
                     game.clubNameOf(finalFixture->away);
    } else if (cup.champion() != 0) {
        finalText += ": " + game.clubNameOf(cup.champion());
    }
    ctx.text(ctx.textWidth(finalText, 12) > statsWidth ? finalText.substr(0, statsWidth / 7) : finalText,
             statsX, area.y + 70, kTextDim, 12);
}

// Aba TRANSFER RULES: regras ativas deduzidas do estado real da carreira.
void drawTransferRules(UiContext& ctx, const SDL_Rect& area) {
    const auto& game = *ctx.game;
    const SDL_Rect panel{area.x + 18, area.y + kTableTop, area.w - 36,
                         area.h - kTableTop - kTableBottomPadding};
    shellvis::drawPanel(ctx, panel);
    drawSpriteIfReady(ctx, "sprites/row---frame-256px---Copy.png", panel);

    ctx.textBold("REGRAS DE TRANSFERÊNCIAS", panel.x + 16, panel.y + 10, kAccent, 16);

    const long wageBudget = game.finance().wageBudget();
    const long wageBill = game.finance().wageBill();
    const long balance = game.finance().balance();
    const int squadSize = static_cast<int>(game.squad().size());
    const int listed = static_cast<int>(game.listedPlayers().size());
    const int freeAgents = game.freeAgents();

    int y = panel.y + 42;
    const int lineHeight = 26;
    const std::string lines[] = {
        "Jogadores no elenco: " + std::to_string(squadSize),
        "Orçamento salarial: " + formatMoney(wageBudget),
        "Folha salarial: " + formatMoney(wageBill),
        "Orçamento restante: " + formatMoney(wageBudget - wageBill),
        "Saldo do clube: " + formatMoney(balance),
        "Jogadores listados: " + std::to_string(listed),
        "Agentes livres disponíveis: " + std::to_string(freeAgents),
        "Janela de transferências: " + std::string(game.seasonFinished() ? "fechada" : "aberta"),
        "Limite de inscrição: 25 jogadores",
    };
    for (const std::string& line : lines) {
        ctx.text(line, panel.x + 16, y, kText, 14);
        y += lineHeight;
    }
}

// Aba HISTORY: resultados das rodadas já disputadas, com destaque do seu clube.
void drawHistory(UiContext& ctx, const SDL_Rect& area) {
    const auto& game = *ctx.game;
    const auto& league = game.league();
    const int userClub = game.userClub();

    const SDL_Rect panel{area.x + 18, area.y + kTableTop, area.w - 36,
                         area.h - kTableTop - kTableBottomPadding};
    shellvis::drawPanel(ctx, panel);
    drawSpriteIfReady(ctx, "sprites/row---frame-256px---Copy.png", panel);
    ctx.textBold("HISTÓRICO", panel.x + 16, panel.y + 10, kAccent, 16);

    const auto& calendar = game.calendar();
    const int visible = std::max(1, (panel.h - 44) / 24);
    const int playedRounds = std::max(0, game.nextRound());
    const int maxOffset = std::max(0, playedRounds - visible);
    const int offset = std::clamp(ctx.scrollOffset("league.history"), 0, maxOffset);
    ctx.setScrollOffset("league.history", offset);

    int y = panel.y + 38;
    for (int i = offset; i < static_cast<int>(calendar.size()) && i < playedRounds; ++i) {
        const auto& round = calendar[static_cast<std::size_t>(i)];
        ctx.textBold(round.label, panel.x + 16, y, kTextDim, 14);
        ctx.text(round.date, panel.x + 116, y, kTextDim, 14);
        int x = panel.x + 208;
        for (const auto& fixture : round.fixtures) {
            if (!fixture.played || fixture.homeGoals < 0) continue;
            if (fixture.home != userClub && fixture.away != userClub) continue;
            const std::string home = league[static_cast<std::size_t>(fixture.home)].name;
            const std::string away = league[static_cast<std::size_t>(fixture.away)].name;
            const bool mine = fixture.home == userClub || fixture.away == userClub;
            ctx.text(home + " " + std::to_string(fixture.homeGoals) + " x " +
                         std::to_string(fixture.awayGoals) + " " + away,
                     x, y, mine ? kAccent : kText, 14);
            x += 250;
            if (x > panel.x + panel.w - 120) break;
        }
        y += 24;
    }
    ctx.scrollbar(panel, offset, playedRounds, visible);
}

} // namespace

void drawLeagueScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const auto& rows = ctx.game->standings();
    const auto& league = ctx.game->league();
    const int userClub = ctx.game->userClub();

    drawSpriteIfReady(ctx, "sprites/gradientheader.png",
                      SDL_Rect{area.x, area.y, area.w, kHeaderHeight});

    const SDL_Rect backRect{area.x + 12, area.y + 9, 92, 40};
    shellvis::drawButton(ctx, backRect, "", false);
    ctx.addButton(makeButton(backRect, "Voltar", "tab", "main"));
    drawSpriteIfReady(ctx, "sprites/backarrow-normal.png",
                      SDL_Rect{backRect.x + 30, backRect.y + 8, 24, 24});

    const SDL_Rect leagueBadge{area.x + 126, area.y + 7, 48, 44};
    drawSpriteIfReady(ctx, "sprites/LeagueImageF.png", leagueBadge);

    const SDL_Rect shareRect{area.x + area.w - 58, area.y + 6, 46, 46};
    drawSpriteIfReady(ctx, "sprites/Square_3_.png", shareRect);
    drawSpriteIfReady(ctx, "sprites/Shareic.png",
                      SDL_Rect{shareRect.x + 7, shareRect.y + 7, 32, 32});
    ctx.addButton(makeButton(shareRect, "Share", "share", "league-table"));

    const SDL_Rect countryRect{area.x + 196, area.y + 9, 170, 40};
    const SDL_Rect competitionRect{countryRect.x + countryRect.w + 8, countryRect.y,
                                   250, countryRect.h};
    drawSpriteIfReady(ctx, "sprites/Dropdown.png", countryRect);
    drawSpriteIfReady(ctx, "sprites/Dropdown.png", competitionRect);
    drawSpriteIfReady(ctx, "sprites/England.png",
                      SDL_Rect{countryRect.x + 6, countryRect.y + 6, 28, 28});
    drawSpriteIfReady(ctx, "sprites/Badge9b.png",
                      SDL_Rect{competitionRect.x + 7, competitionRect.y + 7, 27, 27});
    // Pais e tier reais da piramide nacional do clube.
    const fcm::Club& userClubInfo =
        ctx.game->league()[static_cast<std::size_t>(ctx.game->userClub())];
    ctx.text(userClubInfo.name, countryRect.x + 42, countryRect.y + 11, kText, 14);
    ctx.text("Série " + std::to_string(ctx.game->userTier()) + " · Tabela",
              competitionRect.x + 42, competitionRect.y + 11, kText, 14);
    drawSpriteIfReady(ctx, "sprites/DropdownArrow.png",
                      SDL_Rect{countryRect.x + countryRect.w - 30, countryRect.y + 5, 30, 30});
    drawSpriteIfReady(ctx, "sprites/DropdownArrow.png",
                      SDL_Rect{competitionRect.x + competitionRect.w - 30, competitionRect.y + 5,
                               30, 30});

    const int tabY = area.y + kHeaderHeight;
    const int tabWidth = area.w / 3;
    const int view = std::clamp(ctx.selected("league.view"), 0, 2);
    const char* tabLabels[] = {"REGRAS", "HISTÓRICO", "CLASSIFICAÇÃO"};
    const char* tabActions[] = {"league-view", "league-view", "league-view"};
    const char* tabArguments[] = {"0", "1", "2"};
    for (int i = 0; i < 3; ++i) {
        SDL_Rect tab{area.x + i * tabWidth, tabY, tabWidth, kTabsHeight};
        if (i == view) {
            ctx.selectionBar(tab);
            drawSpriteIfReady(ctx, "sprites/header_main_-_frame_256px.png", tab);
        }
        ctx.button(tab, tabLabels[i], false);
        ctx.text(tabLabels[i], tab.x + (tab.w - ctx.textWidth(tabLabels[i], 15)) / 2,
                 tab.y + 13, i == view ? kAccent : kText, 15);
        ctx.addButton(makeButton(tab, tabLabels[i], tabActions[i], tabArguments[i]));
    }
    drawSpriteIfReady(ctx, "sprites/backarrow-normal.png",
                      SDL_Rect{area.x + 2 * tabWidth + 10, tabY + 15, 16, 16});
    drawSpriteIfReady(ctx, "sprites/backarrow-normal.png",
                      SDL_Rect{area.x + 3 * tabWidth - 26, tabY + 15, 16, 16});

    if (view == 0) {
        drawTransferRules(ctx, area);
        return;
    }
    if (view == 1) {
        drawHistory(ctx, area);
        return;
    }

    const SDL_Rect tableArea{area.x + 18, area.y + kTableTop, area.w - 36,
                             area.h - kTableTop - kTableBottomPadding};
    shellvis::drawPanel(ctx, tableArea);
    drawSpriteIfReady(ctx, "sprites/row---frame-256px---Copy.png", tableArea);

    const int left = tableArea.x + 16;
    const int teamX = left + 58;
    const int teamWidth = 420;
    const std::vector<Column> columns{
        {left, 48, "POS"},
        {teamX + teamWidth + 8, 40, "J"},
        {teamX + teamWidth + 56, 40, "V"},
        {teamX + teamWidth + 104, 40, "E"},
        {teamX + teamWidth + 152, 40, "D"},
        {teamX + teamWidth + 200, 48, "GP"},
        {teamX + teamWidth + 256, 48, "GC"},
        {teamX + teamWidth + 312, 48, "SG"},
        {tableArea.x + tableArea.w - 62, 46, "Pts"},
    };
    const int headerY = tableArea.y + 8;
    for (const Column& column : columns) {
        ctx.textBold(column.label, column.x, headerY, kTextDim, 14);
    }
    ctx.textBold("Clube", teamX, headerY, kTextDim, 14);

    const int rowsBottom = tableArea.y + tableArea.h - kLeagueInfoHeight;
    const int visible = std::max(1, (rowsBottom - tableArea.y - 38) / kRowHeight);
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("league"), 0, maxOffset);
    ctx.setScrollOffset("league", offset);

    int y = tableArea.y + 34;
    for (std::size_t i = static_cast<std::size_t>(offset); i < rows.size(); ++i) {
        if (y + kRowHeight > rowsBottom) break;
        const auto& row = rows[i];
        if (row.team < 0 || row.team >= static_cast<int>(league.size())) continue;
        const auto& club = league[static_cast<std::size_t>(row.team)];
        const bool mine = row.team == userClub;
        if (mine) {
            ctx.selectionBar(SDL_Rect{tableArea.x + 5, y - 2, tableArea.w - 10, kRowHeight});
        }

        ctx.textBold(std::to_string(i + 1), left, y, mine ? kAccent : kTextDim, 14);
        ctx.kitStrip(teamX, y, 18, 18, club.kitColors);
        ctx.text(club.name, teamX + 26, y, mine ? kAccent : kText, 14);

        const int values[] = {row.played, row.won, row.drawn, row.lost, row.goalsFor,
                              row.goalsAgainst, row.goalsFor - row.goalsAgainst, row.points};
        for (std::size_t c = 0; c < columns.size() - 1; ++c) {
            Color color = kText;
            if (c == 6) color = values[c] > 0 ? kGood : (values[c] < 0 ? kBad : kText);
            if (c == 7 && mine) color = kAccent;
            const std::string value = (c == 6 && values[c] > 0 ? "+" : "") +
                                      std::to_string(values[c]);
            ctx.text(value, columns[c + 1].x, y, color, 14);
        }
        y += kRowHeight;
    }

    ctx.scrollbar(SDL_Rect{tableArea.x, tableArea.y + 34, tableArea.w, rowsBottom - tableArea.y - 34},
                  offset, static_cast<int>(rows.size()), visible);

    // League Header: Squad Info, Club Info e estatísticas da temporada.
    const SDL_Rect infoArea{tableArea.x + 6, rowsBottom + 4, tableArea.w - 12,
                            kLeagueInfoHeight - 10};
    drawLeagueInfoStrip(ctx, infoArea, *ctx.game);
}

} // namespace fcm::ui
