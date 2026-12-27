/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_king.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_king.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\game_engine_king.cpp"

/* ---------- types */

struct s_rendered_geometry;

class c_king_engine :
	public c_game_engine
{
public:
	virtual bool initialize_for_new_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_activated(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual void score_header_string(c_static_wchar_string<512> *text) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

static long find_next_hill(long current_hill_index);
static void king_engine_handle_hill_messages(long old_players_in_hill, long new_players_in_hill);
static word teams_in_hill_from_players_in_hill(word players_in_hill);
static void render_dynamic_quad_initialize(void);
static void bezier_curve_interpolate(real_point3d const *control_points, real t, real_point3d *result);
void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
static void get_hill_color(long player_index, real_rgb_color *color);
void king_hill_transparent_render_proc(byte *data);
static void king_engine_update_scoring(void);

/* ---------- globals */

s_king_globals *king_globals;
c_king_engine internal_king_engine;
c_game_engine *king_engine = &internal_king_engine;

static short king_hill_count;
static short king_hill_indices[k_maximum_hills];

/* ---------- code */

bool c_king_engine::initialize_for_new_map() const
{
	scenario *scenario = global_scenario_get();
	short netpoint_index;

	king_globals = &game_engine_globals->king_globals;
	csmemset(king_globals, 0, sizeof(s_king_globals));
	king_hill_count = 0;

	for (netpoint_index = 0; netpoint_index < scenario->netgame_flags.count; netpoint_index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netpoint_index, scenario_netpoint);
		bool already_in_list = false;
		short index;

		if (netpoint->type < _netpoint_type_hill_first || netpoint->type > _netpoint_type_hill_last)
		{
			continue;
		}

		for (index = 0; index < king_hill_count; index++)
		{
			if (king_hill_indices[index] == netpoint->type - _netpoint_type_hill_first)
			{
				already_in_list = true;
				break;
			}
		}

		if (already_in_list)
		{
			continue;
		}

		king_hill_indices[king_hill_count] = netpoint->type - _netpoint_type_hill_first;
		king_hill_count++;
	}

	render_dynamic_quad_initialize();

	return true;
}

void c_king_engine::game_starting() const
{
}

bool c_king_engine::initialize_for_new_round() const
{
	king_globals->hill_index = 0;
	king_globals->hill_timer = game_seconds_integer_to_ticks(current_game_variant()->game_engine_variant.king.hill_move_time);
	king_globals->hill.initialize(king_globals->hill_index);

	return true;
}

void c_king_engine::render(long player_index) const
{
	if (king_globals->hill.valid())
	{
		king_globals->hill.render();
	}
}

void c_king_engine::player_activated(long player_index) const
{
	s_game_engine_event_data event_data;

	game_engine_initialize_event(_game_engine_event_type_king, _game_engine_king_event_game_start, &event_data);
	event_data.audience_player_index = player_index;
	game_engine_send_event(&event_data);
}

void c_king_engine::player_update(long player_index) const
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE && !game_is_finished() && !game_is_predicted())
	{
		if (king_globals->hill.player_in_hill(player_index))
		{
			/* an original bug: the short has no limit; it turns negative after 32767 ticks and the hill traits stop working */
			player->multiplayer.king_player_info.ticks_on_hill++;
		}
		else
		{
			player->multiplayer.king_player_info.ticks_on_hill = 0;
		}
	}
	else
	{
		player->multiplayer.king_player_info.ticks_on_hill = 0;
	}
}

void c_king_engine::update() const
{
	if (!game_is_finished() && !game_is_predicted())
	{
		word new_players_in_hill = 0;

		{
			c_player_with_unit_iterator player_iterator;

			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0)
				{
					SET_BIT(new_players_in_hill, DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), true);
				}
			}
		}

		if (new_players_in_hill != king_globals->players_in_hill)
		{
			king_engine_handle_hill_messages(king_globals->players_in_hill, new_players_in_hill);
			king_globals->players_in_hill = new_players_in_hill;
			simulation_action_game_engine_globals_update(FLAG(_simulation_king_update_players_in_hill_bit));
		}

		king_engine_update_scoring();

		if (current_game_variant()->game_engine_variant.king.hill_move_time != 0)
		{
			king_globals->hill_timer--;
			if (king_globals->hill_timer <= 0)
			{
				king_globals->hill_timer = game_seconds_integer_to_ticks(current_game_variant()->game_engine_variant.king.hill_move_time);

				while (true)
				{
					long next_hill_index = find_next_hill(king_globals->hill_index);

					if (next_hill_index == NONE)
					{
						break;
					}

					king_globals->hill.initialize(next_hill_index);
					if (king_globals->hill.valid())
					{
						if (king_globals->hill_index != next_hill_index)
						{
							s_game_engine_event_data event_data;

							game_engine_initialize_event(_game_engine_event_type_king, _game_engine_king_event_hill_move, &event_data);
							game_engine_send_event(&event_data);
							king_globals->hill_index = next_hill_index;
						}

						break;
					}

					if (next_hill_index != NONE)
					{
						error(_error_silent, "failed to find hill #%d most likely bad point placement", king_globals->hill_index);
					}
				}

				simulation_action_game_engine_globals_update(FLAG(_simulation_king_update_hill_index_bit));
			}
		}
	}

	king_globals->hill.update();
}

