// Tela MESSAGES do prefab Mailbox observado no Unity.
//
// Layout based em analysis/ui/screens/messages.json: cabeçalho MESSAGES,
// lista rolável à direita, detalhe à esquerda e ações de caixa de entrada no
// rodapé da lista. A lista combina a caixa de entrada real (não lidas,
// remetente, assunto e data), as manchetes da mídia e o diário semanal.
//
// O shell (sdl_main) só encaminha ações conhecidas; por isso os controles
// desta tela usam a ação "messageSelect" com argumentos codificados e o
// estado viaja pela seleção "messages".

#include "ui.hpp"

#include "../inbox.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace fcm::ui {
namespace shellvis {
void drawBackground(UiContext& ctx, const SDL_Rect& area);
void drawHeaderBand(UiContext& ctx, const SDL_Rect& rect);
} // namespace shellvis

namespace {

constexpr int kMsgCommandBase = 900000;
constexpr int kCmdClearRead = kMsgCommandBase + 1;
constexpr int kCmdCycleFilter = kMsgCommandBase + 2;
constexpr int kCmdToggleUnread = kMsgCommandBase + 3;
constexpr int kCmdScrollUp = kMsgCommandBase + 4;
constexpr int kCmdScrollDown = kMsgCommandBase + 5;

constexpr std::array<fcm::InboxCategory, 8> kInboxCategories{
    fcm::InboxCategory::Diretoria, fcm::InboxCategory::Olfato,   fcm::InboxCategory::Scouts,
    fcm::InboxCategory::Jogadores, fcm::InboxCategory::Fans,     fcm::InboxCategory::Mercado,
    fcm::InboxCategory::Staff,     fcm::InboxCategory::Sistema};

struct Message {
    std::string title;
    std::string body;
    std::string sender;
    std::string dateLabel;
    std::string category;
    uint32_t inboxId{0};
    bool unread{false};
    bool urgent{false};
};

std::string clubName(const fcm::Game& game, int index) {
    const auto& league = game.league();
    if (index < 0 || index >= static_cast<int>(league.size())) return {};
    return league[static_cast<std::size_t>(index)].name;
}

std::string joinLines(const std::vector<std::string>& lines) {
    std::string result;
    for (const std::string& line : lines) {
        if (line.empty()) continue;
        if (!result.empty()) result += "\n";
        result += line;
    }
    return result;
}

bool hoveredRect(int x, int y, const SDL_Rect& rect) {
    return x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h;
}

void addButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label,
               const std::string& action, const std::string& argument, bool hovered) {
    UiButton button;
    button.rect = rect;
    button.label = label;
    button.action = action;
    button.argument = argument;
    button.hovered = hovered;
    ctx.addButton(button);
}

void addCommandButton(UiContext& ctx, const SDL_Rect& rect, const std::string& label, int command,
                      bool hovered, bool enabled = true) {
    ctx.button(rect, label, hovered, enabled);
    if (enabled) addButton(ctx, rect, label, "messageSelect", std::to_string(command), hovered);
}

