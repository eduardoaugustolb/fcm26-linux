// Tela de orçamentos do clube, reconstruída a partir do prefab Budgets observado.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "ui.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

Color originalColor(const char* hex) {
    Color color{};
    parseHexColor(hex, color);
    return color;
}

const Color kOriginalPanel = originalColor("#1A1A1A");
const Color kOriginalPanelAlt = originalColor("#242424");
const Color kOriginalBorder = originalColor("#555555");
const Color kOriginalGreen = originalColor("#0A5E0B");
const Color kOriginalRed = originalColor("#9A0E00");
const Color kOriginalGrey = originalColor("#808080");
const Color kOriginalWhite = originalColor("#FFFFFF");
const Color kOriginalBlue = originalColor("#0073CC");

constexpr const char* kTooltipWages =
    "This is your total wage bills for the season, including any bonuses agreed for hitting targets.";
constexpr const char* kTooltipTransfers =
    "This is the total amount spent in the season on transfer costs, compensations and any developments";
constexpr const char* kTooltipBudget =
    "This is the total amount this season you are allowed to spend on wages, transfers and development costs";
constexpr const char* kTooltipProjected = "This it the total of the projected wages and funds spent";
constexpr const char* kTooltipAvailableFunds =
    "This is the amount you have left to spend, if its positive then you can still spend these funds, if its negative then your spending has exceeded the budget set, so you must reduce costs or bring in extra funds.";
constexpr const char* kTooltipChairman =
    R"(As a chairman and owner of the club you can spend as much money as you have in the bank.
If you have an agreed overdrawn limit with the bank you can spend up to that limit as well, but remember if you spend over that amount the bank will come down hard on the club and could sell players and assets in order to repay the bank.)";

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
                    const std::string& action, const std::string& tooltip = {}) {
    canvas.sprite(ctx, "sprites/Badge7b.png", x, y, 18, 18);
    UiButton button;
    button.rect = canvas.rect(x, y, 18, 18);
    button.label = tooltip.empty() ? "Budget information" : tooltip;
    button.action = action;
    button.argument = action;
    ctx.addButton(button);
}

