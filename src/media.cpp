#include "media.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fcm {
namespace {

constexpr const char* kSerializationHeader = "FCM26_MEDIA_V1";

struct Rng {
    uint64_t state{1};

    uint32_t next() {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        state *= 2685821657736338717ULL;
        return static_cast<uint32_t>(state >> 32);
    }

    int range(int low, int high) {
        if (high <= low) {
            return low;
        }
        const uint32_t span = static_cast<uint32_t>(high - low) + 1u;
        return low + static_cast<int>(next() % span);
    }
};

std::string escapeField(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        default: escaped.push_back(character); break;
        }
    }
    return escaped;
}

std::string unescapeField(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '\\' || index + 1 >= value.size()) {
            result.push_back(value[index]);
            continue;
        }
        ++index;
        switch (value[index]) {
        case '\\': result.push_back('\\'); break;
        case 'p': result.push_back('|'); break;
        case 'n': result.push_back('\n'); break;
        case 'r': result.push_back('\r'); break;
        default:
            result.push_back('\\');
            result.push_back(value[index]);
            break;
        }
    }
    return result;
}

std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    for (std::size_t index = 0; index < line.size(); ++index) {
        if (line[index] == '\\' && index + 1 < line.size()) {
            field.push_back(line[index++]);
            field.push_back(line[index]);
        } else if (line[index] == '|') {
            fields.push_back(std::move(field));
            field.clear();
        } else {
            field.push_back(line[index]);
        }
    }
    fields.push_back(std::move(field));
    return fields;
}

