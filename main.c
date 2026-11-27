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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>

#if CHAR_BIT != 8
#error "This program requires 8-bit bytes"
#endif

typedef struct {
  // each level stores the address that the CPU should return when finished with
  // a subroutine
  uint16_t stack[16];

  // Stores a memory address
  // You should only use the last 12 bits of this field,
  // as C has no uint12_t type
  u_int16_t I;

  // Stores the currently-executing address
  uint16_t program_counter;

  // Stores the ROM and other things
  // 4096 == 0x1000
  uint8_t memory[4096];

  // 64 px wide / (8 pixels / 1 byte) * 32 rows = 256 bytes;
  uint64_t displayBufferRows[32];

  /*
   * General-purpose registers
   * VF (index 15) shouldn't be directly used by any program
   */
  uint8_t V[16];

  // These two timers must decrement at 60 Hz, regardless of CPU clock rate
  uint8_t delay_timer;
  uint8_t sound_timer;

  // points to the topmost level of the stack
  uint16_t *stack_pointer;

} CPU;

static const SDL_Scancode keymap[16] = {
    SDL_SCANCODE_X, // CHIP-8 0
    SDL_SCANCODE_1, // CHIP-8 1
    SDL_SCANCODE_2, // CHIP-8 2
    SDL_SCANCODE_3, // CHIP-8 3
    SDL_SCANCODE_Q, // CHIP-8 4
    SDL_SCANCODE_W, // CHIP-8 5
    SDL_SCANCODE_E, // CHIP-8 6
    SDL_SCANCODE_A, // CHIP-8 7
    SDL_SCANCODE_S, // CHIP-8 8
    SDL_SCANCODE_D, // CHIP-8 9
    SDL_SCANCODE_Z, // CHIP-8 A
    SDL_SCANCODE_C, // CHIP-8 B
    SDL_SCANCODE_4, // CHIP-8 C
    SDL_SCANCODE_R, // CHIP-8 D
    SDL_SCANCODE_F, // CHIP-8 E
    SDL_SCANCODE_V  // CHIP-8 F
};

typedef uint16_t Instruction;

typedef struct {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
} Color;

static const int FRAMERATE = 60;
static const float DELTA_TIME = 1.0f / FRAMERATE;

static const int SCREEN_HEIGHT = 32;
static const int SCREEN_WIDTH = 64;

static const int ROM_START_INDEX = 0x200;

static const Color OFF_COLOR = {.red = 0, .blue = 0, .green = 0}; // black

/*
 * Reference: https://tobiasvl.github.io/blog/write-a-chip-8-emulator/
 */
static const int CLOCK_RATE = 120; // Hz
static const double CLOCK_PERIOD = 1.0f / CLOCK_RATE;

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

