# Qualidade do port

Use `make check-fast` antes do commit e `make -j2 check` para validar a revisão. Instale os hooks deste checkout com `git config --local core.hooksPath .githooks`. O primeiro comando executa as verificações do staged e os controles do harness. O segundo compila os binários e usa fixtures CSD sintéticas. A CI verifica os commits do intervalo e guarda os relatórios.

| Estado | Evidência exigida |
| --- | --- |
| Verificado | Revisão e comando executados, com o resultado esperado observado |
| Falhou | Comando, erro e log ou passos para reproduzir |
| Não executado | Cenário pendente e motivo registrado |
| Exploratório | Medição que não comprova o requisito de produto |

Os resultados de execução ficam em `.quality/smoke-*/report.json`, com rota, captura, duração, revisão, estado do diretório e hash do binário. Associe a evidência a uma revisão limpa antes de usar o relatório como critério de entrega. Retemos imagens de referência e de falhas. O hash das demais imagens fica no relatório. Rota válida e imagem gravada comprovam que a tela renderizou. Para validar o conteúdo, acompanhe com testes de interação e revisão visual.

## Desempenho

Compare binários de release com as mesmas opções de compilação, na mesma máquina, com `python3 tools/benchmark_quality.py /caminho/base/fcm26 ./fcm26`. O script aquece cada cenário e mede cinco execuções por revisão. Use `--enforce` em ambiente controlado. O teste SDL exige reutilização da textura de texto em 120 frames. Tempo por frame e outros contadores da SDL ainda precisam de instrumentação própria. A duração dos testes de captura inclui inicialização do processo e espera pela captura.

## Histórico de evidências e tentativas

- O relatório histórico de 90,5% buscava substrings no C++. Aceitava texto em comentário e retornava sucesso sem entradas. Atualmente o inventário exploratório falha sem entradas comparáveis e tem interpretação separada do smoke test.
- O script local antigo verificava somente tamanho do BMP e podia sair com sucesso mesmo após falhas. O harness atual exige a rota esperada, os dados do BMP e a distinção de pixels por idioma. Os testes incluem arquivos ausentes, inválidos e truncados.
- O teste com fixture própria substituiu a dependência de APK e saves locais. Para reproduzir, use `make check`. O teste SDL confirma, em dispositivo simulado, o envio de WAV com bloco LIST e reamostragem para 44,1 kHz. A reprodução em hardware requer verificação separada.
- A localização expõe os 12 idiomas da tabela `I2Languages`, persiste a preferência e foi validada por uma execução headless completa em francês (39/39 capturas). O inventário textual dos rótulos estáticos registra 489/489 (100%); os valores de fixture (nomes, datas, valores e posts) são substituídos pelos dados reais da carreira e não entram no denominador.

## Limpeza e série de commits

No staged, limite a alteração a uma responsabilidade e respeite o orçamento de 400 linhas em 10 arquivos. A exceção `Quality-Exception: <motivo>` deve ser revisada explicitamente junto com o commit. Use `git diff --cached --stat` e `git diff --cached --check` para conferir o conteúdo.

`make clean` remove os binários regeneráveis. Relatórios descartáveis ficam isolados em `.quality/`. Antes de excluir qualquer outro caminho, identifique o comando que o gera, as referências e se contém trabalho em andamento. Saves, extrações, evidências únicas e arquivos pessoais ficam fora da limpeza automática. O projeto pode ser compilado e testado a partir de um clone sem conteúdo original.
