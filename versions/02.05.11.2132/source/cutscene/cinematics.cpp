/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cutscene\\cinematics.cpp"

enum
{
	k_quad_vertex_count = 4
};

/* ---------- prototypes */

void rasterizer_global_bloom_enter_cinematics(bool enter);

/* ---------- globals */

cinematic_globals_definition *cinematic_globals = NULL;

/* ---------- code */

void cinematic_initialize(void)
{
	cinematic_globals = (cinematic_globals_definition *)game_state_malloc("cinematic globals", NULL, sizeof(cinematic_globals_definition));
	csmemset(cinematic_globals, 0, sizeof(cinematic_globals_definition));
	cinematic_globals->dolly_object_index = NONE;
	match_assert(THIS_FILE, 42, cinematic_globals);
}

void cinematic_dispose(void)
{
}

void cinematic_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 56, cinematic_globals);
	csmemset(cinematic_globals, 0, sizeof(cinematic_globals_definition));
	csmemset(cinematic_globals->active_titles, NONE, sizeof(cinematic_globals->active_titles));
	cinematic_globals->dolly_object_index = NONE;
}

void cinematic_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 66, cinematic_globals);
	cinematic_globals->letter_box = false;
	cinematic_globals->cinematic_in_progress = false;
}

void cinematic_start(void)
{
	player_input_enable(false);
	ai_globals_dialogue_triggers_enabled(false);
	cinematic_globals->letter_box = true;
	cinematic_globals->letter_box_last_game_time = game_time_get();
	cinematic_globals->cinematic_in_progress = true;
	projectiles_delete_all();
	rasterizer_global_bloom_enter_cinematics(true);
}

bool cinematic_can_be_skipped(void)
{
	return cinematic_globals->cinematic_skip_in_progress;
}

void cinematic_skip_start(void)
{
	cinematic_globals->cinematic_skip_in_progress = true;
}

void cinematic_skip_stop(void)
{
	cinematic_globals->cinematic_skip_in_progress = false;
}

void cinematic_show_letterbox(bool show)
{
	cinematic_globals->letter_box = show;

	if (show)
	{
		cinematic_globals->letter_box_last_game_time = game_time_get();
	}
}

void draw_quad(rectangle2d *rect, unsigned long color)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_rasterizer_data *rasterizer_game_globals = game_globals->rasterizer_data.count
		? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data)
		: NULL;
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(rasterizer_game_globals->default_textures[0].index)->bitmaps, 1, bitmap_data);

	rasterizer_profile_lock_begin(_rasterizer_lock_cinema);

	{
		rasterizer_dynamic_screen_geometry_parameters parameters;
		dynamic_screen_vertex vertices[k_quad_vertex_count];
		real_point2d points[k_quad_vertex_count] =
		{
			{ rect->x0, rect->y0 },
			{ rect->x1, rect->y0 },
			{ rect->x1, rect->y1 },
			{ rect->x0, rect->y1 }
		};

		for (long vertex_index = 0; vertex_index < k_quad_vertex_count; vertex_index++)
		{
			vertices[vertex_index].color = color;
			vertices[vertex_index].texcoord.x = 0.0f;
			vertices[vertex_index].texcoord.y = 0.0f;
			vertices[vertex_index].position = points[vertex_index];
		}

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_blend;
		parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
		parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
		parameters.meter_parameters = NULL;
		parameters.point_sampled = false;
		parameters.map[0] = bitmap;
		rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
	}

	rasterizer_profile_lock_end();
}

void cinematic_set_title(short index)
{
	cinematic_set_title_delayed(index, 0.0f);
}

void cinematic_set_title_delayed(short index, real delay)
{
	short active_title_index;

	for (active_title_index = 0;
		active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES && cinematic_globals->active_titles[active_title_index].title_index != NONE;
		active_title_index++)
	{
	}

	if (active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES)
	{
		cinematic_globals->active_titles[active_title_index].title_index = index;
		cinematic_globals->active_titles[active_title_index].title_timer = (short)-real_to_long_round(delay * TICKS_PER_SECOND);
	}
	else
	{
		error(_error_silent, "no free chapter title slots to display title '%s'",
			TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, index, scenario_cutscene_title)->name);
	}
}

