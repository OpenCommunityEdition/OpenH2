#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "achievements/achievement_base.h"
#include "achievement_mcc.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "interface/terminal.h"
#include "game/game_options.h"
#include "networking/panorama/panorama_user_history.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "objects/objects.h"
#include "units/units.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_manager.cpp"

long vehicle_get_driver(long vehicle_index);
extern bool debug_achievements;
void player_award_achievement(long player_index, long achievement_index);

inline void *operator new(size_t size, char const *file, long line) noexcept
{
	return debug_malloc(size, 0, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line) noexcept
{
	debug_free(pointer, file, line);
}

struct s_achievement_event_vehicle_entry : s_achievement_event
{
	s_achievement_event_vehicle_entry(long vehicle_index, long player_index) :
		s_achievement_event((e_achievement_event_type)16),
		vehicle_index(vehicle_index),
		player_index(player_index)
	{
	}

	long vehicle_index;
	long player_index;
};

achievement_manager *achievement_manager::get(void)
{
	return m_singleton;
}

void achievement_handle_vehicle_entry(long unit_index, long vehicle_index)
{
	if (game_is_campaign())
	{
		unit_datum *unit = unit_try_and_get(unit_index);
		if (unit && unit->unit.player_index != NONE && object_get_type(vehicle_index) == _object_type_vehicle
			&& vehicle_get_driver(vehicle_index) == unit_index)
		{
			s_achievement_event_vehicle_entry event(vehicle_index, unit->unit.player_index);
			achievement_manager::get()->handle_event(&event, unit->unit.player_index);
		}
	}
}

void achievement_manager::initialize(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: manager initialize");
	}
	match_assert(THIS_FILE, 52, !m_singleton);
	m_singleton = new (THIS_FILE, 53) achievement_manager;
}

void achievement_manager::set_state(void)
{
	m_saving_checkpoints = m_save_checkpoints_desired;
	m_earning_achievements = m_earn_achievements_desired;
	if (debug_achievements)
	{
		error(_error_silent, "achievements: set_state: saving checkpoints: %d, earning achievements: %d", m_saving_checkpoints, m_earning_achievements);
	}
}

void achievement_manager::start_level_chosen(bool save_checkpoints)
{
	m_live = true;
	if (debug_achievements)
	{
		error(_error_silent, "achievements: start_level_chosen: live: %d", m_live);
	}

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
}

void achievement_manager::checkpoint_loaded(bool valid)
{
	m_live = true;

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
	m_loading_checkpoint = false;
}

void achievement_manager::play_offline(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: play_offline");
	}
	m_save_checkpoints_desired = false;
	m_earn_achievements_desired = false;
	set_state();
}

void achievement_manager::dropped_connection_continue_without_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: dropped_connection_continue_without_achievements");
	}
	play_offline();
}

void achievement_manager::hash_mismatch_continue_without_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: hash_mismatch_continue_without_achievements");
	}
	play_offline();
}

void achievement_manager::continue_without_achievements(void)
{
	play_offline();
}

void achievement_manager::disable_all_achievements(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: disable_all_achievements");
	}

	for (long i = 0; i < (size_t)m_achievements.get_count(); i++)
	{
		m_achievements[i]->set_possible(false);
		m_achievements[i]->clear_achieved();
	}
}

void achievement_manager::start_next_level(void)
{
	start_level_chosen(true);
}

void achievement_manager::handle_live_signin_notification(bool signed_in)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: handle_live_signin_notification: %d", signed_in);
	}
	m_live = signed_in;
	m_saving_checkpoints = false;
	m_earning_achievements = false;
}

e_achievement_checkpoint_mode achievement_manager::get_checkpoint_mode(void) const
{
	if (!m_earn_achievements_desired)
	{
		return _achievement_checkpoint_mode_disabled;
	}

	if (m_live)
	{
		return !m_earning_achievements ? _achievement_checkpoint_mode_not_earning : _achievement_checkpoint_mode_earning;
	}

	return _achievement_checkpoint_mode_connection_lost;
}

bool achievement_manager::is_loading_checkpoint(void) const
{
	return m_loading_checkpoint;
}

template<typename T>
static void delete_achievement_object(T *object, long line)
{
	if (object)
	{
		object->~T();
		debug_free(object, THIS_FILE, line);
	}
}

achievement_manager::~achievement_manager(void)
{
	for (long i = 0; i < m_achievements.get_count(); i++)
	{
		delete_achievement_object(m_achievements[i], 142);
		m_achievements[i] = NULL;
	}
}

void achievement_manager::dispose(void)
{
	if (debug_achievements)
	{
		error(_error_silent, "achievements: manager dispose");
	}
	match_assert(THIS_FILE, 64, m_singleton);
	delete_achievement_object(m_singleton, 65);
	m_singleton = NULL;
}

