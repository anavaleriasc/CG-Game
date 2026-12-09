# =============================================================================
# Pega Toto! — Makefile (UFPI — Computacao Grafica 2026.2)
# Toolchain verificado na Fase 0: MinGW.org GCC 6.3.0-1 (x86 32-bit, C++14)
# Build tool: C:\MinGW\bin\mingw32-make.exe (GNU Make 3.82.90)
# =============================================================================

ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
.SHELLFLAGS := /C
CXX ?= g++
PLATFORM_CXXFLAGS :=
RELEASE_OPT_FLAGS := -DFREEGLUT_STATIC -O2 -fno-ipa-cp -DNDEBUG
DEBUG_LDFLAGS   := -lfreeglut -lglu32 -lopengl32 -lwinmm
RELEASE_LDFLAGS := -static-libgcc -static-libstdc++ -lfreeglut_static -lglu32 -lopengl32 -lwinmm -lgdi32
DEBUG_EXT := .exe
RELEASE_EXT := .exe
TEST_EXT := .exe
MKDIR_CMD = if not exist "$(subst /,\,$(dir $@))" mkdir "$(subst /,\,$(dir $@))"
CLEAN_CMD = if exist "$(subst /,\,$(BUILD_DIR))" rmdir /s /q "$(subst /,\,$(BUILD_DIR))"
TEST_RUN = $(subst /,\,$(TEST_TARGET))
else
SHELL := /bin/sh
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
CXX ?= clang++
PLATFORM_CXXFLAGS := -DGL_SILENCE_DEPRECATION
RELEASE_OPT_FLAGS := -O2 -DNDEBUG
ifeq ($(USE_FREEGLUT),1)
HOMEBREW_PREFIX ?= $(if $(wildcard /opt/homebrew/include/GL/freeglut.h),/opt/homebrew,/usr/local)
PLATFORM_CXXFLAGS += -DFUR_AWAY_USE_FREEGLUT -I$(HOMEBREW_PREFIX)/include
DEBUG_LDFLAGS   := -L$(HOMEBREW_PREFIX)/lib -lglut -framework OpenGL
RELEASE_LDFLAGS := -L$(HOMEBREW_PREFIX)/lib -lglut -framework OpenGL
else
DEBUG_LDFLAGS   := -framework OpenGL -framework GLUT
RELEASE_LDFLAGS := -framework OpenGL -framework GLUT
endif
else
CXX ?= g++
PLATFORM_CXXFLAGS :=
RELEASE_OPT_FLAGS := -O2 -fno-ipa-cp -DNDEBUG
DEBUG_LDFLAGS   := -lglut -lGLU -lGL
RELEASE_LDFLAGS := -lglut -lGLU -lGL
endif
DEBUG_EXT :=
RELEASE_EXT :=
TEST_EXT :=
MKDIR_CMD = mkdir -p $(dir $@)
CLEAN_CMD = rm -rf $(BUILD_DIR)
TEST_RUN = ./$(TEST_TARGET)
endif

# Flags comuns de compilacao e diagnostico
# Nota GCC 6.3.0 x86: -fno-ipa-cp previne corrupcao de pilha em clones .constprop de metodos thiscall sob -O2
COMMON_CXXFLAGS := -std=c++14 -Wall -Wextra -Wpedantic -MMD -MP -Isrc
DEBUG_CXXFLAGS  := $(COMMON_CXXFLAGS) $(PLATFORM_CXXFLAGS) -g -O0
RELEASE_CXXFLAGS := $(COMMON_CXXFLAGS) $(PLATFORM_CXXFLAGS) $(RELEASE_OPT_FLAGS)
TEST_CXXFLAGS   := $(COMMON_CXXFLAGS) $(PLATFORM_CXXFLAGS) -g -O0 -Itests -DPEGA_TOTO_HEADLESS_AUDIO

# Diretorios de saida (somente caminhos relativos)
BUILD_DIR       := build
DEBUG_OBJ_DIR   := $(BUILD_DIR)/obj/debug
RELEASE_OBJ_DIR := $(BUILD_DIR)/obj/release
TEST_OBJ_DIR    := $(BUILD_DIR)/obj/test

# Executaveis nativos do sistema detectado
DEBUG_TARGET    := $(BUILD_DIR)/pega_toto$(DEBUG_EXT)
RELEASE_TARGET  := $(BUILD_DIR)/pega_toto_release$(RELEASE_EXT)
TEST_TARGET     := $(BUILD_DIR)/pega_toto_tests$(TEST_EXT)

