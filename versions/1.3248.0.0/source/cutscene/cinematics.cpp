#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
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
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/controllers.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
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
#include "networking/network_event.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_light_suppression.h"
#include "render/render_lights.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "toolbox/stop_watch.h"
#include "units/biped_definitions.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#undef memset
#undef memcpy
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cutscene\\cinematics.cpp"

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

static real const k_subtitle_fade_time = 0.25f;
static real const k_cinematic_target_aspect_ratio = 16.0f / 9.0f;

/* only the game fits the subtitles to the size of the window */
#define SCALE_SUBTITLE(x) (x * new_hud_screen_scale)
#define SUBTITLE_SCALE new_hud_screen_scale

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
	real letter_box_coverage;
	bool letter_box;
	bool letter_box_pillarbox;
	bool cinematic_in_progress;
	bool cinematic_skip_in_progress;
	bool cinematic_suppress_bsp_object_creation;
	s_cinematic_title_datum active_titles[k_maximum_active_cinematic_titles];
	s_subtitle subtitle;
	short letter_box_type;
	bool cinematic_is_outro;
};

static_assert(sizeof(s_cinematic_globals_definition) == 0x2C);

struct s_cinematic_screen_geometry_parameters
{
	byte data[0xd0];
};

static_assert(sizeof(s_cinematic_screen_geometry_parameters) == 0xd0);

/* ---------- external declarations */

void *shell_get_game_engine(void);
void cinematic_set_unknown_display_option(bool enabled);
bool cache_file_suppresses_weather_callback(void);
void h2a2_sub_180cf8190(void);
void h2a2_sub_180cf8210(bool enable);
void h2a2_sub_180cd6d50(void);
void h2a2_sub_180f8c680(void);
void main_skip_cinematic(void);
void rasterizer_get_resolution(rectangle2d *bounds);
void perf_marker_begin(wchar_t const *name);
void perf_marker_end(void);
void new_hud_get_anchor_position_ex(long anchor, real_point2d *out_position, bool apply_safe_area);
e_language get_current_text_language(void);
e_language get_active_language(void);
extern "C" __declspec(dllimport) FILE *fopen(char const *filename, char const *mode);
extern "C" void achievement_manager_record_event(achievement_manager *mgr, void const *event_data, long player_index);

extern bool (*g_h2a2_is_classic)(void);
extern bool (*g_h2a2_is_cinematic_active)(void);
extern void (*g_h2a2_movie_stop)(bool flag);
extern void (*g_h2a2_movie_start)(char const *name);
extern wchar_t const *(*g_h2a2_get_subtitle)(real *out_duration);
extern real g_subtitle_scale;
extern bool g_h2a2_in_outro_transition;
extern bool g_h2a2_skip_flag_a;
extern bool g_h2a2_skip_flag_b;
extern bool g_h2a2_skip_next_cinematic;
extern bool g_h2a2_cinematic_movie_enabled;
extern bool g_h2a2_movie_playing;
extern bool g_h2a2_movie_log_enabled;
extern bool g_h2a2_skip_button_state;
extern bool g_h2a2_movie_is_pre_rendered;
extern bool g_h2a2_movie_needs_resume;
extern bool g_sound_remastered_audio_enabled;
extern short global_structure_bsp_index;
extern long g_game_time_ticks;
extern long g_cinematic_log_start_time;
extern char g_cinematic_log_name[256];

/* ---------- prototypes */

static void subtitle_update(void);
static void subtitle_delete(void);
void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound);
void get_cinematic_bounds_classic(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound);
void subtitle_compute_colors(real_argb_color *out_text_color, real_argb_color *out_shadow_color, real duration);
static bool subtitle_should_render(void);
static void subtitle_render_text(wchar_t const *text, real duration);
static bool subtitle_try_render_ui(wchar_t const *text, real duration);
static void h2a2_cinematic_log_end(void);

/* ---------- globals */

bool g_enable_time_code;
s_cinematic_globals_definition *cinematic_globals;
long g_letter_box_style;
s_status_line g_time_code_status_line[k_time_code_status_line_count];
c_stop_watch_template<c_game_time_stop_watch_traits> g_time_code_stopwatch(0, true);
wchar_t g_external_subtitle[512];

/* ---------- helpers */

