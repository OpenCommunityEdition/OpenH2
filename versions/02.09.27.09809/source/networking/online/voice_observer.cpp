/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/voice_engine_xbox.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session_membership.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "sound/sound_math.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\networking\\online\\voice_observer.cpp"

enum
{
	k_voice_default_volume_base = -80,
	k_voice_default_volume_range = -1000
};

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
static real const k_voice_proximity_outer_volume_scale = 150.0f;
static real const k_voice_wounded_time_seconds = 1.0f;
static real const k_voice_death_gurgle_window_seconds = 0.3f;

static unsigned long const k_speaker_mix_bins[k_number_of_directional_speakers] =
{
	DSMIXBIN_FRONT_LEFT,
	DSMIXBIN_FRONT_RIGHT,
	DSMIXBIN_BACK_LEFT,
	DSMIXBIN_BACK_RIGHT,
	DSMIXBIN_FRONT_CENTER,
};

/* ---------- public code */

c_voice_observer::c_voice_observer()
{
	m_initialized = false;
}

void c_voice_observer::initialize()
{
	match_assert(THIS_FILE, 75, !m_initialized);

	csmemset(m_player_proximity_masks, 0, sizeof(m_player_proximity_masks));
	csmemset(m_player_push_to_talk_masks, 0, sizeof(m_player_push_to_talk_masks));
	csmemset(m_player_dead_masks, 0, sizeof(m_player_dead_masks));
	csmemset(m_player_incoming_voice_to_speakers_masks, 0, sizeof(m_player_incoming_voice_to_speakers_masks));
	csmemset(m_player_incoming_voice_to_headset_masks, 0, sizeof(m_player_incoming_voice_to_headset_masks));
	csmemset(m_local_player_push_to_talk_start_time, 0, sizeof(m_local_player_push_to_talk_start_time));
	csmemset(m_local_player_push_to_talk_last_talk_time, 0, sizeof(m_local_player_push_to_talk_last_talk_time));
	csmemset(m_last_team_chat_time, 0, sizeof(m_last_team_chat_time));
	m_volume_range = k_voice_default_volume_range;
	m_volume_base = k_voice_default_volume_base;
	m_proximity_spatialization_linear = true;
	m_spatialization_local_player_index = NONE;
	m_spatialization_remote_player_index = NONE;
	csmemset(m_spatialization_volumes, 0, sizeof(m_spatialization_volumes));
	csmemset(m_spatialization_mix_bins, 0, sizeof(m_spatialization_mix_bins));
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

unsigned long c_voice_observer::get_player_in_game_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 141, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		if (voice_lifecycle_in_game() && voice_player_is_valid_in_game(player_index))
		{
			player_datum const *player = voice_get_player_datum(player_index);
			if (player)
			{
				if (!player_is_alive_or_wounded(player_index))
				{
					unsigned long dead_mask = g_voice_observer.get_player_dead_mask(player_index);
					mask = dead_mask;
				}
				else
				{
					unsigned long proximity_mask = g_voice_observer.get_player_proximity_mask(player_index);
					unsigned long push_to_talk_mask = g_voice_observer.get_player_push_to_talk_mask(player_index);
					mask = proximity_mask | push_to_talk_mask;
				}
			}
		}
	}

	return mask;
}

unsigned long c_voice_observer::get_player_out_of_game_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 182, voice_player_index_valid(player_index));

	if (m_initialized && voice_lifecycle_out_of_game())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		unsigned long player_mask = voice_get_player_mask();
		if (lifecycle == _voice_lifecycle_out_of_game_team_only)
		{
			s_network_session_player const *session_players = voice_get_session_players();
			if (TEST_FLAG(player_mask, player_index))
			{
				long local_team = session_players[player_index].current_player_data.team_index;
				for (long other_player_index = 0; other_player_index < k_maximum_voice_players; other_player_index++)
				{
					if (other_player_index != player_index && TEST_FLAG(player_mask, other_player_index))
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

unsigned long c_voice_observer::get_player_proximity_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 236, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		mask = m_player_proximity_masks[player_index];
	}

	return mask;
}

unsigned long c_voice_observer::get_player_push_to_talk_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 251, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		mask = m_player_push_to_talk_masks[player_index];
	}

	return mask;
}

unsigned long c_voice_observer::get_player_dead_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 266, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		mask = m_player_dead_masks[player_index];
	}

	return mask;
}

unsigned long c_voice_observer::get_player_incoming_voice_to_speakers_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 281, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		mask = m_player_incoming_voice_to_speakers_masks[player_index];
	}

	return mask;
}

