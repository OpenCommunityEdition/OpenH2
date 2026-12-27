#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_default.cpp"

enum
{
	k_maximum_rounds = 32
};

/* ---------- public code */

void c_game_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);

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

				if (iterator.get_index() != player_index && !game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index))
				{
					s_waypoint_arrow_draw_data draw_data;

					if (game_engine_build_player_nav_point(iterator.get_index(), &draw_data))
					{
						draw_waypoint_group(&draw_data);
					}
				}
			}
		}
	}
}

bool c_game_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (trait == _game_trait_extra_damage)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_players_extra_damage_bit);
	}
	if (trait == _game_trait_damage_resistant)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_players_damage_resistant_bit);
	}
	if (trait == _game_trait_invisible)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_invisibility_bit);
	}

	return result;
}

void c_game_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	match_assert(THIS_FILE, 515, update_mask);

	*update_mask = 0;
}

#pragma push_macro("memset")
#undef memset

void c_game_engine::build_global_baseline(s_game_engine_state_data *state_data) const
{
	match_assert(THIS_FILE, 795, state_data);

	memset(state_data, 0, sizeof(*state_data));
	memset(state_data->team_designator_to_team_index, NONE, sizeof(state_data->team_designator_to_team_index));
}

#pragma pop_macro("memset")

long c_game_engine::get_type() const
{
	return _game_engine_type_none;
}

bool c_game_engine::initialize_for_new_map() const
{
	return true;
}

void c_game_engine::dispose_from_old_map() const
{
}

bool c_game_engine::initialize_for_new_round() const
{
	return true;
}

bool c_game_engine::validate_team_designator_for_new_map(long team_designator) const
{
	return true;
}

void c_game_engine::player_added(long player_index) const
{
}

void c_game_engine::player_activated(long player_index) const
{
}

void c_game_engine::player_left(long player_index) const
{
}

void c_game_engine::player_rejoined(long player_index) const
{
}

void c_game_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
}

void c_game_engine::player_changed_teams(long player_index) const
{
}

void c_game_engine::game_ending() const
{
}

void c_game_engine::game_starting() const
{
}

void c_game_engine::render(long player_index) const
{
}

bool c_game_engine::allow_weapon_pickup(long player_index, long weapon_index) const
{
	return true;
}

void c_game_engine::player_nearby_multiplayer_weapon(long player_index, long weapon_index) const
{
}

void c_game_engine::update() const
{
}

real c_game_engine::get_desired_player_speed(long player_index) const
{
	return 1.0f;
}

long c_game_engine::object_get_emblem_player(long object_index) const
{
	return NONE;
}

void c_game_engine::multiplayer_weapon_register(long weapon_index) const
{
}

void c_game_engine::multiplayer_weapon_deregister(long weapon_index) const
{
}

void c_game_engine::multiplayer_weapon_picked_up(long weapon_index, long unit_index) const
{
}

void c_game_engine::multiplayer_weapon_dropped(long weapon_index, long unit_index) const
{
}

long c_game_engine::get_time_left_in_ticks(long time_left, bool during_update, bool allow_overtime) const
{
	return time_left;
}

long c_game_engine::get_primary_team_index() const
{
	return NONE;
}

bool c_game_engine::team_is_enemy(short our_team, short other_team) const
{
	return our_team != other_team;
}

void c_game_engine::score_header_string(c_static_wchar_string<512> *text) const
{
	game_engine_get_universal_string(_string_id_mp_score, text);
}

void c_game_engine::player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire) const
{
}

void c_game_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
}

long c_game_engine::player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const
{
	return NONE;
}

void c_game_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
}

bool c_game_engine::static_spawn_zone_is_valid_for_player(long player_index, s_static_spawn_zone const *spawn_zone) const
{
	return true;
}

bool c_game_engine::test_flag(long flag) const
{
	return false;
}

void c_game_engine::prepare_for_new_state(long new_state) const
{
}

long c_game_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	*state_is_overridable = true;

	return NONE;
}

bool c_game_engine::should_purge_multiplayer_item(long item_index) const
{
	return false;
}

long c_game_engine::get_simulation_entity_type() const
{
	return NONE;
}

void c_game_engine::promote_to_simulation_authority() const
{
}

void c_game_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
}

