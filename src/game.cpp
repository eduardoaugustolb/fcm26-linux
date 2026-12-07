#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>

#include "csd.hpp"
#include "data.hpp"

namespace fcm {

namespace {

// Blocos serializados dos sistemas de carreira podem conter varias linhas:
// no save ficam numa unica linha com "\n" escapado.
std::string escapeBlock(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 16);
    for (const char c : text) {
        if (c == '\n') {
            out += "\\n";
        } else if (c == '\\') {
            out += "\\\\";
        } else {
            out += c;
        }
    }
    return out;
}

std::string unescapeBlock(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            if (text[i + 1] == 'n') {
                out += '\n';
                ++i;
                continue;
            }
            if (text[i + 1] == '\\') {
                out += '\\';
                ++i;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}
} // namespace

namespace {

constexpr int kLeagueSize = 20;

uint32_t hashName(const std::string& name, uint32_t salt) {
    uint32_t h = 2166136261u ^ salt;
    for (unsigned char c : name) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

std::string findFile(const std::filesystem::path& dir, const std::string& filename) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return {};
    std::filesystem::path best;
    for (auto it = std::filesystem::recursive_directory_iterator(
             dir, std::filesystem::directory_options::skip_permission_denied);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (it->is_regular_file(ec) && it->path().filename() == filename) {
            best = it->path();
            if (best.string().find("DataSet1") != std::string::npos) break;
        }
    }
    return best.string();
}

} // namespace

namespace {

// Dia do ano (1-based), para a regra de idade do original (Player::GetAge,
// 0x0106e274): ano corrente - ano de nascimento, -1 se o dia do ano atual e
// anterior ao dia do ano do nascimento.
int dayOfYear(int year, int month, int day) {
    static constexpr int kCumulative[12] = {0, 31, 59, 90, 120, 151, 181,
                                            212, 243, 273, 304, 334};
    int doy = kCumulative[std::clamp(month, 1, 12) - 1] + std::clamp(day, 1, 31);
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    if (month > 2 && leap) ++doy;
    return doy;
}

// Idade pela regra real: diferenca de anos entre a data corrente e a data de
// nascimento, ajustada em -1 quando o aniversario ainda nao ocorreu. Retorna
// -1 quando a data de nascimento e desconhecida.
int playerAge(int birthYear, int birthMonth, int birthDay,
              int nowYear, int nowMonth, int nowDay) {
    if (birthYear < 1900 || birthYear > 2100) return -1;
    if (birthMonth < 1 || birthMonth > 12 || birthDay < 1 || birthDay > 31) return -1;
    int age = nowYear - birthYear;
    if (dayOfYear(nowYear, nowMonth, nowDay) < dayOfYear(birthYear, birthMonth, birthDay)) {
        --age;
    }
    return std::clamp(age, 16, 45);
}

// Codigo curto de posicao usado pelo modulo de mercado.
std::string marketPosition(PlayerPosition position) {
    switch (position) {
        case PlayerPosition::Goalkeeper: return "GK";
        case PlayerPosition::CenterBack: return "CB";
        case PlayerPosition::LeftBack:
        case PlayerPosition::RightBack: return "LB";
        case PlayerPosition::CentralMid:
        case PlayerPosition::DefensiveMid: return "CM";
        case PlayerPosition::OpenMid:
        case PlayerPosition::AttackingMid:
        case PlayerPosition::OffensiveMid: return "AM";
        case PlayerPosition::RightWinger: return "RW";
        case PlayerPosition::CenterForward:
        case PlayerPosition::Striker: return "ST";
    }
    return "CM";
}

} // namespace

// --- Rng -------------------------------------------------------------------

const char* Game::datasetName() const {
    return dataset_ == DataSetChoice::First ? "DataSet1" : "DataSet2";
}

uint32_t Game::Rng::next() {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return static_cast<uint32_t>(state >> 32);
}

int Game::Rng::range(int low, int high) {
    if (high <= low) return low;
    return low + static_cast<int>(next() % static_cast<uint32_t>(high - low + 1));
}

// --- Carga de dados (CSD) ---------------------------------------------------

namespace {

} // namespace

void Game::load(const std::filesystem::path& dataDirectory) {
    load(dataDirectory, DataSetChoice::First);
}

void Game::load(const std::filesystem::path& dataDirectory, DataSetChoice choice) {
    // O loader canônico espera o diretório que contém ClubsBinary.csd e as
    // pastas DataSet1/DataSet2; localiza-o dentro da árvore informada.
    std::filesystem::path assetsDir;
    std::error_code ec;
    if (std::filesystem::is_regular_file(dataDirectory / "ClubsBinary.csd", ec)) {
        assetsDir = dataDirectory;
    } else {
        auto clubsFile = findFile(dataDirectory, "ClubsBinary.csd");
        if (clubsFile.empty()) {
            std::cerr << "erro: ClubsBinary.csd não encontrado em " << dataDirectory << "\n";
            return;
        }
        assetsDir = std::filesystem::path(clubsFile).parent_path();
    }

    const fcm::DataSet dataset = fcm::loadDataSet(assetsDir);
    if (dataset.clubs.empty() || dataset.players.empty()) {
        std::cerr << "erro: nenhum clube/jogador carregado de " << assetsDir << "\n";
        return;
    }
    dataset_ = choice;
    assetsDir_ = assetsDir;

    clubs_.clear();
    clubs_.reserve(dataset.clubs.size());
    for (const fcm::DataClub& raw : dataset.clubs) {
        Club club;
        club.id = raw.id;
        club.name = raw.name;
        club.stadium = raw.stadium;
        club.kitColors = raw.kitColors;
        club.nationId = raw.nationId;
        club.division = raw.division;
        clubs_.push_back(std::move(club));
    }

    // O dataset selecionado é um mundo independente: usa apenas os jogadores
    // do dataset escolhido (DataSet1 ou DataSet2), sem misturar transferências
    // entre snapshots (isso duplicava jogadores em dois clubes).
    std::vector<fcm::DataPlayer> players = fcm::loadPlayers(assetsDir, choice);
    if (players.empty()) players = dataset.players;

    allPlayers_.clear();
    allPlayers_.reserve(players.size());
    uint16_t nextId = 1;
    for (const fcm::DataPlayer& raw : players) {
        Player p;
        p.id = nextId++;
        p.clubId = raw.clubId;
        p.name = raw.name;
        p.rating = raw.rating;
        p.potential = raw.potential;
        p.contractYear = raw.contractYear;
        p.shirtNumber = raw.shirtNumber;
        p.finePosition = raw.position;
        p.birthYear = raw.birthYear;
        p.birthMonth = raw.birthMonth;
        p.birthDay = raw.birthDay;
        p.position = static_cast<Position>(coarsePosition(raw.position));
        p.age = playerAge(raw.birthYear, raw.birthMonth, raw.birthDay, 2026, 1, 1);
        if (p.age < 0) p.age = 23;
        allPlayers_.push_back(std::move(p));
    }
    std::cout << "dados carregados (" << datasetName() << "): " << clubs_.size() << " clubes, "
              << allPlayers_.size() << " jogadores\n";

    selectable_.clear();
    {
        std::unordered_map<uint16_t, int> squadSize;
        for (const auto& p : allPlayers_) {
            if (p.clubId == 0 || p.clubId == fcm::kDataFreeAgentClubId) continue;
            ++squadSize[p.clubId];
        }
        for (const auto& c : clubs_) {
            const auto it = squadSize.find(c.id);
            if (it != squadSize.end() && it->second >= 14) selectable_.push_back(c.id);
        }
        std::sort(selectable_.begin(), selectable_.end());
    }

    staff_ = loadStaff(assetsDir);
    std::cout << "técnicos carregados: " << staff_.all.size() << "\n";

    // Tabelas de texto do original (12 idiomas) para a localizacao da interface.
    localizer_.loadFromFile(std::filesystem::path("analysis/ui/strings.json"));
}

void Game::switchDataset(DataSetChoice choice) {
    if (choice == dataset_ || assetsDir_.empty()) return;
    const std::filesystem::path dir = assetsDir_;
    load(dir, choice);
    newCareer(userClub_, static_cast<uint32_t>(rng_.state));
}

// --- Carreira ----------------------------------------------------------------

void Game::newCareer(int clubIndex, uint32_t seed) {
    rng_.state = seed ? seed : 2026;
    userClub_ = 0;
    nextRound_ = 0;
    lastResult_ = {};
    fixtures_.clear();
    freeAgents_ = 0;
    nextFreeAgentId_ = 100000;

    if (clubs_.empty() || allPlayers_.empty()) return;

    std::unordered_map<uint16_t, std::vector<Player>> byClub;
    for (auto& p : allPlayers_) {
        if (p.clubId != 0 && p.clubId != 5000) byClub[p.clubId].push_back(p);
    }

    std::vector<uint16_t> withSquad = selectable_;
    for (auto& [id, squad] : byClub) {
        if (squad.size() >= 14 &&
            std::find(withSquad.begin(), withSquad.end(), id) == withSquad.end()) {
            withSquad.push_back(id);
        }
    }
    std::sort(withSquad.begin(), withSquad.end());
    if (withSquad.empty()) return;
    const auto& careerChoices = selectable_.empty() ? withSquad : selectable_;
    const int choice = std::clamp(clubIndex, 0, static_cast<int>(careerChoices.size()) - 1);
    const uint16_t userId = careerChoices[choice];
    const auto ui = std::lower_bound(withSquad.begin(), withSquad.end(), userId) - withSquad.begin();

    std::vector<uint16_t> picked{userId};

    // O CSD grava o pais/liga de cada clube: quando o clube do jogador tem
    // companheiros de liga suficientes, a temporada e disputada entre os
    // clubes reais da mesma liga (Espanha, Italia, Brasil, Alemanha...).
    uint16_t nation = 0;
    uint16_t division = 0;
    for (const auto& c : clubs_) {
        if (c.id == userId) {
            nation = c.nationId;
            division = c.division;
            break;
        }
    }
    std::vector<uint16_t> nationClubs;
    if (nation != 0) {
        std::unordered_map<uint16_t, double> strength;
        for (const auto& [id, squad] : byClub) {
            if (squad.size() < 14) continue;
            double sum = 0;
            const std::size_t used = std::min<std::size_t>(11, squad.size());
            for (std::size_t i = 0; i < used; ++i) sum += squad[i].rating;
            strength[id] = sum / static_cast<double>(used);
        }
        std::vector<uint16_t> divisionClubs;
        for (const auto& c : clubs_) {
            if (c.nationId != nation) continue;
            if (strength.find(c.id) == strength.end()) continue;
            nationClubs.push_back(c.id);
            if (division != 0 && c.division == division) divisionClubs.push_back(c.id);
        }
        if (divisionClubs.size() >= 8) nationClubs = std::move(divisionClubs);
        std::sort(nationClubs.begin(), nationClubs.end(),
                  [&strength](uint16_t a, uint16_t b) { return strength[a] > strength[b]; });
        if (nationClubs.size() > kLeagueSize) nationClubs.resize(kLeagueSize);
    }
    if (nationClubs.size() >= 8) {
        if (nationClubs.size() > static_cast<std::size_t>(kLeagueSize)) {
            nationClubs.resize(static_cast<std::size_t>(kLeagueSize));
        }
        // O clube do jogador sempre disputa a liga: entra no lugar do mais fraco.
        if (std::find(nationClubs.begin(), nationClubs.end(), userId) == nationClubs.end()) {
            if (nationClubs.size() >= static_cast<std::size_t>(kLeagueSize)) {
                nationClubs.back() = userId;
            } else {
                nationClubs.push_back(userId);
            }
        }
        picked = nationClubs;
        const auto chosen = std::find(picked.begin(), picked.end(), userId);
        std::rotate(picked.begin(), chosen, chosen + 1);
    } else {
        size_t step = std::max<size_t>(withSquad.size() / kLeagueSize, 1);
        for (size_t i = (static_cast<std::size_t>(ui) + step) % withSquad.size();
             picked.size() < kLeagueSize; i = (i + step) % withSquad.size()) {
            if (withSquad[i] != userId &&
                std::find(picked.begin(), picked.end(), withSquad[i]) == picked.end()) {
                picked.push_back(withSquad[i]);
            }
        }
    }

    league_.clear();
    for (uint16_t id : picked) {
        Club c;
        for (const auto& src : clubs_) {
            if (src.id == id) {
                c.id = src.id;
                c.name = src.name;
                c.stadium = src.stadium;
                c.kitColors = src.kitColors;
                c.nationId = src.nationId;
                c.division = src.division;
                break;
            }
        }
        if (c.name.empty()) c.name = "Clube " + std::to_string(id);
        c.players = byClub[id];
        std::sort(c.players.begin(), c.players.end(),
                  [](const Player& a, const Player& b) { return a.rating > b.rating; });
        league_.push_back(std::move(c));
    }

    userClub_ = 0;
    generateFixtures();
    buildTrainingSquad();
    seedMarket();
    setupCups();
    finance_.setBudget(cash_, 5000000);
    market_.setUserClub(league_[userClub_].id);

    // Sistemas de carreira: base/juvenil, objetivos da diretoria, papeis de
    // jogador, premios e scout (todos locais, sem qualquer servico externo).
    youth_.initialize(league_, rng_.state);
    // Regras de Elite Player Rules: perfis de divisao e nivel de academia.
    refreshEprProfiles();
    awards_.newSeason();
    discipline_.newSeason();
    playerRoles_.assign(league_[static_cast<std::size_t>(userClub_)].players, formation_);
    int reputation = 50;
    if (!league_[static_cast<std::size_t>(userClub_)].players.empty()) {
        int sum = 0;
        for (const auto& p : league_[static_cast<std::size_t>(userClub_)].players) sum += p.rating;
        reputation = sum / static_cast<int>(league_[static_cast<std::size_t>(userClub_)].players.size());
    }
    board_.setTargetsForNewCareer(league_[static_cast<std::size_t>(userClub_)].id,
                                   league_[static_cast<std::size_t>(userClub_)].name, reputation,
                                   rng_.state);
    scouting_.initialize(availablePlayers(), rng_.state);

    // Quimica do elenco, calendario de janelas e patrocinios.
    chemistry_.initialize(squad_.all(), rng_.state);
    // Instalações e centro médico: definem a qualidade do Recovery do clube.
    facilities_.initialize(league_[static_cast<std::size_t>(userClub_)], rng_.state);
    injuries_.initialize(playerLoads(), rng_.state);
    injuries_.setUserClub(league_[static_cast<std::size_t>(userClub_)].id);
    injuries_.setMedicalCenterLevel(std::max(1, facilities_.medicalQuality() / 5));
    // Contratos dos jogadores do elenco e do mercado.
    contracts_.initializeFrom(squad(), market_.players(), rng_.state, 2026 + seasonNumber_, 7,
                              league_[static_cast<std::size_t>(userClub_)].id);
    // Escalação automática e eixos táticos.
    lineup_.initialize(lineupPlayers(), rng_.state);
    lineup_.autoPick(lineupPlayers());
    tacticsModule_.initialize(squad(), rng_.state);
    tacticsModule_.setPlayerRoles(playerRoles_.roles());
    // Comissão técnica do clube do usuário (contratações a partir do CSD).
    for (const MarketClub& mc : market_.clubs()) {
        if (mc.id != league_[static_cast<std::size_t>(userClub_)].id) continue;
        clubStaff_.initialize(staff_, mc, rng_.state);
        break;
    }

    // Onda 7: amistosos, caixa de entrada, preparo de jogo, selecoes e agentes.
    friendlies_.initialize(friendlyClubs(), league_[static_cast<std::size_t>(userClub_)].id, rng_.state);
    {
        FriendlyScheduleOptions options;
        options.matchCount = 4;
        options.startDate = "2026-07-01";
        options.endDate = "2026-07-31";
        friendlies_.generatePreseasonSchedule(options);
    }
    inbox_.initialize(rng_.state);
    inbox_.setDate(1, 1);
    matchPrep_.initialize(matchPrepClubs(), rng_.state);
    matchPrep_.setSquad([&] {
        std::vector<MatchPrepPlayer> prepSquad;
        for (const Player& p : squad()) prepSquad.push_back(toMatchPrepPlayer(p));
        return prepSquad;
    }());
    matchPrep_.attachScouting(&scouting_);
    nationalTeams_.initialize(nationalClubs(), league_[static_cast<std::size_t>(userClub_)].id,
                              rng_.state, 1);
    nationalTeams_.flushInternationalCalendar(2026);
    agents_.initializeFrom(squad(), market_.players(), market_.clubs(), rng_.state);
    agents_.setUserClub(league_[static_cast<std::size_t>(userClub_)].id);

    // Onda 8: agenda semanal, torcida e retraining.
    agenda_.initialize(rng_.state, 1);
    fanSupport_.initialize(league_[static_cast<std::size_t>(userClub_)].name, reputation, rng_.state);
    fanSupport_.setLeagueSize(static_cast<int>(league_.size()));
    fanSupport_.createDefaultSeasonGoals();
    retraining_.initialize(retrainingStates(), rng_.state);

    // Copas: nacional (32 clubes da liga) e continentais (Super Cup, Winners
    // Cup, Conference Cup e Champions Cup).
    {
        NationalCupOptions options;
        options.name = "Copa Nacional";
        options.teamCount = static_cast<int>(std::min<std::size_t>(32, league_.size()));
        options.totalRounds = std::max(1, totalRounds_);
        options.calendarStartRound = 1;
        std::vector<uint16_t> leagueOrder;
        leagueOrder.reserve(league_.size());
        for (const Club& c : league_) leagueOrder.push_back(c.id);
        const auto cupClubs = nationalCupClubs();
        NationalCupClub userCup;
        if (!cupClubs.empty()) userCup = cupClubs.front();
        nationalCup_.initialize(cupClubs, userCup, leagueOrder, rng_.state, options);
    }
    continentalCups_.initialize(continentalClubs(), league_[static_cast<std::size_t>(userClub_)].id,
                                rng_.state);
    continentalCups_.setStartWeek(1);
    chemistry_.setSquadName(league_[static_cast<std::size_t>(userClub_)].name);
    chemistry_.setCaptain(playerRoles_.captain());
    chemistry_.evaluate(squad_.all());
    transferCalendar_.initialize(totalRounds_ > 0 ? totalRounds_ + 8 : 46, rng_.state);
    std::vector<std::string> clubNames;
    clubNames.reserve(league_.size());
    for (const auto& club : league_) clubNames.push_back(club.name);
    sponsorship_.initialize(clubNames, rng_.state);

    // Piramide nacional: 3 divisoes com os clubes reais do pais.
    buildNationalPyramid();

    // Imprensa, emprestimos, atributos ocultos e localizacao.
    media_.initialize(clubNames, rng_.state);
    loans_.initialize(availablePlayers(), market_.clubs(), rng_.state);
    loans_.setUserClub(league_[static_cast<std::size_t>(userClub_)].id);
    for (const Player& p : allPlayers_) {
        playerAttributes_.registerPlayer(p.id, p.name);
        playerAttributes_.setRating(p.id, p.rating);
    }
    {
        // Os dados decodificados do original ficam em analysis/ no projeto.
        const std::filesystem::path analysisDir = "analysis";
        playerAttributes_.loadFromAnalysis(analysisDir / "player-extra-fields.json",
                                           analysisDir / "player-age-reference.json");
    }
}

std::vector<PlayerLoad> Game::playerLoads() const {
    std::vector<PlayerLoad> loads;
    loads.reserve(squad().size());
    for (const Player& p : squad()) {
        PlayerLoad load;
        load.playerId = p.id;
        load.playerName = p.name;
        load.age = p.age;
        load.rating = p.rating;
        if (const auto* trained = squad_.find(p.id)) {
            load.minutesPlayedLastWeek = trained->minutesLastWeek;
            load.matchesPlayedLastWeek = trained->minutesPlayed > 0 ? 1 : 0;
            load.intensity = trained->fitness;
        }
        // Intensidade cresce com o rating:craques suffer mais desgaste.
        load.intensity = std::clamp(load.intensity + p.rating / 2, 10, 100);
        loads.push_back(std::move(load));
    }
    return loads;
}

std::vector<LineupPlayer> Game::lineupPlayers() const {
    std::vector<LineupPlayer> players;
    players.reserve(squad().size());
    for (const Player& p : squad()) {
        LineupPlayer lp;
        lp.id = p.id;
        lp.name = p.name;
        lp.rating = p.rating;
        lp.form = p.form;
        lp.age = p.age;
        lp.potential = p.potential;
        lp.position = p.position;
        lp.finePosition = p.finePosition;
        if (const auto* trained = squad_.find(p.id)) {
            lp.fitness = trained->fitness;
            lp.minutesLastWeek = trained->minutesLastWeek;
            lp.injured = trained->injured || !injuries_.isAvailable(p.id);
        }
        players.push_back(std::move(lp));
    }
    return players;
}

std::vector<FriendlyClub> Game::friendlyClubs() const {
    std::vector<FriendlyClub> result;
    result.reserve(league_.size());
    for (const Club& c : league_) {
        FriendlyClub fc;
        fc.id = c.id;
        fc.name = c.name;
        fc.stadium = c.stadium;
        fc.leagueTier = competition_.divisionOf(c.id) + 1;
        for (const Player& p : c.players) {
            FriendlyPlayer fp;
            fp.id = p.id;
            fp.name = p.name;
            fp.rating = p.rating;
            fp.form = p.form;
            fc.players.push_back(std::move(fp));
        }
        result.push_back(std::move(fc));
    }
    return result;
}

std::vector<MatchPrepClub> Game::matchPrepClubs() const {
    std::vector<MatchPrepClub> result;
    result.reserve(league_.size());
    for (const Club& c : league_) {
        MatchPrepClub mc;
        mc.id = c.id;
        mc.name = c.name;
        for (const Player& p : c.players) {
            mc.players.push_back(toMatchPrepPlayer(p));
        }
        result.push_back(std::move(mc));
    }
    return result;
}

std::vector<NationalClub> Game::nationalClubs() const {
    std::vector<NationalClub> result;
    result.reserve(league_.size());
    for (const Club& c : league_) {
        NationalClub nc;
        nc.id = c.id;
        nc.name = c.name;
        nc.nationId = c.nationId;
        for (const Player& p : c.players) {
            NationalPlayer np;
            np.id = p.id;
            np.clubId = c.id;
            np.nationId = c.nationId;
            np.name = p.name;
            np.clubName = c.name;
            np.rating = p.rating;
            np.age = p.age;
            np.position = p.finePosition;
            np.group = nationalPositionOf(p.finePosition);
            nc.players.push_back(std::move(np));
        }
        result.push_back(std::move(nc));
    }
    return result;
}

std::vector<RetrainingPlayerState> Game::retrainingStates() const {
    std::vector<RetrainingPlayerState> states;
    states.reserve(squad().size());
    for (const Player& p : squad()) {
        RetrainingPlayerState state;
        state.id = p.id;
        state.name = p.name;
        state.rating = p.rating;
        state.potential = p.potential;
        state.age = p.age;
        state.position = p.position;
        state.finePosition = p.finePosition;
        if (const auto* trained = squad_.find(p.id)) {
            state.morale = trained->morale;
            state.minutesLastWeek = trained->minutesLastWeek;
            state.minutesPlayed = trained->minutesPlayed;
            state.injured = trained->injured;
        }
        states.push_back(std::move(state));
    }
    return states;
}

std::vector<NationalCupClub> Game::nationalCupClubs() const {
    std::vector<NationalCupClub> clubs;
    clubs.reserve(league_.size());
    for (const Club& c : league_) {
        NationalCupClub cc;
        cc.clubId = c.id;
        cc.name = c.name;
        cc.stadium = c.stadium;
        cc.kitColors = c.kitColors;
        cc.nationId = c.nationId;
        double sum = 0;
        for (const Player& p : c.players) sum += p.rating;
        cc.strength = c.players.empty() ? 50.0 : sum / static_cast<double>(c.players.size());
        clubs.push_back(std::move(cc));
    }
    return clubs;
}

std::vector<ContinentalClub> Game::continentalClubs() const {
    std::vector<ContinentalClub> clubs;
    clubs.reserve(league_.size());
    for (const Club& c : league_) {
        ContinentalClub cc;
        cc.clubId = c.id;
        cc.name = c.name;
        cc.nationId = c.nationId;
        double sum = 0;
        for (const Player& p : c.players) sum += p.rating;
        cc.strength = c.players.empty() ? 50.0 : sum / static_cast<double>(c.players.size());
        cc.reputation = std::clamp(static_cast<int>(cc.strength), 20, 95);
        cc.userClub = c.id == league_[static_cast<std::size_t>(userClub_)].id;
        clubs.push_back(std::move(cc));
    }
    return clubs;
}

void Game::buildNationalPyramid() {
    // Divisao 0: a liga do usuario. Divisoes 1 e 2: clubes reais do mesmo
    // pais, ordenados por forca media do elenco.
    std::unordered_map<uint16_t, double> strength;
    std::unordered_map<uint16_t, int> size;
    for (const Player& p : allPlayers_) {
        if (p.clubId == 0 || p.clubId == fcm::kDataFreeAgentClubId) continue;
        strength[p.clubId] += p.rating;
        ++size[p.clubId];
    }
    uint16_t nation = 0;
    for (const Club& club : clubs_) {
        if (club.id == league_[static_cast<std::size_t>(userClub_)].id) {
            nation = club.nationId;
            break;
        }
    }

    std::vector<std::pair<double, uint16_t>> ranked;
    for (const Club& club : clubs_) {
        if (nation != 0 && club.nationId != nation) continue;
        if (size[club.id] < 14) continue;
        ranked.push_back({strength[club.id] / static_cast<double>(size[club.id]), club.id});
    }
    std::sort(ranked.begin(), ranked.end(),
              [](const auto& a, const auto& b) {
                  if (a.first != b.first) return a.first > b.first;
                  return a.second < b.second;
              });

    std::vector<Division> divisions(3);
    divisions[0] = Division{0, "Divisao Elite", {}, 1};
    divisions[1] = Division{1, "Divisao Media", {}, 2};
    divisions[2] = Division{2, "Divisao Base", {}, 3};

    std::size_t position = 0;
    for (int division = 0; division < 3; ++division) {
        const std::size_t limit = division == 0 ? league_.size() : 20;
        for (std::size_t i = 0; i < limit && position < ranked.size(); ++i, ++position) {
            divisions[static_cast<std::size_t>(division)].clubIds.push_back(ranked[position].second);
        }
    }
    competition_.setDivisions(std::move(divisions));
}

bool Game::applyPromotionAndRelegation() {
    lastPromotionSummary_.clear();
    if (league_.size() < 8 || competition_.divisions().size() < 2) return false;

    // Final da tabela: os dois ultimos caem, os dois melhores da divisao de
    // baixo sobem (times reais do CSD, com elencos reais).
    const auto rows = table_.standings();
    if (rows.size() != league_.size()) return false;

    std::vector<int> relegatedIndexes;
    for (std::size_t i = rows.size(); i-- > 0 && relegatedIndexes.size() < 2;) {
        if (rows[i].team == userClub_) continue;
        relegatedIndexes.push_back(static_cast<int>(i));
    }
    if (relegatedIndexes.size() < 2) return false;

    const auto& tierTwo = competition_.divisions()[1].clubIds;
    if (tierTwo.size() < 2) return false;

    // Candidatos a subir: os dois mais fortes da divisao abaixo que nao estao
    // na nossa liga.
    std::vector<std::pair<double, uint16_t>> candidates;
    std::unordered_map<uint16_t, double> strength;
    std::unordered_map<uint16_t, int> size;
    for (const Player& p : allPlayers_) {
        if (p.clubId == 0 || p.clubId == fcm::kDataFreeAgentClubId) continue;
        strength[p.clubId] += p.rating;
        ++size[p.clubId];
    }
    for (uint16_t clubId : tierTwo) {
        bool inLeague = false;
        for (const Club& club : league_) {
            if (club.id == clubId) {
                inLeague = true;
                break;
            }
        }
        if (inLeague || size[clubId] < 14) continue;
        candidates.push_back({strength[clubId] / static_cast<double>(size[clubId]), clubId});
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto& a, const auto& b) {
                  if (a.first != b.first) return a.first > b.first;
                  return a.second < b.second;
              });
    if (candidates.size() < 2) return false;

