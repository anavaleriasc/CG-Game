# Arquitetura e Planejamento Técnico — Fur Away

## 1. Diretrizes Arquiteturais

A arquitetura de **Fur Away** (título provisório) foi projetada para atender aos requisitos acadêmicos de Computação Gráfica (UFPI), suportando os dois modos de jogo (**Modo Fuga** e **Modo Resgate**) e um **catálogo cosmético extensível de cachorros** sobre um núcleo compartilhado sem duplicar `Game`, `World` ou `Renderer` e sem adotar ECS complexo, respeitando estritamente o ambiente verificado (`MinGW.org GCC 6.3.0`, C++14, x86 32-bit, single-threaded, OpenGL 1.1 + GLU + FreeGLUT) e o prazo até **08/12/2026**.

Princípios fundamentais:
- **Separação estrita entre lógica e renderização:** nenhum módulo em `src/math/`, `src/gameplay/`, `src/animation/` ou `src/core/` (incluindo `DogCatalog`) pode incluir cabeçalhos `<GL/...>` ou `<windows.h>`. Toda a simulação e o catálogo são testáveis sem janela gráfica.
- **Separação entre atributos físicos e aparência cosmética:**
  - `CharacterProfile` (`makeDogProfile()` vs `makeOwnerPlayerProfile()`) define exclusivamente dimensões de colisão e cinemática de gameplay (`CharacterType::Dog` vs `CharacterType::Owner`), sem qualquer acoplamento a raça.
  - `DogCatalog` (`DogBreed` + `DogAppearance`) define exclusivamente metadados visuais, paleta provisória e caminhos declarativos de modelos/materiais futuros (`assets/models/poodle.obj`, escala, rotação).
- **Arquitetura multimodal limpa:** `GameMode` (`Escape`, `Rescue`) é independente do estado global (`Menu`, `Playing`, `Paused`, `GameOver`, `Victory`). `Renderer` consome estados visuais agnósticos ao controlador (`DogRenderState` — enriquecido com `DogBreed` e metadados de aparência — e `OwnerRenderState`), usando um único `drawDogProxy()` tanto no Modo Fuga quanto no Modo Resgate e na vitrine 3D de `MenuScreen::DogSelect`.
- **Simplicidade e previsibilidade:** sem engines externas, sem threads e sem alocações dinâmicas no loop principal.
- **Imunidade ao bug `thiscall` + `-fipa-cp` do GCC 6.3.0 x86:** auxiliares puros de `HUD` são `static` (`__cdecl`) e `RELEASE_CXXFLAGS` utiliza `-O2 -fno-ipa-cp`.

---

## 2. Convenção de Coordenadas e Unidades

Sistema de coordenadas destro (padrão OpenGL), em metros lógicos (`1.0f = 1 metro`):

| Eixo | Direção positiva (`+`) | Uso no jogo |
| --- | --- | --- |
| **X** | Direita (sob a visão do corredor) | Movimento lateral entre 3 faixas: Esquerda (`-2.2f`), Centro (`0.0f`), Direita (`+2.2f`) |
| **Y** | Cima | Altura em relação ao solo (`Y = 0.0f` = superfície da rua), saltos, altura de agachamento e câmera |
| **Z** | Atrás dos personagens | **Avanço em `-Z`** (`z` diminui conforme a corrida progride) |

Relações espaciais decorrentes:
- No **Modo Fuga**, o **cachorro (`Player`)** inicia em `(0.0f, 0.0f, 0.0f)` e a **tutora (`OwnerAI`)** inicia `6,5 m` atrás (`+Z`).
- No **Modo Resgate**, a **tutora (`Player`)** inicia em `(0.0f, 0.0f, 0.0f)` e o **cachorro (`DogAI`)** inicia `16,0 m` à frente (`-Z`), com restrição física anti-ultrapassagem garantindo `chaseDistance >= 0,72 m` durante toda a perseguição.
- Em ambos os modos, **`chaseDistance = owner.z - dog.z > 0`** quando o cachorro está à frente da tutora.

