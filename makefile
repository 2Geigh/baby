C_STANDARD = c23
COMPILER_FLAGS = -Wall -Wextra -Wpedantic
SOURCES = main.c src/chip8.c src/instructions.c src/helpers.c

BUILD_DIR_BASE = ./dist
BUILD_DIR_DESKTOP = $(BUILD_DIR_BASE)/desktop
BUILD_DIR_WASM = $(BUILD_DIR_BASE)/wasm
BUILD_DIR_DEBUG = $(BUILD_DIR_DESKTOP)/debug

.PHONY: all build desktop wasm debug test clean

all: clean desktop wasm debug

desktop:
	mkdir -p $(BUILD_DIR_DESKTOP)
	clang -std=$(C_STANDARD)  $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_DESKTOP)/main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm

wasm:
	mkdir -p $(BUILD_DIR_WASM)
	emcc -std=$(C_STANDARD) $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_WASM)/main.html \
	-sUSE_SDL=3 -lm
debug:
	mkdir -p $(BUILD_DIR_DEBUG)
	clang -std=$(C_STANDARD) $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_DEBUG)/debug.main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm -g

test:

clean:
	rm -rf $(BUILD_DIR_BASE)/*
