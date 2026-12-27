/*
HUD.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cutscene/cinematics.h"
#include "devices/device_controls.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/hud_nav_points.h"
#include "interface/hud_unit.h"
#include "interface/hud_weapon.h"
#include "interface/interface.h"
#include "interface/motion_sensor.h"
#include "interface/weapon_hud_interface_definition.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/text_group.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud.cpp"

enum
{
	NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS = 16
};

/* ---------- prototypes */

#ifdef DEBUG
static void temporary_hud_draw_reticle(real angle, real_argb_color const *color);
static void temporary_hud_draw(long user_index);
#endif
static void hud_render_action_response(long user_index);
static bool weapon_state_is_depleted(weapon_interface_state const *state);
static short get_object_icon_text_index(long object_index);
static void hud_render_player_indicators(long user_index);
static void hud_render_player_indicator(long user_index, long player_index);

/* ---------- globals */

bool disable_hud = false;
bool temporary_hud = false;
hud_globals_definition *hud_globals = NULL;
hud_scripted_globals_definition *hud_scripted_globals = NULL;

/* ---------- code */

void hud_initialize(void)
{
	hud_scripted_globals = (hud_scripted_globals_definition *)game_state_malloc("hud scripted globals", NULL, sizeof(*hud_scripted_globals));
	match_assert(THIS_FILE, 73, hud_scripted_globals);
	temporary_hud = false;
	disable_hud = false;
	hud_messaging_initialize();
	hud_initialize_unit_interface();
	hud_initialize_weapon_interface();
	hud_initialize_nav_points();
	motion_sensor_initialize();
}

void hud_dispose(void)
{
	motion_sensor_dispose();
	hud_dispose_nav_points();
	hud_dispose_weapon_interface();
	hud_dispose_unit_interface();
	hud_messaging_dispose();
}

void hud_initialize_for_new_map(void)
{
	csmemset(hud_scripted_globals, 0, sizeof(*hud_scripted_globals));
	hud_scripted_globals->show_hud = !disable_hud;
	hud_scripted_globals->show_hud_help_text = true;
	hud_scripted_globals->show_hud_messages = true;
	match_assert(THIS_FILE, 104, interface_get_tag_index(_interface_hud_globals)!=NONE);
	hud_globals = hud_globals_definition_get(interface_get_tag_index(_interface_hud_globals));
	hud_messaging_initialize_for_new_map();
	hud_initialize_unit_interface_for_new_map();
	hud_initialize_weapon_interface_for_new_map();
	hud_initialize_nav_points_for_new_map();
	motion_sensor_initialize_for_new_map();
}

void hud_dispose_from_old_map(void)
{
	motion_sensor_dispose_from_old_map();
	hud_dispose_nav_points_from_old_map();
	hud_dispose_weapon_interface_from_old_map();
	hud_dispose_unit_interface_from_old_map();
	hud_messaging_dispose_from_old_map();
}

bool scripted_show_hud(bool show)
{
	hud_scripted_globals->show_hud = show;

	return hud_scripted_globals->show_hud;
}

bool scripted_show_hud_help_text(bool show)
{
	hud_scripted_globals->show_hud_help_text = show;

	return hud_scripted_globals->show_hud_help_text;
}

bool scripted_show_hud_messages(bool show)
{
	hud_scripted_globals->show_hud_messages = show;

	return hud_scripted_globals->show_hud_messages;
}

void hud_update(void)
{
	motion_sensor_tick();
	hud_messaging_globals_update();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		hud_update_weapon(user_index);
		hud_update_unit(user_index);
		hud_update_nav_points(user_index);
		hud_play_unit_sounds(user_index);
	}
}

