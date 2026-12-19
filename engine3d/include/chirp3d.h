#ifndef chirp3d_h
#define chirp3d_h

#ifdef __cplusplus
extern "C" {
#endif

#include "chirp3d/entity.h"
#include "chirp3d/observer.h"
#include "chirp3d/system.h"

typedef struct chirp_ecs
{
	chirp_entity_create_func_t entity;     // Create a new entity, 0 if it failed
	chirp_entity_lookup_func_t lookup;     // Lookup entity by path, 0 if not found
	void *component;                       // Create a new component
	chirp_system_create_func_t system;     // Create a new system
	chirp_observer_create_func_t observer; // Create a new observer
} chirp_ecs_t;

typedef struct chirp
{
	chirp_ecs_t ecs;
} chirp_t;

#ifdef __cplusplus
}
#endif

#endif
