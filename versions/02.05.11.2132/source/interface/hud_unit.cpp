/*
HUD_UNIT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cutscene/cinematics.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "effects/player_effects.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_sounds.h"
#include "interface/hud_unit.h"
#include "interface/motion_sensor.h"
#include "interface/unit_hud_interface_definition.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_unit.cpp"

enum
{
	_hud_panel_health_dont_show_bit = 0,
	_hud_panel_health_blink_bit,
	_hud_panel_shield_dont_show_bit,
	_hud_panel_shield_blink_bit,
	_hud_panel_motion_sensor_dont_show_bit,
	_hud_panel_motion_sensor_blink_bit,
	NUMBER_OF_SCRIPTED_UNIT_PANELS
};

enum
{
	MAXIMUM_UNIT_HUDS = 34
};

/* ---------- types */

struct unit_hud_state
{
	real last_shield_vitality;
	real last_body_vitality;
	real fade_time;
	long last_shield_hit_time;
	long last_shield_flash_time;
	long last_health_flash_time;
	long last_motion_sensor_flash_time;
	long last_unit_index;
	word auxilary_active_type_flags;
	short auxilary_flash_time[NUMBER_OF_UNIT_AUXILARY_METERS];
	word sound_flags;
	long last_sound_handles[MAXIMUM_NUMBER_OF_HUD_SOUNDS];
};

struct unit_hud_globals_definition
{
	unit_hud_state hud_states[k_number_of_users];
	long script_flags;
};

/* ---------- globals */

static unit_hud_globals_definition *unit_hud_globals;

/* ---------- code */

static inline unit_hud_state *get_hud_state(long user_index)
{
	match_assert(THIS_FILE, 89, unit_hud_globals);
	match_assert(THIS_FILE, 90, user_index>=0 && user_index<k_number_of_users);

	return &unit_hud_globals->hud_states[user_index];
}

static inline void initialize_hud_state(unit_hud_state *hud_state)
{
	csmemset(hud_state->auxilary_flash_time, NONE, sizeof(hud_state->auxilary_flash_time));
	hud_state->last_shield_vitality = hud_state->last_body_vitality = -1.0f;
	hud_state->last_health_flash_time = NONE;
	hud_state->last_motion_sensor_flash_time = NONE;
	hud_state->fade_time = -1.0f;
	hud_state->last_unit_index = NONE;

	return;
}

void hud_initialize_unit_interface(void)
{
	unit_hud_globals = (unit_hud_globals_definition *)game_state_malloc("hud unit interface", NULL, sizeof(*unit_hud_globals));
	match_assert(THIS_FILE, 118, unit_hud_globals);

	return;
}

void hud_initialize_unit_interface_for_new_map(void)
{
	match_assert(THIS_FILE, 128, unit_hud_globals);
	csmemset(unit_hud_globals, 0, sizeof(*unit_hud_globals));

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		unit_hud_state *hud_state = get_hud_state(user_index);

		initialize_hud_state(hud_state);
		hud_state->sound_flags = 0;
		csmemset(hud_state->last_sound_handles, NONE, sizeof(hud_state->last_sound_handles));
	}

	return;
}

void hud_dispose_unit_interface_from_old_map(void)
{
	return;
}

void hud_dispose_unit_interface(void)
{
	return;
}

void scripted_hud_show_health(bool show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_health(bool blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_health_blink_bit, blink);

	return;
}

void scripted_hud_show_shield(bool show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_shield(bool blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_blink_bit, blink);

	return;
}

void scripted_hud_show_motion_sensor(bool show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_motion_sensor(bool blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_blink_bit, blink);

	return;
}

