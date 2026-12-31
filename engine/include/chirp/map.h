#pragma once

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

typedef SDL_PropertiesID map_t;

[[nodiscard]] const char *u8name(Uint8 key);
[[nodiscard]] const char *u16name(Uint16 key);
[[nodiscard]] const char *u32name(Uint32 key);
[[nodiscard]] const char *u64name(Uint64 key);
[[nodiscard]] const char *i32name(Sint32 key);