static inline bool h2a2_is_remastered(void)
{
	return g_h2a2_is_classic && !g_h2a2_is_classic();
}

static inline bool is_cinematic_skip_allowed(void)
{
	bool can_skip = cinematic_globals->cinematic_skip_in_progress;

	if (can_skip && cinematic_globals->cinematic_is_outro)
	{
		can_skip = !main_load_next_map_loading();
	}

	if (cinematic_globals->cinematic_is_outro && game_is_cooperative() && players_any_are_dead())
	{
		return false;
	}

	return can_skip;
}

/* ---------- code */

void cinematic_initialize(void)
{
	cinematic_globals = (s_cinematic_globals_definition *)game_state_malloc("cinematic globals", NULL, sizeof(s_cinematic_globals_definition));
	match_malloc_assert(THIS_FILE, 208, cinematic_globals);
	memset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));

	status_lines_initialize(g_time_code_status_line, &g_enable_time_code, k_time_code_status_line_count);
}

void cinematic_dispose(void)
{
}

void cinematic_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 227, cinematic_globals);

	memset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));
	memset(cinematic_globals->active_titles, NONE, sizeof(cinematic_globals->active_titles));

	if (!game_in_editor() && hs_running_game_scripts() && game_is_campaign())
	{
		cinematic_globals->letter_box = true;
		cinematic_globals->letter_box_amount = 1.0f;
	}

	scripted_time_code_reset();
	g_h2a2_movie_playing = false;
}

void cinematic_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 252, cinematic_globals);

	if (game_in_editor() || !hs_running_game_scripts() || !game_is_campaign())
	{
		cinematic_globals->letter_box = false;
		cinematic_set_unknown_display_option(true);
	}

	cinematic_globals->cinematic_in_progress = false;
	cinematic_globals->cinematic_is_outro = false;
	enable_render_light_suppressor();
}

void cinematic_start(void)
{
	if (campaign_cinematic_in_progress())
	{
		h2a2_sub_180cf8190();
	}

	object_set_custom_animations_prevent_lipsync_head_movement(true);
	object_set_custom_animations_hold_on_last_frame(true);
	player_input_enable(false);
	ai_globals_dialogue_enable(false);
	cinematic_globals->letter_box = true;
	cinematic_set_unknown_display_option(false);
	cinematic_globals->cinematic_in_progress = true;
	projectiles_delete_all();
	rasterizer_global_bloom_enter_cinematics(true);
	game_pvs_enable_scripted_camera_pvs();
	scripting_game_sound_enable_ambience_details(true);
	hs_disable_cinematic_lightmap_shadow();
	enable_render_light_suppressor();

	void *engine = shell_get_game_engine();
	if (engine)
	{
		((void (*)(void *))(*(void ***)engine)[0x2f0 / 8])(engine);
		((void (*)(void *, char const *, bool, long, long))(*(void ***)engine)[0x340 / 8])(engine, "/showCinematicSkipButton", is_cinematic_skip_allowed(), 0, 0);
		((void (*)(void *, long, long))(*(void ***)engine)[0x320 / 8])(engine, 0, 3);
	}
}

bool cinematic_can_be_skipped(void)
{
	return is_cinematic_skip_allowed();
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

	if (shell_get_game_engine())
	{
		void *engine = shell_get_game_engine();
		((void (*)(void *))(*(void ***)engine)[0x2f0 / 8])(engine);
		engine = shell_get_game_engine();
		((void (*)(void *, long, long))(*(void ***)engine)[0x2d8 / 8])(engine, 0, 0);
	}

	h2a2_sub_180cd6d50();
}

void cinematic_show_letterbox(bool show)
{
	cinematic_globals->letter_box = show;
	cinematic_set_unknown_display_option(!show);
}

void cinematic_show_letterbox_immediate(bool show)
{
	cinematic_globals->letter_box = show;
	cinematic_globals->letter_box_amount = show ? 1.0f : 0.0f;
	cinematic_set_unknown_display_option(!show);
}

void cinematic_outro_start(void)
{
	cinematic_globals->cinematic_is_outro = true;
}

real cinematic_get_target_aspect_ratio(void)
{
	return k_cinematic_target_aspect_ratio;
}

