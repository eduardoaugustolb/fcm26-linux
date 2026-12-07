#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <string>
#include <vector>

#include "agents.hpp"
#include "awards.hpp"
#include "calendar.hpp"
#include "chemistry.hpp"
#include "clubstaff.hpp"
#include "competition.hpp"
#include "contracts.hpp"
#include "continentalcups.hpp"
#include "cups.hpp"
#include "data.hpp"
#include "discipline.hpp"
#include "epr.hpp"
#include "facilities.hpp"
#include "fansupport.hpp"
#include "friendlies.hpp"
#include "injuries.hpp"
#include "inbox.hpp"
#include "lineup.hpp"
#include "loans.hpp"
#include "matchprep.hpp"
#include "nationalteam.hpp"
#include "nationalcup.hpp"
#include "retraining.hpp"
#include "market.hpp"
#include "match.hpp"
#include "media.hpp"
#include "playerattrs.hpp"
#include "playerroles.hpp"
#include "scouting.hpp"
#include "seasonhistory.hpp"
#include "localization.hpp"
#include "sponsorship.hpp"
#include "season.hpp"
#include "staff.hpp"
#include "tactics.hpp"
#include "targets.hpp"
#include "training.hpp"
#include "transferwindow.hpp"
#include "vault.hpp"
#include "youth.hpp"

namespace fcm {

struct Player {
    uint16_t id{};
    uint16_t clubId{};
    std::string name;
    int rating{};
    int form{70};
    int goals{};
    int age{23};
    // Data de nascimento decodificada do PlayerBinary.csd (0 = desconhecida,
    // ex.: jogadores da base/agentes livres). Idade recalculada pela regra do
    // original (Player::GetAge): ano atual - ano de nascimento, -1 se o
    // aniversario ainda nao ocorreu no ano.
    int birthYear{};
    int birthMonth{};
    int birthDay{};
    int contractYear{};
    int potential{};
    int shirtNumber{};
    Position position{Position::Midfielder};
    PlayerPosition finePosition{PlayerPosition::CentralMid};
};

struct Club {
    uint16_t id{};
    std::string name;
    std::string stadium;
    std::array<std::string, 3> kitColors{};
    uint16_t nationId{};
    uint16_t division{};
    std::vector<Player> players;
};

struct MatchEventLine {
    int minute{};
    int side{};
    std::string text;
};

struct MatchReport {
    int home{-1};
    int away{-1};
    int homeGoals{0};
    int awayGoals{0};
    MatchStats homeStats{};
    MatchStats awayStats{};
    std::vector<MatchEventLine> events;
};

struct ManagerProfile {
    std::string name{"Treinador"};
    std::string nationality{"Brasil"};
    int age{35};
    std::string style{"Tático"};
    int gender{0};
    int face{0};
    int hair{0};
    int hairColor{0};
    int skinColor{0};
    int accessory{0};
    int clothes{0};
    bool created{false};
};

struct LiveMatchState {
    bool active{false};
    int round{};
    int home{-1};
    int away{-1};
    int minute{0};
    int half{1};
    int homeGoals{0};
    int awayGoals{0};
    int homeShots{0};
    int awayShots{0};
    int homeOnTarget{0};
    int awayOnTarget{0};
    int homePossession{50};
    int homeCorners{0};
    int awayCorners{0};
    int homeFouls{0};
    int awayFouls{0};
    int homeYellows{0};
    int awayYellows{0};
    int homeReds{0};
    int awayReds{0};
    int ballZone{1};
    int ballChannel{1};
    int possessionSide{0};
    std::string lastAction;
    std::vector<MatchEventLine> events;
    int subsUsed{0};
};

struct NegotiationSession {
    bool active{false};
    int playerId{};
    std::string playerName;
    std::string clubName;
    int playerRating{};
    int playerAge{};
    long valuation{};
    long offeredFee{};
    long offeredWage{};
    int contractYears{3};
    int squadRole{1};
    long releaseClause{0};
    long askingFee{};
    long askingWage{};
    int mood{70};
    int round{1};
    std::string status{"idle"};
    std::string agentMessage;
};

class Game {
public:
    void load(const std::filesystem::path& dataDirectory);
    void load(const std::filesystem::path& dataDirectory, DataSetChoice choice);
    void newCareer(int clubIndex = 0, uint32_t seed = 2026);

