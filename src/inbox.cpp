#include "inbox.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fcm {

namespace {

constexpr const char* kSerializationHeader = "FCM26_INBOX_V1";
constexpr std::size_t kCategoryCount = 8;

const char* const kCategoryNames[kCategoryCount] = {
    "Diretoria", "Olfato/Jornal", "Scouts", "Jogadores", "Fans", "Mercado", "Staff", "Sistema"};

const char* const kActionNames[] = {"Nenhuma", "Responder", "IrParaTela"};

std::string escapeField(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const char character : value) {
        switch (character) {
        case '\\': escaped += "\\\\"; break;
        case '|': escaped += "\\p"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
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
        case 't': result.push_back('\t'); break;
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

bool parseUint32(std::string_view text, uint32_t& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parseUint64(std::string_view text, uint64_t& value) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parseBool(std::string_view text, bool& value) {
    if (text == "0") {
        value = false;
        return true;
    }
    if (text == "1") {
        value = true;
        return true;
    }
    return false;
}

std::string subjectWithReplyPrefix(const std::string& subject) {
    if (subject.rfind("Re:", 0) == 0) {
        return subject;
    }
    return "Re: " + subject;
}

} // namespace

uint32_t InboxSystem::Rng::next() {
    state ^= state >> 12;
    state ^= state << 25;
    state ^= state >> 27;
    state *= 2685821657736338717ULL;
    return static_cast<uint32_t>(state >> 32);
}

int InboxSystem::Rng::range(int low, int high) {
    if (high <= low) {
        return low;
    }
    const uint32_t span = static_cast<uint32_t>(high - low) + 1u;
    return low + static_cast<int>(next() % span);
}

void InboxSystem::initialize(uint32_t seed) {
    messages_.clear();
    events_.clear();
    seed_ = seed != 0 ? seed : 1;
    rng_.state = 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(seed_) * 0xbf58476d1ce4e5b9ULL);
    if (rng_.state == 0) {
        rng_.state = 1;
    }
    rng_.next();
    nextMessageId_ = 1;
    nextEventId_ = 1;
    currentDay_ = 1;
    currentWeek_ = 1;
}

void InboxSystem::setDate(int day, int week) {
    currentDay_ = std::max(1, day);
    currentWeek_ = std::max(1, week);
}

void InboxSystem::advanceDay(int days) {
    currentDay_ = std::max(1, currentDay_ + std::max(0, days));
}

void InboxSystem::advanceWeek(int weeks) {
    currentWeek_ = std::max(1, currentWeek_ + std::max(0, weeks));
}

int InboxSystem::currentDay() const {
    return currentDay_;
}

int InboxSystem::currentWeek() const {
    return currentWeek_;
}

uint32_t InboxSystem::send(const std::string& sender,
                            InboxCategory category,
                            const std::string& subject,
                            const std::string& body,
                            bool urgent,
                            InboxAction actionType,
                            const std::string& actionTarget,
                            uint32_t replyTo) {
    if (sender.empty() || subject.empty()) {
        return 0;
    }
    if (nextMessageId_ == 0) {
        return 0;
    }

    InboxMessage message;
    message.id = nextMessageId_++;
    message.sender = sender;
    message.category = category;
    message.subject = subject;
    message.body = body;
    message.day = currentDay_;
    message.week = currentWeek_;
    message.read = false;
    message.urgent = urgent;
    message.priority = urgent ? 2 : rng_.range(0, 1);
    message.actionType = actionType;
    message.actionTarget = actionTarget;
    message.replyTo = replyTo != 0 ? threadRoot(replyTo) : 0;
    messages_.push_back(std::move(message));
    return messages_.back().id;
}

bool InboxSystem::markRead(uint32_t id) {
    for (InboxMessage& message : messages_) {
        if (message.id != id) {
            continue;
        }
        message.read = true;
        return true;
    }
    return false;
}

int InboxSystem::markAllRead() {
    int marked = 0;
    for (InboxMessage& message : messages_) {
        if (message.read) {
            continue;
        }
        message.read = true;
        ++marked;
    }
    return marked;
}

int InboxSystem::unreadCount() const {
    int count = 0;
    for (const InboxMessage& message : messages_) {
        if (!message.read) {
            ++count;
        }
    }
    return count;
}

int InboxSystem::unreadCount(InboxCategory category) const {
    int count = 0;
    for (const InboxMessage& message : messages_) {
        if (!message.read && message.category == category) {
            ++count;
        }
    }
    return count;
}

int InboxSystem::urgentCount() const {
    int count = 0;
    for (const InboxMessage& message : messages_) {
        if (!message.read && message.urgent) {
            ++count;
        }
    }
    return count;
}

std::vector<InboxMessage> InboxSystem::messages(const InboxFilter& filter) const {
    std::vector<InboxMessage> result;
    for (const InboxMessage& message : messages_) {
        if (filter.unreadOnly && message.read) {
            continue;
        }
        if (filter.urgentOnly && !message.urgent) {
            continue;
        }
        if (filter.category.has_value() && message.category != *filter.category) {
            continue;
        }
        if (filter.week >= 0 && message.week != filter.week) {
            continue;
        }
        result.push_back(message);
    }
    std::sort(result.begin(), result.end(),
              [](const InboxMessage& left, const InboxMessage& right) {
                  if (left.urgent != right.urgent) {
                      return left.urgent;
                  }
                  return left.id > right.id;
              });
    return result;
}

std::vector<InboxMessage> InboxSystem::thread(uint32_t id) const {
    const InboxMessage* root = findMessage(id);
    if (root == nullptr) {
        return {};
    }
    const uint32_t rootId = threadRoot(id);

    std::vector<InboxMessage> result;
    for (const InboxMessage& message : messages_) {
        if (message.id == rootId || message.replyTo == rootId) {
            result.push_back(message);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const InboxMessage& left, const InboxMessage& right) {
                  return left.id < right.id;
              });
    return result;
}

uint32_t InboxSystem::reply(uint32_t id, const std::string& text) {
    const InboxMessage* original = findMessage(id);
    if (original == nullptr || text.empty()) {
        return 0;
    }

    InboxMessage response;
    response.id = nextMessageId_++;
    response.sender = "Voce";
    response.category = original->category;
    response.subject = subjectWithReplyPrefix(original->subject);
    response.body = text;
    response.day = currentDay_;
    response.week = currentWeek_;
    response.read = true;
    response.urgent = false;
    response.priority = 0;
    response.actionType = InboxAction::Nenhuma;
    response.replyTo = threadRoot(id);
    messages_.push_back(std::move(response));

    markRead(id);
    return messages_.back().id;
}

uint32_t InboxSystem::logEvent(InboxCategory category,
                                const std::string& title,
                                const std::string& body,
                                bool urgent) {
    return logEventOn(currentDay_, currentWeek_, category, title, body, urgent);
}

uint32_t InboxSystem::logEventOn(int day,
                                  int week,
                                  InboxCategory category,
                                  const std::string& title,
                                  const std::string& body,
                                  bool urgent) {
    if (title.empty() || nextEventId_ == 0) {
        return 0;
    }

    DiaryEvent event;
    event.id = nextEventId_++;
    event.day = std::max(1, day);
    event.week = std::max(1, week);
    event.category = category;
    event.title = title;
    event.body = body;
    event.urgent = urgent;
    events_.push_back(std::move(event));
    return events_.back().id;
}

uint32_t InboxSystem::logMatchResult(const std::string& text) {
    return logEvent(InboxCategory::Sistema, "Resultado da partida", text);
}

uint32_t InboxSystem::logTraining(const std::string& text) {
    return logEvent(InboxCategory::Staff, "Treino", text);
}

uint32_t InboxSystem::logInjuries(const std::string& text) {
    return logEvent(InboxCategory::Sistema, "Departamento medico", text);
}

uint32_t InboxSystem::logFinances(const std::string& text) {
    return logEvent(InboxCategory::Diretoria, "Financas", text);
}

uint32_t InboxSystem::logNews(const std::string& text) {
    return logEvent(InboxCategory::Olfato, "Noticias", text);
}

std::vector<DiaryEvent> InboxSystem::diary(int week) const {
    const int targetWeek = week > 0 ? week : currentWeek_;
    std::vector<DiaryEvent> result;
    for (const DiaryEvent& event : events_) {
        if (event.week == targetWeek) {
            result.push_back(event);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const DiaryEvent& left, const DiaryEvent& right) {
                  if (left.day != right.day) {
                      return left.day < right.day;
                  }
                  return left.id < right.id;
              });
    return result;
}

std::vector<DiaryEvent> InboxSystem::diaryEvents() const {
    return events_;
}

std::map<InboxCategory, int> InboxSystem::badges() const {
    std::map<InboxCategory, int> counts;
    for (InboxCategory category : {InboxCategory::Diretoria, InboxCategory::Olfato,
                                   InboxCategory::Scouts, InboxCategory::Jogadores,
                                   InboxCategory::Fans, InboxCategory::Mercado,
                                   InboxCategory::Staff, InboxCategory::Sistema}) {
        counts[category] = 0;
    }
    for (const InboxMessage& message : messages_) {
        if (message.read) {
            continue;
        }
        ++counts[message.category];
    }
    return counts;
}

int InboxSystem::badge(InboxCategory category) const {
    return unreadCount(category);
}

std::vector<std::string> InboxSystem::summary() const {
    std::vector<std::string> lines;
    lines.push_back("Caixa de entrada: " + std::to_string(messages_.size()) + " mensagem(ns), " +
                    std::to_string(unreadCount()) + " nao lida(s), " +
                    std::to_string(urgentCount()) + " urgente(s)");

    InboxFilter unreadFilter;
    unreadFilter.unreadOnly = true;
    const std::vector<InboxMessage> unread = messages(unreadFilter);
    for (const InboxMessage& message : unread) {
        lines.push_back("[Dia " + std::to_string(message.day) + " | Semana " +
                        std::to_string(message.week) + " | " + categoryName(message.category) +
                        (message.urgent ? " | URGENTE" : "") + "] " + message.subject + " - " +
                        message.sender);
    }

    const std::vector<DiaryEvent> events = diary(currentWeek_);
    lines.push_back("Diario da semana " + std::to_string(currentWeek_) + ": " +
                    std::to_string(events.size()) + " evento(s)");
    for (const DiaryEvent& event : events) {
        lines.push_back("[Dia " + std::to_string(event.day) + " | " + categoryName(event.category) +
                        (event.urgent ? " | URGENTE" : "") + "] " + event.title + " - " + event.body);
    }
    return lines;
}

std::string InboxSystem::serialize() const {
    std::ostringstream output;
    output << kSerializationHeader << '\n';
    output << "META|" << rng_.state << '|' << seed_ << '|' << currentDay_ << '|' << currentWeek_
           << '|' << nextMessageId_ << '|' << nextEventId_ << '\n';
    for (const InboxMessage& message : messages_) {
        output << "MESSAGE|" << message.id << '|' << escapeField(message.sender) << '|'
               << categoryName(message.category) << '|' << escapeField(message.subject) << '|'
               << escapeField(message.body) << '|' << message.day << '|' << message.week << '|'
               << (message.read ? 1 : 0) << '|' << (message.urgent ? 1 : 0) << '|'
               << message.priority << '|' << actionName(message.actionType) << '|'
               << escapeField(message.actionTarget) << '|' << message.replyTo << '\n';
    }
    for (const DiaryEvent& event : events_) {
        output << "EVENT|" << event.id << '|' << event.day << '|' << event.week << '|'
               << categoryName(event.category) << '|' << escapeField(event.title) << '|'
               << escapeField(event.body) << '|' << (event.urgent ? 1 : 0) << '\n';
    }
    return output.str();
}

InboxSystem InboxSystem::deserialize(const std::string& serialized) {
    InboxSystem system;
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

    bool sawMeta = false;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::vector<std::string> fields = splitFields(line);
        if (fields.empty()) {
            continue;
        }
        if (fields[0] == "META") {
            if (fields.size() != 7) {
                return InboxSystem{};
            }
            uint64_t rngState = 0;
            uint32_t seed = 0;
            int day = 0;
            int week = 0;
            uint32_t nextMessageId = 0;
            uint32_t nextEventId = 0;
            if (!parseUint64(fields[1], rngState) || !parseUint32(fields[2], seed) ||
                !parseInt(fields[3], day) || !parseInt(fields[4], week) ||
                !parseUint32(fields[5], nextMessageId) || !parseUint32(fields[6], nextEventId)) {
                return InboxSystem{};
            }
            system.rng_.state = rngState == 0 ? 1 : rngState;
            system.seed_ = seed;
            system.currentDay_ = std::max(1, day);
            system.currentWeek_ = std::max(1, week);
            system.nextMessageId_ = nextMessageId == 0 ? 1 : nextMessageId;
            system.nextEventId_ = nextEventId == 0 ? 1 : nextEventId;
            sawMeta = true;
        } else if (fields[0] == "MESSAGE") {
            if (fields.size() != 14) {
                return InboxSystem{};
            }
            InboxMessage message;
            bool read = false;
            bool urgent = false;
            if (!parseUint32(fields[1], message.id) || !parseInt(fields[6], message.day) ||
                !parseInt(fields[7], message.week) || !parseBool(fields[8], read) ||
                !parseBool(fields[9], urgent) || !parseInt(fields[10], message.priority) ||
                !parseUint32(fields[13], message.replyTo)) {
                return InboxSystem{};
            }
            if (!categoryFromName(fields[3], message.category) ||
                !actionFromName(fields[11], message.actionType)) {
                return InboxSystem{};
            }
            message.sender = unescapeField(fields[2]);
            message.subject = unescapeField(fields[4]);
            message.body = unescapeField(fields[5]);
            message.read = read;
            message.urgent = urgent;
            message.priority = std::clamp(message.priority, 0, 2);
            message.actionTarget = unescapeField(fields[12]);
            system.messages_.push_back(std::move(message));
        } else if (fields[0] == "EVENT") {
            if (fields.size() != 8) {
                return InboxSystem{};
            }
            DiaryEvent event;
            bool urgent = false;
            if (!parseUint32(fields[1], event.id) || !parseInt(fields[2], event.day) ||
                !parseInt(fields[3], event.week) || !parseBool(fields[7], urgent)) {
                return InboxSystem{};
            }
            if (!categoryFromName(fields[4], event.category)) {
                return InboxSystem{};
            }
            event.title = unescapeField(fields[5]);
            event.body = unescapeField(fields[6]);
            event.urgent = urgent;
            system.events_.push_back(std::move(event));
        } else {
            return InboxSystem{};
        }
    }
    if (!sawMeta) {
        return InboxSystem{};
    }
    return system;
}

const char* InboxSystem::categoryName(InboxCategory category) {
    const auto index = static_cast<std::size_t>(category);
    if (index >= kCategoryCount) {
        return kCategoryNames[static_cast<std::size_t>(InboxCategory::Sistema)];
    }
    return kCategoryNames[index];
}

bool InboxSystem::categoryFromName(std::string_view name, InboxCategory& category) {
    for (std::size_t index = 0; index < kCategoryCount; ++index) {
        if (name == kCategoryNames[index]) {
            category = static_cast<InboxCategory>(index);
            return true;
        }
    }
    return false;
}

const char* InboxSystem::actionName(InboxAction action) {
    switch (action) {
    case InboxAction::Responder: return kActionNames[1];
    case InboxAction::IrParaTela: return kActionNames[2];
    case InboxAction::Nenhuma: break;
    }
    return kActionNames[0];
}

bool InboxSystem::actionFromName(std::string_view name, InboxAction& action) {
    if (name == kActionNames[0]) {
        action = InboxAction::Nenhuma;
        return true;
    }
    if (name == kActionNames[1]) {
        action = InboxAction::Responder;
        return true;
    }
    if (name == kActionNames[2]) {
        action = InboxAction::IrParaTela;
        return true;
    }
    return false;
}

const InboxMessage* InboxSystem::findMessage(uint32_t id) const {
    for (const InboxMessage& message : messages_) {
        if (message.id == id) {
            return &message;
        }
    }
    return nullptr;
}

uint32_t InboxSystem::threadRoot(uint32_t id) const {
    uint32_t current = id;
    for (std::size_t guard = 0; guard < messages_.size() + 1; ++guard) {
        const InboxMessage* message = findMessage(current);
        if (message == nullptr || message->replyTo == 0) {
            return current;
        }
        current = message->replyTo;
    }
    return current;
}

} // namespace fcm
