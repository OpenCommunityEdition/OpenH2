/*
HUD.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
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
#include "interface/interface.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "items/item_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/main_screenshot.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\hud.cpp"

enum
{
	k_number_of_temporary_hud_reticle_points = 16
};

/* The state text changes when its id does. These are added to the index of the object the text is about. */
enum
{
	_hud_state_text_respawn_failure_combat = 0x1,
	_hud_state_text_respawn_failure_enemies = 0x2,
	_hud_state_text_respawn_failure_moving = 0x4,
	_hud_state_text_respawn_failure_vehicle = 0x8,
	_hud_state_text_switch_to_weapon = 0x10,
	_hud_state_text_pickup_or_dual_wield = 0x20,
	_hud_state_text_swap_or_dual_wield = 0x40,
	_hud_state_text_dual_wield_only = 0x80,
	_hud_state_text_pickup_primary = 0x100,
	_hud_state_text_swap_primary = 0x200,
	_hud_state_text_touch_device = 0x400,
	_hud_state_text_enter_seat = 0x800,
	_hud_state_text_flip_vehicle = 0x1000,
	_hud_state_text_trade_weapon = 0x4000,
	_hud_state_text_boarding_melee = 0x8000,
	_hud_state_text_boarding_grenade = 0x10000
};

/* ---------- prototypes */

static void temporary_hud_draw(long user_index);
static void temporary_hud_draw_reticle(real angle, real_argb_color const *color);
static void hud_render_action_response(long user_index);
static bool weapon_state_is_depleted(weapon_interface_state const *state);
static void hud_render_player_indicators(long user_index);
static void hud_render_player_indicator(long user_index, long player_index);

/* ---------- globals */

bool disable_hud = false;
bool temporary_hud = false;
hud_globals_definition *hud_globals = NULL;
hud_scripted_globals_definition *hud_scripted_globals = NULL;

/* ---------- code */

static bool weapon_state_is_depleted(
	weapon_interface_state const *state)
{
	bool depleted = false;

	if (state->magazine_count > 0 && state->magazines[0].rounds_loaded_maximum != 0 && state->magazines[0].rounds_loaded == 0 && state->magazines[0].rounds_inventory == 0)
	{
		depleted = true;
	}

	if (state->age == 1.0f)
	{
		depleted = true;
	}

	return depleted;
}

hud_globals_definition const *hud_globals_get(
	void)
{
	return hud_globals;
}

void hud_initialize(
	void)
{
	hud_scripted_globals = (hud_scripted_globals_definition *)game_state_malloc("hud scripted globals", NULL, sizeof(*hud_scripted_globals));
	match_assert(THIS_FILE, 102, hud_scripted_globals);
	temporary_hud = false;
	disable_hud = false;
	hud_messaging_initialize();
	hud_initialize_nav_points();
	motion_sensor_initialize();
	new_hud_initialize();
}

void hud_dispose(
	void)
{
	motion_sensor_dispose();
	hud_dispose_nav_points();
	hud_messaging_dispose();
	new_hud_dispose();
}

void hud_initialize_for_new_map(
	void)
{
	csmemset(hud_scripted_globals, 0, sizeof(*hud_scripted_globals));
	hud_scripted_globals->show_hud = !disable_hud;
	hud_scripted_globals->show_hud_help_text = false;
	hud_scripted_globals->show_hud_messages = true;
	match_assert(THIS_FILE, 139, interface_get_tag_index(_interface_hud_globals)!=NONE);
	hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));
	hud_messaging_initialize_for_new_map();
	hud_initialize_nav_points_for_new_map();
	motion_sensor_initialize_for_new_map();
	new_hud_initialize_for_new_map();
}

void hud_dispose_from_old_map(
	void)
{
	motion_sensor_dispose_from_old_map();
	hud_dispose_nav_points_from_old_map();
	hud_messaging_dispose_from_old_map();
	new_hud_dispose_from_old_map();
}

void hud_handle_tag_changes(
	void)
{
	hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));
}

bool scripted_show_hud_help_text(
	bool show)
{
	hud_scripted_globals->show_hud_help_text = show;

	return hud_scripted_globals->show_hud_help_text;
}