static long find_next_hill(long current_hill_index)
{
	long next_hill = NONE;
	short random_index = _random_range(get_random_seed_address(), "king-next-hill", THIS_FILE, 134, 0, king_hill_count);

	for (short index = 0; index < king_hill_count; index++)
	{
		short hill_index = (index + random_index) % king_hill_count;

		if (current_hill_index != king_hill_indices[hill_index])
		{
			next_hill = king_hill_indices[hill_index];
			break;
		}
	}

	return next_hill;
}

static void king_engine_handle_hill_messages(long old_players_in_hill, long new_players_in_hill)
{
	word old_teams_in_hill = teams_in_hill_from_players_in_hill((word)old_players_in_hill);
	word new_teams_in_hill = teams_in_hill_from_players_in_hill((word)new_players_in_hill);

	if (old_teams_in_hill != new_teams_in_hill)
	{
		if (new_teams_in_hill != 0 && (new_teams_in_hill & (new_teams_in_hill - 1)) == 0)
		{
			long player_in_hill_index = NONE;
			c_player_with_unit_iterator player_iterator;
			s_game_engine_event_data event_data;

			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0 &&
					player_iterator.get_datum()->configuration.team_index != NONE &&
					TEST_BIT(new_teams_in_hill, player_iterator.get_datum()->configuration.team_index))
				{
					player_in_hill_index = player_iterator.get_index();
					break;
				}
			}

			game_engine_initialize_event(_game_engine_event_type_king, game_engine_has_teams() ? _game_engine_king_event_hill_controlled_team : _game_engine_king_event_hill_controlled, &event_data);
			if (player_in_hill_index != NONE)
			{
				game_engine_set_event_cause_player_and_team(player_in_hill_index, &event_data);
			}
			game_engine_send_event(&event_data);
		}

		if (new_teams_in_hill != 0 && (new_teams_in_hill & (new_teams_in_hill - 1)) != 0 &&
			old_teams_in_hill != 0 && (old_teams_in_hill & (old_teams_in_hill - 1)) == 0)
		{
			word contesting_teams = new_teams_in_hill ^ old_teams_in_hill;

			if (contesting_teams != 0)
			{
				long player_in_hill_index = NONE;
				c_player_with_unit_iterator player_iterator;
				s_game_engine_event_data event_data;

				player_iterator.begin();
				while (player_iterator.next())
				{
					if (player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0 &&
						player_iterator.get_datum()->configuration.team_index != NONE &&
						TEST_BIT(contesting_teams, player_iterator.get_datum()->configuration.team_index))
					{
						player_in_hill_index = player_iterator.get_index();
						break;
					}
				}

				game_engine_initialize_event(_game_engine_event_type_king, game_engine_has_teams() ? _game_engine_king_event_hill_contested_team : _game_engine_king_event_hill_contested, &event_data);
				if (player_in_hill_index != NONE)
				{
					game_engine_set_event_cause_player_and_team(player_in_hill_index, &event_data);
				}
				game_engine_send_event(&event_data);
			}
		}
	}
}

static word teams_in_hill_from_players_in_hill(word players_in_hill)
{
	word teams_in_hill = 0;

	for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
	{
		if (TEST_BIT(players_in_hill, player_absolute_index))
		{
			player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

			if (player && player->configuration.team_index != NONE)
			{
				SET_BIT(teams_in_hill, player->configuration.team_index, true);
			}
		}
	}

	return teams_in_hill;
}

