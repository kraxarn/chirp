#include "args.h"
#include "ecs.h"
#include "model.h"
#include "resources.h"
#include "shader.h"
#include "ecs/components.h"
#include "ecs/events.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"
#include "chirp/ecs/modules.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include <stddef.h>

static void create_gpu_device(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	const arg_values_t args = *ecs_field(iter, arg_values_t, 1);

	const SDL_PropertiesID props = SDL_CreateProperties();
	if (props == 0)
	{
		ecs_set_error(iter->stage, "Memory error", SDL_GetError());
		return;
	}

	SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, args.gpu_driver);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN, args.prefer_low_power);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, args.gpu_debug_mode);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_VERBOSE_BOOLEAN, args.gpu_debug_mode);

	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);

#ifdef SDL_PROP_GPU_DEVICE_CREATE_SHADERS_WGSL_BOOLEAN
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_WGSL_BOOLEAN, true);
#endif

	// Disable unused features for higher compatibility
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, true);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);

	SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(props);
	if (device == nullptr)
	{
		ecs_set_error(iter->stage, "GPU error", SDL_GetError());
		return;
	}

	if (!SDL_ClaimWindowForGPUDevice(device, window))
	{
		ecs_set_error(iter->stage, "Window error", SDL_GetError());
		SDL_DestroyGPUDevice(device);
		return;
	}

	ecs_set_id(ecs_world(), ecs_singleton(EcsGpuDevice),
		sizeof(SDL_GPUDevice*), (const void*) &device);
}

static void enable_vsync(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 1);

	if (!SDL_SetGPUSwapchainParameters(device, window,
		SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC))
	{
		SDL_LogWarn(LOG_CATEGORY_CORE, "VSync not supported: %s", SDL_GetError());
	}
}

static SDL_GPUTexture *create_depth_texture(SDL_GPUDevice *device,
	const vector2i_t size, ecs_world_t *world)
{
	const SDL_GPUTextureCreateInfo create_info = {
		.type = SDL_GPU_TEXTURETYPE_2D,
		.width = size.x,
		.height = size.y,
		.layer_count_or_depth = 1,
		.num_levels = 1,
		.sample_count = SDL_GPU_SAMPLECOUNT_1,
		.format = SDL_GPU_TEXTUREFORMAT_D16_UNORM,
		.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET
	};

	SDL_GPUTexture *depth_texture = SDL_CreateGPUTexture(device, &create_info);
	if (depth_texture == nullptr)
	{
		ecs_set_error(world, "Depth texture error", SDL_GetError());
		return nullptr;
	}

	return depth_texture;
}

static void set_depth_texture(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 1);

	vector2i_t size;
	if (!SDL_GetWindowSize(window, &size.x, &size.y))
	{
		ecs_set_error(iter->stage, "Window error", SDL_GetError());
		return;
	}

	SDL_GPUTexture *depth_texture = create_depth_texture(device, size, iter->stage);
	if (depth_texture == nullptr)
	{
		return;
	}

	ecs_set_id(ecs_world(), ecs_singleton(EcsDepthTexture),
		sizeof(SDL_GPUTexture*), (const void*) &depth_texture);
}

static void load_default_shaders(ecs_iter_t *iter)
{
	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 0);

	SDL_IOStream *vertex_source;
	SDL_IOStream *fragment_source;

	switch (shader_format(device))
	{
		case SDL_GPU_SHADERFORMAT_MSL:
			vertex_source = res_shader_default_vert_msl();
			fragment_source = res_shader_default_frag_msl();
			break;

		case SDL_GPU_SHADERFORMAT_SPIRV:
			vertex_source = res_shader_default_vert_spv();
			fragment_source = res_shader_default_frag_spv();
			break;

		case SDL_GPU_SHADERFORMAT_DXIL:
			vertex_source = res_shader_default_vert_dxil();
			fragment_source = res_shader_default_frag_dxil();
			break;

#ifdef SDL_GPU_SHADERFORMAT_WGSL
		case SDL_GPU_SHADERFORMAT_WGSL:
			vertex_source = res_shader_default_vert_wgsl();
			fragment_source = res_shader_default_frag_wgsl();
			break;
#endif

		default:
			ecs_set_error(iter->stage, "Shader error", SDL_GetError());
			return;
	}

	SDL_GPUShader *vertex_shader = load_shader(device, vertex_source,
		SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);

	if (vertex_shader == nullptr)
	{
		ecs_set_error(iter->stage, "Shader error", SDL_GetError());
		return;
	}

	SDL_GPUShader *fragment_shader = load_shader(device, fragment_source,
		SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);

	if (fragment_shader == nullptr)
	{
		ecs_set_error(iter->stage, "Shader error", SDL_GetError());
		return;
	}

	ecs_set_id(ecs_world(), ecs_singleton(EcsVertexShader),
		sizeof(SDL_GPUShader**), (const void*) &vertex_shader);

	ecs_set_id(ecs_world(), ecs_singleton(EcsFragmentShader),
		sizeof(SDL_GPUShader**), (const void*) &fragment_shader);
}

