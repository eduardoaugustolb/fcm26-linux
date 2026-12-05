#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace fcm {

// Categorias usadas pela caixa de entrada e pelo diario do clube.
enum class InboxCategory {
    Diretoria,
    Olfato,
    Scouts,
    Jogadores,
    Fans,
    Mercado,
    Staff,
    Sistema
};

// Acao associada a uma mensagem. O destino textual da acao fica em
// InboxMessage::actionTarget (ex.: "finance", "transfer-offer", "injured-list").
enum class InboxAction {
    Nenhuma,
    Responder,
    IrParaTela
};

struct InboxMessage {
    uint32_t id{};
    std::string sender;
    InboxCategory category{InboxCategory::Sistema};
    std::string subject;
    std::string body;
    int day{};
    int week{};
    bool read{};
    bool urgent{};
    int priority{}; // 0 = normal, 1 = alta, 2 = maxima
    InboxAction actionType{InboxAction::Nenhuma};
    std::string actionTarget;
    uint32_t replyTo{}; // 0 = mensagem raiz de uma conversa
};

struct DiaryEvent {
    uint32_t id{};
    int day{};
    int week{};
    InboxCategory category{InboxCategory::Sistema};
    std::string title;
    std::string body;
    bool urgent{};
};

// Filtro opcional para inbox.messages(). Campos vazios/nao definidos nao
// restringem a consulta.
struct InboxFilter {
    bool unreadOnly{};
    bool urgentOnly{};
    std::optional<InboxCategory> category;
    int week{-1}; // -1 = qualquer semana
};

class InboxSystem {
public:
    // Atalhos textuais usuais para InboxMessage::actionTarget.
    static constexpr const char* kActionFinance = "finance";
    static constexpr const char* kActionTransferOffer = "transfer-offer";
    static constexpr const char* kActionInjuredList = "injured-list";
    static constexpr const char* kActionTraining = "training";
    static constexpr const char* kActionScouting = "scouting";
    static constexpr const char* kActionMatch = "match";
    static constexpr const char* kActionPress = "press";
    static constexpr const char* kActionDiary = "diary";

    void initialize(uint32_t seed);

    // Calendario local usado para datar mensagens e eventos do diario.
    void setDate(int day, int week);
    void advanceDay(int days = 1);
    void advanceWeek(int weeks = 1);
    int currentDay() const;
    int currentWeek() const;

    // Envia uma mensagem para a caixa de entrada local e devolve o id criado
    // (0 apenas se o remetente ou o assunto estiverem vazios).
    uint32_t send(const std::string& sender,
                  InboxCategory category,
                  const std::string& subject,
                  const std::string& body,
                  bool urgent = false,
                  InboxAction actionType = InboxAction::Nenhuma,
                  const std::string& actionTarget = "",
                  uint32_t replyTo = 0);

    bool markRead(uint32_t id);
    int markAllRead();
    int unreadCount() const;
    int unreadCount(InboxCategory category) const;
    int urgentCount() const;

    std::vector<InboxMessage> messages(const InboxFilter& filter = InboxFilter{}) const;
    std::vector<InboxMessage> thread(uint32_t id) const;

    // Responde a uma mensagem e cria uma nova mensagem encadeada. Devolve o id
    // da resposta (0 se a mensagem original nao existir ou o texto for vazio).
    uint32_t reply(uint32_t id, const std::string& text);

    // Registro de eventos automaticos do diario do clube.
    uint32_t logEvent(InboxCategory category,
                      const std::string& title,
                      const std::string& body,
                      bool urgent = false);
    uint32_t logEventOn(int day,
                        int week,
                        InboxCategory category,
                        const std::string& title,
                        const std::string& body,
                        bool urgent = false);
    uint32_t logMatchResult(const std::string& text);
    uint32_t logTraining(const std::string& text);
    uint32_t logInjuries(const std::string& text);
    uint32_t logFinances(const std::string& text);
    uint32_t logNews(const std::string& text);

    // Semana <= 0 consulta a semana corrente.
    std::vector<DiaryEvent> diary(int week = 0) const;
    std::vector<DiaryEvent> diaryEvents() const;

    // Contadores de mensagens nao lidas por categoria (badges da interface).
    std::map<InboxCategory, int> badges() const;
    int badge(InboxCategory category) const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static InboxSystem deserialize(const std::string& serialized);

    static const char* categoryName(InboxCategory category);
    static bool categoryFromName(std::string_view name, InboxCategory& category);
    static const char* actionName(InboxAction action);
    static bool actionFromName(std::string_view name, InboxAction& action);

private:
    struct Rng {
        uint64_t state{1};
        uint32_t next();
        int range(int low, int high);
    };

    std::vector<InboxMessage> messages_;
    std::vector<DiaryEvent> events_;
    Rng rng_;
    uint32_t seed_{1};
    uint32_t nextMessageId_{1};
    uint32_t nextEventId_{1};
    int currentDay_{1};
    int currentWeek_{1};

    const InboxMessage* findMessage(uint32_t id) const;
    uint32_t threadRoot(uint32_t id) const;
};

} // namespace fcm