unsigned long c_voice_observer::get_player_incoming_voice_to_headset_mask(
	long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 296, voice_player_index_valid(player_index));

	if (m_initialized)
	{
		mask = m_player_incoming_voice_to_headset_masks[player_index];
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
		if (!voice_remote_player_has_voice(remote_player_index))
		{
			NETWORK_EVENT(_network_event_level_error, ("voice:observer: attempting to set local listeners to non-registered remote player [%d]", remote_player_index));
		}
		else
		{
			unsigned long local_player_mask = voice_get_local_player_mask();
			bool valid_remote_in_game = voice_player_is_valid_in_game(remote_player_index);
			s_remote_player_voice_destination remote_player_voice_destinations[k_maximum_voice_players] = { 0 };
			long voice_destination_count = 0;

			for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
			{
				e_voice_destination destination = _voice_destination_none;

				if (TEST_FLAG(local_player_mask, local_player_index) && voice_player_is_valid_in_game(local_player_index) && valid_remote_in_game)
				{
					e_voice_destination desired_destination = get_voice_desired_destination_in_game(local_player_index, remote_player_index, header_flag);
					e_voice_destination actual_destination = get_voice_actual_destination(local_player_index, remote_player_index, desired_destination);
					if (desired_destination == _voice_destination_headset)
					{
						m_last_team_chat_time[remote_player_index] = game_time_get();
					}
					if (actual_destination == _voice_destination_speakers_proximity)
					{
						remote_player_voice_destinations[voice_destination_count].distance = get_proximity_voice_distance(local_player_index, remote_player_index);
					}
					destination = actual_destination;
					if (actual_destination != _voice_destination_none)
					{
						SET_FLAG(m_incoming_voice_mask, remote_player_index, true);
					}
				}

				match_vassert(THIS_FILE, 380, voice_destination_count < NUMBEROF(remote_player_voice_destinations), "local_player_voice_destination_index < NUMBEROF(remote_player_voice_destination)");
				remote_player_voice_destinations[voice_destination_count].destination = destination;
				remote_player_voice_destinations[voice_destination_count].local_player_index = local_player_index;
				voice_destination_count++;
			}

			set_voice_destination(remote_player_index, remote_player_voice_destinations, voice_destination_count);
		}
	}
}

void c_voice_observer::set_volume_base(long volume_base)
{
	if (m_initialized)
	{
		m_volume_base = PIN(volume_base, DSBVOLUME_MIN, DSBVOLUME_MAX);
	}
}

void c_voice_observer::set_volume_range(long volume_range)
{
	if (m_initialized)
	{
		m_volume_range = PIN(volume_range, DSBVOLUME_MIN, DSBVOLUME_MAX);
	}
}

void c_voice_observer::set_proximity_spatalization_linear(bool linear)
{
	if (m_initialized)
	{
		m_proximity_spatialization_linear = linear;
	}
}

void c_voice_observer::set_spatialization_players(
	long local_player_index,
	long remote_player_index)
{
	if (voice_player_index_valid(local_player_index) && voice_player_index_valid(remote_player_index))
	{
		m_spatialization_local_player_index = local_player_index;
		m_spatialization_remote_player_index = remote_player_index;
	}
	else
	{
		error(_error_silent, "failed to set spatialization players");
	}
}

void c_voice_observer::print_spatalization_debug(
	c_static_string<256> *out_buffer)
{
	match_assert(THIS_FILE, 449, out_buffer);

	if (m_spatialization_local_player_index != NONE && m_spatialization_remote_player_index != NONE)
	{
		out_buffer->append_print("|nLOC %i|nREM %i|n", m_spatialization_local_player_index, m_spatialization_remote_player_index);
		out_buffer->append_print("%i     %i    |n", m_spatialization_volumes[0], m_spatialization_mix_bins[0]);
		out_buffer->append_print("%i     %i    |n", m_spatialization_volumes[1], m_spatialization_mix_bins[1]);
		out_buffer->append_print("%i     %i    |n", m_spatialization_volumes[2], m_spatialization_mix_bins[2]);
		out_buffer->append_print("%i     %i    |n", m_spatialization_volumes[3], m_spatialization_mix_bins[3]);
	}
}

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
	unsigned long local_player_mask = voice_get_local_player_mask();

	match_assert(THIS_FILE, 494, m_initialized);
	match_assert(THIS_FILE, 495, voice_lifecycle_in_game());

	for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
	{
		if (TEST_FLAG(player_mask, remote_player_index) &&
			!TEST_FLAG(local_player_mask, remote_player_index) &&
			voice_player_is_valid_in_game(remote_player_index) &&
			!player_is_alive_or_wounded(remote_player_index))
		{
			if (game_ticks_to_seconds((real)(game_time_get() - m_last_team_chat_time[remote_player_index])) < k_voice_death_gurgle_window_seconds)
			{
				for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
				{
					if (TEST_FLAG(player_mask, local_player_index) &&
						TEST_FLAG(local_player_mask, local_player_index) &&
						voice_player_is_valid_in_game(local_player_index) &&
						players_can_team_chat(local_player_index, remote_player_index) &&
						!voice_get_mute(local_player_index, remote_player_index) &&
						!voice_get_mute(remote_player_index, local_player_index))
					{
						local_player_headset_effect(local_player_index, _sound_voice_radio_effect_death_gurgle);
					}
				}
				m_last_team_chat_time[remote_player_index] = 0;
			}
		}
	}
}