bool parseInt(std::string_view text, int& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parseUint64(std::string_view text, uint64_t& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

std::string money(long fee) {
    if (fee == 0) {
        return "sem custo";
    }
    const bool negative = fee < 0;
    const unsigned long long magnitude = negative
        ? static_cast<unsigned long long>(-(fee + 1)) + 1ull
        : static_cast<unsigned long long>(fee);
    std::string digits = std::to_string(magnitude);
    std::string grouped;
    for (std::size_t index = 0; index < digits.size(); ++index) {
        if (index > 0 && (digits.size() - index) % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(digits[index]);
    }
    return negative ? "-£" + grouped : "£" + grouped;
}

} // namespace

void MediaSystem::initialize(const std::vector<std::string>& clubNames, uint32_t seed) {
    clubNames_ = clubNames;
    headlines_.clear();
    rngState_ = seed != 0 ? seed : 1;
    day_ = 0;
    boardConfidenceDelta_ = 0;
}

std::string MediaSystem::clubName(int clubId, const std::string& fallback) const {
    if (!fallback.empty()) {
        return fallback;
    }
    if (clubId >= 0 && static_cast<std::size_t>(clubId) < clubNames_.size() &&
        !clubNames_[static_cast<std::size_t>(clubId)].empty()) {
        return clubNames_[static_cast<std::size_t>(clubId)];
    }
    return "Clube " + std::to_string(clubId);
}

void MediaSystem::addHeadline(Headline headline) {
    headline.sentiment = std::clamp(headline.sentiment, -100, 100);
    headline.day = ++day_;
    headlines_.push_back(std::move(headline));
    if (headlines_.size() > kMaximumHeadlines) {
        headlines_.erase(headlines_.begin(),
                         headlines_.begin() +
                             static_cast<std::ptrdiff_t>(headlines_.size() - kMaximumHeadlines));
    }
}

void MediaSystem::reportMatch(int homeClub,
                              int awayClub,
                              int homeGoals,
                              int awayGoals,
                              const std::string& homeName,
                              const std::string& awayName,
                              bool userClubInvolved) {
    const std::string home = clubName(homeClub, homeName);
    const std::string away = clubName(awayClub, awayName);
    const int goalDifference = homeGoals - awayGoals;
    Rng random(rngState_);
    const bool useSupera = random.range(0, 1) == 0;

    std::string title;
    std::string body;
    int sentiment = 0;

    if (goalDifference > 0) {
        title = home + (useSupera ? " supera " : " vence ") + away + " por " +
                std::to_string(homeGoals) + " a " + std::to_string(awayGoals);
        body = "A vitória por " + std::to_string(goalDifference) +
               (goalDifference == 1 ? " gol" : " gols") + " destaca o desempenho do " + home + ".";
        sentiment = std::min(60, 30 + goalDifference * 10);
    } else if (goalDifference < 0) {
        title = away + " vence " + home + " por " + std::to_string(awayGoals) + " a " +
                std::to_string(homeGoals);
        body = "A derrota por " + std::to_string(-goalDifference) +
               (goalDifference == -1 ? " gol" : " gols") + " aumenta a pressão sobre o " + home +
               ".";
        sentiment = std::max(-60, -30 + goalDifference * 10);
    } else {
        title = home + " empata com " + away + ": " + std::to_string(homeGoals) + " a " +
                std::to_string(awayGoals);
        body = "O empate deixa a disputa pela competição ainda aberta.";
        sentiment = -5;
    }

    if (userClubInvolved) {
        boardConfidenceDelta_ = std::clamp(boardConfidenceDelta_ + (sentiment / 5), -100, 100);
    }

    rngState_ = random.state;
    addHeadline({std::move(title), std::move(body), 0, sentiment, userClubInvolved});
}

void MediaSystem::reportTransfer(const std::string& playerName,
                                 const std::string& fromClub,
                                 const std::string& toClub,
                                 long fee) {
    const std::string player = playerName.empty() ? "Um jogador" : playerName;
    const std::string from = fromClub.empty() ? "clube anterior" : fromClub;
    const std::string to = toClub.empty() ? "novo clube" : toClub;
    const int sentiment = fee >= 1000000 ? 20 : (fee > 0 ? 8 : 0);
    Rng random(rngState_);
    const bool useNegociacao = random.range(0, 1) == 0;

    rngState_ = random.state;
    addHeadline({player + " transferido de " + from + " para " + to,
                 useNegociacao ? "A negociação foi concluída por " + money(fee) + "."
                               : "O negócio foi acertado por " + money(fee) + ".",
                 0, sentiment, false});
}

void MediaSystem::reportInjury(const std::string& playerName, int weeks) {
    const std::string player = playerName.empty() ? "Um jogador" : playerName;
    const int duration = std::max(1, weeks);
    const int sentiment = duration >= 8 ? -35 : (duration >= 4 ? -25 : -15);
    Rng random(rngState_);
    const bool useAusencia = random.range(0, 1) == 0;

    rngState_ = random.state;
    addHeadline({player + (useAusencia ? " será baixa por " : " sofre lesão e deve retornar em ") +
                     std::to_string(duration) + " semana(s)",
                 "O departamento médico acompanha o jogador e avaliará a recuperação.", 0,
                 sentiment, false});
}

std::vector<PressQuestion> MediaSystem::pressConferenceQuestions(int count) const {
    std::vector<PressQuestion> questions;
    if (count <= 0) {
        return questions;
    }

    count = std::min(count, 20);
    const std::string club = clubNames_.empty() ? "o clube" : clubNames_[0];
    Rng random(rngState_ ^ (static_cast<uint64_t>(count) * 0x9e3779b97f4a7c15ULL));
    const std::vector<std::string> topics = {
        "Desempenho", "Orçamento", "Elenco", "Resultados", "Rumores"};

    for (int index = 0; index < count; ++index) {
        const std::string& topic = topics[static_cast<std::size_t>(random.range(0, 4))];
        std::string question;
        if (topic == "Desempenho") {
            question = "Como você avalia o desempenho recente do " + club + "?";
        } else if (topic == "Orçamento") {
            question = "O orçamento do " + club + " será suficiente para competir na próxima temporada?";
        } else if (topic == "Elenco") {
            question = "O elenco do " + club + " tem qualidade suficiente para os objetivos da temporada?";
        } else if (topic == "Resultados") {
            question = "Que resultado o " + club + " deve buscar para cumprir as expectativas?";
        } else {
            question = "Há rumores sobre o futuro do " + club + " que você pode confirmar?";
        }
        questions.push_back({topic, std::move(question)});
    }
    return questions;
}

std::string MediaSystem::pressConferenceAnswer(const std::string& topic, int confidenceDelta) {
    const int effect = std::clamp(confidenceDelta, -100, 100);
    boardConfidenceDelta_ = std::clamp(boardConfidenceDelta_ + effect, -100, 100);

    const std::string normalizedTopic = topic.empty() ? "Desempenho" : topic;
    std::string answer;
    if (effect > 0) {
        answer = "No tema " + normalizedTopic +
                 ", a resposta tranquilizou a imprensa e a diretoria.";
    } else if (effect < 0) {
        answer = "No tema " + normalizedTopic +
                 ", a resposta gerou dúvidas e a diretoria ficou menos confiante.";
    } else {
        answer = "No tema " + normalizedTopic + ", a resposta manteve o clima neutro.";
    }
    return answer;
}

const std::vector<Headline>& MediaSystem::headlines() const {
    return headlines_;
}

int MediaSystem::sentiment() const {
    if (headlines_.empty()) {
        return 0;
    }
    long long total = 0;
    for (const Headline& headline : headlines_) {
        total += headline.sentiment;
    }
    const long long average = total / static_cast<long long>(headlines_.size());
    return static_cast<int>(std::clamp(average, -100ll, 100ll));
}

int MediaSystem::boardConfidenceDelta() const {
    return boardConfidenceDelta_;
}

std::vector<std::string> MediaSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Imprensa: " + std::to_string(headlines_.size()) + " manchete(s), sentimento " +
                    std::to_string(sentiment()));
    lines.push_back("Efeito na confiança da diretoria: " +
                    std::to_string(boardConfidenceDelta_));
    for (const Headline& headline : headlines_) {
        lines.push_back("[Dia " + std::to_string(headline.day) + " | sentimento " +
                        std::to_string(headline.sentiment) + "] " + headline.title + " — " +
                        headline.body);
    }
    return lines;
}

