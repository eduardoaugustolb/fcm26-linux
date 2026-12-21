# Qualidade da recompilação estática

## Verificações

| Comando | O que estabelece |
| --- | --- |
| `bun run setup` | Cache completo com hashes conferidos. Requer rede apenas na primeira obtenção de cada arquivo. |
| `make check-fast` | Limites do staged, controle de artefatos, leitura de pacotes e inventário ELF sintético. |
| `make check` | Validação do staged e suíte completa em Bun, incluindo testes Python com o Unicorn fixado, tradução, compilação e teste nativo sintéticos. |
| `FCM26_ARMV7_SO=/caminho/libil2cpp.so make check` | Inclui as referências históricas ARMv7 da versão verificada. A suíte também detecta o caminho local padrão em `extracted/`. |
| `bun run build "$FCM26_ARMV7_SO" "$FCM26_ARM64_SO"` | Tradução e comparação reais. Consulte o [protocolo](STATIC_RECOMP.md) para usar pacotes. |
| `make smoke BUILD_DIR="$BUILD_DIR"` | Repete o teste do artefato publicado sem depender do tradutor ou emulador. |

O CI verifica cada commit e usa fixtures sintéticas. Um teste ignorado por falta do ELF local é **Não executado**. A aprovação do CI sozinha não demonstra paridade com o jogo. O relatório do build deve indicar separadamente o que foi localizado, traduzido, compilado e comparado. Rejeite uma instrução omitida, um substituto, um retorno ausente ou uma alteração de estado sem justificativa.

## Evidência

| Estado | Registro mínimo |
| --- | --- |
| Verificado | Revisão, comando, entradas identificadas sem caminhos pessoais e resultado observado |
| Falhou | Comando, código de saída e reprodução reduzida ou log sanitizado |
| Não executado | Cenário, razão e issue de bloqueio |

Cada nova etapa ou impedimento técnico segue a [governança do roteiro](../.agents/skills/fcm26-roadmap-issues/SKILL.md). Use somente originais locais autorizados. Não publique assets, saves, código traduzido ou resultados que contenham dados do usuário.

## Commits e integração

1. Sincronize `main` com `git pull --ff-only` e crie uma branch de trabalho. Se a principal já estiver em outro checkout, use a mesma revisão de `origin/main` após o fetch.
2. Faça commits seriais de uma responsabilidade em ordem de dependência. Confira `git diff --cached --stat` e `make check-fast`. O limite por commit é de 400 linhas somando inclusões e remoções em até 10 arquivos. `Quality-Exception: <motivo>` justifica apenas uma exceção de tamanho. Valide a mensagem com `make check-fast CHECK_ARGS="--message <arquivo>"`.
3. Inclua o trailer `Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>` em todos os commits e na descrição do PR. Para os hooks, use `git config --local core.hooksPath .githooks` apenas quando não houver um caminho global. Se houver, preserve-o e encadeie as chamadas a `.githooks/` nos wrappers existentes.
4. Rode `make check` e abra um PR via `gh pr create` com escopo, `Refs #N` e evidência. Não envie commits diretamente à `main`. Registre explicitamente verificações locais indisponíveis e seus bloqueios. Não afirme que um critério pendente foi cumprido.
5. O agente confere CI e `make check` verdes no estado final. Corrija falhas na branch e repita os testes antes de integrar. Com os critérios atendidos, faça o merge autônomo via `gh pr merge --merge --delete-branch`, remova a branch local se restar e sincronize `main` por fast-forward.
6. Encerre as issues entregues apenas após o merge com o PR, SHA, comando e resultado. Quando uma arquitetura for substituída, vincule a etapa sucessora e diferencie o encerramento por mudança de escopo de uma implementação verificada.