void c_voice_observer::update_local_player_proximity_masks()
{
	unsigned long player_mask = voice_get_player_mask();
	unsigned long local_player_mask = voice_get_local_player_mask();

	match_assert(THIS_FILE, 546, m_initialized);
	match_assert(THIS_FILE, 547, voice_lifecycle_in_game());

	csmemset(m_player_proximity_masks, 0, sizeof(m_player_proximity_masks));

	for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
	{
		if (TEST_FLAG(local_player_mask, local_player_index) && voice_player_is_valid_in_game(local_player_index))
		{
			real_point3d local_position;
			if (player_get_unit_body_position(local_player_index, &local_position, true))
			{
				for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
				{
					if (TEST_FLAG(player_mask, remote_player_index) &&
						!TEST_FLAG(local_player_mask, remote_player_index) &&
						voice_player_is_valid_in_game(remote_player_index))
					{
						real_point3d remote_position;
						if (player_get_unit_body_position(remote_player_index, &remote_position, true))
						{
							if (distance3d(&local_position, &remote_position) <= get_voice_proximity_range())
							{
								SET_FLAG(m_player_proximity_masks[local_player_index], remote_player_index, true);
							}
						}
					}
				}
			}
		}
	}
}

bool c_voice_observer::players_can_team_chat(
	long local_player_index,
	long remote_player_index)
{
	bool can_team_chat = false;
	s_network_session_player const *session_players = voice_get_session_players();
	unsigned long local_player_mask = voice_get_local_player_mask();
	unsigned long player_mask = voice_get_player_mask();

	match_assert(THIS_FILE, 600, local_player_index != NONE);
	match_assert(THIS_FILE, 601, remote_player_index != NONE);
	match_assert(THIS_FILE, 602, m_initialized);
	match_assert(THIS_FILE, 603, voice_lifecycle_in_game());

	if (TEST_FLAG(player_mask, local_player_index) &&
		TEST_FLAG(player_mask, remote_player_index) &&
		TEST_FLAG(local_player_mask, local_player_index) &&
		!TEST_FLAG(local_player_mask, remote_player_index))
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
	unsigned long local_player_mask = voice_get_local_player_mask();
	s_network_session_player const *session_players = voice_get_session_players();

	match_assert(THIS_FILE, 656, m_initialized);
	match_assert(THIS_FILE, 657, voice_lifecycle_in_game());

	csmemset(m_player_push_to_talk_masks, 0, sizeof(m_player_push_to_talk_masks));

	if (session_players)
	{
		unsigned long player_mask = voice_get_player_mask();
		unsigned long device_connected_mask = voice_get_player_voice_device_connected_mask();

		for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
		{
			if (TEST_FLAG(local_player_mask, local_player_index) &&
				TEST_FLAG(device_connected_mask, local_player_index) &&
				voice_player_is_valid_in_game(local_player_index))
			{
				player_datum const *player = voice_get_player_datum(local_player_index);
				if (player &&
					player->controller_index != k_no_controller &&
					player->user_index != NONE &&
					!user_interface_is_active_for_user(player->user_index))
				{
					bool allowed = false;
					update_local_player_push_to_talk_timers(local_player_index, player->controller_index);
					allowed = local_player_push_to_talk_allowed(local_player_index);
					if (allowed)
					{
						for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
						{
							if (TEST_FLAG(player_mask, remote_player_index) &&
								!TEST_FLAG(local_player_mask, remote_player_index) &&
								voice_player_is_valid_in_game(remote_player_index))
							{
								bool can_chat = players_can_team_chat(local_player_index, remote_player_index);
								SET_FLAG(m_player_push_to_talk_masks[local_player_index], remote_player_index, can_chat);
							}
						}
					}
				}
			}
		}
	}
}

