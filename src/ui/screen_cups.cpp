#include <algorithm>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace {

constexpr int kHeaderHeight = 58;
constexpr int kTabsHeight = 68;
constexpr int kSummaryHeight = 92;
constexpr int kLineHeight = 22;

const char* cupIcon(int index) {
    switch (index) {
    case 0: return "sprites/EuroChampCupF.png";
    case 1: return "sprites/LeagueCupF.png";
    default: return "sprites/FACupF.png";
    }
}

const char* cupTrophy(int index) {
    switch (index) {
    case 0: return "sprites/Trophy_UefaChampions.png";
    case 1: return "sprites/Trophy_Europa.png";
    default: return "sprites/Trophy_CopaDelRay.png";
    }
}

void drawSpriteIfReady(UiContext& ctx, const char* path, const SDL_Rect& rect) {
    if (ctx.spriteReady(path)) ctx.sprite(path, rect.x, rect.y, rect.w, rect.h);
}

UiButton makeButton(const SDL_Rect& rect, const std::string& label, const char* action,
                    const std::string& argument) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    return button;
}

bool startsWith(const std::string& value, const char* prefix) {
    return value.rfind(prefix, 0) == 0;
}

} // namespace

void drawCupsScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto& cups = ctx.game->cups();
    if (cups.empty()) {
        ctx.text("Copas", area.x + 18, area.y + 18, kAccent, 18);
        return;
    }

    const int selected = std::clamp(ctx.selected("cups"), 0, static_cast<int>(cups.size()) - 1);
    const auto& cup = cups[static_cast<std::size_t>(selected)];

    drawSpriteIfReady(ctx, "sprites/gradientheader.png",
                      SDL_Rect{area.x, area.y, area.w, kHeaderHeight});

    const SDL_Rect backRect{area.x + 12, area.y + 9, 92, 40};
    ctx.button(backRect, "Back", false);
    ctx.addButton(makeButton(backRect, "Back", "tab", "main"));
    drawSpriteIfReady(ctx, "sprites/previous_icon.png",
                      SDL_Rect{backRect.x + 5, backRect.y + 9, 22, 22});

    const SDL_Rect shareRect{area.x + area.w - 58, area.y + 6, 46, 46};
    drawSpriteIfReady(ctx, "sprites/Square_3_.png", shareRect);
    drawSpriteIfReady(ctx, "sprites/Shareic.png",
                      SDL_Rect{shareRect.x + 7, shareRect.y + 7, 32, 32});
    ctx.addButton(makeButton(shareRect, "Share", "share", "cups"));

    const int tabsY = area.y + kHeaderHeight;
    const int tabWidth = area.w / 3;
    for (int i = 0; i < static_cast<int>(cups.size()); ++i) {
        SDL_Rect tab{area.x + i * tabWidth, tabsY, tabWidth, kTabsHeight};
        if (i == selected) ctx.selectionBar(tab);
        drawSpriteIfReady(ctx, cupIcon(i), SDL_Rect{tab.x + 16, tab.y + 8, 52, 52});
        ctx.textBold(cups[static_cast<std::size_t>(i)].name, tab.x + 78, tab.y + 19,
                     i == selected ? kAccent : kText, 14);
        ctx.addButton(makeButton(tab, cups[static_cast<std::size_t>(i)].name,
                                 "cup-select", std::to_string(i)));
    }

    const SDL_Rect summary{area.x + 18, tabsY + kTabsHeight + 8, area.w - 36, kSummaryHeight};
    ctx.panel(summary, kPanel, kPanelBorder);
    drawSpriteIfReady(ctx, "sprites/header_main_-_frame_256px.png", summary);
    drawSpriteIfReady(ctx, cupTrophy(selected), SDL_Rect{summary.x + 10, summary.y + 4, 78, 78});
    ctx.textBold(cup.name, summary.x + 100, summary.y + 13, kText, 18);

    const std::vector<std::string> lines = ctx.game->cupStandings(selected);
    if (!lines.empty()) ctx.text(lines.front(), summary.x + 100, summary.y + 41, kTextDim, 14);

    const SDL_Rect playRect{summary.x + summary.w - 112, summary.y + 22, 94, 44};
    ctx.button(playRect, "Jogar", false);
    ctx.addButton(makeButton(playRect, "Jogar", "cup", std::to_string(selected)));

    const SDL_Rect content{area.x + 18, summary.y + summary.h + 10, area.w - 36,
                           area.y + area.h - (summary.y + summary.h + 10) - 16};
    ctx.panel(content, kPanel, kPanelBorder);

    const int visible = std::max(1, (content.h - 18) / kLineHeight);
    const int maxOffset = std::max(0, static_cast<int>(lines.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("cups"), 0, maxOffset);
    ctx.setScrollOffset("cups", offset);

    int y = content.y + 8 - offset * kLineHeight;
    for (std::size_t i = static_cast<std::size_t>(offset); i < lines.size(); ++i) {
        if (y >= content.y + content.h - 4) break;
        if (y + kLineHeight >= content.y) {
            const std::string& line = lines[i];
            Color color = kText;
            int x = content.x + 18;
            int size = 14;
            bool bold = false;

            if (i == 0) {
                color = kTextDim;
            } else if (startsWith(line, "Seu clube")) {
                color = kAccent;
                bold = true;
            } else if (startsWith(line, "Grupo ") || startsWith(line, "Mata-mate:") ||
                       startsWith(line, "Classificados")) {
                color = kAccent;
                bold = true;
            } else if (startsWith(line, "Campeão:")) {
                color = kGood;
                bold = true;
            } else if (line.rfind("  ", 0) == 0) {
                color = kTextDim;
                x += 18;
            }

            if (bold) ctx.textBold(line, x, y, color, size);
            else ctx.text(line, x, y, color, size);
        }
        y += kLineHeight;
    }

    ctx.scrollbar(content, offset, static_cast<int>(lines.size()), visible);
}

} // namespace fcm::ui
