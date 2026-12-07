// Tela de elenco: cartão de dinâmica do elenco e lista completa do squad.
//
// Os dados vêm sempre do jogo: elenco do usuário (notas, posição, contrato),
// condição e lesões do centro médico, escalação (titular/banco) e química.

#include <algorithm>
#include <string>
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

constexpr const char* kHeaderSprite = "sprites/header_main_-_frame_256px.png";

void centeredText(UiContext& ctx, const std::string& value, int centerX, int y, Color color,
                  int size, bool bold = false) {
    const int x = centerX - ctx.textWidth(value, size) / 2;
    if (bold) {
        ctx.textBold(value, x, y, color, size);
    } else {
        ctx.text(value, x, y, color, size);
    }
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;

    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

// O shell (sdl_main) só despacha ações que ele próprio conhece, então as
// ações de escalação desta tela são detectadas aqui, a partir do mouse.
struct MouseState {
    int x{};
    int y{};
    bool down{};
    bool clicked{};
};

MouseState& mouseState() {
    static MouseState state;
    static bool wasDown = false;
    int x = 0;
    int y = 0;
    const Uint32 buttons = SDL_GetMouseState(&x, &y);
    const bool down = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    state.x = x;
    state.y = y;
    state.down = down;
    state.clicked = down && !wasDown;
    wasDown = down;
    return state;
}

bool hit(const MouseState& mouse, const SDL_Rect& rect) {
    return mouse.x >= rect.x && mouse.x <= rect.x + rect.w && mouse.y >= rect.y &&
           mouse.y <= rect.y + rect.h;
}

// Slots possíveis para cada posição fina (ordem de preferência).
std::vector<fcm::LineupSlot> slotCandidates(fcm::PlayerPosition fine) {
    using fcm::LineupSlot;
    switch (fine) {
    case fcm::PlayerPosition::Goalkeeper: return {LineupSlot::GK};
    case fcm::PlayerPosition::LeftBack: return {LineupSlot::LB, LineupSlot::CB, LineupSlot::RB};
    case fcm::PlayerPosition::CenterBack:
        return {LineupSlot::CB, LineupSlot::CB2, LineupSlot::LB, LineupSlot::RB};
    case fcm::PlayerPosition::RightBack:
        return {LineupSlot::RB, LineupSlot::CB, LineupSlot::CB2};
    case fcm::PlayerPosition::DefensiveMid:
        return {LineupSlot::DM, LineupSlot::CM, LineupSlot::CB};
    case fcm::PlayerPosition::CentralMid:
        return {LineupSlot::CM, LineupSlot::DM, LineupSlot::AM};
    case fcm::PlayerPosition::OpenMid:
        return {LineupSlot::CM, LineupSlot::AM, LineupSlot::DM};
    case fcm::PlayerPosition::OffensiveMid:
        return {LineupSlot::AM, LineupSlot::CM, LineupSlot::RW, LineupSlot::LW};
    case fcm::PlayerPosition::AttackingMid:
        return {LineupSlot::AM, LineupSlot::CM, LineupSlot::RW, LineupSlot::LW};
    case fcm::PlayerPosition::RightWinger:
        return {LineupSlot::RW, LineupSlot::LW, LineupSlot::AM, LineupSlot::ST};
    case fcm::PlayerPosition::CenterForward:
        return {LineupSlot::ST, LineupSlot::LW, LineupSlot::RW};
    case fcm::PlayerPosition::Striker:
        return {LineupSlot::ST, LineupSlot::RW, LineupSlot::LW};
    }
    return {};
}

const fcm::Player* findPlayer(const std::vector<fcm::Player>& squad, uint16_t playerId) {
    for (const auto& player : squad) {
        if (player.id == playerId) return &player;
    }
    return nullptr;
}

int ratingOf(const std::vector<fcm::Player>& squad, uint16_t playerId) {
    const fcm::Player* player = findPlayer(squad, playerId);
    return player ? player->rating : 0;
}

// Slot mais fraco compatível com o jogador (vago primeiro).
bool bestSlotFor(const fcm::Player& player, const std::vector<fcm::Player>& squad,
                 const fcm::LineupSystem& lineup, fcm::LineupSlot& chosen) {
    bool found = false;
    int worstRating = 0;
    for (const fcm::LineupSlot slot : slotCandidates(player.finePosition)) {
        const uint16_t occupant = lineup.playerAtSlot(slot);
        if (occupant == 0) {
            chosen = slot;
            return true;
        }
        const int rating = ratingOf(squad, occupant);
        if (!found || rating < worstRating) {
            worstRating = rating;
            chosen = slot;
            found = true;
        }
    }
    return found;
}

// Reserva mais forte compatível com o slot do titular.
uint16_t bestBenchFor(const fcm::LineupSlot slot, const std::vector<fcm::Player>& squad,
                      const fcm::LineupSystem& lineup, const UiContext& ctx) {
    uint16_t best = 0;
    int bestRating = -1;
    for (const uint16_t benchId : lineup.bench()) {
        const fcm::Player* player = findPlayer(squad, benchId);
        if (!player) continue;
        if (!ctx.game->playerAvailable(benchId)) continue;
        const auto candidates = slotCandidates(player->finePosition);
        if (std::find(candidates.begin(), candidates.end(), slot) == candidates.end()) continue;
        if (player->rating > bestRating) {
            bestRating = player->rating;
            best = benchId;
        }
    }
    return best;
}

// Promove o jogador selecionado para o onze (o titular anterior vai para o banco).
bool promoteSelected(UiContext& ctx, const fcm::Player& player, std::string& message) {
    if (!ctx.game->playerAvailable(player.id)) {
        message = player.name + " está lesionado e não pode ser selecionado.";
        return false;
    }
    const auto& lineup = ctx.game->lineup();
    const int currentSlot = lineup.slotOfPlayer(player.id);
    if (currentSlot >= 0) {
        message = player.name + " já é titular (" +
                  fcm::lineupSlotName(static_cast<fcm::LineupSlot>(currentSlot)) + ").";
        return false;
    }
    fcm::LineupSlot slot = fcm::LineupSlot::GK;
    if (!bestSlotFor(player, ctx.game->squad(), lineup, slot)) {
        message = "Nenhuma posição compatível para " + player.name + ".";
        return false;
    }
    if (!ctx.game->setLineupPlayer(player.id, slot)) {
        message = "Não foi possível selecionar " + player.name + ".";
        return false;
    }
    message = player.name + " selecionado como " + fcm::lineupSlotName(slot) + ".";
    return true;
}

// Troca titular e banco: quem está de fora entra e quem estava dentro sai.
bool swapSelected(UiContext& ctx, const fcm::Player& player, std::string& message) {
    const auto& lineup = ctx.game->lineup();
    const int slotIndex = lineup.slotOfPlayer(player.id);
    if (slotIndex >= 0) {
        const auto slot = static_cast<fcm::LineupSlot>(slotIndex);
        const uint16_t replacement = bestBenchFor(slot, ctx.game->squad(), lineup, ctx);
        if (replacement == 0) {
            message = "Nenhum reserva disponível para " + std::string(fcm::lineupSlotName(slot)) + ".";
            return false;
        }
        if (!ctx.game->setLineupPlayer(replacement, slot)) {
            message = "Não foi possível trocar " + player.name + ".";
            return false;
        }
        const fcm::Player* incoming = findPlayer(ctx.game->squad(), replacement);
        message = std::string(incoming ? incoming->name : "Reserva") + " substituiu " + player.name +
                  " (" + fcm::lineupSlotName(slot) + ").";
        return true;
    }
    return promoteSelected(ctx, player, message);
}

// Condição do jogador: lesão ativa ou condição física (fitness).
std::string statusText(UiContext& ctx, const fcm::Player& player, Color& color) {
    if (!ctx.game->playerAvailable(player.id)) {
        const fcm::Injury injury = ctx.game->injuries().injuryOf(player.id);
        color = kBad;
        if (injury.weeksRemaining > 0) {
            return "Lesão " + std::to_string(injury.weeksRemaining) + " sem";
        }
        return "Lesionado";
    }
    int fitness = player.form;
    if (const fcm::TrainablePlayer* trained =
            ctx.game->trainingSquad().find(static_cast<int>(player.id))) {
        fitness = trained->fitness;
    }
    color = fitness >= 85 ? kGood : (fitness >= 70 ? kText : kBad);
    return "Apto " + std::to_string(fitness) + "%";
}

// Etiqueta de escalação do jogador (titular com slot ou reserva).
std::string lineupTag(UiContext& ctx, uint16_t playerId, Color& color) {
    const auto& lineup = ctx.game->lineup();
    const int slotIndex = lineup.slotOfPlayer(playerId);
    if (slotIndex >= 0) {
        color = kAccent;
        return std::string("XI ") + fcm::lineupSlotName(static_cast<fcm::LineupSlot>(slotIndex));
    }
    const auto bench = lineup.bench();
    if (std::find(bench.begin(), bench.end(), playerId) != bench.end()) {
        color = kTextDim;
        return "SUB";
    }
    color = kTextDim;
    return "-";
}

} // namespace

