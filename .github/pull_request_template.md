## Escopo

<Resumo de uma responsabilidade por PR e, se aplicável, `Refs #N` da issue do roadmap.>

## Evidência

- [ ] `make check-fast` verde (staged)
- [ ] `make check` verde
- [ ] CI verde
- [ ] Oráculo IL2CPP quando houver fórmula de gameplay reconstruída — ou "Não executado" declarado abaixo com o bloqueio registrado

## Regras do repo

- [ ] <= 400 linhas / 10 arquivos por commit, sem asset original versionado (`unity-project/`, `*.unity`, `*.xapk`, ...)
- [ ] Nenhum commit direto na `main`: merge + delete da branch executados pelo agente após os gates

Co-authored-by: Ivvo <ivvo@eduardoaugusto.work>
