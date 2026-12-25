/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_game_definitions.h"
#include "scenario/scenario.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_update.h"
#include "structures/structure_bsp_definitions.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\simulation\\simulation_encoding.cpp"

enum
{
	k_player_index_bits = 4,
	k_simulation_player_update_count_bits = 5
};

/* ---------- prototypes */

bool simulation_compare_quantized_node_space_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count);
long player_action_minimum_required_bits();
void simulation_player_update_encode(c_bitstream *packet, simulation_player_update const *player_update);
bool simulation_player_update_decode(c_bitstream *packet, simulation_player_update *player_update);
void simulation_machine_update_encode(c_bitstream *packet, simulation_machine_update const *machine_update);
bool simulation_machine_update_decode(c_bitstream *packet, simulation_machine_update *machine_update);

/* ---------- globals */

static real const k_player_action_autoaim_level_minimum = 0.0f;

static real_rectangle3d const k_node_space_bounds = { -10.0f, 10.0f, -10.0f, 10.0f, -10.0f, 10.0f };

static long_point3d wiggle_table[] =
{
	{ 0, 0, 1 },
	{ 1, 1, 1 },
	{ -1, 1, 1 },
	{ 1, -1, 1 },
	{ -1, -1, 1 },
	{ 1, 1, -1 },
	{ -1, 1, -1 },
	{ 1, -1, -1 },
	{ -1, -1, -1 },
	{ 1, 0, 0 },
	{ 0, 1, 0 },
	{ -1, 0, 0 },
	{ 0, -1, 0 },
	{ 0, 0, -1 },
};

static profile_section network_simulation_write_quantized_position_section = { "network_simulation_write_quantized_position", NONE, true };

/* ---------- public code */

void simulation_write_quantized_position(c_bitstream *packet, real_point3d const *position, long axis_encoding_bit_count, bool fixup_quantized_position_inside_bsp)
{
	c_profile_section_scoped profile(&network_simulation_write_quantized_position_section);
	structure_bsp *bsp = global_structure_bsp_get();
	long_point3d point_quantization;

	quantize_real_point3d(position, &bsp->world_bounds, axis_encoding_bit_count, &point_quantization);

	if (fixup_quantized_position_inside_bsp)
	{
		real_point3d quantized_point;

		dequantize_real_point3d(&point_quantization, &bsp->world_bounds, axis_encoding_bit_count, &quantized_point);

		if (scenario_leaf_index_from_point(&quantized_point) == NONE && scenario_leaf_index_from_point(position) != NONE)
		{
			for (long wiggle_index = 0; wiggle_index < NUMBEROF(wiggle_table); wiggle_index++)
			{
				bool wiggle_point_quantization_is_valid = true;
				long_point3d wiggled_point_quantization;

				for (long axis = 0; axis < 3; axis++)
				{
					wiggled_point_quantization.n[axis] = point_quantization.n[axis] + wiggle_table[wiggle_index].n[axis];

					if (wiggled_point_quantization.n[axis] < 0 || wiggled_point_quantization.n[axis] >= (1 << axis_encoding_bit_count))
					{
						wiggle_point_quantization_is_valid = false;
						break;
					}
				}

				if (wiggle_point_quantization_is_valid)
				{
					dequantize_real_point3d(&wiggled_point_quantization, &bsp->world_bounds, axis_encoding_bit_count, &quantized_point);

					if (scenario_leaf_index_from_point(&quantized_point) != NONE)
					{
						point_quantization = wiggled_point_quantization;
						break;
					}
				}
			}
		}
	}

	packet->write_point3d("point-quantization", &point_quantization, axis_encoding_bit_count);
}

void simulation_read_quantized_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count)
{
	structure_bsp *bsp = global_structure_bsp_get();
	long_point3d point_quantization;

	packet->read_point3d("point-quantization", &point_quantization, axis_encoding_bit_count);
	dequantize_real_point3d(&point_quantization, &bsp->world_bounds, axis_encoding_bit_count, position);
}

