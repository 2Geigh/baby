#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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

typedef struct {
  // Stores a memory address
  uint16_t I;

  // Stores the currently-executing address
  uint16_t program_counter;

  // each level stores the address that the CPU should return when finished with
  // a subroutine
  uint16_t stack[16];

  // General-purpose registers
  uint8_t V0;
  uint8_t V1;
  uint8_t V2;
  uint8_t V3;
  uint8_t V4;
  uint8_t V5;
  uint8_t V6;
  uint8_t V7;
  uint8_t V8;
  uint8_t V9;
  uint8_t VA;
  uint8_t VB;
  uint8_t VC;
  uint8_t VD;
  uint8_t VE;

  /*
   * Shouldn't be used by any program
   * Some instructions use this register as a flag
   */
  uint8_t VF;

  // These two timers must decrement at 60 Hz, regardless of CPU clock rate
  uint8_t delay_timer;
  uint8_t sound_timer;

  // points to the topmost level of the stack
  uint8_t *stack_pointer;
} CPU;

typedef uint16_t Instruction;

/*
 * Reference: https://tobiasvl.github.io/blog/write-a-chip-8-emulator/
 */
static const int CLOCK_RATE = 700; // Hz
static const float CLOCK_PERIOD = 1.0f / CLOCK_RATE;

void panic(const char *message) {
  fprintf(stderr, "%s", message);
  abort();
}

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

static uint16_t getNibble(Instruction *instruction, uint8_t nibble_index) {
  uint16_t toReturn = *instruction;

  if (nibble_index > 4) {
    panic("nibble index must be no greater than 3");
  }

  if (nibble_index > 0) {
    toReturn >>= 12 / nibble_index;
  } else {
    toReturn >>= 12;
  }

  toReturn <<= 12;

  return toReturn >> 12;
}

bool fetchInstruction(uint16_t *program_counter) {
  printf("FETCHing instruction from memory at the current program counter\n");
  (*program_counter) += 2;
  return true;
}
bool decodeAndExecute(Instruction *instruction) {
  printf("DECODEing and EXECUTEing the instruction\n");

  switch (*instruction) {
  case 0x00E0:
    printf("0x00E0: clear screen");
    break;

  case 0x00EE:
    printf("0x00E0: return from subroutine");
  }

  switch (getNibble(instruction, 0)) {
  case 0x1:
    printf("0x1NNN: jump to address NNN");
  case 0x6:
    printf("0x6XNN: set V_x = NN");
  case 0xA:
    printf("0xANNN: set I = NNN");
  case 0xD:
    printf("0xDXYN: draw sprite at coordinate (V_x, V_y)");
  }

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

  static CPU cpu = {.program_counter = 0, .sound_timer = 60, .delay_timer = 60};

  printf("\nprogram counter: %d\n", cpu.program_counter);

  Instruction instruction = fetchInstruction(&cpu.program_counter);

  ok = decodeAndExecute(&instruction);
  if (!ok) {
    fprintf(stderr, "execute instruction failed\n");
    return SDL_APP_FAILURE;
  }

  printf("audio timer: %d\n", cpu.sound_timer);
  printf("delay timer: %d\n", cpu.delay_timer);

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

  if (cpu.delay_timer <= 0) {
    cpu.delay_timer = 60;
  } else {
    cpu.delay_timer -= 1;
  }

  if (cpu.sound_timer <= 0) {
    cpu.sound_timer = 60;
  } else {
    cpu.sound_timer -= 1;
  }

  return SDL_APP_CONTINUE;
}

// Like an inverse of SDL_AppInit, SDL3 runs this function once at shutdown
void SDL_AppQuit(void *appstate, SDL_AppResult result) {
  /* SDL will clean up the window/renderer for us. */
}
