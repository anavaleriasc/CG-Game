# Compilação e Execução no macOS (Apple Silicon e Intel)

Este guia descreve como compilar e executar **Pega Totó!** nativamente no macOS (MacBook M1/M2/M3/M4 e Intel) mantendo compatibilidade com os mesmos alvos do `Makefile` usados no Linux e no Windows.

---

## 1. Pré-requisitos

### Opção A — Frameworks Nativos da Apple (Recomendado)

Nenhuma biblioteca externa precisa ser instalada. Basta ter as ferramentas de linha de comando do Xcode (`clang++`, `make` e os frameworks nativos `OpenGL.framework` e `GLUT.framework`):

```bash
xcode-select --install
```

### Opção B — FreeGLUT via Homebrew (Opcional)

Se preferir linkar contra o FreeGLUT (requer servidor X11/XQuartz em execução para abrir a janela):

```bash
brew install freeglut
```

> **Nota de arquitetura:** o `Makefile` detecta automaticamente o prefixo do Homebrew em `/opt/homebrew` (Apple Silicon M1–M4) ou `/usr/local` (Macs Intel).

---

## 2. Compilação e Testes

A partir da raiz do projeto (`FurAway/`):

### Com GLUT nativo da Apple (padrão)

```bash
make -j$(sysctl -n hw.ncpu) all release test
```

Ou por alvo separado:

```bash
make -j$(sysctl -n hw.ncpu) all      # build/pega_toto (debug)
make -j$(sysctl -n hw.ncpu) release  # build/pega_toto_release (otimizado)
make -j$(sysctl -n hw.ncpu) test     # build/pega_toto_tests (testes headless)
```

### Com FreeGLUT do Homebrew (opcional)

```bash
make USE_FREEGLUT=1 -j$(sysctl -n hw.ncpu) all release test
```

---

## 3. Execução

```bash
./build/pega_toto
# ou versão otimizada:
./build/pega_toto_release
```

Se desejar silenciar efeitos sonoros durante a execução:

```bash
FUR_AWAY_NO_AUDIO=1 ./build/pega_toto
```

---

## 4. Detalhes Técnicos da Adaptação para macOS

- **Cabeçalhos e depreciação:** [`src/graphics/GlPlatform.h`](../src/graphics/GlPlatform.h) seleciona `<OpenGL/gl.h>`, `<OpenGL/glu.h>` e `<GLUT/glut.h>` no macOS (ou `<GL/freeglut.h>` quando `FUR_AWAY_USE_FREEGLUT=1`) e define `GL_SILENCE_DEPRECATION` para evitar avisos de depreciação da API OpenGL legada no Clang sem ocultar erros ou warnings reais.
- **Fallback de encerramento:** quando compilado contra o `GLUT.framework` nativo (`PAW_HAS_FREEGLUT == 0`), [`src/app/main.cpp`](../src/app/main.cpp) substitui `glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, ...)` / `glutCloseFunc` / `glutLeaveMainLoop()` por limpeza via `std::atexit` e `std::exit(0)`.
- **Caminhos relativos (`assets/`):** ao iniciar fora da raiz (por exemplo, dentro de `build/` ou de um bundle `.app`), `ensureProjectRootWorkingDir()` usa `_NSGetExecutablePath` para localizar automaticamente o diretório que contém `assets/`.
- **Viewport e Retina:** após `glutCreateWindow(...)`, `main()` consulta `glutGet(GLUT_WINDOW_WIDTH)` e `glutGet(GLUT_WINDOW_HEIGHT)` antes do primeiro frame, mantendo o viewport e o hit-test do HUD sincronizados.
- **Áudio (`afplay`):** [`src/audio/AudioManager.cpp`](../src/audio/AudioManager.cpp) usa o utilitário nativo `/usr/bin/afplay` com controle de volume e mudo em tempo real, permanecendo desativado (`AudioBackend::Null`) na suíte `make test` e quando `FUR_AWAY_NO_AUDIO=1`.
- **Flags de Release:** no alvo `Darwin`, o `Makefile` usa `clang++` com `-O2 -DNDEBUG` (sem `-fno-ipa-cp`, que é específico do GCC).
