/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "camera/camera_scripting.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/controllers.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "main/loading.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_lights.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "toolbox/stop_watch.h"
#include "units/biped_definitions.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cutscene\\cinematics.cpp"

enum
{
	k_maximum_active_cinematic_titles = 4,
	k_time_code_status_line_count = 1,
	k_quad_vertex_count = 4
};

enum e_letter_box_style
{
	_letter_box_16x9 = 0,
	_letter_box_academy,
	_letter_box_anamorphic_scope,
	k_number_of_letter_box_styles
};

static real const k_subtitle_fade_time = 1.5f;

/* ---------- types */

struct s_cinematic_title_datum
{
	short title_index;
	short title_timer;
};

struct s_subtitle
{
	string_id string;
	real current_duration;
};

struct s_cinematic_globals_definition
{
	real letter_box_amount;
	bool letter_box;
	bool cinematic_in_progress;
	bool cinematic_skip_in_progress;
	bool cinematic_suppress_bsp_object_creation;
	s_cinematic_title_datum active_titles[k_maximum_active_cinematic_titles];
	s_subtitle subtitle;
	short letter_box_type;
	bool cinematic_is_outro;
};

/* ---------- prototypes */

static void subtitle_update(void);
static void subtitle_delete(void);
static void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound);
static real cinematic_get_letterbox_coverage(void);
static void subtitle_render(void);
static real subtitle_compute_alpha(s_subtitle *subtitle);
static void get_safe_bounds(rectangle2d *bounds);
static bool subtitle_should_render(void);
static void subtitle_add(string_id subtitle, real duration);

/* ---------- globals */

bool g_enable_time_code;
s_cinematic_globals_definition *cinematic_globals;
long g_letter_box_style;
s_status_line g_time_code_status_line[k_time_code_status_line_count];
c_stop_watch_template<c_game_time_stop_watch_traits> g_time_code_stopwatch(0, true);

/* ---------- code */

void cinematic_initialize(void)
{
	cinematic_globals = (s_cinematic_globals_definition *)game_state_malloc("cinematic globals", NULL, sizeof(s_cinematic_globals_definition));
	csmemset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));
	match_assert(THIS_FILE, 128, cinematic_globals);

	status_lines_initialize(g_time_code_status_line, &g_enable_time_code, k_time_code_status_line_count);
}

void cinematic_dispose(void)
{
}

void cinematic_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 146, cinematic_globals);

	csmemset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));
	csmemset(cinematic_globals->active_titles, NONE, sizeof(cinematic_globals->active_titles));

	if (!game_in_editor() && hs_running_game_scripts() && game_is_campaign())
	{
		cinematic_globals->letter_box = true;
		cinematic_globals->letter_box_amount = 1.0f;
	}

	scripted_time_code_reset();
}

void cinematic_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 169, cinematic_globals);

	if (game_in_editor() || !hs_running_game_scripts() || !game_is_campaign())
	{
		cinematic_globals->letter_box = false;
	}

	cinematic_globals->cinematic_in_progress = false;
	cinematic_globals->cinematic_is_outro = false;
}

void cinematic_start(void)
{
	object_set_custom_animations_prevent_lipsync_head_movement(true);
	object_set_custom_animations_hold_on_last_frame(true);
	player_input_enable(false);
	ai_globals_dialogue_enable(false);
	cinematic_globals->letter_box = true;
	cinematic_globals->cinematic_in_progress = true;
	projectiles_delete_all();
	rasterizer_global_bloom_enter_cinematics(true);
	game_pvs_enable_scripted_camera_pvs();
	scripting_game_sound_enable_ambience_details(true);
	hs_disable_cinematic_lightmap_shadow();
}

bool cinematic_can_be_skipped(void)
{
	bool can_skip = cinematic_globals->cinematic_skip_in_progress;

	if (can_skip && cinematic_globals->cinematic_is_outro)
	{
		can_skip = !main_load_next_map_loading();
	}

	return can_skip;
}

bool cinematic_suppressing_bsp_object_creation(void)
{
	return cinematic_globals->cinematic_suppress_bsp_object_creation;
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
}

