#pragma once

#include "chirp3d.h"
#include "chirp3d/observer.h"
#include "chirp3d/system.h"

[[nodiscard]]
chirp_t chirp_create();

[[nodiscard]]
chirp_observer_create_func_t chirp_observer_create();

[[nodiscard]]
chirp_system_create_func_t chirp_system_create();
