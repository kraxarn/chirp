#include "game.h"
#include "camera.h"
#include "ecs.h"
#include "engineconfig.h"
#include "nkui.h"
#include "physicsconfig.h"
#include "prefabs.h"
#include "timestats.h"
#include "ecs/components.h"
#include "ecs/entities.h"
#include "ecs/events.h"
#include "ecs/tags.h"
#include "ecs/ui.h"

#include "flecs.h"
#include "box3d/box3d.h"
#include "box3d/id.h"
#include "box3d/types.h"
#include "chirp/ecs.h"
#include "chirp/gamepadbutton.h"
#include "chirp/gamepadbuttonlabel.h"
#include "chirp/input.h"
#include "chirp/map.h"
#include "chirp/mousebutton.h"
#include "chirp/physics.h"
#include "chirp/vector.h"
#include "chirp/ecs/components.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include <stddef.h>

// TODO: Temporary, shouldn't be in engine logic

static constexpr auto mouse_sensitivity = 0.0015F;
static constexpr auto gamepad_sensitivity = 0.005F;
static constexpr float firepower = 10.F;

typedef struct
{
	ecs_world_t *world;
	ecs_entity_t parent;
	input_t input;
} input_row_data_t;

// Debug window

static ecs_entity_t entity_fps = 0;
static ecs_entity_t entity_camera = 0;
static ecs_entity_t entity_target = 0;
static ecs_entity_t entity_position = 0;
static ecs_entity_t entity_velocity = 0;
static ecs_entity_t entity_rotation = 0;

#ifdef FLECS_STATS

// Stats window

static ecs_entity_t entity_entities = 0;
static ecs_entity_t entity_tables = 0;
static ecs_entity_t entity_systems = 0;
static ecs_entity_t entity_observers = 0;
static ecs_entity_t entity_queries = 0;
static ecs_entity_t entity_commands = 0;

#endif

// Input window

static ecs_entity_t entity_input_source = 0;
static ecs_entity_t entity_input_container = 0;

// Settings window

static ecs_entity_t entity_lock_cursor = 0;
static ecs_entity_t entity_render_config = 0;

static void build_scene(ecs_iter_t *iter)
{
	const b3WorldId world_id = *ecs_field(iter, b3WorldId, 0);
	const physics_config_t *physics_config = ecs_field(iter, physics_config_t, 1);

	// Blaster

	const ecs_entity_t blaster = ecs_entity_init(iter->stage, &(ecs_entity_desc_t){
		.name = "Blaster",
	});
	ecs_set_id(ecs_world(), blaster, prefab_model("blaster"));

	const vector3f_t blaster_rotation = {.x = 0.F, .y = 90.F, .z = 0.F};
	ecs_set_id(ecs_world(), blaster, EcsRotation,
		sizeof(vector3f_t), &blaster_rotation);

	const vector3f_t blaster_position = {.x = 5.F, .y = 1.F, .z = -5.F};
	ecs_set_id(ecs_world(), blaster, EcsPosition,
		sizeof(vector3f_t), &blaster_position);

	// Scene

	const ecs_entity_t scene = ecs_new(ecs_world());
	ecs_set_id(ecs_world(), scene, prefab_scene("scene"));

	// Floor physics

	const b3BodyDef floor_def = b3DefaultBodyDef();
	b3BodyId floor_body = b3CreateBody(world_id, &floor_def);
	b3BoxHull floor_box = b3MakeBoxHull(100.F, 0.F, 100.F);
	b3ShapeDef floor_shape_def = b3DefaultShapeDef();
	floor_shape_def.baseMaterial.friction = 5.F;
	b3CreateHullShape(floor_body, &floor_shape_def, &floor_box.base);

	// Player physics

	b3BodyDef player_def = b3DefaultBodyDef();
	player_def.position = (b3Pos){.y = 1.F};
	player_def.type = b3_dynamicBody;
	player_def.motionLocks = (b3MotionLocks){
		.angularX = true,
		.angularY = true,
		.angularZ = true,
	};
	b3BodyId player_body = b3CreateBody(world_id, &player_def);
	b3Capsule player_capsule = {
		.center1 = (b3Vec3){.x = 0.F, .y = 0.F},
		.center2 = (b3Vec3){.x = 0.F, .y = 1.F},
		.radius = 1.F,
	};
	b3ShapeDef player_shape_def = b3DefaultShapeDef();
	player_shape_def.density = 1.F;
	b3CreateCapsuleShape(player_body, &player_shape_def, &player_capsule);

	const ecs_entity_t player_entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = "Player",
	});
	ecs_set_id(ecs_world(), player_entity, EcsPhysicsBody,
		sizeof(b3BodyId), &player_body);

	// Physics

	b3World_SetGravity(world_id, (b3Vec3){
		.y = -physics_config->gravity_y,
	});
}