void cinematic_show_letterbox_immediate(bool show)
{
	cinematic_globals->letter_box = show;
	cinematic_globals->letter_box_amount = show ? 1.0f : 0.0f;
}

void cinematic_outro_start(void)
{
	cinematic_globals->cinematic_is_outro = true;
}

void draw_quad(rectangle2d *rect, unsigned long color)
{
	if (global_scenario_try_and_get())
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_game_globals_rasterizer_data *rasterizer_game_globals = game_globals->rasterizer_data.count != 0
			? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data)
			: NULL;
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(rasterizer_game_globals->default_textures[_bitmap_type_2d].index)->bitmaps, 1, bitmap_data);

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
				vertices[vertex_index].texcoord.u = 0.0f;
				vertices[vertex_index].texcoord.v = 0.0f;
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
}

void cinematic_set_title(short index)
{
	cinematic_set_title_delayed(index, 0.0f);
}

void cinematic_set_title_delayed(short index, real delay)
{
	short active_title_index;

	for (active_title_index = 0; active_title_index < k_maximum_active_cinematic_titles && cinematic_globals->active_titles[active_title_index].title_index != NONE; active_title_index++)
	{
	}

	if (active_title_index < k_maximum_active_cinematic_titles)
	{
		cinematic_globals->active_titles[active_title_index].title_index = index;
		cinematic_globals->active_titles[active_title_index].title_timer = -game_seconds_to_ticks_round(delay);
	}
	else
	{
		error(_error_silent, "no free chapter title slots to display title '%s'",
			string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, index, s_scenario_cutscene_title)->name));
	}
}

void cinematic_force_title(short index)
{
	cinematic_globals->active_titles[0].title_index = index;
	cinematic_globals->active_titles[0].title_timer = 0;
}

void cinematic_scripting_suppress_bsp_object_creation(bool suppress)
{
	cinematic_globals->cinematic_suppress_bsp_object_creation = suppress;
}

void cinematic_create_and_attach_players_weapon(long owner_object_index, string_id parent_marker_label, string_id child_marker_label)
{
	if (owner_object_index != NONE)
	{
		long weapon_definition_index = NONE;
		long const maximum_available_weapon_definitions = 4;
		c_static_stack<long, maximum_available_weapon_definitions> available_weapon_definition_indices;

		{
			long user_index;

			for (user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
			{
				long unit_index = players_user_is_active(user_index)
					? (DATUM_GET(player_data, player_index_from_user_index(user_index), player_datum))->unit_index
					: NONE;

				if (unit_index != NONE && !object_get(unit_index)->object.damage_flags.test(_object_dead_bit))
				{
					long const weapon_indices[] =
					{
						unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[0]),
						unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[1]),
						unit_get_current_backpack_weapon(unit_index)
					};

					for (long inventory_index = 0; inventory_index < NUMBEROF(weapon_indices); inventory_index++)
					{
						long weapon_index = weapon_indices[inventory_index];

						if (weapon_index != NONE)
						{
							available_weapon_definition_indices.push_back(object_get(weapon_index)->definition_index);
						}
					}

					break;
				}
			}
		}

		if (available_weapon_definition_indices.empty())
		{
			scenario const *scenario = global_scenario_get();

			if (scenario->starting_profiles.count > 0)
			{
				scenario_starting_profile *starting_profile = TAG_BLOCK_GET_ELEMENT(&scenario->starting_profiles, 0, scenario_starting_profile);

				for (long starting_weapon_index = 0; starting_weapon_index < NUMBEROF(starting_profile->starting_weapons); starting_weapon_index++)
				{
					if (starting_profile->starting_weapons[starting_weapon_index].weapon.index != NONE)
					{
						available_weapon_definition_indices.push_back(starting_profile->starting_weapons[starting_weapon_index].weapon.index);
					}
				}
			}
		}

		if (available_weapon_definition_indices.empty() && object_get_type(owner_object_index) == _object_type_biped)
		{
			object_datum const *owner_object = object_get(owner_object_index);
			biped_definition const *biped_definition = (struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, owner_object->definition_index);

			for (long initial_weapon_index = 0; initial_weapon_index < biped_definition->unit.initial_weapons.count; initial_weapon_index++)
			{
				unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&biped_definition->unit.initial_weapons, initial_weapon_index, unit_initial_weapon);

				if (initial_weapon->reference.index != NONE)
				{
					available_weapon_definition_indices.push_back(initial_weapon->reference.index);
				}
			}
		}

		{
			long best_weapon_rank = LONG_MAX;
			long best_weapon_definition_index = NONE;

			for (long available_weapon_index = 0; available_weapon_index < available_weapon_definition_indices.count(); available_weapon_index++)
			{
				long current_weapon_definition_index = *available_weapon_definition_indices.get(available_weapon_index);
				long current_weapon_rank;
				weapon_definition const *current_weapon_definition = (weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, current_weapon_definition_index);

				switch (current_weapon_definition->weapon.weapon_class_name)
				{
				case _string_id_rifle:
					current_weapon_rank = 0;
					break;
				case _string_id_pistol:
					current_weapon_rank = 1;
					break;
				case _string_id_sword:
				case _string_id_melee:
					current_weapon_rank = 2;
					break;
				case _string_id_missile:
				case _string_id_support:
					current_weapon_rank = 3;
					break;
				default:
					current_weapon_rank = 4;
					break;
				}

				if (current_weapon_rank == 0)
				{
					weapon_definition_index = current_weapon_definition_index;
					break;
				}

				if (best_weapon_definition_index == NONE || current_weapon_rank < best_weapon_rank)
				{
					best_weapon_rank = current_weapon_rank;
					best_weapon_definition_index = current_weapon_definition_index;
				}
			}

			if (weapon_definition_index == NONE)
			{
				weapon_definition_index = best_weapon_definition_index;
			}
		}

		if (weapon_definition_index != NONE)
		{
			object_placement_data placement_data;
			long new_weapon_index;

			object_placement_data_new(&placement_data, weapon_definition_index, owner_object_index, NULL);
			new_weapon_index = object_new(&placement_data);

			if (new_weapon_index != NONE)
			{
				object_attach_to_marker(owner_object_index, parent_marker_label, new_weapon_index, child_marker_label);
				object_set_scale(new_weapon_index, 1.0f, 0.0f);
			}
		}
		else
		{
			error(_error_silent, "couldn't find a weapon to clone!");
		}
	}
}