---

## 3. Mapa de Módulos e Responsabilidades (Fase 3.4)

```mermaid
flowchart TD
    Main["app/main.cpp (GLUT Callbacks, Mouse, F3, F4, F5 & Loop)"] --> Game["core/Game (Escape, Rescue & Menu Flow)"]
    Main --> Renderer["graphics/Renderer"]

    Game --> DogCatalog["core/DogCatalog (DogBreed & DogAppearance - Poodle)"]
    Game --> Player["gameplay/Player (CharacterProfile, Suporte Vertical & Boost)"]
    Game --> OwnerAI["gameplay/OwnerAI (Modo Fuga + Vertical & Trampolins)"]
    Game --> DogAI["gameplay/DogAI (Modo Resgate + Vertical & Trampolins)"]
    Game --> World["gameplay/World (Pool 10x18m, Padroes 3.3/3.4 A-F, F4 & F5)"]
    Game --> Camera["gameplay/Camera (Suavizacao Vertical/Voo Alto + 3 modos C)"]
    Game --> Collision["gameplay/Collision (Swept AABB, Trampolim, HighWall & Ray Capture)"]
    Game --> Records["core/HighScore & RescueRecord"]

    Player --> Surfaces["gameplay/WalkableSurface (Ground, FlatPlatform, Ramp & Balistica 60Hz)"]
    OwnerAI --> Surfaces
    DogAI --> Surfaces
    World --> Surfaces
    Collision --> Surfaces
    OwnerAI --> LaneNav["gameplay/LaneNavigation (Percepcao 3D, Rampas, Muros & Trampolins)"]
    DogAI --> LaneNav

    Renderer --> HUD["graphics/HUD (Menu, DogSelect, Fuga, Resgate, Victory, F3/F4/F5)"]
    Renderer -. "DogRenderState & OwnerRenderState (const + boost/landing/slope)" .-> Game
    AssetFuture["assets/AssetManager (Fase 4 - Planejado)"] -. "Consome modelPath/scale/rotation" .-> DogCatalog
    Renderer -. "Substituicao unica de drawDogProxy na Fase 4" .-> AssetFuture

    Tests["tests/ (127 Testes Headless sem OpenGL)"] --> Game
    Tests --> DogCatalog
    Tests --> Surfaces
    Tests --> Collision
    Tests --> World
    Tests --> OwnerAI
    Tests --> DogAI
```

### Resumo dos módulos principais