void draw_quad(rectangle2d *rect, unsigned long color)
{
	if (global_scenario_try_and_get())
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_game_globals_rasterizer_data *rasterizer_game_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, rasterizer_data, 0, s_game_globals_rasterizer_data);
		bitmap_data *bitmap;

		match_assert(THIS_FILE, 484, rasterizer_game_globals);
		bitmap = TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(rasterizer_game_globals->default_textures[_bitmap_type_2d].index),
			"((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((rasterizer_game_globals->default_textures[_bitmap_type_2d].index))))", THIS_FILE, 487)->bitmaps, 1, bitmap_data);

		rasterizer_profile_lock_begin(_rasterizer_lock_cinema);

		{
			dynamic_screen_vertex vertices[k_quad_vertex_count];
			s_cinematic_screen_geometry_parameters parameters;
			real_point2d points[k_quad_vertex_count] =
			{
				{ (real)rect->x1, (real)rect->y0 },
				{ (real)rect->x1, (real)rect->y1 },
				{ (real)rect->x0, (real)rect->y0 },
				{ (real)rect->x0, (real)rect->y1 }
			};

			for (long vertex_index = 0; vertex_index < k_quad_vertex_count; vertex_index++)
			{
				vertices[vertex_index].color = color;
				vertices[vertex_index].texcoord.u = 0.0f;
				vertices[vertex_index].texcoord.v = 0.0f;
				vertices[vertex_index].position = points[vertex_index];
			}

			memset(&parameters, 0, sizeof(parameters));
			*(short *)(parameters.data + 0xc4) = _shader_framebuffer_blend_function_alpha_blend;
			*(real *)(parameters.data + 0x60) = *(real *)(parameters.data + 0x64) = 1.0f;
			*(real *)(parameters.data + 0x48) = *(real *)(parameters.data + 0x4c) = 1.0f;
			*(bitmap_data const **)(parameters.data + 0x10) = bitmap;
			rasterizer_psuedo_dynamic_screen_quad_draw((rasterizer_dynamic_screen_geometry_parameters const *)&parameters, vertices);
		}

		rasterizer_profile_lock_end();
	}
}

void cinematic_set_title(short index)
{
	if ((g_h2a2_is_classic && g_h2a2_is_classic()) || !cinematic_in_progress())
	{
		cinematic_set_title_delayed(index, 0.0f);
	}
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
			string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 562, global_scenario_get())->cutscene_chapter_titles, index, s_scenario_cutscene_title)->name));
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
			c_player_with_unit_iterator player_iterator;

			player_iterator.begin();
			while (player_iterator.next())
			{
				long unit_index = player_iterator.get_datum()->unit_index;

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
			scenario *scenario = global_scenario_get();

			if (scenario->starting_profiles.count > 0)
			{
				scenario_starting_profile *starting_profile = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 638, scenario)->starting_profiles, 0, scenario_starting_profile);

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
			biped_definition *biped_definition = (struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, owner_object->definition_index);

			match_assert(THIS_FILE, 656, biped_definition);

			for (long initial_weapon_index = 0; initial_weapon_index < biped_definition->unit.initial_weapons.count; initial_weapon_index++)
			{
				unit_initial_weapon *initial_weapon = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 660, biped_definition)->unit.initial_weapons, initial_weapon_index, unit_initial_weapon);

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
				weapon_definition const *current_weapon_definition = (weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, current_weapon_definition_index);
				long current_weapon_rank;

				match_assert(THIS_FILE, 679, current_weapon_definition);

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
				else if (best_weapon_definition_index == NONE || current_weapon_rank < best_weapon_rank)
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

