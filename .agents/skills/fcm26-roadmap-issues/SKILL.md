---
name: fcm26-roadmap-issues
description: Organize etapas técnicas e bloqueios da recompilação estática do FCM26 Linux em issues ordenadas com dependências e evidências verificáveis.
---

# Roteiro técnico no GitHub

Registre cada etapa, subetapa ou bloqueio técnico de recompilação, integração ou validação antes ou junto da implementação. Ajustes administrativos e organização de documentação ficam fora do roteiro.

1. Consulte `gh issue list --state all --limit 100` e pesquise por título e escopo quando o histórico for maior. Examine as issues encerradas também. Atualize a existente se cobrir o mesmo trabalho.
2. Identifique o módulo, seção, ABI, rotina ou fluxo afetado, a evidência atual e o menor resultado reproduzível. Declare o que está fora do escopo. Não use nomes históricos de métodos como única prova.
3. Use títulos no formato `[M<fase>.<ordem><sub?>] Área: Ação no infinitivo`. Ordene as dependências antes de suas consumidoras. Preserve o código das demais issues ao inserir um sub-step, por exemplo `[M12.2a]`.
4. Use `gh issue create` com a estrutura abaixo e atualize [o roteiro](../../../docs/ROADMAP.md) ao alterar a sequência. Quando os comandos ainda forem um contrato futuro, identifique isso no corpo.
5. Um critério precisa de um resultado verificável, como contagem, código de saída, paridade bit a bit, efeito na memória, retorno ao chamador ou transição reproduzida. Separe instruções decodificadas de código executado e comparado. Registre o primeiro limite ausente como bloqueio.

## Modelo de corpo

````markdown
## Contexto & Objetivo
Situação observada e resultado necessário.

## Dependências
- Depends on #<id> ou Nenhuma

## Escopo Técnico
Módulos, entradas e limites.

## Critérios Rígidos de Aceite (Definition of Done)
- [ ] Caso positivo com resultado mensurável
- [ ] Controle negativo ou reprodução independente

## Comandos de Verificação
```bash
make check
```

## Critério de Bloqueio / Re-planejamento
Quando parar, marcar status:blocked e registrar o primeiro desvio.
````

## Labels

Aplique exatamente uma label por grupo obrigatório. Use no máximo uma de status.

| Grupo | Valores ativos |
| --- | --- |
| `phase:` | `m11-static-build`, `m12-translation`, `m13-runtime`, `m14-platform`, `m15-gameplay`, `m16-release` |
| `area:` | `il2cpp-re`, `oracle`, `runtime`, `core-loop`, `match-engine`, `ui-3d`, `ci-quality` |
| `type:` | `step`, `substep`, `blocker`, `verification` |
| `priority:` | `p0`, `p1`, `p2` |
| `status:` (opcional) | `ready`, `blocked` |

## Fechamento

Siga [as regras do PR](../../../docs/QUALITY.md). Após o merge, encerre cada entrega com `gh issue close <N> --comment "<PR, commit, comando, resultado e limites>"`. Se uma orientação nova substituir o escopo antigo, use o motivo `not planned` e vincule o sucessor e a evidência da decisão. Evite atribuir funcionalidade não testada a um fechamento administrativo.
