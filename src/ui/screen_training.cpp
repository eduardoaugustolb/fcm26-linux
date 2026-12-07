// Tela de treino: planner, foco, intensidade e estado dos jogadores.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "screens.hpp"

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
bool isHovered(const SDL_Rect& rect);
} // namespace shellvis

namespace {

constexpr Color kPlannerGreen{19, 151, 23};
constexpr Color kPlannerDark{29, 29, 29};
constexpr Color kPlannerButton{254, 199, 1};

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

void drawSpriteButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label) {
    ctx.button(rect, label, shellvis::isHovered(rect), true, ButtonStyle::Secondary);
}

void drawKeyCap(UiContext& ctx, const std::string& key, int x, int y) {
    const int width = std::max(22, ctx.textWidth(key, 12) + 12);
    SDL_Rect cap{x, y, width, 22};
    ctx.panel(cap, kPanelAlt, kPanelBorder);
    centeredText(ctx, key, cap, kText, 12, true);
}

const char* localizedIntensityName(fcm::TrainingIntensity intensity) {
    switch (intensity) {
    case fcm::TrainingIntensity::Light: return "Leve";
    case fcm::TrainingIntensity::Normal: return "Normal";
    case fcm::TrainingIntensity::Intense: return "Intenso";
    }
    return "Normal";
}

const char* focusName(fcm::TrainingFocus focus) {
    switch (focus) {
    case fcm::TrainingFocus::Fitness: return "Condição";
    case fcm::TrainingFocus::Attacking: return "Ataque";
    case fcm::TrainingFocus::Defending: return "Defesa";
    case fcm::TrainingFocus::Passing: return "Passes";
    case fcm::TrainingFocus::Goalkeeping: return "Goleiro";
    case fcm::TrainingFocus::Recovery: return "Recuperação";
    }
    return "Fitness";
}

// ---------------------------------------------------------------------------
// Comandos da tela: seleção do jogador, retraining, especialização e fila
// médica. O shell registra "settings.option.<comando>" ao clicar.
// ---------------------------------------------------------------------------

constexpr const char* kTrainingCommandPrefix = "settings.option.fcm26.training.";

struct TrainingCommand {
    std::string verb;
    std::string code;
    int index{-1};
};

std::vector<TrainingCommand> takeTrainingCommands(UiContext& ctx) {
    std::vector<TrainingCommand> commands;
    for (auto& entry : ctx.selection) {
        if (entry.second == 0) continue;
        if (entry.first.rfind(kTrainingCommandPrefix, 0) != 0) continue;
        entry.second = 0;
        const std::string tail = entry.first.substr(std::string(kTrainingCommandPrefix).size());
        TrainingCommand command;
        const std::size_t sep = tail.find('.');
        if (sep == std::string::npos) {
            command.verb = tail;
        } else {
            command.verb = tail.substr(0, sep);
            const std::string rest = tail.substr(sep + 1);
            if (command.verb == "pick") {
                command.index = std::atoi(rest.c_str());
            } else {
                command.code = rest;
            }
        }
        commands.push_back(command);
    }
    return commands;
}

void retrainingTarget(const std::string& code, fcm::Position& position,
                      fcm::PlayerPosition& fine) {
    if (code == "gk") {
        position = fcm::Position::Goalkeeper;
        fine = fcm::PlayerPosition::Goalkeeper;
    } else if (code == "def") {
        position = fcm::Position::Defender;
        fine = fcm::PlayerPosition::CenterBack;
    } else if (code == "mid") {
        position = fcm::Position::Midfielder;
        fine = fcm::PlayerPosition::CentralMid;
    } else {
        position = fcm::Position::Forward;
        fine = fcm::PlayerPosition::CenterForward;
    }
}

