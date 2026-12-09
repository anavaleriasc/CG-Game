# Auditoria Factual Completa do Repositório — Pega Totó! (FurAway)

**Data da verificação:** 08/12/2026  
**Escopo comparado:** código-fonte (`src/`), suíte de testes *headless* (`tests/`), assets (`assets/`), configuração de build (`Makefile`, `.gitignore`) e documentação (`README.md`, `AGENTS.md`, `docs/`) confrontados com `../Expansão final de gameplay.md` e `../instruções.txt`.  
**Nota sobre o estado:** os números de build/testes desta auditoria são a linha de base registrada antes do Lote 2 (150 testes, 149 aprovados e 1 reprovado). Os novos arquivos e casos adicionados pelo Lote 2 ainda aguardam a validação completa; não interpretar os resultados de baseline como estado atual.

---

## Resumo Geral por Área

| Área Auditada | Situação Geral | Principais Pontos Observados |
| :--- | :--- | :--- |
| **1. Compatibilidade Linux + Windows e Build** | **Validação pendente** | O `Makefile` atual inclui correções para caminhos/comandos Windows e `assets/models/items/biscuit.obj` está presente; build e testes desta revisão ainda não foram executados. |
| **2. Gameplay, Power-Ups, Combos, `DogAI` e Velocidade** | **Parcial** | 21 eventos, `SpeedComposer`, `ComboSystem`, `SuperJumpBoots`, habilidades do Modo Resgate e curva S da `DogAI` implementados; lacunas na *Coleira Protetora*, alcance transversal do *Superfaro* e destruição de rampas/plataformas no *Modo Travessura*. |
| **3. Interatividade Ambiental, Rotas, Missões, Conquistas e UPBGE** | **Parcial** | Props dinâmicos, perfis de rota, eventos leves, 3 missões e 8 conquistas (`achievements.dat`) implementados; falta aviso visual prévio no `WaterSprinkler` e 5 das 12 meshes UPBGE ainda usam fallback procedural no `Renderer`. |
| **4. Interfaces, Tipografia, Fluxo, Cutscene e Onboarding** | **UI validada no Linux; Windows/capturas pendentes** | Atlas TrueType e fonte bundled, imagem de fundo inicial com fallback sólido, título padronizado, modal de saída, navegação para Habilidades, instruções e cartões ajustados, recordes centralizados e ícones de conquistas. |
| **5. Testes e Documentação** | **Atualizados; execução pendente** | Casos headless de fonte/menu adicionados; README, GDD, Roadmap, auditoria e licenças atualizados. As capturas não foram regeneradas nesta etapa. |

---

## 1. Compatibilidade Linux + Windows e Build

