build:
	clang -std=c99 -Wall -Wextra -Wpedantic -I./src main.c src/chip8.c src/instructions.c src/helpers.c -o main.out $(shell pkg-config --libs --cflags sdl3) -lm
debug:
	clang -std=c99 -Wall -Wextra -Wpedantic -I./src main.c src/chip8.c src/instructions.c src/helpers.c -o main.out $(shell pkg-config --libs --cflags sdl3) -lm -g
