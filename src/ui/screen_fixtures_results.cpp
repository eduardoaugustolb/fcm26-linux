#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace fcm::ui {
namespace {

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

constexpr Color kOriginalBlue{7, 122, 253};
constexpr Color kOriginalWhite{255, 255, 255};
constexpr Color kOriginalBlack{0, 0, 0};
constexpr Color kOriginalTitleBlue{27, 47, 123};

struct ScreenLayout {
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
        return std::max(1, static_cast<int>(std::lround(value * scale)));
    }

    int font(int value) const {
        return std::max(8, static_cast<int>(std::lround(value * scale)));
    }

    SDL_Rect rect(float x, float y, float w, float h) const {
        return SDL_Rect{this->x(x), this->y(y), length(w), length(h)};
    }
};

ScreenLayout makeLayout(const SDL_Rect& area) {
    ScreenLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kReferenceWidth,
                            static_cast<float>(area.h) / kReferenceHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kReferenceWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kReferenceHeight)) / 2;
    return layout;
}

void drawSprite(UiContext& ctx, const char* path, const ScreenLayout& layout, float x, float y,
                float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w),
                                          layout.length(h));
}

void drawCentered(UiContext& ctx, const ScreenLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) {
        ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    } else {
        ctx.text(value, x, layout.y(y), color, layout.font(size));
    }
}

bool hoveredRect(int mouseX, int mouseY, const SDL_Rect& rect) {
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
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

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

std::string monthName(const std::string& isoDate) {
    int year = 0;
    int month = 0;
    int day = 0;
    if (std::sscanf(isoDate.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || month < 1 ||
        month > 12) {
        return isoDate;
    }
    static const char* months[12] = {"January", "February", "March",     "April",
                                     "May",     "June",     "July",      "August",
                                     "September", "October", "November", "December"};
    return months[month - 1];
}

std::string elide(UiContext& ctx, const std::string& value, int size, int maxWidth) {
    if (maxWidth <= 0 || ctx.textWidth(value, size) <= maxWidth) return value;
    std::string shortened = value;
    while (!shortened.empty() && ctx.textWidth(shortened + "...", size) > maxWidth) {
        shortened.pop_back();
    }
    return shortened.empty() ? std::string("...") : shortened + "...";
}

void drawDropdown(UiContext& ctx, const ScreenLayout& layout, float x, float y, float w, float h,
                  const std::string& label, const char* iconPath, bool withIcon,
                  const std::string& action, int mouseX, int mouseY) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    drawSprite(ctx, "sprites/Dropdown.png", layout, x, y, w, h);

    float textX = x + 8.0f;
    if (withIcon && iconPath && ctx.spriteReady(iconPath)) {
        drawSprite(ctx, iconPath, layout, x + 4.0f, y + (h - 28.0f) / 2.0f, 28.0f, 28.0f);
        textX = x + 38.0f;
    }
    ctx.textBold(label, layout.x(textX), layout.y(y + 16.0f), kOriginalWhite,
                 layout.font(16));
    drawSprite(ctx, "sprites/back-arrow---normal_0.png", layout, x + w - 32.0f, y + 10.0f, 28.0f,
               28.0f);

    addButton(ctx, rect, label, action, label, hoveredRect(mouseX, mouseY, rect));
}

struct ListRow {
    const fcm::SeasonRound* round{};
    const fcm::Fixture* fixture{};
};

void drawFixtureList(UiContext& ctx, const ScreenLayout& layout, const fcm::Game& game) {
    const auto& calendar = game.calendar();
    const auto& league = game.league();
    const int userClub = game.userClub();

    const SDL_Rect listRect = layout.rect(8.4f, 90.0f, 506.0f, 799.0f);
    drawSprite(ctx, "sprites/WhiteCard_Transparent90_.png", layout, 8.4f, 90.0f, 506.0f,
               799.0f);

    std::vector<ListRow> rows;
    rows.reserve(calendar.size() * 7);
    for (const fcm::SeasonRound& round : calendar) {
        rows.push_back(ListRow{&round, nullptr});
        for (const fcm::Fixture& fixture : round.fixtures) {
            rows.push_back(ListRow{&round, &fixture});
        }
    }

    constexpr float kRowHeight = 26.0f;
    constexpr float kRoundHeight = 24.0f;
    const int visibleRows = std::max(1, layout.length(listRect.h) / layout.length(kRowHeight));
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visibleRows);
    const int offset = std::clamp(ctx.scrollOffset("fixtures-results"), 0, maxOffset);
    ctx.setScrollOffset("fixtures-results", offset);

    float y = 96.0f;
    const float listBottom = 883.0f;
    for (std::size_t index = static_cast<std::size_t>(offset); index < rows.size(); ++index) {
        const ListRow& row = rows[index];
        if (y > listBottom) break;

        if (!row.fixture) {
            const bool isNext = row.round->roundIndex == game.nextRound();
            if (isNext) {
                SDL_Rect highlight = layout.rect(12.0f, y - 2.0f, 499.0f, 22.0f);
                ctx.selectionBar(highlight);
            }
            ctx.textBold(row.round->label, layout.x(18.0f), layout.y(y), kOriginalTitleBlue,
                         layout.font(16));
            ctx.text(row.round->date, layout.x(175.0f), layout.y(y), kOriginalBlack,
                     layout.font(15));
            if (isNext) {
                drawCentered(ctx, layout, "Next Match", 455.0f, y, kOriginalBlue, 13, true);
            }
            y += kRoundHeight;
            continue;
        }

        const fcm::Fixture& fixture = *row.fixture;
        const bool mine = fixture.home == userClub || fixture.away == userClub;
        if (mine) {
            SDL_Rect highlight = layout.rect(12.0f, y - 2.0f, 499.0f, 24.0f);
            ctx.selectionBar(highlight);
        }

        if (fixture.home >= 0 && fixture.home < static_cast<int>(league.size())) {
            const auto& home = league[static_cast<std::size_t>(fixture.home)];
            ctx.kitStrip(layout.x(18.0f), layout.y(y + 3.0f), layout.length(22.0f),
                         layout.length(13.0f), home.kitColors);
        }

        const std::string home = clubName(game, fixture.home);
        const std::string away = clubName(game, fixture.away);
        const int textSize = layout.font(15);
        const int homeWidth = layout.length(185.0f);
        const int awayWidth = layout.length(185.0f);
        ctx.text(elide(ctx, home, textSize, homeWidth), layout.x(44.0f), layout.y(y),
                 mine ? kOriginalTitleBlue : kOriginalBlack, textSize);

        const std::string score = fixture.played ? std::to_string(fixture.homeGoals) + " - " +
                                                      std::to_string(fixture.awayGoals)
                                                : std::string("-");
        drawCentered(ctx, layout, score, 262.0f, y,
                     fixture.played ? kOriginalBlack : kOriginalBlue, 15, true);

        ctx.textRight(elide(ctx, away, textSize, awayWidth), layout.x(500.0f), layout.y(y),
                      mine ? kOriginalTitleBlue : kOriginalBlack, textSize);
        y += kRowHeight;
    }

    ctx.scrollbar(listRect, offset, static_cast<int>(rows.size()), visibleRows);
}

} // namespace

