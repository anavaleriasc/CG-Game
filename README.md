Pega Totó!

Pega Totó! é um jogo tridimensional do gênero endless runner, inspirado em Subway Surfers e desenvolvido como trabalho final da disciplina de Computação Gráfica do curso de Ciência da Computação da Universidade Federal do Piauí (UFPI — 2026.2).

Durante um passeio, uma borboleta desperta a curiosidade do cachorro, que se solta da coleira e inicia uma perseguição pelas ruas do bairro. O jogador pode assumir o papel do cachorro ou da tutora, explorando diferentes estratégias em um cenário gerado proceduralmente.

Desenvolvido em C++14, OpenGL, GLU e FreeGLUT, o jogo integra renderização 3D, inteligência artificial, simulação física, detecção de colisões e geração procedural, sem utilizar uma engine externa para sua execução.
Modos de jogo
Modo Fuga	Modo Resgate
	
Controle o cachorro e fuja da tutora.	Controle a tutora e capture o cachorro.


Modo Fuga
O objetivo é percorrer a maior distância possível, coletar biscoitos, superar obstáculos e escapar da tutora, controlada por inteligência artificial.
- Modo Travessura: ativado com a barra de energia completa, aumenta a velocidade temporariamente e permite destruir obstáculos previstos pela mecânica.
- Coleira Protetora: absorve uma colisão durante seu período de efeito.
- Superpulo: aumenta o impulso vertical em 26% durante 8 segundos.
- Superfaro: atrai biscoitos em um raio de 4,6 metros durante 10 segundos, respeitando obstáculos sólidos.
- Combos: recompensam ações consecutivas com multiplicadores de até 4×.
A partida termina em caso de colisão grave, duas colisões leves dentro da janela de vulnerabilidade de 5 segundos ou captura pela tutora.
Modo Resgate
O objetivo é alcançar e capturar o cachorro, controlado por inteligência artificial, no menor tempo possível. Para facilitar a perseguição, a tutora dispõe de três recursos:
Habilidade	Efeito
Petisco	Reduz temporariamente a velocidade do cachorro.
Brinquedo Favorito	Atrai o cachorro e favorece sua aproximação lateral.
Chamado pelo nome	Provoca uma breve hesitação no cachorro.


A captura deve ser realizada manualmente quando os personagens estiverem suficientemente próximos, alinhados e sem obstáculos sólidos entre eles. Colisões graves, duas colisões leves na janela de vulnerabilidade ou o afastamento do cachorro além de 40 metros encerram a partida.
Personagens

O jogador pode personalizar a dupla antes de iniciar qualquer um dos modos.
Cachorros	Tutoras
Bela — Poodle	Clara
Pipoca — Corgi	Maya
Thor — Husky	Sofia
Mel — Beagle	Lia


A seleção é visual: as variantes de cada tipo de personagem compartilham os respectivos atributos físicos e habilidades.
Principais funcionalidades
- Cenário contínuo com geração procedural e reciclagem de segmentos.
- Obstáculos estáticos e dinâmicos, incluindo veículos, barreiras, poças de lama, aspersores e bolas rolantes.
- Rampas, plataformas transitáveis, trampolins e muros altos.
- Inteligência artificial independente para o cachorro e a tutora.
- Cutscene de abertura e tutorial interativo na primeira partida de cada modo.
- Efeitos sonoros, partículas e animações articuladas.
- Missões por partida, conquistas e recordes independentes para cada modo.
Galeria
	
	
Seleção de modo	Instruções
	
Cutscene de abertura	Início da perseguição
	
Conquistas	Recordes
	
Modo Fuga	Modo Resgate
	
Encerramento da partida	


As imagens documentam a interface e a jogabilidade em uma revisão do projeto e podem apresentar diferenças visuais em relação à versão executada.
Instalação e execução
Requisitos
- Compilador com suporte a C++14 (GCC/MinGW ou Apple Clang).
- GNU Make.
- OpenGL e GLU.
- FreeGLUT (Windows e Linux).
Obtenha o código-fonte:
git clone https://github.com/anavaleriasc/CG-Game.git
cd CG-Game
Também é possível baixar o repositório em Code → Download ZIP e extrair seu conteúdo.

