/*
MOTION_SENSOR.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/motion_sensor.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/voice_xbox.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\motion_sensor.cpp"

enum
{
	MAX_SENSOR_HISTORY = 10,
	MAX_CUSTOM_BLIPS = 16,
	MAX_BLIPS_ON_SCREEN = 16
};

enum
{
	_blip_type_none = 0,
	_blip_type_self,
	_blip_type_friend,
	_blip_type_enemy,
	_blip_type_vehicle_friend,
	_blip_type_vehicle_enemy,
	_blip_type_custom,
	_blip_type_friend_talking,
	_blip_type_enemy_talking,
	NUMBER_OF_BLIP_TYPES
};

static real const k_motion_sensor_update_period = 0.5f;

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
	long num_blips_active;
};

class motion_sensor_player_datum
{
public:
	void verify();
	bool can_add_player();
	void add_player(long object_index);
	void remove_players();
	void remove_entry(long entry_index);
	void remove_non_players();
	bool can_add_non_player();
	void add_non_player_object(long object_index);

	motion_sensor_datum sensor_data[MAX_SENSOR_HISTORY];
	long m_tracked_indices[MAX_BLIPS_ON_SCREEN];
	long m_player_count;
	long m_non_player_count;
};

struct motion_sensor_globals_definition
{
	motion_sensor_player_datum motion_sensors[k_number_of_users];
	long sensor_active_index;
	long update_timer;
};

/* ---------- prototypes */

static motion_sensor_player_datum *get_motion_sensor_data(long user_index);
static void motion_sensor_update_theta(void);
static void motion_sensor_update_tracked_player_unit_indices(void);
static void motion_sensor_prepare_for_tracked_unit_update(void);
static void motion_sensor_update_tracked_unit_indices(void);
static bool should_track_non_player_object(long object_index);
static void motion_sensor_add_history(long user_index);
static void tiny_point2d_set(tiny_point2d *tiny_position, real_point2d *position);
static void motion_sensor_blip_set_type_and_size(long user_index, long object_index, motion_sensor_blip *blip);
static char blip_type_get(long user_index, long object_index);
static bool should_draw_object(long object_index);
static void render_motion_sensor(long user_index, bool in_multiplayer, point2d const *pt);
static void tiny_point2d_get(tiny_point2d *tiny_position, real_point2d *position);
static void render_blip(char blip_size_type, char blip_type, real_point2d const *point, real fade, real radius);
static real blip_size_get(char size_type);
static void blip_begin(short num_blips, real_point2d const *reference, bool in_multiplayer, long user_index);

/* ---------- globals */

real_rgb_color const blip_colors[NUMBER_OF_BLIP_TYPES] =
{
	{ 0.0f, 0.0f, 0.0f },
	{ 1.0f, 0.5f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.5f, 0.5f, 1.0f },
	{ 1.0f, 1.0f, 0.3f },
	{ 1.0f, 0.3f, 0.3f },
};

static real sweep_theta = 0.0f;
bool debug_motion_sensor_draw_all_units = false;
static motion_sensor_globals_definition *motion_sensor_globals = NULL;

/* ---------- code */

inline void motion_sensor_player_datum::verify()
{
	for (long entry_index = 0; entry_index < m_player_count + m_non_player_count; entry_index++)
	{
		match_assert(THIS_FILE, 114, m_tracked_indices[entry_index]!=0 && m_tracked_indices[entry_index]!=NONE);
	}
}

void motion_sensor_dispose(
	void)
{
}

void motion_sensor_dispose_from_old_map(
	void)
{
}

bool motion_sensor_object_velocity_exceeds_threshold(
	long object_index)
{
	bool exceeds = false;
	real speed = 0.0f;

	match_assert(THIS_FILE, 329, object_index != NONE);

	object_datum *object = object_get(object_index);

	if (!object->object.physics_flags.test(_object_at_rest_bit))
	{
		real_vector3d velocity;

		object_get_velocities(object_index, &velocity, NULL);
		velocity.k *= 0.33f;
		speed = magnitude3d(&velocity);
	}

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()) &&
		((unit_datum *)object)->unit.player_index != NONE)
	{
		s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
		real scale = 1.05f;

		match_assert(THIS_FILE, 349, player_information);

		real speed_threshold = player_information->sneak_forward_speed * scale;

		if (speed >= speed_threshold)
		{
			exceeds = true;
		}
	}
	else if (speed >= hud_globals->defaults.motion_sensor_velocity_sensitivity)
	{
		exceeds = true;
	}

	return exceeds;
}

