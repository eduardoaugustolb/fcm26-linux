// Interface gráfica (SDL2 + FreeType) do FCM26 nativo Linux.
//
// Reaproveita a camada de regras em src/game.* — esta camada é só apresentação:
// hub, elenco, mercado, copas, calendário, táticas, treino e o Depósito (com
// botões clicáveis que entregam o item imediatamente, sem qualquer pagamento
// ou serviço Google).
//
// Layout em retrato 524x1136, igual à resolução de referência do original
// Android (ver analysis/ui/screens/*.json).

#include <SDL.h>
#include <SDL2/SDL_image.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "audio.hpp"
#include "ui/screens.hpp"
#include "ui/ui.hpp"

namespace {

namespace fc = fcm;
namespace ui = fcm::ui;

enum class Screen { Main, Squad, Market, Vault, Cups, Tactics, Training, Staff, Finance, Calendar,
                    League, Settings, Academy, Scouting, Budgets, PlayerDetail, PreMatch,
                    MatchStats, PostMatch, FixturesResults, Team, Messages,
                    Help, Options, SaveLoad, EndGame, TransferOffer, TransferRoom, HalfTime,
                    Tutorial, SelectDataset, Profile, Rewards, SettingsHub, StartGame, Processing,
                    Login, LoginEmail, CreateAccount };

const char* screenId(Screen screen) {
    switch (screen) {
    case Screen::Squad: return "squad";
    case Screen::Market: return "market";
    case Screen::Vault: return "vault";
    case Screen::Cups: return "cups";
    case Screen::Tactics: return "tactics";
    case Screen::Training: return "training";
    case Screen::Staff: return "staff";
    case Screen::Finance: return "finance";
    case Screen::Calendar: return "calendar";
    case Screen::League: return "league";
    case Screen::Settings: return "settings";
    case Screen::Academy: return "academy";
    case Screen::Scouting: return "scouting";
    case Screen::Budgets: return "budgets";
    case Screen::PlayerDetail: return "player-detail";
    case Screen::PreMatch: return "pre-match";
    case Screen::MatchStats: return "match-stats";
    case Screen::PostMatch: return "post-match";
    case Screen::FixturesResults: return "fixtures-results";
    case Screen::Team: return "team";
    case Screen::Messages: return "messages";
    case Screen::Help: return "help";
    case Screen::Options: return "options";
    case Screen::SaveLoad: return "save-load";
    case Screen::EndGame: return "end-game";
    case Screen::TransferOffer: return "transfer-offer";
    case Screen::TransferRoom: return "transfer-room";
    case Screen::HalfTime: return "half-time";
    case Screen::Tutorial: return "tutorial";
    case Screen::SelectDataset: return "select-dataset";
    case Screen::Profile: return "profile";
    case Screen::Rewards: return "rewards";
    case Screen::SettingsHub: return "settings-hub";
    case Screen::StartGame: return "start-game";
    case Screen::Processing: return "processing";
    case Screen::Login: return "login";
    case Screen::LoginEmail: return "login-email";
    case Screen::CreateAccount: return "create-account";
    case Screen::Main:
    default: return "main";
    }
}

bool screenFromId(const std::string& id, Screen& out) {
    if (id == "squad") out = Screen::Squad;
    else if (id == "market") out = Screen::Market;
    else if (id == "vault") out = Screen::Vault;
    else if (id == "cups") out = Screen::Cups;
    else if (id == "tactics") out = Screen::Tactics;
    else if (id == "training") out = Screen::Training;
    else if (id == "staff") out = Screen::Staff;
    else if (id == "finance") out = Screen::Finance;
    else if (id == "calendar") out = Screen::Calendar;
    else if (id == "league") out = Screen::League;
    else if (id == "settings") out = Screen::Settings;
    else if (id == "academy") out = Screen::Academy;
    else if (id == "scouting") out = Screen::Scouting;
    else if (id == "budgets") out = Screen::Budgets;
    else if (id == "player-detail") out = Screen::PlayerDetail;
    else if (id == "pre-match") out = Screen::PreMatch;
    else if (id == "match-stats") out = Screen::MatchStats;
    else if (id == "post-match") out = Screen::PostMatch;
    else if (id == "fixtures-results") out = Screen::FixturesResults;
    else if (id == "team") out = Screen::Team;
    else if (id == "messages") out = Screen::Messages;
    else if (id == "help") out = Screen::Help;
    else if (id == "options") out = Screen::Options;
    else if (id == "save-load") out = Screen::SaveLoad;
    else if (id == "end-game") out = Screen::EndGame;
    else if (id == "transfer-offer") out = Screen::TransferOffer;
    else if (id == "transfer-room") out = Screen::TransferRoom;
    else if (id == "half-time") out = Screen::HalfTime;
    else if (id == "tutorial") out = Screen::Tutorial;
    else if (id == "select-dataset") out = Screen::SelectDataset;
    else if (id == "profile") out = Screen::Profile;
    else if (id == "rewards") out = Screen::Rewards;
    else if (id == "settings-hub") out = Screen::SettingsHub;
    else if (id == "start-game") out = Screen::StartGame;
    else if (id == "processing") out = Screen::Processing;
    else if (id == "login") out = Screen::Login;
    else if (id == "login-email") out = Screen::LoginEmail;
    else if (id == "create-account") out = Screen::CreateAccount;
    else if (id == "main") out = Screen::Main;
    else return false;
    return true;
}

class Ui {
public:
    int run(fc::Game& game, const std::filesystem::path& dataDir) {
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            std::fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
            return 1;
        }
        int windowWidth = ui::kWindowWidth;
        int windowHeight = ui::kWindowHeight;
        if (const char* requested = std::getenv("FCM26_WINDOW_WIDTH")) {
            const int parsed = std::atoi(requested);
            if (parsed >= 1024) windowWidth = parsed;
        }
        if (const char* requested = std::getenv("FCM26_WINDOW_HEIGHT")) {
            const int parsed = std::atoi(requested);
            if (parsed >= 640) windowHeight = parsed;
        }
        window_.reset(SDL_CreateWindow("FCM26 — porta nativa Linux",
                                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                              windowWidth, windowHeight,
                                              SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE));
        SDL_Window* window = window_.get();
        if (!window) {
            std::fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
            return 1;
        }
        SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
        if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        if (!renderer) {
            std::fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
            return 1;
        }
        renderer_.reset(renderer);
        // Mantém o layout lógico e as coordenadas de clique ao redimensionar.
        SDL_RenderSetLogicalSize(renderer, ctx_.viewportWidth, ctx_.viewportHeight);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");