bool achievement_debug_enabled(void)
{
	return debug_achievements;
}

void achievement_manager::update(void)
{
}

void achievement_manager::update_local_player_indices(void)
{
	c_data_iterator<player_datum> players;
	long count = 0;

	players.begin(player_data);
	while (players.next() && count < k_number_of_users)
	{
		if (player_get(players.get_index())->controller_index != NONE)
		{
			m_local_player_indices[count++] = players.get_index();
		}
	}
}

void achievement_manager::update_player_minimum(void)
{
	long const k_minimum_player_count = 3;
	if (user_interface_squad_get_player_count() < k_minimum_player_count)
	{
		if (debug_achievements)
		{
			error(_error_silent, "achievements: disabling breadth achievements: have %d players, need %d", user_interface_squad_get_player_count(), k_minimum_player_count);
		}
		m_player_minimum_satisfied = false;
	}
}

void achievement_manager::handle_main_game_start(game_options const *options)
{
	update_local_player_indices();
	m_from_scratch = true;
	for (long i = 0; i < (size_t)m_achievements.get_count(); i++)
	{
		if (m_achievements[i]->is_multiplayer())
		{
			if (user_interface_guide_get()->has_multiplayer_privilege())
			{
				if (debug_achievements)
				{
					error(_error_silent, "achievements: handle_main_game_start: achievement %d enabled", i);
				}
				m_achievements[i]->initialize_for_level(options, m_from_scratch);
			}
			else
			{
				if (debug_achievements)
				{
					error(_error_silent, "achievements: handle_main_game_start: achievement %d disabled", i);
				}
				m_achievements[i]->set_possible(false);
			}
		}
		else
		{
			if (debug_achievements)
			{
				error(_error_silent, "achievements: handle_main_game_start: achievement %d enabled", i);
			}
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

	if (debug_achievements)
	{
		error(_error_silent, "achievements: time at level start: %f", m_level_start_time);
	}
	m_player_minimum_satisfied = true;
}

void achievement_manager::handle_event_internal(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case _achievement_event_campaign_level_complete:
	{
		game_options const *options = game_options_get();
		short difficulty = 0;

		if (debug_achievements)
		{
			error(_error_silent, "achievements: campaign level complete. map id: %d, difficulty: %d", options->map_id, options->campaign_difficulty);
		}

		bool new_difficulty = user_interface_controller_get_user_history()->add_campaign_map(options->map_id, options->campaign_difficulty, &difficulty);

		if (debug_achievements)
		{
			error(_error_silent, "achievements: campaign level complete.  new difficulty: %d", new_difficulty);
		}

		break;
	}
	case _achievement_event_multiplayer_level_complete:
	{
		update_player_minimum();

		real current_time = game_time_get_safe_in_seconds();
		bool time_satisfied = current_time - m_level_start_time > 30.0;
		if (debug_achievements)
		{
			game_options const *options = game_options_get();
			error(_error_silent, "achievements: multiplayer level complete. map id: %d, variant index: %d", options->map_id, options->game_variant.description_index);
			error(_error_silent, "achievements: multiplayer level complete.  player minimum satisfied: %d.  time now: %f, time at start: %f, time needed: %f, time satisfied: %d",
				m_player_minimum_satisfied, current_time, m_level_start_time, 30.0, time_satisfied);
		}

		if (m_player_minimum_satisfied)
		{
			game_options const *current_options = game_options_get();
			bool all_maps_played = false;
			bool all_variants_played = false;

			user_interface_controller_get_user_history()->add_multiplayer_map(current_options->map_id, &current_options->game_variant, &all_maps_played, &all_variants_played);

			if (all_maps_played)
			{
				if (debug_achievements)
				{
					error(_error_silent, "achievements: all maps done");
				}
			}

			if (all_variants_played)
			{
				if (debug_achievements)
				{
					error(_error_silent, "achievements: all variants done");
				}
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


extern char const *achievement_control_room_sound;
extern char const *achievement_music_sound;
extern char const *achievement_space_station_sound;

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
	for (long i = 0; i < k_number_of_users; i++)
	{
		m_achievements[i * 36 + 1] = new (THIS_FILE, 92) achievement_demon(1);
		m_achievements[i * 36 + 0] = new (THIS_FILE, 93) achievement_scarab();
		m_achievements[i * 36 + 2] = new (THIS_FILE, 94) achievement_specific_flavor(5, 3, 0);
		m_achievements[i * 36 + 3] = new (THIS_FILE, 95) achievement_silent_killer(7, 50);
		m_achievements[i * 36 + 4] = new (THIS_FILE, 96) achievement_ape_shiv();
		m_achievements[i * 36 + 5] = new (THIS_FILE, 97) achievement_complete_level_not_use_vehicle((e_map_id)305, 2);
		m_achievements[i * 36 + 6] = new (THIS_FILE, 98) achievement_complete_level_not_use_vehicle((e_map_id)501, 2);
		m_achievements[i * 36 + 7] = new (THIS_FILE, 99) achievement_six_pedals_four_directions();
		m_achievements[i * 36 + 8] = new (THIS_FILE, 100) achievement_betcha_cant_stick_it();
		m_achievements[i * 36 + 9] = new (THIS_FILE, 101) achievement_rex_sword();
		m_achievements[i * 36 + 10] = new (THIS_FILE, 102) achievement_specific_flavor(5, 1, 1);
		m_achievements[i * 36 + 11] = new (THIS_FILE, 103) achievement_grand_theft_halo();
		m_achievements[i * 36 + 12] = new (THIS_FILE, 104) achievement_specific_flavor(1, 6, 1);
		m_achievements[i * 36 + 13] = new (THIS_FILE, 105) achievement_specific_flavor(1, 3, 1);
		m_achievements[i * 36 + 14] = new (THIS_FILE, 106) achievement_specific_flavor(5, 2, 1);
		m_achievements[i * 36 + 15] = new (THIS_FILE, 107) achievement_hi_ben();
		m_achievements[i * 36 + 17] = new (THIS_FILE, 108) achievement_10_minutes();
		m_achievements[i * 36 + 18] = new (THIS_FILE, 109) achievement_field_goal();
		m_achievements[i * 36 + 16] = new (THIS_FILE, 110) achievement_sound_on_level(achievement_control_room_sound, (e_map_id)705);
		m_achievements[i * 36 + 19] = new (THIS_FILE, 111) achievement_sound_on_level(achievement_music_sound, (e_map_id)10);
		m_achievements[i * 36 + 20] = new (THIS_FILE, 112) achievement_sound_earned((e_map_id)301);
		m_achievements[i * 36 + 21] = new (THIS_FILE, 113) achievement_zanzibar();
		m_achievements[i * 36 + 22] = new (THIS_FILE, 114) achievement_hes_running_a_marathon();
		m_achievements[i * 36 + 23] = new (THIS_FILE, 115) achievement_why_am_i_here();
		m_achievements[i * 36 + 24] = new (THIS_FILE, 116) achievement_sound_on_level(achievement_space_station_sound, (e_map_id)105);
		m_achievements[i * 36 + 25] = new (THIS_FILE, 117) achievement_flying_heretic();
		m_achievements[i * 36 + 26] = new (THIS_FILE, 118) achievement_e_e_e();
		m_achievements[i * 36 + 27] = new (THIS_FILE, 119) achievement_sid_graffiti();
		m_achievements[i * 36 + 28] = new (THIS_FILE, 120) achievement_smiling_face();
		m_achievements[i * 36 + 29] = new (THIS_FILE, 121) achievement_hippo();
		m_achievements[i * 36 + 30] = new (THIS_FILE, 122) achievement_decorated_soldier(8);
		m_achievements[i * 36 + 31] = new (THIS_FILE, 123) achievement_ninja(5);
		m_achievements[i * 36 + 32] = new (THIS_FILE, 124) achievement_viral(0, true);
		m_achievements[i * 36 + 33] = new (THIS_FILE, 125) achievement_viral(1, true);
		m_achievements[i * 36 + 34] = new (THIS_FILE, 126) achievement_like_peanut_butter_and_chocolate();
		m_achievements[i * 36 + 35] = new (THIS_FILE, 127) achievement_id_iwhbyd();
		m_local_player_indices[i] = NONE;
	}
}

void achievement_manager::send_event_to_achievements(s_achievement_event const *event, long player_index)
{
	long const k_achievements_per_user = 36;
	long user_index;
	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (m_local_player_indices[user_index] == player_index)
		{
			break;
		}
	}

	if (user_index < k_number_of_users)
	{
		long const first = user_index * k_achievements_per_user;
		long const end = first + k_achievements_per_user;
		for (long i = first; i < end; i++)
		{
			achievement_base *achievement = m_achievements[i];
			if (achievement->is_possible())
			{
				achievement->handle_event(event);
				if (achievement->is_achieved())
				{
					if (debug_achievements)
					{
						error(_error_silent, "achievements: achievement detected: achievement_list.h: %d (h2v.spa.h: %d)", i, i + 1);
					}
					terminal_printf(global_real_argb_red, "get achievement: %i", i % k_achievements_per_user);
					player_award_achievement(player_index, i % k_achievements_per_user);
				}
			}
		}
	}
}

void achievement_manager::handle_event(s_achievement_event const *event, long player_index)
{
	if (player_index == NONE)
	{
		for (long i = 0; i < k_number_of_users; i++)
		{
			if (m_local_player_indices[i] != NONE)
			{
				send_event_to_achievements(event, m_local_player_indices[i]);
			}
		}
	}
	else
	{
		send_event_to_achievements(event, player_index);
	}
}
