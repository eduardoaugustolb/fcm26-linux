---
name: fcm26-roadmap-issues
description: Governança do roadmap técnico do recomp/rebuild Unity 6 do FCM26. Use sempre que um novo step, sub-step, dependência, lacuna IL2CPP ou bloqueio for detectado para analisar, validar e registrar como issue padronizada no GitHub via gh CLI.
---

# Governança de Roadmap & Issues (`gh` CLI)

Todo novo step ou ajuste técnico descoberto durante a reconstrução **Unity 6 (`6000.0.63f1`) + Oráculo IL2CPP** deve virar issue padronizada no GitHub antes (ou junto) da implementação.

> **Escopo estrito:** issues de roadmap rastreiam **steps técnicos do recomp/rebuild** (extração, compilação Unity Linux, loaders CSD, oráculo ARMv7 Unicorn, paridade IL2CPP, shaders/3D, Match Day, smoke/release). Não crie issues para limpeza de repo, organização de docs ou tarefas administrativas.

## 1. Fluxo obrigatório ao detectar um novo step

1. **Verificar duplicidade:** rode `gh issue list --state all --limit 100` e confirme que não há issue aberta ou fechada cobrindo o mesmo escopo.
2. **Analisar tecnicamente:** identifique os arquivos/cenas Unity (`Assets/Scenes/*`), tipos/métodos IL2CPP (`analysis/il2cpp/*`), dependências bloqueadoras (`Depends on #N`) e riscos de drift.
3. **Validar atomicidade e verificabilidade:** cada step deve ter escopo único e **critérios rígidos de aceite** objetivos (exit code, contagem de erros, diff bit-a-bit no oráculo, cena renderizada). Se não for verificável por comando/inspeção reproduzível, refine antes de criar.
4. **Registrar em ordem:** escolha o código sequencial `[M<fase>.<ordem>]` ou insira sub-step ordenado `[M<fase>.<ordem><letra>]` (ex.: `[M1.2a]`, `[M3.3b]`) para preservar a ordem lógica de dependência.

## 2. Padrão de título

```text
[M<fase>.<ordem><sub?>] <Área>: <Ação imperativa curta>
```

Exemplos válidos:
- `[M1.2] Unity: Neutralizar plugins Android e SDKs online (PlayFab, IAP, GPGS, PairIP)`
- `[M1.2a] Unity: Stubbar chamadas JNI de NativeShare e AndroidNotifications`
- `[M3.4] Paridade: Reconstruir e validar 1:1 MatchEngine contra oráculo ARMv7`

## 3. Template obrigatório do corpo da issue

```markdown
## Contexto & Objetivo
<Por que este step existe e o que destrava no rebuild.>

## Dependências
- Depends on #<id> (ou "Nenhuma")

## Escopo Técnico
- Cenas/módulos/símbolos IL2CPP envolvidos.
- O que está explicitamente fora de escopo.

## Critérios Rígidos de Aceite (Definition of Done)
- [ ] <Critério objetivo e mensurável 1>
- [ ] <Critério objetivo e mensurável 2>

## Comandos de Verificação
```bash
<comandos exatos para validar os critérios acima>
```

## Critério de Bloqueio / Re-planejamento
<Quando parar, marcar `status:blocked` e reavaliar.>
```

## 4. Taxonomia obrigatória de labels

Toda issue deve ter **exatamente 1 label de cada grupo obrigatório** (+ status quando aplicável):

- **Fase (`phase:*`):** `phase:m0-extraction`, `phase:m1-compile-boot`, `phase:m2-offline-core`, `phase:m3-il2cpp-oracle`, `phase:m4-matchday-3d`, `phase:m5-release`
- **Área (`area:*`):** `area:unity-project`, `area:il2cpp-re`, `area:oracle`, `area:core-loop`, `area:match-engine`, `area:ui-3d`, `area:ci-quality`
- **Tipo (`type:*`):** `type:step`, `type:substep`, `type:blocker`, `type:verification`
- **Prioridade (`priority:*`):** `priority:p0`, `priority:p1`, `priority:p2`
- **Status (`status:*`, opcional):** `status:ready`, `status:blocked`

## 5. Fechamento com evidência

Nunca feche uma issue sem prova reproduzível. Use:

A issue só fecha **depois do merge do PR** (fluxo autônomo de PR/merge/delete-branch em `fcm26-implement` e na regra 6 de `docs/QUALITY.md`):

```bash
gh issue close <N> --comment "Mergeado no PR #<pr> (commit <sha>). Verificação: `<comando>` -> <resultado observado>."
```
