# Roadmap do rebuild Unity 6

As issues do GitHub registram as dependências, os critérios de aceite e as evidências de cada etapa. O alvo local é Unity 6000.0.63f1 no Linux.

| Etapa | Issue |
| --- | --- |
| M0.1 Exportação e auditoria | [#1](https://github.com/eduardoaugustolb/fcm26-linux/issues/1) |
| M1.1 Importação no Unity Editor Linux | [#2](https://github.com/eduardoaugustolb/fcm26-linux/issues/2) |
| M1.2 Player Linux offline | [#3](https://github.com/eduardoaugustolb/fcm26-linux/issues/3) |
| M2.1 Loaders CSD | [#4](https://github.com/eduardoaugustolb/fcm26-linux/issues/4) |
| M2.2 Carreira, hub e save offline | [#5](https://github.com/eduardoaugustolb/fcm26-linux/issues/5) |
| M3.1 Oráculo diferencial ARMv7 | [#6](https://github.com/eduardoaugustolb/fcm26-linux/issues/6) |
| M3.2 Paridade das rotinas de gameplay | [#7](https://github.com/eduardoaugustolb/fcm26-linux/issues/7) |
| M4.1 Match Day | [#8](https://github.com/eduardoaugustolb/fcm26-linux/issues/8) |
| M5.1 Smoke e build Linux | [#9](https://github.com/eduardoaugustolb/fcm26-linux/issues/9) |

## Auditoria inicial

O AssetRipper identificou Unity 6000.0.63f1 na entrada, mas o log da primeira tentativa parou durante a exportação dos scripts. O projeto parcial em `unity-project/ExportedProject/` não continha `ProjectSettings/ProjectVersion.txt`.

`make audit` encontrou 66 cenas, 19 shaders e zero scripts C# indexados. Das 95.815 referências a MonoBehaviour, 95.811 foram classificadas como externas e quatro como ausentes. As referências externas precisam ser verificadas após concluir a exportação. `make check` passou com quatro testes sintéticos.

Para comparar uma nova exportação com a inicial:

```bash
make audit
make audit UNITY_PROJECT=unity-project/retry AUDIT_JSON=.quality/unity-audit-retry.json
make check
```

O Unity Editor Linux é necessário para verificar a importação, a compilação e o boot. O auditor estático só inspeciona os arquivos exportados.
