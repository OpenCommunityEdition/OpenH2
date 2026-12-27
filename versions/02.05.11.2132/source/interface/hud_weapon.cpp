/*
HUD_WEAPON.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_weapon.h"
#include "interface/weapon_hud_interface_definition.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\hud_weapon.cpp"

enum
{
	_hud_show_crosshair_bit = 0,
	_hud_show_ammo_bit
};

enum
{
	NO_TARGET_NUMBER_BITS = 0xFFC00000
};

/* ---------- types */

union weapon_hud_number
{
	real value;
	long bits;
};

struct weapon_hud_state
{
	long last_weapon_flash_time[NUMBER_OF_WEAPON_HUD_STATES];
	long last_weapon_index;
	long last_grenade_flash_time;
};

union crosshair_state
{
	long reference_data;
	real frame_index;
};

struct crosshair_hud_state
{
	crosshair_state states[NUMBER_OF_CROSSHAIR_STATES];
	unsigned long render_flags;
};

struct weapon_hud_globals_definition
{
	weapon_hud_state hud_state[k_number_of_users];
	crosshair_hud_state crosshair_state[k_number_of_users];
	long script_flags;
};

/* ---------- prototypes */

static void render_weapon_hud(long user_index, long hud_index, weapon_definition const *weapon_definition, weapon_interface_state const *weapon_state, short const *new_state_flags, short const *new_overlay_flags, short const *new_numbers);
static void play_weapon_hud_sounds(long user_index, long hud_index, weapon_interface_state *weapon_state);
static void render_grenade_hud(long user_index, long unit_index);
static void crosshairs_draw(long user_index, long unit_index, long weapon_index, long hud_index, weapon_interface_state *weapon_state);
static void crosshairs_update(long user_index, long unit_index, long weapon_index, long hud_index, weapon_interface_state *weapon_state);

/* ---------- globals */

static weapon_hud_globals_definition *weapon_hud_globals;

/* ---------- code */

static inline weapon_hud_state *get_hud_state(long user_index)
{
	match_assert(THIS_FILE, 73, weapon_hud_globals);
	match_assert(THIS_FILE, 74, user_index>=0 && user_index<k_number_of_users);

	return &weapon_hud_globals->hud_state[user_index];
}

static inline crosshair_hud_state *get_crosshair_state(long user_index)
{
	match_assert(THIS_FILE, 82, weapon_hud_globals);
	match_assert(THIS_FILE, 83, user_index>=0 && user_index<k_number_of_users);

	return &weapon_hud_globals->crosshair_state[user_index];
}

void hud_initialize_weapon_interface(void)
{
	weapon_hud_globals = (weapon_hud_globals_definition *)game_state_malloc("hud weapon interface", NULL, sizeof(*weapon_hud_globals));
	match_assert(THIS_FILE, 107, weapon_hud_globals);

	return;
}

void hud_initialize_weapon_interface_for_new_map(void)
{
	match_assert(THIS_FILE, 115, weapon_hud_globals);
	csmemset(weapon_hud_globals, NONE, sizeof(*weapon_hud_globals));

	return;
}

void hud_dispose_weapon_interface_from_old_map(void)
{
	return;
}

void hud_dispose_weapon_interface(void)
{
	return;
}

void hud_fix_weapon_data(long old_user_index, long new_user_index)
{
	match_assert(THIS_FILE, 137, old_user_index>=0 && old_user_index<k_number_of_users);
	match_assert(THIS_FILE, 138, new_user_index>=0 && new_user_index<k_number_of_users);

	*get_hud_state(new_user_index) = *get_hud_state(old_user_index);
	*get_crosshair_state(new_user_index) = *get_crosshair_state(old_user_index);

	return;
}

void hud_build_weapon_state(long user_index, long *out_weapon_index, weapon_definition **out_weapon_definition, weapon_interface_state *out_weapon_state, long *out_hud_index, bool *out_is_driver)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);
	bool is_driver = false;
	long weapon_index = NONE;
	weapon_definition *weapon_definition = NULL;
	weapon_interface_state weapon_state;
	long hud_index = NONE;

	csmemset(&weapon_state, 0, sizeof(weapon_state));

	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum *parent = unit_get(unit->object.parent_object_index);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent->definition_index)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
			{
				weapon_index = unit_inventory_get_weapon(unit->object.parent_object_index, unit_get(unit->object.parent_object_index)->unit.current_weapon_index);
			}
			if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
			{
				is_driver = true;
			}
		}

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);

			weapon_definition = weapon_definition_get(weapon->definition_index);
			weapon_build_weapon_interface_state(weapon_index, &weapon_state);
			hud_index = weapon_definition->weapon.interface_definition.hud_interface.index;
		}
		else if (!is_driver && unit_get_weapon_count(unit_index) == 0)
		{
			hud_index = hud_globals->defaults.default_weapon_hud.index;
		}
	}

	if (out_weapon_index)
	{
		*out_weapon_index = weapon_index;
	}
	if (out_weapon_definition)
	{
		*out_weapon_definition = weapon_definition;
	}
	if (out_weapon_state)
	{
		*out_weapon_state = weapon_state;
	}
	if (out_is_driver)
	{
		*out_is_driver = is_driver;
	}
	if (out_hud_index)
	{
		*out_hud_index = hud_index;
	}

	return;
}

void hud_update_weapon(long user_index)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);

	if (unit_index != NONE)
	{
		long weapon_index;
		long hud_index;
		weapon_interface_state weapon_state;
		bool is_driver;

		hud_build_weapon_state(user_index, &weapon_index, NULL, &weapon_state, &hud_index, &is_driver);
		if (hud_index != NONE && (weapon_index != NONE || !is_driver && unit_get_weapon_count(unit_index) == 0))
		{
			crosshairs_update(user_index, unit_index, weapon_index, hud_index, &weapon_state);
		}
	}

	return;
}

