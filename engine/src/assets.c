#include "chirp/assets.h"
#include "chirp/array.h"
#include "chirp/assetstream.h"
#include "chirp/gamepadaxis.h"
#include "chirp/gamepadbutton.h"
#include "chirp/gamepadbuttonlabel.h"
#include "chirp/input.h"
#include "chirp/inputconfig.h"
#include "chirp/json.h"
#include "chirp/logcategory.h"
#include "chirp/map.h"
#include "chirp/mousebutton.h"
#include "chirp/rendererconfig.h"
#include "chirp/windowconfig.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

typedef struct
{
	Uint16 flags;
	Uint32 offset;
	Uint32 size;
} file_descriptor_t;

// Supported version of nest
static constexpr Uint8 nest_version = 1;

[[nodiscard]]
static bool is_key(const char *json, const json_token_t *token, const char *key)
{
	return (bool) (token->type == JSON_STRING
		&& SDL_strncmp(json + token->start, key, token->end - token->start) == 0);
}

#define token_str(token) ((int) ((token)->end - (token)->start)), (json + (token)->start)

static bool parse_project_metadata(char *json, const json_token_t *token)
{
	for (int j = 0; j < (token + 1)->size; j++)
	{
		const json_token_t *key = token + 2 + (ptrdiff_t) (j * 2);
		const json_token_t *value = key + 1;

		const char *prop_name;
		if (is_key(json, key, "n")) // Name
		{
			prop_name = SDL_PROP_APP_METADATA_NAME_STRING;
		}
		else if (is_key(json, key, "v")) // Version
		{
			prop_name = SDL_PROP_APP_METADATA_VERSION_STRING;
		}
		else if (is_key(json, key, "i")) // Identifier
		{
			prop_name = SDL_PROP_APP_METADATA_IDENTIFIER_STRING;
		}
		else if (is_key(json, key, "c")) // Creator
		{
			prop_name = SDL_PROP_APP_METADATA_CREATOR_STRING;
		}
		else if (is_key(json, key, "o")) // Copyright
		{
			prop_name = SDL_PROP_APP_METADATA_COPYRIGHT_STRING;
		}
		else if (is_key(json, key, "u")) // URL
		{
			prop_name = SDL_PROP_APP_METADATA_URL_STRING;
		}
		else if (is_key(json, key, "t")) // Type
		{
			prop_name = SDL_PROP_APP_METADATA_TYPE_STRING;
		}
		else
		{
			SDL_SetError("Unknown metadata key: %.*s", token_str(key));
			return false;
		}

		json[value->end] = '\0';
		SDL_SetAppMetadataProperty(prop_name, json + value->start);
	}

	return true;
}

static bool parse_project_window(char *json, window_config_t *window_config,
	const json_token_t *tokens, const int token_count, const json_token_t *token)
{
	for (int i = (token + 1)->parent + 2; i < token_count; i++)
	{
		const json_token_t *key = tokens + i;

		if (key->start < (token + 1)->start || key->end > (token + 1)->end)
		{
			break;
		}

		const json_token_t *value = key + 1;

		if (is_key(json, key, "t")) // Title
		{
			const size_t title_size = value->end - value->start + 1;
			char *title = SDL_malloc(title_size);
			SDL_strlcpy(title, json + value->start, title_size);

			window_config->title = title;
		}
		else if (is_key(json, key, "s")) // Size
		{
			const long width = SDL_strtol(json + (value + 1)->start, nullptr, 10);
			const long height = SDL_strtol(json + (value + 2)->start, nullptr, 10);

			window_config->size.x = (int) width;
			window_config->size.y = (int) height;
		}
		else if (is_key(json, key, "f")) // Fullscreen
		{
			const bool fullscreen = SDL_strncmp(json + value->start, "true", 4) == 0;

			window_config->fullscreen = fullscreen;
		}
		else if (is_key(json, key, "i")) // Icon
		{
			// TODO: Icons are currently not supported
		}
		else
		{
			SDL_SetError("Unknown window key: %.*s", token_str(key));
			return false;
		}

		i += value->type == JSON_ARRAY ? 3 : 1;
	}

	return true;
}