void drawSmallButton(UiContext& ctx, const ReferenceCanvas& canvas, int x, int y, int width,
                     int height, const std::string& label, const std::string& action,
                     const std::string& argument) {
    shellvis::drawButton(ctx, canvas.rect(x, y, width, height), label, false);
    UiButton button;
    button.rect = canvas.rect(x, y, width, height);
    button.label = label;
    button.action = action;
    button.argument = argument;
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
    shellvis::drawButton(ctx, rect, "", false);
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
    shellvis::drawBackground(ctx, area);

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
    drawMetric(ctx, canvas, "Transfer Fees Received", money(snapshot.otherRevenue), contentX,
               boardY + 39, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Transfers Fees Paid", money(snapshot.transferSpend),
               contentX + 139, boardY + 39, metricWidth, kOriginalRed);
    drawInfoButton(ctx, canvas, 442, boardY + 7, "budgets-transfers", kTooltipTransfers);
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
    drawInfoButton(ctx, canvas, 95, boardY + 123, "budgets-cash", kTooltipChairman);
    drawMetric(ctx, canvas, "Total Revenue", money(totalRevenue), contentX + 139,
               boardY + 125, metricWidth, kOriginalGreen);
    drawMetric(ctx, canvas, "Total Costs", money(totalCosts), contentX + 278, boardY + 125,
               metricWidth, totalCosts > finance.balance() ? kOriginalRed : kOriginalWhite);

    const int availableY = 264;
    drawSection(ctx, canvas, 52, availableY, 420, 84, "TOTAL ANNUAL BUDGET");
    drawMetric(ctx, canvas, "Available Funds", money(finance.balance()), contentX,
               availableY + 40, contentWidth, kOriginalGreen);
    drawInfoButton(ctx, canvas, 442, availableY + 7, "budgets-annual-budget", kTooltipBudget);

    const int actualsY = 354;
    drawSection(ctx, canvas, 52, actualsY, 420, 190, "ACTUAL COSTS");
    drawMetric(ctx, canvas, "Player Wages", money(snapshot.wageSpend), contentX,
               actualsY + 31, contentWidth, kOriginalWhite);
    drawInfoButton(ctx, canvas, 140, actualsY + 29, "budgets-player-wages", kTooltipWages);
    drawDivider(ctx, canvas, contentX, actualsY + 51, contentWidth);
    drawMetric(ctx, canvas, "Staff Wages", money(ctx.game->clubStaff().payrollTotal()), contentX,
               actualsY + 57, contentWidth, kOriginalWhite);
    drawDivider(ctx, canvas, contentX, actualsY + 77, contentWidth);
    drawMetric(ctx, canvas, "Wage PW", money(finance.wageBill() / 52), contentX,
               actualsY + 83, contentWidth, kOriginalWhite);
    drawDivider(ctx, canvas, contentX, actualsY + 103, contentWidth);
    drawMetric(ctx, canvas, "Your Wage Per Month", money(finance.wageBill() / 12), contentX,
               actualsY + 109, contentWidth, kOriginalWhite);
    drawDivider(ctx, canvas, contentX, actualsY + 129, contentWidth);
    drawMetric(ctx, canvas, "Annual Wages", money(finance.wageBill()), contentX,
               actualsY + 135, contentWidth,
               wageBudgetRemaining >= 0 ? kOriginalWhite : kOriginalRed);
    drawDivider(ctx, canvas, contentX, actualsY + 155, contentWidth);
    drawMetric(ctx, canvas, "Maintenance Costs", money(snapshot.maintenanceSpend), contentX,
               actualsY + 161, contentWidth, kOriginalWhite);

    const int projectedY = 550;
    drawSection(ctx, canvas, 52, projectedY, 420, 70, "PROJECTED ANNUAL WAGES");
    drawMetric(ctx, canvas, "Projected Annual Costs", money(finance.wageBill()), contentX,
               projectedY + 38, contentWidth, kOriginalWhite);
    drawSmallButton(ctx, canvas, 280, projectedY + 3, 140, 20, "YEAR END PROJECTIONS",
                    "budgets-switch", "year-end");

    const int spentY = 626;
    drawSection(ctx, canvas, 52, spentY, 420, 70, "FUNDS SPENT");
    drawMetric(ctx, canvas, "PROJECTED ANNUAL COSTS", money(fundsSpent), contentX,
               spentY + 38, contentWidth, fundsSpent > finance.balance() ? kOriginalRed
                                                                         : kOriginalWhite);
    drawInfoButton(ctx, canvas, 196, spentY + 36, "budgets-projected", kTooltipProjected);
    drawSmallButton(ctx, canvas, 350, spentY + 3, 68, 20, "See More", "budgets-switch",
                    "see-more");

    const int financialY = 702;
    drawSection(ctx, canvas, 52, financialY, 420, 140, "FINANCIAL BUDGETS");
    const SDL_Rect wageButton = canvas.rect(62, financialY + 38, 190, 44);
    const SDL_Rect fundsButton = canvas.rect(266, financialY + 38, 190, 44);
    shellvis::drawButton(ctx, wageButton, "Wage Budget", false);
    shellvis::drawButton(ctx, fundsButton, "Available Funds", false);
    canvas.sprite(ctx, "sprites/Arrowleft.png", 62 + 190 - 42, financialY + 45, 32, 32);
    canvas.sprite(ctx, "sprites/Arrowright.png", 266 + 190 - 42, financialY + 45, 32, 32);
    registerSemanticButton(ctx, wageButton, "Wage Budget", "budgets-switch", "wage");
    registerSemanticButton(ctx, fundsButton, "Available Funds", "budgets-switch", "funds");
    drawMetric(ctx, canvas, "Wage Budget", money(finance.wageBudget()), contentX,
               financialY + 89, contentWidth, kOriginalWhite);
    drawMetric(ctx, canvas, "Available Funds", money(availableFunds), contentX,
               financialY + 116, contentWidth, availableFunds >= 0 ? kOriginalGreen : kOriginalRed);
    drawInfoButton(ctx, canvas, 442, financialY + 7, "budgets-financial-budgets",
                   kTooltipAvailableFunds);

    const int reinvestY = 848;
    ctx.panel(canvas.rect(52, reinvestY, 420, 92), kOriginalPanelAlt, kOriginalBorder);
    canvas.text(ctx,
                "The board will allow 00% of all transfer fee's recieved, to be used as additional funds to be spent on transfers or developments",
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
    shellvis::drawButton(ctx, backRect, "", false);
    shellvis::drawButton(ctx, raiseRect, "RAISE FINANCE", false);
    shellvis::drawButton(ctx, boardRect, "THE BOARD", false);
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
