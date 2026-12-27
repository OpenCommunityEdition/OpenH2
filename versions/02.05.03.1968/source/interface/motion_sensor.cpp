/*
MOTION_SENSOR.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/game_allegiance.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/motion_sensor.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "saved_games/game_state.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\motion_sensor.cpp"

enum
{
	MAX_SENSOR_HISTORY = 10,
	MAX_CUSTOM_BLIPS = 16,
	MAX_BLIPS_ON_SCREEN = 16,
	SENSOR_UPDATE_TICKS = 15
};

enum
{
	_blip_type_self = 0,
	_blip_type_friend,
	_blip_type_enemy,
	_blip_type_vehicle_friend,
	_blip_type_vehicle_enemy,
	_blip_type_custom,
	_blip_type_none,
	NUMBER_OF_BLIP_TYPES
};

/* ---------- types */

struct tiny_point2d
{
	char x;
	char y;
};

struct motion_sensor_blip
{
	tiny_point2d pt;
	char type;
	char size;
};

struct motion_sensor_datum
{
	motion_sensor_blip blips[MAX_BLIPS_ON_SCREEN];
	tiny_point2d custom_blips[MAX_CUSTOM_BLIPS];
	char custom_blip_goal_indices[MAX_CUSTOM_BLIPS];
	real_point2d reference_point;
	long num_blips_active;
	real yaw;
	byte custom_blips_active;
};

struct motion_sensor_player_datum
{
	motion_sensor_datum sensor_data[MAX_SENSOR_HISTORY];
	long current_unit_indices[MAX_BLIPS_ON_SCREEN];
};

struct motion_sensor_globals_definition
{
	motion_sensor_player_datum motion_sensors[k_number_of_users];
	long last_update_time;
	short sensor_active_index;
	bool update;
};

/* ---------- prototypes */

static void motion_sensor_update(void);
static void motion_sensor_blip_set_type_and_size(long user_index, long unit_index, motion_sensor_blip *blip);
static char blip_type_get(long user_index, long object_index);
static bool should_track_object(long object_index);
static bool should_draw_object(long object_index);
static void update_motion_sensor(long user_index);
static void tiny_point2d_set(tiny_point2d *tiny_position, real_point2d *position);
static void render_motion_sensor(long user_index, bool in_multiplayer, point2d const *reference);
static void tiny_point2d_get(tiny_point2d *tiny_position, real_point2d *position);
static void render_blip(motion_sensor_datum *sensor_datum, char blip_type, char blip_size_type, real_point2d const *point, real relative_scale, real fade, real radius);
static void blip_begin(short num_blips, real_point2d const *reference, bool in_multiplayer, long user_index);
static real blip_size_get(char size_type);

/* ---------- globals */

static real_rgb_color const blip_colors[NUMBER_OF_BLIP_TYPES] =
{
	{ 1.0f, 0.5f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.5f, 0.5f, 1.0f },
	{ 0.0f, 0.0f, 0.0f }
};

static real scale = 1.0f;

static motion_sensor_globals_definition *motion_sensor_globals;
static real sweep_theta;
static real_point2d center_point;
static short blip_user_index;

bool debug_motion_sensor_draw_all_units;

/* ---------- code */

static inline motion_sensor_player_datum *get_motion_sensor_data(long user_index)
{
	match_assert(THIS_FILE, 142, motion_sensor_globals);
	match_assert(THIS_FILE, 143, user_index>=0 && user_index<k_number_of_users);

	return &motion_sensor_globals->motion_sensors[user_index];
}

void motion_sensor_initialize(void)
{
	motion_sensor_globals = (motion_sensor_globals_definition *)game_state_malloc("motion sensor (radar)", "sensor data", sizeof(*motion_sensor_globals));
	match_assert(THIS_FILE, 157, motion_sensor_globals);

	return;
}

void motion_sensor_dispose(void)
{
	return;
}

void motion_sensor_initialize_for_new_map(void)
{
	long user_index;

	csmemset(motion_sensor_globals, 0, sizeof(*motion_sensor_globals));

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);
		long sensor_index;

		for (sensor_index = 0; sensor_index < MAX_SENSOR_HISTORY; sensor_index++)
		{
			motion_sensor_datum *sensor = &motion_sensor->sensor_data[sensor_index];
			long blip_index;

			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				sensor->blips[blip_index].type = _blip_type_none;
			}
		}
	}

	return;
}

