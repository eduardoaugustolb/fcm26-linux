#include "../src/ui/ui.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
int queued = 0;
int textures = 0;

void number(std::ofstream& file, unsigned value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        file.put(static_cast<char>(value & 255));
        value >>= 8;
    }
}

void writeWave(const std::filesystem::path& path) {
    constexpr int sourceRate = 22050;
    constexpr int sampleBytes = 220;
    std::ofstream file(path, std::ios::binary);
    file.write("RIFF", 4);
    number(file, 36 + 12 + sampleBytes, 4);
    file.write("WAVEfmt ", 8);
    number(file, 16, 4);
    number(file, 1, 2);
    number(file, 1, 2);
    number(file, sourceRate, 4);
    number(file, sourceRate * 2, 4);
    number(file, 2, 2);
    number(file, 16, 2);
    file.write("LIST", 4);
    number(file, 4, 4);
    file.write("INFOdata", 8);
    number(file, sampleBytes, 4);
    file.write(std::string(sampleBytes, '\0').data(), sampleBytes);
    assert(file);
}
} // namespace

extern "C" int __real_SDL_QueueAudio(SDL_AudioDeviceID device, const void* data, Uint32 length);
extern "C" int __wrap_SDL_QueueAudio(SDL_AudioDeviceID device, const void* data, Uint32 length) {
    assert(length == 440);
    ++queued;
    return __real_SDL_QueueAudio(device, data, length);
}

extern "C" SDL_Texture* __real_SDL_CreateTextureFromSurface(SDL_Renderer*, SDL_Surface*);
extern "C" SDL_Texture* __wrap_SDL_CreateTextureFromSurface(SDL_Renderer* renderer, SDL_Surface* surface) {
    ++textures;
    return __real_SDL_CreateTextureFromSurface(renderer, surface);
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const auto path = std::filesystem::absolute(argv[1]);
    writeWave(path);
    {
        fcm::ui::SoundPlayer player;
        assert(player.open());
        player.play(path);
        player.play(path);
        assert(queued == 2);
    }
    assert(SDL_InitSubSystem(SDL_INIT_VIDEO) == 0);
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 320, 100, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer);
    {
        fcm::ui::Font font;
        assert(font.open(renderer, 18));
        assert(font.width("São Paulo") > 0);
        const int warm = textures;
        assert(warm == 1);
        for (int frame = 0; frame < 120; ++frame) {
            font.draw(renderer, "São Paulo", 2, 2, {255, 255, 255}, 18);
        }
        assert(textures == warm);
    }
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    SDL_Quit();
    std::filesystem::remove(path);
}
