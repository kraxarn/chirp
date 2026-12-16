#ifndef chirp3d_entity_h
#define chirp3d_entity_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t chirp_entity_t;
typedef uint64_t chirp_component_t;

typedef chirp_entity_t (*chirp_entity_create_func_t)(const char *name);
typedef chirp_entity_t (*chirp_entity_lookup_func_t)(const char *path);

#ifdef __cplusplus
}
#endif

#endif
