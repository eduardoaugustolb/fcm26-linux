#include "ui.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>
#include <unordered_map>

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
    if (device_) SDL_CloseAudioDevice(device_);
}

bool SoundPlayer::open() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    SDL_AudioSpec want{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &want, &format_, 0);
    if (device_ == 0) return false;
    SDL_PauseAudioDevice(device_, 0);
    return true;
}

void SoundPlayer::play(const fs::path& file) {
    if (device_ == 0) return;
    const fs::path path = file.is_absolute() ? file : assetPath(file.string());
    if (path.empty()) return;
    SDL_AudioSpec source{};
    Uint8* samples = nullptr;
    Uint32 length = 0;
    if (!SDL_LoadWAV(path.string().c_str(), &source, &samples, &length)) return;
    const std::unique_ptr<Uint8, decltype(&SDL_FreeWAV)> wav(samples, SDL_FreeWAV);

    SDL_AudioCVT conversion{};
    const int needsConversion = SDL_BuildAudioCVT(&conversion, source.format, source.channels,
                                                 source.freq, format_.format, format_.channels,
                                                 format_.freq);
    if (needsConversion < 0 || length == 0) return;
    if (needsConversion == 0) {
        SDL_QueueAudio(device_, samples, length);
        return;
    }

    if (length > static_cast<Uint32>(INT_MAX / conversion.len_mult)) return;
    std::vector<Uint8> converted(static_cast<std::size_t>(length) * conversion.len_mult);
    std::copy_n(samples, length, converted.data());
    conversion.buf = converted.data();
    conversion.len = static_cast<int>(length);
    if (SDL_ConvertAudio(&conversion) == 0) {
        SDL_QueueAudio(device_, converted.data(), static_cast<Uint32>(conversion.len_cvt));
    }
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

    const std::unique_ptr<char, decltype(&SDL_free)> codepoints(
        SDL_iconv_string(SDL_BYTEORDER == SDL_LIL_ENDIAN ? "UTF-32LE" : "UTF-32BE",
                         "UTF-8", text.c_str(), text.size() + 1), SDL_free);
    if (!codepoints || text.empty()) return nullptr;

    struct Glyph {
        int x, y, width, height;
        std::vector<Uint8> pixels;
    };
    std::vector<Glyph> glyphs;
    const int baseline = static_cast<int>(face_->size->metrics.ascender >> 6);
    int left = 0, right = 0, top = 0;
    int bottom = baseline - static_cast<int>(face_->size->metrics.descender >> 6);
    FT_Pos pen = 0;
    FT_UInt previous = 0;
    for (const char* input = codepoints.get(); ; input += sizeof(Uint32)) {
        Uint32 codepoint;
        std::memcpy(&codepoint, input, sizeof(codepoint));
        if (codepoint == 0) break;
        const FT_UInt index = FT_Get_Char_Index(face_, codepoint);
        FT_Vector kerning{};
        if (previous && index) FT_Get_Kerning(face_, previous, index, FT_KERNING_DEFAULT, &kerning);
        pen += kerning.x;
        previous = index;
        if (FT_Load_Glyph(face_, index, FT_LOAD_RENDER | FT_LOAD_NO_BITMAP) != 0) continue;

        const auto* slot = face_->glyph;
        const auto& bitmap = slot->bitmap;
        const int x = static_cast<int>(pen >> 6) + slot->bitmap_left;
        const int y = baseline - slot->bitmap_top;
        pen += slot->advance.x;
        right = std::max(right, static_cast<int>(pen >> 6));
        if (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || !bitmap.width || !bitmap.rows) continue;

        Glyph glyph{x, y, static_cast<int>(bitmap.width), static_cast<int>(bitmap.rows), {}};
        for (int row = 0; row < glyph.height; ++row) {
            const auto* pixels = bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch;
            glyph.pixels.insert(glyph.pixels.end(), pixels, pixels + glyph.width);
        }
        left = std::min(left, x);
        right = std::max(right, x + glyph.width);
        top = std::min(top, y);
        bottom = std::max(bottom, y + glyph.height);
        glyphs.push_back(std::move(glyph));
    }

    if (right <= left || bottom <= top) return nullptr;
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
        0, right - left, bottom - top, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    SDL_FillRect(surface, nullptr, SDL_MapRGBA(surface->format, 255, 255, 255, 0));
    auto* pixels = static_cast<Uint8*>(surface->pixels);
    for (const auto& glyph : glyphs) {
        for (int row = 0; row < glyph.height; ++row) {
            for (int col = 0; col < glyph.width; ++col) {
                auto& alpha = pixels[(glyph.y - top + row) * surface->pitch +
                                     (glyph.x - left + col) * 4 + 3];
                alpha = std::max(alpha, glyph.pixels[row * glyph.width + col]);
            }
        }
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_FreeSurface(surface);
    return texture;
}

namespace {

// Fallback de localização para rótulos estáticos legados. Telas novas devem
// escrever PT-BR diretamente; este mapa evita manter inglês em fluxos antigos
// sem duplicar a decisão de tradução em cada arquivo.
std::string translateStaticLabel(const std::string& value) {
    static const std::unordered_map<std::string, std::string> labels{
        {"CONTINUE", "Continuar"}, {"CREATE ACCOUNT", "Criar conta"},
        {"CONTINUE AS GUEST", "Continuar como convidado"}, {"BACK", "Voltar"},
        {"HOME", "Início"}, {"AWAY", "Fora de casa"}, {"NEXT MATCH", "Próximo jogo"},
        {"RESULTS", "Resultados"}, {"FIXTURES AND RESULTS", "Jogos e resultados"},
        {"WEEK AGENDA", "Agenda da semana"}, {"STATISTICS", "Estatísticas"},
        {"VIEW LEAGUE", "Ver liga"}, {"TRANSFER RULES", "Regras de transferências"},
        {"HISTORY", "Histórico"}, {"SQUAD INFO", "Informações do elenco"},
        {"CLUB INFO", "Informações do clube"}, {"AVERAGE", "Média"},
        {"THIS SEASON", "Esta temporada"}, {"FINANCES", "Finanças"},
        {"BUDGETS", "Orçamentos"}, {"THE BOARD", "Diretoria"},
        {"RAISE FINANCE", "Captar recursos"}, {"TACTICAL", "Tática"},
        {"FORMATION", "Formação"}, {"PLAYING STYLE", "Estilo de jogo"},
        {"TACTICAL AXES", "Eixos táticos"}, {"KEY STAFF", "Comissão principal"},
        {"TOTAL WAGES", "Folha salarial"}, {"MORALE", "Moral"},
        {"ACADEMY", "Centro de formação"}, {"YOUTH SQUAD", "Elenco base"},
        {"EMPTY", "Vazio"}, {"HIRE", "Contratar"}, {"PREV", "Anterior"},
        {"NEXT", "Próximo"}, {"BACK TO STAFF", "Voltar à comissão"},
        {"DISMISS", "Demitir"}, {"HIRE STAFF", "Contratar membro"},
        {"SEARCH BY NAME", "Buscar por nome"},
        {"VIEW SHORTLISTED PLAYERS", "Ver jogadores observados"},
        {"SAVE", "Salvar"}, {"LOAD", "Carregar"}, {"MESSAGES", "Mensagens"},
        {"CLUB", "Clube"}, {"COACH", "Técnico"}, {"PLAYER ROLES", "Perfis dos jogadores"},
        {"POSITION BREAKDOWN", "Distribuição de posições"},
        {"SUSPENSIONS", "Suspensões"},
        {"NO SUSPENDED PLAYERS", "Nenhum jogador suspenso"},
        {"NO PLAYER ROLES ASSIGNED", "Nenhum perfil atribuído"},
        {"AGENT NAME", "Nome do agente"}, {"CONTRACT OFFER", "Proposta de contrato"},
        {"CASH", "Dinheiro"}, {"WAGE BILL", "Folha salarial"},
        {"BUDGET REMAINING", "Orçamento restante"},
        {"NO THANKS", "Recusar"}, {"SUBMIT OFFER", "Enviar proposta"},
        {"LAST GAME", "Último jogo"}, {"POTENTIAL", "Potencial"},
        {"ATTRIBUTES", "Atributos"}, {"SUSPENDED", "Suspenso"},
        {"ON INTERNATIONAL DUTY", "Em seleção"},
        {"SCOUT PLAYER", "Observar jogador"},
        {"BASIC SCOUT REPORT", "Relatório básico"},
        {"ADVANCED SCOUT REPORT", "Relatório avançado"},
        {"VIEW POTENTIAL REPORT", "Ver relatório de potencial"},
        {"SCOUT REPORT IN PROGRESS", "Relatório em andamento"},
        {"Goalkeeper", "Goleiro"}, {"Defender", "Defensor"},
        {"Midfielder", "Meio-campista"}, {"Forward", "Atacante"},
        {"Position", "Posição"}, {"Finishing", "Finalização"},
        {"Defending", "Defesa"}, {"Physical", "Físico"},
        {"Leadership", "Liderança"}, {"Creativity", "Criatividade"},
        {"GOALKEEPER", "Goleiro"}, {"DEFENDER", "Defensor"},
        {"MIDFIELDER", "Meio-campista"}, {"FORWARD", "Atacante"},
        {"POSITION", "Posição"}, {"FINISHING", "Finalização"},
        {"DEFENDING", "Defesa"}, {"PHYSICAL", "Físico"},
        {"LEADERSHIP", "Liderança"}, {"CREATIVITY", "Criatividade"},
        {"CLUB FANBASE", "Torcida do clube"},
        {"BOARD CONFIDENCE", "Confiança da diretoria"},
        {"TICKET PRICES", "Preços dos ingressos"},
        {"WAGES TO INCOME", "Salários para a receita"},
        {"LEAGUE POSITION", "Posição na liga"},
        {"STADIUM CAPACITY", "Capacidade do estádio"},
        {"Captain", "Capitão"}, {"Vice Captain", "Vice-capitão"},
        {"Penalty Taker", "Cobrador de pênaltis"},
        {"Free Kick Taker", "Cobrador de faltas"},
        {"Corner Taker", "Cobrador de escanteios"},
        {"Left Back", "Lateral esquerdo"}, {"Right Back", "Lateral direito"},
        {"Centre Back", "Zagueiro"},
        {"sem técnico", "Sem técnico"},
        {"Transfer Fees Received", "Taxas de transferência recebidas"},
        {"Transfers Fees Paid", "Taxas de transferência pagas"},
        {"Financial Health", "Saúde financeira"},
        {"Okay", "Ok"},
        {"Gate Receipts", "Bilheteria"},
        {"Annual Sponsorship", "Patrocínio anual"},
        {"Annual Bonus", "Bônus anual"},
        {"Cash", "Caixa"},
        {"Total Revenue", "Receita total"},
        {"Total Costs", "Custos totais"},
        {"TOTAL ANNUAL BUDGET", "ORÇAMENTO ANUAL TOTAL"},
        {"Available Funds", "Fundos disponíveis"},
        {"ACTUAL COSTS", "CUSTOS REAIS"},
        {"Player Wages", "Salários de jogadores"},
        {"Staff Wages", "Salários da comissão"},
        {"Wage PW", "Salário por semana"},
        {"Your Wage Per Month", "Seu salário por mês"},
        {"Annual Wages", "Salários anuais"},
        {"Maintenance Costs", "Custos de manutenção"},
        {"PROJECTED ANNUAL WAGES", "SALÁRIOS ANUAIS PROJETADOS"},
        {"Projected Annual Costs", "Custos anuais projetados"},
        {"YEAR END PROJECTIONS", "PROJEÇÕES DE FIM DE ANO"},
        {"FUNDS SPENT", "FUNDOS GASTOS"},
        {"PROJECTED ANNUAL COSTS", "CUSTOS ANUAIS PROJETADOS"},
        {"See More", "Ver mais"},
        {"FINANCIAL BUDGETS", "ORÇAMENTOS FINANCEIROS"},
        {"Wage Budget", "Orçamento de salários"},
        {"BOARD OBJECTIVES", "METAS DA DIRETORIA"},
        {"Budget information", "Informações do orçamento"},
        {"Met", "Cumprida"},
        {"Failed", "Falhou"},
        {"Pending", "Pendente"},
        {"Board confidence", "Confiança da diretoria"},
        {"Tap to Start New Search", "Toque para iniciar uma busca"},
        {"IN PROGRESS", "EM ANDAMENTO"},
        {"Hire", "Contratar"},
        {"ASSIGN SCOUT", "ATRIBUIR OLHEIRO"},
        {"SCOUT HUB", "CENTRAL DE OLHEIROS"},
        {"Head Scout", "Olheiro-chefe"},
        {"Overseas Scout", "Olheiro internacional"},
        {"Youth Scout", "Olheiro de base"},
        {"No scouting data", "Sem dados de observação"},
        {"Choose File To Load", "Escolha o arquivo para carregar"},
        {"Local save", "Save local"},
        {"Saving...", "Salvando..."},
        {"No player available", "Nenhum jogador disponível"},
        {"Mood - Okay", "Humor - Ok"},
        {"Agent Name", "Nome do agente"},
        {"Wage Offer", "Oferta salarial"},
        {"Contract Term Offer", "Duração do contrato"},
        {"Signing Fee", "Taxa de assinatura"},
        {"Wage Bill", "Folha salarial"},
        {"Budget Remaining", "Orçamento restante"},
        {"ACCEPT", "ACEITAR"},
        {"REJECT", "RECUSAR"},
        {"No club requests", "Nenhuma solicitação de clube"},
        {"Offer Player", "Oferecer jogador"},
        {"MAKE OFFER", "FAZER OFERTA"},
        {"No players available", "Nenhum jogador disponível"},
        {"SUBMIT", "ENVIAR"},
        {"Club Requests", "Solicitações de clubes"},
        {"OPEN", "ABERTA"},
        {"CLOSED", "FECHADA"},
        {"Tap on a Club Search Request to Offer Players", "Toque em uma solicitação para oferecer jogadores"},
        {"DRAW!", "EMPATE!"},
        {"Star Man", "Craque do jogo"},
        {"CLAIM", "RESGATAR"},
        {"XP Reward", "Recompensa de XP"},
        {"Fans", "Torcedores"},
        {"Board", "Diretoria"},
        {"Defensive Midfielder", "Volante"},
        {"Winger", "Ponta"},
        {"Attacking Midfielder", "Meia atacante"},
        {"Striker", "Atacante"},
        {"Professional", "Profissional"},
        {"Leader", "Líder"},
        {"Team Player", "Jogador de equipe"},
        {"Explosive", "Explosivo"},
        {"Ambitious", "Ambicioso"},
        {"Collaborator", "Colaborativo"},
        {"Balanced", "Equilibrado"},
        {"Academy rating", "Nível da academia"},
        {"Specialist Training", "Treino especializado"},
        {"Academy information", "Informações da academia"},
        {"Empty", "Vazio"},
        {"This youth player is not mature enough to fully understand his abilities and future potential", "Este jovem ainda não tem maturidade para entender plenamente suas habilidades e seu potencial"},
        {"Full Profile", "Perfil completo"},
        {"Offer 1 Year", "Oferecer 1 ano"},
        {"Promote", "Promover"},
        {"Tap to see player position training options", "Toque para ver as opções de treino por posição"},
        {"Tap To Assign Squad Number", "Toque para definir o número da camisa"},
        {"Suspended", "Suspenso"},
        {"On International Duty", "Convocado pela seleção"},
        {"Transfer Listed", "Listado para transferência"},
        {"Contract", "Contrato"},
        {"Agent", "Agente"},
        {"Wage", "Salário"},
        {"Loan", "Empréstimo"},
        {"Goals", "Gols"},
        {"Form", "Forma"},
        {"Morale", "Moral"},
        {"Squad Chemistry", "Química do elenco"},
        {"Rating", "Nota"},
        {"Potential", "Potencial"},
        {"Value", "Valor"},
        {"Big Match", "Jogos grandes"},
        {"Teamwork", "Trabalho em equipe"},
        {"Discipline", "Disciplina"},
        {"Professionalism", "Profissionalismo"},
        {"Ambition", "Ambição"},
        {"Temperament", "Temperamento"},
        {"This player has reached his potential so is unlikely to improve further", "Este jogador atingiu o potencial, então dificilmente evoluirá mais"},
        {"The manager believes this players is an important first team player", "O técnico considera este jogador importante para o time titular"},
        {"Scout Player", "Observar jogador"},
        {"Basic Scout Report", "Relatório básico de observação"},
        {"Scout player to find more detailed information", "Observe o jogador para obter informações mais detalhadas"},
        {"Advanced Scout Report", "Relatório avançado de observação"},
        {"Costs will vary dependent on quality of your scout and your scout level.", "O custo varia conforme a qualidade e o nível do seu olheiro."},
        {"Scout Player & Potential Report", "Relatório do jogador e do potencial"},
        {"View Potential Report", "Ver relatório de potencial"},
        {"Get a potential report on your young players to get an idea of how they will grow and develop", "Obtenha um relatório de potencial dos jovens para saber como vão evoluir"},
        {"Scout Report In Progress", "Relatório de observação em andamento"},
        {"Finish", "Concluir"},
        {"No player selected", "Nenhum jogador selecionado"},
        {"Shots", "Finalizações"},
        {"Yellows", "Amarelos"},
        {"Reds", "Vermelhos"},
        {"Possession", "Posse de bola"},
        {"Pass %", "Precisão de passe"},
        {"HOME TEAM", "TIME DA CASA"},
        {"AWAY TEAM", "TIME VISITANTE"},
        {"Quality", "Qualidade"},
        {"Low", "Baixa"},
        {"Medium", "Média"},
        {"High", "Alta"},
        {"Simulate Match", "Simular partida"},
        {"LOADING GAME...", "CARREGANDO JOGO..."},
        {"Please note: Loading times can take longer on older devices.", "Aviso: o carregamento pode demorar mais em dispositivos antigos."},
        {"Tutorial messages will go here", "As mensagens do tutorial aparecerão aqui"},
        {"Decline", "Recusar"},
        {"Club Overview", "Visão do clube"},
        {"Stadium unavailable", "Estádio não informado"},
        {"PER MONTH", "POR MÊS"},
        {"Scout Report", "Relatório do adversário"},
        {"Defensive", "Defensiva"},
        {"Attacking", "Ofensiva"},
        {"PREDICTED LINE UP", "ESCALAÇÃO PROVÁVEL"},
        {"Effective rating", "Nota efetiva"},
        {"Remaining Players", "Jogadores restantes"},
        {"Substitutes", "Reservas"},
        {"Team Selection", "Escalação"},
        {"Tactics", "Tática"},
        {"Auto Pick", "Escolha automática"},
        {"Submit Team", "Enviar time"},
        {"Set as default tactics", "Definir como tática padrão"},
        {"Last Game Tactics", "Tática do último jogo"},
        {"Youth Player", "Jogador da base"},
        {"The Championship", "Campeonato"},
        {"Press Conference", "Coletiva de imprensa"},
        {"Settings", "Configurações"},
        {"Player", "Jogador"},
        {"Preferred Country", "País preferido"},
        {"Language", "Idioma"},
        {"Pos", "Pos"},
        {"Club", "Clube"},
        // Rótulos legados das telas de partida, mensagens, perfil e ajuda.
        {"Shot", "Chutes"}, {"Off", "Impedimentos"}, {"Corners", "Escanteios"},
        {"Fouls", "Faltas"}, {"Pass", "Passes"}, {"Poss", "Posse"}, {"Acc", "Precisão"},
        {"End Of Half", "Fim do primeiro tempo"}, {"Make Changes", "Fazer alterações"},
        {"Resume", "Retomar"}, {"Manager", "Técnico"},
        {"LAUNCH DATA", "DADOS INICIAIS"},
        {"Latest Transfer Data", "Transferências recentes"},
        {"SELECT GAME DATA", "SELECIONAR DADOS DO JOGO"},
        {"EDIT GAME DATA", "EDITAR DADOS DO JOGO"},
        {"HIGHER WAGES", "SALÁRIOS MAIORES"},
        {"Login Failed", "Falha no acesso"},
        {"Log In with", "Entrar com"},
        {"Player suspended", "Jogador suspenso"},
        {"Last result", "Último resultado"},
        {"Season award", "Prêmio da temporada"},
        {"Director's targets updated", "Metas da diretoria atualizadas"},
        {"FILTER: ALL", "FILTRO: TODAS"},
        {"NAO LIDAS: ON", "NÃO LIDAS: SIM"},
        {"CLEAR READ MESSAGES", "LIMPAR MENSAGENS LIDAS"},
        {"SEASON AWARDS", "PRÊMIOS DA TEMPORADA"},
        {"No awards", "Nenhum prêmio"},
        {"BOARD", "DIRETORIA"},
        {"Board conf", "Confiança da diretoria"},
        {"[Met]", "[Cumprida]"}, {"[Failed]", "[Falhou]"},
        {"Match Stats", "Estatísticas da partida"},
        {"Star Player", "Craque do jogo"}, {"Full Time", "Fim de jogo"},
        {"NEW SEASON", "NOVA TEMPORADA"},
        {"Fixtures And Results", "Jogos e resultados"},
        {"Next Match", "Próximo jogo"},
        {"League", "Liga"}, {"Country", "País"}, {"Month", "Mês"},
        {"Options", "Opções"}, {"Highlights", "Destaques"},
        {"Game Speed", "Velocidade do jogo"}, {"Audio", "Áudio"},
        {"Game Settings", "Configurações do jogo"},
        {"Account Details", "Dados da conta"},
        {"Preffered Country", "País preferido"},
        {"Delete Data", "Excluir dados"}, {"Permissions", "Permissões"},
        {"Save & Exit Game", "Salvar e sair"},
        {"Need Help? - Get in touch!", "Precisa de ajuda? Fale com a gente!"},
        {"Contact Support", "Falar com suporte"},
        {"Privacy Policy", "Política de privacidade"}, {"Forums", "Fóruns"},
        {"England", "Inglaterra"}, {"France", "França"}, {"Germany", "Alemanha"},
        {"Italy", "Itália"}, {"Spain", "Espanha"}, {"Netherlands", "Holanda"},
        {"Turkey", "Turquia"}, {"Russia", "Rússia"}, {"Scotland", "Escócia"},
        {"Brazil", "Brasil"}, {"Argentina", "Argentina"}, {"Mexico", "México"},
        {"America", "EUA"},
        {"DIRECTOR OF SOCCER", "DIRETOR DE FUTEBOL"},
        {"Transfers Out", "Transferências de saída"},
        {"Transfer In", "Transferências de entrada"},
        {"Profit Loss", "Lucro/Prejuízo"},
        {"League Titles", "Títulos da liga"}, {"Cup Wins", "Copas"},
        {"Promotions", "Acessos"}, {"Relegations", "Rebaixamentos"},
        {"CURRENT PHILOSOPHY", "FILOSOFIA ATUAL"},
        {"WIN BONUS", "BÔNUS POR VITÓRIA"}, {"Draw Bonus", "Bônus por empate"},
        {"HIT TARGETS", "METAS CUMPRIDAS"}, {"View Jobs", "Ver propostas"},
        {"AGENT", "AGENTE"}, {"HIRE AGENT", "CONTRATAR AGENTE"},
        {"REPUTATION", "REPUTAÇÃO"}, {"LEVEL", "NÍVEL"},
        {"Edit First Name", "Editar nome"}, {"Edit Surname", "Editar sobrenome"},
        {"Trophies", "Troféus"}, {"No awards this season", "Nenhum prêmio nesta temporada"},
        {"CLUB RECORDS", "RECORDES DO CLUBE"},
        {"DIRECTOR RECORDS", "RECORDES DO DIRETOR"},
        {"TROPHIES", "TROFÉUS"}, {"ACHIEVEMENTS", "CONQUISTAS"},
        {"LEADERBOARDS", "RANKINGS"}, {"ACTION", "AÇÃO"},
        {"View Jobs", "Ver propostas"}, {"Upgrade", "Melhorar"}, {"Share", "Compartilhar"},
        {"CONTACT SUPPORT", "Falar com suporte"},
        {"PRIVACY POLICY", "Política de privacidade"},
        {"FACEBOOK", "Facebook"}, {"FORUMS", "Fóruns"},
        {"SPORTS PRESS", "Imprensa esportiva"},
        {"SCOUTS REPORT", "Relatório de observadores"},
        {"MANAGERS REPORT", "Relatório dos técnicos"},
        {"AGE", "Idade"}, {"PERSONALITY", "Personalidade"},
        {"CONSISTENCY", "Consistência"}, {"FITNESS", "Condição"},
    };
    const auto found = labels.find(value);
    return found == labels.end() ? value : found->second;
}

} // namespace

std::string UiContext::localized(const std::string& raw) const {
    return portuguese ? translateStaticLabel(raw) : raw;
}

int UiContext::scaledSize(int size) const {
    return size > 0 ? std::max(1, static_cast<int>(std::lround(size * uiScale))) : size;
}

void UiContext::text(const std::string& raw, int x, int y, Color color, int size) {
    if (!font) return;
    font->draw(renderer, localized(raw), x, y, color, scaledSize(size));
}

void UiContext::textBold(const std::string& raw, int x, int y, Color color, int size) {
    if (fontBold && fontBold != font) {
        fontBold->draw(renderer, localized(raw), x, y, color, scaledSize(size));
        return;
    }
    text(raw, x, y, color, size);
}

void UiContext::textRight(const std::string& value, int rightX, int y, Color color, int size) {
    text(value, rightX - textWidth(value, size), y, color, size);
}

int UiContext::textWidth(const std::string& raw, int size) {
    if (!font) return 0;
    return font->width(localized(raw), scaledSize(size));
}

void UiContext::panel(const SDL_Rect& rect, Color fill, Color border) {
    SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(renderer, &rect);
    SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, 255);
    SDL_RenderDrawRect(renderer, &rect);
}

