// Tela de proposta de transferência, baseada no prefab
// "Staff/Player Contracts - Make Offer".

#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr Color kSpecBlack{0, 0, 0};
constexpr Color kSpecWhite{255, 255, 255};
constexpr Color kSpecGrey{46, 46, 46};
constexpr Color kSpecMutedGrey{94, 94, 94};
constexpr Color kSpecBlue{36, 66, 156};
constexpr Color kSpecPanel{232, 226, 226};
constexpr Color kSpecPanelText{24, 24, 24};

struct OfferLayout {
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

OfferLayout makeLayout(const SDL_Rect& area) {
    OfferLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const OfferLayout& layout, float x, float y, float w, float h,
              Color color, Uint8 alpha = 255) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const OfferLayout& layout, const char* path, float x, float y,
                float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

void drawCentered(UiContext& ctx, const OfferLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void drawRight(UiContext& ctx, const OfferLayout& layout, const std::string& value, float rightX,
               float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(rightX) - width;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

bool isHovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, int playerId) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = std::to_string(playerId);
    button.playerId = playerId;
    button.hovered = isHovered(rect);
    ctx.addButton(button);
}

const fcm::MarketPlayer* findPlayer(const std::vector<fcm::MarketPlayer>& players, int playerId) {
    const auto found = std::find_if(players.begin(), players.end(), [&](const fcm::MarketPlayer& player) {
        return player.id == playerId;
    });
    return found == players.end() ? nullptr : &*found;
}

bool offerPlayer(UiContext& ctx, fcm::MarketPlayer& out) {
    const std::vector<fcm::MarketPlayer> listed = ctx.game->listedPlayers();
    const std::vector<fcm::MarketPlayer> available = ctx.game->availablePlayers();

    const int selectedId = ctx.selected("transfer.offer.player");
    if (selectedId > 0) {
        if (const fcm::MarketPlayer* player = findPlayer(listed, selectedId)) {
            out = *player;
            return true;
        }
        if (const fcm::MarketPlayer* player = findPlayer(available, selectedId)) {
            out = *player;
            return true;
        }
        for (const fcm::MarketPlayer& player : ctx.game->market().players()) {
            if (player.id == selectedId) {
                out = player;
                return true;
            }
        }
    }

    if (!listed.empty()) {
        out = listed.front();
        return true;
    }
    if (!available.empty()) {
        out = available.front();
        return true;
    }
    return false;
}

void drawOfferRow(UiContext& ctx, const OfferLayout& layout, float y, const std::string& label,
                  const std::string& value) {
    fillRect(ctx, layout, 24, y, 476, 58, kSpecPanelText, 255);
    drawSprite(ctx, layout, "sprites/WhiteCard_Transparent20_.png", 24, y, 476, 58);
    ctx.textBold(label, layout.x(38), layout.y(y + 17), kSpecPanelText, layout.font(14));
    drawRight(ctx, layout, value, 486, layout.y(y + 17), kSpecPanelText, layout.font(14), true);
}

} // namespace

void drawTransferOfferScreen(UiContext& ctx, const SDL_Rect& area) {
    const OfferLayout layout = makeLayout(area);
    shellvis::drawBackground(ctx, area);

    fcm::MarketPlayer player;
    const bool hasPlayer = offerPlayer(ctx, player);
    const int playerId = hasPlayer ? player.id : -1;

    long fee = 0;
    long wage = 0;
    int contractYears = 0;
    std::string playerName = "No player available";
    std::string clubName;
    if (hasPlayer) {
        playerName = player.name;
        clubName = player.clubName;
        fee = ctx.game->valuation(player.id);
        wage = player.contract.annualWage > 0 ? player.contract.annualWage : player.wage;
        contractYears = player.contract.yearsRemaining > 0 ? player.contract.yearsRemaining
                                                         : player.contractYearsLeft;
        const fcm::TransferOffer offer = ctx.game->proposeTransfer(
            player.id, static_cast<uint16_t>(ctx.game->userClub()), fee, wage);
        fee = offer.fee;
        wage = offer.annualWage;
    }

    // Header & Chat.
    fillRect(ctx, layout, 0, 0, kLogicalWidth, 146, kSpecBlack, 235);
    drawSprite(ctx, layout, "sprites/WhiteCard_Transparent90_.png", 0, 0, kLogicalWidth, 146);
    drawSprite(ctx, layout, "sprites/icon_OK.png", 4, 3, 20, 20);
    ctx.textBold("Mood - Okay", layout.x(28), layout.y(3), kSpecMutedGrey, layout.font(15));
    ctx.textBold("Agent Name", layout.x(28), layout.y(31), kSpecWhite, layout.font(15));
    ctx.textBold("CONTRACT OFFER", layout.x(286), layout.y(32), kSpecWhite, layout.font(16));

    const std::string talk = "My client is looking for a wage of around £" +
                             std::to_string(wage);
    drawCentered(ctx, layout, talk, 262, 65, kSpecWhite, 18);

    // Contract Offer.
    fillRect(ctx, layout, 0, 146, kLogicalWidth, 295, kSpecPanel);
    drawSprite(ctx, layout, "sprites/WhiteCard_Transparent90_.png", 0, 146, kLogicalWidth, 295);
    drawCentered(ctx, layout, playerName, 262, 160, kSpecBlue, 22, true);
    if (!clubName.empty()) {
        drawCentered(ctx, layout, clubName, 262, 190, kSpecMutedGrey, 14);
    }

    drawOfferRow(ctx, layout, 222, "Wage Offer", "£" + std::to_string(wage));
    drawOfferRow(ctx, layout, 286, "Contract Term Offer", std::to_string(contractYears) + " year(s)");
    drawOfferRow(ctx, layout, 350, "Signing Fee", "£" + std::to_string(fee));

    const std::string cash = "£" + std::to_string(ctx.game->cash());
    const std::string wageBill = "£" + std::to_string(ctx.game->wageBill());
    ctx.text("Cash", layout.x(30), layout.y(414), kSpecMutedGrey, layout.font(12));
    drawRight(ctx, layout, cash, 262, 414, kSpecPanelText, layout.font(12), true);
    ctx.text("Wage Bill", layout.x(274), layout.y(414), kSpecMutedGrey, layout.font(12));
    drawRight(ctx, layout, wageBill, 494, 414, kSpecPanelText, layout.font(12), true);

    const std::string budgetRemaining = "£" + std::to_string(ctx.game->cash() - fee);
    ctx.text("Budget Remaining", layout.x(30), layout.y(434), kSpecMutedGrey, layout.font(12));
    drawRight(ctx, layout, budgetRemaining, 494, 434, kSpecPanelText, layout.font(12), true);

    // Button Group (4).
    fillRect(ctx, layout, 0, 1059, kLogicalWidth, 77, kSpecGrey);
    const int buttonWidth = kLogicalWidth / 2;
    const SDL_Rect rejectButton = layout.rect(0, 1059, buttonWidth, 77);
    const SDL_Rect acceptButton = layout.rect(buttonWidth, 1059, kLogicalWidth - buttonWidth, 77);
    shellvis::drawButton(ctx, rejectButton, "NO THANKS", isHovered(rejectButton));
    shellvis::drawButton(ctx, acceptButton, "SUBMIT OFFER", isHovered(acceptButton));
    addButton(ctx, rejectButton, "NO THANKS", "offer-reject", playerId);
    addButton(ctx, acceptButton, "SUBMIT OFFER", "offer-accept", playerId);
}

} // namespace fcm::ui