bool decodeAndExecute(Instruction *instruction, SDL_Renderer *renderer,
                      CPU *cpu, int *key) {
  /*
   * Primary referenced documentation for this function:
   * https://wojlin.github.io/js-chip8/docs.html#instructions
   */

  switch (*instruction) {
  case 0x00E0:
    printf("0x00E0: Clear screen\n");
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 1); // black
    SDL_RenderClear(renderer);
    return true;
  case 0x00EE: {
    // pop
    cpu->program_counter = *(cpu->stack_pointer);
    *(cpu->stack_pointer) = 0;

    // decrement
    cpu->stack_pointer -= 1;

    printf("0x00E0: return from subroutine\n");
    return true;
  }
  }

  // First nibble
  switch (*instruction & 0xF000) {
  case 0x1000: {
    int destination_address = (*instruction) & 0x0FFF;

    cpu->program_counter = destination_address;
    printf("0x1NNN: jump to address %d\n", destination_address);

    return true;
  }
  case 0x2000: {

    bool stackOverflow = cpu->stack_pointer + 1 > &(cpu->stack[0]) + 15;
    if (stackOverflow) {
      fprintf(stderr, "stack overflow");
      exit(1);
    }

    *(cpu->stack_pointer + 1) = cpu->program_counter;
    cpu->stack_pointer += 1;

    cpu->program_counter = (*instruction) & 0x0FFF;

    printf("0x2NNN: call a subroutine at address %d\n", cpu->program_counter);
    return true;
  }
  case 0x3000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int NN = (*instruction) & 0x00FF;

    if (cpu->V[i] == NN) {
      cpu->program_counter += 2;
    }

    printf("0x3XNN: Skips the next instruction if V[%d] (%d) equals %d\n", i,
           cpu->V[i], NN);

    return true;
  }
  case 0x4000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int NN = (*instruction) & 0x00FF;

    if (cpu->V[i] != NN) {
      cpu->program_counter += 2;
    }

    printf("0x4XNN: Skips the next instruction if V[%d] (%d) does not equal "
           "%d\n",
           i, cpu->V[i], NN);

    return true;
  }
  case 0x5000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;

    if (cpu->V[x] == cpu->V[y]) {
      cpu->program_counter += 2;
    }

    printf("0x5XY0: Skips the next instruction if V[%d] (%d) equals V[%d] "
           "(%d)\n",
           x, cpu->V[x], cpu->V[y], y);

    return true;
  }
  case 0x6000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int value = (*instruction) & 0x00FF;

    cpu->V[i] = value;
    printf("0x6XNN: set V[%d] = %d\n", i, value);

    return true;
  }
  case 0x8000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;
    int operation = (*instruction) & 0xF00F;

    switch (operation) {
    case 0x8000: {
      cpu->V[x] = cpu->V[y];
      printf("0x8XY0: set V[%d] = V[%d]\n", x, y);
      return true;
    }
    case 0x8001: {
      cpu->V[x] |= cpu->V[y];
      printf("0x8XY1: set V[%d] |= V[%d]\n", x, y);
      return true;
    }
    case 0x8002: {
      cpu->V[x] &= cpu->V[y];
      printf("0x8XY2: set V[%d] &= V[%d]\n", x, y);
      return true;
    }
    case 0x8003: {
      cpu->V[x] ^= cpu->V[y];
      printf("0x8XY3: set V[%d] ^= V[%d]\n", x, y);
      return true;
    }
    case 0x8004: {
      bool overflow = cpu->V[x] + cpu->V[y] > 0xFF;
      cpu->V[x] += cpu->V[y];

      if (overflow) {
        cpu->V[15] = 1;
      } else {
        cpu->V[15] = 0;
      }

      printf("0x8XY4: set V[%d] += V[%d]\n", x, y);
      return true;
    }
    case 0x8005: {
      bool underflow = cpu->V[x] >= cpu->V[y];

      cpu->V[x] -= cpu->V[y];

      if (underflow) {
        cpu->V[15] = 1;
      } else {
        cpu->V[15] = 0;
      }
      printf("0x8XY5: set V[%d] -= V[%d]\n", x, y);
      return true;
    }
    case 0x8006: {
      uint8_t value = cpu->V[x];
      uint8_t shifted_out = value & 1;

      cpu->V[x] = value >> 1;
      cpu->V[15] = shifted_out;

      printf("0x8XY6: set V[%d] >>= V[%d]\n", x, y);
      return true;
    }
    case 0x8007: {
      bool underflow = cpu->V[y] >= cpu->V[x];

      cpu->V[x] = cpu->V[y] - cpu->V[x];

      if (underflow) {
        cpu->V[15] = 1;
      } else {
        cpu->V[15] = 0;
      }

      printf("0x8XY7: set V[%d] = V[%d] - V[%d]\n", x, y, x);
      return true;
    }
    case 0x800E: {
      uint8_t value = cpu->V[x];
      uint8_t shifted_out = (value >> 7) & 1;

      cpu->V[x] = (uint8_t)(value << 1);
      cpu->V[15] = shifted_out;

      printf("0x8XYE: set V[%d] <<= 1\n", x);
      return true;
    }
    }
  }
  case 0x9000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;

    if (cpu->V[x] != cpu->V[y]) {
      cpu->program_counter += 2;
    }

    printf("0x9XY0: Skips the next instruction if V[%d] (%d) does not equal "
           "V[%d] (%d)\n",
           x, cpu->V[x], cpu->V[y], y);

    return true;
  }
  case 0xA000: {
    cpu->I = *instruction & 0x0FFF;

    printf("0xANNN: set I = %d\n", cpu->I);
    return true;
  }
  case 0xD000: {
    int i_x = ((*instruction) >> 8) & 0x000F;
    int i_y = ((*instruction) >> 4) & 0x000F;

    int x = cpu->V[i_x];
    int y = cpu->V[i_y];

    bool collisionOccured = false;
    int I = cpu->I;
    int height = (*instruction) & 0x000F;

    // for each row of the sprite
    for (int n = 0; n < height; n++) {
      uint8_t spriteByte = cpu->memory[I + n];

      // for pixel in the sprite row
      for (int p = 0; p < 8; p++) {
        int x_relative = x;
        if (x + p >= SCREEN_WIDTH) {
          x_relative = x + p - SCREEN_WIDTH;
        }

        uint64_t oldRow = cpu->displayBufferRows[y + n];
        int oldValue = (oldRow >> (63 - (x_relative + p))) & 1;

        int newValue = (spriteByte >> (7 - p)) & 1;

        bool collision = (oldValue == 1) && (newValue == 1);
        if (collision) {
          collisionOccured = true;
        }

        Color drawColor = {.red = 255, .green = 255, .blue = 255}; // white
        if (newValue == 0 || collision) {
          drawColor = OFF_COLOR;
        }
        SDL_SetRenderDrawColor(renderer, drawColor.red, drawColor.green,
                               drawColor.blue, 1);

        printf("DXYN=%04X I=%03X Vx=%d Vy=%d row=%d sprite=%02X "
               "p=%d bit=%d screen=(%d,%d)\n",
               *instruction, I, x, y, n, spriteByte, p, newValue,
               x_relative + p, y + n);

        if (oldValue != newValue) {
          SDL_RenderPoint(renderer, x_relative + p, y + n);
        }
      }
    }

    if (collisionOccured) {
      cpu->V[15] = 1;
    } else {
      cpu->V[15] = 0;
    }

    printf("0xDXYN: draw sprite at coordinate (V[%d] = %d, V[%d] = %d) that's "
           "%d pixels tall\n",
           i_x, x, i_y, y, height);
    return true;
  }

  case 0x7000: {
    int i = ((*instruction) >> 8) & 0x000F;
    int NN = (*instruction) & 0x00FF;

    cpu->V[i] += NN;

    printf("Add %d to V[%d] (carry flag is not changed)\n", NN, i);
    return true;
  }

  case 0xE000: {
    int operation = (*instruction) & 0xE0FF;
    switch (operation) {
    case 0xE09E: {
      int x = ((*instruction) & 0x0F00) >> 8;
      int key = cpu->V[x] & 0x000F;
      int SDL3_scancode = keymap[key];

      const bool *key_states = SDL_GetKeyboardState(NULL);
      if (key_states[SDL3_scancode]) {
        cpu->program_counter += 2;
      }

      printf("EX9E: Skips the next instruction if the key stored in V[%d] "
             "(only consider the lowest nibble) is pressed (usually the next "
             "instruction is a jump to skip a code block).\n",
             x);
      return true;
    }
    case 0xE0A1: {
      int x = ((*instruction) & 0x0F00) >> 8;
      int key = cpu->V[x] & 0x000F;
      int SDL3_scancode = keymap[key];

      const bool *key_states = SDL_GetKeyboardState(NULL);
      if (!key_states[SDL3_scancode]) {
        cpu->program_counter += 2;
      }

      printf(
          "EXA1: Skips the next instruction if the key stored in V[%d] "
          "(only consider the lowest nibble) is NOT pressed (usually the next "
          "instruction is a jump to skip a code block).\n",
          x);
      return true;
    }
    }
  }

  case 0xF000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int operation = (*instruction) & 0x00FF;

    switch (operation) {
    case 0x0007: {
      cpu->V[x] = cpu->delay_timer;
      printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
      return true;
    }
    case 0x000A: {
      int x = ((*instruction) & 0x0F00) >> 8;

      if (key) {
        cpu->V[x] = (uint8_t)(*key);
        *key = 0;
      } else {
        cpu->program_counter -= 2;
      }

      printf("FX0A: A key press is awaited, and then stored in V[%d] (%d) "
             "(blocking "
             "operation, all instruction halted until next key event, delay "
             "and sound timers should continue processing).\n",
             x, *key);
      return true;
    }
    case 0x0015: {
      cpu->delay_timer = cpu->V[x];
      printf("0xFX15: Sets the value of the delay timer to V[%d]\n", x);
      return true;
    }
    case 0x0018: {
      cpu->sound_timer = cpu->V[x];
      printf("0xFX18: Sets the value of the sound timer to V[%d]\n", x);
      return true;
    }
    case 0x001E: {
      cpu->I += cpu->V[x];
      printf("0xFX07: Add V[%d] to I\n", x);
      return true;
    }
    // case 0x0029: {
    //   cpu->V[x] = cpu->delay_timer;
    //   printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
    //   return true;
    // }
    case 0x0033: {
      int hundreds = cpu->V[x] / 100;
      int tens = (cpu->V[x] / 10) % 10;
      int ones = (cpu->V[x]) % 10;

      cpu->memory[cpu->I] = hundreds;
      cpu->memory[(cpu->I) + 1] = tens;
      cpu->memory[(cpu->I) + 2] = ones;

      printf("0xFX33: Stores the binary-coded decimal representation of V[%d], "
             "with the hundreds digit in memory at location in I, the tens "
             "digit at location I+1, and the ones digit at location I+2.\n",
             x);
      return true;
    }
    case 0x0055: {
      for (int i = 0; i <= x; i++) {
        cpu->memory[(cpu->I) + i] = cpu->V[i];
      }

      printf("0xFX55: Stores from V[0] to V[%d] (inclusive) in "
             "memory, starting at address I. The offset from I is increased by "
             "1 for each value written, but I itself is left unmodified\n",
             x);
      return true;
    }
    case 0x0065: {
      for (int i = 0; i <= x; i++) {
        cpu->V[i] = cpu->memory[(cpu->I) + i];
      }

      printf("0xFX65: Fills from V[0] to V[%d] (inclusive) with values from "
             "memory, starting at address I. The offset from I is increased by "
             "1 for each value read, but I itself is left unmodified.\n",
             x);
      return true;
    }
      // case 0x0007: {
      //   cpu->V[x] = cpu->delay_timer;
      //   printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
      //   return true;
      // }
    }
  }
  }

  return false;
}

