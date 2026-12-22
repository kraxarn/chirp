#ifndef chirp3d_system_h
#define chirp3d_system_h

#ifdef __cplusplus
extern "C" {
#endif

#include "chirp3d/entity.h"
#include "chirp3d/iter.h"
#include "chirp3d/term.h"

typedef void (*chirp_system_callback_t)(chirp_iter_t iter);

typedef chirp_entity_t (*chirp_system_create_func_t)(const char *name,
	chirp_system_callback_t callback, chirp_terms_t terms);

#ifdef __cplusplus
}
#endif

#endif //CHIRP_SYSTEM_H
