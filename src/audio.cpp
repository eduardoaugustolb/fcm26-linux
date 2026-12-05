#include "audio.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <system_error>

namespace fcm {
namespace {

namespace fs = std::filesystem;

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string normalize(std::string value) {
    value = lower(value);
    for (char& c : value) {
        if (!std::isalnum(static_cast<unsigned char>(c))) {
            c = '_';
        }
    }
    return value;
}

bool containsAny(const std::string& text, std::initializer_list<const char*> words) {
    for (const char* word : words) {
        if (text.find(word) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool numericName(const std::string& normalized) {
    if (normalized.empty()) {
        return false;
    }
    for (char c : normalized) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

AudioCategory classify(const std::string& fileName, double durationSeconds) {
    fs::path path(fileName);
    const std::string n = normalize(path.stem().string());

    if (containsAny(n, {"crowd", "claps", "chanting", "boos", "drums"})) {
        return AudioCategory::Crowd;
    }
    if (containsAny(n, {"whistle", "apito"})) {
        return AudioCategory::Whistle;
    }
    if (containsAny(n, {"goal_cheer", "scoring", "counting_score"})) {
        return AudioCategory::Goal;
    }
    if (containsAny(n, {"ball_kick", "ball_post", "net_whoosh", "miss", "blowhard", "hoover"})) {
        return AudioCategory::BallAction;
    }
    if (containsAny(n, {"amb_", "construction"})) {
        return AudioCategory::Ambience;
    }
    if (containsAny(n, {"faith_and_passion", "piano_cinem"})) {
        return AudioCategory::Music;
    }
    if (containsAny(n, {"level_complete", "special_item", "mistery_box", "reward_chest", "upgrade_chest", "open_new_bonus", "coin_"})) {
        return AudioCategory::Reward;
    }
    if (containsAny(n, {"skype", "phone_call", "phone_call", "incoming_call", "end_call"})) {
        return AudioCategory::Call;
    }
    if (containsAny(n, {"session", "energyboost"})) {
        return AudioCategory::Training;
    }
    if (containsAny(n, {"notification", "newssound", "newspaper"})) {
        return AudioCategory::Notification;
    }
    if (containsAny(n, {"swoosh", "whoosh", "ui_advance"})) {
        return AudioCategory::Transition;
    }
    if (containsAny(n, {"ui_", "button", "click", "accept", "decline", "submit", "snappy", "text_pop_up",
                        "typing", "purchase_confirm", "investment_", "quality", "error"})) {
        return AudioCategory::UI;
    }
    if (containsAny(n, {"start_game", "play_match", "result_screen", "fulltime"})) {
        return AudioCategory::Match;
    }
    if (containsAny(n, {"celebration", "celebrate"})) {
        return AudioCategory::Celebration;
    }

    // O jogo original distribuye a narração em clipes numerados. A assinatura
    // desses clipes (fala curta, pico na faixa de 500-2500 Hz) coincide com os
    // demais clipes numerados do pacote; a duração confirma que não são loops.
    if (numericName(n) && durationSeconds > 0.35 && durationSeconds < 7.0) {
        return AudioCategory::Commentary;
    }
    if (numericName(n)) {
        return AudioCategory::Commentary;
    }
    return AudioCategory::Unknown;
}

struct WaveInfo {
    double durationSeconds = 0.0;
    bool loopable = false;
    bool valid = false;
};

std::uint32_t readU32(const char* data) {
    const auto* p = reinterpret_cast<const unsigned char*>(data);
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::uint16_t readU16(const char* data) {
    const auto* p = reinterpret_cast<const unsigned char*>(data);
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[0]) |
                                      (static_cast<std::uint16_t>(p[1]) << 8U));
}

WaveInfo inspectWave(const fs::path& path) {
    WaveInfo result;
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return result;
    }

    char riff[12]{};
    if (!stream.read(riff, 12) || std::string(riff, 4) != "RIFF" || std::string(riff + 8, 4) != "WAVE") {
        return result;
    }

    std::uint16_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint32_t dataSize = 0;
    bool haveFormat = false;

    while (stream) {
        char header[8]{};
        if (!stream.read(header, 8)) {
            break;
        }
        const std::uint32_t size = readU32(header + 4);
        std::streampos next = stream.tellg();
        if (next < 0) {
            break;
        }
        next += static_cast<std::streamoff>(size + (size & 1U));

        if (std::string(header, 4) == "fmt " && size >= 16) {
            std::array<char, 16> fmt{};
            if (stream.read(fmt.data(), static_cast<std::streamsize>(fmt.size()))) {
                channels = readU16(fmt.data() + 2);
                sampleRate = readU32(fmt.data() + 4);
                haveFormat = true;
            }
        } else if (std::string(header, 4) == "data") {
            dataSize = size;
        } else if (std::string(header, 4) == "smpl" && size >= 36) {
            std::array<char, 36> smpl{};
            if (stream.read(smpl.data(), static_cast<std::streamsize>(smpl.size()))) {
                const std::uint32_t loops = readU32(smpl.data() + 28);
                result.loopable = loops > 0;
            }
        }

        stream.clear();
        stream.seekg(next);
        if (!stream) {
            break;
        }
    }

    if (haveFormat && channels > 0 && sampleRate > 0 && dataSize > 0) {
        const std::uint32_t bytesPerFrame = static_cast<std::uint32_t>(channels) * 2U;
        if (bytesPerFrame > 0) {
            result.durationSeconds = static_cast<double>(dataSize / bytesPerFrame) /
                                     static_cast<double>(sampleRate);
        }
    }
    result.valid = haveFormat && sampleRate > 0;
    return result;
}

bool knownLoopName(const std::string& fileName) {
    const std::string n = normalize(fileName);
    return containsAny(n, {"amb_", "crowd_chanting", "crowd_drums", "result_screen_loop", "faith_and_passion"});
}

const AudioAsset* findInsensitive(const AudioCatalog& catalog, const std::string& fileName) {
    const std::string wanted = lower(fileName);
    for (const AudioAsset& asset : catalog.assets()) {
        if (lower(asset.fileName) == wanted) {
            return &asset;
        }
    }
    return nullptr;
}

AudioCue makeCue(const AudioCatalog& catalog,
                 AudioEvent event,
                 const std::string& fileName,
                 float gainDb,
                 int priority,
                 bool loop = false,
                 float chance = 1.0F) {
    const AudioAsset* asset = findInsensitive(catalog, fileName);
    if (asset == nullptr) {
        return {};
    }
    AudioCue cue;
    cue.path = asset->path;
    cue.gainDb = gainDb;
    cue.loop = loop;
    cue.priority = priority;
    cue.durationSeconds = asset->durationSeconds;
    cue.chance = std::clamp(chance, 0.0F, 1.0F);
    cue.event = event;
    return cue;
}

void appendCue(std::vector<AudioCue>& cues, const AudioCue& cue) {
    if (!cue.path.empty()) {
        cues.push_back(cue);
    }
}

std::vector<AudioCue> eventCandidates(const AudioCatalog& catalog, AudioEvent event) {
    std::vector<AudioCue> cues;
    switch (event) {
    case AudioEvent::MatchKickOff:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -2.0F, 100));
        appendCue(cues, makeCue(catalog, event, "crowd_chanting.wav", -8.0F, 45, true, 0.85F));
        appendCue(cues, makeCue(catalog, event, "start_game.wav", -6.0F, 50, false, 0.75F));
        break;
    case AudioEvent::MatchGoal:
        appendCue(cues, makeCue(catalog, event, "Goal_Cheer.wav", 0.0F, 100));
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -2.0F, 80, false, 0.90F));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_excitement.wav", -3.0F, 75, false, 0.80F));
        appendCue(cues, makeCue(catalog, event, "crowd_drums.wav", -9.0F, 40, true, 0.35F));
        break;
    case AudioEvent::MatchOwnGoal:
        appendCue(cues, makeCue(catalog, event, "boos.wav", -1.0F, 90));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_angry.wav", -3.0F, 75));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_disappointment.wav", -4.0F, 65));
        break;
    case AudioEvent::MatchPenaltyAwarded:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -3.0F, 90));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_mid_excitement.wav", -3.0F, 70, false, 0.85F));
        break;
    case AudioEvent::MatchPenaltyMissed:
        appendCue(cues, makeCue(catalog, event, "boos.wav", -2.0F, 85));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_disappointment.wav", -4.0F, 60));
        break;
    case AudioEvent::MatchPenaltySaved:
        appendCue(cues, makeCue(catalog, event, "Miss_-_saved.wav", -1.0F, 95));
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -3.0F, 70, false, 0.60F));
        break;
    case AudioEvent::MatchShotOnTarget:
        appendCue(cues, makeCue(catalog, event, "sfx_net_whoosh.wav", -3.0F, 65));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_mid_excitement.wav", -6.0F, 55, false, 0.55F));
        break;
    case AudioEvent::MatchShotOffTarget:
        appendCue(cues, makeCue(catalog, event, "Miss.wav", -5.0F, 60));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_disappointment.wav", -7.0F, 50, false, 0.45F));
        break;
    case AudioEvent::MatchSave:
        appendCue(cues, makeCue(catalog, event, "Miss_-_saved.wav", -3.0F, 85));
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -6.0F, 60, false, 0.55F));
        break;
    case AudioEvent::MatchPost:
        appendCue(cues, makeCue(catalog, event, "sfx_ball_post.wav", -1.0F, 90));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_excitement.wav", -5.0F, 65, false, 0.50F));
        break;
    case AudioEvent::MatchFoul:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -5.0F, 80, false, 0.80F));
        appendCue(cues, makeCue(catalog, event, "boos.wav", -7.0F, 45, false, 0.35F));
        break;
    case AudioEvent::MatchYellowCard:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -7.0F, 65, false, 0.65F));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_disappointment.wav", -6.0F, 55, false, 0.60F));
        break;
    case AudioEvent::MatchRedCard:
        appendCue(cues, makeCue(catalog, event, "boos.wav", -1.0F, 85));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_angry.wav", -2.0F, 75));
        break;
    case AudioEvent::MatchCorner:
        appendCue(cues, makeCue(catalog, event, "crowd_chanting.wav", -5.0F, 55, true, 0.75F));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_mid_excitement.wav", -6.0F, 50, false, 0.65F));
        break;
    case AudioEvent::MatchHalfTime:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -2.0F, 95));
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -5.0F, 65, false, 0.60F));
        break;
    case AudioEvent::MatchFullTime:
        appendCue(cues, makeCue(catalog, event, "basic_whistle.wav", -2.0F, 100));
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -3.0F, 85));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_excitement.wav", -4.0F, 70, false, 0.70F));
        break;
    case AudioEvent::MatchTackle:
        appendCue(cues, makeCue(catalog, event, "sfx_ball_kick.wav", -4.0F, 55, false, 0.75F));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_disappointment.wav", -8.0F, 35, false, 0.25F));
        break;
    case AudioEvent::MatchPass:
        appendCue(cues, makeCue(catalog, event, "sfx_ball_kick.wav", -7.0F, 35, false, 0.55F));
        break;
    case AudioEvent::MatchCrowdAmbient:
        appendCue(cues, makeCue(catalog, event, "crowd_chanting.wav", -9.0F, 20, true));
        appendCue(cues, makeCue(catalog, event, "crowd_drums.wav", -13.0F, 15, true, 0.35F));
        break;
    case AudioEvent::MatchRain:
    case AudioEvent::MatchWind:
        // O pacote original não expõe um asset exclusivo de chuva ou vento.
        // A ambiência de estádio é modulada por AmbientContext::rain/wetGrass.
        break;
    case AudioEvent::MatchCelebration:
        appendCue(cues, makeCue(catalog, event, "CrowdClaps.wav", -1.0F, 95));
        appendCue(cues, makeCue(catalog, event, "sfx_crowd_excitement.wav", -2.0F, 85));
        appendCue(cues, makeCue(catalog, event, "crowd_drums.wav", -7.0F, 55, true, 0.75F));
        break;
    case AudioEvent::UIHover:
        appendCue(cues, makeCue(catalog, event, "click_02.wav", -15.0F, 10, false, 0.35F));
        break;
    case AudioEvent::UIClick:
        appendCue(cues, makeCue(catalog, event, "button_click.wav", -4.0F, 30));
        break;
    case AudioEvent::UIConfirm:
        appendCue(cues, makeCue(catalog, event, "ui_accept.wav", -4.0F, 35));
        break;
    case AudioEvent::UIBack:
        appendCue(cues, makeCue(catalog, event, "ui_decline.wav", -5.0F, 30));
        break;
    case AudioEvent::UIError:
        appendCue(cues, makeCue(catalog, event, "error_03.wav", -4.0F, 40));
        break;
    case AudioEvent::UIMatchStart:
        appendCue(cues, makeCue(catalog, event, "ui_play_match.wav", -3.0F, 45));
        appendCue(cues, makeCue(catalog, event, "start_game.wav", -4.0F, 40));
        break;
    case AudioEvent::UIIntro:
        appendCue(cues, makeCue(catalog, event, "037803204-faith-and-passion.wav", -10.0F, 25));
        break;
    case AudioEvent::UISave:
        appendCue(cues, makeCue(catalog, event, "submit.wav", -4.0F, 35));
        break;
    case AudioEvent::UILoad:
        appendCue(cues, makeCue(catalog, event, "ui_advance.wav", -5.0F, 35));
        break;
    case AudioEvent::None:
    case AudioEvent::Count:
        break;
    }
    return cues;
}

} // namespace

