#include "chirp/iname.h"

#include <SDL3/SDL_stdinc.h>

#include <inttypes.h>
#include <stddef.h>

#define iname(name, type, pri)										\
	const char *(name)(const type key) {							\
		static constexpr size_t maxlen = (2 * sizeof(type)) + 1;	\
		static char text[maxlen];									\
		SDL_snprintf(text, maxlen, "%"pri, key);					\
		return text;												\
	}

#define ikey(name, type, func)						\
	type (name)(const char *str) {				\
		return (type) (func)(str, nullptr, 16);	\
	}

iname(u8name, Uint8, PRIx8)
iname(u16name, Uint16, PRIx16)
iname(u32name, Uint32, PRIx32)
iname(u64name, Uint64, PRIx64)
iname(i32name, Sint32, PRIx32)

ikey(u8key, Uint8, SDL_strtoul)
ikey(u16key, Uint16, SDL_strtoul)
ikey(u32key, Uint32, SDL_strtoul)
ikey(u64key, Uint64, SDL_strtoull)
ikey(i32key, Sint32, SDL_strtol)