void hud_play_unit_sounds(long user_index)
{
	unit_hud_state *hud_state = get_hud_state(user_index);
	long player_index = player_index_from_user_index(user_index);
	long unit_index = NONE;
	unit_datum *unit = NULL;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		unit_index = player->unit_index;
		if (player->unit_index != NONE)
		{
			unit = unit_get(unit_index);
		}
		else
		{
			unit_index = hud_state->last_unit_index;
			unit = unit_try_and_get(unit_index);
			if (!unit)
			{
				unit_index = NONE;
			}
		}
	}

	if (unit_index != NONE)
	{
		unit_definition const *definition = unit_definition_get(unit->definition_index);
		bool splitscreen = players_user_active_count() > 1;
		long hud_index = unit_definition_get_active_hud_index(definition, splitscreen);

		if (hud_index != NONE)
		{
			unit_hud_interface_definition *unit_hud = unit_hud_interface_definition_get(hud_index);
			long flags = 0;

			if (TEST_FLAG(unit->object.flags, _object_on_media_bit) || unit->object.body_vitality <= 0.0f)
			{
				unit_index = NONE;
				unit = NULL;
			}
			else if (hud_scripted_globals->show_hud && !cinematic_in_progress())
			{
				if (hud_state->last_shield_vitality != -1.0f &&
					game_engine_has_shield(player_index) &&
					!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit))
				{
					SET_FLAG(flags, _unit_hud_shield_recharging, TEST_FLAG(unit->object.damage_flags, _object_shield_charging_bit));
					SET_FLAG(flags, _unit_hud_shield_damage, hud_state->last_shield_vitality > unit->object.shield_vitality);
					SET_FLAG(flags, _unit_hud_shield_low, unit->object.shield_vitality < 0.25f && unit->object.shield_vitality > 0.0f);
					SET_FLAG(flags, _unit_hud_shield_empty, unit->object.shield_vitality == 0.0f);
				}
				if (!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit))
				{
					SET_FLAG(flags, _unit_hud_health_low, unit->object.body_vitality < 0.25f);
					SET_FLAG(flags, _unit_hud_health_empty, TEST_FLAG(unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _unit_hud_minor_damage, hud_state->last_body_vitality > unit->object.body_vitality && hud_state->last_body_vitality - unit->object.body_vitality < 0.1875f);
					SET_FLAG(flags, _unit_hud_major_damage, hud_state->last_body_vitality - unit->object.body_vitality >= 0.1875f);
				}
			}

			hud_play_sound(user_index, flags, &unit_hud->warning_sounds, hud_state->last_sound_handles, &hud_state->sound_flags);
		}
	}

	hud_state->last_unit_index = unit_index;

	return;
}

void hud_fix_unit_data(long old_user_index, long new_user_index)
{
	match_assert(THIS_FILE, 285, old_user_index>=0 && old_user_index<k_number_of_users);
	match_assert(THIS_FILE, 286, new_user_index>=0 && new_user_index<k_number_of_users);

	*get_hud_state(new_user_index) = *get_hud_state(old_user_index);

	return;
}

void hud_update_unit(long user_index)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_hud_state *hud_state = get_hud_state(user_index);

		if (hud_state->last_body_vitality == -1.0f)
		{
			hud_state->last_body_vitality = unit->object.body_vitality;
		}
		if (hud_state->last_shield_vitality == -1.0f)
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
		}

		if (hud_state->last_shield_vitality > unit->object.shield_vitality)
		{
			if (hud_state->fade_time < 0.0f || hud_state->fade_time > 1.0f)
			{
				hud_state->last_shield_hit_time = game_time_get();
			}
			if (game_time_get() - hud_state->last_shield_hit_time < 15)
			{
				hud_state->fade_time = 0.0f;
			}
			else
			{
				hud_state->last_shield_vitality = unit->object.shield_vitality;
				hud_state->fade_time += (real)(game_time_get() - hud_state->last_shield_hit_time) / 30.0f;
				hud_state->last_shield_hit_time = game_time_get();
			}
		}
		else if (hud_state->last_shield_vitality < unit->object.shield_vitality)
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
			hud_state->fade_time = -1.0f;
			hud_state->last_shield_hit_time = game_time_get();
		}
		else
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
			if (hud_state->fade_time > 0.0f)
			{
				hud_state->fade_time += (real)(game_time_get() - hud_state->last_shield_hit_time) / 30.0f;
			}
			hud_state->last_shield_hit_time = game_time_get();
		}
	}

	return;
}