void c_voice_observer::local_player_headset_effect(
	long player_index,
	long radio_effect_index)
{
	long tag_index = NONE;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *mp_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_globals_def = TAG_BLOCK_GET_ELEMENT(&mp_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

	match_assert(THIS_FILE, 723, player_index != NONE);
	match_assert(THIS_FILE, 724, IN_RANGE(radio_effect_index, 0, k_sound_voice_radio_effect_count-1));

	if (radio_effect_index < runtime_globals_def->multiplayer_sounds.count)
	{
		tag_index = TAG_BLOCK_GET_ELEMENT(&runtime_globals_def->multiplayer_sounds, radio_effect_index, tag_reference)->index;
		if (tag_index != NONE)
		{
			local_player_play_sound_through_headset(player_index, tag_index);
		}
	}
}

void c_voice_observer::local_player_play_sound_through_headset(
	long player_index,
	long tag_index)
{
	e_controller_index controller_index = voice_get_player_controller_index(player_index);
	if (controller_index != k_no_controller)
	{
		e_voice_output_setting output_preference = voice_get_controller_output_preference(controller_index);
		unsigned long device_connected_mask = voice_get_player_voice_device_connected_mask();
		if (output_preference != _voice_output_setting_disabled && user_interface_controller_voice_allowed(controller_index))
		{
			if (output_preference == _voice_output_setting_speakers || !TEST_FLAG(device_connected_mask, player_index))
			{
				unspatialized_impulse_sound_new(tag_index, 1.0f);
			}
			else
			{
				e_controller_index player_controller = k_no_controller;

				match_assert(THIS_FILE, 766, player_index != NONE);
				match_assert(THIS_FILE, 767, tag_index != NONE);

				player_controller = voice_get_player_controller_index(player_index);
				if (player_controller != k_no_controller)
				{
					string_id playback_label;
					switch (player_controller)
					{
					case _controller0:
						playback_label = _string_id_controller_0_headset;
						break;
					case _controller1:
						playback_label = _string_id_controller_1_headset;
						break;
					case _controller2:
						playback_label = _string_id_controller_2_headset;
						break;
					case _controller3:
						playback_label = _string_id_controller_3_headset;
						break;
					default:
						match_unreachable(THIS_FILE, 788);
						break;
					}

					c_game_sound_impulse_parameters(tag_index, 1.0f).set_playback_label(playback_label).submit_unspatialized_sound();
				}
			}
		}
	}
}

void c_voice_observer::update_local_player_push_to_talk_timers(
	long player_index,
	e_controller_index controller_index)
{
	gamepad_state const *state = input_get_gamepad_state((short)controller_index);

	match_assert(THIS_FILE, 807, m_initialized);
	match_assert(THIS_FILE, 808, voice_player_index_valid(player_index));
	match_assert(THIS_FILE, 809, voice_player_is_valid_in_game(player_index));
	match_assert(THIS_FILE, 810, voice_get_player_datum(player_index) != NULL);
	match_assert(THIS_FILE, 811, controller_index != k_no_controller);

	if (state)
	{
		bool player_dead = !player_is_alive_or_wounded(player_index);
		long now = game_time_get();
		bool active = m_local_player_push_to_talk_start_time[player_index] != 0;
		bool button_pressed = state->button_frames[_gamepad_analog_button_white] > 0 || state->button_frames[_gamepad_binary_button_dpad_up] > 0;

		if (!active)
		{
			if (button_pressed && !player_dead)
			{
				local_player_headset_effect(player_index, _sound_voice_radio_effect_push_to_talk_start);
				m_local_player_push_to_talk_start_time[player_index] = now;
				m_local_player_push_to_talk_last_talk_time[player_index] = now;
			}
		}
		else
		{
			bool timed_out = game_ticks_to_seconds((real)(now - m_local_player_push_to_talk_start_time[player_index])) >= g_network_configuration.voice.maximum_push_to_talk_time_seconds;
			if (timed_out || player_dead)
			{
				if (m_local_player_push_to_talk_last_talk_time[player_index] != 0)
				{
					local_player_headset_effect(player_index, _sound_voice_radio_effect_push_to_talk_end);
					m_local_player_push_to_talk_last_talk_time[player_index] = 0;
				}
				if (!button_pressed)
				{
					m_local_player_push_to_talk_start_time[player_index] = 0;
				}
			}
			else if (button_pressed || voice_player_is_talking(player_index))
			{
				m_local_player_push_to_talk_last_talk_time[player_index] = now;
			}
			else if (game_ticks_to_seconds((real)(now - m_local_player_push_to_talk_last_talk_time[player_index])) >= g_network_configuration.voice.push_to_talk_inactivity_threshold_seconds)
			{
				local_player_headset_effect(player_index, _sound_voice_radio_effect_push_to_talk_end);
				m_local_player_push_to_talk_start_time[player_index] = 0;
				m_local_player_push_to_talk_last_talk_time[player_index] = 0;
			}
		}
	}
}

bool c_voice_observer::local_player_push_to_talk_allowed(
	long player_index)
{
	bool ptt_allowed = false;
	long ptt_start_time = m_local_player_push_to_talk_start_time[player_index];
	long current_time = game_time_get();

	match_assert(THIS_FILE, 881, m_initialized);
	match_assert(THIS_FILE, 882, voice_player_index_valid(player_index));

	ptt_allowed = ptt_start_time != 0 && game_ticks_to_seconds((real)(unsigned long)(current_time - ptt_start_time)) < g_network_configuration.voice.maximum_push_to_talk_time_seconds;

	return ptt_allowed;
}

void c_voice_observer::update_local_player_dead_masks()
{
	unsigned long local_player_mask = voice_get_local_player_mask();
	s_network_session_player const *session_players = voice_get_session_players();
	unsigned long player_mask = voice_get_player_mask();

	match_assert(THIS_FILE, 897, m_initialized);
	match_assert(THIS_FILE, 898, voice_lifecycle_in_game());

	csmemset(m_player_dead_masks, 0, sizeof(m_player_dead_masks));

	if (session_players)
	{
		for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
		{
			if (TEST_FLAG(local_player_mask, local_player_index) &&
				voice_player_is_valid_in_game(local_player_index) &&
				!player_is_alive_or_wounded(local_player_index))
			{
				for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
				{
					if (TEST_FLAG(player_mask, remote_player_index) &&
						!TEST_FLAG(local_player_mask, remote_player_index) &&
						voice_player_is_valid_in_game(remote_player_index) &&
						!player_is_alive_or_wounded(remote_player_index))
					{
						if (voice_game_has_teams())
						{
							if (voice_game_is_juggernaut())
							{
								if (!player_is_juggernaut(local_player_index) && !player_is_juggernaut(remote_player_index))
								{
									SET_FLAG(m_player_dead_masks[local_player_index], remote_player_index, true);
								}
							}
							else
							{
								long local_team = session_players[local_player_index].current_player_data.team_index;
								long remote_team = session_players[remote_player_index].current_player_data.team_index;
								if (local_team != NONE && remote_team != NONE && local_team == remote_team)
								{
									SET_FLAG(m_player_dead_masks[local_player_index], remote_player_index, true);
								}
							}
						}
						else
						{
							SET_FLAG(m_player_dead_masks[local_player_index], remote_player_index, true);
						}
					}
				}
			}
		}
	}
}

void c_voice_observer::update_local_players_out_of_game_incoming_voice_status()
{
	unsigned long local_player_mask = voice_get_local_player_mask();
	unsigned long device_connected_mask = voice_get_player_voice_device_connected_mask();

	match_assert(THIS_FILE, 976, m_initialized);
	match_assert(THIS_FILE, 977, voice_lifecycle_out_of_game());

	m_incoming_voice_mask = 0;

	for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
	{
		if (!TEST_FLAG(local_player_mask, remote_player_index) &&
			TEST_FLAG(device_connected_mask, remote_player_index) &&
			voice_remote_player_has_voice(remote_player_index))
		{
			s_remote_player_voice_destination remote_player_voice_destinations[k_maximum_voice_players] = { 0 };
			long voice_destination_count = 0;

			for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
			{
				e_voice_destination voice_actual_destination = _voice_destination_none;

				if (TEST_FLAG(local_player_mask, local_player_index))
				{
					e_voice_destination voice_desired_destination = get_voice_desired_destination_out_of_game(local_player_index, remote_player_index);

					voice_actual_destination = get_voice_actual_destination(local_player_index, remote_player_index, voice_desired_destination);
					if (voice_actual_destination != _voice_destination_none)
					{
						SET_FLAG(m_incoming_voice_mask, remote_player_index, true);
					}
				}

				match_vassert(THIS_FILE, 1003, voice_destination_count < NUMBEROF(remote_player_voice_destinations), "local_player_voice_destination_index < NUMBEROF(remote_player_voice_destination)");
				remote_player_voice_destinations[voice_destination_count].local_player_index = local_player_index;
				remote_player_voice_destinations[voice_destination_count].destination = voice_actual_destination;
				voice_destination_count++;
			}

			set_voice_destination(remote_player_index, remote_player_voice_destinations, voice_destination_count);
		}
	}
}

real c_voice_observer::get_proximity_voice_distance(
	long local_player_index,
	long remote_player_index)
{
	real_point3d local_position = { 0.0f };
	real_point3d player_remote_position = { 0.0f };
	real voice_distance = -1.0f;

	match_assert(THIS_FILE, 1040, m_initialized);
	match_assert(THIS_FILE, 1041, voice_lifecycle_in_game());
	match_assert(THIS_FILE, 1042, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1043, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 1044, voice_player_is_valid_in_game(local_player_index));
	match_assert(THIS_FILE, 1045, voice_player_is_valid_in_game(remote_player_index));

	if (player_get_unit_body_position(local_player_index, &local_position, true) &&
		player_get_unit_body_position(remote_player_index, &player_remote_position, false))
	{
		voice_distance = distance3d(&local_position, &player_remote_position);
	}

	return voice_distance;
}

e_voice_destination c_voice_observer::get_voice_desired_destination_out_of_game(
	long local_player_index,
	long remote_player_index)
{
	e_voice_destination destination = _voice_destination_none;
	e_voice_lifecycle voice_lifecycle = voice_get_lifecycle();

	match_assert(THIS_FILE, 1063, m_initialized);
	match_assert(THIS_FILE, 1064, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1065, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 1066, voice_lifecycle_out_of_game());

	if (voice_lifecycle == _voice_lifecycle_out_of_game_team_only)
	{
		s_network_session_player const *session_players = voice_get_session_players();
		unsigned long active_player_mask = voice_get_player_mask();
		if (TEST_FLAG(active_player_mask, local_player_index) && TEST_FLAG(active_player_mask, remote_player_index))
		{
			long local_team = session_players[local_player_index].current_player_data.team_index;
			long remote_team = session_players[remote_player_index].current_player_data.team_index;
			if (local_team != NONE && remote_team != NONE && local_team == remote_team)
			{
				destination = _voice_destination_headset;
			}
		}
	}
	else
	{
		destination = _voice_destination_headset;
	}

	return destination;
}

e_voice_destination c_voice_observer::get_voice_desired_destination_in_game(
	long local_player_index,
	long remote_player_index,
	e_voice_packet_header_flag header_flag)
{
	e_voice_destination destination = _voice_destination_none;
	s_network_session_player const *session_players = voice_get_session_players();

	match_assert(THIS_FILE, 1105, m_initialized);
	match_assert(THIS_FILE, 1106, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1107, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 1108, voice_lifecycle_in_game());

	if (session_players)
	{
		unsigned long proximity_mask = get_player_proximity_mask(local_player_index);

		match_assert(THIS_FILE, 1114, voice_player_is_valid_in_game(local_player_index));
		match_assert(THIS_FILE, 1115, voice_player_is_valid_in_game(remote_player_index));

		if (!player_is_alive_or_wounded(local_player_index) && !player_is_alive_or_wounded(remote_player_index))
		{
			destination = _voice_destination_speakers_global;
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
							destination = _voice_destination_headset;
						}
					}
					else
					{
						long local_team = session_players[local_player_index].current_player_data.team_index;
						long remote_team = session_players[remote_player_index].current_player_data.team_index;
						if (local_team != NONE && remote_team != NONE && local_team == remote_team)
						{
							destination = _voice_destination_headset;
						}
					}
				}
				else
				{
					destination = _voice_destination_headset;
				}
			}

			if (destination == _voice_destination_none && TEST_FLAG(proximity_mask, remote_player_index))
			{
				destination = _voice_destination_speakers_proximity;
			}
		}
	}

	return destination;
}