void motion_sensor_dispose_from_old_map(void)
{
	return;
}

void motion_sensor_draw_screen(long user_index, bool in_multiplayer, point2d const *pt)
{
	match_assert(THIS_FILE, 511, pt);

	if (user_index != NONE)
	{
		update_motion_sensor(user_index);
		render_motion_sensor(user_index, in_multiplayer, pt);
	}

	return;
}

void motion_sensor_tick(void)
{
	static real test = 1.1f;
	real t = fmod(game_time_get() / 30.0f, 2.1f);

	if (t < 2.0375f)
	{
		t += 0.0625f;
		sweep_theta = 1.0f / (t * test);
	}
	else
	{
		sweep_theta = 0.4f;
	}

	motion_sensor_update();

	return;
}

static void motion_sensor_update(void)
{
	long game_time = game_time_get();
	long user_index;

	motion_sensor_globals->update = true;
	motion_sensor_globals->sensor_active_index = (motion_sensor_globals->sensor_active_index + 1) % MAX_SENSOR_HISTORY;
	motion_sensor_globals->last_update_time = game_time;

	if (game_time % SENSOR_UPDATE_TICKS == 0)
	{
		real_point3d positions[k_number_of_users] = { 0.0f };
		short num_recorded_blips[k_number_of_users] = { 0 };
		bool user_active[k_number_of_users] = { false };
		c_object_iterator<unit_datum> iterator;

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				motion_sensor_datum *sensor_datum;
				long unit_index = USER_GET_UNIT_INDEX(user_index);

				{
					motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);
					short blip_index;

					match_assert(THIS_FILE, 580, motion_sensor_globals->sensor_active_index>=0 && motion_sensor_globals->sensor_active_index<MAX_SENSOR_HISTORY);

					sensor_datum = &motion_sensor->sensor_data[motion_sensor_globals->sensor_active_index];
					sensor_datum->num_blips_active = 0;
					for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
					{
						sensor_datum->blips[blip_index].type = _blip_type_none;
					}
				}

				if (unit_index != NONE)
				{
					unit_get_camera_position(unit_index, &positions[user_index]);
					user_active[user_index] = true;
				}
			}
		}

		iterator.begin(_object_mask_unit, FLAG(_object_header_active_bit));
		while (iterator.next())
		{
			long object_index = iterator.get_index();

			if (should_track_object(object_index) && should_draw_object(object_index))
			{
				bool any_space = false;
				real dummy;
				real_point3d object_center;

				object_get_bounding_sphere(object_index, &object_center, &dummy);
				for (user_index = 0; user_index < k_number_of_users; user_index++)
				{
					if (user_active[user_index] && num_recorded_blips[user_index] < MAX_BLIPS_ON_SCREEN)
					{
						any_space = true;
						object_center.z = positions[user_index].z;

						if (game_is_multiplayer() ||
							distance_squared3d(&positions[user_index], &object_center) <= SQR(hud_globals->defaults.motion_sensor_range))
						{
							motion_sensor_datum *sensor_datum;

							{
								motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);
								long blip_index;

								match_assert(THIS_FILE, 634, motion_sensor_globals->sensor_active_index>=0 && motion_sensor_globals->sensor_active_index<MAX_SENSOR_HISTORY);

								sensor_datum = &motion_sensor->sensor_data[motion_sensor_globals->sensor_active_index];
								blip_index = num_recorded_blips[user_index];
								num_recorded_blips[user_index]++;
								motion_sensor->current_unit_indices[blip_index] = object_index;
								motion_sensor_blip_set_type_and_size(user_index, object_index, &sensor_datum->blips[blip_index]);
							}

							sensor_datum->num_blips_active++;
						}
					}
				}

				if (!any_space)
				{
					break;
				}
			}
		}
	}
	else
	{
		short active_index = motion_sensor_globals->sensor_active_index;
		short previous_index = (motion_sensor_globals->sensor_active_index + MAX_SENSOR_HISTORY - 1) % MAX_SENSOR_HISTORY;

		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				csmemcpy(
					&motion_sensor_globals->motion_sensors[user_index].sensor_data[active_index],
					&motion_sensor_globals->motion_sensors[user_index].sensor_data[previous_index],
					sizeof(motion_sensor_datum));
			}
		}
	}

	return;
}

