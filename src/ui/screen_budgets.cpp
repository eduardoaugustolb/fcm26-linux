// Tela de orçamentos do clube, reconstruída a partir do prefab Budgets observado.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "ui.hpp"

namespace fcm::ui {

namespace {

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

Color originalColor(const char* hex) {
    Color color{};
    parseHexColor(hex, color);
    return color;
}

const Color kOriginalBackground = originalColor("#0B0B0B");
const Color kOriginalPanel = originalColor("#1A1A1A");
const Color kOriginalPanelAlt = originalColor("#242424");
const Color kOriginalBorder = originalColor("#555555");
const Color kOriginalGreen = originalColor("#0A5E0B");
const Color kOriginalRed = originalColor("#9A0E00");
const Color kOriginalGrey = originalColor("#808080");
const Color kOriginalWhite = originalColor("#FFFFFF");
const Color kOriginalBlue = originalColor("#0073CC");

class ReferenceCanvas {
public:
    ReferenceCanvas(const SDL_Rect& area) {
        scale_ = std::min(static_cast<float>(area.w) / kReferenceWidth,
                          static_cast<float>(area.h) / kReferenceHeight);
        originX_ = area.x + (area.w - static_cast<int>(kReferenceWidth * scale_)) / 2;
        originY_ = area.y + (area.h - static_cast<int>(kReferenceHeight * scale_)) / 2;
    }

    int x(int value) const { return originX_ + static_cast<int>(std::lround(value * scale_)); }
    int y(int value) const { return originY_ + static_cast<int>(std::lround(value * scale_)); }
    int length(int value) const { return static_cast<int>(std::lround(value * scale_)); }
    int font(int size) const { return std::max(8, static_cast<int>(std::lround(size * scale_))); }

    SDL_Rect rect(int x, int y, int w, int h) const {
        return SDL_Rect{this->x(x), this->y(y), length(w), length(h)};
    }

    void text(UiContext& ctx, const std::string& value, int x, int y, Color color, int size) const {
        ctx.text(value, this->x(x), this->y(y), color, font(size));
    }

    void textBold(UiContext& ctx, const std::string& value, int x, int y, Color color,
                  int size) const {
        ctx.textBold(value, this->x(x), this->y(y), color, font(size));
    }

    void textRight(UiContext& ctx, const std::string& value, int right, int y, Color color,
                   int size) const {
        ctx.textRight(value, this->x(right), this->y(y), color, font(size));
    }

    void textCenter(UiContext& ctx, const std::string& value, int center, int y, Color color,
                    int size) const {
        ctx.text(value, this->x(center) - ctx.textWidth(value, font(size)) / 2, this->y(y), color,
                 font(size));
    }

    void sprite(UiContext& ctx, const std::string& path, int x, int y, int w, int h) const {
        if (ctx.spriteReady(path)) ctx.sprite(path, this->x(x), this->y(y), length(w), length(h));
    }

private:
    float scale_{1.0F};
    int originX_{};
    int originY_{};
};

std::string money(long value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string result;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) result.push_back(',');
        result.push_back(*it);
        ++count;
    }
    if (value < 0) result.push_back('-');
    std::reverse(result.begin(), result.end());
    return "£" + result;
}

std::string clipped(UiContext& ctx, const std::string& value, int fontSize, int maxWidth) {
    if (ctx.textWidth(value, fontSize) <= maxWidth) return value;
    std::string result = value;
    while (!result.empty() && ctx.textWidth(result + "...", fontSize) > maxWidth) result.pop_back();
    return result.empty() ? "..." : result + "...";
}

void drawDivider(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int width,
                 Color color = kOriginalBorder) {
    SDL_Rect line = canvas.rect(x, y, width, 1);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &line);
}

void drawInfoButton(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y,
                    const std::string& action) {
    canvas.sprite(ctx, "sprites/Badge7b.png", x, y, 18, 18);
    UiButton button;
    button.rect = canvas.rect(x, y, 18, 18);
    button.label = "Budget information";
    button.action = action;
    button.argument = action;
    ctx.addButton(button);
}