std::string MediaSystem::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader << '\n';
    output << "STATE|" << rngState_ << '|' << day_ << '|' << boardConfidenceDelta_ << '\n';
    for (const std::string& club : clubNames_) {
        output << "CLUB|" << escapeField(club) << '\n';
    }
    for (const Headline& headline : headlines_) {
        output << "HEADLINE|" << headline.day << '|' << headline.sentiment << '|'
               << (headline.aboutUser ? 1 : 0) << '|' << escapeField(headline.title) << '|'
               << escapeField(headline.body) << '\n';
    }
    return output.str();
}

MediaSystem MediaSystem::deserialize(const std::string& serialized) {
    MediaSystem system;
    std::istringstream input(serialized);
    std::string line;
    if (!std::getline(input, line)) {
        return system;
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (line != kSerializationHeader) {
        return system;
    }

    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) {
            continue;
        }
        if (fields[0] == "STATE" && fields.size() >= 4) {
            uint64_t rngState = 1;
            int day = 0;
            int confidenceDelta = 0;
            if (parseUint64(fields[1], rngState) && parseInt(fields[2], day) &&
                parseInt(fields[3], confidenceDelta)) {
                system.rngState_ = rngState;
                system.day_ = day;
                system.boardConfidenceDelta_ = std::clamp(confidenceDelta, -100, 100);
            }
        } else if (fields[0] == "CLUB" && fields.size() >= 2) {
            system.clubNames_.push_back(unescapeField(fields[1]));
        } else if (fields[0] == "HEADLINE" && fields.size() >= 6) {
            Headline headline;
            int aboutUser = 0;
            if (!parseInt(fields[1], headline.day) || !parseInt(fields[2], headline.sentiment) ||
                !parseInt(fields[3], aboutUser)) {
                continue;
            }
            headline.aboutUser = aboutUser != 0;
            headline.title = unescapeField(fields[4]);
            headline.body = unescapeField(fields[5]);
            system.headlines_.push_back(std::move(headline));
        }
    }
    return system;
}

} // namespace fcm