static void log_spawn_position(ecs_iter_t *iter)
{
	const vector3f_t *spawn_position = ecs_field(iter, vector3f_t, 0);
	SDL_Log("Spawn: %f %f %f", spawn_position->x, spawn_position->y, spawn_position->z);
}

static void toggle_lock_cursor(ecs_iter_t *iter)
{
	const SDL_KeyboardEvent *event = ecs_field(iter, SDL_KeyboardEvent, 0);
	if (event->key != SDLK_ESCAPE || !event->down)
	{
		return;
	}

	SDL_Window *window = *ecs_field(iter, SDL_Window*, 1);

	const bool enabled = SDL_GetWindowRelativeMouseMode(window);
	if (!SDL_SetWindowRelativeMouseMode(window, (bool) !enabled))
	{
		SDL_Log("Unable to set relative mode: %s", SDL_GetError());
		return;
	}

	ecs_enable(iter->stage, entity_lock_cursor, enabled);
	ecs_enable(iter->stage, entity_render_config, enabled);
}

static void init_scene()
{
	ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsPhysicsWorld), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsPhysicsConfig), .inout = EcsIn},
		},
		.events = {EcsOnSet},
		.yield_existing = true,
		.callback = build_scene,
	});

	ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
		.query.terms = {
			(ecs_term_t){.id = EcsPosition, .inout = EcsIn},
			(ecs_term_t){
				.first.id = EcsPredEq,
				.second = (ecs_term_ref_t){
					.id = EcsIsName,
					.name = "Model.scene.Spawn",
				},
				.inout = EcsInOutNone,
			},
		},
		.events = {EcsOnSet},
		.callback = log_spawn_position,
	});

	ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
		.query.terms = {
			(ecs_term_t){.id = EcsKeyboardEvent, .inout = EcsIn},
			(ecs_term_t){.id = EcsWindow, .src.name = "$window", .inout = EcsIn},
		},
		.events = {EcsOnKey},
		.callback = toggle_lock_cursor,
	});
}

static ecs_entity_t ui_label(ecs_world_t *world, const ecs_entity_t parent,
	const char *name, const ui_text_align_t align, const char *fmt, ...)
{
	const ecs_entity_t entity = ecs_new_w_parent(world, parent, name);

	ui_label_t label = {.align = align};

	va_list args = {};
	va_start(args, fmt);
	{
		SDL_vsnprintf(label.text, ui_label_max_length, fmt, args);
	}
	va_end(args);

	ecs_set_id(world, entity, EcsUiLabel,
		sizeof(ui_label_t), &label);

	return entity;
}

static int ui_label_set_text(ui_label_t *label, const char *fmt, ...)
{
	int result;

	va_list args = {};
	va_start(args, fmt);
	{
		result = SDL_vsnprintf(label->text, ui_label_max_length, fmt, args);
	}
	va_end(args);

	return result;
}

static ecs_entity_t ui_combo(ecs_world_t *world, const ecs_entity_t parent, const char *name,
	const char **items, const Sint32 item_height, const vector2f_t size)
{
	const ecs_entity_t entity = ecs_new_w_parent(world, parent, name);

	ui_combo_t combo = {
		.count = 0,
		.selected = 0,
		.item_height = item_height,
		.size = size,
	};

	for (const char **item = items; *item != nullptr; item++)
	{
		SDL_strlcpy(combo.buffer[combo.count++], *item, ui_combo_max_length);
	}

	ecs_set_id(world, entity, EcsUiCombo,
		sizeof(ui_combo_t), &combo);

	return entity;
}

static void on_target_fps_changed(ecs_iter_t *iter)
{
	const ui_combo_t *combo = ecs_field(iter, ui_combo_t, 0);

	constexpr float values[] = {0.F, 30.F, 60.F, 90.F, 120.F, 180.F, 240.F, 360.F};
	ecs_set_target_fps(ecs_world(), values[combo->selected]);
}

static void on_hdr_vsync_changed(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 1);
	ui_combo_t *combo_hdr = ecs_field(iter, ui_combo_t, 2);
	ui_combo_t *combo_vsync = ecs_field(iter, ui_combo_t, 3);

	constexpr SDL_GPUSwapchainComposition values_hdr[] = {
		SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
		SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR,
		SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR,
		SDL_GPU_SWAPCHAINCOMPOSITION_HDR10_ST2084,
	};

	constexpr SDL_GPUPresentMode values_vsync[] = {
		SDL_GPU_PRESENTMODE_VSYNC,
		SDL_GPU_PRESENTMODE_IMMEDIATE,
		SDL_GPU_PRESENTMODE_MAILBOX,
	};

	if (!SDL_SetGPUSwapchainParameters(device, window, values_hdr[combo_hdr->selected],
		values_vsync[combo_vsync->selected]))
	{
		combo_hdr->selected = 0;
		combo_vsync->selected = 0;
		SDL_SetGPUSwapchainParameters(device, window, values_hdr[0], values_vsync[0]);
	}
}

