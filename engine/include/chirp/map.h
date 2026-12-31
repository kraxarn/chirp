#pragma once

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

#include <stddef.h>

// TODO: Probably remove this and make map_key explicit

typedef SDL_PropertiesID map_t;

// Not defined on musl
typedef typeof(nullptr) nullptr_t;

// Custom callback to directly support common "destroy" functions
typedef void (*map_cleanup_callback_t)(void *value);

[[nodiscard]] const char *u8name(Uint8 key);
[[nodiscard]] const char *u16name(Uint16 key);
[[nodiscard]] const char *u32name(Uint32 key);
[[nodiscard]] const char *u64name(Uint64 key);
[[nodiscard]] const char *i32name(Sint32 key);

#define map_get(map, name, fallback)			\
	_Generic((fallback),						\
		void*:       SDL_GetPointerProperty,	\
		nullptr_t:   SDL_GetPointerProperty,	\
		char*:       SDL_GetStringProperty,		\
		const char*: SDL_GetStringProperty,		\
		Sint64:      SDL_GetNumberProperty,		\
		int:         SDL_GetNumberProperty,		\
		Uint32:      SDL_GetNumberProperty,		\
		float:       SDL_GetFloatProperty,		\
		bool:        SDL_GetBooleanProperty		\
	)(map, name, fallback)

#define map_set(map, name, value)				\
	_Generic((value),							\
		void*:       SDL_SetPointerProperty,	\
		nullptr_t:   SDL_SetPointerProperty,	\
		char*:       SDL_SetStringProperty,		\
		const char*: SDL_SetStringProperty,		\
		Sint64:      SDL_SetNumberProperty,		\
		int:         SDL_SetNumberProperty,		\
		Uint32:      SDL_SetNumberProperty,		\
		float:       SDL_SetFloatProperty,		\
		bool:        SDL_SetBooleanProperty		\
	)(map, name, value)

bool map_set_with_cleanup(map_t map, const char *name,
	void *value, map_cleanup_callback_t callback);