        game.load(dataDir);
        if (char* folder = SDL_GetPrefPath("fcm26", "port")) {
            languagePath_ = std::filesystem::path(folder) / "language";
            SDL_free(folder);
        }
        std::string language;
        std::ifstream(languagePath_) >> language;
        if (std::getenv("FCM26_SCREENSHOT")) {
            if (const char* requested = std::getenv("FCM26_SHOT_LANGUAGE")) language = requested;
        }
        if (language.empty()) language = "pt";
        const bool supportedLanguage = std::any_of(
            ui::settingsLanguages().begin(), ui::settingsLanguages().end(),
            [&](const ui::SettingsLanguage& choice) { return choice.code == language; });
        game.setLanguage(supportedLanguage ? language : "en");
        if (game.selectableClubs().empty()) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FCM26",
                                     "Nenhum clube disponível. Confira os dados do jogo.", window);
            return 1;
        }
        const auto assets = ui::assetRoot();
        const auto audioDir = assets / "audio";
        const bool alternateAudio = !assets.empty() && assets != "assets/extracted" &&
                                    std::filesystem::is_directory(audioDir);
        fcm::AudioDirector::audio().initialize(alternateAudio ? audioDir : std::filesystem::path("."));

        if (!font_.open(renderer, 18)) {
            std::fprintf(stderr, "nenhuma fonte TrueType encontrada\n");
            return 1;
        }
        const bool hasBold = fontBold_.open(renderer, 64, "fonts/impact.ttf");

        ctx_.renderer = renderer;
        ctx_.font = &font_;
        ctx_.fontBold = hasBold ? &fontBold_ : nullptr;
        ctx_.sound = &sound_;
        ctx_.game = &game;
        setScreen(Screen::CreateAccount);

        if (IMG_Init(IMG_INIT_PNG) == IMG_INIT_PNG) {
            // Sprites reais do jogo são carregados sob demanda pelo UiContext.
        }
        sound_.open();

        // Ferramenta: abre diretamente uma tela (capturas headless / fluxo).
        if (const char* shotScreen = std::getenv("FCM26_SHOT_SCREEN")) {
            Screen target{};
            if (screenFromId(shotScreen, target)) {
                game.newCareer(0);
                choosingClub_ = false;
                setScreen(target);
            }
        }

        // Ferramenta de desenvolvimento: captura de tela headless (xvfb).
        const char* shotPath = std::getenv("FCM26_SCREENSHOT");
        const char* shotKeys = std::getenv("FCM26_SHOT_KEYS");
        const char* shotClick = std::getenv("FCM26_SHOT_CLICK");
        const char* shotWheel = std::getenv("FCM26_SHOT_WHEEL");
        int frames = 0;

        running_ = true;
        while (running_) {
            if (shotKeys && frames == 2) {
                for (const char* p = shotKeys; *p; ++p) {
                    SDL_Keycode code = SDLK_UNKNOWN;
                    switch (*p) {
                    case '<': code = SDLK_UP; break;
                    case '>': code = SDLK_DOWN; break;
                    case '(': code = SDLK_LEFT; break;
                    case ')': code = SDLK_RIGHT; break;
                    case '+': code = SDLK_RETURN; break;
                    default:
                        if (*p >= 'a' && *p <= 'z') code = SDLK_a + (*p - 'a');
                        else if (*p >= 'A' && *p <= 'Z') code = SDLK_a + (*p - 'A' - 32);
                        break;
                    }
                    if (code == SDLK_UNKNOWN) continue;
                    SDL_Event key{};
                    key.type = SDL_KEYDOWN;
                    key.key.keysym.sym = code;
                    SDL_PushEvent(&key);
                }
            }
            if (shotWheel && frames == 6) {
                int amount = 1;
                if (std::sscanf(shotWheel, "%d", &amount) != 1) amount = 1;
                SDL_Event wheel{};
                wheel.type = SDL_MOUSEWHEEL;
                wheel.wheel.y = amount;
                SDL_PushEvent(&wheel);
            }
            if (shotClick && frames == 4) {
                int x = 0, y = 0;
                if (std::sscanf(shotClick, "%d,%d", &x, &y) == 2) {
                    SDL_Event motion{};
                    motion.type = SDL_MOUSEMOTION;
                    motion.motion.x = x;
                    motion.motion.y = y;
                    SDL_PushEvent(&motion);
                    SDL_Event click{};
                    click.type = SDL_MOUSEBUTTONDOWN;
                    click.button.button = SDL_BUTTON_LEFT;
                    click.button.x = x;
                    click.button.y = y;
                    SDL_PushEvent(&click);
                }
            }
            handleEvents(game);
            draw(game);
            ++frames;
            if (shotPath && frames == 12) pendingScreenshot_ = true;
            SDL_Delay(16);
        }

        return 0;
    }

