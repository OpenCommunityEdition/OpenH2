/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_juggernaut.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_engine_juggernaut.cpp"

/* ---------- types */

class c_juggernaut_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_left(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual bool team_is_enemy(short our_team, short other_team) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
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

static void player_set_juggernaut_status(long player_index, bool juggernaut);
static void choose_new_juggernaut(long excluded_player_index);
static void compute_juggernaut_team_bitvector(void);

/* ---------- globals */

s_juggernaut_globals *juggernaut_globals;
c_juggernaut_engine internal_juggernaut_engine;
c_game_engine *juggernaut_engine = &internal_juggernaut_engine;

/* ---------- public code */

long c_juggernaut_engine::get_type() const
{
	return _game_engine_type_juggernaut;
}

bool c_juggernaut_engine::initialize_for_new_map() const
{
	juggernaut_globals = &game_engine_globals->juggernaut_globals;
	csmemset(juggernaut_globals, 0, sizeof(s_juggernaut_globals));

	return true;
}

void c_juggernaut_engine::player_added(long player_index) const
{
	if (!game_is_predicted())
	{
		player_set_juggernaut_status(player_index, false);
	}
}

void c_juggernaut_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_juggernaut, _game_engine_juggernaut_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

void c_juggernaut_engine::player_left(long player_index) const
{
	if (!game_is_predicted())
	{
		player_set_juggernaut_status(player_index, false);
	}
}

void c_juggernaut_engine::game_starting() const
{
}

void c_juggernaut_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		if (killing_player_index != dead_player_index && dead_player_index != NONE && player_is_juggernaut(dead_player_index))
		{
			game_engine_initialize_event(_game_engine_event_type_juggernaut, _game_engine_juggernaut_event_player_kill_juggernaut, &event_data);
			event_data.cause_player_index = killing_player_index;
			event_data.effect_player_index = dead_player_index;
			game_engine_send_event(&event_data);

			player_set_juggernaut_status(dead_player_index, false);
			if (killing_player_index != NONE && killing_player_index != dead_player_index)
			{
				player_set_juggernaut_status(killing_player_index, true);
				game_engine_adjust_player_results_statistic(killing_player_index, false, _game_results_statistic_juggernaut_kills, 1);
			}
		}
		else if (killing_player_index != NONE && player_is_juggernaut(killing_player_index) && killing_player_index != dead_player_index && dead_player_index != NONE)
		{
			game_engine_adjust_player_score(killing_player_index, 1);
			game_engine_adjust_player_results_statistic(killing_player_index, false, _game_results_statistic_juggernaut_kills_as_juggernaut, 1);
		}
		else if (TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_betrayal_point_loss_bit) &&
			killing_player_index != NONE && dead_player_index != NONE && killing_player_index != dead_player_index &&
			!player_is_juggernaut(killing_player_index) && !player_is_juggernaut(dead_player_index))
		{
			game_engine_adjust_player_score(killing_player_index, -1);
		}
		else if (dead_player_index != NONE && player_is_juggernaut(dead_player_index))
		{
			player_set_juggernaut_status(dead_player_index, false);
			choose_new_juggernaut(dead_player_index);
		}
	}
}

void c_juggernaut_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
}

void c_juggernaut_engine::player_update(long player_index) const
{
	if (game_engine_in_round() && game_time_get() % game_tick_rate() == 0 && player_is_juggernaut(player_index) && player_get(player_index)->unit_index != NONE)
	{
		game_engine_adjust_player_results_statistic(player_index, false, _game_results_statistic_juggernaut_total_control_time, 1);
	}
}

real c_juggernaut_engine::get_desired_player_speed(long player_index) const
{
	real speed = 1.0f;

	if (player_is_juggernaut(player_index))
	{
		switch (current_game_variant()->game_engine_variant.juggernaut.juggernaut_movement_speed)
		{
		case _juggernaut_movement_speed_slow:
			speed = 0.75f;
			break;
		case _juggernaut_movement_speed_normal:
			speed = 1.0f;
			break;
		case _juggernaut_movement_speed_fast:
			speed = 1.5f;
			break;
		}
	}

	return speed;
}