| Módulo | Camada | Depende de GL? | Responsabilidade principal |
| --- | --- | --- | --- |
| **DogCatalog** | `src/core/` | Não | Catálogo extensível de raças (`DogBreed`, `DogAppearance`); registra apenas `Poodle` por padrão, consulta por enum/slug, valida disponibilidade, oferece fallback seguro para IDs inválidos, cicla opções disponíveis e declara `modelPath`/`materialPath`/`modelScale`/`modelRotationDeg` para a Fase 4 |
| **Game** | `src/core/` | Não | Orquestração multimodal (`GameMode::Escape`/`Rescue`), estados (`Menu`, `Playing`, `Paused`, `GameOver`, `Victory`), fluxo `Main → ModeSelect → DogSelect → Playing`, estado da seleção cosmética, petiscos (`E`), captura manual (`F`), derrota/vitória determinísticas e `DogRenderState`/`OwnerRenderState` |
| **HighScore & RescueRecord** | `src/core/` | Não | Recordes independentes por modo: pontuação do Modo Fuga (`highscore.dat`) e menor tempo de captura do Modo Resgate (`rescue_record.dat`, salvo somente em `Victory`) |
| **WalkableSurface** | `src/gameplay/` | Não | Sistema de superfícies transitáveis (`Ground`, `FlatPlatform`, `Ramp` linear `h(t)`), `SurfaceSystem::resolveVerticalMovement` (sustentação contínua, aterrissagem *swept* anti-tunneling, queda natural de bordas), exclusão explícita de `HighWall` do suporte de topo, consulta de sombra projetada e cálculos balísticos discretos a 60 Hz (`computeDiscreteMaxJumpHeight`, `computeDiscreteFlightTime`, `sampleBallisticHeight`, `computeBoostedWallClearance`) |
| **Player** | `src/gameplay/` | Não | Controlador reutilizável guiado por `CharacterProfile` (`CharacterType::Dog`: `0,65/0,32 m`; `CharacterType::Owner`: `1,72/0,92 m`), 3 faixas, salto normal e salto impulsionado (`JumpOrigin::Trampoline`, `applyTrampolineLaunch`, `predictedApexY`, `landingImpactTimer`), *fast-fall*, sustentação em rampas/plataformas, `applyUndersideBump`, agachar/deslizar com trava de teto relativa aos pés, vulnerabilidade `5 s`, Modo Travessura e petiscos |
| **LaneNavigation** | `src/gameplay/` | Não | Utilitários puros compartilhados de percepção geométrica 3D por altura dentro do horizonte (`evaluateLanesWithinHorizon`, `hasAccessibleRampLeadingToVehicle`), detecção de `NARROW_PASSAGE`, `HIGH_WALL`, trampolins, rampas acessíveis, plataformas no mesmo nível e quedas naturais |
| **OwnerAI** | `src/gameplay/` | Não | IA autônoma da tutora no Modo Fuga — FSM de 5 estados (`CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`) com física vertical em rampas/plataformas, desvio de `HighWall`, ativação física independente em trampolins e captura 3D respeitando altura e obstruções |
| **DogAI** | `src/gameplay/` | Não | IA autônoma do cachorro no Modo Resgate — FSM de 5 estados (`RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`) com física vertical, desvio de `HighWall`, ativação física independente em trampolins, aproveitamento de rampas/portões, preservação da atração sobre plataformas e penalidade própria |
| **World** | `src/gameplay/` | Não | Pool circular `10 × 18 m` (incluindo pool pré-alocado de `Trampoline` por segmento), geração determinística multimodal + 6 padrões verticais 3.3 A–F + 6 padrões de trampolim/muro 3.4 A–F com validação balística e arcos de biscoitos, percursos determinísticos `F4` e `F5` (mutuamente exclusivos) e reciclagem protegida por `surfaceId` ocupado |
| **Camera** | `src/gameplay/` | Não | Perfis de câmera específicos para Modo Fuga e Modo Resgate + alternância global `C` (`ThirdPerson`, `SideChase`, `HighOverview`), separando suavização vertical de sustentação (`smoothedSupportY_`), acompanhamento suave de saltos impulsionados (`boostedAirFactor_`, elevação e recuo sem salto abrupto de FOV) |
| **Collision** | `src/gameplay/` | Não | Swept AABB 3D anti-tunneling, `evaluateTrampolineContact` (região dos pés/patas, trava independente por entidade sem rebote duplo no mesmo passe, rejeição através de obstáculo sólido), classificação de `ContactType` (incl. `TrampolineLaunch`), `HighWall` sólido não transitável sem invulnerabilidade artificial, gravidade por `CharacterType`, `isCeilingBlocked` e `hasSolidObstacleBetween` (incl. `HighWall`) |
| **Renderer** | `src/graphics/` | Sim | Pipeline OpenGL 1.1 + GLU; desenha proxies provisórios de veículos, rampas, **trampolins com animação elástica** (`drawTrampoline`), **muros altos** (`drawHighWallObstacle`), **efeitos de lançamento/aterrissagem** (`drawBoostLaunchEffect`/`drawLandingDustRing`), poses aéreas impulsionadas, sombras projetadas na superfície de apoio, `drawDogProxy()`, `drawDogSelectPreview3D()`, `drawOwnerProxy()` e overlay 3D `F3` (AABBs, decks, normais, área ativa de trampolins, curva balística prevista e zona de pouso) |
| **HUD** | `src/graphics/` | Sim | Projeção ortográfica 2D: Menu `FUR AWAY` com `ModeSelect`, `DogSelect`, `Instructions` (com seção vertical e trampolins), `Records`, HUDs de Fuga/Resgate, badges `[F4]`/`[F5]`, `Victory`, `GameOver` e painel `F3` expandido com telemetria vertical e de salto impulsionado |

