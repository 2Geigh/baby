#ifndef INSTRUCTIONS_H // this check is to prevent this header file's contents
                       // from being imported into `main.c`` more than once
#define INSTRUCTIONS_H

#include "instructions.h"
#include "chip8.h"
#include "helpers.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_tray.h>
#include <bits/time.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

void clearScreen(Chip8 *chip8, bool DEBUG_PRINTING) {
  for (int i = 0; i < chip8->machine.screen.height_px; i++) {
    chip8->emulation.displayBufferRows[i] = 0;
  }
  if (DEBUG_PRINTING) {
    (void)printf("0x00E0: Clear screen\n");
  }
  chip8->emulation.screenRerenderDue = true;
}

void returnFromSubroutine(Chip8 *chip8, bool DEBUG_PRINTING) {
  if (DEBUG_PRINTING) {
    (void)printf("0x00E0: return from subroutine\n");
  }

  // pop
  chip8->emulation.program_counter = *(chip8->emulation.stack_pointer);
  *(chip8->emulation.stack_pointer) = 0;

  // decrement
  chip8->emulation.stack_pointer -= 1;
}

void jumpToAddressNNN(const Instruction *instruction, Chip8 *chip8,
                      const bool DEBUG_PRINTING) {
  int destination_address = (*instruction) & 0x0FFF;

  chip8->emulation.program_counter = destination_address;

  if (DEBUG_PRINTING) {
    (void)printf("0x1NNN: jump to address %d\n", destination_address);
  }
}

void callSubroutineAtNNN(const Instruction *instruction, Chip8 *chip8,
                         const bool DEBUG_PRINTING) {
  bool stackOverflow =
      chip8->emulation.stack_pointer + 1 > &(chip8->emulation.stack[0]) + 15;

  if (stackOverflow) {
    (void)Panic("stack oveflow");
  }

  *(chip8->emulation.stack_pointer + 1) = chip8->emulation.program_counter;
  chip8->emulation.stack_pointer += 1;

  chip8->emulation.program_counter = (*instruction) & 0x0FFF;

  if (DEBUG_PRINTING) {
    (void)printf("0x2NNN: call a subroutine at address %d\n",
                 chip8->emulation.program_counter);
  }
}

void skipNextInstIf_VX_Equals_NN(const Instruction *instruction, Chip8 *chip8,
                                 const bool DEBUG_PRINTING) {
  int i = ((*instruction) & 0x0F00) >> 8;
  int NN = (*instruction) & 0x00FF;

  if (chip8->emulation.V[i] == NN) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf("0x3XNN: Skips the next instruction if V[%d] (%d) equals %d\n",
                 i, chip8->emulation.V[i], NN);
  }
}

void skipNextInstIf_VX_NotEquals_NN(const Instruction *instruction,
                                    Chip8 *chip8, const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int NN = (*instruction) & 0x00FF;

  if (chip8->emulation.V[x] != NN) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf("0x9XNN: Skips the next instruction if V[%d] (%d) != %d\n", x,
                 chip8->emulation.V[x], NN);
  }
}

void skipNextInstIf_VX_Equals_VY(const Instruction *instruction, Chip8 *chip8,
                                 const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int y = ((*instruction) & 0x00F0) >> 4;

  if (chip8->emulation.V[x] == chip8->emulation.V[y]) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf(
        "0x5XY0: Skips the next instruction if V[%d] (%d) equals V[%d] "
        "(%d)\n",
        x, chip8->emulation.V[x], chip8->emulation.V[y], y);
  }
}

void skipNextInstIf_VX_NotEquals_VY(const Instruction *instruction,
                                    Chip8 *chip8, const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int y = ((*instruction) & 0x00F0) >> 4;

  if (chip8->emulation.V[x] != chip8->emulation.V[y]) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf("0x5XY0: Skips the next instruction if V[%d] (%d) != V[%d] "
                 "(%d)\n",
                 x, chip8->emulation.V[x], chip8->emulation.V[y], y);
  }
}

