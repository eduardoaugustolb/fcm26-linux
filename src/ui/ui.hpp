// Framework de apresentação (SDL2) do port FCM26.
//
// Só apresentação: as regras do jogo vivem em src/game.*. Os assets são os
// arquivos extraídos do jogo original (assets/extracted).

#pragma once

#include <SDL.h>
#include <SDL2/SDL_image.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "../game.hpp"

namespace fcm::ui {

struct Color {
    Uint8 r{}, g{}, b{};
};

// Design system: superfícies escuras graduais, um acento primário e estados
// semânticos discretos. Evite cores ad hoc nas telas; use estes tokens.
constexpr Color kBackground{12, 16, 24};
constexpr Color kSurface{23, 30, 42};
constexpr Color kSurfaceRaised{32, 41, 56};
constexpr Color kPanel{23, 30, 42};
constexpr Color kPanelAlt{32, 41, 56};
constexpr Color kPanelBorder{54, 66, 84};
constexpr Color kBar{18, 24, 34};
constexpr Color kText{232, 237, 244};
constexpr Color kTextDim{158, 170, 187};
constexpr Color kTextMuted{119, 132, 151};
constexpr Color kAccent{83, 151, 211};
constexpr Color kAccentSecondary{122, 96, 191};
constexpr Color kGood{91, 183, 128};
constexpr Color kWarning{222, 171, 71};
constexpr Color kBad{211, 94, 103};
constexpr Color kNeutral{116, 130, 149};
constexpr Color kButton{45, 93, 145};
constexpr Color kButtonHover{56, 113, 174};
constexpr Color kSelection{37, 62, 91};

constexpr int kWindowWidth = 1360;
constexpr int kWindowHeight = 820;
constexpr int kPanelMargin = 18;
constexpr int kTopBarHeight = 96;
constexpr int kBottomBarHeight = 76;

// Pasta dos assets extraídos do jogo original (override: FCM26_ASSETS).
std::filesystem::path assetRoot();
std::filesystem::path assetPath(const std::string& relative);
bool parseHexColor(const std::string& hex, Color& out);
std::string formatMoney(long value);

class Sprite {
public:
    ~Sprite();
    Sprite() = default;
    Sprite(const Sprite&) = delete;
    Sprite& operator=(const Sprite&) = delete;

    bool load(const std::string& relativePath, SDL_Renderer* renderer);
    bool ready() const { return texture_ != nullptr; }
    int width() const { return width_; }
    int height() const { return height_; }
    void draw(SDL_Renderer* renderer, int x, int y, int w, int h) const;

    Sprite(Sprite&& other) noexcept
        : texture_(other.texture_), width_(other.width_), height_(other.height_) {
        other.texture_ = nullptr;
    }
    Sprite& operator=(Sprite&& other) noexcept {
        if (this != &other) {
            if (texture_) SDL_DestroyTexture(texture_);
            texture_ = other.texture_;
            width_ = other.width_;
            height_ = other.height_;
            other.texture_ = nullptr;
        }
        return *this;
    }

private:
    SDL_Texture* texture_{nullptr};
    int width_{0};
    int height_{0};
};

// Reproduz os efeitos sonoros extraídos do jogo original (WAV PCM 16 bits).
// Sem SDL_mixer: o WAV é lido direto e tocado pelo SDL2.
class SoundPlayer {
public:
    ~SoundPlayer();
    SoundPlayer() = default;
    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    bool open();
    void play(const std::filesystem::path& file);

private:
    SDL_AudioDeviceID device_{0};
    SDL_AudioSpec format_{};
};

class Font {
public:
    ~Font();
    Font() = default;
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    // `relativeFont` vazio = fonte padrão do jogo (ARIAL.ttf).
    bool open(SDL_Renderer* renderer, int size, const std::string& relativeFont = {});
    SDL_Texture* get(const std::string& text);
    void draw(SDL_Renderer* renderer, const std::string& text, int x, int y, Color color,
              int size = 0);
    int width(const std::string& text, int size = 0);

private:
    SDL_Texture* render(const std::string& text);

    FT_Library library_{};
    FT_Face face_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    std::string path_;
    std::map<std::string, SDL_Texture*> cache_;
};

// Botão clicável produzido pelas telas durante o desenho.
struct UiButton {
    SDL_Rect rect{};
    std::string label;
    std::string action;   // "grant", "buy", "tab", "play", "cup", ...
    std::string argument; // sku do item, id do jogador, nome da aba...
    int playerId{-1};
    bool hovered{false};
};

enum class ButtonStyle { Primary, Secondary, Ghost };

enum class BadgeStyle { Neutral, Accent, Success, Warning, Danger };

// Contexto compartilhado entre o shell da aplicação e as telas.
class UiContext {
public:
    SDL_Renderer* renderer{nullptr};
    Font* font{nullptr};
    Font* fontBold{nullptr};
    SoundPlayer* sound{nullptr};
    fcm::Game* game{nullptr};

    std::vector<UiButton> buttons;
    std::map<std::string, int> scroll;
    std::map<std::string, int> selection;
    std::string status;
    std::string activeScreen; // id da tela ativa (nav inferior)
    bool portuguese{false};    // idioma corrente para rótulos estáticos legados
    int viewportWidth{kWindowWidth};
    int viewportHeight{kWindowHeight};
    float uiScale{1.0f};

    std::string localized(const std::string& value) const;
    int scaledSize(int size) const;
    void text(const std::string& value, int x, int y, Color color, int size = 0);
    void textBold(const std::string& value, int x, int y, Color color, int size = 0);
    void textRight(const std::string& value, int rightX, int y, Color color, int size = 0);
    int textWidth(const std::string& value, int size = 0);
    void panel(const SDL_Rect& rect, Color fill = kPanel, Color border = kPanelBorder);
    void card(const SDL_Rect& rect, bool raised = false);
    void button(const SDL_Rect& rect, const std::string& label, bool hovered, bool enabled = true,
                ButtonStyle style = ButtonStyle::Primary);
    void badge(const SDL_Rect& rect, const std::string& label, BadgeStyle style = BadgeStyle::Neutral);
    void progressBar(const SDL_Rect& rect, int value, Color fill = kAccent);
    void tableHeader(const SDL_Rect& rect, const std::string& label, int x,
                     bool numeric = false);
    void selectionBar(const SDL_Rect& rect);
    void scrollbar(const SDL_Rect& area, int offset, int total, int visible);
    void kitStrip(int x, int y, int w, int h, const std::array<std::string, 3>& colors);
    void sprite(const std::string& relativePath, int x, int y, int w, int h);
    bool spriteReady(const std::string& relativePath);

    int scrollOffset(const std::string& key) const;
    void setScrollOffset(const std::string& key, int value);
    int selected(const std::string& key) const;
    void setSelected(const std::string& key, int value);

    void addButton(const UiButton& button);
    void clearButtons();

private:
    std::map<std::string, Sprite> sprites_;
};

} // namespace fcm::ui
