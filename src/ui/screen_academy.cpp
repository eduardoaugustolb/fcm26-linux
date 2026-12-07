// Tela Academy: academia, base do clube e ficha do juvenil.

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace {

// Texto original em ingles observado na captura "Youth Team - Academy" (referencia):
// Your Academy Level will determine the amount of players that are produced through the academy to the Youth Team each year and the maximum size of your Youth Squad. Players spend 2 years in the Youth Team under a scholarship contract starting at 16 years old until they reach 18, when you need to either offer them a professional contract or they will leave at the end of that season. Each season new players from the academy are given scholarships and will join the Youth Team provided the maximum youth team size has not been reached. You can sign players from other academies to join your academy by hiring a Youth Scout and looking for academy talent via the scout assignments, provided you have space in the youth squad. Approaches may be made for your players in your Youth Team by other teams and these approaches are subject to the Elite Player Rules (EPR). Elite Player Rules (EPR) Under these rules any club from the top division in the league can approach and sign a youth player from another team without the approval of the players club provided that :- A) The club making the approach is in the top division in the league and the players club is not B) The club making the approach is in the top division and the players club is also in the top division but the approaching club has a higher youth level than the players club. If the Elite Player Rule applies then the approaching club will pay the required compensation and the player with join their club. If the EPR doesn't apply then the approaching club will offer compensation and the players club can reject the offer

// Descricao exibida no painel da academia, em portugues.
constexpr const char* kAcademyInfo =
    "O nível da sua academia determina quantos jogadores são produzidos pela academia para a "
    "equipe de base a cada ano e o tamanho máximo do elenco juvenil.\n\n"
    "Os jogadores passam 2 anos na equipe de base com um contrato de bolsa, começando aos 16 "
    "anos, até completarem 18 anos, quando você deve oferecer um contrato profissional ou eles "
    "deixarão o clube no fim da temporada.\n\n"
    "A cada temporada novos jogadores da academia recebem bolsas e entram na equipe de base "
    "desde que o tamanho máximo do elenco juvenil ainda não tenha sido atingido.\n\n"
    "Você pode contratar jogadores de outras academias para a sua academia contratando um "
    "olheiro da base e procurando talentos nas atribuições de olheiros, desde que haja espaço no "
    "elenco juvenil.\n\n"
    "Outros clubes podem fazer propostas para os jogadores da sua equipe de base e essas "
    "propostas seguem as Regras de Jogador Elite (EPR).\n\n"
    "Regras de Jogador Elite (EPR)\n\n"
    "Sob estas regras, qualquer clube da primeira divisão da liga pode abordar e contratar um "
    "jogador juvenil de outro time sem a aprovação do clube do jogador, desde que:\n\n"
    "A) O clube que faz a abordagem está na primeira divisão da liga e o clube do jogador não "
    "está\n\n"
    "B) O clube que faz a abordagem está na primeira divisão e o clube do jogador também está, mas "
    "o clube que faz a abordagem tem um nível de base maior que o do clube do jogador.\n\n"
    "Se a Regra do Jogador Elite se aplicar, o clube que fez a abordagem pagará a compensação "
    "exigida e o jogador passará a integrar o seu elenco.\n\n"
    "Se a EPR não se aplicar, o clube que fez a abordagem oferecerá uma compensação e o clube do "
    "jogador poderá recusar a proposta.";

Color specColor(const char* hex, Color fallback) {
    Color color{};
    return parseHexColor(hex, color) ? color : fallback;
}

void fillAlpha(SDL_Renderer* renderer, const SDL_Rect& rect, Color color, Uint8 alpha) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, alpha);
    SDL_RenderFillRect(renderer, &rect);
}

bool hovered(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void centeredText(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size, bool bold = false) {
    const int x = rect.x + (rect.w - ctx.textWidth(value, size)) / 2;
    const int y = rect.y + (rect.h - size) / 2;
    if (bold) {
        ctx.textBold(value, x, y, color, size);
    } else {
        ctx.text(value, x, y, color, size);
    }
}

std::string upperName(const std::string& value) {
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) { return static_cast<char>(std::toupper(character)); });
    const std::size_t space = result.find(' ');
    if (space != std::string::npos) result[space] = '.';
    return result;
}