static void motion_sensor_blip_set_type_and_size(
	long user_index,
	long object_index,
	motion_sensor_blip *blip)
{
	match_assert(THIS_FILE, 527, blip);

	blip->type = blip_type_get(user_index, object_index);

	if (object_index == NONE)
	{
		blip->size = _hud_blip_type_medium;
	}
	else
	{
		object_datum *object = object_get(object_index);

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;
			struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			match_assert(THIS_FILE, 545, unit_definition);
			short blip_size = unit_definition->unit.blip_type;

			/* an original bug: PIN includes its upper bound, so a bad tag value becomes 3 and blip_size_get reads past the end of its table */
			blip_size = (short)PIN(blip_size, 0, NUMBER_OF_HUD_BLIP_TYPES);
			blip->size = (char)blip_size;

			if (game_is_multiplayer() &&
				(blip->type == _blip_type_friend_talking || blip->type == _blip_type_enemy_talking))
			{
				blip->size = _hud_blip_type_large;
			}
		}
		else if (TEST_BIT(_object_mask_creature, object->object.object_identifier.get_type()))
		{
			creature_datum *creature = (creature_datum *)object;
			struct creature_definition *creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
			match_assert(THIS_FILE, 568, creature_definition);
			short blip_size_type = creature_definition->creature.blip_type;

			blip_size_type = (short)PIN(blip_size_type, 0, NUMBER_OF_HUD_BLIP_TYPES);
			blip->size = (char)blip_size_type;
		}
	}
}

static void render_blip(
	char blip_size_type,
	char blip_type,
	real_point2d const *point,
	real fade,
	real radius)
{
	real_rgb_color const *color = &blip_colors[blip_type];
	real relative_scale = 1.0f;
	real scale = blip_size_get(blip_size_type);

	match_assert(THIS_FILE, 666, _blip_type_none != blip_type);

	if (blip_type == _blip_type_custom)
	{
		real angle = game_ticks_to_seconds((real)game_time_get()) * _pi;

		relative_scale = ((real)sin(angle) + 1.0f) / 30.0f + 1.0f;
	}

	rasterizer_hud_motion_sensor_blip_draw(point, fade, relative_scale * radius + scale, color, blip_type == _blip_type_custom ? 1 : 0);
}

void motion_sensor_draw_screen(
	long user_index,
	bool in_multiplayer, /* on a split screen */
	point2d const *pt)
{
	match_assert(THIS_FILE, 691, pt);

	if (user_index != NONE)
	{
		render_motion_sensor(user_index, in_multiplayer, pt);
	}
}

void motion_sensor_invalidate(
	long user_index)
{
	motion_sensor_player_datum *sensor;
	long history_index;

	match_assert(THIS_FILE, 704, user_index>=0 && user_index<k_number_of_users);

	motion_sensor_globals->update_timer = 0;

	sensor = get_motion_sensor_data(user_index);
	sensor->m_non_player_count = 0;
	sensor->m_player_count = 0;

	for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
	{
		sensor->sensor_data[history_index].num_blips_active = 0;
	}
}

void motion_sensor_update(
	void)
{
	motion_sensor_update_theta();

	if (motion_sensor_globals->update_timer == 0)
	{
		motion_sensor_prepare_for_tracked_unit_update();
		motion_sensor_update_tracked_player_unit_indices();
		motion_sensor_update_tracked_unit_indices();
		motion_sensor_globals->update_timer = game_seconds_to_ticks_round(k_motion_sensor_update_period);
	}
	else
	{
		motion_sensor_update_tracked_player_unit_indices();
		motion_sensor_globals->update_timer--;
	}

	if (motion_sensor_globals->sensor_active_index == 0)
	{
		motion_sensor_globals->sensor_active_index = MAX_SENSOR_HISTORY - 1;
	}
	else
	{
		motion_sensor_globals->sensor_active_index--;
	}

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			motion_sensor_add_history(user_index);
		}
	}
}