void hud_render_unit_interface(long user_index)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		unit_hud_state *local_hud_state = get_hud_state(user_index);
		bool splitscreen = render_globals.player_window_count > 1;
		long unit_indices[MAXIMUM_UNIT_HUDS] = { unit_index };
		long unit_hud_indices[MAXIMUM_UNIT_HUDS] = { unit_definition_get_active_hud_index(unit_definition, splitscreen) };
		long unit_count = 1;
		unsigned long auxilary_flags = 0;
		unsigned long aux_activated_when_disabled_flags = 0;
		real auxilary_values[NUMBER_OF_UNIT_AUXILARY_METERS] = { 0.0f };

		if (local_hud_state->last_unit_index == NONE)
		{
			initialize_hud_state(local_hud_state);
		}

		local_hud_state->last_unit_index = unit_index;

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long parent_unit_index = unit->object.parent_object_index;
			unit_datum *parent_unit = unit_get(parent_unit_index);
			struct unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
			long parent_hud_index = unit_definition_get_active_hud_index(parent_unit_definition, splitscreen);
			if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
			{
				long child_index;

				if (parent_hud_index != NONE)
				{
					unit_indices[unit_count] = parent_unit_index;
					unit_hud_indices[unit_count++] = parent_hud_index;
				}
				for (child_index = parent_unit->object.first_child_object_index; child_index != NONE && unit_count < NUMBEROF(unit_indices); )
				{
					object_datum *child_object = object_get(child_index);
					unit_datum *child = unit_try_and_get(child_index);

					if (child && child->object.parent_object_index == parent_unit_index && child->unit.parent_seat_index != NONE)
					{
						unit_indices[unit_count] = child_index;
						unit_hud_indices[unit_count++] = unit_definition_get_seat_active_hud_index(parent_unit_definition, child->unit.parent_seat_index, splitscreen);
					}
					child_index = child_object->object.next_object_index;
				}
			}
		}

		SET_FLAG(auxilary_flags, _auxilary_meter_integrated_light, unit->unit.integrated_light_power == 1.0f);
		SET_FLAG(aux_activated_when_disabled_flags, _auxilary_meter_integrated_light,
			!TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit) && unit->unit.integrated_light_battery < 0.2f &&
			TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit));
		auxilary_values[_auxilary_meter_integrated_light] = unit->unit.integrated_light_battery;

		while (unit_count--)
		{
			unit_datum *hud_unit = unit_try_and_get(unit_indices[unit_count]);
			if (hud_unit && unit_hud_indices[unit_count] != NONE)
			{
				unit_hud_interface_definition *unit_hud = unit_hud_interface_definition_get(unit_hud_indices[unit_count]);

				if (unit_hud->background.interface_bitmap.index != NONE)
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
					hud_draw_static_element(user_index, &unit_hud->absolute_placement, &unit_hud->background, flags, NONE);
				}

				if (game_engine_has_shield(hud_unit->unit.player_index) && !TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit))
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_flashing_bit, hud_unit->object.shield_vitality < 0.25f || TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_blink_bit));
					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
					if (unit_count == 0)
					{
						if (TEST_FLAG(flags, _hud_draw_flashing_bit))
						{
							if (local_hud_state->last_shield_flash_time == NONE)
							{
								local_hud_state->last_shield_flash_time = game_time_get();
							}
						}
						else
						{
							local_hud_state->last_shield_flash_time = NONE;
						}
					}

					if (unit_hud->shield_meter.meter.meter_bitmap.index != NONE)
					{
						static long overcharge = 4;
						real last_shield_vitality = unit_count == 0 ? local_hud_state->last_shield_vitality : hud_unit->object.shield_vitality;
						short value_scale = unit_hud->shield_meter.meter.value_scale ? unit_hud->shield_meter.meter.value_scale : 255;
						{
							meter_hud_element_definition overcharge_meter = unit_hud->shield_meter.meter;
							unsigned long color[5] = { 0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x7F00FF };

							{
								unsigned long *current_color = color;
								long overcharge_index;

								for (overcharge_index = 0; overcharge_index <= overcharge; overcharge_index++)
								{
									bool is_base = overcharge_index == 0;
									real overcharge_base = (real)overcharge_index;
									real vitality = PIN(hud_unit->object.shield_vitality - overcharge_base, 0.0f, 1.0f);
									real last_vitality = PIN(last_shield_vitality - overcharge_base, 0.0f, 1.0f);
									bool fading = last_vitality > vitality;

									if (!fading)
									{
										last_vitality = vitality;
									}

									if (vitality <= 0.0f && last_vitality <= 0.0f)
									{
										break;
									}

									overcharge_meter.min_color = *current_color;
									overcharge_meter.max_color = *current_color;
									hud_draw_meter(
										user_index,
										&unit_hud->absolute_placement,
										is_base ? &unit_hud->shield_meter.meter : &overcharge_meter,
										(byte)PIN(real_to_long_round(value_scale * vitality), 0, 255),
										(byte)PIN(real_to_long_round(value_scale * last_vitality), 0, 255),
										flags,
										fading ? local_hud_state->fade_time : -1.0f,
										vitality);
									current_color++;
								}
							}
						}
					}

					if (unit_hud->shield_meter.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(user_index, &unit_hud->absolute_placement, &unit_hud->shield_meter.background, flags, local_hud_state->last_shield_flash_time);
					}
				}

				if (!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit))
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_flashing_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_shield_depleted_bit) || TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_blink_bit));
					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
					if (unit_count == 0)
					{
						if (TEST_FLAG(flags, _hud_draw_flashing_bit))
						{
							if (local_hud_state->last_health_flash_time == NONE)
							{
								local_hud_state->last_health_flash_time = game_time_get();
							}
						}
						else
						{
							local_hud_state->last_health_flash_time = NONE;
						}
					}
					if (unit_hud->health_meter.meter.meter_bitmap.index != NONE)
					{
						static bool show_health_meter[k_number_of_users] = { true, true, true, true };
						short value_scale = unit_hud->health_meter.meter.value_scale ? unit_hud->health_meter.meter.value_scale : 8;
						meter_hud_element_definition health_meter = unit_hud->health_meter.meter;
						real display_vitality;

						if (hud_unit->object.body_vitality >= 1.0f)
						{
							show_health_meter[user_index] = true;
							health_meter.min_color = health_meter.max_color;
							display_vitality = 1.0f;
						}
						else if (hud_unit->object.body_vitality > 0.25f)
						{
							show_health_meter[user_index] = true;
							health_meter.max_color = 0xFFFFFF00;
							health_meter.min_color = health_meter.max_color;
							display_vitality = 1.0f;
						}
						else
						{
							show_health_meter[user_index] = game_time_get() / TICKS_PER_SECOND % 2 > 0;
							health_meter.max_color = health_meter.min_color;
							display_vitality = 1.0f;
						}

						if (show_health_meter[user_index])
						{
							hud_draw_meter(
								user_index,
								&unit_hud->absolute_placement,
								&health_meter,
								(byte)PIN(real_to_long_chop(value_scale * display_vitality), 0, 255),
								(byte)PIN(real_to_long_chop(value_scale * display_vitality), 0, 255),
								flags,
								-1.0f,
								display_vitality);
						}
					}
					if (unit_hud->health_meter.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(user_index, &unit_hud->absolute_placement, &unit_hud->health_meter.background, flags, local_hud_state->last_health_flash_time);
					}
					local_hud_state->last_body_vitality = hud_unit->object.body_vitality;
				}

				if (unit_count == 0 && !TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_dont_show_bit) && game_engine_hud_draw_motion_sensor(hud_unit->unit.player_index))
				{
					short flags = 0;
					hud_absolute_placement_definition absolute_placement;

					absolute_placement.corner = _hud_bottom_left;
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
					SET_FLAG(flags, _hud_draw_flashing_bit, TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_blink_bit));
					if (TEST_FLAG(flags, _hud_draw_flashing_bit))
					{
						if (local_hud_state->last_motion_sensor_flash_time == NONE)
						{
							local_hud_state->last_motion_sensor_flash_time = game_time_get();
						}
					}
					else
					{
						local_hud_state->last_motion_sensor_flash_time = NONE;
					}
					if (unit_hud->motion_sensor.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(user_index, &absolute_placement, &unit_hud->motion_sensor.background, flags, NONE);
					}
					if (unit_hud->motion_sensor.foreground.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(user_index, &absolute_placement, &unit_hud->motion_sensor.foreground, flags, NONE);
					}
					{
						point2d corner;

						hud_calculate_point(user_index, &absolute_placement, &unit_hud->blip_placement, NULL, splitscreen, 0.0f, &corner);
						motion_sensor_draw_screen(user_index, splitscreen, &corner);
					}
				}
				{
					auxilary_panel_definition *panel = &unit_hud->auxilary_panel;
					word auxilary_overlay_flags = 0;
					short index;
					short flags = 0;

					SET_FLAG(auxilary_overlay_flags, _auxilary_overlay_team, game_engine_has_teams());
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
					for (index = 0; index < panel->auxilary_overlays.count; index++)
					{
						auxilary_overlay_definition *overlay = TAG_BLOCK_GET_ELEMENT(&panel->auxilary_overlays, index, auxilary_overlay_definition);

						if (TEST_FLAG(auxilary_overlay_flags, overlay->type))
						{
							if (TEST_FLAG(overlay->flags, _auxilary_overlay_use_team_color_bit))
							{
								overlay->static_element.colors.color = (real_rgb_color_to_pixel32(&hud_unit->object.base_change_colors[0]) & 0x00FFFFFF) | 0xFF000000;
							}
							hud_draw_static_element(user_index, &panel->absolute_placement, &overlay->static_element, flags, NONE);
						}
					}
				}
				{
					short index;

					for (index = 0; index < unit_hud->auxilary_meters.count; index++)
					{
						auxilary_meter_definition *meter = TAG_BLOCK_GET_ELEMENT(&unit_hud->auxilary_meters, index, auxilary_meter_definition);

						if (TEST_FLAG(local_hud_state->auxilary_active_type_flags, meter->type) && !TEST_FLAG(auxilary_flags, meter->type))
						{
							local_hud_state->auxilary_flash_time[meter->type] = NONE;
						}
						if (TEST_FLAG(auxilary_flags, meter->type))
						{
							long background_index = meter->panel.background.interface_bitmap.index;
							long meter_index = meter->panel.meter.meter_bitmap.index;

							short flags = 0;

							SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
							SET_FLAG(flags, _hud_draw_flashing_bit, auxilary_values[meter->type] <= meter->panel.aux_extras.min_cutoff);
							local_hud_state->auxilary_flash_time[meter->type] += game_time_get_elapsed();
							local_hud_state->auxilary_flash_time[meter->type] %= 2 * get_flash_duration(&meter->panel.background.colors);
							if (background_index != NONE)
							{
								hud_draw_static_element(user_index, &unit_hud->absolute_placement, &meter->panel.background, flags, game_time_get() - local_hud_state->auxilary_flash_time[meter->type]);
							}
							if (meter_index != NONE)
							{
								short value_scale = meter->panel.meter.value_scale;

								hud_draw_meter(user_index, &unit_hud->absolute_placement, &meter->panel.meter,
									(byte)PIN(real_to_long_round(auxilary_values[meter->type] * value_scale), 0, 255),
									(byte)PIN(real_to_long_round(auxilary_values[meter->type] * value_scale), 0, 255),
									flags, -1.0f, auxilary_values[meter->type]);
							}
						}
						else if (TEST_FLAG(aux_activated_when_disabled_flags, meter->type) ||
							(local_hud_state->auxilary_flash_time[meter->type] != NONE && local_hud_state->auxilary_flash_time[meter->type] < get_flash_duration(&meter->panel.background.colors)))
						{
							long background_index = meter->panel.background.interface_bitmap.index;

							short flags = 0;

							SET_FLAG(flags, _hud_draw_in_multiplayer_bit, splitscreen);
							SET_FLAG(flags, _hud_draw_flashing_bit, true);
							local_hud_state->auxilary_flash_time[meter->type] += game_time_get_elapsed();
							if (background_index != NONE)
							{
								hud_draw_static_element(user_index, &unit_hud->absolute_placement, &meter->panel.background, flags, game_time_get() - local_hud_state->auxilary_flash_time[meter->type]);
							}
						}
						else
						{
							local_hud_state->auxilary_flash_time[meter->type] = NONE;
						}
					}
				}
				local_hud_state->auxilary_active_type_flags = (word)auxilary_flags;
			}
		}
	}

	return;
}