void hud_render_weapon_interface(long user_index)
{
	long unit_index = USER_GET_UNIT_INDEX(user_index);

	if (unit_index != NONE)
	{
		long weapon_index;
		long hud_index;
		weapon_definition *weapon_definition;
		weapon_interface_state weapon_state;
		bool is_driver;

		hud_build_weapon_state(user_index, &weapon_index, &weapon_definition, &weapon_state, &hud_index, &is_driver);
		if (weapon_index != NONE)
		{
			crosshairs_draw(user_index, unit_index, weapon_index, hud_index, &weapon_state);
			if (TEST_FLAG(weapon_hud_globals->script_flags, _hud_show_ammo_bit))
			{
				render_weapon_hud(user_index, hud_index, weapon_definition, &weapon_state, NULL, NULL, NULL);
			}
			play_weapon_hud_sounds(user_index, hud_index, &weapon_state);
		}
		else if (!is_driver && unit_get_weapon_count(unit_index) == 0)
		{
			crosshairs_draw(user_index, unit_index, NONE, hud_index, &weapon_state);
		}

		if (TEST_FLAG(weapon_hud_globals->script_flags, _hud_show_ammo_bit))
		{
			render_grenade_hud(user_index, unit_index);
		}
	}

	return;
}

void scripted_hud_show_crosshair(bool show)
{
	SET_FLAG(weapon_hud_globals->script_flags, _hud_show_crosshair_bit, show);

	return;
}

void scripted_hud_show_ammo(bool show)
{
	SET_FLAG(weapon_hud_globals->script_flags, _hud_show_ammo_bit, show);

	return;
}

