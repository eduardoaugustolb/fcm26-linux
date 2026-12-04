// Tela de resultados pós-jogo.
//
// Layout Based no prefab "Post Match Results" observado em
// analysis/ui/screens/post-match-results.json (referência Unity 524x1136).
// Os dados exibidos são sempre os do último jogo realmente simulado.

#include "screens.hpp"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace fcm::ui {
namespace {

constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecDarkText{26, 26, 26};
constexpr Color kSpecTitleBlue{27, 47, 123};
constexpr Color kSpecHeaderBlue{42, 96, 219};
constexpr Color kSpecGradientBlue{28, 48, 130};
constexpr Color kSpecScoreYellow{255, 229, 71};

constexpr int kPostTopBarHeight = 56;
constexpr int kFooterHeight = 80;
constexpr int kResultsCardHeight = 76;
constexpr int kTableHeaderHeight = 42;
constexpr int kTableRowHeight = 28;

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

int weekdayIndex(int year, int month, int day) {
    static const int offsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int adjustedYear = year;
    if (month < 3) --adjustedYear;
    const int index = (adjustedYear + adjustedYear / 4 - adjustedYear / 100 +
                       adjustedYear / 400 + offsets[month - 1] + day) %
                      7;
    return index < 0 ? index + 7 : index;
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

std::string matchDateLabel(const fcm::Game& game) {
    const auto& calendar = game.calendar();
    const int round = game.nextRound() - 1;
    if (round < 0 || round >= static_cast<int>(calendar.size())) return {};

    const IsoDate date = parseIsoDate(calendar[static_cast<std::size_t>(round)].date);
    if (!date.valid) return calendar[static_cast<std::size_t>(round)].date;

    static const char* weekdays[7] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                      "Thursday", "Friday", "Saturday"};
    static const char* months[12] = {"January", "February", "March",    "April",
                                     "May",     "June",     "July",     "August",
                                     "September", "October", "November", "December"};
    return std::string(weekdays[weekdayIndex(date.year, date.month, date.day)]) + " " +
           std::to_string(date.day) + ordinalSuffix(date.day) + " " +
           months[date.month - 1] + " " + std::to_string(date.year);
}

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, bool hovered) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = hovered;
    ctx.addButton(button);
}

void drawSpriteIfReady(UiContext& ctx, const char* path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
}

void drawResultsCard(UiContext& ctx, const SDL_Rect& rect, const fcm::Game& game) {
    const fcm::MatchReport& report = game.lastResult();

    drawSpriteIfReady(ctx, "sprites/Square_8_.png", rect);
    ctx.textBold("RESULTS", rect.x + (rect.w - ctx.textWidth("RESULTS", 24)) / 2,
                 rect.y + 6, kSpecWhite, 24);

    const std::string dateLabel = matchDateLabel(game);
    if (!dateLabel.empty()) {
        ctx.text(dateLabel, rect.x + (rect.w - ctx.textWidth(dateLabel, 16)) / 2,
                 rect.y + 36, kSpecDarkText, 16);
    }

    const std::string home = clubName(game, report.home);
    const std::string away = clubName(game, report.away);
    if (home.empty() || away.empty()) return;

    ctx.textBold(home, rect.x + 12, rect.y + 56, kSpecDarkText, 17);
    const std::string score = std::to_string(report.homeGoals) + " - " +
                              std::to_string(report.awayGoals);
    const int scoreWidth = ctx.textWidth(score, 20);
    ctx.textBold(score, rect.x + (rect.w - scoreWidth) / 2, rect.y + 55, kSpecDarkText, 20);
    ctx.textRight(away, rect.x + rect.w - 12, rect.y + 56, kSpecDarkText, 17);
}

