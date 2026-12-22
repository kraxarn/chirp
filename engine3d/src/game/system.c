#include "chirp3d/system.h"
#include "chirp3d/private/system.h"
#include "ecs.h"
#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "ecs/entities.h"

#include "flecs/addons/system.h"
#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

// TODO: Very similar to observer

static ecs_world_t *world;

static chirp_system_builder_t system_builder;
static ecs_system_desc_t system_desc;
static ecs_term_t system_term;
static chirp_system_with_builder_t system_with;
static chirp_iter_t chirp_iter;
static ecs_iter_t *ecs_iter;

static SDL_PropertiesID callbacks;

[[nodiscard]]
static bool term_is_valid(const ecs_term_t *term)
{
	// Should always be set
	return term->inout != EcsInOutDefault;
}

static chirp_system_builder_t system_create(const char *name)
{
	// TODO: Could be created from a system
	world = ecs_get_stage(ecs_world(), 0);

	const ecs_entity_t entity = ecs_entity_init(world, &(ecs_entity_desc_t){
		.name = name,
	});
	ecs_add_id(world, entity, ecs_phase(Update));

	system_desc = (ecs_system_desc_t){
		.entity = entity,
	};

	return system_builder;
}

static chirp_system_with_builder_t system_with_create(const chirp_component_t component)
{
	system_term = (ecs_term_t){
		.id = component,
	};

	return system_with;
}

static void system_callback(ecs_iter_t *iter)
{
	const char *name = ecs_get_name(iter->stage, iter->system);
	SDL_assert(name != nullptr);

	const chirp_system_callback_t callback = (chirp_system_callback_t)
		SDL_GetPointerProperty(callbacks, name, nullptr);
	SDL_assert(callback != nullptr);

	ecs_iter = iter;
	{
		callback(chirp_iter);
	}
	ecs_iter = nullptr;
}

static chirp_system_builder_t system_set_callback(const chirp_system_callback_t callback)
{
	const char *name = ecs_get_name(world, system_desc.entity);
	SDL_assert(name != nullptr);

	if (!SDL_SetPointerProperty(callbacks, name, (void*) callback))
	{
		SDL_LogError(LOG_CATEGORY_SCRIPT, "Failed to set callback: %s", SDL_GetError());
		return system_builder;
	}

	system_desc.callback = system_callback;
	return system_builder;
}

static chirp_entity_t system_build()
{
	const chirp_entity_t entity = ecs_system_init(ecs_world(), &system_desc);
	SDL_zero(system_desc);

	world = nullptr;
	return entity;
}

static chirp_system_with_builder_t system_with_singleton()
{
	system_term.src.id = system_term.id;
	return system_with;
}

static chirp_system_builder_t system_with_build()
{
	for (size_t i = 0; i < FLECS_TERM_COUNT_MAX; i++)
	{
		ecs_term_t *term = system_desc.query.terms + i;
		if (!term_is_valid(term))
		{
			*term = system_term;
			SDL_zero(system_term);
			return system_builder;
		}
	}

	SDL_LogWarn(LOG_CATEGORY_SCRIPT, "Too many terms, ignoring");

	SDL_zero(system_term);
	return system_builder;
}

static chirp_system_builder_t system_with_read()
{
	system_term.inout = EcsIn;
	return system_with_build();
}

static chirp_system_builder_t system_with_write()
{
	system_term.inout = EcsOut;
	return system_with_build();
}

static chirp_system_builder_t system_with_read_write()
{
	system_term.inout = EcsInOut;
	return system_with_build();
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

chirp_system_create_func_t chirp_system_create()
{
	system_builder = (chirp_system_builder_t){
		.with = system_with_create,
		.callback = system_set_callback,
		.build = system_build,
	};

	system_with = (chirp_system_with_builder_t)
	{
		.singleton = system_with_singleton,
		.read = system_with_read,
		.write = system_with_write,
		.read_write = system_with_read_write,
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

	return system_create;
}
