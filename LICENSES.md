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

Atualmente **nenhum modelo ou textura externa** foi baixado ou incorporado (Fase 3.2 utiliza proxies geométricos provisórios e caminhos declarativos no `DogCatalog`).

Regra obrigatória para a Fase 4: todo modelo 3D ou textura externa adicionada ao diretório `assets/` deve possuir licença compatível (CC0, CC-BY ou MIT) e ser documentada na tabela abaixo imediatamente após sua inclusão.

| Arquivo em `assets/` | Descrição | Autor / Origem | Licença | Modificações |
| --- | --- | --- | --- | --- |
| *(nenhum ainda — pendente da Fase 4)* | — | — | — | — |
