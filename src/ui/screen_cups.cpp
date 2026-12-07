#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr int kHeaderHeight = 58;
constexpr int kTabsHeight = 68;
constexpr int kSummaryHeight = 92;
constexpr int kLineHeight = 22;

enum class CupKind {
    Legacy,
    National,
    Continental,
};

struct CupEntry {
    std::string name;
    CupKind kind{CupKind::Legacy};
    int legacyIndex{-1};
    int continentalId{-1};
    const char* icon{"sprites/FACupF.png"};
    const char* trophy{"sprites/Trophy_CopaDelRay.png"};
};

const char* cupIcon(int index) {
    switch (index) {
    case 0: return "sprites/EuroChampCupF.png";
    case 1: return "sprites/LeagueCupF.png";
    default: return "sprites/FACupF.png";
    }
}

const char* cupTrophy(int index) {
    switch (index) {
    case 0: return "sprites/Trophy_UefaChampions.png";
    case 1: return "sprites/Trophy_Europa.png";
    default: return "sprites/Trophy_CopaDelRay.png";
    }
}

const char* continentalIcon(fcm::ContinentalCupId type) {
    switch (type) {
    case fcm::ContinentalCupId::SuperCup: return "sprites/SuperCup.png";
    case fcm::ContinentalCupId::WinnersCup: return "sprites/LeagueCupF.png";
    case fcm::ContinentalCupId::ConferenceCup: return "sprites/UEFCUPf.png";
    case fcm::ContinentalCupId::ChampionsCup: return "sprites/EuroChampCupF.png";
    }
    return "sprites/FACupF.png";
}

const char* continentalTrophy(fcm::ContinentalCupId type) {
    switch (type) {
    case fcm::ContinentalCupId::SuperCup: return "sprites/Trophy_LeagueTrophy.png";
    case fcm::ContinentalCupId::WinnersCup: return "sprites/Trophy_CopaDelRay.png";
    case fcm::ContinentalCupId::ConferenceCup: return "sprites/Trophy_Europa.png";
    case fcm::ContinentalCupId::ChampionsCup: return "sprites/Trophy_UefaChampions.png";
    }
    return "sprites/Trophy_FACup.png";
}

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

bool startsWith(const std::string& value, const char* prefix) {
    return value.rfind(prefix, 0) == 0;
}

std::string moneyText(long value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string grouped;
    int count = 0;
    for (std::size_t i = digits.size(); i > 0; --i) {
        grouped.push_back(digits[i - 1]);
        if (++count % 3 == 0 && i > 1) grouped.push_back('.');
    }
    std::reverse(grouped.begin(), grouped.end());
    return (value < 0 ? "-" : "") + grouped;
}

std::string nationalClubName(const fcm::NationalCup& cup, uint16_t clubId) {
    for (const fcm::NationalCupClub& club : cup.clubs()) {
        if (club.clubId == clubId) return club.name;
    }
    return "Clube " + std::to_string(clubId);
}

std::string continentalClubName(const fcm::ContinentalCupCompetition& cup, uint16_t clubId) {
    for (const fcm::ContinentalClub& club : cup.teams) {
        if (club.clubId == clubId) return club.name;
    }
    return "Clube " + std::to_string(clubId);
}

std::string tableLine(const std::string& name, int played, int won, int drawn, int lost,
                      int goalsFor, int goalsAgainst, int points) {
    const int goalDifference = goalsFor - goalsAgainst;
    std::string line = "  " + name + " | J " + std::to_string(played) + " V " +
                       std::to_string(won) + " E " + std::to_string(drawn) + " D " +
                       std::to_string(lost) + " SG " + std::to_string(goalDifference) + " P " +
                       std::to_string(points);
    return line;
}

std::string nationalTableLine(const fcm::NationalCupStanding& row) {
    return "  " + row.name + " | J " + std::to_string(row.played) + " V " +
           std::to_string(row.won) + " E " + std::to_string(row.drawn) + " D " +
           std::to_string(row.lost) + " GP " + std::to_string(row.goalsFor) + " GC " +
           std::to_string(row.goalsAgainst);
}

