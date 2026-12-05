# Fur Away

Jogo 3D acadêmico desenvolvido em **C++14 + OpenGL + GLU + FreeGLUT** como Trabalho Final da disciplina de **Computação Gráfica** da **Universidade Federal do Piauí (UFPI — 2026.2)**.

> **Título provisório:** **Fur Away** (renomeado na Fase 3.2).  
> **Status atual:** **Fase 3.2 (Renomeação e Arquitetura de Seleção de Personagens) concluída e verificada tecnicamente** (`all`, `release` estático autocontido com `-fno-ipa-cp`, **97/97** testes *headless* aprovados com zero warnings e *smoke tests* FreeGLUT validados com `ExitCode=0` em ambos os executáveis). Aguardando validação visual/jogável humana e autorização para iniciar a **Fase 4 (modelos `.obj`/`.mtl`, texturas via `stb_image.h` e polimento visual *cozy*)**.

---

## Modos de Jogo e Seleção de Cachorro

**Fur Away** oferece dois modos selecionáveis a partir do menu principal (**`Menu principal → Jogar → Seleção do modo → Seleção do cachorro → Partida`**), compartilhando o mesmo motor 3D, cenário procedural reciclável, catálogo extensível de cachorros (`DogCatalog`), sistema de colisões 3D e estética **low-poly, cartoon e cozy**:

- **Personagem padrão:** **Poodle** (representado por proxy geométrico provisório de volumes arredondados).
- **Seleção cosmética e extensível:** o catálogo `DogCatalog` (`DogBreed` + `DogAppearance`) separa metadados visuais/assets dos atributos físicos (`CharacterProfile`). Na Fase 3.2, apenas o **Poodle** está registrado e disponível; todas as raças futuras compartilharão integralmente os mesmos atributos físicos (`0,65 m` em pé / `0,32 m` agachado), colisões, passagens exclusivas e IAs.

### 1. Modo Fuga (`GameMode::Escape` — Protagonista: Cachorro selecionado)
- **Objetivo:** controlar o cachorro selecionado e fugir da tutora (`OwnerAI`, FSM autônoma de 5 estados: `CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`) pelo maior tempo possível, acumulando pontuação (`Pontuação = floor(distância) + 10 × biscoitos`) e superando o recorde salvo em `highscore.dat`.
- **Habilidades:** 3 faixas (`A`/`D` ou `←`/`→`), salto (`W`/`↑`/`Espaço`), agachamento (`S`/`↓`, altura `0,32 m` sob `OVERHEAD_DUCKABLE` de `0,46 m`), *fast-fall*, passagem livre por portões exclusivos (`NARROW_PASSAGE`, `0,82 m`) e **Modo Travessura** (`E` com `100%` de energia: `1,30×` velocidade por `4,0 s`, sem invulnerabilidade).
- **Derrota (`GameOver`):** colisão grave (`HIGH_BLOCKING`), 2ª colisão leve dentro da janela de vulnerabilidade de `5,0 s`, ou captura 3D pela tutora (`OwnerCapture`).

### 2. Modo Resgate (`GameMode::Rescue` — Protagonista: Tutora)
- **Objetivo:** controlar a tutora para perseguir o cachorro selecionado (controlado pela **`DogAI`** autônoma — FSM de 5 estados: `RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`), coletar e oferecer petiscos estrategicamente e efetuar a **captura manual (`F`)** no menor tempo possível (recorde independente em `rescue_record.dat`).
- **Física e geometria da tutora:** altura em pé `1,72 m` e deslizando `0,92 m` (passa sob barreiras suspensas adaptadas de `1,15 m`, mas **não** atravessa `NARROW_PASSAGE` de `0,82 m`, cuja colisão é grave mesmo deslizando).
- **Petiscos (`E`):** inventário de `0` a `5`, alcance de `20 m`, duração de atração `2,0 s` (`-35%` velocidade do cachorro, preservada durante desvios da `DogAI` e inibindo fintas laterais), cooldown de `4,0 s` e **sem consumo** quando fora de alcance.
- **Perseguição sem ultrapassagem:** a tutora nunca ultrapassa o cachorro (`chaseDistance >= 0,72 m`), encostando diretamente na janela de captura (`[0,72 m .. 1,55 m]`) sem teletransporte.
- **Vitória (`Victory`):** pressionar **`F`** quando `PRESSIONE F PARA CAPTURAR!` estiver ativo (alinhamento longitudinal, lateral, vertical e sem obstáculo sólido entre tutora e cachorro).
- **Derrota (`GameOver`):** colisão grave (`HIGH_BLOCKING` ou `NARROW_PASSAGE`), 2ª colisão leve na vulnerabilidade de `5,0 s`, ou fuga do cachorro além de `40 m` (`DogEscaped`).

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

