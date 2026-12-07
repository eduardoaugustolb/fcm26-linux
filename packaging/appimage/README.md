# AppImage

O port gráfico pode ser empacotado como um AppImage x86_64 autocontido com:

```bash
make appimage
```

O resultado é gravado em:

```text
dist/FCM26-Linux-x86_64.AppImage
```

## Requisitos de build

- GCC 12+ ou Clang 15+ com C++20;
- GNU Make;
- SDL2, SDL2_image e FreeType2;
- Python 3 e curl;
- `appimagetool`.

Se `appimagetool` não estiver instalado, o script baixa automaticamente a versão
x86_64 oficial em `~/.cache/fcm26/appimage/` e reutiliza o cache nas próximas
execuções. Para usar uma cópia local, informe:

```bash
APPIMAGETOOL=/caminho/para/appimagetool make appimage
```

## Execução

```bash
./dist/FCM26-Linux-x86_64.AppImage
```

O AppRun mantém saves e preferências em
`~/.local/share/fcm26/`, em vez do mount somente-leitura do AppImage.

Se os dados locais estiverem em um destes caminhos, serão detectados:

```text
~/.local/share/fcm26/extracted/datasets/assets
~/extracted/datasets/assets
~/extracted/assets/assets
```

Também é possível informar o diretório de dados diretamente:

```bash
./dist/FCM26-Linux-x86_64.AppImage /caminho/para/dados
```

## Dados e assets

Por política de direitos, o empacotador **não inclui** databases, saves,
sprites, fontes ou áudios extraídos do jogo original. O AppImage distribui
somente o código próprio do port e suas dependências de runtime. O usuário deve
fornecer os dados e assets mediante uma cópia legítima local.

O pacote atualmente suporta Linux x86_64. A icon é gerada pelo próprio script,
sem usar arte do jogo original.