void drawSpriteAtXY(const Instruction *instruction, Chip8 *chip8,
                    const bool DEBUG_PRINTING) {
  typedef struct {
    Bitset rowToDraw;
    uint8_t height;
    uint8_t x;
    uint8_t y;
  } Sprite;

  Sprite sprite = {
      .height = (uint8_t)((*instruction) & 0x000F),
      .x = chip8->emulation.V[(*instruction & 0x0F00) >> 8],
      .y = chip8->emulation.V[(*instruction & 0x00F0) >> 4],
      .rowToDraw.nbits = sizeof(chip8->emulation.memory[0]) * CHAR_BIT,
  };

  if (sprite.x >= chip8->machine.screen.width_px) {
    sprite.x -= chip8->machine.screen.width_px;
  }
  if (sprite.y >= chip8->machine.screen.height_px) {
    sprite.y -= chip8->machine.screen.height_px;
  }

  bool collision = false;

  for (int row = 0; row < sprite.height; row++) {
    sprite.rowToDraw.data = chip8->emulation.memory[chip8->emulation.I + row];

    for (int pixel = 0; pixel < (int)(sprite.rowToDraw.nbits); pixel++) {
      unsigned bit = (sprite.rowToDraw.nbits - 1) - pixel;
      uint64_t pixelToDraw = (sprite.rowToDraw.data >> bit) & 1;

      // TODO: Clarify these two lines with LLM
      int screenX = (sprite.x + pixel) % chip8->machine.screen.width_px;
      int screenY = (sprite.y + row) % chip8->machine.screen.height_px;

      bit = chip8->machine.screen.width_px - 1 - screenX;

      typedef _BitInt(128) DisplayRow;
      DisplayRow mask = (unsigned _BitInt(128))1 << bit;
      DisplayRow *displayRow = &chip8->emulation.displayBufferRows[screenY];

      bool pixelAlreadyDrawn = (*displayRow & mask) != 0;

      if (pixelToDraw) {
        *displayRow ^= mask;
      }

      if (pixelToDraw && pixelAlreadyDrawn) {
        collision = true;
      }

      // if (pixelToDraw && DEBUG_PRINTING) {
      //   (void)printf("%04X I=%03X Vx=%d Vy=%d row=%d sprite=%d "
      //                "p=%d bit=%d screen=(%d,%d)\n",
      //                *instruction, chip8->emulation.I, sprite.x, sprite.y,
      //                row, (int)sprite.rowToDraw.data, pixel,
      //                (int)(pixelToDraw), sprite.x + pixel, sprite.y + row);
      // }
    }
  }

  if (collision) {
    chip8->emulation.V[15] = 1;
  } else {
    chip8->emulation.V[15] = 0;
  }

  chip8->emulation.screenRerenderDue = true;

  if (DEBUG_PRINTING) {
    (void)printf("0xDXYN: draw sprite at coordinate (V[%d] = %d, V[%d] = %d) "
                 "that's %d pixels tall\n",
                 *instruction & 0x0F00, sprite.x, *instruction & 0x00F0,
                 sprite.y, sprite.height);
  }
}

void skipIfKeyIsPressed(const Instruction *instruction, Chip8 *chip8,
                        const SDL_Scancode keymap[16],
                        const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int key = chip8->emulation.V[x] & 0x000F;
  int SDL3_scancode = keymap[key];

  const bool *key_states = SDL_GetKeyboardState(NULL);
  if (key_states[SDL3_scancode]) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf(
        "EX9E: Skips the next instruction if the key stored in V[%d] "
        "(only consider the lowest nibble) is pressed (usually the next "
        "instruction is a jump to skip a code block).\n",
        x);
  }
}

void skipIfKeyIsNotPressed(const Instruction *instruction, Chip8 *chip8,
                           const SDL_Scancode keymap[16],
                           const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int key = chip8->emulation.V[x] & 0x000F;
  int SDL3_scancode = keymap[key];

  const bool *key_states = SDL_GetKeyboardState(NULL);
  if (!key_states[SDL3_scancode]) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    (void)printf(
        "EXA1: Skips the next instruction if the key stored in V[%d] (only "
        "consider the lowest nibble) is NOT pressed (usually the next "
        "instruction is a jump to skip a code block).\n ",
        x);
  }
}

