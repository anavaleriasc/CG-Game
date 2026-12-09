# Guia de Apresentação — Pega Totó!

Roteiro técnico e prático para apresentação do projeto **Pega Totó!** na disciplina de **Computação Gráfica** (UFPI), elaborado exclusivamente a partir do código-fonte, comentários técnicos (`// APRESENTACAO`), histórico de commits e documentação do repositório.

---

## 1. Visão Geral e Objetivos do Jogo

**Pega Totó!** é um *endless runner* / jogo de perseguição em 3D com estética *low-poly cartoon* e *cozy*, desenvolvido em **C++14** com **OpenGL 1.1 (fixed-function)**, **GLU** e **FreeGLUT**.

### Modos de Jogo
O jogo compartilha o mesmo motor 3D, cenário procedural, catálogos e sistema de colisões entre dois modos selecionáveis no fluxo `Menu Principal → Jogar → Seleção do Modo`:

1. **Modo Fuga (`GameMode::Escape`):**
   - **Protagonista:** cachorro selecionado pelo jogador (`CharacterType::Dog`, `0,65 m` em pé / `0,32 m` agachado).
   - **Adversária:** tutora controlada pela **`OwnerAI`** (FSM autônoma de 5 estados: `CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`).
   - **Objetivo:** fugir pelo maior tempo possível acumulando distância e biscoitos (`Pontuação = floor(distância) + 10 × biscoitos`), superando o recorde salvo em `highscore.dat`.
   - **Derrota (`GameOver`):** colisão frontal grave (`HIGH_BLOCKING`, `HIGH_WALL`, frente de veículos), 2ª colisão leve dentro da janela de vulnerabilidade de `5,0 s`, ou captura 3D pela tutora (`OwnerCapture`).

2. **Modo Resgate (`GameMode::Rescue`):**
   - **Protagonista:** tutora selecionada pelo jogador (`CharacterType::Owner`, `1,72 m` em pé / `0,92 m` deslizando).
   - **Alvo:** cachorro controlado pela **`DogAI`** (FSM autônoma de 5 estados: `RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`).
   - **Objetivo:** alcançar e capturar o cachorro manualmente (`F`) no menor tempo possível (`Victory`, recorde salvo em `rescue_record.dat`), sem deixá-lo escapar além de `40,0 m` (`DogEscaped`).
   - **Regra anti-ultrapassagem:** a tutora nunca ultrapassa o cachorro (`chaseDistance >= 0,72 m`), mantendo a perseguição na janela de captura (`[0,72 m .. 1,55 m]`).

### Personagens e Separação Cosmética
- **Cães (`src/core/DogCatalog.h/.cpp`):** **Bela** (Poodle, padrão), **Pipoca** (Corgi), **Thor** (Husky) e **Mel** (Beagle).
- **Tutoras (`src/core/OwnerCatalog.h/.cpp`):** **Clara** (Suéter Coral), **Maya** (Jaqueta Menta), **Sofia** (Suéter Lavanda) e **Lia** (Moletom Mostarda).
- **Independência física:** catálogos definem apenas aparência, paleta e caminhos de assets `.obj`/`.mtl`/`.bmp`. Dimensões de hitbox, velocidade e regras de colisão vêm de `CharacterProfile` (`makeDogProfile()` e `makeOwnerPlayerProfile()`).

### Mecânicas Principais e Habilidades
- **Movimentação e verticalidade:** 3 faixas laterais (`-2,2 m`, `0,0 m`, `+2,2 m`), salto (`W`/`↑`/`Espaço`), agachamento/deslizamento (`S`/`↓`), *fast-fall* no ar (`S`/`↓`), passagem exclusiva para cães (`NARROW_PASSAGE`, `0,82 m`), rampas contínuas (`ACCESS_RAMP`), plataformas/veículos elevados (`PARKED_TRUCK` `2,25 m`, `PARKED_VAN` `1,52 m`, `LOADING_TRAILER` `0,78 m`, `CONSTRUCTION_PLATFORM` `1,35 m`), trampolins (`TRAMPOLINE`, impulso automático `15,80 m/s`, pico `~4,57 m`) e muros altos não transitáveis (`HIGH_WALL`, `2,60 m`).
- **Modo Fuga — Power-ups e Habilidades:**
  - **Modo Travessura (`E` com `100%` de energia):** `1,30×` velocidade por `4,0 s`, destrói obstáculos ao contato e desativa poças de lama/irrigadores mantendo combo.
  - **Superfaro (`10 s`):** atração 3D de biscoitos em raio de `4,6 m` (`kSuperScentRadius`) rumo ao centro da hitbox, bloqueada se houver obstáculo ou veículo sólido no caminho (`hasSolidObstacleBetween`).
  - **Superpulo — Botinhas (`8 s`):** multiplica o impulso de salto por `1,26×` (`kSuperJumpImpulseMultiplier`), permitindo superar `HIGH_WALL` (`2,60 m`) sem depender de trampolim.
  - **Coleira Protetora (`15 s`):** absorve 1 impacto grave (deslocando o jogador com segurança e limpando obstáculos à frente por `5,0 s` com efeito visual de fumaça).
  - **Sistema de Combos:** multiplicadores `1×` a `4×` com expiração após `8,0 s` sem ação válida.
