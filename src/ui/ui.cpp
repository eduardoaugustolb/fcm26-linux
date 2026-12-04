#include "ui.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <utility>

namespace fcm::ui {

namespace fs = std::filesystem;

fs::path assetRoot() {
    if (const char* env = std::getenv("FCM26_ASSETS")) {
        const fs::path custom(env);
        if (fs::exists(custom)) return custom;
    }
    const fs::path candidates[] = {"assets/extracted", "../assets/extracted",
                                   "/usr/share/fcm26/assets"};
    for (const fs::path& candidate : candidates) {
        std::error_code ec;
        if (fs::exists(candidate, ec)) return candidate;
    }
    return {};
}

fs::path assetPath(const std::string& relative) {
    const fs::path root = assetRoot();
    if (root.empty()) return {};
    return root / relative;
}

bool parseHexColor(const std::string& hex, Color& out) {
    if (hex.size() != 6) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    int digits[6];
    for (int i = 0; i < 6; ++i) {
        digits[i] = nibble(hex[static_cast<std::size_t>(i)]);
        if (digits[i] < 0) return false;
    }
    out.r = static_cast<Uint8>(digits[0] * 16 + digits[1]);
    out.g = static_cast<Uint8>(digits[2] * 16 + digits[3]);
    out.b = static_cast<Uint8>(digits[4] * 16 + digits[5]);
    return true;
}

std::string formatMoney(long value) {
    std::string digits = std::to_string(value < 0 ? -value : value);
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.push_back('.');
        out.push_back(*it);
        ++count;
    }
    if (value < 0) out.push_back('-');
    std::reverse(out.begin(), out.end());
    return out;
}

Sprite::~Sprite() {
    if (texture_) SDL_DestroyTexture(texture_);
}

bool Sprite::load(const std::string& relativePath, SDL_Renderer* renderer) {
    const fs::path path = assetPath(relativePath);
    if (path.empty()) return false;
    SDL_Surface* surface = IMG_Load(path.string().c_str());
    if (!surface) return false;
    texture_ = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    if (!texture_) return false;
    SDL_QueryTexture(texture_, nullptr, nullptr, &width_, &height_);
    return true;
}

void Sprite::draw(SDL_Renderer* renderer, int x, int y, int w, int h) const {
    if (!texture_) return;
    SDL_Rect dst{x, y, w > 0 ? w : width_, h > 0 ? h : height_};
    SDL_RenderCopy(renderer, texture_, nullptr, &dst);
}

SoundPlayer::~SoundPlayer() {
    SDL_CloseAudioDevice(device_);
}

bool SoundPlayer::open() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    SDL_AudioSpec want{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (device_ == 0) return false;
    SDL_PauseAudioDevice(device_, 0);
    return true;
}

void SoundPlayer::play(const std::string& relativePath) {
    if (device_ == 0) return;
    const fs::path path = assetPath(relativePath);
    if (path.empty()) return;
    std::ifstream in(path, std::ios::binary);
    if (!in) return;
    std::string header(44, '\0');
    in.read(header.data(), static_cast<std::streamsize>(header.size()));
    if (header.compare(0, 4, "RIFF") != 0 || header.compare(8, 4, "WAVE") != 0) return;
    const uint32_t dataSize = readLe32(header.data() + 40);
    std::string pcm(dataSize, '\0');
    in.read(pcm.data(), static_cast<std::streamsize>(pcm.size()));
    SDL_LockAudioDevice(device_);
    SDL_ClearQueuedAudio(device_);
    SDL_QueueAudio(device_, pcm.data(), static_cast<uint32_t>(pcm.size()));
    SDL_UnlockAudioDevice(device_);
}

uint32_t SoundPlayer::readLe32(const char* data) {
    return static_cast<uint32_t>(static_cast<unsigned char>(data[0])) |
           (static_cast<uint32_t>(static_cast<unsigned char>(data[1])) << 8) |
           (static_cast<uint32_t>(static_cast<unsigned char>(data[2])) << 16) |
           (static_cast<uint32_t>(static_cast<unsigned char>(data[3])) << 24);
}

Font::~Font() {
    for (auto& [key, texture] : cache_) SDL_DestroyTexture(texture);
    if (face_) FT_Done_Face(face_);
    if (library_) FT_Done_FreeType(library_);
}

