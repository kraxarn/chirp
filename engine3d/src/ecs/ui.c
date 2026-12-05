#include "ecs/ui.h"
#include "ecs.h"
#include "nkui.h"
#include "ecs/components.h"
#include "ecs/entities.h"
#include "ecs/events.h"
#include "ecs/tags.h"

#include "flecs.h"
#include "chirp/ecs.h"
#include "chirp/logcategory.h"
#include "chirp/ecs/modules.h"
#include "flecs/addons/flecs_c.h"
#include "flecs/addons/system.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include <stddef.h>

static bool window_begin(nk_context_t *ctx, const ecs_world_t *stage,
	const ecs_entity_t entity, const char *title, const nk_rect_t bounds)
{
#define flag(component, flag) (ecs_has_id(stage, entity, (component)) ? (nk_flags) (flag) : 0)
	const nk_flags flags = (title[0] != '\0' ? (nk_flags) NK_WINDOW_TITLE : 0)
		| flag(EcsUiBorder, NK_WINDOW_BORDER)
		| flag(EcsUiMovable, NK_WINDOW_MOVABLE)
		| flag(EcsUiScalable, NK_WINDOW_SCALABLE)
		| flag(EcsUiClosable, NK_WINDOW_CLOSABLE)
		| flag(EcsUiMinimizable, NK_WINDOW_MINIMIZABLE)
		| flag(EcsUiNoScrollbar, NK_WINDOW_NO_SCROLLBAR)
		| flag(EcsUiScrollAutoHide, NK_WINDOW_SCROLL_AUTO_HIDE);
#undef flag

	constexpr size_t name_size = 12;
	char name[name_size];
	SDL_snprintf(name, name_size, "Window#%" SDL_PRIu64, entity);

	return nk_begin_titled(ctx, name, title, bounds, flags);
}

static void window_end(nk_context_t *ctx)
{
	nk_end(ctx);
}

static void layout_row(nk_context_t *ctx, const ui_row_t *row)
{
	SDL_assert(row->ratio[0] == 0.F || row->widths[0] == 0.F);

	if (row->ratio[0] != 0.F)
	{
		nk_layout_row(ctx, NK_DYNAMIC, row->height, row->columns, row->ratio);
	}
	else if (row->widths[0] != 0.F)
	{
		nk_layout_row(ctx, NK_STATIC, row->height, row->columns, row->widths);
	}
	else
	{
		nk_layout_row_dynamic(ctx, row->height, row->columns);
	}
}

static void ui_combo(nk_context_t *ctx, ecs_world_t *world,
	const ecs_entity_t entity, ui_combo_t *combo)
{
	const int selected = nk_combo(ctx, combo->items, combo->count, combo->selected,
		combo->item_height, nk_vec2(combo->size.x, combo->size.y));

	if (combo->selected != selected)
	{
		combo->selected = selected;

		ecs_emit(world, &(ecs_event_desc_t){
			.event = EcsUiOnComboChanged,
			.entity = entity,
			.ids = &(ecs_type_t){
				.array = (ecs_id_t[]){EcsUiCombo},
				.count = 1,
			},
		});
	}
}

static void ui_edit_string(nk_context_t *ctx, SDL_Window *window, ui_edit_string_t *edit)
{
	const nk_edit_events_t events = nk_edit_string(ctx, NK_EDIT_FIELD, edit->buffer,
		&edit->length, ui_edit_string_max_length, nk_filter_default);

	if ((events & (nk_flags) NK_EDIT_ACTIVATED) > 0
		&& !SDL_StartTextInput(window))
	{
		SDL_LogError(LOG_CATEGORY_UI, "Failed to start text input: %s",
			SDL_GetError());
	}

	if ((events & (nk_flags) NK_EDIT_DEACTIVATED) > 0
		&& !SDL_StopTextInput(window))
	{
		SDL_LogError(LOG_CATEGORY_UI, "Failed to stop text input: %s",
			SDL_GetError());
	}
}

static void draw_element(nk_context_t *ctx, ecs_world_t *world,
	SDL_Window *window, const ecs_entity_t entity)
{
	const ui_row_t *row = ecs_get_id(world, entity, EcsUiRow);
	if (row != nullptr)
	{
		layout_row(ctx, row);
		return;
	}

	const ui_label_t *label = ecs_get_id(world, entity, EcsUiLabel);
	if (label != nullptr)
	{
		nk_label(ctx, label->text, label->align);
		return;
	}

	ui_combo_t *combo = ecs_get_mut_id(world, entity, EcsUiCombo);
	if (combo != nullptr)
	{
		ui_combo(ctx, world, entity, combo);
		return;
	}

	ui_edit_string_t *edit_string = ecs_get_mut_id(world, entity, EcsUiEditString);
	if (edit_string != nullptr)
	{
		ui_edit_string(ctx, window, edit_string);
		return;
	}
}

