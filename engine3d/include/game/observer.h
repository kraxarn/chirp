#pragma once

#include "chirp3d/entity.h"
#include "chirp3d/observer.h"
#include "chirp3d/term.h"

#include <stddef.h>

constexpr size_t chirp_max_terms = 32;
typedef chirp_term_t chirp_terms_t[chirp_max_terms];

typedef enum chirp_event
{
	EVENT_ADD,    // Component is added to an entity
	EVENT_REMOVE, // Component is removed from an entity
	EVENT_SET,    // Component data is set for an entity
} chirp_event_t;

[[nodiscard]]
chirp_observer_create_func_t chirp_observer_create();

chirp_entity_t chirp_observer(const char *name, chirp_observer_callback_t callback,
	chirp_event_t event, chirp_terms_t terms);
