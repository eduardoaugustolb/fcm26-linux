// Telas de finanças e orçamentos: reproduces os painéis observados do FCM26.

#include <algorithm>
#include <cctype>
#include <cstdlib>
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

// Comandos disparados pelos botões da tela. O shell da aplicação registra a
// seleção "settings.option.<comando>" ao clicar; a tela consome e limpa o
// sinal no próximo desenho.
constexpr const char* kFinanceCommandPrefix = "settings.option.fcm26.fin.";

struct FinanceCommand {
    std::string verb;
    int id{-1};
};

bool hovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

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

std::string ellipsize(UiContext& ctx, const std::string& text, int maxWidth, int size) {
    if (ctx.textWidth(text, size) <= maxWidth) return text;
    std::string out = text;
    while (!out.empty() && ctx.textWidth(out + "...", size) > maxWidth) out.pop_back();
    return out.empty() ? std::string() : out + "...";
}

void drawMetric(UiContext& ctx, const std::string& label, const std::string& value,
                int x, int y, int w, Color valueColor = kText) {
    ctx.text(label, x, y, kTextDim, 13);
    ctx.textRight(value, x + w, y, valueColor, 14);
}

// Linha comparativa "Previous Year" do original: alinhada a direita, sob o
// valor da metrica. Sem dados do ano anterior na 1a temporada, o original
// exibe £0 (ou 0, para assistencias).
void drawPreviousYear(UiContext& ctx, const std::string& value, int x, int y, int w) {
    ctx.textRight("Previous Year " + value, x + w, y, kTextDim, 11);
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

std::vector<FinanceCommand> takeFinanceCommands(UiContext& ctx) {
    std::vector<FinanceCommand> commands;
    for (auto& entry : ctx.selection) {
        if (entry.second == 0) continue;
        if (entry.first.rfind(kFinanceCommandPrefix, 0) != 0) continue;
        entry.second = 0;
        const std::string tail = entry.first.substr(std::string(kFinanceCommandPrefix).size());
        FinanceCommand command;
        const std::size_t sep = tail.find('.');
        if (sep == std::string::npos) {
            command.verb = tail;
        } else {
            command.verb = tail.substr(0, sep);
            command.id = std::atoi(tail.c_str() + sep + 1);
        }
        commands.push_back(std::move(command));
    }
    return commands;
}

void upgradeSelectedFacility(UiContext& ctx) {
    const auto& facilities = ctx.game->facilities();
    const auto& list = facilities.facilities();
    if (list.empty()) {
        ctx.status = "Nenhuma instalacao do clube.";
        return;
    }
    const int index = std::clamp(ctx.selected("finance.facility"), 0,
                                 static_cast<int>(list.size()) - 1);
    const fcm::Facility& facility = list[static_cast<std::size_t>(index)];
    const long cost = facilities.upgradeCost(facility.id, 1);
    if (cost <= 0) {
        ctx.status = std::string(facility.name) + " ja esta no nivel maximo.";
        return;
    }
    if (!ctx.game->upgradeFacility(facility.id, 1)) {
        ctx.status = std::string("Verba insuficiente: upgrade de ") + facility.name + " custa " +
                     clubMoney(cost) + " (saldo " + clubMoney(ctx.game->cash()) + ").";
        return;
    }
    ctx.status = facility.name + " melhorado para o nivel " +
                 std::to_string(facilities.levelOf(facility.id)) + " por " + clubMoney(cost) + ".";
}

void applyFinanceCommands(UiContext& ctx, const std::vector<FinanceCommand>& commands) {
    for (const FinanceCommand& command : commands) {
        if (command.verb == "select") {
            ctx.setSelected("finance.facility", command.id);
            ctx.status = "Instalacao selecionada.";
        } else if (command.verb == "upgrade") {
            upgradeSelectedFacility(ctx);
        }
    }
}

void drawFinancesPanel(UiContext& ctx, const SDL_Rect& area, const fcm::FinanceSnapshot& snapshot) {
    shellvis::drawPanel(ctx, area);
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

    const auto& facilities = ctx.game->facilities();
    int y = top + 2 * (tileH + 8) + 8;
    drawSectionHeader(ctx, "Club Finances", area.x + pad, y, area.w - pad * 2);
    y += 29;
    drawMetric(ctx, "Revenues", clubMoney(revenues), area.x + pad, y, area.w - pad * 2, kGood);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    const long profit = revenues - expenses;
    drawMetric(ctx, "Profit/Loss", clubMoney(profit), area.x + pad, y, area.w - pad * 2,
               profit >= 0 ? kGood : kBad);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Transfer Dealings", clubMoney(-snapshot.transferSpend), area.x + pad, y,
               area.w - pad * 2, kBad);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Annual Sponsorship", clubMoney(snapshot.sponsorshipRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Sponsor Contracts",
               clubMoney(ctx.game->sponsorship().weeklyIncome()) + " / semana", area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 21;
    drawMetric(ctx, "Annual TV Money", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Competition Income", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Average Gate Receipts", clubMoney(facilities.gateReceipt()) + " / jogo",
               area.x + pad, y, area.w - pad * 2, kGood);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    ctx.text("Stadium Capacity " + std::to_string(facilities.stadiumCapacity()) +
                 "  ·  Season Tickets " + clubMoney(snapshot.ticketRevenue),
             area.x + pad, y + 30, kTextDim, 11);
    y += 44;
    drawMetric(ctx, "Facilities Upkeep", clubMoney(facilities.weeklyMaintenanceCost()) + " / semana",
               area.x + pad, y, area.w - pad * 2, kBad);
    ctx.text("Mensal " + clubMoney(facilities.monthlyMaintenanceCost()) + "  ·  Custos mensais " +
                 clubMoney(facilities.totalMonthlyCost()),
             area.x + pad, y + 14, kTextDim, 11);
    y += 26;
    drawMetric(ctx, "Merchandise", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Commercial Sales", "—", area.x + pad, y, area.w - pad * 2, kTextDim);
    drawPreviousYear(ctx, clubMoney(0), area.x + pad, y + 16, area.w - pad * 2);
    y += 38;

    // Secoes do original: torcida, diretoria e precos de bilheteria.
    ctx.text("CLUB FANBASE", area.x + pad, y, kTextDim, 12);
    ctx.textRight(std::to_string(ctx.game->fanSupport().profile().loyalty) + "% lealdade",
                  area.x + area.w - pad, y, kText, 13);
    y += 22;
    ctx.text("BOARD CONFIDENCE", area.x + pad, y, kTextDim, 12);
    ctx.textRight(std::to_string(ctx.game->board().confidence()) + "%",
                  area.x + area.w - pad, y, kText, 13);
    y += 22;
    ctx.text("TICKET PRICES", area.x + pad, y, kTextDim, 12);
    ctx.textRight(clubMoney(facilities.averageTicketPrice()) + " / ingresso",
                  area.x + area.w - pad, y, kText, 13);
    y += 25;
    // Secao de assistencias do original: total do ano corrente e comparativo
    // com o ano anterior (0 na 1a temporada).
    drawMetric(ctx, "Total Attendances", "0", area.x + pad, y, area.w - pad * 2, kText);
    drawPreviousYear(ctx, "0", area.x + pad, y + 16, area.w - pad * 2);
    y += 34;
    drawMetric(ctx, "Season Ticket Sales", clubMoney(snapshot.ticketRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 21;
    drawMetric(ctx, "Matchday Ticket Demand", std::to_string(facilities.stadiumCapacity()),
               area.x + pad, y, area.w - pad * 2, kText);
    y += 25;

    ctx.text("Wages to Income", area.x + pad, y, kTextDim, 12);
    ctx.textRight(fairPlay, area.x + area.w - pad, y, kText, 13);
    y += 22;
    drawMetric(ctx, "Wage Budget Remaining",
               clubMoney(std::max(0L, snapshot.wageBudget - snapshot.wageBill)),
               area.x + pad, y, area.w - pad * 2, kGood);
    y += 25;

    const std::string alert = ctx.game->financialAlert();
    if (!alert.empty()) {
        ctx.text(alert, area.x + pad, y, kBad, 13);
        y += 22;
    }

    const auto activeSponsors = ctx.game->sponsorship().activeSponsors();
    for (std::size_t i = 0; i < activeSponsors.size() && y + 20 <= area.y + area.h; ++i) {
        ctx.text(activeSponsors[i].sponsorName, area.x + pad, y, kTextDim, 12);
        ctx.textRight(clubMoney(activeSponsors[i].weeklyValue) + "/sem", area.x + area.w - pad, y,
                      kGood, 12);
        y += 19;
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
    shellvis::drawPanel(ctx, area);
    ctx.textBold("BUDGETS", area.x + 44, area.y + 10, kText, 20);
    drawIcon(ctx, "sprites/newwagebud-icon.png", area.x + 12, area.y + 8, 28);

    const int pad = 14;
    const int navY = area.y + 42;
    const int navW = (area.w - pad * 3) / 2;
    shellvis::drawButton(ctx, {area.x + pad, navY, navW, 30}, "THE BOARD", false);
    shellvis::drawButton(ctx, {area.x + pad * 2 + navW, navY, navW, 30}, "RAISE FINANCE", false);

    int y = navY + 40;
    drawSectionHeader(ctx, "TOTAL ANNUAL BUDGET", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "Available Funds", clubMoney(snapshot.balance), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 22;

    drawSectionHeader(ctx, "ACTUAL COSTS", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "Player Wages", clubMoney(snapshot.wageSpend), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 20;
    drawMetric(ctx, "Staff Wages", clubMoney(ctx.game->clubStaff().payrollTotal()), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 20;
    drawMetric(ctx, "Wage PW", clubMoney(snapshot.wageBill / 52), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 20;
    drawMetric(ctx, "Annual Wages", clubMoney(snapshot.wageBill), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 20;
    drawMetric(ctx, "Annual Bonus", clubMoney(snapshot.bonusRevenue), area.x + pad, y,
               area.w - pad * 2, kGood);
    y += 26;

    drawSectionHeader(ctx, "PROJECTED ANNUAL WAGES", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "Projected Annual Costs", clubMoney(snapshot.wageBill), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 26;

    const long fundsSpent = snapshot.transferSpend + snapshot.maintenanceSpend + snapshot.wageSpend;
    drawSectionHeader(ctx, "FUNDS SPENT", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "PROJECTED ANNUAL COSTS", clubMoney(fundsSpent), area.x + pad, y,
               area.w - pad * 2, fundsSpent > snapshot.balance ? kBad : kText);
    y += 26;

    drawSectionHeader(ctx, "FINANCIAL BUDGETS", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "Wage Budget", clubMoney(snapshot.wageBudget), area.x + pad, y,
               area.w - pad * 2, kText);
    y += 20;
    drawMetric(ctx, "Available Funds", clubMoney(std::max(0L, snapshot.balance - snapshot.wageBill)),
               area.x + pad, y, area.w - pad * 2, kGood);
    y += 26;

    drawSectionHeader(ctx, "YEAR END PROJECTIONS", area.x + pad, y, area.w - pad * 2);
    y += 27;
    drawMetric(ctx, "YOUR WAGE PER MONTH", clubMoney(snapshot.wageBill / 12), area.x + pad, y,
               area.w - pad * 2, kText);

    const long surplus = snapshot.balance;
    if (y + 28 <= area.y + area.h) {
        y += 22;
        drawMetric(ctx, "Surplus Shortage", clubMoney(surplus), area.x + pad, y,
                   area.w - pad * 2, surplus >= 0 ? kGood : kBad);
        y += 26;
    }

    // Instalações do clube: nível, condição e upgrade da instalação selecionada.
    const auto& facilities = ctx.game->facilities();
    const auto& facilityList = facilities.facilities();
    if (!facilityList.empty() && y + 60 <= area.y + area.h) {
        drawSectionHeader(ctx, "CLUB FACILITIES", area.x + pad, y, area.w - pad * 2);
        const int selectedIndex = std::clamp(ctx.selected("finance.facility"), 0,
                                             static_cast<int>(facilityList.size()) - 1);
        const fcm::Facility& selected = facilityList[static_cast<std::size_t>(selectedIndex)];
        const long upgradeCost = facilities.upgradeCost(selected.id, 1);
        const SDL_Rect upgradeRect{area.x + area.w - pad - 190, y - 4, 190, 26};
        shellvis::drawButton(ctx, upgradeRect,
                             upgradeCost > 0 ? "UPGRADE " + clubMoney(upgradeCost) : "UPGRADE",
                             hovered(upgradeRect));
        ctx.addButton(UiButton{upgradeRect, "Melhorar " + selected.name, "options.cmd",
                                "fcm26.fin.upgrade", -1, hovered(upgradeRect)});
        y += 27;

        const int columns = 4;
        const int cellWidth = (area.w - pad * 2) / columns;
        for (std::size_t i = 0; i < facilityList.size(); ++i) {
            const fcm::Facility& facility = facilityList[i];
            const int column = static_cast<int>(i % columns);
            const int row = static_cast<int>(i / columns);
            const int x = area.x + pad + column * cellWidth;
            const int rowY = y + row * 18;
            const SDL_Rect cell{x, rowY - 2, cellWidth - 6, 18};
            const bool isSelected = static_cast<int>(i) == selectedIndex;
            if (isSelected) ctx.selectionBar(cell);
            ctx.text(ellipsize(ctx, facility.name, cellWidth - 74, 11), x + 4, rowY,
                     isSelected ? kAccent : kText, 11);
            ctx.textRight("Lv " + std::to_string(facility.level) + " · " +
                              std::to_string(facility.condition) + "%",
                          x + cellWidth - 12, rowY, kTextDim, 11);
            ctx.addButton(UiButton{cell, facility.name, "options.cmd",
                                    "fcm26.fin.select." + std::to_string(i), -1, hovered(cell)});
        }
        y += ((static_cast<int>(facilityList.size()) + columns - 1) / columns) * 18;
        ctx.text("Condicao das instalacoes e custos de manutencao em Facilities Upkeep.", area.x + pad,
                 y, kTextDim, 11);
    }
}

} // namespace

void drawFinanceScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    applyFinanceCommands(ctx, takeFinanceCommands(ctx));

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
