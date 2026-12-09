# Roadmap de Desenvolvimento — Pega Totó!

**Início (Fase 0):** 03/12/2026  
**Entrega final (UFPI):** 08/12/2026 (**5 dias disponíveis**)

O cronograma adota entregas incrementais verticais (*vertical slices*) com prioridade absoluta para um **MVP funcional completo** preservado em todas as expansões. Ao final de cada etapa, o projeto deve compilar sem erros nem warnings, executar uma versão jogável progressivamente mais completa e manter a suíte de testes automatizados 100% verde.

---

## Visão Geral das Fases

| Fase | Data alvo | Objetivo central | Entregável principal |
| --- | --- | --- | --- |
| **Fase 0** | 03/12/2026 | Diagnóstico, arquitetura e documentação base | Documentação completa + `AGENTS.md` (**Concluída**) |
| **Fase 1** | 04/12/2026 | Fundação, build, loop 60 Hz, câmera, cenário reciclável, proxies e testes | Executáveis `all`/`release` + `13/13` testes *headless* (**Concluída**) |
| **Fase 2** | 05/12/2026 | Gameplay core: câmera ajustada, `Player`, `Collision` 3D, obstáculos (incl. `NARROW_PASSAGE`), biscoitos, Modo Travessura, progressão, pontuação/recorde e HUD | Executáveis jogáveis `all`/`release` + `34/34` testes *headless* (**Concluída**) |
| **Fase 3** | 06/12/2026 | `OwnerAI` autônoma (5 estados), colisões graves/leves/vulnerabilidade 5 s, animações e fluxo Menu/GameOver | **MVP funcional jogável completo** + P1 (`NARROW_PASSAGE` com desvio IA) + `73/73` testes *headless* (**Concluída**) |
| **Fase 3.1** | 06/12/2026 | Expansão multimodal: **Modo Resgate** (Tutora controlável, `DogAI`, petiscos, captura manual `F`, tela `Victory`, recordes independentes) | Dois modos completos jogáveis + `89/89` testes *headless* + 3 câmeras (`C`) (**Concluída**) |
| **Fase 3.2** | 06/12/2026 | Renomeação para **Pega Toto**, eliminação de acoplamento de raça, **Poodle** padrão, catálogo extensível `DogCatalog`, fluxo de seleção e rebalanceamento do Modo Resgate | `pega_toto.exe` / `pega_toto_release.exe` / `pega_toto_tests.exe`, fluxo `ModeSelect → DogSelect → Playing`, proxy provisório do Poodle, anti-ultrapassagem no Resgate e `97/97` testes *headless* (**Concluída**) |
| **Fase 3.3** | 06/12/2026 | Gameplay vertical: superfícies transitáveis, rampas de subida contínua, caminhões/vans/reboques/plataformas elevadas, padrões A–F, adaptação de IAs/câmera e percurso debug `F4` | Etapas 3.3.1–3.3.3 completas + polimentos de colisão lateral/mouse/slide/GameOver, `120/120` testes *headless*, zero warnings (**Concluída**; Etapa 3.3.4 opcional adiada) |
| **Fase 3.4** | 07/12/2026 | Trampolins interativos, muros altos (`HIGH_WALL`) e saltos impulsionados automáticos com validação balística, arcos de biscoitos, integração com plataformas/IAs/câmera e pista `F5` | Trampolins + muros não transitáveis, 6 padrões procedurais 3.4 A–F, pista debug `F5`, **`127/127`** testes *headless*, zero warnings e 3 *smoke tests* FreeGLUT (**Concluída**) |
| **Lote 2 — UI e apresentação** | 08/12/2026 | Tipografia TrueType por atlas, menu e modal de saída, fluxo de páginas, instruções/habilidades, recordes/conquistas e proporções faciais dos cães | Fonte Noto Sans com fallback CPU, arte de fundo gerada localmente, páginas de UI e novos testes headless adicionados; validação completa/capturas ainda devem ser executadas |
| **Fase 4** | 07/12/2026 | Assets `.obj`/`.mtl` (consumidos via `DogCatalog`), texturas (`stb_image.h` + fallback), Frustum/Distance culling e polimento visual *cozy* | Todos os requisitos de CG demonstráveis nos dois modos + estética low-poly *cozy* finalizada *(Planejada)* |
| **Fase 5** | 08/12/2026 | QA final, balanceamento, build estático portátil e pacote de entrega UFPI | Executável autocontido `build/pega_toto_release.exe`, testes 100% verdes e roteiro de apresentação *(Planejada)* |

---

## Resumo das Fases Concluídas (0 a 3.1)