static void create_default_pipeline(ecs_iter_t *iter)
{
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 0);
	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 1);
	SDL_GPUShader *vertex_shader = *ecs_field(iter, SDL_GPUShader*, 2);
	SDL_GPUShader *fragment_shader = *ecs_field(iter, SDL_GPUShader*, 3);

	const SDL_GPUGraphicsPipelineCreateInfo create_info = {
		.target_info = (SDL_GPUGraphicsPipelineTargetInfo){
			.num_color_targets = 1,
			.color_target_descriptions = (SDL_GPUColorTargetDescription[]){
				(SDL_GPUColorTargetDescription){
					.format = SDL_GetGPUSwapchainTextureFormat(device, window),
					.blend_state = (SDL_GPUColorTargetBlendState){
						.enable_blend = true,
						.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
						.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
						.color_blend_op = SDL_GPU_BLENDOP_ADD,
						.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
						.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
						.alpha_blend_op = SDL_GPU_BLENDOP_ADD,
					},
				}
			},
			.has_depth_stencil_target = true,
			.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM,
		},
		.depth_stencil_state = (SDL_GPUDepthStencilState){
			.enable_depth_test = true,
			.enable_depth_write = true,
			.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
		},
		.vertex_input_state = (SDL_GPUVertexInputState){
			.num_vertex_buffers = 1,
			.vertex_buffer_descriptions = (SDL_GPUVertexBufferDescription[]){
				(SDL_GPUVertexBufferDescription){
					.slot = 0,
					.pitch = sizeof(vertex_t),
					.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
				},
			},
			.num_vertex_attributes = 4,
			.vertex_attributes = (SDL_GPUVertexAttribute[]){
				// Position
				(SDL_GPUVertexAttribute){
					.location = 0,
					.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
					.offset = offsetof(vertex_t, position),
				},
				// Normal
				(SDL_GPUVertexAttribute){
					.location = 1,
					.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
					.offset = offsetof(vertex_t, normal),
				},
				// Texture coordinate
				(SDL_GPUVertexAttribute){
					.location = 2,
					.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
					.offset = offsetof(vertex_t, tex_coord),
				},
				// Colour
				(SDL_GPUVertexAttribute){
					.location = 3,
					.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
					.offset = offsetof(vertex_t, color),
				},
			},
		},
		.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.rasterizer_state = (SDL_GPURasterizerState){
			.cull_mode = SDL_GPU_CULLMODE_BACK,
		},
		.vertex_shader = vertex_shader,
		.fragment_shader = fragment_shader,
	};

	SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(device, &create_info);

	if (pipeline == nullptr)
	{
		ecs_set_error(iter->stage, "Pipeline error", SDL_GetError());
		return;
	}

	ecs_set_id(ecs_world(), ecs_singleton(EcsGpuGraphicsPipeline),
		sizeof(SDL_GPUGraphicsPipeline*), (const void*) &pipeline);
}

static void resize_depth_texture(ecs_iter_t *iter)
{
	const SDL_WindowEvent *event = ecs_field(iter, SDL_WindowEvent, 0);
	const vector2i_t size = {
		.x = event->data1,
		.y = event->data2,
	};

	SDL_GPUDevice *device = *ecs_field(iter, SDL_GPUDevice*, 1);
	SDL_GPUTexture **depth_texture = ecs_field(iter, SDL_GPUTexture*, 2);

	SDL_ReleaseGPUTexture(device, *depth_texture);
	*depth_texture = create_depth_texture(device, size, iter->stage);
}

void ecs_add_gpu()
{
	ecs_scope(ecs_world(), EcsChirpObserver)
	{
		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "CreateGpuDevice"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsArgs), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = create_gpu_device,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "EnableVsync"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsInOut}
			},
			.events = {EcsOnSet},
			.callback = enable_vsync,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "SetDepthTexture"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsInOut}
			},
			.events = {EcsOnSet},
			.callback = set_depth_texture,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "ResizeDepthTexture"
			}),
			.query.terms = {
				(ecs_term_t){.id = EcsWindowEvent, .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsDepthTexture), .inout = EcsInOut},
			},
			.events = {EcsOnWindowResized},
			.callback = resize_depth_texture,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "LoadDefaultShaders"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsInOut}
			},
			.events = {EcsOnSet},
			.callback = load_default_shaders,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "CreateDefaultPipeline"
			}),
			.query.terms = {
				(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsIn},
				(ecs_term_t){.id = ecs_singleton_id(EcsGpuDevice), .inout = EcsIn},
				(ecs_term_t){.id = ecs_singleton_id(EcsVertexShader), .inout = EcsIn},
				(ecs_term_t){.id = ecs_singleton_id(EcsFragmentShader), .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = create_default_pipeline,
		});
	}
}