void c_king_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);

	king_globals->hill.render_nav_points(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				player_datum *other_player = iterator.get_datum();
				s_waypoint_arrow_draw_data arrow_data;

				if (iterator.get_index() != player_index &&
					!game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index) &&
					game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
				{
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}
}

void c_king_engine::score_header_string(c_static_wchar_string<512> *text) const
{
	game_engine_get_universal_string(_string_id_mp_time, text);
}

static void render_dynamic_quad_initialize(void)
{
	for (long color_index = 0; color_index < k_dynamic_quad_color_count; color_index++)
	{
		king_globals->dynamic_quad_colors[color_index] = *global_real_rgb_white;
	}
}

bool c_king_engine::test_trait(long player_index, long trait) const
{
	player_datum *player = player_get(player_index);
	bool result = false;

	if (player->multiplayer.king_player_info.ticks_on_hill > 0)
	{
		if (trait == _game_trait_extra_damage)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.king.flags, _king_variant_extra_damage_on_hill_bit);
		}
		if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.king.flags, _king_variant_damage_resistant_on_hill_bit);
		}
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.king.flags, _king_variant_invisible_on_hill_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

void c_king_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (player_get(dead_player_index)->multiplayer.king_player_info.ticks_on_hill > 0 && !friendly_fire &&
		killing_player_index != NONE && killing_player_index != dead_player_index)
	{
		game_engine_adjust_player_results_statistic(killing_player_index, game_engine_has_teams(), _game_results_statistic_king_kills_to_hill, 1);
	}

	if (killing_player_index != NONE && !friendly_fire && killing_player_index != dead_player_index &&
		player_get(killing_player_index)->multiplayer.king_player_info.ticks_on_hill > 0)
	{
		game_engine_adjust_player_results_statistic(killing_player_index, game_engine_has_teams(), _game_results_statistic_king_kills_from_hill, 1);
	}
}

void c_king_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	king_globals->hill.build_starting_location_influencers(player_index, influencers);
}

long c_king_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_king_engine_globals;
}

void c_king_engine::promote_to_simulation_authority() const
{
}

void c_king_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_king_engine_state_data *king_state_data = (s_king_engine_state_data *)state_data;

	match_assert(THIS_FILE, 603, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 604, state_data);

	csmemset(king_state_data, 0, sizeof(struct s_king_engine_state_data));
	build_global_baseline(&king_state_data->global_state);
}

void c_king_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_king_engine_state_data *king_state_data = (s_king_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 623, update_mask);
	match_assert(THIS_FILE, 624, *update_mask!=0);
	match_assert(THIS_FILE, 625, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 626, state_data);

	{
		unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);
		if (global_update_mask)
		{
			build_global_update(global_update_mask, &actual_update_mask, &king_state_data->global_state);
		}
	}

	if (TEST_BIT(*update_mask, _simulation_king_update_hill_index_bit))
	{
		if (king_state_data->hill_index != king_globals->hill_index)
		{
			king_state_data->hill_index = (short)king_globals->hill_index;
			SET_BIT(actual_update_mask, _simulation_king_update_hill_index_bit, true);
		}
	}

	if (TEST_BIT(*update_mask, _simulation_king_update_players_in_hill_bit))
	{
		if (king_state_data->players_in_hill != king_globals->players_in_hill)
		{
			king_state_data->players_in_hill = king_globals->players_in_hill;
			SET_BIT(actual_update_mask, _simulation_king_update_players_in_hill_bit, true);
		}
	}

	*update_mask = actual_update_mask;
}

bool c_king_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_king_engine_state_data const *king_state_data = (s_king_engine_state_data const *)state_data;
	bool update_success = true;
	unsigned long global_update_mask;
	bool global_success;

	match_assert(THIS_FILE, 670, update_mask!=0);
	match_assert(THIS_FILE, 671, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 672, state_data);

	global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	if (global_update_mask)
	{
		global_success = apply_global_update(global_update_mask, &king_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_king_update_hill_index_bit))
	{
		if (king_globals->hill_index != king_state_data->hill_index)
		{
			king_globals->hill_index = king_state_data->hill_index;
			king_globals->hill.initialize(king_globals->hill_index);
		}
	}

	if (TEST_BIT(update_mask, _simulation_king_update_players_in_hill_bit))
	{
		if (king_globals->players_in_hill != king_state_data->players_in_hill)
		{
			king_globals->players_in_hill = king_state_data->players_in_hill;
		}
	}

	return update_success;
}