    // Remove os rebaixados e insere os promovidos, montando o clube promovido
    // com os dados reais do CSD.
    std::vector<uint16_t> relegatedIds;
    for (int index : relegatedIndexes) {
        if (index < 0 || index >= static_cast<int>(league_.size())) continue;
        relegatedIds.push_back(league_[static_cast<std::size_t>(index)].id);
    }
    std::vector<uint16_t> promotedIds{candidates[0].second, candidates[1].second};

    std::vector<Club> kept;
    kept.reserve(league_.size());
    for (const Club& club : league_) {
        if (std::find(relegatedIds.begin(), relegatedIds.end(), club.id) != relegatedIds.end()) continue;
        kept.push_back(club);
    }
    for (uint16_t clubId : promotedIds) {
        Club promoted;
        bool found = false;
        for (const Club& club : clubs_) {
            if (club.id != clubId) continue;
            promoted = club;
            found = true;
            break;
        }
        if (!found) continue;
        promoted.players.clear();
        for (const Player& p : allPlayers_) {
            if (p.clubId == clubId) promoted.players.push_back(p);
        }
        kept.push_back(std::move(promoted));
    }
    if (kept.size() != league_.size()) return false;

    // Mantem o clube do usuario na mesma posicao da tabela.
    int userIndex = -1;
    for (std::size_t i = 0; i < kept.size(); ++i) {
        if (kept[i].id == league_[static_cast<std::size_t>(userClub_)].id) {
            userIndex = static_cast<int>(i);
            break;
        }
    }
    if (userIndex < 0) return false;
    std::swap(kept[static_cast<std::size_t>(userIndex)], kept[static_cast<std::size_t>(userClub_)]);
    league_ = std::move(kept);

    // Atualiza a piramide: a nossa divisao passa a ser a composicao atual.
    std::vector<Division> divisions = competition_.divisions();
    divisions[0].clubIds.clear();
    for (const Club& club : league_) divisions[0].clubIds.push_back(club.id);
    for (uint16_t clubId : relegatedIds) {
        divisions[1].clubIds.push_back(clubId);
    }
    for (uint16_t clubId : promotedIds) {
        divisions[1].clubIds.erase(
            std::remove(divisions[1].clubIds.begin(), divisions[1].clubIds.end(), clubId),
            divisions[1].clubIds.end());
    }
    competition_.setDivisions(std::move(divisions));

    for (uint16_t clubId : promotedIds) {
        lastPromotionSummary_.push_back("Acesso: " + clubNameOf(clubId));
    }
    for (uint16_t clubId : relegatedIds) {
        lastPromotionSummary_.push_back("Rebaixamento: " + clubNameOf(clubId));
    }