const char* categoryName(AudioCategory category) {
    switch (category) {
    case AudioCategory::Ambience: return "Ambiente";
    case AudioCategory::Crowd: return "Torcida";
    case AudioCategory::Commentary: return "Narração";
    case AudioCategory::Whistle: return "Apito";
    case AudioCategory::Goal: return "Gol";
    case AudioCategory::BallAction: return "Ação da bola";
    case AudioCategory::Match: return "Partida";
    case AudioCategory::Celebration: return "Celebração";
    case AudioCategory::UI: return "Interface";
    case AudioCategory::Reward: return "Recompensa";
    case AudioCategory::Notification: return "Notificação";
    case AudioCategory::Transition: return "Transição";
    case AudioCategory::Music: return "Música";
    case AudioCategory::Training: return "Treino";
    case AudioCategory::Call: return "Chamada";
    case AudioCategory::Unknown: return "Desconhecido";
    case AudioCategory::Count: break;
    }
    return "Desconhecido";
}

const char* eventName(AudioEvent event) {
    switch (event) {
    case AudioEvent::None: return "None";
    case AudioEvent::MatchKickOff: return "MatchKickOff";
    case AudioEvent::MatchGoal: return "MatchGoal";
    case AudioEvent::MatchOwnGoal: return "MatchOwnGoal";
    case AudioEvent::MatchPenaltyAwarded: return "MatchPenaltyAwarded";
    case AudioEvent::MatchPenaltyMissed: return "MatchPenaltyMissed";
    case AudioEvent::MatchPenaltySaved: return "MatchPenaltySaved";
    case AudioEvent::MatchShotOnTarget: return "MatchShotOnTarget";
    case AudioEvent::MatchShotOffTarget: return "MatchShotOffTarget";
    case AudioEvent::MatchSave: return "MatchSave";
    case AudioEvent::MatchPost: return "MatchPost";
    case AudioEvent::MatchFoul: return "MatchFoul";
    case AudioEvent::MatchYellowCard: return "MatchYellowCard";
    case AudioEvent::MatchRedCard: return "MatchRedCard";
    case AudioEvent::MatchCorner: return "MatchCorner";
    case AudioEvent::MatchHalfTime: return "MatchHalfTime";
    case AudioEvent::MatchFullTime: return "MatchFullTime";
    case AudioEvent::MatchTackle: return "MatchTackle";
    case AudioEvent::MatchPass: return "MatchPass";
    case AudioEvent::MatchCrowdAmbient: return "MatchCrowdAmbient";
    case AudioEvent::MatchRain: return "MatchRain";
    case AudioEvent::MatchWind: return "MatchWind";
    case AudioEvent::MatchCelebration: return "MatchCelebration";
    case AudioEvent::UIHover: return "UIHover";
    case AudioEvent::UIClick: return "UIClick";
    case AudioEvent::UIConfirm: return "UIConfirm";
    case AudioEvent::UIBack: return "UIBack";
    case AudioEvent::UIError: return "UIError";
    case AudioEvent::UIMatchStart: return "UIMatchStart";
    case AudioEvent::UIIntro: return "UIIntro";
    case AudioEvent::UISave: return "UISave";
    case AudioEvent::UILoad: return "UILoad";
    case AudioEvent::Count: break;
    }
    return "Unknown";
}

