#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <stdbool.h>

#define SDL_FLAGS SDL_INIT_VIDEO

static SDL_Renderer *renderer = NULL;
static SDL_Window *window = NULL;
static const int HEIGHT = 32;
static const int WIDTH = 64;

static const int FRAMERATE = 60;
static const float DELTA_TIME = 1.0f / FRAMERATE;

typedef uint16_t Instruction;

/*
 * Reference: https://tobiasvl.github.io/blog/write-a-chip-8-emulator/
 */
static const int CLOCK_RATE = 700; // Hz
static const float CLOCK_PERIOD = 1.0f / CLOCK_RATE;

// This function is equivalent to the init() function in Go
SDL_AppResult SDL_AppInit(void **appstate, int argc, char *argv[]) {
  SDL_SetAppMetadata("Baby", "1.0-SNAPSHOT", "me.nktg.baby");

  bool ok = SDL_Init(SDL_INIT_VIDEO);
  if (!ok) {
    SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  ok = SDL_CreateWindowAndRenderer("Go Yohan Go!", WIDTH, HEIGHT,
                                   SDL_WINDOW_RESIZABLE, &window, &renderer);
  if (!ok) {
    SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  SDL_SetRenderLogicalPresentation(renderer, WIDTH, HEIGHT,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);

  return SDL_APP_CONTINUE;
}

// This function is the handler for user-generated events
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {

  if (event->type == SDL_EVENT_QUIT) {
    return SDL_APP_SUCCESS;
  }

  return SDL_APP_CONTINUE;
}

bool fetchInstruction(int *program_counter) {
  printf("FETCHing instruction from memory at the current program counter\n");
  (*program_counter) += 2;
  return true;
}
bool decodeInstruction(void) {
  printf("DECODEing the instruction to find out what the emulator should do\n");
  return true;
}
bool executeInstruction(void) {
  printf("EXECUTEing the instruction\n");
  return true;
}

uint16_t push(uint16_t *address, uint16_t *stack, size_t *count,
              size_t capacity) {
  return *address;
}

uint16_t pop(uint16_t *address, uint16_t *stack, size_t *count,
             size_t capacity) {
  return *address;
}

SDL_AppResult SDL_AppIterate(void *appstate) {
  bool ok;

  static int program_counter = 0;
  static uint16_t index_register = 0;

  /*
   * 48 byte initial size comes from the following:
   * https://en.wikipedia.org/wiki/CHIP-8#The_stack
   */
  static uint16_t stack[2];

  static uint8_t audio_timer = 60;
  static uint8_t delay_timer = 60;

  printf("\n");
  printf("program counter: %d\n", program_counter);

  ok = fetchInstruction(&program_counter);
  if (!ok) {
    fprintf(stderr, "fetch instruction failed\n");
    return SDL_APP_FAILURE;
  }

  ok = decodeInstruction();
  if (!ok) {
    fprintf(stderr, "decode instruction failed\n");
    return SDL_APP_FAILURE;
  }

  ok = executeInstruction();
  if (!ok) {
    fprintf(stderr, "execute instruction failed\n");
    return SDL_APP_FAILURE;
  }

  printf("audio timer: %d\n", audio_timer);
  printf("delay timer: %d\n", delay_timer);

  const double now =
      ((double)SDL_GetTicks()) / 1000.0; // Convert from milliseconds to seconds

  const float pink = (float)(0.5 + 0.5 * SDL_sin(now));
  const float white = (float)(0.5 + 0.5 * SDL_sin(now + SDL_PI_D * 2 / 3));
  const float cyan = (float)(0.5 + 0.5 * SDL_sin(now + SDL_PI_D * 4 / 3));

  // This is essentially setting the colour of the renderer's current pen/brush
  SDL_SetRenderDrawColorFloat(renderer, pink, white, cyan,
                              SDL_ALPHA_OPAQUE_FLOAT);

  // Clear the current rendering target with the last-set draw colour
  SDL_RenderClear(renderer);

  // Display the new rendering
  SDL_RenderPresent(renderer);

  SDL_Delay(CLOCK_PERIOD * 1000);

  if (delay_timer <= 0) {
    delay_timer = 60;
  } else {
    delay_timer -= 1;
  }

  if (audio_timer <= 0) {
    audio_timer = 60;
  } else {
    audio_timer -= 1;
  }

  return SDL_APP_CONTINUE;
}

// Like an inverse of SDL_AppInit, SDL3 runs this function once at shutdown
void SDL_AppQuit(void *appstate, SDL_AppResult result) {
  /* SDL will clean up the window/renderer for us. */
}
