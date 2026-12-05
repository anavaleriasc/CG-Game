# Roadmap de Desenvolvimento — Fur Away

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
| **Fase 3.2** | 06/12/2026 | Renomeação para **Fur Away**, eliminação de acoplamento de raça, **Poodle** padrão, catálogo extensível `DogCatalog`, fluxo de seleção e rebalanceamento do Modo Resgate | `fur_away.exe` / `fur_away_release.exe` / `fur_away_tests.exe`, fluxo `ModeSelect → DogSelect → Playing`, proxy provisório do Poodle, anti-ultrapassagem no Resgate e **`97/97`** testes *headless* (**Concluída**) |
| **Fase 4** | 07/12/2026 | Assets `.obj`/`.mtl` (consumidos via `DogCatalog`), texturas (`stb_image.h` + fallback), Frustum/Distance culling e polimento visual *cozy* | Todos os requisitos de CG demonstráveis nos dois modos + estética low-poly *cozy* finalizada *(Planejada)* |
| **Fase 5** | 08/12/2026 | QA final, balanceamento, build estático portátil e pacote de entrega UFPI | Executável autocontido `build/fur_away_release.exe`, testes 100% verdes e roteiro de apresentação *(Planejada)* |

---

## Resumo das Fases Concluídas (0 a 3.1)

- **Fase 0:** auditoria empírica do toolchain (`MinGW.org GCC 6.3.0-1` x86, C++14, OpenGL 1.1, GLU, FreeGLUT) e documentação inicial.
- **Fase 1:** `Makefile`, tipos matemáticos, game loop de passo fixo `1/60 s`, `World` com pool circular `10 × 18 m`, `Camera`, `Renderer` base e `13/13` testes *headless*.
- **Fase 2:** `Player` controlável (3 faixas, salto, agachamento com trava de teto, *fast-fall*), `CollisionSystem` AABB 3D + *swept AABB*, obstáculos (incluindo `NARROW_PASSAGE`), biscoitos, Modo Travessura, dificuldade progressiva, `HighScore` (`highscore.dat`) e `34/34` testes.
- **Fase 3 (Marco MVP):** `OwnerAI` autônoma (FSM 5 estados), classificação `Major`/`Minor` com vulnerabilidade `5,0 s`, fluxo `Menu → Playing → Paused → GameOver`, HUD completo, backup `backup_phase3_mvp/` e `73/73` testes.
- **Fase 3.1 (Expansão Multimodal):** **Modo Resgate** com Tutora controlável (`1,72 m` / `0,92 m`), `DogAI` autônoma (FSM 5 estados), `LaneNavigation` compartilhado, petiscos (`E`, `0..5`, `20 m`, `-35%` por `2 s`, cooldown `3 s`), captura manual (`F`) com `hasSolidObstacleBetween`, tela `Victory`, recordes independentes (`rescue_record.dat`), 3 câmeras (`C`), correção GCC 6.3.0 `-fno-ipa-cp` + `static` HUD, backup `backup_phase3_1/` e `89/89` testes.

---

## Fase 3.2 (06/12/2026): Renomeação (**Fur Away**) e Arquitetura de Seleção de Personagens (**Concluída**)

- **Identidade e binários:** substituição das referências ativas pelo título provisório **Fur Away** (janela, Menu, HUD, instruções, telas finais, testes e documentação) e novos executáveis `build/fur_away.exe`, `build/fur_away_release.exe` e `build/fur_away_tests.exe`, preservando `highscore.dat`, `rescue_record.dat` e os backups históricos (`backup_phase3_mvp/`, `backup_phase3_1/`).
- **Generalização estrutural:** eliminação do acoplamento à raça anterior na lógica (`CharacterType::Dog`, `makeDogProfile()`, `Renderer::drawDogProxy()`), preservando 100% dos atributos físicos (`0,65 m / 0,32 m`), colisões, `NARROW_PASSAGE` e comportamento das duas IAs.
- **Catálogo cosmético extensível (`src/core/DogCatalog.h/.cpp`):** `DogBreed`, `DogAppearance` (com metadados declarativos `modelPath`, `materialPath`, `modelScale`, `modelRotationDeg` sem dependências OpenGL) e `DogCatalog` registrando exclusivamente o **Poodle** como padrão inicial, pronto para novas raças sem alterar física nem IAs.
- **Fluxo de seleção e proxy provisório do Poodle:** `Menu principal → Jogar → Seleção do modo → Seleção do cachorro → Partida` (`MenuScreen::DogSelect`, `A`/`D` ou `←`/`→`, `Enter`, `ESC → ModeSelect`), vitrine 3D compartilhando `Renderer::drawDogProxy()` com volumes arredondados provisórios do Poodle nos dois modos.
- **Qualidade e verificação:** `97/97` testes *headless* aprovados (incluindo `7` novas suítes da Fase 3.2 e validação física anti-ultrapassagem/balanceamento tático do Modo Resgate), `0` warnings em debug/release/test e *smoke tests* FreeGLUT aprovados (`ExitCode=0`).

---

## Fase 4 (07/12/2026): Assets OBJ/MTL, Texturas, Visibilidade e Polimento *Cozy* *(Planejada)*

- **Texturas (`stb_image.h` + texturas procedurais):** integrar `stb_image.h` validado em C++14 (com licença registrada em `LICENSES.md`), mantendo texturas procedurais como fallback seguro (asfalto, calçada, grama, fachadas, telhados e detalhes dos personagens/obstáculos).
- **Modelos 3D (`.obj`/`.mtl`) integrados ao `DogCatalog`:** priorizar carregador OBJ das aulas ou `TinyObjLoader` compatível com C++14 via `AssetManager` (Display Lists / Vertex Arrays OpenGL 1.1), carregando `DogAppearance::modelPath`/`materialPath` e normalizando a escala/orientação sem alterar AABBs nem lógica de gameplay; preparar adição de eventuais raças extras apenas registrando entradas no catálogo.
- **Visibilidade e Polimento *Cozy*:** implementar Frustum/Distance Culling explícito em CPU (com contadores no painel `F3`), refinar materiais (`Ka`/`Kd`/`Ks`/`Ns`), iluminação *golden hour*, sombras de contato e animações nas malhas definitivas.

---

## Fase 5 (08/12/2026): QA Final, Balanceamento, Build Portável e Entrega UFPI *(Planejada)*

- **Balanceamento fino:** calibrar `GameConfig.h` via sessões reais de jogo nos dois modos.
- **QA e Verificação:** executar `mingw32-make test` (100% aprovado), validar redimensionamento, seleção de personagem, pausa, reinício, gravação/leitura dos dois recordes e captura em diferentes velocidades.
- **Build de entrega:** gerar `build/fur_away_release.exe` estático autocontido (`mingw32-make release`) e confirmar ausência de dependências externas via `objdump -p`.
- **Finalização:** revisar `README.md`, `LICENSES.md` e validar teclas de demonstração acadêmica (`F1`, `F2`, `F3`, `C`).
