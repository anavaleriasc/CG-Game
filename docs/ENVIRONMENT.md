# Diagnóstico do Ambiente — Registro Histórico da Fase 0

> **Nota histórica:** este documento registra o diagnóstico empírico executado na **Fase 0 (03/12/2026)**, quando o projeto ainda utilizava o título anterior (substituído pelo título provisório **Pega Toto** na Fase 3.2) e o diretório de trabalho inicial `PawAndDisorder`. Os dados técnicos do compilador e bibliotecas permanecem válidos.

**Data da auditoria:** 03/12/2026  
**Prazo do projeto:** 08/12/2026 (5 dias restantes)  
**Diretório de trabalho auditado na Fase 0:** `D:\Importante\Estudo\UFPI\2026.2\Computação Gráfica\TRABALHO FINAL\PawAndDisorder`

> Todos os dados abaixo foram verificados diretamente no sistema local durante a Fase 0, sem instalação de pacotes nem alteração de configurações globais.

---

## 1. Sistema Operacional e Hardware

| Item | Valor verificado |
| --- | --- |
| Sistema Operacional | Microsoft Windows 11 Home Single Language (`10.0.26300`, Build `26300`) |
| Arquitetura | 64-bit (`x64-based PC`) |
| Processador | AMD Ryzen 7 5800H with Radeon Graphics |
| Memória RAM | 13,86 GB utilizáveis |
| GPU Dedicada | NVIDIA GeForce GTX 1650 (4 GB VRAM, driver `32.0.15.5599`) |
| GPU Integrada | AMD Radeon(TM) Graphics (2 GB, driver `31.0.21921.13001`) |

---

## 2. Estado Inicial do Diretório de Trabalho

- **Conteúdo encontrado antes da Fase 0:** diretório completamente vazio (nenhum arquivo de código, projeto ou asset pré-existente).
- **Repositório Git:** não inicializado (`git rev-parse --is-inside-work-tree` retornou `not a git repository`).
- **Atenção ao caminho:** o caminho contém espaços e caracteres acentuados (`Computação Gráfica`, `TRABALHO FINAL`). Embora `C:\MinGW\bin\g++.exe` tenha compilado com sucesso a partir desse diretório, o projeto deverá utilizar **caminhos relativos** no `Makefile` e no código-fonte, evitando acentos e espaços em nomes de arquivos internos.

---

## 3. Compiladores C/C++ e Padrões Suportados

### 3.1. `C:\MinGW\bin` — MinGW.org GCC 6.3.0-1 (Ativo no `PATH` — Recomendado para uso imediato)

- **Caminho:** `C:\MinGW\bin\gcc.exe`, `C:\MinGW\bin\g++.exe`
- **Versão:** `6.3.0` (`MinGW.org GCC-6.3.0-1`)
- **Target / Arquitetura:** `mingw32` — **x86 (32-bit)**
- **Modelo de threads / exceções:** `win32` / `dwarf2`
- **Precedência no `PATH`:** aparece **antes** de `C:\msys64\ucrt64\bin` (portanto, `g++` invocado diretamente usa este compilador).

Testes empíricos de padrão C++ e recursos da biblioteca padrão:

| Recurso / Flag | Resultado | Observação |
| --- | --- | --- |
| `-std=c++98` | Suportado | Compila código C++98 puro |
| `-std=c++11` | Suportado | `__cplusplus = 201103L`; `std::to_string` OK |
| `-std=c++14` | **Suportado (Padrão adotado)** | `__cplusplus = 201402L`; `std::make_unique`, `std::chrono`, `std::mt19937` OK |
| `-std=c++17` / `-std=c++1z` | **Incompleto (Não usar)** | Define apenas `201500L` (rascunho); `<optional>`, `<filesystem>` e structured bindings falham |
| `-std=c++20` | Não suportado | Flag não reconhecida |
| `<thread>` (`std::thread`) | **Indisponível** | Erro `'thread' is not a member of 'std'` (thread model `win32`) |

### 3.2. `C:\msys64\ucrt64\bin` — MSYS2 UCRT64 GCC 15.2.0 (Secundário no `PATH`)

- **Caminho:** `C:\msys64\ucrt64\bin\gcc.exe`, `C:\msys64\ucrt64\bin\g++.exe`
- **Versão:** `15.2.0` (`Rev8, Built by MSYS2 project`)
- **Target / Arquitetura:** `x86_64-w64-mingw32` — **x64 (64-bit)**
- **Modelo de threads:** `posix`
- **Padrões verificados:** `-std=c++11`, `-std=c++14`, `-std=c++17` (`201703L`), `-std=c++20` (`202002L`), `-std=c++23` (`202302L`) — todos suportados.
- **Limitação atual:** **não possui GLUT nem FreeGLUT instalados** (embora o pacote `ucrt64/mingw-w64-ucrt-x86_64-freeglut 3.6.0-1` exista no catálogo do `pacman`).

