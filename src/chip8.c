#include "chip8.h"
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <stdint.h>
#include <stdio.h>

const uint8_t SCREEN_WIDTH_PIXELS = 64;
const uint8_t SCREEN_HEIGHT_PIXELS = 32;

const SDL_Scancode Keymap[16] = {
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

void RenderDisplayBuffer(Chip8 *chip8, SDL_Renderer **renderer) {
  for (int row = 0; row < chip8->machine.screen.height_px; row++) {
    for (int pixel = 0; pixel < chip8->machine.screen.width_px; pixel++) {
      unsigned bit = (chip8->machine.screen.width_px - 1) - pixel;
      bool on = (chip8->emulation.displayBufferRows[row] >> bit) & 1;

      Color drawColor =
          on ? chip8->machine.screen.on_color : chip8->machine.screen.off_color;

      SDL_SetRenderDrawColor(*renderer, drawColor.red, drawColor.green,
                             drawColor.blue, 1);
      SDL_RenderPoint(*renderer, pixel, row);
    }
  }
}

bool LoadCartridge(char *filename, Chip8 *chip8) {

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

  printf("Loaded program %s (%d bytes)\n", filename, (int)bytes_read);

  fclose(pFile);

  return true;
}

void UpdateTimers(Chip8 *chip8) {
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

void InitializeInterpretter(Chip8 *chip8) {
  (chip8->emulation.delay_timer) = 60;
  (chip8->emulation.sound_timer) = 60;
  (chip8->emulation.stack_pointer) = &(chip8->emulation.stack[0]);

  (chip8->emulation.rom_start_index) = (uint16_t)0x200;
  (chip8->emulation.program_counter) = chip8->emulation.rom_start_index;

  (chip8->machine.screen.height_px) = 32;
  (chip8->machine.screen.width_px) = 64;

  Color off_color = {.red = 0, .green = 0, .blue = 0};      // black
  Color on_color = {.red = 255, .green = 255, .blue = 255}; // white
  (chip8->machine.screen.off_color) = off_color;
  (chip8->machine.screen.on_color) = on_color;

  (chip8->machine.fps) = 60;
  (chip8->machine.delta_time) = 1.0f / chip8->machine.fps;

  chip8->emulation.screenRerenderDue = false;
}