void cinematic_move_attached_objects(long object_index, string_id from_marker_label, string_id to_marker_label, string_id child_marker_label)
{
	if (object_index != NONE)
	{
		object_marker from_marker;

		if (object_get_markers_by_string_id(object_index, from_marker_label, &from_marker, 1) == 1)
		{
			object_datum const *object = object_get(object_index);
			long child_object_index = object->object.first_child_object_index;

			object_marker_begin();

			while (child_object_index != NONE)
			{
				object_datum const *child_object = object_get(child_object_index);
				long next_child_object_index = child_object->object.next_object_index;

				if (object_mark(child_object_index) && child_object->object.parent_node_index == from_marker.node_index)
				{
					object_detach(child_object_index);
					object_attach_to_marker(object_index, to_marker_label, child_object_index, child_marker_label);
				}

				child_object_index = next_child_object_index;
			}

			object_marker_end();
		}
	}
}

void cinematic_update(void)
{
	subtitle_update();

	if (cinematic_globals)
	{
		scenario *scenario = global_scenario_get();

		if (cinematic_globals->letter_box || cinematic_globals->letter_box_amount > 0.0f)
		{
			if (cinematic_globals->letter_box)
			{
				cinematic_globals->letter_box_amount += game_tick_length();
				cinematic_globals->letter_box_amount = MIN(cinematic_globals->letter_box_amount, 1.0f);
			}
			else
			{
				cinematic_globals->letter_box_amount -= game_tick_length();
				cinematic_globals->letter_box_amount = MAX(cinematic_globals->letter_box_amount, 0.0f);
			}
		}

		for (long active_title_index = 0; active_title_index < k_maximum_active_cinematic_titles; active_title_index++)
		{
			s_cinematic_title_datum *title_datum = &cinematic_globals->active_titles[active_title_index];

			if (IN_RANGE(title_datum->title_index, 0, scenario->cutscene_chapter_titles.count - 1))
			{
				s_scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_chapter_titles, title_datum->title_index, s_scenario_cutscene_title);

				title_datum->title_timer += 1;

				if (!game_in_editor() && game_ticks_to_seconds(title_datum->title_timer) >= title->up_time + title->fade_out_time)
				{
					title_datum->title_index = NONE;
					title_datum->title_timer = NONE;
				}
			}
		}
	}

	if (g_enable_time_code)
	{
		g_time_code_status_line[0].text.print("TIME CODE: %d", (long)g_time_code_stopwatch.total_elapsed_time_in_cycles());
	}
}