- **Modo Resgate — Habilidades:**
  - **Petisco (`E`):** até 5 unidades, alcance de `20 m`, reduz velocidade da `DogAI` em `-35%` por `2,0 s` (cooldown `4,0 s`, não consome fora de alcance).
  - **Brinquedo Favorito (`T`):** até 2 unidades, `-35%` por `3,0 s`.
  - **Chamado pelo nome (`Q`):** alcance `12 m`, recarga `12 s`, provoca hesitação de `1,0 s`.
  - **Captura manual (`F`):** exige proximidade 3D (`|ΔY| <= 0,95 m`) e linha de visão livre de sólidos.
- **Cutscene, Onboarding e Progressão:** cutscene inicial da borboleta (`5,20 s`, 4 etapas, pulável), treino guiado na 1ª partida de cada modo (`0,72×` velocidade inicial, pulável com `Tab`), 3 missões por partida e 8 conquistas persistentes (`achievements.dat`).

---

## 2. Arquitetura e Técnicas de Computação Gráfica Implementadas

### Separação Lógica vs. Renderização e Loop de Passo Fixo
- **Núcleo puro (zero `<GL/...>` e `<windows.h>`):** `src/math/`, `src/core/`, `src/gameplay/` e `src/animation/` permitem testar toda a simulação sem janela gráfica.
- **Renderização desacoplada (`src/graphics/`, `src/assets/AssetManager.*`, `src/app/main.cpp`):** `Renderer` e `HUD` recebem `const Game&` (ou `DebugHudSnapshot` constante) — desenhar nunca altera estado de gameplay.
- **Passo fixo (`src/core/FixedTimestep.cpp`):** `onTimer` mede o tempo decorrido via `std::chrono::steady_clock`, aplica *delta clamping* (`<= 0,05 s`) e avança a simulação em passos fixos de `1/60 s` (máximo 5 subpassos por quadro), mantendo física e IAs independentes do FPS.

### Pipeline OpenGL 1.1 / FreeGLUT
- **Renderização do quadro (`Renderer::renderNoSwap`):** limpa buffers de cor e profundidade (`GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT`), habilita *depth test* (oclusão) e *face culling* (descarte de faces traseiras), configura projeção perspectiva, posiciona a câmera, desenha *sky dome*/nuvens, cenário, personagens/partículas e sobrepõe o HUD 2D.
- **Projeção e Câmera (`Renderer::applyProjection`, `Renderer::applyCamera`, `Camera.cpp`):**
  - `gluPerspective` define FOV, razão de aspecto da janela e planos *near/far*.
  - `gluLookAt` monta a matriz `GL_MODELVIEW` a partir de olho, alvo e vetor *up*, com 3 modos alternáveis por `C` (`ThirdPerson`, `SideChase`, `HighOverview`), suavização vertical de sustentação (`smoothedSupportY_`), recuo/elevação suave em voo impulsionado (`boostedAirFactor_`) e *camera shake* em impactos.
- **Iluminação, Materiais e Neblina (`Renderer::setupLighting`, `setupFog`, `applyMaterialStyle`):**
  - Duas fontes direcionais (`GL_LIGHT0` principal e `GL_LIGHT1` de preenchimento, `w = 0`) calculadas sobre normais de vértice, com componentes ambiente, difusa e especular.
  - `applyMaterialStyle` varia especularidade e `GL_SHININESS` para diferenciar superfícies foscas e brilhantes.
  - `GL_FOG` linear (`GL_LINEAR`) mistura objetos distantes com a cor do horizonte, suavizando o limite dos segmentos recicláveis.
  - **Sombras de contato aproximadas (*blob shadows*):** discos translúcidos desenhados na superfície de apoio abaixo de personagens e itens para leitura visual de altura.
- **Malhas OBJ, Display Lists, Pivôs e Animação Hierárquica (`ObjLoader`, `AssetManager`, `Renderer`):**
  - `ObjLoader` importa vértices, normais e coordenadas UV, incluindo triangulação de polígonos côncavos (*ear clipping*).
  - `AssetManager::init()` compila faixas de malha em **Display Lists** (`glNewList`) após a criação do contexto OpenGL e carrega texturas BMP/JPEG (`ImageLoader`), com fallback procedural garantido se um arquivo estiver ausente; `AssetManager::shutdown()` libera texturas e listas antes do encerramento.
  - **Animação hierárquica por partes rígidas (`Renderer::drawArticulatedDog`):** o corpo define a transformação base e patas, orelhas e cauda recebem rotações locais em torno de seus pivôs isoladas por `glPushMatrix()`/`glPopMatrix()`.
