/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_oddball.h"
#include "tag_files/string_ids.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_engine_oddball.cpp"

/* ---------- types */

class c_oddball_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_activated(long player_index) const;
	virtual void game_starting() const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void multiplayer_weapon_picked_up(long weapon_index, long unit_index) const;
	virtual void multiplayer_weapon_dropped(long weapon_index, long unit_index) const;
	virtual void score_header_string(c_static_wchar_string<256> *text) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

static void oddball_get_ball_color(long ball_index, real_rgb_color *color);
static void create_the_ball(long ball_index);
static bool find_position_for_ball(long ball_index, real_point3d *position);
static void oddball_update(long ball_index);
static void reset_ball(long ball_index);
static bool player_has_ball(long player_index);
static void oddball_increment_score(long player_index);
static bool oddball_engine_add_ball_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color);
static bool oddball_engine_build_ball_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color);
static bool oddball_away_from_spawn_point(long ball_index);

/* ---------- globals */

s_oddball_globals *oddball_globals;
c_oddball_engine internal_oddball_engine;
c_game_engine *oddball_engine = &internal_oddball_engine;

/* ---------- code */

long c_oddball_engine::get_type() const
{
	return _game_engine_type_oddball;
}

bool c_oddball_engine::initialize_for_new_map() const
{
	oddball_globals = &game_engine_globals->oddball_globals;
	csmemset(oddball_globals, 0, sizeof(s_oddball_globals));
	oddball_globals->ball_spawn_netpoint_indices.set_all(NONE);

	long ball_count = current_game_variant()->game_engine_variant.oddball.ball_count;
	long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, _netpoint_type_oddball_spawn, _netpoint_team_neutral, NONE, k_maximum_oddball_balls, &oddball_globals->ball_spawn_netpoint_indices[0]);
	if (netpoint_count != ball_count)
	{
		error(_error_silent, "###WARN: found %d oddballs for a %d ball game", netpoint_count, ball_count);
	}

	return true;
}

void c_oddball_engine::game_starting() const
{
}

void c_oddball_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

real c_oddball_engine::get_desired_player_speed(long player_index) const
{
	bool has_ball = player_has_ball(player_index);
	real speed = 1.0f;

	match_assert(THIS_FILE, 245, !game_is_predicted());

	if (has_ball)
	{
		switch (current_game_variant()->game_engine_variant.oddball.speed_with_ball)
		{
		default:
			speed = 0.75f;
			break;
		case _oddball_speed_with_ball_normal:
			speed = 1.0f;
			break;
		case _oddball_speed_with_ball_fast:
			speed = 1.25f;
			break;
		}
	}

	return speed;
}

void c_oddball_engine::multiplayer_weapon_register(long weapon_index) const
{
}

void c_oddball_engine::multiplayer_weapon_picked_up(long weapon_index, long unit_index) const
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long ball_index = weapon->weapon.multiplayer_weapon_identifier;

	if (ball_index >= 0 && ball_index < k_maximum_oddball_balls)
	{
		oddball_globals->ball_second_timer[ball_index] = game_tick_rate();

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->unit.player_index != NONE)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_ball_picked_up, &event_data);
				game_engine_set_event_cause_player_and_team(unit->unit.player_index, &event_data);
				game_engine_send_event(&event_data);
			}
		}
	}
}

void c_oddball_engine::multiplayer_weapon_dropped(long weapon_index, long unit_index) const
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long ball_index = weapon->weapon.multiplayer_weapon_identifier;

	if (ball_index >= 0 && ball_index < k_maximum_oddball_balls)
	{
		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->unit.player_index != NONE)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_ball_dropped, &event_data);
				game_engine_set_event_cause_player_and_team(unit->unit.player_index, &event_data);
				game_engine_send_event(&event_data);
			}
		}

		oddball_globals->ball_second_timer[ball_index] = NONE;
	}
}

