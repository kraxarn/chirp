#include "chirp3d/system.h"
#include "chirp3d/private/system.h"
#include "ecs.h"
#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "chirp3d/term.h"
#include "chirp3d/private/iter.h"
#include "chirp3d/private/term.h"
#include "ecs/entities.h"

#include "flecs/addons/system.h"
#include "flecs.h"
#include "chirp/ecs.h"

#include "chirp/compat.h"

#include <stddef.h>

static_assert(FLECS_TERM_COUNT_MAX == chirp_max_terms);

static chirp_entity_t system_create(const char *name,
	const chirp_iter_callback_t callback, chirp_terms_t terms)
{
	const ecs_entity_t entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = name,
	});
	ecs_add_id(ecs_world(), entity, ecs_phase(Update));

	ecs_system_desc_t desc = {
		.entity = entity,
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

	return ecs_system_init(ecs_world(), &desc);
}

chirp_system_create_func_t chirp_system_create()
{
	return system_create;
}
