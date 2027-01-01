#ifndef chirp3d_term_h
#define chirp3d_term_h

#include "chirp3d/entity.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

constexpr size_t chirp_max_terms = 32;

typedef enum chirp_term_type
{
	TERM_COMPONENT, // Component from any entity
	TERM_ENTITY,    // Component from specific entity
	TERM_SINGLETON, // Component from itself
} chirp_term_type_t;

typedef enum chirp_term_access
{
	ACCESS_NONE,       // Filter only
	ACCESS_READ,       // Read-only
	ACCESS_WRITE,      // Write-only
	ACCESS_READ_WRITE, // Read-write
} chirp_term_access_t;

typedef struct chirp_term_ref
{
	chirp_entity_t id;
	const char *name;
} chirp_term_ref_t;

typedef struct chirp_term
{
	// chirp_term_type_t type;

	chirp_component_t id; // Component to match
	chirp_term_ref_t src; // Component source

	chirp_term_access_t access;
} chirp_term_t;

typedef chirp_term_t chirp_terms_t[chirp_max_terms];

#define chirp_component(component, mode)	\
	(chirp_term_t){.id = (component), .access = (mode)}

#define chirp_entity_component(entity, component, mode)	\
	(chirp_term_t){.id = (component), .src.id = (entity), .access = (mode)}

#define chirp_singleton(component, mode)	\
	(chirp_term_t){.id = (component), .src.id = (component), .access = (mode)}

#ifdef __cplusplus
}
#endif

#endif
