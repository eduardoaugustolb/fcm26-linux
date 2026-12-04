# Datasets e saves

## Princípio

Este repositório não contém bancos de dados, saves ou arquivos extraídos do jogo original. Todo material necessário para executar a simulação com conteúdo real deve permanecer local e ser obtido por meios autorizados.

## Layout esperado

Os loaders de `src/data.cpp` e `src/game.cpp` procuram, entre outros:

```text
extracted/datasets/assets/
├── ClubsBinary.csd
├── DataSet1/
│   ├── PlayerBinary.csd
│   └── StaffBinary.csd
└── DataSet2/
    ├── PlayerBinary.csd
    └── StaffBinary.csd
```

Alguns caminhos alternativos são reconhecidos pelo código para facilitar trabalhos locais. Se `ClubsBinary.csd` não for encontrado, o programa informa os diretórios examinados.

## Fluxo local

1. Obtenha uma cópia legítima do jogo por um canal autorizado.
2. Faça a extração dos dados em uma máquina local, respeitando os termos aplicáveis.
3. Mantenha os resultados em `extracted/`, que está no `.gitignore`.
4. Execute o port a partir da raiz do repositório para que os caminhos padrão sejam encontrados.
5. Verifique se a tela inicial identifica os clubes e a temporada carregados.

## Saves

O arquivo `fcm26-save.txt` do material de análise é um save local e não é versionado. Saves podem conter dados de progressão, contas ou outras informações sensíveis. Não anexe saves a issues ou pull requests.

O formato oficial de save ainda não é uma API estável deste port. O trabalho futuro nessa área deve priorizar leitura segura, migração e compatibilidade, sem publicar arquivos de usuários.

## Limpeza

Para remover artefatos locais não versionados, revise cuidadosamente antes de apagar. O repositório usa `.gitignore`, mas a remoção de dados do jogo é responsabilidade do usuário.