void UiContext::card(const SDL_Rect& rect, bool raised) {
    panel(rect, raised ? kSurfaceRaised : kSurface, kPanelBorder);
}

void UiContext::button(const SDL_Rect& rect, const std::string& label, bool hovered, bool enabled,
                       ButtonStyle style) {
    Color fill = kButton;
    Color border = kAccent;
    Color foreground = kText;
    if (style == ButtonStyle::Secondary) {
        fill = kSurfaceRaised;
        border = kPanelBorder;
    } else if (style == ButtonStyle::Ghost) {
        fill = kSurface;
        border = kPanelBorder;
    }
    if (!enabled) {
        fill = kSurface;
        border = kPanelBorder;
        foreground = kTextMuted;
    } else if (hovered) {
        if (style == ButtonStyle::Primary) fill = kButtonHover;
        else fill = kSurfaceRaised;
        border = kAccent;
    }
    panel(rect, fill, border);
    const int size = rect.h < 30 ? 12 : 13;
    const int maxWidth = std::max(0, rect.w - 16);
    std::string visible = localized(label);
    while (!visible.empty() && textWidth(visible, size) > maxWidth) visible.pop_back();
    if (visible != localized(label) && !visible.empty()) visible = visible.substr(0, visible.size() - 1) + "…";
    textBold(visible, rect.x + (rect.w - textWidth(visible, size)) / 2,
             rect.y + (rect.h - size) / 2, foreground, size);
}

