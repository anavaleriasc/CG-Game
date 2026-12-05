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

## 3. Mapa de Módulos e Responsabilidades (Fase 3.2)

```mermaid
flowchart TD
    Main["app/main.cpp (GLUT Callbacks & Loop)"] --> Game["core/Game (Escape, Rescue & Menu Flow)"]
    Main --> Renderer["graphics/Renderer"]

    Game --> DogCatalog["core/DogCatalog (DogBreed & DogAppearance - Poodle)"]
    Game --> Player["gameplay/Player (CharacterProfile: Dog ou Owner)"]
    Game --> OwnerAI["gameplay/OwnerAI (Modo Fuga)"]
    Game --> DogAI["gameplay/DogAI (Modo Resgate)"]
    Game --> World["gameplay/World (Pool 10x18m Multimodal)"]
    Game --> Camera["gameplay/Camera (Perfis Fuga/Resgate + 3 modos C)"]
    Game --> Collision["gameplay/Collision (Swept AABB + Ray Capture)"]
    Game --> Records["core/HighScore & RescueRecord"]

    OwnerAI --> LaneNav["gameplay/LaneNavigation (Percepcao 3D Compartilhada)"]
    DogAI --> LaneNav

    Renderer --> HUD["graphics/HUD (Menu, ModeSelect, DogSelect, Fuga, Resgate, Victory, F3)"]
    Renderer -. "DogRenderState (+Appearance) & OwnerRenderState (const)" .-> Game
    AssetFuture["assets/AssetManager (Fase 4 - Planejado)"] -. "Consome modelPath/scale/rotation" .-> DogCatalog
    Renderer -. "Substituicao unica de drawDogProxy na Fase 4" .-> AssetFuture

    Tests["tests/ (97 Testes Headless sem OpenGL)"] --> Game
    Tests --> DogCatalog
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
| **Player** | `src/gameplay/` | Não | Controlador reutilizável guiado por `CharacterProfile` (`CharacterType::Dog` via `makeDogProfile()`: `0,65/0,32 m`; `CharacterType::Owner` via `makeOwnerPlayerProfile()`: `1,72/0,92 m`), 3 faixas, salto/fast-fall, agachar/deslizar com trava de teto, vulnerabilidade `5 s`, Modo Travessura e petiscos |
| **LaneNavigation** | `src/gameplay/` | Não | Utilitários puros compartilhados de percepção geométrica 3D por altura dentro do horizonte (`evaluateLanesWithinHorizon`), detecção de `NARROW_PASSAGE` transitável e interpolação lateral |
| **OwnerAI** | `src/gameplay/` | Não | IA autônoma da tutora no Modo Fuga — FSM de 5 estados (`CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`) |
| **DogAI** | `src/gameplay/` | Não | IA autônoma do cachorro no Modo Resgate — FSM de 5 estados (`RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`), surto limitado com cooldown, aproveitamento de `NARROW_PASSAGE`, preservação da atração durante desvios e penalidade própria de colisão |
| **World** | `src/gameplay/` | Não | Pool circular `10 × 18 m`, geração determinística adaptada ao modo (`OVERHEAD_DUCKABLE` em `0,46 m` no Fuga e `1,15 m` no Resgate; rota segura `|Δlane| <= 1`) e reciclagem generalizada por `frontmostZ`/`backmostZ` |
| **Camera** | `src/gameplay/` | Não | Perfis de câmera específicos para Modo Fuga e Modo Resgate + alternância global `C` (`ThirdPerson`, `SideChase`, `HighOverview`) |
| **Collision** | `src/gameplay/` | Não | Swept AABB 3D anti-tunneling, gravidade por `CharacterType` (`NARROW_PASSAGE` = `Major` para Tutora, `Minor` na viga superior para Cachorro), `isCeilingBlocked` por altura de agachamento e `hasSolidObstacleBetween` para captura manual |
| **Renderer** | `src/graphics/` | Sim | Pipeline OpenGL 1.1 + GLU; desenha `drawDogProxy()` (volumes arredondados provisórios do Poodle respeitando `DogRenderState`) nos dois modos e na vitrine 3D `drawDogSelectPreview3D()` de `MenuScreen::DogSelect`, além de `drawOwnerProxy()` e cenário |
| **HUD** | `src/graphics/` | Sim | Projeção ortográfica 2D: Menu `FUR AWAY` com `ModeSelect`, `DogSelect` (com retângulo compartilhado `dogSelectPreviewRect`), `Instructions`, `Records`, HUDs de Fuga/Resgate, `Victory`, `GameOver` e painel `F3` |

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

### 4.3. Movimentação, Salto, Agachamento e Colisões 3D
- **Faixas:** 3 faixas (`-2.2`, `0.0`, `+2.2 m`) com interpolação *smoothstep*, *banking* lateral e `glutIgnoreKeyRepeat(1)` + rastreamento de estado por tecla.
- **Atributos físicos preservados integralmente (independentes da raça):**
  - Cachorro (`makeDogProfile()`): `0,65 m` em pé, `0,32 m` agachado, meia-largura `0,30 m`, meia-profundidade `0,58 m`, velocidade `8,0 → 16,0 m/s`, salto `10,2 m/s`, gravidade `-28,0 m/s²`, `kLaneSwitchDuration = 0,22 s`.
  - Tutora (`makeOwnerPlayerProfile()`): `1,72 m` em pé, `0,92 m` deslizando, meia-largura `0,35 m`, meia-profundidade `0,34 m`, velocidade `8,4 → 14,4 m/s`.
- **Colisões AABB 3D e Swept AABB:**
  - `HIGH_BLOCKING` (ambos) e `NARROW_PASSAGE` (Tutora) → `CollisionSeverity::Major` → `GameOver` imediato (`MajorCollision`).
  - `LOW_JUMPABLE`, `OVERHEAD_DUCKABLE` (`0,46 m` Fuga / `1,15 m` Resgate) e viga superior da `NARROW_PASSAGE` (Cachorro) → `CollisionSeverity::Minor` (`-40%` vel por `1,0 s` + vulnerabilidade de `5,0 s`; 2ª leve → `RepeatedMinorCollision`).
  - Deduplicação por ID + flags independentes (`hitTriggered`, `ownerHitTriggered`, `dogAiHitTriggered`) e `hasSolidObstacleBetween` para impedir captura manual através de obstáculos sólidos.

### 4.4. Geração Procedural, Reciclagem de Segmentos e Recordes
- `World` pré-aloca `10` segmentos de `18,0 m` (`180,0 m`), gera fileiras determinísticas via `std::mt19937` com rota segura garantida (`|Δlane| <= 1`) sem depender de `NARROW_PASSAGE` e recicla considerando as posições das duas entidades com salvaguarda de horizonte mínimo (`72,0 m`) sem teletransporte.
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

### 4.7. Testes Automatizados Headless (`build/fur_away_tests.exe`, 97/97 aprovados)
- Fase 1 (`13` testes): `test_math.cpp`, `test_gameloop.cpp`, `test_world.cpp`.
- Fase 2 (`22` testes): `test_player.cpp`, `test_collision.cpp`, `test_world_phase2.cpp`, `test_collectibles_ability.cpp`, `test_integration_phase2.cpp`.
- Fase 3 (`38` testes): `test_collisions_defeat_phase3.cpp`, `test_owner_ai.cpp`, `test_integration_phase3.cpp`.
- Fase 3.1 (`17` suítes): `test_rescue_mode_player.cpp`, `test_dog_ai.cpp` (incl. `DogAI_OwnerNeverOvertakesDogEvenWhenAttractedOrRecovering`) e `test_rescue_treats_capture_integration.cpp`.
- Fase 3.2 (`7` suítes abrangentes): `test_dog_catalog_and_selection.cpp` (catálogo, Poodle padrão, ID inválido, catálogo unitário, navegação múltipla com fixtures, bloqueio de indisponíveis, fluxo Fuga/Resgate, confirmação, cancelamento, reinício, troca de modo, regressão física/colisões e partidas completas com recordes independentes).

---

## 5. Estrutura de Diretórios Atual (Fase 3.2)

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
├── docs/
│   ├── ARCHITECTURE.md              # Este documento
│   ├── ENVIRONMENT.md               # Registro histórico do diagnóstico da Fase 0
│   ├── GDD.md                       # Game Design Document atualizado (Fase 3.2)
│   ├── REQUIREMENTS.md              # Matriz de requisitos acadêmicos UFPI
│   └── ROADMAP.md                   # Cronograma detalhado (Fases 0 a 5)
├── src/
│   ├── app/
│   │   └── main.cpp                 # Bootstrap FreeGLUT, callbacks Menu (incl. DogSelect) e partida
│   ├── math/
│   │   └── MathTypes.h              # Vec2, Vec3, AABB, clamp, lerp, expDamp
│   ├── core/
│   │   ├── DogCatalog.h / .cpp      # DogBreed, DogAppearance, DogCatalog (padrão: Poodle; zero GL)
│   │   ├── GameConfig.h             # Parâmetros centralizados (makeDogProfile, makeOwnerPlayerProfile, IAs, câmera)
│   │   ├── GameState.h              # Enums (GameMode, CharacterType::Dog/Owner, MenuScreen::DogSelect, etc.)
│   │   ├── FixedTimestep.h / .cpp   # Acumulador de passo fixo 1/60s em double
│   │   ├── HighScore.h / .cpp       # Recordes independentes (highscore.dat e rescue_record.dat)
│   │   └── Game.h / .cpp            # Orquestrador multimodal, seleção cosmética e snapshots const
│   ├── gameplay/
│   │   ├── Camera.h / .cpp          # Câmera em 3ª pessoa com perfis Fuga/Resgate + 3 modos (C)
│   │   ├── LaneNavigation.h         # Percepção 3D e utilitários de faixa compartilhados pelas IAs
│   │   ├── World.h / .cpp           # Pool circular 10×18 m + gerador determinístico + salvaguarda
│   │   ├── Player.h / .cpp          # Controlador configurável por CharacterProfile (Dog ou Owner)
│   │   ├── OwnerAI.h / .cpp         # Tutora autônoma no Modo Fuga (FSM 5 estados)
│   │   ├── DogAI.h / .cpp           # Cachorro autônomo no Modo Resgate (FSM 5 estados)
│   │   └── Collision.h / .cpp       # Colisões AABB 3D, swept AABB, Major/Minor e raio de captura
│   ├── animation/                   # Reservado para refatoração com malhas OBJ (Fase 4)
│   ├── assets/                      # Reservado para AssetManager, stb_image.h e loader OBJ (Fase 4)
│   └── graphics/
│       ├── Renderer.h / .cpp        # OpenGL 1.1: drawDogProxy (Poodle), vitrine DogSelect 3D, Owner e cenário
│       └── HUD.h / .cpp             # Menu FUR AWAY, ModeSelect, DogSelect, HUDs, Victory, GameOver e F3
├── assets/
│   ├── models/                      # Modelos .obj/.mtl (Fase 4 — ainda não incorporados)
│   └── textures/                    # Texturas via stb_image.h (Fase 4 — ainda não incorporadas)
├── tests/                           # 16 arquivos de teste (97 testes headless sem OpenGL)
└── build/                           # Saída de compilação (fur_away.exe, fur_away_release.exe, fur_away_tests.exe)
```