- **Fase 0:** auditoria empírica do toolchain (`MinGW.org GCC 6.3.0-1` x86, C++14, OpenGL 1.1, GLU, FreeGLUT) e documentação inicial.
- **Fase 1:** `Makefile`, tipos matemáticos, game loop de passo fixo `1/60 s`, `World` com pool circular `10 × 18 m`, `Camera`, `Renderer` base e `13/13` testes *headless*.
- **Fase 2:** `Player` controlável (3 faixas, salto, agachamento com trava de teto, *fast-fall*), `CollisionSystem` AABB 3D + *swept AABB*, obstáculos (incluindo `NARROW_PASSAGE`), biscoitos, Modo Travessura, dificuldade progressiva, `HighScore` (`highscore.dat`) e `34/34` testes.
- **Fase 3 (Marco MVP):** `OwnerAI` autônoma (FSM 5 estados), classificação `Major`/`Minor` com vulnerabilidade `5,0 s`, fluxo `Menu → Playing → Paused → GameOver`, HUD completo, backup `backup_phase3_mvp/` e `73/73` testes.
- **Fase 3.1 (Expansão Multimodal):** **Modo Resgate** com Tutora controlável (`1,72 m` / `0,92 m`), `DogAI` autônoma (FSM 5 estados), `LaneNavigation` compartilhado, petiscos (`E`, `0..5`, `20 m`, `-35%` por `2 s`, cooldown `3 s`), captura manual (`F`) com `hasSolidObstacleBetween`, tela `Victory`, recordes independentes (`rescue_record.dat`), 3 câmeras (`C`), correção GCC 6.3.0 `-fno-ipa-cp` + `static` HUD, backup `backup_phase3_1/` e `89/89` testes.

---

## Fase 3.2 (06/12/2026): Renomeação (**Pega Toto**) e Arquitetura de Seleção de Personagens (**Concluída**)

- **Identidade e binários:** substituição das referências ativas pelo título provisório **Pega Toto** (janela, Menu, HUD, instruções, telas finais, testes e documentação) e novos executáveis `build/pega_toto.exe`, `build/pega_toto_release.exe` e `build/pega_toto_tests.exe`, preservando `highscore.dat`, `rescue_record.dat` e os backups históricos (`backup_phase3_mvp/`, `backup_phase3_1/`).
- **Generalização estrutural:** eliminação do acoplamento à raça anterior na lógica (`CharacterType::Dog`, `makeDogProfile()`, `Renderer::drawDogProxy()`), preservando 100% dos atributos físicos (`0,65 m / 0,32 m`), colisões, `NARROW_PASSAGE` e comportamento das duas IAs.
- **Catálogo cosmético extensível (`src/core/DogCatalog.h/.cpp`):** `DogBreed`, `DogAppearance` (com metadados declarativos `modelPath`, `materialPath`, `modelScale`, `modelRotationDeg` sem dependências OpenGL) e `DogCatalog` registrando exclusivamente o **Poodle** como padrão inicial, pronto para novas raças sem alterar física nem IAs.
- **Fluxo de seleção e proxy provisório do Poodle:** `Menu principal → Jogar → Seleção do modo → Seleção do cachorro → Partida` (`MenuScreen::DogSelect`, `A`/`D` ou `←`/`→`, `Enter`, `ESC → ModeSelect`), vitrine 3D compartilhando `Renderer::drawDogProxy()` com volumes arredondados provisórios do Poodle nos dois modos.
- **Qualidade e verificação:** `97/97` testes *headless* aprovados (incluindo `7` novas suítes da Fase 3.2 e validação física anti-ultrapassagem/balanceamento tático do Modo Resgate), `0` warnings em debug/release/test e *smoke tests* FreeGLUT aprovados (`ExitCode=0`).

---

## Fase 3.3 (06/12/2026): Gameplay Vertical, Rampas e Plataformas Elevadas (**Concluída — Etapas 3.3.1 a 3.3.3**)

- **Fundação vertical (`src/gameplay/WalkableSurface.h/.cpp`):** abstração de superfícies `Ground`, `FlatPlatform` e `Ramp` linear `h(t) = h0 + (h1 - h0)·t`, resolução contínua com suporte por footprint físico, aterrissagem *swept* anti-tunneling (inclusive em *fast-fall*), queda natural de bordas sem teletransporte e backup completo em `backup_phase3_2/`.
- **Estruturas, padrões procedurais e percurso debug (`F4`):** `ACCESS_RAMP`, `PARKED_TRUCK` (`2,25 m`), `PARKED_VAN` (`1,52 m`), `LOADING_TRAILER` (`0,78 m`) e `CONSTRUCTION_PLATFORM` (`1,35 m`), 6 padrões procedurais A–F validados pela física de salto preservando rota segura no solo (`|Δlane| <= 1`), reciclagem protegida por `surfaceId` ocupado, biscoitos/petiscos em 3D elevados e percurso determinístico `F4`.
- **IAs, câmera, renderização provisória e HUD:** `OwnerAI`, `DogAI`, `LaneNavigation` e `Camera` adaptados à dimensão vertical; renderização provisória OpenGL 1.1 dos veículos e rampas com setas direcionais, sombras projetadas na superfície de suporte, inclinação de personagens em rampas, instruções atualizadas e painel `F3` + overlay 3D expandidos.
- **Escopo opcional explicitamente adiado:** veículos móveis (Etapa 3.3.4) foram adiados para proteger estabilidade e prazo.
- **Qualidade e verificação:** **`113/113`** testes *headless* na entrega base da Fase 3.3 (expandidos para **`120/120`** após polimentos de mouse, rebote lateral em obstáculos altos, animação de deslize e animações 3D de Game Over), `0` warnings em `all`/`release`/`test`, `0` vazamentos OpenGL/Windows na lógica e *smoke tests* FreeGLUT aprovados (`ExitCode=0`).