void hud_draw_screen(void)
{
	long player_index = player_index_from_user_index(render.user_index);

	rasterizer_hud_begin();

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		short perspective = director_get_perspective(render.user_index);

		if (hud_scripted_globals->show_hud)
		{
			bool draw_world_hud = false;

			if (perspective != _director_perspective_neutral && perspective != _director_perspective_scripted && player->unit_index != NONE)
			{
				draw_world_hud = true;
			}

			if (draw_world_hud)
			{
				hud_render_weapon_interface(render.user_index);
			}

			hud_render_action_response(render.user_index);

			if (draw_world_hud)
			{
				hud_render_player_indicators(render.user_index);
				hud_render_unit_interface(render.user_index);
				hud_render_nav_points(render.user_index);
				hud_render_damage_indicators(render.user_index);
			}
		}

		if (hud_scripted_globals->show_hud_messages)
		{
			hud_messaging_update(render.user_index);
		}

#ifdef DEBUG
		if (temporary_hud)
		{
			temporary_hud_draw(render.user_index);
		}
#endif
	}

	rasterizer_hud_end();
}

#ifdef DEBUG
static void temporary_hud_draw(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		long weapon_index = unit_get_current_weapon(player->unit_index);
		long equipment_index = unit_get_current_equipment(player->unit_index);

		if (equipment_index != NONE)
		{
			sprintf(temporary, "%s (press WHITE to use)|n", strrchr(tag_get_name(object_get(equipment_index)->definition_index), '\\') + 1);
		}
		else
		{
			sprintf(temporary, "|n");
		}

		if (unit->unit.current_grenade_index != NONE)
		{
			s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count ?
				TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, unit->unit.current_grenade_index, s_game_globals_grenade) :
				NULL;

			if (grenade)
			{
				sprintf(
					temporary + strlen(temporary),
					"%d %s|n",
					unit->unit.grenade_counts[unit->unit.current_grenade_index],
					tag_name_strip_path(tag_get_name(grenade->projectile.index)));
			}
		}

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition);

				sprintf(
					temporary + strlen(temporary),
					"%s|ntotal %d/%d|nloaded %d/%d|nheat %3.2f|nage %3.2f|n",
					strrchr(tag_get_name(weapon->definition_index), '\\') + 1,
					weapon->weapon.magazines[0].rounds_total,
					magazine_definition->rounds_total_maximum,
					weapon->weapon.magazines[0].rounds_loaded,
					magazine_definition->rounds_loaded_maximum,
					weapon->weapon.heat,
					weapon->weapon.age);
			}
			else
			{
				sprintf(temporary + strlen(temporary), "%s|n", strrchr(tag_get_name(weapon->definition_index), '\\') + 1);
			}

			sprintf(
				temporary + strlen(temporary),
				"%s%s",
				player->powerup_durations[_player_powerup_active_camouflage] > 0.0f ? "ACTIVE-CAMOUFLAGE " : "",
				player->powerup_durations[_player_powerup_full_spectrum_vision] > 0.0f ? "FULL-SPECTRUM VISION " : "");

			temporary_hud_draw_reticle(
				weapon_definition->weapon.aim_assist_parameters.autoaim_angle / weapon_get_zoom_magnification(weapon_index, player_control_get_zoom_level(user_index)),
				player_control_get_autoaim_level(user_index) < 1.0f ? global_real_argb_blue : global_real_argb_red);

			{
				weapon_trigger *trigger = &weapon->weapon.triggers[0];
				weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, 0, weapon_trigger_definition);
				real error = TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) ? weapon->weapon.primary_trigger : trigger->error;
				real reticle_angle = (1.0f - error) * trigger_definition->projectile_error_angle_lower_bound + error * trigger_definition->projectile_error_angle_upper_bound;

				temporary_hud_draw_reticle(reticle_angle, global_real_argb_yellow);
			}
		}

		{
			rectangle2d bounds = render.camera.window_bounds;

			bounds.x0 += 100;
			draw_string_set_format(_text_style_plain, _text_justification_left, 0);
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, temporary);
		}
	}
}

static void temporary_hud_draw_reticle(real angle, real_argb_color const *color)
{
	real_point3d points[NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS];
	short point_index;
	real radius = tangent(0.5f * angle) * (1.0f / 16.0f);
	real theta_step = (2.0f * _pi) / NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS;
	real current_theta = 0.0f;

	for (point_index = 0; point_index < NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS; point_index++)
	{
		set_real_point3d(&points[point_index], cosine(current_theta) * radius, sine(current_theta) * radius, -1.0f / 16.0f);
		matrix4x3_transform_point(&render.projection.view_to_world, &points[point_index], &points[point_index]);
		current_theta += theta_step;
	}

	for (point_index = 0; point_index < NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS; point_index++)
	{
		OLD_render_debug_line(false, &points[point_index], &points[(point_index + 1) % NUMBER_OF_TEMPORARY_HUD_RETICLE_POINTS], color);
	}
}
#endif

