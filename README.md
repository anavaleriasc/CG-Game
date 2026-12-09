# Pega Totó!

Jogo 3D acadêmico desenvolvido em **C++14 + OpenGL + GLU + FreeGLUT** como Trabalho Final da disciplina de **Computação Gráfica** da **Universidade Federal do Piauí (UFPI — 2026.2)**.

> **Título oficial:** **Pega Totó!**
> **Status atual:** o Lote 2 acrescenta tipografia TrueType por atlas, páginas de UI e ajustes visuais. A validação completa e as capturas devem ser executadas pelos comandos abaixo; este documento não declara resultados de testes ainda não verificados.

### Capturas reais (Ubuntu, OpenGL 1.1, 1280×720)

| | |
| --- | --- |
| ![Tela inicial](docs/screenshots/01_start_menu.png) | ![Instruções — controles](docs/screenshots/02_instructions_tab1_controls.png) |
| ![Seleção de modo](docs/screenshots/02_mode_select.png) | ![Personagens](docs/screenshots/02b_character_select.png) |
| ![Instruções — Modo Fuga](docs/screenshots/03_instructions_tab2_escape.png) | ![Instruções — Modo Resgate](docs/screenshots/04_instructions_tab3_rescue.png) |
| ![Conquistas](docs/screenshots/05_achievements_screen.png) | ![Recordes](docs/screenshots/06_records_screen.png) |
| ![Cutscene — borboleta](docs/screenshots/07_intro_cutscene_butterfly.png) | ![Cutscene — cachorro se solta](docs/screenshots/07b_intro_cutscene_breakfree.png) |
| ![Modo Fuga — treino guiado e power-ups](docs/screenshots/08_escape_onboarding_and_powerups.png) | ![Modo Resgate — dock de ações](docs/screenshots/09_rescue_hud_and_skills.png) |
| ![Fim de jogo com missões](docs/screenshots/10_end_screen_summary.png) | |

As imagens listadas são capturas da versão anterior da interface; regenere-as com `DISPLAY=:0 ./build/pega_toto --capture-showcase docs/screenshots` (gera `.bmp`; converta para `.png` com Pillow).

---

## Modos de Jogo e Seleção de Cachorro

**Pega Totó!** oferece dois modos (**`Menu principal → Jogar → Seleção do modo → Partida`**) e uma página opcional **Personagens** para selecionar a dupla antes de jogar. A seleção de personagens também pode ser aberta diretamente pelo menu principal; **Confirmar** salva a dupla e retorna ao menu. A escolha persiste ao trocar de modo e reiniciar. Ambos compartilham o motor 3D, cenário procedural reciclável, `DogCatalog`, `OwnerCatalog` e colisões 3D:

- **Personagem padrão:** **Poodle** (representado por proxy geométrico provisório de volumes arredondados).
- **Raças selecionáveis:** Poodle (**Bela**), Corgi (**Pipoca**), Husky (**Thor**) e Beagle (**Mel**). O catálogo `DogCatalog` (`DogBreed` + `DogAppearance`) separa metadados visuais/assets dos atributos físicos (`CharacterProfile`); nenhuma raça altera colisões, habilidades ou IAs.

### 1. Modo Fuga (`GameMode::Escape` — Protagonista: Cachorro selecionado)
- **Objetivo:** controlar o cachorro selecionado e fugir da tutora (`OwnerAI`, FSM autônoma de 5 estados: `CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`) pelo maior tempo possível, acumulando pontuação (`Pontuação = floor(distância) + 10 × biscoitos`) e superando o recorde salvo em `highscore.dat`.
- **Habilidades:** 3 faixas (`A`/`D` ou `←`/`→`), salto (`W`/`↑`/`Espaço`), agachamento (`S`/`↓`, altura `0,32 m` sob `OVERHEAD_DUCKABLE` de `0,46 m`), *fast-fall*, passagem livre por portões exclusivos (`NARROW_PASSAGE`, `0,82 m`) e **Modo Travessura** (`E` com `100%` de energia: `1,30×` velocidade por `4,0 s`, sem invulnerabilidade).
- **Derrota (`GameOver`):** colisão **frontal** grave (`HIGH_BLOCKING` ou frente de veículos), 2ª colisão leve dentro da janela de vulnerabilidade de `5,0 s` (incluindo batidas **laterais** em obstáculos altos/veículos, que empurram de volta à faixa anterior como tropeço leve), ou captura 3D pela tutora (`OwnerCapture`, exigindo alinhamento longitudinal, lateral, vertical e linha livre).