static void h2a2_cinematic_log_end(void)
{
	long duration = g_game_time_ticks - g_cinematic_log_start_time;
	FILE *file = fopen("cinematic_log.txt", "a");

	if (file)
	{
		fprintf(file, "%30s - start time %d, duration %d ticks, %0.2f seconds\n",
			g_cinematic_log_name, g_cinematic_log_start_time, duration, (double)duration / 60.0);
		fclose(file);
	}

	g_cinematic_log_name[0] = 0;
	g_cinematic_log_start_time = NONE;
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
				s_scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 856, scenario)->cutscene_chapter_titles, title_datum->title_index, s_scenario_cutscene_title);

				title_datum->title_timer += 1;

				if (!game_in_editor() && game_ticks_to_seconds((real)title_datum->title_timer) >= match_assert_return(THIS_FILE, 861, title)->fade_out_time + title->up_time)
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

	if (game_options_get()->map_id == 701 &&
		cinematic_in_progress() &&
		game_options_get()->campaign_difficulty == _campaign_difficulty_level_impossible &&
		game_time_get() == 595 &&
		!g_sound_remastered_audio_enabled &&
		global_structure_bsp_index == 0)
	{
		struct s_event_data
		{
			long type;
			long count;
		} event_data = { 0x14, 1 };

		struct s_player_iterator
		{
			player_datum *datum;
			s_data_iterator iterator;
		} it;

		data_iterator_begin(&it.iterator, player_data);
		for (it.datum = (player_datum *)data_iterator_next(&it.iterator);
			it.datum != NULL;
			it.datum = (player_datum *)data_iterator_next(&it.iterator))
		{
			if (it.datum->controller_index != k_no_controller)
			{
				achievement_manager_record_event(achievement_manager::get(), &event_data, it.iterator.index);
			}
		}
	}
}

void cinematic_render(void)
{
	struct s_perf_scope
	{
		s_perf_scope(wchar_t const *name)
		{
			perf_marker_begin(name);
		}
		~s_perf_scope()
		{
			perf_marker_end();
		}
	} scope(L"cinematic_render");

	if (cinematic_globals)
	{
		bool user_interface_active = user_interface_is_active();

		if (cinematic_globals->letter_box_amount > 0.0f && !user_interface_active)
		{
			pixel32 color = (PIN(real_to_long_round(cinematic_globals->letter_box_amount * 255.0f), 0, UNSIGNED_CHAR_MAX) & MASK(8)) << 24;
			rectangle2d bounds;
			rectangle2d upper_bound;
			rectangle2d lower_bound;

			get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);
			if (cinematic_globals->letter_box_pillarbox)
			{
				upper_bound.y1++;
				lower_bound.y1++;
				lower_bound.x1++;
			}
			else
			{
				upper_bound.x1++;
				lower_bound.x1++;
				lower_bound.y1++;
			}

			draw_quad(&upper_bound, color);
			draw_quad(&lower_bound, color);
		}

		for (long active_title_index = 0; active_title_index < k_maximum_active_cinematic_titles; active_title_index++)
		{
			s_cinematic_title_datum *title_datum = &cinematic_globals->active_titles[active_title_index];

			if (title_datum->title_index != NONE)
			{
				s_scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 953, global_scenario_get())->cutscene_chapter_titles, title_datum->title_index, s_scenario_cutscene_title);
				long string_list_index = global_scenario_get()->chapter_title_text.index;

				if (string_list_index != NONE)
				{
					c_static_wchar_string<512> title_text;
					bool ready;

					match_assert(THIS_FILE, 961, title);
					title_text.clear();
					string_list_get_normal_string(string_list_index, title->name, &title_text);
					ready = precache_wchar_string(title_text);

					if (ready)
					{
						rectangle2d bounds = title->bounds;
						real fade = 1.0f;

						{
							real_point2d anchor;

							new_hud_get_anchor_position_ex(2, &anchor, false);
							bounds.y0 = (short)(anchor.y - bounds.y0 * new_hud_screen_scale + new_hud_safe_area_offset);
							bounds.y1 = (short)(render.camera.viewport_bounds.y1 - bounds.y1 * new_hud_screen_scale + new_hud_safe_area_offset);
							bounds.x0 = (short)(anchor.x);
							bounds.x1 = (short)(render.camera.viewport_bounds.x1 - bounds.x1 * new_hud_screen_scale);

							if (bounds.x1 == bounds.x0 || bounds.y1 == bounds.y0)
							{
								bounds = hud_globals->defaults.default_title_bounds;
							}
						}

						if (!game_in_editor())
						{
							real fade_time = game_ticks_to_seconds((real)title_datum->title_timer);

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
							draw_string_set_format(_text_style_plain, (e_text_justification)title->justification, FLAG(_draw_text_wrap_horizontally_bit), 0);
							draw_string_set_color(&text_color);
							draw_string_set_shadow_color(&shadow_color);
							rasterizer_draw_wchar_string_scaled(&bounds, &bounds, NULL, 0, title_text, g_subtitle_scale, NULL, NULL);
						}
					}
				}
			}
		}
	}

	if (subtitle_should_render())
	{
		if (ustrnlen(g_external_subtitle, 512) != 0 && cinematic_globals->subtitle.string != 0)
		{
			subtitle_render_text(g_external_subtitle, cinematic_globals->subtitle.current_duration);
		}
		else if (h2a2_is_remastered())
		{
			if (g_h2a2_get_subtitle && !cache_file_suppresses_weather_callback())
			{
				real duration = 0.0f;
				wchar_t const *subtitle = g_h2a2_get_subtitle(&duration);

				if (subtitle)
				{
					c_static_wchar_string<512> text;

					text.set(subtitle);
					if (!subtitle_try_render_ui(subtitle, duration))
					{
						subtitle_render_text(text, duration);
					}
				}
			}
		}
		else
		{
			scenario *scenario = global_scenario_try_and_get();

			if (scenario && scenario->subtitles.index != NONE)
			{
				s_cinematic_globals_definition *globals = cinematic_globals;

				if (globals->subtitle.string != 0)
				{
					c_static_wchar_string<512> text;

					text.clear();
					string_list_get_normal_string(scenario->subtitles.index, globals->subtitle.string, &text);
					subtitle_render_text(text, globals->subtitle.current_duration);
				}
			}
		}
	}
}

