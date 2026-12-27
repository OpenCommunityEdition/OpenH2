#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_engine_slayer.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_slayer.cpp"

/* ---------- types */

class c_slayer_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual bool test_flag(long flag) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;

private:
	mutable bool m_unknown8;
};

/* ---------- prototypes */

void update_speed_for_score(long dead_player_index, long killing_player_index);

/* ---------- globals */

s_slayer_globals *slayer_globals;
c_slayer_engine internal_slayer_engine;
c_game_engine *slayer_engine = &internal_slayer_engine;

/* ---------- public code */

void c_slayer_engine::player_added(long player_index) const
{
	player_datum *player = player_get(player_index);

	player->multiplayer.target_player_index = NONE;
}

void c_slayer_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_slayer, _game_engine_slayer_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

void update_speed_for_score(long dead_player_index, long killing_player_index)
{
	real kill_speed_change = 0.02f;
	real fast_kill_speed_change = 0.15f;
	real min_multiplier = 0.9f;
	real death_speed_change = 0.1f;
	real slow_death_speed_change = 0.1f;
	real max_multiplier = 1.5f;
	long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
	player_datum *killing_player = player_get(killing_player_index);
	long dead_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);
	player_datum *dead_player = player_get(dead_player_index);

	if (false)
	{
		killing_player->multiplayer.speed_multiplier -= kill_speed_change;

		if (killing_player->multiplayer.speed_multiplier >= 1.0f)
		{
			killing_player->multiplayer.speed_multiplier -= fast_kill_speed_change;
			killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, 1.0f);
		}

		killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, min_multiplier);
		simulation_action_game_engine_player_update((short)killing_player_absolute_index, FLAG(_simulation_game_engine_player_update_speed_multiplier_bit));
	}

	if (false)
	{
		dead_player->multiplayer.speed_multiplier += death_speed_change;

		if (dead_player->multiplayer.speed_multiplier <= 1.0f)
		{
			dead_player->multiplayer.speed_multiplier += slow_death_speed_change;
			dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, 1.0f);
		}

		dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, max_multiplier);
		simulation_action_game_engine_player_update((short)dead_player_absolute_index, FLAG(_simulation_game_engine_player_update_speed_multiplier_bit));
	}
}

void c_slayer_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (!game_is_predicted())
	{
		player_datum *dead_player = player_get(dead_player_index);

		if (killing_player_index != NONE && !TEST_BIT(dead_player->flags, _player_left_game_bit))
		{
			if (!friendly_fire)
			{
				update_speed_for_score(dead_player_index, killing_player_index);
				game_engine_adjust_player_score(killing_player_index, 1);
			}
			else if (dead_player_index != killing_player_index || TEST_BIT(current_game_variant()->game_engine_variant.slayer.flags, _slayer_variant_suicide_point_loss_bit))
			{
				game_engine_adjust_player_score(killing_player_index, -1);
			}
		}

		if (TEST_BIT(current_game_variant()->game_engine_variant.slayer.flags, _slayer_variant_death_point_loss_bit))
		{
			game_engine_adjust_player_score(dead_player_index, -1);
		}

		if (TEST_BIT(current_game_variant()->game_engine_variant.slayer.flags, _slayer_variant_bonus_points_bit))
		{
			long score_bonus = 0;

			if (kill_announcement != NONE)
			{
				switch (kill_announcement)
				{
				case _kill_announcement_assassination:
				case _kill_announcement_splatter:
				case _kill_announcement_stick:
				case _kill_announcement_double_kill:
				case _kill_announcement_triple_kill:
				case _kill_announcement_killtacular:
				case _kill_announcement_kill_frenzy:
				case _kill_announcement_killtrocity:
				case _kill_announcement_killimanjaro:
				case _kill_announcement_killing_spree:
				case _kill_announcement_running_riot:
				case _kill_announcement_rampage:
				case _kill_announcement_berserker:
				case _kill_announcement_overkill:
				case _kill_announcement_headshot:
					score_bonus++;
					break;
				}
			}

			if (killing_player_index != NONE && killing_player_index != dead_player_index && !friendly_fire)
			{
				player_datum *killing_player = player_get(killing_player_index);
				long scoring_type = _game_engine_scoring_type_in_round;
				long dead_player_rank = game_engine_scoring_get_player_compound_rank(dead_player_index, scoring_type, game_engine_has_teams() ? killing_player->configuration.team_index : NONE);

				if (dead_player_rank / 2 == 0)
				{
					score_bonus++;
				}
			}

			game_engine_adjust_player_score(killing_player_index, score_bonus);
		}
	}
}

void c_slayer_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);
	while (iterator.next())
	{
		long player_index = iterator.get_index();
		player_datum *player = player_get(player_index);

		if (player->multiplayer.target_player_index == player_old_index)
		{
			if (game_is_distributed())
			{
				error(_error_silent, "### WARNING kill in order currently not supported for distributed networking");
			}

			player->multiplayer.target_player_index = player_new_index;
		}
	}
}

#pragma push_macro("memset")
#undef memset

void c_slayer_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_slayer_engine_state_data *slayer_state_data = (s_slayer_engine_state_data *)state_data;

	match_assert(THIS_FILE, 360, state_data_size==sizeof(struct s_slayer_engine_state_data));
	match_assert(THIS_FILE, 361, state_data);

	memset(slayer_state_data, 0, sizeof(s_slayer_engine_state_data));
	c_game_engine::build_global_baseline(&slayer_state_data->global_state);
}

#pragma pop_macro("memset")

void c_slayer_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_slayer_engine_state_data *slayer_state_data = (s_slayer_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 382, update_mask);
	match_assert(THIS_FILE, 383, *update_mask!=0);
	match_assert(THIS_FILE, 384, state_data_size==sizeof(struct s_slayer_engine_state_data));
	match_assert(THIS_FILE, 385, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		c_game_engine::build_global_update(global_update_mask, &actual_update_mask, &slayer_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_slayer_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_slayer_engine_state_data const *slayer_state_data = (s_slayer_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 410, update_mask!=0);
	match_assert(THIS_FILE, 411, state_data_size==sizeof(struct s_slayer_engine_state_data));
	match_assert(THIS_FILE, 412, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = c_game_engine::apply_global_update(global_update_mask, &slayer_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_slayer_engine::get_type() const
{
	return _game_engine_type_slayer;
}

#pragma push_macro("memset")
#undef memset

bool c_slayer_engine::initialize_for_new_map() const
{
	slayer_globals = &game_engine_globals->slayer_globals;
	memset(slayer_globals, 0, sizeof(s_slayer_globals));

	m_unknown8 = false;
	return true;
}

#pragma pop_macro("memset")

void c_slayer_engine::game_starting() const
{
}

bool c_slayer_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_slayer_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_slayer_engine_globals;
}

void c_slayer_engine::promote_to_simulation_authority() const
{
}
