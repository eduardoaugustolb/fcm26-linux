// Tela de elenco técnico e academia do clube.

#include <algorithm>
#include <cstddef>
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
constexpr const char* kStaffCommandPrefix = "settings.option.fcm26.staff.";

struct StaffCommand {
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

std::string staffMoney(long value) {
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

Color ratingColor(int rating) {
    if (rating >= 70) return kGood;
    if (rating < 40) return kBad;
    return kText;
}

void drawBackButton(UiContext& ctx, const SDL_Rect& rect) {
    shellvis::drawButton(ctx, rect, "", false);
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

std::vector<StaffCommand> takeStaffCommands(UiContext& ctx) {
    std::vector<StaffCommand> commands;
    for (auto& entry : ctx.selection) {
        if (entry.second == 0) continue;
        if (entry.first.rfind(kStaffCommandPrefix, 0) != 0) continue;
        entry.second = 0;
        const std::string tail = entry.first.substr(std::string(kStaffCommandPrefix).size());
        StaffCommand command;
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

void hireCandidate(UiContext& ctx, int staffId) {
    const auto& manager = ctx.game->clubStaff();
    const fcm::ClubStaffCandidate* candidate = manager.candidate(staffId);
    if (candidate == nullptr) {
        ctx.status = "Candidato não encontrado.";
        return;
    }
    const fcm::StaffPost post = candidate->suggestedPost;
    if (!candidate->available) {
        ctx.status = candidate->name + " não está disponível para contratação.";
        return;
    }
    if (manager.staffCount(post) >= fcm::staffPostCapacity(post)) {
        ctx.status = std::string("Não há vaga no posto de ") + fcm::staffPostName(post) + ".";
        return;
    }
    const long fee = manager.signingOnFeeFor(post, candidate->skill);
    if (fee > manager.budget()) {
        ctx.status = "Verba insuficiente: taxa de contratacao de " + staffMoney(fee) +
                     " (orçamento da comissão " + staffMoney(manager.budget()) + ").";
        return;
    }
    const long salary = manager.expectedSalaryFor(post, candidate->skill);
    if (!ctx.game->hireStaff(staffId, post)) {
        ctx.status = "Não foi possível contratar " + candidate->name + ".";
        return;
    }
    ctx.status = candidate->name + " contratado como " + fcm::staffPostName(post) + " (salário anual " +
                 staffMoney(salary) + ").";
}

void dismissMember(UiContext& ctx, int staffId) {
    const auto& manager = ctx.game->clubStaff();
    const fcm::ClubStaffMember* member = manager.findStaff(staffId);
    const std::string name = member != nullptr ? member->name : std::string("tecnico");
    if (!ctx.game->dismissStaff(staffId)) {
        ctx.status = "Não foi possível dispensar " + name + ".";
        return;
    }
    ctx.status = name + " dispensado.";
}

void applyStaffCommands(UiContext& ctx, const std::vector<StaffCommand>& commands) {
    for (const StaffCommand& command : commands) {
        if (command.verb == "select") {
            ctx.setSelected("staff.member", command.id);
            ctx.status = "Membro selecionado.";
        } else if (command.verb == "view") {
            const int view = ctx.selected("staff.view") == 0 ? 1 : 0;
            ctx.setSelected("staff.view", view);
            ctx.setSelected("staff.page", 0);
            ctx.status = view == 1 ? "Lista de candidatos disponíveis." : "Comissão técnica.";
        } else if (command.verb == "page") {
            const int page = std::max(0, ctx.selected("staff.page") + command.id);
            ctx.setSelected("staff.page", page);
            ctx.status = "Página " + std::to_string(page + 1) + " dos candidatos.";
        } else if (command.verb == "hire") {
            hireCandidate(ctx, command.id);
        } else if (command.verb == "dismiss") {
            dismissMember(ctx, command.id);
        }
    }
}

} // namespace

void drawStaffScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const auto& league = ctx.game->league();
    if (league.empty()) return;

    applyStaffCommands(ctx, takeStaffCommands(ctx));

    const int gap = 12;
    const int academyWidth = std::min(460, std::max(360, area.w / 3));
    const int staffWidth = area.w - academyWidth - gap * 3;
    const SDL_Rect staffPanel{area.x + gap, area.y + gap, staffWidth, area.h - gap * 2};
    const SDL_Rect academyPanel{staffPanel.x + staffPanel.w + gap, staffPanel.y, academyWidth,
                                staffPanel.h};

    shellvis::drawPanel(ctx, staffPanel);
    shellvis::drawPanel(ctx, academyPanel);

    const int userIndex = std::clamp(ctx.game->userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& userClub = league[static_cast<std::size_t>(userIndex)];
    const auto& manager = ctx.game->clubStaff();

    // Cabeçalho KEY STAFF do original: clube, cargo-chave, avatar e avaliação.
    // No capture original o clube do usuário era "Ipswich Town"; aqui o nome
    // vem sempre do elenco real (game.league()).
    SDL_Rect staffHeader{staffPanel.x + 10, staffPanel.y + 8, staffPanel.w - 20, 84};
    ctx.textBold("COMISSÃO PRINCIPAL", staffHeader.x + 58, staffHeader.y + 4, kText, 18);
    ctx.text(userClub.name, staffHeader.x + 58, staffHeader.y + 30, kAccent, 16);
    ctx.kitStrip(staffHeader.x + 8, staffHeader.y + 40, 42, 16, userClub.kitColors);
    if (ctx.spriteReady("sprites/Staff2_Icon.png")) {
        ctx.sprite("sprites/Staff2_Icon.png", staffHeader.x + 4, staffHeader.y + 2, 48, 48);
    }
    if (ctx.spriteReady("sprites/CoachingBadge2.png")) {
        ctx.sprite("sprites/CoachingBadge2.png", staffHeader.x + staffHeader.w - 214,
                   staffHeader.y + 30, 36, 36);
    }

    const fcm::ClubStaffMember* managerMember = nullptr;
    for (const fcm::ClubStaffMember& member : manager.staff()) {
        if (member.post == fcm::StaffPost::Manager) {
            managerMember = &member;
            break;
        }
    }
    const fcm::StaffMember* userHeadCoach = fcm::headCoach(ctx.game->staff(), userClub.id);
    if (ctx.spriteReady("sprites/Male_Avatar_Coach_001.png")) {
        ctx.sprite("sprites/Male_Avatar_Coach_001.png", staffHeader.x + staffHeader.w - 164,
                   staffHeader.y + 26, 44, 44);
    }
    const std::string headCoachName = managerMember != nullptr
                                          ? managerMember->name
                                          : (userHeadCoach != nullptr ? userHeadCoach->name : "—");
    const int headCoachRating = managerMember != nullptr ? managerMember->skill * 5
                                                        : (userHeadCoach != nullptr ? userHeadCoach->skill : 0);
    ctx.text(headCoachName, staffHeader.x + 140, staffHeader.y + 44, kText, 15);
    if (managerMember != nullptr || userHeadCoach != nullptr) {
        const std::string postLabel = managerMember != nullptr
                                          ? std::string(fcm::staffPostName(managerMember->post))
                                          : std::string("Treinador");
        ctx.text(postLabel, staffHeader.x + 140, staffHeader.y + 64, kTextDim, 12);
        ctx.textRight(std::to_string(headCoachRating), staffHeader.x + 340, staffHeader.y + 42,
                      ratingColor(headCoachRating), 22);
        ctx.textRight("Nota", staffHeader.x + 340, staffHeader.y + 68, kTextDim, 11);
    }
    // Colunas do card KEY STAFF do original: folha salarial total e moral da
    // comissão (valores reais de game.clubStaff()).
    ctx.textBold("Folha salarial", staffHeader.x + 420, staffHeader.y + 16, kTextDim, 12);
    ctx.textBold(staffMoney(manager.payrollTotal()), staffHeader.x + 420, staffHeader.y + 36,
                 kText, 15);
    ctx.textBold("Moral", staffHeader.x + 580, staffHeader.y + 16, kTextDim, 12);
    ctx.textBold(std::to_string(manager.averageSatisfaction()), staffHeader.x + 580,
                 staffHeader.y + 36, kText, 15);

    drawBackButton(ctx, SDL_Rect{staffHeader.x + staffHeader.w - 44, staffHeader.y, 40, 40});

    const int rowHeight = 25;
    const int listTop = staffPanel.y + 112;
    const int listBottom = staffPanel.y + staffPanel.h - 92;
    const int visible = std::max(1, (listBottom - listTop) / rowHeight);
    const bool hiringMode = ctx.selected("staff.view") == 1;
    int candidatePageCount = 1;

    if (!hiringMode) {
        // Comissão técnica do clube: nome, posto, habilidade, salário e contrato.
        const auto& members = manager.staff();
        const int selectedIndex = members.empty()
                                      ? -1
                                      : std::clamp(ctx.selected("staff.member"), 0,
                                                   static_cast<int>(members.size()) - 1);
        if (members.empty()) {
            ctx.text("Sem membros na comissão técnica.", staffPanel.x + 20, listTop + 4, kTextDim, 14);
        }
        for (int rowIndex = 0; rowIndex < static_cast<int>(members.size()) && rowIndex < visible;
             ++rowIndex) {
            const fcm::ClubStaffMember& member = members[static_cast<std::size_t>(rowIndex)];
            const int y = listTop + rowIndex * rowHeight;
            const SDL_Rect row{staffPanel.x + 8, y - 2, staffPanel.w - 16, rowHeight - 2};
            const bool isSelected = rowIndex == selectedIndex;
            if (isSelected) ctx.selectionBar(row);
            ctx.text(member.name, staffPanel.x + 20, y, isSelected ? kAccent : kText, 14);
            ctx.text(fcm::staffPostName(member.post), staffPanel.x + 260, y, kTextDim, 12);
            const std::string contract = member.contractEndSeason > 0
                                             ? "Contrato até S" + std::to_string(member.contractEndSeason)
                                             : std::string("Contrato N/A");
            ctx.text(contract, staffPanel.x + 440, y, kTextDim, 11);
            ctx.text("Satisfação " + std::to_string(member.satisfaction) + "%", staffPanel.x + 580, y,
                     kTextDim, 11);
            ctx.textRight(std::to_string(member.skill * 5), staffPanel.x + staffPanel.w - 130, y,
                          ratingColor(member.skill * 5), 14);
            ctx.textRight(staffMoney(member.salaryAnnual), staffPanel.x + staffPanel.w - 20, y, kText,
                          13);
            ctx.addButton(UiButton{row, member.name, "options.cmd",
                                    "fcm26.staff.select." + std::to_string(rowIndex), -1,
                                    hovered(row)});
        }
    } else {
        // Mercado de técnicos: candidatos disponíveis com posto sugerido.
        std::vector<fcm::ClubStaffCandidate> candidates = manager.availableCandidates();
        // Candidatos com vaga no posto sugerido vêm primeiro: assim o botão
        // HIRE da lista tem maior chance de concluir a contratação.
        const auto hasRoom = [&manager](fcm::StaffPost post) {
            return manager.staffCount(post) < fcm::staffPostCapacity(post);
        };
        std::sort(candidates.begin(), candidates.end(),
                  [&hasRoom](const fcm::ClubStaffCandidate& left,
                             const fcm::ClubStaffCandidate& right) {
                      const bool leftRoom = hasRoom(left.suggestedPost);
                      const bool rightRoom = hasRoom(right.suggestedPost);
                      if (leftRoom != rightRoom) return leftRoom;
                      if (left.skill != right.skill) return left.skill > right.skill;
                      return left.name < right.name;
                  });
        const int pageCount = std::max(1, (static_cast<int>(candidates.size()) + visible - 1) / visible);
        candidatePageCount = pageCount;
        const int page = std::clamp(ctx.selected("staff.page"), 0, pageCount - 1);
        ctx.setSelected("staff.page", page);
        const int first = page * visible;
        for (int rowIndex = 0; rowIndex < visible; ++rowIndex) {
            const int index = first + rowIndex;
            if (index >= static_cast<int>(candidates.size())) break;
            const fcm::ClubStaffCandidate& candidate = candidates[static_cast<std::size_t>(index)];
            const int y = listTop + rowIndex * rowHeight;
            ctx.text(candidate.name, staffPanel.x + 20, y, kText, 14);
            const std::string candidateContract =
                candidate.contractYear > 0 ? std::to_string(candidate.contractYear)
                                           : std::string("N/A");
            ctx.text(ellipsize(ctx, std::string(fcm::staffPostName(candidate.suggestedPost)) +
                                         "  |  " + candidateContract, 175, 12),
                     staffPanel.x + 250, y, kAccent, 12);
            ctx.text(ellipsize(ctx, fcm::staffPostEffect(candidate.suggestedPost), 250, 11),
                     staffPanel.x + 430, y, kTextDim, 11);
            ctx.textRight(std::to_string(candidate.rawSkill), staffPanel.x + staffPanel.w - 190, y,
                          ratingColor(candidate.rawSkill), 14);
            ctx.textRight(staffMoney(manager.expectedSalaryFor(candidate.suggestedPost,
                                                                candidate.skill)),
                          staffPanel.x + staffPanel.w - 110, y, kTextDim, 12);
            const SDL_Rect hireRect{staffPanel.x + staffPanel.w - 100, y - 3, 92, 22};
            shellvis::drawButton(ctx, hireRect, "HIRE", hovered(hireRect));
            ctx.addButton(UiButton{hireRect, "HIRE " + candidate.name, "options.cmd",
                                    "fcm26.staff.hire." + std::to_string(candidate.id), -1,
                                    hovered(hireRect)});
        }
    }

    // Folha salarial da comissão e avisos do módulo de comissão técnica.
    const long payroll = manager.payrollTotal();
    const bool withinBudget = manager.payrollWithinBudget();
    ctx.text("Folha da comissão: " + staffMoney(payroll) + "/ano", staffPanel.x + 14,
             staffPanel.y + staffPanel.h - 88, withinBudget ? kGood : kBad, 13);
    ctx.text(withinBudget ? "Dentro do orçamento salarial" : "Acima do orçamento salarial",
             staffPanel.x + 14, staffPanel.y + staffPanel.h - 70, kTextDim, 11);
    const auto warnings = manager.warnings();
    if (!warnings.empty()) {
        ctx.text(ellipsize(ctx, warnings.front(), staffPanel.w - 220, 11),
                 staffPanel.x + 250, staffPanel.y + staffPanel.h - 70, kBad, 11);
    }

    // Botões compactos: contratação, dispensa e paginação dos candidatos.
    const int buttonY = staffPanel.y + staffPanel.h - 52;
    const int buttonH = 32;
    if (hiringMode) {
        const SDL_Rect prevRect{staffPanel.x + 14, buttonY, 72, buttonH};
        shellvis::drawButton(ctx, prevRect, "PREV", hovered(prevRect));
        ctx.addButton(UiButton{prevRect, "Página anterior", "options.cmd", "fcm26.staff.page.-1", -1,
                                hovered(prevRect)});
        const SDL_Rect nextRect{staffPanel.x + 92, buttonY, 72, buttonH};
        shellvis::drawButton(ctx, nextRect, "NEXT", hovered(nextRect));
        ctx.addButton(UiButton{nextRect, "Próxima página", "options.cmd", "fcm26.staff.page.1", -1,
                                hovered(nextRect)});
        ctx.text("Página " + std::to_string(ctx.selected("staff.page") + 1) + "/" +
                     std::to_string(candidatePageCount),
                 staffPanel.x + 176, buttonY + 8, kTextDim, 12);
        const SDL_Rect backRect{staffPanel.x + staffPanel.w - 142, buttonY, 132, buttonH};
        shellvis::drawButton(ctx, backRect, "BACK TO STAFF", hovered(backRect));
        ctx.addButton(UiButton{backRect, "Voltar para a comissão", "options.cmd", "fcm26.staff.view", -1,
                                hovered(backRect)});
    } else {
        const auto& members = manager.staff();
        const int selectedIndex = members.empty()
                                      ? -1
                                      : std::clamp(ctx.selected("staff.member"), 0,
                                                   static_cast<int>(members.size()) - 1);
        const SDL_Rect dismissRect{staffPanel.x + 14, buttonY, 116, buttonH};
        const bool canDismiss = selectedIndex >= 0;
        shellvis::drawButton(ctx, dismissRect, "DISMISS", hovered(dismissRect) && canDismiss);
        if (canDismiss) {
            const fcm::ClubStaffMember& member = members[static_cast<std::size_t>(selectedIndex)];
            ctx.addButton(UiButton{dismissRect, "Dispensar " + member.name, "options.cmd",
                                    "fcm26.staff.dismiss." + std::to_string(member.id), -1,
                                    hovered(dismissRect)});
        }
        const SDL_Rect hireRect{staffPanel.x + staffPanel.w - 142, buttonY, 132, buttonH};
        shellvis::drawButton(ctx, hireRect, "HIRE STAFF", hovered(hireRect));
        ctx.addButton(UiButton{hireRect, "Contratar membro", "options.cmd", "fcm26.staff.view", -1,
                                hovered(hireRect)});
    }

    // Cabeçalho ACADEMY do prefab Youth Team - Academy.
    SDL_Rect academyHeader{academyPanel.x + 10, academyPanel.y + 8, academyPanel.w - 20, 82};
    if (ctx.spriteReady("sprites/AcademyIcon.png")) {
        ctx.sprite("sprites/AcademyIcon.png", academyHeader.x + 4, academyHeader.y + 4, 58, 58);
    }
    ctx.textBold("CENTRO DE FORMAÇÃO", academyHeader.x + 72, academyHeader.y + 4, kText, 22);
    ctx.text(userClub.name, academyHeader.x + 72, academyHeader.y + 34, kAccent, 15);
    ctx.kitStrip(academyHeader.x + 8, academyHeader.y + 52, 44, 14, userClub.kitColors);
    drawBackButton(ctx, SDL_Rect{academyHeader.x + academyHeader.w - 44, academyHeader.y, 40, 40});

    const int academyContentX = academyPanel.x + 14;
    const int academyContentW = academyPanel.w - 28;
    int academyY = academyPanel.y + 100;

    ctx.text("Tamanho máximo do elenco", academyContentX, academyY, kText, 14);
    if (ctx.spriteReady("sprites/Info_002_Icon.png")) {
        ctx.sprite("sprites/Info_002_Icon.png", academyPanel.x + academyPanel.w - 36, academyY - 2,
                   20, 20);
    }
    academyY += 22;
    ctx.text("Nível " + std::to_string(ctx.game->facilities().levelOf(fcm::FacilityId::Academy)) +
                 "  ·  Condição " +
                 std::to_string(ctx.game->facilities().conditionOf(fcm::FacilityId::Academy)) + "%",
             academyContentX, academyY, kTextDim, 12);
    academyY += 26;

    // Primeiro parágrafo original de AcademyInfo, apresentado no painel de informação.
    const std::string academyInfo =
        "O nível do centro de formação determina quantos jogadores são promovidos ao elenco de "
        "base a cada temporada e o tamanho máximo desse elenco.";
    SDL_Rect infoRect{academyContentX, academyY, academyContentW, 92};
    shellvis::drawPanel(ctx, infoRect);
    drawWrapped(ctx, academyInfo, SDL_Rect{infoRect.x + 10, infoRect.y + 10, infoRect.w - 20,
                                            infoRect.h - 20},
                kTextDim, 12, 4);
    academyY += 104;

    // O motor não possui elenco base/juvenil.
    ctx.textBold("Elenco de base", academyContentX, academyY, kText, 17);
    academyY += 28;
    const SDL_Rect emptyRect{academyContentX, academyY, academyContentW,
                             academyPanel.y + academyPanel.h - 62 - academyY};
    shellvis::drawPanel(ctx, emptyRect);
    if (ctx.spriteReady("sprites/AcademyIcon.png")) {
        ctx.sprite("sprites/AcademyIcon.png", emptyRect.x + (emptyRect.w - 54) / 2,
                   emptyRect.y + 24, 54, 54);
    }
    ctx.textBold("Vazio", emptyRect.x + (emptyRect.w - ctx.textWidth("Vazio", 18)) / 2,
                 emptyRect.y + 92, kTextDim, 18);
}

} // namespace fcm::ui