std::string fixtureLine(const std::string& home, const std::string& away, bool played,
                        int homeGoals, int awayGoals, int homePens, int awayPens,
                        const std::string& suffix) {
    std::string line = home + " x " + away;
    if (!suffix.empty()) line += suffix;
    if (played) {
        line += ": " + std::to_string(homeGoals) + " x " + std::to_string(awayGoals);
        if (homePens >= 0 && awayPens >= 0) {
            line += " (pen. " + std::to_string(homePens) + " x " + std::to_string(awayPens) + ")";
        }
    }
    return line;
}

std::vector<std::string> nationalLines(const fcm::Game& game) {
    const fcm::NationalCup& cup = game.nationalCup();
    std::vector<std::string> lines;
    lines.push_back("-- Copa Nacional --");

    for (const std::string& line : cup.summary()) {
        if (startsWith(line, "Fase atual:") || startsWith(line, "Rodada atual:")) {
            lines.push_back(line);
        }
    }

    if (cup.finished()) {
        lines.push_back("Status: encerrada");
    } else {
        lines.push_back("Status: em andamento");
    }
    if (cup.userEliminated()) {
        lines.push_back("Seu clube: eliminado");
    } else if (cup.userInCup()) {
        lines.push_back("Seu clube: ativo");
    } else {
        lines.push_back("Seu clube: não participa");
    }

    if (cup.finished()) {
        lines.push_back("Campeao: " + nationalClubName(cup, cup.champion()));
    } else {
        lines.push_back("Campeao: a definir");
    }
    lines.push_back("Premio: " + moneyText(cup.prizeMoney()));

    lines.push_back("-- Classificação --");
    const std::vector<fcm::NationalCupStanding> standings = cup.standings();
    if (standings.empty()) {
        lines.push_back("  (sem classificação)");
    } else {
        for (const fcm::NationalCupStanding& row : standings) {
            lines.push_back(nationalTableLine(row));
        }
    }

    lines.push_back("-- Chaveamento (rodada " + std::to_string(cup.currentRound()) + ") --");
    const std::vector<fcm::NationalCupFixture> roundFixtures =
        cup.fixturesForRound(cup.currentRound());
    if (roundFixtures.empty()) {
        lines.push_back("  (sem jogos nesta rodada)");
    } else {
        for (const fcm::NationalCupFixture& fixture : roundFixtures) {
            lines.push_back(fixtureLine(nationalClubName(cup, fixture.home),
                                        nationalClubName(cup, fixture.away), fixture.played,
                                        fixture.homeGoals, fixture.awayGoals, fixture.homePens,
                                        fixture.awayPens,
                                        fixture.leg > 1 ? " (volta)" : ""));
        }
    }

    lines.push_back("-- Resultados --");
    const std::vector<fcm::NationalCupFixture> results = cup.results();
    if (results.empty()) {
        lines.push_back("  (nenhum jogo disputado)");
    } else {
        for (const fcm::NationalCupFixture& fixture : results) {
            lines.push_back(fixtureLine(nationalClubName(cup, fixture.home),
                                        nationalClubName(cup, fixture.away), true,
                                        fixture.homeGoals, fixture.awayGoals, fixture.homePens,
                                        fixture.awayPens,
                                        fixture.leg > 1 ? " (volta)" : ""));
        }
    }
    return lines;
}