e_voice_destination c_voice_observer::get_voice_actual_destination(
	long local_player_index,
	long remote_player_index,
	e_voice_destination desired_destination)
{
	e_voice_destination actual_destination = _voice_destination_none;

	match_assert(THIS_FILE, 1184, m_initialized);
	match_assert(THIS_FILE, 1185, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1186, voice_player_index_valid(remote_player_index));

	if (voice_get_mute(local_player_index, remote_player_index) || voice_get_mute(remote_player_index, local_player_index))
	{
		actual_destination = _voice_destination_none;
	}
	else
	{
		switch (desired_destination)
		{
		case _voice_destination_none:
			actual_destination = _voice_destination_none;
			break;
		case _voice_destination_headset:
			{
				unsigned long device_connected_mask = voice_get_player_voice_device_connected_mask();
				if (TEST_FLAG(device_connected_mask, local_player_index))
				{
					actual_destination = _voice_destination_headset;
				}
				else
				{
					actual_destination = _voice_destination_speakers_global;
				}
			}
			break;
		case _voice_destination_speakers_global:
			actual_destination = _voice_destination_speakers_global;
			break;
		case _voice_destination_speakers_proximity:
			actual_destination = _voice_destination_speakers_proximity;
			break;
		}

		if (actual_destination != _voice_destination_none)
		{
			e_controller_index controller_index = voice_get_player_controller_index(local_player_index);
			if (controller_index == k_no_controller)
			{
				actual_destination = _voice_destination_none;
			}
			else
			{
				e_voice_output_setting output_preference = voice_get_controller_output_preference(controller_index);
				switch (output_preference)
				{
				case _voice_output_setting_speakers:
					if (actual_destination != _voice_destination_speakers_proximity)
					{
						actual_destination = _voice_destination_speakers_global;
					}
					break;
				case _voice_output_setting_headset:
					actual_destination = _voice_destination_headset;
					break;
				case _voice_output_setting_disabled:
					actual_destination = _voice_destination_none;
					break;
				}
			}
		}
	}

	if (actual_destination == _voice_destination_speakers_global || actual_destination == _voice_destination_speakers_proximity)
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		for (long other_local_player_index = 0; other_local_player_index < k_maximum_voice_players; other_local_player_index++)
		{
			if (TEST_FLAG(local_player_mask, other_local_player_index) && voice_get_mute(other_local_player_index, remote_player_index))
			{
				actual_destination = _voice_destination_none;
				break;
			}
		}
	}

	return actual_destination;
}