### 2. Modo Resgate (`GameMode::Rescue` — Protagonista: Tutora)
- **Objetivo:** controlar a tutora para perseguir o cachorro selecionado (controlado pela **`DogAI`** autônoma — FSM de 5 estados: `RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`), coletar e oferecer petiscos estrategicamente e efetuar a **captura manual (`F`)** no menor tempo possível (recorde independente em `rescue_record.dat`).
- **Física e geometria da tutora:** altura em pé `1,72 m` e deslizando `0,92 m` (passa sob barreiras suspensas adaptadas de `1,15 m`, mas **não** atravessa `NARROW_PASSAGE` de `0,82 m`, cuja colisão é grave mesmo deslizando).
- **Petiscos (`E`):** inventário de `0` a `5`, alcance de `20 m`, duração de atração `2,0 s` (`-35%` velocidade do cachorro, preservada durante desvios e sobre plataformas elevadas da `DogAI` sem teletransporte), cooldown de `4,0 s` e **sem consumo** quando fora de alcance.
- **Perseguição sem ultrapassagem:** a tutora nunca ultrapassa o cachorro (`chaseDistance >= 0,72 m`), encostando diretamente na janela de captura (`[0,72 m .. 1,55 m]`) sem teletransporte.
- **Vitória (`Victory`):** pressionar **`F`** quando `PRESSIONE F PARA CAPTURAR!` estiver ativo (alinhamento longitudinal, lateral, vertical `|ΔY| <= 0,95 m` e sem obstáculo ou veículo sólido entre tutora e cachorro).
- **Derrota (`GameOver`):** colisão grave (`HIGH_BLOCKING`, `NARROW_PASSAGE` ou paredes sólidas de veículos/rampas), 2ª colisão leve na vulnerabilidade de `5,0 s`, ou fuga do cachorro além de `40 m` (`DogEscaped`).

### 3. Dimensão Vertical — Rampas, Plataformas Elevadas, Trampolins e Muros Altos (Fases 3.3 e 3.4)
- **Superfícies transitáveis (`WalkableSurface`):** suporte físico contínuo a `Ground` (`Y = 0`), `FlatPlatform` e `Ramp` linear `h(t) = h0 + (h1 - h0)·t`, com aterrissagem contínua anti-tunneling (inclusive em *fast-fall*) e queda natural ao sair das bordas sem teletransporte.
- **Estruturas elevadas (Fase 3.3):** `ACCESS_RAMP` (subida automática sem saltar, inclinação `<= 20,6°`), `PARKED_TRUCK` (`2,25 m`, exige rampa, trampolim ou escalada intermediária), `PARKED_VAN` (`1,52 m`), `LOADING_TRAILER` (`0,78 m`) e `CONSTRUCTION_PLATFORM` (`1,35 m`), com biscoitos/petiscos em 3D no solo, em rampas, em tetos e em arcos de salto.
- **Trampolins, muros altos e saltos impulsionados (Fase 3.4):**
  - **`TRAMPOLINE`** (`1,90 m × 1,80 m`, lona elástica a `Y = 0,24 m` acima da base — instalável no solo ou sobre plataformas): ativação automática ao correr ou aterrissar sobre a lona (sem precisar pressionar Espaço), trava anti-duplicação por entidade (`Player`, `OwnerAI`, `DogAI`), animação elástica de compressão/rebote e impulso vertical real (`v0 = 15,80 m/s`, `~1,55×` o salto normal `10,2 m/s`, pico discreto `~4,57 m` a 60 Hz e tempo de voo `~1,12 s`).
  - **`HIGH_WALL`** (`1,92 m × 2,60 m × 0,52 m`, estilos tijolo residencial, cerca alta de madeira e tapume de obra): obstáculo sólido **não transitável** acima do salto convencional (`~1,77 m`), superável apenas por **salto impulsionado** ou desvio de faixa; impacto frontal ou sobre o topo resulta em `MajorCollision` (`GameOver`, sem invulnerabilidade artificial durante o voo), enquanto batida lateral aplica rebote leve (`Minor`).
  - **Padrões procedurais de trampolim (3.4 A–F) + Pista de Depuração (`F5`):** 6 padrões validados matematicamente pela janela balística discreta (`computeBoostedWallClearance`) para velocidades penalizada, normal e Modo Travessura (`TrampolineIntro`, `TrampolineRewardArc`, `TrampolineToTruck`, `TrampolineWallToPlatform`, `TrampolineRouteChoice` e `TrampolineElevated`), arcos elevados de biscoitos/petiscos no ar e percurso determinístico completo acessível pela tecla **`F5`** (mutuamente exclusivo com **`F4`**).
