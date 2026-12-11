# Roadmap do rebuild Unity 6

As issues do GitHub registram as dependências, os critérios de aceite e as evidências de cada etapa. O alvo local é Unity 6000.0.63f1 no Linux.

| Etapa | Issue |
| --- | --- |
| M0.1 Exportação e auditoria | [#1](https://github.com/eduardoaugustolb/fcm26-linux/issues/1) |
| M1.1 Importação no Unity Editor Linux | [#2](https://github.com/eduardoaugustolb/fcm26-linux/issues/2) |
| M1.1a Referências de script no startup | [#10](https://github.com/eduardoaugustolb/fcm26-linux/issues/10) |
| M1.1b Anotação DOTS na compilação | [#11](https://github.com/eduardoaugustolb/fcm26-linux/issues/11) |
| M1.1c Ciclo de importação entre localização e cena | [#12](https://github.com/eduardoaugustolb/fcm26-linux/issues/12) |
| M1.2 Player Linux offline | [#3](https://github.com/eduardoaugustolb/fcm26-linux/issues/3) |
| M2.1 Loaders CSD | [#4](https://github.com/eduardoaugustolb/fcm26-linux/issues/4) |
| M2.2 Carreira, hub e save offline | [#5](https://github.com/eduardoaugustolb/fcm26-linux/issues/5) |
| M3.1 Oráculo diferencial ARMv7 | [#6](https://github.com/eduardoaugustolb/fcm26-linux/issues/6) |
| M3.2 Paridade das rotinas de gameplay | [#7](https://github.com/eduardoaugustolb/fcm26-linux/issues/7) |
| M4.1 Match Day | [#8](https://github.com/eduardoaugustolb/fcm26-linux/issues/8) |
| M5.1 Smoke e build Linux | [#9](https://github.com/eduardoaugustolb/fcm26-linux/issues/9) |

## Auditoria da exportação

O log da primeira tentativa parou durante a exportação dos scripts. O projeto parcial foi preservado em `unity-project/ExportedProject.partial/`. A nova tentativa completou os 8.785 itens e gravou `ProjectSettings/ProjectVersion.txt` com Unity 6000.0.63f1. O projeto completo está em `unity-project/ExportedProject/`.

`make audit` encontrou 67 cenas, 23 shaders e 745 GUIDs de scripts C# indexados. Das 96.745 referências a MonoBehaviour, 30.623 correspondem a scripts e 66.116 a metadados de DLL. Restam quatro referências nulas e duas referências com o mesmo GUID sem correspondência local, nas cenas `FCM - StartUp` e `FTM - StartUp`. A validação no Editor deve verificar os componentes carregados e os tipos referenciados nas DLLs. `make check` passou com quatro testes sintéticos.

Para verificar a extração atual:

```bash
make audit
make check
```

O Unity Editor Linux é necessário para verificar a importação, a compilação e o boot. O auditor estático só inspeciona os arquivos exportados.

## Primeira importação no Editor Linux

O Unity Editor 6000.0.63f1, com Linux Build Support instalado, chegou à compilação no modo batch. A primeira execução falhou com CS0122 para `DOTSCompilerGeneratedAttribute`. No projeto local, removemos a linha `[Unity.Jobs.DOTSCompilerGenerated]` de `__JobReflectionRegistrationOutput__1221673671587648887.cs` em `Assets/Scripts/Assembly-CSharp/`. A execução seguinte gerou `Library/ScriptAssemblies/Assembly-CSharp.dll` sem erros C#.

A importação ficou presa em `MonoBehaviour_2727.asset`. O asset de localização aponta para um objeto na cena `FTM - Game Hub`, que também referencia o asset. A execução foi encerrada após milhares de repetições de `Do not use ReadObjectThreaded on scene objects!`. Os logs locais são `.quality/editor.log` e `.quality/editor-dots.log`.

## Reparo do ciclo de importação (M1.1c)

`make fix-scene-cycles` reinseriu cada MonoBehaviour extraído que apontava para a cena de volta no bloco YAML da cena dona do alvo, reconfigurou as referências (`mLocalizeTarget`/`mTarget`) para os novos fileIDs locais e removeu os assets órfãos. O `make verify-scene-cycles` confirma zero ciclos restantes.

Com cache `Library/` novo, a importação em batchmode terminou com `Exiting batchmode successfully now!` e o verificador `make verify-import-log` passou: zero ocorrências de `Do not use ReadObjectThreaded`, zero erros de compilação e zero exceções (`.quality/editor-12-clean.log`). Na cena `FTM - Game Hub`, os 1.673 alvos de `mTarget` e os 1.674 alvos não nulos de `mLocalizeTarget` resolvem para componentes na própria cena; o asset `MonoBehaviour_2727.asset` não existe mais.