bool simulation_compare_quantized_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count)
{
	structure_bsp *bsp = global_structure_bsp_get();
	bool result = true;
	long_point3d point_quantization_a;
	long_point3d point_quantization_b;

	quantize_real_point3d(position_a, &bsp->world_bounds, axis_encoding_bit_count, &point_quantization_a);
	quantize_real_point3d(position_b, &bsp->world_bounds, axis_encoding_bit_count, &point_quantization_b);

	for (long axis = 0; axis < 3; axis++)
	{
		result = result && abs(point_quantization_a.n[axis] - point_quantization_b.n[axis]) <= 1;
	}

	return result;
}

void simulation_write_quantized_node_space_position(c_bitstream *packet, real_point3d const *position, long axis_encoding_bit_count)
{
	long_point3d point_quantization;

	match_assert(THIS_FILE, 152, packet);
	match_assert(THIS_FILE, 153, position);

	quantize_real_point3d(position, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization);
	packet->write_point3d("node-point-quantization", &point_quantization, axis_encoding_bit_count);
}

void simulation_read_quantized_node_space_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count)
{
	long_point3d point_quantization;

	match_assert(THIS_FILE, 168, packet);
	match_assert(THIS_FILE, 169, position);

	packet->read_point3d("node-point-quantization", &point_quantization, axis_encoding_bit_count);
	dequantize_real_point3d(&point_quantization, &k_node_space_bounds, axis_encoding_bit_count, position);
}

bool simulation_compare_quantized_node_space_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count)
{
	bool result = true;
	long_point3d point_quantization_a;
	long_point3d point_quantization_b;

	match_assert(THIS_FILE, 186, position_a);
	match_assert(THIS_FILE, 187, position_b);

	quantize_real_point3d(position_a, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization_a);
	quantize_real_point3d(position_b, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization_b);

	for (long axis = 0; axis < 3; axis++)
	{
		result = result && abs(point_quantization_a.n[axis] - point_quantization_b.n[axis]) <= 1;
	}

	return result;
}

long player_action_minimum_required_bits()
{
	long minimum_required_bits = 79;

	return minimum_required_bits;
}

