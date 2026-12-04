#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fcm {

struct Division {
    int index{};
    std::string name;
    std::vector<uint16_t> clubIds;
    int tier{};
};

struct PlayoffFixture {
    uint16_t homeClub{};
    uint16_t awayClub{};
    int homeGoals{};
    int awayGoals{};
    int leg{};
};

// Estrutura de competicoes do modo carreira: tres divisoes, playoff de acesso
// e promocao/rebaixamento. Todo o estado evolui localmente e de forma
// deterministica, sem depender de rand() ou de servicos externos.
class CompetitionStructure {
public:
    CompetitionStructure() = default;

    // Os clubes sao ordenados pelo chamador do mais forte para o mais fraco.
    // Com 60 ou mais clubes, as tres divisoes recebem 20 clubes cada.
    void initialize(const std::vector<uint16_t>& clubs, uint32_t seed);

    // Variante para callers que possuem valor/reputação por clube.
    // Uma força maior posiciona o clube nas divisões mais altas.
    // Define a composicao das divisoes diretamente (usado pelo Game, que
    // mantem a piramide nacional apos acesso/rebaixamento reais).
    void setDivisions(std::vector<Division> divisions);
    void initialize(const std::vector<uint16_t>& clubs,
                    uint32_t seed,
                    const std::vector<int>& strengths);

    int divisionOf(uint16_t clubId) const;

    // Simula a serie de acesso de duas pernas entre o ultimo colocado da
    // divisao 2 e o ultimo da divisao 3. Retorna false se nao houver as
    // quatro condicoes minimas para o playoff.
    bool playoffRound();

    // Aplica a troca definida pelo playoff entre as divisoes 2 e 3.
    void applyPromotionAndRelegation();

    std::vector<uint16_t> champions() const;
    std::vector<uint16_t> promoted() const;
    std::vector<uint16_t> relegated() const;

    std::vector<std::string> summary() const;

    std::string serialize() const;
    static CompetitionStructure deserialize(const std::string& serialized);

    const std::vector<Division>& divisions() const { return divisions_; }
    const std::vector<PlayoffFixture>& playoffFixtures() const { return playoffFixtures_; }
    uint32_t seed() const { return seed_; }
    bool promotionAndRelegationApplied() const { return promotionAndRelegationApplied_; }

private:
    std::vector<Division> divisions_;
    std::vector<PlayoffFixture> playoffFixtures_;
    std::vector<uint16_t> champions_;
    std::vector<uint16_t> promoted_;
    std::vector<uint16_t> relegated_;
    uint32_t seed_{0};
    bool promotionAndRelegationApplied_{false};
};

} // namespace fcm