Execute os comandos a partir da raiz do projeto, onde estão o Makefile e o diretório assets/.
Windows (MinGW)
Instale o MinGW com g++, mingw32-make e as bibliotecas de desenvolvimento do FreeGLUT compatíveis com a arquitetura do compilador. Os executáveis do compilador devem estar disponíveis no PATH.

No Prompt de Comando:
mingw32-make all
build\pega_toto.exe
A versão otimizada utiliza a biblioteca estática do FreeGLUT (freeglut_static):
mingw32-make release
build\pega_toto_release.exe
A compilação padrão utiliza o FreeGLUT dinâmico; quando necessário, mantenha a DLL correspondente acessível ao executável.
Linux (Ubuntu/Debian)
Instale as dependências:
sudo apt update
sudo apt install build-essential freeglut3-dev libglu1-mesa-dev
Compile e execute a versão otimizada:
make -j$(nproc) release
./build/pega_toto_release
Para uma compilação de desenvolvimento:
make -j$(nproc) all
./build/pega_toto
macOS (suporte experimental)
O Makefile possui suporte aos frameworks nativos GLUT e OpenGL do macOS. Instale as ferramentas de desenvolvimento da Apple, caso necessário:
xcode-select --install
Compile e execute:
make BUILD_DIR=build/macos release
./build/macos/pega_toto_release
A compilação e a execução nativas no macOS ainda não foram confirmadas.
Verificação e limpeza
Os testes automatizados de lógica podem ser executados sem abrir uma janela gráfica:
make test
make clean
No Windows, substitua make por mingw32-make. O comando clean remove os arquivos gerados no diretório de compilação.
Controles
Durante a partida
Tecla	Modo Fuga	Modo Resgate
A / ←	Mover para a esquerda	Mover para a esquerda
D / →	Mover para a direita	Mover para a direita
W / ↑ / Espaço	Saltar	Saltar
S / ↓	Agachar ou acelerar a queda	Deslizar ou acelerar a queda
E	Ativar Modo Travessura	Oferecer petisco
T	—	Usar brinquedo favorito
Q	—	Chamar pelo nome
F	—	Capturar cachorro
Tab	Pular tutorial	Pular tutorial
P / Esc	Pausar	Pausar
R	Reiniciar	Reiniciar


Os menus também podem ser navegados com mouse, setas direcionais e Enter. As habilidades e ações disponíveis podem ser acionadas pelos respectivos botões da interface.
Atalhos técnicos
Tecla	Função
C	Alternar entre perspectivas de câmera.
F1	Ativar/desativar iluminação.
F2	Alternar Flat Shading e Gouraud Shading.
F3	Exibir painel técnico e visualização de colisões.
F4	Ativar/desativar percurso de rampas e plataformas.
F5	Ativar/desativar percurso de trampolins e muros.
F6	Ativar/desativar áudio.
F7	Diminuir volume.
F8	Aumentar volume.
F12	Salvar captura de tela.


Os percursos técnicos F4 e F5 são mutuamente exclusivos e destinam-se à demonstração das mecânicas verticais.
Aspectos técnicos
Geração procedural
O cenário utiliza um conjunto de dez segmentos de 18 metros, reciclados conforme os personagens avançam. A distribuição pseudoaleatória dos obstáculos preserva uma rota terrestre conectada entre as faixas e utiliza restrições geométricas e cinemáticas na construção de padrões verticais.

A combinação de trampolins e muros altos exemplifica essa abordagem: a posição do muro é determinada a partir de uma janela balística de transposição, considerando a gravidade, as dimensões do personagem, a espessura do obstáculo e o intervalo previsto de velocidades longitudinais. Quando não existe uma configuração compatível, o padrão é rejeitado.