void cinematic_force_title(short index)
{
	cinematic_globals->active_titles[0].title_index = index;
	cinematic_globals->active_titles[0].title_timer = 0;
}

void cinematic_suppress_bsp_object_creation(bool suppress)
{
	cinematic_globals->cinematic_suppress_bsp_object_creation = suppress;
}

void cinematic_dolly_start(long object_index, char const *marker_name)
{
	if (cinematic_globals)
	{
		match_assert(THIS_FILE, 220, marker_name);

		cinematic_globals->dolly_object_index = object_index;
		strncpy(cinematic_globals->dolly_marker_name, marker_name, sizeof(cinematic_globals->dolly_marker_name));
		cinematic_globals->dolly_starting = true;
		cinematic_globals->dolly_amount = 1.0f;
		cinematic_globals->dolly_fade_velocity = 0.0f;
	}
}

void cinematic_dolly_stop(real fade_time)
{
	if (cinematic_globals)
	{
		fade_time = MAX(0.0f, fade_time);

		if (fade_time > 0.0f)
		{
			cinematic_globals->dolly_fade_velocity = 1.0f / fade_time;
		}
		else
		{
			csmemset(cinematic_globals->dolly_marker_name, 0, sizeof(cinematic_globals->dolly_marker_name));
			cinematic_globals->dolly_object_index = NONE;
			cinematic_globals->dolly_initial_distance = 0.0f;
			cinematic_globals->dolly_amount = 0.0f;
			cinematic_globals->dolly_fade_velocity = 0.0f;
			cinematic_globals->dolly_starting = false;
		}
	}
}

/* Keeps the object as large on the screen as when the dolly began, however far the camera moves. */
real cinematic_dolly_get_field_of_view_scale(real_point3d const *camera_position, real_vector3d const *camera_forward)
{
	real field_of_view_scale = 1.0f;

	if (cinematic_globals && camera_position && camera_forward)
	{
		real distance = 0.0f;

		if (cinematic_globals->dolly_object_index != NONE)
		{
			object_datum const *object = object_try_and_get(cinematic_globals->dolly_object_index);

			if (object)
			{
				object_marker marker;
				real_point3d position;
				real_vector3d relative_position;
				long marker_count = object_get_markers_by_name(cinematic_globals->dolly_object_index, cinematic_globals->dolly_marker_name, &marker, 1);

				if (marker_count > 0)
				{
					position = marker.matrix.position;
				}
				else
				{
					position = object->object.position;
				}

				vector_from_points3d(camera_position, &position, &relative_position);
				distance = dot_product3d(&relative_position, camera_forward);
			}
		}

		if (distance > 0.0f)
		{
			if (cinematic_globals->dolly_starting)
			{
				cinematic_globals->dolly_initial_distance = distance;
				cinematic_globals->dolly_starting = false;
			}

			if (cinematic_globals->dolly_initial_distance > 0.0f)
			{
				real dolly_scale = transition_function_evaluate(_transition_function_cosine, cinematic_globals->dolly_amount);

				field_of_view_scale = (cinematic_globals->dolly_initial_distance / distance - 1.0f) * dolly_scale + 1.0f;
			}
		}

		if (cinematic_globals->dolly_amount > 0.0f)
		{
			cinematic_globals->dolly_amount -= render_globals.time_delta_since_tick_sec * cinematic_globals->dolly_fade_velocity;

			if (cinematic_globals->dolly_amount <= 0.0f)
			{
				cinematic_dolly_stop(0.0f);
			}
		}
	}

	return field_of_view_scale;
}

