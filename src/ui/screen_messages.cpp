// Tela MESSAGES do prefab Mailbox observado no Unity.
//
// Layout based em analysis/ui/screens/messages.json: cabeçalho MESSAGES,
// lista rolável à direita, detalhe à esquerda e ação CLEAR READ MESSAGES no
// rodapé da lista. As mensagens são derivadas do estado real da carreira.

#include "ui.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace fcm::ui {

namespace {

struct Message {
    std::string title;
    std::string body;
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

std::vector<Message> buildMessages(const fcm::Game& game) {
    std::vector<Message> messages;

    const std::string roundLabel = game.nextRoundLabel();
    const std::string roundDate = game.nextRoundDate();
    if (!roundLabel.empty()) {
        Message message;
        message.title = "Next fixture: " + roundLabel;
        message.body = roundDate;
        messages.push_back(std::move(message));
    }

    const std::vector<std::string> boardSummary = game.board().summary();
    if (!boardSummary.empty()) {
        Message message;
        message.title = "Director's targets updated";
        message.body = joinLines(boardSummary);
        messages.push_back(std::move(message));
    }

    for (const fcm::Suspension& suspension : game.discipline().suspendedPlayers()) {
        Message message;
        message.title = "Player suspended";
        message.body = suspension.playerName + " - " +
                       std::to_string(suspension.matchesRemaining) +
                       (suspension.matchesRemaining == 1 ? " match remaining"
                                                        : " matches remaining");
        messages.push_back(std::move(message));
    }

    // Manchetes reais da imprensa (geradas a partir dos resultados).
    const auto& headlines = game.media().headlines();
    for (std::size_t i = headlines.size(); i-- > 0 && messages.size() < 12; --i) {
        const fcm::Headline& headline = headlines[i];
        Message message;
        message.title = headline.title;
        message.body = headline.body;
        messages.push_back(std::move(message));
    }

    for (const std::string& award : game.seasonAwards()) {
        Message message;
        message.title = "Season award";
        message.body = award;
        messages.push_back(std::move(message));
    }

    const fcm::MatchReport& result = game.lastResult();
    if (result.home >= 0 && result.away >= 0) {
        Message message;
        message.title = "Last result";
        message.body = clubName(game, result.home) + " " + std::to_string(result.homeGoals) +
                       " - " + std::to_string(result.awayGoals) + " " +
                       clubName(game, result.away);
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

} // namespace

void drawMessagesScreen(UiContext& ctx, const SDL_Rect& area) {
    const fcm::Game& game = *ctx.game;
    const std::vector<Message> messages = buildMessages(game);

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

    Color headerColor{226, 206, 150};
    Color detailColor{233, 231, 217};
    parseHexColor("#E2CE96", headerColor);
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
    if (ctx.spriteReady("sprites/gradsquarebot-top.png")) {
        ctx.sprite("sprites/gradsquarebot-top.png", headerRect.x, headerRect.y, headerRect.w,
                   headerRect.h);
    } else {
        ctx.panel(headerRect, headerColor, kPanelBorder);
    }
    ctx.textBold("MESSAGES", headerRect.x + (headerRect.w - ctx.textWidth("MESSAGES", 24)) / 2,
                 headerRect.y + (headerRect.h - 26) / 2, kText, 24);

    const int selectedIndex = messages.empty()
                                  ? -1
                                  : std::clamp(ctx.selected("messages"), 0,
                                               static_cast<int>(messages.size()) - 1);
    if (!messages.empty()) ctx.setSelected("messages", selectedIndex);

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

        ctx.textBold(message.title, rowRect.x + 7, rowRect.y + 3, kText, 13);
        drawWrapped(ctx, message.body, SDL_Rect{rowRect.x + 7, rowRect.y + 20, rowRect.w - 14,
                                                rowHeight - 21},
                    kTextDim, 11, 2);
        addButton(ctx, rowRect, message.title, "messageSelect", std::to_string(index), hovered);
    }
    ctx.scrollbar(listRect, offset, static_cast<int>(messages.size()), visibleRows);

    // Conteúdo da mensagem selecionada.
    if (selectedIndex >= 0) {
        const Message& message = messages[static_cast<std::size_t>(selectedIndex)];
        ctx.textBold(message.title, detailRect.x + 12, detailRect.y + 12, kText, 16);
        drawWrapped(ctx, message.body, SDL_Rect{detailRect.x + 12, detailRect.y + 42,
                                                detailRect.w - 24, detailRect.h - 54},
                    kTextDim, 13, 14);
    } else {
        ctx.textBold("No messages", detailRect.x + 12, detailRect.y + 12, kTextDim, 16);
    }

    // Rodapé original da lista, com Square(7) e CLEAR READ MESSAGES.
    const SDL_Rect footerRect{listRect.x, listRect.y + listRect.h, listRect.w, footerHeight};
    if (ctx.spriteReady("sprites/Square_7_.png")) {
        ctx.sprite("sprites/Square_7_.png", footerRect.x, footerRect.y, footerRect.w,
                   footerRect.h);
    } else {
        ctx.panel(footerRect, kPanel, kPanelBorder);
    }

    const SDL_Rect clearRect{footerRect.x + 18, footerRect.y + 6, footerRect.w - 36,
                             footerRect.h - 12};
    const bool clearHovered = hoveredRect(mouseX, mouseY, clearRect);
    ctx.button(clearRect, "CLEAR READ MESSAGES", clearHovered, !messages.empty());
    if (!messages.empty()) {
        addButton(ctx, clearRect, "CLEAR READ MESSAGES", "messagesClear", {}, clearHovered);
    }
}

} // namespace fcm::ui
