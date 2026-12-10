#ifndef HELPERS_H
#define HELPERS_H

#include "chip8.h"
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <stdlib.h>

typedef struct {
  uint64_t data;
  size_t nbits;
} Bitset;

void Panic(const char *message);

bool Initialize_SDL_context(char *title, char *version, char *identifier,
                            Chip8 *chip8, SDL_Window **window,
                            SDL_Renderer **renderer, SDL_AudioSpec *audioSpec,
                            SDL_AudioStream **stream);

#endif