void drawSquadScreen(UiContext& ctx, const SDL_Rect& area) {
    MouseState& mouse = mouseState();
    const auto& squad = ctx.game->squad();

    shellvis::drawBackground(ctx, area);

    // Squad Dynamic: os anchors observados cobrem 32% da largura da tela de
    // referência. O resolvedRect da extração ficou corrompido pelo pai com
    // sizeDelta negativo; por isso o cartao usa a largura de ancora observada.
    constexpr int cardWidth = 168;
    constexpr int cardHeight = 46;
    const int cardX = area.x + (area.w - cardWidth) / 2;
    const int cardY = area.y + 4;
    const SDL_Rect card{cardX, cardY, cardWidth, cardHeight};

    if (ctx.spriteReady(kHeaderSprite)) {
        ctx.sprite(kHeaderSprite, card.x, card.y, card.w, card.h);
    } else {
        ctx.panel(card, kBar, kPanelBorder);
    }

    centeredText(ctx, "Dinâmica do elenco", card.x + card.w / 2, card.y + 4, kText, 12);

    // Estado real do elenco: quantos jogadores estão no centro médico.
    int injuredCount = 0;
    for (const auto& player : squad) {
        if (!ctx.game->playerAvailable(player.id)) ++injuredCount;
    }
    centeredText(ctx, injuredCount > 0 ? std::to_string(injuredCount) + " lesionados" : "Time saudável",
                 card.x + card.w / 2, card.y + 21, injuredCount > 0 ? kBad : kText, 16, true);

    // Química do grupo, força efetiva e química do onze escalado.
    const std::string chemistry = "Química " + std::to_string(ctx.game->chemistry().chemistry()) +
                                  "%  |  Força " +
                                  std::to_string(static_cast<int>(ctx.game->teamStrength())) +
                                  "  |  XI " +
                                  std::to_string(ctx.game->lineup().chemistryScore());
    ctx.textRight(chemistry, area.x + area.w - 16, area.y + 12, kTextDim, 12);

    // Escalação manual do jogador selecionado (troca titular/banco).
    const SDL_Rect promoteButton{area.x + 24, area.y + 8, 104, 28};
    const SDL_Rect swapButton{area.x + 136, area.y + 8, 104, 28};
    const bool promoteHovered = hit(mouse, promoteButton);
    const bool swapHovered = hit(mouse, swapButton);
    shellvis::drawButton(ctx, promoteButton, "PROMOVER", promoteHovered);
    shellvis::drawBlueButton(ctx, swapButton, "TROCAR", swapHovered);
    ctx.addButton(UiButton{promoteButton, "PROMOVER", "squad-promote", "", -1, promoteHovered});
    ctx.addButton(UiButton{swapButton, "TROCAR", "squad-swap", "", -1, swapHovered});

    const int selectedIndex = std::clamp(ctx.selected("squad"), 0,
                                         std::max(0, static_cast<int>(squad.size()) - 1));
    if (mouse.clicked && (hit(mouse, promoteButton) || hit(mouse, swapButton)) && !squad.empty()) {
        const fcm::Player& player = squad[static_cast<std::size_t>(selectedIndex)];
        std::string message;
        if (hit(mouse, promoteButton)) {
            promoteSelected(ctx, player, message);
        } else {
            swapSelected(ctx, player, message);
        }
        ctx.status = message;
    }

    const int tableTop = area.y + 70;
    const int rowHeight = 32;
    const int tableBottom = area.y + area.h - 18;
    const int visible = std::max(1, (tableBottom - tableTop - 26) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(squad.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("squad"), 0, maxOffset);
    ctx.setScrollOffset("squad", offset);

    const int tableX = area.x + 24;
    const int tableWidth = area.w - 48;
    const int nameX = tableX;
    const int positionX = tableX + tableWidth * 24 / 100;
    const int shirtX = tableX + tableWidth * 38 / 100;
    const int ovrX = tableX + tableWidth * 44 / 100;
    const int ageX = tableX + tableWidth * 50 / 100;
    const int contractX = tableX + tableWidth * 58 / 100;
    const int listedX = tableX + tableWidth * 70 / 100;
    const int statusX = tableX + tableWidth * 78 / 100;
    const int lineupX = tableX + tableWidth * 89 / 100;

    const SDL_Rect tableHeader{tableX - 8, tableTop - 4, area.w - 48, 24};
    shellvis::drawHeaderBand(ctx, tableHeader);

    ctx.text("Jogador", nameX, tableTop, kTextDim, 13);
    ctx.text("Posição", positionX, tableTop, kTextDim, 13);
    ctx.text("#", shirtX, tableTop, kTextDim, 13);
    ctx.text("GER", ovrX, tableTop, kTextDim, 13);
    ctx.text("Idade", ageX, tableTop, kTextDim, 13);
    ctx.text("Fim do contrato", contractX, tableTop, kTextDim, 13);
    ctx.text("Condição", statusX, tableTop, kTextDim, 13);
    ctx.text("Titularidade", lineupX, tableTop, kTextDim, 13);

    int y = tableTop + 26;
    for (std::size_t index = static_cast<std::size_t>(offset);
         index < squad.size() && y + rowHeight <= tableBottom; ++index, y += rowHeight) {
        const auto& player = squad[index];
        const bool selected = static_cast<int>(index) == ctx.selected("squad");
        const bool listed = ctx.game->market().isListed(player.id);
        const SDL_Rect row{tableX - 8, y - 4, area.w - 48, rowHeight - 2};
        if (selected) ctx.selectionBar(row);

        const Color nameColor = selected ? kText : kText;
        ctx.textBold(clippedText(ctx, player.name, std::max(120, positionX - nameX - 18), 15),
                     nameX, y, nameColor, 15);
        ctx.text(clippedText(ctx, fcm::playerPositionName(player.finePosition),
                             std::max(90, shirtX - positionX - 18), 14),
                 positionX, y + 1, kTextDim, 14);
        ctx.text("#" + std::to_string(player.shirtNumber), shirtX, y + 1, kText, 14);
        ctx.textBold(std::to_string(player.rating), ovrX, y, selected ? kAccent : kText, 15);
        ctx.text(std::to_string(player.age), ageX, y + 1, kTextDim, 14);
        ctx.text(std::to_string(player.contractYear), contractX, y + 1, kTextDim, 14);
        if (listed) {
            ctx.text("Em lista", listedX, y + 1, kGood, 13);
        }
        Color statusColor = kTextDim;
        const std::string status = statusText(ctx, player, statusColor);
        ctx.text(clippedText(ctx, status, 110, 13), statusX, y + 1, statusColor, 13);
        Color tagColor = kTextDim;
        const std::string tag = lineupTag(ctx, player.id, tagColor);
        ctx.text(tag, lineupX, y + 1, tagColor, 13);
    }

    ctx.scrollbar(area, offset, static_cast<int>(squad.size()), visible);
}

} // namespace fcm::ui
