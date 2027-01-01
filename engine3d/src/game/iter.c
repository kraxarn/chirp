#include "chirp3d/iter.h"
#include "chirp3d/private/iter.h"
#include "chirp3d/entity.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/iname.h"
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
static SDL_PropertiesID terms;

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

static SDL_PropertiesID build_terms_cache()
{
	SDL_assert(ecs_iter != nullptr);

	const SDL_PropertiesID props = SDL_CreateProperties();
	if (props == 0)
	{
		return 0;
	}

	for (Sint8 i = 0; i < ecs_iter->query->term_count; i++)
	{
		const ecs_term_t *term = ecs_iter->query->terms + i;
		if (!SDL_SetNumberProperty(props, u64name(term->id), i))
		{
			SDL_DestroyProperties(props);
			return 0;
		}
	}

	const char *name = ecs_get_name(ecs_iter->stage, ecs_iter->system);
	if (!SDL_SetNumberProperty(terms, name, props))
	{
		SDL_DestroyProperties(props);
		return 0;
	}

	return props;
}

static void *iter_component(const chirp_component_t component, const size_t size)
{
	const char *system_name = ecs_get_name(ecs_iter->stage, ecs_iter->system);
	SDL_PropertiesID props = SDL_GetNumberProperty(terms, system_name, 0);

	if (props == 0)
	{
		SDL_LogDebug(LOG_CATEGORY_ECS, "Building terms cache for '%s'", system_name);
		props = build_terms_cache();
		if (props == 0)
		{
			SDL_LogError(LOG_CATEGORY_ECS, "Failed to build terms cache: %s", SDL_GetError());
			return nullptr;
		}
	}

	const Sint64 index = SDL_GetNumberProperty(props, u64name(component), -1);
	if (index < 0)
	{
		char *message = nullptr;
		const char *component_name = ecs_get_name(ecs_iter->stage, component);
		SDL_asprintf(&message, "Component '%s' not in terms for '%s'", component_name, system_name);
		ecs_set_error(ecs_iter->stage, "Invalid query", message);
		SDL_free(message);
		return nullptr;
	}

	return ecs_field_w_size(ecs_iter, size, (Sint8) index);
}

bool chirp_iter_create()
{
	callbacks = SDL_CreateProperties();
	terms = SDL_CreateProperties();

	if (callbacks == 0 || terms == 0)
	{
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
