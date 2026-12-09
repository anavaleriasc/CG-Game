# AGENTS.md — Diretrizes Técnicas para Agentes de Programação

Este documento define as convenções arquiteturais, restrições de compilador e regras operacionais obrigatórias para todas as fases de implementação de **Pega Toto** (título provisório; UFPI — Computação Gráfica 2026.2, prazo: **08/12/2026**).

---

## 1. Conceito Canônico do Jogo (Multimodal + Catálogo de Cachorros + Gameplay Vertical & Trampolins — Fase 3.4)

- **Gênero:** *Endless runner* / perseguição 3D (inspirado em *Subway Surfers*), estética **low-poly, cartoon e cozy**, com dois modos selecionáveis no menu (`GameMode::Escape` e `GameMode::Rescue`) seguidos da seleção cosmética de cachorro (`MenuScreen::DogSelect`, padrão: **Poodle**):
  1. **Modo Fuga (`GameMode::Escape`):** jogador (`Player` com perfil `CharacterType::Dog` / `makeDogProfile()`) controla o **cachorro selecionado** (padrão: `DogBreed::Poodle`) fugindo da tutora (`OwnerAI`, FSM autônoma de 5 estados: `CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`), coletando biscoitos, ativando o **Modo Travessura** (`E`) e batendo o recorde de pontuação (`highscore.dat`).
  2. **Modo Resgate (`GameMode::Rescue`):** jogador (`Player` com perfil `CharacterType::Owner`, `1,72 m` em pé / `0,92 m` deslizando) controla a **tutora** perseguindo o cachorro selecionado controlado pela **`DogAI`** (FSM autônoma de 5 estados: `RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`), coletando/oferecendo petiscos (`E`, alcance `20 m`, `-35%` vel por `2 s`) e executando a **captura manual (`F`)** para alcançar `GameState::Victory` no menor tempo (`rescue_record.dat`).
- **Separação entre aparência e gameplay (`DogCatalog`):** `DogBreed`, `DogAppearance` e `DogCatalog` (`src/core/DogCatalog.h/.cpp`, ZERO `<GL/...>`) definem exclusivamente metadados cosméticos e caminhos futuros de assets (ex.: `assets/models/poodle.obj`). Os atributos físicos do cachorro (`0,65 m` em pé / `0,32 m` agachado, AABB, velocidades, `NARROW_PASSAGE`, `OVERHEAD_DUCKABLE`) permanecem centralizados e independentes da raça em `CharacterProfile` (`makeDogProfile()`).
- **PROIBIDO acoplar lógica de movimentação, colisão ou IA a uma raça específica** e **PROIBIDO implementar `OwnerAI` ou `DogAI` como acompanhamento de distância fixa ou com teletransporte:** ambos os agentes possuem posição, velocidade, faixa, percepção limitada por horizonte e colisão própria (compartilhando utilitários em `src/gameplay/LaneNavigation.h`).
- **Dimensão vertical — Superfícies transitáveis, rampas e plataformas elevadas (`WalkableSurface`, Fase 3.3):**
  - `src/gameplay/WalkableSurface.h/.cpp` (ZERO `<GL/...>`) define `Ground`, `FlatPlatform` e `Ramp` linear `h(t) = h0 + (h1 - h0)·t` com suporte por footprint físico, aterrissagem contínua anti-tunneling (inclusive em *fast-fall*) e queda natural ao sair das bordas sem teletransporte.
  - Estruturas verticais (`ObstacleType::WalkableVehicle` com `FlatPlatform` pareada e rampas `SurfaceType::Ramp`): `ACCESS_RAMP` (`<= 20,6°`), `PARKED_TRUCK` (`2,25 m`, inacessível por salto direto do chão `~1,77 m` discreto / `1,86 m` contínuo), `PARKED_VAN` (`1,52 m`), `LOADING_TRAILER` (`0,78 m`) e `CONSTRUCTION_PLATFORM` (`1,35 m`).
  - Padrões procedurais verticais **A–F** validados pela física de salto preservando rota terrestre segura (`|Δlane| <= 1`) em todos os segmentos, além do percurso determinístico de depuração vertical (**`F4`**). Veículos móveis (Etapa 3.3.4 opcional) permanecem adiados.
