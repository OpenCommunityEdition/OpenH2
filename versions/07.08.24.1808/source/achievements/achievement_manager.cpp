/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "achievements/achievement_live_interface.h"
#include "achievements/achievement_manager.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine_events.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "networking/panorama/panorama_user_history.h"

/* ---------- constants */

#define THIS_FILE "..\\achievements\\achievement_manager.cpp"

enum
{
	k_minimum_player_count = 3
};

/* ---------- private variables */

achievement_manager *achievement_manager::m_singleton;

/* ---------- public code */

achievement_manager *achievement_manager::get(void)
{
	return m_singleton;
}

void achievement_manager::initialize(void)
{
	error(_error_silent, "achievements: manager initialize");
	match_assert(THIS_FILE, 35, !m_singleton);
	m_singleton = new achievement_manager;
}

void achievement_manager::dispose(void)
{
	error(_error_silent, "achievements: manager dispose");
	match_assert(THIS_FILE, 44, m_singleton);
	delete m_singleton;
	m_singleton = NULL;
}

achievement_manager::achievement_manager(void) :
	m_saving_checkpoints(false),
	m_earning_achievements(false),
	m_save_checkpoints_desired(false),
	m_earn_achievements_desired(false),
	m_live(false),
	m_from_scratch(false),
	m_loading_checkpoint(false),
	m_level_start_time(0.0f),
	m_player_minimum_satisfied(false)
{
	m_live_interface = new achievement_live_interface;

	m_achievements[_achievement_level_01b] = new achievement_level_complete_with_difficulty((e_map_id)105, 1);
	m_achievements[_achievement_level_03a] = new achievement_level_complete_with_difficulty((e_map_id)301, 1);
	m_achievements[_achievement_level_03b] = new achievement_level_complete_with_difficulty((e_map_id)305, 1);
	m_achievements[_achievement_level_04a] = new achievement_level_complete_with_difficulty((e_map_id)401, 1);
	m_achievements[_achievement_level_04b] = new achievement_level_complete_with_difficulty((e_map_id)405, 1);
	m_achievements[_achievement_level_05a] = new achievement_level_complete_with_difficulty((e_map_id)501, 1);
	m_achievements[_achievement_level_05b] = new achievement_level_complete_with_difficulty((e_map_id)505, 1);
	m_achievements[_achievement_level_06a] = new achievement_level_complete_with_difficulty((e_map_id)601, 1);
	m_achievements[_achievement_level_06b] = new achievement_level_complete_with_difficulty((e_map_id)605, 1);
	m_achievements[_achievement_level_07a] = new achievement_level_complete_with_difficulty((e_map_id)701, 1);
	m_achievements[_achievement_level_07b] = new achievement_level_complete_with_difficulty((e_map_id)705, 1);
	m_achievements[_achievement_level_08a] = new achievement_level_complete_with_difficulty((e_map_id)801, 1);
	m_achievements[_achievement_level_08b] = new achievement_level_complete_with_difficulty((e_map_id)805, 1);
	m_achievements[_achievement_silent_killer] = new achievement_silent_killer(7, 50);
	m_achievements[_achievement_demon] = new achievement_demon(1);
	m_achievements[_achievement_ape_shiv] = new achievement_ape_shiv;
	m_achievements[_achievement_kill_sticky_grenade] = new achievement_specific_kill(_game_engine_general_event_kill_sticky_grenade);
	m_achievements[_achievement_kill_sword_carrier] = new achievement_specific_flavor(_game_engine_event_type_race, 0);
	m_achievements[_achievement_carjacking] = new achievement_carjacking;
	m_achievements[_achievement_multikill_2] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_multikill_2);
	m_achievements[_achievement_multikill_3] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_multikill_3);
	m_achievements[_achievement_multikill_4] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_multikill_4);
	m_achievements[_achievement_5_kills_in_a_row] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_5_kills_in_a_row);
	m_achievements[_achievement_10_kills_in_a_row] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_10_kills_in_a_row);
	m_achievements[_achievement_kill_sniper] = new achievement_specific_kill(_game_engine_general_event_kill_sniper);
	m_achievements[_achievement_kill_collision] = new achievement_specific_kill(_game_engine_general_event_kill_collision);
	m_achievements[_achievement_kill_melee] = new achievement_specific_kill(_game_engine_general_event_kill_melee);
	m_achievements[_achievement_kill_stealth_melee] = new achievement_specific_kill(_game_engine_general_event_kill_stealth_melee);
	m_achievements[_achievement_killjoy] = new achievement_specific_flavor(_game_engine_event_type_flavor, _game_engine_flavor_event_killjoy);
	m_achievements[_achievement_sword_spree_ended] = new achievement_specific_flavor(_game_engine_event_type_race, 1);
	m_achievements[_achievement_kill_flying_vehicle] = new achievement_specific_flavor(_game_engine_event_type_race, 2);
	m_achievements[_achievement_scarab] = new achievement_scarab;
	m_achievements[_achievement_decorated_soldier] = new achievement_decorated_soldier(8);
	m_achievements[_achievement_ninja] = new achievement_ninja(5);
	m_achievements[_achievement_campaign_normal] = new achievement_campaign_completion(1, NONE);
	m_achievements[_achievement_campaign_heroic] = new achievement_campaign_completion(2, NONE);
	m_achievements[_achievement_campaign_legendary] = new achievement_campaign_completion(3, 1);
	m_achievements[_achievement_all_multiplayer_maps] = new achievement_simple(_achievement_event_all_maps_played);
	m_achievements[_achievement_all_multiplayer_variants] = new achievement_simple(_achievement_event_all_variants_played);
	m_achievements[_achievement_viral_0] = new achievement_viral(0);
	m_achievements[_achievement_viral_1] = new achievement_viral(1);

	for (long i = 0; i < k_achievement_count; i++)
	{
		match_assert(THIS_FILE, 118, m_achievements[i]);
	}

	m_achievements[_achievement_kill_sticky_grenade]->set_multiplayer(true);
	m_achievements[_achievement_kill_sword_carrier]->set_multiplayer(true);
	m_achievements[_achievement_carjacking]->set_multiplayer(true);
	m_achievements[_achievement_multikill_2]->set_multiplayer(true);
	m_achievements[_achievement_multikill_3]->set_multiplayer(true);
	m_achievements[_achievement_multikill_4]->set_multiplayer(true);
	m_achievements[_achievement_5_kills_in_a_row]->set_multiplayer(true);
	m_achievements[_achievement_10_kills_in_a_row]->set_multiplayer(true);
	m_achievements[_achievement_kill_sniper]->set_multiplayer(true);
	m_achievements[_achievement_kill_collision]->set_multiplayer(true);
	m_achievements[_achievement_kill_melee]->set_multiplayer(true);
	m_achievements[_achievement_kill_stealth_melee]->set_multiplayer(true);
	m_achievements[_achievement_killjoy]->set_multiplayer(true);
	m_achievements[_achievement_sword_spree_ended]->set_multiplayer(true);
	m_achievements[_achievement_kill_flying_vehicle]->set_multiplayer(true);
	m_achievements[_achievement_decorated_soldier]->set_multiplayer(true);
	m_achievements[_achievement_ninja]->set_multiplayer(true);
	m_achievements[_achievement_all_multiplayer_maps]->set_multiplayer(true);
	m_achievements[_achievement_all_multiplayer_variants]->set_multiplayer(true);
	m_achievements[_achievement_viral_0]->set_multiplayer(true);
	m_achievements[_achievement_viral_1]->set_multiplayer(true);
}

