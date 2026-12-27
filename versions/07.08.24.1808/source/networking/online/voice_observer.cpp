/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/user_interface.h"
#include "math/real_math.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session_membership.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\voice_observer.cpp"

/* the first of the multiplayer sounds in the multiplayer globals */
enum e_sound_voice_radio_effect
{
	_sound_voice_radio_effect_push_to_talk_start = 0,
	_sound_voice_radio_effect_push_to_talk_end,
	_sound_voice_radio_effect_death_gurgle,

	k_sound_voice_radio_effect_count
};

static real const k_voice_default_proximity_inner_range = 8.0f;
static real const k_voice_proximity_falloff_distance = 1.5f;
static real const k_voice_wounded_time_seconds = 1.0f;
static real const k_voice_death_gurgle_window_seconds = 0.3f;

/* ---------- public code */

c_voice_observer::c_voice_observer()
{
	m_initialized = false;
}

void c_voice_observer::initialize()
{
	match_assert(THIS_FILE, 44, !m_initialized);

	m_incoming_voice_mask = 0;
	m_player_dead_mask = 0;
	m_player_proximity_mask = 0;
	m_player_push_to_talk_mask = 0;
	m_local_player_push_to_talk_start_time = 0;
	m_local_player_push_to_talk_last_talk_time = 0;
	csmemset(m_last_team_chat_time, 0, sizeof(m_last_team_chat_time));
	m_initialized = true;
}

void c_voice_observer::dispose()
{
	if (m_initialized)
	{
		m_initialized = false;
	}
}

void c_voice_observer::update()
{
	if (m_initialized)
	{
		if (voice_lifecycle_in_game())
		{
			update_local_player_death_gurgles();
			update_local_player_proximity_masks();
			update_local_player_push_to_talk_masks();
			update_local_player_dead_masks();
		}
		else if (voice_lifecycle_out_of_game())
		{
			update_local_players_out_of_game_incoming_voice_status();
		}
	}
}

unsigned long c_voice_observer::get_player_in_game_mask()
{
	unsigned long mask = 0;
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 98, voice_player_index_valid(local_player_index));

	if (m_initialized)
	{
		if (voice_lifecycle_in_game() && voice_player_is_valid_in_game(local_player_index))
		{
			player_datum const *player = voice_get_player_datum(local_player_index);
			if (player)
			{
				if (!player_is_alive_or_wounded(local_player_index))
				{
					unsigned long dead_mask = get_player_dead_mask();
					mask = dead_mask;
				}
				else
				{
					unsigned long proximity_mask = get_player_proximity_mask();
					unsigned long push_to_talk_mask = get_player_push_to_talk_mask();
					mask = proximity_mask | push_to_talk_mask;
				}
			}
		}
	}

	return mask;
}

unsigned long c_voice_observer::get_player_out_of_game_mask()
{
	unsigned long mask = 0;
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 140, voice_player_index_valid(local_player_index));

	if (m_initialized && voice_lifecycle_out_of_game())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		unsigned long player_mask = voice_get_player_mask();
		if (lifecycle == _voice_lifecycle_out_of_game_team_only)
		{
			if (TEST_FLAG(player_mask, local_player_index))
			{
				s_network_session_player const *session_players = voice_get_session_players();

				match_assert(THIS_FILE, 155, session_players);

				long local_team = session_players[local_player_index].current_player_data.team_index;
				for (long other_player_index = 0; other_player_index < k_maximum_voice_players; other_player_index++)
				{
					if (other_player_index != local_player_index && TEST_FLAG(player_mask, other_player_index))
					{
						long other_team = session_players[other_player_index].current_player_data.team_index;
						if (local_team != NONE && other_team != NONE && local_team == other_team)
						{
							SET_FLAG(mask, other_player_index, true);
						}
					}
				}
			}
		}
		else
		{
			mask = player_mask;
		}
	}

	return mask;
}

unsigned long c_voice_observer::get_player_proximity_mask()
{
	unsigned long mask = 0;

	if (m_initialized)
	{
		mask = m_player_proximity_mask;
	}

	return mask;
}

unsigned long c_voice_observer::get_player_push_to_talk_mask()
{
	unsigned long mask = 0;

	if (m_initialized)
	{
		mask = m_player_push_to_talk_mask;
	}

	return mask;
}

unsigned long c_voice_observer::get_player_dead_mask()
{
	unsigned long mask = 0;

	if (m_initialized)
	{
		mask = m_player_dead_mask;
	}

	return mask;
}