    generateFixtures();
    buildTrainingSquad();
    seedMarket();
    return true;
}

bool Game::requestLoan(int playerId, uint16_t toClub) {
    return loans_.requestLoan(playerId, toClub) != 0;
}

std::string Game::clubNameOf(uint16_t clubId) const {
    for (const Club& club : league_) {
        if (club.id == clubId) return club.name;
    }
    for (const Club& club : clubs_) {
        if (club.id == clubId) return club.name;
    }
    return "Clube " + std::to_string(clubId);
}

void Game::generateFixtures() {
    std::vector<TeamInfo> teams;
    teams.reserve(league_.size());
    for (std::size_t i = 0; i < league_.size(); ++i) {
        teams.push_back({static_cast<int>(i), league_[i].name});
    }

    SeasonCalendarOptions options;
    options.startDate = "2026-01-24";
    options.daysBetweenRounds = 7;
    options.midSeasonBreakDays = 14;
    calendar_ = buildSeasonCalendar(teams, options);

    fixtures_.clear();
    for (const SeasonRound& round : calendar_) {
        for (const Fixture& fixture : round.fixtures) {
            Fixture copy = fixture;
            copy.round = round.roundIndex;
            fixtures_.push_back(copy);
        }
    }
    matchesPerRound_ = static_cast<int>(league_.size()) / 2;
    totalRounds_ = matchesPerRound_ > 0 ? static_cast<int>(fixtures_.size()) / matchesPerRound_ : 0;

    std::vector<TeamInfo> tableTeams;
    tableTeams.reserve(league_.size());
    for (std::size_t i = 0; i < league_.size(); ++i) {
        tableTeams.push_back({static_cast<int>(i), league_[i].name});
    }
    table_ = LeagueTable(tableTeams);
    table_.setTieBreakSeed(static_cast<uint64_t>(rng_.next()));
}

std::string Game::nextRoundLabel() const {
    if (nextRound_ < 0 || nextRound_ >= static_cast<int>(calendar_.size())) return {};
    return calendar_[static_cast<std::size_t>(nextRound_)].label;
}

std::string Game::nextRoundDate() const {
    if (nextRound_ < 0 || nextRound_ >= static_cast<int>(calendar_.size())) return {};
    return calendar_[static_cast<std::size_t>(nextRound_)].date;
}

void Game::buildTrainingSquad() {
    squad_ = Squad();
    const auto& players = league_[userClub_].players;
    for (const auto& p : players) {
        TrainablePlayer tp;
        tp.id = p.id;
        tp.name = p.name;
        tp.rating = p.rating;
        tp.fitness = 100;
        tp.morale = 70;
        tp.potential = p.potential > 0 ? std::min(99, p.potential) : std::min(99, p.rating + 8);
        tp.position = p.position;
        squad_.add(std::move(tp));
    }
}

void Game::syncSquadToLeague() {
    for (auto& tp : squad_.all()) {
        for (auto& p : league_[userClub_].players) {
            if (p.id != tp.id) continue;
            p.rating = tp.rating;
            p.form = tp.fitness;
            break;
        }
        for (auto& p : allPlayers_) {
            if (p.id != tp.id) continue;
            p.rating = tp.rating;
            break;
        }
    }
}

void Game::seedMarket() {
    std::unordered_map<uint16_t, std::string> clubNameById;
    clubNameById.reserve(clubs_.size() * 2);
    for (const auto& c : clubs_) clubNameById[c.id] = c.name;
    std::vector<MarketPlayer> players;
    players.reserve(allPlayers_.size());
    for (const auto& p : allPlayers_) {
        MarketPlayer mp;
        mp.id = p.id;
        mp.name = p.name;
        mp.rating = p.rating;
        mp.age = p.age;
        mp.clubId = p.clubId;
        mp.value = static_cast<long>(p.rating) * p.rating * 25000L;
        if (p.potential > p.rating) {
            mp.value = static_cast<long>(mp.value * (100 + (p.potential - p.rating) * 4) / 100);
        }
        mp.wage = static_cast<long>(p.rating) * 1000L;
        mp.potential = p.potential;
        mp.position = marketPosition(p.finePosition);
        mp.contractYearsLeft = p.contractYear > 0 ? std::max(0, p.contractYear - 2026) : 3;
        mp.contract.yearsRemaining = mp.contractYearsLeft;
        mp.contract.annualWage = mp.wage;
        const auto clubIt = clubNameById.find(p.clubId);
        if (clubIt != clubNameById.end()) mp.clubName = clubIt->second;
        players.push_back(std::move(mp));
    }
    std::vector<MarketClub> marketClubs;
    marketClubs.reserve(clubs_.size());
    std::unordered_map<uint16_t, std::pair<int, int>> clubRatingSum; // soma, quantidade
    for (const auto& p : allPlayers_) {
        if (p.clubId == 0 || p.clubId == fcm::kDataFreeAgentClubId) continue;
        auto& entry = clubRatingSum[p.clubId];
        entry.first += p.rating;
        ++entry.second;
    }
    for (const auto& c : clubs_) {
        MarketClub mc;
        mc.id = c.id;
        mc.name = c.name;
        const auto it = clubRatingSum.find(c.id);
        const int avg = (it != clubRatingSum.end() && it->second.second > 0)
                            ? it->second.first / it->second.second
                            : 70;
        mc.reputation = std::clamp(50 + (avg - 74) * 2, 20, 95);
        // O limite real do usuario e o saldo (Finance); aqui o orcamento do
        // clube e folgado para o modulo de mercado aceitar a proposta.
        const bool isUser = c.id == league_[userClub_].id;
        mc.budget = isUser ? 1000000000L
                           : 250000000L + static_cast<long>(hashName(c.name, c.id) % 250000000u);
        mc.wageBudget = isUser ? 5000000L : 20000000L;
        marketClubs.push_back(std::move(mc));
    }
    market_.seed(std::move(players), std::move(marketClubs), static_cast<uint32_t>(rng_.next()));
    market_.setUserClub(league_[userClub_].id);
    market_.setSeason(seasonNumber_);

    // Folha salarial do usuario: soma os contrtos dos jogadores do elenco.
    long wageBill = 0;
    for (const auto& mp : market_.players()) {
        if (mp.clubId == league_[static_cast<std::size_t>(userClub_)].id) wageBill += mp.wage;
    }
    finance_.registerWage(wageBill);
}

// --- Calendario interno e idades ------------------------------------------------

void Game::currentInGameDate(int& year, int& month, int& day) const {
    // Data corrente = data da proxima rodada no calendario da temporada
    // (rodada 1 = 2026-01-24, 7 dias entre rodadas). Sem calendario, cai para
    // 1 de janeiro do ano da temporada (2025 + numero da temporada).
    year = 2025 + seasonNumber_;
    month = 1;
    day = 1;
    if (nextRound_ >= 0 && nextRound_ < static_cast<int>(calendar_.size())) {
        const std::string& iso = calendar_[static_cast<std::size_t>(nextRound_)].date;
        int y = 0, m = 0, d = 0;
        if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) == 3 && y > 1900 &&
            m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            year = y;
            month = m;
            day = d;
        }
    }
}

void Game::refreshAges() {
    int nowYear = 0, nowMonth = 0, nowDay = 0;
    currentInGameDate(nowYear, nowMonth, nowDay);
    for (auto& p : allPlayers_) {
        const int age = playerAge(p.birthYear, p.birthMonth, p.birthDay,
                                  nowYear, nowMonth, nowDay);
        if (age > 0) p.age = age;
    }
    for (auto& club : league_) {
        for (auto& p : club.players) {
            const int age = playerAge(p.birthYear, p.birthMonth, p.birthDay,
                                      nowYear, nowMonth, nowDay);
            if (age > 0) p.age = age;
        }
    }
}

void Game::applyMarketTransfers(const std::vector<TransferOffer>& transfers) {
    const uint16_t userId = league_[static_cast<std::size_t>(userClub_)].id;

    // Sincroniza os elencos da liga com o resultado das negociacoes.
    for (const auto& mp : market_.players()) {
        Player* player = nullptr;
        for (auto& p : allPlayers_) {
            if (p.id == static_cast<uint16_t>(mp.id)) {
                player = &p;
                break;
            }
        }
        if (!player || player->clubId == mp.clubId) continue;
        const uint16_t from = player->clubId;
        for (auto& club : league_) {
            if (club.id != from) continue;
            club.players.erase(std::remove_if(club.players.begin(), club.players.end(),
                                              [id = static_cast<uint16_t>(mp.id)](const Player& p) {
                                                  return p.id == id;
                                              }),
                               club.players.end());
        }
        player->clubId = mp.clubId;
        for (auto& club : league_) {
            if (club.id != mp.clubId) continue;
            club.players.push_back(*player);
            std::sort(club.players.begin(), club.players.end(),
                      [](const Player& a, const Player& b) { return a.rating > b.rating; });
        }
    }

    // O usuario recebe/paga as negociacoes concluidas no mercado.
    for (const auto& offer : transfers) {
        if (offer.toClub == userId) {
            finance_.payPlayerPurchase(offer.fee, offer.annualWage);
        } else if (offer.fromClub == userId) {
            finance_.collectMatchRevenue(offer.fee);
        }
    }
    cash_ = finance_.balance();
}

// --- Simulação ----------------------------------------------------------------

int Game::strength(int club, bool home) const {
    const auto& squad = league_[club].players;
    if (squad.empty()) return 50;
    int sum = 0;
    for (const auto& p : squad) sum += p.rating + p.form - 70;
    int base = sum / static_cast<int>(squad.size());
    return base + (home ? 4 : 0) + (coachSkill(club) - 50) / 5;
}

MatchSide Game::sideForClub(uint16_t clubId, double fallbackStrength, bool home) const {
    (void)home;
    MatchSide side;
    const Club* club = nullptr;
    for (const auto& c : league_) {
        if (c.id == clubId) {
            club = &c;
            break;
        }
    }
    if (!club) {
        for (const auto& c : clubs_) {
            if (c.id == clubId) {
                side.clubName = c.name;
                break;
            }
        }
        if (side.clubName.empty()) side.clubName = "Clube " + std::to_string(clubId);
        side.attack = fallbackStrength;
        side.defence = fallbackStrength;
        side.midfield = fallbackStrength;
        side.playerRatings.push_back(static_cast<int>(fallbackStrength));
        side.playerNames.push_back("Elenco");
        return side;
    }

    side.clubName = club->name;
    std::vector<const Player*> squad;
    squad.reserve(club->players.size());
    for (const auto& p : club->players) squad.push_back(&p);
    std::sort(squad.begin(), squad.end(),
              [](const Player* a, const Player* b) { return a->rating > b->rating; });

    double attack = 0, defence = 0, midfield = 0, overall = 0;
    int attackN = 0, defenceN = 0, midfieldN = 0, count = 0;
    const bool isUserClub = club->id == league_[static_cast<std::size_t>(userClub_)].id;
    for (std::size_t i = 0; i < squad.size() && i < 11; ++i) {
        const Player* p = squad[i];
        // Suspensos nao entram em campo (cartao amarelo/vermelho).
        if (discipline_.isSuspended(p->id)) continue;
        // Condição física e moral do jogadorinfluem no rendimento em campo.
        double effective = p->rating;
        if (isUserClub) {
            // Lesoes do modulo medico tiram o jogador de campo.
            if (!injuries_.isAvailable(p->id)) continue;
            if (const auto* trained = squad_.find(p->id)) {
                if (trained->injured) continue;
                const double condition = (trained->fitness * 0.6 + trained->morale * 0.4) / 100.0;
                effective = p->rating * (0.75 + 0.25 * condition);
            }
            effective += injuries_.performanceModifier(p->id);
            // Eixos taticos (8 sliders 1..20) modulam ataque/defesa/meio.
            const TacticsModifiers mod = tacticsModule_.modifiers();
            effective += (mod.attack + mod.defence + mod.midfield) / 3.0;
        }
        side.playerRatings.push_back(static_cast<int>(effective));
        side.playerNames.push_back(p->name);
        overall += effective;
        ++count;
        if (p->position == Position::Forward) {
            attack += effective;
            ++attackN;
        } else if (p->position == Position::Midfielder) {
            attack += effective * 0.5;
            midfield += effective;
            ++attackN;
            ++midfieldN;
        } else {
            defence += effective;
            ++defenceN;
        }
    }
    if (count == 0) {
        side.attack = side.defence = side.midfield = 50.0;
        return side;
    }
    overall /= static_cast<double>(count);
    // O CSD não traz posições reais: usa a média do onze titular como base e
    // aplica apenas um ajuste leve por linha (sem isso ataque/defesa ficam
    // assimétricas e o motor de partida praticamente não gera chances).
    const double forwardsAvg = attackN > 0 ? attack / attackN : overall;
    const double defendersAvg = defenceN > 0 ? defence / defenceN : overall;
    const double midsAvg = midfieldN > 0 ? midfield / midfieldN : overall;
    side.attack = overall + (forwardsAvg - overall) * 0.25;
    side.defence = overall + (defendersAvg - overall) * 0.25;
    side.midfield = overall + (midsAvg - overall) * 0.25;

    // O técnico real do CSD influencia o rendimento da equipe.
    const StaffMember* coach = headCoach(staff_, clubId);
    if (coach) {
        const double bonus = (coach->skill - 50) * 0.4;
        side.attack += bonus;
        side.defence += bonus;
        side.midfield += bonus;
    }
    return side;
}

bool Game::assignScout(uint16_t scoutId) {
    const ScoutAssignment assignment = scouting_.assignScout(scoutId, "");
    return assignment.scoutId != 0;
}

bool Game::promoteYouthPlayer(uint16_t youthPlayerId) {
    const uint16_t userClubId = league_[static_cast<std::size_t>(userClub_)].id;
    for (const YouthPlayer& youth : youth_.promotionsReady()) {
        if (youth.id != youthPlayerId) continue;
        Player promoted = youth_.materialize(youth);
        if (promoted.clubId != userClubId) return false;
        if (!youth_.promote(youth.id, promoted)) return false;
        promoted = youth_.promotedPlayer(youth.id).value_or(promoted);
        int shirt = 1;
        for (const auto& p : league_[static_cast<std::size_t>(userClub_)].players) {
            shirt = std::max(shirt, p.shirtNumber + 1);
        }
        promoted.shirtNumber = shirt;
        league_[static_cast<std::size_t>(userClub_)].players.push_back(promoted);
        allPlayers_.push_back(promoted);
        std::sort(league_[static_cast<std::size_t>(userClub_)].players.begin(),
                  league_[static_cast<std::size_t>(userClub_)].players.end(),
                  [](const Player& a, const Player& b) { return a.rating > b.rating; });
        buildTrainingSquad();
        playerRoles_.assign(league_[static_cast<std::size_t>(userClub_)].players, formation_);
        return true;
    }
    return false;
}

std::vector<std::string> Game::seasonAwards() const {
    std::vector<ManagerAwardInfo> managers;
    const auto rows = standings();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const TableRow& row = rows[i];
        if (row.team < 0 || row.team >= static_cast<int>(league_.size())) continue;
        const Club& club = league_[static_cast<std::size_t>(row.team)];
        const StaffMember* coach = headCoach(staff_, club.id);
        ManagerAwardInfo info;
        info.clubId = club.id;
        info.clubName = club.name;
        info.managerName = coach != nullptr ? coach->name : std::string("Manager");
        info.skill = coach != nullptr ? coach->skill : 50;
        info.leaguePosition = static_cast<int>(i) + 1;
        managers.push_back(info);
    }
    const auto awards = awards_.compute(seasonNumber_, managers);
    return awards_.summary(awards);
}

