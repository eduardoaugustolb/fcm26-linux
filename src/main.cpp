#include <algorithm>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "game.hpp"

namespace {

using fcm::Game;

void printTable(const Game& game) {
    auto rows = game.standings();
    const auto& league = game.league();
    std::cout << "\n  #  Clube                    P   J  V  E  D  GP  GC  SG\n";
    std::cout << "-----------------------------------------------------------\n";
    int pos = 1;
    for (const auto& r : rows) {
        if (r.team < 0 || r.team >= static_cast<int>(league.size())) continue;
        std::cout << std::setw(3) << pos++ << "  " << std::left << std::setw(24)
                  << league[static_cast<std::size_t>(r.team)].name << std::right << std::setw(3)
                  << r.points << std::setw(4) << r.played << std::setw(3) << r.won << std::setw(3)
                  << r.drawn << std::setw(3) << r.lost << std::setw(4) << r.goalsFor << std::setw(4)
                  << r.goalsAgainst << std::setw(5) << (r.goalsFor - r.goalsAgainst) << "\n";
    }
}

void printSquad(const Game& game) {
    const auto& squad = game.squad();
    std::cout << "\nElenco (" << squad.size() << " jogadores):\n";
    for (std::size_t i = 0; i < squad.size(); ++i) {
        const auto& p = squad[i];
        std::cout << "  " << std::setw(3) << i + 1 << ". " << std::left << std::setw(20) << p.name
                  << " OVR " << std::right << std::setw(2) << p.rating
                  << "  pot " << std::setw(2) << (p.potential > 0 ? p.potential : p.rating + 8)
                  << "  " << std::setw(12) << fcm::playerPositionName(p.finePosition)
                  << "  #" << std::setw(2) << p.shirtNumber
                  << "  idade " << std::setw(2) << p.age
                  << "  contrato " << p.contractYear
                  << "  gols " << p.goals << "\n";
    }
}

void printResult(const Game& game, const fcm::MatchReport& res) {
    if (res.home < 0) {
        std::cout << "(nenhuma partida do seu clube nesta rodada)\n";
        return;
    }
    const auto& league = game.league();
    std::cout << "\n=== " << league[static_cast<std::size_t>(res.home)].name << " "
              << res.homeGoals << " x " << res.awayGoals << " "
              << league[static_cast<std::size_t>(res.away)].name << " ===\n";
    for (const auto& e : res.events) {
        std::cout << "  " << std::setw(2) << e.minute << "' " << e.text << "\n";
    }
}

void printEconomy(const Game& game) {
    std::cout << "\nMoedas: " << game.coins() << " | Dinheiro: " << game.cash()
              << " | VIP: " << (game.vip() ? "sim" : "não")
              << " | Agentes livres: " << game.freeAgents() << "\n";
}

} // namespace

