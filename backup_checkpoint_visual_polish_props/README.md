# Pega Totó!

Jogo 3D acadêmico desenvolvido em **C++14 + OpenGL + GLU + FreeGLUT** como Trabalho Final da disciplina de **Computação Gráfica** da **Universidade Federal do Piauí (UFPI — 2026.2)**.

> **Título oficial:** **Pega Totó!** (antigo título provisório *Fur Away*).  
> **Status atual:** **Fase 3.4 (Trampolins, Muros Altos e Saltos Impulsionados) concluída e verificada tecnicamente** (`all`, `release` estático autocontido com `-fno-ipa-cp`, **127/127** testes *headless* aprovados com zero warnings e **3/3** *smoke tests* FreeGLUT validados com `ExitCode=0` em Modo Fuga e Modo Resgate com `F5` + `F3`). Veículos móveis (Etapa 3.3.4 opcional) seguem adiados para preservar estabilidade e prazo. Aguardando validação visual/jogável humana e autorização para iniciar a **Fase 4 (modelos `.obj`/`.mtl`, texturas via `stb_image.h` e polimento visual *cozy*)**.

---

## Modos de Jogo e Seleção de Cachorro

**Pega Totó!** oferece dois modos selecionáveis a partir do menu principal (**`Menu principal → Jogar → Seleção do modo → Seleção de personagens → Partida`**), compartilhando o mesmo motor 3D, cenário procedural reciclável, catálogo extensível de cachorros (`DogCatalog`), catálogo de avatares da tutora (`OwnerCatalog`), sistema de colisões 3D e estética **low-poly, cartoon e cozy**:

- **Personagem padrão:** **Poodle** (representado por proxy geométrico provisório de volumes arredondados).
- **Seleção cosmética e extensível:** o catálogo `DogCatalog` (`DogBreed` + `DogAppearance`) separa metadados visuais/assets dos atributos físicos (`CharacterProfile`). Na Fase 3.2, apenas o **Poodle** está registrado e disponível; todas as raças futuras compartilharão integralmente os mesmos atributos físicos (`0,65 m` em pé / `0,32 m` agachado), colisões, passagens exclusivas e IAs.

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

---

## Documentação do Projeto

- [docs/ENVIRONMENT.md](docs/ENVIRONMENT.md) — Auditoria empírica do ambiente, compiladores e bibliotecas (registro histórico da Fase 0).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Arquitetura multimodal, `CharacterProfile`, `DogCatalog`, `OwnerAI`, `DogAI`, `LaneNavigation`, colisões, geração procedural e reciclagem.
- [docs/GDD.md](docs/GDD.md) — Game Design Document completo dos dois modos, seleção cosmética de cachorros, controles, petiscos, captura, HUD e telas finais.
- [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) — Matriz de rastreabilidade dos requisitos acadêmicos da UFPI.
- [docs/ROADMAP.md](docs/ROADMAP.md) — Cronograma incremental (Fases 0 a 5 até 08/12/2026).
- [AGENTS.md](AGENTS.md) — Convenções e restrições técnicas para agentes e desenvolvedores.
- [LICENSES.md](LICENSES.md) — Licenças do código-fonte e atribuições de terceiros.

---

## Ambiente Alvo e Comandos de Compilação (Validados na Fase 3.4)

- **Toolchain fixado no `Makefile`:** `C:\MinGW\bin\g++.exe` (`MinGW.org GCC 6.3.0-1`, x86 32-bit, `-std=c++14 -Wall -Wextra -Wpedantic`, single-threaded) + `C:\MinGW\bin\mingw32-make.exe`.
- **Bibliotecas:** OpenGL 1.1 (`opengl32`), GLU (`glu32`) e FreeGLUT (`freeglut` / `freeglut_static`).
- **Nota release GCC 6.3.0:** `RELEASE_CXXFLAGS` inclui `-fno-ipa-cp` para prevenir corrupção de pilha em clones `.constprop` de métodos `thiscall` sob `-O2` no MinGW x86 32-bit; métodos auxiliares puros de `HUD` permanecem `static`.

Execute a partir da raiz do projeto:

```powershell
# Limpar artefatos de compilacao em build/
C:\MinGW\bin\mingw32-make.exe clean

# Build de desenvolvimento (dinamico -> build\fur_away.exe)
C:\MinGW\bin\mingw32-make.exe all

# Build de entrega otimizado e estatico (autocontido -> build\fur_away_release.exe)
C:\MinGW\bin\mingw32-make.exe release

# Compilar e executar os 127 testes automatizados headless (sem contexto OpenGL)
C:\MinGW\bin\mingw32-make.exe test
```

### Execução dos binários

```powershell
.\build\fur_away.exe
.\build\fur_away_release.exe
.\build\fur_away_tests.exe
```

