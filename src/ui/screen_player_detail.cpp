// Tela de detalhes do jogador, baseada no prefab "Team - Player Info New".

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>

namespace fcm::ui {
namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr Color kInfoBlue{7, 122, 253};
constexpr Color kInfoAmber{245, 183, 47};
constexpr Color kInfoNavy{11, 17, 65};
constexpr Color kInfoGrey{133, 133, 133};

constexpr const char* kWhiteCard20 = "sprites/WhiteCard_Transparent20_.png";
constexpr const char* kWhiteCard70 = "sprites/WhiteCard_Transparent70_.png";
constexpr const char* kWhiteCard90 = "sprites/WhiteCard_Transparent90_.png";
constexpr const char* kSquare3 = "sprites/Square_3_.png";
constexpr const char* kSquare7 = "sprites/Square_7_.png";
constexpr const char* kSquare8 = "sprites/Square_8_.png";
constexpr const char* kHeaderFrame = "sprites/header_main_gradient_-_frame_256px.png";
constexpr const char* kGradientHeader = "sprites/gradientheader.png";
constexpr const char* kBackArrow = "sprites/backarrow-normal.png";

struct DetailLayout {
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

DetailLayout makeLayout(const SDL_Rect& area) {
    DetailLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const DetailLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const DetailLayout& layout, const char* path,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const DetailLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void drawRight(UiContext& ctx, const DetailLayout& layout, const std::string& value,
               float rightX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(rightX) - width;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

std::string positionAbbreviation(fcm::PlayerPosition position) {
    switch (position) {
        case fcm::PlayerPosition::Goalkeeper: return "GK";
        case fcm::PlayerPosition::CenterBack: return "CB";
        case fcm::PlayerPosition::LeftBack: return "LB";
        case fcm::PlayerPosition::RightBack: return "RB";
        case fcm::PlayerPosition::CentralMid: return "CM";
        case fcm::PlayerPosition::DefensiveMid: return "DM";
        case fcm::PlayerPosition::OpenMid: return "CM";
        case fcm::PlayerPosition::RightWinger: return "RW";
        case fcm::PlayerPosition::OffensiveMid: return "OM";
        case fcm::PlayerPosition::AttackingMid: return "AM";
        case fcm::PlayerPosition::CenterForward: return "CF";
        case fcm::PlayerPosition::Striker: return "ST";
    }
    return "CM";
}

const fcm::Player* selectedPlayer(const UiContext& ctx) {
    const auto& squad = ctx.game->squad();
    if (squad.empty()) return nullptr;

    const auto detailSelection = ctx.selection.find("player.detail.id");
    if (detailSelection != ctx.selection.end()) {
        const auto found = std::find_if(squad.begin(), squad.end(), [&](const fcm::Player& player) {
            return static_cast<int>(player.id) == detailSelection->second;
        });
        if (found != squad.end()) return &*found;
    }

    const int index = std::clamp(ctx.selected("squad"), 0, static_cast<int>(squad.size()) - 1);
    return &squad[static_cast<std::size_t>(index)];
}

std::string clubNameFor(const UiContext& ctx, uint16_t clubId) {
    const auto& clubs = ctx.game->clubs();
    const auto found = std::find_if(clubs.begin(), clubs.end(), [&](const fcm::Club& club) {
        return club.id == clubId;
    });
    return found == clubs.end() ? std::string{} : found->name;
}

void addButton(UiContext& ctx, const DetailLayout& layout, float x, float y, float w, float h,
               const std::string& label, const std::string& action, const std::string& argument,
               int playerId = -1) {
    UiButton button;
    button.rect = layout.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.playerId = playerId;
    ctx.addButton(button);
}

void drawInfoRow(UiContext& ctx, const DetailLayout& layout, float x, float y, float rightX,
                 const std::string& label, const std::string& value, Color valueColor = kText) {
    ctx.text(label, layout.x(x), layout.y(y), kTextDim, layout.font(14));
    drawRight(ctx, layout, value, rightX, y, valueColor, 14, true);
}

} // namespace

void drawPlayerDetailScreen(UiContext& ctx, const SDL_Rect& area) {
    const DetailLayout layout = makeLayout(area);
    fillRect(ctx, layout, 0, 0, kLogicalWidth, kLogicalHeight, kBackground);

    const fcm::Player* player = selectedPlayer(ctx);
    if (!player) {
        drawCentered(ctx, layout, "No player selected", kLogicalWidth / 2, 520,
                     kTextDim, 18);
        return;
    }

    ctx.setSelected("player.detail.id", static_cast<int>(player->id));

    const std::string clubName = clubNameFor(ctx, player->clubId);
    const auto* role = ctx.game->playerRoles().roleFor(player->id);
    const std::string roleName = role ? role->role : std::string{};
    const bool isCaptain = ctx.game->playerRoles().captain() == player->id;
    const bool isPenaltyTaker = ctx.game->playerRoles().penaltyTaker() == player->id;
    const bool suspended = ctx.game->discipline().isSuspended(player->id);
    const int suspensionMatches = ctx.game->discipline().suspensionMatchesRemaining(player->id);
    const bool listed = ctx.game->market().isListed(player->id);
    const std::string position = fcm::playerPositionName(player->finePosition);

    // Name Bar: rating, nome, posicao e idade no cabecalho do prefab.
    const SDL_Rect nameBar = layout.rect(14, 14, 496, 142);
    ctx.panel(nameBar, kBar, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard90, 14, 14, 496, 142);
    drawSprite(ctx, layout, kSquare8, 356, 34, 66, 46);
    drawCentered(ctx, layout, positionAbbreviation(player->finePosition), 389, 44, kInfoNavy, 18,
                 true);
    ctx.textBold(player->name, layout.x(30), layout.y(30), kText, layout.font(30));
    ctx.text(position, layout.x(30), layout.y(72), kTextDim, layout.font(14));
    drawSprite(ctx, layout, "sprites/squad_icon.png", 30, 103, 20, 20);
    ctx.text(std::to_string(player->age), layout.x(57), layout.y(102), kText, layout.font(15));
    ctx.text("#" + std::to_string(player->shirtNumber), layout.x(101), layout.y(102),
             kTextDim, layout.font(14));
    if (!roleName.empty()) {
        ctx.text(roleName, layout.x(161), layout.y(102), kInfoAmber, layout.font(13));
    }
    drawSprite(ctx, layout, "sprites/Button_blank.png", 438, 30, 82, 82);
    drawCentered(ctx, layout, std::to_string(player->rating), 479, 48, kText, 30, true);
    if (isCaptain) drawSprite(ctx, layout, "sprites/captain.png", 478, 112, 22, 21);
    if (isPenaltyTaker) drawSprite(ctx, layout, "sprites/attcrosses.png", 505, 111, 22, 22);

    // Player Info Header: camisa e situacao disciplinar.
    const SDL_Rect header = layout.rect(14, 168, 240, 184);
    ctx.panel(header, kPanel, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 168, 240, 184);
    drawSprite(ctx, layout, "sprites/_pitch_lines.png", 24, 184, 220, 154);
    drawSprite(ctx, layout, "sprites/centrecircle_0.png", 86, 207, 96, 96);
    drawCentered(ctx, layout, "#" + std::to_string(player->shirtNumber), 134, 234,
                 kText, 30, true);
    if (suspended) {
        drawSprite(ctx, layout, "sprites/yellowred.png", 30, 290, 18, 20);
        ctx.text("Suspended", layout.x(54), layout.y(288), kBad, layout.font(14));
        const std::string games = suspensionMatches == 1 ? "1 game"
                                                          : std::to_string(suspensionMatches) + " games";
        drawRight(ctx, layout, games, 238, 288, kText, 14);
    }

    // Player Info Contract: clube, status real e contrato.
    const SDL_Rect contract = layout.rect(266, 168, 244, 184);
    ctx.panel(contract, kPanel, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 266, 168, 244, 184);
    drawSprite(ctx, layout, "sprites/financesinteractivebaseframe256px.png", 266, 168, 244, 25);
    if (!clubName.empty()) {
        drawCentered(ctx, layout, clubName, 388, 172, kInfoNavy, 14, true);
    }
    fillRect(ctx, layout, 266, 195, 244, 29, kInfoGrey);
    if (listed) {
        drawCentered(ctx, layout, "Transfer Listed", 388, 201, kText, 14, true);
    } else {
        drawCentered(ctx, layout, "Contract " + std::to_string(player->contractYear), 388, 201,
                     kText, 14, true);
    }
    ctx.text("Agent", layout.x(340), layout.y(240), kTextDim, layout.font(12));
    drawInfoRow(ctx, layout, 282, 273, 494, "Contract", std::to_string(player->contractYear));
    drawInfoRow(ctx, layout, 282, 300, 494, "Shirt", "#" + std::to_string(player->shirtNumber));

    // infobar: LAST GAME e dados reais da temporada.
    const SDL_Rect infoBar = layout.rect(14, 364, 496, 70);
    ctx.panel(infoBar, kBar, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 364, 496, 70);
    ctx.textBold("LAST GAME", layout.x(30), layout.y(375), kText, layout.font(17));
    drawInfoRow(ctx, layout, 30, 405, 240, "Goals", std::to_string(player->goals), kInfoAmber);
    drawInfoRow(ctx, layout, 274, 405, 494, "Form", std::to_string(player->form), kInfoAmber);

    // Stats Box: THIS SEASON / STATISTICS.
    const SDL_Rect stats = layout.rect(14, 446, 496, 526);
    ctx.panel(stats, kPanel, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 446, 496, 526);
    drawSprite(ctx, layout, kGradientHeader, 14, 446, 496, 42);
    ctx.textBold("THIS SEASON", layout.x(30), layout.y(454), kText, layout.font(18));
    ctx.textBold("STATISTICS", layout.x(30), layout.y(500), kTextDim, layout.font(15));

    drawInfoRow(ctx, layout, 30, 532, 248, "Rating", std::to_string(player->rating), kInfoAmber);
    drawInfoRow(ctx, layout, 274, 532, 494, "Age", std::to_string(player->age));
    drawInfoRow(ctx, layout, 30, 560, 248, "Position", position);
    drawInfoRow(ctx, layout, 274, 560, 494, "Contract", std::to_string(player->contractYear));
    drawInfoRow(ctx, layout, 30, 588, 248, "Potential", std::to_string(player->potential),
                player->potential > player->rating ? kGood : kText);
    drawInfoRow(ctx, layout, 274, 588, 494, "Value", formatMoney(ctx.game->valuation(player->id)),
                kInfoAmber);

    // Box - Managers Squad Rating, com o texto observado no prefab.
    const SDL_Rect managerBox = layout.rect(24, 626, 476, 96);
    ctx.panel(managerBox, kPanelAlt, kPanelBorder);
    drawSprite(ctx, layout, kSquare7, 24, 626, 476, 96);
    ctx.text("The manager believes this players is an important first team player",
             layout.x(42), layout.y(650), kText, layout.font(14));

    // Box - POTENTIAL.
    const SDL_Rect potentialBox = layout.rect(24, 734, 476, 110);
    ctx.panel(potentialBox, kPanelAlt, kPanelBorder);
    drawSprite(ctx, layout, kSquare7, 24, 734, 476, 110);
    ctx.textBold("POTENTIAL", layout.x(262), layout.y(742), kText, layout.font(16));
    drawCentered(ctx, layout, std::to_string(player->potential), 262, 770, kInfoAmber, 30, true);
    if (player->potential <= player->rating) {
        ctx.text("This player has reached his potential so is unlikely to improve further",
                 layout.x(42), layout.y(806), kTextDim, layout.font(13));
    }

    // Button - Action e Button - Back observados na base do prefab.
    fillRect(ctx, layout, 41, 986, 442, 64, kInfoBlue);
    drawSprite(ctx, layout, kSquare3, 41, 986, 442, 64);
    drawCentered(ctx, layout, "ACTION", 262, 1002, kText, 24, true);
    addButton(ctx, layout, 41, 986, 442, 64, "ACTION", "player.action",
              std::to_string(player->id), static_cast<int>(player->id));

    const SDL_Rect back = layout.rect(41, 1058, 442, 62);
    ctx.button(back, "", false);
    drawSprite(ctx, layout, kBackArrow, 18, 1069, 40, 40);
    ctx.text("BACK", layout.x(70), layout.y(1075), kText, layout.font(16));
    addButton(ctx, layout, 41, 1058, 442, 62, "BACK", "tab", "squad");
}

} // namespace fcm::ui