unsigned long c_voice_observer::get_incoming_voice_mask()
{
	unsigned long mask = 0;

	if (m_initialized)
	{
		mask = m_incoming_voice_mask;
	}

	return mask;
}

void c_voice_observer::set_local_listeners_to_incoming_remote_player_voice(
	long remote_player_index,
	e_voice_packet_header_flag header_flag)
{
	if (m_initialized && voice_lifecycle_in_game())
	{
		bool local_player_hears_voice = false;

		if (!voice_remote_player_has_voice(remote_player_index))
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:observer: attempting to set local listeners to non-registered remote player [%d]", remote_player_index));
		}
		else
		{
			long local_player_index = voice_get_local_player_index();
			bool valid_remote_in_game = voice_player_is_valid_in_game(remote_player_index);

			if (voice_player_index_valid(local_player_index) &&
				voice_player_is_valid_in_game(local_player_index) &&
				valid_remote_in_game)
			{
				bool is_team_chat = false;
				bool is_proximity;

				if (local_player_and_remote_player_not_muted(remote_player_index) &&
					local_player_hears_remote_player_in_game(remote_player_index, header_flag, &is_team_chat, &is_proximity))
				{
					if (is_team_chat)
					{
						m_last_team_chat_time[remote_player_index] = game_time_get();
					}

					local_player_hears_voice = true;
				}
			}
		}

		SET_FLAG(m_incoming_voice_mask, remote_player_index, local_player_hears_voice);
	}
}

/* ---------- private code */

real c_voice_observer::get_voice_proximity_range()
{
	return get_voice_proximity_inner_range() + k_voice_proximity_falloff_distance;
}

real c_voice_observer::get_voice_proximity_inner_range()
{
	hud_globals_definition const *hud_globals = hud_globals_get();
	real range = k_voice_default_proximity_inner_range;

	if (hud_globals)
	{
		range = hud_globals->defaults.motion_sensor_range;
	}

	return range;
}

void c_voice_observer::update_local_player_death_gurgles()
{
	unsigned long player_mask = voice_get_player_mask();
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 323, m_initialized);
	match_assert(THIS_FILE, 324, voice_lifecycle_in_game());

	for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
	{
		if (TEST_FLAG(player_mask, remote_player_index) &&
			local_player_index != remote_player_index &&
			voice_player_is_valid_in_game(remote_player_index) &&
			!player_is_alive_or_wounded(remote_player_index))
		{
			if (game_ticks_to_seconds((real)(game_time_get() - m_last_team_chat_time[remote_player_index])) < k_voice_death_gurgle_window_seconds)
			{
				if (voice_player_index_valid(local_player_index) &&
					TEST_FLAG(player_mask, local_player_index) &&
					voice_player_is_valid_in_game(local_player_index) &&
					players_can_team_chat(remote_player_index) &&
					!voice_get_mute(local_player_index, remote_player_index) &&
					!voice_get_mute(remote_player_index, local_player_index))
				{
					local_player_headset_effect(_sound_voice_radio_effect_death_gurgle);
				}
				m_last_team_chat_time[remote_player_index] = 0;
			}
		}
	}
}

void c_voice_observer::update_local_player_proximity_masks()
{
	unsigned long player_mask = voice_get_player_mask();
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 371, m_initialized);
	match_assert(THIS_FILE, 372, voice_lifecycle_in_game());

	m_player_proximity_mask = 0;

	if (voice_player_index_valid(local_player_index) && voice_player_is_valid_in_game(local_player_index))
	{
		real_point3d local_position;
		if (player_get_unit_body_position(local_player_index, &local_position, true))
		{
			for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
			{
				if (TEST_FLAG(player_mask, remote_player_index) &&
					local_player_index != remote_player_index &&
					voice_player_is_valid_in_game(remote_player_index))
				{
					real_point3d remote_position;
					if (player_get_unit_body_position(remote_player_index, &remote_position, true))
					{
						if (distance3d(&local_position, &remote_position) <= get_voice_proximity_range())
						{
							SET_FLAG(m_player_proximity_mask, remote_player_index, true);
						}
					}
				}
			}
		}
	}
}

