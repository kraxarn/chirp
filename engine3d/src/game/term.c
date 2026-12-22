#include "chirp3d/term.h"
#include "chirp3d/private/term.h"

#include "flecs.h"

[[nodiscard]]
static ecs_inout_kind_t get_inout(const chirp_term_access_t access)
{
	switch (access)
	{
		case ACCESS_NONE: return EcsInOutNone;
		case ACCESS_READ: return EcsIn;
		case ACCESS_WRITE: return EcsOut;
		case ACCESS_READ_WRITE: return EcsInOut;
		default: return -1;
	}
}

ecs_term_t term_create(const chirp_term_t term)
{
	return (ecs_term_t){
		.id = term.id,
		.src = (ecs_term_ref_t){
			.id = term.src.id,
			.name = term.src.name,
		},
		.inout = get_inout(term.access),
	};
}
