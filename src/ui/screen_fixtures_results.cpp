#include "ui.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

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
    static const char* months[12] = {"Janeiro", "Fevereiro", "Março",    "Abril",
                                     "Maio",    "Junho",     "Julho",    "Agosto",
                                     "Setembro", "Outubro",  "Novembro", "Dezembro"};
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

enum class RowKind {
    Round,
    LeagueFixture,
    Competition,
    CupFixture,
};

struct ListRow {
    RowKind kind{RowKind::Round};
    std::string label;
    std::string date;
    bool isNext{false};
    std::string home;
    std::string away;
    std::array<std::string, 3> homeKit{};
    std::array<std::string, 3> awayKit{};
    bool hasHomeKit{false};
    bool played{false};
    int homeGoals{0};
    int awayGoals{0};
    int homePens{-1};
    int awayPens{-1};
    bool mine{false};
};

struct CupGame {
    int competition{-1}; // -1 = Copa Nacional, >= 0 = indice da copa continental
    std::string competitionName;
    ListRow row;
};

void drawFixtureList(UiContext& ctx, const ScreenLayout& layout, const fcm::Game& game) {
    const auto& calendar = game.calendar();
    const auto& league = game.league();
    const int userClub = game.userClub();
    uint16_t userClubId = 0;
    if (userClub >= 0 && userClub < static_cast<int>(league.size())) {
        userClubId = league[static_cast<std::size_t>(userClub)].id;
    }

    std::map<uint16_t, std::string> nameById;
    std::map<uint16_t, std::array<std::string, 3>> kitById;
    for (const fcm::Club& club : game.clubs()) {
        nameById[club.id] = club.name;
        kitById[club.id] = club.kitColors;
    }
    for (const fcm::NationalCupClub& club : game.nationalCup().clubs()) {
        nameById[club.clubId] = club.name;
        kitById[club.clubId] = club.kitColors;
    }
    const fcm::ContinentalCupManager& continental = game.continentalCups();
    for (int i = 0; i < continental.competitionCount(); ++i) {
        for (const fcm::ContinentalClub& club : continental.competition(i).teams) {
            nameById[club.clubId] = club.name;
        }
    }

    auto clubNameOf = [&nameById](uint16_t clubId) -> std::string {
        auto it = nameById.find(clubId);
        if (it != nameById.end()) return it->second;
        return "Clube " + std::to_string(clubId);
    };

    // Jogos de copas agrupados pela rodada do calendario.
    std::map<int, std::vector<CupGame>> cupGamesByRound;
    int maxRound = static_cast<int>(calendar.size());

    const fcm::NationalCup& national = game.nationalCup();
    const int nationalRounds = std::max(game.totalRounds(), national.currentRound());
    for (int round = 1; round <= nationalRounds; ++round) {
        for (const fcm::NationalCupFixture& fixture : national.fixturesForRound(round)) {
            CupGame gameRow;
            gameRow.competition = -1;
            gameRow.competitionName = "Copa Nacional";
            gameRow.row.kind = RowKind::CupFixture;
            gameRow.row.home = clubNameOf(fixture.home);
            gameRow.row.away = clubNameOf(fixture.away);
            auto homeKit = kitById.find(fixture.home);
            if (homeKit != kitById.end()) {
                gameRow.row.homeKit = homeKit->second;
                gameRow.row.hasHomeKit = true;
            }
            gameRow.row.played = fixture.played;
            gameRow.row.homeGoals = fixture.homeGoals;
            gameRow.row.awayGoals = fixture.awayGoals;
            gameRow.row.homePens = fixture.homePens;
            gameRow.row.awayPens = fixture.awayPens;
            gameRow.row.mine = fixture.home == userClubId || fixture.away == userClubId;
            cupGamesByRound[round].push_back(gameRow);
            maxRound = std::max(maxRound, round);
        }
    }

    for (int i = 0; i < continental.competitionCount(); ++i) {
        const fcm::ContinentalCupCompetition& cup = continental.competition(i);
        for (const fcm::ContinentalCupFixture& fixture : continental.fixtures(i)) {
            const int round = fixture.week;
            if (round <= 0) continue;
            CupGame gameRow;
            gameRow.competition = i;
            gameRow.competitionName = cup.name;
            gameRow.row.kind = RowKind::CupFixture;
            gameRow.row.home = clubNameOf(fixture.home);
            gameRow.row.away = clubNameOf(fixture.away);
            auto homeKit = kitById.find(fixture.home);
            if (homeKit != kitById.end()) {
                gameRow.row.homeKit = homeKit->second;
                gameRow.row.hasHomeKit = true;
            }
            gameRow.row.played = fixture.played;
            gameRow.row.homeGoals = fixture.homeGoals;
            gameRow.row.awayGoals = fixture.awayGoals;
            gameRow.row.homePens = fixture.homePens;
            gameRow.row.awayPens = fixture.awayPens;
            gameRow.row.mine = fixture.home == userClubId || fixture.away == userClubId;
            cupGamesByRound[round].push_back(gameRow);
            maxRound = std::max(maxRound, round);
        }
    }

    const SDL_Rect listRect = layout.rect(8.4f, 90.0f, 506.0f, 799.0f);
    drawSprite(ctx, "sprites/WhiteCard_Transparent90_.png", layout, 8.4f, 90.0f, 506.0f,
               799.0f);

    std::vector<ListRow> rows;
    rows.reserve(calendar.size() * 7 + cupGamesByRound.size() * 4);

    for (int round = 1; round <= maxRound; ++round) {
        const fcm::SeasonRound* seasonRound = nullptr;
        for (const fcm::SeasonRound& candidate : calendar) {
            if (candidate.round == round) {
                seasonRound = &candidate;
                break;
            }
        }

        ListRow header;
        header.kind = RowKind::Round;
        header.label = seasonRound ? seasonRound->label : ("Rodada " + std::to_string(round));
        header.date = seasonRound ? seasonRound->date : std::string();
        header.isNext = seasonRound && seasonRound->roundIndex == game.nextRound();
        rows.push_back(header);

        if (seasonRound) {
            for (const fcm::Fixture& fixture : seasonRound->fixtures) {
                ListRow row;
                row.kind = RowKind::LeagueFixture;
                if (fixture.home >= 0 && fixture.home < static_cast<int>(league.size())) {
                    const auto& home = league[static_cast<std::size_t>(fixture.home)];
                    row.homeKit = home.kitColors;
                    row.hasHomeKit = true;
                }
                row.home = clubName(game, fixture.home);
                row.away = clubName(game, fixture.away);
                row.played = fixture.played;
                row.homeGoals = fixture.homeGoals;
                row.awayGoals = fixture.awayGoals;
                row.mine = fixture.home == userClub || fixture.away == userClub;
                rows.push_back(row);
            }
        }

        auto cupIt = cupGamesByRound.find(round);
        if (cupIt != cupGamesByRound.end()) {
            std::vector<CupGame>& cupGames = cupIt->second;
            std::size_t index = 0;
            while (index < cupGames.size()) {
                const int competition = cupGames[index].competition;
                const std::string competitionName = cupGames[index].competitionName;
                ListRow competitionRow;
                competitionRow.kind = RowKind::Competition;
                competitionRow.label = competitionName;
                rows.push_back(competitionRow);
                while (index < cupGames.size() && cupGames[index].competition == competition) {
                    rows.push_back(cupGames[index].row);
                    ++index;
                }
            }
        }
    }

    constexpr float kRowHeight = 26.0f;
    constexpr float kRoundHeight = 24.0f;
    constexpr float kCompetitionHeight = 20.0f;
    const int visibleRows = std::max(1, layout.length(listRect.h) / layout.length(kRowHeight));
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visibleRows);
    const int offset = std::clamp(ctx.scrollOffset("fixtures-results"), 0, maxOffset);
    ctx.setScrollOffset("fixtures-results", offset);

    float y = 96.0f;
    const float listBottom = 883.0f;
    for (std::size_t index = static_cast<std::size_t>(offset); index < rows.size(); ++index) {
        const ListRow& row = rows[index];
        if (y > listBottom) break;

        if (row.kind == RowKind::Round) {
            if (row.isNext) {
                SDL_Rect highlight = layout.rect(12.0f, y - 2.0f, 499.0f, 22.0f);
                ctx.selectionBar(highlight);
            }
            ctx.textBold(row.label, layout.x(18.0f), layout.y(y), kOriginalTitleBlue,
                         layout.font(16));
            ctx.text(row.date, layout.x(175.0f), layout.y(y), kOriginalBlack,
                     layout.font(15));
            if (row.isNext) {
                drawCentered(ctx, layout, "Next Match", 455.0f, y, kOriginalBlue, 13, true);
            }
            y += kRoundHeight;
            continue;
        }

        if (row.kind == RowKind::Competition) {
            ctx.textBold(row.label, layout.x(18.0f), layout.y(y), kOriginalBlue, layout.font(13));
            y += kCompetitionHeight;
            continue;
        }

        if (row.mine) {
            SDL_Rect highlight = layout.rect(12.0f, y - 2.0f, 499.0f, 24.0f);
            ctx.selectionBar(highlight);
        }

        if (row.hasHomeKit) {
            ctx.kitStrip(layout.x(18.0f), layout.y(y + 3.0f), layout.length(22.0f),
                         layout.length(13.0f), row.homeKit);
        }

        const int textSize = layout.font(15);
        const int homeWidth = layout.length(row.kind == RowKind::CupFixture ? 160.0f : 185.0f);
        const int awayWidth = layout.length(row.kind == RowKind::CupFixture ? 160.0f : 185.0f);
        ctx.text(elide(ctx, row.home, textSize, homeWidth), layout.x(44.0f), layout.y(y),
                 row.mine ? kOriginalTitleBlue : kOriginalBlack, textSize);

        std::string score = row.played ? std::to_string(row.homeGoals) + " - " +
                                             std::to_string(row.awayGoals)
                                       : std::string("-");
        int scoreSize = 15;
        if (row.played && row.homePens >= 0 && row.awayPens >= 0) {
            score += " (" + std::to_string(row.homePens) + "-" + std::to_string(row.awayPens) + ")";
            scoreSize = 12;
        }
        drawCentered(ctx, layout, score, 262.0f, y,
                     row.played ? kOriginalBlack : kOriginalBlue, scoreSize, true);

        ctx.textRight(elide(ctx, row.away, textSize, awayWidth), layout.x(500.0f), layout.y(y),
                      row.mine ? kOriginalTitleBlue : kOriginalBlack, textSize);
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

    shellvis::drawBackground(ctx, area);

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
    shellvis::drawButton(ctx, backRect, "", backHovered);
    drawSprite(ctx, "sprites/backarrow-normal.png", layout, 12.4f, 1052.1f, 80.0f, 81.9f);
    addButton(ctx, backRect, "Back", "tab", "main", backHovered);
}

} // namespace fcm::ui