void c_oddball_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	long waypoint_to_ball = current_game_variant()->game_engine_variant.oddball.waypoint_to_ball;
	long ball_count = current_game_variant()->game_engine_variant.oddball.ball_count;
	long ball_index;

	for (ball_index = 0; ball_index < ball_count; ball_index++)
	{
		s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);
		real_rgb_color ball_color;

		oddball_get_ball_color(ball_index, &ball_color);
		if (ball_tracker)
		{
			bool draw_nav_point = false;

			switch (waypoint_to_ball)
			{
			case _oddball_waypoint_to_ball_always:
				if (ball_tracker->owner_player_index != NONE)
				{
					player_datum *carrier = player_get(ball_tracker->owner_player_index);

					if (game_engine_team_is_enemy(carrier->configuration.team_index, player->configuration.team_index))
					{
						draw_nav_point = true;
					}
				}
				else
				{
					draw_nav_point = true;
				}
				break;
			case _oddball_waypoint_to_ball_when_dropped:
				if (ball_tracker->owner_player_index == NONE)
				{
					draw_nav_point = true;
				}
				break;
			}

			if (draw_nav_point)
			{
				s_waypoint_arrow_draw_data arrow_data;

				if (oddball_engine_build_ball_nav_point(&arrow_data, ball_tracker->weapon_index, &ball_color))
				{
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}

	if (player_index != NONE && game_engine_has_teams() && player->unit_index != NONE)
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
				long weapon_index = game_engine_get_carried_multiplayer_weapon_index(iterator.get_index(), _weapon_multiplayer_type_oddball_ball);

				if (weapon_index != NONE && waypoint_to_ball != _oddball_waypoint_to_ball_off)
				{
					real_rgb_color ball_color;

					oddball_get_ball_color(weapon_get(weapon_index)->weapon.multiplayer_weapon_identifier, &ball_color);
					oddball_engine_add_ball_nav_point(&arrow_data, weapon_index, &ball_color);
				}
				draw_waypoint_group(&arrow_data);
			}
		}
	}
}

static void oddball_get_ball_color(long ball_index, real_rgb_color *color)
{
	s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);

	if (ball_tracker)
	{
		if (ball_tracker->owner_player_index == NONE)
		{
			*color = *global_real_rgb_grey;
		}
		else if (game_engine_has_teams())
		{
			player_datum *player = player_get(ball_tracker->owner_player_index);

			game_engine_get_team_color(player->configuration.team_index, color);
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

void c_oddball_engine::player_update(long player_index) const
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE &&
		player_has_ball(player_index) &&
		!current_game_engine()->test_trait(player_index, _game_trait_invisible) &&
		!game_is_predicted())
	{
		game_engine_player_depower_active_camo(player_index);
	}
}

void c_oddball_engine::update() const
{
	if (!game_is_predicted())
	{
		for (long ball_index = 0; ball_index < current_game_variant()->game_engine_variant.oddball.ball_count; ball_index++)
		{
			if (oddball_globals->ball_spawn_netpoint_indices[ball_index] != NONE)
			{
				s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);

				if (ball_tracker)
				{
					oddball_update(ball_index);
				}
				else
				{
					create_the_ball(ball_index);
				}
			}
		}
	}
}

static void create_the_ball(long ball_index)
{
	object_placement_data placement_data;
	long definition_index = game_engine_get_game_object_definition_index(_game_engine_game_object_ball);

	match_assert(THIS_FILE, 125, !game_is_predicted());

	if (definition_index == NONE)
	{
		error(_error_silent, "### failed to find the flag object");
	}
	else
	{
		long object_index = NONE;

		object_placement_data_new(&placement_data, definition_index, NONE, NULL);
		if (find_position_for_ball(ball_index, &placement_data.position))
		{
			object_index = object_new(&placement_data);
			if (object_index != NONE)
			{
				s_game_engine_event_data event_data;

				game_engine_multiplayer_weapon_register(object_index, ball_index);
				game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_ball_spawned, &event_data);
				game_engine_send_event(&event_data);
				simulation_action_object_create(object_index);
			}
			else
			{
				error(_error_silent, "### failed to create the oddball object");
			}
		}
		else
		{
			error(_error_silent, "### failed to find a spawn location for ball %d", ball_index);
		}
	}
}

static bool find_position_for_ball(long ball_index, real_point3d *position)
{
	bool success = false;
	long netpoint_index = oddball_globals->ball_spawn_netpoint_indices[ball_index];

	if (netpoint_index != NONE)
	{
		scenario_netpoint_get_position_and_facing(netpoint_index, position, NULL);
		success = true;
	}

	return success;
}

