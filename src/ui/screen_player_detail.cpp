// Tela de detalhes do jogador, baseada no prefab "Team - Player Info New".

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis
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

constexpr const char* kPromotionClause = "Promotion Increase 25%, 60% for Promotion to Tier 1";
constexpr const char* kRelegationClause = "Relegation Decrease: 25%, 60% for Relegation from Tier 1";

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

const char* positionEnglish(fcm::PlayerPosition position) {
    switch (position) {
    case fcm::PlayerPosition::Goalkeeper: return "Goalkeeper";
    case fcm::PlayerPosition::CenterBack: return "Defender";
    case fcm::PlayerPosition::LeftBack: return "Defender";
    case fcm::PlayerPosition::RightBack: return "Defender";
    case fcm::PlayerPosition::CentralMid: return "Midfielder";
    case fcm::PlayerPosition::DefensiveMid: return "Defensive Midfielder";
    case fcm::PlayerPosition::OpenMid: return "Midfielder";
    case fcm::PlayerPosition::RightWinger: return "Winger";
    case fcm::PlayerPosition::OffensiveMid: return "Attacking Midfielder";
    case fcm::PlayerPosition::AttackingMid: return "Attacking Midfielder";
    case fcm::PlayerPosition::CenterForward: return "Forward";
    case fcm::PlayerPosition::Striker: return "Striker";
    }
    return "Midfielder";
}

std::string personalityEnglish(const fcm::PlayerAttributes::Attributes& attributes) {
    if (attributes.professionalism >= 78) return "Professional";
    if (attributes.teamwork >= 76 && attributes.discipline >= 62) return "Leader";
    if (attributes.discipline >= 76 && attributes.professionalism >= 65) return "Team Player";
    if (attributes.ambition >= 78 && attributes.temperament <= 58) return "Explosive";
    if (attributes.temperament >= 78) return "Explosive";
    if (attributes.ambition >= 74) return "Ambitious";
    if (attributes.teamwork >= 70) return "Collaborator";
    return "Balanced";
}

std::vector<std::string> wrappedLines(UiContext& ctx, const std::string& text, int width,
                                      int size) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t space = text.find(' ', start);
        const std::size_t end = space == std::string::npos ? text.size() : space;
        const std::string word = text.substr(start, end - start);
        if (!line.empty() && ctx.textWidth(line + " " + word, size) > width) {
            lines.push_back(line);
            line = word;
        } else if (line.empty()) {
            line = word;
        } else {
            line += " " + word;
        }
        if (space == std::string::npos) break;
        start = space + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::string nationText(const UiContext& ctx) {
    const std::string current = ctx.game->localizer().language();
    for (const auto& language : ctx.game->localizer().availableLanguages()) {
        if (language.code == current) return language.name;
    }
    return current;
}

// O original exibe o agente como "P.Zahavi": inicial do primeiro nome +
// sobrenome, a partir do nome real do agente no modelo.
std::string agentDisplayName(const fcm::PlayerAgent& agent) {
    if (agent.name.empty()) return std::string{};
    const std::size_t firstSpace = agent.name.find(' ');
    if (firstSpace == std::string::npos || firstSpace + 1 >= agent.name.size()) {
        return agent.name;
    }
    const std::size_t lastSpace = agent.name.rfind(' ');
    if (lastSpace == firstSpace) {
        return agent.name.substr(0, 1) + "." + agent.name.substr(firstSpace + 1);
    }
    return agent.name.substr(0, 1) + "." + agent.name.substr(lastSpace + 1);
}

std::string daysRemainingText(int days) {
    std::string text = "Days Remaining {0}";
    const std::string value = std::to_string(days);
    const std::size_t placeholder = text.find("{0}");
    if (placeholder != std::string::npos) text.replace(placeholder, 3, value);
    return text;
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

void drawAttributeCell(UiContext& ctx, const DetailLayout& layout, float x, float rightX, float y,
                        const std::string& label, const std::string& value) {
    ctx.text(label, layout.x(x), layout.y(y), kTextDim, layout.font(11));
    drawRight(ctx, layout, value, rightX, y, kText, 12, true);
}

} // namespace