---

## 4. Estratégias Técnicas Detalhadas

### 4.1. Catálogo Extensível e Preparação para a Fase 4 (`DogCatalog`)
- **`DogBreed`:** `enum class DogBreed : int { Poodle = 0 };` — tipo base estável de fácil extensão para novas raças na Fase 4 sem alterar assinaturas de `Player`, `OwnerAI`, `DogAI` ou `Collision`.
- **`DogAppearance`:** agrupa `breed`, `id`, `displayName`, `description`, `available`, referências declarativas `modelPath` (`"assets/models/poodle.obj"`), `materialPath` (`"assets/models/poodle.mtl"`), `texturePath`, normalização visual `modelScale`/`modelRotationDeg` e paleta provisória (`primaryColor`, `secondaryColor`, `accentColor`, `collarColor`).
- **Fluxo de integração futura na Fase 4:**
  1. `AssetManager::init()` percorre os caminhos declarados em `DogCatalog` e tenta carregar cada `.obj`/`.mtl` e textura (via `stb_image.h`), com fallback automático para o proxy geométrico caso algum arquivo esteja ausente.
  2. `Renderer::drawDogProxy(const DogRenderState& dog)` consulta o recurso associado a `dog.breed` e aplica `dog.modelScale` e `dog.modelRotationDeg` sobre o volume normalizado de `0,65 m`, substituindo simultaneamente Modo Fuga, Modo Resgate e vitrine `DogSelect` em um único ponto.
  3. Adicionar uma nova raça exigirá apenas fornecer seu `.obj`/`.mtl`/textura e registrá-la no `DogCatalog` com `available = true` — **zero modificações** em `Player`, `DogAI`, `OwnerAI`, `Collision` ou `World`.

### 4.2. Game Loop Independente da Taxa de Quadros
- Medição com `std::chrono::steady_clock` nos callbacks FreeGLUT, delta clamping (`<= 0.05f`) e acumulador de passo fixo (`kFixedTimeStep = 1.0f / 60.0f`, máximo `5` subpassos/quadro).

### 4.3. Movimentação, Salto, Sustentação Vertical, Trampolins e Colisões 3D (Fases 3.3 e 3.4)
- **Faixas:** 3 faixas (`-2.2`, `0.0`, `+2.2 m`) com interpolação *smoothstep*, *banking* lateral e `glutIgnoreKeyRepeat(1)` + rastreamento de estado por tecla.
- **Atributos físicos preservados integralmente (independentes da raça):**
  - Cachorro (`makeDogProfile()`): `0,65 m` em pé, `0,32 m` agachado, meia-largura `0,30 m`, meia-profundidade `0,58 m`, velocidade `8,0 → 16,0 m/s`, salto normal `10,2 m/s` (pico discreto `~1,77 m`), salto impulsionado por trampolim `15,80 m/s` (pico discreto `~4,57 m` partindo de `y0 = 0,24 m`, tempo de voo `~1,12 s`), gravidade `-28,0 m/s²`, `kLaneSwitchDuration = 0,22 s`.
  - Tutora (`makeOwnerPlayerProfile()`): `1,72 m` em pé, `0,92 m` deslizando, meia-largura `0,35 m`, meia-profundidade `0,34 m`, velocidade `8,4 → 14,4 m/s`, salto normal `10,2 m/s`, salto impulsionado `15,80 m/s`.
