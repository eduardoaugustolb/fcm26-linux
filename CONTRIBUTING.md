# Como contribuir

Agradecemos o interesse em melhorar o port. Este guia define o fluxo mínimo para que uma mudança seja compreensível, reproduzível e legal.

## Antes de começar

1. Verifique se a issue já existe.
2. Abra uma issue descrevendo o objetivo, o comportamento atual e o resultado esperado.
3. Para mudanças grandes, discuta a abordagem antes de investir em uma implementação extensa.

## Regras sobre o jogo original

- Não inclua APKs, XAPKs, dumps de save, bancos de dados, assets, textos, áudios ou imagens extraídos do jogo.
- Não publique credenciais, identificadores de contas, tokens ou dados pessoais.
- Não desenvolva mecanismos para burlar licenciamento, verificações de integridade, criptografia ou controles de acesso.
- Mantenha a atribuição à equipe criadora do jogo em qualquer documentação nova.
- Inclua apenas código próprio ou material cuja licença e autorização tenham sido verificadas.

## Ambiente de desenvolvimento

```bash
sudo apt install build-essential pkg-config libsdl2-dev libsdl2-image-dev libfreetype-dev
make clean
make
```

O alvo `fcm26` não depende de SDL. O alvo `fcm26-sdl` exige SDL2, SDL2_image e FreeType2.

## Fluxo de trabalho

1. Crie um branch descritivo a partir de `main`.
2. Faça alterações pequenas e focadas.
3. Use o estilo existente do código: quatro espaços em C++, nomes descritivos e funções pequenas quando possível.
4. Compile sem introduzir novos avisos relevantes.
5. Execute o fluxo principal da mudança e documente como você o validou.
6. Atualize a documentação ou o changelog quando comportamento ou requisitos mudarem.
7. Abra um pull request e preencha o template.

## Commits

Use mensagens no formato Conventional Commits:

```text
feat: add transfer deadline validation
fix: preserve squad numbers when loading a season
docs: explain local dataset layout
refactor: split match engine from schedule
```

## Pull requests

Todo pull request deve:

- resolver uma issue ou explicar por que ela é necessária;
- conter apenas uma mudança lógica principal;
- passar na integração contínua;
- incluir testes ou passos manuais de validação;
- preservar as atribuições e licenças existentes;
- não incluir material proprietário ou dados pessoais.

## Decisões técnicas

Mudanças de formato de dados, persistência, arquitetura ou licença devem ser documentadas. Use [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) e [`PORTING.md`](PORTING.md) como referência.

Ao submeter uma contribuição, você declara que possui autorização para fazê-la e concorda em licenciá-la sob a licença MIT do projeto.