static void build_ui(ecs_iter_t *iter)
{
	const engine_config_t *engine = ecs_field(iter, engine_config_t, 1);

	constexpr float padding = 16.F;
	constexpr float row_height = 18.F;
	constexpr float left_w = 350.F;

	nk_rect_t bounds = {
		.x = padding,
		.y = padding,
		.w = left_w,
		.h = 195.F,
	};

	const nk_color_t background_color = nk_rgba(0x27, 0x27, 0x44, 0xBF);

	{
		const ecs_entity_t window = ecs_new(iter->stage);
		ecs_set_name(iter->stage, window, "DebugWindow");
		ecs_set_id(iter->stage, window, EcsUiWindow,
			sizeof(nk_rect_t), &bounds);
		ecs_set_id(iter->stage, window, EcsUiBackgroundColor,
			sizeof(nk_color_t), &background_color);
		ecs_add_id(iter->stage, window, EcsUiBorder);

		{
			const ecs_entity_t row = ecs_new_w_parent(iter->stage, window, nullptr);
			ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
				&(ui_row_t){.height = row_height, .columns = 1});

			if (engine->debug)
			{
				ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_CENTERED, "- debug mode -");
			}

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT,
				"%s %s", engine->name, engine->version);
		}
		{
			const ecs_entity_t row = ecs_new_w_parent(iter->stage, window, "Row");
			ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
				&(ui_row_t){.height = row_height, .columns = 2, .ratio = {0.3F, 0.7F}});

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "FPS");
			entity_fps = ui_label(iter->stage, row, "Fps", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Camera");
			entity_camera = ui_label(iter->stage, row, "Camera", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Target");
			entity_target = ui_label(iter->stage, row, "Target", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Position");
			entity_position = ui_label(iter->stage, row, "Position", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Velocity");
			entity_velocity = ui_label(iter->stage, row, "Velocity", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

			ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Rotation");
			entity_rotation = ui_label(iter->stage, row, "Rotation", UI_TEXT_ALIGN_MIDDLE_LEFT, "");
		}
	}

#ifdef FLECS_STATS
	bounds.y += padding + bounds.h;
	bounds.h = 150.F;

	{
		const ecs_entity_t window = ecs_new(iter->stage);
		ecs_set_name(iter->stage, window, "StatsWindow");
		ecs_set_id(iter->stage, window, EcsUiWindow,
			sizeof(nk_rect_t), &bounds);
		ecs_set_id(iter->stage, window, EcsUiBackgroundColor,
			sizeof(nk_color_t), &background_color);
		ecs_add_id(iter->stage, window, EcsUiBorder);

		const ecs_entity_t row = ecs_new_w_parent(iter->stage, window, "Row");
		ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
			&(ui_row_t){.height = row_height, .columns = 2, .ratio = {0.4F, 0.6F}});

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Entities");
		entity_entities = ui_label(iter->stage, row, "Entities", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Tables");
		entity_tables = ui_label(iter->stage, row, "Tables", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Systems");
		entity_systems = ui_label(iter->stage, row, "Systems", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Observers");
		entity_observers = ui_label(iter->stage, row, "Observers", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Queries");
		entity_queries = ui_label(iter->stage, row, "Queries", UI_TEXT_ALIGN_MIDDLE_LEFT, "");

		ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Commands");
		entity_commands = ui_label(iter->stage, row, "Commands", UI_TEXT_ALIGN_MIDDLE_LEFT, "");
	}
#endif

	bounds.y += padding + bounds.h;
	bounds.h = 310.F;

	{
		const ecs_entity_t window = ecs_new(iter->stage);
		ecs_set_name(iter->stage, window, "InputWindow");
		ecs_set_id(iter->stage, window, EcsUiWindow,
			sizeof(nk_rect_t), &bounds);
		ecs_set_id(iter->stage, window, EcsUiBackgroundColor,
			sizeof(nk_color_t), &background_color);
		ecs_add_id(iter->stage, window, EcsUiBorder);

		{
			const ecs_entity_t row = ecs_new_w_parent(iter->stage, window, "Row");
			ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
				&(ui_row_t){.height = row_height * 1.5F, .columns = 1});

			entity_input_source = ui_combo(iter->stage, row, "InputSource",
				ecs_items("Keyboard", "Mouse", "Gamepad buttons", "Gamepad labels", "Name map"),
				(Sint32) row_height, (vector2f_t){.x = 150.F, .y = 120.F}
			);
		}
		{
			entity_input_container = ecs_new_w_parent(iter->stage, window, "Container");
			ecs_set_id(iter->stage, entity_input_container, EcsUiRow,
				sizeof(ui_row_t), &(ui_row_t){.height = row_height});
		}
	}
	{
		constexpr float width = 300;

		bounds = (nk_rect_t){
			.x = 1280 - width - padding,
			.y = padding,
			.w = width,
			.h = 40.F,
		};

		{
			entity_lock_cursor = ecs_new(iter->stage);
			ecs_set_name(iter->stage, entity_lock_cursor, "LockCursorWindow");
			ecs_set_id(iter->stage, entity_lock_cursor, EcsUiWindow,
				sizeof(nk_rect_t), &bounds);
			ecs_set_id(iter->stage, entity_lock_cursor, EcsUiBackgroundColor,
				sizeof(nk_color_t), &background_color);
			ecs_add_id(iter->stage, entity_lock_cursor, EcsUiBorder);

			{
				const ecs_entity_t row = ecs_new_w_parent(iter->stage, entity_lock_cursor, "Row");
				ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
					&(ui_row_t){.height = row_height, .columns = 1});

				ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_CENTERED,
					"Press %s to lock cursor", SDL_GetKeyName(SDLK_ESCAPE)
				);
			}
		}

		bounds.y += bounds.h + padding;
		bounds.h = 150.F;

		{
			entity_render_config = ecs_new(iter->stage);
			ecs_set_name(iter->stage, entity_render_config, "RenderConfigWindow");
			ecs_set_id(iter->stage, entity_render_config, EcsUiTitle,
				sizeof(ui_title_t), &(ui_title_t){"Render config"});
			ecs_set_id(iter->stage, entity_render_config, EcsUiWindow,
				sizeof(nk_rect_t), &bounds);
			ecs_set_id(iter->stage, entity_render_config, EcsUiBackgroundColor,
				sizeof(nk_color_t), &background_color);
			ecs_add_id(iter->stage, entity_render_config, EcsUiBorder);

			{
				const ecs_entity_t row = ecs_new_w_parent(iter->stage, entity_render_config, "Row");
				ecs_set_id(iter->stage, row, EcsUiRow, sizeof(ui_row_t),
					&(ui_row_t){.height = row_height * 1.5F, .columns = 2, .ratio = {0.4F, 0.6F}});

				ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "Target FPS");

				const ecs_entity_t target_fps = ui_combo(iter->stage, row, "TargetFps",
					ecs_items("Default", "30  FPS", "60  FPS", "90  FPS", "120 FPS", "180 FPS", "240 FPS", "360 FPS"),
					(Sint32) row_height, (vector2f_t){.x = 100.F, .y = 190.F}
				);

				ecs_observer_init(iter->world, &(ecs_observer_desc_t){
					.entity = ecs_entity_init(iter->stage, &(ecs_entity_desc_t){
						.name = "OnFpsChanged",
					}),
					.query.terms = {
						(ecs_term_t){.id = EcsUiCombo, .src.id = target_fps, .inout = EcsIn},
					},
					.events = {EcsUiOnComboChanged},
					.callback = on_target_fps_changed,
				});

				ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "HDR");

				const ecs_entity_t hdr = ui_combo(iter->stage, row, "Hdr",
					ecs_items("SDR", "SDR (linear)", "HDR", "HDR10"),
					(Sint32) row_height, (vector2f_t){.x = 140.F, .y = 160.F}
				);

				ui_label(iter->stage, row, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "VSync");

				const ecs_entity_t vsync = ui_combo(iter->stage, row, "Vsync",
					ecs_items("VSync", "Immediate", "Mailbox"),
					(Sint32) row_height, (vector2f_t){.x = 130.F, .y = 160.F}
				);

				ecs_observer_init(iter->world, &(ecs_observer_desc_t){
					.entity = ecs_entity_init(iter->stage, &(ecs_entity_desc_t){
						.name = "OnHdrChanged",
					}),
					.query.terms = {
						(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
						(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsInOut},
						(ecs_term_t){.id = EcsUiCombo, .src.id = hdr, .inout = EcsIn},
						(ecs_term_t){.id = EcsUiCombo, .src.id = vsync, .inout = EcsIn},
					},
					.events = {EcsUiOnComboChanged},
					.callback = on_hdr_vsync_changed,
				});
			}
		}
	}
}

[[nodiscard]]
static const char *state_string(const input_state_t state)
{
	switch (state)
	{
		case STATE_UP: return "Up";
		case STATE_PRESSED: return "Pressed";
		case STATE_DOWN: return "Down";
		default: return nullptr;
	}
}

static void input_row(const input_row_data_t *data, const char *name, const input_state_t state)
{
	ui_label(data->world, data->parent, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, name);
	ui_label(data->world, data->parent, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, state_string(state));
}

static void keyboard_input_row(void *userdata, const SDL_PropertiesID props, const char *name)
{
	const SDL_Keycode keycode = SDL_strtol(name, nullptr, 16);
	input_row(userdata, SDL_GetKeyName(keycode), SDL_GetNumberProperty(props, name, 0));
}

static void mouse_input_row(void *userdata, const SDL_PropertiesID props, const char *name)
{
	const SDL_MouseButtonFlags button = SDL_strtol(name, nullptr, 16);
	input_row(userdata, mouse_button_name(button), SDL_GetNumberProperty(props, name, 0));
}

static void gamepad_button_input_row(void *userdata, const SDL_PropertiesID props, const char *name)
{
	const SDL_GamepadButton button = SDL_strtol(name, nullptr, 16);
	input_row(userdata, gamepad_button_name(button), SDL_GetNumberProperty(props, name, 0));
}

static void gamepad_label_input_row(void *userdata, const SDL_PropertiesID props, const char *name)
{
	const SDL_GamepadButtonLabel label = SDL_strtol(name, nullptr, 16);
	input_row(userdata, gamepad_button_label_name(label), SDL_GetNumberProperty(props, name, 0));
}

static void name_map_row(void *userdata, [[maybe_unused]] const SDL_PropertiesID props, const char *name)
{
	const input_row_data_t *data = userdata;

	ui_label(data->world, data->parent, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, name);

	const input_state_t state = input_state(data->input, name, 0, false);
	ui_label(data->world, data->parent, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, state_string(state));

	const float axis = input_axis(data->input, name, 0);
	ui_label(data->world, data->parent, nullptr, UI_TEXT_ALIGN_MIDDLE_LEFT, "%5.2f", axis);
}

static void update_debug_window(ecs_iter_t *iter)
{
	const time_stats_t *time_stats = ecs_field(iter, time_stats_t, 0);
	const camera_t *camera = ecs_field(iter, camera_t, 1);
	const b3BodyId body_id = *ecs_field(iter, b3BodyId, 2);

	ui_label_t *fps_label = ecs_get_mut_id(iter->stage, entity_fps, EcsUiLabel);
	const int sub_steps = physics_sub_step_count(time_stats->fps);
	ui_label_set_text(fps_label, "%-3u (%-5.2f ms, %-1d %-5s)",
		time_stats->fps, iter->delta_time * 1'000,
		sub_steps, sub_steps == 1 ? "step" : "steps"
	);

	ui_label_t *camera_label = ecs_get_mut_id(iter->stage, entity_camera, EcsUiLabel);
	const b3Vec3 positon = vector3f_to_b3vec3(camera->position);
	ui_label_set_text(camera_label, "%-6.2f %-6.2f %-6.2f %-6.2f",
		positon.x, positon.y, positon.z, b3Length(positon));

	ui_label_t *target_label = ecs_get_mut_id(iter->stage, entity_target, EcsUiLabel);
	const b3Vec3 target = vector3f_to_b3vec3(camera->target);
	ui_label_set_text(target_label, "%-6.2f %-6.2f %-6.2f %-6.2f",
		target.x, target.y, target.z, b3Length(target));

	ui_label_t *position_label = ecs_get_mut_id(iter->stage, entity_position, EcsUiLabel);
	const b3Vec3 position = b3Body_GetPosition(body_id);
	ui_label_set_text(position_label, "%-6.2f %-6.2f %-6.2f %-6.2f",
		position.x, position.y, position.z, b3Length(position));

	ui_label_t *velocity_label = ecs_get_mut_id(iter->stage, entity_velocity, EcsUiLabel);
	const b3Vec3 velocity = b3Body_GetLinearVelocity(body_id);
	ui_label_set_text(velocity_label, "%-6.2f %-6.2f %-6.2f %-6.2F",
		velocity.x, velocity.y, velocity.z, b3Length(velocity));

	ui_label_t *rotation_label = ecs_get_mut_id(iter->stage, entity_rotation, EcsUiLabel);
	const b3Quat rotation = b3Body_GetRotation(body_id);
	ui_label_set_text(rotation_label, "%-6.2f %-6.2f %-6.2f %-6.2f",
		rotation.v.x, rotation.v.y, rotation.v.z, rotation.s);
}

#ifdef FLECS_STATS
static void update_stats_window(ecs_iter_t *iter)
{
	const EcsWorldSummary *world_summary = ecs_field(iter, EcsWorldSummary, 0);

	ui_label_t *entities_label = ecs_get_mut_id(iter->stage, entity_entities, EcsUiLabel);
	ui_label_set_text(entities_label, "%"SDL_PRIs64, world_summary->entity_count);

	ui_label_t *tables_label = ecs_get_mut_id(iter->stage, entity_tables, EcsUiLabel);
	ui_label_set_text(tables_label, "%"SDL_PRIs64, world_summary->table_count);

	ui_label_t *systems_label = ecs_get_mut_id(iter->stage, entity_systems, EcsUiLabel);
	ui_label_set_text(systems_label, "%"SDL_PRIs64, world_summary->systems_ran_frame);

	ui_label_t *observers_label = ecs_get_mut_id(iter->stage, entity_observers, EcsUiLabel);
	ui_label_set_text(observers_label, "%"SDL_PRIs64, world_summary->observers_ran_frame);

	ui_label_t *queries_label = ecs_get_mut_id(iter->stage, entity_queries, EcsUiLabel);
	ui_label_set_text(queries_label, "%"SDL_PRIs64, world_summary->queries_ran_frame);

	ui_label_t *commands_label = ecs_get_mut_id(iter->stage, entity_commands, EcsUiLabel);
	ui_label_set_text(commands_label, "%"SDL_PRIs64, world_summary->command_count_frame);
}
#endif

static void update_input_window(ecs_iter_t *iter)
{
	const input_t input = *ecs_field(iter, input_t, 0);

	const ui_combo_t *source_combo = ecs_get_id(iter->stage, entity_input_source, EcsUiCombo);
	ui_row_t *row = ecs_get_mut_id(iter->stage, entity_input_container, EcsUiRow);

	ecs_iter_t children = ecs_children(iter->stage, entity_input_container);
	while (ecs_children_next(&children))
	{
		for (Sint32 i = 0; i < children.count; i++)
		{
			ecs_delete(iter->stage, children.entities[i]);
		}
	}
	ecs_iter_fini(&children);

	if (source_combo->selected == 4) // Name map
	{
		row->columns = 3;
		row->ratio[0] = 0.5F;
		row->ratio[1] = 0.3F;
		row->ratio[2] = 0.2F;
	}
	else
	{
		row->columns = 2;
		row->ratio[0] = 0.6F;
		row->ratio[1] = 0.4F;
	}

	input_row_data_t row_data = {
		.world = iter->stage,
		.parent = entity_input_container,
		.input = input,
	};

	switch (source_combo->selected)
	{
		case 0:
			SDL_EnumerateProperties(input.key_map, keyboard_input_row, &row_data);
			break;

		case 1:
			SDL_EnumerateProperties(input.button_map, mouse_input_row, &row_data);
			break;

		case 2:
			// Maybe don't assume player 1? It's just debug though
			SDL_EnumerateProperties(input.gamepad_button_maps[0], gamepad_button_input_row, &row_data);
			break;

		case 3:
			// Maybe don't assume player 1? It's just debug though
			SDL_EnumerateProperties(input.gamepad_label_maps[0], gamepad_label_input_row, &row_data);
			break;

		case 4:
			SDL_EnumerateProperties(input.name_map, name_map_row, &row_data);
			break;

		default:
			break;
	}
}

static void init_debug_overlay(ecs_world_t *stage)
{
	ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsInit), .inout = EcsInOutNone},
			(ecs_term_t){.id = ecs_singleton_id(EcsEngineConfig), .inout = EcsIn},
		},
		.events = {EcsOnSet},
		.yield_existing = true,
		.callback = build_ui,
	});

	const ecs_entity_t entity_update_debug_window = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdateDebugWindow",
	});
	ecs_add_id(stage, entity_update_debug_window, ecs_phase(Update));

	const ecs_entity_t player = ecs_lookup(stage, "Player");

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_debug_window,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsTimeStats), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsIn},
			(ecs_term_t){.id = EcsPhysicsBody, .src.id = player, .inout = EcsIn},
		},
		.callback = update_debug_window,
	});