achievement_manager::~achievement_manager(void)
{
	for (long i = 0; i < k_achievement_count; i++)
	{
		delete m_achievements[i];
		m_achievements[i] = NULL;
	}

	delete m_live_interface;
}

void achievement_manager::set_state(void)
{
	m_saving_checkpoints = m_save_checkpoints_desired;
	m_earning_achievements = m_earn_achievements_desired;
	error(_error_silent, "achievements: set_state: saving checkpoints: %d, earning achievements: %d", m_saving_checkpoints, m_earning_achievements);
}

void achievement_manager::start_level_chosen(bool save_checkpoints)
{
	m_live = achievement_live_interface::signed_in_to_live();
	error(_error_silent, "achievements: start_level_chosen: live: %d", m_live);

	if (m_live)
	{
		m_save_checkpoints_desired = save_checkpoints;
		m_earn_achievements_desired = true;
	}
	else
	{
		m_save_checkpoints_desired = false;
		m_earn_achievements_desired = false;
	}

	set_state();
	disable_all_achievements();
	m_from_scratch = true;
}

void achievement_manager::checkpoint_loaded(bool valid)
{
	m_live = achievement_live_interface::signed_in_to_live();

	if (m_live && valid)
	{
		m_save_checkpoints_desired = true;
		m_earn_achievements_desired = true;
	}
	else
	{
		m_earn_achievements_desired = false;
		m_save_checkpoints_desired = false;
	}

	set_state();
	m_from_scratch = false;
	m_loading_checkpoint = valid;
	handle_main_game_start(game_options_get());
	m_loading_checkpoint = false;
}