- **Padrões verticais (3.3 A–F) + Percurso de Depuração (`F4`):** 6 padrões verticais de rampas e veículos validados pela física de salto preservando sempre rota segura no solo (`|Δlane| <= 1`) e percurso determinístico acessível pela tecla **`F4`**.

### 4. Expansão Final de Gameplay (experiência do jogador)

Foco em clareza, ritmo progressivo e baixa sobrecarga cognitiva. **Não há skate/hoverboard**, nem Brinquedo Sonoro, Apito, Saco de Petiscos, Impulso de Corrida, Pegadas ou Biscoito Dourado.

- **Cutscene inicial da borboleta (`5,20 s`, 4 etapas, pulável):** passeio na coleira (`0–1,60 s`) → borboleta voa perto do cachorro com câmera aproximada (`1,60–2,85 s`) → cachorro se solta e a tutora reage (`2,85–4,00 s`) → transição suave para a câmera de corrida. Mesma motivação nos dois modos; pular com `Espaço`/`Enter`/`ESC`, clique ou botão **Pular**.
- **Treino guiado (onboarding):** na primeira partida de cada modo, velocidade reduzida (`0,72×`) e uma dica por vez (trocar faixa → saltar → deslizar → habilidade do modo), retornando a `1,0×` em rampa de `2,5 s`. Pular com `Tab` ou botão **[TAB] Pular**; reativável em *Instruções → Rever Guia Lento*.
- **Interfaces:** menu principal com câmera panorâmica animada, arte de fundo gerada localmente, botões com hover e modal **Sair** (Confirmar/Cancelar); a fonte Noto Sans é renderizada por atlas TrueType OpenGL 1.1. As páginas **Habilidades**, **Recordes**, **Conquistas**, **Instruções** (3 abas), **Modo** e **Personagens** têm navegação por botão, `ESC` e clique direito.
- **Eventos de gameplay (`src/core/GameplayEvents.h`):** fila leve com 21 tipos (`CookieCollected`, `ObstacleCleared`, `TrampolineActivated`, `PowerUpCollected`, `MischiefActivated`, `ObjectDestroyed`, `TreatUsed`, `FavoriteToyUsed`, `DogCalled`, `DogCaptured`, `DistanceMilestone`, `RunFinished`, …) que alimentam combos, missões, conquistas, partículas e estatísticas.
- **Modo Fuga — power-ups:** **Coleira Protetora** (`15 s`, absorve 1 colisão com deslocamento seguro), **Superpulo — Botinhas** (`8 s`, impulso `1,26×`), **Superfaro** (`10 s`, atrai biscoitos em `4 m`, respeitando oclusão sólida) e **Modo Travessura**. Travessura destrói os obstáculos que colidem com o cachorro e mantém combo/partida; props ambientais de lama e aspersor também são desativados ao contato.
- **Sistema de combos (Fuga):** `1×` (0–4 ações), `2×` (5–9), `3×` (10–19), `4×` (20+); expira após `8 s` sem ação válida ou em colisão prejudicial.
- **Modo Resgate — habilidades:** `[E]` Petisco (até 5, `20 m`, `-35%` por `2 s`), `[T]` Brinquedo Favorito (até 2, `-35%` por `3 s`), `[Q]` Chamado pelo nome (`12 m`, recarga `12 s`, hesitação de `1 s`), `[F]` captura manual. Lentidões simultâneas não se empilham (`SpeedComposer`: prevalece a mais forte, com limites mínimo/máximo). A `DogAI` troca de faixa em curva suave (orientação do corpo e da cabeça).
- **Ambiente dinâmico:** poça de lama, irrigador, bola rolante e cancela temporizada (sempre com faixa segura aberta); eventos leves (`Festival de Biscoitos`, `Dia de Mudança`) afetam apenas segmentos futuros.
- **Progressão:** 3 missões por partida compatíveis com o modo e 8 conquistas persistentes em `achievements.dat` (`PAW_ACH_V1`, com fallback seguro e aviso em `stderr` se corrompido).
- **Props 3D novos:** `assets/models/Gameplay_Expansion_Props.obj` gerado via UPBGE 0.30 (`scripts/generate_gameplay_props_upbge.py`), carregado pelo `AssetManager` com fallback procedural. As diferenças de porte/focinho dos cães são transformações visuais; modelos base da tutora e do cenário e toda a física permanecem inalterados.