#ifdef FLECS_STATS
	const ecs_entity_t entity_update_stats_window = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdateStatsWindow",
	});
	ecs_add_id(stage, entity_update_stats_window, ecs_phase(Update));

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_stats_window,
		.query.terms = {
			(ecs_term_t){.id = ecs_id(EcsWorldSummary), .inout = EcsIn},
		},
		.callback = update_stats_window,
	});
#endif

	const ecs_entity_t entity_update_input_window = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdateInputWindow",
	});
	ecs_add_id(stage, entity_update_input_window, ecs_phase(Update));

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_input_window,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsInput), .inout = EcsIn},
		},
		.callback = update_input_window,
	});
}

static void update_camera_rotation(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	if (!SDL_GetWindowRelativeMouseMode(window))
	{
		return;
	}

	const input_t input = *ecs_field(iter, input_t, 1);
	camera_t *camera = ecs_field(iter, camera_t, 2);

	const vector2f_t mouse = input_mouse_delta(input);
	camera_rotate_x(camera, -(mouse.x * mouse_sensitivity));
	camera_rotate_y(camera, -(mouse.y * mouse_sensitivity));

	camera_rotate_x(camera,
		(input_axis(input, "look_left", 0)
			- input_axis(input, "look_right", 0))
		* gamepad_sensitivity
	);
	camera_rotate_y(camera,
		(input_axis(input, "look_up", 0)
			- input_axis(input, "look_down", 0))
		* gamepad_sensitivity
	);
}

