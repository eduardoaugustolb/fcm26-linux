// Calendar Advance + Fixtures and Results.
//
// Recriação do layout observado em analysis/ui/screens/calendar.json e
// analysis/ui/screens/fixtures-results.json (original Unity 524x1136).
// Textos usados são os exatos do original (analysis/ui/strings.json):
// "Next Match", "RESULTS", "Fixtures And Results", "Back", "STATISTICS",
// "VIEW LEAGUE", "Home", "Away", "League", "Country", "Month".

#include "screens.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

// Cores observadas nos prefabs originais.
constexpr Color kSpecBlue{65, 92, 151};
constexpr Color kSpecHeaderBlue{7, 122, 253};
constexpr Color kSpecTitleBlue{27, 47, 123};  // 0.10667, 0.18314, 0.48113
constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};

struct IsoDate {
    int year{};
    int month{};
    int day{};
    bool valid{};
};

IsoDate parseIsoDate(const std::string& value) {
    IsoDate date;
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

// Sakamoto: 0 = domingo.
int weekdayIndex(int year, int month, int day) {
    static const int offsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = year;
    if (month < 3) y -= 1;
    int index = (y + y / 4 - y / 100 + y / 400 + offsets[month - 1] + day) % 7;
    if (index < 0) index += 7;
    return index;
}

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

// Formato do card de calendário observado no original: "Wed 1st".
std::string originalDateLabel(const std::string& iso) {
    const IsoDate date = parseIsoDate(iso);
    if (!date.valid) return iso;
    static const char* weekdays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const char* weekday = weekdays[weekdayIndex(date.year, date.month, date.day)];
    return std::string(weekday) + " " + std::to_string(date.day) + ordinalSuffix(date.day);
}

std::string monthLabel(const std::string& iso) {
    const IsoDate date = parseIsoDate(iso);
    if (!date.valid) return iso;
    static const char* months[12] = {"January", "February", "March",     "April",
                                     "May",     "June",     "July",      "August",
                                     "September", "October", "November", "December"};
    return months[date.month - 1];
}

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

const fcm::Fixture* userFixture(const fcm::SeasonRound& round, int userClub) {
    for (const fcm::Fixture& fixture : round.fixtures) {
        if (fixture.home == userClub || fixture.away == userClub) return &fixture;
    }
    return nullptr;
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

void drawDropdown(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                  const char* iconPath, bool withIcon) {
    ctx.sprite("sprites/Dropdown.png", rect.x, rect.y, rect.w, rect.h);
    int textX = rect.x + 8;
    if (withIcon && iconPath && ctx.spriteReady(iconPath)) {
        ctx.sprite(iconPath, rect.x + 4, rect.y + (rect.h - 28) / 2, 28, 28);
        textX = rect.x + 38;
    }
    ctx.textBold(label, textX, rect.y + (rect.h - 18) / 2, kSpecWhite, 15);
    if (ctx.spriteReady("sprites/back-arrow---normal_0.png")) {
        ctx.sprite("sprites/back-arrow---normal_0.png", rect.x + rect.w - 32, rect.y + 10, 28, 28);
    }
}

void drawCalendarCard(UiContext& ctx, const SDL_Rect& card, const fcm::SeasonRound& round,
                      const fcm::Game& game, bool isNext) {
    ctx.sprite("sprites/Square_8_.png", card.x, card.y, card.w, card.h);

    // Faixa superior da data (Square(11) no original), texto preto centralizado.
    const SDL_Rect dateStrip{card.x + 4, card.y + 4, card.w - 8, 32};
    ctx.sprite("sprites/Square_11_.png", dateStrip.x, dateStrip.y, dateStrip.w, dateStrip.h);
    const std::string dateText = originalDateLabel(round.date);
    ctx.textBold(dateText, dateStrip.x + (dateStrip.w - ctx.textWidth(dateText, 17)) / 2,
                 dateStrip.y + 6, kSpecBlack, 17);

    // Título do card no original: nome do clube em Uni Sans Heavy azul escuro.
    // No capture original o adversário dos cards era "Doncaster Rovers"; aqui o
    // nome vem sempre do calendário real (fixture da rodada).
    const fcm::Fixture* fixture = userFixture(round, game.userClub());
    const std::string opponent =
        fixture ? (fixture->home == game.userClub() ? clubName(game, fixture->away)
                                                    : clubName(game, fixture->home))
                : std::string();
    const int titleY = dateStrip.y + dateStrip.h + 4;
    const int nextTagWidth = isNext ? ctx.textWidth("Next Match", 13) + 12 : 0;
    const int titleWidth = ctx.textWidth(opponent.empty() ? round.label : opponent, 17);
    const bool titleFits = titleWidth <= card.w - 24 - nextTagWidth;
    const int titleSize = titleFits ? 17 : 14;
    if (!opponent.empty() && (titleFits || titleWidth <= card.w - 24 - nextTagWidth)) {
        ctx.textBold(opponent, card.x + 12, titleY, kSpecTitleBlue, titleSize);
    } else {
        ctx.textBold(round.label, card.x + 12, titleY, kSpecTitleBlue, titleSize);
    }
    if (isNext) {
        ctx.textBold("Next Match", card.x + card.w - 12 - ctx.textWidth("Next Match", 13),
                     titleY + 2, kSpecHeaderBlue, 13);
    }

    // Emblema da competição (LeagueImageF) e escudo do clube (cores reais do elenco).
    const int rowY = titleY + 22;
    int badgeX = card.x + 12;
    if (ctx.spriteReady("sprites/LeagueImageF.png")) {
        ctx.sprite("sprites/LeagueImageF.png", badgeX, rowY, 20, 20);
        badgeX += 26;
    }
    if (fixture) {
        const int opponentIndex = fixture->home == game.userClub() ? fixture->away : fixture->home;
        const auto& league = game.league();
        if (opponentIndex >= 0 && opponentIndex < static_cast<int>(league.size())) {
            ctx.kitStrip(badgeX, rowY + 3, 30, 14,
                         league[static_cast<std::size_t>(opponentIndex)].kitColors);
            badgeX += 36;
        }
    }

    // Etiqueta da rodada e placar quando a partida já foi disputada.
    ctx.text(round.label, badgeX, rowY + 4, kSpecBlue, 13);
    if (fixture && fixture->played) {
        const std::string score = std::to_string(fixture->homeGoals) + " - " +
                                  std::to_string(fixture->awayGoals);
        ctx.textBold(score, card.x + card.w - 12 - ctx.textWidth(score, 18), rowY, kSpecBlack,
                     18);
    }
}

// ---------------------------------------------------------------------------
// Agenda semanal (dados reais do AgendaSystem).
// ---------------------------------------------------------------------------

constexpr const char* kAgendaCommandPrefix = "settings.option.fcm26.agenda.";

const char* agendaActivityLabel(fcm::AgendaActivity activity) {
    switch (activity) {
    case fcm::AgendaActivity::Training: return "Treino";
    case fcm::AgendaActivity::Rest: return "Descanso";
    case fcm::AgendaActivity::TacticalMeeting: return "Reuniao";
    case fcm::AgendaActivity::TeamTalk: return "Fala";
    case fcm::AgendaActivity::Scouting: return "Olheiros";
    case fcm::AgendaActivity::Medical: return "Medico";
    case fcm::AgendaActivity::Visit: return "Visita";
    case fcm::AgendaActivity::LeagueMatch: return "Jogo";
    case fcm::AgendaActivity::CupMatch: return "Copa";
    case fcm::AgendaActivity::FriendlyMatch: return "Amistoso";
    case fcm::AgendaActivity::Holiday: return "Feriado";
    case fcm::AgendaActivity::Empty: break;
    }
    return "";
}

bool agendaIsMatch(fcm::AgendaActivity activity) {
    return activity == fcm::AgendaActivity::LeagueMatch ||
           activity == fcm::AgendaActivity::CupMatch ||
           activity == fcm::AgendaActivity::FriendlyMatch;
}

fcm::AgendaActivity agendaActivityFromCode(const std::string& code) {
    if (code == "treino") return fcm::AgendaActivity::Training;
    if (code == "descanso") return fcm::AgendaActivity::Rest;
    if (code == "reuniao") return fcm::AgendaActivity::TacticalMeeting;
    if (code == "fala") return fcm::AgendaActivity::TeamTalk;
    if (code == "olheiros") return fcm::AgendaActivity::Scouting;
    if (code == "medico") return fcm::AgendaActivity::Medical;
    if (code == "visita") return fcm::AgendaActivity::Visit;
    if (code == "amistoso") return fcm::AgendaActivity::FriendlyMatch;
    if (code == "feriado") return fcm::AgendaActivity::Holiday;
    return fcm::AgendaActivity::Empty;
}

struct AgendaCommand {
    std::string verb;
    std::string code;
    int day{-1};
    int slot{-1};
};

std::vector<AgendaCommand> takeAgendaCommands(UiContext& ctx) {
    std::vector<AgendaCommand> commands;
    for (auto& entry : ctx.selection) {
        if (entry.second == 0) continue;
        if (entry.first.rfind(kAgendaCommandPrefix, 0) != 0) continue;
        entry.second = 0;
        const std::string tail = entry.first.substr(std::string(kAgendaCommandPrefix).size());
        AgendaCommand command;
        const std::size_t sep = tail.find('.');
        if (sep == std::string::npos) {
            command.verb = tail;
        } else {
            command.verb = tail.substr(0, sep);
            const std::string rest = tail.substr(sep + 1);
            if (command.verb == "pick") {
                const std::size_t sep2 = rest.find('.');
                if (sep2 == std::string::npos) {
                    command.day = std::atoi(rest.c_str());
                } else {
                    command.day = std::atoi(rest.substr(0, sep2).c_str());
                    command.slot = std::atoi(rest.substr(sep2 + 1).c_str());
                }
            } else {
                command.code = rest;
            }
        }
        commands.push_back(command);
    }
    return commands;
}

void applyAgendaCommands(UiContext& ctx) {
    const std::vector<AgendaCommand> commands = takeAgendaCommands(ctx);
    if (commands.empty()) return;
    fcm::AgendaSystem& agenda = const_cast<fcm::AgendaSystem&>(ctx.game->agenda());
    int day = std::clamp(ctx.selected("agenda.day"), 0, fcm::kAgendaDays - 1);
    int slot = std::clamp(ctx.selected("agenda.slot"), 0, fcm::kAgendaSlotsPerDay - 1);
    for (const AgendaCommand& command : commands) {
        if (command.verb == "pick") {
            day = std::clamp(command.day, 0, fcm::kAgendaDays - 1);
            slot = std::clamp(command.slot, 0, fcm::kAgendaSlotsPerDay - 1);
            ctx.setSelected("agenda.day", day);
            ctx.setSelected("agenda.slot", slot);
            ctx.status = "Slot " + std::to_string(slot + 1) + " selecionado.";
        } else if (command.verb == "set" || command.verb == "clear") {
            bool ok = false;
            std::string label = "Limpar";
            if (command.verb == "clear") {
                ok = agenda.clearSlot(day, slot);
            } else {
                const fcm::AgendaActivity activity = agendaActivityFromCode(command.code);
                ok = agenda.schedule(day, slot, activity);
                label = agendaActivityLabel(activity);
            }
            ctx.status = ok ? ("Agenda: " + label + " agendado.")
                             : "Slot bloqueado ou invalido para essa atividade.";
        }
    }
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (value.empty() || ctx.textWidth(value, size) <= maxWidth) return value;
    std::string out = value;
    while (!out.empty() && ctx.textWidth(out + "...", size) > maxWidth) out.pop_back();
    return out.empty() ? value.substr(0, 1) : out + "...";
}

} // namespace

void drawCalendarScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    applyAgendaCommands(ctx);
    const fcm::Game& game = *ctx.game;
    const auto& calendar = game.calendar();
    const int userClub = game.userClub();

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);

    // ------------------------------------------------------------------ coluna
    // "Calendar Advance": cards empilhados no Main Hub original (coluna estreita
    // de 168 px em 524 px de largura); aqui a coluna ocupa a faixa esquerda.
    const int leftX = area.x + 10;
    const int leftW = 396;
    const int nextHeight = 112;
    const int lastResultHeight = 74;

    const SDL_Rect nextRect{leftX, area.y + 8, leftW, nextHeight};
    ctx.sprite("sprites/Square_8_.png", nextRect.x, nextRect.y, nextRect.w, nextRect.h);
    if (ctx.spriteReady("sprites/NewCalender.png")) {
        ctx.sprite("sprites/NewCalender.png", nextRect.x + 10, nextRect.y + 10, 44, 44);
    }
    ctx.textBold("Next Match", nextRect.x + 64, nextRect.y + 10, kSpecTitleBlue, 18);
    ctx.text(game.nextRoundLabel(), nextRect.x + 64, nextRect.y + 34, kSpecBlue, 14);
    const std::string nextDate = game.nextRoundDate();
    if (!nextDate.empty()) {
        ctx.textBold(originalDateLabel(nextDate), nextRect.x + 64, nextRect.y + 54,
                     kSpecBlack, 16);
    }

    // Oponente e mando/visita da próxima rodada (strings exatas "Home"/"Away").
    std::string opponentName;
    std::string venue;
    if (game.nextRound() >= 0 && game.nextRound() < static_cast<int>(calendar.size())) {
        const fcm::SeasonRound& nextRound =
            calendar[static_cast<std::size_t>(game.nextRound())];
        if (const fcm::Fixture* fixture = userFixture(nextRound, userClub)) {
            const bool home = fixture->home == userClub;
            opponentName = clubName(game, home ? fixture->away : fixture->home);
            venue = home ? "Home" : "Away";
        }
    }
    if (!opponentName.empty()) {
        ctx.textBold(opponentName, nextRect.x + 64, nextRect.y + 78, kSpecTitleBlue, 15);
        ctx.text(venue, nextRect.x + nextRect.w - 12 - ctx.textWidth(venue, 13),
                 nextRect.y + 12, kSpecBlue, 13);
    }

    // Aciona a próxima partida do calendário (ação "play" do shell).
    if (!opponentName.empty()) {
        const bool hovered = hoveredRect(mouseX, mouseY, nextRect);
        if (hovered) {
            SDL_Rect highlight{nextRect.x + 2, nextRect.y + 2, nextRect.w - 4, nextRect.h - 4};
            ctx.selectionBar(highlight);
        }
        UiButton button;
        button.rect = nextRect;
        button.label = opponentName;
        button.action = "play";
        button.hovered = hovered;
        ctx.addButton(button);
    }

    // Resultado da rodada anterior (MatchReport real do jogo).
    const SDL_Rect resultRect{leftX, nextRect.y + nextRect.h + 8, leftW, lastResultHeight};
    ctx.sprite("sprites/Square_8_.png", resultRect.x, resultRect.y, resultRect.w, resultRect.h);
    ctx.textBold("RESULTS", resultRect.x + 12, resultRect.y + 8, kSpecTitleBlue, 16);
    const fcm::MatchReport& last = game.lastResult();
    if (last.home >= 0 && last.away >= 0) {
        const std::string home = clubName(game, last.home);
        const std::string away = clubName(game, last.away);
        const std::string score = std::to_string(last.homeGoals) + " x " +
                                  std::to_string(last.awayGoals);
        ctx.textBold(home, resultRect.x + 12, resultRect.y + 32, kSpecTitleBlue, 15);
        const int awayWidth = ctx.textWidth(away, 15);
        ctx.textBold(away, resultRect.x + resultRect.w - 12 - awayWidth, resultRect.y + 32,
                     kSpecTitleBlue, 15);
        const int scoreWidth = ctx.textWidth(score, 18);
        ctx.textBold(score, resultRect.x + (resultRect.w - scoreWidth) / 2, resultRect.y + 32,
                     kSpecBlack, 18);
    } else {
        ctx.text("-", resultRect.x + 12, resultRect.y + 36, kSpecTitleBlue, 16);
    }

    // Lista de rodadas do calendário (cards com data e confronto do usuário).
    const SDL_Rect listRect{leftX, resultRect.y + resultRect.h + 8, leftW,
                            area.y + area.h - (resultRect.y + resultRect.h + 8) - 8};
    ctx.sprite("sprites/WhiteCard_Transparent90_.png", listRect.x, listRect.y, listRect.w,
               listRect.h);

    const int cardHeight = 92;
    const int visibleCards = std::max(1, (listRect.h - 12) / cardHeight);
    const int maxOffset = std::max(0, static_cast<int>(calendar.size()) - visibleCards);
    const int offset = std::clamp(ctx.scrollOffset("calendar"), 0, maxOffset);
    ctx.setScrollOffset("calendar", offset);

    int y = listRect.y + 6;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < calendar.size() && y + cardHeight <= listRect.y + listRect.h; ++index,
         y += cardHeight) {
        const fcm::SeasonRound& round = calendar[index];
        const bool isNext = round.roundIndex == game.nextRound();
        if (isNext) {
            SDL_Rect highlight{listRect.x + 2, y - 2, listRect.w - 4, cardHeight - 2};
            ctx.selectionBar(highlight);
        }
        drawCalendarCard(ctx, {listRect.x + 6, y, listRect.w - 20, cardHeight - 8}, round, game,
                         isNext);
    }
    ctx.scrollbar(listRect, offset, static_cast<int>(calendar.size()), visibleCards);

    // ------------------------------------------------------- fixtures/results
    // "Fixtures and Results - Main": fundo azul, barra de título, sidebar com
    // Competition/Country/Month e lista rolável de partidas.
    const int rightX = leftX + leftW + 14;
    const int rightW = area.x + area.w - rightX - 10;
    const SDL_Rect rightPanel{rightX, area.y + 6, rightW, area.h - 12};
    ctx.sprite("sprites/gradientheader.png", rightPanel.x, rightPanel.y, rightPanel.w,
               rightPanel.h);
    SDL_SetRenderDrawColor(ctx.renderer, kSpecBlue.r, kSpecBlue.g, kSpecBlue.b, 235);
    SDL_RenderFillRect(ctx.renderer, &rightPanel);

    const SDL_Rect titleBar{rightX, area.y + 10, rightW, 52};
    ctx.textBold("Fixtures And Results", titleBar.x + 16, titleBar.y + 12, kSpecWhite, 22);

    // Sidebar: três dropdowns do original (competição, país, mês).
    const int dropdownTop = titleBar.y + titleBar.h + 10;
    const int dropdownHeight = 46;
    const int competitionW = 300;
    const int sideW = 260;
    const SDL_Rect competitionRect{rightX + 10, dropdownTop, competitionW, dropdownHeight};
    const SDL_Rect countryRect{competitionRect.x + competitionRect.w + 10, dropdownTop, sideW,
                               dropdownHeight};
    const SDL_Rect monthRect{countryRect.x + sideW + 10, dropdownTop, sideW, dropdownHeight};
    drawDropdown(ctx, competitionRect, "League", "sprites/LeagueImageF.png", true);
    drawDropdown(ctx, countryRect, "Country", "sprites/England.png", true);
    drawDropdown(ctx, monthRect, monthLabel(nextDate), nullptr, false);

    // ------------------------------------------------------ agenda semanal
    // Dados reais do AgendaSystem: 7 dias x 5 slots, marcos (jogos), janela de
    // transferências e conflitos detectados.
    const fcm::AgendaSystem& agenda = game.agenda();
    const fcm::AgendaWeekPlan& plan = agenda.currentWeekPlan();
    const int selectedDay = std::clamp(ctx.selected("agenda.day"), 0, fcm::kAgendaDays - 1);
    const int selectedSlot = std::clamp(ctx.selected("agenda.slot"), 0,
                                        fcm::kAgendaSlotsPerDay - 1);

    const int agendaTop = dropdownTop + dropdownHeight + 10;
    const int gridHeaderHeight = 32;
    const int cellHeight = 20;
    const int cellGap = 3;
    const int gridHeight = gridHeaderHeight + fcm::kAgendaSlotsPerDay * (cellHeight + cellGap);
    const int actionBarHeight = 28;
    const std::vector<fcm::AgendaConflict> conflicts = agenda.conflicts();
    const int conflictLines = std::min<int>(2, static_cast<int>(conflicts.size()));
    const int agendaHeight = 24 + gridHeight + actionBarHeight + 6 + conflictLines * 16 + 8;
    const int footerTop = area.y + area.h - 64;

    int fixtureListTop = dropdownTop + dropdownHeight + 10;
    if (agendaTop + agendaHeight < footerTop - 12) {
        fixtureListTop = agendaTop + agendaHeight + 8;
        const SDL_Rect band{rightX + 10, agendaTop, rightW - 20, agendaHeight};
        ctx.sprite("sprites/WhiteCard_Transparent90_.png", band.x, band.y, band.w, band.h);
        ctx.textBold("WEEK AGENDA", band.x + 14, band.y + 6, kSpecTitleBlue, 15);
        const std::string weekInfo = "Semana " + std::to_string(plan.week) +
                                     (plan.startDate.empty() ? std::string()
                                                             : "  " + originalDateLabel(plan.startDate));
        ctx.textRight(weekInfo, band.x + band.w - 14, band.y + 8, kSpecBlue, 12);
        ctx.textRight(plan.transferWindowOpen ? "Janela de transferencias ABERTA"
                                               : "Janela de transferencias fechada",
                      band.x + band.w - 14, band.y + 24,
                      plan.transferWindowOpen ? kGood : kTextDim, 12);

        const int gridX = band.x + 14;
        const int gridW = band.w - 28;
        const int colW = (gridW - 6 * 4) / fcm::kAgendaDays;
        const int cellsTop = band.y + 24 + gridHeaderHeight;

        for (int day = 0; day < fcm::kAgendaDays; ++day) {
            const int x = gridX + day * (colW + 4);
            ctx.textBold(originalDateLabel(agenda.dateForDay(day)), x + 2, band.y + 24,
                         kSpecTitleBlue, 12);
            std::string milestone;
            for (int slotIndex = 0; slotIndex < fcm::kAgendaSlotsPerDay; ++slotIndex) {
                const fcm::AgendaSlot& slot = plan.slots[static_cast<std::size_t>(day)]
                                                 [static_cast<std::size_t>(slotIndex)];
                if (slot.fixtureRound >= 0 || agendaIsMatch(slot.activity)) {
                    milestone = slot.title.empty() ? "Jogo" : slot.title;
                    break;
                }
            }
            if (!milestone.empty()) {
                ctx.text(clippedText(ctx, milestone, colW - 2, 11), x + 2, band.y + 40,
                         kSpecHeaderBlue, 11);
            }

            for (int slotIndex = 0; slotIndex < fcm::kAgendaSlotsPerDay; ++slotIndex) {
                const fcm::AgendaSlot& slot = plan.slots[static_cast<std::size_t>(day)]
                                                 [static_cast<std::size_t>(slotIndex)];
                const SDL_Rect cell{x, cellsTop + slotIndex * (cellHeight + cellGap), colW,
                                    cellHeight};
                const bool isSelected = day == selectedDay && slotIndex == selectedSlot;
                const bool match = agendaIsMatch(slot.activity);
                if (match) {
                    ctx.panel(cell, kSpecTitleBlue, kPanelBorder);
                } else if (isSelected) {
                    ctx.panel(cell, kPanelAlt, kPanelBorder);
                    ctx.selectionBar(cell);
                } else {
                    ctx.panel(cell, kPanel, kPanelBorder);
                }
                const char* label = agendaActivityLabel(slot.activity);
                if (label[0] != '\0') {
                    ctx.text(label, cell.x + 5, cell.y + 3, match ? kSpecWhite : kSpecTitleBlue, 12);
                }
                if (!slot.title.empty() && !match) {
                    ctx.textRight(clippedText(ctx, slot.title, colW / 2, 10),
                                  cell.x + cell.w - 4, cell.y + 4, kTextDim, 10);
                }
                const bool hovered = hoveredRect(mouseX, mouseY, cell);
                ctx.addButton(UiButton{cell, "slot", "options.cmd",
                                        "fcm26.agenda.pick." + std::to_string(day) + "." +
                                            std::to_string(slotIndex),
                                        -1, hovered});
            }
        }

        // Ações rápidas: agendam a atividade no slot selecionado.
        struct AgendaAction {
            const char* label;
            const char* code;
        };
        static const AgendaAction actions[] = {
            {"Treino", "treino"},       {"Descanso", "descanso"}, {"Reuniao", "reuniao"},
            {"Fala", "fala"},           {"Olheiros", "olheiros"}, {"Medico", "medico"},
            {"Visita", "visita"},       {"Amistoso", "amistoso"}, {"Feriado", "feriado"},
            {"Limpar", "clear"},
        };
        const int actionGap = 4;
        const int actionW = (gridW - (int(sizeof(actions) / sizeof(actions[0])) - 1) * actionGap) /
                            (int)(sizeof(actions) / sizeof(actions[0]));
        const int actionY = cellsTop + gridHeight - gridHeaderHeight + 4;
        for (std::size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i) {
            const SDL_Rect rect{gridX + static_cast<int>(i) * (actionW + actionGap), actionY,
                                actionW, actionBarHeight - 4};
            const bool hovered = hoveredRect(mouseX, mouseY, rect);
            shellvis::drawButton(ctx, rect, actions[i].label, hovered);
            ctx.addButton(UiButton{rect, actions[i].label, "options.cmd",
                                    std::string("fcm26.agenda.") +
                                        (std::string(actions[i].code) == "clear"
                                             ? std::string("clear")
                                             : "set." + std::string(actions[i].code)),
                                    -1, hovered});
        }

        for (int i = 0; i < conflictLines; ++i) {
            const fcm::AgendaConflict& conflict = conflicts[static_cast<std::size_t>(i)];
            ctx.text(clippedText(ctx, "Conflito: " + conflict.message, gridW, 11), gridX,
                     actionY + actionBarHeight + i * 16, kBad, 11);
        }
    }

    // Lista de partidas com resultado quando disponível.
    const SDL_Rect fixtureList{rightX + 10, fixtureListTop, rightW - 20,
                               area.y + area.h - fixtureListTop - 78};
    ctx.sprite("sprites/WhiteCard_Transparent90_.png", fixtureList.x, fixtureList.y,
               fixtureList.w, fixtureList.h);

    ctx.textBold("Home", fixtureList.x + 14, fixtureList.y + 8, kSpecTitleBlue, 14);
    ctx.textBold("Away", fixtureList.x + fixtureList.w - 14 - ctx.textWidth("Away", 14),
                 fixtureList.y + 8, kSpecTitleBlue, 14);

    const int rowHeight = 26;
    const int visibleRows = std::max(1, (fixtureList.h - 30) / rowHeight);
    const int maxFixtureOffset =
        std::max(0, static_cast<int>(calendar.size()) - visibleRows);
    const int fixtureOffset = std::clamp(ctx.scrollOffset("calendar.results"), 0,
                                         maxFixtureOffset);
    ctx.setScrollOffset("calendar.results", fixtureOffset);

    int rowY = fixtureList.y + 30;
    const int listBottom = fixtureList.y + fixtureList.h;
    for (std::size_t index = static_cast<std::size_t>(fixtureOffset);
         index < calendar.size() && rowY + 18 <= listBottom; ++index) {
        const fcm::SeasonRound& round = calendar[index];
        const std::string header = round.label + "  " + originalDateLabel(round.date);
        ctx.textBold(header, fixtureList.x + 14, rowY, kSpecHeaderBlue, 14);
        rowY += 18;
        for (const fcm::Fixture& fixture : round.fixtures) {
            if (rowY + rowHeight > listBottom) break;
            const bool mine = fixture.home == userClub || fixture.away == userClub;
            if (mine) {
                SDL_Rect highlight{fixtureList.x + 4, rowY - 2, fixtureList.w - 8, rowHeight};
                ctx.selectionBar(highlight);
            }
            const std::string home = clubName(game, fixture.home);
            const std::string away = clubName(game, fixture.away);
            ctx.text(home, fixtureList.x + 20, rowY, mine ? kSpecTitleBlue : kSpecBlack, 14);
            const std::string score = fixture.played ? (std::to_string(fixture.homeGoals) + " - " +
                                                       std::to_string(fixture.awayGoals))
                                                    : std::string("-");
            ctx.textBold(score, fixtureList.x + fixtureList.w / 2 - ctx.textWidth(score, 15) / 2,
                         rowY, fixture.played ? kSpecBlack : kSpecBlue, 15);
            const int awayWidth = ctx.textWidth(away, 14);
            ctx.text(away, fixtureList.x + fixtureList.w - 20 - awayWidth, rowY,
                     mine ? kSpecTitleBlue : kSpecBlack, 14);
            rowY += rowHeight;
        }
        rowY += 6;
    }
    ctx.scrollbar(fixtureList, fixtureOffset, static_cast<int>(calendar.size()), visibleRows);

    // Botões do rodapé observados: "Back", "STATISTICS" e "VIEW LEAGUE".
    const int footerHeight = 60;
    const int footerY = area.y + area.h - footerHeight - 4;
    const int backW = 110;
    const int statW = 150;
    const int leagueW = 170;
    const SDL_Rect backRect{rightX + 10, footerY, backW, footerHeight - 12};
    const SDL_Rect statRect{backRect.x + backRect.w + 12, footerY, statW, footerHeight - 12};
    const SDL_Rect leagueRect{statRect.x + statRect.w + 12, footerY, leagueW, footerHeight - 12};

    const bool backHovered = hoveredRect(mouseX, mouseY, backRect);
    const bool statHovered = hoveredRect(mouseX, mouseY, statRect);
    const bool leagueHovered = hoveredRect(mouseX, mouseY, leagueRect);

    shellvis::drawButton(ctx, backRect, "Back", backHovered);
    UiButton backButton;
    backButton.rect = backRect;
    backButton.label = "Back";
    backButton.action = "tab";
    backButton.argument = "main";
    backButton.hovered = backHovered;
    ctx.addButton(backButton);

    ctx.sprite("sprites/Square_3_.png", statRect.x, statRect.y, statRect.w, statRect.h);
    if (statHovered) {
        SDL_Rect highlight{statRect.x, statRect.y, statRect.w, statRect.h};
        ctx.selectionBar(highlight);
    }
    ctx.textBold("STATISTICS", statRect.x + (statRect.w - ctx.textWidth("STATISTICS", 16)) / 2,
                 statRect.y + (statRect.h - 18) / 2, kSpecWhite, 16);

    ctx.sprite("sprites/Square_3_.png", leagueRect.x, leagueRect.y, leagueRect.w, leagueRect.h);
    if (leagueHovered) {
        SDL_Rect highlight{leagueRect.x, leagueRect.y, leagueRect.w, leagueRect.h};
        ctx.selectionBar(highlight);
    }
    ctx.textBold("VIEW LEAGUE",
                 leagueRect.x + (leagueRect.w - ctx.textWidth("VIEW LEAGUE", 16)) / 2,
                 leagueRect.y + (leagueRect.h - 18) / 2, kSpecWhite, 16);
    UiButton leagueButton;
    leagueButton.rect = leagueRect;
    leagueButton.label = "VIEW LEAGUE";
    leagueButton.action = "tab";
    leagueButton.argument = "league";
    leagueButton.hovered = leagueHovered;
    ctx.addButton(leagueButton);
}

} // namespace fcm::ui