bool scripted_show_hud_messages(
	bool show)
{
	hud_scripted_globals->show_hud_messages = show;

	return hud_scripted_globals->show_hud_messages;
}

void hud_update(
	void)
{
	motion_sensor_update();
	new_hud_update();
	hud_messaging_globals_update();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		hud_update_nav_points(user_index);

		if (hud_scripted_globals->show_hud_messages)
		{
			hud_messaging_update(user_index);
		}
	}
}

void hud_draw_screen(
	void)
{
	long player_index = player_index_from_user_index(render.user_index);

	rasterizer_hud_begin();
	game_engine_render_before_ui();

	if (player_index != NONE &&
		game_engine_hud_should_render(player_index) &&
		!hud_rendering_disabled())
	{
		player_datum *player = player_get(player_index);
		short perspective = director_get_perspective(render.user_index);

		if (hud_scripted_globals->show_hud)
		{
			bool draw_world_hud = false;

			if (perspective != _director_perspective_neutral &&
				perspective != _director_perspective_scripted &&
				player->unit_index != NONE)
			{
				draw_world_hud = true;
			}

			hud_render_action_response(render.user_index);

			if (draw_world_hud)
			{
				hud_render_player_indicators(render.user_index);
				hud_render_nav_points(render.user_index);
			}
		}

		if (hud_scripted_globals->show_hud_messages)
		{
			hud_messaging_render(render.user_index);
		}

#ifdef DEBUG
		if (temporary_hud)
		{
			temporary_hud_draw(render.user_index);
		}
#endif
	}

	new_hud_draw_screen();
	rasterizer_hud_end();
}

static void temporary_hud_draw(
	long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		long weapon_index = unit_inventory_get_weapon(
			player->unit_index,
			unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[0]);
		long equipment_index = unit_get_current_equipment(player->unit_index);
		char text[1024];

		csstrnzcpy(text, "", sizeof(text));

		if (equipment_index != NONE)
		{
			csnzappendf(
				text,
				sizeof(text),
				"%s (press WHITE to use)",
				strrchr(tag_get_name(object_get(equipment_index)->definition_index), '\\') + 1);
		}

		csstrnzcat(text, "|n", sizeof(text));

		if (unit->unit.current_grenade_index != NONE)
		{
			s_game_globals_grenade *grenade = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), grenades, unit->unit.current_grenade_index, s_game_globals_grenade);

			if (grenade)
			{
				csnzappendf(
					text,
					sizeof(text),
					"%d %s|n",
					unit->unit.grenade_counts[unit->unit.current_grenade_index],
					tag_name_strip_path(tag_get_name(grenade->projectile.index)));
			}
		}

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			csnzappendf(
				text,
				sizeof(text),
				"%s|n",
				strrchr(tag_get_name(weapon->definition_index), '\\') + 1);

			if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition);

				csnzappendf(
					text,
					sizeof(text),
					"ammo %d/%d|nloaded %d/%d|nheat %3.2f|nage %3.2f|n",
					weapon->weapon.magazines[0].rounds_inventory,
					magazine_definition->rounds_inventory_maximum,
					weapon->weapon.magazines[0].rounds_loaded,
					magazine_definition->rounds_loaded_maximum,
					weapon->weapon.heat,
					weapon->weapon.age);
			}

			csnzappendf(
				text,
				sizeof(text),
				"%s%s",
				player->powerup_durations[_player_powerup_active_camouflage] > 0.0f ? "ACTIVE-CAMOUFLAGE " : "",
				player->powerup_durations[_player_powerup_full_spectrum_vision] > 0.0f ? "FULL-SPECTRUM VISION " : "");

			temporary_hud_draw_reticle(
				weapon_definition->weapon.aim_assist_parameters.autoaim_angle / weapon_get_zoom_magnification(weapon_index, player_control_get_zoom_level(user_index)),
				player_control_get_target_autoaim_level(user_index) < 1.0f ? global_real_argb_blue : global_real_argb_red);

			{
				weapon_barrel *trigger = &weapon->weapon.barrels[0];
				weapon_barrel_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, 0, weapon_barrel_definition);
				real error = trigger->current_error;
				real error_angle = interpolate_linear(trigger_definition->projectile_error_angle_lower_bound, trigger_definition->projectile_error_angle_upper_bound, error);

				temporary_hud_draw_reticle(error_angle, global_real_argb_yellow);
			}
		}

		{
			rectangle2d bounds = render.camera.window_bounds;

			bounds.x0 += 100;
			draw_string_set_format(_text_style_plain, _text_justification_left, 0);
			draw_string_set_color(global_real_argb_white);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, text);
		}
	}
}