static void render_weapon_hud(long user_index, long hud_index, weapon_definition const *weapon_definition, weapon_interface_state const *weapon_state, short const *new_state_flags, short const *new_overlay_flags, short const *new_numbers)
{
	weapon_hud_interface_definition *weapon_hud_interface = hud_index != NONE ? weapon_hud_interface_definition_get(hud_index) : NULL;
	weapon_hud_state *local_hud_state = get_hud_state(user_index);
	short state_flags[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
	short overlay_flags[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
	short numbers[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
	union weapon_hud_number numbers_real[NUMBER_OF_WEAPON_HUD_STATES] = { 0.0f };
	bool splitscreen = render_globals.player_window_count > 1;

	if (!weapon_hud_interface)
	{
		return;
	}

	if (TEST_FLAG(weapon_hud_interface->flash_cutoffs.flags, _hud_use_parent_flash_parameters_bit) && new_state_flags && new_overlay_flags && new_numbers)
	{
		csmemcpy(state_flags, new_state_flags, sizeof(state_flags));
		csmemcpy(overlay_flags, new_overlay_flags, sizeof(overlay_flags));
		csmemcpy(numbers, new_numbers, sizeof(numbers));
	}
	else
	{

		SET_FLAG(
			state_flags[_weapon_state_total_ammo],
			_hud_draw_flashing_bit,
			weapon_state->magazines[0].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo);
		SET_FLAG(
			state_flags[_weapon_state_total_ammo],
			_hud_draw_disabled_bit,
			!weapon_state->magazines[0].rounds_inventory);
		SET_FLAG(
			state_flags[_weapon_state_total_ammo],
			_hud_draw_in_multiplayer_bit,
			splitscreen);
		SET_FLAG(
			state_flags[_weapon_state_loaded_ammo],
			_hud_draw_flashing_bit,
			weapon_state->magazines[0].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo && !weapon_state->magazines[0].reloading);
		SET_FLAG(
			state_flags[_weapon_state_loaded_ammo],
			_hud_draw_disabled_bit,
			false);
		SET_FLAG(
			state_flags[_weapon_state_loaded_ammo],
			_hud_draw_in_multiplayer_bit,
			splitscreen);
		SET_FLAG(
			state_flags[_weapon_state_heat],
			_hud_draw_flashing_bit,
			weapon_state->heat * 100.0f >= weapon_hud_interface->flash_cutoffs.heat);
		SET_FLAG(
			state_flags[_weapon_state_heat],
			_hud_draw_disabled_bit,
			false);
		SET_FLAG(
			state_flags[_weapon_state_heat],
			_hud_draw_in_multiplayer_bit,
			splitscreen);
		SET_FLAG(
			state_flags[_weapon_state_age],
			_hud_draw_flashing_bit,
			(1.0f - weapon_state->age) * 100.0f <= weapon_hud_interface->flash_cutoffs.age);
		SET_FLAG(
			state_flags[_weapon_state_age],
			_hud_draw_disabled_bit,
			!(100 - PIN(real_to_long_chop(100.0f * weapon_state->age), 0, 100)));
		SET_FLAG(
			state_flags[_weapon_state_age],
			_hud_draw_in_multiplayer_bit,
			splitscreen);
		SET_FLAG(
			state_flags[_weapon_state_secondary_total_ammo],
			_hud_draw_flashing_bit,
			weapon_state->magazines[1].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo);
		SET_FLAG(
			state_flags[_weapon_state_secondary_total_ammo],
			_hud_draw_disabled_bit,
			!weapon_state->magazines[1].rounds_inventory);
		SET_FLAG(
			state_flags[_weapon_state_secondary_total_ammo],
			_hud_draw_in_multiplayer_bit,
			splitscreen);
		SET_FLAG(
			state_flags[_weapon_state_secondary_loaded_ammo],
			_hud_draw_flashing_bit,
			weapon_state->magazines[1].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo && !weapon_state->magazines[1].reloading);
		SET_FLAG(
			state_flags[_weapon_state_secondary_loaded_ammo],
			_hud_draw_disabled_bit,
			false);
		SET_FLAG(
			state_flags[_weapon_state_secondary_loaded_ammo],
			_hud_draw_in_multiplayer_bit,
			splitscreen);

		for (short state_index = 0; state_index < NUMBER_OF_WEAPON_HUD_STATES; state_index++)
		{
			if (TEST_FLAG(state_flags[state_index], _hud_draw_flashing_bit))
			{
				if (local_hud_state->last_weapon_flash_time[state_index] == NONE)
				{
					local_hud_state->last_weapon_flash_time[state_index] = game_time_get();
				}
			}
			else
			{
				local_hud_state->last_weapon_flash_time[state_index] = NONE;
			}
		}

		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_flashing_bit,
			weapon_state->magazines[0].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo && !weapon_state->magazines[0].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_reload_bit,
			weapon_state->magazines[0].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_empty_bit,
			!weapon_state->magazines[0].rounds_inventory);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_total_ammo]);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_always_bit,
			true);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_flashing_bit,
			weapon_state->magazines[0].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_reload_bit,
			weapon_state->magazines[0].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_empty_bit,
			!weapon_state->magazines[0].rounds_loaded);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_loaded_ammo]);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_always_bit,
			true);
		SET_FLAG(
			overlay_flags[_weapon_state_heat],
			_weapon_overlay_on_flashing_bit,
			weapon_state->heat * 100.0f >= weapon_hud_interface->flash_cutoffs.heat);
		SET_FLAG(
			overlay_flags[_weapon_state_heat],
			_weapon_overlay_on_reload_bit,
			weapon_state->overheated);
		SET_FLAG(
			overlay_flags[_weapon_state_heat],
			_weapon_overlay_on_empty_bit,
			!(100 - PIN(real_to_long_chop(100.0f * weapon_state->age), 0, 100)));
		SET_FLAG(
			overlay_flags[_weapon_state_heat],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_heat]);
		SET_FLAG(
			overlay_flags[_weapon_state_heat],
			_weapon_overlay_on_always_bit,
			true);
		SET_FLAG(
			overlay_flags[_weapon_state_age],
			_weapon_overlay_on_flashing_bit,
			(1.0f - weapon_state->age) * 100.0f <= weapon_hud_interface->flash_cutoffs.age);
		SET_FLAG(
			overlay_flags[_weapon_state_age],
			_weapon_overlay_on_reload_bit,
			weapon_state->overheated);
		SET_FLAG(
			overlay_flags[_weapon_state_age],
			_weapon_overlay_on_empty_bit,
			!(100 - PIN(real_to_long_chop(100.0f * weapon_state->age), 0, 100)));
		SET_FLAG(
			overlay_flags[_weapon_state_age],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_age]);
		SET_FLAG(
			overlay_flags[_weapon_state_age],
			_weapon_overlay_on_always_bit,
			true);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_flashing_bit,
			weapon_state->magazines[1].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo && !weapon_state->magazines[1].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_reload_bit,
			weapon_state->magazines[1].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_empty_bit,
			!weapon_state->magazines[1].rounds_inventory);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_total_ammo]);
		SET_FLAG(
			overlay_flags[_weapon_state_total_ammo],
			_weapon_overlay_on_always_bit,
			true);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_flashing_bit,
			weapon_state->magazines[1].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_reload_bit,
			weapon_state->magazines[1].reloading);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_empty_bit,
			!weapon_state->magazines[1].rounds_loaded);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_default_bit,
			!overlay_flags[_weapon_state_loaded_ammo]);
		SET_FLAG(
			overlay_flags[_weapon_state_loaded_ammo],
			_weapon_overlay_on_always_bit,
			true);

		numbers[_weapon_state_total_ammo] = weapon_state->magazines[0].rounds_inventory;
		numbers[_weapon_state_loaded_ammo] = weapon_state->magazines[0].rounds_loaded;
		numbers[_weapon_state_heat] = (short)(weapon_state->heat * 255.0f);
		numbers[_weapon_state_age] = (short)((1.0f - weapon_state->age) * 100.0f);
		numbers[_weapon_state_secondary_total_ammo] = weapon_state->magazines[1].rounds_inventory;
		numbers[_weapon_state_secondary_loaded_ammo] = weapon_state->magazines[1].rounds_loaded;

		{
			long target_object_index = player_control_get_target_object_index(user_index);
			real_point3d position;
			real_point3d target_position;

			if (player_control_get_autoaim_level(user_index) == 1.0f && target_object_index != NONE)
			{
				unit_get_camera_position(USER_GET_UNIT_INDEX(user_index), &position);
				object_get_origin(target_object_index, &target_position);
				numbers_real[_weapon_state_distance_to_target].value = distance3d(&target_position, &position) * 3.048f;
				numbers_real[_weapon_state_elevation_to_target].value = (target_position.z - position.z) * 3.048f;
			}
			else
			{
				numbers_real[_weapon_state_distance_to_target].bits = NO_TARGET_NUMBER_BITS;
				numbers_real[_weapon_state_elevation_to_target].bits = NO_TARGET_NUMBER_BITS;
			}
		}
	}

	if (weapon_hud_interface->parent_hud.index != NONE)
	{
		render_weapon_hud(
			user_index,
			weapon_hud_interface->parent_hud.index,
			weapon_definition,
			weapon_state,
			state_flags,
			overlay_flags,
			numbers);
	}

	{
		scenario *scenario = global_scenario_get();
		short map_flags = 0;
		short index;

		SET_FLAG(map_flags, _hud_use_on_any_map_type, scenario->type != _scenario_type_main_menu);
		SET_FLAG(map_flags, _hud_use_on_solo_map, !splitscreen);
		SET_FLAG(map_flags, _hud_use_on_multiplayer_map, splitscreen);

		for (index = 0; index < weapon_hud_interface->statics.count; index++)
		{
			weapon_hud_static_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->statics, index, weapon_hud_static_element);

			if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, element->header.use_on_map_type))
			{
				hud_draw_static_element(
					user_index,
					&weapon_hud_interface->absolute_placement,
					&element->static_element,
					state_flags[element->header.state_type],
					local_hud_state->last_weapon_flash_time[element->header.state_type]);
			}
		}

		for (index = 0; index < weapon_hud_interface->meters.count; index++)
		{
			weapon_hud_meter_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->meters, index, weapon_hud_meter_element);

			if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, element->header.use_on_map_type))
			{
				hud_draw_meter(
					user_index,
					&weapon_hud_interface->absolute_placement,
					&element->meter_element,
					(byte)numbers[element->header.state_type],
					(byte)numbers[element->header.state_type],
					state_flags[element->header.state_type],
					(real)local_hud_state->last_weapon_flash_time[element->header.state_type],
					0.0f);
			}
		}

		for (index = 0; index < weapon_hud_interface->numbers.count; index++)
		{
			weapon_hud_number_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->numbers, index, weapon_hud_number_element);

			if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, element->header.use_on_map_type))
			{
				short divisor = 1;

				if (TEST_FLAG(element->weapon_flags, _weapon_number_divide_by_clip_size_bit))
				{
					divisor = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition)->rounds_loaded_maximum;
				}

				if (element->number_element.fractional_digits)
				{
					if (numbers_real[element->header.state_type].bits != NO_TARGET_NUMBER_BITS)
					{
						real mod_value = pow(10, 4);

						hud_draw_numbers(
							user_index,
							&weapon_hud_interface->absolute_placement,
							&element->number_element,
							real_to_long_chop(numbers_real[element->header.state_type].value / divisor),
							real_to_long_round(fmod(fabs(mod_value * numbers_real[element->header.state_type].value), mod_value)),
							state_flags[element->header.state_type],
							local_hud_state->last_weapon_flash_time[element->header.state_type],
							0.0f);
					}
				}
				else
				{
					hud_draw_numbers(
						user_index,
						&weapon_hud_interface->absolute_placement,
						&element->number_element,
						numbers[element->header.state_type] / divisor,
						NONE,
						state_flags[element->header.state_type],
						local_hud_state->last_weapon_flash_time[element->header.state_type],
						0.0f);
				}
			}
		}

		for (index = 0; index < weapon_hud_interface->overlays.count; index++)
		{
			weapon_hud_overlays_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->overlays, index, weapon_hud_overlays_element);

			if (!TEST_FLAG(element->runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, element->use_on_map_type))
			{
				hud_draw_weapon_overlays(
					user_index,
					&weapon_hud_interface->absolute_placement,
					&element->overlays,
					overlay_flags[element->state_type],
					local_hud_state->last_weapon_flash_time[element->state_type],
					state_flags[element->state_type],
					splitscreen);
			}
		}
	}

	return;
}

