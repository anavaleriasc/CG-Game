# Licenças e Atribuições — Fur Away

## 1. Código-Fonte do Projeto

Todo o código-fonte original desenvolvido para **Fur Away** (título provisório) é de autoria da equipe do projeto para a disciplina de Computação Gráfica da Universidade Federal do Piauí (UFPI — 2026.2).

*(Nota: definir na entrega final se o repositório acadêmico adotará licença MIT ou uso exclusivamente acadêmico.)*

---

## 2. Bibliotecas do Sistema e Toolchain

| Biblioteca | Licença | Origem / Uso |
| --- | --- | --- |
| **OpenGL (`opengl32`) & GLU (`glu32`)** | API do sistema operacional Windows | Renderização 3D e projeção perspectiva |
| **FreeGLUT** | X-Consortium / MIT-like License | Gerenciamento de janela, contexto OpenGL, entrada e fontes bitmap |
| **MinGW Runtime / libstdc++** | GPLv3 com GCC Runtime Library Exception / Domínio Público | Compilação C++14 e biblioteca padrão |

---

## 3. Bibliotecas de Terceiros Vendored (`third_party/`)

Atualmente **nenhuma biblioteca de terceiros** foi incluída no repositório (até a Fase 3.2).

> Para a Fase 4, `stb_image.h` (Sean Barrett — Public Domain / MIT License) é a solução preferencial para carregamento de texturas e `TinyObjLoader` (MIT License) é uma opção avaliada para modelos `.obj` (junto ao possível reaproveitamento de carregador das aulas). Antes da inclusão de qualquer biblioteca em `third_party/`, sua versão exata, compatibilidade com C++14, URL oficial e licença serão registradas nesta seção.

---

## 4. Assets 3D (`.obj`/`.mtl`) e Texturas (`assets/`)

Regra obrigatória para a Fase 4: todo modelo 3D ou textura externa adicionada ao diretório `assets/` deve possuir licença compatível (CC0, CC-BY ou MIT) e ser documentada na tabela abaixo imediatamente após sua inclusão.

| Arquivo em `assets/` | Descrição | Autor / Origem | Licença | Modificações |
| --- | --- | --- | --- | --- |
| `assets/models/LowPoly_House_20_Pack_obj.obj` | Pack com 20 casas residenciais 3D low-poly (`house_1` a `house_20`, formato Wavefront `.obj`) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (divisão por objeto, triangulação *ear-clipping* e normalização de pivô/escala feitas em tempo de carga pelo `ObjLoader`/`AssetManager`) |
| `assets/models/LowPoly_Tree_Collection_01_obj.obj` | Coleção com 200 árvores 3D low-poly (40 variantes curadas compiladas em Display Lists) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (filtragem por proporção/UV e normalização de escala feitas em tempo de carga) |
| `assets/models/LowPoly_Cars_01_obj.obj` | Coleção de veículos 3D low-poly (`10` carros de passeio, `9` vans/SUVs e `2` caminhões baú reconstruídos por agrupamento espacial) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Nenhuma no arquivo `.obj` (agrupamento espacial de submalhas, filtragem de UVs e alinhamento ao longo de `-Z` feitos em tempo de carga) |
| `assets/models/LowPoly_City_Props_Curated.obj` | Props urbanos, de quintal, cercas 3D e balões de ar quente low-poly (`12` modelos não-edifícios integrados: `prop_bench`, `prop_mailbox_tall`, `prop_mailbox_post`, `prop_streetsign`, `prop_cafe_table`, `prop_lawnmower`, `prop_crate`, `prop_barrel`, `prop_fence_wood`, `prop_fence_picket`, `sky_balloon_a`, `sky_balloon_b`; edificações `shop_*`/`skyline_*` não utilizadas) | *(Pendente confirmação do usuário — informar autor e URL de origem)* | *(Pendente confirmação do usuário)* | Subconjunto curado exportado a partir do pacote de cidade fornecido pelo usuário; filtragem exclusiva por nome dos 12 props não-edifícios e compilação em Display Lists feitas em tempo de carga |
| `assets/textures/houses/color_512x512.bmp` (origem: `textures.rar`, `textures_trees.rar`, `textures_cars.rar`) | Atlas de paleta de cores (`512×512`, SHA-256 idêntico nos 3 packs) compartilhado por casas, árvores e veículos | Mesmo autor/origem dos packs acima *(pendente confirmação)* | Mesma licença dos packs acima *(pendente confirmação)* | Extraído dos `.rar` e convertido sem perdas de `color_512x512.jpg` para BMP 24-bit (`color_512x512.bmp`) para leitura direta em OpenGL 1.1 |
| `assets/models/Gameplay_Expansion_Props.obj` & `scripts/generate_gameplay_props_upbge.py` | Pack com 12 malhas 3D low-poly originais de power-ups, borboleta, objetos destrutíveis e obstáculos dinâmicos | Autoria própria da equipe do projeto (UFPI — 2026.2) gerada via UPBGE 0.30 (Blender 3.0+) | Mesma licença do código-fonte do projeto | Criado em Python (`bpy` / `bmesh`) e exportado em `.obj` triangulado para renderização em OpenGL 1.1 |
