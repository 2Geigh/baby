#include <SDL3/SDL.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_oldnames.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

#if CHAR_BIT != 8
#error "This program requires 8-bit bytes"
#endif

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

static const int FRAMERATE = 60;
static const float DELTA_TIME = 1.0f / FRAMERATE;

/*
 * Reference: https://tobiasvl.github.io/blog/write-a-chip-8-emulator/
 */
static const int CLOCK_RATE = 700; // Hz
static const double CLOCK_PERIOD = 1.0f / CLOCK_RATE;

static const int SCREEN_HEIGHT = 32;
static const int SCREEN_WIDTH = 64;

void panic(const char *message) {
  fprintf(stderr, "%s", message);
  abort();
}

// static uint16_t getNibble(Instruction *instruction, uint8_t nibble_index) {
//   uint16_t toReturn = *instruction;
//
//   if (nibble_index > 4) {
//     panic("nibble index must be no greater than 3");
//   }
//
//   if (nibble_index > 0) {
//     toReturn >>= 12 / nibble_index;
//   } else {
//     toReturn >>= 12;
//   }
//
//   toReturn <<= 12;
//
//   return toReturn >> 12;
// }

bool fetchInstruction(uint16_t *program_counter) {
  printf("FETCHing instruction from memory at the current program counter\n");
  (*program_counter) += 2;
  return true;
}

// bool decodeAndExecute(Instruction *instruction) {
//   /*
//    * Primary referenced documentation for this function:
//    * https://wojlin.github.io/js-chip8/docs.html#instructions
//    */
//
//   printf("DECODEing and EXECUTEing the instruction\n");
//
//   switch (*instruction) {
//   case 0x00E0:
//     printf("0x00E0: clear screen");
//     break;
//
//   case 0x00EE:
//     printf("0x00E0: return from subroutine");
//   }
//
//   switch (getNibble(instruction, 0)) {
//   case 0x1:
//     printf("0x1NNN: jump to address NNN");
//   case 0x6:
//     printf("0x6XNN: set V_x = NN");
//   case 0xA:
//     printf("0xANNN: set I = NNN");
//   case 0xD:
//     printf("0xDXYN: draw sprite at coordinate (V_x, V_y)");
//   }
//
//   return true;
// }

uint16_t push(uint16_t *address, uint16_t *stack, size_t *count,
              size_t capacity) {
  return *address;
}

uint16_t pop(uint16_t *address, uint16_t *stack, size_t *count,
             size_t capacity) {
  return *address;
}

int main(int argc, char *argv[]) {
  // The calling of the binary itself is considered the first argument
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <file.c8> OR %s <file.8o>\n", argv[0], argv[0]);
    return 1;
  }
  CPU cpu = {.program_counter = 0, .sound_timer = 60, .delay_timer = 60};
  FILE *pFile = fopen(argv[1], "rb"); // r for read, b for binary

  if (pFile == NULL) {
    fprintf(stderr, "could not read file `%s`\n", argv[1]);
    return 1;
  }

  bool ok = SDL_SetAppMetadata("Baby CHIP-8 Interpretter", "1.0-SNAPSHOT",
                               "me.nktg.baby");
  if (!ok) {
    SDL_Log("%s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  ok = SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS);
  if (!ok) {
    SDL_Log("%s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  SDL_Window *window =
      SDL_CreateWindow("Baby CHIP-8 Interpretter", SCREEN_WIDTH * 15,
                       SCREEN_HEIGHT * 15, SDL_WINDOW_RESIZABLE);
  if (window == NULL) {
    SDL_Log("%s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
  if (renderer == NULL) {
    SDL_Log("%s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  SDL_SetRenderLogicalPresentation(renderer, SCREEN_WIDTH, SCREEN_HEIGHT,
                                   SDL_LOGICAL_PRESENTATION_STRETCH);

  bool running = true;
  while (running) {
    printf("\n");

    // This nested while loop is non-blocking
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      switch (event.type) {
      case SDL_EVENT_QUIT:
        running = false;
      }
    }

    uint8_t bytes[2] = {0};
    size_t bytes_read = fread(&bytes, sizeof(uint8_t), 2, pFile);
    if (bytes_read != sizeof(bytes)) {
      running = false;
    }
    if (bytes_read > 0 && bytes_read < sizeof(bytes)) {
      fprintf(stderr, "incomplete instruction detected");
    }

    if (!running) {
      break;
    }

    Instruction instruction = ((uint16_t)bytes[0] << 8) | bytes[1];
    printf("instruction: %04X", instruction);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 1); // black
    SDL_RenderClear(renderer);

    cpu.program_counter += 2;
    printf("\nprogram counter: %d\n", cpu.program_counter);

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 1); // white
    SDL_FRect pixel = {10, 8, 1, 1};
    SDL_RenderFillRect(renderer, &pixel);

    SDL_RenderPresent(renderer);

    SDL_Delay(CLOCK_PERIOD * 1000);

    if (cpu.delay_timer <= 0) {
      cpu.delay_timer = 60;
    } else {
      cpu.delay_timer -= 1;
    }
    printf("delay timer: %d\n", cpu.delay_timer);

    if (cpu.sound_timer <= 0) {
      cpu.sound_timer = 60;
    } else {
      cpu.sound_timer -= 1;
    }
    printf("audio timer: %d\n", cpu.sound_timer);
  }

  SDL_Quit();
  fclose(pFile);
  return 0;
}