static void play_weapon_hud_sounds(long user_index, long hud_index, weapon_interface_state *weapon_state)
{
	if (hud_index != NONE)
	{
		unit_datum *unit = unit_try_and_get(USER_GET_UNIT_INDEX(user_index));
	}

	return;
}

static void render_grenade_hud(long user_index, long unit_index)
{
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
	unit_datum *unit = unit_get(unit_index);

	if (!weapon_prevents_grenade_throwing(weapon_index) && unit->unit.current_grenade_index != NONE)
	{
		long parent_index = unit->object.parent_object_index;
		unit_datum *parent = unit_try_and_get(parent_index);

		if (!parent || (parent->unit.driver_object_index != unit_index && parent->unit.gunner_object_index != unit_index))
		{
			short grenade_type = unit_get_current_grenade_type(unit_index);

			if (grenade_type != NONE)
			{
				s_game_globals_grenade *grenade = scenario_get_game_globals()->grenades.count != 0 ? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, s_game_globals_grenade) : NULL;
				long hud_index = grenade ? grenade->hud_interface.index : NONE;
				weapon_hud_state *hud_state = get_hud_state(user_index);
				bool splitscreen = render_globals.player_window_count > 1;

				if (hud_index != NONE)
				{
					grenade_hud_interface_definition *grenade_hud_interface = grenade_hud_interface_definition_get(hud_index);
					short draw_flags = 0;

					SET_FLAG(draw_flags, _hud_draw_flashing_bit, unit->unit.grenade_counts[unit->unit.current_grenade_index] <= grenade_hud_interface->grenade_count_panel.flash_cutoff);
					SET_FLAG(draw_flags, _hud_draw_disabled_bit, !unit->unit.grenade_counts[unit->unit.current_grenade_index]);
					SET_FLAG(draw_flags, _hud_draw_in_multiplayer_bit, splitscreen);

					if (TEST_FLAG(draw_flags, _hud_draw_flashing_bit))
					{
						if (hud_state->last_grenade_flash_time == NONE)
						{
							hud_state->last_grenade_flash_time = game_time_get();
						}
					}
					else
					{
						hud_state->last_grenade_flash_time = NONE;
					}

					if (grenade_hud_interface->background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(
							user_index,
							&grenade_hud_interface->absolute_placement,
							&grenade_hud_interface->background,
							draw_flags,
							hud_state->last_grenade_flash_time);
					}

					if (grenade_hud_interface->grenade_count_panel.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(
							user_index,
							&grenade_hud_interface->absolute_placement,
							&grenade_hud_interface->grenade_count_panel.background,
							draw_flags,
							hud_state->last_grenade_flash_time);
					}

					if (grenade_hud_interface->grenade_count_panel.numbers.digits)
					{
						hud_draw_numbers(
							user_index,
							&grenade_hud_interface->absolute_placement,
							&grenade_hud_interface->grenade_count_panel.numbers,
							unit_get_grenade_count(unit_index, unit_get_current_grenade_type(unit_index)),
							NONE,
							draw_flags,
							hud_state->last_grenade_flash_time,
							0.0f);
					}

					if (grenade_hud_interface->overlays.bitmap.index != NONE)
					{
						short overlay_flags = 0;

						SET_FLAG(
							overlay_flags,
							_grenade_overlay_on_flashing_bit,
							unit->unit.grenade_counts[unit->unit.current_grenade_index] <= grenade_hud_interface->grenade_count_panel.flash_cutoff);
						SET_FLAG(
							overlay_flags,
							_grenade_overlay_on_empty_bit,
							!unit->unit.grenade_counts[unit->unit.current_grenade_index]);
						SET_FLAG(overlay_flags, _grenade_overlay_on_default_bit, !overlay_flags);
						SET_FLAG(overlay_flags, _grenade_overlay_on_always_bit, true);
						hud_draw_weapon_overlays(
							user_index,
							&grenade_hud_interface->absolute_placement,
							&grenade_hud_interface->overlays,
							overlay_flags,
							hud_state->last_grenade_flash_time,
							draw_flags,
							splitscreen);
					}
				}
			}
		}
	}

	return;
}