static void motion_sensor_blip_set_type_and_size(long user_index, long unit_index, motion_sensor_blip *blip)
{
	char size_type;

	match_assert(THIS_FILE, 325, blip);

	blip->type = blip_type_get(user_index, unit_index);

	if (unit_index == NONE)
	{
		size_type = _hud_blip_type_medium;
	}
	else if (unit_try_and_get(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		unit_definition *unit_def = unit_definition_get(unit->definition_index);
		short blip_size = unit_def->unit.blip_type;

		if (blip_size < 0 || blip_size >= NUMBER_OF_HUD_BLIP_TYPES)
		{
			blip_size = _hud_blip_type_medium;
		}

		size_type = (char)blip_size;
	}
	else
	{
		size_type = _hud_blip_type_medium;
	}

	blip->size = size_type;

	return;
}

static char blip_type_get(long user_index, long object_index)
{
	char blip_type = _blip_type_none;
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		long team_index = player_get(player_index)->team_index;

		if (object_index == NONE)
		{
			blip_type = _blip_type_custom;
		}
		else if ((player_index_from_unit_index(object_index) == NONE ? NONE : player_get(player_index_from_unit_index(object_index))->user_index) == user_index)
		{
			blip_type = _blip_type_self;
		}
		else if (!unit_try_and_get(object_index))
		{
			blip_type = _blip_type_enemy;
		}
		else
		{
			unit_datum *unit = unit_get(object_index);

			if (vehicle_try_and_get(object_index))
			{
				vehicle_datum *vehicle = vehicle_get(object_index);

				if (vehicle->unit.gunner_object_index != NONE)
				{
					unit_datum *gunner = unit_get(vehicle->unit.gunner_object_index);

					if (game_team_is_enemy(gunner->object.owner_team_index, team_index))
					{
						blip_type = _blip_type_vehicle_enemy;
					}
					else
					{
						blip_type = _blip_type_vehicle_friend;
					}
				}
				else if (vehicle->unit.driver_object_index != NONE)
				{
					unit_datum *driver = unit_get(vehicle->unit.driver_object_index);

					if (game_team_is_enemy(driver->object.owner_team_index, team_index))
					{
						blip_type = _blip_type_vehicle_enemy;
					}
					else
					{
						blip_type = _blip_type_vehicle_friend;
					}
				}
				else
				{
					unit_definition *definition = unit_definition_get(vehicle->definition_index);

					blip_type = _blip_type_vehicle_friend;
					if (definition->unit.seats.count > 1)
					{
						unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, 0, unit_seat);

						if (seat->label.m_id == _string_id_c_dropship)
						{
							blip_type = _blip_type_vehicle_enemy;
						}
					}
				}
			}
			else
			{
				if (game_team_is_enemy(unit->object.owner_team_index, team_index))
				{
					blip_type = _blip_type_enemy;
				}
				else
				{
					blip_type = _blip_type_friend;
				}
			}
		}
	}

	if (blip_type == _blip_type_none)
	{
		blip_type = _blip_type_friend;
	}

	return blip_type;
}

static bool should_track_object(long object_index)
{
	unit_datum *unit = unit_try_and_get(object_index);
	bool track = false;

	if (unit && !TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		track = true;
	}

	return track;
}

static bool should_draw_object(long object_index)
{
	bool draw = false;

	if (!unit_try_and_get(object_index))
	{
	}
	else if (!game_engine_draw_object_in_motion_sensor(object_index))
	{
	}
	else
	{
		unit_datum *unit = unit_get(object_index);

		if (TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit) ||
			(unit->unit.action_state.throw_state != _throw_idle && unit->unit.action_state.throw_state != _throw_ending))
		{
			draw = true;
		}
		else
		{
			bool is_visible;
			bool is_moving;
			real_vector3d translational_velocity;

			object_get_velocities(object_index, &translational_velocity, NULL);
			is_visible = game_is_multiplayer() || !TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit);
			is_moving = magnitude_squared3d(&translational_velocity) >= hud_globals->defaults.motion_sensor_velocity_sensitivity || debug_motion_sensor_draw_all_units;

			draw = is_visible && is_moving;
		}
	}

	return draw;
}