void storeNN_In_VX(const Instruction *instruction, Chip8 *chip8,
                   const bool DEBUG_PRINTING) {
  int i = ((*instruction) & 0x0F00) >> 8;
  int value = (*instruction) & 0x00FF;

  chip8->emulation.V[i] = value;

  if (DEBUG_PRINTING) {
    (void)printf("0x6XNN: set V[%d] = %d\n", i, value);
  }
}

bool registerArithmetic(const Instruction *instruction, Chip8 *chip8,
                        const bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int y = ((*instruction) & 0x00F0) >> 4;
  int operation = (*instruction) & 0xF00F;

  switch (operation) {
  case 0x8000:
    chip8->emulation.V[x] = chip8->emulation.V[y];
    if (DEBUG_PRINTING) {
      (void)printf("0x8XY0: set V[%d] = V[%d]\n", x, y);
    }
    return true;

  case 0x8001:
    chip8->emulation.V[x] |= chip8->emulation.V[y];
    // chip8->emulation.V[0xF] = 0; // Added for legacy CHIP-8 compatibilty
    if (DEBUG_PRINTING) {
      (void)printf("0x8XY1: set V[%d] |= V[%d]\n", x, y);
    }
    return true;

  case 0x8002:
    chip8->emulation.V[x] &= chip8->emulation.V[y];
    // chip8->emulation.V[0xF] = 0; // Added for legacy CHIP-8 compatibilty
    if (DEBUG_PRINTING) {
      (void)printf("0x8XY2: set V[%d] &= V[%d]\n", x, y);
    }
    return true;

  case 0x8003:
    chip8->emulation.V[x] ^= chip8->emulation.V[y];
    if (DEBUG_PRINTING) {
      (void)printf("0x8XY3: set V[%d] ^= V[%d]\n", x, y);
    }
    return true;

  case 0x8004: {
    bool overflow = chip8->emulation.V[x] + chip8->emulation.V[y] > 0xFF;
    chip8->emulation.V[x] += chip8->emulation.V[y];

    if (overflow) {
      chip8->emulation.V[15] = 1;
    } else {
      chip8->emulation.V[15] = 0;
    }

    if (DEBUG_PRINTING) {
      (void)printf("0x8XY4: set V[%d] += V[%d]\n", x, y);
    }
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

    if (DEBUG_PRINTING) {
      (void)printf("0x8XY5: set V[%d] -= V[%d]\n", x, y);
    }
    return true;
  }

  case 0x8006: {
    uint8_t value = chip8->emulation.V[x];
    uint8_t shifted_out = value & 1;

    chip8->emulation.V[x] = value >> 1;
    chip8->emulation.V[15] = shifted_out;

    if (DEBUG_PRINTING) {
      (void)printf("0x8XY6: set V[%d] >>= V[%d]\n", x, y);
    }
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

    if (DEBUG_PRINTING) {
      (void)printf("0x8XY7: set V[%d] = V[%d] - V[%d]\n", x, y, x);
    }
    return true;
  }

  case 0x800E: {
    uint8_t value = chip8->emulation.V[x];
    uint8_t shifted_out = (value >> 7) & 1;

    chip8->emulation.V[x] = (uint8_t)(value << 1);
    chip8->emulation.V[15] = shifted_out;

    if (DEBUG_PRINTING) {
      (void)printf("0x8XYE: set V[%d] <<= 1\n", x);
    }
    return true;
  }

  default:
    return false;
  }
}

void skipNextInstIf_VX_NotEqualsYY(Instruction *instruction, Chip8 *chip8,
                                   bool DEBUG_PRINTING) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int y = ((*instruction) & 0x00F0) >> 4;

  if (chip8->emulation.V[x] != chip8->emulation.V[y]) {
    chip8->emulation.program_counter += 2;
  }

  if (DEBUG_PRINTING) {
    printf("0x9XY0: Skips the next instruction if V[%d] (%d) does not equal "
           "V[%d] (%d)\n",
           x, chip8->emulation.V[x], chip8->emulation.V[y], y);
  }
}

void add_NN_To_VX(const Instruction *instruction, Chip8 *chip8,
                  const bool DEBUG_PRINTING) {
  int i = ((*instruction) >> 8) & 0x000F;
  int NN = (*instruction) & 0x00FF;

  chip8->emulation.V[i] += NN;

  if (DEBUG_PRINTING) {
    printf("Add %d to V[%d] (carry flag is not changed)\n", NN, i);
  }
}