- **HUD 2D e Tipografia TrueType (`HUD.cpp`, `TrueTypeFont.cpp`):**
  - `TrueTypeFont` rasteriza o atlas de glifos da fonte Noto Sans no CPU (via `stb_truetype`, com fallback métrico *headless*).
  - `HUD::render` salva atributos (`glPushAttrib`), desativa iluminação/profundidade, projeta em `glOrtho` (coordenadas de pixel) para que botões e textos não dependam da câmera 3D, e utiliza os mesmos retângulos para desenho e `hitTest` de clique.
- **Colisões AABB, Física Discreta e Object Pooling (`Collision.cpp`, `Player.cpp`, `WalkableSurface.cpp`, `World.cpp`):**
  - Caixas alinhadas aos eixos (AABB 3D) com teste contínuo (*swept AABB*) contra tunneling e verificação de oclusão por segmento (`hasSolidObstacleBetween`).
  - Integrador semi-implícito de Euler (`v += g * dt; y += v * dt`) com `g = -28,0 m/s²` compartilhado entre física de salto e validação procedural de muros/trampolins (`computeBoostedWallClearance`).
  - Pista finita em pool circular pré-alocado de `10 × 18 m` com reciclagem protegida por ID de superfície ocupada (sem alocações dinâmicas no loop principal).
- **Suporte Multiplataforma (Linux / Windows / macOS):**
  - `src/graphics/GlPlatform.h` abstrai `<GL/freeglut.h>` (Linux/Windows ou Homebrew `USE_FREEGLUT=1`) e `<OpenGL/gl.h>` / `<GLUT/glut.h>` nativo no macOS (`GL_SILENCE_DEPRECATION`).
  - `ensureProjectRootWorkingDir` (`src/app/main.cpp`) resolve a raiz do projeto via `_NSGetExecutablePath` (macOS) ou `/proc/self/exe` (Linux).
  - `AudioManager` abstrai `winmm` (Windows), `paplay`/`aplay` (Linux), `afplay` (macOS) e backend `Null` para testes *headless* (`-DPEGA_TOTO_HEADLESS_AUDIO`) ou `FUR_AWAY_NO_AUDIO=1`.

---

## 3. Evolução e Decisões Técnicas (Commits e Comentários)

Com base no histórico Git e nos comentários do código-fonte, destacam-se as seguintes decisões e correções ao longo do desenvolvimento:

1. **Arquitetura incremental em vertical slices (Fases 1 a 3.4 + Expansão):**
   - Construção progressiva do MVP (Modo Fuga + `OwnerAI`), seguida pelo Modo Resgate (`DogAI` + captura manual + regra anti-ultrapassagem), catálogos extensíveis (`DogCatalog`, `OwnerCatalog`), dimensão vertical (`WalkableSurface`, rampas e veículos), trampolins/muros altos (`HIGH_WALL`), modelos 3D articulados das 4 raças e 4 tutoras, sistema de combos/power-ups/progressão e UI TrueType.
2. **Desacoplamento entre aparência e jogabilidade:**
   - Ajustes visuais de porte e focinho das raças em `Renderer` e no `DogCatalog` não alteram `CharacterProfile`, AABBs ou IAs — garantindo comportamento físico idêntico entre Poodle, Corgi, Husky e Beagle.
3. **Ajustes de orientação e pivôs de malhas 3D:**
   - Correção na orientação/escala do modelo `.obj` do biscoito em `Renderer::drawBiscuit` (alinhando o modelo exportado do Blender diretamente sem rotação redundante em `X`) e uso de pivôs locais na hierarquia de partes rígidas de cães e tutoras.
4. **Alcance, oclusão e limpeza de estado em habilidades:**
   - **Superfaro:** passou a atrair biscoitos em 3D até o centro da hitbox do jogador, respeitando `hasSolidObstacleBetween` (nunca puxa através de muros ou caminhões) e limpando `biscuit.beingPulled` ao expirar o efeito.
   - **Superpulo (Botinhas):** calibrado em `1,26×` para superar `HIGH_WALL` (`2,60 m`) com ajuste visual específico por raça e limpeza ao expirar.
   - **SpeedComposer e trampolins:** lentidões simultâneas no Modo Resgate não se empilham (prevalece a mais forte dentro dos limites `kMinEffectiveDogSpeed`), e a trava de trampolim é independente por entidade (`Player`, `OwnerAI`, `DogAI`) para evitar rebotes duplos em *fast-fall* precoce.