bool Font::open(SDL_Renderer* renderer, int size, const std::string& relativeFont) {
    if (!library_ && FT_Init_FreeType(&library_) != 0) return false;
    renderer_ = renderer;

    std::vector<std::string> paths;
    if (!relativeFont.empty()) {
        const fs::path gameFont = assetPath(relativeFont);
        if (!gameFont.empty()) paths.push_back(gameFont.string());
    } else {
        // As fontes originais do jogo têm prioridade: é o typeface real do FCM26.
        const fs::path gameFont = assetPath("fonts/ARIAL.ttf");
        if (!gameFont.empty()) paths.push_back(gameFont.string());
        const char* candidates[] = {
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
        };
        for (const char* path : candidates) paths.push_back(path);
    }
    for (const std::string& path : paths) {
        if (FT_New_Face(library_, path.c_str(), 0, &face_) == 0) {
            path_ = path;
            break;
        }
    }
    if (face_ == nullptr) return false;
    FT_Set_Pixel_Sizes(face_, 0, static_cast<FT_UInt>(size));
    return true;
}

SDL_Texture* Font::get(const std::string& text) {
    auto it = cache_.find(text);
    if (it != cache_.end()) return it->second;
    SDL_Texture* texture = render(text);
    cache_.emplace(text, texture);
    return texture;
}

