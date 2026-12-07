---
name: fcm26-game-ui
description: Direção artística, design system e padrões de UI/UX de videogame esportivo AAA (Sports Editorial + Broadcast Graphics) para o FCM26.
---

# FCM26 Game UI/UX — Game First, Web Second

Use esta skill ao projetar, implementar ou revisar qualquer tela da interface do FCM26.

## 1. Princípio Fundamental
- **Game first, web second.** A interface deve parecer um videogame esportivo (EA Sports FC, Football Manager, eFootball, NBA 2K), **nunca** um dashboard SaaS, painel administrativo ou formulário de cadastro.
- Proibido: containers centralizados com `max-width` estreito, cards arredondados envolvendo tudo, pílulas de checkout, `<select>` nativo sem estilo, gradientes azulados genéricos e espaços vazios sem composição.

## 2. Design System & Tokens
- **Fundo principal:** `#101114`
- **Superfícies:** `#191B20`
- **Superfícies elevadas:** `#23262C`
- **Acento primário (FCM26):** `#FF961F` (uso estratégico: seleção ativa, barras laterais, foco, CTAs principais)
- **Texto principal:** `#F5F5F5`
- **Texto secundário:** `#9A9EA6`
- **Divisórias:** `#30343B`
- **Tipografia:** títulos esportivos condensados em caixa alta (`Barlow Condensed` / `Impact` / sans condensada), corpo limpo (`Inter` / system sans), telemetria e números em `monospace`.
- **Geometria:** ângulos retos/discretos, recortes diagonais (`clip-path`), divisórias horizontais `1px solid #30343B`, indicadores laterais de seleção (`3px solid #FF961F`), sem bordas arredondadas excessivas.

## 3. Composição em Tela Cheia & 3D
- Ocupe **100% da viewport** com camadas de profundidade (iluminação procedural, pedestal/sombra de contato, HUD superior e barra inferior de comandos).
- Na criação de treinador e na partida 3D, o modelo 3D deve ser **protagonista em grande escala**, integrado ao ambiente sem caixa/borda de visualizador.
- Sempre garanta que `WebKitSecurityManager` permita o esquema `fcm26://` para `fetch()` de `.obj` e que o `WebGL` tenha iluminação de estúdio + fallback gracioso.

## 4. Interação & Motion de Videogame
- Navegação completa por **teclado** (`ArrowUp`/`ArrowDown` para linhas, `ArrowLeft`/`ArrowRight` para opções, `Enter` confirmar, `Esc` voltar, `R` aleatorizar) além do mouse.
- Barra inferior consistente exibindo atalhos reais (`[ESC] Voltar`, `[R] Aleatorizar`, `[ENTER] Continuar`).
- Transições sutis baseadas em `transform` e `opacity`, entrada escalonada leve e respeito a `prefers-reduced-motion`.

## 5. Checklist de Validação Visual
- Testar em `1366×768`, `1920×1080` e `2560×1440`.
- Conferir: protagonista 3D visível e bem iluminado, zero aparência de SaaS, zero texto ilegível, todas as ações funcionais.