- **Trampolins, muros altos e saltos impulsionados (Fase 3.4):**
  - `Trampoline` (lona elástica ativa a `Y = baseY + 0,24 m`, `1,90 m × 1,80 m`, instalável no chão ou sobre plataformas) ativa automaticamente por contato de corrida ou aterrissagem (sem exigir `Espaço`), com trava independente por entidade (`Player`, `OwnerAI`, `DogAI`, liberada apenas ao deixar a projeção horizontal da lona para impedir rebote duplo em *fast-fall* precoce) e rejeição de ativação através de obstáculo sólido.
  - Salto impulsionado usa o mesmo integrador semi-implícito de Euler (`g = -28,0 m/s²`, `dt = 1/60 s`) com `v0 = 15,80 m/s` (`~1,55×` o salto normal `10,2 m/s`), atingindo pico discreto `~4,57 m` a partir do chão (`y0 = 0,24 m`) e tempo de voo `~1,12 s`, mantendo controle lateral e *fast-fall* sem invulnerabilidade artificial.
  - `ObstacleType::HighWall` (`1,92 m × 2,60 m × 0,52 m`, estilos tijolo/cerca alta/tapume) é sólido e **não transitável** (excluído de `obstacleTopSupportsFootprint` e do *grace* de pouso em topo): impacto frontal ou no topo é `MajorCollision` (`GameOver`), enquanto raspão lateral é `Minor` com rebote automático para a faixa de origem. Bloqueia também captura e coleta através do muro.
  - Padrões procedurais de trampolim **3.4 A–F** (`TrampolineIntro`, `TrampolineRewardArc`, `TrampolineToTruck`, `TrampolineWallToPlatform`, `TrampolineRouteChoice`, `TrampolineElevated`) validados por `computeBoostedWallClearance` + percurso determinístico **`F5`** (mutuamente exclusivo com `F4`).
- **Condições de derrota (`GameOver`) e vitória (`Victory`):**
  1. **Colisão grave (`MajorCollision`):** impacto **frontal** em `HIGH_BLOCKING`, `HIGH_WALL` (inclusive sobre o topo — muro não é superfície transitável), paredes frontais (`FrontalCollision`) de veículos/rampas nos dois modos e `NARROW_PASSAGE` para a tutora no Modo Resgate (independe de cooldown, energia, velocidade, salto impulsionado ou Modo Travessura). Cair do ar ou correr sobre o topo de plataformas/veículos ou obstáculos convencionais (`Support`/`Landing`, exceto `HighWall`) nunca gera penalidade nem Game Over; impacto na face inferior (`UndersideCollision`) limita a subida sem atravessar.
  2. **Colisão leve e vulnerabilidade (`RepeatedMinorCollision`):** 1ª colisão leve (`LOW_JUMPABLE`, `OVERHEAD_DUCKABLE`, viga superior da `NARROW_PASSAGE` para o cachorro, ou **colisão lateral** contra obstáculo alto / muro / veículo / cunha de rampa — que aciona rebote automático para a faixa de origem sem encerrar a partida) aplica `-40%` de velocidade por `1,0 s` e inicia janela de vulnerabilidade de `5,0 s`; uma 2ª colisão leve antes do término da janela provoca `GameOver` (restaurada após `5,0 s`).
  3. **Captura pela tutora (`OwnerCapture`, Modo Fuga):** `OwnerAI` entra em `CAPTURE` com alinhamento 3D completo (incluindo `|ΔY| <= 0,95 m` e linha livre de veículos/muros/obstáculos sólidos).
  4. **Fuga do cachorro (`DogEscaped`, Modo Resgate):** cachorro ultrapassa `40,0 m` à frente da tutora.
  5. **Vitória (`Victory`, Modo Resgate):** captura manual (`F`) com alinhamento 3D (`|ΔY| <= 0,95 m`) e linha livre de obstáculos/muros/veículos sólidos.
- **Prioridade de escopo:** preservar integralmente o MVP + P1 (`NARROW_PASSAGE`), o Modo Resgate (Fase 3.1), o catálogo extensível + seleção de personagens (Fase 3.2), o gameplay vertical (Fase 3.3) e trampolins/muros/saltos impulsionados (Fase 3.4), sem antecipar modelos externos `.obj` ou texturas (`stb_image.h`) antes da autorização da Fase 4.

---

## 2. Toolchain, Padrão C++ e Restrições de Compilação