bool hud_build_weapon_screen_effect(long user_index, rasterizer_screen_effect_parameters *screen_effect)
{
	bool result = false;

	if (hud_scripted_globals && hud_scripted_globals->show_hud)
	{
		long unit_index = USER_GET_UNIT_INDEX(user_index);
		short perspective = director_get_perspective(user_index);

		if (perspective != _director_perspective_neutral && perspective != _director_perspective_scripted && unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			real flashlight_power = 0.0f;
			long hud_index = NONE;

			flashlight_power = unit->unit.integrated_night_vision_power;
			hud_build_weapon_state(user_index, NULL, NULL, NULL, &hud_index, NULL);

			if (hud_index != NONE)
			{
				weapon_hud_interface_definition *weapon_hud_interface = weapon_hud_interface_definition_get(hud_index);

				if (weapon_hud_interface->screen_effects.count > 0)
				{
					hud_screen_effect_definition *screen_effect_definition = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->screen_effects, 0, hud_screen_effect_definition);
					long mask_index = NONE;
					bool zoomed = player_control_get_zoom_level(user_index) != NONE;

					csmemset(screen_effect, 0, sizeof(*screen_effect));

					if (zoomed || !TEST_FLAG(screen_effect_definition->mask_flags, _hud_screen_effect_mask_only_when_zoomed_bit))
					{
						if (render_globals.player_window_count <= 1)
						{
							mask_index = screen_effect_definition->mask_fullscreen.index;
						}
						else
						{
							mask_index = screen_effect_definition->mask_splitscreen.index;
						}

						if (mask_index != NONE)
						{
							screen_effect->convolution_mask = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(mask_index)->bitmaps, 0, bitmap_data);
							screen_effect->filter_light_enhancement_uses_convolution_mask = TEST_FLAG(screen_effect_definition->light_enhancement_flags, _hud_screen_effect_light_enhancement_uses_convolution_mask_bit);
							screen_effect->filter_desaturation_uses_convolution_mask = TEST_FLAG(screen_effect_definition->desaturation_flags, _hud_screen_effect_desaturation_uses_convolution_mask_bit);
						}
					}

					if (render_globals.player_window_count <= 1 &&
						(zoomed || !TEST_FLAG(screen_effect_definition->convolution_flags, _hud_screen_effect_convolution_only_when_zoomed_bit)))
					{
						real radius = 0.0f;

						if (screen_effect_definition->convolution_radius_in_bounds[0] != screen_effect_definition->convolution_radius_in_bounds[1])
						{
							scalars_interpolate(
								screen_effect_definition->convolution_radius_out_bounds[0],
								screen_effect_definition->convolution_radius_out_bounds[1],
								PIN((render.camera.vertical_field_of_view - screen_effect_definition->convolution_radius_in_bounds[0]) / (screen_effect_definition->convolution_radius_in_bounds[1] - screen_effect_definition->convolution_radius_in_bounds[0]), 0.0f, 1.0f),
								&radius);
						}
						else
						{
							radius = screen_effect_definition->convolution_radius_out_bounds[1];
						}

						radius = MAX(radius, 0.0f);
						if (radius > 0.0f)
						{
							screen_effect->convolution_type = _rasterizer_screen_effect_convolution_type_warp;
							screen_effect->convolution_radius = radius;
							result = true;
						}
					}

					if (zoomed || !TEST_FLAG(screen_effect_definition->light_enhancement_flags, _hud_screen_effect_light_enhancement_only_when_zoomed_bit))
					{
						real intensity = screen_effect_definition->light_enhancement_intensity;

						if (TEST_FLAG(screen_effect_definition->light_enhancement_flags, _hud_screen_effect_light_enhancement_connect_to_flashlight_bit))
						{
							intensity *= PIN(flashlight_power, 0.0f, 1.0f);
						}

						intensity *= PIN(rasterizer_script_screen_effect_get_value(screen_effect_definition->light_enhancement_script_source), 0.0f, 1.0f);

						if (intensity > 0.0f)
						{
							screen_effect->filter_light_enhancement_intensity = intensity;
							result = true;
						}
					}

					if (zoomed || !TEST_FLAG(screen_effect_definition->desaturation_flags, _hud_screen_effect_desaturation_only_when_zoomed_bit))
					{
						real intensity = screen_effect_definition->desaturation_intensity;

						if (TEST_FLAG(screen_effect_definition->desaturation_flags, _hud_screen_effect_desaturation_connect_to_flashlight_bit))
						{
							intensity *= PIN(flashlight_power, 0.0f, 1.0f);
						}

						intensity *= PIN(rasterizer_script_screen_effect_get_value(screen_effect_definition->desaturation_script_source), 0.0f, 1.0f);

						if (intensity > 0.0f)
						{
							screen_effect->filter_desaturation_intensity = intensity;
							screen_effect->filter_desaturation_is_additive = TEST_FLAG(screen_effect_definition->desaturation_flags, _hud_screen_effect_desaturation_is_additive_bit);
							screen_effect->filter_desaturation_tint = screen_effect_definition->desaturation_tint;
							result = true;
						}
					}
				}
			}
		}
	}

	return result;
}