static void subtitle_render_text(wchar_t const *text, real duration)
{
	long total_line_count = 0;
	long line_height = font_get_line_height(_subtitle_font);
	rectangle2d bounds;
	rectangle2d upper_bound;
	rectangle2d lower_bound;
	rectangle2d resolution;

	get_cinematic_bounds_classic(&bounds, &upper_bound, &lower_bound);
	rasterizer_get_resolution(&resolution);

	real horizontal_margin = 100.0f * new_hud_screen_scale;
	real vertical_margin = 0.03f * (real)(resolution.y1 - resolution.y0);

	bounds.x0 = (short)((real)bounds.x0 + horizontal_margin);
	bounds.x1 = (short)((real)bounds.x1 - horizontal_margin);
	bounds.y0 = (short)((real)bounds.y0 + vertical_margin);
	bounds.y1 = (short)((real)bounds.y1 - vertical_margin);

	draw_string_reset_state();
	draw_string_set_font(_subtitle_font);
	draw_string_set_format(_text_style_plain, _text_justification_center, FLAG(_draw_text_wrap_horizontally_bit), 0);

	bool ready = precache_wchar_string(text);

	if (ready)
	{
		rectangle2d text_bounds;
		rectangle2d cursor_bounds;
		long total_segments;

		draw_wchar_string_compute_bounds(&bounds, text, &text_bounds, &cursor_bounds, new_hud_screen_scale);
		total_segments = line_height > 0 ? MAX((text_bounds.y1 - text_bounds.y0) / line_height, 1) : 1;
		total_line_count += total_segments;
	}

	bounds.y0 = bounds.y1 - (short)(total_line_count * line_height);

	if (ready)
	{
		real_argb_color text_color;
		real_argb_color shadow_color;

		subtitle_compute_colors(&text_color, &shadow_color, duration);

		rectangle2d drop_shadow_bounds;
		drop_shadow_bounds.x0 = bounds.x0 + 1;
		drop_shadow_bounds.x1 = bounds.x1 + 1;
		drop_shadow_bounds.y0 = bounds.y0 + 2;
		drop_shadow_bounds.y1 = bounds.y1 + 2;

		draw_string_set_color(&shadow_color);
		rasterizer_draw_wchar_string_lite(&drop_shadow_bounds, text);

		draw_string_set_color(&text_color);
		rasterizer_draw_wchar_string_lite(&bounds, text);
	}
}

