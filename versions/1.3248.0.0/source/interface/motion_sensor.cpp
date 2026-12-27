#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\motion_sensor.cpp"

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

motion_sensor_player_datum *get_motion_sensor_data(long user_index);
void motion_sensor_blip_set_type_and_size(long user_index, long object_index, motion_sensor_blip *blip);
char blip_type_get(long user_index, long object_index);
void render_motion_sensor(long user_index, bool in_multiplayer, point2d const *pt);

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

void motion_sensor_player_datum::verify()
{
	for (long entry_index = 0; entry_index < m_player_count + m_non_player_count; entry_index++)
	{
		match_assert(THIS_FILE, 119, m_tracked_indices[entry_index]!=0 && m_tracked_indices[entry_index]!=NONE);
	}
}

void motion_sensor_blip_set_type_and_size(
	long user_index,
	long object_index,
	motion_sensor_blip *blip)
{
	match_assert(THIS_FILE, 540, blip);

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
			match_assert(THIS_FILE, 558, unit_definition);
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
			match_assert(THIS_FILE, 581, creature_definition);
			short blip_size_type = creature_definition->creature.blip_type;

			blip_size_type = (short)PIN(blip_size_type, 0, NUMBER_OF_HUD_BLIP_TYPES);
			blip->size = (char)blip_size_type;
		}
	}
}

void motion_sensor_draw_screen(
	long user_index,
	bool in_multiplayer, /* on a split screen */
	point2d const *pt)
{
	match_assert(THIS_FILE, 710, pt);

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

	match_assert(THIS_FILE, 723, user_index>=0 && user_index<k_number_of_users);

	motion_sensor_globals->update_timer = 0;

	sensor = get_motion_sensor_data(user_index);
	sensor->m_non_player_count = 0;
	sensor->m_player_count = 0;

	for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
	{
		sensor->sensor_data[history_index].num_blips_active = 0;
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

motion_sensor_player_datum *get_motion_sensor_data(
	long user_index)
{
	match_assert(THIS_FILE, 279, motion_sensor_globals);
	match_assert(THIS_FILE, 280, user_index>=0 && user_index<k_number_of_users);

	return &motion_sensor_globals->motion_sensors[user_index];
}

void motion_sensor_initialize(
	void)
{
	motion_sensor_globals = (motion_sensor_globals_definition *)game_state_malloc("motion sensor (radar)", "sensor data", sizeof(motion_sensor_globals_definition));
	match_assert(THIS_FILE, 304, motion_sensor_globals);
}

void render_motion_sensor(
	long user_index,
	bool in_multiplayer,
	point2d const *pt);

char blip_type_get(
	long user_index,
	long object_index);
