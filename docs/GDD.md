# Game Design Document (GDD) — Pega Totó!

## 1. Visão Geral

- **Título oficial:** **Pega Totó!** (nome histórico do repositório e dos executáveis: Pega Toto)
- **Gênero:** Runner & Perseguição 3D Multimodal (*Cozy Arcade Chase*, inspirado em *Subway Surfers*)
- **Plataforma:** Windows (C++14 + OpenGL 1.1 + GLU + FreeGLUT)
- **Contexto:** Trabalho Final da disciplina de Computação Gráfica — UFPI (2026.2)
- **Prazo de entrega:** 08/12/2026
- **Estética:** Low-poly, cartoon e *cozy* (vizinhança residencial ensolarada em paleta pastel aconchegante)
- **Personagem inicial padrão:** **Poodle (Bela)**; também são selecionáveis Corgi (Pipoca), Husky (Thor) e Beagle (Mel)

### Premissa (High Concept)
Um cachorro travesso escapou de casa pela vizinhança! O jogador pode escolher entre **Bela**, **Pipoca**, **Thor** e **Mel** e viver a perseguição sob **duas perspectivas completas**:
1. **Modo Fuga (`Escape`):** controle o **cachorro selecionado** e fuja da tutora (`OwnerAI`) pelo maior tempo possível, coletando biscoitos e ativando o **Modo Travessura**.
2. **Modo Resgate (`Rescue`):** controle a **tutora**, desvie dos obstáculos da rua, colete e ofereça **petiscos** para atrair o cachorro selecionado (`DogAI`) e capture-o manualmente (`F`) no menor tempo possível antes que escape!

---

## 2. Fluxo de Menu e Seleção Cosmética de Cachorro (Fase 3.2)

**Fluxo canônico:** **`Menu principal → Jogar → Seleção do modo → Partida`**. A tela **Personagens** também pode ser aberta diretamente no menu; **Confirmar** guarda as escolhas e retorna à página inicial.

- **Seleção de Modo (`MenuScreen::ModeSelect`):** escolhe entre **Modo Fuga** e **Modo Resgate**; selecionar um cartão inicia a cutscene/partida sem exigir a página de personagens.
- **Seleção do Cachorro (`MenuScreen::DogSelect`):**
  - Exibe a vitrine 3D do cachorro e da tutora selecionados, nomes e descrições; a navegação não mostra índices nem rótulos internos de aparência.
  - No **Modo Fuga**, define o cachorro controlado pelo jogador.
  - No **Modo Resgate**, define o cachorro perseguido e controlado pela `DogAI` (a tutora permanece como personagem controlável).
  - **Quatro opções disponíveis:** Poodle, Corgi, Husky e Beagle; sem sistemas de moedas/desbloqueios.
  - **Seleção puramente cosmética:** todas as raças futuras preservam integralmente os mesmos atributos físicos (`CharacterProfile`), AABBs, colisões, `NARROW_PASSAGE`, `OVERHEAD_DUCKABLE`, IAs e recordes por modo.
  - **Persistência em sessão:** a escolha sobrevive a reinícios (`R` / Jogar Novamente) e pode ser alterada ao voltar ao Menu; não é gravada em disco nesta fase.

---

## 3. Modos de Jogo e Loops Principais

### 3.1. Modo Fuga (`GameMode::Escape`)
1. **Correr e sobreviver:** o cachorro corre automaticamente em `-Z` (`8,0 → 16,0 m/s` ao longo de `600 m`), somando pontos por distância e biscoitos (`Pontuação = floor(distância) + 10 × biscoitos`).
2. **Desviar com agilidade:** 3 faixas, salto, agachamento (`0,32 m` sob barreiras de `0,46 m`) e aproveitamento de portões exclusivos (`NARROW_PASSAGE`, `0,82 m`).
3. **Modo Travessura (`E`):** 10 biscoitos enchem a barra (`100%`), ativando `1,30×` velocidade por `4,0 s` (sem invulnerabilidade).
4. **Derrota (`GameOver`):** colisão grave (`HIGH_BLOCKING`), 2ª colisão leve na janela de vulnerabilidade (`5,0 s`) ou captura pela `OwnerAI` (`OwnerCapture`). Recorde de maior pontuação salvo em `highscore.dat` (associado ao modo, não à raça).

