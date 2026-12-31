#include "chirp3d/iter.h"
#include "chirp3d/private/iter.h"
#include "chirp3d/entity.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

#include <stddef.h>

static chirp_iter_t chirp_iter;
static ecs_iter_t *ecs_iter;

static SDL_PropertiesID callbacks;

static void iter_callback(ecs_iter_t *iter)
{
	const char *name = ecs_get_name(iter->stage, iter->system);
	SDL_assert(name != nullptr);

	const chirp_iter_callback_t callback = (chirp_iter_callback_t)
		SDL_GetPointerProperty(callbacks, name, nullptr);
	SDL_assert(callback != nullptr);

	ecs_iter = iter;
	{
		callback(chirp_iter);
	}
	ecs_iter = nullptr;
}

static void *iter_component(const chirp_component_t component, const size_t size)
{
	// TODO: Probably cache component -> index
	for (Sint8 i = 0; i < ecs_iter->query->term_count; i++)
	{
		const ecs_term_t *term = ecs_iter->query->terms + i;
		if (term->id == component)
		{
			return ecs_field_w_size(ecs_iter, size, i);
		}
	}

	const char *system_name = ecs_get_name(ecs_iter->stage, ecs_iter->system);
	const char *component_name = ecs_get_name(ecs_iter->stage, component);

	char *message = nullptr;
	SDL_asprintf(&message, "Component '%s' not in terms for '%s'", component_name, system_name);
	ecs_set_error(ecs_iter->stage, "Invalid query", message);
	SDL_free(message);

	return nullptr;
}

bool chirp_iter_create()
{
	callbacks = SDL_CreateProperties();
	if (callbacks == 0)
	{
		SDL_LogError(LOG_CATEGORY_SCRIPT,
			"Failed to create callbacks cache: %s", SDL_GetError());
		return false;
	}

	chirp_iter = (chirp_iter_t){
		.component = iter_component,
	};

	return true;
}

ecs_iter_action_t chirp_iter_callback(const char *name,
	const chirp_iter_callback_t callback)
{
	if (!SDL_SetPointerProperty(callbacks, name, (void*) callback))
	{
		SDL_LogError(LOG_CATEGORY_SCRIPT, "Failed to set callback: %s", SDL_GetError());
		return nullptr;
	}

	return iter_callback;
}