void cinematic_render(void)
{
	if (cinematic_globals)
	{
		bool user_interface_active = false;

		if ((cinematic_globals->letter_box || cinematic_globals->letter_box_amount > 0.0f) && !user_interface_active)
		{
			real const time_step = 1.0f / TICKS_PER_SECOND;
			long game_time = game_time_get();
			long elapsed_ticks = game_time - cinematic_globals->letter_box_last_game_time;

			cinematic_globals->letter_box_last_game_time = game_time;

			if (cinematic_globals->letter_box)
			{
				cinematic_globals->letter_box_amount += elapsed_ticks * time_step;
				cinematic_globals->letter_box_amount = MIN(cinematic_globals->letter_box_amount, 1.0f);
			}
			else
			{
				cinematic_globals->letter_box_amount -= elapsed_ticks * time_step;
				cinematic_globals->letter_box_amount = MAX(cinematic_globals->letter_box_amount, 0.0f);
			}

			if (cinematic_globals->letter_box_amount > 0.0f)
			{
				rectangle2d bounds;
				real letter_box_scale = 0.125f * cinematic_globals->letter_box_amount;
				real height = render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;

				bounds.x0 = (short)real_to_long_round(render.camera.viewport_bounds.x0);
				bounds.x1 = (short)real_to_long_round(render.camera.viewport_bounds.x1);
				bounds.y0 = (short)real_to_long_round(render.camera.viewport_bounds.y0);
				bounds.y1 = (short)real_to_long_round(render.camera.viewport_bounds.y0 + height * letter_box_scale);
				draw_quad(&bounds, 0xFF000000);

				bounds.x0 = (short)real_to_long_round(render.camera.viewport_bounds.x0);
				bounds.x1 = (short)real_to_long_round(render.camera.viewport_bounds.x1);
				bounds.y0 = (short)real_to_long_round(render.camera.viewport_bounds.y1 - height * letter_box_scale);
				bounds.y1 = (short)real_to_long_round(render.camera.viewport_bounds.y1);
				draw_quad(&bounds, 0xFF000000);
			}
		}

		for (short active_title_index = 0; active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES; active_title_index++)
		{
			cinematic_title_datum *title_datum = &cinematic_globals->active_titles[active_title_index];

			if (title_datum->title_index != NONE)
			{
				scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, title_datum->title_index, scenario_cutscene_title);
				long string_list_index = global_scenario_get()->chapter_title_text.index;

				if (string_list_index != NONE)
				{
					unicode_string_list_group_header *string_list = unicode_string_list_definition_get(string_list_index);

					if (title->text_index >= 0 && title->text_index < string_list->string_references.count)
					{
						rectangle2d *bounds = &title->bounds;
						real fade = 1.0f;

						if (bounds->x1 == bounds->x0 || bounds->y1 == bounds->y0)
						{
							bounds = &hud_globals->defaults.default_title_bounds;
						}

						if (!game_in_editor())
						{
							if (title_datum->title_timer < title->fade_in_time)
							{
								fade = title_datum->title_timer / title->fade_in_time;
							}
							else if (title_datum->title_timer > title->up_time)
							{
								fade = 1.0f - (title_datum->title_timer - title->up_time) / title->fade_out_time;
							}

							fade = PIN(fade, 0.0f, 1.0f);
						}

						{
							real_argb_color text_color;
							real_argb_color shadow_color;

							pixel32_to_real_argb_color(title->foreground_color, &text_color);

							if (fabs(text_color.red - 1.0f) < _real_epsilon && fabs(text_color.green - 1.0f) < _real_epsilon && fabs(text_color.blue - 1.0f) < _real_epsilon)
							{
								text_color.red = MIN(text_color.red, 0.8f);
								text_color.green = MIN(text_color.green, 0.8f);
								text_color.blue = MIN(text_color.blue, 0.8f);
							}

							pixel32_to_real_argb_color(title->shadow_color, &shadow_color);
							text_color.alpha *= fade;
							shadow_color.alpha *= fade;

							draw_string_set_draw_mode(_large_body_text_font, title->style - 1, title->justification, title->text_flags, &text_color, &shadow_color);
							rasterizer_draw_unicode_string(bounds, NULL, NULL, 0, unicode_string_list_get_string(string_list_index, title->text_index));

							title_datum->title_timer += game_time_get_paused() ? 0 : game_time_get_elapsed();

							if (!game_in_editor() && title_datum->title_timer >= title->up_time + title->fade_out_time)
							{
								title_datum->title_index = NONE;
								title_datum->title_timer = NONE;
							}
						}
					}
				}
			}
		}
	}
}

void cinematic_stop(void)
{
	cinematic_globals->letter_box = false;
	player_input_enable(true);
	ai_globals_dialogue_triggers_enabled(true);
	cinematic_globals->cinematic_in_progress = false;
	rasterizer_cinematics_clear();
	rasterizer_set_near_clip_distance(0.0f);
	rasterizer_global_bloom_enter_cinematics(false);
}

bool cinematic_in_progress(void)
{
	return cinematic_globals->cinematic_in_progress;
}