void c_juggernaut_engine::update() const
{
	if (!game_is_predicted())
	{
		word juggernaut_bitvector = 0;
		long juggernaut_count = 0;
		c_player_in_game_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			if (player_is_juggernaut(player_iterator.get_index()))
			{
				bool lost_status = false;

				if (TEST_BIT(player_iterator.get_datum()->flags, _player_left_game_bit))
				{
					lost_status = true;
				}
				else if (!TEST_BIT(player_iterator.get_datum()->flags, _player_active_in_game_bit))
				{
				}
				else if (game_engine_player_is_out(player_iterator.get_index()) || game_engine_player_is_out_of_lives(player_iterator.get_index()))
				{
					lost_status = true;
				}

				if (lost_status)
				{
					player_set_juggernaut_status(player_iterator.get_index(), false);
				}
				else
				{
					SET_BIT(juggernaut_bitvector, DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), true);
					juggernaut_count++;
				}
			}
		}

		if (juggernaut_globals->juggernaut_player_flags ^ juggernaut_bitvector)
		{
			juggernaut_globals->juggernaut_player_flags = juggernaut_bitvector;
			simulation_action_game_engine_globals_update(FLAG(_simulation_juggernaut_update_juggernaut_bit));
		}

		if (juggernaut_count == 0)
		{
			choose_new_juggernaut(NONE);
		}
	}
}

bool c_juggernaut_engine::team_is_enemy(short our_team, short other_team) const
{
	bool enemy;

	if (our_team == other_team)
	{
		enemy = false;
	}
	else if (juggernaut_globals->juggernaut_team_flags == 0)
	{
		enemy = true;
	}
	else
	{
		enemy = TEST_BIT(juggernaut_globals->juggernaut_team_flags, our_team) | TEST_BIT(juggernaut_globals->juggernaut_team_flags, other_team);
	}

	return enemy;
}

bool c_juggernaut_engine::test_flag(long flag) const
{
	bool result = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		result = true;
	}

	return result;
}

bool c_juggernaut_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (player_is_juggernaut(player_index))
	{
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_active_camo_bit);
		}
		if (trait == _game_trait_extra_damage)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_extra_damage_bit);
		}
		if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_damage_resistant_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

long c_juggernaut_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	long state_index = NONE;

	*state_is_overridable = true;
	if (player_is_juggernaut(player_index))
	{
		state_index = _game_engine_status_you_are_juggernaut;
	}

	return state_index;
}

void c_juggernaut_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE && !player_is_juggernaut(player_index))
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

void c_juggernaut_engine::render(long player_index) const
{
}

long c_juggernaut_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_juggernaut_engine_globals;
}

void c_juggernaut_engine::promote_to_simulation_authority() const
{
}

void c_juggernaut_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_juggernaut_engine_state_data *juggernaut_state_data = (s_juggernaut_engine_state_data *)state_data;

	match_assert(THIS_FILE, 487, state_data_size==sizeof(struct s_juggernaut_engine_state_data));
	match_assert(THIS_FILE, 488, state_data);

	csmemset(juggernaut_state_data, 0, sizeof(struct s_juggernaut_engine_state_data));
	build_global_baseline(&juggernaut_state_data->global_state);
}

void c_juggernaut_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_juggernaut_engine_state_data *juggernaut_state_data = (s_juggernaut_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 507, update_mask);
	match_assert(THIS_FILE, 508, *update_mask!=0);
	match_assert(THIS_FILE, 509, state_data_size==sizeof(struct s_juggernaut_engine_state_data));
	match_assert(THIS_FILE, 510, state_data);

	{
		unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);
		if (global_update_mask)
		{
			build_global_update(global_update_mask, &actual_update_mask, &juggernaut_state_data->global_state);
		}
	}

	if (TEST_BIT(*update_mask, _simulation_juggernaut_update_juggernaut_bit))
	{
		if (juggernaut_state_data->juggernaut_bitvector != juggernaut_globals->juggernaut_player_flags)
		{
			juggernaut_state_data->juggernaut_bitvector = juggernaut_globals->juggernaut_player_flags;
			SET_BIT(actual_update_mask, _simulation_juggernaut_update_juggernaut_bit, true);
		}
	}

	*update_mask = actual_update_mask;
}