private:
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window_{nullptr, SDL_DestroyWindow};
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer_{nullptr, SDL_DestroyRenderer};
    bool choosingClub_{true};
    std::filesystem::path languagePath_;
    ui::Font font_;
    ui::Font fontBold_;
    ui::SoundPlayer sound_;
    ui::UiContext ctx_;
    bool running_{true};
    Screen screen_{Screen::Main};
    bool pendingScreenshot_{false};
    std::string pendingShare_;

    void clickSound() { sound_.play("audio/button_click.wav"); }
    void acceptSound() { sound_.play("audio/ui_accept.wav"); }

    // Reproduz um som do catalogo do jogo original (336 wavs extraidos).
    void playCue(fcm::AudioEvent event) {
        const auto cues = fcm::AudioDirector::audio().cueFor(event);
        if (!cues.empty()) sound_.play(cues.front().path);
    }

    void handleEvents(fc::Game& game) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running_ = false;
            if (event.type == SDL_MOUSEMOTION) updateHover(event.motion.x, event.motion.y);
            if (event.type == SDL_MOUSEWHEEL) {
                const int step = event.wheel.y > 0 ? -3 : 3;
                const std::string key = screenId(screen_);
                if (screen_ == Screen::CreateAccount && event.wheel.y != 0) {
                    const std::string list = "create-account.clubs";
                    ctx_.setScrollOffset(list, ctx_.scrollOffset(list) + step);
                }
                if (key == "squad" || key == "market" || key == "vault" || key == "cups") {
                    ctx_.setScrollOffset(key, ctx_.scrollOffset(key) + step);
                }
            }
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                clickSound();
                handleClick(game, event.button.x, event.button.y);
            }
            if (event.type != SDL_KEYDOWN) continue;
            if (choosingClub_) {
                if (event.key.keysym.sym == SDLK_ESCAPE) running_ = false;
                if (event.key.keysym.sym == SDLK_RETURN) {
                    const auto start = std::find_if(ctx_.buttons.begin(), ctx_.buttons.end(),
                        [](const ui::UiButton& button) { return button.action == "account-create"; });
                    if (start != ctx_.buttons.end()) handleSecondaryClick(game, *start);
                }
                continue;
            }
            switch (event.key.keysym.sym) {
            case SDLK_ESCAPE:
            case SDLK_q:
                running_ = false;
                break;
            case SDLK_j:
                acceptSound();
                playNext(game);
                break;
            case SDLK_e:
                setScreen(Screen::Squad);
                break;
            case SDLK_m:
                setScreen(Screen::Market);
                break;
            case SDLK_d:
                setScreen(Screen::Vault);
                break;
            case SDLK_c:
                setScreen(Screen::Cups);
                break;
            case SDLK_o:
                setScreen(Screen::Tactics);
                break;
            case SDLK_k:
                setScreen(Screen::Staff);
                break;
            case SDLK_b:
                setScreen(Screen::Finance);
                break;
            case SDLK_f:
                setScreen(Screen::Training);
                break;
            case SDLK_t:
                setScreen(Screen::League);
                break;
            case SDLK_u:
                setScreen(Screen::Calendar);
                break;
            case SDLK_a:
                setScreen(Screen::Academy);
                break;
            case SDLK_s:
                setScreen(Screen::Scouting);
                break;
            case SDLK_z:
                setScreen(Screen::Budgets);
                break;
            case SDLK_h:
                setScreen(Screen::Messages);
                break;
            case SDLK_n:
                setScreen(Screen::Team);
                break;
            case SDLK_y: {
                const auto& squad = game.squad();
                const int selected = ctx_.selected("squad");
                if (selected >= 0 && selected < static_cast<int>(squad.size())) {
                    ctx_.setSelected("player.detail.id",
                                     static_cast<int>(squad[static_cast<std::size_t>(selected)].id));
                }
                setScreen(Screen::PlayerDetail);
                break;
            }
            case SDLK_9:
                setScreen(Screen::MatchStats);
                break;
            case SDLK_0:
                setScreen(Screen::FixturesResults);
                break;
            case SDLK_F1: setScreen(Screen::Help); break;
            case SDLK_F2: setScreen(Screen::Options); break;
            case SDLK_F3: setScreen(Screen::SaveLoad); break;
            case SDLK_F4: setScreen(Screen::EndGame); break;
            case SDLK_F5: setScreen(Screen::TransferOffer); break;
            case SDLK_F6: setScreen(Screen::TransferRoom); break;
            case SDLK_F7: setScreen(Screen::HalfTime); break;
            case SDLK_F8: setScreen(Screen::Tutorial); break;
            case SDLK_F9: setScreen(Screen::SelectDataset); break;
            case SDLK_F10: setScreen(Screen::Profile); break;
            case SDLK_F11: setScreen(Screen::Rewards); break;
            case SDLK_F12: setScreen(Screen::SettingsHub); break;
            case SDLK_UP:
                if (screen_ == Screen::Squad && ctx_.selected("squad") > 0) {
                    ctx_.setSelected("squad", ctx_.selected("squad") - 1);
                }
                if (screen_ == Screen::Tactics && ctx_.selected("tactics") > 0) {
                    ctx_.setSelected("tactics", ctx_.selected("tactics") - 1);
                }
                break;
            case SDLK_DOWN:
                if (screen_ == Screen::Squad) ctx_.setSelected("squad", ctx_.selected("squad") + 1);
                if (screen_ == Screen::Tactics && ctx_.selected("tactics") < 2) {
                    ctx_.setSelected("tactics", ctx_.selected("tactics") + 1);
                }
                break;
            case SDLK_LEFT:
                adjustTactic(game, -1);
                break;
            case SDLK_RIGHT:
                adjustTactic(game, 1);
                break;
            case SDLK_v:
                if (screen_ == Screen::Squad) toggleListing(game);
                else setScreen(Screen::PreMatch);
                break;
            case SDLK_x:
                if (screen_ == Screen::Squad) {
                    const auto& squad = game.squad();
                    const int selected = ctx_.selected("squad");
                    if (selected >= 0 && selected < static_cast<int>(squad.size())) {
                        const auto& player = squad[static_cast<std::size_t>(selected)];
                        const long wage = static_cast<long>(player.rating) * 1000L;
                        game.renewContract(player.id, 3, wage);
                        ctx_.status = "Contrato de " + player.name + " renovado por 3 anos.";
                    }
                }
                break;
            case SDLK_i:
                if (screen_ == Screen::Training) {
                    const fc::TrainingIntensity current = game.trainingIntensity();
                    const fc::TrainingIntensity next =
                        current == fc::TrainingIntensity::Light
                            ? fc::TrainingIntensity::Normal
                            : (current == fc::TrainingIntensity::Normal ? fc::TrainingIntensity::Intense
                                                                       : fc::TrainingIntensity::Light);
                    game.setTrainingIntensity(next);
                    ctx_.status = std::string("Intensidade do treino: ") + fc::intensityName(next);
                }
                break;
            case SDLK_p:
                game.switchDataset(game.dataset() == fc::DataSetChoice::First
                                       ? fc::DataSetChoice::Second
                                       : fc::DataSetChoice::First);
                ctx_.status = std::string("Base de dados: ") + game.datasetName();
                break;
            case SDLK_1:
            case SDLK_2:
            case SDLK_3:
            case SDLK_4:
            case SDLK_5:
            case SDLK_6:
                if (screen_ == Screen::Training) {
                    game.setTrainingFocus(static_cast<fc::TrainingFocus>(
                        event.key.keysym.sym - SDLK_1));
                    ctx_.status = "Foco de treino alterado.";
                }
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                if (screen_ == Screen::Training) {
                    acceptSound();
                    game.trainWeek();
                    ctx_.status = "Semana de treino concluída.";
                }
                break;
            case SDLK_r:
                game.restSquad();
                ctx_.status = "Elenco descansou.";
                break;
            case SDLK_w:
                if (game.seasonFinished()) {
                    game.advanceToNextSeason();
                    ctx_.status = "Nova temporada iniciada.";
                } else {
                    ctx_.status = "A temporada ainda está em andamento.";
                }
                break;
            case SDLK_g:
                game.save(fc::defaultSavePath());
                ctx_.status = "Carreira salva.";
                break;
            case SDLK_l:
                game.loadSave(fc::defaultSavePath());
                ctx_.status = "Carreira carregada.";
                break;
            default:
                break;
            }
        }
    }

    void setScreen(Screen screen) {
        screen_ = screen;
        ctx_.activeScreen = screenId(screen);
    }

    void adjustTactic(fc::Game& game, int delta) {
        if (screen_ != Screen::Tactics) return;
        const auto formation = game.formation();
        int mentality = formation.mentality;
        int pressing = formation.pressing;
        int tempo = formation.tempo;
        const int selected = ctx_.selected("tactics");
        if (selected == 0) mentality = std::clamp(mentality + delta, 1, 5);
        if (selected == 1) pressing = std::clamp(pressing + delta, 1, 5);
        if (selected == 2) tempo = std::clamp(tempo + delta, 1, 5);
        game.setTactics(mentality, pressing, tempo);
    }

    void toggleListing(fc::Game& game) {
        const auto& squad = game.squad();
        const int selected = ctx_.selected("squad");
        if (selected < 0 || selected >= static_cast<int>(squad.size())) return;
        const auto& player = squad[static_cast<std::size_t>(selected)];
        if (game.market().isListed(player.id)) {
            game.unlistPlayer(player.id);
            ctx_.status = "Jogador retirado da lista de vendas.";
        } else if (game.listPlayerForSale(player.id)) {
            ctx_.status = "Jogador na lista de vendas: " + player.name;
        } else {
            ctx_.status = "Nao foi possivel listar o jogador.";
        }
    }

    void playNext(fc::Game& game) {
        fc::MatchReport result = game.playNext();
        if (result.home < 0) {
            ctx_.status = "Nenhuma partida do seu clube nesta rodada.";
        } else {
            const auto& league = game.league();
            ctx_.status = league[static_cast<std::size_t>(result.home)].name + " " +
                          std::to_string(result.homeGoals) + " x " +
                          std::to_string(result.awayGoals) + " " +
                          league[static_cast<std::size_t>(result.away)].name;
            // Sons do original: apito no inicio e torcida no gol do usuario.
            const bool userIsHome = result.home == game.userClub();
            const int userGoals = userIsHome ? result.homeGoals : result.awayGoals;
            if (userGoals > 0) {
                playCue(fcm::AudioEvent::MatchGoal);
            } else {
                playCue(fcm::AudioEvent::MatchFullTime);
            }
            // O original abre o pós-jogo depois da partida.
            setScreen(Screen::PostMatch);
        }
    }

    void updateHover(int x, int y) {
        for (auto& button : ctx_.buttons) {
            button.hovered = x >= button.rect.x && x <= button.rect.x + button.rect.w &&
                             y >= button.rect.y && y <= button.rect.y + button.rect.h;
        }
    }

    void handleClick(fc::Game& game, int x, int y) {
        for (const auto& button : ctx_.buttons) {
            if (x < button.rect.x || x > button.rect.x + button.rect.w) continue;
            if (y < button.rect.y || y > button.rect.y + button.rect.h) continue;
            if (button.action == "tab") {
                Screen target{};
                if (screenFromId(button.argument, target)) setScreen(target);
                return;
            }
            if (button.action == "grant") {
                // Depósito: entrega o item imediatamente, sem pagamento.
                if (game.grantItem(button.argument)) {
                    ctx_.status = "Recebido: " + button.label;
                    std::printf("[deposito] item concedido: %s\n", button.label.c_str());
                    std::fflush(stdout);
                } else {
                    ctx_.status = "Falha ao conceder o item.";
                }
                return;
            }
            if (button.action == "buy") {
                const long fee = game.valuation(button.playerId);
                if (game.buyPlayer(button.playerId, fee)) {
                    ctx_.status = "Contratado " + button.label + " por " +
                                  ui::formatMoney(fee) + ".";
                } else {
                    ctx_.status = "Proposta recusada (saldo " + ui::formatMoney(game.cash()) + ").";
                }
                return;
            }
            if (button.action == "play") {
                playNext(game);
                return;
            }
            if (button.action == "cup") {
                const int cup = std::atoi(button.argument.c_str());
                if (game.playCupRound(cup)) {
                    ctx_.status = game.lastCupReport();
                } else {
                    ctx_.status = "Sua equipe nao disputa esta copa nesta rodada.";
                }
                return;
            }
            if (button.action == "cup-select") {
                ctx_.setSelected("cups", std::atoi(button.argument.c_str()));
                return;
            }
            if (button.action == "league-view") {
                ctx_.setSelected("league.view", std::atoi(button.argument.c_str()));
                return;
            }
            if (button.action == "share") {
                pendingShare_ = "share_" + button.argument + ".bmp";
                ctx_.status = "Imagem compartilhada: " + pendingShare_;
                return;
            }
            handleSecondaryClick(game, button);
            return;
        }
    }

    // Acoes das telas reconstruidas (academy, scouting, team, pre-match...).
    void handleSecondaryClick(fc::Game& game, const ui::UiButton& button) {
        const std::string& action = button.action;
        const std::string& argument = button.argument;

        if (action == "save") {
            game.save(fc::defaultSavePath());
            ctx_.status = "Carreira salva.";
            return;
        }
        if (action == "load") {
            game.loadSave(fc::defaultSavePath());
            ctx_.status = "Carreira carregada.";
            return;
        }
        if (action == "new-season") {
            if (game.seasonFinished()) {
                game.advanceToNextSeason();
                ctx_.status = "Nova temporada iniciada.";
            } else {
                ctx_.status = "A temporada ainda esta em andamento.";
            }
            return;
        }
        if (action == "offer-accept") {
            const int playerId = button.playerId >= 0 ? button.playerId
                                                      : std::atoi(argument.c_str());
            if (playerId <= 0) return;
            const long fee = game.valuation(static_cast<uint16_t>(playerId));
            if (game.buyPlayer(static_cast<uint16_t>(playerId), fee)) {
                ctx_.status = "Proposta aceita por " + ui::formatMoney(fee) + ".";
            } else {
                ctx_.status = "Proposta recusada (saldo " + ui::formatMoney(game.cash()) + ").";
            }
            return;
        }
        if (action == "offer-reject") {
            ctx_.status = "Proposta recusada.";
            return;
        }
        if (action == "request-accept") {
            // "playerId:clubId" — venda de um jogador listado para a IA.
            const std::size_t sep = argument.find(':');
            if (sep == std::string::npos) return;
            const int playerId = std::atoi(argument.substr(0, sep).c_str());
            const uint16_t clubId = static_cast<uint16_t>(std::atoi(argument.substr(sep + 1).c_str()));
            if (playerId <= 0) return;
            const long fee = game.valuation(playerId);
            if (game.sellListedPlayer(playerId, clubId, fee)) {
                ctx_.status = "Venda concluida: " + ui::formatMoney(fee) + " recebidos.";
            } else {
                ctx_.status = "Nao foi possivel concluir a venda.";
            }
            return;
        }
        if (action == "request-reject") {
            ctx_.status = "Proposta do clube recusada.";
            return;
        }
        if (action == "request-open") {
            ctx_.setSelected("transfer-room.popup", 1);
            ctx_.status = "Oferta de jogadores aberta.";
            return;
        }
        if (action == "offer-make") {
            const int playerId = button.playerId >= 0 ? button.playerId
                                                      : std::atoi(argument.c_str());
            if (playerId <= 0) return;
            ctx_.setSelected("transfer.offer.player", playerId);
            setScreen(Screen::TransferOffer);
            return;
        }
        if (action == "offer-cancel") {
            ctx_.setSelected("transfer-room.popup", 0);
            setScreen(Screen::Market);
            return;
        }
        if (action == "tutorial-decline") {
            setScreen(Screen::Main);
            return;
        }
        if (action == "tutorial-club-overview") {
            setScreen(Screen::Team);
            return;
        }
        if (action == "dataset-switch") {
            const fc::DataSetChoice choice = argument == "second" ? fc::DataSetChoice::Second
                                                                     : fc::DataSetChoice::First;
            game.switchDataset(choice);
            ctx_.status = std::string("Base de dados: ") + game.datasetName();
            return;
        }
        if (action == "set-quality") {
            ctx_.setSelected("start.game.quality", argument == "low"   ? 0
                                                   : argument == "high" ? 2
                                                                        : 1);
            ctx_.status = "Qualidade grafica: " + argument;
            return;
        }
        if (action == "toggle-highlights") {
            const int value = ctx_.selected("settings.highlights") > 0 ? 0 : 1;
            ctx_.setSelected("settings.highlights", value);
            ctx_.status = value ? "Highlights ativados." : "Highlights desativados.";
            return;
        }
        if (action == "settings-option" || action.rfind("options.", 0) == 0) {
            std::string key = argument;
            if (key.rfind("options.", 0) == 0) key = key.substr(8);
            const int value = ctx_.selected("settings.option." + key) > 0 ? 0 : 1;
            ctx_.setSelected("settings.option." + key, value);
            ctx_.status = key + ": " + (value ? "ligado" : "desligado");
            return;
        }
        if (action == "select-country") {
            const int index = ui::settingsHubCountryIndex(argument);
            if (index >= 0) {
                ctx_.setSelected("settings.hub.country", index);
                ctx_.status = "Pais preferido: " + argument;
            }
            return;
        }
        if (action == "select-language") {
            const auto& languages = ui::settingsLanguages();
            const bool supported = std::any_of(languages.begin(), languages.end(),
                                               [&](const ui::SettingsLanguage& language) {
                                                   return language.code == argument;
                                               });
            if (supported) {
                game.setLanguage(argument);
                if (!languagePath_.empty()) {
                    std::ofstream preference(languagePath_);
                    preference << argument << '\n';
                    preference.close();
                    if (!preference) {
                        ctx_.status = argument == "pt" ? "Falha ao salvar o idioma."
                                                       : "Could not save language preference.";
                        return;
                    }
                }
                ctx_.status.clear();
            }
            return;
        }
        if (action == "account-club") {
            ctx_.setSelected("create-account.club", std::atoi(argument.c_str()));
            if (!choosingClub_) ctx_.status = "Clube selecionado.";
            return;
        }
        if (action == "account-create") {
            const int index = std::atoi(argument.c_str());
            if (index < 0 || index >= static_cast<int>(game.selectableClubs().size())) {
                ctx_.status = "Selecione um clube valido.";
                return;
            }
            game.newCareer(index);
            ctx_.status = "Carreira criada: " + game.league()[game.userClub()].name;
            setScreen(choosingClub_ ? Screen::Main : Screen::Processing);
            choosingClub_ = false;
            return;
        }
        if (action == "login-email-reset-password") {
            ctx_.status = "Redefinicao de senha local indisponivel (sem servicos externos).";
            return;
        }
        if (action == "delete-data") {
            ctx_.status = "Dados locais podem ser apagados apagando o arquivo de save.";
            return;
        }
        if (action == "profile-share") {
            pendingShare_ = "share_profile.bmp";
            ctx_.status = "Perfil compartilhado.";
            return;
        }
        if (action.rfind("profile-", 0) == 0) {
            ctx_.status = button.label.empty() ? "Perfil." : button.label;
            return;
        }
        if (action.rfind("help-", 0) == 0) {
            ctx_.status = "Link externo omitido no port (sem rede).";
            return;
        }

        if (action == "team-filter") {
            const int index = argument == "first-team" ? 1 : (argument == "u21" ? 2 : 0);
            ctx_.setSelected("team.filter", index);
            return;
        }
        if (action == "team-view") {
            ctx_.setSelected("team.view", ctx_.selected("team.view") == 0 ? 1 : 0);
            return;
        }
        if (action == "team-player") {
            const int playerId = std::atoi(argument.c_str());
            if (playerId > 0) {
                ctx_.setSelected("team.player", playerId);
                ctx_.setSelected("player.detail.id", playerId);
            }
            return;
        }
        if (action == "messageSelect") {
            ctx_.setSelected("messages", std::atoi(argument.c_str()));
            return;
        }
        if (action == "messagesClear") {
            ctx_.setSelected("messages", 0);
            ctx_.status = "Mensagens lidas.";
            return;
        }
        if (action == "youth-promote") {
            const uint16_t youthId = static_cast<uint16_t>(std::atoi(argument.c_str()));
            if (game.promoteYouthPlayer(youthId)) {
                ctx_.status = "Jovem promovido ao elenco principal.";
            } else {
                ctx_.status = "Promocao indisponivel para este jogador.";
            }
            return;
        }
        if (action == "youth-profile") {
            ctx_.setSelected("academy.player", std::atoi(argument.c_str()));
            return;
        }
        if (action == "academy-select") {
            ctx_.setSelected("academy.player", std::atoi(argument.c_str()));
            return;
        }
        if (action == "scout-assign") {
            const uint16_t scoutId = static_cast<uint16_t>(std::atoi(argument.c_str()));
            if (game.assignScout(scoutId)) {
                ctx_.status = "Olheiro atribuido a uma nova busca.";
            } else {
                ctx_.status = "Olheiro indisponivel.";
            }
            return;
        }
        if (action == "show-board") {
            setScreen(Screen::Budgets);
            return;
        }
        if (action == "fixtures-statistics") {
            setScreen(Screen::MatchStats);
            return;
        }
        if (action == "managers-report") {
            setScreen(Screen::Team);
            return;
        }
        if (action == "budgets-switch" || action == "budgets-financial-budgets" ||
            action == "budgets-annual-budget") {
            ctx_.status = "Visao de orcamento selecionada.";
            return;
        }
        if (action == "scout-search") {
            ctx_.status = "Busca de olheiros iniciada.";
            return;
        }
        if (action == "scout-shortlist") {
            ctx_.status = "Lista de observados.";
            return;
        }
        if (action == "scout-report") {
            ctx_.status = "Relatorio do jogador aberto.";
            return;
        }
        if (action == "youth-offer") {
            ctx_.status = "Proposta de contrato enviada ao juvenil.";
            return;
        }
        if (action == "academy-info" || action == "academy-specialist-training") {
            ctx_.setSelected("academy.info", 1);
            ctx_.status = "Informacoes da academia.";
            return;
        }
        if (action == "team-section" || action == "loan-watch" || action == "first-team" ||
            action == "team-selection") {
            ctx_.status = "Secao selecionada.";
            return;
        }
        if (action == "pre-match-substitutes" || action == "pre-match-remaining" ||
            action == "auto-pick" || action == "set-default-tactics" ||
            action == "last-game-tactics" || action == "effective-rating-info" ||
            action == "fixtures-month" || action == "fixtures-country" ||
            action == "fixtures-competition") {
            ctx_.status = button.label.empty() ? "Opcao selecionada." : button.label;
            return;
        }
        if (action == "raise-finance") {
            ctx_.status = "Pedido de aumento_orcamentario registrado.";
            return;
        }
        if (action == "press-conference") {
            ctx_.status = "Imprensa: declaracao registrada.";
            return;
        }
        ctx_.status = "Acao: " + button.label;
    }

    void saveScreenshot(SDL_Renderer* renderer, const std::string& path) {
        int width = 0, height = 0;
        if (SDL_GetRendererOutputSize(renderer, &width, &height) != 0) return;
        SDL_Surface* surface =
            SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!surface) return;
        SDL_RenderSetLogicalSize(renderer, 0, 0);
        const int captured = SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                                                   surface->pixels, surface->pitch);
        SDL_RenderSetLogicalSize(renderer, ctx_.viewportWidth, ctx_.viewportHeight);
        if (captured == 0) SDL_SaveBMP(surface, path.c_str());
        SDL_FreeSurface(surface);
    }

    void draw(fc::Game& game) {
        ctx_.portuguese = game.language() == "pt";
        SDL_Renderer* renderer = ctx_.renderer;
        int outputWidth = ui::kWindowWidth;
        int outputHeight = ui::kWindowHeight;
        SDL_GetRendererOutputSize(renderer, &outputWidth, &outputHeight);
        ctx_.viewportWidth = std::max(1024, outputWidth);
        ctx_.viewportHeight = std::max(640, outputHeight);
        // Mantém a tipografia no tamanho nativo: escalar a fonte bitmap acima de
        // 1x a deixa borrada e reduz a legibilidade em telas grandes.
        ctx_.uiScale = 1.0f;
        SDL_RenderSetLogicalSize(renderer, ctx_.viewportWidth, ctx_.viewportHeight);
        SDL_SetRenderDrawColor(renderer, ui::kBackground.r, ui::kBackground.g, ui::kBackground.b, 255);
        SDL_RenderClear(renderer);

        ctx_.clearButtons();
        if (!choosingClub_) ui::drawTopBar(ctx_);

        const int top = ui::kTopBarHeight;
        const int bottom = ctx_.viewportHeight - ui::kBottomBarHeight;
        SDL_Rect area{0, top, ctx_.viewportWidth, bottom - top};
        switch (screen_) {
        case Screen::Squad: ui::drawSquadScreen(ctx_, area); break;
        case Screen::Market: ui::drawMarketScreen(ctx_, area); break;
        case Screen::Vault: ui::drawVaultScreen(ctx_, area); break;
        case Screen::Cups: ui::drawCupsScreen(ctx_, area); break;
        case Screen::Tactics: ui::drawTacticsScreen(ctx_, area); break;
        case Screen::Training: ui::drawTrainingScreen(ctx_, area); break;
        case Screen::Staff: ui::drawStaffScreen(ctx_, area); break;
        case Screen::Finance: ui::drawFinanceScreen(ctx_, area); break;
        case Screen::Calendar: ui::drawCalendarScreen(ctx_, area); break;
        case Screen::League: ui::drawLeagueScreen(ctx_, area); break;
        case Screen::Settings: ui::drawSettingsScreen(ctx_, area); break;
        case Screen::Academy: ui::drawAcademyScreen(ctx_, area); break;
        case Screen::Scouting: ui::drawScoutingScreen(ctx_, area); break;
        case Screen::Budgets: ui::drawBudgetsScreen(ctx_, area); break;
        case Screen::PlayerDetail: ui::drawPlayerDetailScreen(ctx_, area); break;
        case Screen::PreMatch: ui::drawPreMatchScreen(ctx_, area); break;
        case Screen::MatchStats: ui::drawMatchStatsScreen(ctx_, area); break;
        case Screen::PostMatch: ui::drawPostMatchScreen(ctx_, area); break;
        case Screen::FixturesResults: ui::drawFixturesResultsScreen(ctx_, area); break;
        case Screen::Team: ui::drawTeamScreen(ctx_, area); break;
        case Screen::Messages: ui::drawMessagesScreen(ctx_, area); break;
        case Screen::Help: ui::drawHelpScreen(ctx_, area); break;
        case Screen::Options: ui::drawOptionsScreen(ctx_, area); break;
        case Screen::SaveLoad: ui::drawSaveLoadScreen(ctx_, area); break;
        case Screen::EndGame: ui::drawEndGameScreen(ctx_, area); break;
        case Screen::TransferOffer: ui::drawTransferOfferScreen(ctx_, area); break;
        case Screen::TransferRoom: ui::drawTransferRoomScreen(ctx_, area); break;
        case Screen::HalfTime: ui::drawHalfTimeScreen(ctx_, area); break;
        case Screen::Tutorial: ui::drawTutorialScreen(ctx_, area); break;
        case Screen::SelectDataset: ui::drawSelectDatasetScreen(ctx_, area); break;
        case Screen::Profile: ui::drawProfileScreen(ctx_, area); break;
        case Screen::Rewards: ui::drawRewardsScreen(ctx_, area); break;
        case Screen::SettingsHub: ui::drawSettingsHubScreen(ctx_, area); break;
        case Screen::StartGame: ui::drawStartGameScreen(ctx_, area); break;
        case Screen::Processing: ui::drawProcessingScreen(ctx_, area); break;
        case Screen::Login: ui::drawLoginScreen(ctx_, area); break;
        case Screen::LoginEmail: ui::drawLoginEmailScreen(ctx_, area); break;
        case Screen::CreateAccount:
            ui::drawCreateAccountScreen(ctx_,
                choosingClub_ ? SDL_Rect{0, 0, ctx_.viewportWidth, ctx_.viewportHeight} : area,
                choosingClub_);
            break;
        case Screen::Main:
        default: ui::drawMainScreen(ctx_, area); break;
        }

        if (!choosingClub_) ui::drawBottomBar(ctx_);

        if (!pendingShare_.empty()) {
            const std::string path = pendingShare_;
            pendingShare_.clear();
            saveScreenshot(renderer, path);
            std::printf("[ui] compartilhado: %s\n", path.c_str());
            std::fflush(stdout);
        }

        if (pendingScreenshot_) {
            pendingScreenshot_ = false;
            if (const char* shotPath = std::getenv("FCM26_SCREENSHOT")) {
                std::printf("[ui] captura tela=%s arquivo=%s\n", screenId(screen_), shotPath);
                std::fflush(stdout);
                saveScreenshot(renderer, shotPath);
            }
            running_ = false;
        }
        SDL_RenderPresent(renderer);
    }
};

} // namespace

int main(int argc, char** argv) {
    fc::Game game;
    const std::filesystem::path dataDir =
        argc > 1 ? std::filesystem::path(argv[1]) : fc::defaultDataDirectory();
    int result;
    {
        Ui ui;
        result = ui.run(game, dataDir);
    }
    IMG_Quit();
    SDL_Quit();
    return result;
}
