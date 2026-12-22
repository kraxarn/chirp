#include "chirp3d/observer.h"
#include "game/observer.h"
#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "chirp3d/term.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

static ecs_world_t *world;

static chirp_iter_t chirp_iter;
static ecs_iter_t *ecs_iter;

static SDL_PropertiesID callbacks;

#include <assert.h>
#undef static_assert

static_assert(FLECS_TERM_COUNT_MAX == chirp_max_terms);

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

[[nodiscard]]
static ecs_inout_kind_t get_inout(const chirp_term_access_t access)
{
	switch (access)
	{
		case ACCESS_NONE: return EcsInOutNone;
		case ACCESS_READ: return EcsIn;
		case ACCESS_WRITE: return EcsOut;
		case ACCESS_READ_WRITE: return EcsInOut;
		default: return -1;
	}
}

[[nodiscard]]
static ecs_term_t create_term(const chirp_term_t term)
{
	return (ecs_term_t){
		.id = term.id,
		.src = (ecs_term_ref_t){
			.id = term.src.id,
			.name = term.src.name,
		},
		.inout = get_inout(term.access),
	};
}

static chirp_entity_t observer_create(const char *name,
	const chirp_observer_callback_t callback,
	const chirp_event_t event, chirp_terms_t terms)
{
	const ecs_entity_t entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = name,
	});

	ecs_observer_desc_t desc = {
		.entity = entity,
		.events = {event},
		.yield_existing = true,
		.callback = observer_callback,
	};

	if (!SDL_SetPointerProperty(callbacks, name, (void*) callback))
	{
		SDL_LogError(LOG_CATEGORY_SCRIPT, "Failed to set callback: %s", SDL_GetError());
		return 0;
	}

	for (size_t i = 0; i < chirp_max_terms; i++)
	{
		if (terms[i].id == 0)
		{
			break;
		}

		desc.query.terms[i] = create_term(terms[i]);
	}

	return ecs_observer_init(ecs_world(), &desc);
}

chirp_observer_create_func_t chirp_observer_create()
{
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

	return observer_create;
}