std::vector<Player> Game::startingEleven(uint16_t clubId) const {
    std::vector<Player> eleven;
    const Club* club = nullptr;
    for (const auto& c : league_) {
        if (c.id == clubId) {
            club = &c;
            break;
        }
    }
    if (!club) return eleven;

    std::vector<const Player*> squad;
    squad.reserve(club->players.size());
    for (const auto& p : club->players) squad.push_back(&p);
    std::sort(squad.begin(), squad.end(),
              [](const Player* a, const Player* b) { return a->rating > b->rating; });

    const bool isUserClub = club->id == league_[static_cast<std::size_t>(userClub_)].id;
    for (std::size_t i = 0; i < squad.size() && eleven.size() < 11; ++i) {
        const Player* p = squad[i];
        if (discipline_.isSuspended(p->id)) continue;
        if (isUserClub) {
            if (const auto* trained = squad_.find(p->id); trained && trained->injured) continue;
        }
        eleven.push_back(*p);
    }
    return eleven;
}

void Game::registerMatchAwards(const std::vector<Player>& homeXI, const std::vector<Player>& awayXI,
                               const MatchResult& result, uint16_t homeClubId, uint16_t awayClubId,
                               const MatchSide& homeSide, const MatchSide& awaySide) {
    auto clubNameOf = [this](uint16_t id) {
        for (const auto& club : league_) {
            if (club.id == id) return club.name;
        }
        return std::string("Club");
    };

    auto registerSide = [&](const std::vector<Player>& xi, const MatchSide& side, uint16_t clubId) {
        if (xi.empty()) return;
        const std::string clubName = clubNameOf(clubId);
        double ratingSum = 0;
        for (const int rating : side.playerRatings) ratingSum += rating;
        const double average =
            side.playerRatings.empty() ? 0.0 : ratingSum / static_cast<double>(side.playerRatings.size());
        for (const Player& p : xi) {
            awards_.registerAppearances(p.id, p.name, p.clubId, clubName, 1);
            awards_.registerPlayerAge(p.id, p.age);
            ++seasonAppearances_[p.id];
            if (average > 0.0) awards_.registerPlayerRating(p.id, p.name, p.clubId, clubName, average);
        }
    };
    registerSide(homeXI, homeSide, homeClubId);
    registerSide(awayXI, awaySide, awayClubId);

    for (const MatchEvent& event : result.events) {
        if (event.type != MatchEventType::Goal || event.playerIndex < 0) continue;
        const std::vector<Player>& xi = event.side == 0 ? homeXI : awayXI;
        if (event.playerIndex >= static_cast<int>(xi.size())) continue;
        const Player& scorer = xi[static_cast<std::size_t>(event.playerIndex)];
        awards_.registerGoals(scorer.id, scorer.name, scorer.clubId, clubNameOf(scorer.clubId), 1);
        ++seasonGoals_[scorer.id];
    }
}

MatchReport Game::simulate(const Fixture& fixture, bool detailed) {
    MatchReport res;
    res.home = fixture.home;
    res.away = fixture.away;

    MatchSide home = sideForClub(league_[fixture.home].id, 50.0, true);
    MatchSide away = sideForClub(league_[fixture.away].id, 50.0, false);

    MatchConfig cfg;
    cfg.seed = static_cast<int>(rng_.next());
    cfg.homeAdvantage = 0.12 + (coachSkill(fixture.home) - coachSkill(fixture.away)) * 0.004;
    // O motor de partida usa os eixos taticos e os modificadores de elenco.
    const std::array<int, kTacticalAxisCount> axes = tacticsModule_.values();
    const auto fillTactics = [](MatchSideConfig& side, const std::array<int, kTacticalAxisCount>& v) {
        side.tactics.mentality = v[static_cast<std::size_t>(TacticalAxis::Mentality)];
        side.tactics.pressing = v[static_cast<std::size_t>(TacticalAxis::Pressing)];
        side.tactics.tempo = v[static_cast<std::size_t>(TacticalAxis::Tempo)];
        side.tactics.teamWidth = v[static_cast<std::size_t>(TacticalAxis::TeamWidth)];
        side.tactics.defenceWidth = v[static_cast<std::size_t>(TacticalAxis::DefenceWidth)];
        side.tactics.defenceLine = v[static_cast<std::size_t>(TacticalAxis::DefenceLine)];
        side.tactics.defensiveBalance = v[static_cast<std::size_t>(TacticalAxis::DefensiveBalance)];
        side.tactics.distribution = v[static_cast<std::size_t>(TacticalAxis::Distribution)];
    };
    const TacticsModifiers mods = tacticsModule_.modifiers();
    const bool homeIsUser = fixture.home == userClub_;
    MatchSideConfig& userSide = homeIsUser ? cfg.home : cfg.away;
    fillTactics(userSide, axes);
    // Os modificadores taticos sao deltas: convertidos em multiplicadores.
    const double squadModifier = tacticsModule_.teamPerformanceModifier();
    const auto scale = [](double delta) { return 1.0 + delta * 0.02; };
    userSide.modifiers.attack = scale(mods.attack) * squadModifier;
    userSide.modifiers.defence = scale(mods.defence) * squadModifier;
    userSide.modifiers.midfield = scale(mods.midfield) * squadModifier;
    userSide.modifiers.goalkeeper = scale(mods.goalkeeper) * squadModifier;
    userSide.modifiers.attackTactics = scale(mods.attack);
    userSide.modifiers.defenceTactics = scale(mods.defence);

    MatchResult result = simulateMatch(home, away, cfg);
    res.homeGoals = result.homeGoals;
    res.awayGoals = result.awayGoals;
    res.homeStats = result.homeStats;
    res.awayStats = result.awayStats;

    // Cartoes/suspensoes e premios da temporada usam o mesmo XI que entrou em
    // campo (mesma ordem dos indices usados nos eventos da partida).
    const std::vector<Player> homeXI =
        startingEleven(league_[static_cast<std::size_t>(fixture.home)].id);
    const std::vector<Player> awayXI =
        startingEleven(league_[static_cast<std::size_t>(fixture.away)].id);
    discipline_.applyMatch(homeXI, awayXI, result, rng_.next());
    registerMatchAwards(homeXI, awayXI, result, league_[static_cast<std::size_t>(fixture.home)].id,
                        league_[static_cast<std::size_t>(fixture.away)].id, home, away);

    if (detailed) {
        for (const auto& e : result.events) {
            if (e.type == MatchEventType::HalfTime || e.type == MatchEventType::FullTime) continue;
            res.events.push_back({e.minute, e.side == 0 ? fixture.home : fixture.away, e.detail});
            if (e.type != MatchEventType::Goal || e.playerIndex < 0) continue;
            const int side = e.side == 0 ? fixture.home : fixture.away;
            const MatchSide& sideInfo = e.side == 0 ? home : away;
            if (e.playerIndex >= static_cast<int>(sideInfo.playerNames.size())) continue;
            const std::string& scorer = sideInfo.playerNames[static_cast<std::size_t>(e.playerIndex)];
            for (auto& p : league_[static_cast<std::size_t>(side)].players) {
                if (p.name == scorer) {
                    ++p.goals;
                    break;
                }
            }
        }
    }
    return res;
}

void Game::applyResult(const Fixture& fixture) {
    table_.apply(fixture);
    if (fixture.home == userClub_ || fixture.away == userClub_) {
        const bool home = fixture.home == userClub_;
        {
            // Registro do jogo na caixa de entrada e no diário do clube.
            const std::string homeName = league_[static_cast<std::size_t>(fixture.home)].name;
            const std::string awayName = league_[static_cast<std::size_t>(fixture.away)].name;
            const std::string text = homeName + " " + std::to_string(fixture.homeGoals) + " x " +
                                     std::to_string(fixture.awayGoals) + " " + awayName;
            inbox_.logMatchResult(text);
        }
        const int scored = home ? fixture.homeGoals : fixture.awayGoals;
        const int conceded = home ? fixture.awayGoals : fixture.homeGoals;
        long revenue = 50000L + scored * 20000L - conceded * 10000L;
        if (revenue > 0) finance_.collectMatchRevenue(revenue);

        // Bilheteria: casa recebe 100%, fora 35% da cota do visitante.
        int position = 1;
        const auto rows = table_.standings();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].team == userClub_) {
                position = static_cast<int>(i) + 1;
                break;
            }
        }
        const long attendance = 40000L + 1200L * std::max(0, 20 - position);
        finance_.collectTicketRevenue(Finance::ticketRevenue(attendance, 85, home));

        // Patrocinio por performance (posicao na tabela como percentual).
        const int performance = std::clamp(100 - (position - 1) * 4, 20, 100);
        finance_.collectSponsorshipRevenue(Finance::sponsorshipRevenue(180000L, performance));

        // Bonus por gols marcados.
        finance_.collectBonusRevenue(Finance::bonusRevenue(scored, 0, 15000L, 9000L));

        // Imprensa: manchete do jogo com o resultado real.
        media_.reportMatch(fixture.home, fixture.away, fixture.homeGoals, fixture.awayGoals,
                           league_[static_cast<std::size_t>(fixture.home)].name,
                           league_[static_cast<std::size_t>(fixture.away)].name, true);

        // Salarios da semana e manutencao do elenco.
        finance_.payScheduledWages(1);
        finance_.paySquadMaintenance(120000L);

        for (auto& p : league_[userClub_].players) {
            p.form = std::clamp(p.form + (scored > conceded ? 3 : (scored == conceded ? 0 : -3)), 20, 100);
        }
        cash_ = finance_.balance();

        // Moral/confianca do elenco refletem o resultado.
        training_.applyMatchOutcome(squad_, scored > conceded, scored, conceded,
                                    static_cast<uint32_t>(rng_.next()));
    }
}

MatchReport Game::playNext() {
    lastResult_ = {};
    if (seasonFinished()) return lastResult_;
    int first = nextRound_ * matchesPerRound_;
    int last = first + matchesPerRound_;
    for (int i = first; i < last && i < static_cast<int>(fixtures_.size()); ++i) {
        auto& f = fixtures_[static_cast<std::size_t>(i)];
        if (f.played) continue;
        bool detailed = (f.home == userClub_ || f.away == userClub_);
        MatchReport res = simulate(f, detailed);
        f.homeGoals = res.homeGoals;
        f.awayGoals = res.awayGoals;
        f.played = true;
        applyResult(f);
        if (detailed) lastResult_ = res;
    }
    nextRound_ += 1;
    training_.applyInjuries(squad_, static_cast<uint32_t>(rng_.next()));
    syncSquadToLeague();
    refreshAges();

    // Suspensoes: quemParticipou da rodada cumpre um jogo de suspensao.
    std::vector<uint16_t> participants;
    for (const auto& f : fixtures_) {
        if (f.round != nextRound_ - 1) continue;
        for (const Player& p : startingEleven(league_[static_cast<std::size_t>(f.home)].id)) {
            participants.push_back(p.id);
        }
        for (const Player& p : startingEleven(league_[static_cast<std::size_t>(f.away)].id)) {
            participants.push_back(p.id);
        }
    }
    discipline_.consumeSuspensions(participants);
    scouting_.advanceWeek();

    // Lesões e centro médico: carga da rodada, recuperação semanal e custo
    // do tratamento ( debit do saldo do clube).
    injuries_.applyMatchLoad(playerLoads());
    injuries_.advanceWeek(playerLoads());
    const long medicalCost = injuries_.lastWeekTreatmentCost();
    if (medicalCost > 0) {
        finance_.paySquadMaintenance(medicalCost);
        cash_ -= medicalCost;
    }
    // Instalações: desgaste semanal e cobrança de manutenção.
    facilities_.recordTrainingUse(static_cast<int>(squad_.all().size()));
    facilities_.advanceWeek(static_cast<uint32_t>(rng_.next()));
    const long maintenance = facilities_.weeklyMaintenanceCost();
    if (maintenance > 0) {
        finance_.paySquadMaintenance(maintenance);
        cash_ -= maintenance;
    }
    // Comissão técnica: satisfacao e avisos da semana.
    for (const std::string& line : clubStaff_.advanceWeek()) {
        (void)line;
    }
    // Contratos: avanco mensal (expiracoes e renovacoes).
    const int month = ((nextRound_ / 4) % 12) + 1;
    contracts_.advanceMonth(month);

    // Caixa de entrada, selecoes e preparo de jogo avancam a cada rodada.
    inbox_.advanceWeek(1);
    inbox_.setDate(nextRound_ + 1, nextRound_ + 1);
    nationalTeams_.setCurrentWeek(nextRound_ + 1);
    nationalTeams_.advanceWeek(nextRound_ + 1);
    matchPrep_.advanceRound();
    // Copas: nacional e continentais avancam com a rodada.
    advanceCupRound();

    // Agenda da semana: registra o jogo da rodada como marco.
    agenda_.beginWeek(nextRound_ + 1, nextRoundDate());
    agenda_.setTransferWindowOpen(transferWindowOpen());

    // IA de transferencias: atualizacao semanal enquanto a janela estiver
    // aberta (no original TransferMarket::DailyUpdate roda todo dia, com
    // janelas de verao e inverno explicitas; o port avanca em rodadas).
    if (transferWindowOpen()) {
        const std::vector<TransferOffer> weekly =
            market_.simulateWindow(static_cast<uint32_t>(rng_.next()), 1);
        if (!weekly.empty()) applyMarketTransfers(weekly);
    }
    {
        AgendaMilestone milestone;
        milestone.type = AgendaMilestoneType::LeagueMatch;
        milestone.week = nextRound_ + 1;
        milestone.fixtureRound = nextRound_;
        milestone.title = "Jogo da rodada " + std::to_string(nextRound_);
        agenda_.addMilestone(milestone);
    }

    // Retraining: evolucao semanal e reacao dos jogadores (afeta a moral).
    std::vector<RetrainingPlayerState> retrainingWeek = retrainingStates();
    for (const PlayerReaction& reaction : retraining_.advanceWeek(retrainingWeek)) {
        if (TrainablePlayer* player = squad_.find(reaction.playerId)) {
            player->morale = std::clamp(player->morale + reaction.moraleChange, 0, 100);
        }
    }

    // Patrocinios: receita semanal e bonus por gol/vitoria do usuario.
    sponsorship_.advanceWeek();
    const long weeklySponsorship = sponsorship_.weeklyIncome();
    if (weeklySponsorship > 0) {
        finance_.applyBalanceDelta(weeklySponsorship);
        cash_ += weeklySponsorship;
    }
    for (const auto& f : fixtures_) {
        if (f.round != nextRound_ - 1) continue;
        const bool userIsHome = f.home == userClub_;
        const bool userIsAway = f.away == userClub_;
        if (!userIsHome && !userIsAway) break;
        const int goalsFor = userIsHome ? lastResult_.homeGoals : lastResult_.awayGoals;
        const bool win = goalsFor > (userIsHome ? lastResult_.awayGoals : lastResult_.homeGoals);
        const long bonus = sponsorship_.onMatchResult(goalsFor, win);
        if (bonus > 0) {
            finance_.applyBalanceDelta(bonus);
            cash_ += bonus;
        }
        break;
    }
    chemistry_.evaluate(squad_.all());

    // Objetivos da diretoria: avaliados a cada rodada com a situacao real.
    const auto rows = table_.standings();
    std::vector<std::string> leagueNames;
    leagueNames.reserve(league_.size());
    for (const auto& club : league_) leagueNames.push_back(club.name);
    int userPosition = static_cast<int>(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].team == userClub_) {
            userPosition = static_cast<int>(i) + 1;
            break;
        }
    }
    int youthQuality = 0;
    if (const Academy* academy = youth_.academyFor(league_[static_cast<std::size_t>(userClub_)].id)) {
        youthQuality = academy->quality;
    }
    // Torcida: reage ao resultado do usuario na rodada.
    {
        int position = 1;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].team == userClub_) {
                position = static_cast<int>(i) + 1;
                break;
            }
        }
        int goalsFor = 0;
        int goalsAgainst = 0;
        for (const auto& f : fixtures_) {
            if (f.round != nextRound_ - 1) continue;
            if (f.home != userClub_ && f.away != userClub_) continue;
            goalsFor = f.home == userClub_ ? f.homeGoals : f.awayGoals;
            goalsAgainst = f.home == userClub_ ? f.awayGoals : f.homeGoals;
            break;
        }
        if (goalsFor > 0 || goalsAgainst > 0) {
            fanSupport_.onMatchResult(goalsFor, goalsAgainst, position,
                                      static_cast<int>(league_.size()), false);
        }
        fanSupport_.advanceWeek();
        const long fanBonus = fanSupport_.collectCampaignBonus();
        if (fanBonus > 0) {
            finance_.applyBalanceDelta(fanBonus);
            cash_ += fanBonus;
        }
    }
    board_.evaluate(rows, leagueNames, userPosition, finance_.balance(), finance_.wageBill(),
                    youthQuality, false);
    return lastResult_;
}