Implementação: [World.cpp](src/gameplay/World.cpp) e [WalkableSurface.cpp](src/gameplay/WalkableSurface.cpp).
Inteligência artificial
Os agentes autônomos utilizam máquinas de estados finitos (FSM), percepção geométrica local e funções heurísticas para selecionar faixas. A tutora procura aproximar-se do cachorro, enquanto o cachorro utiliza desvios, passagens estreitas e rotas elevadas como estratégias de fuga. Ambos possuem movimentação e colisões próprias.

Implementação: [OwnerAI.cpp](src/gameplay/OwnerAI.cpp), [DogAI.cpp](src/gameplay/DogAI.cpp) e [LaneNavigation.h](src/gameplay/LaneNavigation.h).
Física e colisões
- Simulação com passo fixo de 1/60 de segundo.
- Integração de Euler semi-implícita para movimentação vertical.
- AABB e Swept AABB para detecção discreta e contínua de colisões.
- Resolução de contatos com rampas, plataformas e trampolins.
Implementação: [Player.cpp](src/gameplay/Player.cpp), [Collision.cpp](src/gameplay/Collision.cpp) e [FixedTimestep.cpp](src/core/FixedTimestep.cpp).
Computação gráfica
- Transformações geométricas e animações hierárquicas de personagens articulados.
- Projeção perspectiva para o cenário e ortográfica para a interface.
- Iluminação ambiente e fontes direcionais; Flat Shading e Gouraud Shading.
- Controle de visibilidade com Z-buffer e back-face culling.
- Texturas UV, atlas, mipmaps e display lists.
- Sombras de contato, transparência, neblina e partículas.
- Importação de modelos Wavefront OBJ/MTL e renderização de fontes TrueType por atlas.
Implementação: [Renderer.cpp](src/graphics/Renderer.cpp), [HUD.cpp](src/graphics/HUD.cpp) e [AssetManager.cpp](src/assets/AssetManager.cpp).
Estrutura do projeto
CG-Game/
├── assets/            # Modelos, texturas, imagens, fontes e áudio
├── docs/              # Documentação e capturas de tela
├── scripts/           # Scripts auxiliares de produção
├── src/
│   ├── app/           # Inicialização e eventos FreeGLUT
│   ├── assets/        # Carregamento de recursos
│   ├── audio/         # Gerenciamento de áudio
│   ├── core/          # Coordenação, configurações e progressão
│   ├── gameplay/      # Física, colisões, IA e geração procedural
│   ├── graphics/      # Renderização e interface
│   ├── math/          # Estruturas e operações matemáticas
│   └── third_party/   # Bibliotecas auxiliares
├── tests/             # Testes automatizados
├── tools/             # Ferramentas auxiliares
└── Makefile           # Compilação multiplataforma
Os parâmetros físicos e de balanceamento estão centralizados em [GameConfig.h](src/core/GameConfig.h). Recordes e conquistas são armazenados localmente em highscore.dat, rescue_record.dat e achievements.dat.
Documentação
- [Arquitetura do sistema](docs/ARCHITECTURE.md)
- [Game Design Document](docs/GDD.md)
- [Requisitos acadêmicos](docs/REQUIREMENTS.md)
- [Ambiente de desenvolvimento](docs/ENVIRONMENT.md)
- [Licenças e atribuições](LICENSES.md)
Tecnologias e créditos
- C++14, OpenGL, GLU e FreeGLUT — implementação e renderização.
- Blender e Python (bpy) — modelagem e produção de recursos tridimensionais.
- ilkhom23 — CGTrader — coleções de casas, árvores, veículos e mobiliário urbano.
- Mixkit — efeitos sonoros.
- stb — carregamento de imagens e fontes.
- Noto Sans — tipografia.
Consulte [LICENSES.md](LICENSES.md) para as atribuições e condições de uso dos recursos de terceiros. O projeto tem finalidade acadêmica; não se presume uma licença aberta para o código original ou para todos os recursos distribuídos.
Autoras
- Ana Valéria Silva Coelho
- Giovanna Maria Rodrigues Moita
Departamento de Computação — Universidade Federal do Piauí (UFPI)
Disciplina: Computação Gráfica — 2026.2