static void update_player_movement(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	if (!SDL_GetWindowRelativeMouseMode(window))
	{
		return;
	}

	const camera_t *camera = ecs_field(iter, camera_t, 1);
	const input_t input = *ecs_field(iter, input_t, 2);
	const physics_config_t physics_config = *ecs_field(iter, physics_config_t, 3);

	const b3BodyId body_id = *ecs_field(iter, b3BodyId, 4);

	const b3Vec3 velocity = b3Body_GetLinearVelocity(body_id);

	vector3f_t move_forward = vector3f_normalize(camera_forward(camera));
	move_forward.y = 0.F;
	move_forward = vector3f_normalize(move_forward);

	const vector3f_t move_right = vector3f_normalize(camera_right(camera));

	vector3f_t target = vector3f_zero();

	const float axis_forward = input_axis(input, "move_forward", 0);
	if (axis_forward > 0.F)
	{
		target = vector3f_add(target, vector3f_scale(move_forward, axis_forward));
	}

	const float axis_backward = input_axis(input, "move_backward", 0);
	if (axis_backward > 0.F)
	{
		target = vector3f_sub(target, vector3f_scale(move_forward, axis_backward));
	}

	const float axis_left = input_axis(input, "move_left", 0);
	if (axis_left > 0.F)
	{
		target = vector3f_sub(target, vector3f_scale(move_right, axis_left));
	}

	const float axis_right = input_axis(input, "move_right", 0);
	if (axis_right > 0.F)
	{
		target = vector3f_add(target, vector3f_scale(move_right, axis_right));
	}

	if (!vector3f_is_zero(target))
	{
		target = vector3f_scale(target, physics_config.move_speed);
		target.y = velocity.y;
	}

	if (input_is_pressed(input, "jump", 0)
		&& velocity.y > -0.1F && velocity.y < 0.1F)
	{
		target.y = physics_config.jump_speed;
	}

	if (!vector3f_is_zero(target))
	{
		b3Body_SetLinearVelocity(body_id, vector3f_to_b3vec3(target));
	}
}

