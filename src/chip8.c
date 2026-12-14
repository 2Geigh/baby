#define _POSIX_C_SOURCE                                                        \
  199309L // POSIX 1993.1b to get access to monotonic clock functions

#include "chip8.h"
#include "helpers.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <time.h>

const dimensionsOptions SCREEN_DIMENSIONS = {
    .Low =
        {
            .width_px = 64,
            .height_px = 32,
        },
    .High =
        {
            .width_px = 128,
            .height_px = 64,
        },
};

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
                             drawColor.blue, 255);
      SDL_RenderPoint(*renderer, pixel, row);
    }
  }
}

bool LoadCartridge(char *filename, Chip8 *chip8, bool DEBUG_PRINTING) {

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

  if (DEBUG_PRINTING) {
    printf("Loaded program %s (%d bytes)\n", filename, (int)bytes_read);
  }

  fclose(pFile);
  struct timespec startTime_PC;
  if (clock_gettime(CLOCK_MONOTONIC, &startTime_PC) != 0) {
    Panic("Get current time failed");
  }

  return true;
}

void InitializeInterpretter(Chip8 *chip8) {
  (chip8->emulation.delay_timer) = 0;
  (chip8->emulation.sound_timer) = 0;
  (chip8->emulation.stack_pointer) = &(chip8->emulation.stack[0]);

  (chip8->emulation.rom_start_index) = (uint16_t)0x200;
  (chip8->emulation.program_counter) = chip8->emulation.rom_start_index;

  (chip8->machine.screen.height_px) = SCREEN_DIMENSIONS.Low.height_px;
  (chip8->machine.screen.width_px) = SCREEN_DIMENSIONS.Low.width_px;

  Color off_color = {.red = 0, .green = 0, .blue = 0};      // black
  Color on_color = {.red = 255, .green = 255, .blue = 255}; // white
  (chip8->machine.screen.off_color) = off_color;
  (chip8->machine.screen.on_color) = on_color;

  (chip8->machine.clock_rate_Hz) = 1e6;

  chip8->machine.audioSynthesizer.sample_rate_Hz = 48000.0f;
  chip8->machine.audioSynthesizer.frequency_Hz = 880.0f; // ~A5

  chip8->emulation.screenRerenderDue = false;
}

bool playSound(SDL_AudioStream **audioStream, int sampleRate, float frequency,
               float seconds) {

  const int sampleCount = (int)(sampleRate * seconds);
  float samples[sampleCount];

  for (int i = 0; i < sampleCount; ++i) {
    float t = (float)i / sampleRate;
    samples[i] = sinf(2.0f * SDL_PI_F * frequency * t) * 0.2f;
  }

  return SDL_PutAudioStreamData(*audioStream, samples,
                                sampleCount * (int)sizeof(float));
}

void DecrementTimers(Chip8 *chip8, struct timespec *previousTime,
                     SDL_AudioStream **audioStream, bool DEBUG_PRINTING) {

  struct timespec now;
  if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
    Panic("Could not get current time");
  };

  struct timespec ellapsed = {
      .tv_sec = (now.tv_sec - previousTime->tv_sec),
      .tv_nsec = (now.tv_nsec - previousTime->tv_nsec),
  };
  unsigned long ellapsed_ns = ellapsed.tv_nsec + (ellapsed.tv_sec * 1e9);

  int timer_decrement_rate_Hz = 60;
  double timer_period_ns = (1.0f / timer_decrement_rate_Hz) * 1e9;

  unsigned long amount_to_decrement_s =
      ((ellapsed_ns * 1e9) / (timer_period_ns * 1e9));
  bool isReadyToDecrement = timer_period_ns < ellapsed_ns;

  if (DEBUG_PRINTING) {
    printf("delay_timer: %d\n", chip8->emulation.delay_timer);
    printf("sound_timer: %d\n", chip8->emulation.sound_timer);
  }

  if (!isReadyToDecrement) {
    return;
  }

  if (chip8->emulation.sound_timer > 0) {
    SDL_ResumeAudioStreamDevice(*audioStream);

    if (!playSound(
            audioStream, (int)chip8->machine.audioSynthesizer.sample_rate_Hz,
            chip8->machine.audioSynthesizer.frequency_Hz, 1.0f / 60.0f)) {
      Panic(SDL_GetError());
    }
  } else {
    SDL_PauseAudioStreamDevice(*audioStream);
  }

  isReadyToDecrement = amount_to_decrement_s >= chip8->emulation.delay_timer;
  if (isReadyToDecrement) {
    chip8->emulation.delay_timer = 0;
  } else {
    chip8->emulation.delay_timer -= amount_to_decrement_s;
  }

  isReadyToDecrement = amount_to_decrement_s >= chip8->emulation.sound_timer;
  if (isReadyToDecrement) {
    chip8->emulation.sound_timer = 0;
  } else {
    chip8->emulation.sound_timer -= amount_to_decrement_s;
  }

  *previousTime = now;
}