std::vector<Message> buildMessages(const fcm::Game& game, const fcm::InboxFilter& filter,
                                   bool includeMedia) {
    std::vector<Message> messages;

    // Caixa de entrada real: a fonte principal da tela.
    for (const fcm::InboxMessage& inboxMessage : game.inbox().messages(filter)) {
        Message message;
        message.inboxId = inboxMessage.id;
        message.title = inboxMessage.subject;
        message.body = inboxMessage.body;
        message.sender = inboxMessage.sender;
        message.dateLabel = "Dia " + std::to_string(inboxMessage.day) + " / Semana " +
                            std::to_string(inboxMessage.week);
        message.category = fcm::InboxSystem::categoryName(inboxMessage.category);
        message.unread = !inboxMessage.read;
        message.urgent = inboxMessage.urgent;
        messages.push_back(std::move(message));
    }

    if (!includeMedia) return messages;

    const std::string roundLabel = game.nextRoundLabel();
    const std::string roundDate = game.nextRoundDate();
    if (!roundLabel.empty()) {
        Message message;
        message.title = "Próximo jogo: " + roundLabel;
        message.body = roundDate;
        message.category = "Sistema";
        message.dateLabel = game.nextRoundDate();
        messages.push_back(std::move(message));
    }

    const std::vector<std::string> boardSummary = game.board().summary();
    if (!boardSummary.empty()) {
        Message message;
        message.title = "Director's targets updated";
        message.body = joinLines(boardSummary);
        message.category = "Diretoria";
        messages.push_back(std::move(message));
    }

    for (const fcm::Suspension& suspension : game.discipline().suspendedPlayers()) {
        Message message;
        message.title = "Player suspended";
        message.body = suspension.playerName + " - " +
                       std::to_string(suspension.matchesRemaining) +
                       (suspension.matchesRemaining == 1 ? " match remaining"
                                                        : " matches remaining");
        message.category = "Staff";
        messages.push_back(std::move(message));
    }

    // Manchetes reais da imprensa (geradas a partir dos resultados).
    const auto& headlines = game.media().headlines();
    for (std::size_t i = headlines.size(); i-- > 0 && messages.size() < 24; --i) {
        const fcm::Headline& headline = headlines[i];
        Message message;
        message.title = headline.title;
        message.body = headline.body;
        message.category = "Imprensa";
        messages.push_back(std::move(message));
    }

    for (const std::string& award : game.seasonAwards()) {
        Message message;
        message.title = "Season award";
        message.body = award;
        message.category = "Sistema";
        messages.push_back(std::move(message));
    }

    const fcm::MatchReport& result = game.lastResult();
    if (result.home >= 0 && result.away >= 0) {
        Message message;
        message.title = "Last result";
        message.body = clubName(game, result.home) + " " + std::to_string(result.homeGoals) +
                       " - " + std::to_string(result.awayGoals) + " " +
                       clubName(game, result.away);
        message.category = "Sistema";
        messages.push_back(std::move(message));
    }

    return messages;
}

void drawWrapped(UiContext& ctx, const std::string& text, const SDL_Rect& rect, Color color,
                 int size, int maxLines) {
    int y = rect.y;
    int lines = 0;
    std::size_t pos = 0;
    while (pos < text.size() && lines < maxLines) {
        const std::size_t newline = text.find('\n', pos);
        const std::size_t end = newline == std::string::npos ? text.size() : newline;
        const std::string source = text.substr(pos, end - pos);
        pos = end;

        std::string line;
        std::size_t wordPos = 0;
        while (wordPos < source.size() && lines < maxLines) {
            const std::size_t space = source.find(' ', wordPos);
            const std::string word = source.substr(
                wordPos, space == std::string::npos ? std::string::npos : space - wordPos);
            if (!line.empty() && ctx.textWidth(line + " " + word, size) > rect.w) {
                ctx.text(line, rect.x, y, color, size);
                ++lines;
                y += size + 4;
                line.clear();
                if (lines >= maxLines) break;
            }
            if (!line.empty()) line += " ";
            line += word;
            if (space == std::string::npos) break;
            wordPos = space + 1;
        }
        if (!line.empty() && lines < maxLines) {
            ctx.text(line, rect.x, y, color, size);
            ++lines;
            y += size + 4;
        }
        if (newline == std::string::npos) break;
        pos = newline + 1;
    }
}

std::string clipToWidth(UiContext& ctx, const std::string& value, int maxWidth, int size) {
    if (ctx.textWidth(value, size) <= maxWidth) return value;
    std::string clipped = value;
    while (!clipped.empty() && ctx.textWidth(clipped + "…", size) > maxWidth) {
        clipped.pop_back();
    }
    return clipped + "…";
}

} // namespace