void c_voice_observer::set_voice_destination(
	long remote_player_index,
	s_remote_player_voice_destination *remote_player_voice_destinations,
	long voice_destination_count)
{
	bool global_speakers = false;
	long closest_proximity_index = NONE;
	unsigned long headset_player_mask = 0;

	match_assert(THIS_FILE, 1294, m_initialized);
	match_assert(THIS_FILE, 1295, voice_player_index_valid(remote_player_index));
	match_assert(THIS_FILE, 1296, remote_player_voice_destinations);
	match_assert(THIS_FILE, 1297, voice_destination_count <= k_network_maximum_players_per_session);

	for (long index = 0; index < voice_destination_count; index++)
	{
		s_remote_player_voice_destination *entry = &remote_player_voice_destinations[index];

		SET_FLAG(headset_player_mask, entry->local_player_index, entry->destination == _voice_destination_headset);

		if (entry->destination == _voice_destination_speakers_global ||
			entry->destination == _voice_destination_speakers_proximity)
		{
			SET_FLAG(m_player_incoming_voice_to_speakers_masks[entry->local_player_index], remote_player_index, true);
			if (entry->destination == _voice_destination_speakers_global)
			{
				global_speakers = true;
			}
			else if (!global_speakers && entry->destination == _voice_destination_speakers_proximity)
			{
				if (closest_proximity_index == NONE || remote_player_voice_destinations[closest_proximity_index].distance > entry->distance)
				{
					closest_proximity_index = index;
				}
			}
		}
		else
		{
			SET_FLAG(m_player_incoming_voice_to_speakers_masks[entry->local_player_index], remote_player_index, false);
		}
	}

	set_voice_destination_headset(headset_player_mask, remote_player_index);

	if (global_speakers)
	{
		set_voice_destination_speakers(NONE, remote_player_index, _voice_destination_speakers_global);
	}
	else if (closest_proximity_index != NONE)
	{
		set_voice_destination_speakers(remote_player_voice_destinations[closest_proximity_index].local_player_index, remote_player_index, _voice_destination_speakers_proximity);
	}
	else
	{
		set_voice_destination_speakers(NONE, remote_player_index, _voice_destination_none);
	}
}