void cinematic_start_movie(char const *movie_name)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: cinematic start movie: %s", movie_name));

	if (g_h2a2_movie_log_enabled)
	{
		if (g_cinematic_log_start_time != NONE)
		{
			h2a2_cinematic_log_end();
		}

		g_cinematic_log_start_time = g_game_time_ticks;
		strncpy(g_cinematic_log_name, movie_name, sizeof(g_cinematic_log_name));
		g_h2a2_skip_button_state = false;
	}

	char const *const stop_movies[] =
	{
		"oldmombasa_chief_recovery_easy",
		"oldmombasa_chief_recovery_normal",
		"oldmombasa_chief_recovery_heroic",
		"oldmombasa_chief_recovery_get_real",
		"deltacontrol_2"
	};

	for (unsigned long i = 0; i < NUMBEROF(stop_movies); i++)
	{
		if (strcmp(movie_name, stop_movies[i]) == 0)
		{
			if (g_h2a2_movie_stop && !cache_file_suppresses_weather_callback())
			{
				g_h2a2_movie_stop(g_h2a2_movie_needs_resume);
				g_h2a2_movie_needs_resume = false;
			}
			break;
		}
	}

	if (g_h2a2_movie_start && !cache_file_suppresses_weather_callback())
	{
		h2a2_sub_180f8c680();
		g_h2a2_movie_start(movie_name);
		g_h2a2_movie_playing = true;
	}

	g_h2a2_movie_is_pre_rendered = false;

	char const *const prerendered_movies[] =
	{
		"gasgiant_1",
		"deltaapproach_1",
		"sentinelwalls_1",
		"highcharity_1"
	};

	for (unsigned long j = 0; j < NUMBEROF(prerendered_movies); j++)
	{
		if (strcmp(movie_name, prerendered_movies[j]) == 0)
		{
			g_h2a2_movie_is_pre_rendered = true;
			break;
		}
	}

	if (g_h2a2_skip_next_cinematic)
	{
		NETWORK_EVENT(_network_event_level_message, ("h2a2: h2a2_skip_next_cinematic"));

		g_h2a2_skip_next_cinematic = false;
		main_skip_cinematic();
	}
}

void cinematic_stop(void)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: cinematic stop"));

	g_h2a2_cinematic_movie_enabled = false;

	if (g_h2a2_movie_stop && !cache_file_suppresses_weather_callback())
	{
		g_h2a2_movie_stop(g_h2a2_movie_needs_resume);
		g_h2a2_movie_needs_resume = false;
		g_h2a2_movie_playing = false;
	}

	c_prediction_stats::generate_cinematic_prediction_scripts();

	if (g_h2a2_movie_log_enabled)
	{
		h2a2_cinematic_log_end();
	}

	object_set_custom_animations_prevent_lipsync_head_movement(false);
	object_set_custom_animations_hold_on_last_frame(false);
	game_pvs_clear_scripted_camera_pvs();

	bool is_active_remastered = g_h2a2_is_cinematic_active && g_h2a2_is_cinematic_active() && h2a2_is_remastered();

	if (g_h2a2_in_outro_transition)
	{
		g_h2a2_skip_flag_a = true;
	}
	else if (is_active_remastered)
	{
		g_h2a2_skip_flag_b = true;
	}
	else
	{
		cinematic_globals->letter_box = false;
		cinematic_set_unknown_display_option(true);
	}

	player_input_enable(true);
	ai_globals_dialogue_enable(true);
	cinematic_globals->cinematic_in_progress = false;
	rasterizer_cinematics_clear();
	rasterizer_set_near_clip_distance(0.0f);
	rasterizer_global_bloom_enter_cinematics(false);
	scripted_camera_cinematic_stop();
	hs_disable_cinematic_lightmap_shadow();
	enable_render_light_suppressor();
	h2a2_sub_180cf8210(!g_h2a2_skip_flag_a && !g_h2a2_skip_flag_b);

	if (shell_get_game_engine())
	{
		void *engine = shell_get_game_engine();
		((void (*)(void *))(*(void ***)engine)[0x2f0 / 8])(engine);
	}

	h2a2_sub_180cd6d50();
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