void player_action_encode(c_bitstream *packet, player_action const *action)
{
	s_aim_assist_targeting_result const *aim_assist;

	match_assert(THIS_FILE, 227, packet);
	match_assert(THIS_FILE, 228, action);
	match_assert(THIS_FILE, 229, player_action_valid(action));

	packet->write_integer("control-flags", action->control_flags, 32);
	packet->write_integer("action-flags", action->action_flags, 9);
	packet->write_quantized_real("yaw", action->desired_facing_angles.yaw, 0.0f, 2.0f * _pi, 13, false);
	packet->write_quantized_real("pitch", action->desired_facing_angles.pitch, -_pi, _pi, 12, false);
	packet->write_quantized_real("throttle-x", action->throttle.i, -1.0f, 1.0f, 5, true);
	packet->write_quantized_real("throttle-y", action->throttle.j, -1.0f, 1.0f, 5, true);
	packet->write_quantized_real("trigger", action->primary_trigger, 0.0f, 1.0f, 5, false);
	packet->write_quantized_real("secondary-trigger", action->secondary_trigger, 0.0f, 1.0f, 5, false);
	packet->write_integer("weapon-set-identifier", action->desired_weapon_set.set_identifier + 1, 5);
	packet->write_integer("primary-weapon-index", action->desired_weapon_set.weapon_indices[0] + 1, 3);
	packet->write_integer("secondary-weapon-index", action->desired_weapon_set.weapon_indices[1] + 1, 3);
	packet->write_integer("grenade-index", action->desired_grenade_index + 1, 2);
	packet->write_integer("zoom-level", action->desired_zoom_level + 1, 2);
	packet->write_integer("interaction-type", action->action_context.interaction.type, 4);

	if (action->action_context.interaction.type != _player_interaction_none)
	{
		packet->write_integer("interaction-object", action->action_context.interaction.object_index, 32);

		switch (action->action_context.interaction.type)
		{
		case _player_interaction_evict_from_vehicle:
		case _player_interaction_enter_vehicle:
		case _player_interaction_board_vehicle:
			packet->write_integer("interaction-seat-index", action->action_context.interaction.seat_index, 5);
			break;
		case _player_interaction_pick_up_weapon:
		case _player_interaction_pick_up_multiplayer_weapon:
			packet->write_integer("interaction-pickup-flags", action->action_context.interaction.pick_up_flags, 4);
			break;
		}
	}

	packet->write_bool("melee-target-exists", action->action_context.melee_target_unit_index != NONE);

	if (action->action_context.melee_target_unit_index != NONE)
	{
		packet->write_integer("melee-target-unit", action->action_context.melee_target_unit_index, 32);
	}

	aim_assist = &action->aim_assist_data;

	if (aim_assist->primary_autoaim_level > 0.0f || aim_assist->secondary_autoaim_level > 0.0f || TEST_FLAG(aim_assist->flags, _aim_assist_targeting_result_cached_bit) || aim_assist->object_index != NONE)
	{
		real primary_autoaim_level;
		real secondary_autoaim_level;

		packet->write_bool("autoaim-exists", true);

		primary_autoaim_level = MAX(aim_assist->primary_autoaim_level, k_player_action_autoaim_level_minimum);
		secondary_autoaim_level = MAX(aim_assist->secondary_autoaim_level, k_player_action_autoaim_level_minimum);

		packet->write_quantized_real("primary-autoaim-level", primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		packet->write_quantized_real("secondary-autoaim-level", secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		packet->write_integer("flags", aim_assist->flags, 2);
		packet->write_integer("target-object", aim_assist->object_index, 32);

		if (aim_assist->object_index != NONE)
		{
			packet->write_bool("model-target-exists", aim_assist->model_target_index != NONE);

			if (aim_assist->model_target_index != NONE)
			{
				packet->write_integer("model-target", aim_assist->model_target_index, 5);
			}
			else
			{
				match_assert(THIS_FILE, 319, aim_assist->model_target_index==NONE);
			}
		}
		else
		{
			match_assert(THIS_FILE, 324, aim_assist->model_target_index==NONE);
		}
	}
	else
	{
		packet->write_bool("autoaim-exists", false);
	}

	packet->write_bool("target-player-exists", aim_assist->target_player_index != NONE);

	if (aim_assist->target_player_index != NONE)
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(aim_assist->target_player_index);

		packet->write_integer("target-player", absolute_player_index, k_player_index_bits);
	}
}

bool player_action_decode(c_bitstream *packet, player_action *action)
{
	bool decode_success = true;
	s_aim_assist_targeting_result *aim_assist;

	match_assert(THIS_FILE, 352, packet);
	match_assert(THIS_FILE, 353, action);

	player_action_clear(action);

	action->control_flags = packet->read_integer("control-flags", 32);
	action->action_flags = (word)packet->read_integer("action-flags", 9);
	action->desired_facing_angles.yaw = packet->read_quantized_real("yaw", 0.0f, 2.0f * _pi, 13, false);
	action->desired_facing_angles.pitch = packet->read_quantized_real("pitch", -_pi, _pi, 12, false);
	action->throttle.i = packet->read_quantized_real("throttle-x", -1.0f, 1.0f, 5, true);
	action->throttle.j = packet->read_quantized_real("throttle-y", -1.0f, 1.0f, 5, true);
	action->primary_trigger = packet->read_quantized_real("trigger", 0.0f, 1.0f, 5, false);
	action->secondary_trigger = packet->read_quantized_real("secondary-trigger", 0.0f, 1.0f, 5, false);
	action->desired_weapon_set.set_identifier = (short)(packet->read_integer("weapon-set-identifier", 5) - 1);
	action->desired_weapon_set.weapon_indices[0] = (char)(packet->read_integer("primary-weapon-index", 3) - 1);
	action->desired_weapon_set.weapon_indices[1] = (char)(packet->read_integer("secondary-weapon-index", 3) - 1);
	action->desired_grenade_index = (short)(packet->read_integer("grenade-index", 2) - 1);
	action->desired_zoom_level = (short)(packet->read_integer("zoom-level", 2) - 1);
	action->action_context.interaction.type = (short)packet->read_integer("interaction-type", 4);

	if (action->action_context.interaction.type != _player_interaction_none)
	{
		action->action_context.interaction.object_index = packet->read_integer("interaction-object", 32);

		switch (action->action_context.interaction.type)
		{
		case _player_interaction_evict_from_vehicle:
		case _player_interaction_enter_vehicle:
		case _player_interaction_board_vehicle:
			action->action_context.interaction.seat_index = (short)packet->read_integer("interaction-seat-index", 5);
			break;
		case _player_interaction_pick_up_weapon:
		case _player_interaction_pick_up_multiplayer_weapon:
			action->action_context.interaction.pick_up_flags = (byte)packet->read_integer("interaction-pickup-flags", 4);
			break;
		}
	}
	else
	{
		action->action_context.interaction.object_index = NONE;
	}

	if (packet->read_bool("melee-target-exists"))
	{
		action->action_context.melee_target_unit_index = packet->read_integer("melee-target-unit", 32);
	}
	else
	{
		action->action_context.melee_target_unit_index = NONE;
	}

	aim_assist = &action->aim_assist_data;

	if (packet->read_bool("autoaim-exists"))
	{
		aim_assist->primary_autoaim_level = packet->read_quantized_real("primary-autoaim-level", k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		aim_assist->secondary_autoaim_level = packet->read_quantized_real("secondary-autoaim-level", k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		aim_assist->flags = (short)packet->read_integer("flags", 2);
		aim_assist->object_index = packet->read_integer("target-object", 32);

		if (aim_assist->object_index != NONE && packet->read_bool("model-target-exists"))
		{
			aim_assist->model_target_index = packet->read_integer("model-target", 5);
		}
	}

	if (packet->read_bool("target-player-exists"))
	{
		long absolute_player_index = packet->read_integer("target-player", k_player_index_bits);

		aim_assist->target_player_index = player_index_from_absolute_player_index(absolute_player_index);
	}

	decode_success = decode_success && player_action_valid(action);

	return decode_success;
}

bool player_action_compare(player_action const *action1, player_action *action2)
{
	bool actions_equal = true;
	s_aim_assist_targeting_result const *aim_assist1;
	s_aim_assist_targeting_result *aim_assist2;

	match_assert(THIS_FILE, 465, action1);
	match_assert(THIS_FILE, 466, action2);

	aim_assist1 = &action1->aim_assist_data;
	aim_assist2 = &action2->aim_assist_data;

	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->desired_facing_angles.yaw, action2->desired_facing_angles.yaw, 0.0f, 2.0f * _pi, 13, false, true);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->desired_facing_angles.pitch, action2->desired_facing_angles.pitch, -_pi, _pi, 12, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->throttle.i, action2->throttle.i, -1.0f, 1.0f, 5, true, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->throttle.j, action2->throttle.j, -1.0f, 1.0f, 5, true, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->primary_trigger, action2->primary_trigger, 0.0f, 1.0f, 5, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->secondary_trigger, action2->secondary_trigger, 0.0f, 1.0f, 5, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(aim_assist1->primary_autoaim_level, aim_assist2->primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(aim_assist1->secondary_autoaim_level, aim_assist2->secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);

	if (actions_equal)
	{
		action2->desired_facing_angles = action1->desired_facing_angles;
		action2->throttle = action1->throttle;
		action2->primary_trigger = action1->primary_trigger;
		action2->secondary_trigger = action1->secondary_trigger;
		aim_assist2->primary_autoaim_level = aim_assist1->primary_autoaim_level;
		aim_assist2->secondary_autoaim_level = aim_assist1->secondary_autoaim_level;
	}

	return actions_equal;
}

void simulation_player_update_encode(c_bitstream *packet, simulation_player_update const *player_update)
{
	match_assert(THIS_FILE, 509, packet);
	match_assert(THIS_FILE, 510, player_update);
	match_assert(THIS_FILE, 511, player_update->update_type>=0 && player_update->update_type<k_simulation_player_update_type_count);

	packet->write_integer("player-index", player_update->player_index, k_player_index_bits);
	packet->write_raw_data("player-identifier", &player_update->player_identifier, SIZEOF_BITS(player_update->player_identifier));
	packet->write_integer("update-type", player_update->update_type, 3);

	if (player_update->update_type == _simulation_player_update_type_added)
	{
		packet->write_bool("player-left-game", player_update->player_left_game);

		if (!player_update->player_left_game)
		{
			packet->write_raw_data("machine-identifier", &player_update->machine_identifier, SIZEOF_BITS(player_update->machine_identifier));
			packet->write_integer("user-index", player_update->user_index, 2);
			packet->write_integer("controller-index", player_update->controller_index, 2);
		}
		else
		{
			match_vassert(THIS_FILE, 530, csmemcmp(&player_update->machine_identifier, g_zero_buffer, sizeof(player_update->machine_identifier))==0, "memcmp(&player_update->machine_identifier, g_zero_buffer, sizeof(player_update->machine_identifier))==0");
			match_assert(THIS_FILE, 531, player_update->user_index==NONE);
			match_assert(THIS_FILE, 532, player_update->controller_index==k_no_controller);
		}
	}

	if (player_update->update_type == _simulation_player_update_type_added || player_update->update_type == _simulation_player_update_type_configuration)
	{
		player_configuration_encode(packet, &player_update->player_data);
	}

	if (player_update->update_type == _simulation_player_update_type_swap)
	{
		packet->write_integer("swap-player-index", player_update->swap_player_index, k_player_index_bits);
		packet->write_raw_data("swap-player-identifier", &player_update->swap_player_identifier, SIZEOF_BITS(player_update->swap_player_identifier));
	}
}

bool simulation_player_update_decode(c_bitstream *packet, simulation_player_update *player_update)
{
	bool success = true;

	match_assert(THIS_FILE, 559, packet);
	match_assert(THIS_FILE, 560, player_update);

	player_update->player_index = packet->read_integer("player-index", k_player_index_bits);
	packet->read_raw_data("player-identifier", &player_update->player_identifier, SIZEOF_BITS(player_update->player_identifier));
	player_update->update_type = packet->read_integer("update-type", 3);

	if (player_update->player_index >= 0 && player_update->player_index < k_maximum_players && player_update->update_type >= 0 && player_update->update_type < k_simulation_player_update_type_count)
	{
		if (player_update->update_type == _simulation_player_update_type_added)
		{
			player_update->player_left_game = packet->read_bool("player-left-game");

			if (!player_update->player_left_game)
			{
				packet->read_raw_data("machine-identifier", &player_update->machine_identifier, SIZEOF_BITS(player_update->machine_identifier));
				player_update->user_index = packet->read_integer("user-index", 2);
				player_update->controller_index = (e_controller_index)packet->read_integer("controller-index", 2);

				success = success && player_update->user_index >= 0 && player_update->user_index < k_number_of_users;
				success = success && player_update->controller_index >= 0 && player_update->controller_index < k_number_of_controllers;
			}
			else
			{
				csmemset(&player_update->machine_identifier, 0, sizeof(s_machine_identifier));
				player_update->user_index = NONE;
				player_update->controller_index = k_no_controller;
			}
		}

		if (player_update->update_type == _simulation_player_update_type_added || player_update->update_type == _simulation_player_update_type_configuration)
		{
			success = success && player_configuration_decode(packet, &player_update->player_data);
		}

		if (player_update->update_type == _simulation_player_update_type_swap)
		{
			player_update->swap_player_index = packet->read_integer("swap-player-index", k_player_index_bits);
			packet->read_raw_data("swap-player-identifier", &player_update->swap_player_identifier, SIZEOF_BITS(player_update->swap_player_identifier));

			success = success && player_update->swap_player_index >= 0 && player_update->swap_player_index < k_maximum_players;
			success = success && player_update->swap_player_index != player_update->player_index;
		}
	}
	else
	{
		success = false;
	}

	return success;
}

void simulation_machine_update_encode(c_bitstream *packet, simulation_machine_update const *machine_update)
{
	match_assert(THIS_FILE, 626, packet);
	match_assert(THIS_FILE, 627, machine_update);

	packet->write_integer("machine-valid-mask", machine_update->machine_valid_mask, k_maximum_machines);

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		if (TEST_BIT(machine_update->machine_valid_mask, machine_index))
		{
			packet->write_raw_data("machine-identifier", &machine_update->machine_identifiers[machine_index], SIZEOF_BITS(machine_update->machine_identifiers[machine_index]));
		}
		else
		{
			match_vassert(THIS_FILE, 641, csmemcmp(&machine_update->machine_identifiers[machine_index], g_zero_buffer, sizeof(machine_update->machine_identifiers[machine_index]))==0, "memcmp(&machine_update->machine_identifiers[machine_index], g_zero_buffer, sizeof(machine_update->machine_identifiers[machine_index]))==0");
		}
	}
}

bool simulation_machine_update_decode(c_bitstream *packet, simulation_machine_update *machine_update)
{
	bool success = true;

	match_assert(THIS_FILE, 655, packet);
	match_assert(THIS_FILE, 656, machine_update);

	machine_update->machine_valid_mask = packet->read_integer("machine-valid-mask", k_maximum_machines);

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		if (TEST_BIT(machine_update->machine_valid_mask, machine_index))
		{
			packet->read_raw_data("machine-identifier", &machine_update->machine_identifiers[machine_index], SIZEOF_BITS(machine_update->machine_identifiers[machine_index]));
		}
		else
		{
			csmemset(&machine_update->machine_identifiers[machine_index], 0, sizeof(s_machine_identifier));
		}
	}

	success = success && !packet->error_occurred();

	return success;
}

void simulation_update_encode(c_bitstream *packet, simulation_update const *update)
{
	long player_index;
	long player_update_index;

	match_assert(THIS_FILE, 689, packet);
	match_assert(THIS_FILE, 690, update);

	packet->write_integer("update-number", update->update_number, 32);
	packet->write_integer("player-flags", update->valid_player_mask, k_maximum_players);

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(update->valid_player_mask, player_index))
		{
			player_action_encode(packet, &update->player_actions[player_index]);
		}
	}

	packet->write_bool("machine-update-exists", update->machine_update_valid);

	if (update->machine_update_valid)
	{
		simulation_machine_update_encode(packet, &update->machine_update);
	}

	match_assert(THIS_FILE, 714, update->player_update_count>=0 && update->player_update_count<=k_maximum_simulation_player_updates);

	packet->write_integer("player-update-count", update->player_update_count, k_simulation_player_update_count_bits);

	for (player_update_index = 0; player_update_index < update->player_update_count; player_update_index++)
	{
		simulation_player_update_encode(packet, &update->player_updates[player_update_index]);
	}

	packet->write_bool("flush-gamestate", update->flush_gamestate);
	packet->write_integer("verify-game-time", update->verify_game_time, 32);
	packet->write_integer("verify-random", update->verify_random_seed, 32);
}