void hud_render_damage_indicators(long user_index)
{
	if (user_index != NONE)
	{
		long unit_index = USER_GET_UNIT_INDEX(user_index);
		unit_datum *unit = unit_get(unit_index);

		if (unit)
		{
			hud_damage_indicators_definition *indicator_definition = &hud_globals->damage_indicators;
			bool splitscreen = render_globals.player_window_count > 1;
			real scale = hud_globals_get_scale(splitscreen);
			byte damage_indicators[4];

			player_effect_get_damage_indicators(user_index, damage_indicators);
			for (short index = 0; index < NUMBEROF(damage_indicators); index++)
			{
				if (damage_indicators[index] > 0)
				{
					real_point2d screen_position;
					real theta;

					switch (index)
					{
					case 0:
						screen_position.y = render.camera.window_bounds.y0 + indicator_definition->top_offset;
						screen_position.x = (render.camera.viewport_bounds.x0 + render.camera.viewport_bounds.x1) / 2;
						theta = _pi;
						break;
					case 1:
						screen_position.x = render.camera.window_bounds.x0 + indicator_definition->left_offset;
						screen_position.y = (render.camera.viewport_bounds.y0 + render.camera.viewport_bounds.y1) / 2;
						theta = 0.5f * _pi;
						break;
					case 2:
						screen_position.y = render.camera.window_bounds.y1 - indicator_definition->bottom_offset;
						screen_position.x = (render.camera.viewport_bounds.x0 + render.camera.viewport_bounds.x1) / 2;
						theta = 0.0f;
						break;
					case 3:
						screen_position.x = render.camera.window_bounds.x1 - indicator_definition->right_offset;
						screen_position.y = (render.camera.viewport_bounds.y0 + render.camera.viewport_bounds.y1) / 2;
						theta = 3.0f * 0.5f * _pi;
						break;
					default:
						match_unreachable(THIS_FILE, 870);
						break;
					}

					screen_position.x -= render.camera.viewport_bounds.x0;
					screen_position.y -= render.camera.viewport_bounds.y0;

					{
						long bitmap_index = indicator_definition->indicator_bitmap.index;
						short sequence_index = splitscreen ? indicator_definition->multiplayer_sequence_index : indicator_definition->sequence_index;
						bitmap_data *bitmap = NULL;
						real_rectangle2d const *clip = NULL;

						hud_retrieve_bitmap_and_bounding_rect(bitmap_index, sequence_index, 0, &bitmap, &clip);
						if (bitmap && texture_cache_bitmap_precache(bitmap, 0.0f))
						{
							point2d corner;
							unsigned long color;
							byte alpha;

							corner.x = (short)screen_position.x;
							corner.y = (short)screen_position.y;
							color = indicator_definition->color;
							alpha = damage_indicators[index] > 100 ? 255 : 255 * damage_indicators[index] / 100;
							hud_draw_bitmap_direct(bitmap, _hud_center, &corner, clip, scale, theta, color, false);
						}
					}
				}
			}
		}
		else
		{
			player_effect_clear_damage_indicators(user_index);
		}
	}

	return;
}

void hud_tick_shield(long player_index, real amount)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		unit_hud_state *hud_state = get_hud_state(user_index);

		hud_state->last_shield_vitality -= amount;
	}

	return;
}