static void oddball_update(long ball_index)
{
	s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);

	match_assert(THIS_FILE, 514, !game_is_predicted());

	if (ball_tracker && ball_tracker->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(ball_tracker->weapon_index);
		unsigned long reset_time = game_seconds_integer_to_ticks(40);
		real_point3d position;

		match_assert(THIS_FILE, 524, weapon_get_multiplayer_type(ball_tracker->weapon_index)==_weapon_multiplayer_type_oddball_ball);

		item_get_position_even_if_in_inventory(ball_tracker->weapon_index, &position);
		if (ball_tracker->owner_player_index == NONE && oddball_away_from_spawn_point(ball_index))
		{
			oddball_globals->ball_reset_timer[ball_index] = MIN(oddball_globals->ball_reset_timer[ball_index] + 1, reset_time);
		}
		else
		{
			oddball_globals->ball_reset_timer[ball_index] = 0;
		}

		if (weapon_get_multiplayer_type(ball_tracker->weapon_index) == _weapon_multiplayer_type_oddball_ball && !weapon->item.flags.test(_item_in_unit_inventory_bit))
		{
			bool should_reset = false;

			if (oddball_globals->ball_reset_timer[ball_index] >= reset_time || game_engine_game_object_has_fallen_too_far(ball_tracker->weapon_index))
			{
				should_reset = true;
			}

			if (should_reset && weapon->object.parent_object_index == NONE && weapon->object.flags.test(_object_connected_to_map_bit))
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_ball_reset, &event_data);
				game_engine_send_event(&event_data);
				reset_ball(ball_index);
			}
		}

		if (ball_tracker->owner_player_index != NONE)
		{
			if (oddball_globals->ball_second_timer[ball_index] != NONE)
			{
				oddball_globals->ball_second_timer[ball_index]--;
				if (oddball_globals->ball_second_timer[ball_index] <= 0)
				{
					game_results_insert_carry_event(ball_tracker->owner_player_index, _game_results_event_carry_type_ball, ball_tracker->multiplayer_weapon_identifier);
					oddball_increment_score(ball_tracker->owner_player_index);
					oddball_globals->ball_second_timer[ball_index] = game_tick_rate();
					oddball_globals->ball_second_count[ball_index]++;
					game_engine_adjust_player_results_statistic(ball_tracker->owner_player_index, game_engine_has_teams(), _game_results_statistic_oddball_time_with_ball, 1);

					if (oddball_globals->ball_second_count[ball_index] % 5 == 0)
					{
						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_oddball, _game_engine_oddball_event_ball_tick, &event_data);
						game_engine_set_event_cause_player_and_team(ball_tracker->owner_player_index, &event_data);
						game_engine_send_event(&event_data);
					}
				}
			}
			else
			{
				error(_error_silent, "### oddball second timer set up incorrectly!");
			}
		}
		else
		{
			oddball_globals->ball_second_count[ball_index] = 0;
		}
	}
}

static void reset_ball(long ball_index)
{
	s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);

	if (ball_tracker)
	{
		real_point3d ball_position;
		bool success = find_position_for_ball(ball_index, &ball_position);

		match_assert(THIS_FILE, 212, success);

		game_engine_multiplayer_weapon_reset(ball_tracker->weapon_index, &ball_position);
	}
}

void c_oddball_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (player_has_ball(dead_player_index) && !friendly_fire && killing_player_index != NONE && killing_player_index != dead_player_index)
	{
		game_engine_adjust_player_results_statistic(killing_player_index, game_engine_has_teams(), _game_results_statistic_oddball_ball_carrier_kills, 1);
	}

	if (killing_player_index != NONE && !friendly_fire && killing_player_index != dead_player_index && player_has_ball(killing_player_index))
	{
		game_engine_adjust_player_results_statistic(killing_player_index, game_engine_has_teams(), _game_results_statistic_oddball_kills_as_carrier, 1);
	}
}

bool c_oddball_engine::test_flag(long flag) const
{
	bool result = false;

	return result;
}

bool c_oddball_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (player_has_ball(player_index))
	{
		if (trait == _game_trait_extra_damage)
		{
			result = current_game_variant()->game_engine_variant.oddball.ball_hit_damage == _game_variant_hit_damage_massive;
		}
		else if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.oddball.flags, _oddball_variant_carrier_invisible_bit);
		}
		else if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.oddball.flags, _oddball_variant_carrier_damage_resistant_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

long c_oddball_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	long state_index = NONE;

	*state_is_overridable = true;
	if (player_has_ball(player_index))
	{
		state_index = _game_engine_status_carrying_oddball;
	}

	return state_index;
}

void c_oddball_engine::score_header_string(c_static_wchar_string<256> *text) const
{
	game_engine_get_universal_string(_string_id_mp_time, text);
}

