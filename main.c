#define _POSIX_C_SOURCE                                                        \
  199309L // POSIX 1993.1b to get access to monotonic clock functions

#include "src/chip8.h"
#include "src/helpers.h"
#include "src/instructions.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_audio.h>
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
#include <time.h>

#if __EMSCRIPTEN__
#include <emscripten.h>
#endif

#if CHAR_BIT != 8
#error "This program requires 8-bit bytes"
#endif

#define DEBUG_PRINTING true

static bool isRunning = true;

static void mainloop(Chip8 *chip8, struct timespec *previousTime_PC,
                     struct timespec *previousTime_Timers,
                     SDL_Renderer *renderer, SDL_AudioStream **stream) {
  if (!isRunning) {
#ifdef __EMSCRIPTEN__
    emscripten_cancel_main_loop(); /* this should "kill" the app. */
#else
    exit(0);
#endif
  }

  int key = 0;
  // This nested while loop is non-blocking
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
      isRunning = false;
      break;
    case SDL_EVENT_KEY_DOWN:
      key = event.key.scancode;
    }
  }

  if (DEBUG_PRINTING) {
    (void)printf("\n");
    (void)printf("program counter: %d\n", chip8->emulation.program_counter);
  }

  // if (!UpdateAudioStream(&audioFrequency_Hz, &stream, &chip8)) {
  Instruction instruction = Fetch(chip8, previousTime_PC);
  if (DEBUG_PRINTING) {
    (void)printf("instruction: %04X\n", instruction);
  }

  char panic_message_buffer[256];

  bool ok = DecodeAndExecute(&instruction, chip8, &key, Keymap, &renderer,
                             DEBUG_PRINTING);
  if (!ok) {
    (void)snprintf(panic_message_buffer, sizeof(panic_message_buffer),
                   "failed to decode and execute instruction %04X",
                   instruction);
    (void)Panic(panic_message_buffer);
  }

  DecrementTimers(chip8, previousTime_Timers, stream, DEBUG_PRINTING);

  if (chip8->emulation.screenRerenderDue) {
    (void)RenderDisplayBuffer(chip8, &renderer);
    (void)SDL_RenderPresent(renderer);
    chip8->emulation.screenRerenderDue = false;
  }
}

typedef struct {
  Chip8 *chip8;
  struct timespec *previousTime_PC;
  struct timespec *previousTime_Timers;
  SDL_Renderer *renderer;
  SDL_AudioStream **stream;
} MainLoopContext;

static void mainloop_callback(void *arg) {
  MainLoopContext *ctx = arg;

  mainloop(ctx->chip8, ctx->previousTime_PC, ctx->previousTime_Timers,
           ctx->renderer, ctx->stream);
}

void destroy(SDL_Renderer *renderer, SDL_AudioStream *stream) {
  (void)SDL_DestroyRenderer(renderer);
  (void)SDL_DestroyAudioStream(stream);
  (void)SDL_Quit();
}

int main(int argc, char *argv[]) {

  static char panic_message_buffer[256];
  MainLoopContext loop_ctx;

  if (argc != 2) {
    (void)snprintf(
        panic_message_buffer, sizeof(panic_message_buffer),
        "Usage: %s <file.c8> OR %s <file.8o>\n",
        // The calling of the binary itself is considered the first argument
        argv[0], argv[0]);
    (void)Panic(panic_message_buffer);
  }

  Chip8 chip8 = {0};
  (void)InitializeInterpretter(&chip8);

  bool ok = LoadCartridge(argv[1], &chip8, DEBUG_PRINTING);
  if (!ok) {
    (void)snprintf(panic_message_buffer, sizeof(panic_message_buffer),
                   "failed to load program %s\n", argv[0]);
    (void)Panic(panic_message_buffer);
  }

  SDL_AudioSpec audioSpec;
  SDL_AudioStream *stream = NULL;
  SDL_Renderer *renderer = NULL;
  SDL_Window *window = NULL;
  ok = Initialize_SDL_context("Baby! Chip-8 Interpretter", "1.0-SNAPSHOT",
                              "me.nktg.baby", &chip8, &window, &renderer,
                              &audioSpec, &stream);
  if (!ok) {
    (void)Panic(SDL_GetError());
  }

  struct timespec startTime;
  if (clock_gettime(CLOCK_MONOTONIC, &startTime) != 0) {
    (void)Panic("Get current time failed");
  }
  struct timespec previousTime_PC = startTime;
  struct timespec previousTime_Timers = startTime;

#ifdef __EMSCRIPTEN__
  loop_ctx = (MainLoopContext){&chip8, &previousTime_PC, &previousTime_Timers,
                               renderer, &stream};

  emscripten_set_main_loop_arg(mainloop_callback, &loop_ctx, 0, 1);
#else
  while (isRunning) {
    mainloop(&chip8, &previousTime_PC, &previousTime_Timers, renderer, &stream);
  }
#endif

  destroy(renderer, stream);
  return 0;
}
