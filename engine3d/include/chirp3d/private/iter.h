#pragma once

#include "chirp3d/iter.h"

#include "flecs.h"

bool chirp_iter_create();

[[nodiscard]]
ecs_iter_action_t chirp_iter_callback(const char *name,
	chirp_iter_callback_t callback);
