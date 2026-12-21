# Referências de análise

O alvo ativo e os hashes ficam em [target.ts](../recomp/target.ts). O inventário e o [protocolo de comparação](../docs/STATIC_RECOMP.md) são reproduzíveis a partir dos binários locais. Salve relatórios e tabelas geradas em `.quality/` ou `build/`, fora do Git.

Os utilitários [il2cpp_metadata.py](../tools/il2cpp_metadata.py), [il2cpp_codemap.py](../tools/il2cpp_codemap.py) e [il2cpp_disasm.py](../tools/il2cpp_disasm.py) dão suporte à investigação dos metadados e do ARMv7. As tabelas históricas podem conter nomes deslocados. Confirme o endereço por chamadores, campos e comportamento nas duas ABIs antes de adicionar uma rotina.

As [anotações e mapas do rebuild](https://github.com/eduardoaugustolb/fcm26-linux/tree/v1-unity-rebuild-archive/analysis) continuam acessíveis no arquivo histórico.
