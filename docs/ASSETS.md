# Assets e recursos visuais

## Política

Os assets do jogo original são propriedade de seus titulares e não são distribuídos por este repositório. O diretório `assets/extracted/` e os índices de assets ficam fora do controle de versões.

## Uso no port

A interface experimental pode usar recursos extraídos localmente para fins de pesquisa e avaliação. A presença de um arquivo no ambiente local não altera sua titularidade nem concede licença para redistribuição.

## Instalação local

A pasta `assets/extracted/` deve conter, quando disponível:

```text
assets/extracted/
├── audio/
├── fonts/
├── sprites/
├── textures/
├── textassets/
└── manifest.json
```

Os scripts em `tools/` ajudam na preparação desses arquivos a partir de uma instalação local legítima.

## Arquivos redistribuídos

Não inclua no repositório:

- sprites, texturas, ícones e logotipos do jogo;
- áudios, narrações e trilhas;
- fontes ou atlas de fonte extraídos;
- tabelas de texto e localização;
- screenshots ou gravações que exponham material do jogo além do necessário para documentar uma falha técnica.

## Alternativas

Recursos com licença compatível podem ser substituídos. Novos assets devem indicar origem, licença e processo de verificação no pull request.
