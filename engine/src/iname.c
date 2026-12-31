#include "chirp/iname.h"

#include <SDL3/SDL_stdinc.h>

#include <inttypes.h>
#include <stddef.h>

#define iname(name, type, pri)										\
	const char *(name)(const type key)								\
	{																\
		static constexpr size_t maxlen = (2 * sizeof(type)) + 1;	\
		static char text[maxlen];									\
		SDL_snprintf(text, maxlen, "%"pri, key);					\
		return text;												\
	}

iname(u8name, Uint8, PRIx8)
iname(u16name, Uint16, PRIx16)
iname(u32name, Uint32, PRIx32)
iname(u64name, Uint64, PRIx64)
iname(i32name, Sint32, PRIx32)
