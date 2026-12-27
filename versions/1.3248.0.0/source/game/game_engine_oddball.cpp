#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_oddball.cpp"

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
	virtual void score_header_string(c_static_wchar_string<512> *text) const;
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

void game_engine_send_medal_event(long cause_player_index, long effect_player_index, e_game_results_medal medal);

static bool player_has_ball(long player_index);

/* ---------- globals */

s_oddball_globals *oddball_globals;
c_oddball_engine internal_oddball_engine;
c_game_engine *oddball_engine = &internal_oddball_engine;

/* ---------- code */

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

static bool player_has_ball(long player_index)
{
	return game_engine_get_carried_multiplayer_weapon_index(player_index, _weapon_multiplayer_type_oddball_ball) != NONE;
}

#pragma push_macro("memset")
#undef memset

void c_oddball_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_oddball_engine_state_data *oddball_state_data = (s_oddball_engine_state_data *)state_data;

	match_assert(THIS_FILE, 807, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 808, state_data);

	memset(oddball_state_data, 0, sizeof(struct s_oddball_engine_state_data));
	c_game_engine::build_global_baseline(&oddball_state_data->global_state);
}

#pragma pop_macro("memset")

void c_oddball_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_oddball_engine_state_data *oddball_state_data = (s_oddball_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;
	unsigned long global_update_mask;

	match_assert(THIS_FILE, 829, update_mask);
	match_assert(THIS_FILE, 830, *update_mask!=0);
	match_assert(THIS_FILE, 831, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 832, state_data);

	if (global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		c_game_engine::build_global_update(global_update_mask, &actual_update_mask, &oddball_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_oddball_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_oddball_engine_state_data const *oddball_state_data = (s_oddball_engine_state_data const *)state_data;
	bool update_success = true;
	unsigned long global_update_mask;
	bool global_success;

	match_assert(THIS_FILE, 857, update_mask!=0);
	match_assert(THIS_FILE, 858, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 859, state_data);

	if (global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		global_success = c_game_engine::apply_global_update(global_update_mask, &oddball_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_oddball_engine::get_type() const
{
	return _game_engine_type_oddball;
}

void c_oddball_engine::game_starting() const
{
}

void c_oddball_engine::multiplayer_weapon_register(long weapon_index) const
{
}

void c_oddball_engine::score_header_string(c_static_wchar_string<512> *text) const
{
	game_engine_get_universal_string(_string_id_mp_time, text);
}

bool c_oddball_engine::test_flag(long flag) const
{
	bool result = false;

	return result;
}

long c_oddball_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_oddball_engine_globals;
}

void c_oddball_engine::promote_to_simulation_authority() const
{
}

#pragma push_macro("memset")
#undef memset

bool c_oddball_engine::initialize_for_new_map() const
{
	oddball_globals = &game_engine_globals->oddball_globals;
	memset(oddball_globals, 0, sizeof(s_oddball_globals));
	oddball_globals->ball_spawn_netpoint_indices.set_all(NONE);

	long ball_count = current_game_variant()->game_engine_variant.oddball.ball_count;
	long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, _netpoint_type_oddball_spawn, _netpoint_team_neutral, NONE, k_maximum_oddball_balls, &oddball_globals->ball_spawn_netpoint_indices[0]);
	if (netpoint_count != ball_count)
	{
		error(_error_silent, "###WARN: found %d oddballs for a %d ball game", netpoint_count, ball_count);
	}

	return true;
}

void c_oddball_engine::player_update(long player_index) const
{
	c_game_engine::player_update(player_index);

	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE &&
		player_has_ball(player_index) &&
		!current_game_engine()->test_trait(player_index, _game_trait_invisible) &&
		!game_is_predicted())
	{
		game_engine_player_depower_active_camo(player_index);
	}
}

real c_oddball_engine::get_desired_player_speed(long player_index) const
{
	bool has_ball = player_has_ball(player_index);
	real speed = 1.0f;

	match_assert(THIS_FILE, 249, !game_is_predicted());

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

				if (!oddball_globals->first_pickup_awarded)
				{
					game_engine_send_medal_event(unit->unit.player_index, NONE, _game_results_medal_oddball_first_pickup);
					oddball_globals->first_pickup_awarded = true;
				}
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

#pragma pop_macro("memset")
