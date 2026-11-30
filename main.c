#include "src/chip8.h"
#include "src/helpers.h"
#include "src/instructions.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_oldnames.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_video.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>

#if CHAR_BIT != 8
#error "This program requires 8-bit bytes"
#endif

#define DEBUG_PRINTING true

int main(int argc, char *argv[]) {
  char panic_message_buffer[256];

  if (argc != 2) {
    snprintf(
        panic_message_buffer, sizeof(panic_message_buffer),
        "Usage: %s <file.c8> OR %s <file.8o>\n",
        // The calling of the binary itself is considered the first argument
        argv[0], argv[0]);
    Panic(panic_message_buffer);
  }

  Chip8 chip8 = {0};
  InitializeInterpretter(&chip8);

  bool ok = LoadCartridge(argv[1], &chip8);
  if (!ok) {
    snprintf(panic_message_buffer, sizeof(panic_message_buffer),
             "failed to load program %s\n", argv[0]);
    Panic(panic_message_buffer);
  }

  SDL_Window *window;
  SDL_Renderer *renderer;
  ok = Initialize_SDL_context("Baby! Chip-8 Interpretter", "1.0-SNAPSHOT",
                              "me.nktg.baby", &chip8, &window, &renderer);
  if (!ok) {
    Panic(SDL_GetError());
  }

  SDL_SetRenderDrawColor(renderer, chip8.machine.screen.off_color.red,
                         chip8.machine.screen.off_color.green,
                         chip8.machine.screen.off_color.blue, 1);
  SDL_RenderClear(renderer);

  bool running = true;
  while (running) {
    int key = 0;
    if (DEBUG_PRINTING) {
      // printf("\n\n");
    }

    // This nested while loop is non-blocking
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      switch (event.type) {
      case SDL_EVENT_QUIT:
        running = false;
        break;
      case SDL_EVENT_KEY_DOWN:
        key = event.key.scancode;
      }
    }

    Instruction instruction = Fetch(&chip8);
    if (DEBUG_PRINTING) {
      printf("\n");
      printf("instruction: %04X\n", instruction);
      printf("program counter: %d\n", chip8.emulation.program_counter);
    }

    ok = DecodeAndExecute(&instruction, &chip8, &key, Keymap, DEBUG_PRINTING);
    if (!ok) {
      snprintf(panic_message_buffer, sizeof(panic_message_buffer),
               "failed to decode and execute instruction %04X", instruction);
      Panic(panic_message_buffer);
    }

    if (chip8.emulation.screenRerenderDue) {
      RenderDisplayBuffer(&chip8, &renderer);
      SDL_RenderPresent(renderer);
      chip8.emulation.screenRerenderDue = false;
    }

    SDL_Delay(chip8.machine.delta_time * 1000);
    // UpdateTimers(&chip8);
    // printf("\n");
  }

  SDL_Quit();
  return 0;
}