bool specializationFromCode(const std::string& code, fcm::Specialization& specialization) {
    if (code == "pos") specialization = fcm::Specialization::Position;
    else if (code == "fin") specialization = fcm::Specialization::Finishing;
    else if (code == "def") specialization = fcm::Specialization::Defending;
    else if (code == "fis") specialization = fcm::Specialization::Physical;
    else if (code == "lid") specialization = fcm::Specialization::Leadership;
    else if (code == "cre") specialization = fcm::Specialization::Creativity;
    else return false;
    return true;
}

void applyTrainingCommands(UiContext& ctx) {
    const std::vector<TrainingCommand> commands = takeTrainingCommands(ctx);
    if (commands.empty()) return;
    const std::vector<fcm::TrainablePlayer>& squad = ctx.game->trainingSquad().all();
    if (squad.empty()) return;
    int index = std::clamp(ctx.selected("training.player"), 0, static_cast<int>(squad.size()) - 1);
    for (const TrainingCommand& command : commands) {
        if (command.verb == "pick") {
            index = std::clamp(command.index, 0, static_cast<int>(squad.size()) - 1);
            ctx.setSelected("training.player", index);
            ctx.status = "Selecionado: " + squad[static_cast<std::size_t>(index)].name;
        } else if (command.verb == "retrain") {
            const fcm::TrainablePlayer& player = squad[static_cast<std::size_t>(index)];
            fcm::Position position = fcm::Position::Midfielder;
            fcm::PlayerPosition fine = fcm::PlayerPosition::CentralMid;
            retrainingTarget(command.code, position, fine);
            const bool ok = ctx.game->startRetraining(static_cast<uint16_t>(player.id), position,
                                                      fine);
            ctx.status = ok ? ("Retraining de " + player.name + " para " +
                                fcm::positionName(position) + " iniciado.")
                             : "Retreinamento indisponível (custo ou posição).";
        } else if (command.verb == "spec") {
            const fcm::TrainablePlayer& player = squad[static_cast<std::size_t>(index)];
            fcm::Specialization specialization = fcm::Specialization::Position;
            if (!specializationFromCode(command.code, specialization)) continue;
            const int current = ctx.game->retraining().specializationLevel(
                static_cast<uint16_t>(player.id), specialization);
            const int level = std::min(current + 1, 20);
            const bool ok = ctx.game->specializePlayer(static_cast<uint16_t>(player.id),
                                                       specialization, level);
            ctx.status = ok ? (player.name + ": " + fcm::specializationName(specialization) +
                                " nível " + std::to_string(level) + ".")
                             : "Especialização indisponível.";
        } else if (command.verb == "treat") {
            const fcm::TrainablePlayer& player = squad[static_cast<std::size_t>(index)];
            fcm::InjurySystem& injuries =
                const_cast<fcm::InjurySystem&>(ctx.game->injuries());
            const bool ok = injuries.queueTreatment(static_cast<uint16_t>(player.id));
            ctx.status = ok ? (player.name + " entrou na fila do centro medico.")
                             : "Sem tratamento disponível para este jogador.";
        }
    }
}

std::string clippedText(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (value.empty() || ctx.textWidth(value, size) <= maxWidth) return value;
    std::string out = value;
    while (!out.empty() && ctx.textWidth(out + "...", size) > maxWidth) out.pop_back();
    return out.empty() ? value.substr(0, 1) : out + "...";
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

} // namespace

void drawTrainingScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    applyTrainingCommands(ctx);

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);
    const int panelWidth = std::min(1100, area.w - 36);
    const int panelHeight = std::min(area.h - 12, 980);
    SDL_Rect panel{area.x + (area.w - panelWidth) / 2, area.y + 6, panelWidth, panelHeight};

    if (ctx.spriteReady("sprites/non-interactivebase-opaque-50-frame-256px.png")) {
        ctx.sprite("sprites/non-interactivebase-opaque-50-frame-256px.png", panel.x, panel.y,
                   panel.w, panel.h);
    } else {
        ctx.panel(panel, kPanel, kPanelBorder);
    }

    SDL_Rect header{panel.x + 8, panel.y + 6, panel.w - 16, 50};
    if (ctx.spriteReady("sprites/header_main_-_frame_256px.png")) {
        ctx.sprite("sprites/header_main_-_frame_256px.png", header.x, header.y, header.w,
                   header.h);
    } else {
        ctx.panel(header, kBar, kPanelBorder);
    }
    centeredText(ctx, "Planejador de treino", header, kText, 22, true);
    if (ctx.spriteReady("sprites/Training_Icon.png")) {
        ctx.sprite("sprites/Training_Icon.png", header.x + header.w - 54, header.y + 5, 48, 30);
    }

    SDL_Rect planner{panel.x + 18, header.y + header.h + 12, panel.w - 36, 122};
    ctx.panel(planner, kPanel, kPanelBorder);
    if (ctx.spriteReady("sprites/gradientheader.png")) {
        ctx.sprite("sprites/gradientheader.png", planner.x + 1, planner.y + 1, planner.w - 2, 28);
    }
    ctx.textBold("Intensidade do treino", planner.x + 12, planner.y + 7, kText, 15);
    drawKeyCap(ctx, "I", planner.x + planner.w - 36, planner.y + 5);

    const std::array<fcm::TrainingIntensity, 3> intensities{
        fcm::TrainingIntensity::Light, fcm::TrainingIntensity::Normal,
        fcm::TrainingIntensity::Intense};
    const int intensityWidth = 118;
    for (std::size_t i = 0; i < intensities.size(); ++i) {
        SDL_Rect item{planner.x + 12 + static_cast<int>(i) * (intensityWidth + 8),
                      planner.y + 34, intensityWidth, 28};
        const bool selected = intensities[i] == ctx.game->trainingIntensity();
        ctx.panel(item, selected ? kPlannerGreen : kPanelAlt, kPanelBorder);
        centeredText(ctx, localizedIntensityName(intensities[i]), item,
                     selected ? kText : kTextDim, 14, selected);
    }

    const std::string planInfo = "Foco atual: " + std::string(focusName(ctx.game->trainingFocus())) +
                                 " · Intensidade: " +
                                 localizedIntensityName(ctx.game->trainingIntensity());
    ctx.text(planInfo, planner.x + 372, planner.y + 42, kTextDim, 12);

    ctx.textBold("Foco do treino", planner.x + planner.w - 172, planner.y + 7, kText, 15);
    drawKeyCap(ctx, "1-6", planner.x + planner.w - 44, planner.y + 5);

    const std::array<fcm::TrainingFocus, 6> focuses{
        fcm::TrainingFocus::Fitness, fcm::TrainingFocus::Attacking,
        fcm::TrainingFocus::Defending, fcm::TrainingFocus::Passing,
        fcm::TrainingFocus::Goalkeeping, fcm::TrainingFocus::Recovery};
    const int focusWidth = (planner.w - 24 - 5 * 6) / 6;
    for (std::size_t i = 0; i < focuses.size(); ++i) {
        SDL_Rect item{planner.x + 12 + static_cast<int>(i) * (focusWidth + 6), planner.y + 66,
                      focusWidth, 40};
        const bool selected = focuses[i] == ctx.game->trainingFocus();
        if (selected) {
            ctx.selectionBar(item);
        } else {
            ctx.panel(item, kPanelAlt, kPanelBorder);
        }
        centeredText(ctx, focusName(focuses[i]), item, selected ? kText : kTextDim, 13, selected);
    }

    const int footerHeight = 58;
    SDL_Rect footer{panel.x + 1, panel.y + panel.h - footerHeight - 1, panel.w - 2, footerHeight};
    ctx.panel(footer, kSurfaceRaised, kPanelBorder);

    const int backWidth = 68;
    const int submitWidth = (footer.w - backWidth) * 45 / 100;
    const int tacticalWidth = footer.w - backWidth - submitWidth;
    SDL_Rect back{footer.x, footer.y, backWidth, footer.h};
    SDL_Rect tactical{back.x + backWidth, footer.y, tacticalWidth, footer.h};
    SDL_Rect submit{tactical.x + tacticalWidth, footer.y, submitWidth, footer.h};
    drawSpriteButton(ctx, back, "");
    if (ctx.spriteReady("sprites/backarrow-normal.png")) {
        ctx.sprite("sprites/backarrow-normal.png", back.x + 14, back.y + 9, 40, 40);
    }
    drawSpriteButton(ctx, tactical, "Eficácia tática");
    ctx.button(submit, "Confirmar plano", shellvis::isHovered(submit), true, ButtonStyle::Primary);
    drawKeyCap(ctx, "Enter", submit.x + submit.w - 54, submit.y + 18);
    ctx.addButton(UiButton{back, "", "tab", "main", -1, false});

    // ------------------------------------------------- evolução e retraining
    // Dados reais: evolução do jogador, especialização, planos de retraining,
    // fila e nível do centro médico.
    const std::vector<fcm::TrainablePlayer>& squad = ctx.game->trainingSquad().all();
    const fcm::RetrainingSystem& retraining = ctx.game->retraining();
    const fcm::InjurySystem& injuries = ctx.game->injuries();
    const int selectedIndex =
        squad.empty() ? -1
                      : std::clamp(ctx.selected("training.player"), 0,
                                   static_cast<int>(squad.size()) - 1);

    const int evolutionTop = planner.y + planner.h + 10;
    SDL_Rect evolution{panel.x + 12, evolutionTop, panel.w - 24, 158};
    ctx.panel(evolution, kPanel, kPanelBorder);
    ctx.textBold("EVOLUÇÃO DO ELENCO", evolution.x + 10, evolution.y + 6, kText, 15);

    const std::vector<uint16_t> treatmentQueue = injuries.treatmentQueue();
    std::string queueNames;
    for (uint16_t playerId : treatmentQueue) {
        for (const fcm::TrainablePlayer& player : squad) {
            if (static_cast<uint16_t>(player.id) != playerId) continue;
            if (!queueNames.empty()) queueNames += ", ";
            queueNames += player.name;
            break;
        }
    }
    std::string medicalInfo = "Centro médico nível " +
                               std::to_string(injuries.medicalCenterLevel()) + " · " +
                               std::to_string(treatmentQueue.size()) + " em tratamento";
    if (!queueNames.empty()) medicalInfo += " · fila: " + queueNames;
    ctx.textRight(clippedText(ctx, medicalInfo, evolution.w / 2, 11), evolution.x + evolution.w - 10,
                  evolution.y + 8, kTextDim, 11);

    if (selectedIndex >= 0) {
        const fcm::TrainablePlayer& player = squad[static_cast<std::size_t>(selectedIndex)];
        const uint16_t playerId = static_cast<uint16_t>(player.id);
        const fcm::Specialization strongest = retraining.strongestSpecialization(playerId);
        const int strongestLevel = retraining.specializationLevel(playerId, strongest);
        std::string playerInfo = player.name + " (" + fcm::positionName(player.position) + ") · OVR " +
                                 std::to_string(player.rating) + " · POT " +
                                 std::to_string(player.potential) + " · Evolução " +
                                 std::to_string(static_cast<int>(std::lround(
                                     player.developmentProgress * 100.0))) + "% · " +
                                 fcm::specializationName(strongest) + " " +
                                 std::to_string(strongestLevel) + "/20";
        if (player.injured) {
            playerInfo += " · Lesao " + std::string(fcm::injuryTypeName(player.injuryType)) + " (" +
                          std::to_string(player.injuryWeeksLeft) + " sem)";
        }
        for (const fcm::Player& squadPlayer : ctx.game->squad()) {
            if (squadPlayer.id != playerId) continue;
            playerInfo += " · " + std::string(fcm::playerPositionName(squadPlayer.finePosition)) +
                          " · Idade " + std::to_string(squadPlayer.age) + " · Forma " +
                          std::to_string(squadPlayer.form);
            break;
        }
        ctx.text(clippedText(ctx, playerInfo, evolution.w - 20, 12), evolution.x + 10,
                 evolution.y + 28, kText, 12);

        const std::vector<fcm::RetrainingPlan> plans = retraining.activePlans();
        int planY = evolution.y + 46;
        if (plans.empty()) {
            ctx.text("Nenhum plano de retraining ativo.", evolution.x + 10, planY, kTextDim, 11);
        } else {
            for (std::size_t i = 0; i < plans.size() && i < 2; ++i) {
                const fcm::RetrainingPlan& plan = plans[i];
                const std::string line =
                    plan.playerName + ": " + fcm::positionName(plan.fromPosition) + " -> " +
                    fcm::positionName(plan.targetPosition) + " (" +
                    fcm::playerPositionName(plan.targetFinePosition) + ") · " +
                    std::to_string(static_cast<int>(std::lround(plan.progress * 100.0))) + "% · " +
                    std::to_string(plan.weeksLeft) + "/" + std::to_string(plan.weeksTotal) +
                    " semanas · " + std::to_string(plan.weeklyCost) + "/sem";
                ctx.text(clippedText(ctx, line, evolution.w - 20, 11), evolution.x + 10, planY,
                         kAccent, 11);
                planY += 15;
            }
        }

        // Ações: retraining por posição, especialização e fila médica.
        struct TrainingAction {
            const char* label;
            const char* argument;
        };
        static const TrainingAction actions[] = {
            {"RETREINAR GOLEIRO", "fcm26.training.retrain.gk"},
            {"RETREINAR DEFESA", "fcm26.training.retrain.def"},
            {"RETREINAR MEIO", "fcm26.training.retrain.mid"},
            {"RETREINAR ATAQUE", "fcm26.training.retrain.fwd"},
            {"TRATAR", "fcm26.training.treat"},
        };
        const int actionGap = 6;
        const int actionW = (evolution.w - 20 - 4 * actionGap) / 5;
        const int actionY = evolution.y + 84;
        for (std::size_t i = 0; i < sizeof(actions) / sizeof(actions[0]); ++i) {
            const SDL_Rect rect{evolution.x + 10 + static_cast<int>(i) * (actionW + actionGap),
                                actionY, actionW, 26};
            const bool hovered = hoveredRect(mouseX, mouseY, rect);
            shellvis::drawButton(ctx, rect, actions[i].label, hovered);
            ctx.addButton(UiButton{rect, actions[i].label, "options.cmd", actions[i].argument, -1,
                                    hovered});
        }

        static const TrainingAction specializations[] = {
            {"ESP. POSIÇÃO", "fcm26.training.spec.pos"},
            {"ESP. FINALIZAÇÃO", "fcm26.training.spec.fin"},
            {"ESP. DEFESA", "fcm26.training.spec.def"},
            {"ESP. FÍSICO", "fcm26.training.spec.fis"},
            {"ESP. LIDERANÇA", "fcm26.training.spec.lid"},
            {"ESP. CRIATIVIDADE", "fcm26.training.spec.cre"},
        };
        const int specGap = 6;
        const int specW = (evolution.w - 20 - 5 * specGap) / 6;
        const int specY = evolution.y + 116;
        for (std::size_t i = 0; i < sizeof(specializations) / sizeof(specializations[0]); ++i) {
            const SDL_Rect rect{evolution.x + 10 + static_cast<int>(i) * (specW + specGap), specY,
                                specW, 26};
            const bool hovered = hoveredRect(mouseX, mouseY, rect);
            shellvis::drawButton(ctx, rect, specializations[i].label, hovered);
            ctx.addButton(UiButton{rect, specializations[i].label, "options.cmd",
                                    specializations[i].argument, -1, hovered});
        }
    }

    const int listTop = evolution.y + evolution.h + 8;
    const int listBottom = footer.y - 8;
    SDL_Rect list{panel.x + 12, listTop, panel.w - 24, std::max(40, listBottom - listTop)};
    shellvis::drawPanel(ctx, list);
    ctx.textBold("Elenco", list.x + 10, list.y + 6, kText, 15);
    drawKeyCap(ctx, "R", list.x + list.w - 62, list.y + 3);
    ctx.text("descanso", list.x + list.w - 35, list.y + 7, kTextDim, 12);

    const int columnY = list.y + 32;
    const int rowHeight = 21;
    const int visible = std::max(1, (list.h - 38) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(squad.size()) - visible);
    const int offset = std::clamp(ctx.scrollOffset("training"), 0, maxOffset);
    ctx.setScrollOffset("training", offset);

    const int nameX = list.x + 10;
    const int positionX = list.x + 190;
    const int ovrX = list.x + 278;
    const int potentialX = list.x + 322;
    const int evolutionX = list.x + 368;
    const int fitnessX = list.x + 425;
    const int moraleX = list.x + 485;
    const int specializationX = list.x + 535;
    const int injuryX = list.x + list.w - 38;
    ctx.text("POS", positionX, columnY, kTextDim, 12);
    ctx.text("OVR", ovrX, columnY, kTextDim, 12);
    ctx.text("POT", potentialX, columnY, kTextDim, 12);
    ctx.text("Evol.", evolutionX, columnY, kTextDim, 12);
    ctx.text("Condição", fitnessX, columnY, kTextDim, 12);
    ctx.text("Moral", moraleX, columnY, kTextDim, 12);
    ctx.text("Esp.", specializationX, columnY, kTextDim, 12);

    for (std::size_t i = static_cast<std::size_t>(offset); i < squad.size(); ++i) {
        const int y = columnY + 18 + static_cast<int>(i - static_cast<std::size_t>(offset)) * rowHeight;
        if (y + rowHeight > list.y + list.h) break;
        const auto& player = squad[i];
        const bool selected = static_cast<int>(i) == selectedIndex;
        const SDL_Rect rowRect{list.x + 6, y - 2, list.w - 24, rowHeight - 2};
        if (selected) {
            ctx.selectionBar(rowRect);
        }
        ctx.text(clippedText(ctx, player.name, 170, 14), nameX, y,
                 player.injured ? kBad : (selected ? kText : kText), 14);
        ctx.text(fcm::positionName(player.position), positionX, y, kTextDim, 12);
        ctx.text(std::to_string(player.rating), ovrX, y, kText, 14);
        ctx.text(std::to_string(player.potential), potentialX, y, kText, 14);
        ctx.text(std::to_string(static_cast<int>(std::lround(player.developmentProgress * 100.0))) +
                     "%",
                 evolutionX, y, kGood, 12);
        ctx.text(std::to_string(player.fitness), fitnessX, y, kText, 14);
        ctx.text(std::to_string(player.morale), moraleX, y, kText, 14);
        const fcm::Specialization strongest =
            retraining.strongestSpecialization(static_cast<uint16_t>(player.id));
        ctx.text(std::to_string(retraining.specializationLevel(static_cast<uint16_t>(player.id),
                                                               strongest)),
                 specializationX, y, kAccent, 12);
        if (player.injured) {
            if (ctx.spriteReady("sprites/injuredicon.png")) {
                ctx.sprite("sprites/injuredicon.png", injuryX, y - 4, 28, 24);
            }
            ctx.text(std::string(fcm::injuryTypeName(player.injuryType)), injuryX - 92, y,
                     kBad, 12);
        }
        const bool hovered = hoveredRect(mouseX, mouseY, rowRect);
        ctx.addButton(UiButton{rowRect, player.name, "options.cmd",
                                "fcm26.training.pick." + std::to_string(i), -1, hovered});
    }
    ctx.scrollbar(list, offset, static_cast<int>(squad.size()), visible);
}

} // namespace fcm::ui