bool miscellaneousOperations(const Instruction *instruction, Chip8 *chip8,
                             const bool DEBUG_PRINTING, int *key) {
  int x = ((*instruction) & 0x0F00) >> 8;
  int operation = (*instruction) & 0xF0FF;

  switch (operation) {

  case 0xF007:
    chip8->emulation.V[x] = chip8->emulation.delay_timer;
    if (DEBUG_PRINTING) {
      printf("0xFX07: Set V[%d] to the value of the delay timer\n", x);
    }
    return true;

  case 0xF00A:
    if (DEBUG_PRINTING) {
      printf("FX0A: A key press is awaited, and then stored in V[%d] (%d) "
             "(blocking operation, all instruction halted until next key "
             "event, delay and sound timers should continue processing).\n",
             x, *key);
    }
    if (key) {
      chip8->emulation.V[x] = (uint8_t)(*key);
      *key = 0;
    } else {
      chip8->emulation.program_counter -= 2;
    }
    return true;

  case 0xF015:
    chip8->emulation.delay_timer = chip8->emulation.V[x];
    if (DEBUG_PRINTING) {
      printf("0xFX15: Sets the value of the delay timer to V[%d]\n", x);
    }
    return true;

  case 0xF018:
    chip8->emulation.sound_timer = chip8->emulation.V[x];
    if (DEBUG_PRINTING) {
      printf("0xFX18: Sets the value of the sound timer to V[%d]\n", x);
    }
    return true;

  case 0xF01E:
    chip8->emulation.I += chip8->emulation.V[x];
    if (DEBUG_PRINTING) {
      printf("0xFX07: Add V[%d] to I\n", x);
    }
    return true;

  case 0xF029:
    chip8->emulation.V[x] = chip8->emulation.delay_timer;
    if (DEBUG_PRINTING) {
      (void)printf("0xFX29: Set V[%d] to the value of the delay timer\n", x);
    }
    return true;

  case 0xF033:
    if (DEBUG_PRINTING) {
      (void)printf(
          "0xFX33: Stores the binary-coded decimal representation of V[% "
          "d], with the hundreds digit in memory at location in I, the tens "
          "digit at location I+1, and the ones digit at location I+2.\n",
          x);
    }

    int hundreds = chip8->emulation.V[x] / 100;
    int tens = (chip8->emulation.V[x] / 10) % 10;
    int ones = (chip8->emulation.V[x]) % 10;

    chip8->emulation.memory[chip8->emulation.I] = hundreds;
    chip8->emulation.memory[(chip8->emulation.I) + 1] = tens;
    chip8->emulation.memory[(chip8->emulation.I) + 2] = ones;
    return true;

  case 0xF055:
    for (int i = 0; i <= x; i++) {
      chip8->emulation.memory[(chip8->emulation.I) + i] = chip8->emulation.V[i];
    }
    if (DEBUG_PRINTING) {
      (void)printf(
          "0xFX55: Stores from V[0] to V[%d] (inclusive) in memory, "
          "starting at address I. The offset from I is increased by "
          "1 for each value written, but I itself is left unmodified\n",
          x);
    }
    return true;

  case 0xF065:
    for (int i = 0; i <= x; i++) {
      chip8->emulation.V[i] = chip8->emulation.memory[(chip8->emulation.I) + i];
    }
    if (DEBUG_PRINTING) {
      (void)printf(
          "0xFX65: Fills from V[0] to V[%d] (inclusive) with values from "
          "memory, starting at address I. The offset from I is increased "
          "by 1 "
          "for each value read, but I itself is left unmodified.\n",
          x);
    }
    return true;

  default:
    return false;
  }
}

bool checkKeyInput(const Instruction *instruction, Chip8 *chip8,
                   const SDL_Scancode keymap[16], const bool DEBUG_PRINTING) {
  switch ((*instruction) & 0xF0FF) {

  case 0xE09E:
    (void)skipIfKeyIsPressed(instruction, chip8, keymap, DEBUG_PRINTING);
    return true;

  case 0xE0A1:
    (void)skipIfKeyIsNotPressed(instruction, chip8, keymap, DEBUG_PRINTING);
    return true;

  default:
    return false;
  }
}