void Game::setTrainingIntensity(TrainingIntensity intensity) {
    TrainingPlan plan = training_.plan();
    plan.intensity = intensity;
    training_.setPlan(plan);
}

std::vector<TrainablePlayer> Game::startingXI() const {
    return tactics_.selectStartingXI(squad_, formation_);
}

bool Game::renewContract(int playerId, int years, long annualWage) {
    const bool ok = market_.renewContract(playerId, years, annualWage, 0);
    if (!ok) return false;
    for (auto& p : league_[static_cast<std::size_t>(userClub_)].players) {
        if (p.id != static_cast<uint16_t>(playerId)) continue;
        p.contractYear = 2026 + years;
        break;
    }
    for (auto& p : allPlayers_) {
        if (p.id == static_cast<uint16_t>(playerId)) p.contractYear = 2026 + years;
    }
    return true;
}

TransferOffer Game::aiOfferFor(int playerId, uint16_t buyerClub) const {
    return market_.aiOfferFor(playerId, buyerClub, static_cast<uint32_t>(rng_.state));
}

// --- Onda 6: acoes publicas dos novos sistemas -------------------------------

bool Game::playerAvailable(uint16_t playerId) const {
    return injuries_.isAvailable(playerId);
}

int Game::playerPerformanceModifier(uint16_t playerId) const {
    return injuries_.performanceModifier(playerId);
}

std::string Game::renewPlayerContract(uint16_t playerId, int years, long annualWage) {
    const RenewalOutcome outcome = contracts_.negotiateRenewal(playerId, annualWage, years);
    if (outcome.accepted) {
        renewContract(playerId, years, annualWage);
    }
    return outcome.message;
}

bool Game::hireStaff(int staffId, StaffPost post) {
    const StaffActionResult result = clubStaff_.hireCandidate(staffId, post);
    if (!result.success) return false;
    if (result.cost > 0) {
        finance_.applyBalanceDelta(-result.cost);
        cash_ -= result.cost;
    }
    return true;
}

bool Game::dismissStaff(int staffId) {
    const StaffActionResult result = clubStaff_.dismissStaff(staffId);
    if (!result.success) return false;
    if (result.cost > 0) {
        finance_.applyBalanceDelta(-result.cost);
        cash_ -= result.cost;
    }
    return true;
}

bool Game::upgradeFacility(FacilityId id, int levels) {
    const long cost = facilities_.upgradeCost(id, levels);
    if (cost <= 0) return false;
    if (!finance_.canAfford(cost, 0)) return false;
    if (!facilities_.upgradeFacility(id, levels, finance_.balance())) return false;
    finance_.applyBalanceDelta(-cost);
    cash_ -= cost;
    return true;
}

bool Game::setTacticalAxis(TacticalAxis axis, int value) {
    tacticsModule_.set(axis, value);
    tacticsModule_.applySquadImpact(squad_);
    return true;
}

bool Game::applyTacticalPreset(const std::string& preset) {
    if (!tacticsModule_.applyPreset(preset)) return false;
    tacticsModule_.applySquadImpact(squad_);
    return true;
}

std::string Game::conductTeamTalk(TeamTalkMoment moment, TeamTalkOption option) {
    const TeamTalkResult result = tacticsModule_.teamTalk().conduct(moment, option, squad_);
    return result.text;
}

bool Game::setLineupPlayer(uint16_t playerId, LineupSlot slot) {
    return lineup_.setLineup(playerId, slot);
}

std::vector<std::string> Game::prepareForNextOpponent() {
    if (nextRound_ >= static_cast<int>(fixtures_.size())) return {};
    const Fixture& next = fixtures_[static_cast<std::size_t>(nextRound_)];
    const int opponentIndex = next.home == userClub_ ? next.away : next.home;
    if (opponentIndex < 0 || opponentIndex >= static_cast<int>(league_.size())) return {};
    const uint16_t opponentId = league_[static_cast<std::size_t>(opponentIndex)].id;
    matchPrep_.analyzeOpponent(opponentId);
    return matchPrep_.reportSummary(opponentId);
}

bool Game::callUpPlayer(uint16_t playerId) {
    return nationalTeams_.callUp(playerId);
}

bool Game::playNextFriendly() {
    if (!friendlies_.simulateNextFriendly()) return false;    // O desgaste dos amistosos entra no estado do elenco.
    for (const FriendlyImpact& impact : friendlies_.lastImpacts()) {
        for (const auto& trained : squad_.all()) {
            if (trained.name != impact.playerName) continue;
            if (TrainablePlayer* player = squad_.find(trained.id)) {
                player->fitness = std::clamp(player->fitness - impact.fatigueAdded, 0, 100);
                player->morale = std::clamp(player->morale + impact.moraleDelta, 0, 100);
            }
        }
    }
    return true;
}

bool Game::startRetraining(uint16_t playerId, Position target, PlayerPosition targetFine) {
    if (!retraining_.startRetraining(playerId, target, targetFine, 8, finance_.balance())) return false;
    // O plano passa a valer no elenco do clube.
    for (auto& p : league_[static_cast<std::size_t>(userClub_)].players) {
        if (p.id != playerId) continue;
        p.position = target;
        p.finePosition = targetFine;
        break;
    }
    for (auto& p : allPlayers_) {
        if (p.id == playerId) {
            p.position = target;
            p.finePosition = targetFine;
        }
    }
    return true;
}

bool Game::specializePlayer(uint16_t playerId, Specialization specialization, int level) {
    if (!retraining_.specialize(playerId, specialization, level)) return false;
    const long cost = retraining_.retrainingUpfrontCost(playerId);
    if (cost > 0) {
        finance_.applyBalanceDelta(-cost);
        cash_ -= cost;
    }
    return true;
}

void Game::advanceCupRound() {
    // Copa nacional: avanca para a rodada atual do calendario.
    nationalCup_.setRound(nextRound_ + 1);
    for (const NationalCupFixture& fixture : nationalCup_.advanceRound()) {
        if (fixture.home != league_[static_cast<std::size_t>(userClub_)].id &&
            fixture.away != league_[static_cast<std::size_t>(userClub_)].id) {
            continue;
        }
        const std::string homeName = clubNameOf(fixture.home);
        const std::string awayName = clubNameOf(fixture.away);
        inbox_.logMatchResult("Copa Nacional: " + homeName + " " +
                               std::to_string(fixture.homeGoals) + " x " +
                               std::to_string(fixture.awayGoals) + " " + awayName);
    }
    // Copas continentais: uma rodada por semana.
    continentalCups_.advanceWeek();
    for (int i = 0; i < continentalCups_.competitionCount(); ++i) {
        const long prize = continentalCups_.userPrizeMoney(i);
        if (prize > 0 && continentalCups_.isFinished(i)) {
            finance_.applyBalanceDelta(prize);
            cash_ += prize;
        }
    }
}

std::vector<std::string> Game::cupSummary() const {
    std::vector<std::string> lines;
    for (const std::string& line : nationalCup_.summary()) lines.push_back(line);
    for (const std::string& line : continentalCups_.summary()) lines.push_back(line);
    return lines;
}

TransferOffer Game::proposeTransfer(int playerId, uint16_t toClub, long fee, long wage) const {
    return market_.proposeTransfer(playerId, toClub, fee, wage);
}

void Game::simulateRestOfSeason() {
    while (!seasonFinished()) playNext();
}

bool Game::advanceToNextSeason() {
    if (!seasonFinished()) return false;

    // Pre-temporada: os amistosos agendados sao disputados antes da nova
    // temporada comecar.
    while (playNextFriendly()) {
        // Todos os amistosos da agenda sao disputados.
    }

    // Prêmio por posição final na liga.
    auto rows = table_.standings();
    long prize = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].team != userClub_) continue;
        const long base = 40000000L - static_cast<long>(i) * 1900000L;
        prize = std::max(0L, base);
        break;
    }
    finance_.collectMatchRevenue(prize);
    cash_ += prize;

    // Janela de transferencias (verao): a IA negocia (listados, orcamentos,
    // contratos). A IA tambem age semana a semana durante as janelas abertas
    // em playNext(); este bloco fecha a janela de fim de temporada.
    const std::vector<TransferOffer> windowTransfers =
        market_.simulateWindow(static_cast<uint32_t>(rng_.next()), 6);
    applyMarketTransfers(windowTransfers);

    finance_.payScheduledWages(4);

    // Historico multi-temporada: a temporada que termina entra no historico.
    {
        const Club& club = league_[static_cast<std::size_t>(userClub_)];
        const StaffMember* coach = headCoach(staff_, club.id);
        const std::string year = std::to_string(2025 + seasonNumber_);
        SeasonRecord record;
        record.seasonNumber = seasonNumber_;
        record.year = year;
        record.clubName = club.name;
        record.managerName = coach != nullptr ? coach->name : std::string("Manager");
        int position = 1;
        const auto rows = table_.standings();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].team != userClub_) continue;
            position = static_cast<int>(i) + 1;
            record.leaguePosition = position;
            record.leaguePoints = rows[i].points;
            record.played = rows[i].played;
            record.won = rows[i].won;
            record.drawn = rows[i].drawn;
            record.lost = rows[i].lost;
            record.goalsFor = rows[i].goalsFor;
            record.goalsAgainst = rows[i].goalsAgainst;
            break;
        }
        seasonHistory_.recordSeason(record);

        // Trofeus: titulo da liga, copa nacional e copas continentais.
        if (position == 1) {
            seasonHistory_.recordTrophy({leagueName(), year, club.name, true, 0, ""});
        }
        if (nationalCup_.champion() == club.id) {
            seasonHistory_.recordTrophy({"Copa Nacional", year, club.name, true, 0, ""});
        } else if (nationalCup_.runnerUp() == club.id) {
            seasonHistory_.recordTrophy({"Copa Nacional", year, club.name, false, 0, "Vice-campeao"});
        }
        for (int c = 0; c < continentalCups_.competitionCount(); ++c) {
            const auto& competition = continentalCups_.competition(c);
            if (continentalCups_.champion(c) == club.id) {
                seasonHistory_.recordTrophy({competition.name, year, club.name, true, 0, ""});
            }
        }

        // Estatisticas individuais da temporada do usuario.
        for (const Player& p : club.players) {
            const int apps = seasonAppearances_[p.id];
            const int goals = seasonGoals_[p.id];
            if (apps <= 0 && goals <= 0) continue;
            seasonHistory_.recordPlayerMatch({p.name, apps, goals, 0, p.rating, 0, 0, ""});
            if (goals > 0) {
                seasonHistory_.recordScorer({p.name, seasonNumber_, club.name, goals, apps});
            }
        }
        seasonAppearances_.clear();
        seasonGoals_.clear();
    }

    ++seasonNumber_;
    for (auto& p : allPlayers_) {
        if (p.contractYear > 0 && p.contractYear <= 2025 + seasonNumber_) {
            p.contractYear = 2025 + seasonNumber_;
        }
    }
    for (auto& club : league_) {
        for (auto& p : club.players) {
            p.form = std::clamp(p.form + 10, 20, 100);
        }
    }
    // Idades recalculadas pela regra do original (ano corrente - ano de
    // nascimento, -1 antes do aniversario).
    refreshAges();

    nextRound_ = 0;
    lastResult_ = {};
    applyPromotionAndRelegation();
    refreshEprProfiles();
    generateFixtures();
    buildTrainingSquad();
    seedMarket();
    setupCups();

    // Sistemas de carreira: encerra a temporada (premios) e abre a seguinte.
    lastSeasonAwards_ = seasonAwards();
    youth_.newSeason();
    awards_.newSeason();
    discipline_.newSeason();

    // Promocoes da base: jovens prontos entram no elenco do usuario.
    const uint16_t userClubId = league_[static_cast<std::size_t>(userClub_)].id;
    for (const YouthPlayer& youth : youth_.promotionsReady()) {
        Player promoted = youth_.materialize(youth);
        if (promoted.clubId != userClubId) continue;
        if (!youth_.promote(youth.id, promoted)) continue;
        promoted = youth_.promotedPlayer(youth.id).value_or(promoted);
        int shirt = 1;
        for (const auto& p : league_[static_cast<std::size_t>(userClub_)].players) {
            shirt = std::max(shirt, p.shirtNumber + 1);
        }
        promoted.shirtNumber = shirt;
        league_[static_cast<std::size_t>(userClub_)].players.push_back(promoted);
        allPlayers_.push_back(promoted);
        std::sort(league_[static_cast<std::size_t>(userClub_)].players.begin(),
                  league_[static_cast<std::size_t>(userClub_)].players.end(),
                  [](const Player& a, const Player& b) { return a.rating > b.rating; });
    }
    buildTrainingSquad();
    playerRoles_.assign(league_[static_cast<std::size_t>(userClub_)].players, formation_);

    int reputation = 50;
    if (!league_[static_cast<std::size_t>(userClub_)].players.empty()) {
        int sum = 0;
        for (const auto& p : league_[static_cast<std::size_t>(userClub_)].players) sum += p.rating;
        reputation = sum / static_cast<int>(league_[static_cast<std::size_t>(userClub_)].players.size());
    }
    board_.setTargetsForNewCareer(userClubId, league_[static_cast<std::size_t>(userClub_)].name,
                                   reputation, rng_.state);
    scouting_.initialize(availablePlayers(), rng_.state);
    return true;
}

// --- Treino e táticas ------------------------------------------------------------

void Game::setMentality(int value) {
    // 0 = defensiva, 1 = normal, 2 = ofensiva → escala 1..5 das formações.
    formation_.mentality = value <= 0 ? 1 : (value == 1 ? 3 : 5);
}

void Game::setTactics(int mentality, int pressing, int tempo) {
    formation_.mentality = std::clamp(mentality, 1, 5);
    formation_.pressing = std::clamp(pressing, 1, 5);
    formation_.tempo = std::clamp(tempo, 1, 5);
    playerRoles_.assign(league_[static_cast<std::size_t>(userClub_)].players, formation_);
    chemistry_.setCaptain(playerRoles_.captain());
    chemistry_.setFormation(formation_.name);
    chemistry_.evaluate(squad_.all());
}