bool c_voice_observer::players_can_team_chat(
	long remote_player_index)
{
	bool can_team_chat = false;
	s_network_session_player const *session_players = voice_get_session_players();
	long local_player_index = voice_get_local_player_index();
	unsigned long player_mask = voice_get_player_mask();

	match_assert(THIS_FILE, 420, local_player_index != NONE);
	match_assert(THIS_FILE, 421, remote_player_index != NONE);
	match_assert(THIS_FILE, 422, m_initialized);
	match_assert(THIS_FILE, 423, voice_lifecycle_in_game());

	if (TEST_FLAG(player_mask, local_player_index) &&
		TEST_FLAG(player_mask, remote_player_index) &&
		remote_player_index != local_player_index)
	{
		if (voice_game_has_teams())
		{
			if (voice_game_is_juggernaut())
			{
				if (!player_is_juggernaut(local_player_index) && !player_is_juggernaut(remote_player_index))
				{
					can_team_chat = true;
				}
			}
			else
			{
				long local_team = session_players[local_player_index].current_player_data.team_index;
				long remote_team = session_players[remote_player_index].current_player_data.team_index;
				if (local_team != NONE && remote_team != NONE && local_team == remote_team)
				{
					can_team_chat = true;
				}
			}
		}
		else
		{
			can_team_chat = true;
		}
	}

	return can_team_chat;
}

void c_voice_observer::update_local_player_push_to_talk_masks()
{
	long local_player_index = voice_get_local_player_index();
	s_network_session_player const *session_players = voice_get_session_players();

	match_assert(THIS_FILE, 475, m_initialized);
	match_assert(THIS_FILE, 476, voice_lifecycle_in_game());

	m_player_push_to_talk_mask = 0;

	if (session_players)
	{
		unsigned long player_mask = voice_get_player_mask();

		if (voice_player_index_valid(local_player_index) &&
			voice_player_has_voice_device(local_player_index) &&
			voice_player_is_valid_in_game(local_player_index))
		{
			player_datum const *player = voice_get_player_datum(local_player_index);
			if (player &&
				player->controller_index != k_no_controller &&
				player->user_index != NONE &&
				!user_interface_is_active_for_user(player->user_index))
			{
				update_local_player_push_to_talk_timers();
				if (local_player_push_to_talk_allowed())
				{
					for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
					{
						if (TEST_FLAG(player_mask, remote_player_index) &&
							local_player_index != remote_player_index &&
							voice_player_is_valid_in_game(remote_player_index))
						{
							bool can_chat = players_can_team_chat(remote_player_index);
							SET_FLAG(m_player_push_to_talk_mask, remote_player_index, can_chat);
						}
					}
				}
			}
		}
	}
}

void c_voice_observer::update_local_player_push_to_talk_timers()
{
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 560, m_initialized);
	match_assert(THIS_FILE, 561, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 562, voice_player_is_valid_in_game(local_player_index));
	match_assert(THIS_FILE, 563, voice_get_player_datum(local_player_index) != NULL);

	bool player_dead = !player_is_alive_or_wounded(local_player_index);
	long now = game_time_get();
	bool active = m_local_player_push_to_talk_start_time != 0;
	bool button_pressed = input_abstraction_get_button_frames(_controller0, _button_team_voice) > 0;

	if (!active)
	{
		if (button_pressed && !player_dead)
		{
			local_player_headset_effect(_sound_voice_radio_effect_push_to_talk_start);
			m_local_player_push_to_talk_start_time = now;
			m_local_player_push_to_talk_last_talk_time = now;
		}
	}
	else
	{
		bool timed_out = game_ticks_to_seconds((real)(now - m_local_player_push_to_talk_start_time)) >= g_network_configuration.voice.maximum_push_to_talk_time_seconds;
		if (timed_out || player_dead)
		{
			if (m_local_player_push_to_talk_last_talk_time != 0)
			{
				local_player_headset_effect(_sound_voice_radio_effect_push_to_talk_end);
				m_local_player_push_to_talk_last_talk_time = 0;
			}
			if (!button_pressed)
			{
				m_local_player_push_to_talk_start_time = 0;
			}
		}
		else if (button_pressed || voice_player_is_talking(local_player_index))
		{
			m_local_player_push_to_talk_last_talk_time = now;
		}
		else if (game_ticks_to_seconds((real)(now - m_local_player_push_to_talk_last_talk_time)) >= g_network_configuration.voice.push_to_talk_inactivity_threshold_seconds)
		{
			local_player_headset_effect(_sound_voice_radio_effect_push_to_talk_end);
			m_local_player_push_to_talk_start_time = 0;
			m_local_player_push_to_talk_last_talk_time = 0;
		}
	}
}

