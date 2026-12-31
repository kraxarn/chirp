#pragma once

#include "chirp/input.h"
#include "chirp/rendererconfig.h"
#include "chirp/windowconfig.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_properties.h>

typedef struct assets
{
	SDL_IOStream *stream;
	SDL_Mutex *read_mutex;
	window_config_t window_config;
	renderer_config_t renderer_config;
	SDL_PropertiesID desc;
} assets_t;

bool assets_create(const char *path, input_t input, assets_t *assets);

void assets_destroy(const assets_t *assets);

[[nodiscard]]
window_config_t assets_window_config(const assets_t *assets);

[[nodiscard]]
SDL_IOStream *assets_load(const assets_t *assets, const char *name);