void drawMessagesScreen(UiContext& ctx, const SDL_Rect& area) {
    shellvis::drawBackground(ctx, area);
    const fcm::Game& game = *ctx.game;

    int mouseX = 0;
    int mouseY = 0;
    SDL_GetMouseState(&mouseX, &mouseY);

    // Dimensões observadas no prefab: painéis de aproximadamente 245 px,
    // cabeçalho de 194x40 e rodapé de 80 px. O conjunto fica centralizado.
    constexpr int detailWidth = 249;
    constexpr int listWidth = 245;
    constexpr int columnGap = 10;
    constexpr int headerWidth = 194;
    constexpr int headerHeight = 40;
    constexpr int footerHeight = 80;
    const int groupWidth = detailWidth + columnGap + listWidth;
    const int groupX = area.x + (area.w - groupWidth) / 2;
    const int headerY = area.y + 6;
    const int bodyY = headerY + headerHeight + 8;
    const int bodyHeight = std::max(120, area.y + area.h - bodyY - footerHeight - 12);

    const SDL_Rect detailRect{groupX, bodyY, detailWidth, bodyHeight};
    const SDL_Rect listRect{groupX + detailWidth + columnGap, bodyY, listWidth,
                            bodyHeight - footerHeight};

    Color detailColor{233, 231, 217};
    parseHexColor("#E9E7D9", detailColor);

    // Cartões translúcidos observados no prefab.
    if (ctx.spriteReady("sprites/WhiteCard_Transparent90_.png")) {
        ctx.sprite("sprites/WhiteCard_Transparent90_.png", detailRect.x, detailRect.y,
                   detailRect.w, detailRect.h);
    } else {
        ctx.panel(detailRect, detailColor, kPanelBorder);
    }
    if (ctx.spriteReady("sprites/WhiteCard_Transparent20_.png")) {
        ctx.sprite("sprites/WhiteCard_Transparent20_.png", listRect.x, listRect.y, listRect.w,
                   listRect.h);
    } else {
        ctx.panel(listRect, kPanel, kPanelBorder);
    }

    // O cabeçalho fica sobre a coluna da lista, como no Mailbox original.
    const SDL_Rect headerRect{listRect.x + (listRect.w - headerWidth) / 2, headerY, headerWidth,
                              headerHeight};
    shellvis::drawHeaderBand(ctx, headerRect);
    ctx.textBold("MESSAGES", headerRect.x + (headerRect.w - ctx.textWidth("MESSAGES", 24)) / 2,
                 headerRect.y + (headerRect.h - 26) / 2, kText, 24);

    // Estado do filtro (categoria e "somente não lidas") e comandos do rodapé.
    // O indice da categoria fica deslocado em +1 para que 0 signifique
    // "todas as categorias" (valor padrao de uma selecao ausente).
    int filterIndex = ctx.selected("messages.filter") - 1;
    if (filterIndex < -1 || filterIndex >= static_cast<int>(kInboxCategories.size())) filterIndex = -1;
    bool unreadOnly = ctx.selected("messages.unread") != 0;

    int rawSelection = ctx.selected("messages");
    if (ctx.selected("messages.ready") == 0) {
        // Primeira passagem pela tela: ainda nao existe mensagem selecionada.
        rawSelection = -1;
        ctx.setSelected("messages.ready", 1);
    }
    if (rawSelection >= kMsgCommandBase) {
        const int command = rawSelection;
        rawSelection = -1;
        ctx.setSelected("messages.processed", 0);
        if (command == kCmdClearRead) {
            const_cast<fcm::InboxSystem&>(ctx.game->inbox()).markAllRead();
            ctx.status = "Todas as mensagens foram marcadas como lidas.";
        } else if (command == kCmdCycleFilter) {
            filterIndex = filterIndex + 1;
            if (filterIndex >= static_cast<int>(kInboxCategories.size())) filterIndex = -1;
            ctx.setSelected("messages.filter", filterIndex + 1);
            ctx.status = filterIndex < 0 ? "Filtro: todas as categorias."
                                         : std::string("Filtro: ") +
                                               fcm::InboxSystem::categoryName(
                                                   kInboxCategories[static_cast<std::size_t>(filterIndex)]);
        } else if (command == kCmdToggleUnread) {
            unreadOnly = !unreadOnly;
            ctx.setSelected("messages.unread", unreadOnly ? 1 : 0);
            ctx.status = unreadOnly ? "Mostrando apenas mensagens não lidas."
                                    : "Mostrando todas as mensagens.";
        } else if (command == kCmdScrollUp) {
            ctx.setScrollOffset("messages", std::max(0, ctx.scrollOffset("messages") - 1));
        } else if (command == kCmdScrollDown) {
            ctx.setScrollOffset("messages", ctx.scrollOffset("messages") + 1);
        }
    }

    fcm::InboxFilter filter;
    filter.unreadOnly = unreadOnly;
    if (filterIndex >= 0) filter.category = kInboxCategories[static_cast<std::size_t>(filterIndex)];
    const bool includeMedia = filterIndex < 0 && !unreadOnly;
    const std::vector<Message> messages = buildMessages(game, filter, includeMedia);

    if (rawSelection < 0 || rawSelection >= static_cast<int>(messages.size())) {
        rawSelection = -1;
        ctx.setSelected("messages.processed", 0);
    }
    ctx.setSelected("messages", rawSelection);
    const int selectedIndex = rawSelection;

    // Interagir com uma mensagem da caixa de entrada a marca como lida.
    if (selectedIndex >= 0) {
        const int processed = ctx.selected("messages.processed") - 1;
        if (processed != selectedIndex) {
            ctx.setSelected("messages.processed", selectedIndex + 1);
            const Message& message = messages[static_cast<std::size_t>(selectedIndex)];
            if (message.inboxId != 0) {
                const_cast<fcm::InboxSystem&>(ctx.game->inbox()).markRead(message.inboxId);
            }
        }
    }

    // Lista de mensagens.
    const int rowHeight = 42;
    const int visibleRows = std::max(1, (listRect.h - 10) / rowHeight);
    const int maxOffset = std::max(0, static_cast<int>(messages.size()) - visibleRows);
    const int offset = std::clamp(ctx.scrollOffset("messages"), 0, maxOffset);
    ctx.setScrollOffset("messages", offset);

    int rowY = listRect.y + 5;
    for (int index = offset;
         index < static_cast<int>(messages.size()) && rowY + rowHeight <= listRect.y + listRect.h;
         ++index, rowY += rowHeight) {
        const Message& message = messages[static_cast<std::size_t>(index)];
        const SDL_Rect rowRect{listRect.x + 5, rowY, listRect.w - 10, rowHeight - 2};
        const bool hovered = hoveredRect(mouseX, mouseY, rowRect);
        if (index == selectedIndex) ctx.selectionBar(rowRect);
        else if (hovered) ctx.selectionBar(rowRect);

        const std::string marker = message.unread ? "● " : "";
        const std::string flag = message.urgent ? " !" : "";
        ctx.textBold(marker + clipToWidth(ctx, message.title, listRect.w - 40, 13) + flag,
                     rowRect.x + 7, rowRect.y + 3, message.unread ? kText : kTextDim, 13);
        const std::string meta = message.sender.empty()
                                     ? message.category
                                     : message.sender + (message.category.empty()
                                                             ? ""
                                                             : " · " + message.category);
        ctx.text(clipToWidth(ctx, meta + (message.dateLabel.empty() ? "" : " · " + message.dateLabel),
                             listRect.w - 20, 11),
                 rowRect.x + 7, rowRect.y + 19, kTextDim, 11);
        drawWrapped(ctx, message.body, SDL_Rect{rowRect.x + 7, rowRect.y + 31, rowRect.w - 14,
                                                rowHeight - 32},
                    kTextDim, 10, 1);
        addButton(ctx, rowRect, message.title, "messageSelect", std::to_string(index), hovered);
    }
    ctx.scrollbar(listRect, offset, static_cast<int>(messages.size()), visibleRows);

    // Conteúdo da mensagem selecionada e diário da semana.
    const int diaryReserve = 130;
    const int bodyArea = std::max(60, detailRect.h - 66 - diaryReserve);
    const int bodyLines = std::max(3, bodyArea / 17);
    const int diaryTop = detailRect.y + 62 + bodyLines * 17 + 4;

    if (selectedIndex >= 0) {
        const Message& message = messages[static_cast<std::size_t>(selectedIndex)];
        ctx.textBold(clipToWidth(ctx, message.title, detailRect.w - 24, 16), detailRect.x + 12,
                     detailRect.y + 12, kText, 16);
        std::string meta = message.sender;
        if (!message.category.empty()) meta += meta.empty() ? message.category : " · " + message.category;
        if (!message.dateLabel.empty()) meta += meta.empty() ? message.dateLabel : " · " + message.dateLabel;
        ctx.text(clipToWidth(ctx, meta, detailRect.w - 24, 11), detailRect.x + 12, detailRect.y + 34,
                 message.unread ? kAccent : kTextDim, 11);
        drawWrapped(ctx, message.body, SDL_Rect{detailRect.x + 12, detailRect.y + 52,
                                                detailRect.w - 24, bodyArea},
                    kTextDim, 13, bodyLines);
    } else {
        ctx.textBold("Selecione uma mensagem", detailRect.x + 12, detailRect.y + 12, kTextDim, 16);
        ctx.text("Use a lista ao lado para abrir uma mensagem da caixa de entrada.",
                 detailRect.x + 12, detailRect.y + 34, kTextDim, 11);
    }

    // Diário semanal do clube.
    const std::vector<fcm::DiaryEvent> diary = game.inbox().diary(0);
    ctx.textBold("DIÁRIO DA SEMANA", detailRect.x + 12, diaryTop, kAccent, 13);
    int diaryY = diaryTop + 20;
    for (const fcm::DiaryEvent& event : diary) {
        if (diaryY + 26 > detailRect.y + detailRect.h - 6) break;
        const std::string title = "Dia " + std::to_string(event.day) + " · " + event.title +
                                  (event.urgent ? " !" : "");
        ctx.textBold(clipToWidth(ctx, title, detailRect.w - 24, 11), detailRect.x + 12, diaryY,
                     event.urgent ? kBad : kText, 11);
        ctx.text(clipToWidth(ctx, event.body, detailRect.w - 24, 10), detailRect.x + 12, diaryY + 13,
                 kTextDim, 10);
        diaryY += 26;
    }
    if (diary.empty()) {
        ctx.text("Nenhum evento registrado nesta semana.", detailRect.x + 12, diaryY, kTextDim, 11);
    }

    // Rodapé original da lista, com Square(7) e os controles da caixa de entrada.
    const SDL_Rect footerRect{listRect.x, listRect.y + listRect.h, listRect.w, footerHeight};
    if (ctx.spriteReady("sprites/Square_7_.png")) {
        ctx.sprite("sprites/Square_7_.png", footerRect.x, footerRect.y, footerRect.w,
                   footerRect.h);
    } else {
        ctx.panel(footerRect, kPanel, kPanelBorder);
    }

    const int unreadCount = game.inbox().unreadCount();
    const int urgentCount = game.inbox().urgentCount();
    const std::string filterLabel =
        filterIndex < 0 ? "FILTRO: TODAS"
                        : std::string("FILTRO: ") +
                              fcm::InboxSystem::categoryName(
                                  kInboxCategories[static_cast<std::size_t>(filterIndex)]);

    const SDL_Rect filterRect{footerRect.x + 18, footerRect.y + 6, 155, 26};
    addCommandButton(ctx, filterRect, filterLabel, kCmdCycleFilter,
                     hoveredRect(mouseX, mouseY, filterRect));

    const SDL_Rect upRect{footerRect.x + 178, footerRect.y + 6, 22, 26};
    addCommandButton(ctx, upRect, "^", kCmdScrollUp, hoveredRect(mouseX, mouseY, upRect),
                     offset > 0);

    const SDL_Rect downRect{footerRect.x + 205, footerRect.y + 6, 22, 26};
    addCommandButton(ctx, downRect, "v", kCmdScrollDown, hoveredRect(mouseX, mouseY, downRect),
                     offset < maxOffset);

    const std::string unreadLabel =
        unreadOnly ? "NÃO LIDAS: SIM" : "NÃO LIDAS (" + std::to_string(unreadCount) + ")";
    const SDL_Rect unreadRect{footerRect.x + 18, footerRect.y + 38, 90, 26};
    addCommandButton(ctx, unreadRect, unreadLabel, kCmdToggleUnread,
                     hoveredRect(mouseX, mouseY, unreadRect));

    const std::string clearLabel = urgentCount > 0 ? "LIMPAR MENSAGENS LIDAS !" : "LIMPAR MENSAGENS LIDAS";
    const SDL_Rect clearRect{footerRect.x + 112, footerRect.y + 38, 125, 26};
    addCommandButton(ctx, clearRect, clearLabel, kCmdClearRead,
                     hoveredRect(mouseX, mouseY, clearRect), unreadCount > 0);
}

} // namespace fcm::ui