/* the name is ours */
bool campaign_cinematic_in_progress(void)
{
	bool result = false;

	if (game_in_progress() && game_is_campaign())
	{
		result = cinematic_in_progress();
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
	match_assert(THIS_FILE, 1312, cinematic_globals);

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
	memset(&cinematic_globals->subtitle, 0, sizeof(s_subtitle));
}

void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound)
{
	rectangle2d resolution;
	rasterizer_get_resolution(&resolution);

	real width = (real)(resolution.x1 - resolution.x0);
	real height = (real)(resolution.y1 - resolution.y0);
	real aspect = width / height;
	real ratio = k_cinematic_target_aspect_ratio / aspect;
	real coverage;

	if (aspect > k_cinematic_target_aspect_ratio)
	{
		cinematic_globals->letter_box_pillarbox = true;
		coverage = (1.0f - ratio) * 0.5f;
	}
	else
	{
		cinematic_globals->letter_box_pillarbox = false;
		real half = (ratio - 1.0f) * 0.5f;
		coverage = half / (half + half + 1.0f);
	}

	coverage *= cinematic_globals->letter_box_amount;
	cinematic_globals->letter_box_coverage = coverage;

	if (cinematic_globals->letter_box_pillarbox)
	{
		real offset = coverage * width;
		real x0 = (real)resolution.x0;
		real x1 = (real)resolution.x1;
		real y0 = (real)resolution.y0;
		real y1 = (real)resolution.y1;

		bounds->x0 = (short)real_to_long_round(x0 + offset);
		bounds->x1 = (short)real_to_long_round(x1 - offset);
		bounds->y0 = (short)real_to_long_round(y0);
		bounds->y1 = (short)real_to_long_round(y1);

		upper_bound->x0 = (short)real_to_long_round(x0);
		upper_bound->x1 = (short)real_to_long_round(x0 + offset);
		upper_bound->y0 = (short)real_to_long_round(y0);
		upper_bound->y1 = (short)real_to_long_round(y1);

		lower_bound->x0 = (short)real_to_long_round(x1 - offset);
		lower_bound->x1 = (short)real_to_long_round(x1);
		lower_bound->y0 = (short)real_to_long_round(y0);
		lower_bound->y1 = (short)real_to_long_round(y1);
	}
	else
	{
		real offset = coverage * height;
		real x0 = (real)resolution.x0;
		real x1 = (real)resolution.x1;
		real y0 = (real)resolution.y0;
		real y1 = (real)resolution.y1;

		bounds->x0 = (short)real_to_long_round(x0);
		bounds->x1 = (short)real_to_long_round(x1);
		bounds->y0 = (short)real_to_long_round(y0 + offset);
		bounds->y1 = (short)real_to_long_round(y1 - offset);

		upper_bound->x0 = (short)real_to_long_round(x0);
		upper_bound->x1 = (short)real_to_long_round(x1);
		upper_bound->y0 = (short)real_to_long_round(y0);
		upper_bound->y1 = (short)real_to_long_round(y0 + offset);

		lower_bound->x0 = (short)real_to_long_round(x0);
		lower_bound->x1 = (short)real_to_long_round(x1);
		lower_bound->y0 = (short)real_to_long_round(y1 - offset);
		lower_bound->y1 = (short)real_to_long_round(y1);
	}
}

void get_cinematic_bounds_classic(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound)
{
	rectangle2d resolution;
	rasterizer_get_resolution(&resolution);

	real percent_coverage = 0.0f;

	if (rasterizer_settings_get_screen_aspect_ratio() == _rasterizer_settings_aspect_ratio_4_by_3)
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

	real height = (real)(resolution.y1 - resolution.y0);

	bounds->x0 = (short)real_to_long_round((real)resolution.x0);
	bounds->x1 = (short)real_to_long_round((real)resolution.x1);
	bounds->y0 = (short)real_to_long_round((real)resolution.y0 + height * percent_coverage);
	bounds->y1 = (short)real_to_long_round((real)resolution.y1 - height * percent_coverage);

	upper_bound->x0 = (short)real_to_long_round((real)resolution.x0);
	upper_bound->x1 = (short)real_to_long_round((real)resolution.x1);
	upper_bound->y0 = (short)real_to_long_round((real)resolution.y0);
	upper_bound->y1 = (short)real_to_long_round((real)resolution.y0 + height * percent_coverage);

	lower_bound->x0 = (short)real_to_long_round((real)resolution.x0);
	lower_bound->x1 = (short)real_to_long_round((real)resolution.x1);
	lower_bound->y0 = (short)real_to_long_round((real)resolution.y1 - height * percent_coverage);
	lower_bound->y1 = (short)real_to_long_round((real)resolution.y1);
}

void cinematic_get_letterbox_info(real *out_coverage, bool *out_pillarbox)
{
	rectangle2d bounds;
	rectangle2d upper_bound;
	rectangle2d lower_bound;

	get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);
	*out_coverage = cinematic_globals->letter_box_coverage;
	*out_pillarbox = cinematic_globals->letter_box_pillarbox;
}

