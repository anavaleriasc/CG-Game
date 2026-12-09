# Licenças e Atribuições — Pega Totó!

## 1. Código-Fonte do Projeto

Todo o código-fonte original desenvolvido para **Pega Totó!** é de autoria da equipe do projeto para a disciplina de Computação Gráfica da Universidade Federal do Piauí (UFPI — 2026.2).

*(Nota: definir na entrega final se o repositório acadêmico adotará licença MIT ou uso exclusivamente acadêmico.)*

---

## 2. Bibliotecas do Sistema e Toolchain

| Biblioteca | Licença | Origem / Uso |
| --- | --- | --- |
| **OpenGL (`opengl32`) & GLU (`glu32`)** | API do sistema operacional Windows | Renderização 3D e projeção perspectiva |
| **FreeGLUT** | X-Consortium / MIT-like License | Gerenciamento de janela, contexto OpenGL e entrada |
| **MinGW Runtime / libstdc++** | GPLv3 com GCC Runtime Library Exception / Domínio Público | Compilação C++14 e biblioteca padrão |

---

## 3. Bibliotecas de Terceiros Vendored (`third_party/`)

| Biblioteca / arquivo | Licença | Origem / Uso |
| --- | --- | --- |
| **stb_truetype.h v1.26** (`src/third_party/stb_truetype.h`) | Public Domain; alternativa MIT incluída no próprio header | Sean Barrett / RAD Game Tools; rasterização CPU dos glifos TrueType e geração do atlas |
| **stb_image.h v2.34** (`src/third_party/stb_image.h`) | Public Domain; alternativa MIT incluída no próprio header | Sean Barrett / RAD Game Tools; decodificação JPEG CPU das imagens de fundo da interface |

`stb_truetype.h` veio do pacote `libstb-dev`; ambos os headers mantêm suas notas de licença originais. `stb_image.h` foi obtido do repositório oficial `https://github.com/nothings/stb` e está configurado apenas para JPEG no carregador, sem dependência de link em Linux ou Windows. `TinyObjLoader` (MIT License) continua sendo uma opção avaliada para modelos `.obj`.

---

## 4. Assets 3D (`.obj`/`.mtl`) e Texturas (`assets/`)

Regra obrigatória: todo asset externo adicionado ao diretório `assets/` deve possuir licença compatível e ser documentado na tabela abaixo imediatamente após sua inclusão.

