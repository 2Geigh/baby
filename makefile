C_STANDARD = c23
COMPILER_FLAGS = -Wall -Wextra -Wpedantic
SOURCES = main.c src/chip8.c src/instructions.c src/helpers.c
BUILD_DIR = ./dist

.PHONY: build desktop wasm debug

build: desktop wasm

desktop:
	clang -std=$(C_STANDARD)  $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR)/main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm

wasm:
	emcc -std=$(C_STANDARD) $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR)/main.html \
	-sUSE_SDL=3 -lm
debug:
	clang -std=$(C_STANDARD) $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR)/debug/main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm -g