void c_king_hill::initialize(long hill_index)
{
	if (hill_index != NONE)
	{
		long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, hill_index + _netpoint_type_hill_first, _netpoint_team_none, 0, k_maximum_hill_netpoints, &m_netpoint_indices[0]);

		/* an original bug: with too few points m_netpoint_count keeps the count of the previous hill,
		   so valid() stays true and the callers do not notice the bad hill */
		if (netpoint_count < 4)
		{
			error(_error_silent, "WARN: not enough hill points found for id %d", hill_index);
		}
		else
		{
			long spline_index;
			long spline_count;

			netpoint_count -= netpoint_count & 1;
			m_netpoint_count = netpoint_count;
			spline_count = netpoint_count / 2;
			for (spline_index = 0; spline_index < spline_count; spline_index++)
			{
				long first_point_index = spline_index * k_maximum_hill_points / spline_count;
				long last_point_index = (spline_index + 1) * k_maximum_hill_points / spline_count;

				m_spline_point_counts[spline_index] = last_point_index - first_point_index;
			}
		}

		if (valid())
		{
			compute_test_shell(hill_index);
		}
	}
	else
	{
		m_netpoint_count = 0;
	}
}

void c_king_hill::get_netpoint_positions(real_point3d positions[])
{
	for (long netpoint_index = 0; netpoint_index < m_netpoint_count; netpoint_index++)
	{
		scenario_netpoint_get_position_and_facing(m_netpoint_indices[netpoint_index], &positions[netpoint_index], NULL);
	}
}

void c_king_hill::get_spline_control_points(real_point3d const positions[], long spline_index, real_point3d *control_points)
{
	long index_0 = 2 * spline_index - 1;
	long index_1 = 2 * spline_index;
	long index_2 = 2 * spline_index + 1;
	long index_3 = 2 * spline_index + 2;

	if (index_0 < 0)
	{
		index_0 += m_netpoint_count;
	}

	if (index_3 >= m_netpoint_count)
	{
		index_3 -= m_netpoint_count;
	}

	real_point3d const *point_0 = &positions[index_0];
	real_point3d const *point_1 = &positions[index_1];
	real_point3d const *point_2 = &positions[index_2];
	real_point3d const *point_3 = &positions[index_3];

	add_vectors3d((real_vector3d const *)point_0, (real_vector3d const *)point_1, (real_vector3d *)control_points);
	scale_vector3d((real_vector3d const *)control_points, 0.5f, (real_vector3d *)control_points);
	control_points[1] = *point_1;
	control_points[2] = *point_2;
	add_vectors3d((real_vector3d const *)point_2, (real_vector3d const *)point_3, (real_vector3d *)&control_points[3]);
	scale_vector3d((real_vector3d const *)&control_points[3], 0.5f, (real_vector3d *)&control_points[3]);
}