### 3.3. `C:\Program Files\LLVM\bin` — LLVM Clang 21.1.7 (Incompleto)

- **Versão:** `21.1.7`, target `x86_64-pc-windows-msvc` (x64).
- **Status:** **não utilizável no estado atual**. Ao tentar compilar, emite `unable to find a Visual Studio installation` e falha com `fatal error: 'iostream' file not found`, pois não há MSVC Build Tools nem Windows SDK instalados.

### 3.4. Falcon C++, TDM-GCC e MSVC

| Ferramenta | Status | Detalhes verificados |
| --- | --- | --- |
| **Falcon C++** | Ausente | Não localizado em `PATH`, `Program Files`, raízes `C:\`/`D:\`, Registro ou Menu Iniciar |
| **TDM-GCC** | Ausente | Não localizado; a instalação em `C:\MinGW` é `MinGW.org GCC 6.3.0-1`, não TDM-GCC |
| **MSVC (`cl.exe`)** | Ausente | Apenas o Visual Studio Installer foi encontrado; não há compilador `cl.exe` nem `Windows Kits\10\Include` |

---

## 4. OpenGL, GLU, GLUT e FreeGLUT

### 4.1. DLLs do Sistema Operacional

- `C:\Windows\System32\opengl32.dll` e `glu32.dll` (64-bit) — presentes.
- `C:\Windows\SysWOW64\opengl32.dll` e `glu32.dll` (32-bit) — presentes.

### 4.2. Toolchain `C:\MinGW` (32-bit — Pronto para uso)

- **Headers (`C:\MinGW\include\GL\`):** `gl.h` (Mesa 4.0, macros `GL_VERSION_1_1`..`1_3`), `glu.h`, `glext.h`, `glut.h` (wrapper do FreeGLUT que inclui `freeglut_std.h`), `freeglut.h`, `freeglut_std.h` (`GLUT_API_VERSION 4`, `FREEGLUT_VERSION_2_0`), `freeglut_ext.h` (inclui `glutSetOption`, `glutLeaveMainLoop`, `glutMainLoopEvent`).
- **Bibliotecas (`C:\MinGW\lib\`):** `libopengl32.a` (símbolos da ABI OpenGL 1.1 do Windows, incluindo `glGenTextures`, `glBindTexture`, `glTexImage2D`, `glLightfv`, `glMaterialfv`, `glFogfv`, `glVertexPointer`, `glDrawElements`), `libglu32.a`, `libfreeglut.a`, `libfreeglut_static.a`, `libglut32.a`.
- **DLLs (`C:\MinGW\bin\`):** `freeglut.dll` (x86 32-bit, 227.328 bytes) e `glut32.dll` (x86 32-bit, 227.328 bytes).

**Testes de compilação e linkagem realizados (em diretório temporário fora do workspace):**

| Cenário testado | Resultado | Dependências DLL do executável gerado |
| --- | --- | --- |
| MinGW 6.3.0 + FreeGLUT dinâmico (`-lfreeglut -lglu32 -lopengl32`) | **Sucesso (Exit 0)** | `freeglut.dll`, `OPENGL32.DLL`, `GLU32.DLL`, `libgcc_s_dw2-1.dll`, DLLs nativas Windows |
| MinGW 6.3.0 + FreeGLUT estático + runtime estático (`-DFREEGLUT_STATIC -static-libgcc -static-libstdc++ -lfreeglut_static -lglu32 -lopengl32 -lwinmm -lgdi32`) | **Sucesso (Exit 0)** | **Apenas DLLs nativas do Windows** (`OPENGL32`, `GLU32`, `GDI32`, `USER32`, `WINMM`, `ADVAPI32`, `KERNEL32`, `msvcrt`) |
| MinGW 6.3.0 + `<GL/glut.h>` (`-lglut32 -lglu32 -lopengl32`) | **Sucesso (Exit 0)** | Compatível com projetos GLUT tradicionais |

### 4.3. Toolchain `C:\msys64\ucrt64` (64-bit)

- **OpenGL + GLU:** compilação e linkagem verificadas com sucesso (`Exit 0`).
- **FreeGLUT / GLUT:** **falha** (`GL/freeglut.h: No such file or directory`). Caso autorizado futuramente, pode ser instalado via `pacman -S mingw-w64-ucrt-x86_64-freeglut`.

---

## 5. Bibliotecas de Modelos OBJ e Texturas

Nenhuma biblioteca externa de carregamento de malhas OBJ ou imagens foi encontrada nos diretórios de cabeçalhos de `C:\MinGW\include` nem de `C:\msys64\ucrt64\include`:

- `stb_image.h`: **Ausente** (disponível via `pacman` ou vendoring de cabeçalho único, mediante aprovação)
- `tiny_obj_loader.h`: **Ausente**
- `SOIL` / `SOIL2`, `FreeImage`, `DevIL`, `Assimp`, `libpng`, `libjpeg`: **Ausentes**
- `GLEW`, `GLFW`, `GLM`: **Ausentes**

**Estratégia adotada:** não desenvolver carregador genérico de imagens do zero; adotar `stb_image.h` como solução preferencial nas fases posteriores (validando compatibilidade com C++14 e registrando licença em `LICENSES.md`), usando texturas procedurais simples quando necessário na validação inicial. Para modelos `.obj`/`.mtl` nas fases posteriores, priorizar reaproveitamento de carregador das aulas ou `TinyObjLoader` em versão compatível com C++14, recorrendo a carregador próprio simplificado apenas mediante justificativa técnica.

---

## 6. Ferramentas de Desenvolvimento e Modelagem

| Ferramenta | Status | Versão / Caminho |
| --- | --- | --- |
| **Git** | Disponível | `2.51.0.windows.2` (`C:\Program Files\Git\cmd\git.exe`) |
| **mingw32-make (MinGW)** | Disponível no `PATH` | GNU Make `3.82.90` (`C:\MinGW\bin\mingw32-make.exe`) |
| **mingw32-make (MSYS2)** | Disponível (secundário) | GNU Make `4.4.1` (`C:\msys64\ucrt64\bin\mingw32-make.exe`) |
| **make (MSYS2 usr)** | Disponível (fora do `PATH`) | GNU Make `4.4.1` (`C:\msys64\usr\bin\make.exe`) |
| **GDB** | Disponível | `C:\MinGW\bin\gdb.exe` e `C:\msys64\ucrt64\bin\gdb.exe` (`16.3`) |
| **pacman (MSYS2)** | Disponível (fora do `PATH`) | `C:\msys64\usr\bin\pacman.exe` |
| **CMake** | **Ausente** | Não instalado (não é bloqueante: `Makefile` com `mingw32-make` atende integralmente) |
| **Blender** | **Ausente** | Não instalado no sistema |

---

## 7. Incompatibilidades e Riscos do Ambiente

1. **Conflito de precedência no `PATH`:** `C:\MinGW\bin` (32-bit GCC 6.3.0) precede `C:\msys64\ucrt64\bin` (64-bit GCC 15.2.0). Invocar ferramentas sem fixar o toolchain pode misturar compiladores ou `make`.
2. **Incompatibilidade de ABI (32-bit vs 64-bit):** `C:\MinGW\lib\libfreeglut.a` e `freeglut.dll` são **x86 (32-bit)** e **não podem** ser linkados com o GCC 15.2.0 de 64-bit do MSYS2.
3. **Limitações do GCC 6.3.0:** ausência de `<thread>`, `<filesystem>`, `<optional>` e recursos completos de C++17. Todo o código deve aderir estritamente a **C++14 (`-std=c++14`) single-threaded**, garantindo compatibilidade simultânea com MinGW 6.3.0, TDM-GCC/Falcon (caso usado na correção) e MSYS2 GCC 15.2.0.
4. **ABI OpenGL 1.1 nativa do Windows:** `libopengl32.a` expõe OpenGL 1.1 diretamente (sem VBOs/shaders nativos sem loader como GLEW/GLAD). A arquitetura usará OpenGL 1.1 fixed-function + GLU + FreeGLUT com Vertex Arrays / Display Lists, o que cobre 100% dos requisitos da disciplina sem introduzir dependências extras.
5. **Ausência do Blender:** a criação ou edição local de malhas 3D dependerá de instalação futura do Blender, uso de assets CC0/MIT atribuídos em `LICENSES.md` ou geração programática de arquivos `.obj`/`.mtl` low-poly válidos.
6. **Dependência de DLLs na entrega:** o build dinâmico exige `freeglut.dll` e `libgcc_s_dw2-1.dll` junto ao executável. O alvo de release utilizará linkagem estática (`-DFREEGLUT_STATIC -static-libgcc -static-libstdc++ -lfreeglut_static`) para gerar um executável portátil.