bool simulation_update_decode(c_bitstream *packet, simulation_update *update)
{
	bool success = true;
	long player_index;
	long player_update_index;

	match_assert(THIS_FILE, 737, packet);
	match_assert(THIS_FILE, 738, update);

	update->update_number = packet->read_integer("update-number", 32);
	update->valid_player_mask = packet->read_integer("player-flags", k_maximum_players);

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(update->valid_player_mask, player_index))
		{
			success = success && player_action_decode(packet, &update->player_actions[player_index]);
		}
	}

	update->machine_update_valid = packet->read_bool("machine-update-exists");

	if (update->machine_update_valid)
	{
		success = success && simulation_machine_update_decode(packet, &update->machine_update);
	}

	update->player_update_count = packet->read_integer("player-update-count", k_simulation_player_update_count_bits);

	if (update->player_update_count >= 0 && update->player_update_count <= k_maximum_simulation_player_updates)
	{
		for (player_update_index = 0; player_update_index < update->player_update_count; player_update_index++)
		{
			success = success && simulation_player_update_decode(packet, &update->player_updates[player_update_index]);
		}
	}
	else
	{
		success = false;
	}

	update->flush_gamestate = packet->read_bool("flush-gamestate");
	update->verify_game_time = packet->read_integer("verify-game-time", 32);
	update->verify_random_seed = packet->read_integer("verify-random", 32);

	success = success && !packet->error_occurred();
	success = success && update->verify_game_time >= 0;
	success = success && update->update_number >= 0;

	return success;
}

bool simulation_update_compare(simulation_update const *update1, simulation_update *update2)
{
	bool updates_equal = true;

	if (update1->valid_player_mask == update2->valid_player_mask)
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(update1->valid_player_mask, player_index))
			{
				updates_equal = updates_equal && player_action_compare(&update1->player_actions[player_index], &update2->player_actions[player_index]);
			}
		}
	}
	else
	{
		updates_equal = false;
	}

	return updates_equal;
}