void c_king_hill::compute_test_shell(long hill_index)
{
	long spline_count = m_netpoint_count / 2;
	long destination_point_index = 0;
	real_point3d netpoint_positions[k_maximum_hill_netpoints];
	long spline_index;

	get_netpoint_positions(netpoint_positions);
	for (spline_index = 0; spline_index < spline_count; spline_index++)
	{
		long point_count = m_spline_point_counts[spline_index];
		real_point3d curve_control_points[4];
		long point_index;

		get_spline_control_points(netpoint_positions, spline_index, curve_control_points);
		for (point_index = 0; point_index < point_count; point_index++)
		{
			real t = (real)point_index / (real)point_count;
			real_point3d point;

			match_assert(THIS_FILE, 850, destination_point_index<k_maximum_hill_points);

			bezier_curve_interpolate(curve_control_points, t, &point);
			m_points[destination_point_index].x = point.x;
			m_points[destination_point_index].y = point.y;
			destination_point_index++;
		}
	}

	m_perimeter = 0.0f;
	for (long point_index = 0; point_index < k_maximum_hill_points; point_index++)
	{
		long previous_point_index = point_index != 0 ? point_index - 1 : k_maximum_hill_points - 1;

		m_perimeter += distance2d(&m_points[point_index], &m_points[previous_point_index]);
	}

	{
		long netpoint_count = m_netpoint_count;
		long netpoint_index;

		m_center = *global_origin3d;
		for (netpoint_index = 0; netpoint_index < netpoint_count; netpoint_index++)
		{
			m_center.x = m_center.x + netpoint_positions[netpoint_index].x;
			m_center.y = m_center.y + netpoint_positions[netpoint_index].y;
			m_center.z = m_center.z + netpoint_positions[netpoint_index].z;
		}
		scale_vector3d((real_vector3d const *)&m_center, 1.0f / (real)netpoint_count, (real_vector3d *)&m_center);

		m_radius = 0.0f;
		for (netpoint_index = 0; netpoint_index < netpoint_count; netpoint_index++)
		{
			real distance_squared = distance_squared2d((real_point2d const *)&m_center, (real_point2d const *)&netpoint_positions[netpoint_index]);

			m_radius = MAX(m_radius, distance_squared);
		}
		m_radius = sqrt(m_radius);
	}

	{
		long netpoint_count = m_netpoint_count;
		long netpoint_index;

		m_bottom = m_center.z;
		m_top = m_center.z;
		for (netpoint_index = 0; netpoint_index < netpoint_count; netpoint_index++)
		{
			m_bottom = MIN(m_bottom, netpoint_positions[netpoint_index].z);
			m_top = MAX(m_top, netpoint_positions[netpoint_index].z);
		}
	}

	{
		long const maximum_height_netpoints = 8;
		long height_indices[maximum_height_netpoints];
		long height_netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, hill_index + _netpoint_type_hill_first, _netpoint_team_none, 1, maximum_height_netpoints, height_indices);
		long height_netpoint_index;

		for (height_netpoint_index = 0; height_netpoint_index < height_netpoint_count; height_netpoint_index++)
		{
			real_point3d position;

			scenario_netpoint_get_position_and_facing(height_indices[height_netpoint_index], &position, NULL);
			m_bottom = MIN(m_bottom, position.z);
			m_top = MAX(m_top, position.z);
		}
	}

	m_bottom = m_bottom - 0.1f;
	m_top = m_top + 0.8f;
}

static void bezier_curve_interpolate(real_point3d const *control_points, real t, real_point3d *result)
{
	real t_vector[4] = { t * t * t, t * t, t, 1.0f };
	real basis_matrix[4][4] =
	{
		{ -1.0f, 3.0f, -3.0f, 1.0f },
		{ 3.0f, -6.0f, 3.0f, 0.0f },
		{ -3.0f, 3.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f, 0.0f }
	};
	real weights[4];
	long i;

	for (i = 0; i < 4; i++)
	{
		weights[i] = 0.0f;
		for (long j = 0; j < 4; j++)
		{
			weights[i] += t_vector[j] * basis_matrix[i][j];
		}
	}

	*result = *global_origin3d;
	result->x = weights[0] * control_points[0].x + weights[1] * control_points[1].x + weights[2] * control_points[2].x + weights[3] * control_points[3].x;
	result->y = weights[0] * control_points[0].y + weights[1] * control_points[1].y + weights[2] * control_points[2].y + weights[3] * control_points[3].y;
	result->z = weights[0] * control_points[0].z + weights[1] * control_points[1].z + weights[2] * control_points[2].z + weights[3] * control_points[3].z;
}

void c_king_hill::update()
{
}

void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	c_king_hill *hill = &king_globals->hill;

	if (hill->valid())
	{
		real_rgb_color color;

		get_hill_color(player_index_from_user_index(render.user_index), &color);
		game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, user_data, geometry, &hill->m_points[0], k_maximum_hill_points, &hill->m_center, hill->m_radius, hill->m_perimeter, &color, 0.8f);
	}
}

static void get_hill_color(long player_index, real_rgb_color *color)
{
	match_assert(THIS_FILE, 997, color);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		bool friendlies_in_hill = false;
		bool enemies_in_hill = false;
		long player_in_hill = NONE;
		c_player_with_unit_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());

			if (TEST_BIT(king_globals->players_in_hill, player_absolute_index))
			{
				if (player_iterator.get_datum()->configuration.team_index == player->configuration.team_index)
				{
					friendlies_in_hill = true;
					player_in_hill = player_iterator.get_index();
				}
				else
				{
					enemies_in_hill = true;
					player_in_hill = player_iterator.get_index();
				}
			}
		}

		if (friendlies_in_hill && enemies_in_hill)
		{
			*color = *global_real_rgb_grey;
		}
		else if (enemies_in_hill || friendlies_in_hill)
		{
			match_assert(THIS_FILE, 1034, player_in_hill!=NONE);

			if (game_engine_has_teams())
			{
				player_datum *hill_player = player_get(player_in_hill);

				game_engine_get_team_color(hill_player->configuration.team_index, color);
			}
			else
			{
				*color = *default_hud_color(render.user_index);
			}
		}
		else
		{
			*color = *global_real_rgb_grey;
		}
	}
	else
	{
		*color = *default_hud_color(render.user_index);
	}
}