static void hud_render_action_response(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	short respawn_failure = players_get_respawn_failure();

	if (respawn_failure != _player_respawn_failure_none && player->unit_index == NONE)
	{
		switch (respawn_failure)
		{
		case _player_respawn_failure_combat:
			hud_set_state_message(user_index, _hud_message_respawn_failed_combat);
			break;
		case _player_respawn_failure_enemies:
			hud_set_state_message(user_index, _hud_message_respawn_failed_unsafe);
			break;
		case _player_respawn_failure_moving:
			hud_set_state_message(user_index, _hud_message_respawn_failed_moving);
			break;
		case _player_respawn_failure_vehicle:
			hud_set_state_message(user_index, _hud_message_respawn_failed_vehicle);
			break;
		case _player_respawn_failure_waiting:
		case _player_respawn_failure_cinematic:
		case _player_respawn_failure_game_lost:
			break;
		default:
			match_unreachable(THIS_FILE, 390);
			break;
		}
	}
	else
	{
		short icon_text_index = get_object_icon_text_index(player->action_object_index);

		switch (player->action_result)
		{
		case _player_action_result_pickup_powerup:
		case _player_action_result_pickup_weapon:
			hud_set_state_message(user_index, _hud_message_pickup);
			hud_set_state_message_text(user_index, 0, icon_text_index, false);
			break;
		case _player_action_result_swap_for_powerup:
			hud_set_state_message(user_index, _hud_message_swap_powerup);
			hud_set_state_message_text(user_index, 0, get_object_icon_text_index(unit_get_current_equipment(player->unit_index)), false);
			hud_set_state_message_text(user_index, 1, icon_text_index, false);
			break;
		case _player_action_result_exit_vehicle:
			{
				unit_datum *unit = unit_get(player->unit_index);

				hud_set_state_message(user_index, _hud_message_exit_vehicle);
				hud_set_state_message_text(user_index, 0, get_object_icon_text_index(unit->object.parent_object_index), false);
			}
			break;
		case _player_action_result_touch_device:
			{
				control_datum *control = control_get(player->action_object_index);

				if (control->control.hud_override_index != NONE)
				{
					hud_set_state_message(user_index, _hud_message_custom_device);
					hud_set_state_message_text(user_index, 0, control->control.hud_override_index, true);
				}
				else
				{
					hud_set_state_message(user_index, _hud_message_touch_device);
					hud_set_state_message_text(user_index, 0, icon_text_index, false);
				}
			}
			break;
		case _player_action_result_swap_for_weapon:
			{
				weapon_datum *weapon = weapon_try_and_get(player->action_object_index);

				if (weapon)
				{
					icon_hud_element_definition const *icon = NULL;
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

					if (weapon_definition->weapon.interface_definition.hud_interface.index != NONE)
					{
						icon = &weapon_hud_interface_definition_get(weapon_definition->weapon.interface_definition.hud_interface.index)->messaging_icon;

						if (icon->sequence_index == NONE)
						{
							icon = NULL;
						}
					}

					hud_set_state_message(user_index, _hud_message_swap_weapon);

					if (icon)
					{
						hud_set_state_message_icon(user_index, 0, icon);
					}
					else
					{
						hud_set_state_message_text(user_index, 0, icon_text_index, false);
					}
				}
			}
			break;
		case _player_action_result_add_weapon_to_inventory:
			{
				weapon_datum *weapon = weapon_try_and_get(player->action_object_index);

				if (weapon)
				{
					icon_hud_element_definition const *icon = NULL;
					weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

					if (weapon_definition->weapon.interface_definition.hud_interface.index != NONE)
					{
						icon = &weapon_hud_interface_definition_get(weapon_definition->weapon.interface_definition.hud_interface.index)->messaging_icon;

						if (icon->sequence_index == NONE)
						{
							icon = NULL;
						}
					}

					hud_set_state_message(user_index, _hud_message_pickup);

					if (icon)
					{
						hud_set_state_message_icon(user_index, 0, icon);
					}
					else
					{
						hud_set_state_message_text(user_index, 0, icon_text_index, false);
					}
				}
			}
			break;
		case _player_action_result_enter_vehicle:
		case _player_action_result_evict_from_vehicle:
			hud_set_state_message(user_index, _hud_message_enter_vehicle);
			hud_set_state_message_text(
				user_index,
				0,
				TAG_BLOCK_GET_ELEMENT(&unit_definition_get(unit_get(player->action_object_index)->definition_index)->unit.seats, player->action_seat_index, unit_seat)->icon_text_index,
				false);
			hud_set_state_message_text(user_index, 1, icon_text_index, false);
			break;
		case _player_action_result_flip_vehicle:
			hud_set_state_message(user_index, _hud_message_flip_vehicle);
			hud_set_state_message_text(user_index, 0, get_object_icon_text_index(player->action_object_index), false);
			break;
		default:
			{
				long buffer_length = 1024;
				wchar_t buffer[1024];

				if (game_engine_get_state_message(player_index, buffer, buffer_length))
				{
					hud_enable_custom_state_message(user_index, true);
					hud_set_state_text(user_index, buffer);
				}
				else if (player->unit_index == NONE)
				{
					hud_enable_custom_state_message(user_index, false);
				}
				else
				{
					long weapon_index = unit_get_current_weapon(player->unit_index);
					unit_datum *unit = unit_get(player->unit_index);
					bool show_message = false;
					bool weapon_switch_allowed = true;

					if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
					{
						unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
						unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent_unit->definition_index)->unit.seats, unit->unit.parent_seat_index, unit_seat);

						weapon_switch_allowed = !TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit) && !TEST_FLAG(seat->flags, _unit_seat_is_driver_bit);
					}

					if (weapon_index != NONE && weapon_switch_allowed)
					{
						weapon_interface_state weapon_state;
						long desired_weapon_index = weapon_index;

						weapon_build_weapon_interface_state(weapon_index, &weapon_state);

						if (weapon_state_is_depleted(&weapon_state))
						{
							short current_weapon_index = unit->unit.current_weapon_index;
							short inventory_index = current_weapon_index;
							short weapon_count = unit_get_weapon_count(player->unit_index);

							do
							{
								inventory_index = unit_inventory_next_weapon(player->unit_index, inventory_index, 1);
								desired_weapon_index = unit_inventory_get_weapon(player->unit_index, inventory_index);
								weapon_build_weapon_interface_state(desired_weapon_index, &weapon_state);
							}
							while (weapon_state_is_depleted(&weapon_state) && desired_weapon_index != weapon_index && --weapon_count == 0);

							if (!weapon_state_is_depleted(&weapon_state) && desired_weapon_index != weapon_index)
							{
								weapon_datum *next_weapon = weapon_try_and_get(desired_weapon_index);

								hud_set_state_message(user_index, _hud_message_remind_to_switch_weapons);

								if (next_weapon)
								{
									icon_hud_element_definition const *icon = NULL;
									weapon_definition *weapon_definition = weapon_definition_get(next_weapon->definition_index);

									if (weapon_definition->weapon.interface_definition.hud_interface.index != NONE)
									{
										icon = &weapon_hud_interface_definition_get(weapon_definition->weapon.interface_definition.hud_interface.index)->messaging_icon;

										if (icon->sequence_index == NONE)
										{
											icon = NULL;
										}
									}

									if (icon)
									{
										hud_set_state_message_icon(user_index, 0, icon);
									}
									else
									{
										hud_set_state_message_text(user_index, 0, icon_text_index, false);
									}

									show_message = true;
								}
							}
						}
					}

					if (!show_message)
					{
						hud_enable_custom_state_message(user_index, false);
					}
				}
			}
			break;
		}
	}
}