### Compilador Primário Verificado
- **Compilador padrão:** `C:\MinGW\bin\g++.exe` (`MinGW.org GCC 6.3.0-1`, **x86 32-bit**, thread model `win32`).
- **Build tool:** `C:\MinGW\bin\mingw32-make.exe` (GNU Make `3.82.90`).
- **Executáveis canônicos (`Makefile`):** `build/pega_toto.exe`, `build/pega_toto_release.exe` e `build/pega_toto_tests.exe`.
- **Aviso crítico de `PATH`:** existe também `C:\msys64\ucrt64\bin\g++.exe` (GCC 15.2.0, **x64 64-bit**, sem FreeGLUT instalado). **Nunca misture objetos/bibliotecas de 32-bit (`C:\MinGW`) com o compilador de 64-bit (`C:\msys64\ucrt64`).** Sempre invoque explicitamente o toolchain definido no `Makefile`.

### Padrão C++ Obrigatório: **C++14 (`-std=c++14`)**
Para garantir compilação sem falhas em `MinGW.org GCC 6.3.0` (e portabilidade para TDM-GCC/Falcon e MSYS2):
- **Permitido:** recursos estáveis de C++11/C++14 (`auto`, `enum class`, `nullptr`, `std::vector`, `std::array`, `std::string`, `std::unordered_map`, `std::unique_ptr`, `std::make_unique`, `std::chrono`, `std::mt19937`, `std::to_string`, `<fstream>`, lambdas, range-for).
- **PROIBIDO:**
  - Qualquer recurso de C++17 ou superior (`std::optional`, `std::variant`, `std::string_view`, `std::filesystem`, *structured bindings*, `if constexpr`, `std::clamp` — implemente `clamp` em `src/math/MathTypes.h`).
  - `<thread>`, `<mutex>`, `<future>` (o GCC 6.3.0 local usa thread model `win32` e falha ao compilar `std::thread`). Todo o jogo deve permanecer **single-threaded**.
  - Dependências de MSVC ou Clang local (incompleto sem Windows SDK).

### API Gráfica Obrigatória
- **OpenGL 1.1 fixed-function + GLU + FreeGLUT** (`<GL/freeglut.h>`, `<GL/glu.h>`).
- **PROIBIDO:** introduzir Unity, Unreal Engine, Godot, SDL2, SFML, GLFW, GLEW/GLAD ou shaders GLSL modernos, salvo autorização explícita do usuário.
- Não utilize funções OpenGL > 1.1 diretamente sem verificação de exportação na `libopengl32.a` (**não use VBOs/`glGenBuffers`**; use Vertex Arrays `glVertexPointer`/`glNormalPointer`/`glTexCoordPointer`/`glDrawArrays` ou Display Lists `glNewList`).

---

## 3. Regras Arquiteturais Inegociáveis

### Separação Lógica vs. Renderização
- **Módulos puros (ZERO `#include <GL/...>` e ZERO `#include <windows.h>`):**
  - `src/math/`
  - `src/core/` (`DogCatalog.*`, `GameConfig.h`, `GameState.h`, `FixedTimestep.*`, `HighScore.*`, `Game.*`)
  - `src/gameplay/` (`Player`, `OwnerAI`, `DogAI`, `LaneNavigation`, `WalkableSurface`, `World`, `Collision`, `Camera`)
  - `src/animation/`
  - `src/assets/` (dados de malha/imagem e utilitários CPU, quando adicionados na Fase 4)
- **Módulos gráficos (podem incluir `<GL/freeglut.h>` e `<GL/glu.h>`):**
  - `src/assets/AssetManager.*` (Fase 4)
  - `src/graphics/` (`Renderer.*`, `HUD.*`)
  - `src/app/main.cpp`
- `Renderer` e `HUD` só podem receber `const Game&` (ou snapshots `const`) — **nunca altere estado de gameplay dentro de callbacks de renderização**.
- `Renderer::drawDogProxy(const DogRenderState&)` consome o mesmo `DogRenderState` (incluindo `breed`, paleta e metadados de escala/rotação vindos de `DogCatalog`) nos dois modos e na vitrine 3D de `MenuScreen::DogSelect`, sem duplicar código de renderização.

### Convenção de Coordenadas (Obrigatória em Todo o Código)
- **`X`:** movimento lateral (`+X` = direita). Faixas em `-2.2f` (esquerda, índice `-1`), `0.0f` (centro, índice `0`), `+2.2f` (direita, índice `+1`).
- **`Y`:** altura (`Y = 0.0f` = superfície da rua, `+Y` = cima).
- **`-Z`:** direção de avanço (cachorro e tutora correm para `Z` cada vez mais negativo).
- **Relação de perseguição:** a tutora corre **atrás** do cachorro (`owner.z > dog.z`, logo `chaseDistance = owner.z - dog.z > 0`).
- Unidades em metros lógicos (`float`).