static void draw_element_w_children(nk_context_t *ctx, ecs_world_t *stage, // NOLINT(misc-no-recursion)
	SDL_Window *window, const ecs_entity_t entity)
{
	draw_element(ctx, stage, window, entity);

	ecs_iter_t iter = ecs_children(stage, entity);
	while (ecs_children_next(&iter))
	{
		for (Sint32 i = 0; i < iter.count; i++)
		{
			draw_element_w_children(ctx, stage, window, iter.entities[i]);
		}
	}
	ecs_iter_fini(&iter);
}

static void prepare_ui(ecs_iter_t *iter)
{
	nk_context_t *ctx = &ecs_field(iter, nkui_context_t, 0)->nk;
	SDL_Window *window = *ecs_field(iter, SDL_Window*, 1);
	const nk_rect_t *w_bounds = ecs_field(iter, nk_rect_t, 2);
	const ui_title_t *w_titles = ecs_field(iter, ui_title_t, 3);

	for (Sint32 i = 0; i < iter->count; i++)
	{
		const ecs_entity_t parent = iter->entities[i];

		const ui_title_t title = w_titles != nullptr
			? w_titles[i]
			: (ui_title_t){};

		SDL_assert(w_bounds != nullptr);
		const nk_rect_t bounds = w_bounds[i];

		const nk_color_t *background_color = ecs_get_id(iter->stage,
			parent, EcsUiBackgroundColor);

		if (background_color != nullptr)
		{
			nk_style_push_style_item(ctx, &ctx->style.window.fixed_background,
				nk_style_item_color(*background_color));
		}

		if (window_begin(ctx, iter->stage, parent, title.value, bounds))
		{
			draw_element_w_children(ctx, iter->stage, window, parent);
		}
		window_end(ctx);

		if (background_color != nullptr)
		{
			nk_style_pop_style_item(ctx);
		}
	}
}

static void validate_row(ecs_iter_t *iter)
{
	const ui_row_t *row = ecs_field(iter, ui_row_t, 0);
	if (row->ratio[0] == 0.F || row->widths[0] == 0.F)
	{
		return;
	}

	SDL_LogWarn(LOG_CATEGORY_UI,
		"Can't set both dynamic ratio and fixed widths at the same time"
	);
}

static void update_combo_items_cache(ecs_iter_t *iter)
{
	ui_combo_t *combo = ecs_field(iter, ui_combo_t, 0);

	for (size_t i = 0; i < ui_combo_max_items && combo->buffer[i][0] != '\0'; i++)
	{
		combo->items[i] = combo->buffer[i];
	}
}

void ecs_add_ui()
{
	ecs_scope(ecs_world(), EcsChirpSystem)
	{
		const ecs_entity_t entity_prepare_ui = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
			.name = "PrepareUi",
		});
		ecs_add_id(ecs_world(), entity_prepare_ui, ecs_phase(Update));

		ecs_system_init(ecs_world(), &(ecs_system_desc_t){
			.entity = entity_prepare_ui,
			.query.terms = {
				// TODO: Maybe bake all window tags into the query?
				(ecs_term_t){.id = ecs_singleton_id(EcsNkContext), .inout = EcsInOut},
				(ecs_term_t){.id = ecs_singleton_id(EcsWindow), .inout = EcsInOut},
				(ecs_term_t){.id = EcsUiWindow, .inout = EcsIn},
				(ecs_term_t){.id = EcsUiTitle, .oper = EcsOptional, .inout = EcsIn},
			},
			.callback = prepare_ui,
		});
	}

	ecs_scope(ecs_world(), EcsChirpObserver)
	{
		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "ValidateUiRow",
			}),
			.query.terms = {
				(ecs_term_t){.id = EcsUiRow, .inout = EcsIn},
			},
			.events = {EcsOnSet},
			.callback = validate_row,
		});

		ecs_observer_init(ecs_world(), &(ecs_observer_desc_t){
			.entity = ecs_entity_init(ecs_world(), &(ecs_entity_desc_t){
				.name = "UpdateComboItemsCache",
			}),
			.query.terms = {
				(ecs_term_t){.id = EcsUiCombo, .inout = EcsInOut},
			},
			.events = {EcsOnSet},
			.callback = update_combo_items_cache,
		});
	}
}