static void update_motion_sensor(long user_index)
{
	if (motion_sensor_globals->update)
	{
		long unit_index = USER_GET_UNIT_INDEX(user_index);

		if (unit_index != NONE)
		{
			motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);
			short active_index = motion_sensor_globals->sensor_active_index;
			motion_sensor_datum *sensor_datum;

			match_assert(THIS_FILE, 690, active_index>=0 && active_index<MAX_SENSOR_HISTORY);

			sensor_datum = &motion_sensor->sensor_data[active_index];

			{
				real_point3d reference_point;

				unit_get_camera_position(unit_index, &reference_point);
				sensor_datum->reference_point = *(real_point2d *)&reference_point;
			}

			{
				motion_sensor_blip *blips = sensor_datum->blips;
				short blip_index;

				for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
				{
					long object_index = motion_sensor->current_unit_indices[blip_index];

					if (unit_try_and_get(object_index))
					{
						bool draw = should_draw_object(object_index);
						real_point3d unit_center;
						real_point3d player_center;
						real_point2d point;
						real dummy;

						object_get_bounding_sphere(object_index, &unit_center, &dummy);
						point.x = unit_center.x - sensor_datum->reference_point.x;
						point.y = unit_center.y - sensor_datum->reference_point.y;
						player_center.x = sensor_datum->reference_point.x;
						player_center.y = sensor_datum->reference_point.y;
						player_center.z = unit_center.z;

						if (draw && distance_squared3d(&player_center, &unit_center) <= SQR(hud_globals->defaults.motion_sensor_range))
						{
							tiny_point2d_set(&blips[blip_index].pt, &point);
						}
						else
						{
							blips[blip_index].type = _blip_type_none;
							motion_sensor->current_unit_indices[blip_index] = NONE;
						}
					}
				}
			}

			sensor_datum->yaw = player_control_get_facing_angles(user_index)->yaw + 0.5f * _pi;

			{
				real_point2d customs[MAX_CUSTOM_BLIPS];
				real_point3d reference_point;
				long custom_index;
				long num_tossed = 0;

				sensor_datum->custom_blips_active = (byte)game_engine_player_get_custom_motion_sensor_positions(player_index_from_user_index(user_index), customs, sensor_datum->custom_blip_goal_indices, MAX_CUSTOM_BLIPS);
				unit_get_camera_position(unit_index, &reference_point);

				for (custom_index = 0; custom_index < sensor_datum->custom_blips_active; custom_index++)
				{
					real_point3d custom_point;

					custom_point.x = customs[custom_index].x;
					custom_point.y = customs[custom_index].y;
					custom_point.z = reference_point.z;
					customs[custom_index].x -= reference_point.x;
					customs[custom_index].y -= reference_point.y;

					if (distance_squared3d(&reference_point, &custom_point) <= SQR(hud_globals->defaults.motion_sensor_range))
					{
						tiny_point2d_set(&sensor_datum->custom_blips[custom_index - num_tossed], &customs[custom_index]);
					}
					else
					{
						num_tossed++;
					}
				}

				sensor_datum->custom_blips_active -= num_tossed;
			}
		}
	}

	return;
}

static void tiny_point2d_set(tiny_point2d *tiny_position, real_point2d *position)
{
	match_assert(THIS_FILE, 202, fabs(position->x) < hud_globals->defaults.motion_sensor_range);
	match_assert(THIS_FILE, 203, fabs(position->y) < hud_globals->defaults.motion_sensor_range);

	tiny_position->x = (char)(position->x * 127.0f / hud_globals->defaults.motion_sensor_range);
	tiny_position->y = (char)(position->y * 127.0f / hud_globals->defaults.motion_sensor_range);

	return;
}