static void temporary_hud_draw_reticle(
	real angle,
	real_argb_color const *color)
{
	real_point3d points[k_number_of_temporary_hud_reticle_points];
	short point_index;
	real radius = tangent(0.5f * angle) * (1.0f / 16.0f);
	real theta_step = (2.0f * _pi) / k_number_of_temporary_hud_reticle_points;
	real current_theta = 0.0f;

	for (point_index = 0; point_index < k_number_of_temporary_hud_reticle_points; point_index++)
	{
		set_real_point3d(&points[point_index], cosine(current_theta) * radius, sine(current_theta) * radius, -1.0f / 16.0f);
		matrix4x3_transform_point(&render.projection.view_to_world, &points[point_index], &points[point_index]);
		current_theta += theta_step;
	}

	for (point_index = 0; point_index < k_number_of_temporary_hud_reticle_points; point_index++)
	{
		render_debug_line(false, &points[point_index], &points[(point_index + 1) % k_number_of_temporary_hud_reticle_points], color);
	}
}

static void hud_render_action_response(
	long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	short respawn_failure = players_get_respawn_failure();
	s_player_action_context const *player_action = player_control_get_action_context(user_index);

	if (respawn_failure != _player_respawn_failure_none && player->unit_index == NONE)
	{
		switch (respawn_failure)
		{
		case _player_respawn_failure_combat:
			hud_set_state_text(user_index, _string_id_hud_respawn_faliure_combat, _hud_state_text_respawn_failure_combat, hud_globals->primary_message_sound.index);
			break;
		case _player_respawn_failure_enemies:
			hud_set_state_text(user_index, _string_id_hud_respawn_faliure_unsafe, _hud_state_text_respawn_failure_enemies, hud_globals->primary_message_sound.index);
			break;
		case _player_respawn_failure_moving:
			hud_set_state_text(user_index, _string_id_hud_respawn_faliure_moving, _hud_state_text_respawn_failure_moving, hud_globals->primary_message_sound.index);
			break;
		case _player_respawn_failure_vehicle:
			hud_set_state_text(user_index, _string_id_hud_respawn_faliure_vehicle, _hud_state_text_respawn_failure_vehicle, hud_globals->primary_message_sound.index);
			break;
		case _player_respawn_failure_editor:
		case _player_respawn_failure_cinematic:
		case _player_respawn_failure_waiting:
		case _player_respawn_failure_game_lost:
			break;
		default:
			match_unreachable(THIS_FILE, 468);
			break;
		}
	}
	else if (player_action->interaction.type == _player_interaction_none)
	{
		if (player->unit_index == NONE)
		{
			hud_enable_custom_state_message(user_index, false);
		}
		else
		{
			long weapon_index = unit_inventory_get_weapon(
				player->unit_index,
				unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[0]);
			long secondary_weapon_index = unit_inventory_get_weapon(
				player->unit_index,
				unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[1]);
			unit_datum *unit = unit_get(player->unit_index);
			bool show_message = false;
			bool weapon_switch_allowed = true;
			string_id boarding_melee_string = _string_id_empty_string;
			string_id boarding_grenade_string = _string_id_empty_string;

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(
					&_assert_return(
						match_assert_return(THIS_FILE, 492, unit_definition_get(parent_unit->definition_index)),
						"_assert_return( ((struct unit_definition *)tag_get((UNIT_DEFINITION_TAG), ((parent_unit->definition_index)))), \"unit_definition_get(parent_unit->definition_index)\", \"..\\\\interface\\\\hud.cpp\", 492 )",
						THIS_FILE,
						492)->unit.seats,
					unit->unit.parent_seat_index, unit_seat);

				weapon_switch_allowed = !seat->flags.test(_unit_seat_gunner_bit) && !seat->flags.test(_unit_seat_driver_bit);

				if (seat->flags.test(_unit_seat_boarding_bit))
				{
					object_marker marker;

					if (unit_get_grenade_count(player->unit_index, unit_get_current_grenade_type(player->unit_index)) > 0 &&
						seat->boarding_grenade_marker != _string_id_empty_string &&
						object_get_markers_by_string_id(unit->object.parent_object_index, seat->boarding_grenade_marker, &marker, 1) == 1)
					{
						boarding_grenade_string = seat->boarding_grenade_string_id;
					}

					boarding_melee_string = seat->boarding_melee_string_id;
				}
			}

			if (boarding_grenade_string != _string_id_empty_string)
			{
				hud_set_state_text(
					user_index,
					boarding_grenade_string,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->object.parent_object_index) + _hud_state_text_boarding_grenade,
					hud_globals->secondary_message_sound.index);
				show_message = true;
			}
			else if (boarding_melee_string != _string_id_empty_string)
			{
				hud_set_state_text(
					user_index,
					boarding_melee_string,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->object.parent_object_index) + _hud_state_text_boarding_melee,
					hud_globals->secondary_message_sound.index);
				show_message = true;
			}
			else if (weapon_index != NONE && weapon_switch_allowed)
			{
				bool weapon_depleted;

				{
					weapon_interface_state weapon_state;
					weapon_interface_state secondary_weapon_state;

					weapon_build_weapon_interface_state(weapon_index, &weapon_state);
					weapon_depleted = weapon_state_is_depleted(&weapon_state);

					if (secondary_weapon_index != NONE)
					{
						weapon_build_weapon_interface_state(secondary_weapon_index, &secondary_weapon_state);
						weapon_depleted = weapon_depleted && weapon_state_is_depleted(&secondary_weapon_state);
					}
				}

				if (weapon_depleted)
				{
					long next_weapon_index = NONE;

					for (long slot_index = 0; slot_index < k_maximum_weapons_per_unit; slot_index++)
					{
						long candidate_index = unit->unit.weapon_object_indices[slot_index];

						if (candidate_index != NONE && candidate_index != weapon_index && candidate_index != secondary_weapon_index)
						{
							weapon_interface_state candidate_state;

							weapon_build_weapon_interface_state(candidate_index, &candidate_state);

							if (!weapon_state_is_depleted(&candidate_state))
							{
								next_weapon_index = candidate_index;
								break;
							}
						}
					}

					if (next_weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(next_weapon_index);
						weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

						hud_set_state_text(
							user_index,
							weapon_definition->item.switch_to_message,
							DATUM_INDEX_TO_ABSOLUTE_INDEX(next_weapon_index) + _hud_state_text_switch_to_weapon,
							hud_globals->secondary_message_sound.index);
						show_message = true;
					}
				}
			}

			if (!show_message)
			{
				hud_set_state_text_from_buffer(user_index, L"", NONE, NONE);
				hud_enable_custom_state_message(user_index, false);
			}
		}
	}
	else
	{
		switch (player_action->interaction.type)
		{
		case _player_interaction_pick_up_weapon:
		case _player_interaction_pick_up_multiplayer_weapon:
			if (player_interaction_exists(player_index, _object_mask_weapon, &player_action->interaction))
			{
				weapon_datum *interaction_weapon = weapon_get(player_action->interaction.object_index);
				weapon_definition *definition = weapon_definition_get(interaction_weapon->definition_index);

				match_assert(THIS_FILE, 605, definition);

				string_id text = _string_id_empty_string;
				long id = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_action->interaction.object_index);
				long state_sound_tag_index = NONE;
				unsigned long interaction_flags = player_action->interaction.pick_up_flags;

				if (TEST_BIT(interaction_flags, _player_pick_up_weapon_secondary_add_bit) || TEST_BIT(interaction_flags, _player_pick_up_weapon_secondary_swap_bit))
				{
					if (TEST_BIT(interaction_flags, _player_pick_up_weapon_primary_add_bit))
					{
						text = definition->item.pickup_or_dual_wield_message;
						id += _hud_state_text_pickup_or_dual_wield;
						state_sound_tag_index = hud_globals->secondary_message_sound.index;
					}
					else if (TEST_BIT(interaction_flags, _player_pick_up_weapon_primary_swap_bit))
					{
						text = definition->item.swap_or_dual_wield_message;
						id += _hud_state_text_swap_or_dual_wield;
						state_sound_tag_index = hud_globals->secondary_message_sound.index;
					}
					else
					{
						text = definition->item.dual_wield_only_message;
						id += _hud_state_text_dual_wield_only;
						state_sound_tag_index = hud_globals->secondary_message_sound.index;
					}
				}
				else
				{
					if (TEST_BIT(interaction_flags, _player_pick_up_weapon_primary_add_bit))
					{
						text = definition->item.pickup_primary_message;
						id += _hud_state_text_pickup_primary;
						state_sound_tag_index = hud_globals->primary_message_sound.index;
					}
					else if (TEST_BIT(interaction_flags, _player_pick_up_weapon_primary_swap_bit))
					{
						text = definition->item.swap_primary_message;
						id += _hud_state_text_swap_primary;
						state_sound_tag_index = hud_globals->primary_message_sound.index;
					}
					else
					{
						text = definition->item.pickup_primary_message;
					}
				}

				hud_set_state_text(user_index, text, id, state_sound_tag_index);
			}
			break;
		case _player_interaction_touch_device:
			if (player_interaction_exists(player_index, _object_mask_control, &player_action->interaction))
			{
				string_id action_string = control_get_action_string(player_action->interaction.object_index);

				if (action_string != _string_id_empty_string)
				{
					hud_set_state_text(
						user_index,
						action_string,
						DATUM_INDEX_TO_ABSOLUTE_INDEX(player_action->interaction.object_index) + _hud_state_text_touch_device,
						hud_globals->primary_message_sound.index);
				}
			}
			break;
		case _player_interaction_evict_from_vehicle:
		case _player_interaction_enter_vehicle:
		case _player_interaction_board_vehicle:
			if (player_interaction_exists(player_index, _object_mask_unit, &player_action->interaction))
			{
				unit_datum *unit = unit_get(player_action->interaction.object_index);

				match_assert(THIS_FILE, 685, unit);

				unit_definition *unit_definition = unit_definition_get(unit->definition_index);

				match_assert(THIS_FILE, 687, unit_definition);

				long seat_index = player_action->interaction.seat_index;
				string_id message = _string_id_empty_string;

				if (seat_index >= 0 && seat_index < unit_definition->unit.seats.count)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(
						&unit_definition->unit.seats,
						seat_index, unit_seat);

					message = seat->enter_seat_string_id;
				}

				hud_set_state_text(
					user_index,
					message,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(player_action->interaction.object_index) + _hud_state_text_enter_seat,
					hud_globals->primary_message_sound.index);
			}
			break;
		case _player_interaction_flip_vehicle:
			if (player_interaction_exists(player_index, _object_mask_vehicle, &player_action->interaction))
			{
				object_datum *vehicle = (object_datum *)object_get_and_verify_type(player_action->interaction.object_index, _object_mask_vehicle);
				vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

				match_assert(THIS_FILE, 709, vehicle_definition);

				hud_set_state_text(
					user_index,
					vehicle_definition->vehicle.flip_message,
					DATUM_INDEX_TO_ABSOLUTE_INDEX(player_action->interaction.object_index) + _hud_state_text_flip_vehicle,
					hud_globals->primary_message_sound.index);
			}
			break;
		case _player_interaction_trade_weapon:
			{
				unit_datum *unit = unit_try_and_get(player_action->interaction.object_index);

				if (unit)
				{
					long weapon_index = unit_inventory_get_weapon(
						player_action->interaction.object_index,
						unit_get(player_action->interaction.object_index)->unit.current_weapon_set.weapon_indices[0]);

					if (weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_index);
						weapon_definition *weapon_def = weapon_definition_get(weapon->definition_index);

						if (weapon_def->item.switch_to_from_ai_message != _string_id_empty_string && weapon_def->item.switch_to_from_ai_message != _string_id_invalid)
						{
							hud_set_state_text(
								user_index,
								weapon_def->item.switch_to_from_ai_message,
								DATUM_INDEX_TO_ABSOLUTE_INDEX(player_action->interaction.object_index) + _hud_state_text_trade_weapon,
								hud_globals->primary_message_sound.index);
						}
#ifdef DEBUG
						else
						{
							hud_set_state_text_from_buffer(user_index, L"NEED TO EDIT NEW HUD STRINGS", 0, NONE);
						}
#endif
					}
				}
			}
			break;
		}
	}
}