AudioCatalog::AudioCatalog(fs::path root) {
    initialize(root);
}

bool AudioCatalog::initialize(const fs::path& root) {
    return setRoot(root);
}

bool AudioCatalog::setRoot(const fs::path& root) {
    clear();

    std::error_code ec;
    fs::path candidateRoot = fs::absolute(root, ec);
    if (ec) {
        candidateRoot = root;
    }
    candidateRoot = candidateRoot.lexically_normal();

    const std::array<fs::path, 2> preferred = {
        candidateRoot / "assets" / "extracted" / "audio",
        candidateRoot / "assets" / "audio",
    };

    fs::path selected;
    for (const fs::path& directory : preferred) {
        if (fs::is_directory(directory, ec)) {
            selected = directory;
            break;
        }
    }
    if (selected.empty() && fs::is_directory(candidateRoot, ec)) {
        selected = candidateRoot;
    }
    if (selected.empty()) {
        root_ = candidateRoot;
        return false;
    }

    root_ = candidateRoot;
    audioDirectory_ = fs::absolute(selected, ec).lexically_normal();
    index();
    return !assets_.empty();
}

void AudioCatalog::clear() {
    assets_.clear();
    byFileName_.clear();
    byCategory_.clear();
}

void AudioCatalog::index() {
    std::error_code ec;
    std::vector<fs::path> directories;
    const fs::path extracted = root_ / "assets" / "extracted" / "audio";
    const fs::path fallback = root_ / "assets" / "audio";
    if (fs::is_directory(extracted, ec)) {
        directories.push_back(extracted);
    }
    ec.clear();
    if (fs::is_directory(fallback, ec)) {
        directories.push_back(fallback);
    }
    ec.clear();
    if (directories.empty() && fs::is_directory(root_, ec)) {
        directories.push_back(root_);
    }
    if (directories.empty()) {
        return;
    }

    std::vector<fs::path> files;
    for (const fs::path& directory : directories) {
        ec.clear();
        for (const fs::directory_entry& entry : fs::directory_iterator(directory, ec)) {
            if (entry.is_regular_file(ec) && lower(entry.path().extension().string()) == ".wav") {
                files.push_back(entry.path());
            }
        }
        ec.clear();
    }
    std::sort(files.begin(), files.end(), [](const fs::path& lhs, const fs::path& rhs) {
        const auto primary = [](const fs::path& path) {
            const std::string value = path.generic_string();
            return value.find("assets/extracted/audio") != std::string::npos ? 0 : 1;
        };
        if (primary(lhs) != primary(rhs)) {
            return primary(lhs) < primary(rhs);
        }
        return lower(lhs.filename().string()) < lower(rhs.filename().string());
    });

    assets_.reserve(files.size());
    for (const fs::path& file : files) {
        const WaveInfo wave = inspectWave(file);
        if (!wave.valid) {
            continue;
        }
        AudioAsset asset;
        asset.path = fs::absolute(file, ec).lexically_normal();
        asset.relativePath = fs::relative(file, root_, ec).lexically_normal().generic_string();
        if (ec) {
            asset.relativePath = file.filename().string();
            ec.clear();
        }
        asset.fileName = file.filename().string();
        asset.durationSeconds = wave.durationSeconds;
        asset.loopable = wave.loopable || knownLoopName(asset.fileName);
        asset.category = classify(asset.fileName, asset.durationSeconds);

        const std::string key = lower(asset.fileName);
        if (byFileName_.contains(key)) {
            // assets/extracted/audio tem precedência; assets/audio é apenas fallback.
            continue;
        }
        byFileName_.emplace(key, assets_.size());
        byCategory_[asset.category].push_back(asset);
        assets_.push_back(std::move(asset));
    }
}

