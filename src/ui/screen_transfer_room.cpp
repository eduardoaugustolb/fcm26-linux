// Tela TRANSFER ROOM do prefab Unity observado.
//
// O prefab foi capturado em 524 x 1136, com uma raiz de 896 px de altura
// (sizeDelta vertical -240). A tela e o popup "Offer Player" usam essas
// coordenadas lógicas e são escalados para a região disponível do port.

#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
} // namespace shellvis

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 896;

constexpr Color kSpecHeaderBlue{19, 84, 171};
constexpr Color kSpecInstructionBlue{38, 71, 139};
constexpr Color kSpecPopupBlue{5, 48, 94};
constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};

struct TransferLayout {
    float scale{1.0F};
    int offsetX{};
    int offsetY{};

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

struct ClubRequest {
    fcm::MarketPlayer player;
    uint16_t club{};
    long fee{};
    long wage{};
};

TransferLayout makeLayout(const SDL_Rect& area) {
    TransferLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1F, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const TransferLayout& layout, float x, float y, float w, float h,
              Color color, Uint8 alpha = 255) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const TransferLayout& layout, const char* path, float x, float y,
                float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

bool isHovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void addButton(UiContext& ctx, const TransferLayout& layout, float x, float y, float w, float h,
               const std::string& label, const std::string& action, const std::string& argument,
               int playerId = -1) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.playerId = playerId;
    button.hovered = isHovered(rect);
    ctx.addButton(button);
}

void centeredText(UiContext& ctx, const TransferLayout& layout, const std::string& text,
                  float centerX, float y, Color color, int size) {
    const int width = ctx.textWidth(text, layout.font(size));
    ctx.textBold(text, layout.x(centerX) - width / 2, layout.y(y), color, layout.font(size));
}

void rightText(UiContext& ctx, const TransferLayout& layout, const std::string& text,
               float rightX, float y, Color color, int size) {
    const int width = ctx.textWidth(text, layout.font(size));
    ctx.textBold(text, layout.x(rightX) - width, layout.y(y), color, layout.font(size));
}

std::vector<ClubRequest> buildClubRequests(const fcm::Game& game) {
    std::vector<ClubRequest> requests;

    // Ofertas reais: a IA offers pelos jogadores listados pelo usuario.
    for (const fcm::TransferOffer& offer : game.incomingOffers()) {
        const fcm::MarketPlayer* player = nullptr;
        for (const fcm::MarketPlayer& candidate : game.listedPlayers()) {
            if (candidate.id == offer.playerId) {
                player = &candidate;
                break;
            }
        }
        if (!player) continue;
        requests.push_back(ClubRequest{*player, offer.fromClub, offer.fee, offer.annualWage});
    }

    std::sort(requests.begin(), requests.end(), [](const ClubRequest& left,
                                                   const ClubRequest& right) {
        if (left.fee != right.fee) return left.fee > right.fee;
        return left.player.name < right.player.name;
    });
    return requests;
}

std::vector<fcm::MarketPlayer> buildOfferPlayers(const fcm::Game& game) {
    std::vector<fcm::MarketPlayer> players = game.listedPlayers();
    const auto available = game.availablePlayers();
    players.insert(players.end(), available.begin(), available.end());

    std::sort(players.begin(), players.end(), [](const fcm::MarketPlayer& left,
                                                 const fcm::MarketPlayer& right) {
        if (left.rating != right.rating) return left.rating > right.rating;
        return left.name < right.name;
    });

    players.erase(std::unique(players.begin(), players.end(),
                              [](const fcm::MarketPlayer& left, const fcm::MarketPlayer& right) {
                                  return left.id == right.id;
                              }),
                  players.end());
    return players;
}

std::string clubName(const fcm::Game& game, uint16_t clubId) {
    for (const fcm::MarketClub& club : game.market().clubs()) {
        if (club.id == clubId) return club.name;
    }
    return "Club " + std::to_string(clubId);
}