void drawFixturesResultsScreen(UiContext& ctx, const SDL_Rect& area) {
    const fcm::Game& game = *ctx.game;
    const ScreenLayout layout = makeLayout(area);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);

    drawSprite(ctx, "sprites/gradientheader.png", layout, 0.0f, 0.0f, kReferenceWidth,
               kReferenceHeight);
    SDL_SetRenderDrawColor(ctx.renderer, kOriginalBlue.r, kOriginalBlue.g, kOriginalBlue.b, 245);
    const SDL_Rect background = layout.rect(0.0f, 0.0f, kReferenceWidth, kReferenceHeight);
    SDL_RenderFillRect(ctx.renderer, &background);

    drawCentered(ctx, layout, "Fixtures And Results", 262.0f, 18.0f, kOriginalWhite, 24, true);

    drawSprite(ctx, "sprites/non-interactivebase-frame256px.png", layout, 3.4f, 60.0f, 516.2f,
               112.0f);

    const std::string selectedDate = !game.nextRoundDate().empty()
                                         ? game.nextRoundDate()
                                         : (game.calendar().empty() ? std::string()
                                                                    : game.calendar().front().date);
    drawDropdown(ctx, layout, 8.4f, 64.0f, 506.2f, 50.0f, "League", "sprites/Badge9b.png", true,
                 "fixtures-competition", mouseX, mouseY);
    drawDropdown(ctx, layout, 266.0f, 118.0f, 248.1f, 50.0f, "Country", "sprites/England.png",
                 true, "fixtures-country", mouseX, mouseY);
    drawDropdown(ctx, layout, 5.0f, 118.0f, 253.1f, 50.0f, monthName(selectedDate), nullptr,
                 false, "fixtures-month", mouseX, mouseY);

    drawFixtureList(ctx, layout, game);

    const SDL_Rect statisticsRect = layout.rect(5.9f, 976.0f, 253.0f, 70.0f);
    const SDL_Rect leagueRect = layout.rect(265.9f, 976.0f, 252.2f, 70.0f);
    const bool statisticsHovered = hoveredRect(mouseX, mouseY, statisticsRect);
    const bool leagueHovered = hoveredRect(mouseX, mouseY, leagueRect);

    drawSprite(ctx, "sprites/Square_3_.png", layout, 5.9f, 976.0f, 253.0f, 70.0f);
    if (statisticsHovered) ctx.selectionBar(statisticsRect);
    drawCentered(ctx, layout, "STATISTICS", 132.4f, 997.0f, kOriginalWhite, 20, true);
    addButton(ctx, statisticsRect, "STATISTICS", "fixtures-statistics", "", statisticsHovered);

    drawSprite(ctx, "sprites/Square_3_.png", layout, 265.9f, 976.0f, 252.2f, 70.0f);
    if (leagueHovered) ctx.selectionBar(leagueRect);
    drawCentered(ctx, layout, "VIEW LEAGUE", 392.0f, 997.0f, kOriginalWhite, 20, true);
    addButton(ctx, leagueRect, "VIEW LEAGUE", "tab", "league", leagueHovered);

    const SDL_Rect backRect = layout.rect(12.4f, 1052.1f, 80.0f, 81.9f);
    const bool backHovered = hoveredRect(mouseX, mouseY, backRect);
    drawSprite(ctx, "sprites/Square.png", layout, 12.4f, 1052.1f, 80.0f, 81.9f);
    if (backHovered) ctx.selectionBar(backRect);
    drawCentered(ctx, layout, "Back", 52.4f, 1084.0f, kOriginalBlack, 30, true);
    addButton(ctx, backRect, "Back", "tab", "main", backHovered);
}

} // namespace fcm::ui