5. **Sistema de áudio com sobreposição simultânea:**
   - `Game` emite eventos de som desacoplados (`SoundEvents.h`), consumidos por `AudioManager` com suporte a múltiplos sons simultâneos (ex.: coleta rápida de biscoitos sem supressão por *cooldown*), controle centralizado de volume/mudo integrado ao HUD e validação em `audio_overlap_smoke.cpp` e `test_audio.cpp`.
6. **Otimizações, portabilidade e limpeza do repositório:**
   - Uso de Display Lists no `AssetManager`, zero alocações no loop principal, `-fno-ipa-cp` no `Makefile` para evitar corrupção de pilha em métodos `thiscall` no MinGW GCC 6.3.0 x86, suporte nativo ao macOS (`GlPlatform.h`, `docs/MACOS.md`), reorganização de imagens de menu para `assets/images/` e remoção de arquivos `.rar`, `.blend1` e capturas redundantes.

---

## 4. Roteiro Sugerido de Demonstração ao Vivo

### Pré-checagem antes da banca
No terminal, na raiz do projeto, execute para garantir compilação limpa e todos os testes *headless* aprovados:

```bash
make clean && make -j$(nproc) all test
```

*(Saída esperada: build sem erros e `Total: 180 | Aprovados: 180 | Reprovados: 0`.)*

Para iniciar o jogo:

```bash
./build/pega_toto
```

### Sequência Recomendada na Apresentação

1. **Menu Principal, Áudio e Navegação de UI:**
   - Mostre o menu inicial com câmera panorâmica animada, fonte TrueType (Noto Sans) e controle de áudio no HUD.
   - Abra rapidamente **Instruções** (3 abas), **Habilidades**, **Recordes** e **Conquistas** para mostrar a projeção ortográfica 2D e navegação por mouse/`ESC`.
   - Abra **Personagens**, alterne entre **Bela** (Poodle), **Pipoca** (Corgi), **Thor** (Husky) e **Mel** (Beagle) e entre as 4 tutoras (**Clara**, **Maya**, **Sofia**, **Lia**) na vitrine 3D, destacando que a seleção é puramente cosmética.

2. **Cutscene Inicial e Onboarding:**
   - Inicie o **Modo Fuga**. Deixe os primeiros segundos da cutscene da borboleta rodarem (câmera se aproxima, cachorro se solta da coleira) e pressione `Espaço`/`Enter` para demonstrar o *skip*.
   - Mostre brevemente o treino guiado (`0,72×` velocidade) e pressione `Tab` para pular para a velocidade normal.

3. **Gameplay do Modo Fuga e Câmeras:**
   - Demonstre troca de faixas (`A`/`D` ou `←`/`→`), salto (`Espaço`/`W`), agachamento (`S`/`↓`) sob barreiras suspensas e passagem em `NARROW_PASSAGE`.
   - Alterne os 3 modos de câmera com **`C`** (`ThirdPerson`, `SideChase`, `HighOverview`).
   - Ao coletar biscoitos e encher energia, ative o **Modo Travessura (`E`)** para mostrar a destruição de obstáculos e multiplicador de combo; se aparecerem **Superfaro**, **Superpulo** ou **Coleira Protetora**, destaque seus efeitos visuais e de gameplay.

4. **Depuração Visual e Verticalidade (`F3`, `F4`, `F5`):**
   - Pressione **`F3`** para exibir o *overlay* de depuração (AABBs 3D, superfícies transitáveis, normais, área ativa de trampolins e curva balística prevista).
   - Pressione **`F4`** para demonstrar o percurso determinístico de verticalidade (rampas contínuas, caminhões `2,25 m`, vans e quedas naturais de borda).
   - Pressione **`F5`** para demonstrar o percurso determinístico de **trampolins e muros altos (`HIGH_WALL`)**, mostrando a animação elástica, o voo balístico e a câmera acompanhando a altura.
   - Desative o debug (`F3` novamente) antes de seguir para o segundo modo.

5. **Modo Resgate e Captura Manual (`F`):**
   - Volte ao menu (`ESC`), inicie o **Modo Resgate** (pule cutscene/onboarding se desejar agilizar).
   - Mostre a inversão de papéis: a tutora perseguindo o cachorro controlado pela `DogAI`, o uso de **Petisco (`E`)**, **Brinquedo (`T`)** e **Chamado (`Q`)**, e a impossibilidade de ultrapassar o cachorro.
   - Ao aparecer o aviso de captura, pressione **`F`** para concluir com a tela **`Victory`** e registro de tempo em `rescue_record.dat`.

6. **Encerramento Limpo:**
   - Mostre o modal de saída no menu (Confirmar/Cancelar) e encerre a aplicação, destacando a liberação limpa de texturas, display lists e áudio.