Todos os parâmetros de balanceamento ficam centralizados em [`src/core/GameConfig.h`](src/core/GameConfig.h) (ex.: `kProtectiveCollarDuration`, `kSuperJumpImpulseMultiplier`, `kSuperScentRadius`, `kComboTier2Count`, `kRescueCallRange`, `kOnboardingSlowSpeedFactor`, `kIntroCutsceneDuration`).

---

## Documentação do Projeto

- [docs/ENVIRONMENT.md](docs/ENVIRONMENT.md) — Auditoria empírica do ambiente, compiladores e bibliotecas (registro histórico da Fase 0).
- [docs/MACOS.md](docs/MACOS.md) — Guia de compilação e execução nativa no macOS (Apple Silicon M1–M4 e Intel).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Arquitetura multimodal, `CharacterProfile`, `DogCatalog`, `OwnerAI`, `DogAI`, `LaneNavigation`, colisões, geração procedural e reciclagem.
- [docs/GDD.md](docs/GDD.md) — Game Design Document completo dos dois modos, seleção cosmética de cachorros, controles, petiscos, captura, HUD e telas finais.
- [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) — Matriz de rastreabilidade dos requisitos acadêmicos da UFPI.
- [docs/ROADMAP.md](docs/ROADMAP.md) — Cronograma incremental (Fases 0 a 5 até 08/12/2026).
- [AGENTS.md](AGENTS.md) — Convenções e restrições técnicas para agentes e desenvolvedores.
- [LICENSES.md](LICENSES.md) — Licenças do código-fonte e atribuições de terceiros.

---

## Ambiente Alvo e Comandos de Compilação (Linux / Ubuntu)

- **Toolchain:** `g++`, `-std=c++14 -Wall -Wextra -Wpedantic`, single-threaded; o Makefile seleciona receitas Linux ou Windows/MinGW automaticamente.
- **Bibliotecas:** Linux usa OpenGL 1.1 fixed-function, GLU e FreeGLUT (`-lglut -lGLU -lGL`); Windows usa FreeGLUT, GLU e OpenGL do MinGW.
- **Release:** `-O2 -fno-ipa-cp -DNDEBUG` (flag preservada das correções anteriores); auxiliares puros do `HUD` permanecem `static`.

Dependências (caso ainda não instaladas):

```bash
sudo apt install build-essential freeglut3-dev libglu1-mesa-dev
```

A partir da raiz do projeto:

```bash
make -j$(nproc) all release test  # validar debug, release e testes headless

# Builds e testes separados, se preferir:
make -j$(nproc) all      # build/pega_toto          (debug)
make -j$(nproc) release  # build/pega_toto_release  (otimizado)
make -j$(nproc) test     # build/pega_toto_tests (headless, sem janela)

./build/pega_toto
./build/pega_toto_release


# Opcional: regenerar as capturas de tela da documentação
DISPLAY=:0 ./build/pega_toto --capture-showcase docs/screenshots
```

