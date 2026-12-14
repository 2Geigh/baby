#ifndef INSTRUCTIONS_H // this check is to prevent this header file's contents
                       // from being imported into `main.c`` more than once
#define INSTRUCTIONS_H

#include "chip8.h"
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

bool DecodeAndExecute(Instruction *instruction, Chip8 *chip8, int *key,
                      const SDL_Scancode keymap[16], SDL_Renderer **render,
                      bool DEBUG_PRINTING);

Instruction Fetch(Chip8 *chip8, struct timespec *previousTime);

#endif
