#include "ecs.h"
#include "args.h"
#include "camera.h"
#include "engineconfig.h"
#include "model.h"
#include "nkui.h"
#include "physicsconfig.h"
#include "timestats.h"
#include "ecs/components.h"
#include "ecs/entities.h"
#include "ecs/events.h"
#include "ecs/tags.h"
#include "ecs/ui.h"

#include "chirp/ecs.h"
#include "flecs.h"
#include "chirp/ecsosapi.h"
#include "chirp/ecsutils.h"
#include "chirp/logcategory.h"
#include "chirp/matrix.h"
#include "chirp/vector.h"
#include "chirp/windowconfig.h"
#include "chirp/ecs/components.h"
#include "chirp/ecs/modules.h"
#include "flecs/addons/meta.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_cpuinfo.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

static ecs_entity_t phase(const char *name)
{
	const ecs_entity_t entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = name,
	});
	ecs_add_id(ecs_world(), entity, EcsPhase);

	return entity;
}

static void phase_depend(const ecs_entity_t source, const ecs_entity_t target)
{
	ecs_add_pair(ecs_world(), source, EcsDependsOn, target);
}

static void create_pipeline()
{
	const ecs_pipeline_desc_t pipeline_desc = {
		.query.terms = {
			(ecs_term_t){
				.id = EcsSystem,
			},
			(ecs_term_t){
				.id = EcsPhase,
				.src.id = EcsCascade,
				.trav = EcsDependsOn,
			},
		},
	};
	const ecs_entity_t pipeline = ecs_pipeline_init(ecs_world(), &pipeline_desc);
	ecs_set_pipeline(ecs_world(), pipeline);

	EcsPhaseUpdateBegin = phase("UpdateBegin");
	EcsPhaseUpdate = phase("Update");
	EcsPhaseUpdateEnd = phase("UpdateEnd");
	EcsPhasePhysicsUpdate = phase("PhysicsUpdate");
	EcsPhasePhysicsSync = phase("PhysicsSync");
	EcsPhaseRenderBegin = phase("RenderBegin");
	EcsPhaseRender = phase("Render");
	EcsPhaseRenderEnd = phase("RenderEnd");

	phase_depend(EcsPhaseUpdate, EcsPhaseUpdateBegin);
	phase_depend(EcsPhaseUpdateEnd, EcsPhaseUpdate);
	phase_depend(EcsPhasePhysicsUpdate, EcsPhaseUpdateEnd);
	phase_depend(EcsPhasePhysicsSync, EcsPhasePhysicsUpdate);
	phase_depend(EcsPhaseRenderBegin, EcsPhasePhysicsSync);
	phase_depend(EcsPhaseRender, EcsPhaseRenderBegin);
	phase_depend(EcsPhaseRenderEnd, EcsPhaseRender);
}

[[nodiscard]]
static ecs_entity_t entity(const char *name)
{
	return ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
		.name = name,
	});
}

static ecs_entity_t tag(const char *name)
{
	const ecs_entity_desc_t entity_desc = {
		.name = name,
	};

	const ecs_entity_t entity = ecs_entity_init(ecs_world(), &entity_desc);
	SDL_assert(entity != 0);
	return entity;
}

static void add_events()
{
	EcsOnMouseButton = entity("OnMouseButton");
	EcsMouseButtonEvent = component("MouseButtonEvent", SDL_MouseButtonEvent);

	EcsOnKey = entity("OnKey");
	EcsKeyboardEvent = component("KeyboardEvent", SDL_KeyboardEvent);

	EcsOnWindowResized = entity("OnWindowResized");
	EcsWindowEvent = component("WindowEvent", SDL_WindowEvent);

	ecs_scope(ecs_world(), EcsChirpUi)
	{
		EcsUiOnComboChanged = entity("OnComboChanged");
	}
}

