#ifndef HELPERS_H
#define HELPERS_H

#include "chip8.h"
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <stdlib.h>

void Panic(const char *message) {
  SDL_Log("%s", message);
  abort();
}

bool initializeAudio(SDL_AudioSpec *audioSpec, SDL_AudioStream **stream,
                     Chip8 *chip8) {
  audioSpec->channels = 1;
  audioSpec->format = SDL_AUDIO_F32;
  audioSpec->freq = (int)chip8->machine.audioSynthesizer.sample_rate_Hz;

  *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                      audioSpec, NULL, NULL);
  if (!(*stream)) {
    SDL_Log("Couldn't create audio stream: %s", SDL_GetError());
    return false;
  }

  // SDL_OpenAudioDeviceStream starts the device paused.
  (void)SDL_ResumeAudioStreamDevice(*stream);

  return true;
}

bool initializeGraphics(SDL_Window **window, Chip8 *chip8,
                        SDL_Renderer **renderer, char *title) {
  int scale_multiplier = 15;
  *window = SDL_CreateWindow(
      title, chip8->machine.screen.width_px * scale_multiplier,
      chip8->machine.screen.height_px * scale_multiplier, SDL_WINDOW_RESIZABLE);
  if (*window == NULL) {
    return false;
  }

  *renderer = SDL_CreateRenderer(*window, NULL);
  if (renderer == NULL) {
    return false;
  }
  if (*renderer == NULL) {
    return false;
  }

  if (!SDL_SetRenderLogicalPresentation(
          *renderer, chip8->machine.screen.width_px,
          chip8->machine.screen.height_px, SDL_LOGICAL_PRESENTATION_STRETCH)) {
    return false;
  }

  if (!SDL_SetRenderDrawColor(*renderer, chip8->machine.screen.off_color.red,
                              chip8->machine.screen.off_color.green,
                              chip8->machine.screen.off_color.blue, 1)) {
    return false;
  }

  if (!SDL_RenderClear(*renderer)) {
    return false;
  }

  return true;
}

bool Initialize_SDL_context(char *title, char *version, char *identifier,
                            Chip8 *chip8, SDL_Window **window,
                            SDL_Renderer **renderer, SDL_AudioSpec *audioSpec,
                            SDL_AudioStream **stream) {
  if (!SDL_SetAppMetadata(title, version, identifier)) {
    return false;
  }

#ifdef __EMSCRIPTEN__
  if (!SDL_SetHint(SDL_HINT_EMSCRIPTEN_CANVAS_SELECTOR, "#canvas")) {
    SDL_Log("Could not set canvas selector: %s", SDL_GetError());
  }
#endif

  if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
    return false;
  }

  if (!initializeAudio(audioSpec, stream, chip8)) {
    return false;
  }

  if (!initializeGraphics(window, chip8, renderer, title)) {
    return false;
  }

  SDL_RenderClear(*renderer);
  return true;
}

#endif