void drawRequestList(UiContext& ctx, const TransferLayout& layout, const SDL_Rect& listRect,
                     const std::vector<ClubRequest>& requests) {
    constexpr float rowHeight = 108.0F;
    const int visibleRows = std::max(1, static_cast<int>(std::floor((656.0F - 8.0F) / rowHeight)));
    const int maxOffset = std::max(0, static_cast<int>(requests.size()) - visibleRows);
    const int offset = std::clamp(ctx.scrollOffset("transfer-room-requests"), 0, maxOffset);
    ctx.setScrollOffset("transfer-room-requests", offset);

    int rowIndex = offset;
    float rowY = 8.0F;
    while (rowIndex < static_cast<int>(requests.size()) && rowY + rowHeight <= 648.0F) {
        const ClubRequest& request = requests[static_cast<std::size_t>(rowIndex)];
        const std::string name = clubName(*ctx.game, request.club);
        const std::string details = request.player.name + "  |  " +
                                    std::to_string(request.player.rating) + "  |  " +
                                    std::to_string(request.player.age);
        centeredText(ctx, layout, name, kLogicalWidth / 2.0F,
                     listRect.y - layout.offsetY + rowY + 14.0F, kSpecWhite, 17);
        centeredText(ctx, layout, details, kLogicalWidth / 2.0F,
                     listRect.y - layout.offsetY + rowY + 39.0F, kSpecWhite, 13);
        rightText(ctx, layout, formatMoney(request.fee), kLogicalWidth - 24.0F,
                  listRect.y - layout.offsetY + rowY + 62.0F, kSpecWhite, 15);

        const float acceptX = 132.0F;
        const float rejectX = 282.0F;
        const float buttonY = listRect.y - layout.offsetY + rowY + 64.0F;
        drawSprite(ctx, layout, "sprites/Square.png", acceptX, buttonY, 110.0F, 34.0F);
        centeredText(ctx, layout, "ACCEPT", acceptX + 55.0F, buttonY + 8.0F, kSpecBlack, 13);
        drawSprite(ctx, layout, "sprites/Square.png", rejectX, buttonY, 110.0F, 34.0F);
        centeredText(ctx, layout, "REJECT", rejectX + 55.0F, buttonY + 8.0F, kSpecBlack, 13);

        const std::string requestKey = std::to_string(request.player.id) + ":" +
                                      std::to_string(request.club);
        addButton(ctx, layout, acceptX, buttonY, 110.0F, 34.0F, "ACCEPT", "request-accept",
                  requestKey, request.player.id);
        addButton(ctx, layout, rejectX, buttonY, 110.0F, 34.0F, "REJECT", "request-reject",
                  requestKey, request.player.id);
        addButton(ctx, layout, 10.0F, listRect.y - layout.offsetY + rowY + 2.0F,
                  kLogicalWidth - 20.0F, rowHeight - 8.0F, name, "request-open",
                  std::to_string(request.club), request.player.id);

        ++rowIndex;
        rowY += rowHeight;
    }

    ctx.scrollbar(listRect, offset, static_cast<int>(requests.size()), visibleRows);
    if (requests.empty()) {
        centeredText(ctx, layout, "No club requests", kLogicalWidth / 2.0F, 340.0F, kSpecWhite,
                     17);
    }
}

