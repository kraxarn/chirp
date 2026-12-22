#pragma once

#include "chirp3d/term.h"

typedef struct ecs_term_t ecs_term_t;

[[nodiscard]]
ecs_term_t term_create(chirp_term_t term);