// uint16_t push(uint16_t *address, uint16_t *stack, size_t *count,
//               size_t capacity) {
//   return *address;
// }

Instruction fetch(CPU *cpu) {
  int memoryElementLength = sizeof(cpu->memory) / sizeof(cpu->memory[0]);

  bool isOutOfBounds = (cpu->program_counter > memoryElementLength) ||
                       (cpu->program_counter + 1 > memoryElementLength);

  if (isOutOfBounds) {
    fprintf(stderr, "program is attempting to reach beyond allocated memory "
                    "bounds: exited to prevent a segmentation fault");
    exit(1);
  }

  uint8_t byte1 = cpu->memory[cpu->program_counter];
  uint8_t byte2 = cpu->memory[(cpu->program_counter) + 1];

  Instruction instruction = 0x0000;

  instruction = (instruction | byte1);
  instruction <<= 8;
  instruction = (instruction | byte2);

  cpu->program_counter += 2;

  return instruction;
}

bool loadCartridge(char *filename, CPU *cpu) {

  FILE *pFile = fopen(filename, "rb"); // r for read, b for binary

  if (pFile == NULL) {
    fprintf(stderr, "could not read file `%s`\n", filename);
    return false;
  }

  size_t bytes_read = fread(cpu->memory + ROM_START_INDEX, sizeof(uint8_t),
                            sizeof(cpu->memory) - ROM_START_INDEX, pFile);

  fclose(pFile);

  return true;
}