void drawMatchEvents(UiContext& ctx, const SDL_Rect& rect, const fcm::Game& game) {
    const fcm::MatchReport& report = game.lastResult();
    drawSpriteIfReady(ctx, "sprites/WhiteCard_Transparent90_.png", rect);

    if (report.events.empty()) {
        ctx.text("RESULTS", rect.x + 16, rect.y + 14, kSpecTitleBlue, 17);
        return;
    }

    ctx.textBold("RESULTS", rect.x + 16, rect.y + 12, kSpecTitleBlue, 17);

    const int rowHeight = 28;
    const int visible = std::max(1, (rect.h - 44) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(report.events.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("post-match.events"), 0, maxOffset);
    ctx.setScrollOffset("post-match.events", offset);

    int y = rect.y + 40;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < report.events.size() && y + rowHeight <= rect.y + rect.h - 6; ++index) {
        const fcm::MatchEventLine& event = report.events[index];
        const bool homeEvent = event.side == report.home;
        const Color sideColor = homeEvent ? kSpecHeaderBlue : kSpecGradientBlue;

        ctx.textBold(std::to_string(event.minute) + "'", rect.x + 14, y, sideColor, 15);
        ctx.text(event.text, rect.x + 58, y, kSpecDarkText, 15);
        y += rowHeight;
    }

    ctx.scrollbar(rect, offset, static_cast<int>(report.events.size()), visible);
}

void drawStandings(UiContext& ctx, const SDL_Rect& rect, const fcm::Game& game) {
    const auto& rows = game.standings();
    const auto& league = game.league();
    const int userClub = game.userClub();

    drawSpriteIfReady(ctx, "sprites/gradientheader.png", rect);
    SDL_SetRenderDrawColor(ctx.renderer, kSpecGradientBlue.r, kSpecGradientBlue.g,
                           kSpecGradientBlue.b, 245);
    SDL_RenderFillRect(ctx.renderer, &rect);

    const SDL_Rect titleRect{rect.x, rect.y, rect.w, kTableHeaderHeight};
    drawSpriteIfReady(ctx, "sprites/Square_7_.png", titleRect);
    SDL_SetRenderDrawColor(ctx.renderer, kSpecHeaderBlue.r, kSpecHeaderBlue.g,
                           kSpecHeaderBlue.b, 235);
    SDL_RenderFillRect(ctx.renderer, &titleRect);

    const SDL_Rect badge{titleRect.x + 8, titleRect.y + 5, 32, 32};
    drawSpriteIfReady(ctx, "sprites/Badge9b.png", badge);
    drawSpriteIfReady(ctx, "sprites/LeagueImageF.png",
                      SDL_Rect{badge.x, badge.y, badge.w, badge.h});
    ctx.textBold("The Championship", titleRect.x + 48, titleRect.y + 9, kSpecWhite, 20);

    const int playedX = titleRect.x + titleRect.w - 106;
    const int differenceX = titleRect.x + titleRect.w - 64;
    const int pointsX = titleRect.x + titleRect.w - 20;
    ctx.textBold("Pl", playedX, titleRect.y + 14, kSpecWhite, 12);
    ctx.textBold("+/-", differenceX, titleRect.y + 14, kSpecWhite, 12);
    ctx.textBold("Pts", pointsX, titleRect.y + 14, kSpecWhite, 12);

    const SDL_Rect tableRect{rect.x, titleRect.y + titleRect.h, rect.w,
                             rect.h - titleRect.h};
    drawSpriteIfReady(ctx, "sprites/WhiteCard_Transparent90_.png", tableRect);

    const int visible = std::max(1, (tableRect.h - 8) / kTableRowHeight);
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("post-match.standings"), 0, maxOffset);
    ctx.setScrollOffset("post-match.standings", offset);

    int y = tableRect.y + 6;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < rows.size() && y + kTableRowHeight <= tableRect.y + tableRect.h - 4; ++index) {
        const fcm::TableRow& row = rows[index];
        if (row.team < 0 || row.team >= static_cast<int>(league.size())) continue;
        const fcm::Club& club = league[static_cast<std::size_t>(row.team)];
        const bool mine = row.team == userClub;
        if (mine) {
            ctx.selectionBar(SDL_Rect{tableRect.x + 4, y - 2, tableRect.w - 8,
                                      kTableRowHeight});
        }

        ctx.textBold(std::to_string(index + 1), tableRect.x + 10, y,
                     mine ? kSpecHeaderBlue : kSpecDarkText, 14);
        ctx.kitStrip(tableRect.x + 40, y + 1, 18, 18, club.kitColors);
        ctx.text(club.name, tableRect.x + 66, y, mine ? kSpecHeaderBlue : kSpecDarkText, 14);
        ctx.text(std::to_string(row.played), playedX, y, kSpecDarkText, 14);

        const int difference = row.goalsFor - row.goalsAgainst;
        const std::string differenceText = (difference > 0 ? "+" : "") +
                                           std::to_string(difference);
        ctx.text(differenceText, differenceX, y, kSpecDarkText, 14);
        ctx.textBold(std::to_string(row.points), pointsX, y, kSpecDarkText, 14);
        y += kTableRowHeight;
    }

    ctx.scrollbar(tableRect, offset, static_cast<int>(rows.size()), visible);
}

void drawFooterButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                      const std::string& action, const std::string& argument) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const bool hovered = hoveredRect(mouseX, mouseY, rect);

    drawSpriteIfReady(ctx, "sprites/Square.png", rect);
    if (hovered) {
        SDL_Rect highlight{rect.x, rect.y, rect.w, rect.h};
        ctx.selectionBar(highlight);
    }

    const int textSize = label.size() > 10 ? 16 : 18;
    ctx.textBold(label, rect.x + (rect.w - ctx.textWidth(label, textSize)) / 2,
                 rect.y + (rect.h - textSize) / 2, kSpecDarkText, textSize);
    addButton(ctx, rect, label, action, argument, hovered);
}

} // namespace

void drawPostMatchScreen(UiContext& ctx, const SDL_Rect& area) {
    const fcm::Game& game = *ctx.game;

    SDL_SetRenderDrawColor(ctx.renderer, kSpecBlack.r, kSpecBlack.g, kSpecBlack.b, 255);
    SDL_RenderFillRect(ctx.renderer, &area);

    // Faixa superior preta e marca FCMTV observadas no prefab original.
    const SDL_Rect topBar{area.x, area.y, area.w, kPostTopBarHeight};
    SDL_SetRenderDrawColor(ctx.renderer, kSpecBlack.r, kSpecBlack.g, kSpecBlack.b, 235);
    SDL_RenderFillRect(ctx.renderer, &topBar);
    const SDL_Rect logo{area.x + (area.w - 256) / 2, area.y + 2, 256, 52};
    drawSpriteIfReady(ctx, "sprites/FCMTV.png", logo);

    const int contentTop = area.y + kPostTopBarHeight + 8;
    const int footerTop = area.y + area.h - kFooterHeight;
    const int contentHeight = footerTop - contentTop - 8;
    const int gap = 18;
    const int leftWidth = std::max(360, (area.w - gap * 3) * 48 / 100);
    const int rightWidth = area.w - gap * 3 - leftWidth;
    const int leftX = area.x + gap;
    const int rightX = leftX + leftWidth + gap;

    const int cardWidth = std::min(leftWidth, 360);
    const SDL_Rect resultsCard{leftX + (leftWidth - cardWidth) / 2, contentTop, cardWidth,
                                kResultsCardHeight};
    drawResultsCard(ctx, resultsCard, game);

    const SDL_Rect eventsRect{leftX, resultsCard.y + resultsCard.h + 10, leftWidth,
                              contentHeight - resultsCard.h - 10};
    drawMatchEvents(ctx, eventsRect, game);

    const SDL_Rect standingsRect{rightX, contentTop, rightWidth, contentHeight};
    drawStandings(ctx, standingsRect, game);

    // Score Bar amarelo do original.
    const SDL_Rect scoreBar{area.x, area.y + area.h - kFooterHeight, area.w, 34};
    drawSpriteIfReady(ctx, "sprites/gradsquarebot-top.png", scoreBar);
    SDL_SetRenderDrawColor(ctx.renderer, kSpecScoreYellow.r, kSpecScoreYellow.g,
                           kSpecScoreYellow.b, 235);
    SDL_RenderFillRect(ctx.renderer, &scoreBar);
    ctx.textBold("RESULTS", scoreBar.x + 12, scoreBar.y + 8, kSpecBlack, 18);

    const int buttonGap = 12;
    const int buttonWidth = (area.w - buttonGap * 4) / 3;
    const SDL_Rect homeRect{area.x + buttonGap, footerTop + 4, buttonWidth, 58};
    const SDL_Rect pressRect{homeRect.x + homeRect.w + buttonGap, footerTop + 4, buttonWidth, 58};
    const SDL_Rect continueRect{pressRect.x + pressRect.w + buttonGap, footerTop + 4, buttonWidth,
                                58};

    drawFooterButton(ctx, homeRect, "Home", "tab", "main");
    drawFooterButton(ctx, pressRect, "Press Conference", "press-conference", "");
    drawFooterButton(ctx, continueRect, "Continue", "tab", "main");
}

} // namespace fcm::ui