### 3.2. Modo Resgate (`GameMode::Rescue`)
1. **Perseguir o cachorro:** a tutora (`1,72 m` em pé / `0,92 m` deslizando) começa `16,0 m` atrás da `DogAI` (`8,40 m/s` vs `8,25 m/s`, escalando progressivamente até `14,40 m/s` vs `13,95 m/s`), mantendo sempre `chaseDistance >= 0,72 m` (a tutora nunca ultrapassa o cachorro).
2. **Estratégia com petiscos (`E`):** petiscos táticos no cenário (`1`–`2` por segmento) são armazenados no inventário (`0 → 5`, coletáveis mesmo cheio contabilizando no total). Pressionar `E` com o cachorro a `<= 20 m` consome `1` petisco, aciona cooldown de `4,0 s` e faz a `DogAI` entrar em `ATTRACTED` (`-35%` velocidade por `2,0 s`, preservada mesmo quando desvia de obstáculos e interrompendo fintas laterais). Fora de alcance (`> 20 m`), o petisco **não** é consumido e o HUD informa o jogador.
3. **Captura manual (`F`) e Vitória (`Victory`):** ao alinhar-se na mesma faixa (`|dx| <= 0,78 m`), com o cachorro logo à frente (`dz ∈ [0,0, +1,55] m`), compatível verticalmente (`|dy| <= 0,95 m`) e sem obstáculo sólido no caminho, o HUD exibe **`PRESSIONE F PARA CAPTURAR!`**. Pressionar `F` aciona `DogState::Caught` e a tela de vitória **`CACHORRO RESGATADO!`**, registrando o menor tempo de captura em `rescue_record.dat` (associado ao modo, não à raça).
4. **Derrota (`GameOver`):** colisão grave (`HIGH_BLOCKING` ou `NARROW_PASSAGE`), 2ª colisão leve na vulnerabilidade (`5,0 s`), ou fuga do cachorro além de `40 m` (`DogEscaped`). Derrotas nunca atualizam o melhor tempo.

---

## 4. Controles Implementados (Fase 3.4)

| Contexto | Ação | Teclas principais | Alternativas |
| --- | --- | --- | --- |
| **Menu (`Main` / `ModeSelect`)** | Navegar entre opções | `W` / `S` ou `Mouse` *(hover / roda)* | `↑` / `↓` |
| **Menu (`DogSelect`)** | Alternar cachorro no catálogo | `A` / `D` ou clique em `<` / `>` | `←` / `→` / roda do mouse |
| **Menu** | Confirmar / avançar para próxima tela / iniciar partida | `Enter` ou `Clique Esquerdo` | `Espaço` |
| **Menu** | Voltar ao menu anterior; em `Main`, abrir confirmação de saída | `Esc` ou botão `< Voltar` | `M` / `Clique Direito` *(subtelas)* |
| **Confirmação de saída** | Confirmar / cancelar encerramento | `Enter` / clique em **Confirmar**; `Esc` / clique em **Cancelar** | — |
| **Menu (`Main` / `Instructions`)** | Abrir / fechar instruções | `I` ou clique em `Instrucoes` | — |
| **Menu (`Main`)** | Abrir habilidades e poderes | Clique em `Habilidades` | — |
| **Partida** | Mover para faixa esquerda / direita | `A` / `D` | `←` / `→` |
| **Partida** | Saltar (sem salto duplo) | `W` ou `Espaço` | `↑` |
| **Partida** | Agachar (Fuga) / Deslizar (Resgate) / *fast-fall* no ar | `S` | `↓` |
| **Partida** | Ativar **Modo Travessura** (Fuga) / **Oferecer petisco** (Resgate) | `E` | `Clique Esquerdo` |
| **Partida (Resgate)** | **Tentar capturar manualmente** o cachorro (sem auto-repeat) | `F` | `Clique Direito` |
| **Partida / Pausa** | Pausar / Retomar | `P` ou clique em `Retomar` | `Esc` |
| **Partida / Pausa** | Reiniciar modo atual (mantendo raça selecionada) | `R` ou clique em `Reiniciar` | — |
| **Pausa / Fim / Vitória** | Voltar ao Menu | `M` ou clique em `Voltar ao Menu` | `Esc` *(em Fim/Vitória)* |
| **Fim / Vitória** | Jogar novamente no mesmo modo (mantendo raça selecionada) | `Enter` ou clique em `Jogar Novamente` | `R` / `Espaço` |
| **Global** | Alternar câmera (`3a Pessoa` / `Lateral` / `Longe (Alta)`) | `C` | — |
| **Global** | Iluminação (`F1`), Sombreamento (`F2`), Painel Técnico/Overlay 3D (`F3`), Percurso Vertical Debug (`F4`), Pista Trampolim/Muro Debug (`F5`) | `F1` / `F2` / `F3` / `F4` / `F5` | — |