static void add_modules()
{
	ecs_scope(ecs_world(), EcsChirp)
	{
		EcsInstanceOf = entity("InstanceOf");

		EcsScene = tag("Scene");

		EcsVector2i = component("Vector2i", vector2i_t);
		EcsVector2f = component("Vector2f", vector2f_t);
		EcsVector3f = component("Vector3f", vector3f_t);
		EcsVector4f = component("Vector4f", vector4f_t);

		EcsRotation = component("Rotation", vector3f_t);
		EcsPosition = component("Position", vector3f_t);
		EcsScale = component("Scale", vector3f_t);

		EcsWindow = component("Window", SDL_Window*);
		EcsCamera = component("Camera", camera_t);
		EcsPhysicsConfig = component("PhysicsConfig", physics_config_t);
		EcsModel = component("Model", model_t);
		EcsProjection = component("Projection", projection_t);
		EcsViewProjection = component("ViewProjection", matrix4x4_t);
		EcsWorldTransform = component("WorldTransform", matrix4x4_t);
		EcsModelInstance = component("ModelInstance", model_descriptor_t);
		EcsModelScene = component("ModelScene", model_descriptor_t);
	}

	ecs_scope(ecs_world(), EcsChirpConfig)
	{
		EcsTimeStats = component("TimeStats", time_stats_t);
		EcsWindowConfig = component("WindowConfig", window_config_t);
		EcsEngineConfig = component("EngineConfig", engine_config_t);
		EcsArgs = component("Args", arg_values_t);
	}

	ecs_scope(ecs_world(), EcsChirpRendering)
	{
		EcsGpuDevice = component("GpuDevice", SDL_GPUDevice*);
		EcsGpuGraphicsPipeline = component("GpuGraphicsPipeline", SDL_GPUGraphicsPipeline*);
		EcsDepthTexture = component("DepthTexture", SDL_GPUTexture*);
		EcsGpuCommandBuffer = component("GpuCommandBuffer", SDL_GPUCommandBuffer*);
		EcsGpuRenderPass = component("GpuRenderPass", SDL_GPURenderPass*);
		EcsSwapchainTexture = component("SwapchainTexture", SDL_GPUTexture*);
		EcsSwapchainTextureSize = component("SwapchainTextureSize", vector2f_t);
		EcsVertexShader = component("VertexShader", SDL_GPUShader*);
		EcsFragmentShader = component("FragmentShader", SDL_GPUShader*);
		EcsClearColor = component("ClearColor", SDL_FColor);
	}

	ecs_scope(ecs_world(), EcsChirpUi)
	{
		EcsNkContext = component("NkContext", nkui_context_t);
		EcsUiTitle = component("Title", ui_title_t);
		EcsUiWindow = component("Window", nk_rect_t);
		EcsUiRow = component("Row", ui_row_t);
		EcsUiTextAlign = component("TextAlign", ui_text_align_t);
		EcsUiLabel = component("Label", ui_label_t);
		EcsUiCombo = component("Combo", ui_combo_t);
		EcsUiEditString = component("EditString", ui_edit_string_t);
		EcsUiBackgroundColor = component("BackgroundColor", nk_color_t);

		EcsUiBorder = tag("Border");
		EcsUiMovable = tag("Movable");
		EcsUiScalable = tag("Scalable");
		EcsUiClosable = tag("Closable");
		EcsUiMinimizable = tag("Minimizable");
		EcsUiNoScrollbar = tag("NoScrollbar");
		EcsUiScrollAutoHide = tag("ScrollAutoHide");
	}

	ecs_scope(ecs_world(), EcsChirpPipeline)
	{
		create_pipeline();
	}

	ecs_scope(ecs_world(), EcsChirpEvent)
	{
		add_events();
	}

#ifdef FLECS_META
	// chirp
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsVector2i,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_i32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_i32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsVector2f,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsVector3f,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "z", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsVector4f,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "z", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "w", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsRotation,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "z", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsPosition,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "z", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsScale,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "z", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsCamera,
		.members = {
			(ecs_member_t){.name = "position", .type = EcsVector3f},
			(ecs_member_t){.name = "target", .type = EcsVector3f},
			(ecs_member_t){.name = "up", .type = EcsVector3f},
			(ecs_member_t){.name = "fov_y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "near_plane", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "far_plane", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsPhysicsConfig,
		.members = {
			(ecs_member_t){.name = "move_speed", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "max_move_speed", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "gravity_y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "jump_speed", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsProjection,
		.members = {
			(ecs_member_t){.name = "rebuild", .type = ecs_id(ecs_bool_t)},
			(ecs_member_t){.name = "value", .type = ecs_id(ecs_f32_t), .count = 16},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsViewProjection,
		.members = {
			(ecs_member_t){.name = "value", .type = ecs_id(ecs_f32_t), .count = 16},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsWorldTransform,
		.members = {
			(ecs_member_t){.name = "value", .type = ecs_id(ecs_f32_t), .count = 16},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsModelInstance,
		.members = {
			(ecs_member_t){.name = "name", .type = ecs_id(ecs_string_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsModelScene,
		.members = {
			(ecs_member_t){.name = "name", .type = ecs_id(ecs_string_t)},
		},
	});

	// chirp.config
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsTimeStats,
		.members = {
			(ecs_member_t){.name = "last_update", .type = ecs_id(ecs_u64_t)},
			(ecs_member_t){.name = "fps", .type = ecs_id(ecs_u16_t)},
			(ecs_member_t){.name = "count", .type = ecs_id(ecs_u16_t)},
			(ecs_member_t){.name = "duration", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "dt", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsWindowConfig,
		.members = {
			(ecs_member_t){.name = "title", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "size", .type = EcsVector2i},
			(ecs_member_t){.name = "fullscreen", .type = ecs_id(ecs_bool_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsEngineConfig,
		.members = {
			(ecs_member_t){.name = "name", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "version", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "identifier", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "build_type", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "compiler", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "debug", .type = ecs_id(ecs_bool_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsArgs,
		.members = {
			(ecs_member_t){.name = "prefer_low_power", .type = ecs_id(ecs_bool_t)},
			(ecs_member_t){.name = "gpu_debug_mode", .type = ecs_id(ecs_bool_t)},
			(ecs_member_t){.name = "log_priorities", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "video_driver", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "audio_driver", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "gpu_driver", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "allow_screensaver", .type = ecs_id(ecs_bool_t)},
			(ecs_member_t){.name = "fatal_error_message_box", .type = ecs_id(ecs_bool_t)},
			(ecs_member_t){.name = "ecs_threading", .type = ecs_id(ecs_string_t)},
			(ecs_member_t){.name = "ecs_threads", .type = ecs_id(ecs_i64_t)},
			(ecs_member_t){.name = "physics_threads", .type = ecs_id(ecs_i64_t)},
		},
	});

	// chirp.rendering
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsSwapchainTextureSize,
		.members = {
			(ecs_member_t){.name = "width", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "height", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsClearColor,
		.members = {
			(ecs_member_t){.name = "red", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "green", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "blue", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "alpha", .type = ecs_id(ecs_f32_t)},
		},
	});

	// chirp.ui
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiTitle,
		.members = {
			(ecs_member_t){.name = "value", .type = ecs_id(ecs_char_t), .count = ui_title_max_length},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiWindow,
		.members = {
			(ecs_member_t){.name = "x", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "y", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "w", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "h", .type = ecs_id(ecs_f32_t)},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiRow,
		.members = {
			(ecs_member_t){.name = "height", .type = ecs_id(ecs_f32_t)},
			(ecs_member_t){.name = "columns", .type = ecs_id(ecs_i32_t)},
			(ecs_member_t){.name = "ratio", .type = ecs_id(ecs_f32_t), .count = ui_row_max_columns},
			(ecs_member_t){.name = "widths", .type = ecs_id(ecs_f32_t), .count = ui_row_max_columns},
		},
	});
	ecs_bitmask_init(ecs_world(), &(ecs_bitmask_desc_t){
		.entity = EcsUiTextAlign,
		.constants = {
			(ecs_bitmask_constant_t){.name = "Left", .value = UI_TEXT_ALIGN_LEFT},
			(ecs_bitmask_constant_t){.name = "Centered", .value = UI_TEXT_ALIGN_CENTERED},
			(ecs_bitmask_constant_t){.name = "Right", .value = UI_TEXT_ALIGN_RIGHT},
			(ecs_bitmask_constant_t){.name = "Top", .value = UI_TEXT_ALIGN_TOP},
			(ecs_bitmask_constant_t){.name = "Middle", .value = UI_TEXT_ALIGN_MIDDLE},
			(ecs_bitmask_constant_t){.name = "Bottom", .value = UI_TEXT_ALIGN_BOTTOM},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiLabel,
		.members = {
			(ecs_member_t){.name = "text", .type = ecs_id(ecs_char_t), .count = ui_label_max_length},
			(ecs_member_t){.name = "align", .type = EcsUiTextAlign},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiCombo,
		.members = {
			(ecs_member_t){.name = "items", .type = ecs_id(ecs_char_t), .count = ui_combo_max_items * ui_combo_max_length},
			(ecs_member_t){.name = "count", .type = ecs_id(ecs_i32_t)},
			(ecs_member_t){.name = "selected", .type = ecs_id(ecs_i32_t)},
			(ecs_member_t){.name = "item_height", .type = ecs_id(ecs_i32_t)},
			(ecs_member_t){.name = "size", .type = EcsVector2f},
		},
	});
	ecs_struct_init(ecs_world(), &(ecs_struct_desc_t){
		.entity = EcsUiEditString,
		.members = {
			(ecs_member_t){.name = "buffer", .type = ecs_id(ecs_char_t), .count = ui_edit_string_max_length},
			(ecs_member_t){.name = "length", .type = ecs_id(ecs_i32_t)},
		},
	});
#endif
}

static void init_ecs([[maybe_unused]] ecs_iter_t *iter)
{
	ecs_os_api_t os_api = ecs_os_api_create();
	ecs_os_set_api(&os_api);

	// TODO: Currently broken
#ifndef SDL_PLATFORM_EMSCRIPTEN
	const arg_values_t *args = ecs_field(iter, arg_values_t, 1);
	const Sint32 threads = args->ecs_threads > 0
		? (Sint32) args->ecs_threads
		: SDL_GetNumLogicalCPUCores();

	if (SDL_strcasecmp(args->ecs_threading, "threads") == 0)
	{
		ecs_set_threads(ecs_world(), threads);
		SDL_LogInfo(LOG_CATEGORY_ECS, "Using %d threads", threads);
	}
	else if (SDL_strcasecmp(args->ecs_threading, "tasks") == 0)
	{
		ecs_set_task_threads(ecs_world(), threads);
		SDL_LogInfo(LOG_CATEGORY_ECS, "Using %d task threads", threads);
	}
	else
	{
		constexpr size_t buffer_len = 64;
		char buffer[buffer_len];
		SDL_snprintf(buffer, buffer_len, "Unknown threading type '%s'", args->ecs_threading);
		ecs_set_error("ECS initialisation failed", buffer);
	}
#endif

#ifdef FLECS_REST
	ecs_singleton_set(ecs_world(), EcsRest, {0});
#endif

#ifdef FLECS_STATS
	ECS_IMPORT(ecs_world(), FlecsStats);
#endif

#ifdef FLECS_SCRIPT_SHELL
	ECS_IMPORT(ecs_world(), FlecsScriptShell);
#endif
}

void ecs_create()
{
	ecs_create_default();
	add_modules();

	ecs_scope(ecs_world(), EcsChirpObserver)
	{
		// SDL has to initialise before we set up OS-specific stuff
		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "InitEcs"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsInit), .inout = EcsInOutNone},
				(ecs_term_t){.id = ecs_singleton_id(EcsArgs), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = init_ecs,
		});
	}
}

void ecs_destroy()
{
	ecs_destroy_default();
}