static void motion_sensor_update_theta(
	void)
{
	static real test = 1.1f;
	real time = (real)fmod(game_ticks_to_seconds((real)game_time_get()), 2.1f);

	if (time < 2.0375f)
	{
		time += 0.0625f;
		sweep_theta = 1.0f / (time * test);
	}
	else
	{
		sweep_theta = 0.4f;
	}
}

inline bool motion_sensor_player_datum::can_add_player()
{
	return m_player_count < MAX_BLIPS_ON_SCREEN;
}

static void motion_sensor_prepare_for_tracked_unit_update(
	void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			motion_sensor_player_datum *sensor_data = get_motion_sensor_data(user_index);
			long unit_index = USER_GET_UNIT_INDEX(user_index);

			if (unit_index != NONE)
			{
				sensor_data->remove_non_players();
				sensor_data->remove_players();
			}
		}
	}
}

bool motion_sensor_enemies_nearby(
	long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	bool enemies_nearby = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			real sensor_range_squared = (hud_globals->defaults.motion_sensor_range) * (hud_globals->defaults.motion_sensor_range);
			motion_sensor_player_datum *sensor = get_motion_sensor_data(user_index);
			unit_datum *player_unit = unit_get(player->unit_index);
			real_point3d player_origin;
			long entry_index;

			object_get_origin(player->unit_index, &player_origin);

			for (entry_index = 0; entry_index < sensor->m_non_player_count; entry_index++)
			{
				long object_index = sensor->m_tracked_indices[sensor->m_player_count + entry_index];

				if (object_index != NONE)
				{
					unit_datum *target = unit_try_and_get(object_index);

					if (target != NULL)
					{
						long blip_type = blip_type_get(user_index, object_index);

						if (blip_type == _blip_type_vehicle_enemy || blip_type == _blip_type_enemy)
						{
							real_vector3d delta;

							vector_from_points3d(&player_unit->object.bounding_sphere_center, &target->object.bounding_sphere_center, &delta);
							delta.k = 0.0f;

							if (magnitude_squared3d(&delta) <= sensor_range_squared)
							{
								enemies_nearby = true;
								break;
							}
						}
					}
				}
			}
		}
	}

	return enemies_nearby;
}

static void motion_sensor_update_tracked_player_unit_indices(
	void)
{
	c_data_iterator<player_datum> player_iterator;
	bool user_active[k_number_of_users];
	real_point3d user_positions[k_number_of_users];
	long user_index;
	real sensor_range_squared = (hud_globals->defaults.motion_sensor_range * 1.5f) * (hud_globals->defaults.motion_sensor_range * 1.5f);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		user_active[user_index] = false;

		if (players_user_is_active(user_index))
		{
			motion_sensor_player_datum *sensor_data = get_motion_sensor_data(user_index);
			long unit_index = USER_GET_UNIT_INDEX(user_index);

			if (unit_index != NONE)
			{
				user_active[user_index] = true;
				sensor_data->remove_players();
				unit_get_camera_position(unit_index, &user_positions[user_index]);
			}
		}
	}

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			bool any_can_add = false;

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (user_active[user_index])
				{
					motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);

					if (motion_sensor->can_add_player())
					{
						bool in_range = false;
						any_can_add = true;
						any_can_add = true;

						real_vector3d delta;
						vector_from_points3d(&user_positions[user_index], &unit->object.bounding_sphere_center, &delta);
						delta.k = 0.0f;

						if (magnitude_squared3d(&delta) <= sensor_range_squared)
						{
							in_range = true;
						}

						if (in_range)
						{
							motion_sensor->add_player(player->unit_index);
						}
					}
				}
			}

			if (!any_can_add)
			{
				break;
			}
		}
	}
}

inline bool motion_sensor_player_datum::can_add_non_player()
{
	return m_player_count + m_non_player_count < MAX_BLIPS_ON_SCREEN;
}

inline void motion_sensor_player_datum::add_player(long object_index)
{
	if (m_player_count < MAX_BLIPS_ON_SCREEN)
	{
		if (m_non_player_count != 0)
		{
			if (m_non_player_count + m_player_count < MAX_BLIPS_ON_SCREEN)
			{
				long from_index = m_player_count;
				long to_index = m_non_player_count + m_player_count;
				m_tracked_indices[to_index] = m_tracked_indices[from_index];
			}
			else
			{
				m_non_player_count--;
			}
		}

		m_tracked_indices[m_player_count] = object_index;
		m_player_count++;
	}

	verify();
}