const std::vector<AudioAsset>& AudioCatalog::byCategory(AudioCategory category) const {
    static const std::vector<AudioAsset> empty;
    const auto it = byCategory_.find(category);
    return it == byCategory_.end() ? empty : it->second;
}

std::size_t AudioCatalog::count(AudioCategory category) const {
    return byCategory(category).size();
}

const AudioAsset* AudioCatalog::find(const std::string& fileName) const {
    const auto it = byFileName_.find(lower(fileName));
    if (it == byFileName_.end()) {
        return nullptr;
    }
    return &assets_.at(it->second);
}

fs::path AudioCatalog::resolve(const std::string& relativePath) const {
    const fs::path requested(relativePath);
    if (requested.is_absolute()) {
        return requested.lexically_normal();
    }
    return (root_ / requested).lexically_normal();
}

std::string AudioCatalog::summary() const {
    std::ostringstream out;
    out << "Catálogo de áudio: " << assets_.size() << " arquivos\n";
    out << "Diretório: " << audioDirectory_.string() << '\n';
    out << "Precedência: assets/extracted/audio; fallback: assets/audio\n";
    for (std::size_t i = 0; i < static_cast<std::size_t>(AudioCategory::Count); ++i) {
        const auto category = static_cast<AudioCategory>(i);
        out << "- " << categoryName(category) << ": " << count(category) << '\n';
    }
    return out.str();
}