static bool weapon_state_is_depleted(weapon_interface_state const *state)
{
	return (state->magazines[0].rounds_loaded_maximum && !state->magazines[0].rounds_loaded && !state->magazines[0].rounds_inventory) ||
		state->age == 1.0f;
}

static short get_object_icon_text_index(long object_index)
{
	return object_index == NONE ? NONE : object_definition_get(object_get(object_index)->definition_index)->object.icon_text_index;
}

void hud_load(bool begin)
{
	short string_index = begin ? hud_globals->loading_begin_index : hud_globals->loading_end_index;

	scripted_hud_messages_clear();

	if (string_index != NONE)
	{
		hud_print_message(players_first_active_user(), hud_get_item_string(string_index));
	}
}

void hud_autosave(bool begin)
{
	short string_index = begin ? hud_globals->checkpoint_begin_index : hud_globals->checkpoint_end_index;

	scripted_hud_messages_clear();

	if (begin && hud_globals->checkpoint_sound.index != NONE)
	{
		unspatialized_impulse_sound_new(hud_globals->checkpoint_sound.index, 1.0f);
	}

	if (string_index != NONE)
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				hud_print_message(user_index, hud_get_item_string(string_index));
			}
		}
	}
}

wchar_t *hud_get_item_string(long index)
{
	static wchar_t *default_string = L"";
	wchar_t *text = default_string;
	long string_list_index = hud_globals->messaging.hud_item_messages.index;

	if (string_list_index != NONE)
	{
		unicode_string_list_group_header *string_list = unicode_string_list_definition_get(string_list_index);

		if (string_list && index >= 0 && index < string_list->string_references.count)
		{
			text = unicode_string_list_get_string(string_list_index, (short)index);
		}
	}

	return text;
}

