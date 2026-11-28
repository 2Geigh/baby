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

typedef struct {
  Color off_color;
  Color on_color;
  int fps;
  int delta_time;
  int screen_height;
  int screen_width;
} Chip8_machine_specs;

typedef struct {
  // 64 px wide / (8 pixels / 1 byte) * 32 rows = 256 bytes;
  uint64_t displayBufferRows[32];

  // each level stores the address that the CPU should return when finished with
  // a subroutine
  uint16_t stack[16];

  // Index register: stores a memory address
  // You should only use the last 12 bits of this field,
  // as C has no uint12_t type
  u_int16_t I;

  // Stores the currently-executing address
  uint16_t program_counter;

  uint16_t rom_start_index;

  // points to the topmost level of the stack
  uint16_t *stack_pointer;

  // Stores the ROM and other things
  // 4096 == 0x1000
  uint8_t memory[4096];

  /*
   * General-purpose registers
   * VF (index 15) shouldn't be directly used by any program
   */
  uint8_t V[16];

  // These two timers must decrement at 60 Hz, regardless of CPU clock rate
  uint8_t delay_timer;
  uint8_t sound_timer;

} Chip8_emulation_specs;

typedef struct {
  Chip8_emulation_specs emulation;
  Chip8_machine_specs machine;
} Chip8;

void panic(const char *message) {
  SDL_Log("%s", message);
  abort();
}

bool fetchInstruction(uint16_t *program_counter) {
  (*program_counter) += 2;
  return true;
}