static bool parse_project_input(const input_t input, char *json, const json_token_t *tokens,
	const int token_count, const json_token_t *token)
{
	const json_token_t *prev_parent = nullptr;

	input_config_t input_config = input_config_default();

	for (int i = (token + 1)->parent + 2; i < token_count; i++)
	{
		const json_token_t *key = tokens + i;

		if (key->start < (token + 1)->start || key->end > (token + 1)->end)
		{
			break;
		}

		if ((key + 1)->type == JSON_OBJECT)
		{
			i++;
			continue;
		}

		const json_token_t *parent = tokens + key->parent - 1;
		const json_token_t *value = key + 1;

		if (prev_parent != nullptr && parent != prev_parent)
		{
			json[prev_parent->end] = '\0';
			if (!input_add(input, json + prev_parent->start, input_config))
			{
				return false;
			}
			input_config = input_config_default();
		}

		if (is_key(json, key, "k")) // Keycode
		{
			array_reserve(input_config.keycodes, value->size);
			for (int j = 0; j < value->size; j++)
			{
				const json_token_t *curr = value + j + 1;
				json[curr->end] = '\0';

				const SDL_Keycode keycode = SDL_GetKeyFromName(json + curr->start);
				if (keycode == SDLK_UNKNOWN)
				{
					SDL_LogError(LOG_CATEGORY_INPUT, "Unknown keycode: %s",
						json + curr->start);
					continue;
				}
				array_push(input_config.keycodes, keycode);
			}
		}
		else if (is_key(json, key, "m")) // Mouse
		{
			json[value->end] = '\0';
			input_config.mouse_button = mouse_button_from_name(json + value->start);
			if (input_config.mouse_button == 0)
			{
				SDL_LogError(LOG_CATEGORY_INPUT, "Unknown mouse button: %s",
					json + value->start);
			}
		}
		else if (is_key(json, key, "a")) // Axis
		{
			const input_axis_sign_t sign = json[value->end - 1];
			if (sign != AXIS_NEGATIVE && sign != AXIS_POSITIVE)
			{
				SDL_LogError(LOG_CATEGORY_INPUT, "Unknown gamepad axis sign: '%c'", sign);
			}
			else
			{
				input_config.gamepad_axis_sign = sign;
				json[value->end - 1] = '\0';
				input_config.gamepad_axis = gamepad_axis_from_name(json + value->start);
				if (input_config.gamepad_axis == SDL_GAMEPAD_AXIS_INVALID)
				{
					SDL_LogError(LOG_CATEGORY_INPUT, "Unknown gamepad axis: %s",
						json + value->start);
				}
			}
		}
		else if (is_key(json, key, "d")) // Deadzone
		{
			const double deadzone = SDL_strtod(json + value->start, nullptr);
			input_config.deadzone = (float) deadzone;
			if (deadzone < 0.0 || deadzone > 1.0)
			{
				SDL_LogError(LOG_CATEGORY_INPUT, "Invalid deadzone: %.2F", deadzone);
			}
		}
		else if (is_key(json, key, "g")) // Gamepad
		{
			json[value->end] = '\0';
			const SDL_GamepadButton button = gamepad_button_from_name(json + value->start);
			if (button != SDL_GAMEPAD_BUTTON_INVALID)
			{
				input_config.gamepad_button = button;
			}
			else
			{
				const SDL_GamepadButtonLabel label = gamepad_button_label_from_name(json + value->start);
				if (label != SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN)
				{
					input_config.gamepad_button_label = label;
				}
				else
				{
					SDL_LogError(LOG_CATEGORY_INPUT, "Unknown gamepad button: %s",
						json + value->start);
				}
			}
		}
		else
		{
			SDL_LogError(LOG_CATEGORY_INPUT, "Unknown input key: %.*s", token_str(key));
		}

		i += value->size + 1;
		prev_parent = parent;
	}

	if (prev_parent != nullptr)
	{
		json[prev_parent->end] = '\0';
		if (!input_add(input, json + prev_parent->start, input_config))
		{
			return false;
		}
	}

	return true;
}

static bool parse_color(const char *str, SDL_FColor *color)
{
	const Uint32 parsed = SDL_strtoul(str + 1, nullptr, 16);
	if (parsed == 0)
	{
		return false;
	}

	color->r = (float) ((Uint8) (parsed >> 24U)) / SDL_ALPHA_OPAQUE;
	color->g = (float) ((Uint8) (parsed >> 16U)) / SDL_ALPHA_OPAQUE;
	color->b = (float) ((Uint8) (parsed >> 8U)) / SDL_ALPHA_OPAQUE;
	color->a = (float) ((Uint8) parsed) / SDL_ALPHA_OPAQUE;

	return true;
}

static bool parse_project_renderer(const char *json, const json_token_t *tokens,
	const int token_count, const json_token_t *token, renderer_config_t *config)
{
	for (int i = (token + 1)->parent + 2; i < token_count; i++)
	{
		const json_token_t *key = tokens + i;

		if (key->start < (token + 1)->start || key->end > (token + 1)->end)
		{
			break;
		}

		const json_token_t *value = key + 1;

		if (is_key(json, key, "c") // Clear colour
			&& !parse_color(json + value->start, &config->clear_color))
		{
			return false;
		}
	}

	return true;
}

