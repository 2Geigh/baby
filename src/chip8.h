#define _POSIX_C_SOURCE                                                        \
  199309L // POSIX 1993.1b to get access to monotonic clock functions

#ifndef CHIP8_H
#define CHIP8_H

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <stdint.h>
#include <time.h>

const typedef struct {
  const uint8_t height_px;
  const uint8_t width_px;
} dimensions_px;

const typedef struct {
  const dimensions_px High;
  const dimensions_px Low;
} dimensionsOptions;

extern const dimensionsOptions SCREEN_DIMENSIONS;

extern const SDL_Scancode Keymap[16];

typedef struct {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
} Color;

typedef uint16_t Instruction;

typedef struct screen {
  Color off_color;
  Color on_color;
  uint8_t height_px;
  uint8_t width_px;
} screen;

typedef struct {
  float sample_rate_Hz;
  float frequency_Hz;
} audioSynthesizer;

typedef struct hardware {
  audioSynthesizer audioSynthesizer;
  int clock_rate_Hz;
  screen screen;
} hardware;

typedef struct software {
  // 128px wide / (8 pixels / 1 byte) * 64 rows = 256 bytes;
  _BitInt(128) displayBufferRows[64];

  // each level stores the address that the CPU should return when finished with
  // a subroutine
  uint16_t stack[16];

  // Index register: stores a memory address
  // You should only use the last 12 bits of this field,
  // as C has no uint12_t type
  uint16_t I;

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

  bool screenRerenderDue;

} software;

typedef struct Chip8 {
  software emulation;
  hardware machine;
} Chip8;

bool LoadCartridge(char *filename, Chip8 *chip8, bool DEBUG_PRINTING);

void InitializeInterpretter(Chip8 *chip8);

void RenderDisplayBuffer(Chip8 *chip8, SDL_Renderer **renderer);

void DecrementTimers(Chip8 *chip8, struct timespec *previousTime,
                     SDL_AudioStream **audioStream, bool DEBUG_PRINTING);

#endif