    MatchReport playNext();
    bool startLiveMatch();
    bool stepLiveMatch(int minutes = 1);
    bool resumeSecondHalf();
    bool makeLiveSubstitution(uint16_t outPlayerId, uint16_t inPlayerId);
    MatchReport finishLiveMatch();
    const LiveMatchState& liveMatch() const { return liveMatch_; }
    void simulateRestOfSeason();
    bool advanceToNextSeason();
    int seasonNumber() const { return seasonNumber_; }

    void save(const std::filesystem::path& file) const;
    void loadSave(const std::filesystem::path& file);

    // --- Temporada ---------------------------------------------------------
    const std::vector<Club>& clubs() const { return clubs_; }
    // Clubes do dataset que possuem elenco real (selecionáveis na carreira).
    const std::vector<uint16_t>& selectableClubs() const { return selectable_; }
    const std::vector<Club>& league() const { return league_; }
    const LeagueTable& table() const { return table_; }
    std::vector<TableRow> standings() const { return table_.standings(); }
    // Calendario da temporada (rodada, data, turno A/B).
    const std::vector<SeasonRound>& calendar() const { return calendar_; }
    std::string nextRoundLabel() const;
    std::string nextRoundDate() const;
    const MatchReport& lastResult() const { return lastResult_; }
    bool seasonFinished() const;
    int userClub() const { return userClub_; }
    std::string leagueName() const;
    std::string countryName() const;
    int nextRound() const { return nextRound_; }
    int totalRounds() const { return totalRounds_; }
    std::string nextOpponent() const;

    // --- Elenco ------------------------------------------------------------
    const std::vector<Player>& squad() const { return league_[userClub_].players; }
    const Squad& trainingSquad() const { return squad_; }
    const Formation& formation() const { return formation_; }
    void setMentality(int value);
    void setTactics(int mentality, int pressing, int tempo);
    void setTrainingFocus(TrainingFocus focus) { trainingFocus_ = focus; }
    TrainingFocus trainingFocus() const { return trainingFocus_; }
    void trainWeek();
    void restSquad();
    double teamStrength() const;
    void setTrainingIntensity(TrainingIntensity intensity);
    TrainingIntensity trainingIntensity() const { return training_.plan().intensity; }
    // XI ideal do usuario, Escalado pela formacao e pelo estado de treino.
    std::vector<TrainablePlayer> startingXI() const;

    // --- Mercado -----------------------------------------------------------
    const TransferMarket& market() const { return market_; }
    const Finance& finance() const { return finance_; }
    std::vector<MarketPlayer> availablePlayers() const;
    std::vector<MarketPlayer> listedPlayers() const;
    long valuation(int playerId) const;
    bool listPlayerForSale(int playerId);
    bool unlistPlayer(int playerId);
    bool buyPlayer(int playerId, long fee);
    // Venda de um jogador da lista de vendas para um clube da IA.
    bool sellListedPlayer(int playerId, uint16_t buyerClub, long fee);
    // Ofertas reais da IA pelos jogadores do usuario que estao na lista de vendas.
    std::vector<TransferOffer> incomingOffers() const;
    // Renova o contrato de um jogador do elenco do usuario.
    bool renewContract(int playerId, int years, long annualWage);
    // Proposta da IA por um jogador do mercado (usada pela tela de mercado).
    TransferOffer aiOfferFor(int playerId, uint16_t buyerClub) const;
    // Proposta do usuario para comprar um jogador listado.
    TransferOffer proposeTransfer(int playerId, uint16_t toClub, long fee, long wage) const;
    NegotiationSession startNegotiation(int playerId);
    NegotiationSession submitNegotiationOffer(long fee, long wage, int years, int squadRole,
                                              long releaseClause);
    const NegotiationSession& negotiation() const { return negotiation_; }
    void setManagerProfile(const ManagerProfile& profile);
    const ManagerProfile& managerProfile() const { return manager_; }
    long wageBill() const { return finance_.wageBill(); }
    std::string financialAlert() const { return finance_.financialAlert(); }

    // --- Depósito (entrega local, sem IAP/serviços Google) -------------------
    const Vault& vault() const { return vault_; }
    std::vector<VaultItem> catalog() const { return vault_.catalog(); }
    bool grantItem(const std::string& sku);
    long coins() const { return coins_; }
    long cash() const { return cash_; }
    bool vip() const { return vip_; }
    int freeAgents() const { return freeAgents_; }