void cinematic_render(void)
{
	if (cinematic_globals)
	{
		bool user_interface_active = user_interface_is_active();

		if (cinematic_globals->letter_box_amount > 0.0f && !user_interface_active)
		{
			rectangle2d bounds;
			rectangle2d upper_bound;
			rectangle2d lower_bound;
			pixel32 color = (PIN(real_to_long_round(cinematic_globals->letter_box_amount * 255.0f), 0, UNSIGNED_CHAR_MAX) & MASK(8)) << 24;

			get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);
			draw_quad(&upper_bound, color);
			draw_quad(&lower_bound, color);
		}

		for (long active_title_index = 0; active_title_index < k_maximum_active_cinematic_titles; active_title_index++)
		{
			s_cinematic_title_datum *title_datum = &cinematic_globals->active_titles[active_title_index];

			if (title_datum->title_index != NONE)
			{
				s_scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, title_datum->title_index, s_scenario_cutscene_title);
				long string_list_index = global_scenario_get()->chapter_title_text.index;

				if (string_list_index != NONE)
				{
					c_static_wchar_string<256> title_text;
					bool ready;

					string_list_get_normal_string(string_list_index, title->name, &title_text);
					ready = precache_wchar_string(title_text);

					if (ready)
					{
						rectangle2d *bounds = &title->bounds;
						real fade = 1.0f;

						if (bounds->x1 == bounds->x0 || bounds->y1 == bounds->y0)
						{
							bounds = &hud_globals->defaults.default_title_bounds;
						}

						if (!game_in_editor())
						{
							real fade_time = game_ticks_to_seconds(title_datum->title_timer);

							if (fade_time < title->fade_in_time)
							{
								fade = fade_time / title->fade_in_time;
							}
							else if (fade_time > title->up_time)
							{
								fade = 1.0f - (fade_time - title->up_time) / title->fade_out_time;
							}

							fade = PIN(fade, 0.0f, 1.0f);
						}

						{
							real_argb_color text_color;
							real_argb_color shadow_color;

							pixel32_to_real_rgb_color(title->foreground_color, &text_color.rgb);

							if (realcmp(text_color.red, 1.0f) && realcmp(text_color.green, 1.0f) && realcmp(text_color.blue, 1.0f))
							{
								text_color.red = MIN(text_color.red, 0.8f);
								text_color.green = MIN(text_color.green, 0.8f);
								text_color.blue = MIN(text_color.blue, 0.8f);
							}

							pixel32_to_real_rgb_color(title->shadow_color, &shadow_color.rgb);
							text_color.alpha = fade;
							shadow_color.alpha = fade;

							draw_string_reset_state();
							draw_string_set_font((e_font_id)title->font);
							draw_string_set_format(_text_style_plain, (e_text_justification)title->justification, FLAG(_draw_text_wrap_horizontally_bit));
							draw_string_set_color(&text_color);
							draw_string_set_shadow_color(&shadow_color);
							rasterizer_draw_wchar_string_lite(bounds, title_text);
						}
					}
				}
			}
		}
	}

	subtitle_render();
}

void cinematic_stop(void)
{
	c_prediction_stats::generate_cinematic_prediction_scripts();
	object_set_custom_animations_prevent_lipsync_head_movement(false);
	object_set_custom_animations_hold_on_last_frame(false);
	game_pvs_clear_scripted_camera_pvs();
	cinematic_globals->letter_box = false;
	player_input_enable(true);
	ai_globals_dialogue_enable(true);
	cinematic_globals->cinematic_in_progress = false;
	rasterizer_cinematics_clear();
	rasterizer_set_near_clip_distance(0.0f);
	rasterizer_global_bloom_enter_cinematics(false);
	scripted_camera_cinematic_stop();
	hs_disable_cinematic_lightmap_shadow();
}

