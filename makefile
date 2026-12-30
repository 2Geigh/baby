C_STANDARD = c23
COMPILER_FLAGS = -std=$(C_STANDARD) -Wall -Wextra -Wpedantic
SOURCES = main.c src/chip8.c src/instructions.c src/helpers.c

BUILD_DIR_BASE = ./dist
BUILD_DIR_DESKTOP = $(BUILD_DIR_BASE)/desktop
BUILD_DIR_WASM = $(BUILD_DIR_BASE)/wasm
BUILD_DIR_DEBUG = $(BUILD_DIR_DESKTOP)/debug

BUILD_DIRS_WEB = ./web/src/lib ./web/public/lib $(BUILD_DIR_WASM)

.PHONY: all build desktop web debug test clean

all: clean desktop wasm web debug

desktop:
	mkdir -p $(BUILD_DIR_DESKTOP)
	clang $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_DESKTOP)/main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm

wasm:
	mkdir -p $(BUILD_DIRS_WEB)
	emcc $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_WASM)/main.mjs \
	-sUSE_SDL=3 -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=baby_chip8_emulator -sEXPORTED_RUNTIME_METHODS=FS,callMain -lm
	cp $(BUILD_DIR_WASM)/main.mjs ./web/src/lib/
	cp $(BUILD_DIR_WASM)/main.wasm ./web/public/lib/

web:
	make wasm
	pnpm --dir ./web build

debug:
	mkdir -p $(BUILD_DIR_DEBUG)
	clang $(COMPILER_FLAGS) \
	-I./src $(SOURCES) \
	-o $(BUILD_DIR_DEBUG)/debug.main.out \
	$(shell pkg-config --libs --cflags sdl3) -lm -g

test:
	make desktop
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/1-chip8-logo.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/3-corax+.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/4-flags.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/5-quirks.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/6-keypad.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/7-beep.ch8
	$(BUILD_DIR_DESKTOP)/main.out ./test/chip8-test-suite/bin/8-scrolling.ch8

clean:
	rm -rf $(BUILD_DIR_BASE)/*
