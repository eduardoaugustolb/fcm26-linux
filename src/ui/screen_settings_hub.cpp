// Settings Hub: composição do prefab "Settings Panel" observado na spec
// analysis/ui/screens/settings-hub.json (referência 524x1136).

#include "screens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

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

constexpr int kLogicalWidth = 524;
constexpr int kLogicalHeight = 1136;

// Cor do Image raiz da spec (0.06733, 0.37816, 0.83962).
constexpr Color kHubBlue{17, 96, 214};
// Cor do botão "Delete Data" da spec (1.0, 0.14499, 0.0).
constexpr Color kDeleteOrange{255, 37, 0};
constexpr Color kHubBlack{0, 0, 0};

struct HubLayout {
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

HubLayout makeLayout(const SDL_Rect& area) {
    HubLayout layout;
    layout.scale = std::min(static_cast<float>(area.w) / kLogicalWidth,
                            static_cast<float>(area.h) / kLogicalHeight);
    layout.scale = std::max(0.1f, layout.scale);
    layout.offsetX = area.x + (area.w - layout.length(kLogicalWidth)) / 2;
    layout.offsetY = area.y + (area.h - layout.length(kLogicalHeight)) / 2;
    return layout;
}

void fillRect(UiContext& ctx, const HubLayout& layout, float x, float y, float w, float h,
              Color color) {
    const SDL_Rect rect = layout.rect(x, y, w, h);
    SDL_SetRenderDrawColor(ctx.renderer, color.r, color.g, color.b, 255);
    SDL_RenderFillRect(ctx.renderer, &rect);
}

void drawSprite(UiContext& ctx, const char* path, const HubLayout& layout, float x, float y,
                float w, float h) {
    if (ctx.spriteReady(path)) {
        ctx.sprite(path, layout.x(x), layout.y(y), layout.length(w), layout.length(h));
    }
}

int textWidth(UiContext& ctx, const HubLayout& layout, const std::string& value, int size) {
    return ctx.textWidth(value, layout.font(size));
}

void drawCentered(UiContext& ctx, const HubLayout& layout, const std::string& value,
                  float centerX, float y, Color color, int size, bool bold = false) {
    const int x = layout.x(centerX) -
                  (bold ? shellvis::titleWidth(ctx, value, layout.font(size))
                        : textWidth(ctx, layout, value, size)) / 2;
    if (bold) shellvis::drawTitle(ctx, value, x, layout.y(y), color, layout.font(size));
    else ctx.text(value, x, layout.y(y), color, layout.font(size));
}

void drawText(UiContext& ctx, const HubLayout& layout, const std::string& value, float x,
              float y, Color color, int size, bool bold = false) {
    if (bold) shellvis::drawTitle(ctx, value, layout.x(x), layout.y(y), color, layout.font(size));
    else ctx.text(value, layout.x(x), layout.y(y), color, layout.font(size));
}

void drawTextRight(UiContext& ctx, const HubLayout& layout, const std::string& value,
                    float rightX, float y, Color color, int size) {
    ctx.textRight(value, layout.x(rightX), layout.y(y), color, layout.font(size));
}

// Cartão do prefab: fundo "Square(9)" com o título centralizado no topo.
void drawCard(UiContext& ctx, const HubLayout& layout, float x, float y, float w, float h,
              const std::string& title, int titleSize) {
    fillRect(ctx, layout, x, y, w, h, kPanel);
    ctx.panel(layout.rect(x, y, w, h), kPanel, kPanelBorder);
    drawSprite(ctx, "sprites/Square_9_.png", layout, x, y, w, h);
    drawCentered(ctx, layout, title, kLogicalWidth / 2.0f, y, kText, titleSize, true);
}

void addButton(UiContext& ctx, const HubLayout& layout, float x, float y, float w, float h,
               const std::string& label, const std::string& action,
               const std::string& argument) {
    UiButton button;
    button.rect = layout.rect(x, y, w, h);
    button.label = label;
    button.action = action;
    button.argument = argument;
    ctx.addButton(button);
}

struct CountryEntry {
    const char* label;
    const char* sprite;
};

constexpr std::array<CountryEntry, 14> kCountries{{
    {"England", "sprites/England.png"},
    {"France", "sprites/France.png"},
    {"Germany", "sprites/Germany.png"},
    {"Italy", "sprites/Italy.png"},
    {"Spain", "sprites/Spain.png"},
    {"Portugal", "sprites/Portugal.png"},
    {"Netherlands", "sprites/Holland.png"},
    {"Turkey", "sprites/Turkey.png"},
    {"Russia", "sprites/Russia.png"},
    {"Scotland", "sprites/Scotland.png"},
    {"Brazil", "sprites/Brazil.png"},
    {"Argentina", "sprites/Agrentina.png"},
    {"Mexico", "sprites/Mexico.png"},
    {"America", "sprites/USA.png"},
}};


std::vector<std::string> wrapText(UiContext& ctx, const HubLayout& layout,
                                  const std::string& value, int size, int maxWidth) {
    std::vector<std::string> lines;
    std::string current;
    std::size_t start = 0;
    while (start < value.size()) {
        std::size_t space = value.find(' ', start);
        if (space == std::string::npos) space = value.size();
        const std::string word = value.substr(start, space - start);
        const std::string candidate = current.empty() ? word : current + " " + word;
        if (!current.empty() && textWidth(ctx, layout, candidate, size) > maxWidth) {
            lines.push_back(current);
            current = word;
        } else {
            current = candidate;
        }
        start = space + 1;
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}

} // namespace

void drawSettingsHubScreen(UiContext& ctx, const SDL_Rect& area) {
    const HubLayout layout = makeLayout(area);
    const fcm::Game& game = *ctx.game;
    const int leagueSize = static_cast<int>(game.league().size());
    const int userClub = std::clamp(game.userClub(), 0, std::max(0, leagueSize - 1));

    // Image raiz do prefab: gradiente azul de tela cheia.
    shellvis::drawBackground(ctx, area);

    // "Text - but": título "Settings" (Uni Sans Heavy 40, MiddleCenter).
    drawCentered(ctx, layout, "Settings", kLogicalWidth / 2.0f, 58, kText, 40, true);
    // Seção de configurações de jogo (rótulo do original).
    drawText(ctx, layout, "Game Settings", 14.8f, 100.0f, kTextDim, 14, false);

    // "Account Details": avatar + identificação real do técnico do usuário.
    constexpr float kCardX = 10.8f;
    constexpr float kCardW = 502.4f;
    drawCard(ctx, layout, kCardX, 112.4f, kCardW, 83.0f, "Player", 22);
    drawSprite(ctx, "sprites/home_icon__1_.png", layout, kCardX + kCardW - 52.0f, 124.0f, 44.0f,
               44.0f);
    drawSprite(ctx, "sprites/NewSquad.png", layout, 62.0f, 158.0f, 30.0f, 30.0f);
    drawText(ctx, layout, game.coachName(userClub), 100.0f, 163.0f, kText, 22, true);

    // "Preffered Country": 14 bandeiras observadas (7 colunas x 2 linhas).
    drawCard(ctx, layout, kCardX, 203.5f, kCardW, 195.9f, "Preferred Country", 20);
    const int selectedCountry =
        std::clamp(ctx.selected("settings.hub.country"), 0,
                   static_cast<int>(kCountries.size()) - 1);
    for (std::size_t i = 0; i < kCountries.size(); ++i) {
        const int column = static_cast<int>(i) % 7;
        const int row = static_cast<int>(i) / 7;
        const float x = 10.0f + column * 72.0f;
        const float y = 250.0f + row * 64.0f;
        const std::string label = kCountries[i].label;
        addButton(ctx, layout, x, y, 44.0f, 34.0f, label, "select-country", label);
        drawSprite(ctx, kCountries[i].sprite, layout, x, y, 44.0f, 34.0f);
        if (static_cast<int>(i) == selectedCountry) {
            drawSprite(ctx, "sprites/tick.png", layout, x + 27.0f, y - 13.0f, 25.0f, 25.0f);
        }
        drawCentered(ctx, layout, label, x + 22.0f, y + 36.0f, kText, 12);
    }

    // "Language": 12 opções observadas em duas colunas, com tick na selecionada.
    drawCard(ctx, layout, kCardX, 407.2f, kCardW, 161.6f, ctx.game->language() == "pt" ? "Idioma" : "Language", 20);
    const auto& languages = settingsLanguages();
    int selectedLanguage = 0;
    for (std::size_t i = 0; i < languages.size(); ++i) {
        if (languages[i].code == ctx.game->language()) {
            selectedLanguage = static_cast<int>(i);
            break;
        }
    }
    for (std::size_t i = 0; i < languages.size(); ++i) {
        const int column = static_cast<int>(i) % 2;
        const int row = static_cast<int>(i) / 2;
        const float x = 40.0f + column * 240.0f;
        const float y = 452.0f + row * 19.0f;
        const std::string label = languages[i].label;
        // English (UK) ocupa a coluna principal e English (US) a secundária,
        // alinhadas com o restante da lista de idiomas.
        const float displayX = languages[i].code == "en" ? 280.0f
                              : languages[i].code == "en-alt" ? 40.0f : x;
        const float buttonY = languages[i].code == "en" ? y - 20.0f : y;
        const float buttonH = languages[i].code == "en" ? 40.0f : 18.0f;
        addButton(ctx, layout, displayX - 20.0f, buttonY, 200.0f, buttonH, label,
                  "select-language", languages[i].code);
        drawSprite(ctx, "sprites/Badge7b.png", layout, displayX, y, 18.0f, 18.0f);
        drawText(ctx, layout, label, displayX + 24.0f, y + 2.0f, kText, 12);
        if (languages[i].code == "en") {
            drawText(ctx, layout, "ENG-GB", displayX + 142.0f, y + 2.0f, kTextDim, 11);
        } else if (languages[i].code == "en-alt") {
            drawText(ctx, layout, "ENG-US", displayX + 142.0f, y + 2.0f, kTextDim, 11);
        }
        if (static_cast<int>(i) == selectedLanguage) {
            drawSprite(ctx, "sprites/tick.png", layout, displayX - 20.0f, y - 3.0f, 18.0f, 18.0f);
        }
    }

    // "Options": Highlights, Game Speed e Audio, com o dataset real em destaque.
    drawCard(ctx, layout, kCardX, 575.1f, kCardW, 95.7f, "Options", 20);
    drawTextRight(ctx, layout, game.datasetName(), kCardX + kCardW - 12.0f, 580.0f, kTextDim, 12);
    const float optionWidth = (kCardW - 36.0f) / 3.0f;
    const char* optionLabels[3] = {"Highlights", "Game Speed", "Audio"};
    const char* optionArgs[3] = {"highlights", "game-speed", "audio"};
    for (int i = 0; i < 3; ++i) {
        const float x = kCardX + 12.0f + i * optionWidth;
        const float y = 620.0f;
        const std::string label = optionLabels[i];
        addButton(ctx, layout, x, y, optionWidth - 6.0f, 40.0f, label, "settings-option",
                  optionArgs[i]);
        fillRect(ctx, layout, x, y, optionWidth - 6.0f, 40.0f, kPanelAlt);
        drawSprite(ctx, "sprites/Square_3_.png", layout, x, y, optionWidth - 6.0f, 40.0f);
        drawCentered(ctx, layout, label, x + (optionWidth - 6.0f) / 2.0f, y + 14.0f, kText, 12);
        if (i == 2) {
            drawSprite(ctx, "sprites/audiooff.png", layout, x + optionWidth - 40.0f, y + 5.0f,
                       30.0f, 30.0f);
        }
    }

    // "Help": contato, política de privacidade e os três ícones sociais observados.
    drawCard(ctx, layout, kCardX, 677.2f, kCardW, 196.3f, "Need Help? - Get in touch!", 20);
    const float helpButtonWidth = (kCardW - 28.0f) / 2.0f;
    const float helpY = 721.0f;
    fillRect(ctx, layout, kCardX + 12.0f, helpY, helpButtonWidth, 60.0f, kPanelAlt);
    drawSprite(ctx, "sprites/Square_3_.png", layout, kCardX + 12.0f, helpY, helpButtonWidth,
               60.0f);
    drawSprite(ctx, "sprites/messages-icon---active.png", layout, kCardX + 18.0f, helpY + 10.0f,
               40.0f, 40.0f);
    drawText(ctx, layout, "Contact Support", kCardX + 64.0f, helpY + 20.0f, kText, 15);
    fillRect(ctx, layout, kCardX + 20.0f + helpButtonWidth, helpY, helpButtonWidth, 60.0f,
             kPanelAlt);
    drawSprite(ctx, "sprites/Square_3_.png", layout, kCardX + 20.0f + helpButtonWidth, helpY,
               helpButtonWidth, 60.0f);
    drawCentered(ctx, layout, "Privacy Policy", kCardX + 20.0f + helpButtonWidth + helpButtonWidth / 2.0f,
                 helpY + 20.0f, kText, 15);

    const float socialY = 808.0f;
    drawSprite(ctx, "sprites/Btn_Twitter.png", layout, 27.0f, socialY, 62.0f, 40.0f);
    drawSprite(ctx, "sprites/Btn_Facebook.png", layout, 89.0f, socialY, 62.0f, 40.0f);
    drawSprite(ctx, "sprites/FCMAppIcon512.png", layout, 151.0f, socialY, 62.0f, 40.0f);
    drawCentered(ctx, layout, "@clubsoccergame", 58.0f, 850.0f, kText, 12);
    drawCentered(ctx, layout, "Facebook", 120.0f, 850.0f, kText, 12);
    drawCentered(ctx, layout, "Forums", 182.0f, 850.0f, kText, 12);

    // "Button - Delete Data": aviso original, sem qualquer serviço de conta/IAP.
    constexpr float kDeleteY = 876.7f;
    drawSprite(ctx, "sprites/button-small-square.png", layout, kCardX, kDeleteY, kCardW, 102.4f);
    drawSprite(ctx, "sprites/construction_warning.png", layout, 36.0f, 893.0f, 70.0f, 70.0f);
    drawCentered(ctx, layout, "Delete Data", kLogicalWidth / 2.0f, 893.0f, kHubBlack, 26, true);
    drawCentered(ctx, layout, "Permissions", kLogicalWidth / 2.0f, 872.0f, kHubBlack, 14, false);
    const std::string warning =
        "Deleting your data can take up to 30 days and will permanetly delete your account and all "
        "data including purchases and cannot be undone.";
    const auto warningLines = wrapText(ctx, layout, warning, 12, 360);
    float warningY = 928.0f;
    for (const std::string& line : warningLines) {
        drawText(ctx, layout, line, 140.0f, warningY, kText, 12);
        warningY += 14.0f;
    }
    addButton(ctx, layout, kCardX, kDeleteY, kCardW, 102.4f, "Delete Data", "delete-data",
              "account");

    // "Options (1)": Back e Save & Exit Game, ancorados na base do painel.
    constexpr float kFooterY = 1047.2f;
    const SDL_Rect backRect = layout.rect(0.8f, kFooterY, 261.0f, 60.0f);
    shellvis::drawButton(ctx, backRect, "Back", shellvis::isHovered(backRect));
    drawSprite(ctx, "sprites/backarrow-normal.png", layout, 18.0f, kFooterY + 8.0f, 42.0f, 42.0f);
    addButton(ctx, layout, 0.8f, kFooterY, 261.0f, 60.0f, "Back", "tab", "main");

    const SDL_Rect saveRect = layout.rect(264.8f, kFooterY, 258.2f, 60.0f);
    shellvis::drawButton(ctx, saveRect, "Save & Exit Game", shellvis::isHovered(saveRect));
    addButton(ctx, layout, 264.8f, kFooterY, 258.2f, 60.0f, "Save & Exit Game", "save", "");
}

int settingsHubCountryIndex(const std::string& label) {
    for (std::size_t i = 0; i < kCountries.size(); ++i) {
        if (kCountries[i].label == label) return static_cast<int>(i);
    }
    return -1;
}

int settingsHubLanguageIndex(const std::string& label) {
    const auto& languages = settingsLanguages();
    for (std::size_t i = 0; i < languages.size(); ++i) {
        if (label == languages[i].label) return static_cast<int>(i);
    }
    return -1;
}

} // namespace fcm::ui