bool c_game_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	return update_mask == 0;
}

#pragma push_macro("memset")
#undef memset

void c_game_engine::build_player_baseline(short player_absolute_index, long state_data_size, void *state_data) const
{
	s_simulation_game_engine_player_state_data *player_state = static_cast<s_simulation_game_engine_player_state_data *>(state_data);

	memset(player_state, 0, sizeof(*player_state));
	player_state->speed_multiplier = 1.0f;
	player_state->last_betrayer_absolute_index = NONE;
}

#pragma pop_macro("memset")

long c_game_engine::parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event, wchar_t *destination, long available_characters_to_write) const
{
	return 0;
}

#pragma push_macro("memcmp")
#undef memcmp

#pragma push_macro("memcpy")
#undef memcpy

void c_game_engine::build_global_update(unsigned long update_mask, unsigned long *actual_update_mask, s_game_engine_state_data *state_data) const
{
	match_assert(THIS_FILE, 812, (update_mask & MASK(k_simulation_game_engine_update_flag_count))!=0);
	match_assert(THIS_FILE, 813, (update_mask & ~MASK(k_simulation_game_engine_update_flag_count))==0);
	match_assert(THIS_FILE, 814, actual_update_mask);
	match_assert(THIS_FILE, 815, (*actual_update_mask & MASK(k_simulation_game_engine_update_flag_count))==0);
	match_assert(THIS_FILE, 816, state_data);

	if (TEST_BIT(update_mask, _simulation_game_engine_update_team_mapping_bit))
	{
		if (state_data->initial_teams != game_engine_globals->initial_teams ||
			state_data->valid_team_designators != game_engine_globals->valid_team_designators ||
			state_data->valid_teams != game_engine_globals->valid_teams ||
			state_data->active_teams != game_engine_globals->active_teams ||
			state_data->ever_active_teams != game_engine_globals->ever_active_teams ||
			state_data->initial_team_count != game_engine_globals->initial_team_or_player_count ||
			memcmp(&state_data->team_designator_to_team_index[0], &game_engine_globals->team_designator_to_team_index[0], sizeof(state_data->team_designator_to_team_index)) != 0)
		{
			state_data->initial_teams = game_engine_globals->initial_teams;
			state_data->valid_team_designators = game_engine_globals->valid_team_designators;
			state_data->valid_teams = game_engine_globals->valid_teams;
			state_data->active_teams = game_engine_globals->active_teams;
			state_data->ever_active_teams = game_engine_globals->ever_active_teams;
			state_data->initial_team_count = game_engine_globals->initial_team_or_player_count;
			memcpy(&state_data->team_designator_to_team_index[0], &game_engine_globals->team_designator_to_team_index[0], sizeof(state_data->team_designator_to_team_index));

			match_assert(THIS_FILE, 842, (state_data->valid_teams & ~state_data->initial_teams) == 0);
			match_assert(THIS_FILE, 843, (state_data->ever_active_teams & ~state_data->valid_teams) == 0);
			match_assert(THIS_FILE, 844, (state_data->active_teams & ~state_data->ever_active_teams) == 0);
			match_assert(THIS_FILE, 845, state_data->initial_team_count>=0);
			match_assert(THIS_FILE, 846, state_data->initial_team_count<=k_maximum_teams);

			for (long team_designator_index = 0; team_designator_index < k_multiplayer_team_designator_count; team_designator_index++)
			{
				if (TEST_BIT(state_data->valid_team_designators, team_designator_index))
				{
					match_assert(THIS_FILE, 852, state_data->team_designator_to_team_index[team_designator_index]>=0 && state_data->team_designator_to_team_index[team_designator_index]<k_multiplayer_team_count);
					match_assert(THIS_FILE, 853, TEST_BIT(state_data->valid_teams, state_data->team_designator_to_team_index[team_designator_index]));
				}
				else
				{
					match_assert(THIS_FILE, 857, state_data->team_designator_to_team_index[team_designator_index]==NONE);
				}
			}

			SET_BIT(*actual_update_mask, _simulation_game_engine_update_team_mapping_bit, true);
		}
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_state_bit) &&
		state_data->current_state != game_engine_globals->current_state)
	{
		state_data->current_state = (byte)game_engine_globals->current_state;
		SET_BIT(*actual_update_mask, _simulation_game_engine_update_current_state_bit, true);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_game_finished_bit) &&
		(state_data->game_finished ? true : false) != game_engine_globals->game_engine_has_handled_game_end)
	{
		state_data->game_finished = game_engine_globals->game_engine_has_handled_game_end != 0;
		SET_BIT(*actual_update_mask, _simulation_game_engine_update_game_finished_bit, true);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_round_bit) &&
		state_data->round_index != game_engine_globals->round_index)
	{
		match_assert(THIS_FILE, 892, game_engine_globals->round_index>=0 && game_engine_globals->round_index<k_maximum_rounds);

		state_data->round_index = game_engine_globals->round_index;
		SET_BIT(*actual_update_mask, _simulation_game_engine_update_current_round_bit, true);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_round_timer_bit) &&
		state_data->round_timer != game_engine_globals->round_timer_in_seconds)
	{
		state_data->round_timer = game_engine_globals->round_timer_in_seconds;
		SET_BIT(*actual_update_mask, _simulation_game_engine_update_round_timer_bit, true);
	}
}