inline void motion_sensor_player_datum::add_non_player_object(long object_index)
{
	if (m_non_player_count + m_player_count < MAX_BLIPS_ON_SCREEN)
	{
		m_tracked_indices[m_non_player_count + m_player_count] = object_index;
		m_non_player_count++;
	}

	verify();
}

inline void motion_sensor_player_datum::remove_entry(long entry_index)
{
	if (entry_index >= 0 && entry_index < m_non_player_count + m_player_count)
	{
		if (entry_index < m_player_count)
		{
			if (entry_index != m_player_count - 1)
			{
				long from_index = m_player_count - 1;
				long to_index = entry_index;
				m_tracked_indices[to_index] = m_tracked_indices[from_index];
			}

			if (m_non_player_count != 0)
			{
				long from_index = m_non_player_count + m_player_count - 1;
				long to_index = m_player_count - 1;
				m_tracked_indices[to_index] = m_tracked_indices[from_index];
			}

			m_player_count--;
		}
		else
		{
			if (entry_index != m_player_count + m_non_player_count - 1)
			{
				long from_index = m_player_count + m_non_player_count - 1;
				long to_index = entry_index;
				m_tracked_indices[to_index] = m_tracked_indices[from_index];
			}

			m_non_player_count--;
		}
	}

	verify();
}

inline void motion_sensor_player_datum::remove_players()
{
	long count = m_player_count;

	while (count--)
	{
		remove_entry(0);
	}

	verify();
}

inline void motion_sensor_player_datum::remove_non_players()
{
	m_non_player_count = 0;
	verify();
}

static motion_sensor_player_datum *get_motion_sensor_data(
	long user_index)
{
	match_assert(THIS_FILE, 274, motion_sensor_globals);
	match_assert(THIS_FILE, 275, user_index>=0 && user_index<k_number_of_users);

	return &motion_sensor_globals->motion_sensors[user_index];
}

static real blip_size_get(
	char size_type)
{
	static real sizes[NUMBER_OF_HUD_BLIP_TYPES] = { 0.0f, -0.75f, 1.0f };
	real size = sizes[size_type];

	return size;
}

void motion_sensor_initialize(
	void)
{
	motion_sensor_globals = (motion_sensor_globals_definition *)game_state_malloc("motion sensor (radar)", "sensor data", sizeof(motion_sensor_globals_definition));
	match_assert(THIS_FILE, 299, motion_sensor_globals);
}

void motion_sensor_initialize_for_new_map(
	void)
{
	csmemset(motion_sensor_globals, 0, sizeof(motion_sensor_globals_definition));
}

static bool should_track_non_player_object(
	long object_index)
{
	object_datum *object = object_try_and_get(object_index);
	bool valid = false;

	if (object != NULL)
	{
		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			unit_datum *unit = (unit_datum *)object;

			if (unit->unit.player_index == NONE && !unit->object.damage_flags.test(_object_dead_bit))
			{
				valid = true;
			}
		}
		else if (TEST_BIT(_object_mask_creature, object->object.object_identifier.get_type()))
		{
			creature_datum *creature = (creature_datum *)object;
			creature_definition *creature_def = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
			match_assert(THIS_FILE, 603, creature_def);

			if (!creature_def->creature.flags.test(_creature_definition_does_not_show_in_motion_sensor_bit) &&
				!creature->object.damage_flags.test(_object_dead_bit))
			{
				valid = true;
			}
		}
	}

	return valid;
}

static void tiny_point2d_set(
	tiny_point2d *tiny_position,
	real_point2d *position)
{
	real_point2d pinned;

	pinned.x = PIN(position->x, 0.0f, 128.0f);
	pinned.y = PIN(position->y, 0.0f, 128.0f);

	tiny_position->x = (char)pinned.x;
	tiny_position->y = (char)pinned.y;
}