void achievement_manager::play_offline(void)
{
	error(_error_silent, "achievements: play_offline");
	disable_all_achievements();
	m_save_checkpoints_desired = false;
	m_earn_achievements_desired = false;
	set_state();
}

void achievement_manager::dropped_connection_continue_without_achievements(void)
{
	error(_error_silent, "achievements: dropped_connection_continue_without_achievements");
	play_offline();
}

void achievement_manager::hash_mismatch_continue_without_achievements(void)
{
	error(_error_silent, "achievements: hash_mismatch_continue_without_achievements");
	play_offline();
}

void achievement_manager::continue_without_achievements(void)
{
	play_offline();
}

void achievement_manager::send_event_to_achievements(s_achievement_event const *event)
{
	error(_error_silent, "achievements: send_event_to_achievements: %d", event->get_type());

	for (unsigned long i = 0; i < NUMBEROF(m_achievements); i++)
	{
		if (m_achievements[i]->is_possible())
		{
			m_achievements[i]->handle_event(event);

			if (m_achievements[i]->is_achieved())
			{
				error(_error_silent, "achievements: achievement detected: achievement_list.h: %d (h2v.spa.h: %d)", i, i + 1);
				m_live_interface->queue_achievement(i);
			}
		}
	}
}

void achievement_manager::update_player_minimum(void)
{
	if (user_interface_squad_get_player_count() < k_minimum_player_count)
	{
		error(_error_silent, "achievements: disabling breadth achievements: have %d players, need %d", user_interface_squad_get_player_count(), k_minimum_player_count);
		m_player_minimum_satisfied = false;
	}
}

void achievement_manager::handle_event_internal(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case _achievement_event_campaign_level_complete:
	{
		game_options const *options = game_options_get();
		short difficulty = 0;

		error(_error_silent, "achievements: campaign level complete. map id: %d, difficulty: %d", options->map_id, options->campaign_difficulty);

		bool new_difficulty = user_interface_controller_get_user_history()->add_campaign_map(options->map_id, options->campaign_difficulty, &difficulty);

		error(_error_silent, "achievements: campaign level complete.  new difficulty: %d", new_difficulty);

		if (new_difficulty)
		{
			s_achievement_event_new_campaign_difficulty difficulty_event(difficulty);

			send_event_to_achievements(&difficulty_event);
		}
		break;
	}
	case _achievement_event_multiplayer_level_complete:
	{
		update_player_minimum();

		real current_time = game_time_get_safe_in_seconds();
		bool time_satisfied = current_time - m_level_start_time > 30.0;
		game_options const *options = game_options_get();

		error(_error_silent, "achievements: multiplayer level complete. map id: %d, variant index: %d", options->map_id, options->game_variant.description_index);
		error(_error_silent, "achievements: multiplayer level complete.  player minimum satisfied: %d.  time now: %f, time at start: %f, time needed: %f, time satisfied: %d",
			m_player_minimum_satisfied, current_time, m_level_start_time, 30.0, time_satisfied);

		if (m_player_minimum_satisfied)
		{
			game_options const *current_options = game_options_get();
			bool all_maps_played = false;
			bool all_variants_played = false;

			user_interface_controller_get_user_history()->add_multiplayer_map(current_options->map_id, &current_options->game_variant, &all_maps_played, &all_variants_played);

			if (all_maps_played)
			{
				error(_error_silent, "achievements: all maps done");

				s_achievement_event maps_event(_achievement_event_all_maps_played);

				send_event_to_achievements(&maps_event);
			}

			if (all_variants_played)
			{
				error(_error_silent, "achievements: all variants done");

				s_achievement_event variants_event(_achievement_event_all_variants_played);

				send_event_to_achievements(&variants_event);
			}
		}
		break;
	}
	case _achievement_event_player_quit:
		if (game_time_get_safe_in_seconds() - m_level_start_time > 10.0)
		{
			update_player_minimum();
		}
		break;
	}
}