- **Sustentação vertical e balística discreta (`WalkableSurface.h/.cpp`):**
  - Rampa linear: `t = clamp((zBack - z) / (zBack - zFront), 0, 1)`, `h(t) = h0 + (h1 - h0)·t`; amostragem por footprint frontal garante continuidade exata na emenda rampa → teto de caminhão/van sem falso impacto frontal.
  - Equação exata do integrador semi-implícito de Euler a 60 Hz (`dt = 1/60 s`, `g = -28,0 m/s²`): `y(t) = y0 + v0·t - 0,5·|g|·t·(t + dt)`, usada por `computeBoostedWallClearance(...)` para posicionar muros `HighWall` (`2,60 m + 0,12 m` de margem) dentro da janela de folga `[0,193 s .. 0,919 s]` simultaneamente para velocidades penalizada (`0,60×`), normal (`1,0×`) e Modo Travessura (`1,30×`).
  - Aterrissagem contínua (*swept*) impede tunneling em velocidades altas (`16 m/s`) e *fast-fall*. Saída de borda sem superfície abaixo entra em `AIRBORNE` preservando `Y` atual (queda natural, zero teletransporte).
- **Trampolins, Muros Altos e Colisões AABB 3D (`Collision.h/.cpp`):**
  - `evaluateTrampolineContact(...)` valida contato *swept* da região dos pés/patas sobre a lona ativa (`activePadBounds`), distingue corrida/aterrissagem de voo alto, aplica trava independente por entidade (`playerContactLatched`, `ownerAiContactLatched`, `dogAiContactLatched` — liberada apenas ao sair da projeção horizontal da lona, impedindo rebote duplo em *fast-fall* precoce) e rejeita ativação através de obstáculo sólido.
  - `ObstacleType::HighWall` (`2,60 m`) é excluído de `obstacleTopSupportsFootprint` e do *grace* de pouso em topo: impacto **frontal** ou **no topo** resulta em `CollisionSeverity::Major` (`GameOver` imediato, sem qualquer invulnerabilidade durante `isBoostedJumping()`), enquanto impacto **lateral** aciona rebote automático leve (`Minor`).
  - Impacto **frontal** em `HIGH_BLOCKING`, paredes frontais de `WalkableVehicle` (`FrontalCollision`) e `NARROW_PASSAGE` (Tutora) → `CollisionSeverity::Major` → `GameOver` imediato (`MajorCollision`).
  - Impacto **lateral** (`isLateralImpact` via tempos de entrada *swept* `tEnterX > tEnterZ`) em `HIGH_BLOCKING`, `HIGH_WALL`, `WalkableVehicle` ou cunha lateral de `Ramp` → `CollisionSeverity::Minor` + `Player::applyLateralBounce(...)` (`-40%` vel por `1,0 s` + vulnerabilidade de `5,0 s`; 2ª leve → `RepeatedMinorCollision`).
  - `Support` e `Landing` (sobre veículos, rampas ou obstáculos convencionais, exceto `HighWall`) pousam com segurança sem penalidade; `UndersideCollision` limita a subida (`applyUndersideBump`).
  - `hasSolidObstacleBetween` e o filtro de coleta de biscoitos bloqueiam captura e coleta através de `HighWall`, veículos ou rampas.

