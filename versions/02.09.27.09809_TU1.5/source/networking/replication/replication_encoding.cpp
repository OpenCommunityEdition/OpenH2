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

#define THIS_FILE "\\halo2\\main\\source\\networking\\replication\\replication_encoding.cpp"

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

long player_motion_minimum_required_bits()
{
	long minimum_required_bits = 50;

	return minimum_required_bits;
}

void player_motion_encode(c_bitstream *packet, s_player_motion const *motion)
{
	match_assert(THIS_FILE, 44, packet);
	match_assert(THIS_FILE, 45, motion);
	match_assert(THIS_FILE, 46, player_motion_valid(motion));

	packet->write_quantized_real("yaw", motion->desired_facing_angles.yaw, 0.0f, 2.0f * _pi, 13, false);
	packet->write_quantized_real("pitch", motion->desired_facing_angles.pitch, -_pi, _pi, 12, false);
	packet->write_quantized_real("throttle-x", motion->throttle.i, -1.0f, 1.0f, 5, true);
	packet->write_quantized_real("throttle-y", motion->throttle.j, -1.0f, 1.0f, 5, true);
	packet->write_bool("motion-flags-exist", motion->motion_flags != 0);
	if (motion->motion_flags != 0)
	{
		packet->write_integer("motion-flags", motion->motion_flags, k_player_motion_flag_count);
	}
	packet->write_integer("weapon-set-identifier", motion->weapon_set.set_identifier + 1, 5);
	packet->write_integer("primary-weapon-index", motion->weapon_set.weapon_indices[0] + 1, 3);
	packet->write_integer("secondary-weapon-index", motion->weapon_set.weapon_indices[1] + 1, 3);
	packet->write_integer("zoom-level", motion->zoom_level + 1, 2);
	packet->write_bool("primary-predicted-fire-primary", motion->predicted_weapon_fire[0][0]);
	packet->write_bool("primary-predicted-fire-secondary", motion->predicted_weapon_fire[0][1]);
	packet->write_bool("secondary-predicted-fire-primary", motion->predicted_weapon_fire[1][0]);
	packet->write_bool("secondary-predicted-fire-secondary", motion->predicted_weapon_fire[1][1]);
	packet->write_bool("predicted-aim-assist-exists", motion->predicted_aim_assist_valid);
	if (motion->predicted_aim_assist_valid)
	{
		predicted_aim_assist_encode(packet, &motion->predicted_aim_assist);
	}
	packet->write_bool("weapon-fire-empty-primary", motion->weapon_fire_empty[0]);
	packet->write_bool("weapon-fire-empty-secondary", motion->weapon_fire_empty[1]);
	packet->write_bool("motion-sensor-velocity-threshold-exceeded", motion->player_velocity_exceeds_motion_sensor_threshold);
}