void drawPlayerDetailScreen(UiContext& ctx, const SDL_Rect& area) {
    const DetailLayout layout = makeLayout(area);
    shellvis::drawBackground(ctx, area);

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
    const std::string positionName = positionEnglish(player->finePosition);

    const fcm::PlayerAttributes::Attributes attributes =
        ctx.game->playerAttributes().attributesFor(player->id, player->rating, player->age);
    const fcm::PlayerContract* playerContract = ctx.game->contracts().contractOf(player->id);
    const fcm::Injury injury = ctx.game->injuries().injuryOf(player->id);
    const fcm::Loan loan = ctx.game->loans().loanOf(player->id);
    const fcm::PlayerAgent* agent = ctx.game->agents().agentOf(player->id);
    const bool internationalDuty =
        ctx.game->nationalTeams().isPlayerOnInternationalDuty(player->id);
    const fcm::TeamChemistry::Breakdown chemistry = ctx.game->chemistry().breakdown();
    const int squadChemistry = ctx.game->chemistry().chemistry();
    const int scoutKnowledge = ctx.game->scouting().knowledgeOf(player->id);

    std::string loanText = "—";
    if (loan.incoming && loan.fromClub != 0) {
        loanText = "On loan from " + clubNameFor(ctx, loan.fromClub);
    } else if (loan.outgoing && loan.toClub != 0) {
        loanText = "On loan to " + clubNameFor(ctx, loan.toClub);
    }

    std::string injuryText;
    if (injury.weeksRemaining > 0 && injury.status != fcm::InjuryStatus::Recovered) {
        injuryText = "Injured - Expected " + std::to_string(injury.weeksRemaining) + " weeks";
    }

    // Name Bar: rating, nome, posicao e idade no cabecalho do prefab.
    const SDL_Rect nameBar = layout.rect(14, 14, 496, 142);
    ctx.panel(nameBar, kBar, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard90, 14, 14, 496, 142);
    drawSprite(ctx, layout, kSquare8, 356, 34, 66, 46);
    drawCentered(ctx, layout, positionAbbreviation(player->finePosition), 389, 44, kInfoNavy, 18,
                 true);
    ctx.textBold(player->name, layout.x(30), layout.y(30), kText, layout.font(30));
    ctx.text(positionName, layout.x(30), layout.y(70), kTextDim, layout.font(14));
    ctx.text(nationText(ctx), layout.x(150), layout.y(70), kTextDim, layout.font(14));
    ctx.text("Tap to see player position training options", layout.x(30), layout.y(86), kInfoGrey,
             layout.font(11));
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
    addButton(ctx, layout, 26, 64, 150, 22, "Position", "player.training",
              std::to_string(player->id), static_cast<int>(player->id));

    // Player Info Header: camisa e situacao disciplinar.
    const SDL_Rect header = layout.rect(14, 168, 240, 184);
    ctx.panel(header, kPanel, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 168, 240, 184);
    drawSprite(ctx, layout, "sprites/_pitch_lines.png", 24, 184, 220, 154);
    drawSprite(ctx, layout, "sprites/centrecircle_0.png", 86, 207, 96, 96);
    drawCentered(ctx, layout, "#" + std::to_string(player->shirtNumber), 134, 234,
                 kText, 30, true);
    ctx.text("Tap To Assign Squad Number", layout.x(30), layout.y(264), kInfoGrey, layout.font(11));
    if (suspended) {
        drawSprite(ctx, layout, "sprites/yellowred.png", 30, 290, 18, 20);
        ctx.text("Suspended", layout.x(54), layout.y(288), kBad, layout.font(14));
        const std::string games = suspensionMatches == 1 ? "1 game"
                                                          : std::to_string(suspensionMatches) + " games";
        drawRight(ctx, layout, games, 238, 288, kText, 14);
    }
    if (internationalDuty) {
        ctx.text("On International Duty", layout.x(30), layout.y(312), kInfoBlue, layout.font(13));
    }
    if (!injuryText.empty()) {
        ctx.text(injuryText, layout.x(30), layout.y(332), kBad, layout.font(12));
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
    ctx.text("Agent", layout.x(282), layout.y(238), kTextDim, layout.font(12));
    drawRight(ctx, layout,
              agent ? (agentDisplayName(*agent).empty() ? std::string("—") : agentDisplayName(*agent))
                    : std::string("—"),
              494, 238, kInfoAmber, 12, true);
    const std::string contractStatus =
        playerContract ? fcm::contractStatusLabel(playerContract->status) : std::string{};
    const std::string contractYears =
        playerContract ? std::to_string(playerContract->expiresYear) : std::to_string(player->contractYear);
    drawInfoRow(ctx, layout, 282, 262, 494, "Contract", contractYears);
    if (!contractStatus.empty()) {
        ctx.text(contractStatus, layout.x(370), layout.y(263), kTextDim, layout.font(11));
    }
    drawInfoRow(ctx, layout, 282, 288, 494, "Wage",
                playerContract ? formatMoney(playerContract->annualWage) : std::string("—"));
    drawInfoRow(ctx, layout, 282, 314, 494, "Loan", loanText);

    // infobar: LAST GAME, forma e moral do elenco.
    const SDL_Rect infoBar = layout.rect(14, 364, 496, 76);
    ctx.panel(infoBar, kBar, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 364, 496, 76);
    ctx.textBold("LAST GAME", layout.x(30), layout.y(373), kText, layout.font(17));
    drawInfoRow(ctx, layout, 30, 400, 240, "Goals", std::to_string(player->goals), kInfoAmber);
    drawInfoRow(ctx, layout, 274, 400, 494, "Form", std::to_string(player->form), kInfoAmber);
    drawInfoRow(ctx, layout, 30, 422, 240, "Morale", std::to_string(chemistry.morale), kInfoAmber);
    drawInfoRow(ctx, layout, 274, 422, 494, "Squad Chemistry", std::to_string(squadChemistry),
                kInfoAmber);

    // Stats Box: THIS SEASON / STATISTICS.
    const SDL_Rect stats = layout.rect(14, 446, 496, 534);
    ctx.panel(stats, kPanel, kPanelBorder);
    drawSprite(ctx, layout, kWhiteCard70, 14, 446, 496, 526);
    drawSprite(ctx, layout, kGradientHeader, 14, 446, 496, 42);
    ctx.textBold("THIS SEASON", layout.x(30), layout.y(454), kText, layout.font(18));
    ctx.textBold("STATISTICS", layout.x(30), layout.y(496), kTextDim, layout.font(15));

    drawInfoRow(ctx, layout, 30, 524, 248, "Rating", std::to_string(player->rating), kInfoAmber);
    drawInfoRow(ctx, layout, 274, 524, 494, "Age", std::to_string(player->age));
    drawInfoRow(ctx, layout, 30, 552, 248, "Position", positionName);
    drawInfoRow(ctx, layout, 274, 552, 494, "Contract", contractYears);
    drawInfoRow(ctx, layout, 30, 580, 248, "Potential", std::to_string(player->potential),
                player->potential > player->rating ? kGood : kText);
    drawInfoRow(ctx, layout, 274, 580, 494, "Value", formatMoney(ctx.game->valuation(player->id)),
                kInfoAmber);

    // Box - Managers Squad Rating, com o texto observado no prefab.
    const SDL_Rect managerBox = layout.rect(24, 626, 476, 96);
    ctx.panel(managerBox, kPanelAlt, kPanelBorder);
    drawSprite(ctx, layout, kSquare7, 24, 626, 476, 96);
    ctx.textBold("ATTRIBUTES", layout.x(42), layout.y(636), kInfoBlue, layout.font(13));
    drawAttributeCell(ctx, layout, 42, 140, 656, "Consistency",
                      std::to_string(attributes.consistency));
    drawAttributeCell(ctx, layout, 158, 262, 656, "Big Match",
                      std::to_string(attributes.bigMatch));
    drawAttributeCell(ctx, layout, 280, 374, 656, "Teamwork", std::to_string(attributes.teamwork));
    drawAttributeCell(ctx, layout, 392, 488, 656, "Discipline",
                      std::to_string(attributes.discipline));
    drawAttributeCell(ctx, layout, 42, 140, 678, "Professionalism",
                      std::to_string(attributes.professionalism));
    drawAttributeCell(ctx, layout, 158, 262, 678, "Ambition", std::to_string(attributes.ambition));
    drawAttributeCell(ctx, layout, 280, 374, 678, "Temperament",
                      std::to_string(attributes.temperament));
    drawAttributeCell(ctx, layout, 392, 488, 678, "Personality", personalityEnglish(attributes));
    drawAttributeCell(ctx, layout, 42, 140, 700, "Squad Chemistry", std::to_string(squadChemistry));
    drawAttributeCell(ctx, layout, 158, 262, 700, "Morale", std::to_string(chemistry.morale));
    drawAttributeCell(ctx, layout, 280, 374, 700, "Fitness", std::to_string(chemistry.fitness));
    drawAttributeCell(ctx, layout, 392, 488, 700, "Leadership", std::to_string(chemistry.leadership));

    // Box - POTENTIAL.
    const SDL_Rect potentialBox = layout.rect(24, 734, 476, 62);
    ctx.panel(potentialBox, kPanelAlt, kPanelBorder);
    drawSprite(ctx, layout, kSquare7, 24, 734, 476, 62);
    ctx.textBold("POTENTIAL", layout.x(262), layout.y(740), kText, layout.font(16));
    drawCentered(ctx, layout, std::to_string(player->potential), 262, 762, kInfoAmber, 28, true);

    // Clausulas de contrato observadas no prefab e recado do olheiro.
    ctx.text(kPromotionClause, layout.x(30), layout.y(804), kInfoBlue, layout.font(10));
    ctx.text(kRelegationClause, layout.x(30), layout.y(818), kInfoBlue, layout.font(10));
    if (player->potential <= player->rating) {
        ctx.text("This player has reached his potential so is unlikely to improve further",
                 layout.x(30), layout.y(832), kTextDim, layout.font(11));
    } else {
        ctx.text("The manager believes this players is an important first team player",
                 layout.x(30), layout.y(832), kText, layout.font(12));
    }

    // Opcoes de relatorio de olheiro.
    const SDL_Rect scoutBox = layout.rect(24, 848, 476, 126);
    ctx.panel(scoutBox, kPanelAlt, kPanelBorder);
    drawSprite(ctx, layout, kSquare7, 24, 848, 476, 126);
    ctx.textBold("Scout Player", layout.x(42), layout.y(854), kText, layout.font(13));
    addButton(ctx, layout, 42, 852, 100, 18, "Scout Player", "scout-report",
              std::to_string(player->id), static_cast<int>(player->id));

    const float leftX = 42;
    const float rightX = 272;
    const float leftWidth = 216;
    const float rightWidth = 212;

    ctx.textBold("Basic Scout Report", layout.x(leftX), layout.y(872), kInfoBlue, layout.font(11));
    const auto basicLines = wrappedLines(ctx, "Scout player to find more detailed information",
                                         layout.length(leftWidth), layout.font(9));
    float basicY = 884;
    for (const auto& line : basicLines) {
        ctx.text(line, layout.x(leftX), layout.y(basicY), kTextDim, layout.font(9));
        basicY += 11;
    }

    ctx.textBold("Advanced Scout Report", layout.x(leftX), layout.y(906), kInfoBlue, layout.font(11));
    const auto advancedLines = wrappedLines(
        ctx, "Costs will vary dependent on quality of your scout and your scout level.",
        layout.length(leftWidth), layout.font(9));
    float advancedY = 918;
    for (const auto& line : advancedLines) {
        ctx.text(line, layout.x(leftX), layout.y(advancedY), kTextDim, layout.font(9));
        advancedY += 11;
    }

    ctx.textBold("Scout Player & Potential Report", layout.x(rightX), layout.y(872), kInfoBlue,
                 layout.font(11));
    const auto potentialLines = wrappedLines(
        ctx, "Costs will vary dependent on quality of your scout and your scout level",
        layout.length(rightWidth), layout.font(9));
    float potentialReportY = 884;
    for (const auto& line : potentialLines) {
        ctx.text(line, layout.x(rightX), layout.y(potentialReportY), kTextDim, layout.font(9));
        potentialReportY += 11;
    }

    ctx.textBold("View Potential Report", layout.x(rightX), layout.y(906), kInfoBlue, layout.font(11));
    const auto viewLines = wrappedLines(
        ctx,
        "Get a potential report on your young players to get an idea of how they will grow and develop",
        layout.length(rightWidth), layout.font(9));
    float viewY = 918;
    for (const auto& line : viewLines) {
        ctx.text(line, layout.x(rightX), layout.y(viewY), kTextDim, layout.font(9));
        viewY += 11;
    }

    if (scoutKnowledge > 0) {
        const int daysRemaining = std::max(0, (100 - scoutKnowledge) * 7 / 3);
        ctx.textBold("Scout Report In Progress", layout.x(leftX), layout.y(940), kText, layout.font(11));
        ctx.text(daysRemainingText(daysRemaining), layout.x(leftX), layout.y(952), kTextDim,
                 layout.font(11));
        ctx.button(layout.rect(42, 956, 56, 16), "Finish", false);
        addButton(ctx, layout, 42, 956, 56, 16, "Finish", "scout-report",
                  std::to_string(player->id), static_cast<int>(player->id));
    }

    // Button - Action e Button - Back observados na base do prefab.
    fillRect(ctx, layout, 41, 986, 442, 64, kInfoBlue);
    drawSprite(ctx, layout, kSquare3, 41, 986, 442, 64);
    drawCentered(ctx, layout, "ACTION", 262, 1002, kText, 24, true);
    addButton(ctx, layout, 41, 986, 442, 64, "ACTION", "player.action",
              std::to_string(player->id), static_cast<int>(player->id));

    const SDL_Rect back = layout.rect(41, 1058, 442, 62);
    shellvis::drawButton(ctx, back, "", false);
    drawSprite(ctx, layout, kBackArrow, 18, 1069, 40, 40);
    ctx.text("BACK", layout.x(70), layout.y(1075), kText, layout.font(16));
    addButton(ctx, layout, 41, 1058, 442, 62, "BACK", "tab", "squad");
}

} // namespace fcm::ui