### Compilação no macOS (Apple Silicon e Intel)

O projeto compila nativamente no macOS usando os frameworks `OpenGL` e `GLUT` da Apple (`clang++`) ou FreeGLUT via Homebrew (`USE_FREEGLUT=1`), com áudio nativo via `afplay`. Consulte o guia completo em [docs/MACOS.md](docs/MACOS.md):

```bash
xcode-select --install
make -j$(sysctl -n hw.ncpu) all release test
./build/pega_toto
```


### Renomeação manual opcional do diretório raiz

O `Makefile` e os caminhos internos utilizam exclusivamente caminhos relativos (`src/...`, `tests/...`, `assets/...`). Caso o diretório raiz do workspace ainda esteja nomeado `PawAndDisorder` no disco, ele pode ser renomeado manualmente para `PegaToto` após fechar o IDE e encerrar qualquer processo em execução na pasta — sem necessidade de alterar o `Makefile` ou o código-fonte.

---

## Controles

### Menu Inicial (`Jogar` → Seleção de Modo; `Personagens`, `Instruções`, `Habilidades`, `Recordes`, `Conquistas`, `Sair`)
| Entrada | Ação |
| --- | --- |
| `Mouse` (mover / roda) ou `W` / `S` / `↑` / `↓` | Navegar e destacar botões no Menu principal, `ModeSelect` e `CharacterSelect` |
| `A` / `D` ou `←` / `→` ou clique em `<` / `>` | Alternar cachorro na tela **Seleção do Cachorro** (`DogSelect`) |
| `Clique Esquerdo` ou `Enter` / `Espaço` | Acionar botão / confirmar seleção |
| `Personagens` | Abrir a seleção opcional simultânea de cachorro e tutora |
| `I` | Abrir / fechar instruções (a partir do Menu principal) |
| `1` / `2` / `3` ou clique nas abas | Trocar aba das Instruções; botão **Rever Guia Lento** reativa o treino guiado |
| Botão `< Voltar` / `ESC` / `M` / clique direito *(subtelas)* | Voltar ao menu anterior |
| `Sair` → `Enter` / clique em **Confirmar** | Abrir e confirmar o encerramento |
| `ESC` / clique em **Cancelar** | Cancelar o encerramento; `ESC` no menu principal abre o modal |

### Em Partida (`Playing`)
| Entrada | Modo Fuga (`Escape`) | Modo Resgate (`Rescue`) |
| --- | --- | --- |
| `A` / `←` | Faixa esquerda | Faixa esquerda |
| `D` / `→` | Faixa direita | Faixa direita |
| `W` / `↑` / `Espaço` | Saltar (sem salto duplo) | Saltar (sem salto duplo) |
| `S` / `↓` | Agachar (`0,32 m`) / *fast-fall* no ar | Deslizar (`0,92 m`) / *fast-fall* no ar |
| `E` ou `Clique Esquerdo` / botão `[E]` | Ativar **Modo Travessura** (`100%` energia) | **Oferecer petisco** (alcance `<= 20 m`) |
| `T` / botão `[T]` | — | **Brinquedo favorito** |
| `Q` / botão `[Q]` | — | **Chamar pelo nome** (`<= 12 m`) |
| `F` ou `Clique Direito` / botão `[F]` | — | **Tentar capturar manualmente** o cachorro |
| `Tab` / botão `[TAB] Pular` | Pular o treino guiado | Pular o treino guiado |
| `P` / `ESC` / botão `[P] Pausa` | Pausar partida | Pausar partida |
| `R` | Reiniciar modo atual (preserva raça escolhida) | Reiniciar modo atual (preserva raça escolhida) |

### Pausa (`Paused`), Derrota (`GameOver`) e Vitória (`Victory`)
| Entrada | Ação |
| --- | --- |
| Clique em `[P] Retomar` ou `P` / `ESC` *(em Pausa)* | Retomar partida |
| Clique em `Jogar Novamente` ou `Enter` / `Espaço` / `R` *(em Game Over ou Vitória)* | Jogar novamente no mesmo modo (preserva raça escolhida) |
| Clique em `[R] Reiniciar` ou `R` *(em Pausa)* | Reiniciar modo atual |
| Clique em `Voltar ao Menu` / `[M] Menu` ou `M` *(em Pausa, Game Over ou Vitória)* / `ESC` *(em Game Over ou Vitória)* | Voltar ao Menu inicial |

