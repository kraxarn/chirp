#ifndef chirp3d_observer_h
#define chirp3d_observer_h

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "chirp3d/entity.h"
#include "chirp3d/iter.h"

typedef struct chirp_observer_builder chirp_observer_builder_t;
typedef struct chirp_observer_with_builder chirp_observer_with_builder_t;

typedef chirp_observer_builder_t (*chirp_observer_create_func_t)(const char *name);
typedef chirp_observer_builder_t (*chirp_observer_event_func_t)(chirp_entity_t event);
typedef chirp_observer_with_builder_t (*chirp_observer_with_func_t)(chirp_component_t component);
typedef chirp_observer_with_builder_t (*chirp_observer_with_singleton_t)();
typedef chirp_observer_builder_t (*chirp_observer_with_build_func_t)();
typedef void (*chirp_observer_callback_t)(chirp_iter_t iter);
typedef chirp_observer_builder_t (*chirp_observer_callback_func_t)(chirp_observer_callback_t callback);
typedef chirp_entity_t (*chirp_observer_build_func_t)();

typedef struct chirp_observer_builder
{
	chirp_observer_event_func_t event;       // Set events that should trigger callback
	chirp_observer_with_func_t with;         // Add component to filter
	chirp_observer_callback_func_t callback; // Set callback function
	chirp_observer_build_func_t build;       // Build observer
} chirp_observer_builder_t;

typedef struct chirp_observer_with_builder
{
	chirp_observer_with_singleton_t singleton; // Load component from itself

	chirp_observer_with_build_func_t read;       // Build term as read-only
	chirp_observer_with_build_func_t write;      // Build term as write-only
	chirp_observer_with_build_func_t read_write; // Build term as read-write
} chirp_observer_with_builder_t;

#ifdef __cplusplus
}
#endif

#endif