void king_hill_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, king_hill_opaque_render_proc);
}

void c_king_hill::render()
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1110, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1111, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

	render_submit_shader_and_part_to_primitive(0, match_assert_return(THIS_FILE, 1112, constants)->hill_shader.index, NONE, 640.0f, widgets_render_build_default, king_hill_opaque_render_proc, king_hill_transparent_render_proc, NONE, NONE, &m_center, NULL);
}

bool c_king_hill::valid()
{
	return m_netpoint_count >= 4 && (m_netpoint_count & 1) == 0;
}

void c_king_hill::render_nav_points(long user_index)
{
	if (valid())
	{
		real alpha = 1.0f;
		long player_index = player_index_from_user_index(user_index);
		real_rgb_color color;
		s_waypoint_arrow_draw_data arrow_data;

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				real_point3d position;

				object_get_origin(player->unit_index, &position);
				real distance = distance2d((real_point2d const *)&position, (real_point2d const *)&m_center);
				distance = distance / m_radius - 1.0f;
				alpha = PIN(distance, 0.0f, 1.0f);
			}
		}

		get_hill_color(player_index_from_user_index(user_index), &color);

		arrow_data.force_full_alpha = true;
		arrow_data.draw_border = false;
		arrow_data.arrow_index = 1;
		arrow_data.position = m_center;
		arrow_data.height_offset = 0.0f;
		arrow_data.distance_height_offset_cap = 0.1f;
		arrow_data.screen_y_offset = 0.0f;
		arrow_data.object_index = NONE;
		arrow_data.primary_color = color;
		arrow_data.secondary_color = color;
		arrow_data.alpha = alpha;
		arrow_data.theta = 1.0f;
		arrow_data.icon_count = 1;
		arrow_data.icons[0].waypoint_index = _waypoint_icon_hill;
		arrow_data.icons[0].primary_color = color;
		arrow_data.icons[0].secondary_color = color;
		arrow_data.icons[0].theta = 1.0f;
		arrow_data.icons[0].player_index = NONE;
		draw_waypoint_group(&arrow_data);
	}
}

bool c_king_hill::player_in_hill(long player_index)
{
	bool inside = false;

	if (player_index != NONE && valid())
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			real_point3d position;

			object_get_origin(player->unit_index, &position);
			if (position.z >= m_bottom && position.z <= m_top &&
				distance_squared2d((real_point2d const *)&position, (real_point2d const *)&m_center) < SQR(m_radius))
			{
				long crossing_count = 0;
				real_point2d test_position;

				test_position.x = position.x;
				test_position.y = position.y;
				for (long point_index = 0; point_index < k_maximum_hill_points; point_index++)
				{
					real ua;
					real ub;
					real_point2d *point1;
					long last_index = point_index != 0 ? point_index - 1 : k_maximum_hill_points - 1;
					real_point2d *point0 = &m_points[last_index];
					real denom;

					point1 = &m_points[point_index];
					denom = -(point1->y - point0->y) * 100.0f;

					if (fabs(denom) > 0.0001f)
					{
						ua = ((point0->y - test_position.y) * 100.0f) / denom;
						ub = ((point0->y - test_position.y) * (point1->x - point0->x) - (point0->x - test_position.x) * (point1->y - point0->y)) / denom;

						if (ua >= 0.0f && ua < 1.0f && ub >= 0.0f && ub < 1.0f)
						{
							crossing_count++;
						}
					}
				}

				inside = crossing_count & 1;
			}
		}
	}

	return inside;
}

void c_king_hill::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers)
{
	if (valid())
	{
		build_dynamic_spawn_zone(&m_center, _dynamic_spawn_zone_hill_exclusion, influencers);
		build_dynamic_spawn_zone(&m_center, _dynamic_spawn_zone_hill_inclusion, influencers);
	}
}