namespace fcm {

int runInterface(Game& game) {
    std::cout << "\nFCM26 — porta nativa Linux (recriação)\n"
              << "dados: " << game.datasetName() << "  |  próxima rodada: "
              << game.nextRoundLabel() << " (" << game.nextRoundDate() << ")\n"
              << "comandos: [j]ogar  [t]abela  [e]lenco  [p]róximo  [s]imular temporada\n"
              << "          [m]entalidade  [f]treino  [o]táticas  [r]descanso  [k]técnico\n"
              << "          [c]opas  [d]epósito  [v]ender  [n]comprar  [w]nova temporada\n"
              << "          [b]diretoria  [u]base  [x]disciplina  [z]prêmios  [h]olheiros\n"
              << "          [g]ravar  [l]carregar  [q]uit\n"
              << "          [1]lesões  [2]contratos  [3]escalação  [4]táticas  [5]comissão  [6]instalações\n"
              << "          [7]amistosos  [8]caixa de entrada  [9]preparo de jogo\n"
              << "          ag=agenda  to=torcida  rt=retraining  hs=historico  ep=EPR\n";

    std::string line;
    while (true) {
        std::cout << "\n> " << std::flush;
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;
        char cmd = line[0];

        // Comandos de duas letras (agenda, torcida, retraining).
        if (line.rfind("ag", 0) == 0) {
            std::cout << "\nAgenda da semana:\n";
            for (const auto& lineOut : game.agenda().summary()) {
                std::cout << "  " << lineOut << "\n";
            }
            continue;
        }
        if (line.rfind("to", 0) == 0) {
            std::cout << "\nTorcida:\n";
            for (const auto& lineOut : game.fanSupport().summary()) {
                std::cout << "  " << lineOut << "\n";
            }
            continue;
        }
        if (line.rfind("ep", 0) == 0) {
            std::cout << "\nRegras de Elite Player Rules (EPR):\n";
            for (const auto& lineOut : game.eprRules().summary()) {
                std::cout << "  " << lineOut << "\n";
            }
            continue;
        }
        if (line.rfind("hs", 0) == 0) {
            std::cout << "\nHistorico e trofeus:\n";
            for (const auto& lineOut : game.historySummary()) {
                std::cout << "  " << lineOut << "\n";
            }
            continue;
        }
        if (line.rfind("rt", 0) == 0) {
            std::cout << "\nRetraining e especialização:\n";
            for (const auto& lineOut : game.retraining().summary()) {
                std::cout << "  " << lineOut << "\n";
            }
            continue;
        }

        if (cmd == 'q' || cmd == 'Q') break;
        if (cmd == 'j' || cmd == 'J') {
            auto res = game.playNext();
            printResult(game, res);
            if (game.seasonFinished()) std::cout << "\n*** Temporada encerrada ***\n";
        } else if (cmd == 't' || cmd == 'T') {
            printTable(game);
        } else if (cmd == 'e' || cmd == 'E') {
            printSquad(game);
        } else if (cmd == 'p' || cmd == 'P') {
            std::cout << "próxima rodada " << game.nextRound() + 1 << "/" << game.totalRounds()
                      << ": vs " << game.nextOpponent() << "\n";
        } else if (cmd == 's' || cmd == 'S') {
            game.simulateRestOfSeason();
            printTable(game);
        } else if (cmd == 'm' || cmd == 'M') {
            std::cout << "mentalidade (0=defensiva 1=normal 2=ofensiva): " << std::flush;
            int v;
            if (std::cin >> v) {
                std::cin.ignore(1 << 20, '\n');
                game.setMentality(v < 0 ? 0 : (v > 2 ? 2 : v));
            }
        } else if (cmd == 'f' || cmd == 'F') {
            std::cout << "foco de treino (0=físico 1=ataque 2=defesa 3=passes 4=goleiro 5=recuperação): "
                      << std::flush;
            int v;
            if (std::cin >> v) {
                std::cin.ignore(1 << 20, '\n');
                v = std::clamp(v, 0, 5);
                game.setTrainingFocus(static_cast<TrainingFocus>(v));
                game.trainWeek();
                std::cout << "semana de treino concluída\n";
            }
        } else if (cmd == 'o' || cmd == 'O') {
            const auto& f = game.formation();
            std::cout << "táticas atuais: mentalidade " << f.mentality << ", pressão "
                      << f.pressing << ", ritmo " << f.tempo << "\n"
                      << "novos valores (mentalidade pressão ritmo): " << std::flush;
            int a, b, c;
            if (std::cin >> a >> b >> c) {
                std::cin.ignore(1 << 20, '\n');
                game.setTactics(a, b, c);
            }
            std::cout << "força efetiva do time: " << game.teamStrength() << "\n";
        } else if (cmd == 'r' || cmd == 'R') {
            game.restSquad();
            std::cout << "elenco descansou\n";
        } else if (cmd == 'd' || cmd == 'D') {
            auto catalog = game.catalog();
            std::cout << "\nDepósito de itens (sem pagamento — entrega local imediata):\n";
            for (std::size_t i = 0; i < catalog.size(); ++i) {
                std::cout << "  " << std::setw(2) << i + 1 << ". " << game.vault().describe(catalog[i])
                          << "\n";
            }
            printEconomy(game);
            std::cout << "número do item (0 = sair): " << std::flush;
            int idx;
            if (std::cin >> idx) {
                std::cin.ignore(1 << 20, '\n');
                if (idx >= 1 && idx <= static_cast<int>(catalog.size())) {
                    const auto& item = catalog[static_cast<std::size_t>(idx) - 1];
                    if (game.grantItem(item.sku)) {
                        std::cout << "Recebido: " << game.vault().describe(item) << "\n";
                    } else {
                        std::cout << "erro: não foi possível conceder o item\n";
                    }
                    printEconomy(game);
                }
            }
        } else if (cmd == 'v' || cmd == 'V') {
            std::cout << "\nVender (listar jogador do elenco no mercado):\n";
            const auto& squad = game.squad();
            for (std::size_t i = 0; i < squad.size() && i < 30; ++i) {
                std::cout << "  " << std::setw(3) << i + 1 << ". " << squad[i].name << " OVR "
                          << squad[i].rating << "  " << fcm::playerPositionName(squad[i].finePosition)
                          << "  #" << squad[i].shirtNumber << "  valor " << game.valuation(squad[i].id)
                          << "\n";
            }
            std::cout << "número do jogador (0 = sair): " << std::flush;
            int idx;
            if (std::cin >> idx) {
                std::cin.ignore(1 << 20, '\n');
                if (idx >= 1 && idx <= static_cast<int>(squad.size())) {
                    const auto& p = squad[static_cast<std::size_t>(idx) - 1];
                    if (game.listPlayerForSale(p.id)) {
                        std::cout << p.name << " listado no mercado por "
                                  << game.valuation(p.id) << "\n";
                    }
                }
            }
        } else if (cmd == 'n' || cmd == 'N') {
            auto list = game.availablePlayers();
            std::cout << "\nMercado — comprar jogador:\n";
            for (std::size_t i = 0; i < list.size(); ++i) {
                const auto& p = list[i];
                std::cout << "  " << std::setw(3) << i + 1 << ". " << std::left << std::setw(20)
                          << p.name << " OVR " << std::right << std::setw(2) << p.rating << "  "
                          << p.clubName << "  valor " << game.valuation(p.id) << "\n";
            }
            printEconomy(game);
            std::cout << "número do jogador (0 = sair): " << std::flush;
            int idx;
            if (std::cin >> idx) {
                std::cin.ignore(1 << 20, '\n');
                if (idx >= 1 && idx <= static_cast<int>(list.size())) {
                    const auto& p = list[static_cast<std::size_t>(idx) - 1];
                    long fee = game.valuation(p.id);
                    if (game.buyPlayer(p.id, fee)) {
                        std::cout << "contratado: " << p.name << " por " << fee << "\n";
                    } else {
                        std::cout << "proposta recusada pelo clube vendedor (valor " << fee
                                  << ", saldo " << game.cash() << ")\n";
                    }
                    printEconomy(game);
                }
            }
        } else if (cmd == 'k' || cmd == 'K') {
            std::cout << "\nElenco técnico:\n";
            const auto& league = game.league();
            for (std::size_t i = 0; i < league.size(); ++i) {
                std::cout << "  " << std::left << std::setw(24) << league[i].name << std::right
                          << game.coachName(static_cast<int>(i)) << "\n";
            }
        } else if (cmd == 'c' || cmd == 'C') {
            for (int i = 0; i < static_cast<int>(game.cups().size()); ++i) {
                for (const auto& line : game.cupStandings(i)) {
                    std::cout << (i == 0 && line.rfind(game.cups()[0].name, 0) == 0 ? "\n" : "  ")
                              << line << "\n";
                }
            }
            std::cout << "\nCopas nacionais e continentais (novas):\n";
            for (const auto& line : game.cupSummary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "avançar a próxima rodada de qual copa (1-" << game.cups().size()
                      << ", 0 = sair): " << std::flush;
            int idx;
            if (std::cin >> idx) {
                std::cin.ignore(1 << 20, '\n');
                if (idx >= 1 && idx <= static_cast<int>(game.cups().size())) {
                    if (game.playCupRound(idx - 1)) {
                        std::cout << "rodada disputada.\n";
                        if (!game.lastCupReport().empty()) {
                            std::cout << game.lastCupReport() << "\n";
                        }
                    } else {
                        std::cout << "copa encerrada\n";
                    }
                }
            }
        } else if (cmd == 'w' || cmd == 'W') {
            if (!game.seasonFinished()) {
                std::cout << "a temporada ainda está em andamento (rodada " << game.nextRound() + 1
                          << "/" << game.totalRounds() << ")\n";
            } else if (game.advanceToNextSeason()) {
                std::cout << "temporada " << game.seasonNumber() << " iniciada\n";
                printEconomy(game);
            }
        } else if (cmd == 'b' || cmd == 'B') {
            std::cout << "\nObjetivos da diretoria (confiança " << game.board().confidence()
                      << "%):\n";
            for (const auto& line : game.board().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'u' || cmd == 'U') {
            const uint16_t clubId = game.league()[static_cast<std::size_t>(game.userClub())].id;
            std::cout << "\nBase (juvenil):\n";
            for (const auto& line : game.youth().summary()) {
                std::cout << "  " << line << "\n";
            }
            const auto& academy = game.youth().academyFor(clubId);
            if (academy) {
                std::cout << " Academia " << academy->clubName << " (qualidade "
                          << academy->quality << ", reputação " << academy->reputation << ")\n";
                for (const auto& y : academy->players) {
                    std::cout << "   " << std::left << std::setw(20) << y.name << std::right
                              << " idade " << std::setw(2) << y.age << "  OVR " << std::setw(2)
                              << y.rating << "  pot " << std::setw(2) << y.potential << "  "
                              << fcm::playerPositionName(y.finePosition) << "\n";
                }
            }
            std::cout << "Prontos para subir: " << game.youth().promotionsReady().size() << "\n";
        } else if (cmd == 'x' || cmd == 'X') {
            std::cout << "\nDisciplina:\n";
            for (const auto& line : game.discipline().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'z' || cmd == 'Z') {
            std::cout << "\nPrêmios da temporada " << game.seasonNumber() << ":\n";
            for (const auto& line : game.seasonAwards()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'h' || cmd == 'H') {
            std::cout << "\nOlheiros e relatórios:\n";
            for (const auto& line : game.scouting().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nPapéis no elenco:\n";
            for (const auto& line : game.playerRoles().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'a' || cmd == 'A') {
            std::cout << "\nQuímica do elenco (" << game.chemistry().chemistry() << "/100, bônus "
                      << game.chemistry().bonus() << "):\n";
            for (const auto& line : game.chemistry().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nJanela de transferências: "
                      << (game.transferWindowOpen() ? "aberta" : "fechada") << " (semana "
                      << game.currentWeek() << ", próxima janela na semana "
                      << game.nextTransferWindow() << ")\n";
            for (const auto& line : game.transferCalendar().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'i' || cmd == 'I') {
            std::cout << "\nPatrocínios:\n";
            for (const auto& line : game.sponsorship().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nImprensa (sentimento " << game.media().sentiment() << "):\n";
            for (const auto& line : game.media().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nEmpréstimos:\n";
            for (const auto& line : game.loans().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'y' || cmd == 'Y') {
            std::cout << "\nPiramide nacional (divisão do clube: " << game.userTier() << "):\n";
            for (const auto& line : game.competition().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nAtributos ocultos:\n";
            for (const auto& line : game.playerAttributes().summary()) {
                std::cout << "  " << line << "\n";
            }
            std::cout << "\nIdioma da interface: " << game.language() << "\n";
            for (const auto& line : game.localizer().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '1' || cmd == '1') {
            std::cout << "\nCentro médico (nível " << game.injuries().medicalCenterLevel()
                      << ", custo semanal " << game.injuries().costPerPatientPerWeek() << "):\n";
            for (const auto& line : game.injuries().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '2') {
            std::cout << "\nContratos (folha anual " << game.contracts().totalAnnualWage() << "):\n";
            for (const auto& line : game.contracts().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '3') {
            std::cout << "\nEscalação:\n";
            for (const auto& line : game.lineup().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '4') {
            std::cout << "\nTáticas:\n";
            for (const auto& line : game.tacticsModule().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '5') {
            std::cout << "\nComissão técnica (folha " << game.clubStaff().payrollTotal() << "):\n";
            for (const auto& line : game.clubStaff().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '6') {
            std::cout << "\nInstalações:\n";
            for (const auto& line : game.facilities().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '7') {
            std::cout << "\nAmistosos:\n";
            for (const auto& line : game.friendlies().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '8') {
            std::cout << "\nCaixa de entrada (" << game.inbox().unreadCount() << " não lidas):\n";
            for (const auto& line : game.inbox().summary()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == '9') {
            std::cout << "\nPreparo de jogo:\n";
            for (const auto& line : game.prepareForNextOpponent()) {
                std::cout << "  " << line << "\n";
            }
        } else if (cmd == 'g' || cmd == 'G') {
            game.save(defaultSavePath());
            std::cout << "salvo em " << defaultSavePath().string() << "\n";
        } else if (cmd == 'l' || cmd == 'L') {
            game.loadSave(defaultSavePath());
            std::cout << "carregado (rodada " << game.nextRound() + 1 << ")\n";
        } else {
            std::cout << "comando desconhecido\n";
        }
    }
    return 0;
}

} // namespace fcm

int main(int argc, char** argv) {
    fcm::Game game;
    std::filesystem::path dataDir =
        argc > 1 ? std::filesystem::path(argv[1]) : fcm::defaultDataDirectory();
    game.load(dataDir);
    if (game.clubs().empty()) {
        std::cerr << "sem dados de clubes; abortando\n";
        return 1;
    }

    const auto& selectable = game.selectableClubs();
    std::cout << "\nClubes com elenco real (" << selectable.size() << "):\n";
    const std::size_t shown = std::min<std::size_t>(selectable.size(), 40);
    for (std::size_t i = 0; i < shown; ++i) {
        for (const auto& c : game.clubs()) {
            if (c.id != selectable[i]) continue;
            std::cout << "  " << std::setw(4) << i << ". " << std::left << std::setw(28) << c.name
                      << std::right << "id " << c.id << "\n";
            break;
        }
    }
    if (selectable.size() > shown) {
        std::cout << "  ... e mais " << selectable.size() - shown << " clubes com elenco\n";
    }
    std::cout << "Escolha o clube (0-" << selectable.size() - 1 << ", vazio = 0): " << std::flush;
    std::string line;
    int clubIndex = 0;
    if (std::getline(std::cin, line) && !line.empty()) clubIndex = std::stoi(line);
    if (clubIndex < 0 || clubIndex >= static_cast<int>(selectable.size())) clubIndex = 0;

    game.newCareer(clubIndex);
    std::cout << "Carreira iniciada: " << game.league()[game.userClub()].name << "\n";
    return fcm::runInterface(game);
}