bool cinematic_in_progress(void)
{
	bool result = false;

	if (cinematic_globals)
	{
		result = cinematic_globals->cinematic_in_progress;
	}

	return result;
}

void scripted_time_code_show(bool on)
{
	g_enable_time_code = on;
}

void scripted_time_code_start(bool start)
{
	if (start)
	{
		g_time_code_stopwatch.start();
	}
	else
	{
		g_time_code_stopwatch.hold();
	}
}

void scripted_time_code_reset(void)
{
	if (g_time_code_stopwatch.paused())
	{
		g_time_code_stopwatch.stop();
	}
	else
	{
		g_time_code_stopwatch.reset();
	}
}

static void subtitle_update(void)
{
	match_assert(THIS_FILE, 890, cinematic_globals);

	bool delete_entry = false;
	s_subtitle *subtitle = &cinematic_globals->subtitle;

	if (subtitle->string)
	{
		subtitle->current_duration -= game_tick_length();

		if (subtitle->current_duration <= 0.0f)
		{
			delete_entry = true;
		}
	}

	if (delete_entry)
	{
		subtitle_delete();
	}
}

static void subtitle_delete(void)
{
	csmemset(&cinematic_globals->subtitle, 0, sizeof(s_subtitle));
}

static void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound)
{
	real percent_coverage = cinematic_get_letterbox_coverage();
	real height = render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;

	bounds->x0 = real_to_long_round(render.camera.viewport_bounds.x0);
	bounds->x1 = real_to_long_round(render.camera.viewport_bounds.x1);
	bounds->y0 = real_to_long_round(render.camera.viewport_bounds.y0 + height * percent_coverage);
	bounds->y1 = real_to_long_round(render.camera.viewport_bounds.y1 - height * percent_coverage);

	upper_bound->x0 = real_to_long_round(render.camera.viewport_bounds.x0);
	upper_bound->x1 = real_to_long_round(render.camera.viewport_bounds.x1);
	upper_bound->y0 = real_to_long_round(render.camera.viewport_bounds.y0);
	upper_bound->y1 = real_to_long_round(render.camera.viewport_bounds.y0 + height * percent_coverage);

	lower_bound->x0 = real_to_long_round(render.camera.viewport_bounds.x0);
	lower_bound->x1 = real_to_long_round(render.camera.viewport_bounds.x1);
	lower_bound->y0 = real_to_long_round(render.camera.viewport_bounds.y1 - height * percent_coverage);
	lower_bound->y1 = real_to_long_round(render.camera.viewport_bounds.y1);
}

static real cinematic_get_letterbox_coverage(void)
{
	real percent_coverage = 0.0f;

	if (!rasterizer_get_is_widescreen())
	{
		switch (g_letter_box_style)
		{
		case _letter_box_academy:
			percent_coverage = 66.0f / 480.0f * cinematic_globals->letter_box_amount;
			break;
		case _letter_box_anamorphic_scope:
			percent_coverage = 103.0f / 480.0f * cinematic_globals->letter_box_amount;
			break;
		default:
			percent_coverage = 60.0f / 480.0f * cinematic_globals->letter_box_amount;
			break;
		}
	}

	return percent_coverage;
}