void game_engine_king_set_hill(long hill_index)
{
	if (current_game_engine() && game_engine_globals->game_engine_index == _game_engine_type_king)
	{
		if (hill_index >= 0 && hill_index < king_hill_count)
		{
			long old_hill_index = king_globals->hill_index;

			king_globals->hill_index = hill_index;
			king_globals->hill.initialize(king_globals->hill_index);
			if (!king_globals->hill.valid())
			{
				error(_error_silent, "warning - hill index %d is invalid, reverting...", king_globals->hill_index);
				king_globals->hill_index = old_hill_index;
				king_globals->hill.initialize(king_globals->hill_index);
			}
		}
		else
		{
			error(_error_silent, "index must be >=0 and <%d\n", king_hill_count);
		}
	}
}

static void king_engine_update_scoring(void)
{
	bool hill_uncontested = true;
	long players_in_hill = 0;
	long teams_in_hill = 0;

	match_assert(THIS_FILE, 1338, !game_is_predicted());

	{
		c_player_with_unit_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			if (player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0)
			{
				SET_BIT(players_in_hill, player_iterator.get_index() & 0xff, true);
				if (game_engine_has_teams() && player_iterator.get_datum()->configuration.team_index != NONE)
				{
					SET_BIT(teams_in_hill, player_iterator.get_datum()->configuration.team_index, true);
				}
			}
		}
	}

	if (TEST_BIT(current_game_variant()->game_engine_variant.king.flags, _king_variant_uncontested_hill_bit))
	{
		if (game_engine_has_teams())
		{
			hill_uncontested = teams_in_hill != 0 && ((teams_in_hill - 1) & teams_in_hill) == 0;
		}
		else
		{
			hill_uncontested = players_in_hill != 0 && ((players_in_hill - 1) & players_in_hill) == 0;
		}
	}

	if (hill_uncontested && game_engine_in_round())
	{
		if (game_engine_has_teams())
		{
			long team_index;
			c_player_with_unit_iterator teammate_iterator;

			for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				if (TEST_BIT(teams_in_hill, team_index))
				{
					king_globals->team_ticks_in_hill[team_index]++;
				}
				else
				{
					king_globals->team_ticks_in_hill[team_index] = 0;
				}
			}

			for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				long scoring_player_index = NONE;

				if (TEST_BIT(teams_in_hill, team_index) && king_globals->team_ticks_in_hill[team_index] % game_tick_rate() == 0)
				{
					teammate_iterator.begin();
					while (teammate_iterator.next())
					{
						if (teammate_iterator.get_datum()->configuration.team_index == team_index && teammate_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0)
						{
							bool score_this_player = true;

							if (!TEST_BIT(current_game_variant()->game_engine_variant.king.flags, _king_variant_team_time_multiplier_bit))
							{
								c_player_with_unit_iterator other_player_iterator;

								other_player_iterator.begin();
								while (other_player_iterator.next())
								{
									if (other_player_iterator.get_index() != teammate_iterator.get_index() &&
										other_player_iterator.get_datum()->configuration.team_index == teammate_iterator.get_datum()->configuration.team_index &&
										other_player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0)
									{
										if (other_player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill > teammate_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill ||
											other_player_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill == teammate_iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill &&
											(teammate_iterator.get_index() & 0xff) < (other_player_iterator.get_index() & 0xff))
										{
											score_this_player = false;
										}
									}
								}
							}

							if (score_this_player)
							{
								long old_score = player_get_composite_score(teammate_iterator.get_index());
								game_engine_adjust_player_score(teammate_iterator.get_index(), 1);
								long new_score = player_get_composite_score(teammate_iterator.get_index());

								scoring_player_index = teammate_iterator.get_index();
								if (old_score != new_score)
								{
									game_engine_handle_time_messages(teammate_iterator.get_index(), new_score);
								}
							}
						}
					}
				}

				if (scoring_player_index != NONE)
				{
					player_get(scoring_player_index)->multiplayer.king_player_info.ticks_on_hill = 1;
				}
			}
		}
		else
		{
			c_player_with_unit_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				if (iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill != 0 &&
					iterator.get_datum()->multiplayer.king_player_info.ticks_on_hill % game_tick_rate() == 0)
				{
					long old_score = player_get_composite_score(iterator.get_index());
					game_results_insert_carry_event(iterator.get_index(), _game_results_event_carry_type_koth, NONE);
					game_engine_adjust_player_score(iterator.get_index(), 1);
					long new_score = player_get_composite_score(iterator.get_index());

					if (old_score != new_score)
					{
						game_engine_handle_time_messages(iterator.get_index(), new_score);
					}
				}
			}
		}
	}
}