### Atalhos Técnicos Globais (qualquer estado)
| Tecla | Ação |
| --- | --- |
| `C` | Alternar câmera (`3a Pessoa` / `Lateral` / `Longe (Alta)`) |
| `F1` | Ativar / desativar iluminação (`GL_LIGHTING`) |
| `F2` | Alternar sombreamento (`GL_SMOOTH` / `GL_FLAT`) |
| `F3` | Painel técnico completo (modo, raça/asset, FSM da IA, altura `Y`/`Vy`, origem do salto `NORMAL`/`TRAMPOLINE`, impulso/ápice previsto/tempo de voo, distância ao muro próximo, superfície/inclinação, contato, plataformas/rampas/trampolins/muros ativos, padrão ativo) e overlay 3D (AABBs, decks, normais de rampas, área ativa de trampolins, trajetória balística prevista e zona de aterrissagem) |
| `F4` | Ativar / desativar o **Percurso Vertical de Depuração** determinístico (estruturas e cenários da Fase 3.3) |
| `F5` | Ativar / desativar o **Percurso de Validação de Trampolins e Muros** determinístico (sequência de 4 estágios cobrindo trampolim+muro, arco de biscoitos, trampolim→caminhão, trampolim sobre plataforma elevada e desvio livre) |
| `F12` | Salvar captura do quadro atual em `docs/screenshots/manual_capture.bmp` |

---

## Limitações Atuais

- **Veículos móveis (Etapa 3.3.4 opcional) adiados:** caminhões, vans, reboques, trampolins e muros são estáticos.
- **Modelos:** as aparências selecionáveis usam meshes/peças carregadas quando disponíveis e fallback procedural; as novas diferenças de porte/focinho são apenas visuais e não alteram a física.
- **Persistência da seleção:** a raça escolhida vale durante a sessão, mas não é gravada em disco; recordes ficam em `highscore.dat` / `rescue_record.dat` e conquistas em `achievements.dat`.
- **Áudio:** não há sistema de som; o código não depende de APIs exclusivas do Windows.
- **Tipografia:** a fonte Noto Sans bundled é preferida; existem fallbacks de sistema para Windows/Linux e métricas CPU disponíveis sem contexto OpenGL.
- **Validação Windows:** o Makefile foi inspecionado com dry-run em Linux; compilação e execução nativas MinGW ainda precisam ser verificadas em Windows.
- **Props e rotas:** permanecem pendentes a destruição de geometrias de rampa durante Travessura, a validação de cada classe de veículo e prop dinâmico, e a cobertura dedicada de todas as rotas/eventos.

## Compilar no macOS (suporte ainda nao validado em um Mac)

Instale as Xcode Command Line Tools (`xcode-select --install`), caso ainda nao estejam instaladas. Na raiz do projeto, use um diretorio de build separado dos objetos Windows/Linux:

```sh
make BUILD_DIR=build/macos test
make BUILD_DIR=build/macos release
./build/macos/pega_toto_release
```

O Makefile detecta Darwin e usa Apple Clang em C++14 com os frameworks nativos GLUT e OpenGL (incluindo GLU). Este caminho nao requer FreeGLUT/Homebrew/XQuartz. Execute pela raiz do projeto para localizar `assets/`.

`src/graphics/OpenGLPlatform.h` centraliza os headers por plataforma e define `GL_SILENCE_DEPRECATION` no macOS. O encerramento libera os recursos antes de sair, pois o GLUT da Apple nao oferece `glutLeaveMainLoop`. Capturas usam `glutCheckLoop` no lugar de `glutMainLoopEvent`. Windows e Linux continuam usando FreeGLUT.

A compilacao e a execucao nativas no macOS ainda precisam ser verificadas; a validacao Windows nao substitui esse teste.