bool c_juggernaut_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_juggernaut_engine_state_data const *juggernaut_state_data = (s_juggernaut_engine_state_data const *)state_data;
	bool success = true;
	unsigned long global_update_mask;
	bool global_success;

	match_assert(THIS_FILE, 544, update_mask!=0);
	match_assert(THIS_FILE, 545, state_data_size==sizeof(struct s_juggernaut_engine_state_data));
	match_assert(THIS_FILE, 546, state_data);

	global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	if (global_update_mask)
	{
		global_success = apply_global_update(global_update_mask, &juggernaut_state_data->global_state);
		success = success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_juggernaut_update_juggernaut_bit))
	{
		if (juggernaut_globals->juggernaut_player_flags != juggernaut_state_data->juggernaut_bitvector)
		{
			juggernaut_globals->juggernaut_player_flags = juggernaut_state_data->juggernaut_bitvector;
			compute_juggernaut_team_bitvector();
		}
	}

	return success;
}

bool player_is_juggernaut(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool juggernaut = TEST_BIT(juggernaut_globals->juggernaut_player_flags, player_absolute_index);

	return juggernaut;
}

/* ---------- private code */

static void player_set_juggernaut_status(long player_index, bool juggernaut)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_game_engine_event_data event_data;

	match_assert(THIS_FILE, 665, !game_is_predicted());

	if (juggernaut)
	{
		console_printf("player %d became a juggernaut\n", player_index & 0xff);
		game_engine_initialize_event(_game_engine_event_type_juggernaut, _game_engine_juggernaut_event_new_juggernaut, &event_data);
		event_data.cause_player_index = player_index;
		game_engine_send_event(&event_data);
	}
	else
	{
		console_printf("player %d is no longer a juggernaut\n", player_index & 0xff);
	}

	SET_BIT(juggernaut_globals->juggernaut_player_flags, player_absolute_index, juggernaut);
	simulation_action_game_engine_globals_update(FLAG(_simulation_juggernaut_update_juggernaut_bit));
	compute_juggernaut_team_bitvector();
}

static void choose_new_juggernaut(long excluded_player_index)
{
	long candidate_count = 0;
	long eligible_player_indices[k_maximum_players];
	c_player_in_game_iterator iterator;

	match_assert(THIS_FILE, 702, !game_is_predicted());

	iterator.begin();
	while (iterator.next())
	{
		bool eligible = false;

		if (!player_is_juggernaut(iterator.get_index()) && excluded_player_index != iterator.get_index())
		{
			if (!game_engine_player_is_out(iterator.get_index()) && !game_engine_player_is_out_of_lives(iterator.get_index()) && iterator.get_datum()->unit_index != NONE)
			{
				eligible = true;
			}
			else if (!TEST_BIT(iterator.get_datum()->flags, _player_active_in_game_bit) && !TEST_BIT(iterator.get_datum()->flags, _player_left_game_bit))
			{
				eligible = true;
			}
		}

		if (eligible)
		{
			eligible_player_indices[candidate_count] = iterator.get_index();
			candidate_count++;
		}
	}

	if (candidate_count > 0)
	{
		long chosen_index = _random(get_random_seed_address(), "juggernaut-switch", THIS_FILE, 736) % candidate_count;
		long chosen_player_index = eligible_player_indices[chosen_index];

		player_set_juggernaut_status(chosen_player_index, true);
	}
}

static void compute_juggernaut_team_bitvector(void)
{
	c_player_in_game_iterator iterator;

	juggernaut_globals->juggernaut_team_flags = 0;
	iterator.begin();
	while (iterator.next())
	{
		if (player_is_juggernaut(iterator.get_index()))
		{
			long team_index = iterator.get_datum()->configuration.team_index;

			SET_BIT(juggernaut_globals->juggernaut_team_flags, team_index, true);
		}
	}
}