void subtitle_compute_colors(real_argb_color *out_text_color, real_argb_color *out_shadow_color, real duration)
{
	real alpha = 1.0f;

	if (duration <= k_subtitle_fade_time)
	{
		alpha = powf(duration * 4.0f, 1.9f);
	}

	out_text_color->alpha = alpha;
	out_text_color->red = 0.76078433f;
	out_text_color->green = 0.92941177f;
	out_text_color->blue = 1.0f;

	out_shadow_color->alpha = alpha;
	out_shadow_color->red = 0.0f;
	out_shadow_color->green = 0.0f;
	out_shadow_color->blue = 0.0f;
}

static bool subtitle_should_render(void)
{
	bool render_flag = false;
	e_language current_language = get_current_text_language();
	e_language map_language = get_active_language();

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
				render_flag = true;
			}
			else if (player_profile.subtitle_setting == _subtitle_setting_automatic && current_language != map_language)
			{
				render_flag = true;
			}
		}
	}

	return render_flag;
}

static bool subtitle_try_render_ui(wchar_t const *text, real duration)
{
	bool result = true;

	if (subtitle_should_render())
	{
		real_argb_color text_color;
		real_argb_color shadow_color;
		subtitle_compute_colors(&text_color, &shadow_color, duration);

		rectangle2d bounds;
		rectangle2d upper_bound;
		rectangle2d lower_bound;
		get_cinematic_bounds_classic(&bounds, &upper_bound, &lower_bound);

		rectangle2d resolution;
		rasterizer_get_resolution(&resolution);

		real vertical_margin = 0.03f * (real)(resolution.y1 - resolution.y0);
		bounds.y0 = (short)((real)bounds.y0 + vertical_margin);
		bounds.y1 = (short)((real)bounds.y1 - vertical_margin);

		void *engine = shell_get_game_engine();
		result = engine != NULL && ((bool (*)(void *, real_argb_color const *, real_argb_color const *, rectangle2d const *, wchar_t const *, real, long))(*(void ***)engine)[0x2c8 / 8])(
			engine, &text_color, &shadow_color, &bounds, text, duration, 2);
	}

	return result;
}

void hs_subtitle(string_id subtitle_id, real duration)
{
	if (!g_h2a2_is_cinematic_active || !g_h2a2_is_cinematic_active() || !h2a2_is_remastered())
	{
		wchar_t empty[512];
		ascii_string_to_wchar_string("", empty, 512);
		memset(g_external_subtitle, 0, 0);
		memcpy(g_external_subtitle, empty, sizeof(g_external_subtitle));

		c_static_wchar_string<512> string;
		string.clear();
		scenario *scenario = global_scenario_try_and_get();

		if (scenario)
		{
			string_list_get_normal_string(scenario->subtitles.index, subtitle_id, &string);
			if (string.get_string()[0] != 0)
			{
				if (!subtitle_try_render_ui(string.get_string(), duration))
				{
					cinematic_globals->subtitle.string = subtitle_id;
					cinematic_globals->subtitle.current_duration = duration + k_subtitle_fade_time;
				}
				return;
			}
		}

		char const *failed = string_id_get_string_const(subtitle_id);
		if (!failed)
		{
			failed = "";
		}
		error(_error_silent, "subtitle: failed to find string %s", failed);
	}
}

void subtitle_set_external(wchar_t const *text, real duration)
{
	if (!subtitle_try_render_ui(text, duration))
	{
		wchar_t copy[512];
		ustrnzcpy(copy, text, 512);
		memcpy(g_external_subtitle, copy, sizeof(g_external_subtitle));
		cinematic_globals->subtitle.string = (string_id)NONE;
		cinematic_globals->subtitle.current_duration = duration + k_subtitle_fade_time;
	}
}

real cinematic_get_vertical_field_of_view(real horizontal)
{
	real width = (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
	real height = (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
	real aspect_ratio = 16.0f / 9.0f;

	if (width > 0.0f && height > 0.0f)
	{
		aspect_ratio = CLAMP(width / height, 0.2f, 5.0f);
	}

	real half_tangent = tangent(0.5f * horizontal);
	if (aspect_ratio > 16.0f / 9.0f)
	{
		half_tangent /= 16.0f / 9.0f;
	}
	else
	{
		half_tangent /= aspect_ratio;
	}
	return 2.0f * arctangent(half_tangent, 1.0f);
}