static void update_player_shoot(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	if (!SDL_GetWindowRelativeMouseMode(window))
	{
		return;
	}

	const input_t input = *ecs_field(iter, input_t, 1);
	if (!input_is_pressed(input, "shoot", 0))
	{
		return;
	}

	const b3WorldId world_id = *ecs_field(iter, b3WorldId, 2);
	const camera_t *camera = ecs_field(iter, camera_t, 3);

	const vector3f_t position = *ecs_field(iter, vector3f_t, 4);

	const ecs_entity_t entity = ecs_new(iter->stage);
	ecs_set_id(iter->stage, entity, prefab_model("bullet"));

	ecs_set_id(iter->stage, entity, EcsPosition,
		sizeof(vector3f_t), &position);

	const vector3f_t rotation = vector3f_zero();
	ecs_set_id(iter->stage, entity, EcsRotation,
		sizeof(vector3f_t), &rotation);

	const vector3f_t forward = vector3f_normalize(vector3f_sub(camera->target, position));
	const vector3f_t velocity = vector3f_scale(forward, firepower);

	// TODO: Make cylinder
	// TODO: Fix rotation

	b3BodyDef body_def = b3DefaultBodyDef();
	body_def.position = vector3f_to_b3vec3(position);
	body_def.linearVelocity = vector3f_to_b3vec3(velocity);
	body_def.type = b3_dynamicBody;
	b3BodyId body = b3CreateBody(world_id, &body_def);
	b3BoxHull box = b3MakeCubeHull(1.F);
	b3ShapeDef shape_def = b3DefaultShapeDef();
	shape_def.density = 1.F;
	shape_def.baseMaterial.friction = 0.3F;
	b3CreateHullShape(body, &shape_def, &box.base);

	ecs_set_id(iter->stage, entity, EcsPhysicsBody,
		sizeof(b3BodyId), &body);
}