void jumpToAddressNNN_Plus_V0(const Instruction *instruction, Chip8 *chip8,
                              const bool DEBUG_PRINTING) {
  int NNN = (*instruction) & 0x0FFF;

  chip8->emulation.program_counter = chip8->emulation.V[0] + NNN;

  if (DEBUG_PRINTING) {
    (void)printf("0xBNNN: Set PC = V[0] (%d) + NNN (%d)", chip8->emulation.V[0],
                 NNN);
  }
}

void randomize_VX(const Instruction *instruction, Chip8 *chip8,
                  const bool DEBUG_PRINTING) {
  int X = (*instruction) & 0x0F00 >> 8;
  int NN = (*instruction) & 0x00FF;

  chip8->emulation.V[X] = rand() * 255;

  if (DEBUG_PRINTING) {
    (void)printf("0xCXNN: Set V[%d] to the result of a bitwise-and operation "
                 "on a random number (Typically: 0 to 255) and %d.)\n",
                 X, NN);
  }
}

void switchToHighRes(Chip8 *chip8, SDL_Renderer **renderer,
                     bool DEBUG_PRINTING) {
  chip8->machine.screen.height_px = SCREEN_DIMENSIONS.High.height_px;
  chip8->machine.screen.width_px = SCREEN_DIMENSIONS.High.width_px;

  if (!SDL_SetRenderLogicalPresentation(
          *renderer, chip8->machine.screen.width_px,
          chip8->machine.screen.height_px, SDL_LOGICAL_PRESENTATION_STRETCH)) {
    Panic(SDL_GetError());
  }

  clearScreen(chip8, DEBUG_PRINTING);

  if (DEBUG_PRINTING) {
    (void)printf("0x00FF: enable 128x64 graphics mode\n");
  }
}

void scrollScreenDown(const Instruction *instruction, Chip8 *chip8,
                      bool DEBUG_PRINTING) {
  int N = (*instruction) & 0x000F;

  _BitInt(128) newBufferRows[64] = {0};

  for (int r = 0; r < (chip8->machine.screen.height_px - N); r++) {
    newBufferRows[N + r] = chip8->emulation.displayBufferRows[r];
  }

  for (int r = 0; r < SCREEN_DIMENSIONS.High.height_px; r++) {
    chip8->emulation.displayBufferRows[r] = newBufferRows[r];
  }

  chip8->emulation.screenRerenderDue = true;

  if (DEBUG_PRINTING) {
    (void)printf("0%04X: scroll screen down by %d pixels\n", *instruction, N);
  }
}

void scrollScreenRight(Chip8 *chip8, bool DEBUG_PRINTING) {

  for (int r = 0; r < SCREEN_DIMENSIONS.High.height_px; r++) {
    chip8->emulation.displayBufferRows[r] >>= 4;
  }

  chip8->emulation.screenRerenderDue = true;

  if (DEBUG_PRINTING) {
    (void)printf("00FB: scroll screen right by 4 pixels\n");
  }
}

void scrollScreenLeft(Chip8 *chip8, bool DEBUG_PRINTING) {

  for (int r = 0; r < SCREEN_DIMENSIONS.High.height_px; r++) {
    chip8->emulation.displayBufferRows[r] <<= 4;
  }

  if (DEBUG_PRINTING) {
    (void)printf("00FC: scroll screen left by 4 pixels\n");
  }
}

void switchToLowRes(Chip8 *chip8, SDL_Renderer **renderer,
                    bool DEBUG_PRINTING) {
  chip8->machine.screen.height_px = SCREEN_DIMENSIONS.Low.height_px;
  chip8->machine.screen.width_px = SCREEN_DIMENSIONS.Low.width_px;

  if (!SDL_SetRenderLogicalPresentation(
          *renderer, chip8->machine.screen.width_px,
          chip8->machine.screen.height_px, SDL_LOGICAL_PRESENTATION_STRETCH)) {
    Panic(SDL_GetError());
  }

  clearScreen(chip8, DEBUG_PRINTING);

  chip8->emulation.screenRerenderDue = true;

  if (DEBUG_PRINTING) {
    (void)printf("0x00FF: enable 64x32 graphics mode\n");
  }
}