void Game::trainWeek() {
    training_.trainWeek(squad_, trainingFocus_, static_cast<uint32_t>(rng_.next()));
    syncSquadToLeague();
}

void Game::restSquad() {
    training_.rest(squad_);
    syncSquadToLeague();
}

double Game::teamStrength() const {
    return tactics_.teamStrength(squad_.all(), formation_) * chemistry_.bonus();
}

// --- Mercado ------------------------------------------------------------------------

std::vector<MarketPlayer> Game::availablePlayers() const {
    std::vector<MarketPlayer> list = market_.available();
    std::sort(list.begin(), list.end(),
              [](const MarketPlayer& a, const MarketPlayer& b) {
                  return a.rating > b.rating;
              });
    if (list.size() > 40) list.resize(40);
    return list;
}

std::vector<MarketPlayer> Game::listedPlayers() const {
    std::vector<MarketPlayer> list;
    for (const auto& p : market_.players()) {
        if (market_.isListed(p.id) && p.clubId != market_.userClub()) list.push_back(p);
    }
    return list;
}

long Game::valuation(int playerId) const {
    for (const auto& p : market_.players()) {
        if (p.id == playerId) return market_.valuation(p);
    }
    return 0;
}

bool Game::listPlayerForSale(int playerId) {
    for (const auto& p : league_[userClub_].players) {
        if (p.id == playerId) {
            market_.listPlayer(playerId);
            return true;
        }
    }
    return false;
}

bool Game::unlistPlayer(int playerId) { return market_.unlistPlayer(playerId); }

bool Game::buyPlayer(int playerId, long fee) {
    TransferOffer offer = market_.makeOffer(playerId, league_[userClub_].id, fee,
                                                     fee / 20 + 1000);
    if (market_.evaluate(offer) != OfferStatus::Accepted) return false;
    if (!finance_.canAfford(fee, offer.annualWage)) return false;
    if (!market_.execute(offer)) return false;
    finance_.payTransfer(fee, offer.annualWage);

    // Move o jogador no estado do jogo.
    uint16_t fromClub = offer.fromClub;
    for (auto& p : allPlayers_) {
        if (p.id == playerId) p.clubId = league_[userClub_].id;
    }
    for (auto& club : league_) {
        if (club.id != fromClub) continue;
        club.players.erase(std::remove_if(club.players.begin(), club.players.end(),
                                          [playerId](const Player& p) { return p.id == playerId; }),
                           club.players.end());
    }
    Player* existing = findPlayer(static_cast<uint16_t>(playerId));
    if (existing) {
        Player copy = *existing;
        copy.clubId = league_[userClub_].id;
        league_[userClub_].players.push_back(copy);
        std::sort(league_[userClub_].players.begin(), league_[userClub_].players.end(),
                  [](const Player& a, const Player& b) { return a.rating > b.rating; });
    }
    buildTrainingSquad();
    return true;
}

std::vector<TransferOffer> Game::incomingOffers() const {
    std::vector<TransferOffer> offers;
    const uint16_t userId = league_[static_cast<std::size_t>(userClub_)].id;
    for (const MarketPlayer& player : listedPlayers()) {
        if (player.clubId != userId) continue;
        long bestFee = -1;
        TransferOffer best;
        for (const Club& club : league_) {
            if (club.id == userId) continue;
            const uint32_t seed = static_cast<uint32_t>(player.id) * 131u +
                                  static_cast<uint32_t>(club.id);
            const TransferOffer offer = market_.aiOfferFor(player.id, club.id, seed);
            if (offer.fee < 0 || offer.annualWage < 0) continue;
            if (offer.fee > bestFee) {
                bestFee = offer.fee;
                best = offer;
            }
        }
        if (bestFee >= 0) offers.push_back(best);
    }
    std::sort(offers.begin(), offers.end(), [](const TransferOffer& a, const TransferOffer& b) {
        return a.fee > b.fee;
    });
    return offers;
}

bool Game::sellListedPlayer(int playerId, uint16_t buyerClub, long fee) {
    if (fee < 0) return false;
    // O jogador precisa estar no elenco do usuario e na lista de vendas.
    bool owned = false;
    for (const Player& p : league_[userClub_].players) {
        if (p.id == playerId) {
            owned = true;
            break;
        }
    }
    if (!owned || !market_.isListed(playerId)) return false;

    // O comprador e um clube real da liga (a IA) e tem espaco no elenco.
    int buyerIndex = -1;
    for (std::size_t i = 0; i < league_.size(); ++i) {
        if (league_[i].id == buyerClub) {
            buyerIndex = static_cast<int>(i);
            break;
        }
    }
    if (buyerIndex < 0) return false;

    Player sold;
    auto& roster = league_[userClub_].players;
    for (const Player& p : roster) {
        if (p.id == playerId) {
            sold = p;
            break;
        }
    }
    roster.erase(std::remove_if(roster.begin(), roster.end(),
                                [playerId](const Player& p) { return p.id == playerId; }),
                 roster.end());

    sold.clubId = buyerClub;
    league_[static_cast<std::size_t>(buyerIndex)].players.push_back(sold);
    for (auto& p : allPlayers_) {
        if (p.id == playerId) p.clubId = buyerClub;
    }

    market_.unlistPlayer(playerId);
    squad_.remove(playerId);
    finance_.applyBalanceDelta(fee);
    buildTrainingSquad();
    return true;
}