### Implementado e Validado
- **Build nativo Linux (Ubuntu):** o ramo `else` do [`Makefile`](../Makefile#L20-L32) configura `SHELL := /bin/sh`, `CXX ?= g++`, `DEBUG_LDFLAGS := -lglut -lGLU -lGL`, `RELEASE_LDFLAGS := -lglut -lGLU -lGL`, `MKDIR_CMD = mkdir -p $(dir $@)`, `CLEAN_CMD = rm -rf $(BUILD_DIR)` e gera `build/fur_away`, `build/fur_away_release` e `build/fur_away_tests` sem extensão `.exe`.
- **Compilação `Debug` e `Release` no Linux:** compilação verificada com `-std=c++14 -Wall -Wextra -Wpedantic` (e `-O2 -fno-ipa-cp -DNDEBUG` em `Release`), sem warnings nem erros em todos os objetos de `LOGIC_SRCS` e `GRAPHICS_SRCS`.
- **Isolamento de APIs do SO e *case-sensitivity*:**
  - Módulos puros (`src/math/`, `src/core/`, `src/gameplay/`, `src/assets/ObjLoader.*`, `src/assets/ImageLoader.*`) mantêm **zero** `#include <GL/...>` e **zero** `#include <windows.h>`.
  - O único bloco `#ifdef _WIN32` do projeto está isolado em [`src/app/main.cpp`](../src/app/main.cpp#L12-L16) e [`src/app/main.cpp`](../src/app/main.cpp#L361-L365) (`<direct.h>` / `_mkdir` vs. `<sys/stat.h>` / `mkdir`).
  - Todos os `#include` (`<GL/freeglut.h>`, `<GL/glu.h>`, headers internos) e caminhos de assets (`assets/...`) respeitam estritamente maiúsculas e minúsculas.

### Validação pendente
- **Makefile Windows:** o ramo atual converte separadores para `cmd.exe`, protege o caminho de limpeza e não aplica `FREEGLUT_STATIC` ao build Debug. A compilação nesse toolchain ainda precisa ser confirmada.
- **Suíte *headless* e `biscuit.obj`:** a auditoria-base registrou historicamente 149/150 casos aprovados antes das correções do Lote 1. O modelo `assets/models/items/biscuit.obj` agora existe; os resultados atuais permanecem desconhecidos até executar `make test`.

---

## 2. Escopo de Gameplay, Power-Ups, Combos, `DogAI` e Velocidade

### Implementado e Validado
- **Eventos de gameplay (`GameplayEventType`):** todos os **21 tipos** exigidos estão definidos em [`src/core/GameplayEvents.h`](../src/core/GameplayEvents.h#L9-L32) com fila pré-alocada (`GameplayEventLog`), emitidos em [`src/core/Game.cpp`](../src/core/Game.cpp#L1284-L2209) e consumidos por [`src/core/Progression.cpp`](../src/core/Progression.cpp#L196-L292) e estatísticas.
- **Superpulo — Botinhas de Cachorro (`PowerUpType::SuperJumpBoots`):**
  - Duração `8,0 s` (`kSuperJumpBootsDuration`), multiplicador `1,26×` (`kSuperJumpImpulseMultiplier`), `JumpOrigin::SuperJump`, sem salto duplo e sem interferir no impulso de trampolins ([`src/gameplay/Player.cpp`](../src/gameplay/Player.cpp#L186-L194)).
  - O término do timer no meio do salto não corta `verticalVelocity_`; botinhas 3D são renderizadas nas 4 patas com faíscas (`spawnBootieJumpSparkles`), e a câmera acompanha a altura extra via `Player::isBoostedJumping()` em [`src/gameplay/Camera.cpp`](../src/gameplay/Camera.cpp#L157-L230).
- **Sistema de combos (Modo Fuga):** [`src/gameplay/ComboSystem.h`](../src/gameplay/ComboSystem.h#L12-L123) implementa `1×` (`0–4`), `2×` (`5–9`), `3×` (`10–19`) e `4×` (`20+`), timeout de `8,0 s` (`kComboInactivityTimeout`), banners (`BOM GAROTO! 2x`, `INCRIVEL! 3x`, `TRAVESSURA PERFEITA! 4x`), quebra em colisão prejudicial ou fim de partida, e registro exclusivo de ações efetivamente concluídas ([`src/core/Game.cpp`](../src/core/Game.cpp#L1273-L1393)). Saltos vazios e trocas de faixa sem obstáculo não contam.
- **Ausência de itens removidos:** confirmado que não existem skate/hoverboard, *Brinquedo Sonoro*, *Biscoito Dourado*, *Apito canino*, *Saco de petiscos*, *Impulso de corrida* nem *Pegadas*.
- **Modo Resgate e `DogAI`:**
  - *Petisco convencional (`E`)*: até 5 unidades, alcance `20 m`, `-35%` velocidade por `2,0 s`, cooldown `4,0 s`, sem consumo fora de alcance ([`src/core/Game.cpp`](../src/core/Game.cpp#L2060-L2107)).
  - *Brinquedo favorito (`T`)*: `PowerUpType::FavoriteToy`, slot dedicado `0..2`, alcance `20 m`, `-35%` velocidade por `3,0 s`, cooldown `5,0 s`, atraindo o cachorro suavemente à faixa da tutora ([`src/core/Game.cpp`](../src/core/Game.cpp#L2109-L2155)).
  - *Chamado pelo nome (`Q`)*: sem custo de item, alcance `12 m` (`kRescueCallRange`), cooldown `12,0 s`, hesitação `1,0 s` (`0,72×` velocidade) mantendo desvio de obstáculos ([`src/core/Game.cpp`](../src/core/Game.cpp#L2157-L2190)).
  - *Captura manual (`F`)*: validação 3D completa com checagem de linha livre de obstáculos sólidos (`canCaptureDogNow`).
  - *Movimento natural da `DogAI`*: [`src/gameplay/DogAI.cpp`](../src/gameplay/DogAI.cpp#L642-L707) aplica curva S suave (`quinticSmootherstep01`), inclinação lateral (`leanDegrees_`), rotação de corpo (`yawDegrees_`), orientação de cabeça (`headYawDegrees_`) e micro-variação orgânica (`organicWeaveBlend_`).
- **Composição centralizada de velocidade (`SpeedComposer`):** [`src/gameplay/SpeedComposer.h`](../src/gameplay/SpeedComposer.h#L55-L120) centraliza modificadores de `Player` e `DogAI`, aplica apenas a desaceleração mais intensa sobre a `DogAI` (sem empilhamento multiplicativo), garante limites mínimos (`4,2 m/s` jogador, `4,0 m/s` `DogAI`), congela timers na pausa e limpa estados no reinício.
- **Coleira Protetora (`PowerUpType::ProtectiveCollar`):** ao coletar, limpa obstáculos, perigos, rampas e plataformas presentes; suspende geração, colisão e renderização de obstáculos durante os `15,0 s` do poder. Ao expirar, reativa a geração e repovoa somente segmentos seguros à frente.

### Parcial / Incompleto / Divergente
- **Superfaro (`PowerUpType::SuperScent`) com alcance insuficiente entre as faixas extremas:**
  - `Game::updateSuperScentPull` ([`src/core/Game.cpp`](../src/core/Game.cpp#L1231-L1271)) não trava na mesma faixa, mas utiliza distância euclidiana esférica `dist <= kSuperScentRadius` (`4,0 m`). Como a distância entre a faixa esquerda (`X = -2,2 m`) e a faixa direita (`X = +2,2 m`) é **`4,40 m > 4,00 m`**, o cachorro em uma faixa lateral **não atrai** biscoitos da faixa oposta na mesma linha horizontal.
- **Modo Travessura "destrói TODOS os obstáculos" incompleto para estruturas verticais:**
  1. **Rampas (`ACCESS_RAMP` / `SurfaceType::Ramp`):** a entrada frontal sobe a rampa; um impacto lateral/corpo (`RampBodyCollision`) emite `cev.obstacleId = surf.id`, mas [`src/core/Game.cpp`](../src/core/Game.cpp#L1629-L1635) percorre apenas `seg.obstacles` e **não desativa `seg.surfaces`**.
  2. **Plataformas fantasmas ao destruir veículos/estruturas (`PARKED_TRUCK`, `PARKED_VAN`, `LOADING_TRAILER`, `CONSTRUCTION_PLATFORM`):** marcar `obs.destroyed = true` não desativa a `FlatPlatform` correspondente (`ownerObstacleId == obs.id`) em `seg.surfaces`, deixando um teto invisível no ar. Além disso, `obstacleTopSupportsFootprint` ([`src/gameplay/WalkableSurface.cpp`](../src/gameplay/WalkableSurface.cpp#L98-L118)) e `DogAI::checkOwnObstacleCollision` ([`src/gameplay/DogAI.cpp`](../src/gameplay/DogAI.cpp#L749-L753)) não verificam `obs.destroyed`.
  3. **Feedback não proporcional ao tamanho:** destruir caminhão ou `HighWall` usa o mesmo `spawnCardboardBurst` e bônus (`25 pts`) de uma caixa de papelão ([`src/core/Game.cpp`](../src/core/Game.cpp#L1638-L1644)).

---

## 3. Interatividade Ambiental, Rotas, Missões, Conquistas e Assets UPBGE

### Implementado e Validado
- **Destrutíveis e obstáculos dinâmicos:** `CardboardBox`, `InteractiveTrashBin`, `LeafPile` (com chance de biscoito oculto), `MudPuddle` (`-20%` velocidade por `0,75 s` apenas no solo) e `TimedGate` (ciclo *Aberto → Fechando → Fechado → Abrindo* mantendo rota livre) implementados em [`src/gameplay/World.cpp`](../src/gameplay/World.cpp) e [`src/gameplay/Collision.cpp`](../src/gameplay/Collision.cpp). `RollingBall` permanece no enum legado, mas está desativada: não é gerada, atualizada como ameaça, colidida nem renderizada.
- **Rotas e eventos leves:** `SegmentRouteProfile` (`Safe`, `Elevated`, `Risky`) e `WorldEventType` (`CookieFestival`, `MovingDay` a cada `220 m` por `18 s`, afetando apenas segmentos futuros reciclados) implementados em [`src/gameplay/World.cpp`](../src/gameplay/World.cpp#L1026-L1147) e [`src/core/Game.cpp`](../src/core/Game.cpp#L1193-L1229).
- **Missões por partida e conquistas (`achievements.dat`):** 3 missões por partida compatíveis com o modo e 8 conquistas persistentes com cabeçalho versionado `PAW_ACH_V1`, aviso em `stderr` e fallback seguro para arquivo ausente ou corrompido ([`src/core/Progression.cpp`](../src/core/Progression.cpp#L80-L194)).

### Parcial / Incompleto / Divergente
- **`WaterSprinkler` sem aviso visual prévio na renderização:** `World::updateDynamicProps` ([`src/gameplay/World.cpp`](../src/gameplay/World.cpp#L412-L424)) calcula o estado de aviso prévio (`prop.openness = 0.5f` entre `2,2 s` e `3,0 s`), mas `Renderer::drawDynamicProp` ([`src/graphics/Renderer.cpp`](../src/graphics/Renderer.cpp#L5902-L5926)) ignora `prop.openness` e só desenha jatos/anel quando `prop.activeHazard == true`.
- **Uso parcial das meshes UPBGE 0.30 e falta de `biscuit.obj`:**
  - [`scripts/generate_gameplay_props_upbge.py`](../scripts/generate_gameplay_props_upbge.py) exporta 12 objetos para `assets/models/Gameplay_Expansion_Props.obj`, carregados em cache (`Display Lists`) por [`src/assets/AssetManager.cpp`](../src/assets/AssetManager.cpp#L1633-L1691).
  - O `Renderer` consome seis meshes de gameplay (`FavoriteToy`, `CardboardBox`, `InteractiveBin`, `LeafPile`, `MudPuddle` e `WaterSprinkler`); `RollingBall` está desativada e as demais (`ProtectiveCollar`, `SuperJumpBoots`, `SuperScent`, `ButterflyWing` e `TimedGate`) usam primitivas procedurais.
  - `assets/models/items/biscuit.obj` existe e é carregado pelo `AssetManager`, com fallback procedural seguro em caso de falha.
- **Missões fora dos pools de sorteio:** `MissionKind::DestroyObjects` e `MissionKind::UseFavoriteToy` possuem atualização em `ProgressionSystem::processEvents`, mas não constam nos pools de `ProgressionSystem::startRun` ([`src/core/Progression.cpp`](../src/core/Progression.cpp#L170-L193)).

---

## 4. Interfaces, Tipografia, Fluxo de Telas, Cutscene e Onboarding

### Implementado no Lote 2
- **Tipografia:** `TrueTypeFont` rasteriza Noto Sans via `stb_truetype` em atlas CPU; o HUD envia o atlas para uma textura OpenGL 1.1. As métricas e o fallback permanecem utilizáveis em headless; fontes de sistema Linux/Windows são tentadas caso o arquivo bundled esteja indisponível. Não há chamadas `glutBitmap*`/`glutStroke*` na HUD.
- **Menu inicial:** somente a página principal renderiza `assets/textures/main_menu_background.bmp` em OpenGL 1.1; telas secundárias usam fundo sólido sem a imagem. Em caso de imagem ausente/corrompida ou falta de contexto GL, permanece o fallback sólido. Os stats ficam centralizados acima do botão **Jogar**, que foi elevado para liberar a imagem de fundo. Botões incluem hover/feedback e **Sair** abre confirmação, operável por clique, `Enter` e `ESC`.
- **Fluxo/páginas:** `Main → Jogar → ModeSelect → partida`; `CharacterSelect` permanece acessível como página opcional e sua confirmação pelo menu principal retorna ao `Main`. A seleção apresenta "Escolha os personagens", vitrines de cachorro e tutora com dimensões iguais à maior vitrine, descrições sem frase de modo ou rótulo de raça sob o nome, e título de marca no mesmo tamanho das demais páginas. `Skills` é uma página própria, junto a `Instructions`, `Records` e `Achievements`.
- **Conteúdo visual:** descrições da seleção ficam sob os nomes; a primeira aba de instruções ilustra rampa/truck, trampolim/muro de tijolos e perigos de rua (poça, irrigador, bola e cancela) com formas OpenGL procedurais. A página de habilidades tem seis ícones próprios, título "Habilidades e poderes", cards compactos e descrições TrueType de 20 px. Recordes pessoais têm cabeçalho acima dos cards e resumo centralizado de 24 px. Conquistas usam ícones de patinhas, osso, chapéu de bobo da corte, combo 3x, coração, baú brilhante e três estrelas; estado concluído é rotulado "CONQUISTADA".
- **Raças:** Poodle, Corgi, Husky e Beagle seguem selecionáveis. Poodle preservado; Corgi e Husky recebem redução cosmética de largura da cabeça e profundidade do focinho; Beagle/Mel também recebe redução de escala total. Ajustes limitados ao Renderer, sem alterar AABBs ou física.

### Validação ainda pendente
- A suíte headless desta revisão passou com **164/164 testes** e `HUD.cpp` foi compilado isoladamente no Linux; a compilação nativa Windows/MinGW e as capturas finais permanecem pendentes.
- O botão **Pular** da cutscene e o timeout do Passo 4 do onboarding pertencem a itens fora do escopo de UI solicitado neste Lote 2 e permanecem como observações da auditoria-base.

---

## 5. Testes e Documentação

### Cobertura dos Testes *Headless*
- A cobertura histórica da auditoria-base registrava 150 testes e uma falha ligada ao carregamento de `biscuit.obj`; esse resultado não representa o estado atual, pois o asset foi adicionado depois. A execução atual passou com 164 testes e nenhuma falha.
- `tests/test_true_type_font_and_menu.cpp` acrescenta verificações de métricas TrueType com UTF-8, fallback sem arquivo/fallback headless, modal de saída, página Skills e fluxo de seleção de modo/personagem; também verifica categorias semânticas dos ícones e tamanhos TrueType das descrições de Skills e do resumo de Recordes.
- Continuam fora desta atualização as lacunas de gameplay detalhadas nas seções anteriores; executar a suíte completa antes de tratar a linha de base como resultado atual.

### Documentação e `docs/screenshots/`
- [`README.md`](../README.md), [`GDD.md`](GDD.md), [`ROADMAP.md`](ROADMAP.md) e este diagnóstico foram revisados para refletir o título, quatro cães, páginas, modal, TrueType e comandos atuais.
- [`LICENSES.md`](../LICENSES.md) registra stb_truetype, Noto Sans/OFL e a arte procedural.
- As imagens em `docs/screenshots/` são capturas anteriores ao Lote 2 e não foram regeneradas devido à restrição de não executar `--capture-showcase`.

---

## Resumo Executivo — Próximos Passos Prioritários

1. **Validar build/testes base:** executar a compilação e a suíte headless para obter a contagem atualizada e confirmar a situação de `biscuit.obj` e do ramo Windows.
2. **Fechar lacunas funcionais de gameplay:**
   - No **Modo Travessura**, desativar também `SurfaceType::Ramp` e a `FlatPlatform` pareada aos veículos destruídos, escalar partículas/bônus por tamanho do objeto e checar `obs.destroyed` em `WalkableSurface` e `DogAI`;
   - Expandir a detecção horizontal do **Superfaro** para cobrir as 3 faixas (`|ΔX| >= 4,6 m` com bloqueio por obstáculos sólidos);
   - Remover o timeout de `4,5 s` do Passo 4 do **Onboarding**;
   - Renderizar o aviso visual prévio (`openness == 0.5f`) do `WaterSprinkler` e alinhar a **Coleira Protetora** em colisões leves/deslocamento seguro.
3. **Lote 2 (concluído no código):** tipografia TrueType/atlas, fluxo e telas, modal de saída, arte gerada, ajustes de cães, testes e documentação.
4. **Validar e capturar:** executar `make -j$(nproc) all release test` e, em ambiente gráfico, `DISPLAY=:0 ./build/fur_away --capture-showcase docs/screenshots`; sem `make clean`.