bool DecodeAndExecute(const Instruction *instruction, Chip8 *chip8, int *key,
                      const SDL_Scancode keymap[16], SDL_Renderer **renderer,
                      const bool DEBUG_PRINTING) {

  switch (*instruction) {

  case 0x00E0:
    (void)clearScreen(chip8, DEBUG_PRINTING);
    return true;

  case 0x00EE:
    (void)returnFromSubroutine(chip8, DEBUG_PRINTING);
    return true;

  case 0x00FB:
    (void)scrollScreenRight(chip8, DEBUG_PRINTING);
    return true;

  case 0x00FC:
    (void)scrollScreenLeft(chip8, DEBUG_PRINTING);

  case 0x00FF:
    (void)switchToHighRes(chip8, renderer, DEBUG_PRINTING);
    return true;

  case 0x00FE:
    (void)switchToLowRes(chip8, renderer, DEBUG_PRINTING);
    return true;
  }

  // First nibble
  switch (*instruction & 0xF000) {
  case 0x0000:
    (void)scrollScreenDown(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x1000:
    (void)jumpToAddressNNN(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x2000:
    (void)callSubroutineAtNNN(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x3000:
    (void)skipNextInstIf_VX_Equals_NN(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x4000:
    (void)skipNextInstIf_VX_NotEquals_NN(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x5000:
    (void)skipNextInstIf_VX_Equals_VY(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x6000:
    (void)storeNN_In_VX(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x7000:
    (void)add_NN_To_VX(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0x8000:
    if (registerArithmetic(instruction, chip8, DEBUG_PRINTING)) {
      return true;
    }

  case 0x9000:
    (void)skipNextInstIf_VX_NotEquals_VY(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0xA000:
    chip8->emulation.I = *instruction & 0x0FFF;
    if (DEBUG_PRINTING) {
      printf("0xANNN: set I = %d\n", chip8->emulation.I);
    }
    return true;

  case 0xB000:
    (void)jumpToAddressNNN_Plus_V0(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0xC000:
    (void)randomize_VX(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0xD000:
    (void)drawSpriteAtXY(instruction, chip8, DEBUG_PRINTING);
    return true;

  case 0xE000:
    if (checkKeyInput(instruction, chip8, keymap, DEBUG_PRINTING)) {
      return true;
    }

  case 0xF000:
    if (miscellaneousOperations(instruction, chip8, DEBUG_PRINTING, key)) {
      return true;
    }

  default:
    return false;
  }
}

Instruction Fetch(Chip8 *chip8, struct timespec *previousTime) {
  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
    (void)Panic("Get current time failed");
  }

  struct timespec ellapsed = {
      .tv_sec = now.tv_sec - previousTime->tv_sec,
      .tv_nsec = now.tv_nsec - previousTime->tv_nsec,
  };

  unsigned long clockPeriod_ns = (1.0f / chip8->machine.clock_rate_Hz) * 1e9;

  unsigned long timeToWait_ns =
      clockPeriod_ns - (ellapsed.tv_nsec + (ellapsed.tv_sec * 1e9));

  if (timeToWait_ns > 0) {
    (void)SDL_DelayPrecise(timeToWait_ns);
  }

  int memoryElementLength =
      sizeof(chip8->emulation.memory) / sizeof(chip8->emulation.memory[0]);

  bool isOutOfBounds =
      (chip8->emulation.program_counter >= memoryElementLength) ||
      (chip8->emulation.program_counter + 1 > memoryElementLength);

  if (isOutOfBounds) {
    (void)fprintf(stderr,
                  "program is attempting to reach beyond allocated memory "
                  "bounds: exited to prevent a segmentation fault");
    (void)exit(1);
  }

  uint8_t byte1 = chip8->emulation.memory[chip8->emulation.program_counter];
  uint8_t byte2 =
      chip8->emulation.memory[(chip8->emulation.program_counter) + 1];

  Instruction instruction = byte1;
  instruction = (instruction << 8) | byte2;

  chip8->emulation.program_counter += 2;

  *previousTime = now;

  return instruction;
}

#endif
