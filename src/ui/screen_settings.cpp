// Settings/Options recriados a partir do prefab "Settings Panel" observado.

#include <algorithm>
#include <array>
#include <string>

#include "screens.hpp"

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
    {"Holland", "sprites/Holland.png"},
    {"Turkey", "sprites/Turkey.png"},
    {"Russia", "sprites/Russia.png"},
    {"Scotland", "sprites/Scotland.png"},
    {"Brazil", "sprites/Brazil.png"},
    {"Argentina", "sprites/Agrentina.png"},
    {"Mexico", "sprites/Mexico.png"},
    {"America", "sprites/USA.png"},
}};


void centeredText(UiContext& ctx, const std::string& value, const SDL_Rect& rect, Color color,
                  int size) {
    ctx.text(value, rect.x + std::max(0, (rect.w - ctx.textWidth(value, size)) / 2),
             rect.y + std::max(0, (rect.h - size) / 2), color, size);
}

UiButton makeButton(const SDL_Rect& rect, const std::string& label, const std::string& action,
                    const std::string& argument) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    return button;
}

void addSettingsButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                       const std::string& action = "tab",
                       const std::string& argument = "settings") {
    const UiButton button = makeButton(rect, label, action, argument);
    shellvis::drawButton(ctx, rect, label, shellvis::isHovered(rect));
    ctx.addButton(button);
}

void addSpriteButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
                     const std::string& sprite, const std::string& action = "tab",
                     const std::string& argument = "settings") {
    const UiButton button = makeButton(rect, label, action, argument);
    if (ctx.spriteReady(sprite)) ctx.sprite(sprite, rect.x, rect.y, rect.w, rect.h);
    else ctx.panel(rect, kPanelAlt, kPanelBorder);
    centeredText(ctx, label, rect, kText, 13);
    ctx.addButton(button);
}

void drawSection(UiContext& ctx, const SDL_Rect& rect, const std::string& title) {
    ctx.panel(rect, kPanel, kPanelBorder);
    shellvis::drawTitle(ctx, title, rect.x + 16, rect.y + 12, kAccent, 17);
    ctx.panel(SDL_Rect{rect.x + 16, rect.y + 36, rect.w - 32, 1}, kPanelBorder, kPanelBorder);
}

} // namespace

const std::vector<SettingsLanguage>& settingsLanguages() {
    static const std::vector<SettingsLanguage> languages(
        kSettingsLanguages.begin(), kSettingsLanguages.end());
    return languages;
}

std::string countryLabel(const std::string& label) {
    static const std::pair<const char*, const char*> names[] = {
        {"England", "Inglaterra"}, {"France", "França"},   {"Germany", "Alemanha"},
        {"Italy", "Itália"},       {"Spain", "Espanha"},   {"Portugal", "Portugal"},
        {"Holland", "Holanda"},    {"Turkey", "Turquia"},  {"Russia", "Rússia"},
        {"Scotland", "Escócia"},   {"Brazil", "Brasil"},   {"Argentina", "Argentina"},
        {"Mexico", "México"},      {"America", "EUA"},
    };
    for (const auto& [key, value] : names) {
        if (label == key) return value;
    }
    return label;
}

std::string languageLabel(const SettingsLanguage& language) {
    if (language.code == "en") return "Inglês (Reino Unido)";
    if (language.code == "en-alt") return "Inglês (EUA)";
    if (language.code == "fr") return "Francês";
    if (language.code == "it") return "Italiano";
    if (language.code == "de") return "Alemão";
    if (language.code == "nl") return "Holandês";
    if (language.code == "pt") return "Português";
    if (language.code == "tr") return "Turco";
    if (language.code == "ru") return "Russo";
    if (language.code == "zh") return "Chinês";
    if (language.code == "es") return "Espanhol";
    if (language.code == "ko") return "Coreano";
    return language.label;
}