static void subtitle_render(void)
{
	bool render = subtitle_should_render();

	if (render)
	{
		scenario *scenario = global_scenario_try_and_get();
		long total_line_count = 0;
		long line_height = font_get_line_height(_subtitle_font);
		bool subtitle_ready;
		long last_line_count;

		draw_string_reset_state();
		draw_string_set_font(_subtitle_font);
		draw_string_set_format(_text_style_plain, _text_justification_center, FLAG(_draw_text_wrap_horizontally_bit));

		if (scenario && scenario->subtitles.index != NONE)
		{
			s_subtitle *subtitle = &cinematic_globals->subtitle;
			rectangle2d bounds;
			rectangle2d upper_bound;
			rectangle2d lower_bound;
			rectangle2d safe_bounds;

			get_safe_bounds(&safe_bounds);
			get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);

			bounds.x0 = MAX(bounds.x0, safe_bounds.x0);
			bounds.x1 = MIN(bounds.x1, safe_bounds.x1);
			bounds.y0 = MAX(bounds.y0, safe_bounds.y0);
			bounds.y1 = MIN(bounds.y1, safe_bounds.y1);

			subtitle_ready = false;

			if (subtitle->string)
			{
				c_static_wchar_string<256> string;

				string_list_get_normal_string(scenario->subtitles.index, subtitle->string, &string);
				subtitle_ready = precache_wchar_string(string);

				if (subtitle_ready)
				{
					rectangle2d text_bounds;
					rectangle2d cursor_bounds;
					long total_segments;

					draw_wchar_string_compute_bounds(&bounds, string, &text_bounds, &cursor_bounds, 1.0f);
					total_segments = (cursor_bounds.y1 - bounds.y0) / line_height;
					last_line_count = total_segments;
					total_line_count += total_segments;
				}
			}

			bounds.y0 = bounds.y1 - total_line_count * line_height;

			if (subtitle->string && subtitle_ready)
			{
				c_static_wchar_string<256> string;
				real_argb_color color;

				color.alpha = subtitle_compute_alpha(subtitle);
				string_list_get_normal_string(scenario->subtitles.index, subtitle->string, &string);

				{
					long const x_offset = 1;
					long const y_offset = 2;
					rectangle2d shadow_bounds;

					shadow_bounds.x0 = bounds.x0 + x_offset;
					shadow_bounds.x1 = bounds.x1 + x_offset;
					shadow_bounds.y0 = bounds.y0 + y_offset;
					shadow_bounds.y1 = bounds.y1 + y_offset;

					color.red = 0.0f;
					color.green = 0.0f;
					color.blue = 0.0f;
					draw_string_set_color(&color);
					rasterizer_draw_wchar_string_lite(&shadow_bounds, string);
				}

				color.red = 0.76078433f;
				color.green = 0.92941177f;
				color.blue = 1.0f;
				draw_string_set_color(&color);
				rasterizer_draw_wchar_string_lite(&bounds, string);
			}
		}
	}
}

static real subtitle_compute_alpha(s_subtitle *subtitle)
{
	real alpha = 1.0f;

	if (subtitle->current_duration <= k_subtitle_fade_time)
	{
		alpha = subtitle->current_duration / k_subtitle_fade_time;
		alpha = pow(alpha, 1.9f);
	}

	return alpha;
}

/* The part of a 640 by 480 screen that every television shows. */
static void get_safe_bounds(rectangle2d *bounds)
{
	bounds->x0 = 48;
	bounds->x1 = bounds->x0 + 544;
	bounds->y0 = 36;
	bounds->y1 = bounds->y0 + 408;
}

static bool subtitle_should_render(void)
{
	bool render = false;
	e_language current_language = get_current_language();
	e_language map_language = get_map_language();

	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		if (user_interface_controller_is_player_profile_valid(controller))
		{
			s_player_profile player_profile;
			long profile_index;

			user_interface_controller_get_player_profile(controller, &player_profile, &profile_index);

			if (player_profile.subtitle_setting == _subtitle_setting_enabled)
			{
				render = true;
			}
			else if (player_profile.subtitle_setting == _subtitle_setting_automatic && current_language != map_language)
			{
				render = true;
			}
		}
	}

	return render;
}

void hs_subtitle(string_id subtitle_id, real duration)
{
	subtitle_add(subtitle_id, duration);
}

static void subtitle_add(string_id subtitle, real duration)
{
	bool success = false;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		c_static_wchar_string<256> string;

		string_list_get_normal_string(scenario->subtitles.index, subtitle, &string);

		if (string && *string)
		{
			success = true;
		}
	}

#ifdef DEBUG
	if (!success)
	{
		char const *failed = string_id_get_string_const(subtitle);

		if (!failed)
		{
			failed = "";
		}

		error(_error_silent, "subtitle: failed to find string %s", failed);
	}
#endif

	if (success)
	{
		cinematic_globals->subtitle.string = subtitle;
		cinematic_globals->subtitle.current_duration = duration + k_subtitle_fade_time;
	}
}
