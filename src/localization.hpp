#pragma once

// Módulo de localização do port nativo: carrega a tabela I2Languages
// extraída do original (analysis/ui/strings.json) e permite trocar o idioma
// em tempo de execução, totalmente offline e determinístico.
//
// Nenhum serviço externo, IAP ou monetização é utilizado: o módulo apenas lê
// o JSON local e mantém o cache de traduções em memória.

#include <cstddef>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace fcm {

class Localizer {
public:
    struct Language {
        std::string code;
        std::string name;
    };

    // Os 12 idiomas reais presentes na I2Languages, na ordem do original.
    std::vector<Language> availableLanguages() const;

    // Carrega analysis/ui/strings.json em runtime. Retorna false quando o
    // arquivo não existe ou não pode ser interpretado; nesse caso o estado
    // anterior é preservado e o módulo continua utilizável em modo degradado.
    bool loadFromFile(const std::filesystem::path& stringsJson);

    // Seleciona um dos 12 idiomas disponíveis. Códigos desconhecidos são
    // ignorados, mantendo o idioma atual.
    void setLanguage(const std::string& code);
    std::string language() const;

    // Traduz a chave no idioma atual. Sem tradução, devolve a própria chave.
    // Nunca devolve string vazia para chaves não vazias e nunca lança exceção.
    std::string t(const std::string& key) const;
    std::string t(const std::string& key, const std::string& fallback) const;

    // Indica se a chave existe na tabela carregada (em algum idioma).
    bool has(const std::string& key) const;

    // Número de termos (chaves) carregados e número deles traduzidos no
    // idioma atual.
    std::size_t termCount() const;
    std::size_t translatedCount() const;

    // Resumo operacional em português.
    std::vector<std::string> summary() const;

    // Serialização própria: idioma + cache de traduções.
    std::string serialize() const;
    static Localizer deserialize(const std::string& serialized);

private:
    std::string language_{"en"};
    // chave -> idioma -> tradução. std::map garante ordem determinística.
    std::map<std::string, std::map<std::string, std::string>> translations_;
};

} // namespace fcm
