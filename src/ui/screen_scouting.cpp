#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr Color kScoutGreen{61, 150, 29};
constexpr Color kScoutRowBlue{73, 147, 219};
constexpr Color kScoutDark{29, 29, 29};
constexpr Color kScoutBlack{0, 0, 0};
constexpr Color kScoutWhite{255, 255, 255};
constexpr Color kScoutRed{190, 0, 7};

struct ScoutInfo {
    uint16_t id{};
    std::string name;
    std::string scope;
    std::string note;
};

// O original rotula a posicao com os termos I2Languages POSGK/POSDEF/POSMID/
// POSFOR ("Goalkeeper", "Defender", "Midfielder", "Forward"). As posicoes que
// chegam aqui sao as siglas reais do elenco/mercado (GK, CB, LB, CM, AM, RW, ST).
std::string positionLabel(const std::string& position) {
    if (position.empty() || position == "N/A") return position;
    if (position == "GK") return "Goalkeeper";
    if (position == "CB" || position == "LB" || position == "RB") return "Defender";
    if (position == "CM" || position == "DM" || position == "AM") return "Midfielder";
    if (position == "RW" || position == "ST" || position == "CF") return "Forward";
    return position;
}

std::vector<ScoutInfo> readScouts(const std::vector<std::string>& summary) {
    std::vector<ScoutInfo> scouts;
    for (std::size_t index = 1; index < summary.size(); ++index) {
        const std::string& line = summary[index];
        const std::size_t separator = line.find(" - ");
        if (separator == std::string::npos) continue;
        const std::size_t noteStart = line.rfind(" (");
        if (noteStart == std::string::npos || noteStart + 2 >= line.size()) continue;

        ScoutInfo scout;
        scout.id = static_cast<uint16_t>(scouts.size() + 1);
        scout.name = line.substr(0, separator);
        scout.scope = line.substr(separator + 3, noteStart - separator - 3);
        scout.note = line.substr(noteStart + 2, line.size() - noteStart - 3);
        scouts.push_back(std::move(scout));
    }
    return scouts;
}

bool hovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void centeredText(UiContext& ctx, const std::string& text, const SDL_Rect& rect, Color color,
                  int size, bool bold = false) {
    const int x = rect.x + (rect.w - ctx.textWidth(text, size)) / 2;
    const int y = rect.y + (rect.h - size) / 2;
    if (bold) {
        ctx.textBold(text, x, y, color, size);
    } else {
        ctx.text(text, x, y, color, size);
    }
}

void drawSprite(UiContext& ctx, const char* path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, int playerId = -1) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.playerId = playerId;
    button.hovered = hovered(rect);
    ctx.addButton(button);
}

void drawScoutCard(UiContext& ctx, const SDL_Rect& card, const char* role, const ScoutInfo* scout,
                   const fcm::ScoutReport* report, const fcm::MarketPlayer* marketPlayer,
                   uint16_t marketPlayerId) {
    const bool isHovered = hovered(card);
    drawSprite(ctx, "sprites/Square_3_.png", card);

    if (scout) {
        SDL_SetRenderDrawColor(ctx.renderer, kScoutGreen.r, kScoutGreen.g, kScoutGreen.b, 255);
        SDL_RenderFillRect(ctx.renderer, &card);
    }

    const SDL_Rect holder{card.x + 4, card.y + 5, 118, 130};
    drawSprite(ctx, "sprites/playerholder2.png", holder);
    drawSprite(ctx, "sprites/Shadow.png", holder);

    const SDL_Rect details{card.x + 130, card.y, 57, card.h};
    SDL_SetRenderDrawColor(ctx.renderer, kScoutBlack.r, kScoutBlack.g, kScoutBlack.b, 255);
    SDL_RenderFillRect(ctx.renderer, &details);

    const std::string playerName = report ? report->playerName
                                          : (marketPlayer ? marketPlayer->name : std::string{});
    if (!playerName.empty()) {
        centeredText(ctx, playerName, SDL_Rect{card.x + 8, card.y + 18, 114, 20}, kScoutWhite, 13,
                     true);
    }

    if (report) {
        centeredText(ctx, std::to_string(report->age), SDL_Rect{card.x + 8, card.y + 42, 114, 20},
                     kScoutWhite, 14);
        centeredText(ctx, report->position.empty() ? "—" : positionLabel(report->position),
                     SDL_Rect{card.x + 8, card.y + 63, 114, 20}, kScoutWhite, 11);
        centeredText(ctx, std::to_string(report->knowledge) + "%",
                     SDL_Rect{card.x + 8, card.y + 84, 114, 20}, kScoutWhite, 12);
    } else if (marketPlayer) {
        centeredText(ctx, std::to_string(marketPlayer->age), SDL_Rect{card.x + 8, card.y + 42, 114, 20},
                     kScoutWhite, 14);
        centeredText(ctx, marketPlayer->position.empty() ? "—" : positionLabel(marketPlayer->position),
                     SDL_Rect{card.x + 8, card.y + 63, 114, 20}, kScoutWhite, 11);
        centeredText(ctx, std::to_string(ctx.game->scouting().knowledgeOf(
                             static_cast<uint16_t>(marketPlayer->id))) + "%",
                     SDL_Rect{card.x + 8, card.y + 84, 114, 20}, kScoutWhite, 12);
    } else {
        drawSprite(ctx, "sprites/scout_search.png", SDL_Rect{card.x + 36, card.y + 35, 60, 60});
        centeredText(ctx, "Tap to Start New Search", SDL_Rect{card.x + 4, card.y + 94, 122, 40},
                     kScoutWhite, 12, true);
    }

    const SDL_Rect roleRect{card.x + 4, card.y + card.h - 20, 118, 18};
    centeredText(ctx, role, roleRect, kScoutBlack, 10, true);

    if (scout) {
        centeredText(ctx, "IN PROGRESS", SDL_Rect{details.x, card.y + 4, details.w, 24},
                     kScoutWhite, 10, true);
        centeredText(ctx, scout->name, SDL_Rect{details.x, card.y + 42, details.w, 24},
                     kScoutWhite, 10, true);
        centeredText(ctx, scout->scope, SDL_Rect{details.x, card.y + 74, details.w, 42},
                     kScoutWhite, 8);
    } else {
        drawSprite(ctx, "sprites/Staff2_Icon.png", SDL_Rect{card.x + 145, card.y + 40, 52, 52});
        centeredText(ctx, "Hire", SDL_Rect{details.x, card.y + card.h - 36, details.w, 36},
                     kScoutWhite, 16, true);
    }

    ctx.button(card, "", isHovered, scout != nullptr);
    if (scout) {
        addButton(ctx, card, "ASSIGN SCOUT", "scout-assign", std::to_string(scout->id),
                  marketPlayerId);
    }
}

} // namespace

void drawScoutingScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);

    const SDL_Rect title{area.x + (area.w - 240) / 2, area.y, 240, 50};
    drawSprite(ctx, "sprites/Square_8_.png", title);
    centeredText(ctx, "SCOUT HUB", title, kScoutDark, 26, true);
    addButton(ctx, title, "SCOUT HUB", "tab", "scouting");

    const auto& scouting = ctx.game->scouting();
    const std::vector<ScoutInfo> scouts = readScouts(scouting.summary());
    const std::vector<fcm::ScoutReport> reports = scouting.reports();
    const std::vector<fcm::MarketPlayer> marketPlayers = ctx.game->availablePlayers();

    constexpr int cardWidth = 187;
    constexpr int cardHeight = 140;
    const int cardX = area.x + (area.w - cardWidth) / 2;
    const int cardY[] = {area.y + 58, area.y + 208, area.y + 358};
    const char* roles[] = {"Head Scout", "Overseas Scout", "Youth Scout"};

    for (std::size_t index = 0; index < 3; ++index) {
        const ScoutInfo* scout = index < scouts.size() ? &scouts[index] : nullptr;
        const fcm::ScoutReport* report = index < reports.size() ? &reports[index] : nullptr;
        const fcm::MarketPlayer* marketPlayer =
            index < marketPlayers.size() ? &marketPlayers[index] : nullptr;
        const uint16_t marketPlayerId =
            marketPlayer ? static_cast<uint16_t>(marketPlayer->id) : static_cast<uint16_t>(-1);
        drawScoutCard(ctx, SDL_Rect{cardX, cardY[index], cardWidth, cardHeight}, roles[index],
                      scout, report, marketPlayer, marketPlayerId);
    }

    const int footerHeight = 60;
    const SDL_Rect footer{area.x, area.y + area.h - footerHeight, area.w, footerHeight};
    drawSprite(ctx, "sprites/Square.png", footer);
    SDL_SetRenderDrawColor(ctx.renderer, kScoutBlack.r, kScoutBlack.g, kScoutBlack.b, 225);
    SDL_RenderFillRect(ctx.renderer, &footer);

    const SDL_Rect back{footer.x, footer.y, 78, footer.h};
    shellvis::drawButton(ctx, back, "", hovered(back));
    drawSprite(ctx, "sprites/backarrow-normal.png", SDL_Rect{back.x + 18, back.y + 9, 40, 40});
    addButton(ctx, back, "Back", "tab", "market");

    const int actionWidth = (footer.w - back.w) / 2;
    const SDL_Rect search{back.x + back.w, footer.y, actionWidth, footer.h};
    const SDL_Rect shortlist{search.x + actionWidth, footer.y, actionWidth, footer.h};
    shellvis::drawButton(ctx, search, "SEARCH BY NAME", hovered(search));
    shellvis::drawButton(ctx, shortlist, "VIEW SHORTLISTED PLAYERS", hovered(shortlist));
    addButton(ctx, search, "SEARCH BY NAME", "scout-search", "name");
    addButton(ctx, shortlist, "VIEW SHORTLISTED PLAYERS", "scout-shortlist", "scouting");

    if (ctx.game->squad().empty() && marketPlayers.empty()) {
        const SDL_Rect empty{cardX, cardY[0], cardWidth, cardHeight};
        SDL_SetRenderDrawColor(ctx.renderer, kScoutRowBlue.r, kScoutRowBlue.g, kScoutRowBlue.b, 255);
        SDL_RenderFillRect(ctx.renderer, &empty);
        centeredText(ctx, "No scouting data", empty, kScoutWhite, 14, true);
    }
}

} // namespace fcm::ui