static bool should_draw_object(
	long object_index)
{
	object_datum *object = object_get(object_index);
	bool visible;
	bool draw;
	bool forced;

	draw = false;
	visible = true;
	forced = false;

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;
		long grenade_throw_state = unit_action_get_grenade_throw_state(object_index);

		if (TEST_BIT(unit->unit.control_flags, _unit_control_primary_weapon_primary_trigger_bit) ||
			TEST_BIT(unit->unit.control_flags, _unit_control_secondary_weapon_primary_trigger_bit) ||
			(grenade_throw_state != _throw_idle && grenade_throw_state != _throw_ending))
		{
			draw = true;
		}

		forced = unit->unit.flags.test(_unit_velocity_exceeds_motion_sensor_threshold_bit);
		visible = game_is_multiplayer() || !unit->unit.flags.test(_unit_active_camouflaged_bit);
	}

	if (!draw)
	{
		bool moving = motion_sensor_object_velocity_exceeds_threshold(object_index);

		draw = visible && (moving || forced);
	}

	return draw || debug_motion_sensor_draw_all_units;
}

static void motion_sensor_update_tracked_unit_indices(
	void)
{
	bool user_active[k_number_of_users];
	real_point3d user_positions[k_number_of_users];
	c_object_iterator<object_datum> iterator;
	long user_index;
	real sensor_range_squared = (hud_globals->defaults.motion_sensor_range * 1.5f) * (hud_globals->defaults.motion_sensor_range * 1.5f);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		user_active[user_index] = false;

		if (players_user_is_active(user_index))
		{
			long unit_index = USER_GET_UNIT_INDEX(user_index);

			if (unit_index != NONE)
			{
				user_active[user_index] = true;
				unit_get_camera_position(unit_index, &user_positions[user_index]);
			}
		}
	}

	iterator.begin(_object_mask_unit | _object_mask_creature, FLAG(_object_header_active_bit));

	while (iterator.next())
	{
		long object_index = iterator.get_index();

		if (should_track_non_player_object(object_index))
		{
			bool any_sensor_open = false;

			for (user_index = 0; user_index < k_number_of_users; user_index++)
			{
				if (user_active[user_index])
				{
					motion_sensor_player_datum *motion_sensor = get_motion_sensor_data(user_index);

					if (motion_sensor->can_add_non_player())
					{
						any_sensor_open = true;

						real_vector3d diff;
						vector_from_points3d(&user_positions[user_index], &iterator.get_datum()->object.bounding_sphere_center, &diff);
						diff.k = 0.0f;

						if (magnitude_squared3d(&diff) <= sensor_range_squared)
						{
							motion_sensor->add_non_player_object(object_index);
						}
					}
				}
			}

			if (!any_sensor_open)
			{
				break;
			}
		}
	}
}

