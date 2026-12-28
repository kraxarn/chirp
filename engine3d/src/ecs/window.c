#include "ecs.h"
#include "ecs/components.h"

#include "flecs.h"
#include "chirp/assets.h"
#include "chirp/ecs.h"
#include "chirp/windowconfig.h"
#include "chirp/ecs/components.h"
#include "chirp/ecs/modules.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_video.h>

static void load_window_config(ecs_iter_t *iter)
{
	const assets_t *assets = ecs_field(iter, assets_t, 0);

	const window_config_t window_config = assets_window_config(assets);
	ecs_set_id(ecs_world(), ecs_singleton(EcsWindowConfig),
		sizeof(window_config_t), &window_config);
}

static void create_window(ecs_iter_t *iter)
{
	const window_config_t *config = ecs_field(iter, window_config_t, 0);

	const char *title = config->title == nullptr
		? ENGINE_NAME " " ENGINE_VERSION
		: config->title;

	SDL_Window *window = SDL_CreateWindow(title,
		config->size.x, config->size.y,
		window_config_flags(*config)
	);

	if (window == nullptr)
	{
		ecs_set_error(iter->stage, "Window error", SDL_GetError());
		return;
	}

	ecs_set_id(ecs_world(), ecs_singleton(EcsWindow),
		sizeof(SDL_Window*), (const void*) &window);
}

void ecs_add_window()
{
	ecs_scope(ecs_world(), EcsChirpObserver)
	{
		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "LoadWindowConfig"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsAssets), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = load_window_config,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "CreateWindow"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsWindowConfig), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = create_window,
		});
	}
}