### 4.4. Geração Procedural Vertical/Trampolins, Reciclagem Protegida e Recordes
- `World` pré-aloca `10` segmentos de `18,0 m` (`180,0 m`) com pool de `Trampoline` pré-reservado (`kMaxTrampolinesPerSegment = 4`), gera fileiras determinísticas via `std::mt19937` preservando sempre rota segura terrestre (`|Δlane| <= 1`) e intercala os 6 padrões verticais 3.3 A–F e os 6 padrões de trampolim/muro 3.4 A–F (`TrampolineIntro`, `TrampolineRewardArc`, `TrampolineToTruck`, `TrampolineWallToPlatform`, `TrampolineRouteChoice`, `TrampolineElevated`), com `PendingVerticalContinuation` para sequências em 2 segmentos e percursos de validação `F4` (vertical) e `F5` (trampolins/muros, mutuamente exclusivo com `F4`).
- Reciclagem segura protege qualquer segmento que contenha `entityASurfaceId` ou `entityBSurfaceId` ativos, além de respeitar `frontmostZ`/`backmostZ` e horizonte mínimo (`72,0 m`) sem teletransporte.
- Recordes permanecem independentes por modo (`highscore.dat` para Modo Fuga; `rescue_record.dat` para Modo Resgate), sem fragmentação por raça.

### 4.5. Inteligências Artificiais Autônomas (`OwnerAI` e `DogAI`)

```mermaid
stateDiagram-v2
    [*] --> CHASE
    CHASE --> AVOID: "Obstaculo no horizonte (7,5-14m)"
    AVOID --> CHASE: "Faixa segura e cachorro em ritmo normal"
    AVOID --> APPROACH: "Faixa segura e cachorro desacelerado"
    CHASE --> APPROACH: "Cachorro tropecou ou desacelerou"
    APPROACH --> AVOID: "Obstaculo durante aproximacao"
    APPROACH --> CHASE: "Cachorro recuperou ritmo"
    CHASE --> RECOVER: "Colisao fisica da tutora"
    AVOID --> RECOVER: "Colisao fisica da tutora"
    APPROACH --> RECOVER: "Colisao fisica da tutora"
    RECOVER --> CHASE: "Timer 1,15s expirou"
    CHASE --> CAPTURE: "Alinhamento 3D completo"
    APPROACH --> CAPTURE: "Alinhamento 3D completo"
    AVOID --> CAPTURE: "Alinhamento 3D completo"
```

```mermaid
stateDiagram-v2
    [*] --> RUNNING
    RUNNING --> AVOIDING: "Obstaculo incompativel (0,65m) no horizonte"
    AVOIDING --> ATTRACTED: "Desvio concluido com atracao ativa"
    AVOIDING --> ESCAPING: "Desvio concluido durante surto"
    AVOIDING --> RUNNING: "Desvio concluido em ritmo normal"
    RUNNING --> ESCAPING: "Tutora <= 7,2m e cooldown zerado"
    ESCAPING --> AVOIDING: "Obstaculo no horizonte durante fuga"
    ESCAPING --> RUNNING: "Surto (1,9s) encerrou -> cooldown 7,0s"
    RUNNING --> ATTRACTED: "Petisco valido oferecido (<= 20m)"
    ESCAPING --> ATTRACTED: "Petisco interrompe fuga (+cooldown)"
    ATTRACTED --> AVOIDING: "Obstaculo no horizonte (mantem -35% vel)"
    ATTRACTED --> RUNNING: "Timer de atracao (2,0s) expirou"
    RUNNING --> CAUGHT: "Captura manual valida [F]"
    AVOIDING --> CAUGHT: "Captura manual valida [F]"
    ESCAPING --> CAUGHT: "Captura manual valida [F]"
    ATTRACTED --> CAUGHT: "Captura manual valida [F]"
```

### 4.6. Iluminação, Sombreamento, Visibilidade e Proxies Provisórios
- **Iluminação/Sombreamento:** `GL_LIGHT0` + `GL_LIGHT1`, `GL_COLOR_MATERIAL`, `GL_NORMALIZE`, `F1` (luz), `F2` (`GL_SMOOTH`/`GL_FLAT`), `F3` (telemetria e AABBs 3D).
- **Visibilidade:** `GL_DEPTH_TEST`, `GL_CULL_FACE` (`GL_CCW`), `GL_FOG` e Frustum/Distance Culling explícito em CPU planejado para a Fase 4.
- **Proxy provisório do Poodle (`Renderer::drawDogProxy`):** volumes arredondados em OpenGL 1.1 representando peito/tronco fofo, topete encaracolado, orelhas caídas arredondadas, pompons nos tornozelos e na cauda, preservando a leitura de galope, salto, agachamento (`scaleY = 0.50f`), tropeço, vulnerabilidade, Modo Travessura, atração por petisco e captura — compartilhado nos dois modos e na vitrine 3D de `DogSelect`.