void hud_picked_up_grenade(long user_index, long item_definition_index)
{
	if (user_index != NONE)
	{
		hud_add_item_message(user_index, item_definition_index, 1, NONE);
	}
}

void hud_picked_up_ammunition(long user_index, long item_definition_index, short count)
{
	if (user_index != NONE)
	{
		hud_add_item_message(user_index, item_definition_index, count, 1);
	}
}

void hud_picked_up_weapon(long user_index, long item_definition_index)
{
	if (user_index != NONE)
	{
		hud_add_item_message(user_index, item_definition_index, 0, 0);
	}
}

void hud_picked_up_powerup(long user_index, long item_definition_index)
{
	if (user_index != NONE)
	{
		hud_add_item_message(user_index, item_definition_index, 0, 0);
	}
}

static void hud_render_player_indicators(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);

	if ((game_is_campaign() || game_engine_display_team_indicators()) && !cinematic_in_progress())
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);

		while (iterator.next())
		{
			player_datum *target_player = iterator.get_datum();

			if (iterator.get_index() != player_index && target_player->team_index == player->team_index && target_player->unit_index != NONE)
			{
				hud_render_player_indicator(user_index, iterator.get_index());
			}
		}
	}
}

static void hud_render_player_indicator(long user_index, long player_index)
{
	player_datum *player = player_get(player_index);
	real_point3d center;
	real_point3d view_point;
	real_point2d screen_pos;

	unit_get_head_position(player->unit_index, &center);
	center.z += 0.3f;
	matrix4x3_transform_point(&render.projection.world_to_view, &center, &view_point);

	if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_pos))
	{
		bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(interface_get_tag_index(_interface_bitmap_multiplayer_hud), 0, 0);

		if (texture_cache_bitmap_precache(bitmap, 0.0f))
		{
			point2d corner;
			real_rectangle2d clip;
			real fade;

			corner.x = (short)(real_to_long_round(screen_pos.x) - render.camera.viewport_bounds.x0);
			corner.y = (short)(real_to_long_round(screen_pos.y) - render.camera.viewport_bounds.y0);
			fade = PIN(1.0f - (-view_point.z - render.camera.z_near) * 100.0f / (render.camera.z_far - render.camera.z_near), 0.075f, 1.0f);
			clip.x0 = 0.0f;
			clip.x1 = 1.0f;
			clip.y0 = (1.0f - fade) * 0.5f;
			clip.y1 = 1.0f;
			interface_draw_bitmap(bitmap, &corner, &clip, 1.0f, 0.0f, 1.0f);
		}
	}
}