void c_voice_observer::set_voice_destination_headset(
	unsigned long local_player_mask,
	long remote_player_index)
{
	unsigned long controller_mask = 0;

	match_assert(THIS_FILE, 1368, m_initialized);
	match_assert(THIS_FILE, 1369, voice_player_index_valid(remote_player_index));

	for (long local_player_index = 0; local_player_index < k_maximum_voice_players; local_player_index++)
	{
		e_controller_index controller_index = voice_get_player_controller_index(local_player_index);

		if (TEST_FLAG(local_player_mask, local_player_index))
		{
			SET_FLAG(m_player_incoming_voice_to_headset_masks[local_player_index], remote_player_index, true);
			if (controller_index != k_no_controller)
			{
				SET_FLAG(controller_mask, controller_index, true);
			}
		}
		else
		{
			SET_FLAG(m_player_incoming_voice_to_headset_masks[local_player_index], remote_player_index, false);
		}
	}

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		if (TEST_FLAG(controller_mask, controller_index))
		{
			_DSMIXBINVOLUMEPAIR volume_pair = { 0 };
			_DSMIXBINS mix_bin = { 0 };

			mix_bin.dwMixBinCount = 1;
			mix_bin.lpMixBinVolumePairs = &volume_pair;
			volume_pair.dwMixBin = DSMIXBIN_FRONT_CENTER;
			volume_pair.lVolume = 0;

			g_voice_engine.set_mix_bin_mapping(remote_player_index, XHV_PLAYBACK_TO_SPEAKERS, &mix_bin);
			g_voice_engine.set_playback_priority(remote_player_index, controller_index, XHV_PLAYBACK_PRIORITY_MAX);
		}
		else
		{
			g_voice_engine.set_playback_priority(remote_player_index, controller_index, XHV_PLAYBACK_PRIORITY_NEVER);
		}
	}
}

void c_voice_observer::set_voice_destination_speakers(
	long local_player_index,
	long remote_player_index,
	e_voice_destination destination)
{
	match_assert(THIS_FILE, 1432, m_initialized);
	match_assert(THIS_FILE, 1433, voice_player_index_valid(remote_player_index));

	if (destination == _voice_destination_none)
	{
		g_voice_engine.set_playback_priority(remote_player_index, XHV_PLAYBACK_TO_SPEAKERS, XHV_PLAYBACK_PRIORITY_NEVER);
	}
	else
	{
		if (destination == _voice_destination_speakers_global)
		{
			_DSMIXBINS mix_bins = { 0 };
			_DSMIXBINVOLUMEPAIR volume_pairs[k_number_of_positional_speakers] = { 0 };

			mix_bins.dwMixBinCount = 3;
			mix_bins.lpMixBinVolumePairs = volume_pairs;
			volume_pairs[0].dwMixBin = DSMIXBIN_FRONT_LEFT;
			volume_pairs[1].dwMixBin = DSMIXBIN_FRONT_RIGHT;
			volume_pairs[2].dwMixBin = DSMIXBIN_FRONT_CENTER;
			volume_pairs[0].lVolume = 0;
			volume_pairs[1].lVolume = 0;
			volume_pairs[2].lVolume = 0;

			g_voice_engine.set_mix_bin_mapping(remote_player_index, XHV_PLAYBACK_TO_SPEAKERS, &mix_bins);
		}
		else if (destination == _voice_destination_speakers_proximity)
		{
			real_point3d remote_player_position = { 0.0f };

			match_assert(THIS_FILE, 1464, voice_player_index_valid(local_player_index));
			match_assert(THIS_FILE, 1465, voice_player_is_valid_in_game(remote_player_index));
			match_assert(THIS_FILE, 1466, voice_player_is_valid_in_game(local_player_index));

			if (player_get_unit_body_position(remote_player_index, &remote_player_position, false))
			{
				_DSMIXBINS mix_bins = { 0 };
				_DSMIXBINVOLUMEPAIR volume_pair[k_number_of_positional_speakers] = { 0 };

				mix_bins.lpMixBinVolumePairs = volume_pair;
				set_spatialized_mix_bin_volume_pairs_by_positions(local_player_index, &mix_bins, volume_pair, &remote_player_position);

				if (m_spatialization_local_player_index != NONE &&
					m_spatialization_remote_player_index != NONE &&
					m_spatialization_local_player_index == local_player_index &&
					m_spatialization_remote_player_index == remote_player_index)
				{
					csmemset(m_spatialization_volumes, 0, sizeof(m_spatialization_volumes));
					csmemset(m_spatialization_mix_bins, 0, sizeof(m_spatialization_mix_bins));
					for (long index = 0; index < k_number_of_positional_speakers; index++)
					{
						m_spatialization_volumes[index] = volume_pair[index].lVolume;
						m_spatialization_mix_bins[index] = volume_pair[index].dwMixBin;
					}
				}

				g_voice_engine.set_mix_bin_mapping(remote_player_index, XHV_PLAYBACK_TO_SPEAKERS, &mix_bins);
			}
		}

		g_voice_engine.set_playback_priority(remote_player_index, XHV_PLAYBACK_TO_SPEAKERS, XHV_PLAYBACK_PRIORITY_MAX);
	}
}

