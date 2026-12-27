#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/character_physics_definitions.h"
#include "physics/havok.h"
#include "physics/havok_constants.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/biped_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_spawning.cpp"

/* ---------- types */

class hkShape;

/* ---------- prototypes */

void build_scenario_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
void build_dynamic_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
void build_object_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
static void build_player_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection);
void game_engine_add_spawn_influencer_proxy(s_spawn_influencer_proxy_collection *collection, real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name);

/* ---------- globals */

string_id k_dynamic_spawn_zone_names[k_number_of_dynamic_spawn_zones] =
{
	_string_id_enemy,
	_string_id_friend,
	_string_id_enemy_vehicle,
	_string_id_friendly_vehicle,
	_string_id_empty_vehicle,
	_string_id_oddball_inclusion,
	_string_id_oddball_exclusion,
	_string_id_hill_inclusion,
	_string_id_hill_exclusion,
	_string_id_last_race_flag,
	_string_id_dead_ally,
	_string_id_controlled_territory
};

s_spawn_zone_globals spawn_zone_globals;
bool debug_spawn_zones;
wchar_t debug_spawn_player_name[32];
bool debug_spawn_player_initial;

/* ---------- code */

void build_dynamic_spawn_zone(real_point3d const *point, long dynamic_spawn_zone_index, s_spawn_influencer_proxy_collection *collection);

void game_engine_debug_spawning(char const *player_name, bool initial)
{
	if (player_name)
	{
		ascii_string_to_wchar_string(player_name, debug_spawn_player_name, NUMBEROF(debug_spawn_player_name));
	}

	debug_spawn_player_initial = initial;
}

void game_engine_populate_spawn_influencer_proxy_collection(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	match_assert(THIS_FILE, 929, collection);

	collection->count = 0;

	if (game_engine_running())
	{
		build_scenario_spawn_zones(player_index, collection);
		build_dynamic_spawn_zones(player_index, collection);
	}
}

void build_dynamic_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	build_object_spawn_zones(player_index, collection);
	build_player_spawn_zones(player_index, collection);
	current_game_engine()->build_starting_location_influencers(player_index, collection);
}

static void build_player_spawn_zones(long player_index, s_spawn_influencer_proxy_collection *collection)
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_datum *other_player = player_iterator.get_datum();

		if (other_player->unit_index != NONE && player_iterator.get_index() != player_index)
		{
			unit_datum *unit = unit_get(other_player->unit_index);

			if (!unit->object.damage_flags.test(_object_dead_bit))
			{
				if (other_player->configuration.team_index == player->configuration.team_index)
				{
					build_dynamic_spawn_zone(&unit->object.bounding_sphere_center, _dynamic_spawn_zone_friend, collection);
				}
				else
				{
					build_dynamic_spawn_zone(&unit->object.bounding_sphere_center, _dynamic_spawn_zone_enemy, collection);
				}
			}
		}
		else if (!game_engine_has_teams() || !game_engine_team_is_enemy(player->configuration.team_index, other_player->configuration.team_index))
		{
			long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());
			s_player_waypoint_data *waypoint = &game_engine_globals->player_waypoint_data[absolute_index];

			if (waypoint->last_living_location_valid && waypoint->total_time_to_respawn_in_ticks)
			{
				build_dynamic_spawn_zone(&waypoint->last_living_location, _dynamic_spawn_zone_dead_ally, collection);
			}
		}
	}
}

void game_engine_add_spawn_influencer_proxy(s_spawn_influencer_proxy_collection *collection, real_point3d const *point, real inner_radius, real outer_radius, real upper_height, real lower_height, real weight, string_id name)
{
	if (collection->count < k_maximum_spawn_influencer_proxies)
	{
		s_spawn_influencer_proxy *proxy = &collection->proxies[collection->count];

		collection->count++;
		proxy->position = *point;
		proxy->inner_radius = inner_radius;
		proxy->outer_radius = outer_radius;
		proxy->upper_height = upper_height;
		proxy->lower_height = lower_height;
		proxy->weight = weight;
		proxy->name = name;
	}
	else
	{
		static long warning_countdown = 0;

		if (--warning_countdown < 0)
		{
			error(_error_silent, "WARNING: game_engine_add_spawn_influencer_proxy ran out of influencer proxies!");
			warning_countdown = 100;
		}
	}
}
