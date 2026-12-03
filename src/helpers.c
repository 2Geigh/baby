#ifndef HELPERS_H
#define HELPERS_H

#include "chip8.h"
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <stdlib.h>

void Panic(const char *message) {
  SDL_Log("%s", message);
  abort();
}

bool Initialize_SDL_context(char *title, char *version, char *identifier,
                            Chip8 *chip8, SDL_Window **window,
                            SDL_Renderer **renderer) {
  bool ok = SDL_SetAppMetadata(title, version, identifier);
  if (!ok) {
    return false;
  }

  ok = SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS);
  if (!ok) {
    return false;
  }

  int scale_multiplier = 15;
  *window = SDL_CreateWindow(
      title, chip8->machine.screen.width_px * scale_multiplier,
      chip8->machine.screen.height_px * scale_multiplier, SDL_WINDOW_RESIZABLE);
  if (window == NULL) {
    return false;
  }

  *renderer = SDL_CreateRenderer(*window, NULL);
  if (renderer == NULL) {
    return false;
  }

  SDL_SetRenderLogicalPresentation(*renderer, chip8->machine.screen.width_px,
                                   chip8->machine.screen.height_px,
                                   SDL_LOGICAL_PRESENTATION_STRETCH);

  SDL_SetRenderDrawColor(*renderer, chip8->machine.screen.off_color.red,
                         chip8->machine.screen.off_color.green,
                         chip8->machine.screen.off_color.blue, 1);

  SDL_RenderClear(*renderer);
  return true;
}

#endif
