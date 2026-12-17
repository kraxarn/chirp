#include "gameloader.h"
#include "chirp3d.h"
#include "chirp3d/entity.h"
#include "game/observer.h"

#include "flecs.h"
#include "chirp/ecs.h"

#include <assert.h>
#undef static_assert

static_assert(sizeof(chirp_entity_t) == sizeof(ecs_entity_t));
static_assert(sizeof(chirp_component_t) == sizeof(ecs_id_t));

static ecs_world_t *world;
static chirp_t chirp;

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

chirp_t chirp_create()
{
	world = nullptr;

	chirp = (chirp_t){
		.ecs = (chirp_ecs_t){
			.entity = entity_create,
			.lookup = entity_lookup,
			.observer = chirp_observer_create(),
		},
	};

	return chirp;
}