# Fontes puros de logica (ZERO dependencias de OpenGL / FreeGLUT / Windows)
LOGIC_SRCS := \
	src/core/DogCatalog.cpp \
	src/core/OwnerCatalog.cpp \
	src/core/FixedTimestep.cpp \
	src/core/HighScore.cpp \
	src/core/Progression.cpp \
	src/core/Game.cpp \
	src/gameplay/Camera.cpp \
	src/gameplay/Player.cpp \
	src/gameplay/OwnerAI.cpp \
	src/gameplay/DogAI.cpp \
	src/gameplay/WalkableSurface.cpp \
	src/gameplay/Collision.cpp \
	src/gameplay/ParticleSystem.cpp \
	src/gameplay/World.cpp \
	src/assets/ObjLoader.cpp \
	src/assets/ImageLoader.cpp \
	src/assets/TrueTypeFont.cpp

# Fontes graficos, audio e entrypoint FreeGLUT
GRAPHICS_SRCS := \
	src/audio/AudioManager.cpp \
	src/assets/AssetManager.cpp \
	src/graphics/Renderer.cpp \
	src/graphics/HUD.cpp \
	src/app/main.cpp

APP_SRCS := $(LOGIC_SRCS) $(GRAPHICS_SRCS)

# Fontes de testes headless (Fases 1 a 3.3 preservadas + Fase 3.4)
TEST_SRCS := \
	tests/test_main.cpp \
	tests/test_math.cpp \
	tests/test_gameloop.cpp \
	tests/test_world.cpp \
	tests/test_player.cpp \
	tests/test_collision.cpp \
	tests/test_world_phase2.cpp \
	tests/test_collectibles_ability.cpp \
	tests/test_integration_phase2.cpp \
	tests/test_collisions_defeat_phase3.cpp \
	tests/test_owner_ai.cpp \
	tests/test_integration_phase3.cpp \
	tests/test_rescue_mode_player.cpp \
	tests/test_dog_ai.cpp \
	tests/test_rescue_treats_capture_integration.cpp \
	tests/test_dog_catalog_and_selection.cpp \
	tests/test_vertical_gameplay.cpp \
	tests/test_trampoline_highwall.cpp \
	tests/test_assets.cpp \
	tests/test_final_gameplay_expansion.cpp \
	tests/test_true_type_font_and_menu.cpp \
	tests/test_audio.cpp

DEBUG_OBJS   := $(patsubst %.cpp,$(DEBUG_OBJ_DIR)/%.o,$(APP_SRCS))
RELEASE_OBJS := $(patsubst %.cpp,$(RELEASE_OBJ_DIR)/%.o,$(APP_SRCS))
TEST_OBJS    := $(patsubst %.cpp,$(TEST_OBJ_DIR)/%.o,$(LOGIC_SRCS) src/audio/AudioManager.cpp $(TEST_SRCS))
ALL_DEPS     := $(DEBUG_OBJS:.o=.d) $(RELEASE_OBJS:.o=.d) $(TEST_OBJS:.o=.d)

.PHONY: all release test clean

all: $(DEBUG_TARGET)

release: $(RELEASE_TARGET)

test: $(TEST_TARGET)
	@echo "=== Executando testes headless ==="
	$(TEST_RUN)

$(DEBUG_TARGET): $(DEBUG_OBJS)
	@$(MKDIR_CMD)
	$(CXX) $(DEBUG_OBJS) -o $@ $(DEBUG_LDFLAGS)

$(RELEASE_TARGET): $(RELEASE_OBJS)
	@$(MKDIR_CMD)
	$(CXX) $(RELEASE_OBJS) -o $@ $(RELEASE_LDFLAGS)

$(TEST_TARGET): $(TEST_OBJS)
	@$(MKDIR_CMD)
	$(CXX) $(TEST_OBJS) -o $@

$(DEBUG_OBJ_DIR)/%.o: %.cpp
	@$(MKDIR_CMD)
	$(CXX) $(DEBUG_CXXFLAGS) -c $< -o $@

$(RELEASE_OBJ_DIR)/%.o: %.cpp
	@$(MKDIR_CMD)
	$(CXX) $(RELEASE_CXXFLAGS) -c $< -o $@

$(TEST_OBJ_DIR)/%.o: %.cpp
	@$(MKDIR_CMD)
	$(CXX) $(TEST_CXXFLAGS) -c $< -o $@

clean:
	@$(CLEAN_CMD)

-include $(ALL_DEPS)
