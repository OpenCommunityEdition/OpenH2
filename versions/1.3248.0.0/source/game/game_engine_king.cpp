#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_king.cpp"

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

word teams_in_hill_from_players_in_hill(word players_in_hill);
void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void get_hill_color(long player_index, real_rgb_color *color);
void king_engine_update_scoring(void);

/* ---------- globals */

s_king_globals *king_globals;
c_king_engine internal_king_engine;
c_game_engine *king_engine = &internal_king_engine;

static short king_hill_count;
static short king_hill_indices[k_maximum_hills];

/* ---------- code */


void c_king_engine::player_activated(long player_index) const
{
	s_game_engine_event_data event_data;

	game_engine_initialize_event(_game_engine_event_type_king, _game_engine_king_event_game_start, &event_data);
	event_data.audience_player_index = player_index;
	game_engine_send_event(&event_data);
}

word teams_in_hill_from_players_in_hill(word players_in_hill)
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

void c_king_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	king_globals->hill.build_starting_location_influencers(player_index, influencers);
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

void get_hill_color(long player_index, real_rgb_color *color)
{
	match_assert(THIS_FILE, 1045, color);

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
			match_assert(THIS_FILE, 1082, player_in_hill!=NONE);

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

void king_engine_update_scoring(void)
{
	bool hill_uncontested = true;
	long players_in_hill = 0;
	long teams_in_hill = 0;

	match_assert(THIS_FILE, 1386, !game_is_predicted());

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

#pragma push_macro("memset")
#undef memset

void c_king_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_king_engine_state_data *king_state_data = (s_king_engine_state_data *)state_data;

	match_assert(THIS_FILE, 700, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 701, state_data);

	memset(king_state_data, 0, sizeof(struct s_king_engine_state_data));
	c_game_engine::build_global_baseline(&king_state_data->global_state);
}

#pragma pop_macro("memset")

void c_king_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_king_engine_state_data *king_state_data = (s_king_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 720, update_mask);
	match_assert(THIS_FILE, 721, *update_mask!=0);
	match_assert(THIS_FILE, 722, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 723, state_data);

	{
		unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);
		if (global_update_mask)
		{
			c_game_engine::build_global_update(global_update_mask, &actual_update_mask, &king_state_data->global_state);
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

	match_assert(THIS_FILE, 767, update_mask!=0);
	match_assert(THIS_FILE, 768, state_data_size==sizeof(struct s_king_engine_state_data));
	match_assert(THIS_FILE, 769, state_data);

	global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	if (global_update_mask)
	{
		global_success = c_game_engine::apply_global_update(global_update_mask, &king_state_data->global_state);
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

void c_king_engine::game_starting() const
{
}

void c_king_engine::score_header_string(c_static_wchar_string<512> *text) const
{
	game_engine_get_universal_string(_string_id_mp_time, text);
}

long c_king_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_king_engine_globals;
}

void c_king_engine::promote_to_simulation_authority() const
{
}

#pragma push_macro("memset")
#undef memset

bool c_king_engine::initialize_for_new_map() const
{
	scenario *scenario = global_scenario_get();
	short netpoint_index;

	king_globals = &game_engine_globals->king_globals;
	memset(king_globals, 0, sizeof(s_king_globals));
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

	return true;
}

#pragma pop_macro("memset")
