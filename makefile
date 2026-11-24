build:
	clang -std=c99 -pedantic-errors main.c -o main.out $(shell pkg-config --libs --cflags sdl3)