void drawOfferPopup(UiContext& ctx, const TransferLayout& layout,
                    const std::vector<fcm::MarketPlayer>& players) {
    fillRect(ctx, layout, 7.0F, 10.0F, 511.0F, 826.0F, kSpecPopupBlue);
    drawSprite(ctx, layout, "sprites/gradsquaretop-bot.png", 7.0F, 10.0F, 511.0F, 826.0F);
    fillRect(ctx, layout, 7.0F, 10.0F, 511.0F, 826.0F, kSpecPopupBlue, 220);

    centeredText(ctx, layout, "Offer Player", kLogicalWidth / 2.0F, 58.0F, kSpecWhite, 26);

    const SDL_Rect listRect = layout.rect(35.0F, 137.0F, 455.0F, 624.0F);
    drawSprite(ctx, layout, "sprites/WhiteCard_Transparent90_.png", 35.0F, 137.0F, 455.0F,
               624.0F);
    fillRect(ctx, layout, 35.0F, 137.0F, 455.0F, 624.0F, kSpecBlack, 225);

    constexpr float rowHeight = 78.0F;
    const int visibleRows = std::max(1, static_cast<int>(std::floor((624.0F - 8.0F) / rowHeight)));
    const int maxOffset = std::max(0, static_cast<int>(players.size()) - visibleRows);
    const int offset = std::clamp(ctx.scrollOffset("transfer-room-offers"), 0, maxOffset);
    ctx.setScrollOffset("transfer-room-offers", offset);

    int index = offset;
    float rowY = 0.0F;
    while (index < static_cast<int>(players.size()) && rowY + rowHeight <= 616.0F) {
        const fcm::MarketPlayer& player = players[static_cast<std::size_t>(index)];
        const long fee = ctx.game->valuation(player.id);
        const long wage = player.wage > 0 ? player.wage : fee / 20 + 1000;
        const fcm::TransferOffer proposal =
            ctx.game->proposeTransfer(player.id, ctx.game->market().userClub(), fee, wage);
        const bool affordable = proposal.fee <= ctx.game->cash() && proposal.annualWage > 0;
        const float logicalY = 137.0F + rowY;

        centeredText(ctx, layout, player.name, kLogicalWidth / 2.0F, logicalY + 12.0F,
                     kSpecWhite, 15);
        centeredText(ctx, layout, player.clubName, kLogicalWidth / 2.0F, logicalY + 34.0F,
                     kSpecWhite, 12);
        rightText(ctx, layout, formatMoney(fee), 470.0F, logicalY + 52.0F,
                  affordable ? kSpecWhite : kSpecBlack, 13);

        drawSprite(ctx, layout, "sprites/Square.png", 327.0F, logicalY + 44.0F, 145.0F, 28.0F);
        fillRect(ctx, layout, 327.0F, logicalY + 44.0F, 145.0F, 28.0F, kSpecHeaderBlue,
                 affordable ? 235 : 100);
        centeredText(ctx, layout, "MAKE OFFER", 399.5F, logicalY + 51.0F, kSpecBlack, 11);
        addButton(ctx, layout, 327.0F, logicalY + 44.0F, 145.0F, 28.0F, "MAKE OFFER",
                  "offer-make", std::to_string(player.id), player.id);

        ++index;
        rowY += rowHeight;
    }

    ctx.scrollbar(listRect, offset, static_cast<int>(players.size()), visibleRows);
    if (players.empty()) {
        centeredText(ctx, layout, "No players available", kLogicalWidth / 2.0F, 420.0F,
                     kSpecWhite, 16);
    }

    // SUBMIT envia a proposta do jogador selecionado usando a acao existente
    // "offer-accept" (que resolve a compra via Game::buyPlayer no shell).
    int submitPlayerId = ctx.selected("transfer.offer.player");
    if (submitPlayerId <= 0 ||
        std::none_of(players.begin(), players.end(), [submitPlayerId](const fcm::MarketPlayer& p) {
            return p.id == submitPlayerId;
        })) {
        submitPlayerId = players.empty() ? -1 : static_cast<int>(players.front().id);
    }
    const bool canSubmit = submitPlayerId > 0;
    drawSprite(ctx, layout, "sprites/Square.png", 35.0F, 700.0F, 455.0F, 60.0F);
    fillRect(ctx, layout, 35.0F, 700.0F, 455.0F, 60.0F, kSpecHeaderBlue, canSubmit ? 235 : 100);
    centeredText(ctx, layout, "SUBMIT", kLogicalWidth / 2.0F, 718.0F, kSpecBlack, 24);
    if (canSubmit) {
        addButton(ctx, layout, 35.0F, 700.0F, 455.0F, 60.0F, "SUBMIT", "offer-accept",
                  std::to_string(submitPlayerId), submitPlayerId);
    }

    drawSprite(ctx, layout, "sprites/Square.png", 35.0F, 770.0F, 455.0F, 60.0F);
    fillRect(ctx, layout, 35.0F, 770.0F, 455.0F, 60.0F, kSpecHeaderBlue, 235);
    centeredText(ctx, layout, "Back", kLogicalWidth / 2.0F, 788.0F, kSpecBlack, 24);
    addButton(ctx, layout, 35.0F, 770.0F, 455.0F, 60.0F, "Back", "offer-cancel", {});
}

} // namespace