### 4.7. Testes Automatizados Headless (`build/fur_away_tests.exe`, 127/127 aprovados)
- Fase 1 (`13` testes): `test_math.cpp`, `test_gameloop.cpp`, `test_world.cpp`.
- Fase 2 (`22` testes): `test_player.cpp`, `test_collision.cpp`, `test_world_phase2.cpp`, `test_collectibles_ability.cpp`, `test_integration_phase2.cpp`.
- Fase 3 (`40` testes): `test_collisions_defeat_phase3.cpp`, `test_owner_ai.cpp`, `test_integration_phase3.cpp` (incl. cutscenes de Game Over nos dois modos e aproximação da tutora em colisão leve).
- Fase 3.1 (`18` suítes): `test_rescue_mode_player.cpp` (incl. blend de deslize), `test_dog_ai.cpp` e `test_rescue_treats_capture_integration.cpp`.
- Fase 3.2 (`8` suítes): `test_dog_catalog_and_selection.cpp` (incl. setters diretos para mouse no menu).
- Fase 3.3 (`19` suítes): `test_vertical_gameplay.cpp` cobrindo superfícies transitáveis, sustentação contínua (rampa→caminhão→descida), saltos entre plataformas e *fast-fall* anti-tunneling, classificação de contatos 3D, rebote lateral em obstáculos altos, pouso seguro em topo, transições laterais em altura, itens 3D isolados por altura, `OwnerAI` vertical, `DogAI` vertical, geração procedural A–F, reciclagem protegida por superfície, percurso determinístico `F4`, equivalência 30/60/120 FPS e câmera.
- Fase 3.4 (`7` suítes abrangentes): `test_trampoline_highwall.cpp` cobrindo ativação automática e travas independentes por entidade (sem rebote duplo em *fast-fall* precoce), física de salto impulsionado (controle lateral, *fast-fall*, aterrissagem em caminhão e trampolim elevado), colisões com `HighWall` sem invulnerabilidade artificial, coleta 3D de arcos elevados sem atravessar muro, padrões procedurais 3.4 A–F validados e reciclagem prolongada nos dois modos, adaptação de `OwnerAI`/`DogAI` e bloqueio de captura, e integração completa (Modo Fuga/Travessura/Recuperação, Modo Resgate, Pausa, Reset, pista `F5`, câmera em voo alto e equivalência 30/60/120 FPS).

---

## 5. Estrutura de Diretórios Atual (Fase 3.4)

*(Nota: a pasta raiz no disco pode permanecer temporariamente como `PawAndDisorder/` enquanto o workspace estiver aberto e ser renomeada manualmente para `FurAway/` sem impacto nos caminhos relativos do `Makefile`.)*