void Font::draw(SDL_Renderer* renderer, const std::string& text, int x, int y, Color color,
                int size) {
    SDL_Texture* texture = get(text);
    if (!texture) return;
    SDL_SetTextureColorMod(texture, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(texture, 255);
    int w = 0, h = 0;
    SDL_QueryTexture(texture, nullptr, nullptr, &w, &h);
    if (size > 0) {
        const float scale = static_cast<float>(size) / static_cast<float>(h);
        w = static_cast<int>(w * scale);
        h = size;
    }
    SDL_Rect dst{x, y, w, h};
    SDL_RenderCopy(renderer, texture, nullptr, &dst);
}

int Font::width(const std::string& text, int size) {
    SDL_Texture* texture = get(text);
    if (!texture) return 0;
    int w = 0, h = 0;
    SDL_QueryTexture(texture, nullptr, nullptr, &w, &h);
    if (size > 0 && h > 0) {
        const float scale = static_cast<float>(size) / static_cast<float>(h);
        w = static_cast<int>(w * scale);
    }
    return w;
}

SDL_Texture* Font::render(const std::string& text) {
    if (!face_) return nullptr;

    int totalWidth = 0;
    int maxHeight = 0;
    std::vector<FT_Bitmap> bitmaps;
    for (unsigned char c : text) {
        if (FT_Load_Char(face_, c, FT_LOAD_RENDER) != 0) continue;
        FT_Bitmap& bitmap = face_->glyph->bitmap;
        bitmaps.push_back(bitmap);
        totalWidth += bitmap.width + (face_->glyph->advance.x >> 6);
        maxHeight = std::max(maxHeight, static_cast<int>(bitmap.rows));
    }
    if (bitmaps.empty() || maxHeight == 0) return nullptr;

    SDL_Surface* surface =
        SDL_CreateRGBSurfaceWithFormat(0, totalWidth + 4, maxHeight + 4, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    SDL_FillRect(surface, nullptr, SDL_MapRGBA(surface->format, 0, 0, 0, 0));

    int x = 2;
    for (FT_Bitmap& bitmap : bitmaps) {
        if (bitmap.buffer && bitmap.width > 0 && bitmap.rows > 0) {
            SDL_Surface* glyph = SDL_CreateRGBSurfaceWithFormat(
                0, static_cast<int>(bitmap.width), static_cast<int>(bitmap.rows), 32,
                SDL_PIXELFORMAT_RGBA32);
            if (glyph) {
                SDL_FillRect(glyph, nullptr, SDL_MapRGBA(glyph->format, 0, 0, 0, 0));
                for (unsigned int row = 0; row < bitmap.rows; ++row) {
                    for (unsigned int col = 0; col < bitmap.width; ++col) {
                        const unsigned char value = bitmap.buffer[row * bitmap.pitch + col];
                        Uint32* pixels = static_cast<Uint32*>(glyph->pixels);
                        pixels[row * glyph->pitch / 4 + col] =
                            SDL_MapRGBA(glyph->format, 255, 255, 255, value);
                    }
                }
                SDL_Rect dst{x, 2, glyph->w, glyph->h};
                SDL_BlitSurface(glyph, nullptr, surface, &dst);
                SDL_FreeSurface(glyph);
            }
        }
        x += static_cast<int>(bitmap.width);
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_FreeSurface(surface);
    return texture;
}

void UiContext::text(const std::string& value, int x, int y, Color color, int size) {
    if (font) font->draw(renderer, value, x, y, color, size);
}

void UiContext::textBold(const std::string& value, int x, int y, Color color, int size) {
    if (fontBold && fontBold != font) {
        fontBold->draw(renderer, value, x, y, color, size);
        return;
    }
    text(value, x, y, color, size);
}

void UiContext::textRight(const std::string& value, int rightX, int y, Color color, int size) {
    text(value, rightX - textWidth(value, size), y, color, size);
}

int UiContext::textWidth(const std::string& value, int size) {
    if (!font) return 0;
    return font->width(value, size);
}

void UiContext::panel(const SDL_Rect& rect, Color fill, Color border) {
    SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(renderer, &rect);
    SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, 255);
    SDL_RenderDrawRect(renderer, &rect);
}

void UiContext::button(const SDL_Rect& rect, const std::string& label, bool hovered, bool enabled) {
    const Color fill = !enabled ? kPanelAlt : (hovered ? kButtonHover : kButton);
    SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(renderer, &rect);
    SDL_SetRenderDrawColor(renderer, 120, 150, 200, 255);
    SDL_RenderDrawRect(renderer, &rect);
    text(label, rect.x + 10, rect.y + (rect.h - 16) / 2, enabled ? kText : kTextDim, 14);
}

void UiContext::selectionBar(const SDL_Rect& rect) {
    SDL_SetRenderDrawColor(renderer, kSelection.r, kSelection.g, kSelection.b, 255);
    SDL_RenderFillRect(renderer, &rect);
}

void UiContext::scrollbar(const SDL_Rect& area, int offset, int total, int visible) {
    if (total <= visible) return;
    SDL_Rect track{area.x + area.w - 10, area.y + 44, 4, area.h - 64};
    SDL_SetRenderDrawColor(renderer, 52, 60, 78, 255);
    SDL_RenderFillRect(renderer, &track);
    const int height = std::max(24, track.h * visible / total);
    const int travel = track.h - height;
    const int pos = travel * offset / std::max(1, total - visible);
    SDL_SetRenderDrawColor(renderer, kAccent.r, kAccent.g, kAccent.b, 255);
    SDL_Rect thumb{track.x, track.y + pos, track.w, height};
    SDL_RenderFillRect(renderer, &thumb);
}

void UiContext::kitStrip(int x, int y, int w, int h, const std::array<std::string, 3>& colors) {
    const int stripe = std::max(1, w / 3);
    for (std::size_t i = 0; i < 3; ++i) {
        Color color{96, 106, 124};
        if (!parseHexColor(colors[i], color)) continue;
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
        SDL_Rect rect{x + static_cast<int>(i) * stripe, y, stripe, h};
        SDL_RenderFillRect(renderer, &rect);
    }
}

void UiContext::sprite(const std::string& relativePath, int x, int y, int w, int h) {
    auto it = sprites_.find(relativePath);
    if (it == sprites_.end()) {
        Sprite loaded;
        loaded.load(relativePath, renderer);
        it = sprites_.emplace(relativePath, std::move(loaded)).first;
    }
    it->second.draw(renderer, x, y, w, h);
}

bool UiContext::spriteReady(const std::string& relativePath) {
    auto it = sprites_.find(relativePath);
    if (it == sprites_.end()) {
        Sprite loaded;
        loaded.load(relativePath, renderer);
        it = sprites_.emplace(relativePath, std::move(loaded)).first;
    }
    return it->second.ready();
}

int UiContext::scrollOffset(const std::string& key) const {
    auto it = scroll.find(key);
    return it == scroll.end() ? 0 : it->second;
}

void UiContext::setScrollOffset(const std::string& key, int value) { scroll[key] = value; }

int UiContext::selected(const std::string& key) const {
    auto it = selection.find(key);
    return it == selection.end() ? 0 : it->second;
}

void UiContext::setSelected(const std::string& key, int value) { selection[key] = value; }

void UiContext::addButton(const UiButton& button) { buttons.push_back(button); }

void UiContext::clearButtons() { buttons.clear(); }

} // namespace fcm::ui