Player* Game::findPlayer(uint16_t id) {
    for (auto& p : allPlayers_) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

// --- Depósito (entrega local, sem pagamento/IAP) ---------------------------------------

void Game::addFreeAgent() {
    Player p;
    p.id = static_cast<uint16_t>(nextFreeAgentId_++);
    p.clubId = league_[userClub_].id;
    p.name = "Agente Livre " + std::to_string(p.id);
    p.rating = 58 + static_cast<int>(hashName(p.name, p.id) % 12);
    p.age = 24;
    allPlayers_.push_back(p);
    league_[userClub_].players.push_back(p);
    TrainablePlayer tp;
    tp.id = p.id;
    tp.name = p.name;
    tp.rating = p.rating;
    tp.potential = std::min(99, p.rating + 8);
    tp.position = Position::Midfielder;
    squad_.add(std::move(tp));
}

bool Game::grantItem(const std::string& sku) {
    int players = 0;
    if (!vault_.grant(sku, coins_, cash_, vip_, players, freeAgents_)) return false;
    for (int i = 0; i < players; ++i) addFreeAgent();
    if (players > 0) {
        // Re-semeia o mercado para incluir os novos agentes livres, preservando
        // as listagens de venda já feitas.
        std::vector<int> listed;
        for (const auto& p : market_.players()) {
            if (market_.isListed(p.id)) listed.push_back(p.id);
        }
        seedMarket();
        for (int id : listed) market_.listPlayer(id);
    }
    finance_.setBudget(cash_, std::max(2000000L, finance_.wageBudget()));
    return true;
}

// --- Staff (técnicos reais) ----------------------------------------------------------------

std::string Game::coachName(int leagueIndex) const {
    if (leagueIndex == userClub_ && manager_.created) return manager_.name;
    if (leagueIndex < 0 || leagueIndex >= static_cast<int>(league_.size())) return "—";
    const StaffMember* coach = headCoach(staff_, league_[static_cast<std::size_t>(leagueIndex)].id);
    if (!coach) return "sem técnico";
    return coach->name + " (habilidade " + std::to_string(coach->skill) + ")";
}

int Game::coachSkill(int leagueIndex) const {
    if (leagueIndex < 0 || leagueIndex >= static_cast<int>(league_.size())) return 50;
    const StaffMember* coach = headCoach(staff_, league_[static_cast<std::size_t>(leagueIndex)].id);
    return coach ? coach->skill : 50;
}

// --- Copas continentais ---------------------------------------------------------------------

void Game::setupCups() {
    std::unordered_map<uint16_t, std::vector<int>> ratings;
    for (const auto& p : allPlayers_) {
        if (p.clubId == 0 || p.clubId == 5000) continue;
        ratings[p.clubId].push_back(p.rating);
    }

    std::vector<CupTeam> teams;
    int seed = 1;
    for (const auto& c : clubs_) {
        auto it = ratings.find(c.id);
        if (it == ratings.end() || it->second.size() < 14) continue;
        std::vector<int> top = it->second;
        std::sort(top.begin(), top.end(), std::greater<int>());
        const std::size_t used = std::min<std::size_t>(11, top.size());
        double sum = 0;
        for (std::size_t i = 0; i < used; ++i) sum += top[i];
        CupTeam team;
        team.clubId = c.id;
        team.name = c.name;
        team.strength = used > 0 ? sum / static_cast<double>(used) : 50.0;
        team.seed = seed++;
        teams.push_back(std::move(team));
    }

    cups_.clear();
    const uint32_t base = static_cast<uint32_t>(2025 + seasonNumber_);

    // As copas sao formadas pela posicao final da liga: 1-8 na Champions,
    // 9-14 na Europa, 15-20 na Libertadores; clubes de fora da liga (ou de
    // outras ligas) completam as vagas por forca.
    std::vector<uint16_t> leagueOrder;
    leagueOrder.reserve(league_.size());
    for (const auto& row : table_.standings()) {
        if (row.team < 0 || row.team >= static_cast<int>(league_.size())) continue;
        leagueOrder.push_back(league_[static_cast<std::size_t>(row.team)].id);
    }
    for (const auto& club : league_) {
        bool listed = false;
        for (uint16_t id : leagueOrder) listed = listed || id == club.id;
        if (!listed) leagueOrder.push_back(club.id);
    }
    const LeaguePositionProvider positions = leaguePositionProviderFromOrder(leagueOrder);

    const ContinentalCupSet set = generateContinentalCups(teams, base, positions);
    cups_.push_back(set.champions);
    cups_.push_back(set.europa);
    cups_.push_back(set.libertadores);

    // Garante que o clube do jogador dispute ao menos uma copa continental:
    // se nao se classificou em nenhuma, entra na Europa no lugar do mais fraco.
    const uint16_t userId = league_[static_cast<std::size_t>(userClub_)].id;
    bool present = false;
    for (const auto& cup : cups_) {
        for (const auto& team : cup.teams) present = present || team.clubId == userId;
    }
    ContinentalCup& europa = cups_[1];
    if (!present && !europa.teams.empty()) {
        CupTeam mine;
        mine.clubId = userId;
        mine.name = league_[static_cast<std::size_t>(userClub_)].name;
        for (const auto& p : league_[static_cast<std::size_t>(userClub_)].players) {
            mine.strength += p.rating;
        }
        if (!league_[static_cast<std::size_t>(userClub_)].players.empty()) {
            mine.strength /= static_cast<double>(
                std::min<std::size_t>(11, league_[static_cast<std::size_t>(userClub_)].players.size()));
        }
        // Substitui o clube mais fraco da Europa.
        std::size_t weakest = 0;
        for (std::size_t i = 1; i < europa.teams.size(); ++i) {
            if (europa.teams[i].strength < europa.teams[weakest].strength) weakest = i;
        }
        mine.seed = static_cast<int>(europa.teams.size()) + 1;
        europa.teams[weakest] = mine;
        // Refaz o sorteio da Europa para que os grupos reflitam a troca.
        redrawCupGroups(europa);
    }
}

bool Game::userInCup(int cupIndex) const {
    if (cupIndex < 0 || cupIndex >= static_cast<int>(cups_.size())) return false;
    const uint16_t id = league_[static_cast<std::size_t>(userClub_)].id;
    for (const auto& team : cups_[static_cast<std::size_t>(cupIndex)].teams) {
        if (team.clubId == id) return true;
    }
    return false;
}

std::vector<std::string> Game::cupStandings(int cupIndex) const {
    std::vector<std::string> lines;
    if (cupIndex < 0 || cupIndex >= static_cast<int>(cups_.size())) return lines;
    const ContinentalCup& cup = cups_[static_cast<std::size_t>(cupIndex)];
    int played = 0, total = 0;
    for (const auto& f : cup.fixtures) {
        ++total;
        if (f.played) ++played;
    }
    lines.push_back(cup.name + ": " + std::to_string(cup.teams.size()) + " clubes, " +
                    std::to_string(played) + "/" + std::to_string(total) + " jogos disputados");
    const uint16_t id = league_[static_cast<std::size_t>(userClub_)].id;
    const bool inCup = userInCup(cupIndex);
    if (inCup) lines.push_back("Seu clube está na competição.");

    // Tabelas dos grupos da fase de grupos.
    const std::vector<CupGroup> groups = cupGroupStandings(cup);
    if (!groups.empty()) {
        int userGroup = -1;
        for (const auto& group : groups) {
            for (const auto& row : group.rows) {
                if (row.clubId == id) userGroup = group.index;
            }
        }
        for (const auto& group : groups) {
            const bool mine = userGroup == group.index;
            lines.push_back("Grupo " + std::to_string(group.index + 1) +
                            (mine ? " (seu grupo)" : "") + ":");
            for (const auto& row : group.rows) {
                lines.push_back("  " + row.name + "  " + std::to_string(row.points) + "p  " +
                                std::to_string(row.played) + "j  " +
                                std::to_string(row.goalsFor) + ":" +
                                std::to_string(row.goalsAgainst) + "  (" +
                                std::to_string(row.won) + "V " +
                                std::to_string(row.drawn) + "E " +
                                std::to_string(row.lost) + "D)");
            }
        }
    }

    // Chaveamento do mata-mate.
    {
        static const char* stageNames[] = {"", "16 avos", "Oitavas", "Quartas", "Semifinal", "Final"};
        bool any = false;
        for (const auto& f : cup.fixtures) {
            if (f.stage <= kCupGroupStage) continue;
            if (!any) {
                lines.push_back("Mata-mate:");
                any = true;
            }
            if (f.home < 0 || f.away < 0) continue;
            if (static_cast<std::size_t>(f.home) >= cup.teams.size() ||
                static_cast<std::size_t>(f.away) >= cup.teams.size()) {
                continue;
            }
            const std::string home = cup.teams[static_cast<std::size_t>(f.home)].name;
            const std::string away = cup.teams[static_cast<std::size_t>(f.away)].name;
            const char* stageName = f.stage < 6 ? stageNames[f.stage] : "Mata-mate";
            if (f.played) {
                lines.push_back("  " + std::string(stageName) + ": " + home + " " +
                                std::to_string(f.homeGoals) + " x " +
                                std::to_string(f.awayGoals) + " " + away +
                                (f.homePens >= 0 ? " (pên. " + std::to_string(f.homePens) + " x " +
                                                       std::to_string(f.awayPens) + ")"
                                                 : ""));
            } else {
                lines.push_back("  " + std::string(stageName) + ": " + home + " x " + away +
                                " (a jogar)");
            }
        }
    }

    for (const auto& f : cup.fixtures) {
        if (f.home < 0 || f.away < 0) continue;
        if (static_cast<std::size_t>(f.home) >= cup.teams.size() ||
            static_cast<std::size_t>(f.away) >= cup.teams.size()) {
            continue;
        }
        if (cup.teams[static_cast<std::size_t>(f.home)].clubId != id &&
            cup.teams[static_cast<std::size_t>(f.away)].clubId != id) {
            continue;
        }
        std::string home = cup.teams[static_cast<std::size_t>(f.home)].name;
        std::string away = cup.teams[static_cast<std::size_t>(f.away)].name;
        if (f.played) {
            lines.push_back("  " + home + " " + std::to_string(f.homeGoals) + " x " +
                            std::to_string(f.awayGoals) + " " + away);
        } else {
            lines.push_back("  x " + home + " x " + away + " (a jogar)");
        }
    }
    std::vector<uint16_t> qualified = cupQualifiers(cup);
    if (!qualified.empty()) {
        lines.push_back("Classificados (" + std::to_string(qualified.size()) + "):");
        for (uint16_t q : qualified) {
            for (const auto& t : cup.teams) {
                if (t.clubId == q) {
                    lines.push_back("  - " + t.name);
                    break;
                }
            }
        }
    }

    // Campeão: final Continental (ou segunda perna com saldo agregado).
    for (const auto& f : cup.fixtures) {
        if (f.stage != static_cast<int>(CupStage::Final) || !f.played) continue;
        if (f.home < 0 || f.away < 0) continue;
        if (static_cast<std::size_t>(f.home) >= cup.teams.size() ||
            static_cast<std::size_t>(f.away) >= cup.teams.size()) {
            continue;
        }
        int winner = f.homeGoals >= f.awayGoals ? f.home : f.away;
        if (f.homeGoals == f.awayGoals && f.homePens >= 0 && f.awayPens >= 0 &&
            f.homePens != f.awayPens) {
            winner = f.homePens > f.awayPens ? f.home : f.away;
        }
        lines.push_back("Campeão: " + cup.teams[static_cast<std::size_t>(winner)].name);
        break;
    }
    if (!inCup) lines.push_back("Seu clube não se classificou para esta competição.");
    return lines;
}

void Game::simulateCupFixture(ContinentalCup& cup, CupFixture& fixture) {
    if (fixture.home < 0 || fixture.away < 0) return;
    if (static_cast<std::size_t>(fixture.home) >= cup.teams.size() ||
        static_cast<std::size_t>(fixture.away) >= cup.teams.size()) {
        return;
    }
    const CupTeam& homeTeam = cup.teams[static_cast<std::size_t>(fixture.home)];
    const CupTeam& awayTeam = cup.teams[static_cast<std::size_t>(fixture.away)];

    MatchSide home = sideForClub(homeTeam.clubId, homeTeam.strength, true);
    MatchSide away = sideForClub(awayTeam.clubId, awayTeam.strength, false);
    MatchConfig cfg;
    cfg.seed = static_cast<int>(rng_.next());
    MatchResult result = simulateMatch(home, away, cfg);

    fixture.homeGoals = result.homeGoals;
    fixture.awayGoals = result.awayGoals;
    fixture.played = true;

    // Mata-mate não pode terminar empatado: disputa de pênaltis.
    if (fixture.stage > kCupGroupStage && fixture.homeGoals == fixture.awayGoals) {
        shootoutPenalties(fixture, homeTeam.strength, awayTeam.strength);
    }

    const uint16_t userId = league_[static_cast<std::size_t>(userClub_)].id;
    if (homeTeam.clubId == userId || awayTeam.clubId == userId) {
        lastCupReport_ = cup.name + ": " + homeTeam.name + " " +
                         std::to_string(result.homeGoals) + " x " +
                         std::to_string(result.awayGoals) + " " + awayTeam.name;
        if (fixture.homePens >= 0) {
            lastCupReport_ += " (pênaltis " + std::to_string(fixture.homePens) + " x " +
                              std::to_string(fixture.awayPens) + ")";
        }
    }
}

// Disputa de pênaltis: 5 cobranças cada, depois alternadas (morte súbita).
void Game::shootoutPenalties(CupFixture& fixture, double homeStrength, double awayStrength) {
    int home = 0;
    int away = 0;
    auto kickChance = [](double strength) {
        return 0.72 + std::clamp((strength - 70.0) / 100.0, -0.15, 0.15);
    };
    const double homeChance = kickChance(homeStrength);
    const double awayChance = kickChance(awayStrength);
    for (int round = 0; round < 5; ++round) {
        if (rng_.range(0, 99) < static_cast<int>(homeChance * 100)) ++home;
        if (rng_.range(0, 99) < static_cast<int>(awayChance * 100)) ++away;
    }
    while (home == away) {
        const bool homeScores = rng_.range(0, 99) < static_cast<int>(homeChance * 100);
        const bool awayScores = rng_.range(0, 99) < static_cast<int>(awayChance * 100);
        if (homeScores) ++home;
        if (awayScores) ++away;
    }
    fixture.homePens = home;
    fixture.awayPens = away;
}

bool Game::playCupRound(int cupIndex) {
    if (cupIndex < 0 || cupIndex >= static_cast<int>(cups_.size())) return false;
    ContinentalCup& cup = cups_[static_cast<std::size_t>(cupIndex)];

    // Fluxo por turno: joga o turno pendente (rodada de grupos ou perna do
    // mata-mate). Quando não há turno pendente, cria a próxima fase.
    std::vector<CupFixture> turn = nextCupTurn(cup);
    if (turn.empty()) {
        const std::vector<CupFixture> next = ::fcm::nextRound(cup);
        if (next.empty()) return false;
        for (const auto& fixture : next) cup.fixtures.push_back(fixture);
        turn = nextCupTurn(cup);
        if (turn.empty()) return false;
    }

    for (const auto& fixture : turn) {
        for (auto& pending : cup.fixtures) {
            if (!pending.played && pending.stage == fixture.stage &&
                pending.matchday == fixture.matchday && pending.leg == fixture.leg &&
                pending.home == fixture.home && pending.away == fixture.away) {
                simulateCupFixture(cup, pending);
                break;
            }
        }
    }
    return true;
}


// --- Consultas ---------------------------------------------------------------------------

std::string Game::nextOpponent() const {
    int first = nextRound_ * matchesPerRound_;
    int last = first + matchesPerRound_;
    for (int i = first; i < last && i < static_cast<int>(fixtures_.size()); ++i) {
        const auto& f = fixtures_[static_cast<std::size_t>(i)];
        if (f.home == userClub_) return league_[f.away].name + " (fora)";
        if (f.away == userClub_) return league_[f.home].name + " (casa)";
    }
    return {};
}

bool Game::seasonFinished() const { return nextRound_ >= totalRounds_; }

void Game::refreshEprProfiles() {
    std::vector<ClubEprProfile> profiles;
    profiles.reserve(league_.size());
    for (const Club& club : league_) {
        ClubEprProfile profile;
        profile.clubId = club.id;
        profile.clubName = club.name;
        int division = competition_.divisionOf(club.id);
        // Clubes sem divisao registrada (fora da piramide configurada) entram
        // como divisao principal da liga do usuario.
        if (division < 0) division = 0;
        profile.division = division;
        const Academy* academy = youth_.academyFor(club.id);
        // A qualidade da academia do jogo e 0..100; as EPR usam nivel 0..20.
        profile.youthLevel = academy != nullptr ? std::clamp(academy->quality / 5, 0, 20) : 0;
        profiles.push_back(profile);
    }
    eprRules_.setClubs(std::move(profiles));
    eprRules_.setTopDivision(0);
}

EprEvaluation Game::evaluateEprApproach(uint16_t targetClubId, uint16_t playerClubId,
                                         int playerPotential, int playerAge) const {
    return eprRules_.evaluate(targetClubId, playerClubId, playerPotential, playerAge);
}

int Game::leagueTitles() const {
    int count = 0;
    for (const auto& trophy : seasonHistory_.trophies()) {
        if (!trophy.won) continue;
        if (trophy.competition.find("Liga") != std::string::npos) ++count;
    }
    return count;
}

int Game::cupWins() const {
    int count = 0;
    for (const auto& trophy : seasonHistory_.trophies()) {
        if (!trophy.won) continue;
        if (trophy.competition.find("Liga") == std::string::npos) ++count;
    }
    return count;
}

std::vector<std::string> Game::historySummary() const {
    std::vector<std::string> lines;
    lines.push_back("Historico do clube (" +
                    std::to_string(seasonHistory_.seasonRecords().size()) + " temporada(s))");
    const std::string historyText = seasonHistory_.seasonHistorySummary(5);
    std::size_t start = 0;
    while (start <= historyText.size()) {
        const std::size_t end = historyText.find('\n', start);
        const std::string line = historyText.substr(start, end == std::string::npos
                                                          ? std::string::npos
                                                          : end - start);
        if (!line.empty()) lines.push_back(line);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    const auto championships = seasonHistory_.championships();
    if (!championships.empty()) {
        lines.push_back("Troféus:");
        for (const auto& entry : championships) {
            lines.push_back("  " + entry.competition + ": " + std::to_string(entry.titles) +
                            " título(s), " + std::to_string(entry.runnerUpFinishes) + " vice");
        }
    }
    const auto scorers = seasonHistory_.topScorers(5);
    if (!scorers.empty()) {
        lines.push_back("Artilheiros da história:");
        for (const auto& scorer : scorers) {
            lines.push_back("  " + scorer.playerName + ": " + std::to_string(scorer.goals) +
                            " gol(s) em " + std::to_string(scorer.appearances) + " jogo(s)");
        }
    }
    return lines;
}

// --- Persistência ----------------------------------------------------------------------------

void Game::save(const std::filesystem::path& file) const {
    std::ofstream out(file);
    if (!out) return;
    out << "FCMPORT2\n"
        << rng_.state << " " << userClub_ << " " << nextRound_ << " " << formation_.mentality
        << " " << formation_.pressing << " " << formation_.tempo << " " << coins_ << " " << cash_
        << " " << (vip_ ? 1 : 0) << " " << freeAgents_ << " " << static_cast<int>(trainingFocus_)
        << " " << seasonNumber_ << "\n";
    for (const auto& f : fixtures_) {
        out << "F " << f.home << " " << f.away << " " << f.homeGoals << " " << f.awayGoals << " "
            << (f.played ? 1 : 0) << "\n";
    }
    for (std::size_t c = 0; c < cups_.size(); ++c) {
        for (const auto& f : cups_[c].fixtures) {
            out << "C " << c << " " << f.stage << " " << f.matchday << " " << f.home << " "
                << f.away << " " << f.homeGoals << " " << f.awayGoals << " "
                << (f.played ? 1 : 0) << " " << f.homePens << " " << f.awayPens << "\n";
        }
    }
    for (const auto& p : squad_.all()) {
        out << "S " << p.id << " " << p.rating << " " << p.fitness << " " << p.morale << " "
            << (p.injured ? 1 : 0) << " " << p.injuryWeeksLeft << "\n";
    }
    out << "AW " << escapeBlock(awards_.serialize()) << "\n";
    out << "DI " << escapeBlock(discipline_.serialize()) << "\n";
    out << "BO " << escapeBlock(board_.serialize()) << "\n";
    out << "YU " << escapeBlock(youth_.serialize()) << "\n";
    out << "SC " << escapeBlock(scouting_.serialize()) << "\n";
    out << "PR " << escapeBlock(playerRoles_.serialize()) << "\n";
    out << "CH " << escapeBlock(chemistry_.serialize()) << "\n";
    out << "TW " << escapeBlock(transferCalendar_.serialize()) << "\n";
    out << "SP " << escapeBlock(sponsorship_.serialize()) << "\n";
    out << "ME " << escapeBlock(media_.serialize()) << "\n";
    out << "LN " << escapeBlock(loans_.serialize()) << "\n";
    out << "PA " << escapeBlock(playerAttributes_.serialize()) << "\n";
    out << "LO " << escapeBlock(localizer_.serialize()) << "\n";
    out << "IJ " << escapeBlock(injuries_.serialize()) << "\n";
    out << "CT " << escapeBlock(contracts_.serialize()) << "\n";
    out << "LU " << escapeBlock(lineup_.serialize()) << "\n";
    out << "TA " << escapeBlock(tacticsModule_.serialize()) << "\n";
    out << "CS " << escapeBlock(clubStaff_.serialize()) << "\n";
    out << "FA " << escapeBlock(facilities_.serialize()) << "\n";
    out << "FR " << escapeBlock(friendlies_.serialize()) << "\n";
    out << "IB " << escapeBlock(inbox_.serialize()) << "\n";
    out << "MP " << escapeBlock(matchPrep_.serialize()) << "\n";
    out << "NT " << escapeBlock(nationalTeams_.serialize()) << "\n";
    out << "AG " << escapeBlock(agents_.serialize()) << "\n";
    out << "FS " << escapeBlock(fanSupport_.serialize()) << "\n";
    out << "AGD " << escapeBlock(agenda_.serialize()) << "\n";
    out << "RT " << escapeBlock(retraining_.serialize()) << "\n";
    out << "NC " << escapeBlock(nationalCup_.serialize()) << "\n";
    out << "CC " << escapeBlock(continentalCups_.serialize()) << "\n";
    out << "SH " << escapeBlock(seasonHistory_.serialize()) << "\n";
    out << "EP " << escapeBlock(eprRules_.serialize()) << "\n";
}

void Game::loadSave(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in) return;
    std::string magic;
    in >> magic;
    if (magic != "FCMPORT1" && magic != "FCMPORT2") return;
    int pressing = 3, tempo = 3, focus = static_cast<int>(TrainingFocus::Fitness);
    long coins = 0, cash = 0;
    int vip = 0, freeAgents = 0;
    uint64_t rngState = rng_.state;
    int user = userClub_, round = nextRound_;
    if (magic == "FCMPORT2") {
        // Estado em uma única linha: leitura tolerante a campos ausentes.
        std::string stateLine;
        std::getline(in, stateLine);
        std::getline(in, stateLine);
        std::istringstream state(stateLine);
        int mentality = formation_.mentality;
        int season = seasonNumber_;
        state >> rngState >> user >> round >> mentality >> pressing >> tempo >> coins >> cash >>
            vip >> freeAgents >> focus >> season;
        formation_.mentality = std::clamp(mentality, 1, 5);
        seasonNumber_ = std::max(1, season);
    } else {
        in >> rngState >> user >> round >> formation_.mentality;
    }
    rng_.state = rngState;
    userClub_ = user;
    nextRound_ = round;
    formation_.pressing = std::clamp(pressing, 1, 5);
    formation_.tempo = std::clamp(tempo, 1, 5);
    coins_ = coins;
    cash_ = cash;
    vip_ = vip != 0;
    freeAgents_ = freeAgents;
    trainingFocus_ = static_cast<TrainingFocus>(
        std::clamp(focus, 0, static_cast<int>(TrainingFocus::Recovery)));

    std::vector<TeamInfo> teams;
    for (std::size_t i = 0; i < league_.size(); ++i) {
        teams.push_back({static_cast<int>(i), league_[i].name});
    }
    table_ = LeagueTable(teams);

    if (magic == "FCMPORT1") {
        std::size_t index = 0;
        for (auto& f : fixtures_) {
            int roundNumber = 0, home = 0, away = 0, hg = -1, ag = -1;
            if (!(in >> roundNumber >> home >> away >> hg >> ag)) break;
            if (index >= fixtures_.size()) break;
            f = Fixture{roundNumber, home, away, false, hg, ag, -1};
            if (hg >= 0) {
                f.played = true;
                applyResult(f);
            }
            ++index;
        }
        finance_.setBudget(cash_, 5000000);
        return;
    }

    std::string tag;
    std::size_t index = 0;
    while (in >> tag) {
        if (tag == "F") {
            int home = 0, away = 0, hg = -1, ag = -1, played = 0;
            if (!(in >> home >> away >> hg >> ag >> played)) break;
            if (index >= fixtures_.size()) break;
            fixtures_[index] = Fixture{0, home, away, played != 0, hg, ag, -1};
            if (fixtures_[index].played) applyResult(fixtures_[index]);
            ++index;
        } else if (tag == "C") {
            int cup = 0, stage = 0, matchday = 0, home = 0, away = 0, hg = -1, ag = -1, played = 0;
            int hp = -1, ap = -1;
            if (!(in >> cup >> stage >> matchday >> home >> away >> hg >> ag >> played)) break;
            in >> hp >> ap;  // pênaltis (opcional em saves antigos)
            if (cup < 0 || cup >= static_cast<int>(cups_.size())) continue;
            for (auto& f : cups_[static_cast<std::size_t>(cup)].fixtures) {
                if (f.stage == stage && f.matchday == matchday && f.home == home &&
                    f.away == away) {
                    f.homeGoals = hg;
                    f.awayGoals = ag;
                    f.played = played != 0;
                    f.homePens = hp;
                    f.awayPens = ap;
                    break;
                }
            }
        } else if (tag == "S") {
            int id = 0, rating = 0, fitness = 0, morale = 0, injured = 0, weeks = 0;
            if (!(in >> id >> rating >> fitness >> morale >> injured >> weeks)) break;
            if (auto* player = squad_.find(id)) {
                player->rating = rating;
                player->fitness = fitness;
                player->morale = morale;
                player->injured = injured != 0;
                player->injuryWeeksLeft = weeks;
            }
        } else if (tag == "AW" || tag == "DI" || tag == "BO" || tag == "YU" || tag == "SC" ||
                   tag == "PR" || tag == "CH" || tag == "TW" || tag == "SP" || tag == "ME" ||
                   tag == "LN" || tag == "PA" || tag == "LO" || tag == "IJ" || tag == "CT" ||
                   tag == "LU" || tag == "TA" || tag == "CS" || tag == "FA" ||
                   tag == "FR" || tag == "IB" || tag == "MP" || tag == "NT" ||
                   tag == "AG" || tag == "FS" || tag == "AGD" || tag == "RT" ||
                   tag == "NC" || tag == "CC" || tag == "SH" || tag == "EP") {
            std::string payload;
            std::getline(in, payload);
            // O separador entre a tag e o payload deixa um espaco inicial:
            // remove para que os deserializadores reconhecam o cabecalho.
            if (!payload.empty() && payload.front() == ' ') payload.erase(0, 1);
            const std::string block = unescapeBlock(payload);
            if (tag == "AW") awards_ = AwardsSystem::deserialize(block);
            else if (tag == "DI") discipline_ = DisciplineSystem::deserialize(block);
            else if (tag == "BO") board_ = BoardSystem::deserialize(block);
            else if (tag == "YU") youth_ = YouthSystem::deserialize(block);
            else if (tag == "SC") scouting_ = ScoutingSystem::deserialize(block);
            else if (tag == "CH") chemistry_ = TeamChemistry::deserialize(block);
            else if (tag == "TW") transferCalendar_ = TransferCalendar::deserialize(block);
            else if (tag == "SP") sponsorship_ = SponsorshipSystem::deserialize(block);
            else if (tag == "ME") media_ = MediaSystem::deserialize(block);
            else if (tag == "LN") loans_ = LoanSystem::deserialize(block);
            else if (tag == "PA") playerAttributes_ = PlayerAttributes::deserialize(block);
            else if (tag == "LO") localizer_ = Localizer::deserialize(block);
            else if (tag == "IJ") injuries_ = InjurySystem::deserialize(block);
            else if (tag == "CT") contracts_ = ContractSystem::deserialize(block);
            else if (tag == "LU") lineup_ = LineupSystem::deserialize(block);
            else if (tag == "TA") tacticsModule_ = TacticsModule::deserialize(block);
            else if (tag == "CS") clubStaff_ = ClubStaffManager::deserialize(block);
            else if (tag == "FA") facilities_ = FacilitiesSystem::deserialize(block);
            else if (tag == "FR") friendlies_ = FriendliesSystem::deserialize(block);
            else if (tag == "IB") inbox_ = InboxSystem::deserialize(block);
            else if (tag == "MP") matchPrep_ = MatchPrepModule::deserialize(block);
            else if (tag == "NT") nationalTeams_ = NationalTeamSystem::deserialize(block);
            else if (tag == "AG") agents_ = AgentSystem::deserialize(block);
            else if (tag == "FS") fanSupport_ = FanSupportSystem::deserialize(block);
            else if (tag == "AGD") agenda_ = AgendaSystem::deserialize(block);
            else if (tag == "RT") retraining_ = RetrainingSystem::deserialize(block);
            else if (tag == "NC") nationalCup_ = NationalCup::deserialize(block);
            else if (tag == "CC") continentalCups_ = ContinentalCupManager::deserialize(block);
            else if (tag == "SH") seasonHistory_ = SeasonHistory::deserialize(block);
            else if (tag == "EP") eprRules_ = EprRules::deserialize(block);
            else playerRoles_ = PlayerRoles::deserialize(block);
        } else {
            break;
        }
    }
    syncSquadToLeague();
    finance_.setBudget(cash_, 5000000);
}

std::string Game::leagueName() const {
    if (league_.empty() || userClub_ < 0 || userClub_ >= static_cast<int>(league_.size())) {
        return "Liga Nacional";
    }
    const auto& club = league_[static_cast<std::size_t>(userClub_)];
    return fcm::leagueName(club.nationId, club.division);
}

std::string Game::countryName() const {
    if (league_.empty() || userClub_ < 0 || userClub_ >= static_cast<int>(league_.size())) {
        return "Internacional";
    }
    return fcm::countryName(league_[static_cast<std::size_t>(userClub_)].nationId);
}

void Game::setManagerProfile(const ManagerProfile& profile) {
    manager_ = profile;
    manager_.created = true;
}

bool Game::startLiveMatch() {
    if (seasonFinished()) return false;
    const int first = nextRound_ * matchesPerRound_;
    const int last = first + matchesPerRound_;
    for (int i = first; i < last && i < static_cast<int>(fixtures_.size()); ++i) {
        const auto& f = fixtures_[static_cast<std::size_t>(i)];
        if (f.played) continue;
        if (f.home != userClub_ && f.away != userClub_) continue;
        liveFullReport_ = simulate(f, true);
        liveMatch_ = {};
        liveMatch_.active = true;
        liveMatch_.round = nextRound_;
        liveMatch_.home = f.home;
        liveMatch_.away = f.away;
        liveMatch_.half = 1;
        liveMatch_.homePossession = liveFullReport_.homeStats.possession > 0
                                        ? liveFullReport_.homeStats.possession
                                        : 50;
        liveMatch_.lastAction = "Início de partida!";
        return true;
    }
    return false;
}

bool Game::stepLiveMatch(int minutes) {
    if (!liveMatch_.active) return false;
    if (liveMatch_.half == 2 || liveMatch_.half == 4) return false;
    const int target = std::min(liveMatch_.half == 1 ? 45 : 90,
                                liveMatch_.minute + std::max(1, minutes));
    for (const auto& ev : liveFullReport_.events) {
        if (ev.minute <= liveMatch_.minute || ev.minute > target) continue;
        liveMatch_.events.push_back(ev);
        const bool isHome = ev.side == liveMatch_.home;
        liveMatch_.possessionSide = isHome ? 0 : 1;
        if (ev.text.find("Gol") != std::string::npos || ev.text.find("GOL") != std::string::npos) {
            if (isHome) ++liveMatch_.homeGoals;
            else ++liveMatch_.awayGoals;
            liveMatch_.ballZone = isHome ? 2 : 0;
            liveMatch_.ballChannel = 1;
        } else if (ev.text.find("Escanteio") != std::string::npos) {
            if (isHome) ++liveMatch_.homeCorners;
            else ++liveMatch_.awayCorners;
            liveMatch_.ballZone = isHome ? 2 : 0;
            liveMatch_.ballChannel = (ev.minute % 2 == 0) ? 0 : 2;
        } else if (ev.text.find("Falta") != std::string::npos) {
            if (isHome) ++liveMatch_.homeFouls;
            else ++liveMatch_.awayFouls;
        } else if (ev.text.find("amarelo") != std::string::npos) {
            if (isHome) ++liveMatch_.homeYellows;
            else ++liveMatch_.awayYellows;
        } else if (ev.text.find("vermelho") != std::string::npos) {
            if (isHome) ++liveMatch_.homeReds;
            else ++liveMatch_.awayReds;
        } else {
            liveMatch_.ballZone = (ev.minute + ev.side) % 3;
            liveMatch_.ballChannel = ev.minute % 3;
        }
        liveMatch_.lastAction = ev.text;
    }
    liveMatch_.minute = target;
    // Atualiza chutes proporcionais ao tempo decorrido a partir das estatísticas reais.
    const double ratio = static_cast<double>(liveMatch_.minute) / 90.0;
    liveMatch_.homeShots = std::max(liveMatch_.homeGoals,
                                    static_cast<int>(liveFullReport_.homeStats.shots * ratio));
    liveMatch_.awayShots = std::max(liveMatch_.awayGoals,
                                    static_cast<int>(liveFullReport_.awayStats.shots * ratio));
    liveMatch_.homeOnTarget = std::max(liveMatch_.homeGoals,
                                       static_cast<int>(liveFullReport_.homeStats.shotsOnTarget * ratio));
    liveMatch_.awayOnTarget = std::max(liveMatch_.awayGoals,
                                       static_cast<int>(liveFullReport_.awayStats.shotsOnTarget * ratio));
    if (liveMatch_.minute == 45 && liveMatch_.half == 1) {
        liveMatch_.half = 2;
        liveMatch_.lastAction = "Intervalo!";
    } else if (liveMatch_.minute >= 90 && liveMatch_.half == 3) {
        liveMatch_.half = 4;
        liveMatch_.lastAction = "Fim de jogo!";
    }
    return true;
}

bool Game::resumeSecondHalf() {
    if (!liveMatch_.active || liveMatch_.half != 2) return false;
    liveMatch_.half = 3;
    liveMatch_.lastAction = "Começa o 2º tempo!";
    return true;
}

bool Game::makeLiveSubstitution(uint16_t outPlayerId, uint16_t inPlayerId) {
    if (!liveMatch_.active || liveMatch_.subsUsed >= 5) return false;
    std::string outName, inName;
    for (const auto& p : squad()) {
        if (p.id == outPlayerId) outName = p.name;
        if (p.id == inPlayerId) inName = p.name;
    }
    if (outName.empty() || inName.empty()) return false;
    ++liveMatch_.subsUsed;
    liveMatch_.events.push_back({liveMatch_.minute, userClub_,
                                 "Substituição: entra " + inName + ", sai " + outName});
    liveMatch_.lastAction = "Substituição: " + inName + " por " + outName;
    return true;
}

MatchReport Game::finishLiveMatch() {
    if (!liveMatch_.active) return {};
    const int first = nextRound_ * matchesPerRound_;
    const int last = first + matchesPerRound_;
    for (int i = first; i < last && i < static_cast<int>(fixtures_.size()); ++i) {
        auto& f = fixtures_[static_cast<std::size_t>(i)];
        if (f.played) continue;
        if (f.home == liveMatch_.home && f.away == liveMatch_.away) {
            f.homeGoals = liveMatch_.homeGoals;
            f.awayGoals = liveMatch_.awayGoals;
            f.played = true;
            applyResult(f);
            liveFullReport_.homeGoals = liveMatch_.homeGoals;
            liveFullReport_.awayGoals = liveMatch_.awayGoals;
            liveFullReport_.events = liveMatch_.events;
            lastResult_ = liveFullReport_;
            break;
        }
    }
    liveMatch_.active = false;
    playNext();
    lastResult_ = liveFullReport_;
    return lastResult_;
}

NegotiationSession Game::startNegotiation(int playerId) {
    negotiation_ = {};
    for (const auto& mp : market_.players()) {
        if (mp.id != playerId) continue;
        negotiation_.active = true;
        negotiation_.playerId = mp.id;
        negotiation_.playerName = mp.name;
        negotiation_.clubName = mp.clubName;
        negotiation_.playerRating = mp.rating;
        negotiation_.playerAge = mp.age;
        negotiation_.valuation = valuation(mp.id);
        negotiation_.askingFee = negotiation_.valuation;
        negotiation_.askingWage = std::max(100000L, mp.wage * 115 / 100);
        negotiation_.offeredFee = negotiation_.askingFee;
        negotiation_.offeredWage = mp.wage > 0 ? mp.wage : 150000L;
        negotiation_.contractYears = 3;
        negotiation_.squadRole = 1;
        negotiation_.releaseClause = negotiation_.askingFee * 2;
        negotiation_.mood = 75;
        negotiation_.round = 1;
        negotiation_.status = "ongoing";
        negotiation_.agentMessage = "Estamos abertos a ouvir sua proposta por " + mp.name + ".";
        return negotiation_;
    }
    return negotiation_;
}

NegotiationSession Game::submitNegotiationOffer(long fee, long wage, int years, int squadRole,
                                                long releaseClause) {
    if (!negotiation_.active) return negotiation_;
    negotiation_.offeredFee = fee;
    negotiation_.offeredWage = wage;
    negotiation_.contractYears = std::clamp(years, 1, 5);
    negotiation_.squadRole = std::clamp(squadRole, 0, 3);
    negotiation_.releaseClause = std::max(0L, releaseClause);

    if (fee > cash_) {
        negotiation_.status = "counter";
        negotiation_.agentMessage = "Saldo insuficiente para cobrir a taxa proposta.";
        return negotiation_;
    }
    const double feeRatio = negotiation_.askingFee > 0
                                ? static_cast<double>(fee) / negotiation_.askingFee
                                : 1.0;
    const double wageRatio = negotiation_.askingWage > 0
                                 ? static_cast<double>(wage) / negotiation_.askingWage
                                 : 1.0;
    const double roleBonus = (negotiation_.squadRole == 0) ? 0.08 : (negotiation_.squadRole == 3 ? -0.10 : 0.0);
    const double score = 0.55 * feeRatio + 0.45 * wageRatio + roleBonus;

    if (score >= 0.96) {
        if (buyPlayer(negotiation_.playerId, fee)) {
            negotiation_.status = "accepted";
            negotiation_.mood = 100;
            negotiation_.agentMessage = "Acordo fechado! " + negotiation_.playerName + " é do clube.";
            negotiation_.active = false;
        } else {
            negotiation_.status = "rejected";
            negotiation_.agentMessage = "Não foi possível concluir a transferência.";
            negotiation_.active = false;
        }
        return negotiation_;
    }

    negotiation_.mood = std::clamp(negotiation_.mood - (score < 0.75 ? 30 : 15), 0, 100);
    ++negotiation_.round;
    if (negotiation_.mood <= 10 || negotiation_.round > 5) {
        negotiation_.status = "rejected";
        negotiation_.agentMessage = "O agente encerrou as conversas por falta de avanço.";
        negotiation_.active = false;
        return negotiation_;
    }

    negotiation_.askingFee = std::max(fee, (negotiation_.askingFee * 95) / 100);
    negotiation_.askingWage = std::max(wage, (negotiation_.askingWage * 95) / 100);
    negotiation_.status = "counter";
    negotiation_.agentMessage = "Contraproposta: pedimos £" + std::to_string(negotiation_.askingFee) +
                                " e salário de £" + std::to_string(negotiation_.askingWage) + "/ano.";
    return negotiation_;
}

std::filesystem::path defaultDataDirectory() {
    namespace fs = std::filesystem;
    for (const char* candidate : {"extracted/datasets/assets", "extracted/assets/assets",
                                  "extracted/rebuilt-datapack/assets"}) {
        fs::path p = fs::path(candidate);
        std::error_code ec;
        if (fs::exists(p, ec)) return p;
    }
    return {"."};
}

std::filesystem::path defaultSavePath() { return {"fcm26-save.txt"}; }

} // namespace fcm
