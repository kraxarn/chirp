#include "gameloader.h"
#include "chirp3d.h"
#include "chirp3d/iter.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

#include <assert.h>
#undef static_assert

static_assert(sizeof(chirp_entity_t) == sizeof(ecs_entity_t));
static_assert(sizeof(chirp_component_t) == sizeof(ecs_id_t));

static ecs_world_t *world;
static chirp_t chirp;
static chirp_observer_builder_t observer_builder;
static ecs_observer_desc_t observer_desc;
static chirp_observer_with_builder_t observer_with;
static ecs_term_t observer_term;
static chirp_iter_t chirp_iter;
static ecs_iter_t *ecs_iter;

static SDL_PropertiesID callbacks;

[[nodiscard]]
static bool term_is_valid(const ecs_term_t *term)
{
	// Should always be set
	return term->inout != EcsInOutDefault;
}

[[nodiscard]]
static ecs_world_t *current_world()
{
	return world != nullptr ? world : ecs_world();
}

static chirp_entity_t entity_create(const char *name)
{
	return ecs_entity_init(current_world(), &(ecs_entity_desc_t){
		.name = name,
	});
}

static chirp_entity_t entity_lookup(const char *path)
{
	return ecs_lookup(current_world(), path);
}

static chirp_observer_builder_t observer_create(const char *name)
{
	world = ecs_get_stage(ecs_world(), 0);

	SDL_zero(observer_desc);
	observer_desc.entity = entity_create(name);
	observer_desc.yield_existing = true;

	SDL_Log("Observer entity created with ID: %llu", observer_desc.entity);
	return observer_builder;
}

static chirp_observer_builder_t observer_set_event(const chirp_entity_t event)
{
	observer_desc.events[0] = event;
	return observer_builder;
}

static void observer_callback(ecs_iter_t *iter)
{
	const char *name = ecs_get_name(iter->stage, iter->system);
	SDL_assert(name != nullptr);

	const chirp_observer_callback_t callback = (chirp_observer_callback_t)
		SDL_GetPointerProperty(callbacks, name, nullptr);
	SDL_assert(callback != nullptr);

	ecs_iter = iter;
	{
		callback(chirp_iter);
	}
	ecs_iter = nullptr;
}

static chirp_observer_builder_t observer_set_callback(const chirp_observer_callback_t callback)
{
	const char *name = ecs_get_name(world, observer_desc.entity);
	SDL_assert(name != nullptr);

	if (!SDL_SetPointerProperty(callbacks, name, (void*) callback))
	{
		SDL_LogError(LOG_CATEGORY_SCRIPT, "Failed to set callback: %s", SDL_GetError());
		return observer_builder;
	}

	observer_desc.callback = observer_callback;
	return observer_builder;
}

static chirp_observer_with_builder_t observer_with_create(const chirp_component_t component)
{
	SDL_zero(observer_term);
	observer_term.id = component;
	return observer_with;
}

static chirp_entity_t observer_build()
{
	const chirp_entity_t entity = ecs_observer_init(ecs_world(), &observer_desc);
	SDL_zero(observer_desc);

	world = nullptr;
	return entity;
}

static chirp_observer_with_builder_t observer_with_singleton()
{
	observer_term.src.id = observer_term.id;
	return observer_with;
}

static chirp_observer_builder_t observer_with_build()
{
	for (size_t i = 0; i < FLECS_TERM_COUNT_MAX; i++)
	{
		ecs_term_t *term = observer_desc.query.terms + i;
		if (!term_is_valid(term))
		{
			*term = observer_term;
			SDL_zero(observer_term);
			return observer_builder;
		}
	}

	SDL_LogWarn(LOG_CATEGORY_SCRIPT, "Too many terms, ignoring");

	SDL_zero(observer_term);
	return observer_builder;
}

static chirp_observer_builder_t observer_with_read()
{
	observer_term.inout = EcsIn;
	return observer_with_build();
}

static chirp_observer_builder_t observer_with_write()
{
	observer_term.inout = EcsOut;
	return observer_with_build();
}

static chirp_observer_builder_t observer_with_read_write()
{
	observer_term.inout = EcsInOut;
	return observer_with_build();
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

	const char *name = ecs_get_name(ecs_iter->stage, component);
	SDL_LogWarn(LOG_CATEGORY_SCRIPT, "Component '%s' not in terms", name);

	return nullptr;
}

chirp_t chirp_create()
{
	world = nullptr;

	chirp = (chirp_t){
		.ecs = (chirp_ecs_t){
			.entity = entity_create,
			.lookup = entity_lookup,
			.observer = observer_create,
		},
	};

	observer_builder = (chirp_observer_builder_t){
		.event = observer_set_event,
		.with = observer_with_create,
		.callback = observer_set_callback,
		.build = observer_build,
	};

	observer_with = (chirp_observer_with_builder_t){
		.singleton = observer_with_singleton,
		.read = observer_with_read,
		.write = observer_with_write,
		.read_write = observer_with_read_write,
	};

	chirp_iter = (chirp_iter_t){
		.component = iter_component,
	};

	if (callbacks == 0)
	{
		callbacks = SDL_CreateProperties();
		if (callbacks == 0)
		{
			SDL_LogError(LOG_CATEGORY_SCRIPT,
				"Failed to create callbacks cache: %s", SDL_GetError());
		}
	}

	return chirp;
}
