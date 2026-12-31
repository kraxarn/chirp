#pragma once

#include <SDL3/SDL_stdinc.h>

[[nodiscard]] const char *u8name(Uint8 key);
[[nodiscard]] const char *u16name(Uint16 key);
[[nodiscard]] const char *u32name(Uint32 key);
[[nodiscard]] const char *u64name(Uint64 key);
[[nodiscard]] const char *i32name(Sint32 key);

[[nodiscard]] Uint8 u8key(const char *name);
[[nodiscard]] Uint16 u16key(const char *name);
[[nodiscard]] Uint32 u32key(const char *name);
[[nodiscard]] Uint64 u64key(const char *name);
[[nodiscard]] Sint32 i32key(const char *name);
