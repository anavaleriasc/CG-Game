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

`stb_truetype.h` veio do pacote `libstb-dev` e mantém sua nota de licença original no próprio arquivo. Para a Fase 4, `stb_image.h` (Sean Barrett — Public Domain / MIT License) continua sendo a solução preferencial para carregamento de texturas e `TinyObjLoader` (MIT License) uma opção avaliada para modelos `.obj`.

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
| `assets/textures/main_menu_background.bmp` (origem: imagem JPEG fornecida pelo usuário) | Imagem de fundo da tela inicial (`2720×1530`) | Fornecida pelo usuário no workspace (`imagem_inicial.jpeg`) | Licença externa não informada; incluída por solicitação do usuário para este projeto | Convertida para BMP 24-bit para compatibilidade com `loadBmp24` e OpenGL 1.1 |