void drawTransferRoomScreen(UiContext& ctx, const SDL_Rect& area) {
    const TransferLayout layout = makeLayout(area);
    const std::vector<ClubRequest> requests = buildClubRequests(*ctx.game);
    const std::vector<fcm::MarketPlayer> offerPlayers = buildOfferPlayers(*ctx.game);

    shellvis::drawBackground(ctx, area);

    // Emprestimos ativos (chegadas/saidas) e janela de transferencias.
    const auto loans = ctx.game->loans().loans();
    const int loanCount = static_cast<int>(loans.size());
    const std::string windowLabel =
        std::string("Janela de transferências: ") + (ctx.game->transferWindowOpen() ? "ABERTA" : "FECHADA") +
        "  |  Empréstimos: " + std::to_string(loanCount);
    centeredText(ctx, layout, windowLabel, kLogicalWidth / 2.0F, 68.0F,
                 ctx.game->transferWindowOpen() ? kSpecWhite : kSpecBlack, 12);

    drawSprite(ctx, layout, "sprites/gradientheaderRounded.png", 10.0F, 10.0F, 504.0F, 51.0F);
    fillRect(ctx, layout, 10.0F, 10.0F, 504.0F, 51.0F, kSpecHeaderBlue, 235);
    centeredText(ctx, layout, "Club Requests", kLogicalWidth / 2.0F, 17.0F, kSpecWhite, 27);

    const SDL_Rect listRect = layout.rect(10.0F, 61.0F, 504.0F, 656.0F);
    drawSprite(ctx, layout, "sprites/WhiteCard_Transparent90_.png", 10.0F, 61.0F, 504.0F,
               656.0F);
    fillRect(ctx, layout, 10.0F, 61.0F, 504.0F, 656.0F, kSpecBlack, 225);
    drawRequestList(ctx, layout, listRect, requests);

    drawSprite(ctx, layout, "sprites/gradientheader.png", 10.0F, 717.0F, 504.0F, 86.0F);
    fillRect(ctx, layout, 10.0F, 717.0F, 504.0F, 86.0F, kSpecInstructionBlue, 235);
    centeredText(ctx, layout, "Tap on a Club Search Request to Offer Players", kLogicalWidth / 2.0F,
                 748.0F, kSpecWhite, 18);

    drawSprite(ctx, layout, "sprites/Square.png", 18.0F, 816.0F, 488.0F, 70.0F);
    fillRect(ctx, layout, 18.0F, 816.0F, 488.0F, 70.0F, kSpecHeaderBlue, 235);
    centeredText(ctx, layout, "Back", kLogicalWidth / 2.0F, 835.0F, kSpecBlack, 28);
    addButton(ctx, layout, 18.0F, 816.0F, 488.0F, 70.0F, "Back", "tab", "market");

    if (ctx.selected("transfer-room.popup") > 0) {
        drawOfferPopup(ctx, layout, offerPlayers);
    }
}

} // namespace fcm::ui
