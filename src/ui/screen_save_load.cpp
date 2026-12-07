// Tela SAVE/LOAD recriada a partir do prefab "LoadSaveGamePopup" observado.
// A versão do port usa somente o save local, sem conta, VIP ou nuvem.

#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

namespace fcm::ui {
namespace shellvis {
void enableBlend(UiContext& ctx);
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawTitle(UiContext& ctx, const std::string& value, int x, int y, Color color, int size);
int titleWidth(UiContext& ctx, const std::string& value, int size);
void drawTitleCentered(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                       int size);
void drawPanel(UiContext& ctx, const SDL_Rect& rect);
void drawLightPanel(UiContext& ctx, const SDL_Rect& rect);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
void drawButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
void drawBlueButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, bool hovered);
bool isHovered(const SDL_Rect& rect);
void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument);
} // namespace shellvis


namespace {

constexpr int kReferenceWidth = 524;
constexpr int kReferenceHeight = 1136;

Color originalColor(const char* hex) {
    Color color{};
    parseHexColor(hex, color);
    return color;
}

const Color kOriginalBackground = originalColor("#0B0B0B");
const Color kOriginalWhite = originalColor("#FFFFFF");
const Color kOriginalGrey = originalColor("#808080");
const Color kOriginalBlue = originalColor("#1C5ECA");
const Color kOriginalDarkBlue = originalColor("#182359");

class ReferenceCanvas {
public:
    explicit ReferenceCanvas(const SDL_Rect& area) {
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

    void text(UiContext& ctx, const std::string& value, int x, int y, Color color,
              int size) const {
        ctx.text(value, this->x(x), this->y(y), color, font(size));
    }

    void textBold(UiContext& ctx, const std::string& value, int x, int y, Color color,
                  int size) const {
        shellvis::drawTitle(ctx, value, this->x(x), this->y(y), color, font(size));
    }

    void textCenter(UiContext& ctx, const std::string& value, int center, int y, Color color,
                    int size) const {
        ctx.text(value, this->x(center) - ctx.textWidth(value, font(size)) / 2, this->y(y), color,
                 font(size));
    }

    void textRight(UiContext& ctx, const std::string& value, int right, int y, Color color,
                   int size) const {
        ctx.textRight(value, this->x(right), this->y(y), color, font(size));
    }

    void sprite(UiContext& ctx, const std::string& path, int x, int y, int w, int h) const {
        if (ctx.spriteReady(path)) ctx.sprite(path, this->x(x), this->y(y), length(w), length(h));
    }

private:
    float scale_{1.0F};
    int originX_{};
    int originY_{};
};

bool hoveredRect(int mouseX, int mouseY, const SDL_Rect& rect) {
    return mouseX >= rect.x && mouseX < rect.x + rect.w && mouseY >= rect.y &&
           mouseY < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, bool hovered) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.hovered = hovered;
    ctx.addButton(button);
}

} // namespace

void drawSaveLoadScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);

    const ReferenceCanvas canvas(area);
    const fcm::Game& game = *ctx.game;
    const auto& league = game.league();
    const int clubIndex = game.userClub();
    const std::string clubName = league.empty() || clubIndex < 0 ||
                                         clubIndex >= static_cast<int>(league.size())
                                     ? std::string()
                                     : league[static_cast<std::size_t>(clubIndex)].name;
    const std::string coach = game.coachName(clubIndex);
    const std::string round = game.nextRoundLabel();

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);

    const int controlsY = 680;
    const int controlsHeight = 56;
    const int controlsWidth = 244;
    const SDL_Rect saveRect = canvas.rect(18, controlsY, controlsWidth, controlsHeight);
    const SDL_Rect loadRect = canvas.rect(262, controlsY, controlsWidth, controlsHeight);

    // O shell executa game.save() no clique; o indicador "Saving..." aparece
    // enquanto a gravação do arquivo local é confirmada.
    static std::string lastStatus;
    static Uint32 savingUntil = 0;
    static std::filesystem::file_time_type lastSaveWrite{};
    if (ctx.status != lastStatus) {
        if (ctx.status == "Carreira salva.") savingUntil = SDL_GetTicks() + 1000;
        lastStatus = ctx.status;
    }
    const std::filesystem::path savePath = fcm::defaultSavePath();
    if (std::filesystem::exists(savePath)) {
        std::error_code error;
        const std::filesystem::file_time_type writeTime =
            std::filesystem::last_write_time(savePath, error);
        if (!error && writeTime != lastSaveWrite) {
            lastSaveWrite = writeTime;
            savingUntil = SDL_GetTicks() + 1000;
        }
    }

    // Fundo e cabeçalho observados no prefab.
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent70_.png", 0, 0, kReferenceWidth,
                  kReferenceHeight - 40);
    canvas.sprite(ctx, "sprites/FCM26logo.png", 0, 0, kReferenceWidth, 121);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent20_.png", 0, 78, kReferenceWidth, 47);
    canvas.textCenter(ctx, "Choose File To Load", 262, 88, kOriginalWhite, 18);

    // Identificação do jogador no canto superior direito.
    canvas.sprite(ctx, "sprites/NewSquad.png", 270, 9, 12, 12);
    canvas.text(ctx, "0000000", 284, 5, kOriginalWhite, 14);

    // As duas entradas de arquivo observadas no prefab local.
    const SDL_Rect deviceSave = canvas.rect(0, 300, kReferenceWidth, 140);
    const SDL_Rect localLoad = canvas.rect(0, 460, kReferenceWidth, 140);
    ctx.sprite("sprites/Square_8_.png", deviceSave.x, deviceSave.y, deviceSave.w, deviceSave.h);
    SDL_SetRenderDrawColor(ctx.renderer, kOriginalDarkBlue.r, kOriginalDarkBlue.g,
                           kOriginalDarkBlue.b, 255);
    SDL_RenderFillRect(ctx.renderer, &localLoad);
    canvas.sprite(ctx, "sprites/WhiteCard_Transparent20_.png", 0, 460, kReferenceWidth, 140);

    canvas.textBold(ctx, "Temporada " + std::to_string(game.seasonNumber()), 18, 320,
                    kOriginalWhite, 20);
    canvas.text(ctx, clubName, 18, 350, kOriginalWhite, 15);
    canvas.text(ctx, "Elenco: " + std::to_string(game.squad().size()), 18, 376, kOriginalGrey, 14);
    canvas.text(ctx, "Técnico: " + coach, 18, 402, kOriginalGrey, 14);

    canvas.textBold(ctx, "Local save", 18, 480, kOriginalWhite, 20);
    canvas.text(ctx, clubName, 18, 510, kOriginalWhite, 15);
    canvas.text(ctx, "Próximo: " + round, 18, 536, kOriginalGrey, 14);
    canvas.text(ctx, "Elenco: " + std::to_string(game.squad().size()), 18, 562, kOriginalGrey, 14);

    const std::filesystem::path saveFile = fcm::defaultSavePath();
    std::string saveInfo = "Save: nenhum arquivo local";
    if (std::filesystem::exists(saveFile)) {
        std::error_code error;
        const std::uintmax_t bytes = std::filesystem::file_size(saveFile, error);
        if (!error) {
            saveInfo = "Save: " + std::to_string(bytes) + " bytes";
        } else {
            saveInfo = "Save: arquivo local";
        }
    }
    canvas.text(ctx, saveInfo, 18, 586, kOriginalGrey, 14);

    // SAVE e LOAD controlam o arquivo local "fcm26-save.txt".
    const bool saveHovered = hoveredRect(mouseX, mouseY, saveRect);
    const bool loadHovered = hoveredRect(mouseX, mouseY, loadRect);
    shellvis::drawButton(ctx, saveRect, "SAVE", saveHovered);
    shellvis::drawButton(ctx, loadRect, "LOAD", loadHovered);
    addButton(ctx, saveRect, "SAVE", "save", saveHovered);
    addButton(ctx, loadRect, "LOAD", "load", loadHovered);

    // Rodapé local observado; nenhuma ação de serviço externo é registrada.
    canvas.sprite(ctx, "sprites/Square_9_.png", 0, 950, kReferenceWidth, 60);
    canvas.sprite(ctx, "sprites/England.png", 20, 970, 30, 20);
    canvas.sprite(ctx, "sprites/settings.png", 476, 967, 30, 30);
    canvas.sprite(ctx, "sprites/backarrow-normal.png", 470, 1060, 40, 40);

    if (SDL_GetTicks() < savingUntil) {
        const Color savingColor = originalColor("#FFCC20");
        canvas.textCenter(ctx, "Saving...", 262, 128, savingColor, 20);
    }
}

} // namespace fcm::ui