| Arquivo em `assets/` | Descrição | Autor / Origem | Licença | Modificações |
| --- | --- | --- | --- | --- |
| `assets/models/LowPoly_House_20_Pack_obj.obj` | Pack com 20 casas residenciais 3D low-poly (`house_1` a `house_20`, formato Wavefront `.obj`) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (divisão por objeto, triangulação *ear-clipping* e normalização de pivô/escala feitas em tempo de carga pelo `ObjLoader`/`AssetManager`) |
| `assets/models/LowPoly_Tree_Collection_01_obj.obj` | Coleção com 200 árvores 3D low-poly (40 variantes curadas compiladas em Display Lists) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (filtragem por proporção/UV e normalização de escala feitas em tempo de carga) |
| `assets/models/LowPoly_Cars_01_obj.obj` | Coleção de veículos 3D low-poly (`10` carros de passeio, `9` vans/SUVs e `2` caminhões baú reconstruídos por agrupamento espacial) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (agrupamento espacial de submalhas, filtragem de UVs e alinhamento ao longo de `-Z` feitos em tempo de carga) |
| `assets/models/LowPoly_City_Props_Curated.obj` | Props urbanos, de quintal, cercas 3D e balões de ar quente low-poly (`12` modelos não-edifícios integrados: `prop_bench`, `prop_mailbox_tall`, `prop_mailbox_post`, `prop_streetsign`, `prop_cafe_table`, `prop_lawnmower`, `prop_crate`, `prop_barrel`, `prop_fence_wood`, `prop_fence_picket`, `sky_balloon_a`, `sky_balloon_b`; edificações `shop_*`/`skyline_*` não utilizadas) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Subconjunto curado exportado a partir do pacote de cidade fornecido pelo usuário; filtragem exclusiva por nome dos 12 props não-edifícios e compilação em Display Lists feitas em tempo de carga |
| `assets/textures/houses/color_512x512.bmp` (origem: `textures.rar`, `textures_trees.rar`, `textures_cars.rar`) | Atlas de paleta de cores (`512×512`, SHA-256 idêntico nos 3 packs) compartilhado por casas, árvores e veículos | Mesmo autor/origem dos packs acima *(pendente confirmação)* | Mesma licença dos packs acima *(pendente confirmação)* | Extraído dos `.rar` e convertido sem perdas de `color_512x512.jpg` para BMP 24-bit (`color_512x512.bmp`) para leitura direta em OpenGL 1.1 |
| `assets/models/Gameplay_Expansion_Props.obj` & `scripts/generate_gameplay_props_upbge.py` | Pack com 12 malhas 3D low-poly originais de power-ups, borboleta, objetos destrutíveis e obstáculos dinâmicos | Autoria própria da equipe do projeto (UFPI — 2026.2) gerada via UPBGE 0.30 (Blender 3.0+) | Mesma licença do código-fonte do projeto | Criado em Python (`bpy` / `bmesh`) e exportado em `.obj` triangulado para renderização em OpenGL 1.1 |
| `assets/fonts/NotoSans-Regular.ttf` | Fonte TrueType Noto Sans Regular | Google | SIL Open Font License 1.1 (`assets/fonts/OFL.txt`) | Bundled sem modificações |
| `assets/textures/title_screen.bmp` & `scripts/generate_title_screen.py` | Arte low-poly procedural da tela inicial | Autoria própria da equipe do projeto (UFPI — 2026.2) | Mesma licença do código-fonte do projeto | Gerada localmente com biblioteca padrão do Python, sem assets externos |
| `assets/textures/imagem_inicial.jpeg` | Imagem de fundo da página inicial (`2720×1530`) | Fornecida pelo usuário | Licença externa não informada; incluída por solicitação do usuário para este projeto | Carregada em tempo de execução por `loadJpeg24` |
| `assets/textures/imagem_de_fundo.jpeg` | Imagem de fundo das páginas secundárias (`2720×1530`) | Fornecida pelo usuário | Licença externa não informada; incluída por solicitação do usuário para este projeto | Carregada em tempo de execução por `loadJpeg24` |
| `assets/textures/main_menu_background.bmp` | Arte histórica de fundo da página inicial (`2720×1530`) | Imagem JPEG anteriormente fornecida pelo usuário | Licença externa não informada; mantida como asset legado do projeto | Não é mais usada pelo HUD; permanece no repositório sem modificações |

---

## 5. Assets de Áudio (`.wav`) (`assets/audio/`)

| Arquivo em `assets/audio/` | Descrição | Autor / Origem | Licença | Modificações |
| --- | --- | --- | --- | --- |
| `mixkit-quick-jump-arcade-game-239.wav`, `mixkit-winning-a-coin-video-game-2069.wav`, `mixkit-video-game-health-recharge-2837.wav`, `mixkit-player-boost-recharging-2040.wav`, `mixkit-small-hit-in-a-game-2072.wav`, `mixkit-winning-an-extra-bonus-2060.wav`, `mixkit-player-losing-or-failing-2042.wav` | 7 efeitos sonoros arcade em WAV PCM 16-bit (salto, biscoito, power-up, Modo Travessura, impacto, vitória e derrota) | Mixkit (`https://mixkit.co/free-sound-effects/`) — fornecidos no repositório pelo usuário | Mixkit Sound Effects Free License | Usados sem modificações |
| `sfx_ui_navigate.wav`, `sfx_ui_confirm.wav`, `sfx_ui_back.wav`, `sfx_run_start.wav`, `sfx_lane_switch.wav`, `sfx_duck_slide.wav`, `sfx_super_jump.wav`, `sfx_trampoline.wav`, `sfx_shield_break.wav`, `sfx_obstacle_destroy.wav`, `sfx_dog_bark.wav`, `sfx_achievement.wav` & `scripts/generate_sfx_wavs.py` | 12 efeitos sonoros procedurais em WAV PCM 16-bit mono (`44100 Hz`) para UI, corrida, movimentação, trampolim, escudo, quebra, latido e conquistas | Autoria própria da equipe do projeto (UFPI — 2026.2) | Mesma licença do código-fonte do projeto | Gerados proceduralmente via biblioteca padrão do Python (`scripts/generate_sfx_wavs.py`) |
