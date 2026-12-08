# =============================================================================
# Pega Toto! — Makefile (UFPI — Computacao Grafica 2026.2)
# Toolchain adaptado para Linux (Ubuntu) com g++ nativo e C++14
# =============================================================================

SHELL := /bin/sh
CXX ?= g++

# Flags comuns de compilacao e diagnostico
# -fno-ipa-cp preservado para estabilidade em builds otimizadas (-O2)
COMMON_CXXFLAGS := -std=c++14 -Wall -Wextra -Wpedantic -MMD -MP -Isrc
DEBUG_CXXFLAGS  := $(COMMON_CXXFLAGS) -g -O0
RELEASE_CXXFLAGS := $(COMMON_CXXFLAGS) -O2 -fno-ipa-cp -DNDEBUG
TEST_CXXFLAGS   := $(COMMON_CXXFLAGS) -g -O0 -Itests

# Bibliotecas OpenGL 1.1 + GLU + FreeGLUT (Linux / Ubuntu)
DEBUG_LDFLAGS   := -lglut -lGLU -lGL
RELEASE_LDFLAGS := -lglut -lGLU -lGL

# Diretorios de saida (somente caminhos relativos)
BUILD_DIR       := build
DEBUG_OBJ_DIR   := $(BUILD_DIR)/obj/debug
RELEASE_OBJ_DIR := $(BUILD_DIR)/obj/release
TEST_OBJ_DIR    := $(BUILD_DIR)/obj/test

# Executaveis nativos Linux (sem extensao .exe)
DEBUG_TARGET    := $(BUILD_DIR)/fur_away
RELEASE_TARGET  := $(BUILD_DIR)/fur_away_release
TEST_TARGET     := $(BUILD_DIR)/fur_away_tests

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
	src/assets/ImageLoader.cpp

# Fontes graficos e entrypoint FreeGLUT
GRAPHICS_SRCS := \
	src/assets/AssetManager.cpp \
	src/graphics/Renderer.cpp \
	src/graphics/HUD.cpp \
	src/app/main.cpp

APP_SRCS := $(LOGIC_SRCS) $(GRAPHICS_SRCS)

# Fontes de testes headless (Fases 1 a 3.4 preservadas + expansao final)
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
	tests/test_final_gameplay_expansion.cpp

DEBUG_OBJS   := $(patsubst %.cpp,$(DEBUG_OBJ_DIR)/%.o,$(APP_SRCS))
RELEASE_OBJS := $(patsubst %.cpp,$(RELEASE_OBJ_DIR)/%.o,$(APP_SRCS))
TEST_OBJS    := $(patsubst %.cpp,$(TEST_OBJ_DIR)/%.o,$(LOGIC_SRCS) $(TEST_SRCS))
ALL_DEPS     := $(DEBUG_OBJS:.o=.d) $(RELEASE_OBJS:.o=.d) $(TEST_OBJS:.o=.d)

.PHONY: all release test clean

all: $(DEBUG_TARGET)

release: $(RELEASE_TARGET)

test: $(TEST_TARGET)
	@echo "=== Executando testes headless ==="
	./$(TEST_TARGET)

$(DEBUG_TARGET): $(DEBUG_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(DEBUG_OBJS) -o $@ $(DEBUG_LDFLAGS)

$(RELEASE_TARGET): $(RELEASE_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(RELEASE_OBJS) -o $@ $(RELEASE_LDFLAGS)

$(TEST_TARGET): $(TEST_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_OBJS) -o $@

$(DEBUG_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(DEBUG_CXXFLAGS) -c $< -o $@

$(RELEASE_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(RELEASE_CXXFLAGS) -c $< -o $@

$(TEST_OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) -c $< -o $@

clean:
	@rm -rf $(BUILD_DIR)

-include $(ALL_DEPS)
