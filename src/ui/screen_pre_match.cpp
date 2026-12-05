// Tela pré-jogo: confronto, escalação no campo, reservas e ações da partida.

#include "screens.hpp"

#include "../matchprep.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_set>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
} // namespace shellvis

namespace {

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

constexpr Color kPitchBase{7, 25, 37};
constexpr Color kPitchLines{57, 79, 139};
constexpr Color kOppositionBlue{21, 52, 130};
constexpr Color kHeaderBlue{7, 122, 253};
constexpr Color kScoutBlue{58, 104, 209};
constexpr Color kDarkPanel{36, 33, 33};

// Textos observados no prefab original do pre-jogo.
constexpr const char* kEffectiveRatingTooltip = "The rating shown is the effective rating of the player with fitness,morale and other aspects considered, including the position he is playing";
constexpr const char* kManagerReportTemplate = "We believe {0} will line up in a {1} formation and like to play a {2} style of play. Recent form - {3}, with {4} scored and {5} conceded.";
constexpr const char* kYouthPlayerLabel = "Youth Player";

struct PreMatchLayout {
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

PreMatchLayout makeLayout(const SDL_Rect& area) {
    PreMatchLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const PreMatchLayout& layout,
                float x, float y, float w, float h) {
    if (ctx.spriteReady(path)) ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
}

void drawCentered(UiContext& ctx, const PreMatchLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int width = ctx.textWidth(value, layout.font(size));
    const int x = layout.x(centerX) - width / 2;
    if (bold) ctx.textBold(value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void addButton(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
               const std::string& label, const std::string& action, const std::string& argument) {
    UiButton button;
    button.rect = layout.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;
    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

// Quebra um texto longo em linhas, como o relatório do técnico no original.
void drawWrappedText(UiContext& ctx, const PreMatchLayout& layout, const std::string& text,
                     float x, float y, float width, Color color, int size, int maxLines) {
    std::string line;
    int lines = 0;
    std::size_t pos = 0;
    const int step = size + 3;
    while (pos < text.size() && lines < maxLines) {
        const std::size_t space = text.find(' ', pos);
        const std::string word = text.substr(pos, space == std::string::npos ? space : space - pos);
        if (!line.empty() &&
            ctx.textWidth(line + " " + word, layout.font(size)) > layout.length(width)) {
            ctx.text(line, layout.x(x), layout.y(y + static_cast<float>(lines) * step), color,
                     layout.font(size));
            ++lines;
            line.clear();
            if (lines == maxLines) break;
        }
        if (!line.empty()) line += " ";
        line += word;
        if (space == std::string::npos) break;
        pos = space + 1;
    }
    if (!line.empty() && lines < maxLines) {
        ctx.text(line, layout.x(x), layout.y(y + static_cast<float>(lines) * step), color,
                 layout.font(size));
    }
}

// Substitui os marcadores {0}..{5} do relatório do técnico pelos dados reais.
std::string formatManagerReport(const std::array<std::string, 6>& values) {
    std::string out = kManagerReportTemplate;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const std::string token = "{" + std::to_string(i) + "}";
        const std::size_t pos = out.find(token);
        if (pos != std::string::npos) out.replace(pos, token.size(), values[i]);
    }
    return out;
}

// Estilo de jogo deduzido do sistema provável observado pelo olheiro.
std::string playingStyle(const std::string& probableSystem) {
    if (probableSystem.rfind("5-", 0) == 0) return "Defensive";
    if (probableSystem.rfind("3-", 0) == 0 || probableSystem.rfind("4-3", 0) == 0) {
        return "Attacking";
    }
    return "Balanced";
}

// Rótulo da formação como no original ("4-3-3F"): o sufixo indica o setor
// mais numeroso do sistema (F = frente, D = defesa, M = meio).
std::string formationLabel(const fcm::Formation& formation) {
    int forwards = 0;
    int defenders = 0;
    int midfielders = 0;
    for (fcm::Position position : formation.slots) {
        if (position == fcm::Position::Forward) {
            ++forwards;
        } else if (position == fcm::Position::Defender) {
            ++defenders;
        } else if (position == fcm::Position::Midfielder) {
            ++midfielders;
        }
    }
    std::string suffix;
    if (forwards >= 3) suffix = "F";
    else if (defenders >= 5) suffix = "D";
    else if (midfielders >= 4) suffix = "M";
    return formation.name + suffix;
}

// --- Relatorio do adversario e plano de partida --------------------------
//
// O shell (sdl_main) so encaminha acoes conhecidas; por isso os controles
// desta tela usam a acao "messageSelect" com argumentos codificados e o
// estado viaja pela selecao "messages" (mesmo canal usado pela tela de
// mensagens, com faixas reservadas para o pre-jogo).

constexpr int kPrepCommandBase = 800000;
constexpr int kCmdToggleReport = kPrepCommandBase + 1;
constexpr int kCmdTogglePlan = kPrepCommandBase + 2;
constexpr int kCmdEmphasisBase = kPrepCommandBase + 10;
constexpr int kCmdPressingDown = kPrepCommandBase + 20;
constexpr int kCmdPressingUp = kPrepCommandBase + 21;
constexpr int kCmdDefenceDown = kPrepCommandBase + 22;
constexpr int kCmdDefenceUp = kPrepCommandBase + 23;
constexpr int kCmdMarkerPrev = kPrepCommandBase + 30;
constexpr int kCmdMarkerNext = kPrepCommandBase + 31;
constexpr int kCmdMarkBase = kPrepCommandBase + 40;
constexpr int kCmdClearMarkings = kPrepCommandBase + 60;

constexpr int kPrepViewSquad = 0;
constexpr int kPrepViewReport = 1;
constexpr int kPrepViewPlan = 2;

constexpr std::array<fcm::PrepEmphasis, 7> kPrepEmphases{
    fcm::PrepEmphasis::None,      fcm::PrepEmphasis::MarkStarPlayer,
    fcm::PrepEmphasis::PressWing,  fcm::PrepEmphasis::DefensiveBlock,
    fcm::PrepEmphasis::DoubleTeam, fcm::PrepEmphasis::StayCompact,
    fcm::PrepEmphasis::CounterAttack,
};

bool pointerOver(const SDL_Rect& rect) {
    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void drawColumnPanel(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
                     const std::string& title) {
    fillRect(ctx, layout, x, y, w, h, kPanelAlt);
    ctx.panel(layout.rect(x, y, w, h), kPanelAlt, kPanelBorder);
    fillRect(ctx, layout, x, y, w, 30, kHeaderBlue);
    ctx.textBold(clippedText(ctx, title, static_cast<int>(std::lround(w - 16)), 14),
                 layout.x(x + 8), layout.y(y + 8), kText, layout.font(14));
}

void drawScrollRows(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
                    const std::vector<std::string>& lines, const std::string& scrollKey, int size,
                    Color color) {
    const int rowHeight = layout.font(size) + 4;
    const int visible = std::max(1, static_cast<int>(std::lround((h - 6) / rowHeight)));
    const int maxOffset = std::max(0, static_cast<int>(lines.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(scrollKey), 0, maxOffset);
    ctx.setScrollOffset(scrollKey, offset);
    int rowY = static_cast<int>(std::lround(y + 4));
    for (int i = offset; i < static_cast<int>(lines.size()); ++i) {
        if (rowY + rowHeight > static_cast<int>(std::lround(y + h - 4))) break;
        const std::string line =
            clippedText(ctx, lines[i], static_cast<int>(std::lround(w - 14)), size);
        ctx.text(line, layout.x(x + 7), layout.y(rowY), color, layout.font(size));
        rowY += rowHeight;
    }
    ctx.scrollbar(layout.rect(x + 4, y + 32, w - 8, h - 36), offset,
                  static_cast<int>(lines.size()), visible);
}

void drawSmallButton(UiContext& ctx, const PreMatchLayout& layout, float x, float y, float w, float h,
                     const std::string& label, const std::string& argument, bool active) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    ctx.panel(rect, pointerOver(rect) ? kButtonHover : kButton, kPanelBorder);
    const int size = layout.font(11);
    const int textWidth = ctx.textWidth(label, size);
    ctx.textBold(label, rect.x + std::max(3, (rect.w - textWidth) / 2),
                 rect.y + std::max(1, (rect.h - size) / 2), active ? kAccent : kText, size);
    addButton(ctx, layout, x, y, w, h, label, "messageSelect", argument);
}

void drawReportColumns(UiContext& ctx, const PreMatchLayout& layout,
                       const fcm::OpponentReport& report) {
    std::vector<std::string> lines;
    lines.push_back("Adversario: " + report.clubName);
    lines.push_back("Sistema provavel: " + report.probableSystem);
    lines.push_back("Confianca " + std::to_string(report.confidence) + "% | conhecimento " +
                    std::to_string(report.averageKnowledge) + "%");
    lines.push_back("Rodadas observadas: " + std::to_string(report.roundsObserved));
    lines.push_back("");
    lines.push_back("Pontos fortes:");
    for (const std::string& strength : report.strengths) lines.push_back("  + " + strength);
    lines.push_back("");
    lines.push_back("Pontos fracos:");
    for (const std::string& weakness : report.weaknesses) lines.push_back("  - " + weakness);
    if (!report.recentForm.empty()) {
        lines.push_back("");
        lines.push_back("Forma recente:");
        for (const std::string& form : report.recentForm) lines.push_back("  " + form);
    }
    drawColumnPanel(ctx, layout, 10, 811, 246, 245, "Scout Report");
    drawScrollRows(ctx, layout, 10, 845, 246, 207, lines, "pre-match-report", 11, kTextDim);

    std::vector<std::string> keyLines;
    if (!report.goalkeeper.empty()) {
        keyLines.push_back("Goleiro: " + report.goalkeeper.front().name);
    }
    if (!report.keyAttackers.empty()) {
        keyLines.push_back("Ataque: " + report.keyAttackers.front().name);
    }
    for (const fcm::OpponentKeyPlayer& key : report.keyPlayers) {
        keyLines.push_back(key.name + "  " + key.position + "  " + std::to_string(key.rating));
        keyLines.push_back("   forma " + std::to_string(key.form) + " | gols " +
                           std::to_string(key.goals));
    }
    drawColumnPanel(ctx, layout, 268, 811, 246, 245, "Jogadores-chave");
    drawScrollRows(ctx, layout, 268, 845, 246, 207, keyLines, "pre-match-key", 11, kText);
}

void drawPlanColumns(UiContext& ctx, const PreMatchLayout& layout, const fcm::MatchPlan& plan,
                     const std::vector<fcm::OpponentKeyPlayer>& targets,
                     const std::vector<const fcm::Player*>& markers, int markerIndex,
                     const std::string& managerReport) {
    drawColumnPanel(ctx, layout, 10, 811, 246, 245, "Plano de partida");
    // Relatório do técnico (MANAGERS REPORT) no topo do painel do plano.
    drawWrappedText(ctx, layout, managerReport, 18, 843, 230, kTextDim, 9, 4);
    ctx.textBold("Enfase", layout.x(18), layout.y(890), kTextDim, layout.font(11));
    float y = 898;
    for (std::size_t i = 0; i < kPrepEmphases.size(); ++i) {
        drawSmallButton(ctx, layout, 16, y, 234, 13, fcm::prepEmphasisName(kPrepEmphases[i]),
                        std::to_string(kCmdEmphasisBase + static_cast<int>(i)),
                        plan.emphasis == kPrepEmphases[i]);
        y += 15;
    }

    ctx.textBold("Pressao", layout.x(18), layout.y(1006), kTextDim, layout.font(11));
    ctx.textBold(std::to_string(plan.pressingIntensity), layout.x(96), layout.y(1006), kText,
                 layout.font(12));
    drawSmallButton(ctx, layout, 126, 1002, 40, 18, "-", std::to_string(kCmdPressingDown), false);
    drawSmallButton(ctx, layout, 172, 1002, 40, 18, "+", std::to_string(kCmdPressingUp), false);

    ctx.textBold("Linha def.", layout.x(18), layout.y(1028), kTextDim, layout.font(11));
    ctx.textBold(std::to_string(plan.defensiveLine), layout.x(96), layout.y(1028), kText,
                 layout.font(12));
    drawSmallButton(ctx, layout, 126, 1024, 40, 18, "-", std::to_string(kCmdDefenceDown), false);
    drawSmallButton(ctx, layout, 172, 1024, 40, 18, "+", std::to_string(kCmdDefenceUp), false);

    drawColumnPanel(ctx, layout, 268, 811, 246, 245, "Marcacoes");
    const fcm::Player* marker =
        markers.empty() ? nullptr : markers[static_cast<std::size_t>(markerIndex)];
    const std::string markerName = marker != nullptr ? marker->name : "-";
    ctx.textBold(clippedText(ctx, "Marcador: " + markerName, 140, 11), layout.x(276), layout.y(845),
                 kText, layout.font(11));
    drawSmallButton(ctx, layout, 418, 841, 36, 18, "<", std::to_string(kCmdMarkerPrev), false);
    drawSmallButton(ctx, layout, 460, 841, 36, 18, ">", std::to_string(kCmdMarkerNext), false);

    float rowY = 866;
    for (std::size_t i = 0; i < targets.size() && i < 3; ++i) {
        const fcm::OpponentKeyPlayer& target = targets[i];
        ctx.text(clippedText(ctx, target.name, 110, 11), layout.x(276), layout.y(rowY), kText,
                 layout.font(11));
        ctx.text(std::to_string(target.rating), layout.x(392), layout.y(rowY), kTextDim,
                 layout.font(11));
        drawSmallButton(ctx, layout, 414, rowY - 3, 52, 18, "Marcar",
                        std::to_string(kCmdMarkBase + static_cast<int>(i)), false);
        rowY += 22;
    }
    drawSmallButton(ctx, layout, 276, rowY + 2, 120, 18, "Limpar",
                    std::to_string(kCmdClearMarkings), false);

    float listY = rowY + 24;
    for (const fcm::MarkingInstruction& marking : plan.markings) {
        if (listY > 1030) break;
        ctx.text(clippedText(ctx, marking.ourPlayerName + " > " + marking.opponentPlayerName, 230, 10),
                 layout.x(276), layout.y(listY), kTextDim, layout.font(10));
        listY += 14;
    }
}

int averageRating(const std::vector<fcm::TrainablePlayer>& players, fcm::Position position) {
    int total = 0;
    int count = 0;
    for (const auto& player : players) {
        if (player.position == position) {
            total += player.rating;
            ++count;
        }
    }
    return count == 0 ? 0 : (total + count / 2) / count;
}

int averageRating(const std::vector<fcm::Player>& players, fcm::Position position) {
    int total = 0;
    int count = 0;
    for (const auto& player : players) {
        if (player.position == position) {
            total += player.rating;
            ++count;
        }
    }
    return count == 0 ? 0 : (total + count / 2) / count;
}

const fcm::Club* findOpponent(const fcm::Game& game) {
    const std::string opponentName = game.nextOpponent();
    if (opponentName.empty()) return nullptr;
    for (const auto& club : game.league()) {
        if (club.name == opponentName) return &club;
    }
    return nullptr;
}

void drawRatingRow(UiContext& ctx, const PreMatchLayout& layout, float centerX, float y,
                   const char* label, int homeRating, int awayRating) {
    const std::string values = std::to_string(homeRating) + "  -  " + std::to_string(awayRating);
    drawCentered(ctx, layout, label, centerX, y, kTextDim, 12, true);
    drawCentered(ctx, layout, values, centerX, y + 18, kText, 17, true);
}

void drawPlayerToken(UiContext& ctx, const PreMatchLayout& layout, float x, float y,
                     const fcm::TrainablePlayer& player, fcm::Position position) {
    constexpr float tokenWidth = 92.0f;
    constexpr float tokenHeight = 96.0f;
    fillRect(ctx, layout, x, y, tokenWidth, tokenHeight, kPanel);
    ctx.panel(layout.rect(x, y, tokenWidth, tokenHeight), kPanel, kPanelBorder);
    drawSprite(ctx, "sprites/Button_blank.png", layout, x + 26, y + 4, 40, 40);
    drawCentered(ctx, layout, std::to_string(player.rating), x + tokenWidth / 2, y + 11,
                 kText, 18, true);
    drawCentered(ctx, layout, clippedText(ctx, player.name, 88, 11), x + tokenWidth / 2,
                 y + 48, kText, 11, true);
    drawCentered(ctx, layout, fcm::positionName(position), x + tokenWidth / 2, y + 68,
                 kTextDim, 9);
    fillRect(ctx, layout, x + 30, y + 82, 32, 14, kDarkPanel);
    drawCentered(ctx, layout, std::to_string(player.fitness), x + tokenWidth / 2, y + 83,
                 player.fitness >= 80 ? kGood : kBad, 9, true);
}

void drawFormation(UiContext& ctx, const PreMatchLayout& layout,
                   const std::vector<fcm::TrainablePlayer>& xi,
                   const fcm::Formation& formation) {
    const SDL_Rect field = layout.rect(10, 147, 504, 626);
    fillRect(ctx, layout, 10, 147, 504, 626, kPitchBase);
    ctx.panel(field, kPitchBase, kPanelBorder);
    drawSprite(ctx, "sprites/gradientheader.png", layout, 10, 147, 504, 38);
    drawCentered(ctx, layout, "PREDICTED LINE UP", 262, 158, kText, 12, true);

    drawSprite(ctx, "sprites/Square_6_.png", layout, 344, 151, 158, 36);
    drawCentered(ctx, layout, formationLabel(formation), 423, 160, kText, 18, true);

    drawSprite(ctx, "sprites/Badge7b.png", layout, 18, 151, 50, 50);
    drawSprite(ctx, "sprites/Info_002_Icon.png", layout, 27, 160, 32, 32);
    addButton(ctx, layout, 18, 151, 50, 50, "Effective rating", "effective-rating-info",
              "pre-match");

    drawSprite(ctx, "sprites/grassnolines.png", layout, 82, 190, 360, 570);
    drawSprite(ctx, "sprites/_pitch_lines.png", layout, 82, 190, 360, 570);
    drawSprite(ctx, "sprites/centrecircle_0.png", layout, 162, 375, 200, 200);
    fillRect(ctx, layout, 82, 485, 360, 3, kPitchLines);

    // Tooltip da avaliação efetiva (texto do original), na base do campo.
    ctx.text(clippedText(ctx, kEffectiveRatingTooltip, 500, 9), layout.x(12), layout.y(760),
             kTextDim, layout.font(9));

    struct Row {
        fcm::Position position;
        float y;
    };
    const std::array<Row, 4> rows{{
        {fcm::Position::Forward, 210},
        {fcm::Position::Midfielder, 330},
        {fcm::Position::Defender, 470},
        {fcm::Position::Goalkeeper, 640},
    }};

    for (const auto& row : rows) {
        std::vector<int> indexes;
        for (std::size_t i = 0; i < xi.size(); ++i) {
            const fcm::Position position = i < formation.slots.size()
                                               ? formation.slots[i]
                                               : xi[i].position;
            if (position == row.position) indexes.push_back(static_cast<int>(i));
        }
        if (indexes.empty()) continue;
        const float spacing = 360.0f / static_cast<float>(indexes.size());
        for (std::size_t slot = 0; slot < indexes.size(); ++slot) {
            const int index = indexes[slot];
            const fcm::Position position = index < static_cast<int>(formation.slots.size())
                                               ? formation.slots[static_cast<std::size_t>(index)]
                                               : xi[static_cast<std::size_t>(index)].position;
            const float x = 82 + spacing * static_cast<float>(slot) + (spacing - 92.0f) / 2;
            drawPlayerToken(ctx, layout, x, row.y, xi[static_cast<std::size_t>(index)], position);
        }
    }
}

void drawBackupColumn(UiContext& ctx, const PreMatchLayout& layout, float x, float y,
                      float w, float h, const std::string& title,
                      const std::vector<std::string>& names,
                      const std::vector<std::string>& details,
                      const std::string& scrollKey) {
    fillRect(ctx, layout, x, y, w, h, kPanelAlt);
    ctx.panel(layout.rect(x, y, w, h), kPanelAlt, kPanelBorder);
    fillRect(ctx, layout, x, y, w, 30, kHeaderBlue);
    ctx.textBold(title, layout.x(x + 10), layout.y(y + 8), kText, layout.font(14));

    const int rowHeight = 25;
    const int visible = std::max(1, static_cast<int>(std::lround((h - 38) / rowHeight)));
    const int maxOffset = std::max(0, static_cast<int>(names.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset(scrollKey), 0, maxOffset);
    ctx.setScrollOffset(scrollKey, offset);

    int rowY = static_cast<int>(std::lround(y + 36));
    for (std::size_t i = static_cast<std::size_t>(offset); i < names.size(); ++i) {
        if (rowY + rowHeight > static_cast<int>(std::lround(y + h - 4))) break;
        const std::string name = clippedText(ctx, names[i], static_cast<int>(std::lround(w * 0.58f)), 11);
        ctx.text(name, layout.x(x + 9), layout.y(rowY), kText, layout.font(11));
        ctx.textRight(details[i], layout.x(x + w - 9), layout.y(rowY), kTextDim, layout.font(11));
        rowY += rowHeight;
    }

    ctx.scrollbar(layout.rect(x + 4, y + 32, w - 8, h - 36), offset,
                  static_cast<int>(names.size()), visible);
}

} // namespace

void drawPreMatchScreen(UiContext& ctx, const SDL_Rect& area) {
    const PreMatchLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const auto& league = game.league();
    const int userClubIndex = std::clamp(game.userClub(), 0, static_cast<int>(league.size()) - 1);
    const auto& ownClub = league[static_cast<std::size_t>(userClubIndex)];
    const fcm::Club* opponent = findOpponent(game);
    const auto xi = game.startingXI();
    const auto& formation = game.formation();

    // Relatorio e plano: o modulo expoe referencias const, por isso o acesso
    // de escrita usa const_cast sobre o objeto real do Game.
    fcm::MatchPrepModule& prep = const_cast<fcm::MatchPrepModule&>(ctx.game->matchPrep());
    int view = std::clamp(ctx.selected("pre-match.view"), kPrepViewSquad, kPrepViewPlan);

    std::vector<const fcm::Player*> markers;
    for (const auto& player : game.squad()) markers.push_back(&player);
    if (markers.empty()) markers.push_back(nullptr);

    std::vector<fcm::OpponentKeyPlayer> keyPlayers;
    fcm::OpponentReport report;
    if (opponent != nullptr) {
        // Relatorio sempre recalculado para refletir o conhecimento de scouting
        // atual (a analise e pura: nao consome o gerador aleatorio).
        prep.analyzeOpponent(opponent->id);
        report = prep.reportOf(opponent->id);
        keyPlayers = report.keyPlayers;
        if (keyPlayers.empty()) {
            std::vector<const fcm::Player*> ranked;
            for (const auto& player : opponent->players) ranked.push_back(&player);
            std::sort(ranked.begin(), ranked.end(),
                      [](const fcm::Player* left, const fcm::Player* right) {
                          return left->rating > right->rating;
                      });
            for (std::size_t i = 0; i < ranked.size() && i < 4; ++i) {
                fcm::OpponentKeyPlayer key;
                key.playerId = ranked[i]->id;
                key.name = ranked[i]->name;
                key.rating = ranked[i]->rating;
                key.form = ranked[i]->form;
                key.goals = ranked[i]->goals;
                key.position = fcm::positionName(ranked[i]->position);
                keyPlayers.push_back(key);
            }
        }
    }

    // Relatório do técnico: visão do adversário montada com dados reais
    // (sistema provável, forma recente e gols marcados/sofridos na liga).
    std::string managerReport;
    if (opponent != nullptr) {
        std::string formText;
        for (const std::string& form : report.recentForm) {
            if (!formText.empty()) formText += " ";
            formText += form;
        }
        if (formText.empty()) formText = "-";
        int scored = 0;
        int conceded = 0;
        for (std::size_t i = 0; i < league.size(); ++i) {
            if (league[i].id != opponent->id) continue;
            for (const fcm::TableRow& row : game.standings()) {
                if (row.team != static_cast<int>(i)) continue;
                scored = row.goalsFor;
                conceded = row.goalsAgainst;
            }
            break;
        }
        const std::array<std::string, 6> reportValues{
            opponent->name,
            report.probableSystem.empty() ? formation.name : report.probableSystem,
            playingStyle(report.probableSystem),
            formText,
            std::to_string(scored),
            std::to_string(conceded)};
        managerReport = formatManagerReport(reportValues);
    }

    const int command = ctx.selected("messages");
    if (command >= kPrepCommandBase && opponent != nullptr) {
        ctx.setSelected("messages", -1);
        const uint16_t opponentId = opponent->id;
        const auto ensurePlan = [&prep, opponentId]() {
            if (prep.hasPlan(opponentId)) return;
            fcm::MatchPlan plan;
            plan.opponentClubId = opponentId;
            plan.emphasis = fcm::PrepEmphasis::None;
            plan.pressingIntensity = 10;
            plan.defensiveLine = 10;
            prep.setPlan(opponentId, plan);
        };
        if (command == kCmdToggleReport) {
            view = view == kPrepViewReport ? kPrepViewSquad : kPrepViewReport;
            ctx.status = view == kPrepViewReport ? "Relatorio do adversario aberto."
                                                 : "Elenco exibido.";
        } else if (command == kCmdTogglePlan) {
            if (view == kPrepViewPlan) {
                view = kPrepViewSquad;
                ctx.status = "Elenco exibido.";
            } else {
                ensurePlan();
                view = kPrepViewPlan;
                ctx.status = "Plano de partida aberto.";
            }
        } else if (command >= kCmdEmphasisBase && command < kCmdEmphasisBase + 7) {
            ensurePlan();
            fcm::MatchPlan plan = prep.planFor(opponentId);
            plan.emphasis = kPrepEmphases[static_cast<std::size_t>(command - kCmdEmphasisBase)];
            if (plan.emphasis == fcm::PrepEmphasis::MarkStarPlayer && plan.focusOpponentPlayerId == 0 &&
                !keyPlayers.empty()) {
                plan.focusOpponentPlayerId = keyPlayers.front().playerId;
            }
            prep.setPlan(opponentId, plan);
            ctx.status = std::string("Enfase: ") + fcm::prepEmphasisName(plan.emphasis) + ".";
        } else if (command == kCmdPressingDown || command == kCmdPressingUp ||
                   command == kCmdDefenceDown || command == kCmdDefenceUp) {
            ensurePlan();
            fcm::MatchPlan plan = prep.planFor(opponentId);
            if (command == kCmdPressingDown) plan.pressingIntensity = std::max(1, plan.pressingIntensity - 1);
            if (command == kCmdPressingUp) plan.pressingIntensity = std::min(20, plan.pressingIntensity + 1);
            if (command == kCmdDefenceDown) plan.defensiveLine = std::max(1, plan.defensiveLine - 1);
            if (command == kCmdDefenceUp) plan.defensiveLine = std::min(20, plan.defensiveLine + 1);
            prep.setPlan(opponentId, plan);
            ctx.status = "Plano atualizado: pressao " + std::to_string(plan.pressingIntensity) +
                         ", linha defensiva " + std::to_string(plan.defensiveLine) + ".";
        } else if (command == kCmdMarkerPrev || command == kCmdMarkerNext) {
            const int count = static_cast<int>(markers.size());
            const int current = std::clamp(ctx.selected("pre-match.marker"), 0, count - 1);
            const int next = command == kCmdMarkerNext ? (current + 1) % count : (current + count - 1) % count;
            ctx.setSelected("pre-match.marker", next);
            ctx.status = markers[static_cast<std::size_t>(next)] != nullptr
                             ? "Marcador: " + markers[static_cast<std::size_t>(next)]->name
                             : "Marcador selecionado.";
        } else if (command >= kCmdMarkBase && command < kCmdMarkBase + 20) {
            ensurePlan();
            const std::size_t index = static_cast<std::size_t>(command - kCmdMarkBase);
            if (index < keyPlayers.size()) {
                const int count = static_cast<int>(markers.size());
                const int markerIndex = std::clamp(ctx.selected("pre-match.marker"), 0, count - 1);
                const fcm::Player* marker = markers[static_cast<std::size_t>(markerIndex)];
                if (marker != nullptr &&
                    prep.addMarking(opponentId, marker->id, keyPlayers[index].playerId, "Marcacao")) {
                    if (prep.planFor(opponentId).emphasis == fcm::PrepEmphasis::MarkStarPlayer) {
                        prep.adjustPlan(opponentId, fcm::PrepEmphasis::MarkStarPlayer,
                                        keyPlayers[index].playerId,
                                        prep.planFor(opponentId).pressingIntensity,
                                        prep.planFor(opponentId).defensiveLine);
                    }
                    ctx.status = "Marcacao: " + marker->name + " contra " + keyPlayers[index].name + ".";
                } else {
                    ctx.status = "Marcacao indisponivel.";
                }
            }
        } else if (command == kCmdClearMarkings) {
            const fcm::MatchPlan plan = prep.planFor(opponentId);
            for (const fcm::MarkingInstruction& marking : plan.markings) {
                prep.removeMarking(opponentId, marking.ourPlayerId);
            }
            ctx.status = "Marcacoes removidas.";
        }
    }
    ctx.setSelected("pre-match.view", view);

    shellvis::drawBackground(ctx, area);

    fillRect(ctx, layout, 0, 0, 524, 99, kDarkPanel);
    ctx.panel(layout.rect(0, 0, 524, 99), kDarkPanel, kPanelBorder);

    fillRect(ctx, layout, 0, 0, 262, 99, kPitchBase);
    drawSprite(ctx, "sprites/Button_blank.png", layout, 18, 6, 60, 60);
    ctx.kitStrip(layout.x(33), layout.y(21), layout.length(30), layout.length(30), ownClub.kitColors);
    drawCentered(ctx, layout, clippedText(ctx, ownClub.name, 170, 15), 170, 10, kText, 15, true);

    if (opponent != nullptr) {
        fillRect(ctx, layout, 262, 0, 262, 99, kOppositionBlue);
        drawSprite(ctx, "sprites/Button_blank.png", layout, 446, 6, 60, 60);
        ctx.kitStrip(layout.x(461), layout.y(21), layout.length(30), layout.length(30), opponent->kitColors);
        drawCentered(ctx, layout, clippedText(ctx, opponent->name, 170, 15), 354, 10, kText, 15, true);
    } else {
        fillRect(ctx, layout, 262, 0, 262, 99, kOppositionBlue);
        drawCentered(ctx, layout, game.nextOpponent().empty() ? "SEM OPONENTE" : game.nextOpponent(),
                     354, 18, kText, 15, true);
    }

    drawCentered(ctx, layout, "VS", 262, 24, kText, 17, true);
    const std::string roundLabel = game.nextRoundLabel();
    const std::string dateLabel = game.nextRoundDate();
    if (!roundLabel.empty()) drawCentered(ctx, layout, roundLabel, 130, 49, kTextDim, 11);
    if (!dateLabel.empty()) drawCentered(ctx, layout, dateLabel, 394, 49, kTextDim, 11);

    const int ownDef = averageRating(xi, fcm::Position::Defender);
    const int ownMid = averageRating(xi, fcm::Position::Midfielder);
    const int ownAtt = averageRating(xi, fcm::Position::Forward);
    int awayDef = 0;
    int awayMid = 0;
    int awayAtt = 0;
    if (opponent != nullptr) {
        awayDef = averageRating(opponent->players, fcm::Position::Defender);
        awayMid = averageRating(opponent->players, fcm::Position::Midfielder);
        awayAtt = averageRating(opponent->players, fcm::Position::Forward);
    }
    drawRatingRow(ctx, layout, 130, 65, "DEF", ownDef, awayDef);
    drawRatingRow(ctx, layout, 262, 65, "MID", ownMid, awayMid);
    drawRatingRow(ctx, layout, 394, 65, "ATT", ownAtt, awayAtt);

    fillRect(ctx, layout, 0, 99, 524, 48, kBar);
    const float tacticsTabWidth = 168.0f;
    const char* tacticsTabs[] = {"Set as default tactics", "Last Game Tactics"};
    for (int i = 0; i < 2; ++i) {
        const float x = 158.0f + static_cast<float>(i) * tacticsTabWidth;
        shellvis::drawButton(ctx, layout.rect(x, 104, 160, 38), tacticsTabs[i], false);
        addButton(ctx, layout, x, 104, 160, 38, tacticsTabs[i],
                  i == 0 ? "set-default-tactics" : "last-game-tactics", "pre-match");
    }

    drawFormation(ctx, layout, xi, formation);

    std::vector<std::string> remainingNames;
    std::vector<std::string> remainingDetails;
    std::unordered_set<int> startingIds;
    for (const auto& player : xi) startingIds.insert(player.id);

    std::unordered_set<int> substituteIds;
    for (const auto& player : game.trainingSquad().bench()) substituteIds.insert(player.id);

    // Escalacao manual real (LineupSystem) para sinalizar quem ja esta
    // escalado ou no banco.
    std::unordered_set<int> manualXiIds;
    for (uint16_t id : game.lineup().startingXI()) manualXiIds.insert(id);
    std::unordered_set<int> manualBenchIds;
    for (uint16_t id : game.lineup().bench()) manualBenchIds.insert(id);

    for (const auto& player : game.squad()) {
        if (startingIds.count(player.id) != 0 || substituteIds.count(player.id) != 0) continue;
        remainingNames.push_back((manualXiIds.count(player.id) != 0 ? "[XI] " : "") + player.name);
        remainingDetails.push_back(std::to_string(player.rating) + "  " +
                                   fcm::positionName(player.position));
    }

    // Base do clube (Youth Player) que ainda não subiu para o elenco.
    for (const fcm::YouthPlayer& youth : game.youth().playersOf(ownClub.id)) {
        if (youth.promoted) continue;
        remainingNames.push_back(youth.name);
        remainingDetails.push_back(kYouthPlayerLabel);
    }

    std::vector<std::string> substituteNames;
    std::vector<std::string> substituteDetails;
    for (const auto& player : game.trainingSquad().bench()) {
        const std::string tag = manualXiIds.count(player.id) != 0 ? "[TIT] "
                               : manualBenchIds.count(player.id) != 0 ? "[RES] " : "";
        substituteNames.push_back(tag + player.name);
        substituteDetails.push_back(std::to_string(player.rating) + "  " +
                                    fcm::positionName(player.position));
    }

    const SDL_Rect scoutRect = layout.rect(10, 779, 246, 28);
    shellvis::drawButton(ctx, scoutRect, "SCOUTS REPORT", false);
    addButton(ctx, layout, 10, 779, 246, 28, "SCOUTS REPORT", "messageSelect",
              std::to_string(kCmdToggleReport));
    const SDL_Rect managerRect = layout.rect(268, 779, 246, 28);
    shellvis::drawButton(ctx, managerRect, "MANAGERS REPORT", false);
    addButton(ctx, layout, 268, 779, 246, 28, "MANAGERS REPORT", "messageSelect",
              std::to_string(kCmdTogglePlan));

    if (view == kPrepViewReport && opponent != nullptr) {
        drawReportColumns(ctx, layout, report);
    } else if (view == kPrepViewPlan && opponent != nullptr) {
        const fcm::MatchPlan plan = prep.planFor(opponent->id);
        const int markerIndex =
            std::clamp(ctx.selected("pre-match.marker"), 0, static_cast<int>(markers.size()) - 1);
        drawPlanColumns(ctx, layout, plan, keyPlayers, markers, markerIndex, managerReport);
    } else {
        drawBackupColumn(ctx, layout, 10, 811, 246, 245, "Remaining Players",
                         remainingNames, remainingDetails, "pre-match-remaining");
        drawBackupColumn(ctx, layout, 268, 811, 246, 245, "Substitutes",
                         substituteNames, substituteDetails, "pre-match-substitutes");
    }

    const std::array<const char*, 4> actionLabels{"Team Selection", "Tactics", "Auto Pick", "Submit Team"};
    for (int i = 0; i < 4; ++i) {
        const float x = 8.0f + static_cast<float>(i) * 129.0f;
        shellvis::drawButton(ctx, layout.rect(x, 1066, 121, 58), actionLabels[i], false);
        if (i == 0) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "team-selection", "pre-match");
        } else if (i == 1) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "tab", "tactics");
        } else if (i == 2) {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "auto-pick", "pre-match");
        } else {
            addButton(ctx, layout, x, 1066, 121, 58, actionLabels[i], "play", "");
        }
    }

    const auto& lastResult = game.lastResult();
    if (view == kPrepViewPlan && opponent != nullptr) {
        const fcm::MatchPlan plan = prep.planFor(opponent->id);
        const fcm::MatchPrepEffects effects = prep.planApplyEffects(opponent->id);
        const std::string summary =
            std::string("Plano: ") + fcm::prepEmphasisName(plan.emphasis) + " | pressao " +
            std::to_string(plan.pressingIntensity) + " | linha " + std::to_string(plan.defensiveLine) +
            " | marcacoes " + std::to_string(plan.markings.size()) + " | quimica " +
            std::to_string(effects.chemistryBonus);
        drawCentered(ctx, layout, clippedText(ctx, summary, 500, 11), 262, 1128, kTextDim, 11);
    } else if (lastResult.home >= 0 && lastResult.away >= 0) {
        const std::string score = "Última partida: " + std::to_string(lastResult.homeGoals) + " x " +
                                  std::to_string(lastResult.awayGoals);
        drawCentered(ctx, layout, score, 262, 1128, kTextDim, 11);
    }
}

} // namespace fcm::ui