---

## 4.1. Gameplay Vertical: Rampas, Veículos e Plataformas Elevadas (Fase 3.3)

Para entregar a verticalidade inspirada em *Subway Surfers* mantendo a identidade de vizinhança *cozy* de **Pega Totó!**, a pista conta com estruturas transitáveis em múltiplos níveis (acessíveis nos dois modos de jogo):

| Estrutura | Altura (`Y`) | Largura × Compr. | Acesso | Papel no Gameplay |
| --- | --- | --- | --- | --- |
| **`ACCESS_RAMP`** | `0 → 0,78–2,25 m` | `1,90 m × 4,5–6,0 m` | Entrada frontal automática (sem saltar; inclinação `9,8°–20,6°`) | Subida contínua até tetos de caminhões, vans, reboques e plataformas; bater na cunha lateral sólida é colisão grave |
| **`PARKED_TRUCK`** | `2,25 m` | `1,92 m × 8,20 m` | Rampa dedicada ou escalada via plataforma intermediária (salto direto do chão `~1,77 m` não alcança) | Corredor elevado principal com biscoitos/petiscos no teto e saltos entre caminhões consecutivos |
| **`PARKED_VAN`** | `1,52 m` | `1,86 m × 5,50 m` | Salto direto do chão (`1,52 < 1,77 m`) ou rampa | Plataforma intermediária e degrau para escalar até caminhões (`Δh = +0,73 m`) |
| **`LOADING_TRAILER`** | `0,78 m` | `1,84 m × 5,00 m` | Salto direto do chão ou rampa suave | Plataforma baixa acessível, usada em progressões multi-altura e aterrissagens de descida |
| **`CONSTRUCTION_PLATFORM`** | `1,35 m` | `1,84 m × 5,40 m` | Salto direto do chão ou rampa | Deck elevado de obra residencial em composições mistas |

- **Regras de verticalidade:** correr sobre tetos (`Support`) e aterrissar de cima (`Landing`, inclusive com *fast-fall*) são totalmente seguros; sair pela borda de uma plataforma inicia queda natural sob gravidade sem teletransporte; colidir **de frente** em obstáculos altos ou veículos causa **colisão grave (`GameOver` imediato)**, enquanto **bater lateralmente** contra um obstáculo alto, veículo ou lateral de rampa **não é Game Over imediato** (empurra o personagem de volta para a faixa de origem e aplica tropeço leve `-40%` / janela de vulnerabilidade de `5,0 s`, estilo *Subway Surfers*); capturas nos dois modos exigem alinhamento vertical (`|ΔY| <= 0,95 m`) e linha livre de obstáculos/veículos sólidos.
- **Padrões procedurais (A–F):** `IsolatedTruck`, `TruckWithRamp`, `ConsecutiveVehicles`, `AdjacentPlatforms`, `MultiHeightProgression` e `MixedVertical`, sempre garantindo rota terrestre viável (`|Δlane| <= 1`) e distâncias de salto validadas pela física real.
- **Percurso vertical de depuração (`F4`):** ativa uma sequência determinística dos 9 cenários verticais (rampa isolada, caminhão com rampa, caminhões consecutivos, vans adjacentes, escada reboque→van→caminhão, itens elevados, rota terrestre livre na faixa `-1` e obstáculos convencionais).
- **Escopo opcional:** veículos móveis (Etapa 3.3.4) foram adiados de forma explícita para manter estabilidade e foco no prazo; todas as estruturas das Fases 3.3 e 3.4 são estáticas.

---

## 4.2. Trampolins, Muros Altos e Saltos Impulsionados (Fase 3.4)

Para expandir a dimensão vertical além de rampas e plataformas, a Fase 3.4 introduz a sequência interativa **`TRAMPOLIM → SALTO IMPULSIONADO → MURO ALTO → ATERRISSAGEM`** em ambos os modos de jogo:

