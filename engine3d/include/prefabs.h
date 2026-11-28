#pragma once

#include "ecs.h"

// TODO: Make these proper prefabs

#define prefab_model(n)			\
	EcsModelInstance,			\
	sizeof(model_descriptor_t),	\
	&(model_descriptor_t){.name = (n)}

#define prefab_scene(n)			\
	EcsModelScene,				\
	sizeof(model_descriptor_t),	\
	&(model_descriptor_t){.name = (n)}

#define prefab_ui_window(bounds)	\
	EcsUiWindow,					\
	sizeof(nk_rect_t),				\
	bounds