    // --- Staff (técnicos reais do CSD) ---------------------------------------
    const StaffDirectory& staff() const { return staff_; }
    std::string coachName(int leagueIndex) const;
    int coachSkill(int leagueIndex) const;

    // --- Base de dados carregada ---------------------------------------------
    DataSetChoice dataset() const { return dataset_; }
    const char* datasetName() const;
    // Troca o dataset carregado (DataSet1 <-> DataSet2) e recria a carreira.
    void switchDataset(DataSetChoice choice);

    // --- Copas continentais ---------------------------------------------------
    const std::vector<ContinentalCup>& cups() const { return cups_; }
    bool userInCup(int cupIndex) const;
    std::vector<std::string> cupStandings(int cupIndex) const;
    bool playCupRound(int cupIndex);
    const std::string& lastCupReport() const { return lastCupReport_; }

    // --- Sistemas de carreira --------------------------------------------------
    const DisciplineSystem& discipline() const { return discipline_; }
    const BoardSystem& board() const { return board_; }
    const AwardsSystem& awards() const { return awards_; }
    const YouthSystem& youth() const { return youth_; }
    const ScoutingSystem& scouting() const { return scouting_; }
    const PlayerRoles& playerRoles() const { return playerRoles_; }
    const TeamChemistry& chemistry() const { return chemistry_; }
    const TransferCalendar& transferCalendar() const { return transferCalendar_; }
    const SponsorshipSystem& sponsorship() const { return sponsorship_; }
    const CompetitionStructure& competition() const { return competition_; }
    const MediaSystem& media() const { return media_; }
    const LoanSystem& loans() const { return loans_; }
    const PlayerAttributes& playerAttributes() const { return playerAttributes_; }
    const Localizer& localizer() const { return localizer_; }
    // Configura o idioma da interface (codigo I2Languages do original).
    void setLanguage(const std::string& code) { localizer_.setLanguage(code); }
    std::string language() const { return localizer_.language(); }
    // Emprestimo: pede aLoan de um jogador ao clube dono.
    bool requestLoan(int playerId, uint16_t toClub);
    std::string clubNameOf(uint16_t clubId) const;
    void buildNationalPyramid();
    // Divisao (tier) do clube do usuario na piramide nacional.
    int userTier() const { return competition_.divisionOf(league_[static_cast<std::size_t>(userClub_)].id) + 1; }
    // Acesso e rebaixamento aplicados ao fim da temporada.
    bool applyPromotionAndRelegation();
    std::vector<std::string> promotionSummary() const { return lastPromotionSummary_; }
    // Semana da temporada em que estamos (1-based) e se a janela de
    // transferencias esta aberta.
    int currentWeek() const { return nextRound_ + 1; }
    bool transferWindowOpen() const {
        return transferCalendar_.isTransferWindowOpen(currentWeek());
    }
    int nextTransferWindow() const { return transferCalendar_.nextWindow(currentWeek()); }
    // Prêmios da temporada (calculados com os técnico da liga).
    std::vector<std::string> seasonAwards() const;
    // Prêmios da temporada que acabou de terminar.
    const std::vector<std::string>& lastSeasonAwards() const { return lastSeasonAwards_; }
    // Elenco XI em ordem de entrada em campo (mesma ordem dos eventos de jogo).
    std::vector<Player> startingEleven(uint16_t clubId) const;
    // Atribui um olheiro a uma busca (escopo padrao do proprio olheiro).
    bool assignScout(uint16_t scoutId);
    // Promove um juvenil da base ao elenco do usuario.
    bool promoteYouthPlayer(uint16_t youthPlayerId);

    // --- Sistemas da onda 6 (lesões, contratos, escalação, táticas, comissão,
    // instalações) ----------------------------------------------------------
    const InjurySystem& injuries() const { return injuries_; }
    const ContractSystem& contracts() const { return contracts_; }
    const LineupSystem& lineup() const { return lineup_; }
    const TacticsModule& tacticsModule() const { return tacticsModule_; }
    const ClubStaffManager& clubStaff() const { return clubStaff_; }
    const FacilitiesSystem& facilities() const { return facilities_; }

