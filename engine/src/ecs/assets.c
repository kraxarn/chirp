#include "chirp/assets.h"
#include "chirp/ecs.h"
#include "chirp/input.h"
#include "chirp/logcategory.h"
#include "chirp/ecs/components.h"
#include "chirp/ecs/modules.h"

#include "flecs.h"
#include "flecs/addons/flecs_c.h"

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>

typedef struct
{
	input_t input;
	ecs_world_t *world;
} file_dialog_data_t;

#ifndef SDL_PLATFORM_EMSCRIPTEN
static void on_file_opened(void *userdata,
	const char *const *filelist, [[maybe_unused]] int filter)
{
	const file_dialog_data_t *data = userdata;

	if (filelist == nullptr)
	{
		ecs_set_error(data->world, "Assets error", SDL_GetError());
		SDL_free(userdata);
		return;
	}

	if (filelist[0] == nullptr)
	{
		ecs_set_error(data->world, "Assets error", "No game found");
		SDL_free(userdata);
		return;
	}

	assets_t assets;
	if (assets_create(filelist[0], data->input, &assets))
	{
		ecs_set_id(ecs_world(), ecs_singleton(EcsAssets),
			sizeof(assets_t), &assets);

		SDL_free(userdata);
		return;
	}

	ecs_set_error(data->world, "Assets error", SDL_GetError());
	SDL_free(userdata);
}
#endif

static void create_assets(ecs_iter_t *iter)
{
	const input_t input = *ecs_field(iter, input_t, 0);

	const char *base_path = SDL_GetBasePath();
	const size_t path_len = SDL_strlen(base_path) + SDL_arraysize("assets.nest") + 1;
	char *path = SDL_calloc(path_len, sizeof(char));
	SDL_strlcat(path, base_path, path_len);
	SDL_strlcat(path, "assets.nest", path_len);

	assets_t assets;
	if (assets_create(path, input, &assets))
	{
		SDL_free(path);

		ecs_set_id(ecs_world(), ecs_singleton(EcsAssets),
			sizeof(assets_t), &assets);

		return;
	}
	SDL_free(path);

	SDL_LogWarn(LOG_CATEGORY_ASSETS,
		"Failed to load assets from default path: %s",
		SDL_GetError()
	);

#ifdef SDL_PLATFORM_EMSCRIPTEN
	ecs_set_error(iter->stage, "Assets error", "No game found");
#else
	const SDL_DialogFileFilter filters[] = {
		(SDL_DialogFileFilter){
			.name = "Packed assets",
			.pattern = "nest",
		},
	};

	file_dialog_data_t *data = SDL_malloc(sizeof(file_dialog_data_t));
	data->input = input;
	data->world = iter->stage;

	SDL_ShowOpenFileDialog(on_file_opened, data, nullptr,
		filters, SDL_arraysize(filters), nullptr, false);
#endif
}

void ecs_add_assets()
{
	ecs_scope(ecs_world(), EcsChirpObserver)
	{
		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "CreateAssets"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsInput), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = create_assets,
		});
	}
}