```text
FurAway/  (pasta local atual: PawAndDisorder/)
├── AGENTS.md                        # Convenções e restrições técnicas
├── LICENSES.md                      # Licenças do código e atribuições de assets
├── Makefile                         # Gera fur_away.exe, fur_away_release.exe e fur_away_tests.exe
├── README.md                        # Visão geral, build, execução, seleção e controles
├── .gitignore                       # Ignora build/, saves locais e backups históricos
├── backup_phase3_mvp/               # Backup preservado da Fase 3 (MVP)
├── backup_phase3_1/                 # Backup preservado da Fase 3.1 (Modo Resgate)
├── backup_phase3_2/                 # Backup preservado da Fase 3.2 (Fur Away + Catálogo)
├── backup_phase3_3/                 # Backup preservado da Fase 3.3 (Gameplay Vertical + polimentos)
├── docs/
│   ├── ARCHITECTURE.md              # Este documento
│   ├── ENVIRONMENT.md               # Registro histórico do diagnóstico da Fase 0
│   ├── GDD.md                       # Game Design Document atualizado (Fase 3.4)
│   ├── REQUIREMENTS.md              # Matriz de requisitos acadêmicos UFPI
│   └── ROADMAP.md                   # Cronograma detalhado (Fases 0 a 5)
├── src/
│   ├── app/
│   │   └── main.cpp                 # Bootstrap FreeGLUT, mouse, callbacks Menu (incl. DogSelect), F3, F4, F5 e loop
│   ├── math/
│   │   └── MathTypes.h              # Vec2, Vec3, AABB, clamp, lerp, expDamp, rad/deg
│   ├── core/
│   │   ├── DogCatalog.h / .cpp      # DogBreed, DogAppearance, DogCatalog (padrão: Poodle; zero GL)
│   │   ├── GameConfig.h             # Parâmetros centralizados (perfis, verticalidade, trampolins, muros, IAs, câmera)
│   │   ├── GameState.h              # Enums (GameMode, SurfaceType, ContactType, JumpOrigin, VerticalPatternType, etc.)
│   │   ├── FixedTimestep.h / .cpp   # Acumulador de passo fixo 1/60s em double
│   │   ├── HighScore.h / .cpp       # Recordes independentes (highscore.dat e rescue_record.dat)
│   │   └── Game.h / .cpp            # Orquestrador multimodal, seleção cosmética, F4, F5 e snapshots const
│   ├── gameplay/
│   │   ├── Camera.h / .cpp          # Câmera em 3ª pessoa com suavização vertical/voo alto + 3 modos (C)
│   │   ├── LaneNavigation.h         # Percepção 3D (obstáculos, muros, trampolins, rampas, plataformas) para IAs
│   │   ├── WalkableSurface.h / .cpp # Ground, FlatPlatform, Ramp linear, resolução vertical e balística discreta 60 Hz
│   │   ├── World.h / .cpp           # Pool circular 10×18 m + padrões 3.3/3.4 A–F + cursos F4/F5 + reciclagem segura
│   │   ├── Player.h / .cpp          # Controlador configurável por CharacterProfile + suporte vertical + boost
│   │   ├── OwnerAI.h / .cpp         # Tutora autônoma no Modo Fuga (FSM 5 estados + vertical + trampolins)
│   │   ├── DogAI.h / .cpp           # Cachorro autônomo no Modo Resgate (FSM 5 estados + vertical + trampolins)
│   │   └── Collision.h / .cpp       # Swept AABB 3D, trampolins, HighWall, ContactType vertical e raio de captura
│   ├── animation/                   # Reservado para refatoração com malhas OBJ (Fase 4)
│   ├── assets/                      # Reservado para AssetManager, stb_image.h e loader OBJ (Fase 4)
│   └── graphics/
│       ├── Renderer.h / .cpp        # OpenGL 1.1: veículos, rampas, trampolins, muros, efeitos de boost, proxies e F3 3D
│       └── HUD.h / .cpp             # Menu FUR AWAY, ModeSelect, DogSelect, HUDs, badges F4/F5, Victory, GameOver e F3
├── assets/
│   ├── models/                      # Modelos .obj/.mtl (Fase 4 — ainda não incorporados)
│   └── textures/                    # Texturas via stb_image.h (Fase 4 — ainda não incorporadas)
├── tests/                           # 18 arquivos de teste (127 testes headless sem OpenGL)
└── build/                           # Saída de compilação (fur_away.exe, fur_away_release.exe, fur_away_tests.exe)
```