static void crosshairs_draw(long user_index, long unit_index, long weapon_index, long hud_index, weapon_interface_state *weapon_state)
{
	if (TEST_FLAG(weapon_hud_globals->script_flags, _hud_show_crosshair_bit) && hud_index != NONE)
	{
		crosshair_hud_state *crosshair = get_crosshair_state(user_index);
		weapon_hud_interface_definition *weapon_hud_definition = weapon_hud_interface_definition_get(hud_index);
		scenario *scenario = global_scenario_get();
		short map_flags = 0;
		bool splitscreen = render_globals.player_window_count > 1;

		SET_FLAG(map_flags, _hud_use_on_any_map_type, scenario->type != _scenario_type_main_menu);
		SET_FLAG(map_flags, _hud_use_on_solo_map, !splitscreen);
		SET_FLAG(map_flags, _hud_use_on_multiplayer_map, splitscreen);

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);
			weapon_hud_interface_definition *weapon_hud_hierarchy[MAXIMUM_WEAPON_HUD_DEPTH] = { weapon_hud_definition };
#ifdef ASSERTS_ENABLED
			long weapon_hud_indices[MAXIMUM_WEAPON_HUD_DEPTH] = { hud_index };
#endif
			unsigned long render_flags = crosshair->render_flags;
			short hierarchy_count = 1;

			while (hierarchy_count < MAXIMUM_WEAPON_HUD_DEPTH && weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index != NONE)
			{
#ifdef ASSERTS_ENABLED
				weapon_hud_indices[hierarchy_count] = weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index;
#endif
				weapon_hud_hierarchy[hierarchy_count] = weapon_hud_interface_definition_get(weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index);
				hierarchy_count++;
			}

			if (hierarchy_count == MAXIMUM_WEAPON_HUD_DEPTH)
			{
				error(_error_silent, "too many levels in current weapon hud hierarchy");
			}

			for (short hierarchy_index = 0; hierarchy_index < hierarchy_count; hierarchy_index++)
			{
				weapon_hud_interface_definition *weapon_hud_interface = weapon_hud_hierarchy[hierarchy_index];
				hud_absolute_placement_definition placement = { _hud_center };
				short crosshair_index;

				for (crosshair_index = 0; crosshair_index < weapon_hud_interface->crosshairs.count; crosshair_index++)
				{
					weapon_hud_crosshairs_element *crosshair_element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->crosshairs, crosshair_index, weapon_hud_crosshairs_element);
					short state_type = crosshair_element->crosshair_type;

					if (TEST_FLAG(render_flags, state_type) && TEST_FLAG(map_flags, crosshair_element->use_on_map_type))
					{
						crosshair_state *state = &crosshair->states[crosshair_element->crosshair_type];
						short item_index;

						for (item_index = 0; item_index < crosshair_element->crosshairs.items.count; item_index++)
						{
							weapon_hud_crosshair_item *item = TAG_BLOCK_GET_ELEMENT(&crosshair_element->crosshairs.items, item_index, weapon_hud_crosshair_item);

							if (!TEST_FLAG(item->flags, _hud_crosshair_runtime_invalid_bit) &&
								(!TEST_FLAG(item->flags, _hud_crosshair_not_on_default_zoom_bit) || crosshair->states[_crosshair_state_zoom].reference_data > 0) &&
								(!TEST_FLAG(item->flags, _hud_crosshair_only_on_default_zoom_bit) || !crosshair->states[_crosshair_state_zoom].reference_data))
							{
								unsigned long color;
								real scale = !splitscreen || TEST_FLAG(item->placement.multiplayer_scaling_flags, _hud_dont_scale_size_bit) ? 1.0f : 0.5f;
								bitmap_group_sequence *sequence = !TEST_FLAG(item->flags, _hud_crosshair_not_a_sprite_bit) ? TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(crosshair_element->crosshairs.bitmap.index)->sequences, item->sequence_index, bitmap_group_sequence) : NULL;
								bool keep_flashing;
								short frame_index = 0;

								switch (state_type)
								{
								case _crosshair_state_aim:
									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit))
									{
										frame_index = 0;

										if (state->reference_data > 0)
										{
											color = get_flash_color(&item->colors, 0);
										}
										else
										{
											color = item->colors.color;
										}
									}
									else
									{
										frame_index = (short)state->reference_data;
										color = item->colors.color;
									}
									break;
								case _crosshair_state_zoom:
									if (TEST_FLAG(item->flags, _hud_crosshair_one_zoom_level_bit))
									{
										if (!state->reference_data)
										{
											continue;
										}

										frame_index = 0;
									}
									else
									{
										frame_index = (short)(state->reference_data - TEST_FLAG(item->flags, _hud_crosshair_not_on_default_zoom_bit));
									}

									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit) && crosshair->states[_crosshair_state_aim].reference_data > 0)
									{
										color = get_flash_color(&item->colors, 0);
									}
									else
									{
										color = item->colors.color;
									}
									break;
								case _crosshair_state_fired_with_no_ammo:
								case _crosshair_state_threw_with_no_grenade:
								case _crosshair_state_fired_secondary_with_no_ammo:
								case _crosshair_state_flash_fired_battery_depleted:
									if (state_type == _crosshair_state_flash_fired_battery_depleted)
									{
										keep_flashing = weapon_state->age == 0.0f && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit);
									}

									if (state_type == _crosshair_state_fired_with_no_ammo)
									{
										keep_flashing = !weapon_state->magazines[0].rounds_loaded && !weapon_state->magazines[0].rounds_inventory && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit);
									}
									else if (state_type == _crosshair_state_threw_with_no_grenade)
									{
										bool no_grenades = true;
										short grenade_index;

										for (grenade_index = 0; grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_index++)
										{
											no_grenades = no_grenades && !unit->unit.grenade_counts[grenade_index];
										}

										keep_flashing = no_grenades && !unit->unit.action_state.throw_state && TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit);
									}

									if (!(keep_flashing || game_time_get() - state->reference_data < get_flash_duration(&item->colors)) || state->reference_data == NONE)
									{
										state->reference_data = NONE;
										continue;
									}
								case _crosshair_state_charge:
								case _crosshair_state_flash_ammo:
								case _crosshair_state_flash_heat:
								case _crosshair_state_flash_total_ammo:
								case _crosshair_state_flash_total_battery:
								case _crosshair_state_reload:
								case _crosshair_state_flash_ammo_none_for_reload:
								case _crosshair_state_flash_secondary_ammo:
								case _crosshair_state_flash_secondary_total_ammo:
								case _crosshair_state_secondary_reload:
								case _crosshair_state_flash_secondary_ammo_none_for_reload:
								case _crosshair_state_primary_trigger_ready:
								case _crosshair_state_secondary_trigger_ready:
									if (item->frame_rate > 0)
									{
										frame_index = (short)((game_time_get() - state->reference_data) / item->frame_rate / TICKS_PER_SECOND % sequence->sprites.count);
									}
									else
									{
										frame_index = 0;
									}

									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit) && state->reference_data != NONE)
									{
										color = get_flash_color(&item->colors, state->reference_data);
									}
									else
									{
										color = item->colors.color;
									}
									break;
								default:
									match_vassert(THIS_FILE, 1091, false, NULL);
									break;
								}

								match_vwarn(THIS_FILE, 1094, !sequence || frame_index != NONE, csprintf(temporary, "frame index NONE when drawing crosshair %d, element %d, for weapon interface '%s'", crosshair_index, item_index, tag_name_strip_path(tag_get_name(weapon_hud_indices[hierarchy_index]))));

								frame_index = FLOOR(frame_index, 0);

								{
									bitmap_group *bitmap_group = bitmap_group_get(crosshair_element->crosshairs.bitmap.index);
									bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sequence ? TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, bitmap_group_sprite)->bitmap_index : item->sequence_index, bitmap_data);

									if (texture_cache_bitmap_precache(bitmap, 0.0f))
									{
										if (TEST_FLAG(item->flags, _hud_crosshair_hide_outside_area_bit))
										{
											real x_scale = 1.0f;
											real y_scale = 1.0f;
											real_rectangle2d clip;
											bool is_interface_bitmap = bitmap_group->type == _bitmap_group_type_interface_bitmaps;

											if (sequence)
											{
												clip = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, bitmap_group_sprite)->bounds;
											}
											else
											{
												clip.x0 = 0.0f;
												clip.x1 = (real)(is_interface_bitmap ? bitmap->width : 1);
												clip.y0 = 0.0f;
												clip.y1 = (real)(is_interface_bitmap ? bitmap->height : 1);
												x_scale = (real)(is_interface_bitmap ? 1.0 : 1.0f / bitmap->width * 1.25);
												y_scale = (real)(is_interface_bitmap ? 1.0 : 1.0f / bitmap->height * 1.25);
											}

											{
												real width_adjust = -(bitmap->width - (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / scale) / 2.0f * x_scale;
												real height_adjust = -(bitmap->height - (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / scale) / 2.0f * y_scale;

												clip.x0 -= width_adjust;
												clip.x1 += width_adjust;
												clip.y0 -= height_adjust;
												clip.y1 += height_adjust;
											}
											hud_draw_bitmap(
												user_index,
												bitmap,
												&placement,
												&item->placement,
												&clip,
												scale,
												0.0f,
												color,
												splitscreen,
												is_interface_bitmap,
												true);
										}
										else
										{
											real_rectangle2d const *clip = sequence ? &TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, bitmap_group_sprite)->bounds : NULL;

											hud_draw_bitmap(
												user_index,
												bitmap,
												&placement,
												&item->placement,
												clip,
												scale,
												0.0f,
												color,
												splitscreen,
												bitmap_group->type == _bitmap_group_type_interface_bitmaps,
												true);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return;
}

static void crosshairs_update(long user_index, long unit_index, long weapon_index, long hud_index, weapon_interface_state *weapon_state)
{
	unit_datum *unit = unit_get(unit_index);
	crosshair_hud_state *crosshair = get_crosshair_state(user_index);
	weapon_hud_interface_definition *weapon_hud_interface = weapon_hud_interface_definition_get(hud_index);
	weapon_hud_interface_definition *weapon_hud_hierarchy[MAXIMUM_WEAPON_HUD_DEPTH] = { weapon_hud_interface };
#ifdef ASSERTS_ENABLED
	long weapon_hud_indices[MAXIMUM_WEAPON_HUD_DEPTH] = { hud_index };
#endif
	unsigned long valid_type_flags = weapon_hud_hierarchy[0]->valid_crosshair_types_flags;
	short state_index;
	unsigned long render_flags = 0;
	short hierarchy_count = 1;

	{
		weapon_hud_state *hud_state = get_hud_state(user_index);

		if (weapon_index != hud_state->last_weapon_index && weapon_index == NONE)
		{
			csmemset(crosshair, 0, sizeof(*crosshair));
		}

		hud_state->last_weapon_index = weapon_index;
	}

	while (hierarchy_count < MAXIMUM_WEAPON_HUD_DEPTH && weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index != NONE)
	{
#ifdef ASSERTS_ENABLED
		weapon_hud_indices[hierarchy_count] = weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index;
#endif
		weapon_hud_hierarchy[hierarchy_count] = weapon_hud_interface_definition_get(weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index);
		valid_type_flags |= weapon_hud_hierarchy[hierarchy_count]->valid_crosshair_types_flags;
		hierarchy_count++;
	}

	if (hierarchy_count == MAXIMUM_WEAPON_HUD_DEPTH)
	{
		error(_error_silent, "too many levels in current weapon hud hierarchy");
	}

	for (state_index = 0; state_index < NUMBER_OF_CROSSHAIR_STATES; state_index++)
	{
		if (TEST_FLAG(valid_type_flags, state_index))
		{
			crosshair_state *state = &crosshair->states[state_index];
			short value;

			switch (state_index)
			{
			case _crosshair_state_primary_trigger_ready:
				value = weapon_state->magazines[0].can_fire;
				break;
			case _crosshair_state_secondary_trigger_ready:
				value = weapon_state->magazines[1].can_fire;
				break;
			case _crosshair_state_aim:
				value = weapon_index == NONE ? false : player_control_get_autoaim_level(user_index) == 1.0f;
				break;
			case _crosshair_state_zoom:
				value = player_control_get_zoom_level(user_index) != NONE ? player_control_get_zoom_level(user_index) + 2 : 1;
				break;
			case _crosshair_state_reload:
				value = weapon_state->magazines[0].reloading;
				break;
			case _crosshair_state_flash_ammo:
				value = (weapon_state->magazines[0].rounds_inventory || weapon_state->magazines[0].rounds_loaded) && weapon_state->magazines[0].rounds_inventory && weapon_state->magazines[0].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo;
				break;
			case _crosshair_state_flash_heat:
				value = weapon_state->heat * 100.0f >= weapon_hud_interface->flash_cutoffs.heat;
				break;
			case _crosshair_state_flash_total_ammo:
				value = weapon_state->magazines[0].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo && !weapon_state->magazines[0].reloading;
				break;
			case _crosshair_state_flash_total_battery:
				value = weapon_state->age < 1.0f && (1.0f - weapon_state->age) * 100.0f <= weapon_hud_interface->flash_cutoffs.age;
				break;
			case _crosshair_state_charge:
				value = false;
				break;
			case _crosshair_state_flash_fired_battery_depleted:
				value = (weapon_state->age == 1.0f && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || state->reference_data != NONE;
				break;
			case _crosshair_state_fired_with_no_ammo:
				value = (!weapon_state->magazines[0].rounds_loaded && !weapon_state->magazines[0].rounds_inventory && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || state->reference_data != NONE;
				break;
			case _crosshair_state_threw_with_no_grenade:
			{
				bool no_grenades = true;
				short grenade_index;

				for (grenade_index = 0; grenade_index < NUMBER_OF_UNIT_GRENADE_TYPES; grenade_index++)
				{
					no_grenades = no_grenades && !unit->unit.grenade_counts[grenade_index];
				}

				value = (no_grenades && !unit->unit.action_state.throw_state && TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit)) || state->reference_data != NONE;
				break;
			}
			case _crosshair_state_flash_ammo_none_for_reload:
				value = (weapon_state->magazines[0].rounds_inventory || weapon_state->magazines[0].rounds_loaded) && !weapon_state->magazines[0].rounds_inventory && weapon_state->magazines[0].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo;
				break;
			case _crosshair_state_flash_secondary_ammo:
				value = (weapon_state->magazines[1].rounds_inventory || weapon_state->magazines[1].rounds_loaded) && weapon_state->magazines[1].rounds_inventory && weapon_state->magazines[1].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo;
				break;
			case _crosshair_state_flash_secondary_total_ammo:
				value = weapon_state->magazines[1].rounds_inventory <= weapon_hud_interface->flash_cutoffs.total_ammo && !weapon_state->magazines[1].reloading;
				break;
			case _crosshair_state_secondary_reload:
				value = weapon_state->magazines[1].reloading;
				break;
			case _crosshair_state_fired_secondary_with_no_ammo:
				value = (!weapon_state->magazines[1].rounds_loaded && !weapon_state->magazines[1].rounds_inventory && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || state->reference_data != NONE;
				break;
			case _crosshair_state_flash_secondary_ammo_none_for_reload:
				value = (weapon_state->magazines[1].rounds_inventory || weapon_state->magazines[1].rounds_loaded) && !weapon_state->magazines[1].rounds_inventory && weapon_state->magazines[1].rounds_loaded <= weapon_hud_interface->flash_cutoffs.loaded_ammo;
				break;
			default:
				match_unreachable(THIS_FILE, 1306);
				break;
			}

			SET_FLAG(render_flags, state_index, !(value <= 0 && state_index != _crosshair_state_aim));

			switch (state_index)
			{
			case _crosshair_state_aim:
				state->reference_data = value;
				break;
			case _crosshair_state_zoom:
				state->reference_data = value - 1;
				break;
			case _crosshair_state_charge:
			case _crosshair_state_flash_ammo:
			case _crosshair_state_flash_heat:
			case _crosshair_state_flash_total_ammo:
			case _crosshair_state_flash_total_battery:
			case _crosshair_state_reload:
			case _crosshair_state_fired_with_no_ammo:
			case _crosshair_state_threw_with_no_grenade:
			case _crosshair_state_flash_ammo_none_for_reload:
			case _crosshair_state_flash_secondary_ammo:
			case _crosshair_state_flash_secondary_total_ammo:
			case _crosshair_state_secondary_reload:
			case _crosshair_state_fired_secondary_with_no_ammo:
			case _crosshair_state_flash_secondary_ammo_none_for_reload:
			case _crosshair_state_primary_trigger_ready:
			case _crosshair_state_secondary_trigger_ready:
			case _crosshair_state_flash_fired_battery_depleted:
				if (!value)
				{
					state->reference_data = NONE;
				}
				else if (state->reference_data == NONE)
				{
					state->reference_data = game_time_get();
				}
				break;
			default:
				match_unreachable(THIS_FILE, 1347);
				break;
			}
		}
	}

	crosshair->render_flags = render_flags;

	return;
}
