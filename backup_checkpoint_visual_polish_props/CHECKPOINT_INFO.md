# Checkpoint — `backup_checkpoint_visual_polish_props`

- **Data/Hora:** 2026-12-08 12:39 (-03:00)
- **Branch Git:** `lela`
- **Commit base (HEAD):** `31ceb7b`
- **Estado de validação no momento do checkpoint:**
  - `mingw32-make test`: **138/138 aprovados**, 0 falhas.
  - `mingw32-make all` (`build/fur_away.exe`): compilado com **0 warnings** (`-Wall -Wextra -Wpedantic`).
  - `mingw32-make release` (`build/fur_away_release.exe`): compilado com **0 warnings**.
  - Revisão visual OpenGL (`08_darker_grass`): **69,4 FPS** em Release (`loaded_models = 97`, `loaded_textures = 16`).

## Conteúdo preservado neste checkpoint

- `src/` — Código-fonte completo (4 raças articuladas 3D: Bela/Poodle com coleira rosa, Pipoca/Corgi, Thor/Husky, Mel/Beagle; polimento visual completo de iluminação/céu/nuvens/horizonte/neblina/sombras/HUD/câmera/partículas; 12 props 3D não-edifícios integrados; gramado verde mais escuro `#5B8043`/`#6B8E4F`).
- `tests/` — Suíte completa de **138 testes *headless***.
- `tools/` — Scripts Blender das 4 raças e gerador `generate_environment_textures.py`.
- `assets/models/characters/` — Modelos articulados 3D (`.obj`, `.mtl`, texturas) de `poodle`, `corgi`, `husky` e `beagle`.
- `assets/models/LowPoly_City_Props_Curated.obj` — Pack curado com os 12 props 3D não-edifícios (calçada, quintal, cercas 3D e balões no céu).
- `assets/textures/environment/` — Texturas `512×512` (asfalto, calçada, gramado escuro, garagem) e RGBA (`blob_shadow`, `cloud_stylized`) em PNG + BMP.
- `docs/*.md`, `Makefile`, `AGENTS.md`, `README.md`, `LICENSES.md`, `.gitignore`.

*(Os pacotes grandes originais em `assets/models/LowPoly_House_20_Pack_obj.obj`, `LowPoly_Tree_Collection_01_obj.obj`, `LowPoly_Cars_01_obj.obj` e `assets/textures/houses/color_512x512.bmp` não foram duplicados por já permanecerem inalterados no diretório raiz `assets/`.)*

## Como restaurar este checkpoint

No diretório raiz do projeto (`PawAndDisorder`), execute em PowerShell:

```powershell
Copy-Item -Recurse -Force backup_checkpoint_visual_polish_props\src\* src\
Copy-Item -Recurse -Force backup_checkpoint_visual_polish_props\tests\* tests\
Copy-Item -Recurse -Force backup_checkpoint_visual_polish_props\tools\* tools\
Copy-Item -Recurse -Force backup_checkpoint_visual_polish_props\assets\models\characters\* assets\models\characters\
Copy-Item -Force backup_checkpoint_visual_polish_props\assets\models\LowPoly_City_Props_Curated.obj assets\models\
Copy-Item -Recurse -Force backup_checkpoint_visual_polish_props\assets\textures\environment\* assets\textures\environment\
Copy-Item -Force backup_checkpoint_visual_polish_props\Makefile, backup_checkpoint_visual_polish_props\LICENSES.md .
C:\MinGW\bin\mingw32-make.exe test
C:\MinGW\bin\mingw32-make.exe all
```