bool c_voice_observer::local_player_push_to_talk_allowed()
{
	bool ptt_allowed = false;
	long ptt_start_time = m_local_player_push_to_talk_start_time;
	long current_time = game_time_get();

	match_assert(THIS_FILE, 630, m_initialized);
	match_assert(THIS_FILE, 631, voice_player_index_valid(voice_get_local_player_index()));

	ptt_allowed = ptt_start_time != 0 && game_ticks_to_seconds((real)(unsigned long)(current_time - ptt_start_time)) < g_network_configuration.voice.maximum_push_to_talk_time_seconds;

	return ptt_allowed;
}

void c_voice_observer::update_local_player_dead_masks()
{
	long local_player_index = voice_get_local_player_index();
	s_network_session_player const *session_players = voice_get_session_players();
	unsigned long player_mask = voice_get_player_mask();

	match_assert(THIS_FILE, 646, m_initialized);
	match_assert(THIS_FILE, 647, voice_lifecycle_in_game());

	m_player_dead_mask = 0;

	if (session_players)
	{
		if (voice_player_index_valid(local_player_index) &&
			voice_player_is_valid_in_game(local_player_index) &&
			!player_is_alive_or_wounded(local_player_index))
		{
			for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
			{
				if (TEST_FLAG(player_mask, remote_player_index) &&
					local_player_index != remote_player_index &&
					voice_player_is_valid_in_game(remote_player_index) &&
					!player_is_alive_or_wounded(remote_player_index))
				{
					if (voice_game_has_teams())
					{
						if (voice_game_is_juggernaut())
						{
							if (!player_is_juggernaut(local_player_index) && !player_is_juggernaut(remote_player_index))
							{
								SET_FLAG(m_player_dead_mask, remote_player_index, true);
							}
						}
						else
						{
							long local_team = session_players[local_player_index].current_player_data.team_index;
							long remote_team = session_players[remote_player_index].current_player_data.team_index;
							if (local_team != NONE && remote_team != NONE && local_team == remote_team)
							{
								SET_FLAG(m_player_dead_mask, remote_player_index, true);
							}
						}
					}
					else
					{
						SET_FLAG(m_player_dead_mask, remote_player_index, true);
					}
				}
			}
		}
	}
}

void c_voice_observer::update_local_players_out_of_game_incoming_voice_status()
{
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 721, m_initialized);
	match_assert(THIS_FILE, 722, voice_lifecycle_out_of_game());

	m_incoming_voice_mask = 0;

	if (voice_player_index_valid(local_player_index))
	{
		for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
		{
			if (local_player_index != remote_player_index &&
				voice_player_has_voice_device(remote_player_index) &&
				voice_remote_player_has_voice(remote_player_index) &&
				local_player_and_remote_player_not_muted(remote_player_index) &&
				local_player_hears_remote_player_out_of_game(remote_player_index))
			{
				SET_FLAG(m_incoming_voice_mask, remote_player_index, true);
			}
		}
	}
}

bool c_voice_observer::local_player_hears_remote_player_out_of_game(
	long remote_player_index)
{
	bool hears_remote_player = false;
	long local_player_index = voice_get_local_player_index();
	e_voice_lifecycle voice_lifecycle = voice_get_lifecycle();

	match_assert(THIS_FILE, 760, m_initialized);
	match_assert(THIS_FILE, 761, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 762, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 763, voice_lifecycle_out_of_game());

	if (voice_lifecycle == _voice_lifecycle_out_of_game_team_only)
	{
		s_network_session_player const *session_players = voice_get_session_players();
		unsigned long active_player_mask = voice_get_player_mask();
		if (TEST_FLAG(active_player_mask, local_player_index) && TEST_FLAG(active_player_mask, remote_player_index))
		{
			match_assert(THIS_FILE, 775, session_players);

			long local_team = session_players[local_player_index].current_player_data.team_index;
			long remote_team = session_players[remote_player_index].current_player_data.team_index;
			if (local_team != NONE && remote_team != NONE && local_team == remote_team)
			{
				hears_remote_player = true;
			}
		}
	}
	else
	{
		hears_remote_player = true;
	}

	return hears_remote_player;
}

