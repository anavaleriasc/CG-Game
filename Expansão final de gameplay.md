# Expansão final de gameplay — Experiência do jogador, interface, power-ups, combos e progressão

## 1. Contexto e foco no jogador

O jogo é um endless runner 3D desenvolvido em C++14, OpenGL, FreeGLUT e GLU, inspirado em Subway Surfers e ambientado em um bairro residencial.

O projeto possui dois modos:

* **Modo Fuga:** jogador controla o cachorro e deve escapar da tutora, controlada por inteligência artificial.
* **Modo Resgate:** jogador controla a tutora e deve capturar o cachorro, controlado por inteligência artificial.

O projeto passou por etapas de implementação de:

* Movimentação em três faixas, corrida automática, salto e agachamento/deslizamento.
* Colisões tridimensionais e geração procedural.
* Biscoitos colecionáveis, petiscos e Modo Travessura.
* Rampas, caminhões/plataformas elevadas, trampolins e muros.
* OwnerAI, DogAI, seleção de personagens, modelos 3D, animações, iluminação, texturização e polimento ambiental.

Verifique quais funcionalidades estão efetivamente implementadas na versão atual.

### Prioridade central desta etapa

O foco absoluto desta etapa é **a experiência e a jogabilidade do usuário**, evitando excesso de mecânicas simultâneas ou sobrecarga cognitiva (*overwhelming*). Clareza de controle, legibilidade visual, ritmo progressivo e sensação de resposta têm prioridade sobre adicionar grande quantidade de sistemas paralelos.

**Não implemente skate, hoverboard ou qualquer mecânica equivalente de prancha.**

Preserve o nome atual do jogo definido nos arquivos ativos.

## 2. Auditoria e preservação

Antes de modificar o projeto:

* Leia AGENTS.md, README.md e a documentação técnica.
* Inspecione a arquitetura atual.
* Execute todos os testes existentes.
* Registre a baseline real.
* Preserve um backup recuperável.
* Identifique os sistemas de gameplay existentes (partículas, animações, renderização, assets, persistência e registro de eventos).
* Verifique quais funcionalidades propostas já existem e preserve as alterações recentes do usuário.
* Verifique compatibilidade de headers e caminhos para Linux (Ubuntu):
  * Cheque includes e caminhos de assets quanto à diferenciação de maiúsculas e minúsculas (*case-sensitive*, ex.: `#include <GL/freeglut.h>` e nomes reais de arquivos no disco).
  * Identifique eventuais `#ifdef _WIN32` ou chamadas exclusivas da API do Windows (como `<windows.h>` ou `PlaySound` da `winmm`) que precisem de isolamento ou equivalente POSIX/Linux.

Não reimplemente sistemas funcionais desnecessariamente.

**Não altere os modelos, proporções ou aparência visual do cachorro, da tutora ou do cenário 3D já estabelecidos.**

Não execute operações destrutivas, commits ou pushes sem autorização.

## 3. Restrições técnicas

Preserve:

* C++14, adaptando o build para Linux (Ubuntu) com `g++` nativo.
* OpenGL com pipeline fixo.
* FreeGLUT e GLU.
* Game loop existente e separação entre lógica e renderização.
* Testes headless, pool de segmentos, cache de modelos/texturas e arquitetura multimodal.
* Correções anteriores da compilação release.

### Adaptação obrigatória do `Makefile` para Linux (Ubuntu)

Como o `Makefile` atual foi configurado originalmente para Windows/MinGW, adapte-o explicitamente para o ambiente Linux:

* Substitua o shell e o compilador (`SHELL := cmd.exe` e `CXX := C:\MinGW\bin\g++.exe`) por `/bin/sh` (ou padrão POSIX) e `g++`.
* Troque as bibliotecas e flags exclusivas do Windows (`-lfreeglut -lglu32 -lopengl32 -lwinmm -lgdi32`, `-DFREEGLUT_STATIC`) pelas bibliotecas equivalentes do Linux: `-lglut -lGLU -lGL`.
* Substitua comandos de sistema de arquivos do Windows (`if not exist ... mkdir`, `rmdir /s /q` e barras invertidas `\`) por comandos POSIX (`mkdir -p`, `rm -rf` e barras `/`).
* Gere binários nativos do Linux sem a extensão `.exe` (ou estruture alvos multiplataforma que funcionem nativamente no Ubuntu sem quebrar o build).

Não introduza engines externas.

Não implemente sistemas arquiteturais excessivamente complexos.

Centralize os parâmetros de balanceamento.

Todas as funcionalidades deverão respeitar pausa, reinício, troca de modo, vitória e derrota.

## 4. Melhoria gráfica das interfaces, cutscene inicial e onboarding

Sem alterar os modelos do cachorro, da tutora ou o cenário 3D, eleve a qualidade visual, a organização e a intuitividade de toda a interface e do fluxo inicial do jogador:

### 4.1. Cutscene inicial (desprendimento pela borboleta)

* **Ritmo e duração:** Reduza a velocidade da cutscene atual e divida em etapas legíveis (ex.: ~4 a 6 segundos no total, sem cortes bruscos), para que o jogador compreenda claramente a motivação da perseguição.
* **Sequência visual:**
  1. Mostrar o cachorro perto da tutora no início.
  2. Introduzir uma borboleta visível próxima ao cachorro, chamando a atenção dele.
  3. Mostrar claramente o cachorro se soltando/desprendendo da tutora para perseguir a borboleta, com reação de surpresa/chamado da tutora.
* **Adaptação aos modos:** Manter a mesma motivação narrativa para ambos os modos (*Fuga* e *Resgate*), fazendo a transição suave para o início da corrida sem quebrar a continuidade da posição e da câmera.
* **Controle e usabilidade:** Permitir pular a cutscene (por tecla ou clique/toque) e respeitar pausa/reinício sem travar o estado do jogo.

### 4.2. Melhoria visual das telas (sem alterar personagens ou cenário)

Reformule o acabamento gráfico (layout, hierarquia visual, contraste, molduras, ícones e legibilidade) das seguintes telas:

* **Tela de início:** apresentação limpa, escolha clara entre *Modo Fuga* e *Modo Resgate*, acesso rápido a *Instruções*, *Recordes* e *Conquistas*.
* **Tela de instruções (destaque principal):** visual didático e ilustrado, mostrando claramente os controles, objetivos de cada modo e o papel de cada item/habilidade sem blocos longos de texto corrido.
* **Tela de jogar de novo (fim de partida):** resumo claro do desempenho (distância, biscoitos/tempo, recorde, missões concluídas) e botões/atalhos bem evidentes para reiniciar imediatamente ou voltar ao menu.
* **Tela de recordes pessoais:** apresentação organizada e legível dos melhores resultados por modo, preservando compatibilidade com os dados salvos existentes.

### 4.3. Primeira explicação com ritmo mais lento (Onboarding)

* Na primeira vez que o jogador entra em um modo (ou quando aciona a explicação inicial), reduza temporariamente a velocidade base do jogo e a pressão de perseguição/obstáculos para um **ritmo mais lento e guiado**.
* Apresente uma dica curta por vez conforme a primeira situação aparece (desviar, saltar, deslizar, usar habilidade), retornando gradualmente à velocidade normal após o jogador concluir os primeiros comandos básicos.
* Permita que o jogador desative ou pule a explicação caso já conheça os controles.

### 4.4. Destaque visual das áreas/locais interativos na tela

* Destaque visualmente (com realce sutil, bordas luminosas, ícones de ação ou indicadores direcionais discretos que não poluam a pista) **os locais e zonas onde o jogador pode tocar/clicar ou acionar ações na tela**.
* Reduza qualquer dúvida sobre "onde tocar ou o que apertar", mantendo botões de HUD e zonas interativas claramente identificáveis e responsivas ao toque/clique e ao teclado.

### 4.5. HUD mais intuitivo e focado no essencial

* Simplifique o HUD durante a partida para que a leitura da pista venha sempre em primeiro lugar.
* Exiba apenas o essencial de forma limpa e agrupada, evitando excesso de contadores, textos longos ou múltiplas notificações competindo simultaneamente pela atenção do jogador.
* Mantenha o painel técnico F3 separado.

## 5. Infraestrutura de eventos de gameplay

Introduza, caso ainda não exista, uma representação leve de eventos de gameplay (fila simples ou callbacks locais, sem event bus complexo):

* `CookieCollected`, `ObstacleCleared`, `ObstacleCollision`.
* `RampEntered`, `PlatformEntered`, `PlatformJumpCompleted`, `TrampolineActivated`, `WallCleared`, `NarrowPassageCleared`.
* `PowerUpCollected`, `PowerUpActivated`, `PowerUpExpired`.
* `MischiefActivated`, `ObjectDestroyed`.
* `TreatUsed`, `FavoriteToyUsed`, `DogCalled`, `DogDistracted`, `DogCaptured`.
* `DistanceMilestone`, `RunFinished`.

Utilize os eventos para alimentar combos, missões, conquistas, feedback visual e estatísticas da partida. Cada ação real da simulação deve produzir seu evento apenas uma vez.

## 6. Escopo enxuto de power-ups e habilidades (obrigatórios vs. removidos)

Para manter o jogo intuitivo e evitar sobrecarga de opções, **limite os power-ups e habilidades exclusivamente ao conjunto definido abaixo**:

### 6.1. Itens e mecânicas obrigatórias por modo

* **Modo Fuga (obrigatórios):**
  1. **Coleira Protetora** (proteção contra 1 colisão).
  2. **Superpulo — Botinhas de Cachorro** (impulso vertical aumentado, representado visualmente como botinhas de cachorro).
  3. **Superfaro** (atrai biscoitos próximos).
  4. **Modo Travessura** (mecânica existente mantida e expandida).
  5. **Sistema de combos** (multiplicador por sequência de ações válidas).
* **Modo Resgate (obrigatórios):**
  1. **Petisco convencional** (mecânica existente de atração).
  2. **Brinquedo favorito** (item especial coletável de atração mais forte).
  3. **Chamado pelo nome** (habilidade manual direta da tutora).

### 6.2. Itens e habilidades removidos (não implementar)

* **Brinquedo Sonoro no Modo Fuga:** **obrigatoriamente removido** (não implementar).
* **Habilidades redundantes do Modo Resgate:** não implementar *Apito canino*, *Saco de petiscos*, *Impulso de corrida* nem *Pegadas do cachorro*, evitando sobreposição de efeitos e excesso de teclas/cooldowns.
* **Biscoito Dourado:** removido como power-up separado para não competir com o multiplicador do **Sistema de combos**.

### 6.3. Regras gerais dos power-ups

* Cada power-up possui identificador, tipo, nome, representação visual distinta dos biscoitos, duração, tempo restante e estado ativo.
* Ativação automática mediante contato tridimensional válido (salvo ações manuais explícitas do Modo Resgate).
* Temporizadores dependentes do tempo de simulação, congelados na pausa e limpos no reinício.
* Coleta repetida do mesmo power-up renova sua duração sem acumular cargas infinitas.
* Distribuição procedural equilibrada: intervalo mínimo configurável entre spawns, nunca dentro de obstáculos ou em trajetórias inacessíveis, e nunca obrigatório para sobreviver.

## 7. Detalhamento dos power-ups do Modo Fuga

### 7.1. Coleira Protetora

* **Parâmetros iniciais:** duração máxima de 15 segundos; absorve 1 colisão prejudicial (leve ou grave) e é consumida.
* **Resolução física segura:** ao absorver uma colisão, não permita que o cachorro atravesse volumes sólidos (caminhões, muros). Desloque-o suavemente para uma posição alcançável em faixa adjacente livre ou aplique recuo seguro compatível com a física. Se não houver espaço válido, preserve a coerência da colisão.
* **Limites:** não impede captura pela tutora nem acumula múltiplas cargas.
* **Visual:** aura discreta, brilho na coleira, efeito de estilhaço/brilho ao consumir e indicador compacto no HUD.

### 7.2. Superpulo (Botinhas de Cachorro)

* **Representação visual:** representado no cenário e no cachorro como **botinhas de cachorro** estilizadas, com pequeno rastro/brilho ao saltar.
* **Parâmetros iniciais:** duração de 8 segundos; multiplicador do impulso vertical convencional de aproximadamente 1,25×.
* **Física:** preserva gravidade, controle lateral, colisões swept AABB, aterrissagem e fast-fall. Não permite salto duplo e não altera automaticamente o impulso de trampolins. O fim do efeito no meio de um salto não corta bruscamente a velocidade vertical. Revise a câmera para acomodar a altura extra.

### 7.3. Superfaro

* **Parâmetros iniciais:** duração de 10 segundos; raio de atração de 4 metros; velocidade de atração configurável.
* **Comportamento:** atrai gradualmente biscoitos próximos com trajetória livre em direção ao cachorro, preservando animações e contabilizando coleta normal ao alcançar o personagem.
* **Restrições:** não puxa biscoitos através de muros sólidos ou caminhões e não causa coleta duplicada.
* **Visual:** ondas de cheiro/brilho suave no focinho e trilhas leves nos biscoitos atraídos.

## 8. Sistema de combos (Modo Fuga)

Introduza combos baseados em ações efetivamente concluídas:

* **Ações elegíveis:** saltar sobre obstáculo, passar sob barreira, desviar de obstáculo na trajetória, atravessar passagem exclusiva, usar trampolim, ultrapassar muro com Superpulo, saltar entre plataformas e destruir objeto durante o Modo Travessura.
* **Não contabilizar:** saltos vazios, trocas de faixa sem obstáculo, teclas repetidas ou ações incompletas.
* **Multiplicadores:** 0–4 ações (`1×`), 5–9 (`2×`), 10–19 (`3×`), 20+ (`4×`).
* **Encerramento:** colisão prejudicial, janela de inatividade (~8 segundos sem ação válida) ou fim da partida.
* **HUD:** contador compacto, multiplicador atual, barra/indicador de tempo restante e feedback breve ao subir de nível (ex.: *BOM GAROTO!*, *INCRÍVEL!*, *TRAVESSURA PERFEITA!*). Preserve compatibilidade com recordes existentes.

## 9. Habilidades do Modo Resgate

Mantenha o conjunto enxuto e bem diferenciado para a tutora:

### 9.1. Petisco convencional (existente)

* Preservar funcionamento atual de consumo de inventário e atração moderada do cachorro.

### 9.2. Brinquedo favorito

* Item especial coletável no cenário (armazenável em slot dedicado, limite de 1 ou 2 unidades).
* Ao usar: atrai e desacelera o cachorro por mais tempo que o petisco comum (alcance: ~20 m, duração: 3 s, redução de velocidade: ~35%). Não acumula multiplicativamente com o petisco comum.

### 9.3. Chamado pelo nome

* Habilidade manual da tutora (sem consumir item), disponível quando o cachorro está dentro do alcance (~12 m) e fora de cooldown (~12 s).
* Ao usar: o cachorro olha/hesita brevemente (~1,0 s) e reduz momentaneamente o ritmo, mantendo a capacidade de desviar de obstáculos.

### 9.4. Controles claros e destacados no Modo Resgate

* Preserve os controles existentes e evite proliferar teclas:
  * `E`: usar petisco convencional.
  * `T` (ou tecla/botão destacado na tela): usar brinquedo favorito.
  * `Q` (ou tecla/botão destacado na tela): chamar o cachorro pelo nome.
  * `F`: tentar capturar o cachorro quando próximo.
* Cada habilidade ativa deve aparecer como um **ícone grande, legível e clicável/tocável** na área interativa destacada do HUD, mostrando tecla, disponibilidade e cooldown de forma intuitiva.

## 10. Correção da movimentação natural da DogAI (Modo Resgate)

Atualmente, no Modo Resgate, o cachorro se movimenta de forma rígida e excessivamente retilínea entre as faixas. Corrija o comportamento da `DogAI` para tornar sua corrida orgânica e natural:

* **Transição suave entre faixas (curvas em S / interpolação amortecida):** substitua deslocamentos laterais lineares/secos por interpolação suave com aceleração e desaceleração lateral (*ease-in-out* / *spring-damping*), fazendo o cachorro descrever arcos naturais ao trocar de faixa.
* **Orientação e inclinação corporal (*yaw* e *roll*):** durante mudanças de faixa, incline levemente o corpo do cachorro na direção da curva e gire o eixo frontal (*yaw*) proporcionalmente à velocidade lateral, retornando suavemente ao alinhamento da pista ao estabilizar.
* **Antecipação e micro-variações naturais:** faça a `DogAI` iniciar desvios de obstáculos com antecedência visual realista (em vez de viradas bruscas em cima do obstáculo) e adicione pequenas variações orgânicas de ritmo/trajetória quando estiver em trecho livre e distante da tutora, sem prejudicar a viabilidade física ou atravessar obstáculos.
* **Reação natural às habilidades:** ao ser atraído por petisco, brinquedo favorito ou chamado pelo nome, aplique desaceleração progressiva e animação/orientação de atenção antes de retomar a fuga.

## 11. Interatividade ambiental e obstáculos (enxutos e legíveis)

Para não poluir a pista nem sobrecarregar o jogador com excesso de regras simultâneas, introduza interatividade de forma controlada e gradual:

### 11.1. Objetos destrutíveis (Modo Travessura)

* **Caixas de papelão:** obstáculo leve no estado normal; destruídas durante o Modo Travessura com partículas, pontos extras e chance de biscoito.
* **Lixeiras pequenas interativas:** tombam durante o Modo Travessura com feedback visual e pontos extras.
* **Pilhas de folhas:** soltam partículas ao atravessar e podem esconder biscoitos.
* Utilize propriedade explícita (`Destructible`), mantendo muros, caminhões, vans, rampas, plataformas e trampolins indestrutíveis.

### 11.2. Obstáculos dinâmicos essenciais (introdução gradual)

* **Poças de lama:** decal/geometria marrom no chão que reduz temporariamente a velocidade (~20% por 0,75 s) ao pisar, sem efeito se o personagem saltar por cima.
* **Aspersores de água:** alternam ciclos visíveis de ativo/inativo com aviso prévio antes de ligar; atravessar o jato ativo aplica breve desaceleração e partículas de água.
* **Bolas atravessando a pista:** deslocamento lateral previsível com rotação visual e antecedência suficiente para salto ou troca de faixa.
* **Portões temporizados:** estados claros (*Aberto*, *Fechando* com aviso visual, *Fechado*, *Abrindo*) com colisão sincronizada à animação e rota alternativa sempre disponível.

### 11.3. Rotas de risco e recompensa e eventos leves

* Alterne segmentos entre **rota segura** (menos obstáculos, sempre viável), **rota elevada** (rampas, veículos, plataformas com mais biscoitos) e **rota arriscada** (trampolins, obstáculos dinâmicos e power-ups).
* Eventos procedurais leves (**Festival de Biscoitos** e **Dia de Mudança**), anunciados discretamente sem alterar segmentos já visíveis.

## 12. Composição centralizada de efeitos temporários

Centralize o cálculo da velocidade efetiva a partir da velocidade base e dos modificadores ativos (dificuldade, Modo Travessura, recuperação de colisão, lama, aspersores, petisco, brinquedo favorito, chamado pelo nome):

* Defina limites mínimos e máximos coerentes para nunca imobilizar o personagem nem tornar a fuga/captura impossível.
* Para efeitos simultâneos sobre a `DogAI`, prevalece o efeito mais intenso em vez de multiplicar várias desacelerações.
* A pausa congela todos os temporizadores e o reinício limpa todos os estados.

## 13. Sistema de missões e conquistas (compactos e sem poluição)

### 13.1. Missões por partida

* Selecione até **2 ou 3 missões curtas** compatíveis com o modo escolhido (ex.: coletar biscoitos, percorrer distância, ativar Modo Travessura, usar Superpulo/Superfaro, resgatar usando Chamado pelo nome ou Brinquedo favorito).
* Exiba as missões na tela de início/pausa e apenas uma notificação discreta ao concluir, sem ocupar espaço constante na pista.

### 13.2. Conquistas persistentes (`achievements.dat`)

* Persistência local versionada separada dos recordes, com tratamento seguro para arquivo ausente ou corrompido.
* Conquistas cumulativas e por partida (ex.: *Primeiros passos*, *Biscoitólatra*, *Travessura sem limites*, *Mestre dos combos*, *Melhor amiga*, *Colecionador*).
* Opção dedicada no menu principal para visualizar conquistas com ícones, descrição, barra de progresso e estado.

## 14. Integração gráfica e scripts UPBGE 0.30

Reutilize os sistemas atuais de iluminação, materiais, texturas e partículas, preservando integralmente cachorro, tutora e cenário.

Crie representações visuais claras e estilizadas para:

* **Coleira Protetora**, **Botinhas de Cachorro (Superpulo)**, **Superfaro**.
* **Brinquedo favorito**, **Borboleta** (cutscene inicial).
* **Caixas**, **lixeiras interativas**, **pilhas de folhas**, **poças de lama**, **aspersores**, **bolas** e **portões**.

Caso gere modelos simples por script Python, execute via **UPBGE 0.30** (baseado na API do Blender 3.0) no Ubuntu:

* Invoque em modo *headless*: `upbge --background --python <script>.py` (ou `/usr/local/bin/upbge`).
* Utilize estritamente a API moderna `bpy` do Blender 3.0+ (ex.: `bpy.context.collection.objects.link(...)` e materiais baseados em nós/Principled BSDF ou exportação `.obj`), evitando chamadas legadas do Blender 2.7x.
* Use o UPBGE 0.30 exclusivamente para exportar meshes (`.obj`) consumidas pelo renderizador C++/OpenGL, sem converter o projeto para a engine do UPBGE.

## 15. Ordem incremental de implementação

1. **Etapa A — Interfaces, Cutscene e Onboarding:**
   * Melhoria visual das telas (início, instruções em destaque, jogar de novo, recordes).
   * Cutscene inicial mais lenta com o cachorro perseguindo a borboleta.
   * Onboarding com ritmo mais lento na primeira explicação e destaque visual das zonas/botões interativos na tela.
   * Adaptação do `Makefile` para Linux/Ubuntu (`g++`).
2. **Etapa B — Power-ups enxutos, Combos e DogAI natural:**
   * Infraestrutura leve de eventos e composição de velocidade.
   * Coleira Protetora, Superpulo (botinhas de cachorro), Superfaro e Sistema de combos (Modo Fuga).
   * Petisco, Brinquedo favorito, Chamado pelo nome e movimentação natural/suave da `DogAI` (Modo Resgate).
3. **Etapa C — Interatividade ambiental e rotas:**
   * Objetos destrutíveis no Modo Travessura (caixas, lixeiras, folhas).
   * Obstáculos dinâmicos essenciais (lama, aspersores, bolas, portões) e rotas de risco/recompensa.
4. **Etapa D — Missões, Conquistas e Polimento Final:**
   * Missões por partida, conquistas persistentes (`achievements.dat`), tela de conquistas, partículas, balanceamento e testes.

Compile, teste e preserve uma versão funcional ao final de cada etapa.

## 16. Testes automatizados, compilação e relatório final

* Execute compilação Debug, Release e testes headless no Ubuntu (`./nome_do_binario`, sem `.exe`), cobrindo power-ups, combos, habilidades do resgate, suavidade/segurança da `DogAI`, obstáculos, persistência e estados de pausa/reinício.
* Documente todas as funcionalidades implementadas, controles finais, parâmetros de balanceamento e resultados reais de compilação/desempenho.
* Inclua **capturas reais do jogo** no Ubuntu (via `gnome-screenshot`, `scrot` ou captura X11/Wayland, usando `xvfb-run` se necessário), destacando as novas telas de início, instruções, cutscene da borboleta, HUD com zonas interativas destacadas e gameplay nos dois modos.
* Considerando o prazo de entrega de **8 de dezembro de 2026**, priorize a estabilidade, a fluidez e a experiência do jogador acima da quantidade de recursos extras.