| Elemento | Dimensões (`L × A × C`) | Função no Gameplay | Regra Física / Colisão |
| --- | --- | --- | --- |
| **`TRAMPOLINE`** | `1,90 m × 0,24 m × 1,80 m` (base estrutural `0,12 m`) | Cama elástica residencial instalável no solo ou sobre plataformas (`PARKED_VAN` / `CONSTRUCTION_PLATFORM`) | Ativação automática ao correr ou aterrissar sobre a lona (sem pressionar `Espaço`); aplica impulso real `v0 = 15,80 m/s` (`~1,55×` o salto normal `10,2 m/s`, pico discreto `~4,57 m` a 60 Hz, voo `~1,12 s`); trava independente por entidade sem rebote duplo no mesmo passe |
| **`HIGH_WALL`** | `1,92 m × 2,60 m × 0,52 m` | Muro alto residencial (`BrickWall`, `HighWoodFence`, `ConstructionHoarding`) acima do salto normal (`~1,77 m`) | Volume sólido **não transitável** (exige salto impulsionado ou desvio de faixa): impacto frontal ou sobre o topo resulta em `MajorCollision` (`GameOver`, sem invulnerabilidade em voo); raspão lateral gera rebote leve (`Minor`) |

- **Controle no ar e ausência de invulnerabilidade:** durante o salto impulsionado o jogador mantém controle de troca de faixas e *fast-fall* (`S`/`↓`), podendo pousar no solo ou em superfícies elevadas (`PARKED_TRUCK`, `PARKED_VAN`, etc.), mas continua sujeito a colisões reais caso o salto não tenha altura suficiente.
- **Arcos elevados de itens:** biscoitos (Fuga) e petiscos (Resgate) acompanham o arco parabólico sobre os muros em `Y ≈ 3,1–4,5 m`, coletáveis apenas em voo e bloqueados contra coleta através de muro sólido.
- **Padrões procedurais (3.4 A–F) + Pista de Validação (`F5`):** `TrampolineIntro`, `TrampolineRewardArc`, `TrampolineToTruck`, `TrampolineWallToPlatform`, `TrampolineRouteChoice` e `TrampolineElevated` posicionam trampolim e muro via janela balística discreta (`computeBoostedWallClearance`) para velocidades penalizada, normal e Modo Travessura, preservando sempre rota segura no solo (`|Δlane| <= 1`). A tecla **`F5`** ativa um percurso determinístico de 4 estágios (mutuamente exclusivo com `F4`) para validação direta de todos os cenários da Fase 3.4.

---

## 5. Personagens e Abstrações Físicas (Independentes de Raça)

Os parâmetros físicos abaixo pertencem ao perfil de gameplay (`CharacterProfile`) e **não variam por raça**. Futuras malhas `.obj` serão normalizadas via escala/orientação (`DogAppearance`) para manter coerência com o volume de colisão.

| Propriedade | Cachorro (`Player` em Fuga / `DogAI` em Resgate; padrão: Poodle) | Tutora (`OwnerAI` em Fuga / `Player` em Resgate) |
| --- | --- | --- |
| **Altura em pé** | `0,65 m` | `1,72 m` |
| **Altura abaixado / deslizando** | `0,32 m` | `0,92 m` |
| **Meia-largura / Meia-profundidade** | `0,30 m` / `0,58 m` | `0,35 m` / `0,34 m` |
| **Troca de faixa** | `0,22 s` (Player) / `0,20 s` (`DogAI`) | `0,25 s` (Player) / `0,28 s` (`OwnerAI`) |
| **Passagem `NARROW_PASSAGE` (`0,82 m`)** | Passa livremente (`0,65 m < 0,82 m`) | **Bloqueada sempre** (`0,92 m > 0,82 m` e `1,72 m > 0,82 m` → colisão grave) |
| **Barreira `OVERHEAD_DUCKABLE`** | Modo Fuga: `0,46 m` (`0,32 < 0,46 < 0,65`) | Modo Resgate: `1,15 m` (`0,92 < 1,15 < 1,72`; cachorro também passa) |

---

## 6. Inteligências Artificiais Autônomas (com Navegação Vertical e Trampolins — Fases 3.3 e 3.4)