int main(int argc, char *argv[]) {
  CPU cpu = {
      .V = {0},
      .delay_timer = 60,
      .memory = {0},
      .program_counter = ROM_START_INDEX,
      .sound_timer = 60,
      .stack = {0},
      .stack_pointer = &(cpu.stack[0]),
  };

  // The calling of the binary itself is considered the first argument
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <file.c8> OR %s <file.8o>\n", argv[0], argv[0]);
    return 1;
  }

  bool ok = loadCartridge(argv[1], &cpu);
  if (!ok) {
    SDL_Log("failed to load program %s", argv[1]);
    return SDL_APP_FAILURE;
  }

  ok = SDL_SetAppMetadata("Baby CHIP-8 Interpretter", "1.0-SNAPSHOT",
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
    int key = 0;
    printf("\n");

    // This nested while loop is non-blocking
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      switch (event.type) {
      case SDL_EVENT_QUIT:
        running = false;
      case SDL_EVENT_KEY_DOWN:
        key = event.key.scancode;
      }
    }

    Instruction instruction = fetch(&cpu);
    printf("instruction: %04X", instruction);
    printf("\nprogram counter: %d\n", cpu.program_counter);

    ok = decodeAndExecute(&instruction, renderer, &cpu, &key);
    if (!ok) {
      SDL_Log("failed to decode and execute instruction");
      return SDL_APP_FAILURE;
    }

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
  return 0;
}
