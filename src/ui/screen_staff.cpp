// Tela de elenco técnico e academia do clube.

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {

namespace {

struct StaffRow {
    int clubIndex{};
    bool hasMember{};
    fcm::StaffMember member;
};

const char* roleName(fcm::StaffRole role) {
    switch (role) {
    case fcm::StaffRole::HeadCoach: return "Head Coach";
    case fcm::StaffRole::Assistant: return "Assistant Manager";
    case fcm::StaffRole::Scout: return "Scout";
    case fcm::StaffRole::Other: return "Other";
    }
    return "Other";
}

Color ratingColor(int rating) {
    if (rating >= 70) return kGood;
    if (rating < 40) return kBad;
    return kText;
}

void drawBackButton(UiContext& ctx, const SDL_Rect& rect) {
    ctx.button(rect, "", false);
    if (ctx.spriteReady("sprites/backarrow-normal.png")) {
        ctx.sprite("sprites/backarrow-normal.png", rect.x + 8, rect.y + 8, 24, 24);
    }
    UiButton button;
    button.rect = rect;
    button.label = "Back";
    button.action = "tab";
    button.argument = "main";
    ctx.addButton(button);
}

void drawWrapped(UiContext& ctx, const std::string& text, const SDL_Rect& rect, Color color,
                 int size, int maxLines) {
    std::string line;
    int y = rect.y;
    int lines = 0;
    std::size_t pos = 0;
    while (pos < text.size() && lines < maxLines) {
        const std::size_t space = text.find(' ', pos);
        const std::string word = text.substr(pos, space == std::string::npos ? space : space - pos);
        if (!line.empty() && ctx.textWidth(line + " " + word, size) > rect.w) {
            ctx.text(line, rect.x, y, color, size);
            ++lines;
            y += size + 4;
            line.clear();
            if (lines == maxLines) break;
        }
        if (!line.empty()) line += " ";
        line += word;
        if (space == std::string::npos) break;
        pos = space + 1;
    }
    if (!line.empty() && lines < maxLines) ctx.text(line, rect.x, y, color, size);
}

} // namespace

void drawStaffScreen(UiContext& ctx, const SDL_Rect& area) {
    const auto& league = ctx.game->league();
    if (league.empty()) return;

    const int gap = 12;
    const int academyWidth = std::min(460, std::max(360, area.w / 3));
    const int staffWidth = area.w - academyWidth - gap * 3;
    const SDL_Rect staffPanel{area.x + gap, area.y + gap, staffWidth, area.h - gap * 2};
    const SDL_Rect academyPanel{staffPanel.x + staffPanel.w + gap, staffPanel.y, academyWidth,
                                staffPanel.h};

    ctx.panel(staffPanel, kPanel, kPanelBorder);
    ctx.panel(academyPanel, kPanel, kPanelBorder);

    const int userIndex = std::clamp(ctx.game->userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& userClub = league[static_cast<std::size_t>(userIndex)];
    const auto& directory = ctx.game->staff();

    // Cabeçalho KEY STAFF do original: clube, cargo-chave, avatar e avaliação.
    SDL_Rect staffHeader{staffPanel.x + 10, staffPanel.y + 8, staffPanel.w - 20, 84};
    ctx.textBold("KEY STAFF", staffHeader.x + 58, staffHeader.y + 4, kText, 18);
    ctx.text(userClub.name, staffHeader.x + 58, staffHeader.y + 30, kAccent, 16);
    ctx.kitStrip(staffHeader.x + 8, staffHeader.y + 40, 42, 16, userClub.kitColors);
    if (ctx.spriteReady("sprites/Staff2_Icon.png")) {
        ctx.sprite("sprites/Staff2_Icon.png", staffHeader.x + 4, staffHeader.y + 2, 48, 48);
    }
    if (ctx.spriteReady("sprites/CoachingBadge2.png")) {
        ctx.sprite("sprites/CoachingBadge2.png", staffHeader.x + 62, staffHeader.y + 48, 54, 54);
    }

    const fcm::StaffMember* userHeadCoach = fcm::headCoach(directory, userClub.id);
    if (ctx.spriteReady("sprites/Male_Avatar_Coach_001.png")) {
        ctx.sprite("sprites/Male_Avatar_Coach_001.png", staffHeader.x + 76, staffHeader.y + 42, 54, 54);
    }
    ctx.text(userHeadCoach ? userHeadCoach->name : "—", staffHeader.x + 140, staffHeader.y + 44,
             kText, 15);
    if (userHeadCoach) {
        ctx.text(roleName(fcm::classifyStaffRole(userHeadCoach->role)), staffHeader.x + 140,
                 staffHeader.y + 64, kTextDim, 12);
        ctx.textRight(std::to_string(userHeadCoach->skill), staffHeader.x + 340,
                      staffHeader.y + 42, ratingColor(userHeadCoach->skill), 22);
        ctx.textRight("Rating", staffHeader.x + 340, staffHeader.y + 68, kTextDim, 11);
    }
    drawBackButton(ctx, SDL_Rect{staffHeader.x + staffHeader.w - 44, staffHeader.y, 40, 40});

    // Lista real de técnicos, agrupados pelos clubes da liga carregada.
    std::vector<StaffRow> rows;
    rows.reserve(league.size());
    for (int clubIndex = 0; clubIndex < static_cast<int>(league.size()); ++clubIndex) {
        const auto& club = league[static_cast<std::size_t>(clubIndex)];
        std::vector<fcm::StaffMember> members;
        auto found = directory.byClub.find(club.id);
        if (found != directory.byClub.end()) members = found->second;
        std::stable_sort(members.begin(), members.end(),
                         [](const fcm::StaffMember& left, const fcm::StaffMember& right) {
                             return left.role < right.role;
                         });
        if (members.empty()) {
            StaffRow row;
            row.clubIndex = clubIndex;
            rows.push_back(std::move(row));
        } else {
            for (fcm::StaffMember& member : members) {
                StaffRow row;
                row.clubIndex = clubIndex;
                row.hasMember = true;
                row.member = std::move(member);
                rows.push_back(std::move(row));
            }
        }
    }

    const int rowHeight = 25;
    const int listTop = staffPanel.y + 100;
    const int listBottom = staffPanel.y + staffPanel.h - 54;
    const int visible = std::max(1, (listBottom - listTop) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(rows.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("staff"), 0, maxOffset);
    ctx.setScrollOffset("staff", offset);

    for (int rowIndex = offset; rowIndex < static_cast<int>(rows.size()); ++rowIndex) {
        const int y = listTop + (rowIndex - offset) * rowHeight;
        if (y + rowHeight > listBottom) break;
        const StaffRow& row = rows[static_cast<std::size_t>(rowIndex)];
        const bool mine = row.clubIndex == userIndex;
        if (mine) {
            ctx.selectionBar(SDL_Rect{staffPanel.x + 8, y - 2, staffPanel.w - 16, rowHeight - 2});
        }
        const auto& club = league[static_cast<std::size_t>(row.clubIndex)];
        ctx.kitStrip(staffPanel.x + 14, y + 4, 28, 12, club.kitColors);
        ctx.text(club.name, staffPanel.x + 50, y, mine ? kAccent : kText, 14);
        if (row.hasMember) {
            ctx.text(row.member.name, staffPanel.x + 238, y, mine ? kText : kTextDim, 14);
            ctx.text(roleName(fcm::classifyStaffRole(row.member.role)), staffPanel.x + 238, y + 13,
                     kTextDim, 10);
            ctx.textRight(std::to_string(row.member.skill), staffPanel.x + staffPanel.w - 34, y,
                          ratingColor(row.member.skill), 15);
        } else {
            ctx.text("—", staffPanel.x + 238, y, kTextDim, 14);
        }
    }
    ctx.scrollbar(SDL_Rect{staffPanel.x, listTop - 44, staffPanel.w, listBottom - listTop + 44},
                  offset, static_cast<int>(rows.size()), visible);

    // HIRE STAFF exists in the observed original, but this engine has no staff-hire action.
    const SDL_Rect hireRect{staffPanel.x + staffPanel.w - 142, staffPanel.y + staffPanel.h - 46,
                            132, 36};
    ctx.button(hireRect, "HIRE STAFF", false, false);

    // Cabeçalho ACADEMY do prefab Youth Team - Academy.
    SDL_Rect academyHeader{academyPanel.x + 10, academyPanel.y + 8, academyPanel.w - 20, 82};
    if (ctx.spriteReady("sprites/AcademyIcon.png")) {
        ctx.sprite("sprites/AcademyIcon.png", academyHeader.x + 4, academyHeader.y + 4, 58, 58);
    }
    ctx.textBold("ACADEMY", academyHeader.x + 72, academyHeader.y + 4, kText, 22);
    ctx.text(userClub.name, academyHeader.x + 72, academyHeader.y + 34, kAccent, 15);
    ctx.kitStrip(academyHeader.x + 8, academyHeader.y + 52, 44, 14, userClub.kitColors);
    drawBackButton(ctx, SDL_Rect{academyHeader.x + academyHeader.w - 44, academyHeader.y, 40, 40});

    const int academyContentX = academyPanel.x + 14;
    const int academyContentW = academyPanel.w - 28;
    int academyY = academyPanel.y + 100;

    ctx.text("Max Squad Size {0}", academyContentX, academyY, kText, 14);
    if (ctx.spriteReady("sprites/Info_002_Icon.png")) {
        ctx.sprite("sprites/Info_002_Icon.png", academyPanel.x + academyPanel.w - 36, academyY - 2,
                   20, 20);
    }
    academyY += 28;

    // Primeiro parágrafo original de AcademyInfo, apresentado no painel de informação.
    const std::string academyInfo =
        "Your Academy Level will determine the amount of players that are produced through the "
        "academy to the Youth Team each year and the maximum size of your Youth Squad.";
    SDL_Rect infoRect{academyContentX, academyY, academyContentW, 92};
    ctx.panel(infoRect, kBar, kPanelBorder);
    drawWrapped(ctx, academyInfo, SDL_Rect{infoRect.x + 10, infoRect.y + 10, infoRect.w - 20,
                                            infoRect.h - 20},
                kTextDim, 12, 4);
    academyY += 104;

    // O motor não possui elenco base/juvenil nem nivel de Academia.
    ctx.textBold("Youth Squad", academyContentX, academyY, kText, 17);
    academyY += 28;
    const SDL_Rect emptyRect{academyContentX, academyY, academyContentW,
                             academyPanel.y + academyPanel.h - 62 - academyY};
    ctx.panel(emptyRect, kBar, kPanelBorder);
    if (ctx.spriteReady("sprites/AcademyIcon.png")) {
        ctx.sprite("sprites/AcademyIcon.png", emptyRect.x + (emptyRect.w - 54) / 2,
                   emptyRect.y + 24, 54, 54);
    }
    ctx.textBold("Empty", emptyRect.x + (emptyRect.w - ctx.textWidth("Empty", 18)) / 2,
                 emptyRect.y + 92, kTextDim, 18);
}

} // namespace fcm::ui
