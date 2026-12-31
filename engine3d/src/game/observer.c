#include "chirp3d/observer.h"
#include "chirp3d/private/observer.h"
#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "chirp3d/term.h"
#include "chirp3d/private/iter.h"
#include "chirp3d/private/term.h"

#include "flecs.h"
#include "chirp/ecs.h"

#include "chirp/compat.h"

#include <stddef.h>

static_assert(FLECS_TERM_COUNT_MAX == chirp_max_terms);

static chirp_entity_t observer_create(const char *name,
	const chirp_iter_callback_t callback,
	const chirp_event_t event, chirp_terms_t terms)
{
	const ecs_entity_t entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = name,
	});

	ecs_observer_desc_t desc = {
		.entity = entity,
		.events = {event},
		.yield_existing = true,
		.callback = chirp_iter_callback(name, callback),
	};

	for (size_t i = 0; i < chirp_max_terms; i++)
	{
		if (terms[i].id == 0)
		{
			break;
		}

		desc.query.terms[i] = term_create(terms[i]);
	}

	return ecs_observer_init(ecs_world(), &desc);
}

chirp_observer_create_func_t chirp_observer_create()
{
	return observer_create;
}