AudioDirector& AudioDirector::audio() {
    static AudioDirector instance;
    return instance;
}

bool AudioDirector::initialize(const fs::path& root) {
    return catalog_.initialize(root);
}

bool AudioDirector::setRoot(const fs::path& root) {
    return catalog_.setRoot(root);
}

void AudioDirector::setSeed(unsigned int seed) {
    random_.seed(seed);
}

std::vector<AudioCue> AudioDirector::candidatesFor(AudioEvent event) const {
    return eventCandidates(catalog_, event);
}

std::vector<AudioCue> AudioDirector::cueFor(AudioEvent event) const {
    std::vector<AudioCue> selected;
    std::uniform_real_distribution<float> distribution(0.0F, 1.0F);
    for (const AudioCue& candidate : candidatesFor(event)) {
        if (candidate.chance >= 1.0F || distribution(random_) <= candidate.chance) {
            selected.push_back(candidate);
        }
    }
    return selected;
}

std::vector<AudioCue> AudioDirector::ambientFor(const AmbientContext& context) const {
    std::vector<AudioCue> cues;
    float gain = -18.0F;
    switch (context.crowd) {
    case CrowdLevel::Baixo: gain = -24.0F; break;
    case CrowdLevel::Medio: gain = -17.0F; break;
    case CrowdLevel::Alto: gain = -10.0F; break;
    }

    const int totalGoals = std::max(0, context.homeGoals) + std::max(0, context.awayGoals);
    gain += std::min(4.0F, static_cast<float>(totalGoals) * 1.5F);
    gain += std::min(2.0F, static_cast<float>(std::max(0, context.corners)) * 0.25F);
    if (context.redCard) {
        gain -= 4.0F;
    }
    if (context.rain || context.wetGrass) {
        gain -= 2.0F;
    }
    if (context.minute >= 80) {
        gain += 2.0F;
    }

    appendCue(cues, makeCue(catalog_, AudioEvent::MatchCrowdAmbient,
                             "crowd_chanting.wav", gain, 20, true));
    appendCue(cues, makeCue(catalog_, AudioEvent::MatchCrowdAmbient,
                             "crowd_drums.wav", gain - 5.0F, 10, true,
                             context.crowd == CrowdLevel::Alto ? 0.70F : 0.30F));
    return cues;
}

std::vector<AudioCue> AudioDirector::matchTick(const AmbientContext& context, AudioEvent event) const {
    std::vector<AudioCue> cues = ambientFor(context);
    const std::vector<AudioCue> eventCues = cueFor(event);
    cues.insert(cues.end(), eventCues.begin(), eventCues.end());
    return cues;
}

} // namespace fcm
