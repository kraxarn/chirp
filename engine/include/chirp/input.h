#pragma once

#include "chirp/inputconfig.h"
#include "chirp/vector.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>

static constexpr size_t input_gamepad_count = 4;

typedef struct
{
	// key -> input state
	SDL_PropertiesID key_map;

	// mouse button -> input state
	SDL_PropertiesID button_map;

	// gamepad button -> input state
	SDL_PropertiesID gamepad_button_maps[input_gamepad_count];

	// gamepad button labels -> input state
	SDL_PropertiesID gamepad_label_maps[input_gamepad_count];

	// input name -> input map
	SDL_PropertiesID name_map;
} input_t;

typedef enum : Sint64
{
	STATE_UP,
	STATE_PRESSED,
	STATE_DOWN,
} input_state_t;

bool input_create(input_t *input);

void input_destroy(input_t input);

void input_update(input_t input, const SDL_Event *event);

bool input_add(input_t input, const char *name, input_config_t config);

void input_gamepad_open(SDL_JoystickID joystick_id);

void input_gamepad_close(SDL_JoystickID joystick_id);

[[nodiscard]]
input_state_t input_state(input_t input, const char *name, int index, bool reset_pressed);

[[nodiscard]]
bool input_is_pressed(input_t input, const char *name, int index);

[[nodiscard]]
bool input_is_down(input_t input, const char *name, int index);

[[nodiscard]]
float input_axis(input_t input, const char *name, int index);

[[nodiscard]]
vector2f_t input_mouse_delta(input_t input);
