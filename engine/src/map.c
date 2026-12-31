#include "chirp/map.h"

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

#include <inttypes.h>
#include <stddef.h>

static void cleanup(void *userdata, void *value)
{
	((map_cleanup_callback_t) userdata)(value);
}

const char *map_key_str(const char *key)
{
	return key;
}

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

bool map_set_with_cleanup(const map_t map, const char *name, void *value,
	const map_cleanup_callback_t callback)
{
	return SDL_SetPointerPropertyWithCleanup(map, name, value,
		cleanup, (void*) callback);
}