---

## Fase 3.4 (07/12/2026): Trampolins, Muros Altos e Saltos Impulsionados (**Concluída**)

- **Trampolim interativo e salto impulsionado (`Trampoline`, `Player`, `Collision`, `WalkableSurface`):** cama elástica residencial (`1,90 m × 1,80 m`, lona ativa a `Y = baseY + 0,24 m`, instalável no chão ou sobre plataformas) com ativação automática por contato de corrida ou aterrissagem (sem pressionar `Espaço`), trava independente por entidade (`Player`, `OwnerAI`, `DogAI`, liberada apenas ao deixar a projeção horizontal da lona), bloqueio de ativação através de obstáculo sólido e impulso vertical real (`v0 = 15,80 m/s` sob `g = -28,0 m/s²`, pico discreto `~4,57 m` a 60 Hz, tempo de voo `~1,12 s`), preservando controle lateral e *fast-fall*. Backup da Fase 3.3 preservado em `backup_phase3_3/`.
- **Muros altos (`ObstacleType::HighWall`):** muros sólidos **não transitáveis** de `2,60 m` (`BrickWall`, `HighWoodFence`, `ConstructionHoarding`) acima do salto normal (`~1,77 m`), sem invulnerabilidade artificial durante o salto impulsionado (impacto frontal ou no topo é `MajorCollision`; raspão lateral aplica rebote leve `Minor`), bloqueando captura e coleta através do muro.
- **Padrões procedurais 3.4 A–F, biscoitos elevados e pista de validação (`F5`):** 6 padrões validados matematicamente por `computeBoostedWallClearance` (`TrampolineIntro`, `TrampolineRewardArc`, `TrampolineToTruck`, `TrampolineWallToPlatform`, `TrampolineRouteChoice`, `TrampolineElevated`) garantindo folga sobre muros para velocidades penalizada, normal e Modo Travessura, além de arcos balísticos de biscoitos/petiscos no ar e percurso determinístico **`F5`** (4 estágios com faixa `-1` livre).
- **IAs, câmera, visuais provisórios e telemetria `F3`:** `LaneNavigation`, `OwnerAI` e `DogAI` evitam `HighWall` e reagem fisicamente ao pisar em trampolins; `Camera` suaviza elevação e recuo durante voos altos sem salto abrupto de FOV; `Renderer` desenha trampolins com animação elástica, muros detalhados, efeito de decolagem/aterrissagem e overlay 3D da trajetória balística prevista e zona de pouso; `HUD` exibe toda a telemetria de salto impulsionado em `F3` e badge `[F5]`.
- **Qualidade e verificação:** **`127/127`** testes *headless* aprovados (`120` preservados + `7` novas suítes abrangentes em `tests/test_trampoline_highwall.cpp`), `0` warnings em `all`/`release`/`test`, `0` violações de separação pura e **`3/3`** *smoke tests* FreeGLUT aprovados (`ExitCode=0` em release Fuga, release Resgate e debug).

---

## Fase 4 (07/12/2026): Assets OBJ/MTL, Texturas, Visibilidade e Polimento *Cozy* *(Planejada)*

- **Texturas (`stb_image.h` + texturas procedurais):** integrar `stb_image.h` validado em C++14 (com licença registrada em `LICENSES.md`), mantendo texturas procedurais como fallback seguro (asfalto, calçada, grama, fachadas, telhados e detalhes dos personagens/obstáculos).
- **Modelos 3D (`.obj`/`.mtl`) integrados ao `DogCatalog`:** priorizar carregador OBJ das aulas ou `TinyObjLoader` compatível com C++14 via `AssetManager` (Display Lists / Vertex Arrays OpenGL 1.1), carregando `DogAppearance::modelPath`/`materialPath` e normalizando a escala/orientação sem alterar AABBs nem lógica de gameplay; preparar adição de eventuais raças extras apenas registrando entradas no catálogo.
- **Visibilidade e Polimento *Cozy*:** implementar Frustum/Distance Culling explícito em CPU (com contadores no painel `F3`), refinar materiais (`Ka`/`Kd`/`Ks`/`Ns`), iluminação *golden hour*, sombras de contato e animações nas malhas definitivas.

---

## Fase 5 (08/12/2026): QA Final, Balanceamento, Build Portável e Entrega UFPI *(Planejada)*

- **Balanceamento fino:** calibrar `GameConfig.h` via sessões reais de jogo nos dois modos.
- **QA e Verificação:** executar `mingw32-make test` (100% aprovado), validar redimensionamento, seleção de personagem, pausa, reinício, gravação/leitura dos dois recordes e captura em diferentes velocidades.
- **Build de entrega:** gerar `build/pega_toto_release.exe` estático autocontido (`mingw32-make release`) e confirmar ausência de dependências externas via `objdump -p`.
- **Finalização:** revisar `README.md`, `LICENSES.md` e validar teclas de demonstração acadêmica (`F1`, `F2`, `F3`, `C`).
