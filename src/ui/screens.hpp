// Telas do port. Cada tela vive no seu próprio arquivo (src/ui/screen_*.cpp)
// para permitir implementação paralela sem conflito.
//
// Contrato: a função desenha apenas dentro de `area` e registra os botões
// clicáveis em `ctx.buttons` (ação semântica + argumento).

#pragma once

#include "ui.hpp"

#include <array>
#include <string>
#include <vector>

namespace fcm::ui {

// Shell da aplicação (barras superior/inferior).
void drawTopBar(UiContext& ctx);
void drawBottomBar(UiContext& ctx);

// Telas.
void drawMainScreen(UiContext& ctx, const SDL_Rect& area);
void drawSquadScreen(UiContext& ctx, const SDL_Rect& area);
void drawMarketScreen(UiContext& ctx, const SDL_Rect& area);
void drawVaultScreen(UiContext& ctx, const SDL_Rect& area);
void drawCupsScreen(UiContext& ctx, const SDL_Rect& area);
void drawTacticsScreen(UiContext& ctx, const SDL_Rect& area);
void drawTrainingScreen(UiContext& ctx, const SDL_Rect& area);
void drawStaffScreen(UiContext& ctx, const SDL_Rect& area);
void drawFinanceScreen(UiContext& ctx, const SDL_Rect& area);
void drawCalendarScreen(UiContext& ctx, const SDL_Rect& area);
void drawLeagueScreen(UiContext& ctx, const SDL_Rect& area);
void drawSettingsScreen(UiContext& ctx, const SDL_Rect& area);
void drawAcademyScreen(UiContext& ctx, const SDL_Rect& area);
void drawScoutingScreen(UiContext& ctx, const SDL_Rect& area);
void drawBudgetsScreen(UiContext& ctx, const SDL_Rect& area);
void drawPlayerDetailScreen(UiContext& ctx, const SDL_Rect& area);
void drawPreMatchScreen(UiContext& ctx, const SDL_Rect& area);
void drawMatchStatsScreen(UiContext& ctx, const SDL_Rect& area);
void drawPostMatchScreen(UiContext& ctx, const SDL_Rect& area);
void drawFixturesResultsScreen(UiContext& ctx, const SDL_Rect& area);
void drawTeamScreen(UiContext& ctx, const SDL_Rect& area);
void drawMessagesScreen(UiContext& ctx, const SDL_Rect& area);

// Telas da onda 3/4 (fluxo, conta e ajustes).
void drawHelpScreen(UiContext& ctx, const SDL_Rect& area);
void drawOptionsScreen(UiContext& ctx, const SDL_Rect& area);
void drawSaveLoadScreen(UiContext& ctx, const SDL_Rect& area);
void drawEndGameScreen(UiContext& ctx, const SDL_Rect& area);
void drawTransferOfferScreen(UiContext& ctx, const SDL_Rect& area);
void drawTransferRoomScreen(UiContext& ctx, const SDL_Rect& area);
void drawHalfTimeScreen(UiContext& ctx, const SDL_Rect& area);
void drawTutorialScreen(UiContext& ctx, const SDL_Rect& area);
void drawSelectDatasetScreen(UiContext& ctx, const SDL_Rect& area);
void drawProfileScreen(UiContext& ctx, const SDL_Rect& area);
void drawRewardsScreen(UiContext& ctx, const SDL_Rect& area);
void drawSettingsHubScreen(UiContext& ctx, const SDL_Rect& area);
void drawStartGameScreen(UiContext& ctx, const SDL_Rect& area);
void drawProcessingScreen(UiContext& ctx, const SDL_Rect& area);

// Fluxo de entrada local (sem login Google/Play Games e sem IAP).
void drawLoginScreen(UiContext& ctx, const SDL_Rect& area);
void drawLoginEmailScreen(UiContext& ctx, const SDL_Rect& area);
void drawCreateAccountScreen(UiContext& ctx, const SDL_Rect& area, bool choosingClub);

// Indice de um pais/idioma pelos rotulos usados na tela de ajustes.
int settingsHubCountryIndex(const std::string& label);
int settingsHubLanguageIndex(const std::string& label);

struct SettingsLanguage {
    std::string label;
    std::string code;
};

// Os 12 idiomas recuperados da tabela I2Languages do jogo original.
inline constexpr std::array<SettingsLanguage, 12> kSettingsLanguages{{
    {"English (UK)", "en"},
    {"English (US)", "en-alt"},
    {"French", "fr"},
    {"Italian", "it"},
    {"German", "de"},
    {"Dutch", "nl"},
    {"Portuguese", "pt"},
    {"Turkish", "tr"},
    {"Russian", "ru"},
    {"Chinese", "zh"},
    {"Spanish", "es"},
    {"Korean", "ko"},
}};

const std::vector<SettingsLanguage>& settingsLanguages();

} // namespace fcm::ui