void c_voice_observer::set_spatialized_mix_bin_volume_pairs_by_positions(
	long local_player_index,
	_DSMIXBINS *mix_bin,
	_DSMIXBINVOLUMEPAIR *volume_pairs,
	real_point3d const *remote_player_position)
{
	s_sound_listener const *sound_listener = NULL;
	player_datum const *local_player = NULL;

	match_assert(THIS_FILE, 1521, m_initialized);
	match_assert(THIS_FILE, 1522, mix_bin);
	match_assert(THIS_FILE, 1523, mix_bin->lpMixBinVolumePairs);
	match_assert(THIS_FILE, 1524, volume_pairs);
	match_assert(THIS_FILE, 1525, remote_player_position);

	local_player = voice_get_player_datum(local_player_index);
	if (local_player && local_player->user_index != NONE)
	{
		sound_listener = sound_manager_get_listener(local_player->user_index);
	}

	if (sound_listener && sound_listener->valid)
	{
		real_vector3d relative_pos = { 0.0f };
		c_static_array<real, k_number_of_directional_speakers> five_speaker_gains;
		long skip_index = 0;
		real lowest_speaker_gain = 0.0f;
		c_static_array<real, k_number_of_positional_speakers> speaker_gains;
		long index = 0;
		long four_speaker_index = 0;
		real distance_volume = 0.0f;
		real remote_distance = 0.0f;
		real_point3d temp_point;

		matrix4x3_inverse_transform_point(&sound_listener->matrix, remote_player_position, &temp_point);
		relative_pos = *(real_vector3d *)&temp_point;

		remote_distance = magnitude3d(&relative_pos);
		if (remote_distance > get_voice_proximity_inner_range())
		{
			real outer_distance = remote_distance - get_voice_proximity_inner_range();
			distance_volume =
				m_volume_base * remote_distance / get_voice_proximity_range() +
				m_volume_base * k_voice_proximity_outer_volume_scale * outer_distance / get_voice_proximity_inner_range();
		}
		else
		{
			distance_volume = m_volume_base * remote_distance / get_voice_proximity_range();
		}

		normalize3d(&relative_pos);
		calculate_positional_plus_center_speaker_gain(&relative_pos, &five_speaker_gains, m_proximity_spatialization_linear);

		lowest_speaker_gain = five_speaker_gains[0];
		for (index = 0; index < k_number_of_directional_speakers; index++)
		{
			if (lowest_speaker_gain > five_speaker_gains[index])
			{
				lowest_speaker_gain = five_speaker_gains[index];
				skip_index = index;
			}
		}

		for (index = 0; index < k_number_of_directional_speakers; index++)
		{
			if (index != skip_index)
			{
				speaker_gains[four_speaker_index] = five_speaker_gains[index];
				volume_pairs[four_speaker_index].dwMixBin = k_speaker_mix_bins[index];
				four_speaker_index++;
			}
		}

		match_vassert(THIS_FILE, 1594, four_speaker_index == k_number_of_positional_speakers, "four_speaker_count == k_number_of_positional_speakers");

		for (index = 0; index < k_number_of_positional_speakers; index++)
		{
			long volume = (long)((real)(long)((1.0f - speaker_gains[index]) * (real)m_volume_range) + distance_volume);
			volume = PIN(volume, DSBVOLUME_MIN, DSBVOLUME_MAX);
			volume_pairs[index].lVolume = volume;
		}

		mix_bin->dwMixBinCount = k_number_of_positional_speakers;
	}
	else
	{
		volume_pairs[0].lVolume = 0;
		volume_pairs[0].dwMixBin = DSMIXBIN_FRONT_CENTER;
		mix_bin->dwMixBinCount = 1;
	}
}

bool c_voice_observer::player_is_alive_or_wounded(
	long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1622, player_index != NONE);
	match_assert(THIS_FILE, 1623, voice_player_index_valid(player_index));

	if (voice_player_is_valid_in_game(player_index))
	{
		player_datum const *player = voice_get_player_datum(player_index);
		if (player)
		{
			if (player->unit_index == NONE && player->dead_unit_index != NONE)
			{
				unit_datum const *dead_unit = (unit_datum const *)object_get_and_verify_type(player->dead_unit_index, _object_mask_unit);
				if (game_ticks_to_seconds((real)(game_time_get() - dead_unit->unit.time_of_death)) <= k_voice_wounded_time_seconds)
				{
					result = true;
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

	match_assert(THIS_FILE, 1661, voice_player_index_valid(player_index));
	match_assert(THIS_FILE, 1662, position);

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