bool player_motion_decode(c_bitstream *packet, s_player_motion *motion)
{
	bool success = true;

	match_assert(THIS_FILE, 97, packet);
	match_assert(THIS_FILE, 98, motion);

	bandwidth_profiler_record_push(_bandwidth_usage_type_motion, packet);

	csmemset(motion, 0, sizeof(*motion));
	motion->predicted_aim_assist.primary_autoaim_level = 0.0f;
	motion->predicted_aim_assist.secondary_autoaim_level = 0.0f;
	motion->predicted_aim_assist.entity_index = NONE;
	motion->predicted_aim_assist.model_target_index = NONE;

	motion->desired_facing_angles.yaw = packet->read_quantized_real("yaw", 0.0f, 2.0f * _pi, 13, false);
	motion->desired_facing_angles.pitch = packet->read_quantized_real("pitch", -_pi, _pi, 12, false);
	motion->throttle.i = packet->read_quantized_real("throttle-x", -1.0f, 1.0f, 5, true);
	motion->throttle.j = packet->read_quantized_real("throttle-y", -1.0f, 1.0f, 5, true);
	if (packet->read_bool("motion-flags-exist"))
	{
		motion->motion_flags = static_cast<word>(packet->read_integer("motion-flags", k_player_motion_flag_count));
	}
	motion->weapon_set.set_identifier = static_cast<short>(packet->read_integer("weapon-set-identifier", 5) - 1);
	motion->weapon_set.weapon_indices[0] = static_cast<char>(packet->read_integer("primary-weapon-index", 3) - 1);
	motion->weapon_set.weapon_indices[1] = static_cast<char>(packet->read_integer("secondary-weapon-index", 3) - 1);
	motion->zoom_level = static_cast<short>(packet->read_integer("zoom-level", 2) - 1);
	motion->predicted_weapon_fire[0][0] = packet->read_bool("primary-predicted-fire-primary");
	motion->predicted_weapon_fire[0][1] = packet->read_bool("primary-predicted-fire-secondary");
	motion->predicted_weapon_fire[1][0] = packet->read_bool("secondary-predicted-fire-primary");
	motion->predicted_weapon_fire[1][1] = packet->read_bool("secondary-predicted-fire-secondary");
	motion->predicted_aim_assist_valid = packet->read_bool("predicted-aim-assist-exists");
	if (motion->predicted_aim_assist_valid)
	{
		bool aim_assist_success = predicted_aim_assist_decode(packet, &motion->predicted_aim_assist);
		success = success && aim_assist_success;
	}
	motion->weapon_fire_empty[0] = packet->read_bool("weapon-fire-empty-primary");
	motion->weapon_fire_empty[1] = packet->read_bool("weapon-fire-empty-secondary");
	motion->player_velocity_exceeds_motion_sensor_threshold = packet->read_bool("motion-sensor-velocity-threshold-exceeded");

	bandwidth_profiler_record_pop(_bandwidth_usage_type_motion, packet);

	success = success && player_motion_valid(motion);

	return success;
}