void UiContext::badge(const SDL_Rect& rect, const std::string& label, BadgeStyle style) {
    Color fill = kSurfaceRaised;
    Color foreground = kTextDim;
    if (style == BadgeStyle::Accent) { fill = kSelection; foreground = kText; }
    else if (style == BadgeStyle::Success) { foreground = kGood; }
    else if (style == BadgeStyle::Warning) { foreground = kWarning; }
    else if (style == BadgeStyle::Danger) { foreground = kBad; }
    panel(rect, fill, kPanelBorder);
    const int size = 11;
    textBold(label, rect.x + (rect.w - textWidth(label, size)) / 2,
             rect.y + (rect.h - size) / 2, foreground, size);
}

void UiContext::progressBar(const SDL_Rect& rect, int value, Color fill) {
    const int clamped = std::clamp(value, 0, 100);
    panel(rect, kPanelBorder, kPanelBorder);
    const SDL_Rect progress{rect.x, rect.y, rect.w * clamped / 100, rect.h};
    SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(renderer, &progress);
}

void UiContext::tableHeader(const SDL_Rect& rect, const std::string& label, int x, bool numeric) {
    panel(rect, kSurfaceRaised, kPanelBorder);
    if (numeric) textRight(label, x, rect.y + (rect.h - 12) / 2, kTextDim, 12);
    else text(label, x, rect.y + (rect.h - 12) / 2, kTextDim, 12);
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
