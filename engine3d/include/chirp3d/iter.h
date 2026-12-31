#ifndef chirp3d_iter_h
#define chirp3d_iter_h

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "chirp3d/entity.h"

typedef struct chirp_iter chirp_iter_t;

typedef void (*chirp_iter_callback_t)(chirp_iter_t iter);
typedef void *(*chirp_iter_component_func_t)(chirp_component_t component, size_t size);

typedef struct chirp_iter
{
	chirp_iter_component_func_t component; // Get component
} chirp_iter_t;

#ifdef __cplusplus
}
#endif

#endif