    // Disponibilidade e rendimento: lesionados não entram em campo.
    bool playerAvailable(uint16_t playerId) const;
    int playerPerformanceModifier(uint16_t playerId) const;
    // Contratações: renova via módulo de contratos e devolve a resposta da
    // negociação (aceite, recusa ou preço pedido).
    std::string renewPlayerContract(uint16_t playerId, int years, long annualWage);
    // Comissão técnica: contratar, dispensar.
    bool hireStaff(int staffId, StaffPost post);
    bool dismissStaff(int staffId);
    // Instalações: upgrade de nível (paga no saldo do clube).
    bool upgradeFacility(FacilityId id, int levels);
    // Táticas: eixos 1..20 e presets.
    bool setTacticalAxis(TacticalAxis axis, int value);
    bool applyTacticalPreset(const std::string& preset);
    // Reunião de vestiário (pré/pós-jogo).
    std::string conductTeamTalk(TeamTalkMoment moment, TeamTalkOption option);
    // Escalação manual.
    bool setLineupPlayer(uint16_t playerId, LineupSlot slot);

    // --- Sistemas da onda 7 (amistosos, caixa de entrada, preparação, seleção,
    // agentes) -------------------------------------------------------------
    const FriendliesSystem& friendlies() const { return friendlies_; }
    const InboxSystem& inbox() const { return inbox_; }
    const MatchPrepModule& matchPrep() const { return matchPrep_; }
    const NationalTeamSystem& nationalTeams() const { return nationalTeams_; }
    const AgentSystem& agents() const { return agents_; }
    // Prepara o relatório do próximo adversário e devolve o resumo textual.
    std::vector<std::string> prepareForNextOpponent();
    // Convoca (ou libera) um jogador do elenco para a seleção do seu país.
    bool callUpPlayer(uint16_t playerId);
    // Amistoso: simula o próximo amistoso agendado.
    bool playNextFriendly();

    // --- Sistemas da onda 8 (agenda, torcida, retraining) --------------------
    const AgendaSystem& agenda() const { return agenda_; }
    const FanSupportSystem& fanSupport() const { return fanSupport_; }
    const RetrainingSystem& retraining() const { return retraining_; }
    // Retraining: muda a posição de treino de um jogador do elenco.
    bool startRetraining(uint16_t playerId, Position target, PlayerPosition targetFine);
    bool specializePlayer(uint16_t playerId, Specialization specialization, int level);

    // --- Copas (nacional e continentais) ------------------------------------
    const NationalCup& nationalCup() const { return nationalCup_; }
    const ContinentalCupManager& continentalCups() const { return continentalCups_; }
    // Avanca a rodada das copas (nacional + continentais).
    void advanceCupRound();

    // --- Historico multi-temporada e trofeus ---------------------------------
    const SeasonHistory& seasonHistory() const { return seasonHistory_; }
    SeasonHistory& seasonHistory() { return seasonHistory_; }
    // Resumo multi-temporada para a interface (historico + trofeus).
    std::vector<std::string> historySummary() const;
    // --- Regras de Elite Player Rules (EPR) ---------------------------------
    const EprRules& eprRules() const { return eprRules_; }
    EprRules& eprRules() { return eprRules_; }
    // Avalia uma abordagem a um jogador de base conforme as EPR do original.
    EprEvaluation evaluateEprApproach(uint16_t targetClubId, uint16_t playerClubId,
                                       int playerPotential, int playerAge) const;

    // Titulos e copas conquistados (preenchem as estatisticas do perfil).
    int leagueTitles() const;
    int cupWins() const;
    int promotionsCount() const { return promotions_; }
    int relegationsCount() const { return relegations_; }
    std::vector<std::string> cupSummary() const;

    uint32_t seed() const { return rng_.state; }

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    } rng_;

    std::vector<Club> clubs_;
    std::filesystem::path assetsDir_;
    std::vector<uint16_t> selectable_;
    std::vector<Player> allPlayers_;
    std::vector<Club> league_;
    std::vector<Fixture> fixtures_;
    std::vector<SeasonRound> calendar_;
    LeagueTable table_;
    MatchReport lastResult_;
    ManagerProfile manager_;
    LiveMatchState liveMatch_;
    MatchReport liveFullReport_;
    NegotiationSession negotiation_;
    int userClub_{};
    int nextRound_{};
    int totalRounds_{};
    int matchesPerRound_{};
    int seasonNumber_{1};