void hud_load(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_loading_begin : _string_id_hud_loading_end;

		scripted_hud_messages_clear();
		hud_print_message(players_first_active_user(), message);
	}
}

void hud_saving(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_saving_begin : _string_id_hud_saving_end;

		scripted_hud_messages_clear();
		hud_print_message(players_first_active_user(), message);
	}
}

void hud_autosave(
	bool begin)
{
	if (game_is_campaign())
	{
		string_id message = begin ? _string_id_hud_autosave_begin : _string_id_hud_autosave_end;

		scripted_hud_messages_clear();

		if (begin && hud_globals->checkpoint_sound.index != NONE)
		{
			unspatialized_impulse_sound_new(hud_globals->checkpoint_sound.index, 1.0f);
		}

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				hud_print_message(user_index, message);
			}
		}
	}
}

wchar_t const *hud_get_item_string(
	long index)
{
	return L"";
}

wchar_t const *hud_get_icon_string(
	long index)
{
	return L"";
}

void hud_picked_up_grenade(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);
		match_assert(THIS_FILE, 876, item_definition);

		c_static_wchar_string<512> singular;
		c_static_wchar_string<512> plural;

		hud_get_string(item_definition->item.singular_quantity_message, &singular);
		hud_get_string(item_definition->item.plural_quantity_message, &plural);
		hud_print_quantity_message(user_index, singular, plural, 1);
	}
}

