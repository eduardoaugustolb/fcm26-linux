# Como contribuir

Comece pelo [roteiro técnico](docs/ROADMAP.md). Procure uma issue existente antes de propor uma etapa e registre o comportamento que quer observar, os arquivos afetados e um teste reproduzível.

## Preparar o ambiente

Em Linux x86-64, instale os [pré-requisitos](README.md#testar-sem-o-jogo) e execute na raiz do checkout.

```bash
bun run setup
make check
```

Use Bun como runtime do projeto. O tradutor e o oráculo usam componentes nativos e Python preparados pelo fluxo do repositório. Mantenha as dependências fixadas por versão e hash.

## Projetar uma alteração

1. Leia a [arquitetura](docs/ARCHITECTURE.md) e o [protocolo de verificação](docs/STATIC_RECOMP.md).
2. Isole a mudança em uma branch dedicada. Use uma fixture sintética que possa ser executada em CI e inclua ao menos um caso onde a versão incorreta deve falhar.
3. Confirme as duas arquiteturas ao adicionar uma rotina. Valide os efeitos observáveis com os binários do usuário e o código gerado. Preserve as verificações anteriores.
4. Execute `make check-fast` com os arquivos preparados para o commit e `make check` antes do PR. Siga as [regras de qualidade](docs/QUALITY.md) para os limites, a coautoria e a evidência de merge.

## O que pode ir ao repositório

Envie somente código próprio, testes sintéticos e documentação que tenha autorização para compartilhar. Atribua o jogo original a Gameplay Group / GoPlayGames. Mantenha fora do Git pacotes, bibliotecas, diretórios extraídos, código gerado, saves, dados pessoais e material de terceiros sem permissão. Remova caminhos privados e identificadores dos logs antes de compartilhá-los.

Preserve os controles de acesso, licenciamento e integridade do aplicativo. Documente dependências externas que impedirem uma execução. Para reportar uma vulnerabilidade siga a [política de segurança](SECURITY.md).