void achievement_manager::disable_all_achievements(void)
{
	error(_error_silent, "achievements: disable_all_achievements");

	for (long i = 0; i < k_achievement_count; i++)
	{
		m_achievements[i]->set_possible(false);
		m_achievements[i]->clear_achieved();
	}
}

void achievement_manager::start_next_level(void)
{
	m_live_interface->force_upload();
	start_level_chosen(true);
}

void achievement_manager::handle_main_game_start(game_options const *options)
{
	if (!m_earning_achievements)
	{
		error(_error_silent, "achievements: handle_main_game_start: achievements disabled");
		disable_all_achievements();
	}
	else
	{
		for (unsigned long i = 0; i < NUMBEROF(m_achievements); i++)
		{
			if (m_achievements[i]->is_multiplayer())
			{
				if (user_interface_guide_get()->has_multiplayer_privilege())
				{
					error(_error_silent, "achievements: handle_main_game_start: achievement %d enabled", i);
					m_achievements[i]->initialize_for_level(options, m_from_scratch);
				}
				else
				{
					error(_error_silent, "achievements: handle_main_game_start: achievement %d disabled", i);
					m_achievements[i]->set_possible(false);
				}
			}
			else
			{
				error(_error_silent, "achievements: handle_main_game_start: achievement %d enabled", i);
				m_achievements[i]->initialize_for_level(options, m_from_scratch);
			}

			m_achievements[i]->clear_achieved();
		}

		if (game_time_initialized())
		{
			m_level_start_time = game_time_get_safe_in_seconds();
		}
		else
		{
			m_level_start_time = 0.0f;
		}

		error(_error_silent, "achievements: time at level start: %f", m_level_start_time);
		m_player_minimum_satisfied = true;
	}
}

void achievement_manager::handle_live_signin_notification(bool signed_in)
{
	error(_error_silent, "achievements: handle_live_signin_notification: %d", signed_in);
	m_live = signed_in;
	m_saving_checkpoints = false;
	m_earning_achievements = false;
	m_live_interface->process_live_signin_state(signed_in);
}

void achievement_manager::handle_event(s_achievement_event const *event)
{
	if (m_live && m_earning_achievements)
	{
		send_event_to_achievements(event);
		handle_event_internal(event);
	}
}

e_achievement_checkpoint_mode achievement_manager::get_checkpoint_mode(void) const
{
	if (!m_earn_achievements_desired)
	{
		return _achievement_checkpoint_mode_disabled;
	}

	if (m_live)
	{
		return m_earning_achievements ? _achievement_checkpoint_mode_earning : _achievement_checkpoint_mode_not_earning;
	}

	return _achievement_checkpoint_mode_connection_lost;
}

void achievement_manager::update(void)
{
	m_live_interface->update();
}

bool achievement_manager::is_loading_checkpoint(void) const
{
	return m_loading_checkpoint;
}