[[nodiscard]]
static bool parse_project(SDL_IOStream *stream,
	assets_t *assets, const input_t input)
{
	size_t json_len = 0;
	char *json = SDL_LoadFile_IO(stream, &json_len, true);

	json_parser_t parser;
	json_init(&parser);

	constexpr size_t token_count = 256;
	json_token_t tokens[token_count];

	const int count = json_parse(&parser, json, json_len, tokens, token_count);

	if (count == JSON_ERROR_OOM)
	{
		SDL_free(json);
		return SDL_SetError("Out of memory");
	}

	if (count == JSON_ERROR_INVALID
		|| count == JSON_ERROR_INCOMPLETE)
	{
		SDL_free(json);
		return SDL_SetError("Invalid JSON");
	}

	SDL_LogDebug(LOG_CATEGORY_ASSETS, "Parsed %d tokens", count);

	for (int i = 0; i < count; i++)
	{
		const json_token_t *token = tokens + i;

		const json_type_t type = i + 1 == count ? JSON_UNDEFINED : (token + 1)->type;
		const int size = i + 1 == count ? 0 : (token + 1)->size;

		if (type != JSON_OBJECT)
		{
			continue;
		}

		if ((is_key(json, token, "m") // Metadata
				&& parse_project_metadata(json, token))
			|| (is_key(json, token, "w") // Window
				&& parse_project_window(json, &assets->window_config, tokens, count, token))
			|| (is_key(json, token, "i") // Input
				&& parse_project_input(input, json, tokens, count, token))
			|| (is_key(json, token, "r") // Renderer
				&& parse_project_renderer(json, tokens, token_count, token, &assets->renderer_config)))
		{
			i += size;
		}
		else if (SDL_GetError()[0] != '\0')
		{
			// TODO: Make sure it's returned from parse_project_*
			SDL_LogWarn(LOG_CATEGORY_ASSETS, "%s", SDL_GetError());
			SDL_ClearError();
		}
	}

	SDL_free(json);
	return true;
}

#undef token_str

SDL_IOStream *assets_load(const assets_t *assets, const char *name)
{
	const size_t path_len = SDL_strlen(name);
	const Uint32 hash = SDL_murmur3_32(name, path_len, path_len);

	static constexpr size_t hash_str_len = 9;
	char hash_str[hash_str_len];
	SDL_snprintf(hash_str, hash_str_len, "%x", hash);

	const file_descriptor_t *desc = SDL_GetPointerProperty(assets->desc, hash_str, nullptr);
	if (desc == nullptr)
	{
		SDL_SetError("Asset not found: %s", name);
		return nullptr;
	}

	return asset_stream_open_io(assets->stream, assets->read_mutex,
		desc->offset, desc->size);
}

[[nodiscard]]
static bool validate_header(SDL_IOStream *stream)
{
	char magic[5] = {0};
	if (!SDL_ReadU32LE(stream, (Uint32*) &magic))
	{
		return false;
	}

	if (SDL_strcmp(magic, "nest") != 0)
	{
		return SDL_SetError("Invalid nest file");
	}

	Uint8 version;
	if (!SDL_ReadU8(stream, &version))
	{
		return false;
	}

	if (version != nest_version)
	{
		return SDL_SetError("Unsupported nest version");
	}

	return true;
}

static void descriptor_destroy([[maybe_unused]] void *userdata, void *value)
{
	SDL_free(value);
}

bool assets_create(const char *path, const input_t input, assets_t *assets)
{
	SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
	if (stream == nullptr)
	{
		return false;
	}

	if (!validate_header(stream))
	{
		SDL_CloseIO(stream);
		return false;
	}

	Uint32 file_count = 0;
	if (!SDL_ReadU32LE(stream, &file_count))
	{
		SDL_CloseIO(stream);
		return false;
	}

	assets->stream = stream;
	assets->read_mutex = SDL_CreateMutex();
	assets->window_config = window_config_default();
	assets->renderer_config = renderer_config_default();
	assets->desc = SDL_CreateProperties();

	if (assets->read_mutex == nullptr)
	{
		assets_destroy(assets);
		return false;
	}

	if (assets->desc == 0)
	{
		assets_destroy(assets);
		return false;
	}

	for (Uint32 i = 0; i < file_count; i++)
	{
		Uint32 hash;
		file_descriptor_t *descriptor = SDL_malloc(sizeof(file_descriptor_t));

		if (!SDL_ReadU32LE(stream, &hash)
			|| !SDL_ReadU16LE(stream, &descriptor->flags)
			|| !SDL_ReadU32LE(stream, &descriptor->offset)
			|| !SDL_ReadU32LE(stream, &descriptor->size))
		{
			SDL_free(descriptor);
			assets_destroy(assets);
			return false;
		}

		if (descriptor->flags != 0)
		{
			SDL_SetError("Unknown flag: %d", descriptor->flags);
			SDL_free(descriptor);
			assets_destroy(assets);
			return false;
		}

		static constexpr size_t hash_str_len = 9;
		char hash_str[hash_str_len];
		SDL_snprintf(hash_str, hash_str_len, "%x", hash);

		if (!SDL_SetPointerPropertyWithCleanup(assets->desc, hash_str, descriptor,
			descriptor_destroy, nullptr))
		{
			assets_destroy(assets);
			return false;
		}
	}

	if (!parse_project(assets_load(assets, "project"), assets, input))
	{
		assets_destroy(assets);
		return false;
	}

	return true;
}

void assets_destroy(const assets_t *assets)
{
	if (assets == nullptr)
	{
		return;
	}

	SDL_free((void*) assets->window_config.title);

	SDL_CloseIO(assets->stream);
	SDL_DestroyMutex(assets->read_mutex);
	SDL_DestroyProperties(assets->desc);
}

window_config_t assets_window_config(const assets_t *assets)
{
	return assets->window_config;
}