bool c_game_engine::apply_global_update(unsigned long update_mask, s_game_engine_state_data const *state_data) const
{
	bool update_success = true;

	match_assert(THIS_FILE, 918, update_mask!=0);
	match_assert(THIS_FILE, 919, state_data);

	if (TEST_BIT(update_mask, _simulation_game_engine_update_team_mapping_bit))
	{
		match_assert(THIS_FILE, 929, (state_data->valid_teams & ~state_data->initial_teams) == 0);
		match_assert(THIS_FILE, 930, (state_data->ever_active_teams & ~state_data->valid_teams) == 0);
		match_assert(THIS_FILE, 931, (state_data->active_teams & ~state_data->ever_active_teams) == 0);
		match_assert(THIS_FILE, 932, state_data->initial_team_count>=0);
		match_assert(THIS_FILE, 933, state_data->initial_team_count<=k_maximum_teams);

		for (long team_designator_index = 0; team_designator_index < k_multiplayer_team_designator_count; team_designator_index++)
		{
			if (TEST_BIT(state_data->valid_team_designators, team_designator_index))
			{
				match_assert(THIS_FILE, 939, state_data->team_designator_to_team_index[team_designator_index]>=0 && state_data->team_designator_to_team_index[team_designator_index]<k_multiplayer_team_count);
				match_assert(THIS_FILE, 940, TEST_BIT(state_data->valid_teams, state_data->team_designator_to_team_index[team_designator_index]));
			}
			else
			{
				match_assert(THIS_FILE, 944, state_data->team_designator_to_team_index[team_designator_index]==NONE);
			}
		}

		game_engine_globals->initial_teams = state_data->initial_teams;
		game_engine_globals->valid_team_designators = state_data->valid_team_designators;
		game_engine_globals->valid_teams = state_data->valid_teams;
		game_engine_globals->active_teams = state_data->active_teams;
		game_engine_globals->ever_active_teams = state_data->ever_active_teams;
		game_engine_globals->initial_team_or_player_count = state_data->initial_team_count;
		NETWORK_EVENT(_network_event_level_message, ("h2a2: apply_global_update: initial_team_count %d", game_engine_globals->initial_team_or_player_count));
		memcpy(&game_engine_globals->team_designator_to_team_index[0], state_data->team_designator_to_team_index, sizeof(state_data->team_designator_to_team_index));

		game_engine_handle_new_team_mapping();
		game_results_notify_active_teams_changed();
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_state_bit) &&
		game_engine_globals->current_state != state_data->current_state)
	{
		game_engine_client_respond_to_new_state(state_data->current_state);
		game_engine_globals->current_state = state_data->current_state;
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_game_finished_bit))
	{
		game_finish();
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_round_bit))
	{
		match_assert(THIS_FILE, 983, state_data->round_index>=0 && state_data->round_index<k_maximum_rounds);

		game_engine_globals->round_index = state_data->round_index;
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_round_timer_bit))
	{
		game_engine_globals->round_timer_in_seconds = state_data->round_timer;
	}

	return update_success;
}

#pragma pop_macro("memcpy")

#pragma pop_macro("memcmp")