### Parâmetros Configuráveis de Balanceamento
- Todos os parâmetros do **Modo Travessura**, da física de corrida/faixas/salto/agachamento (`makeDogProfile()`, `makeOwnerPlayerProfile()`), da dificuldade progressiva, dos 3 modos de câmera (`ThirdPerson`, `SideChase`, `HighOverview`), dos petiscos, da captura manual, da `OwnerAI` e da `DogAI` devem permanecer centralizados em `src/core/GameConfig.h`.

### Desempenho e Memória
- **Game loop com passo fixo (`1.0f / 60.0f`)** e delta clamping (`<= 0.05f`). Nunca acoplar física ou velocidade das IAs a FPS.
- **Zero alocações dinâmicas no loop principal (`update` / `render`):** pré-alocar o pool de segmentos em `World::init()`, reutilizar vetores com `clear()` e usar buffers fixos em `DebugHudSnapshot`.
- **Reciclagem segura para ambas as entidades:** considerar os limites espaciais completos de cada segmento (`[zFront, zBack]`), as posições da entidade mais avançada e da mais atrasada e os IDs de superfícies atualmente ocupadas (impedindo reciclagem de plataforma/rampa sob os pés de qualquer entidade), aplicando salvaguarda de horizonte mínimo sem jamais usar teletransporte ou distância fixa.
- **Carregamento de assets na Fase 4:** não escrever carregador genérico de imagens do zero (preferir `stb_image.h` validado em C++14 e registrado em `LICENSES.md`); para modelos `.obj`, priorizar reaproveitamento de carregador das aulas ou `TinyObjLoader` compatível com C++14, integrando via `AssetManager` a partir dos caminhos declarados em `DogCatalog` (`DogAppearance::modelPath`/`materialPath`).
- Usar RAII (`std::vector`, `std::unique_ptr`) e liberar recursos OpenGL (`glDeleteTextures`, `glDeleteLists`) em `AssetManager::shutdown()` antes da destruição do contexto gráfico.
- Habilitar `glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS)` para encerramento limpo.

---

## 4. Convenções de Código e Caminhos

- **Nomes de arquivos e caminhos internos:** usar apenas caracteres **ASCII sem espaços** (ex.: `src/core/DogCatalog.cpp`, `assets/models/poodle.obj`). O diretório raiz do workspace pode conter espaços/acentos no caminho pai (`Computação Gráfica`), portanto o `Makefile` e os loaders devem usar sempre **caminhos relativos** (`assets/...`, `src/...`, `data/...`).
- **Estilo:**
  - Classes e structs: `PascalCase` (`DogCatalog`, `OwnerAI`, `DogAI`, `HighScore`, `DebugHudSnapshot`).
  - Métodos e variáveis locais: `camelCase` (`selectDogBreed`, `chaseDistance`).
  - Membros privados: sufixo `_` (`camelCase_`).
  - Constantes: `kPascalCase` (`kLaneWidth`, `kMischiefDuration`).
  - Headers com `#pragma once` e mínimo de includes transitivos.
- **Warnings e flag de segurança GCC 6.3.0:** compilar sempre com `-Wall -Wextra -Wpedantic` mantendo **zero warnings** em `src/`, preservar `-fno-ipa-cp` em `RELEASE_CXXFLAGS` e manter os auxiliares puros de `HUD` como `static` (`__cdecl`) para evitar corrupção de pilha em clones `.constprop` de métodos `thiscall` sob `-O2` no MinGW x86 32-bit.
- **Nota sobre `.gitignore`:** arquivos `.obj` compilados são ignorados, mas malhas Wavefront em `assets/**/*.obj` e `tests/**/*.obj` são explicitamente permitidas; backups históricos (`backup_phase3_mvp/`, `backup_phase3_1/`, `backup_phase3_2/`, `backup_phase3_3/`) e arquivos de recorde locais (`highscore.dat`, `rescue_record.dat`) são ignorados e preservados.

---

## 5. Qualidade, Testes e Verificação