std::vector<std::string> continentalLines(const fcm::Game& game, int competitionId) {
    const fcm::ContinentalCupManager& manager = game.continentalCups();
    const fcm::ContinentalCupCompetition& cup = manager.competition(competitionId);
    std::vector<std::string> lines;
    lines.push_back("-- " + cup.name + " --");
    lines.push_back("Status: " + manager.statusText(competitionId));
    lines.push_back(std::string("Formato: ") +
                    (cup.format == fcm::ContinentalCupFormat::TwoLegs ? "ida e volta"
                                                                     : "jogo unico") +
                    " | Premio: " + moneyText(cup.prizeMoney));

    bool userParticipates = false;
    for (const fcm::ContinentalClub& club : cup.teams) {
        if (club.userClub) userParticipates = true;
    }
    if (manager.isFinished(competitionId)) {
        lines.push_back("Seu clube: disputa encerrada");
    } else {
        lines.push_back(userParticipates ? "Seu clube: ativo" : "Seu clube: não participa");
    }

    if (manager.isFinished(competitionId)) {
        lines.push_back("Campeao: " + continentalClubName(cup, manager.champion(competitionId)));
    } else {
        lines.push_back("Campeao: a definir");
    }

    const std::vector<fcm::ContinentalCupGroup> groups = manager.standings(competitionId);
    if (!groups.empty()) {
        lines.push_back("-- Grupos --");
        for (const fcm::ContinentalCupGroup& group : groups) {
            lines.push_back("  " + (group.name.empty() ? "Grupo " + std::to_string(group.index + 1)
                                                        : group.name));
            for (const fcm::ContinentalCupRow& row : group.rows) {
                lines.push_back(tableLine(row.name, row.played, row.won, row.drawn, row.lost,
                                          row.goalsFor, row.goalsAgainst, row.points));
            }
        }
    } else {
        lines.push_back("-- Classificação --");
        const std::vector<fcm::ContinentalCupRow> table = manager.table(competitionId);
        if (table.empty()) {
            lines.push_back("  (sem classificação)");
        } else {
            for (const fcm::ContinentalCupRow& row : table) {
                lines.push_back(tableLine(row.name, row.played, row.won, row.drawn, row.lost,
                                          row.goalsFor, row.goalsAgainst, row.points));
            }
        }
    }

    const int nextWeek = manager.nextWeek(competitionId);
    if (nextWeek > 0) {
        lines.push_back("-- Proxima rodada (semana " + std::to_string(nextWeek) + ") --");
        const std::vector<fcm::ContinentalCupFixture> fixtures = manager.round(competitionId, nextWeek);
        if (fixtures.empty()) {
            lines.push_back("  (sem jogos nesta semana)");
        } else {
            for (const fcm::ContinentalCupFixture& fixture : fixtures) {
                lines.push_back(fixtureLine(continentalClubName(cup, fixture.home),
                                            continentalClubName(cup, fixture.away), fixture.played,
                                            fixture.homeGoals, fixture.awayGoals, fixture.homePens,
                                            fixture.awayPens,
                                            fixture.leg > 1 ? " (volta)" : ""));
            }
        }
    }
    return lines;
}

const char* friendlyVenueName(fcm::FriendlyVenue venue) {
    switch (venue) {
    case fcm::FriendlyVenue::Home: return "em casa";
    case fcm::FriendlyVenue::Away: return "fora";
    case fcm::FriendlyVenue::Neutral: return "neutro";
    }
    return "neutro";
}

std::vector<std::string> friendlyLines(const fcm::Game& game) {
    std::vector<std::string> lines;
    lines.push_back("-- Amistosos --");
    const std::vector<fcm::FriendlyFixture>& fixtures = game.friendlies().fixtures();
    if (fixtures.empty()) {
        lines.push_back("  (sem amistosos agendados)");
        return lines;
    }
    for (const fcm::FriendlyFixture& fixture : fixtures) {
        std::string line = fixture.date + " | " + fixture.homeClubName + " x " +
                           fixture.awayClubName + " | " + friendlyVenueName(fixture.venue);
        if (fixture.played && !fixture.result.summary.empty()) {
            line += " | " + fixture.result.summary;
        }
        lines.push_back(line);
    }
    return lines;
}

void drawTab(UiContext& ctx, const SDL_Rect& rect, const std::string& name, const char* icon,
             bool active, int globalIndex) {
    if (active) ctx.selectionBar(rect);
    drawSpriteIfReady(ctx, icon, SDL_Rect{rect.x + 16, rect.y + 8, 52, 52});
    ctx.textBold(name, rect.x + 78, rect.y + 19, active ? kAccent : kText, 14);
    ctx.addButton(makeButton(rect, name, "cup-select", std::to_string(globalIndex)));
}

} // namespace

void drawCupsScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const fcm::Game& game = *ctx.game;
    const auto& legacyCups = game.cups();

    std::vector<CupEntry> entries;
    entries.reserve(legacyCups.size() + 5);
    for (std::size_t i = 0; i < legacyCups.size(); ++i) {
        CupEntry entry;
        entry.name = legacyCups[i].name;
        entry.kind = CupKind::Legacy;
        entry.legacyIndex = static_cast<int>(i);
        entry.icon = cupIcon(static_cast<int>(i));
        entry.trophy = cupTrophy(static_cast<int>(i));
        entries.push_back(entry);
    }

    CupEntry national;
    national.kind = CupKind::National;
    national.name = "Copa Nacional";
    for (const std::string& line : game.nationalCup().summary()) {
        const std::size_t colon = line.find(':');
        if (colon != std::string::npos && colon > 0) {
            national.name = line.substr(0, colon);
            break;
        }
    }
    national.icon = "sprites/FACupF.png";
    national.trophy = "sprites/Trophy_FACup.png";
    entries.push_back(national);

    const fcm::ContinentalCupManager& manager = game.continentalCups();
    for (int i = 0; i < manager.competitionCount(); ++i) {
        const fcm::ContinentalCupCompetition& cup = manager.competition(i);
        CupEntry entry;
        entry.kind = CupKind::Continental;
        entry.continentalId = i;
        entry.name = cup.name.empty() ? continentalCupName(cup.type) : cup.name;
        entry.icon = continentalIcon(cup.type);
        entry.trophy = continentalTrophy(cup.type);
        entries.push_back(entry);
    }

    if (entries.empty()) {
        ctx.text("Copas", area.x + 18, area.y + 18, kAccent, 18);
        return;
    }

    const int selected = std::clamp(ctx.selected("cups"), 0, static_cast<int>(entries.size()) - 1);
    const CupEntry& entry = entries[static_cast<std::size_t>(selected)];

    drawSpriteIfReady(ctx, "sprites/gradientheader.png",
                      SDL_Rect{area.x, area.y, area.w, kHeaderHeight});

    const SDL_Rect backRect{area.x + 12, area.y + 9, 92, 40};
    shellvis::drawButton(ctx, backRect, "", false);
    ctx.addButton(makeButton(backRect, "Back", "tab", "main"));
    drawSpriteIfReady(ctx, "sprites/backarrow-normal.png",
                      SDL_Rect{backRect.x + 30, backRect.y + 8, 24, 24});

    const SDL_Rect shareRect{area.x + area.w - 58, area.y + 6, 46, 46};
    drawSpriteIfReady(ctx, "sprites/Square_3_.png", shareRect);
    drawSpriteIfReady(ctx, "sprites/Shareic.png",
                      SDL_Rect{shareRect.x + 7, shareRect.y + 7, 32, 32});
    ctx.addButton(makeButton(shareRect, "Share", "share", "cups"));

    const int tabsY = area.y + kHeaderHeight;
    const int legacyCount = static_cast<int>(legacyCups.size());
    const int newCount = static_cast<int>(entries.size()) - legacyCount;
    const int rows = legacyCount > 0 && newCount > 0 ? 2 : 1;

    if (legacyCount > 0) {
        const int legacyWidth = area.w / legacyCount;
        for (int i = 0; i < legacyCount; ++i) {
            SDL_Rect tab{area.x + i * legacyWidth, tabsY, legacyWidth, kTabsHeight};
            const CupEntry& legacy = entries[static_cast<std::size_t>(i)];
            drawTab(ctx, tab, legacy.name, legacy.icon, i == selected, i);
        }
    }

    if (newCount > 0) {
        const int rowIndex = legacyCount > 0 ? 1 : 0;
        const int rowY = tabsY + rowIndex * kTabsHeight;
        const int newWidth = area.w / newCount;
        for (int i = 0; i < newCount; ++i) {
            const int globalIndex = legacyCount + i;
            SDL_Rect tab{area.x + i * newWidth, rowY, newWidth, kTabsHeight};
            const CupEntry& added = entries[static_cast<std::size_t>(globalIndex)];
            drawTab(ctx, tab, added.name, added.icon, globalIndex == selected, globalIndex);
        }
    }

    const int tabsBottom = tabsY + rows * kTabsHeight;
    const SDL_Rect summary{area.x + 18, tabsBottom + 8, area.w - 36, kSummaryHeight};
    shellvis::drawPanel(ctx, summary);
    drawSpriteIfReady(ctx, "sprites/header_main_-_frame_256px.png", summary);
    drawSpriteIfReady(ctx, entry.trophy, SDL_Rect{summary.x + 10, summary.y + 4, 78, 78});
    ctx.textBold(entry.name, summary.x + 100, summary.y + 13, kText, 18);

    std::vector<std::string> lines;
    if (entry.kind == CupKind::Legacy) {
        lines = game.cupStandings(entry.legacyIndex);
    } else if (entry.kind == CupKind::National) {
        lines = nationalLines(game);
    } else {
        lines = continentalLines(game, entry.continentalId);
    }
    if (!lines.empty()) ctx.text(lines.front(), summary.x + 100, summary.y + 41, kTextDim, 14);

    const SDL_Rect playRect{summary.x + summary.w - 112, summary.y + 22, 94, 44};
    if (entry.kind == CupKind::Legacy) {
        shellvis::drawButton(ctx, playRect, "Jogar", false);
        ctx.addButton(makeButton(playRect, "Jogar", "cup", std::to_string(entry.legacyIndex)));
    } else if (entry.kind == CupKind::National) {
        ctx.textBold("Rodada " + std::to_string(game.nationalCup().currentRound()),
                     playRect.x, playRect.y + 12, kTextDim, 14);
    } else {
        ctx.textBold(manager.statusText(entry.continentalId), playRect.x, playRect.y + 12,
                     kTextDim, 14);
    }

    const std::vector<std::string> friendly = friendlyLines(game);
    lines.insert(lines.end(), friendly.begin(), friendly.end());

    const SDL_Rect content{area.x + 18, summary.y + summary.h + 10, area.w - 36,
                           area.y + area.h - (summary.y + summary.h + 10) - 16};
    shellvis::drawPanel(ctx, content);

    const int visible = std::max(1, (content.h - 18) / kLineHeight);
    const int maxOffset = std::max(0, static_cast<int>(lines.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("cups"), 0, maxOffset);
    ctx.setScrollOffset("cups", offset);

    int y = content.y + 8 - offset * kLineHeight;
    for (std::size_t i = static_cast<std::size_t>(offset); i < lines.size(); ++i) {
        if (y >= content.y + content.h - 4) break;
        if (y + kLineHeight >= content.y) {
            const std::string& line = lines[i];
            Color color = kText;
            int x = content.x + 18;
            int size = 14;
            bool bold = false;

            if (startsWith(line, "-- ")) {
                color = kAccent;
                bold = true;
            } else if (startsWith(line, "Seu clube")) {
                color = kAccent;
                bold = true;
            } else if (startsWith(line, "Grupo ") || startsWith(line, "Mata-mate:") ||
                       startsWith(line, "Classificados") || startsWith(line, "Fase") ||
                       startsWith(line, "Rodada ") || startsWith(line, "Formato:") ||
                       startsWith(line, "Status:")) {
                color = kAccent;
                bold = true;
            } else if (startsWith(line, "Campeão:") || startsWith(line, "Campeao:")) {
                color = kGood;
                bold = true;
            } else if (line.rfind("  ", 0) == 0) {
                color = kTextDim;
                x += 18;
            } else if (i == 0) {
                color = kTextDim;
            }

            if (bold) ctx.textBold(line, x, y, color, size);
            else ctx.text(line, x, y, color, size);
        }
        y += kLineHeight;
    }

    ctx.scrollbar(content, offset, static_cast<int>(lines.size()), visible);
}

} // namespace fcm::ui