bool c_voice_observer::local_player_hears_remote_player_in_game(
	long remote_player_index,
	e_voice_packet_header_flag header_flag,
	bool *is_team_chat,
	bool *is_proximity)
{
	bool hears_remote_player = false;
	long local_player_index = voice_get_local_player_index();
	s_network_session_player const *session_players = voice_get_session_players();

	match_assert(THIS_FILE, 807, is_team_chat);
	match_assert(THIS_FILE, 808, is_proximity);
	match_assert(THIS_FILE, 809, m_initialized);
	match_assert(THIS_FILE, 810, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 811, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 812, voice_lifecycle_in_game());

	*is_team_chat = false;
	*is_proximity = false;

	if (session_players)
	{
		unsigned long proximity_mask = get_player_proximity_mask();

		match_assert(THIS_FILE, 821, voice_player_is_valid_in_game(local_player_index));
		match_assert(THIS_FILE, 822, voice_player_is_valid_in_game(remote_player_index));

		if (!player_is_alive_or_wounded(local_player_index) && !player_is_alive_or_wounded(remote_player_index))
		{
			hears_remote_player = true;
		}
		else if (player_is_alive_or_wounded(remote_player_index))
		{
			if (header_flag == _voice_packet_header_flag_push_to_talk)
			{
				if (voice_game_has_teams())
				{
					if (voice_game_is_juggernaut())
					{
						if (!player_is_juggernaut(local_player_index) && !player_is_juggernaut(remote_player_index))
						{
							hears_remote_player = true;
							*is_team_chat = true;
						}
					}
					else
					{
						long local_team = session_players[local_player_index].current_player_data.team_index;
						long remote_team = session_players[remote_player_index].current_player_data.team_index;
						if (local_team != NONE && remote_team != NONE && local_team == remote_team)
						{
							hears_remote_player = true;
							*is_team_chat = true;
						}
					}
				}
				else
				{
					hears_remote_player = true;
					*is_team_chat = true;
				}
			}

			if (!hears_remote_player && TEST_FLAG(proximity_mask, remote_player_index))
			{
				hears_remote_player = true;
				*is_proximity = true;
			}
		}
	}

	return hears_remote_player;
}

bool c_voice_observer::local_player_and_remote_player_not_muted(
	long remote_player_index)
{
	bool not_muted = false;
	long local_player_index = voice_get_local_player_index();

	match_assert(THIS_FILE, 892, m_initialized);
	match_assert(THIS_FILE, 893, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 894, voice_player_index_valid(remote_player_index));

	if (!voice_get_mute(local_player_index, remote_player_index) &&
		!voice_get_mute(remote_player_index, local_player_index))
	{
		not_muted = true;
	}

	return not_muted;
}

bool c_voice_observer::player_is_alive_or_wounded(
	long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 911, player_index != NONE);
	match_assert(THIS_FILE, 912, voice_player_index_valid(player_index));

	if (voice_player_is_valid_in_game(player_index))
	{
		player_datum const *player = voice_get_player_datum(player_index);
		if (player)
		{
			if (player->unit_index == NONE)
			{
				if (player->dead_unit_index != NONE)
				{
					unit_datum const *dead_unit = (unit_datum const *)object_get_and_verify_type(player->dead_unit_index, _object_mask_unit);
					if (game_ticks_to_seconds((real)(game_time_get() - dead_unit->unit.time_of_death)) <= k_voice_wounded_time_seconds)
					{
						result = true;
					}
				}
			}
			else
			{
				result = true;
			}
		}
	}

	return result;
}

bool c_voice_observer::player_get_unit_body_position(
	long player_index,
	real_point3d *position,
	bool include_dead)
{
	bool result = false;

	match_assert(THIS_FILE, 958, voice_player_index_valid(player_index));
	match_assert(THIS_FILE, 959, position);

	if (voice_player_is_valid_in_game(player_index))
	{
		player_datum const *player = voice_get_player_datum(player_index);
		if (player)
		{
			long unit_index = NONE;
			if (player->unit_index != NONE)
			{
				unit_index = player->unit_index;
			}
			else if (include_dead && player->dead_unit_index != NONE)
			{
				unit_index = player->dead_unit_index;
			}

			if (unit_index != NONE)
			{
				unit_get_body_position(unit_index, position);
				result = true;
			}
		}
	}

	return result;
}

void c_voice_observer::local_player_headset_effect(
	long radio_effect_index)
{
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, scenario_get_game_globals()->multiplayer_globals.index);

	match_assert(THIS_FILE, 536, multiplayer_globals);

	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

	match_assert(THIS_FILE, 538, IN_RANGE(radio_effect_index, 0, k_sound_voice_radio_effect_count-1));
	match_assert(THIS_FILE, 539, runtime_data);

	if (radio_effect_index < runtime_data->multiplayer_sounds.count)
	{
		long sound_index = TAG_BLOCK_GET_ELEMENT(&runtime_data->multiplayer_sounds, radio_effect_index, tag_reference)->index;
		if (sound_index != NONE)
		{
			unspatialized_impulse_sound_new(sound_index, 1.0f);
		}
	}
}