void hud_picked_up_ammunition(
	long user_index,
	long item_definition_index,
	short count)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);
		match_assert(THIS_FILE, 903, item_definition);

		c_static_wchar_string<512> singular;
		c_static_wchar_string<512> plural;

		hud_get_string(item_definition->item.singular_quantity_message, &singular);
		hud_get_string(item_definition->item.plural_quantity_message, &plural);
		hud_print_quantity_message(user_index, singular, plural, count);
	}
}

void hud_dropped_weapon(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE)
	{
		item_definition *item_definition = item_definition_get(item_definition_index);
		match_assert(THIS_FILE, 928, item_definition);

		c_static_wchar_string<512> singular;
		c_static_wchar_string<512> plural;

		hud_get_string(item_definition->item.singular_quantity_message, &singular);
		hud_get_string(item_definition->item.plural_quantity_message, &plural);
		hud_freeze_quantity_message(user_index, singular, plural);
	}
}

void hud_picked_up_weapon(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);

		match_assert(THIS_FILE, 950, item_definition);
		hud_print_message(user_index, item_definition->item.picked_up_message);
	}
}

void hud_picked_up_powerup(
	long user_index,
	long item_definition_index)
{
	if (user_index != NONE && (!game_is_multiplayer() || players_user_active_count() < 2))
	{
		item_definition *item_definition = item_definition_get(item_definition_index);

		match_assert(THIS_FILE, 966, item_definition);
		hud_print_message(user_index, item_definition->item.picked_up_message);
	}
}

static void hud_render_player_indicators(
	long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);

	if ((game_is_campaign() || game_engine_hud_should_render_team_indicators()) && !cinematic_in_progress())
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);

		while (iterator.next())
		{
			player_datum *target_player = iterator.get_datum();
			bool enemy = game_is_campaign() ?
				target_player->configuration.team_index != player->configuration.team_index :
				game_engine_team_is_enemy(target_player->configuration.team_index, player->configuration.team_index);

			if (iterator.get_index() != player_index && !enemy && target_player->unit_index != NONE)
			{
				hud_render_player_indicator(user_index, iterator.get_index());
			}
		}
	}
}

static void hud_render_player_indicator(
	long user_index,
	long player_index)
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

		if (bitmap && texture_cache_bitmap_precache(bitmap, 0.0f))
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

bool hud_rendering_disabled(
	void)
{
	return screenshot_disable_hud();
}