void drawSettingsScreen(UiContext& ctx, const SDL_Rect& area) {
    ctx.panel(area, kBackground, kBackground);

    ctx.sprite("sprites/settings.png", area.x + 18, area.y + 7, 34, 34);
    shellvis::drawTitle(ctx, "Configurações", area.x + 62, area.y + 10, kText, 26);

    const int gap = 14;
    const int columnWidth = (area.w - gap * 3) / 3;
    const int leftX = area.x + gap;
    const int middleX = leftX + columnWidth + gap;
    const int rightX = middleX + columnWidth + gap;
    const int contentY = area.y + 58;
    const int contentH = area.h - 70;

    // Account Details: avatar original e id observado sob o texto "Player".
    SDL_Rect account{leftX, contentY, columnWidth, 92};
    drawSection(ctx, account, "Conta");
    ctx.sprite("sprites/NewSquad.png", account.x + 14, account.y + 39, 24, 32);
    ctx.text("......................", account.x + 48, account.y + 44, kTextDim, 14);

    // Preferred Country: 14 bandeiras e o tick original, em duas fileiras.
    SDL_Rect preferred{leftX, account.y + account.h + gap, columnWidth, 190};
    drawSection(ctx, preferred, "País preferido");
    const int countryCellW = (preferred.w - 24) / 7;
    const int countryCellH = 66;
    const int selectedCountry = std::clamp(ctx.selected("settings.country"), 0,
                                           static_cast<int>(kCountries.size()) - 1);
    for (std::size_t i = 0; i < kCountries.size(); ++i) {
        const int column = static_cast<int>(i) % 7;
        const int row = static_cast<int>(i) / 7;
        const int x = preferred.x + 12 + column * countryCellW;
        const int y = preferred.y + 40 + row * countryCellH;
        const SDL_Rect flagRect{x, y, countryCellW - 4, 34};
        const std::string label = countryLabel(kCountries[i].label);
        const UiButton button = makeButton(flagRect, label, "tab", "settings");
        ctx.button(flagRect, "", false);
        ctx.sprite(kCountries[i].sprite, x + 3, y, 30, 30);
        if (static_cast<int>(i) == selectedCountry) {
            ctx.sprite("sprites/tick.png", x + 28, y - 1, 17, 17);
        }
        centeredText(ctx, label, SDL_Rect{x, y + 32, countryCellW - 4, 18}, kText, 11);
        ctx.addButton(button);
    }

    // Language: os 12 rótulos observados, em duas colunas.
    SDL_Rect language{leftX, preferred.y + preferred.h + gap, columnWidth,
                      std::max(240, area.y + area.h - (preferred.y + preferred.h + gap) - 14)};
    drawSection(ctx, language, ctx.game->language() == "pt" ? "Idioma" : "Language");
    const int languageCellW = (language.w - 24) / 2;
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
        const int x = language.x + 12 + column * languageCellW;
        const int y = language.y + 42 + row * 29;
        const SDL_Rect languageRect{x, y, languageCellW - 6, 26};
        const std::string label = languageLabel(languages[i]);
        const UiButton button = makeButton(languageRect, label, "select-language",
                                           languages[i].code);
        ctx.button(languageRect, "", false);
        if (static_cast<int>(i) == selectedLanguage) {
            ctx.sprite("sprites/tick.png", languageRect.x + languageRect.w - 19,
                       languageRect.y + 4, 17, 17);
        }
        ctx.text(label, languageRect.x + 10, languageRect.y + 6, kText, 12);
        ctx.addButton(button);
    }

    // Select Game Data: as duas opções reais da spec e os ícones de seleção.
    SDL_Rect gameData{middleX, contentY, columnWidth, 176};
    drawSection(ctx, gameData, "Dados do jogo");
    const int dataWidth = (gameData.w - 30) / 2;
    const SDL_Rect launch{gameData.x + 12, gameData.y + 42, dataWidth, 86};
    const SDL_Rect latest{gameData.x + 18 + dataWidth, gameData.y + 42, dataWidth, 86};
    addSpriteButton(ctx, launch, "Dados iniciais", "sprites/Square_6_.png", "dataset", "first");
    ctx.text("31/12/2025", launch.x + 8, launch.y + 58, kTextDim, 12);
    addSpriteButton(ctx, latest, "Dados recentes", "sprites/Square_6_.png", "dataset",
                    "second");
    ctx.text("31/1/2026", latest.x + 8, latest.y + 58, kTextDim, 12);
    if (ctx.game->dataset() == fcm::DataSetChoice::First) {
        ctx.sprite("sprites/tick.png", launch.x + launch.w - 22, launch.y + 6, 18, 18);
    } else {
        ctx.sprite("sprites/tick.png", latest.x + latest.w - 22, latest.y + 6, 18, 18);
    }

    // Options: botões observados, incluindo o toggle de áudio e o botão
    // "Game Settings" do grupo de debug do prefab.
    SDL_Rect options{middleX, gameData.y + gameData.h + gap, columnWidth, 214};
    drawSection(ctx, options, "Opções");
    const int optionWidth = (options.w - 24) / 2;
    const SDL_Rect highlights{options.x + 12, options.y + 42, optionWidth, 36};
    const SDL_Rect gameSpeed{options.x + 18 + optionWidth, options.y + 42, optionWidth, 36};
    const SDL_Rect audio{options.x + 12, options.y + 86, options.w - 24, 36};
    const SDL_Rect gameSettings{options.x + 12, options.y + 130, options.w - 24, 36};
    addSpriteButton(ctx, highlights, "Destaques", "sprites/Square_3_.png");
    addSpriteButton(ctx, gameSpeed, "Velocidade do jogo", "sprites/Square_3_.png");
    addSpriteButton(ctx, audio, "Áudio", "sprites/Square_3_.png");
    addSpriteButton(ctx, gameSettings, "Configurações do jogo", "sprites/Square_3_.png");
    ctx.sprite("sprites/audiooff.png", audio.x + audio.w - 34, audio.y + 4, 28, 28);

    // Delete Data: botão e aviso observados no prefab ("Button - Delete Data").
    SDL_Rect deleteData{middleX, options.y + options.h + gap, columnWidth, 118};
    drawSection(ctx, deleteData, "Excluir dados");
    const SDL_Rect deleteButton{deleteData.x + 12, deleteData.y + 40, deleteData.w - 24, 36};
    addSettingsButton(ctx, deleteButton, "Excluir dados", "delete-data");
    const std::string warning =
        "A exclusão dos seus dados pode levar até 30 dias e apaga permanentemente sua conta e "
        "todos os dados, incluindo compras. Esta ação não pode ser desfeita.";
    int warningY = deleteButton.y + deleteButton.h + 6;
    {
        const int maxWidth = deleteData.w - 24;
        std::string line;
        std::size_t position = 0;
        while (position < warning.size() && warningY < deleteData.y + deleteData.h - 4) {
            const std::size_t space = warning.find(' ', position);
            const std::size_t end = space == std::string::npos ? warning.size() : space;
            const std::string word = warning.substr(position, end - position);
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && ctx.textWidth(candidate, 10) > maxWidth) {
                ctx.text(line, deleteData.x + 12, warningY, kTextDim, 10);
                warningY += 13;
                line = word;
            } else {
                line = candidate;
            }
            position = end + 1;
        }
        if (!line.empty() && warningY < deleteData.y + deleteData.h - 4) {
            ctx.text(line, deleteData.x + 12, warningY, kTextDim, 10);
        }
    }

    // Permissions: botão full-width observado no "Button Group (3)".
    SDL_Rect permissions{middleX, deleteData.y + deleteData.h + gap, columnWidth, 92};
    drawSection(ctx, permissions, "Permissões");
    const SDL_Rect permissionsButton{permissions.x + 12, permissions.y + 40, permissions.w - 24,
                                     36};
    addSettingsButton(ctx, permissionsButton, "Permissões");

    // Options (1): Back e Save & Exit Game, observados abaixo das opções.
    SDL_Rect optionsFooter{middleX, permissions.y + permissions.h + gap, columnWidth,
                           std::max(92, area.y + area.h - (permissions.y + permissions.h + gap) - 14)};
    drawSection(ctx, optionsFooter, "Opções");
    const int footerButtonWidth = (optionsFooter.w - 34) / 2;
    const SDL_Rect back{optionsFooter.x + 12, optionsFooter.y + 42, footerButtonWidth, 40};
    const SDL_Rect save{optionsFooter.x + 22 + footerButtonWidth, optionsFooter.y + 42,
                        footerButtonWidth, 40};
    addSettingsButton(ctx, back, "Voltar", "tab", "main");
    if (ctx.spriteReady("sprites/backarrow-normal.png")) {
        ctx.sprite("sprites/backarrow-normal.png", back.x + 6, back.y + 6, 28, 28);
    }
    addSettingsButton(ctx, save, "Salvar e sair", "save");

    // Help: rótulos e ícones observados. Legal/contato são apenas listados.
    SDL_Rect help{rightX, contentY, columnWidth, contentH};
    drawSection(ctx, help, "Precisa de ajuda? Fale com a gente!");
    const int helpButtonWidth = (help.w - 34) / 2;
    const SDL_Rect contact{help.x + 12, help.y + 48, helpButtonWidth, 42};
    const SDL_Rect privacy{help.x + 22 + helpButtonWidth, help.y + 48, helpButtonWidth, 42};
    ctx.sprite("sprites/messages-icon---active.png", contact.x + 6, contact.y + 3, 36, 36);
    ctx.text("Falar com suporte", contact.x + 48, contact.y + 13, kText, 13);
    ctx.text("Política de privacidade", privacy.x + 10, privacy.y + 13, kText, 13);

    const int socialSize = 40;
    const int socialY = help.y + 108;
    const int socialX = help.x + 18;
    ctx.sprite("sprites/Btn_Twitter.png", socialX, socialY, socialSize, socialSize);
    ctx.sprite("sprites/Btn_Facebook.png", socialX + 84, socialY, 28, socialSize);
    ctx.sprite("sprites/FCMAppIcon512.png", socialX + 168, socialY, socialSize, socialSize);
    ctx.text("Twitter", socialX, socialY + 48, kTextDim, 11);
    ctx.text("Facebook", socialX + 80, socialY + 48, kTextDim, 11);
    ctx.text("App", socialX + 170, socialY + 48, kTextDim, 11);
}

} // namespace fcm::ui
