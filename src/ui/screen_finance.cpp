// Telas de finanças e orçamentos: reproduces os painéis observados do FCM26.

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {

namespace {

std::string clubMoney(long value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.push_back(',');
        out.push_back(*it);
        ++count;
    }
    if (value < 0) out.push_back('-');
    std::reverse(out.begin(), out.end());
    return "£" + out;
}

void drawMetric(UiContext& ctx, const std::string& label, const std::string& value,
                int x, int y, int w, Color valueColor = kText) {
    ctx.text(label, x, y, kTextDim, 13);
    ctx.textRight(value, x + w, y, valueColor, 14);
}

void drawSectionHeader(UiContext& ctx, const std::string& title, int x, int y, int w) {
    ctx.textBold(title, x, y, kText, 15);
    SDL_Rect rule{x, y + 21, w, 1};
    SDL_SetRenderDrawColor(ctx.renderer, kPanelBorder.r, kPanelBorder.g, kPanelBorder.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rule);
}

void drawIcon(UiContext& ctx, const std::string& path, int x, int y, int size) {
    if (!path.empty() && ctx.spriteReady(path)) ctx.sprite(path, x, y, size, size);
}

void drawFinancesPanel(UiContext& ctx, const SDL_Rect& area, const fcm::FinanceSnapshot& snapshot) {
    ctx.panel(area, kPanel);
    ctx.textBold("FINANCES", area.x + 44, area.y + 10, kText, 20);
    drawIcon(ctx, "sprites/Dollar_Icon.png", area.x + 12, area.y + 8, 28);

    const int pad = 14;
    const int half = (area.w - pad * 3) / 2;
    const int top = area.y + 42;
    const int tileH = 58;
    const auto& league = ctx.game->league();
    const std::string clubName = league.empty() ? std::string() : league[static_cast<std::size_t>(ctx.game->userClub())].name;
    if (!clubName.empty()) ctx.text(clubName, area.x + area.w - 14 - ctx.textWidth(clubName, 13), area.y + 16, kTextDim, 13);

    struct Tile {
        std::string label;
        std::string value;
        std::string icon;
        Color color;
    };
    const long revenues = snapshot.ticketRevenue + snapshot.sponsorshipRevenue +
                          snapshot.bonusRevenue + snapshot.otherRevenue;
    const long expenses = snapshot.transferSpend + snapshot.maintenanceSpend + snapshot.wageSpend;
    const long availableFunds = std::max(0L, snapshot.balance - snapshot.wageBill);
    const std::string health = ctx.game->financialAlert().empty() ? "Okay" : ctx.game->financialAlert();
    const long fairPlayPercent = revenues > 0
        ? std::min(999L, snapshot.wageBill * 100L / revenues)
        : 0;
    const std::string fairPlay = std::to_string(fairPlayPercent) + "%";
    const Tile tiles[] = {
        {"Bank Balance", clubMoney(snapshot.balance), "sprites/NewBank.png", kText},
        {"Available Funds", clubMoney(availableFunds), "sprites/coin_stack_01-512.png", kGood},
        {"Financial Health", health, "sprites/Fiancial_Health.png", health == "Okay" ? kGood : kBad},
        {"FINANCIAL FAIR PLAY", fairPlay, "", kText},
    };
    for (int i = 0; i < 4; ++i) {
        const int column = i % 2;
        const int row = i / 2;
        const int x = area.x + pad + column * (half + pad);
        const int y = top + row * (tileH + 8);
        SDL_Rect tile{x, y, half, tileH};
        ctx.panel(tile, kPanelAlt, kPanelBorder);
        drawIcon(ctx, tiles[i].icon, x + 8, y + 13, 32);
        ctx.text(tiles[i].label, x + 46, y + 9, kTextDim, 12);
        ctx.textBold(tiles[i].value, x + 46, y + 29, tiles[i].color, 17);
    }

    int y = top + 2 * (tileH + 8) + 8;
    drawSectionHeader(ctx, "Club Finances", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Revenues", clubMoney(revenues), area.x + pad, y, area.w - pad * 2, kGood);
    y += 23;
    const long profit = revenues - expenses;
    drawMetric(ctx, "Profit/Loss", clubMoney(profit), area.x + pad, y, area.w - pad * 2,
               profit >= 0 ? kGood : kBad);
    y += 23;
    drawMetric(ctx, "Transfer Dealings", clubMoney(-snapshot.transferSpend), area.x + pad, y,
               area.w - pad * 2, kBad);
    y += 23;
    drawMetric(ctx, "Annual Sponsorship", clubMoney(snapshot.sponsorshipRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 23;
    drawMetric(ctx, "Annual TV Money", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    y += 23;
    drawMetric(ctx, "Competition Income", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    y += 23;
    drawMetric(ctx, "Gate Receipts", clubMoney(snapshot.ticketRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 23;
    drawMetric(ctx, "Merchandise", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    y += 23;
    drawMetric(ctx, "Commercial Sales", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    y += 27;

    ctx.text("Wages to Income", area.x + pad, y, kTextDim, 12);
    ctx.textRight(fairPlay, area.x + area.w - pad, y, kText, 13);
    y += 24;
    drawMetric(ctx, "Wage Budget Remaining",
               clubMoney(std::max(0L, snapshot.wageBudget - snapshot.wageBill)),
               area.x + pad, y, area.w - pad * 2, kGood);
    y += 27;

    const std::string alert = ctx.game->financialAlert();
    if (!alert.empty()) {
        ctx.text(alert, area.x + pad, y, kBad, 13);
        y += 24;
    }

    const auto rows = ctx.game->standings();
    int leaguePosition = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].team == ctx.game->userClub()) {
            leaguePosition = static_cast<int>(i) + 1;
            break;
        }
    }
    if (leaguePosition > 0 && y + 42 <= area.y + area.h) {
        ctx.text("League Position", area.x + pad, y, kTextDim, 12);
        ctx.textRight(std::to_string(leaguePosition), area.x + area.w - pad, y, kAccent, 14);
        y += 21;
        const long prize = std::max(0L, 40000000L - static_cast<long>(leaguePosition - 1) * 1900000L);
        ctx.textRight(clubMoney(prize), area.x + area.w - pad, y, kGood, 13);
        y += 21;
        drawMetric(ctx, "Surplus Shortage", clubMoney(snapshot.balance), area.x + pad, y,
                   area.w - pad * 2, snapshot.balance >= 0 ? kGood : kBad);
        y += 24;
    }

    const auto listed = ctx.game->listedPlayers();
    if (!listed.empty()) {
        SDL_Rect divider{area.x + pad, y, area.w - pad * 2, 1};
        SDL_SetRenderDrawColor(ctx.renderer, kPanelBorder.r, kPanelBorder.g, kPanelBorder.b, 255);
        SDL_RenderFillRect(ctx.renderer, &divider);
        y += 8;
        const int columns = 4;
        const int cellWidth = (area.w - pad * 2) / columns;
        for (std::size_t i = 0; i < listed.size(); ++i) {
            const int column = static_cast<int>(i % columns);
            const int row = static_cast<int>(i / columns);
            const int x = area.x + pad + column * cellWidth;
            const int rowY = y + row * 18;
            if (rowY + 14 > area.y + area.h) break;
            const std::string price = clubMoney(ctx.game->valuation(listed[i].id));
            const int nameWidth = cellWidth - ctx.textWidth(price, 10) - 8;
            std::string name = listed[i].name;
            while (!name.empty() && ctx.textWidth(name, 10) > nameWidth) name.pop_back();
            if (name.size() != listed[i].name.size()) name += "...";
            ctx.text(name, x, rowY, kText, 10);
            ctx.textRight(price, x + cellWidth - 4, rowY, kGood, 10);
        }
        y += static_cast<int>((listed.size() + columns - 1) / columns) * 18;
    }

}

void drawBudgetsPanel(UiContext& ctx, const SDL_Rect& area, const fcm::FinanceSnapshot& snapshot) {
    ctx.panel(area, kPanel);
    ctx.textBold("BUDGETS", area.x + 44, area.y + 10, kText, 20);
    drawIcon(ctx, "sprites/newwagebud-icon.png", area.x + 12, area.y + 8, 28);

    const int pad = 14;
    const int navY = area.y + 42;
    const int navW = (area.w - pad * 3) / 2;
    ctx.button({area.x + pad, navY, navW, 30}, "THE BOARD", false, false);
    ctx.button({area.x + pad * 2 + navW, navY, navW, 30}, "RAISE FINANCE", false, false);

    int y = navY + 43;
    drawSectionHeader(ctx, "TOTAL ANNUAL BUDGET", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Available Funds", clubMoney(snapshot.balance), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 30;

    drawSectionHeader(ctx, "ACTUAL COSTS", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Player Wages", clubMoney(snapshot.wageSpend), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 22;
    drawMetric(ctx, "Staff Wages", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    y += 22;
    drawMetric(ctx, "Wage PW", clubMoney(snapshot.wageBill / 52), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 22;
    drawMetric(ctx, "Annual Wages", clubMoney(snapshot.wageBill), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 22;
    drawMetric(ctx, "Annual Bonus", clubMoney(snapshot.bonusRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 30;

    drawSectionHeader(ctx, "PROJECTED ANNUAL WAGES", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Projected Annual Costs", clubMoney(snapshot.wageBill), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 30;

    const long fundsSpent = snapshot.transferSpend + snapshot.maintenanceSpend + snapshot.wageSpend;
    drawSectionHeader(ctx, "FUNDS SPENT", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "PROJECTED ANNUAL COSTS", clubMoney(fundsSpent), area.x + pad, y,
               area.w - pad * 2, fundsSpent > snapshot.balance ? kBad : kText);
    y += 30;

    drawSectionHeader(ctx, "FINANCIAL BUDGETS", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Wage Budget", clubMoney(snapshot.wageBudget), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 22;
    drawMetric(ctx, "Available Funds", clubMoney(std::max(0L, snapshot.balance - snapshot.wageBill)),
               area.x + pad, y, area.w - pad * 2, kGood);
    y += 30;

    drawSectionHeader(ctx, "YEAR END PROJECTIONS", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "YOUR WAGE PER MONTH", clubMoney(snapshot.wageBill / 12), area.x + pad, y,
               area.w - pad * 2, kText);

    const long surplus = snapshot.balance;
    if (y + 28 <= area.y + area.h) {
        y += 24;
        drawMetric(ctx, "Surplus Shortage", clubMoney(surplus), area.x + pad, y,
                   area.w - pad * 2, surplus >= 0 ? kGood : kBad);
    }
}

} // namespace

void drawFinanceScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto& finance = ctx.game->finance();
    const fcm::FinanceSnapshot snapshot = finance.snapshot();

    const int margin = 12;
    const int gap = 14;
    const int columnWidth = (area.w - margin * 2 - gap) / 2;
    const SDL_Rect financesArea{area.x + margin, area.y + 8, columnWidth, area.h - 16};
    const SDL_Rect budgetsArea{financesArea.x + columnWidth + gap, area.y + 8, columnWidth, area.h - 16};
    drawFinancesPanel(ctx, financesArea, snapshot);
    drawBudgetsPanel(ctx, budgetsArea, snapshot);
}

} // namespace fcm::ui