static void update_camera_position(ecs_iter_t *iter)
{
	camera_t *camera = ecs_field(iter, camera_t, 0);
	const b3BodyId body_id = *ecs_field(iter, b3BodyId, 1);

	const b3Vec3 player_position = b3Body_GetPosition(body_id);
	const vector3f_t camera_dir = vector3f_sub(camera->target, camera->position);
	camera->position = vector3f_from_b3vec3(player_position);
	camera->target = vector3f_add(camera->position, camera_dir);
}

static void update_weapon_projection(ecs_iter_t *iter)
{
	const camera_t *camera = ecs_field(iter, camera_t, 0);
	vector3f_t *position = ecs_field(iter, vector3f_t, 1);
	vector3f_t *rotation = ecs_field(iter, vector3f_t, 2);
	projection_t *projection = ecs_field(iter, projection_t, 5);

	const vector3f_t forward_n = vector3f_normalize(vector3f_sub(camera->target, camera->position));
	const vector3f_t right_n = vector3f_normalize(vector3f_cross(forward_n, camera->up));
	const vector3f_t up_n = vector3f_normalize(camera->up);

	vector3f_t weapon_position = camera->position;
	weapon_position = vector3f_add(weapon_position, vector3f_scale(forward_n, 0.2F));
	weapon_position = vector3f_add(weapon_position, vector3f_scale(right_n, 0.25F));
	weapon_position = vector3f_add(weapon_position, vector3f_scale(up_n, -0.2F));

	*position = weapon_position;
	*rotation = (vector3f_t){
		.x = SDL_asinf(forward_n.y),
		.y = SDL_atan2f(-forward_n.z, forward_n.x) - (SDL_PI_F * 0.5F),
		.z = 0.0F,
	};
	projection->rebuild = true; // TODO: Maybe do this in an observer or something
}