bool decodeAndExecute(Instruction *instruction, SDL_Renderer **renderer,
                      Chip8 *chip8, int *key) {
  /*
   * Primary referenced documentation for this function:
   * https://wojlin.github.io/js-chip8/docs.html#instructions
   */

  switch (*instruction) {
  case 0x00E0:
    printf("0x00E0: Clear screen\n");
    SDL_SetRenderDrawColor(*renderer, chip8->machine.off_color.red,
                           chip8->machine.off_color.green,
                           chip8->machine.off_color.blue, 1);
    SDL_RenderClear(*renderer);
    return true;
  case 0x00EE: {
    // pop
    chip8->emulation.program_counter = *(chip8->emulation.stack_pointer);
    *(chip8->emulation.stack_pointer) = 0;

    // decrement
    chip8->emulation.stack_pointer -= 1;

    // printf("0x00E0: return from subroutine\n");
    return true;
  }
  }

  // First nibble
  switch (*instruction & 0xF000) {
  case 0x1000: {
    int destination_address = (*instruction) & 0x0FFF;

    chip8->emulation.program_counter = destination_address;
    // printf("0x1NNN: jump to address %d\n", destination_address);

    return true;
  }
  case 0x2000: {

    bool stackOverflow =
        chip8->emulation.stack_pointer + 1 > &(chip8->emulation.stack[0]) + 15;
    if (stackOverflow) {
      fprintf(stderr, "stack overflow");
      exit(1);
    }

    *(chip8->emulation.stack_pointer + 1) = chip8->emulation.program_counter;
    chip8->emulation.stack_pointer += 1;

    chip8->emulation.program_counter = (*instruction) & 0x0FFF;

    // printf("0x2NNN: call a subroutine at address %d\n",
    // cpu->program_counter);
    return true;
  }
  case 0x3000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int NN = (*instruction) & 0x00FF;

    if (chip8->emulation.V[i] == NN) {
      chip8->emulation.program_counter += 2;
    }

    // printf("0x3XNN: Skips the next instruction if V[%d] (%d) equals %d\n", i,
    //        cpu->V[i], NN);

    return true;
  }
  case 0x4000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int NN = (*instruction) & 0x00FF;

    if (chip8->emulation.V[i] != NN) {
      chip8->emulation.program_counter += 2;
    }

    // printf("0x4XNN: Skips the next instruction if V[%d] (%d) does not equal "
    //        "%d\n",
    //        i, cpu->V[i], NN);

    return true;
  }
  case 0x5000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;

    if (chip8->emulation.V[x] == chip8->emulation.V[y]) {
      chip8->emulation.program_counter += 2;
    }

    // printf("0x5XY0: Skips the next instruction if V[%d] (%d) equals V[%d] "
    //        "(%d)\n",
    //        x, cpu->V[x], cpu->V[y], y);

    return true;
  }
  case 0x6000: {
    int i = ((*instruction) & 0x0F00) >> 8;
    int value = (*instruction) & 0x00FF;

    chip8->emulation.V[i] = value;
    // printf("0x6XNN: set V[%d] = %d\n", i, value);

    return true;
  }
  case 0x8000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;
    int operation = (*instruction) & 0xF00F;

    switch (operation) {
    case 0x8000: {
      chip8->emulation.V[x] = chip8->emulation.V[y];
      // printf("0x8XY0: set V[%d] = V[%d]\n", x, y);
      return true;
    }
    case 0x8001: {
      chip8->emulation.V[x] |= chip8->emulation.V[y];
      // printf("0x8XY1: set V[%d] |= V[%d]\n", x, y);
      return true;
    }
    case 0x8002: {
      chip8->emulation.V[x] &= chip8->emulation.V[y];
      // printf("0x8XY2: set V[%d] &= V[%d]\n", x, y);
      return true;
    }
    case 0x8003: {
      chip8->emulation.V[x] ^= chip8->emulation.V[y];
      // printf("0x8XY3: set V[%d] ^= V[%d]\n", x, y);
      return true;
    }
    case 0x8004: {
      bool overflow = chip8->emulation.V[x] + chip8->emulation.V[y] > 0xFF;
      chip8->emulation.V[x] += chip8->emulation.V[y];

      if (overflow) {
        chip8->emulation.V[15] = 1;
      } else {
        chip8->emulation.V[15] = 0;
      }

      // printf("0x8XY4: set V[%d] += V[%d]\n", x, y);
      return true;
    }
    case 0x8005: {
      bool underflow = chip8->emulation.V[x] >= chip8->emulation.V[y];

      chip8->emulation.V[x] -= chip8->emulation.V[y];

      if (underflow) {
        chip8->emulation.V[15] = 1;
      } else {
        chip8->emulation.V[15] = 0;
      }
      // printf("0x8XY5: set V[%d] -= V[%d]\n", x, y);
      return true;
    }
    case 0x8006: {
      uint8_t value = chip8->emulation.V[x];
      uint8_t shifted_out = value & 1;

      chip8->emulation.V[x] = value >> 1;
      chip8->emulation.V[15] = shifted_out;

      // printf("0x8XY6: set V[%d] >>= V[%d]\n", x, y);
      return true;
    }
    case 0x8007: {
      bool underflow = chip8->emulation.V[y] >= chip8->emulation.V[x];

      chip8->emulation.V[x] = chip8->emulation.V[y] - chip8->emulation.V[x];

      if (underflow) {
        chip8->emulation.V[15] = 1;
      } else {
        chip8->emulation.V[15] = 0;
      }

      // printf("0x8XY7: set V[%d] = V[%d] - V[%d]\n", x, y, x);
      return true;
    }
    case 0x800E: {
      uint8_t value = chip8->emulation.V[x];
      uint8_t shifted_out = (value >> 7) & 1;

      chip8->emulation.V[x] = (uint8_t)(value << 1);
      chip8->emulation.V[15] = shifted_out;

      // printf("0x8XYE: set V[%d] <<= 1\n", x);
      return true;
    }
    }
  }
  case 0x9000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int y = ((*instruction) & 0x00F0) >> 4;

    if (chip8->emulation.V[x] != chip8->emulation.V[y]) {
      chip8->emulation.program_counter += 2;
    }

    // printf("0x9XY0: Skips the next instruction if V[%d] (%d) does not equal "
    //        "V[%d] (%d)\n",
    //        x, chip8->emulation.V[x], chip8->emulation.V[y], y);

    return true;
  }
  case 0xA000: {
    chip8->emulation.I = *instruction & 0x0FFF;

    // printf("0xANNN: set I = %d\n", chip8->emulation.I);
    return true;
  }
  case 0xD000: {
    int i_x = ((*instruction) >> 8) & 0x000F;
    int i_y = ((*instruction) >> 4) & 0x000F;

    int x = chip8->emulation.V[i_x];
    int y = chip8->emulation.V[i_y];

    bool collisionOccured = false;
    int I = chip8->emulation.I;
    int height = (*instruction) & 0x000F;

    // for each row of the sprite
    for (int n = 0; n < height; n++) {
      uint8_t spriteByte = chip8->emulation.memory[I + n];

      // for pixel in the sprite row
      for (int p = 0; p < 8; p++) {
        int x_relative = x;
        if (x + p >= chip8->machine.screen_width) {
          x_relative = x + p - chip8->machine.screen_width;
        }

        uint64_t oldRow = chip8->emulation.displayBufferRows[y + n];
        int oldValue = (oldRow >> (63 - (x_relative + p))) & 1;

        int newValue = (spriteByte >> (7 - p)) & 1;

        bool collision = (oldValue == 1) && (newValue == 1);
        if (collision) {
          collisionOccured = true;
        }

        Color drawColor = chip8->machine.on_color;
        if (newValue == 0 || collision) {
          drawColor = chip8->machine.off_color;
        }
        SDL_SetRenderDrawColor(*renderer, drawColor.red, drawColor.green,
                               drawColor.blue, 1);

        // printf("DXYN=%04X I=%03X Vx=%d Vy=%d row=%d sprite=%02X "
        //        "p=%d bit=%d screen=(%d,%d)\n",
        //        *instruction, I, x, y, n, spriteByte, p, newValue,
        //        x_relative + p, y + n);

        if (oldValue != newValue) {
          SDL_RenderPoint(*renderer, x_relative + p, y + n);
        }
      }
    }

    if (collisionOccured) {
      chip8->emulation.V[15] = 1;
    } else {
      chip8->emulation.V[15] = 0;
    }

    printf("0xDXYN: draw sprite at coordinate (V[%d] = %d, V[%d] = %d) that's "
           "%d pixels tall\n",
           i_x, x, i_y, y, height);
    return true;
  }

  case 0x7000: {
    int i = ((*instruction) >> 8) & 0x000F;
    int NN = (*instruction) & 0x00FF;

    chip8->emulation.V[i] += NN;

    // printf("Add %d to V[%d] (carry flag is not changed)\n", NN, i);
    return true;
  }

  case 0xE000: {
    int operation = (*instruction) & 0xE0FF;
    switch (operation) {
    case 0xE09E: {
      int x = ((*instruction) & 0x0F00) >> 8;
      int key = chip8->emulation.V[x] & 0x000F;
      int SDL3_scancode = keymap[key];

      const bool *key_states = SDL_GetKeyboardState(NULL);
      if (key_states[SDL3_scancode]) {
        chip8->emulation.program_counter += 2;
      }

      // printf("EX9E: Skips the next instruction if the key stored in V[%d] "
      //        "(only consider the lowest nibble) is pressed (usually the next
      //        " "instruction is a jump to skip a code block).\n", x);
      return true;
    }
    case 0xE0A1: {
      int x = ((*instruction) & 0x0F00) >> 8;
      int key = chip8->emulation.V[x] & 0x000F;
      int SDL3_scancode = keymap[key];

      const bool *key_states = SDL_GetKeyboardState(NULL);
      if (!key_states[SDL3_scancode]) {
        chip8->emulation.program_counter += 2;
      }

      // printf(
      //     "EXA1: Skips the next instruction if the key stored in V[%d] "
      //     "(only consider the lowest nibble) is NOT pressed (usually the next
      //     " "instruction is a jump to skip a code block).\n", x);
      return true;
    }
    }
  }

  case 0xF000: {
    int x = ((*instruction) & 0x0F00) >> 8;
    int operation = (*instruction) & 0x00FF;

    switch (operation) {
    case 0x0007: {
      chip8->emulation.V[x] = chip8->emulation.delay_timer;
      // printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
      return true;
    }
    case 0x000A: {
      int x = ((*instruction) & 0x0F00) >> 8;

      if (key) {
        chip8->emulation.V[x] = (uint8_t)(*key);
        *key = 0;
      } else {
        chip8->emulation.program_counter -= 2;
      }

      // printf("FX0A: A key press is awaited, and then stored in V[%d] (%d) "
      //        "(blocking "
      //        "operation, all instruction halted until next key event, delay "
      //        "and sound timers should continue processing).\n",
      //        x, *key);
      return true;
    }
    case 0x0015: {
      chip8->emulation.delay_timer = chip8->emulation.V[x];
      // printf("0xFX15: Sets the value of the delay timer to V[%d]\n", x);
      return true;
    }
    case 0x0018: {
      chip8->emulation.sound_timer = chip8->emulation.V[x];
      // printf("0xFX18: Sets the value of the sound timer to V[%d]\n", x);
      return true;
    }
    case 0x001E: {
      chip8->emulation.I += chip8->emulation.V[x];
      // printf("0xFX07: Add V[%d] to I\n", x);
      return true;
    }
    // case 0x0029: {
    //   chip8->emulation.V[x] = chip8->emulation.delay_timer;
    //   printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
    //   return true;
    // }
    case 0x0033: {
      int hundreds = chip8->emulation.V[x] / 100;
      int tens = (chip8->emulation.V[x] / 10) % 10;
      int ones = (chip8->emulation.V[x]) % 10;

      chip8->emulation.memory[chip8->emulation.I] = hundreds;
      chip8->emulation.memory[(chip8->emulation.I) + 1] = tens;
      chip8->emulation.memory[(chip8->emulation.I) + 2] = ones;

      // printf("0xFX33: Stores the binary-coded decimal representation of
      // V[%d], "
      //        "with the hundreds digit in memory at location in I, the tens "
      //        "digit at location I+1, and the ones digit at location I+2.\n",
      //        x);
      return true;
    }
    case 0x0055: {
      for (int i = 0; i <= x; i++) {
        chip8->emulation.memory[(chip8->emulation.I) + i] =
            chip8->emulation.V[i];
      }

      // printf("0xFX55: Stores from V[0] to V[%d] (inclusive) in "
      //        "memory, starting at address I. The offset from I is increased
      //        by " "1 for each value written, but I itself is left
      //        unmodified\n", x);
      return true;
    }
    case 0x0065: {
      for (int i = 0; i <= x; i++) {
        chip8->emulation.V[i] =
            chip8->emulation.memory[(chip8->emulation.I) + i];
      }

      // printf("0xFX65: Fills from V[0] to V[%d] (inclusive) with values from "
      //        "memory, starting at address I. The offset from I is increased
      //        by " "1 for each value read, but I itself is left
      //        unmodified.\n", x);
      return true;
    }
      // case 0x0007: {
      //   chip8->emulation.V[x] = chip8->emulation.delay_timer;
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

Instruction fetch(Chip8 *chip8) {
  int memoryElementLength =
      sizeof(chip8->emulation.memory) / sizeof(chip8->emulation.memory[0]);

  bool isOutOfBounds =
      (chip8->emulation.program_counter >= memoryElementLength) ||
      (chip8->emulation.program_counter + 1 > memoryElementLength);

  if (isOutOfBounds) {
    fprintf(stderr, "program is attempting to reach beyond allocated memory "
                    "bounds: exited to prevent a segmentation fault");
    exit(1);
  }

  uint8_t byte1 = chip8->emulation.memory[chip8->emulation.program_counter];
  uint8_t byte2 =
      chip8->emulation.memory[(chip8->emulation.program_counter) + 1];

  Instruction instruction = byte1;
  instruction = (instruction << 8) | byte2;

  chip8->emulation.program_counter += 2;

  return instruction;
}

bool loadCartridge(char *filename, Chip8 *chip8) {

  FILE *pFile = fopen(filename, "rb"); // r for read, b for binary

  if (pFile == NULL) {
    fprintf(stderr, "could not read file `%s`\n", filename);
    return false;
  }

  size_t bytes_read =
      fread(chip8->emulation.memory + chip8->emulation.rom_start_index,
            sizeof(uint8_t),
            sizeof(chip8->emulation.memory) - chip8->emulation.rom_start_index,
            pFile);

  fclose(pFile);

  return true;
}

void update_timers(Chip8 *chip8) {
  if (chip8->emulation.delay_timer <= 0) {
    chip8->emulation.delay_timer = 60;
  } else {
    chip8->emulation.delay_timer -= 1;
  }
  printf("delay timer: %d\n", chip8->emulation.delay_timer);

  if (chip8->emulation.sound_timer <= 0) {
    chip8->emulation.sound_timer = 60;
  } else {
    chip8->emulation.sound_timer -= 1;
  }
  printf("audio timer: %d\n", chip8->emulation.sound_timer);
}

void initialize_interpretter(Chip8 *chip8) {
  (chip8->emulation.delay_timer) = 60;
  (chip8->emulation.sound_timer) = 60;
  (chip8->emulation.stack_pointer) = &(chip8->emulation.stack[0]);

  (chip8->emulation.rom_start_index) = (uint16_t)0x200;
  (chip8->emulation.program_counter) = chip8->emulation.rom_start_index;

  (chip8->machine.screen_height) = 32;
  (chip8->machine.screen_width) = 64;

  Color off_color = {.red = 0, .green = 0, .blue = 0};      // black
  Color on_color = {.red = 255, .green = 255, .blue = 255}; // white
  (chip8->machine.off_color) = off_color;
  (chip8->machine.on_color) = on_color;

  (chip8->machine.fps) = 60;
  (chip8->machine.delta_time) = 1.0f / chip8->machine.fps;
}

bool initialize_SDL_context(char *title, char *version, char *identifier,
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
      title, chip8->machine.screen_width * scale_multiplier,
      chip8->machine.screen_height * scale_multiplier, SDL_WINDOW_RESIZABLE);
  if (window == NULL) {
    return false;
  }

  *renderer = SDL_CreateRenderer(*window, NULL);
  if (renderer == NULL) {
    return false;
  }

  SDL_SetRenderLogicalPresentation(*renderer, chip8->machine.screen_width,
                                   chip8->machine.screen_height,
                                   SDL_LOGICAL_PRESENTATION_STRETCH);

  return true;
}

int main(int argc, char *argv[]) {
  char panic_message_buffer[256];

  if (argc != 2) {
    snprintf(
        panic_message_buffer, sizeof(panic_message_buffer),
        "Usage: %s <file.c8> OR %s <file.8o>\n",
        // The calling of the binary itself is considered the first argument
        argv[0], argv[0]);
    panic(panic_message_buffer);
  }

  Chip8 chip8 = {0};
  initialize_interpretter(&chip8);

  bool ok = loadCartridge(argv[1], &chip8);
  if (!ok) {
    snprintf(panic_message_buffer, sizeof(panic_message_buffer),
             "failed to load program %s\n", argv[0]);
    panic(panic_message_buffer);
  }

  SDL_Window *window;
  SDL_Renderer *renderer;
  ok = initialize_SDL_context("Baby! Chip-8 Interpretter", "1.0-SNAPSHOT",
                              "me.nktg.baby", &chip8, &window, &renderer);
  if (!ok) {
    panic(SDL_GetError());
  }

  bool running = true;
  while (running) {
    int key = 0;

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

    Instruction instruction = fetch(&chip8);
    printf("instruction: %04X", instruction);
    printf("\nprogram counter: %d\n", chip8.emulation.program_counter);

    ok = decodeAndExecute(&instruction, &renderer, &chip8, &key);
    if (!ok) {
      snprintf(panic_message_buffer, sizeof(panic_message_buffer),
               "failed to decode and execute instruction %d", instruction);
      panic(panic_message_buffer);
    }

    SDL_RenderPresent(renderer);

    SDL_Delay(chip8.machine.delta_time * 1000);

    update_timers(&chip8);
  }

  SDL_Quit();
  return 0;
}
