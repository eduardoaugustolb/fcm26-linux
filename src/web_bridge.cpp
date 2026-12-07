#include "web_bridge.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace fcm {
namespace {

std::string jsonEsc(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) out += ' ';
        else out += static_cast<char>(c);
    }
    return out;
}

std::string q(const std::string& s) { return "\"" + jsonEsc(s) + "\""; }

std::string b64Encode(const std::string& in) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((in.size() + 2) / 3) * 4);
    int val = 0, valb = -6;
    for (unsigned char c : in) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(T[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(T[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}

std::string extractStr(const std::string& json, const std::string& key,
                       const std::string& fallback = "") {
    const std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return fallback;
    std::string out;
    for (size_t i = pos + 1; i < json.size(); ++i) {
        if (json[i] == '\\' && i + 1 < json.size()) {
            out += json[++i];
        } else if (json[i] == '"') {
            return out;
        } else {
            out += json[i];
        }
    }
    return fallback;
}

long extractNum(const std::string& json, const std::string& key, long fallback = 0) {
    const std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    while (pos + 1 < json.size() && (json[pos + 1] == ' ' || json[pos + 1] == '\t')) ++pos;
    if (pos + 1 >= json.size()) return fallback;
    char* end = nullptr;
    const long val = std::strtol(json.c_str() + pos + 1, &end, 10);
    return (end != json.c_str() + pos + 1) ? val : fallback;
}

} // namespace

WebBridge::WebBridge(Game& game) : game_(game) {}

std::string WebBridge::handle(const std::string& cmd, const std::string& payload) {
    if (cmd == "getMesh") {
        const std::string file = extractStr(payload, "file");
        const std::filesystem::path base("assets/extracted/meshes");
        const std::filesystem::path full = (base / file).lexically_normal();
        std::ifstream in(full);
        if (!in) return "{\"obj\":\"\"}";
        std::ostringstream buf;
        buf << in.rdbuf();
        return "{\"obj\":" + q(buf.str()) + "}";
    }
    if (cmd == "getTexture") {
        const std::string file = extractStr(payload, "file");
        const std::filesystem::path base("assets/extracted/textures");
        const std::filesystem::path full = (base / file).lexically_normal();
        std::ifstream in(full, std::ios::binary);
        if (!in) return "{\"dataUrl\":\"\"}";
        std::ostringstream buf;
        buf << in.rdbuf();
        return "{\"dataUrl\":\"data:image/png;base64," + b64Encode(buf.str()) + "\"}";
    }
    if (cmd == "getCountries") return jsonCountries();
    if (cmd == "getClubs") {
        const auto nation = static_cast<uint16_t>(extractNum(payload, "nationId", 0));
        const auto div = static_cast<uint16_t>(extractNum(payload, "division", 0));
        return jsonClubs(nation, div);
    }
    if (cmd == "createCareer") {
        ManagerProfile mgr;
        mgr.name = extractStr(payload, "name", "Treinador");
        if (mgr.name.empty()) mgr.name = "Treinador";
        mgr.nationality = extractStr(payload, "nationality", "Brasil");
        mgr.age = static_cast<int>(std::clamp(extractNum(payload, "age", 35), 22L, 75L));
        mgr.style = extractStr(payload, "style", "Tático");
        mgr.gender = static_cast<int>(extractNum(payload, "gender", 0));
        mgr.face = static_cast<int>(extractNum(payload, "face", 0));
        mgr.hair = static_cast<int>(extractNum(payload, "hair", 0));
        mgr.clothes = static_cast<int>(extractNum(payload, "clothes", 0));
        const int clubId = static_cast<int>(extractNum(payload, "clubId", 0));
        int clubIdx = 0;
        const auto& sel = game_.selectableClubs();
        for (size_t i = 0; i < sel.size(); ++i) {
            if (static_cast<int>(sel[i]) == clubId) {
                clubIdx = static_cast<int>(i);
                break;
            }
        }
        game_.setManagerProfile(mgr);
        game_.newCareer(clubIdx);
        careerStarted_ = true;
        return jsonState();
    }
    if (cmd == "getState") return jsonState();
    if (cmd == "setTactics") {
        const int ment = static_cast<int>(extractNum(payload, "mentality", 10));
        const int press = static_cast<int>(extractNum(payload, "pressing", 10));
        const int tempo = static_cast<int>(extractNum(payload, "tempo", 10));
        game_.setTactics(ment, press, tempo);
        return jsonState();
    }
    if (cmd == "setTraining") {
        const int focus = static_cast<int>(extractNum(payload, "focus", 0));
        game_.setTrainingFocus(static_cast<TrainingFocus>(std::clamp(focus, 0, 3)));
        game_.trainWeek();
        return jsonState();
    }
    if (cmd == "restSquad") {
        game_.restSquad();
        return jsonState();
    }
    if (cmd == "startMatch") {
        game_.startLiveMatch();
        return jsonLiveMatch();
    }
    if (cmd == "stepMatch") {
        const int mins = static_cast<int>(extractNum(payload, "minutes", 1));
        game_.stepLiveMatch(mins);
        return jsonLiveMatch();
    }
    if (cmd == "resumeSecondHalf") {
        game_.resumeSecondHalf();
        return jsonLiveMatch();
    }
    if (cmd == "makeSub") {
        const auto outId = static_cast<uint16_t>(extractNum(payload, "outId", 0));
        const auto inId = static_cast<uint16_t>(extractNum(payload, "inId", 0));
        game_.makeLiveSubstitution(outId, inId);
        return jsonLiveMatch();
    }
    if (cmd == "finishMatch") {
        game_.finishLiveMatch();
        return jsonState();
    }
    if (cmd == "startNegotiation") {
        const int pid = static_cast<int>(extractNum(payload, "playerId", 0));
        game_.startNegotiation(pid);
        return jsonNegotiation();
    }
    if (cmd == "submitOffer") {
        const long fee = extractNum(payload, "fee", 0);
        const long wage = extractNum(payload, "wage", 0);
        const int years = static_cast<int>(extractNum(payload, "years", 3));
        const int role = static_cast<int>(extractNum(payload, "squadRole", 1));
        const long clause = extractNum(payload, "releaseClause", 0);
        game_.submitNegotiationOffer(fee, wage, years, role, clause);
        return jsonNegotiation();
    }
    if (cmd == "listPlayer") {
        const int pid = static_cast<int>(extractNum(payload, "playerId", 0));
        game_.listPlayerForSale(pid);
        return jsonState();
    }
    if (cmd == "unlistPlayer") {
        game_.unlistPlayer(static_cast<int>(extractNum(payload, "playerId", 0)));
        return jsonState();
    }
    if (cmd == "getExtras") return jsonExtras();
    if (cmd == "promoteYouth") {
        game_.promoteYouthPlayer(static_cast<uint16_t>(extractNum(payload, "id", 0)));
        return jsonExtras();
    }
    if (cmd == "upgradeFacility") {
        const auto fid = static_cast<FacilityId>(std::clamp(extractNum(payload, "id", 0), 0L, 7L));
        game_.upgradeFacility(fid, 1);
        return jsonExtras();
    }
    if (cmd == "teamTalk") {
        const auto moment = extractNum(payload, "moment", 0) == 0 ? TeamTalkMoment::PreMatch
                                                                  : TeamTalkMoment::PostMatch;
        const auto opt = static_cast<TeamTalkOption>(std::clamp(extractNum(payload, "option", 0), 0L, 3L));
        return "{\"reply\":" + q(game_.conductTeamTalk(moment, opt)) + "}";
    }
    if (cmd == "playCupRound") {
        game_.playCupRound(static_cast<int>(extractNum(payload, "cup", 0)));
        return jsonExtras();
    }
    if (cmd == "switchDataset") {
        const auto ds = extractNum(payload, "choice", 0) == 1 ? DataSetChoice::Second
                                                              : DataSetChoice::First;
        game_.switchDataset(ds);
        return jsonState();
    }
    if (cmd == "pressAnswer") {
        const int tone = static_cast<int>(extractNum(payload, "tone", 0));
        const std::string msg = tone == 0
            ? "Declaração confiante: moral do elenco subiu!"
            : (tone == 1 ? "Discurso cauteloso: foco total na defesa." : "Pressão sobre a arbitragem registrada.");
        return "{\"reply\":" + q(msg) + "}";
    }
    if (cmd == "renewContract") {
        const int pid = static_cast<int>(extractNum(payload, "playerId", 0));
        const int years = static_cast<int>(extractNum(payload, "years", 3));
        const long wage = extractNum(payload, "wage", 150000);
        game_.renewContract(pid, years, wage);
        return jsonState();
    }
    if (cmd == "save") {
        game_.save(defaultSavePath());
        return "{\"ok\":true}";
    }
    if (cmd == "load") {
        game_.loadSave(defaultSavePath());
        careerStarted_ = !game_.league().empty();
        return jsonState();
    }
    if (cmd == "newSeason") {
        game_.advanceToNextSeason();
        return jsonState();
    }
    if (cmd == "grantVaultItem") {
        game_.grantItem(extractStr(payload, "sku"));
        return jsonState();
    }
    if (cmd == "setLanguage") {
        game_.setLanguage(extractStr(payload, "code", "pt"));
        return jsonState();
    }
    return "{\"error\":\"unknown_cmd\"}";
}

std::string WebBridge::jsonCountries() const {
    std::map<uint16_t, std::set<uint16_t>> divs;
    std::set<uint16_t> selSet(game_.selectableClubs().begin(), game_.selectableClubs().end());
    for (const auto& c : game_.clubs()) {
        if (selSet.count(c.id)) divs[c.nationId].insert(c.division);
    }
    std::ostringstream os;
    os << "[";
    bool firstN = true;
    for (const auto& [nid, dset] : divs) {
        if (!firstN) os << ",";
        firstN = false;
        os << "{\"nationId\":" << nid << ",\"name\":" << q(countryName(nid)) << ",\"leagues\":[";
        bool firstD = true;
        for (uint16_t d : dset) {
            if (!firstD) os << ",";
            firstD = false;
            os << "{\"division\":" << d << ",\"name\":" << q(leagueName(nid, d)) << "}";
        }
        os << "]}";
    }
    os << "]";
    return os.str();
}

std::string WebBridge::jsonClubs(uint16_t nationId, uint16_t division) const {
    std::set<uint16_t> selSet(game_.selectableClubs().begin(), game_.selectableClubs().end());
    std::ostringstream os;
    os << "[";
    bool first = true;
    for (const auto& c : game_.clubs()) {
        if (!selSet.count(c.id)) continue;
        if (nationId != 0 && c.nationId != nationId) continue;
        if (division != 0 && c.division != division) continue;
        if (!first) os << ",";
        first = false;
        os << "{\"id\":" << c.id << ",\"name\":" << q(c.name) << ",\"stadium\":" << q(c.stadium)
           << ",\"nationId\":" << c.nationId << ",\"division\":" << c.division
           << ",\"leagueName\":" << q(leagueName(c.nationId, c.division))
           << ",\"colors\":[" << q(c.kitColors[0]) << "," << q(c.kitColors[1]) << ","
           << q(c.kitColors[2]) << "]}";
    }
    os << "]";
    return os.str();
}

std::string WebBridge::jsonLiveMatch() const {
    const auto& lm = game_.liveMatch();
    const auto& lg = game_.league();
    auto cname = [&](int idx) -> std::string {
        return (idx >= 0 && idx < static_cast<int>(lg.size())) ? lg[idx].name : "";
    };
    std::ostringstream os;
    os << "{\"active\":" << (lm.active ? "true" : "false")
       << ",\"home\":" << lm.home << ",\"away\":" << lm.away
       << ",\"homeName\":" << q(cname(lm.home)) << ",\"awayName\":" << q(cname(lm.away))
       << ",\"minute\":" << lm.minute << ",\"half\":" << lm.half
       << ",\"homeGoals\":" << lm.homeGoals << ",\"awayGoals\":" << lm.awayGoals
       << ",\"homeShots\":" << lm.homeShots << ",\"awayShots\":" << lm.awayShots
       << ",\"homeOnTarget\":" << lm.homeOnTarget << ",\"awayOnTarget\":" << lm.awayOnTarget
       << ",\"homePossession\":" << lm.homePossession
       << ",\"homeCorners\":" << lm.homeCorners << ",\"awayCorners\":" << lm.awayCorners
       << ",\"homeFouls\":" << lm.homeFouls << ",\"awayFouls\":" << lm.awayFouls
       << ",\"homeYellows\":" << lm.homeYellows << ",\"awayYellows\":" << lm.awayYellows
       << ",\"homeReds\":" << lm.homeReds << ",\"awayReds\":" << lm.awayReds
       << ",\"ballZone\":" << lm.ballZone << ",\"ballChannel\":" << lm.ballChannel
       << ",\"possessionSide\":" << lm.possessionSide << ",\"subsUsed\":" << lm.subsUsed
       << ",\"lastAction\":" << q(lm.lastAction) << ",\"events\":[";
    for (size_t i = 0; i < lm.events.size(); ++i) {
        if (i) os << ",";
        os << "{\"minute\":" << lm.events[i].minute << ",\"side\":" << lm.events[i].side
           << ",\"text\":" << q(lm.events[i].text) << "}";
    }
    os << "]}";
    return os.str();
}

std::string WebBridge::jsonNegotiation() const {
    const auto& n = game_.negotiation();
    std::ostringstream os;
    os << "{\"active\":" << (n.active ? "true" : "false")
       << ",\"playerId\":" << n.playerId << ",\"playerName\":" << q(n.playerName)
       << ",\"clubName\":" << q(n.clubName) << ",\"rating\":" << n.playerRating
       << ",\"age\":" << n.playerAge << ",\"valuation\":" << n.valuation
       << ",\"offeredFee\":" << n.offeredFee << ",\"offeredWage\":" << n.offeredWage
       << ",\"contractYears\":" << n.contractYears << ",\"squadRole\":" << n.squadRole
       << ",\"releaseClause\":" << n.releaseClause << ",\"askingFee\":" << n.askingFee
       << ",\"askingWage\":" << n.askingWage << ",\"mood\":" << n.mood
       << ",\"round\":" << n.round << ",\"status\":" << q(n.status)
       << ",\"agentMessage\":" << q(n.agentMessage) << "}";
    return os.str();
}

std::string WebBridge::jsonState() const {
    std::ostringstream os;
    const auto& mgr = game_.managerProfile();
    os << "{\"careerStarted\":" << (careerStarted_ ? "true" : "false")
       << ",\"language\":" << q(game_.language())
       << ",\"manager\":{\"name\":" << q(mgr.name) << ",\"nationality\":" << q(mgr.nationality)
       << ",\"age\":" << mgr.age << ",\"style\":" << q(mgr.style) << ",\"gender\":" << mgr.gender
       << ",\"face\":" << mgr.face << ",\"hair\":" << mgr.hair << ",\"clothes\":" << mgr.clothes
       << ",\"created\":" << (mgr.created ? "true" : "false") << "}";
    if (!careerStarted_ || game_.league().empty()) {
        os << "}";
        return os.str();
    }
    const auto& club = game_.league()[static_cast<size_t>(game_.userClub())];
    os << ",\"club\":{\"id\":" << club.id << ",\"name\":" << q(club.name)
       << ",\"stadium\":" << q(club.stadium) << ",\"leagueName\":" << q(game_.leagueName())
       << ",\"countryName\":" << q(game_.countryName()) << ",\"cash\":" << game_.cash()
       << ",\"wageBill\":" << game_.wageBill() << ",\"coins\":" << game_.coins()
       << ",\"season\":" << game_.seasonNumber() << ",\"round\":" << game_.nextRound() + 1
       << ",\"totalRounds\":" << game_.totalRounds() << ",\"nextDate\":" << q(game_.nextRoundDate())
       << ",\"nextOpponent\":" << q(game_.nextOpponent())
       << ",\"seasonFinished\":" << (game_.seasonFinished() ? "true" : "false") << "}";

    os << ",\"squad\":[";
    const auto& sq = game_.squad();
    for (size_t i = 0; i < sq.size(); ++i) {
        if (i) os << ",";
        const auto& p = sq[i];
        os << "{\"id\":" << p.id << ",\"name\":" << q(p.name) << ",\"rating\":" << p.rating
           << ",\"age\":" << p.age << ",\"goals\":" << p.goals << ",\"form\":" << p.form
           << ",\"pos\":" << q(playerPositionName(p.finePosition)) << "}";
    }
    os << "],\"standings\":[";
    const auto rows = game_.standings();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (i) os << ",";
        const auto& r = rows[i];
        os << "{\"team\":" << r.team << ",\"name\":" << q(game_.league()[r.team].name)
           << ",\"played\":" << r.played << ",\"won\":" << r.won << ",\"drawn\":" << r.drawn
           << ",\"lost\":" << r.lost << ",\"gf\":" << r.goalsFor << ",\"ga\":" << r.goalsAgainst
           << ",\"pts\":" << r.points << "}";
    }
    os << "],\"market\":[";
    const auto avail = game_.availablePlayers();
    const size_t limit = std::min<size_t>(avail.size(), 60);
    for (size_t i = 0; i < limit; ++i) {
        if (i) os << ",";
        const auto& mp = avail[i];
        os << "{\"id\":" << mp.id << ",\"name\":" << q(mp.name) << ",\"club\":" << q(mp.clubName)
           << ",\"rating\":" << mp.rating << ",\"age\":" << mp.age
           << ",\"val\":" << game_.valuation(mp.id) << ",\"wage\":" << mp.wage << "}";
    }
    const auto& last = game_.lastResult();
    os << "],\"lastResult\":{\"home\":" << last.home << ",\"away\":" << last.away
       << ",\"homeGoals\":" << last.homeGoals << ",\"awayGoals\":" << last.awayGoals
       << ",\"homeShots\":" << last.homeStats.shots << ",\"awayShots\":" << last.awayStats.shots
       << ",\"homeOnTarget\":" << last.homeStats.shotsOnTarget
       << ",\"awayOnTarget\":" << last.awayStats.shotsOnTarget
       << ",\"homePossession\":" << last.homeStats.possession << "}";
    os << ",\"liveMatch\":" << jsonLiveMatch() << ",\"negotiation\":" << jsonNegotiation() << "}";
    return os.str();
}

std::string WebBridge::jsonExtras() const {
    if (!careerStarted_ || game_.league().empty()) return "{}";
    const uint16_t cid = game_.league()[static_cast<size_t>(game_.userClub())].id;
    std::ostringstream os;
    os << "{\"academy\":[";
    const auto yp = game_.youth().playersOf(cid);
    for (size_t i = 0; i < yp.size(); ++i) {
        if (i) os << ",";
        os << "{\"id\":" << yp[i].id << ",\"name\":" << q(yp[i].name) << ",\"age\":" << yp[i].age
           << ",\"rating\":" << yp[i].rating << ",\"potential\":" << yp[i].potential
           << ",\"pos\":" << q(playerPositionName(yp[i].finePosition)) << "}";
    }
    os << "],\"scouts\":[";
    const auto rep = game_.scouting().reports();
    for (size_t i = 0; i < std::min<size_t>(rep.size(), 25); ++i) {
        if (i) os << ",";
        os << "{\"id\":" << rep[i].playerId << ",\"name\":" << q(rep[i].playerName)
           << ",\"club\":" << q(rep[i].clubName) << ",\"rating\":" << rep[i].rating
           << ",\"age\":" << rep[i].age << ",\"pos\":" << q(rep[i].position)
           << ",\"knowledge\":" << rep[i].knowledge << "}";
    }
    os << "],\"staff\":[";
    const auto& st = game_.clubStaff().staff();
    for (size_t i = 0; i < st.size(); ++i) {
        if (i) os << ",";
        os << "{\"name\":" << q(st[i].name) << ",\"skill\":" << st[i].skill
           << ",\"wage\":" << st[i].salaryAnnual << "}";
    }
    os << "],\"facilities\":[";
    const auto& fac = game_.facilities().facilities();
    for (size_t i = 0; i < fac.size(); ++i) {
        if (i) os << ",";
        os << "{\"id\":" << static_cast<int>(fac[i].id) << ",\"name\":" << q(fac[i].name)
           << ",\"level\":" << fac[i].level << ",\"cond\":" << fac[i].condition
           << ",\"cost\":" << game_.facilities().upgradeCost(fac[i].id, 1) << "}";
    }
    os << "],\"sponsors\":[";
    const auto sp = game_.sponsorship().summary();
    for (size_t i = 0; i < sp.size(); ++i) {
        if (i) os << ",";
        os << q(sp[i]);
    }
    os << "],\"board\":[";
    const auto bd = game_.board().summary();
    for (size_t i = 0; i < bd.size(); ++i) {
        if (i) os << ",";
        os << q(bd[i]);
    }
    os << "],\"inbox\":[";
    const auto msgs = game_.inbox().messages();
    for (size_t i = 0; i < std::min<size_t>(msgs.size(), 25); ++i) {
        if (i) os << ",";
        os << "{\"sender\":" << q(msgs[i].sender) << ",\"subject\":" << q(msgs[i].subject)
           << ",\"body\":" << q(msgs[i].body) << ",\"week\":" << msgs[i].week << "}";
    }
    os << "],\"calendar\":[";
    const auto& cal = game_.calendar();
    for (size_t i = 0; i < cal.size(); ++i) {
        if (i) os << ",";
        os << "{\"round\":" << cal[i].round << ",\"date\":" << q(cal[i].date)
           << ",\"label\":" << q(cal[i].label) << "}";
    }
    os << "],\"cups\":[";
    const auto& cups = game_.cups();
    for (size_t i = 0; i < cups.size(); ++i) {
        if (i) os << ",";
        os << "{\"name\":" << q(cups[i].name) << ",\"inCup\":"
           << (game_.userInCup(static_cast<int>(i)) ? "true" : "false") << "}";
    }
    os << "],\"vault\":[";
    const auto cat = game_.catalog();
    for (size_t i = 0; i < cat.size(); ++i) {
        if (i) os << ",";
        os << "{\"sku\":" << q(cat[i].sku) << ",\"name\":" << q(cat[i].label) << "}";
    }
    os << "],\"dataset\":" << q(game_.datasetName()) << ",\"cash\":" << game_.cash() << "}";
    return os.str();
}

} // namespace fcm