bool player_motion_compare(s_player_motion const *motion1, s_player_motion *motion2)
{
	bool motions_equal = true;

	match_assert(THIS_FILE, 164, motion1);
	match_assert(THIS_FILE, 165, motion2);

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

bool player_motion_valid(s_player_motion const *motion)
{
	bool valid = true;

	valid = valid && motion != NULL;
	valid = valid && valid_real_euler_angles2d(&motion->desired_facing_angles);
	valid = valid && valid_real_vector2d(&motion->throttle);
	valid = valid && fabs(motion->throttle.i) <= 1.0f;
	valid = valid && fabs(motion->throttle.j) <= 1.0f;
	valid = valid && !((k_player_motion_flag_count < SIZEOF_BITS(motion->motion_flags)) && ((motion->motion_flags >> k_player_motion_flag_count) != 0));
	valid = valid && (motion->weapon_set.weapon_indices[0] == NONE || (motion->weapon_set.weapon_indices[0] >= 0 && motion->weapon_set.weapon_indices[0] < k_maximum_weapons_per_unit));
	valid = valid && (motion->weapon_set.weapon_indices[1] == NONE || (motion->weapon_set.weapon_indices[1] >= 0 && motion->weapon_set.weapon_indices[1] < k_maximum_weapons_per_unit));
	valid = valid && (motion->weapon_set.weapon_indices[0] == NONE || motion->weapon_set.weapon_indices[0] != motion->weapon_set.weapon_indices[1]);
	valid = valid && (motion->zoom_level == NONE || (motion->zoom_level >= 0 && motion->zoom_level < k_maximum_weapon_zoom_levels));

	return valid;
}

long predicted_aim_assist_minimum_required_bits()
{
	long minimum_required_bits = 25;

	return minimum_required_bits;
}

void predicted_aim_assist_encode(c_bitstream *packet, s_player_predicted_aim_assist const *aim_assist)
{
	match_assert(THIS_FILE, 232, packet);
	match_assert(THIS_FILE, 233, aim_assist);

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

bool predicted_aim_assist_decode(c_bitstream *packet, s_player_predicted_aim_assist *aim_assist)
{
	bool success = true;

	match_assert(THIS_FILE, 273, packet);
	match_assert(THIS_FILE, 274, aim_assist);

	csmemset(aim_assist, 0, sizeof(*aim_assist));
	aim_assist->entity_index = NONE;
	aim_assist->model_target_index = NONE;

	if (packet->read_bool("predicted-aim-assist"))
	{
		aim_assist->primary_autoaim_level = packet->read_quantized_real("primary-autoaim-level", k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		aim_assist->secondary_autoaim_level = packet->read_quantized_real("secondary-autoaim-level", k_player_action_autoaim_level_minimum, 1.0f, 4, false);
		replication_entity_index_decode(packet, &aim_assist->entity_index);
		success = success && aim_assist->entity_index != NONE;
		if (packet->read_bool("model-target-exists"))
		{
			aim_assist->model_target_index = packet->read_integer("model-target", 5);
		}
	}

	return success;
}

bool predicted_aim_assist_compare(s_player_predicted_aim_assist const *aim_assist1, s_player_predicted_aim_assist *aim_assist2)
{
	bool aim_assists_equal = true;

	match_assert(THIS_FILE, 306, aim_assist1);
	match_assert(THIS_FILE, 307, aim_assist2);

	aim_assists_equal = aim_assists_equal && c_bitstream::compare_quantized_reals(aim_assist1->primary_autoaim_level, aim_assist2->primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);
	aim_assists_equal = aim_assists_equal && c_bitstream::compare_quantized_reals(aim_assist1->secondary_autoaim_level, aim_assist2->secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);

	if (aim_assists_equal)
	{
		aim_assist2->primary_autoaim_level = aim_assist1->primary_autoaim_level;
		aim_assist2->secondary_autoaim_level = aim_assist1->secondary_autoaim_level;
	}

	return aim_assists_equal;
}

long player_prediction_minimum_required_bits()
{
	return 113;
}

void player_prediction_encode(c_bitstream *packet, s_player_prediction const *prediction)
{
	match_assert(THIS_FILE, 338, packet);
	match_assert(THIS_FILE, 339, prediction);
	match_assert(THIS_FILE, 341, prediction->predicted_entity_index!=NONE);

	replication_entity_index_encode(packet, prediction->predicted_entity_index);
	simulation_write_quantized_position(packet, &prediction->position, 16, false);
	packet->write_axes("prediction-axes", &prediction->forward, &prediction->up);

	{
		real_vector3d limited_translational_velocity = prediction->translational_velocity;
		limit3d(&limited_translational_velocity, k_object_translational_velocity_magnitude_maximum);
		packet->write_vector("prediction-translational-velocity", &limited_translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
	}

	{
		real_vector3d limited_angular_velocity = prediction->angular_velocity;
		limit3d(&limited_angular_velocity, k_object_angular_velocity_magnitude_maximum);
		packet->write_vector("prediction-angular-velocity", &limited_angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);
	}
}

bool player_prediction_decode(c_bitstream *packet, s_player_prediction *prediction)
{
	bool success = true;

	match_assert(THIS_FILE, 378, packet);
	match_assert(THIS_FILE, 379, prediction);

	bandwidth_profiler_record_push(_bandwidth_usage_type_prediction, packet);

	replication_entity_index_decode(packet, &prediction->predicted_entity_index);
	simulation_read_quantized_position(packet, &prediction->position, 16);
	packet->read_axes("prediction-axes", &prediction->forward, &prediction->up);
	packet->read_vector("prediction-translational-velocity", &prediction->translational_velocity, k_object_translational_velocity_magnitude_minimum, k_object_translational_velocity_magnitude_maximum, 10);
	packet->read_vector("prediction-angular-velocity", &prediction->angular_velocity, k_object_angular_velocity_magnitude_minimum, k_object_angular_velocity_magnitude_maximum, 8);

	bandwidth_profiler_record_pop(_bandwidth_usage_type_prediction, packet);

	success = success && player_prediction_valid(prediction);

	return success;
}

bool player_prediction_valid(s_player_prediction const *prediction)
{
	bool valid = true;

	valid = valid && prediction != NULL;
	valid = valid && prediction->predicted_entity_index != NONE;
	valid = valid && valid_real_point3d(&prediction->position);
	valid = valid && valid_real_vector3d_axes2(&prediction->forward, &prediction->up);
	valid = valid && valid_real_vector3d(&prediction->translational_velocity);
	valid = valid && valid_real_vector3d(&prediction->angular_velocity);

	return valid;
}