## Ambiente Alvo e Comandos de Compilação (Validados na Fase 3.2)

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

# Compilar e executar os 97 testes automatizados headless (sem contexto OpenGL)
C:\MinGW\bin\mingw32-make.exe test
```

### Execução dos binários

```powershell
.\build\fur_away.exe
.\build\fur_away_release.exe
.\build\fur_away_tests.exe
```

### Renomeação manual opcional do diretório raiz

O `Makefile` e os caminhos internos utilizam exclusivamente caminhos relativos (`src/...`, `tests/...`, `assets/...`). Caso o diretório raiz do workspace ainda esteja nomeado `PawAndDisorder` no disco, ele pode ser renomeado manualmente para `FurAway` após fechar o IDE e encerrar qualquer processo em execução na pasta — sem necessidade de alterar o `Makefile` ou o código-fonte.

---

## Controles Disponíveis na Fase 3.2

### Menu Inicial (`Menu`: `Jogar` → Seleção de Modo → Seleção do Cachorro, `Instrucoes`, `Recordes`, `Sair`)
| Tecla | Ação |
| --- | --- |
| `W` / `S` ou `↑` / `↓` | Navegar no Menu principal e na seleção `Modo Fuga` / `Modo Resgate` |
| `A` / `D` ou `←` / `→` | Alternar cachorro na tela **Seleção do Cachorro** (`DogSelect`) |
| `Enter` / `Espaço` | Confirmar opção / avançar de `ModeSelect` para `DogSelect` / iniciar partida |
| `I` | Abrir / fechar instruções (a partir do Menu principal) |
| `ESC` / `M` | Voltar um nível (`DogSelect` → `ModeSelect` → `Main`) ou encerrar aplicação (na tela inicial) |

### Em Partida (`Playing`)
| Tecla | Modo Fuga (`Escape`) | Modo Resgate (`Rescue`) |
| --- | --- | --- |
| `A` / `←` | Faixa esquerda | Faixa esquerda |
| `D` / `→` | Faixa direita | Faixa direita |
| `W` / `↑` / `Espaço` | Saltar (sem salto duplo) | Saltar (sem salto duplo) |
| `S` / `↓` | Agachar (`0,32 m`) / *fast-fall* no ar | Deslizar (`0,92 m`) / *fast-fall* no ar |
| `E` | Ativar **Modo Travessura** (`100%` energia) | **Oferecer petisco** (alcance `<= 20 m`) |
| `F` | — | **Tentar capturar manualmente** o cachorro |
| `P` / `ESC` | Pausar partida | Pausar partida |
| `R` | Reiniciar modo atual (preserva raça escolhida) | Reiniciar modo atual (preserva raça escolhida) |

### Pausa (`Paused`), Derrota (`GameOver`) e Vitória (`Victory`)
| Tecla | Ação |
| --- | --- |
| `P` / `ESC` *(em Pausa)* | Retomar partida |
| `Enter` / `Espaço` / `R` *(em Game Over ou Vitória)* | Jogar novamente no mesmo modo (preserva raça escolhida) |
| `R` *(em Pausa)* | Reiniciar modo atual |
| `M` *(em Pausa, Game Over ou Vitória)* / `ESC` *(em Game Over ou Vitória)* | Voltar ao Menu inicial |

### Atalhos Técnicos Globais (qualquer estado)
| Tecla | Ação |
| --- | --- |
| `C` | Alternar câmera (`3a Pessoa` / `Lateral` / `Longe (Alta)`) |
| `F1` | Ativar / desativar iluminação (`GL_LIGHTING`) |
| `F2` | Alternar sombreamento (`GL_SMOOTH` / `GL_FLAT`) |
| `F3` | Painel técnico completo (modo, personagem, raça/asset selecionado, FSM da IA ativa, timers, captura) e AABBs 3D |

---

## Limitações Atuais (Fase 3.2)

- **Apenas Poodle disponível:** o catálogo `DogCatalog` está pronto para novas raças sem modificar IAs ou física, mas somente `DogBreed::Poodle` está registrado no jogo nesta etapa.
- **Geometria provisória:** personagens, obstáculos e cenário ainda utilizam proxies geométricos em OpenGL 1.1 (sem modelos `.obj`/`.mtl` nem texturas externas / `stb_image.h`, planejados exclusivamente para a Fase 4).
- **Persistência da seleção:** a escolha da raça permanece válida durante a sessão e reinícios, mas não é gravada em disco (os recordes continuam associados exclusivamente ao modo de jogo em `highscore.dat` e `rescue_record.dat`).