static void motion_sensor_add_history(
	long user_index)
{
	motion_sensor_datum *cur_sensor;
	motion_sensor_player_datum *sensor_data = get_motion_sensor_data(user_index);
	long unit_index;

	cur_sensor = &sensor_data->sensor_data[motion_sensor_globals->sensor_active_index];
	unit_index = USER_GET_UNIT_INDEX(user_index);

	cur_sensor->num_blips_active = 0;

	if (unit_index != NONE)
	{
		real_point3d camera_position;
		real half_width;
		real half_height;
		long unit_entry_index;
		real cos_yaw;
		real range_inv;
		real sin_yaw;
		long tracked_count;
		real theta = player_control_get_facing_angles(user_index)->yaw + 0.5f * _pi;

		sin_yaw = sine(-theta);
		cos_yaw = cosine(-theta);
		half_width = 64.0f;
		half_height = 64.0f;
		range_inv = 1.0f / hud_globals->defaults.motion_sensor_range;

		unit_get_camera_position(unit_index, &camera_position);

		{
			long custom_blip_count;
			real_point2d custom_blip_positions[MAX_CUSTOM_BLIPS];
			long custom_blip_index;
			custom_blip_count = 0; /* no custom blips: the loop never runs */

			for (custom_blip_index = 0; custom_blip_index < custom_blip_count && cur_sensor->num_blips_active < MAX_BLIPS_ON_SCREEN; custom_blip_index++)
			{
				real_vector2d diff;

				vector_from_points2d((real_point2d *)&camera_position, &custom_blip_positions[custom_blip_index], &diff);

				if (magnitude_squared2d(&diff) < (hud_globals->defaults.motion_sensor_range) * (hud_globals->defaults.motion_sensor_range))
				{
					motion_sensor_blip *blip = &cur_sensor->blips[cur_sensor->num_blips_active++];
					real_point2d pt;

					pt.x = -diff.i * cos_yaw + diff.j * sin_yaw;
					pt.y = diff.i * sin_yaw + diff.j * cos_yaw;
					pt.x *= range_inv;
					pt.y *= range_inv;
					pt.x = pt.x * half_width + half_width;
					pt.y = pt.y * half_height + half_height;

					tiny_point2d_set(&blip->pt, &pt);
					motion_sensor_blip_set_type_and_size(user_index, NONE, blip);
				}
			}
		}

		tracked_count = sensor_data->m_non_player_count + sensor_data->m_player_count;

		for (unit_entry_index = 0; unit_entry_index < tracked_count && cur_sensor->num_blips_active < MAX_BLIPS_ON_SCREEN; unit_entry_index++)
		{
			long object_index = sensor_data->m_tracked_indices[unit_entry_index];
			object_datum *object = object_try_and_get(object_index);

			if (object != NULL && should_draw_object(object_index))
			{
				real_vector3d diff;

				vector_from_points3d(&camera_position, &object->object.bounding_sphere_center, &diff);
				diff.k = 0.0f;

				if (magnitude_squared3d(&diff) < (hud_globals->defaults.motion_sensor_range) * (hud_globals->defaults.motion_sensor_range))
				{
					motion_sensor_blip *blip = &cur_sensor->blips[cur_sensor->num_blips_active++];
					real_point2d pt;

					pt.x = -diff.i * cos_yaw + diff.j * sin_yaw;
					pt.y = diff.i * sin_yaw + diff.j * cos_yaw;
					pt.x *= range_inv;
					pt.y *= range_inv;
					pt.x = pt.x * half_width + half_width;
					pt.y = pt.y * half_height + half_height;

					tiny_point2d_set(&blip->pt, &pt);
					motion_sensor_blip_set_type_and_size(user_index, object_index, blip);
				}
			}
		}
	}
}

static void render_motion_sensor(
	long user_index,
	bool in_multiplayer,
	point2d const *pt)
{
	short perspective = (short)director_get_perspective(user_index);
	real_point2d corner;

	corner.x = (real)(pt->x + render.camera.viewport_bounds.x0);
	corner.y = (real)(pt->y + render.camera.viewport_bounds.y0);

	if (perspective != _director_perspective_neutral && perspective != _director_perspective_scripted)
	{
		motion_sensor_player_datum *sensor_player = get_motion_sensor_data(user_index);
		long history_index;

		blip_begin(0, &corner, in_multiplayer, user_index);

		for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
		{
			long blip_index;
			long index = (motion_sensor_globals->sensor_active_index + history_index) % MAX_SENSOR_HISTORY;
			motion_sensor_datum *sensor = &sensor_player->sensor_data[index];
			real radius = ((real)(MAX_SENSOR_HISTORY - history_index)) / (real)MAX_SENSOR_HISTORY;
			real fade = radius * radius;

			radius = (real)(pow(1.0f - radius, 3.5f) * 7.0f + 1.0f);

			for (blip_index = 0; blip_index < sensor->num_blips_active; blip_index++)
			{
				motion_sensor_blip *blip = &sensor->blips[blip_index];

				if (blip->type != _blip_type_none)
				{
					real_point2d blip_position;

					tiny_point2d_get(&blip->pt, &blip_position);
					render_blip(blip->size, blip->type, &blip_position, fade, radius);
				}
			}
		}

		rasterizer_hud_motion_sensor_blip_end(&corner, sweep_theta);
	}
}

static void tiny_point2d_get(
	tiny_point2d *tiny_position,
	real_point2d *position)
{
	position->x = (real)tiny_position->x;
	position->y = (real)tiny_position->y;
}

static void blip_begin(
	short num_blips,
	real_point2d const *reference,
	bool in_multiplayer,
	long user_index)
{
	rasterizer_hud_motion_sensor_blip_begin();
}