const char* positionAbbreviation(fcm::PlayerPosition position) {
    switch (position) {
    case fcm::PlayerPosition::Goalkeeper: return "GK";
    case fcm::PlayerPosition::CenterBack: return "CB";
    case fcm::PlayerPosition::LeftBack: return "LB";
    case fcm::PlayerPosition::RightBack: return "RB";
    case fcm::PlayerPosition::CentralMid: return "CM";
    case fcm::PlayerPosition::DefensiveMid: return "DM";
    case fcm::PlayerPosition::OpenMid: return "CM";
    case fcm::PlayerPosition::RightWinger: return "RW";
    case fcm::PlayerPosition::OffensiveMid: return "CAM";
    case fcm::PlayerPosition::AttackingMid: return "CAM";
    case fcm::PlayerPosition::CenterForward: return "CF";
    case fcm::PlayerPosition::Striker: return "ST";
    }
    return "CM";
}

const char* positionEnglish(fcm::PlayerPosition position) {
    switch (position) {
    case fcm::PlayerPosition::Goalkeeper: return "Goalkeeper";
    case fcm::PlayerPosition::CenterBack: return "Defender";
    case fcm::PlayerPosition::LeftBack: return "Defender";
    case fcm::PlayerPosition::RightBack: return "Defender";
    case fcm::PlayerPosition::CentralMid: return "Midfielder";
    case fcm::PlayerPosition::DefensiveMid: return "Defensive Midfielder";
    case fcm::PlayerPosition::OpenMid: return "Midfielder";
    case fcm::PlayerPosition::RightWinger: return "Winger";
    case fcm::PlayerPosition::OffensiveMid: return "Attacking Midfielder";
    case fcm::PlayerPosition::AttackingMid: return "Attacking Midfielder";
    case fcm::PlayerPosition::CenterForward: return "Forward";
    case fcm::PlayerPosition::Striker: return "Striker";
    }
    return "Midfielder";
}

std::string personalityEnglish(const fcm::PlayerAttributes::Attributes& attributes) {
    if (attributes.professionalism >= 78) return "Professional";
    if (attributes.teamwork >= 76 && attributes.discipline >= 62) return "Leader";
    if (attributes.discipline >= 76 && attributes.professionalism >= 65) return "Team Player";
    if (attributes.ambition >= 78 && attributes.temperament <= 58) return "Explosive";
    if (attributes.temperament >= 78) return "Explosive";
    if (attributes.ambition >= 74) return "Ambitious";
    if (attributes.teamwork >= 70) return "Collaborator";
    return "Balanced";
}

std::vector<std::string> wrappedLines(UiContext& ctx, const std::string& text, int width,
                                      int size) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t newline = text.find('\n', start);
        const std::size_t end = newline == std::string::npos ? text.size() : newline;
        const std::string paragraph = text.substr(start, end - start);
        std::string line;
        std::size_t pos = 0;
        while (pos < paragraph.size()) {
            const std::size_t space = paragraph.find(' ', pos);
            const std::size_t wordEnd = space == std::string::npos ? paragraph.size() : space;
            const std::string word = paragraph.substr(pos, wordEnd - pos);
            if (!line.empty() && ctx.textWidth(line + " " + word, size) > width) {
                lines.push_back(line);
                line.clear();
            }
            if (!line.empty()) line += " ";
            line += word;
            if (space == std::string::npos) break;
            pos = space + 1;
        }
        if (!line.empty() || paragraph.empty()) lines.push_back(line);
        if (newline == std::string::npos) break;
        start = newline + 1;
    }
    return lines;
}

void drawSpriteLabelButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label) {
    if (ctx.spriteReady("sprites/Square_3_.png")) {
        ctx.sprite("sprites/Square_3_.png", rect.x, rect.y, rect.w, rect.h);
    } else {
        ctx.panel(rect, kPanelAlt, kPanelBorder);
    }
    centeredText(ctx, label, rect, specColor("#000000", kText), 14, true);
}