    Squad squad_;
    TrainingSystem training_;
    TacticsSystem tactics_;
    Formation formation_;
    TrainingFocus trainingFocus_{TrainingFocus::Fitness};

    TransferMarket market_;
    Finance finance_;

    Vault vault_;
    long coins_{};
    long cash_{100000000};
    bool vip_{false};
    int freeAgents_{};
    int nextFreeAgentId_{100000};

    StaffDirectory staff_;
    DataSetChoice dataset_{DataSetChoice::First};
    std::vector<ContinentalCup> cups_;
    std::string lastCupReport_;

    DisciplineSystem discipline_;
    BoardSystem board_;
    AwardsSystem awards_;
    YouthSystem youth_;
    ScoutingSystem scouting_;
    PlayerRoles playerRoles_;
    TeamChemistry chemistry_;
    TransferCalendar transferCalendar_;
    SponsorshipSystem sponsorship_;
    CompetitionStructure competition_;
    MediaSystem media_;
    LoanSystem loans_;
    PlayerAttributes playerAttributes_;
    Localizer localizer_;
    InjurySystem injuries_;
    ContractSystem contracts_;
    LineupSystem lineup_;
    TacticsModule tacticsModule_;
    ClubStaffManager clubStaff_;
    FacilitiesSystem facilities_;
    FriendliesSystem friendlies_;
    InboxSystem inbox_;
    MatchPrepModule matchPrep_;
    NationalTeamSystem nationalTeams_;
    AgentSystem agents_;
    AgendaSystem agenda_;
    FanSupportSystem fanSupport_;
    RetrainingSystem retraining_;
    NationalCup nationalCup_;
    ContinentalCupManager continentalCups_;
    SeasonHistory seasonHistory_;
    EprRules eprRules_;
    // Estatisticas da temporada em curso (jogos e gols por jogador do usuario).
    std::unordered_map<uint16_t, int> seasonAppearances_;
    std::unordered_map<uint16_t, int> seasonGoals_;
    int promotions_{};
    int relegations_{};
    std::vector<std::string> lastPromotionSummary_;
    std::vector<std::string> lastSeasonAwards_;

    void refreshEprProfiles();
    void generateFixtures();
    void buildTrainingSquad();
    std::vector<PlayerLoad> playerLoads() const;
    std::vector<LineupPlayer> lineupPlayers() const;
    std::vector<FriendlyClub> friendlyClubs() const;
    std::vector<MatchPrepClub> matchPrepClubs() const;
    std::vector<NationalClub> nationalClubs() const;
    std::vector<RetrainingPlayerState> retrainingStates() const;
    std::vector<NationalCupClub> nationalCupClubs() const;
    std::vector<ContinentalClub> continentalClubs() const;
    void syncSquadToLeague();
    void seedMarket();
    // Data corrente da temporada (modelo de rodadas do port: 4 rodadas por mes).
    void currentInGameDate(int& year, int& month, int& day) const;
    // Recalcula a idade de todos os jogadores pela regra do original
    // (Player::GetAge: ano corrente - ano de nascimento, -1 antes do
    // aniversario). Jogadores sem data de nascimento mantem a idade atual.
    void refreshAges();
    // Aplica ao elenco da liga as transferencias concluidas no modulo de
    // mercado (IA) e acerta as financas do usuario.
    void applyMarketTransfers(const std::vector<TransferOffer>& transfers);
    void setupCups();
    int strength(int club, bool home) const;
    MatchReport simulate(const Fixture& fixture, bool detailed);
    void applyResult(const Fixture& fixture);
    Player* findPlayer(uint16_t id);
    void addFreeAgent();
    MatchSide sideForClub(uint16_t clubId, double fallbackStrength, bool home) const;
    void registerMatchAwards(const std::vector<Player>& homeXI, const std::vector<Player>& awayXI,
                             const MatchResult& result, uint16_t homeClubId, uint16_t awayClubId,
                             const MatchSide& homeSide, const MatchSide& awaySide);
    void simulateCupFixture(ContinentalCup& cup, CupFixture& fixture);
    void shootoutPenalties(CupFixture& fixture, double homeStrength, double awayStrength);
};

std::filesystem::path defaultDataDirectory();
std::filesystem::path defaultSavePath();
int runInterface(Game& game);

} // namespace fcm