bool motion_sensor_slow_moving_boardable_enemy_vehicles_nearby(
	long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	bool result = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *player_unit = unit_get(player->unit_index);
			motion_sensor_player_datum *sensor = get_motion_sensor_data(user_index);
			real_point3d player_origin;
			long entry_index;

			object_get_origin(player->unit_index, &player_origin);

			for (entry_index = 0; entry_index < sensor->m_non_player_count; entry_index++)
			{
				long object_index = sensor->m_tracked_indices[sensor->m_player_count + entry_index];

				if (object_index != NONE)
				{
					unit_datum *target = unit_try_and_get(object_index);

					if (target != NULL &&
						TEST_BIT(_object_mask_vehicle, target->object.object_identifier.get_type()) &&
						blip_type_get(user_index, object_index) == _blip_type_vehicle_enemy)
					{
						real max_dist_sq = 16.0f;
						real_point3d target_origin;

						object_get_origin(object_index, &target_origin);

						if (distance_squared3d(&player_origin, &target_origin) < max_dist_sq)
						{
							real maximum_speed = 1.5f;
							real_vector3d velocity;

							object_get_velocities(object_index, &velocity, NULL);
							real speed = magnitude3d(&velocity);

							if (speed < maximum_speed)
							{
								real cosine_angle = cos(k_degrees_to_radians * 30.0f);
								real_vector3d to_target;

								vector_from_points3d(&player_unit->object.bounding_sphere_center, &target->object.bounding_sphere_center, &to_target);
								normalize3d(&to_target);

								if (dot_product3d(&to_target, &player_unit->object.forward) < cosine_angle)
								{
									unit_definition *definition = unit_definition_get(target->definition_index);
									long seat_count = definition->unit.seats.count;
									long seat_index;

									for (seat_index = 0; seat_index < seat_count; seat_index++)
									{
										unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, seat_index, unit_seat);

										if (seat->flags.test(_unit_seat_boarding_bit))
										{
											result = true;
											break;
										}
									}

									if (result)
									{
										break;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	return result;
}

static char blip_type_get(
	long user_index,
	long object_index)
{
	char blip_type = _blip_type_none;
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long team_index = player->configuration.team_index;

		if (object_index == NONE)
		{
			blip_type = _blip_type_custom;
		}
		else if (object_index == player->unit_index)
		{
			blip_type = _blip_type_self;
		}
		else
		{
			object_datum *object = object_get(object_index);

			if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
			{
				unit_datum *unit = (unit_datum *)object;

				if (TEST_BIT(_object_mask_vehicle, unit->object.object_identifier.get_type()))
				{
					if (unit->unit.actor_index != NONE && game_team_is_enemy(unit->unit.team_index, team_index))
					{
						blip_type = _blip_type_vehicle_enemy;
					}
					else if (unit->unit.weapon_control_unit_index != NONE)
					{
						unit_datum *gunner = unit_get(unit->unit.weapon_control_unit_index);

						if (game_team_is_enemy(gunner->unit.team_index, team_index))
						{
							blip_type = _blip_type_vehicle_enemy;
						}
						else
						{
							blip_type = _blip_type_vehicle_friend;
						}
					}
					else if (unit->unit.motion_control_unit_index != NONE)
					{
						unit_datum *driver = unit_get(unit->unit.motion_control_unit_index);

						if (game_team_is_enemy(driver->unit.team_index, team_index))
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
						struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
						match_assert(THIS_FILE, 451, unit_definition);

						blip_type = _blip_type_vehicle_friend;

						if (unit_definition->unit.seats.count > 1)
						{
							unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, 0, unit_seat);

							if (seat->label == _string_id_c_dropship)
							{
								blip_type = _blip_type_vehicle_enemy;
							}
						}
					}
				}
				else
				{
					if (game_team_is_enemy(unit->unit.team_index, team_index))
					{
						blip_type = _blip_type_enemy;
					}
					else
					{
						blip_type = _blip_type_friend;
					}

					if (game_is_multiplayer() &&
						unit->unit.player_index != NONE &&
						voice_player_is_talking(DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index)))
					{
						if (blip_type == _blip_type_enemy)
						{
							blip_type = _blip_type_enemy_talking;
						}
						else
						{
							blip_type = _blip_type_friend_talking;
						}
					}
				}
			}
			else if (TEST_BIT(_object_mask_creature, object->object.object_identifier.get_type()))
			{
				creature_datum *creature = (creature_datum *)object;

				if (game_team_is_enemy(creature->creature.team_index, team_index))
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