- **Nunca invente resultados** de compilação, execução ou testes. Sempre execute os comandos reais e reporte exatamente o que passou ou falhou.
- Toda alteração em `math/`, `gameplay/`, `animation/`, `core/` ou parsers de `assets/` deve manter `mingw32-make test` compilando e passando 100% sem janela gráfica.
- **Invariantes obrigatórios testados (`127/127` testes *headless* na Fase 3.4):**
  1. Gerador determinístico de obstáculos em `World` preserva conectividade de rota segura por mudanças adjacentes de faixa (`|Δlane| <= 1`) entre fileiras consecutivas e entre segmentos, sem sobreposição indevida de obstáculos ou biscoitos, validado em teste de estresse de `1.200+` gerações de segmentos com múltiplas sementes.
  2. `CollisionSystem` executa testes AABB 3D (`X`, `Y`, `Z`) com *swept AABB* anti-tunneling, aplicando penalidade única por evento de obstáculo e coleta única por biscoito.
  3. `Player` passa sob `OVERHEAD_DUCKABLE` agachado (`0,32 m` para cachorro; `0,92 m` para tutora em Resgate), respeita trava de teto, salta sobre `LOW_JUMPABLE` sem salto duplo, atravessa `NARROW_PASSAGE` (`0,82 m`) como cachorro enquanto a AABB da tutora (`1,72 m` / `0,92 m`) sofre colisão grave, e ativa/consome corretamente o **Modo Travessura** ou **petiscos**.
  4. `OwnerAI` (Modo Fuga) e `DogAI` (Modo Resgate) tomam decisões autônomas em suas respectivas FSMs de 5 estados com física própria, percepção limitada por horizonte, reconhecimento geométrico de `NARROW_PASSAGE` e rampas/plataformas, captura 3D coerente (altura e linha livre), petiscos com alcance/cooldown, recordes independentes e zero teletransporte/distância fixa.
  5. `DogCatalog` e fluxo de seleção (`MenuScreen::DogSelect`): `Poodle` registrado como padrão único disponível, consulta por enum/ID, fallback seguro para IDs inválidos ou raças indisponíveis, navegação estável com 1 ou múltiplas opções (via fixtures exclusivos de teste), preservação em `reset()`, troca de modo sem vazamento de estado e isolamento total entre aparência e física.
  6. Gameplay vertical (`WalkableSurface` + `test_vertical_gameplay.cpp`, `16` suítes): interpolação linear de rampas, sustentação contínua rampa→caminhão→descida natural, saltos entre plataformas (mesma altura, ascendente, rejeição de salto direto para `2,25 m`, *fast-fall* anti-tunneling), classificação de contatos (`Support`, `Landing`, `FrontalCollision`, `LateralCollision`, `RampBodyCollision`, `UndersideCollision`), transições laterais em altura, coleta 3D isolada por altura, IAs verticais, geração dos 6 padrões A–F, reciclagem protegida por superfície, percurso determinístico `F4`, equivalência 30/60/120 FPS e elevação suave da câmera nos 3 modos.
  7. Trampolins, muros altos e saltos impulsionados (`test_trampoline_highwall.cpp`, `7` suítes): ativação automática por corrida/aterrissagem sem rebote duplo (inclusive em *fast-fall* precoce), independência de travas por entidade (`Player`/`OwnerAI`/`DogAI`), bloqueio de ativação através de obstáculo sólido, física balística discreta (`15,8 m/s`, controle lateral, *fast-fall*, aterrissagem em caminhão e trampolim elevado), `HighWall` não transitável sem invulnerabilidade artificial em voo, coleta de biscoitos em arco elevado sem coleta através do muro, geração dos 6 padrões 3.4 A–F validados por `computeBoostedWallClearance`, reciclagem prolongada nos dois modos, desvio/salto/bloqueio de captura das IAs, pista determinística `F5`, câmera em voo alto e equivalência 30/60/120 FPS.
- **Fallback obrigatório de assets e save:** se um `.obj`, textura ou arquivo de recorde estiver ausente/corrompido, o programa deve registrar aviso em `stderr` e recorrer a fallback seguro sem encerrar abruptamente.

---

## 6. Limites Operacionais e Segurança

- **Não instale dependências globais** nem altere variáveis de ambiente ou configurações do sistema sem autorização explícita do usuário.
- **Não baixe modelos 3D automaticamente** da internet. Se o usuário fornecer ou autorizar assets externos na Fase 4, registre imediatamente autor, origem e licença em `LICENSES.md`.
- **Não execute `git commit`, `git push` ou operações remotas** sem autorização expressa do usuário.
- **Não exclua arquivos existentes** nem modifique backups históricos (`backup_phase3_mvp/`, `backup_phase3_1/`, `backup_phase3_2/`, `backup_phase3_3/`) sem solicitação explícita.
- **Respeite o escopo e o prazo (08/12/2026):** preserve o MVP + P1 + Modo Resgate + seleção de personagens + gameplay vertical (Fase 3.3) + trampolins e muros altos (Fase 3.4), aguardando autorização explícita para a Fase 4.