### Compilação e Execução no Linux (Ubuntu / Debian)

O `Makefile` principal permanece configurado para o toolchain Windows/MinGW da disciplina, mas o código C++14 é portável e pode ser compilado e executado nativamente no Linux com `g++` e FreeGLUT.

Caso ainda não tenha as bibliotecas instaladas:

```bash
sudo apt install build-essential freeglut3-dev libglu1-mesa-dev
```

A partir da raiz do projeto (`FurAway/`):

```bash
# Criar pasta de build
mkdir -p build

# Compilar e executar o jogo
g++ -std=c++14 -O2 -Wall -Wextra -Wpedantic -Isrc \
  src/core/*.cpp src/gameplay/*.cpp src/assets/*.cpp src/graphics/*.cpp src/app/main.cpp \
  -o build/fur_away -lglut -lGLU -lGL

./build/fur_away

# Compilar e executar os testes automatizados headless
g++ -std=c++14 -g -O0 -Wall -Wextra -Wpedantic -Isrc -Itests \
  src/core/*.cpp src/gameplay/*.cpp src/assets/ObjLoader.cpp src/assets/ImageLoader.cpp tests/*.cpp \
  -o build/fur_away_tests

./build/fur_away_tests
```

### Renomeação manual opcional do diretório raiz

O `Makefile` e os caminhos internos utilizam exclusivamente caminhos relativos (`src/...`, `tests/...`, `assets/...`). Caso o diretório raiz do workspace ainda esteja nomeado `PawAndDisorder` no disco, ele pode ser renomeado manualmente para `FurAway` após fechar o IDE e encerrar qualquer processo em execução na pasta — sem necessidade de alterar o `Makefile` ou o código-fonte.

---

## Controles Disponíveis na Fase 3.4

### Menu Inicial (`Menu`: `Jogar` → Seleção de Modo → Seleção do Cachorro, `Instrucoes`, `Recordes`, `Sair`)
| Entrada | Ação |
| --- | --- |
| `Mouse` (mover / roda) ou `W` / `S` / `↑` / `↓` | Navegar e destacar botões no Menu principal, `ModeSelect` e `DogSelect` |
| `A` / `D` ou `←` / `→` ou clique em `<` / `>` | Alternar cachorro na tela **Seleção do Cachorro** (`DogSelect`) |
| `Clique Esquerdo` ou `Enter` / `Espaço` | Acionar botão / avançar de `ModeSelect` para `DogSelect` / iniciar partida |
| `I` | Abrir / fechar instruções (a partir do Menu principal) |
| `Clique Direito` *(subtelas)* / botão `< Voltar` / `ESC` / `M` | Voltar um nível (`DogSelect` → `ModeSelect` → `Main`) ou encerrar aplicação (na tela inicial) |

### Em Partida (`Playing`)
| Entrada | Modo Fuga (`Escape`) | Modo Resgate (`Rescue`) |
| --- | --- | --- |
| `A` / `←` | Faixa esquerda | Faixa esquerda |
| `D` / `→` | Faixa direita | Faixa direita |
| `W` / `↑` / `Espaço` | Saltar (sem salto duplo) | Saltar (sem salto duplo) |
| `S` / `↓` | Agachar (`0,32 m`) / *fast-fall* no ar | Deslizar (`0,92 m`) / *fast-fall* no ar |
| `E` ou `Clique Esquerdo` | Ativar **Modo Travessura** (`100%` energia) | **Oferecer petisco** (alcance `<= 20 m`) |
| `F` ou `Clique Direito` | — | **Tentar capturar manualmente** o cachorro |
| `P` / `ESC` | Pausar partida | Pausar partida |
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

---

## Limitações Atuais (Fase 3.4)

- **Veículos móveis (Etapa 3.3.4 opcional) adiados:** todos os caminhões, vans, reboques, trampolins e muros são estáticos, priorizando estabilidade física, previsibilidade e cumprimento do prazo acadêmico.
- **Apenas Poodle disponível:** o catálogo `DogCatalog` está pronto para novas raças sem modificar IAs ou física, mas somente `DogBreed::Poodle` está registrado no jogo nesta etapa.
- **Geometria provisória:** personagens, veículos transitáveis, rampas, trampolins, muros altos, obstáculos e cenário ainda utilizam proxies geométricos em OpenGL 1.1 (sem modelos `.obj`/`.mtl` nem texturas externas / `stb_image.h`, planejados exclusivamente para a Fase 4).
- **Persistência da seleção:** a escolha da raça permanece válida durante a sessão e reinícios, mas não é gravada em disco (os recordes continuam associados exclusivamente ao modo de jogo em `highscore.dat` e `rescue_record.dat`).