void drawTooltip(UiContext& ctx, const SDL_Rect& area) {
    const Color black = specColor("#000000", kText);
    const SDL_Rect tooltip{area.x + 70, area.y + 24, area.w - 140, area.h - 48};
    if (ctx.spriteReady("sprites/WhiteCard_512x512.png")) {
        ctx.sprite("sprites/WhiteCard_512x512.png", tooltip.x, tooltip.y, tooltip.w, tooltip.h);
    } else {
        ctx.panel(tooltip, specColor("#FFFFFF", kPanel), kPanelBorder);
    }

    const SDL_Rect clip{tooltip.x + 12, tooltip.y + 8, tooltip.w - 24, tooltip.h - 16};
    SDL_RenderSetClipRect(ctx.renderer, &clip);
    const std::vector<std::string> lines = wrappedLines(ctx, kAcademyInfo, clip.w, 13);
    int y = clip.y;
    for (const std::string& line : lines) {
        ctx.text(line, clip.x, y, black, 13);
        y += 17;
        if (y > clip.y + clip.h) break;
    }
    SDL_RenderSetClipRect(ctx.renderer, nullptr);
}

} // namespace

void drawAcademyScreen(UiContext& ctx, const SDL_Rect& area) {
    const Color white = specColor("#FFFFFF", kText);
    const Color black = specColor("#000000", kText);
    const Color blue = specColor("#008BD2", kAccent);
    const Color positionBlue = specColor("#1596E9", kAccent);

    const auto& league = ctx.game->league();
    if (league.empty()) return;
    const int userIndex = std::clamp(ctx.game->userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& club = league[static_cast<std::size_t>(userIndex)];
    const auto* academy = ctx.game->youth().academyFor(club.id);
    const std::vector<fcm::YouthPlayer> youth =
        ctx.game->youth().playersOf(club.id);

    const int margin = 24;
    const int headerHeight = 76;
    const int detailHeight = 176;
    const SDL_Rect header{area.x + margin, area.y + 8, area.w - margin * 2, headerHeight};
    ctx.panel(header, kBar, kPanelBorder);
    if (ctx.spriteReady("sprites/WhiteCard_Transparent90_.png")) {
        ctx.sprite("sprites/WhiteCard_Transparent90_.png", header.x, header.y, header.w,
                   header.h);
        fillAlpha(ctx.renderer, header, black, 210);
    }

    const SDL_Rect back{header.x, header.y, 64, header.h};
    ctx.button(back, "", hovered(back));
    if (ctx.spriteReady("sprites/backarrow-normal.png")) {
        ctx.sprite("sprites/backarrow-normal.png", back.x + 12, back.y + 12, 40, 40);
    }
    ctx.addButton(UiButton{back, "Back", "tab", "staff", -1, hovered(back)});

    ctx.kitStrip(header.x + 78, header.y + 15, 46, 14, club.kitColors);
    ctx.textBold(club.name, header.x + 78, header.y + 34, white, 16);
    centeredText(ctx, "ACADEMIA", header, white, 28, true);
    centeredText(ctx, "Tamanho máximo do elenco", SDL_Rect{header.x, header.y + 38, header.w, 28},
                 white, 18);
    centeredText(ctx, "Elenco juvenil: " + std::to_string(youth.size()) + " jogadores",
                 SDL_Rect{header.x, header.y + 58, header.w, 18},
                 specColor("#D6D6D6", kTextDim), 12);

    if (ctx.spriteReady("sprites/Badge7b.png")) {
        ctx.sprite("sprites/Badge7b.png", header.x + header.w - 92, header.y + 7, 60, 60);
    }
    if (ctx.spriteReady("sprites/Button_blank.png")) {
        ctx.sprite("sprites/Button_blank.png", header.x + header.w - 94, header.y + 6, 60, 60);
        fillAlpha(ctx.renderer, SDL_Rect{header.x + header.w - 94, header.y + 6, 60, 60},
                  specColor("#EE0000", kBad), 150);
    }
    if (academy) {
        const SDL_Rect ratingRect{header.x + header.w - 94, header.y + 6, 60, 60};
        centeredText(ctx, std::to_string(academy->quality), ratingRect, white, 40, true);
        ctx.addButton(UiButton{ratingRect, "Academy rating", "academy-info", "", -1,
                               hovered(ratingRect)});
    }

    const int specialistTop = header.y + header.h + 8;
    const SDL_Rect specialist{header.x + header.w - 286, specialistTop, 286, 46};
    if (ctx.spriteReady("sprites/button-small-grad-transparant.png")) {
        ctx.sprite("sprites/button-small-grad-transparant.png", specialist.x, specialist.y,
                   specialist.w, specialist.h);
    } else {
        ctx.panel(specialist, blue, kPanelBorder);
    }
    centeredText(ctx, "Specialist Training", specialist, white, 16, true);
    ctx.addButton(UiButton{specialist, "Specialist Training", "academy-specialist-training", "",
                           -1, hovered(specialist)});

    const int infoIconX = specialist.x - 34;
    const SDL_Rect infoIcon{infoIconX, specialist.y + 7, 28, 28};
    if (ctx.spriteReady("sprites/Info_002_Icon.png")) {
        ctx.sprite("sprites/Info_002_Icon.png", infoIcon.x, infoIcon.y, infoIcon.w, infoIcon.h);
    } else {
        ctx.button(infoIcon, "i", hovered(infoIcon));
    }
    ctx.addButton(UiButton{infoIcon, "Academy information", "academy-info", "", -1,
                           hovered(infoIcon)});

    const SDL_Rect detail{area.x + margin, area.y + area.h - detailHeight - 14,
                          area.w - margin * 2, detailHeight};
    const int listTop = specialist.y + specialist.h + 10;
    const int listBottom = detail.y - 10;
    const SDL_Rect viewport{area.x + margin, listTop, area.w - margin * 2,
                            std::max(70, listBottom - listTop)};
    if (ctx.spriteReady("sprites/Square_9_.png")) {
        ctx.sprite("sprites/Square_9_.png", viewport.x, viewport.y, viewport.w, viewport.h);
    } else {
        ctx.panel(viewport, white, kPanelBorder);
    }

    const int rowHeight = 42;
    const int visible = std::max(1, (viewport.h - 8) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(youth.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("academy"), 0, maxOffset);
    ctx.setScrollOffset("academy", offset);

    if (youth.empty()) {
        centeredText(ctx, "Empty", viewport, specColor("#839296", kTextDim), 20, true);
    } else {
        int selectedId = ctx.selected("academy.player");
        const bool selectionExists = std::any_of(
            youth.begin(), youth.end(), [selectedId](const fcm::YouthPlayer& player) {
                return static_cast<int>(player.id) == selectedId;
            });
        if (!selectionExists) {
            selectedId = youth.front().id;
            ctx.setSelected("academy.player", selectedId);
        }

        for (std::size_t index = static_cast<std::size_t>(offset); index < youth.size(); ++index) {
            const int rowIndex = static_cast<int>(index) - offset;
            const int y = viewport.y + 4 + rowIndex * rowHeight;
            if (y + rowHeight > viewport.y + viewport.h) break;
            const auto& player = youth[index];
            const SDL_Rect row{viewport.x + 6, y, viewport.w - 18, rowHeight - 3};
            const bool isSelected = static_cast<int>(player.id) == selectedId;
            const bool isHovered = hovered(row);
            ctx.button(row, "", isHovered);
            if (isSelected) ctx.selectionBar(row);

            ctx.textBold(upperName(player.name), row.x + 14, row.y + 5,
                         isSelected ? kAccent : black, 15);
            ctx.text(fcm::positionName(player.position), row.x + 285, row.y + 6,
                     isSelected ? kAccent : black, 13);
            ctx.text(std::to_string(player.age), row.x + 470, row.y + 6, black, 13);
            ctx.text(std::to_string(player.rating), row.x + 545, row.y + 6, black, 14);
            ctx.text(std::to_string(player.potential), row.x + 620, row.y + 6, black, 14);
            ctx.addButton(UiButton{row, player.name, "academy-select", std::to_string(player.id),
                                   player.id, isHovered});
        }
        ctx.scrollbar(viewport, offset, static_cast<int>(youth.size()), visible);
    }

    ctx.panel(detail, kBar, kPanelBorder);
    if (ctx.spriteReady("sprites/WhiteCard_Transparent90_.png")) {
        ctx.sprite("sprites/WhiteCard_Transparent90_.png", detail.x, detail.y, detail.w,
                   detail.h);
        fillAlpha(ctx.renderer, detail, black, 210);
    }

    const fcm::YouthPlayer* selected = nullptr;
    for (const auto& player : youth) {
        if (static_cast<int>(player.id) == ctx.selected("academy.player")) {
            selected = &player;
            break;
        }
    }

    if (!selected) {
        centeredText(ctx, "Empty", detail, specColor("#839296", kTextDim), 20, true);
    } else {
        const SDL_Rect positionBadge{detail.x + detail.w - 74, detail.y + 12, 50, 35};
        if (ctx.spriteReady("sprites/Square_7_.png")) {
            ctx.sprite("sprites/Square_7_.png", positionBadge.x, positionBadge.y,
                       positionBadge.w, positionBadge.h);
            fillAlpha(ctx.renderer, positionBadge, positionBlue, 235);
        } else {
            ctx.panel(positionBadge, positionBlue, kPanelBorder);
        }
        centeredText(ctx, positionAbbreviation(selected->finePosition), positionBadge, black, 20,
                     true);

        ctx.textBold(upperName(selected->name), detail.x + 16, detail.y + 8, white, 24);
        ctx.text(positionEnglish(selected->finePosition), detail.x + 285, detail.y + 12, white, 24);
        ctx.text(std::to_string(selected->age), detail.x + 16, detail.y + 48,
                 specColor("#D6D6D6", kTextDim), 14);
        ctx.text("Age", detail.x + 42, detail.y + 48, specColor("#D6D6D6", kTextDim), 14);
        ctx.text(std::to_string(selected->potential), detail.x + 100, detail.y + 48, white, 14);
        ctx.text("POT", detail.x + 140, detail.y + 48, specColor("#D6D6D6", kTextDim), 14);

        const fcm::PlayerAttributes::Attributes attributes =
            ctx.game->playerAttributes().attributesFor(selected->id, selected->rating,
                                                        selected->age);
        ctx.text("Personality", detail.x + 16, detail.y + 66,
                 specColor("#D6D6D6", kTextDim), 12);
        ctx.text(personalityEnglish(attributes), detail.x + 90, detail.y + 66, white, 12);
        ctx.text("Consistency", detail.x + 240, detail.y + 66,
                 specColor("#D6D6D6", kTextDim), 12);
        ctx.text(std::to_string(attributes.consistency), detail.x + 330, detail.y + 66, white, 12);

        const fcm::ScoutReport* report = nullptr;
        for (const auto& candidate : ctx.game->scouting().reports()) {
            if (candidate.playerName == selected->name) {
                report = &candidate;
                break;
            }
        }
        std::string ratingText =
            "This youth player is not mature enough to fully understand his abilities and future potential";
        if (report && !report->notes.empty()) ratingText = report->notes.front();
        ctx.text(ratingText, detail.x + 16, detail.y + 88, white, 12);

        const int buttonWidth = 170;
        const int buttonHeight = 42;
        const SDL_Rect fullProfile{detail.x + 16, detail.y + detail.h - buttonHeight - 12,
                                   buttonWidth, buttonHeight};
        const SDL_Rect offer{detail.x + 32 + buttonWidth, detail.y + detail.h - buttonHeight - 12,
                             buttonWidth, buttonHeight};
        const SDL_Rect promote{detail.x + 48 + buttonWidth * 2,
                               detail.y + detail.h - buttonHeight - 12, buttonWidth,
                               buttonHeight};
        drawSpriteLabelButton(ctx, fullProfile, "Full Profile");
        drawSpriteLabelButton(ctx, offer, "Offer 1 Year");
        drawSpriteLabelButton(ctx, promote, "Promote");
        ctx.addButton(UiButton{fullProfile, "Full Profile", "youth-profile",
                               std::to_string(selected->id), selected->id,
                               hovered(fullProfile)});
        ctx.addButton(UiButton{offer, "Offer 1 Year", "youth-offer",
                               std::to_string(selected->id), selected->id,
                               hovered(offer)});
        ctx.addButton(UiButton{promote, "Promote", "youth-promote",
                               std::to_string(selected->id), selected->id,
                               hovered(promote)});
    }

    if (ctx.selected("academy.info") != 0) {
        drawTooltip(ctx, area);
    }
}

} // namespace fcm::ui