static void render_motion_sensor(long user_index, bool in_multiplayer, point2d const *reference)
{
	short perspective = director_get_perspective(user_index);

	if (perspective != _director_perspective_neutral && perspective != _director_perspective_scripted)
	{
		motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);
		real relative_scale = hud_globals->defaults.motion_sensor_scale / hud_globals->defaults.motion_sensor_range;
		real_point2d sensor_center;
		short history_index;

		sensor_center.x = reference->x;
		sensor_center.y = reference->y;
		blip_begin(0, &sensor_center, in_multiplayer, user_index);

		for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
		{
			short sensor_index = (motion_sensor_globals->sensor_active_index + MAX_SENSOR_HISTORY - history_index) % MAX_SENSOR_HISTORY;
			motion_sensor_datum *sensor = &motion_sensor->sensor_data[sensor_index];
			real radius = ((real)(MAX_SENSOR_HISTORY - history_index)) / 10.0f;
			real fade = radius * radius;
			short blip_index;

			radius = pow(1.0f - radius, 3.5f) * 7.0f + 1.0f;

			for (blip_index = 0; blip_index < MAX_BLIPS_ON_SCREEN; blip_index++)
			{
				motion_sensor_blip *blip = &sensor->blips[blip_index];

				if (blip->type != _blip_type_none)
				{
					real_point2d blip_pos;

					tiny_point2d_get(&blip->pt, &blip_pos);
					render_blip(sensor, blip->type, blip->size, &blip_pos, relative_scale, fade, radius);
				}
			}

			for (blip_index = 0; blip_index < sensor->custom_blips_active; blip_index++)
			{
				match_assert(THIS_FILE, 840, blip_index<MAX_CUSTOM_BLIPS);

				if (game_engine_get_goal_in_use(sensor->custom_blip_goal_indices[blip_index]))
				{
					real_point2d blip_pos;

					tiny_point2d_get(&sensor->custom_blips[blip_index], &blip_pos);
					render_blip(sensor, _blip_type_custom, _hud_blip_type_medium, &blip_pos, relative_scale, fade, radius);
				}
			}
		}

		rasterizer_hud_motion_sensor_blip_end(&center_point, sweep_theta);
	}

	return;
}

static void tiny_point2d_get(tiny_point2d *tiny_position, real_point2d *position)
{
	position->x = tiny_position->x * hud_globals->defaults.motion_sensor_range / 127.0f;
	position->y = tiny_position->y * hud_globals->defaults.motion_sensor_range / 127.0f;

	return;
}

static void render_blip(motion_sensor_datum *sensor_datum, char blip_type, char blip_size_type, real_point2d const *point, real relative_scale, real fade, real radius)
{
	real_vector2d relative_diff = *(real_vector2d const *)point;

	match_assert(THIS_FILE, 445, _blip_type_none != blip_type);

	rotate_vector2d(&relative_diff, sine(-sensor_datum->yaw), cosine(-sensor_datum->yaw), &relative_diff);

	if (magnitude_squared2d(&relative_diff) < SQR(hud_globals->defaults.motion_sensor_range))
	{
		real distance = magnitude2d(&relative_diff);
		real normalized_distance;
		real scaled_distance;
		real_rgb_color const *blip_color;
		real radius_multiplier;
		real blip_size;

		if (distance < 1.0f / 64.0f)
		{
			distance = 1.0f / 64.0f;
		}

		scale_vector2d(&relative_diff, 1.0f / distance, &relative_diff);
		normalized_distance = distance / hud_globals->defaults.motion_sensor_range;
		scaled_distance = pow(normalized_distance, 0.7f);
		scale_vector2d(&relative_diff, scaled_distance * hud_globals->defaults.motion_sensor_range, &relative_diff);
		scale_vector2d(&relative_diff, relative_scale, &relative_diff);

		blip_color = &blip_colors[blip_type];
		radius_multiplier = 1.0f;
		blip_size = blip_size_get(blip_size_type);

		if (blip_type == _blip_type_custom)
		{
			real angle = game_time_get() * 3.141592f / 30.0f;

			radius_multiplier = (sin(angle) + 1.0f) / 3.0f + 1.0f;
		}

		rasterizer_hud_motion_sensor_blip_draw((real_point2d *)&relative_diff, fade, radius_multiplier * radius + blip_size, blip_color, blip_type == _blip_type_custom ? TRUE : FALSE);
	}

	return;
}

static void blip_begin(short num_blips, real_point2d const *reference, bool in_multiplayer, long user_index)
{
	match_assert(THIS_FILE, 865, reference);

	blip_user_index = (short)user_index;
	scale = in_multiplayer ? 0.75f : 1.0f;
	center_point = *reference;
	rasterizer_hud_motion_sensor_blip_begin();

	return;
}

static real blip_size_get(char size_type)
{
	static real sizes[NUMBER_OF_HUD_BLIP_TYPES] = { 0.0f, -0.75f, 1.0f };
	real size = sizes[size_type];

	return size;
}
