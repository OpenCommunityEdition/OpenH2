#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_entity.h"
#include "simulation/simulation_encoding.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_encoding.cpp"

enum
{
	k_maximum_weapon_zoom_levels = 4,
};

/* ---------- prototypes */

bool predicted_aim_assist_compare(s_player_predicted_aim_assist const *aim_assist1, s_player_predicted_aim_assist *aim_assist2);

/* ---------- globals */

static real const k_player_action_autoaim_level_minimum = 0.0f;
static real const k_object_translational_velocity_magnitude_maximum = 350.0f;
static real const k_object_translational_velocity_magnitude_minimum = 0.03f;
static real const k_object_angular_velocity_magnitude_maximum = 30.0f;
static real const k_object_angular_velocity_magnitude_minimum = 0.03f;

/* ---------- public code */

bool player_motion_compare(s_player_motion const *motion1, s_player_motion *motion2)
{
	bool motions_equal = true;

	match_assert(THIS_FILE, 161, motion1);
	match_assert(THIS_FILE, 162, motion2);

	motions_equal = motions_equal && c_bitstream::compare_quantized_reals(motion1->desired_facing_angles.yaw, motion2->desired_facing_angles.yaw, 0.0f, 2.0f * _pi, 13, false, true);
	motions_equal = motions_equal && c_bitstream::compare_quantized_reals(motion1->desired_facing_angles.pitch, motion2->desired_facing_angles.pitch, -_pi, _pi, 12, false, false);
	motions_equal = motions_equal && c_bitstream::compare_quantized_reals(motion1->throttle.i, motion2->throttle.i, -1.0f, 1.0f, 5, true, false);
	motions_equal = motions_equal && c_bitstream::compare_quantized_reals(motion1->throttle.j, motion2->throttle.j, -1.0f, 1.0f, 5, true, false);
	motions_equal = motions_equal && predicted_aim_assist_compare(&motion1->predicted_aim_assist, &motion2->predicted_aim_assist);

	if (motions_equal)
	{
		motion2->desired_facing_angles = motion1->desired_facing_angles;
		motion2->throttle = motion1->throttle;
	}

	return motions_equal;
}

void predicted_aim_assist_encode(c_bitstream *packet, s_player_predicted_aim_assist const *aim_assist)
{
	match_assert(THIS_FILE, 229, packet);
	match_assert(THIS_FILE, 230, aim_assist);

	if ((aim_assist->primary_autoaim_level > 0.0f || aim_assist->secondary_autoaim_level > 0.0f) &&
		aim_assist->entity_index != NONE)
	{
		packet->write_bool("predicted-aim-assist", true);

		real primary_autoaim_level = MAX(aim_assist->primary_autoaim_level, k_player_action_autoaim_level_minimum);
		real secondary_autoaim_level = MAX(aim_assist->secondary_autoaim_level, k_player_action_autoaim_level_minimum);

		packet->write_quantized_real("primary-autoaim-level", primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		packet->write_quantized_real("secondary-autoaim-level", secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		replication_entity_index_encode(packet, aim_assist->entity_index);
		packet->write_bool("model-target-exists", aim_assist->model_target_index != NONE);
		if (aim_assist->model_target_index != NONE)
		{
			packet->write_integer("model-target", aim_assist->model_target_index, 5);
		}
	}
	else
	{
		packet->write_bool("predicted-aim-assist", false);
	}
}

bool predicted_aim_assist_compare(s_player_predicted_aim_assist const *aim_assist1, s_player_predicted_aim_assist *aim_assist2)
{
	bool aim_assists_equal = true;

	match_assert(THIS_FILE, 303, aim_assist1);
	match_assert(THIS_FILE, 304, aim_assist2);

	aim_assists_equal = aim_assists_equal && c_bitstream::compare_quantized_reals(aim_assist1->primary_autoaim_level, aim_assist2->primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);
	aim_assists_equal = aim_assists_equal && c_bitstream::compare_quantized_reals(aim_assist1->secondary_autoaim_level, aim_assist2->secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);

	if (aim_assists_equal)
	{
		aim_assist2->primary_autoaim_level = aim_assist1->primary_autoaim_level;
		aim_assist2->secondary_autoaim_level = aim_assist1->secondary_autoaim_level;
	}

	return aim_assists_equal;
}
