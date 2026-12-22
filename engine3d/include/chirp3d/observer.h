#ifndef chirp3d_observer_h
#define chirp3d_observer_h

#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "chirp3d/term.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum chirp_event
{
	EVENT_ADD,    // Component is added to an entity
	EVENT_REMOVE, // Component is removed from an entity
	EVENT_SET,    // Component data is set for an entity
} chirp_event_t;

typedef void (*chirp_observer_callback_t)(chirp_iter_t iter);

typedef chirp_entity_t (*chirp_observer_create_func_t)(const char *name,
	chirp_observer_callback_t callback,
	chirp_event_t event, chirp_terms_t terms);

#ifdef __cplusplus
}
#endif

#endif