static void init_player_input(ecs_world_t *stage)
{
	const ecs_entity_t entity_update_camera_rotation = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdateCameraRotation",
	});
	ecs_add_id(stage, entity_update_camera_rotation, ecs_phase(Update));

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_camera_rotation,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
			(ecs_term_t){.id = ecs_singleton_id(EcsInput), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsInOut},
		},
		.callback = update_camera_rotation,
	});

	const ecs_entity_t entity_update_player_movement = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdatePlayerMovement",
	});
	ecs_add_id(stage, entity_update_player_movement, ecs_phase(Update));

	const ecs_entity_t player = ecs_lookup(stage, "Player");

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_player_movement,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsInput), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsPhysicsConfig), .inout = EcsIn},
			(ecs_term_t){.id = EcsPhysicsBody, .src.id = player, .inout = EcsIn},
		},
		.callback = update_player_movement,
	});

	const ecs_entity_t entity_update_player_shoot = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdatePlayerShoot",
	});
	ecs_add_id(stage, entity_update_player_shoot, ecs_phase(Update));

	const ecs_entity_t blaster = ecs_lookup(stage, "Blaster");

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_player_shoot,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
			(ecs_term_t){.id = ecs_singleton_id(EcsInput), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsPhysicsWorld), .inout = EcsIn},
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsIn},
			(ecs_term_t){.id = EcsPosition, .src.id = blaster, .inout = EcsIn},
		},
		.callback = update_player_shoot,
	});

	const ecs_entity_t entity_update_camera_position = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdatePlayerCamera",
	});
	ecs_add_id(stage, entity_update_camera_position, ecs_phase(Update));

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_camera_position,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsInOut},
			(ecs_term_t){.id = EcsPhysicsBody, .src.id = player, .inout = EcsInOut},
		},
		.callback = update_camera_position,
	});

	const ecs_entity_t entity_update_weapon_projection = ecs_entity_init(stage, &(ecs_entity_desc_t){
		.name = "UpdateWeaponProjection",
	});
	ecs_add_id(stage, entity_update_weapon_projection, ecs_phase(Update));

	ecs_system_init(ecs_world(), &(ecs_system_desc_t){
		.entity = entity_update_weapon_projection,
		.query.terms = {
			(ecs_term_t){.id = ecs_singleton_id(EcsCamera), .inout = EcsIn},
			(ecs_term_t){.id = EcsPosition, .src.id = blaster, .inout = EcsInOut},
			(ecs_term_t){.id = EcsRotation, .src.id = blaster, .inout = EcsInOut},
			(ecs_term_t){.id = ecs_pair(EcsChildOf, blaster), .src.name = "$model", .inout = EcsInOutNone},
			(ecs_term_t){.first.id = EcsChildOf, .second.name = "$model", .src.name = "$node", .inout = EcsInOutNone},
			(ecs_term_t){.id = EcsProjection, .src.name = "$node", .inout = EcsInOut},
		},
		.callback = update_weapon_projection,
	});
}

void game_init(ecs_world_t *stage)
{
	init_scene();
	init_debug_overlay(stage);
	init_player_input(stage);
}