void c_oddball_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	for (long ball_index = 0; ball_index < current_game_variant()->game_engine_variant.oddball.ball_count; ball_index++)
	{
		s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);

		if (ball_tracker && ball_tracker->weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(ball_tracker->weapon_index);

			build_dynamic_spawn_zone(&weapon->object.bounding_sphere_center, _dynamic_spawn_zone_oddball_exclusion, influencers);
			build_dynamic_spawn_zone(&weapon->object.bounding_sphere_center, _dynamic_spawn_zone_oddball_inclusion, influencers);
		}
	}
}

long c_oddball_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_oddball_engine_globals;
}

void c_oddball_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_oddball_engine_state_data *oddball_state_data = (s_oddball_engine_state_data *)state_data;

	match_assert(THIS_FILE, 764, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 765, state_data);

	csmemset(oddball_state_data, 0, sizeof(struct s_oddball_engine_state_data));
	build_global_baseline(&oddball_state_data->global_state);
}

void c_oddball_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_oddball_engine_state_data *oddball_state_data = (s_oddball_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;
	unsigned long global_update_mask;

	match_assert(THIS_FILE, 786, update_mask);
	match_assert(THIS_FILE, 787, *update_mask!=0);
	match_assert(THIS_FILE, 788, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 789, state_data);

	if (global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		build_global_update(global_update_mask, &actual_update_mask, &oddball_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_oddball_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_oddball_engine_state_data const *oddball_state_data = (s_oddball_engine_state_data const *)state_data;
	bool update_success = true;
	unsigned long global_update_mask;
	bool global_success;

	match_assert(THIS_FILE, 814, update_mask!=0);
	match_assert(THIS_FILE, 815, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 816, state_data);

	if (global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		global_success = apply_global_update(global_update_mask, &oddball_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

void c_oddball_engine::promote_to_simulation_authority() const
{
}

static bool player_has_ball(long player_index)
{
	return game_engine_get_carried_multiplayer_weapon_index(player_index, _weapon_multiplayer_type_oddball_ball) != NONE;
}

static void oddball_increment_score(long player_index)
{
	if (game_engine_in_round())
	{
		long old_score = player_get_composite_score(player_index);

		if (game_engine_adjust_player_score(player_index, 1))
		{
			game_engine_adjust_player_results_statistic(player_index, game_engine_has_teams(), _game_results_statistic_oddball_time_with_ball, 1);
		}

		long new_score = player_get_composite_score(player_index);
		if (old_score != new_score)
		{
			game_engine_handle_time_messages(player_index, new_score);
		}
	}
}

static bool oddball_engine_add_ball_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color)
{
	if (arrow_data->icon_count < k_maximum_waypoint_icons)
	{
		arrow_data->force_full_alpha = true;
		arrow_data->icons[arrow_data->icon_count].waypoint_index = _waypoint_icon_oddball_ball;
		arrow_data->icons[arrow_data->icon_count].primary_color = *color;
		arrow_data->icons[arrow_data->icon_count].secondary_color = *color;
		arrow_data->icons[arrow_data->icon_count].theta = 0.0f;
		arrow_data->icons[arrow_data->icon_count].player_index = NONE;
		arrow_data->icon_count++;
	}

	return true;
}

static bool oddball_engine_build_ball_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color)
{
	arrow_data->force_full_alpha = true;
	arrow_data->draw_border = false;
	arrow_data->arrow_index = 1;
	item_get_position_even_if_in_inventory(weapon_index, &arrow_data->position);
	arrow_data->height_offset = 0.1f;
	arrow_data->distance_height_offset_cap = 0.1f;
	arrow_data->screen_y_offset = 0.0f;
	arrow_data->object_index = weapon_index;
	arrow_data->primary_color = *color;
	arrow_data->secondary_color = *color;
	arrow_data->alpha = 1.0f;
	arrow_data->theta = 1.0f;
	arrow_data->icon_count = 0;
	oddball_engine_add_ball_nav_point(arrow_data, weapon_index, color);

	return true;
}

static bool oddball_away_from_spawn_point(long ball_index)
{
	real away_distance_squared = 0.25f;
	bool away = false;
	s_multiplayer_weapon_tracker const *ball_tracker = game_engine_multiplayer_weapon_get(ball_index);
	real_point3d spawn_location;
	real_point3d ball_position;

	if (ball_tracker && ball_tracker->owner_unit_index == NONE && find_position_for_ball(ball_index, &spawn_location))
	{
		object_get_origin(ball_tracker->weapon_index, &ball_position);
		if (distance_squared3d(&ball_position, &spawn_location) > away_distance_squared)
		{
			away = true;
		}
	}

	return away;
}