- **`OwnerAI` (Modo Fuga):** FSM de 5 estados (`CHASE`, `AVOID`, `APPROACH`, `RECOVER`, `CAPTURE`), horizonte `7,5–14,0 m`, física vertical contínua (rampas, plataformas, trampolins e queda natural), reconhecimento geométrico de `NARROW_PASSAGE` e `HIGH_WALL`, decisão de subir rampas quando o cachorro está elevado ou usar rota terrestre segura, ativação física independente ao pisar em trampolins e captura 3D coerente (`|ΔY| <= 0,95 m` e linha livre de muros/veículos/obstáculos).
- **`DogAI` (Modo Resgate):** FSM de 5 estados (`RUNNING`, `AVOIDING`, `ESCAPING`, `ATTRACTED`, `CAUGHT`), horizonte `7,5–13,5 m`, física vertical contínua (subida de rampas, corrida em tetos, trampolins e descida natural), desvio de `HIGH_WALL`, uso oportunista de `NARROW_PASSAGE`, fintas laterais quando a tutora alinha na mesma faixa (`<= 8,0 m`) sem atração ativa, surto de fuga limitado (`+1,45 m/s` por `1,9 s` com cooldown obrigatório de `7,0 s` ao se aproximar `<= 7,2 m`), restrição física anti-ultrapassagem (`chaseDistance >= 0,72 m`), preservação da redução de `35%` em `ATTRACTED` inclusive sobre plataformas elevadas e penalidade independente de colisão própria.

---

## 7. Interface (HUD), Telas e Tipografia

1. **Menu Principal (`PEGA TOTÓ!`):** cena 3D panorâmica animada com arte de fundo gerada localmente, botões com estados hover/clique e modal de confirmação para **Sair**. Inclui `Jogar`, `Personagens`, `Instruções`, `Habilidades`, `Recordes` e `Conquistas`.
2. **Tipografia:** Noto Sans TrueType é rasterizada em atlas de textura por `stb_truetype` e renderizada com OpenGL 1.1; métricas CPU e fallback não dependem de contexto GL, com fallbacks de fonte para Linux e Windows.
3. **HUD Modo Fuga:** pontuação, recorde, distância, biscoitos, barra do Modo Travessura, 2 patas + barra de vulnerabilidade (`5 s`), proximidade/alerta da tutora e badge discreto quando `[F4]` ou `[F5]` está ativo.
4. **HUD Modo Resgate:** tempo, melhor tempo, distância, petiscos coletados/usados, 5 slots de inventário + cooldown + alcance (`<= 20 m`) + status `ATRAIDO`, destaque verde **`PRESSIONE F PARA CAPTURAR!`**, 2 patas + barra de vulnerabilidade (`5 s`), barra de distância/alerta de fuga iminente (`>= 30 m` / máx. `40 m`) e badge `[F4]`/`[F5]`.
5. **Páginas dedicadas:** instruções em três abas, habilidades dos dois modos, recordes centralizados e conquistas com emblemas próprios; todas as subtelas oferecem retorno por botão, `ESC` e clique direito.
6. **Telas Finais:** `PAUSADO`, `FIM DE JOGO` (exibindo **Pega Totó!**, modo, personagem selecionado e causa exata, acompanhada de animações 3D completas de captura/queda/fuga) e **`CACHORRO RESGATADO!`** (`Victory`, distinta de `GameOver`, com estatísticas completas e destaque `NOVO RECORDE!`).
7. **Painel Técnico (`F3`) e Overlay 3D:** exibe modo, raça/asset, estado da IA, altura `Y`, `Vy`, `GROUNDED`/`AIRBORNE`, origem do salto (`NORMAL`/`TRAMPOLINE`), altura de lançamento, impulso aplicado, ápice previsto, tempo desde o lançamento, ID do último trampolim, distância até o muro alto mais próximo, ID/tipo de superfície, inclinação da rampa, último `ContactType`, altura/separação vertical `|ΔY|` da IA, plataformas/rampas/trampolins/muros ativos, padrão procedural e status de `[F4]`/`[F5]`, além de desenhar no mundo 3D AABBs, superfícies transitáveis, normais de rampas, área ativa dos trampolins, trajetória balística prevista e zona de aterrissagem.
8. **Limitações atuais:** veículos móveis (Etapa 3.3.4 opcional) seguem adiados; o Lote 2 não inclui novos modelos externos nem texturas externas.