void drawMetric(UiContext& ctx, const ReferenceCanvas& canvas, const std::string& label,
                const std::string& value, int x, int y, int width, Color valueColor) {
    canvas.text(ctx, label, x, y, kOriginalGrey, 12);
    canvas.textRight(ctx, value, x + width, y + 18, valueColor, 15);
}

void drawSection(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int width,
                  int height, const std::string& title) {
    ctx.panel(canvas.rect(x, y, width, height), kOriginalPanel, kOriginalBorder);
    canvas.textBold(ctx, title, x + 10, y + 7, kOriginalWhite, 18);
    drawDivider(ctx, canvas, x + 8, y + 31, width - 16, kOriginalGrey);
}

void drawBackButton(UiContext& ctx, const ReferenceCanvas& canvas, const SDL_Rect& rect) {
    ctx.button(rect, "", false);
    canvas.sprite(ctx, "sprites/backarrow-normal.png", rect.x + 8, rect.y + 8, 24, 24);
    UiButton button;
    button.rect = rect;
    button.label = "Back";
    button.action = "tab";
    button.argument = "main";
    ctx.addButton(button);
}

void registerSemanticButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                            const std::string& action, const std::string& argument = {}) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

} // namespace

void drawBudgetsScreen(UiContext& ctx, const SDL_Rect& area) {
    SDL_SetRenderDrawColor(ctx.renderer, kOriginalBackground.r, kOriginalBackground.g,
                           kOriginalBackground.b, 255);
    SDL_RenderFillRect(ctx.renderer, &area);

    const ReferenceCanvas canvas(area);
    const fcm::Finance& finance = ctx.game->finance();
    const fcm::FinanceSnapshot snapshot = finance.snapshot();
    const fcm::BoardSystem& board = ctx.game->board();

    const long totalRevenue = snapshot.ticketRevenue + snapshot.sponsorshipRevenue +
                              snapshot.bonusRevenue + snapshot.otherRevenue;
    const long totalCosts = snapshot.transferSpend + snapshot.maintenanceSpend +
                            snapshot.wageSpend;
    const long fundsSpent = totalCosts;
    const long availableFunds = finance.balance() - finance.wageBill();
    const long wageBudgetRemaining = finance.wageBudget() - finance.wageBill();

    const auto& league = ctx.game->league();
    const std::string clubName = league.empty()
                                     ? std::string()
                                     : league[static_cast<std::size_t>(ctx.game->userClub())].name;
    const std::string stadium = league.empty()
                                    ? std::string()
                                    : league[static_cast<std::size_t>(ctx.game->userClub())].stadium;

    canvas.sprite(ctx, "sprites/WhiteCard_Transparent90_.png", 52, 0, 420, 1048);
    canvas.sprite(ctx, "sprites/Square_9_.png", 52, 88, 420, 956);
    canvas.sprite(ctx, "sprites/Badge7b.png", 60, 8, 50, 50);
    canvas.sprite(ctx, "sprites/Badge1F.png", 64, 12, 42, 42);
    if (!clubName.empty()) canvas.text(ctx, clubName, 118, 11, kOriginalWhite, 16);
    if (!stadium.empty()) canvas.text(ctx, stadium, 118, 34, kOriginalGrey, 12);
    canvas.textCenter(ctx, "BUDGETS", 262, 28, kOriginalWhite, 24);

    const int contentX = 62;
    const int contentWidth = 400;

    const int boardY = 92;
    const int boardHeight = 166;
    drawSection(ctx, canvas, 52, boardY, 420, boardHeight, "THE BOARD");
    const int metricWidth = 122;
    drawMetric(ctx, canvas, "Transfer Fees Received", "—", contentX, boardY + 39, metricWidth,
               kOriginalGrey);
    drawMetric(ctx, canvas, "Transfers Fees Paid", money(snapshot.transferSpend),
               contentX + 139, boardY + 39, metricWidth, kOriginalRed);
    drawMetric(ctx, canvas, "Financial Health",
               ctx.game->financialAlert().empty() ? "Okay" : ctx.game->financialAlert(),
               contentX + 278, boardY + 39, metricWidth, kOriginalGrey);
    drawMetric(ctx, canvas, "Gate Receipts", money(snapshot.ticketRevenue), contentX,
               boardY + 82, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Annual Sponsorship", money(snapshot.sponsorshipRevenue),
               contentX + 139, boardY + 82, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Annual Bonus", money(snapshot.bonusRevenue), contentX + 278,
               boardY + 82, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Cash", money(ctx.game->cash()), contentX, boardY + 125, metricWidth,
               kOriginalWhite);
    drawMetric(ctx, canvas, "Total Revenue", money(totalRevenue), contentX + 139,
               boardY + 125, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Total Costs", money(totalCosts), contentX + 278, boardY + 125,
               metricWidth, totalCosts > finance.balance() ? kOriginalRed : kOriginalWhite);

    const int availableY = 264;
    drawSection(ctx, canvas, 52, availableY, 420, 84, "TOTAL ANNUAL BUDGET");
    drawMetric(ctx, canvas, "Available Funds", money(finance.balance()), contentX,
               availableY + 40, contentWidth, kOriginalGreen);
    drawInfoButton(ctx, canvas, 442, availableY + 7, "budgets-annual-budget");

    const int actualsY = 354;
    drawSection(ctx, canvas, 52, actualsY, 420, 190, "ACTUAL COSTS");
    drawMetric(ctx, canvas, "Player Wages", money(snapshot.wageSpend), contentX,
               actualsY + 39, contentWidth, kOriginalWhite);
    drawDivider(ctx, canvas, contentX, actualsY + 66, contentWidth);
    drawMetric(ctx, canvas, "Staff Wages", "—", contentX, actualsY + 72, contentWidth,
               kOriginalGrey);
    drawDivider(ctx, canvas, contentX, actualsY + 99, contentWidth);
    drawMetric(ctx, canvas, "Wage PW", money(finance.wageBill() / 52), contentX,
               actualsY + 105, contentWidth, kOriginalWhite);
    drawDivider(ctx, canvas, contentX, actualsY + 132, contentWidth);
    drawMetric(ctx, canvas, "Annual Wages", money(finance.wageBill()), contentX,
               actualsY + 138, contentWidth,
               wageBudgetRemaining >= 0 ? kOriginalWhite : kOriginalRed);
    drawDivider(ctx, canvas, contentX, actualsY + 165, contentWidth);
    drawMetric(ctx, canvas, "Annual Bonus", money(snapshot.bonusRevenue), contentX,
               actualsY + 171, contentWidth, kOriginalGreen);

    const int projectedY = 550;
    drawSection(ctx, canvas, 52, projectedY, 420, 70, "PROJECTED ANNUAL WAGES");
    drawMetric(ctx, canvas, "Projected Annual Costs", money(finance.wageBill()), contentX,
               projectedY + 38, contentWidth, kOriginalWhite);

    const int spentY = 626;
    drawSection(ctx, canvas, 52, spentY, 420, 70, "FUNDS SPENT");
    drawMetric(ctx, canvas, "PROJECTED ANNUAL COSTS", money(fundsSpent), contentX,
               spentY + 38, contentWidth, fundsSpent > finance.balance() ? kOriginalRed
                                                                         : kOriginalWhite);

    const int financialY = 702;
    drawSection(ctx, canvas, 52, financialY, 420, 140, "FINANCIAL BUDGETS");
    const SDL_Rect wageButton = canvas.rect(62, financialY + 38, 190, 44);
    const SDL_Rect fundsButton = canvas.rect(266, financialY + 38, 190, 44);
    ctx.button(wageButton, "Wage Budget", false);
    ctx.button(fundsButton, "Available Funds", false);
    canvas.sprite(ctx, "sprites/Arrowleft.png", 62 + 190 - 42, financialY + 45, 32, 32);
    canvas.sprite(ctx, "sprites/Arrowright.png", 266 + 190 - 42, financialY + 45, 32, 32);
    registerSemanticButton(ctx, wageButton, "Wage Budget", "budgets-switch", "wage");
    registerSemanticButton(ctx, fundsButton, "Available Funds", "budgets-switch", "funds");
    drawMetric(ctx, canvas, "Wage Budget", money(finance.wageBudget()), contentX,
               financialY + 89, contentWidth, kOriginalWhite);
    drawMetric(ctx, canvas, "Available Funds", money(availableFunds), contentX,
               financialY + 116, contentWidth, availableFunds >= 0 ? kOriginalGreen : kOriginalRed);
    drawInfoButton(ctx, canvas, 442, financialY + 7, "budgets-financial-budgets");

    const int reinvestY = 848;
    ctx.panel(canvas.rect(52, reinvestY, 420, 92), kOriginalPanelAlt, kOriginalBorder);
    canvas.text(ctx,
                "The board will allow 00% of all transfer fee's recieved, to be used as additional "
                "funds to be spent on transfers or developments",
                62, reinvestY + 10, kOriginalWhite, 16);

    const int objectivesY = 946;
    const int objectivesHeight = 96;
    drawSection(ctx, canvas, 52, objectivesY, 420, objectivesHeight, "BOARD OBJECTIVES");
    canvas.textRight(ctx, "Board confidence: " + std::to_string(board.confidence()) + "%", 462,
                     objectivesY + 9, kOriginalBlue, 13);
    const auto& targets = board.targets();
    const int targetRowHeight = 21;
    for (std::size_t i = 0; i < targets.size() && i < 3; ++i) {
        const fcm::BoardTarget& target = targets[i];
        const int y = objectivesY + 38 + static_cast<int>(i) * targetRowHeight;
        const std::string status = target.achieved ? "Met" : (target.failed ? "Failed" : "Pending");
        const Color statusColor = target.achieved ? kOriginalGreen
                                                  : (target.failed ? kOriginalRed : kOriginalWhite);
        canvas.text(ctx, clipped(ctx, target.description, canvas.font(12), canvas.length(275)),
                    contentX, y, kOriginalGrey, 12);
        canvas.textRight(ctx, status, 462, y, statusColor, 13);
    }

    const int navY = 1048;
    const int navHeight = 88;
    const int backWidth = 63;
    const int raiseWidth = 230;
    const SDL_Rect backRect = canvas.rect(0, navY, backWidth, navHeight);
    const SDL_Rect raiseRect = canvas.rect(backWidth, navY, raiseWidth, navHeight);
    const SDL_Rect boardRect = canvas.rect(backWidth + raiseWidth, navY,
                                           kReferenceWidth - backWidth - raiseWidth, navHeight);
    ctx.button(backRect, "", false);
    ctx.button(raiseRect, "RAISE FINANCE", false);
    ctx.button(boardRect, "THE BOARD", false);
    canvas.sprite(ctx, "sprites/backarrow-normal.png", backRect.x + 16, backRect.y + 28, 30, 30);
    canvas.textCenter(ctx, "RAISE FINANCE", backWidth + raiseWidth / 2, navY + 30,
                      kOriginalWhite, 18);
    canvas.textCenter(ctx, "THE BOARD", backWidth + raiseWidth + (kReferenceWidth - backWidth - raiseWidth) / 2,
                      navY + 30, kOriginalWhite, 18);
    drawBackButton(ctx, canvas, backRect);
    registerSemanticButton(ctx, raiseRect, "RAISE FINANCE", "raise-finance");
    registerSemanticButton(ctx, boardRect, "THE BOARD", "show-board");
}

} // namespace fcm::ui
