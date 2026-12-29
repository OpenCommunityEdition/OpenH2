/* ---------- headers */

#include <float.h>
#ifdef OPENH2_NATIVE
/* port: use the shell's TU allocation word and x87 controls. */
#include "xbox/tu_shell.h"
#include "xbox/tu_fpu.h"
#else
#include <xtl.h>
#endif
#include <xmmintrin.h>

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cache/texture_cache.h"
#include "cseries/allocation.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "interface/user_interface_controller.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_availability.h"
#include "networking/online/voice_engine_xbox.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_queue.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "render/render_debug.h"
#include "saved_games/game_variant.h"
#include "simulation/simulation.h"
#include "simulation/simulation_world.h"
#include "sound/platform_sound.h" /* Voice and source limits, and the gains before the voice masks. */

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\voice_xbox.cpp"

enum
{
	k_voice_memory_pool_size = 0x78000,
	k_voice_y_menu_memory_pool_size = 0x61800
};

enum
{
	k_voice_message_riff_id = 'FFIR',
	k_voice_message_wave_id = 'EVAW',
	k_voice_message_format_id = ' tmf'
};

enum e_voice_player_flags
{
	_voice_player_has_voice_device_bit = 0,
	_voice_player_voice_disabled_bit,
	_voice_player_voice_not_allowed_bit,
	k_voice_player_flag_count
};

/* ---------- types */

struct s_voice_message_header
{
	dword riff_id;
	dword riff_size;
	dword wave_id;
	dword format_id;
};

struct s_voice_interface_globals
{
	long repeater_peer_index;
	e_voice_repeater_usage repeater_use;
	long outgoing_channel_count_in_game;
	long outgoing_channel_count_out_of_game;
	long forced_repeater_peer_index;
	e_voice_lifecycle lifecycle;
	e_voice_session session;
	e_voice_engine_configuration voice_engine_memory_configuration;
	e_voice_engine_configuration voice_engine_configuration;
	unsigned long player_mask;
	s_player_identifier player_identifiers[k_maximum_voice_players];
	s_memory_pool *voice_engine_memory_pool;
	s_memory_pool *voice_engine_y_menu_memory_pool;
	bool use_y_menu_memory_pool;
	word player_voice_device_connected_mask;
	word player_mute_masks[k_maximum_voice_players];
	word player_flags[k_maximum_voice_players];
	e_voice_output_setting controller_output_preferences[k_number_of_controllers];
	bool initialized;
};

/* ---------- prototypes */

void voice_interface_set_voice_repeater(void);
void voice_prepare_fpu(void);
void voice_restore_fpu(void);
void voice_interface_clear_player_voice_settings(void);
void voice_interface_update_player_voice_status(void);
void voice_interface_update_local_player_voice(long local_player_index);
void voice_interface_update_remote_player_voice(long remote_player_index);
void voice_interface_update_lifecycle(void);
void voice_interface_update_session_player_transition(void);
void voice_interface_update_session(void);
void render_voice_diagnostics(void);
void voice_interface_update_controller_network_properties(e_controller_index controller_index);

s_network_session_membership const *voice_get_active_session_membership(void);
unsigned long voice_get_player_flags(long player_index);
long voice_get_host_peer_index(void);

/* ---------- globals */

static s_voice_mask const k_voice_masks[k_voice_mask_count] =
{
	XHV_VOICE_MASK_NONE,
	XHV_VOICE_MASK_ANONYMOUS,
};

s_voice_interface_globals g_voice_interface_globals;
bool g_network_voice_diagnostics;
static c_physical_memory_allocation g_voice_memory_pool_allocation(_memory_stage_map_configuration, "voice memory pool");
c_xbox_voice_engine g_voice_engine;
c_voice_availability g_voice_availability;
c_voice_queue g_voice_queue;
c_voice_routing g_voice_routing;
c_voice_observer g_voice_observer;

/* ---------- public code */

void voice_initialize(void)
{
	csmemset(&g_voice_interface_globals, 0, sizeof(g_voice_interface_globals));
	g_voice_interface_globals.repeater_peer_index = NONE;
	g_voice_interface_globals.repeater_use = _voice_repeater_usage_none;
	g_voice_interface_globals.lifecycle = _voice_lifecycle_none;
	g_voice_interface_globals.session = _voice_session_none;
	g_voice_interface_globals.voice_engine_configuration = _voice_engine_configuration_none;
	g_voice_interface_globals.voice_engine_memory_configuration = _voice_engine_configuration_none;
	g_voice_interface_globals.voice_engine_memory_pool = NULL;
	g_voice_interface_globals.voice_engine_y_menu_memory_pool = NULL;
	g_voice_interface_globals.use_y_menu_memory_pool = false;
	g_voice_interface_globals.forced_repeater_peer_index = NONE;

	g_voice_availability.initialize();
	g_voice_routing.initialize();
	g_voice_queue.initialize();
	g_voice_observer.initialize();

	g_voice_interface_globals.initialized = true;
}

void voice_dispose(void)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_availability.dispose();
		g_voice_routing.dispose();
		g_voice_queue.dispose();
		g_voice_observer.dispose();

		g_voice_interface_globals.initialized = false;
	}
}

void *voice_memory_allocate(unsigned long size, _XALLOC_ATTRIBUTES attributes)
{
	void *block = NULL;

	match_assert(THIS_FILE, 197, g_voice_interface_globals.initialized);

	if (size == 0)
	{
		size = 0x200;
	}

	if (g_voice_interface_globals.use_y_menu_memory_pool)
	{
		match_assert(THIS_FILE, 207, g_voice_interface_globals.voice_engine_y_menu_memory_pool);

		if (!memory_pool_block_allocate(g_voice_interface_globals.voice_engine_y_menu_memory_pool, &block, size))
		{
			match_vwarn(THIS_FILE, 211, false, "voice:interface: voice y menu memory allocations are failing!");
			NETWORK_EVENT(_network_event_level_error, ("voice:interface: voice y menu memory allocations are failing!"));
		}
	}
	else
	{
		match_assert(THIS_FILE, 217, g_voice_interface_globals.voice_engine_memory_pool);

		if (!memory_pool_block_allocate(g_voice_interface_globals.voice_engine_memory_pool, &block, size))
		{
			match_vwarn(THIS_FILE, 221, false, "voice:interface: voice memory allocations are failing!");
			NETWORK_EVENT(_network_event_level_error, ("voice:interface: voice memory allocations are failing!"));
		}
	}

	return block;
}

void voice_memory_free(void *pointer, _XALLOC_ATTRIBUTES attributes)
{
	match_assert(THIS_FILE, 233, g_voice_interface_globals.initialized);

	if (pointer != NULL)
	{
		if (g_voice_interface_globals.use_y_menu_memory_pool)
		{
			match_assert(THIS_FILE, 239, g_voice_interface_globals.voice_engine_y_menu_memory_pool);
			memory_pool_block_free(g_voice_interface_globals.voice_engine_y_menu_memory_pool, &pointer);
		}
		else
		{
			match_assert(THIS_FILE, 245, g_voice_interface_globals.voice_engine_memory_pool);
			memory_pool_block_free(g_voice_interface_globals.voice_engine_memory_pool, &pointer);
		}
	}
}

unsigned long voice_memory_size(void *pointer, _XALLOC_ATTRIBUTES attributes)
{
	unsigned long size = 0;

	match_assert(THIS_FILE, 260, g_voice_interface_globals.initialized);

	if (pointer != NULL)
	{
		if (g_voice_interface_globals.use_y_menu_memory_pool)
		{
			match_assert(THIS_FILE, 266, g_voice_interface_globals.voice_engine_y_menu_memory_pool);
			size = memory_pool_get_block_size(g_voice_interface_globals.voice_engine_y_menu_memory_pool, &pointer);
		}
		else
		{
			match_assert(THIS_FILE, 272, g_voice_interface_globals.voice_engine_memory_pool);
			size = memory_pool_get_block_size(g_voice_interface_globals.voice_engine_memory_pool, &pointer);
		}
	}

	return size;
}

void voice_memory_initialize(e_map_memory_configuration memory_configuration)
{
	long size = 0;
	e_voice_engine_configuration voice_memory_configuration = _voice_engine_configuration_voice_chat;
	e_voice_engine_configuration voice_engine_configuration = _voice_engine_configuration_none;

	match_assert(THIS_FILE, 288, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 289, g_voice_interface_globals.voice_engine_memory_pool == NULL);

	if (map_memory_configuration_is_online_campaign(memory_configuration))
	{
		voice_memory_configuration = _voice_engine_configuration_voice_mail;
	}
	else
	{
		voice_memory_configuration = map_memory_configuration_is_campaign(memory_configuration)
			? _voice_engine_configuration_none
			: _voice_engine_configuration_voice_chat;
	}

	switch (voice_memory_configuration)
	{
	case _voice_engine_configuration_voice_mail:
		voice_engine_configuration = _voice_engine_configuration_voice_mail;
		break;
	case _voice_engine_configuration_voice_chat:
		size = k_voice_memory_pool_size;
		voice_engine_configuration = _voice_engine_configuration_voice_chat;
		break;
	}

	g_voice_interface_globals.voice_engine_memory_configuration = voice_memory_configuration;
	g_voice_interface_globals.voice_engine_configuration = voice_engine_configuration;

	if (voice_memory_configuration == _voice_engine_configuration_voice_chat)
	{
		match_assert(THIS_FILE, 324, size > 0);
		g_voice_interface_globals.voice_engine_memory_pool = memory_pool_new("voice pool", size, &g_voice_memory_pool_allocation);
		match_vassert(THIS_FILE, 328, g_voice_interface_globals.voice_engine_memory_pool, "failed to allocate voice memory pool");
		memory_pool_toggle_reference_tracking(g_voice_interface_globals.voice_engine_memory_pool, false);
		memory_pool_toggle_allocation_from_anywhere_in_pool(g_voice_interface_globals.voice_engine_memory_pool, true);
		memory_pool_toggle_verification(g_voice_interface_globals.voice_engine_memory_pool, false);
		g_voice_engine.initialize(voice_engine_configuration);
	}
}

void voice_memory_dispose(void)
{
	match_assert(THIS_FILE, 344, g_voice_interface_globals.initialized);

	if (g_voice_interface_globals.voice_engine_memory_pool != NULL)
	{
		g_voice_engine.dispose();
		memory_pool_dispose(g_voice_interface_globals.voice_engine_memory_pool);
		g_voice_interface_globals.voice_engine_memory_pool = NULL;
	}
}

void voice_memory_initialize_y_menu(void)
{
	match_assert(THIS_FILE, 361, g_voice_interface_globals.initialized);

	if (g_voice_interface_globals.voice_engine_memory_configuration == _voice_engine_configuration_voice_mail)
	{
		match_assert(THIS_FILE, 365, !g_voice_interface_globals.use_y_menu_memory_pool);
		match_assert(THIS_FILE, 366, !g_voice_interface_globals.voice_engine_y_menu_memory_pool);
		match_assert(THIS_FILE, 367, !g_voice_engine.initialized());

		g_voice_interface_globals.use_y_menu_memory_pool = true;
		g_voice_interface_globals.voice_engine_y_menu_memory_pool = memory_pool_new(
			"voice y menu pool",
			k_voice_y_menu_memory_pool_size,
			g_texture_cache_allocation);

		if (g_voice_interface_globals.voice_engine_y_menu_memory_pool != NULL)
		{
			memory_pool_toggle_reference_tracking(g_voice_interface_globals.voice_engine_y_menu_memory_pool, false);
			memory_pool_toggle_allocation_from_anywhere_in_pool(g_voice_interface_globals.voice_engine_y_menu_memory_pool, true);
			memory_pool_toggle_verification(g_voice_interface_globals.voice_engine_y_menu_memory_pool, false);
			voice_initialize_voice_engine();
		}
	}
}

void voice_memory_dispose_y_menu(void)
{
	match_assert(THIS_FILE, 393, g_voice_interface_globals.initialized);

	if (g_voice_interface_globals.voice_engine_memory_configuration == _voice_engine_configuration_voice_mail)
	{
		match_assert(THIS_FILE, 397, g_voice_interface_globals.use_y_menu_memory_pool);

		if (g_voice_interface_globals.voice_engine_y_menu_memory_pool != NULL)
		{
			match_assert(THIS_FILE, 403, g_voice_interface_globals.voice_engine_y_menu_memory_pool);
			match_assert(THIS_FILE, 402, g_voice_engine.initialized());

			voice_dispose_voice_engine();
			memory_pool_dispose(g_voice_interface_globals.voice_engine_y_menu_memory_pool);
			g_voice_interface_globals.voice_engine_y_menu_memory_pool = NULL;
		}
		g_voice_interface_globals.use_y_menu_memory_pool = false;
	}
}

void voice_initialize_voice_engine(void)
{
	if (g_voice_interface_globals.initialized)
	{
		if (g_voice_interface_globals.voice_engine_configuration == _voice_engine_configuration_voice_chat ||
			(game_is_campaign() && g_voice_interface_globals.voice_engine_configuration == _voice_engine_configuration_voice_mail))
		{
			match_assert(THIS_FILE, 430, g_voice_interface_globals.voice_engine_configuration == g_voice_interface_globals.voice_engine_memory_configuration);

			if (!g_voice_engine.initialized())
			{
				g_voice_engine.initialize(g_voice_interface_globals.voice_engine_configuration);
			}
		}
	}
}

void voice_dispose_voice_engine(void)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.dispose();
		g_voice_interface_globals.player_voice_device_connected_mask = 0;
	}
}

void voice_render(void)
{
	if (g_voice_interface_globals.initialized)
	{
		render_voice_diagnostics();
	}
}

bool voice_build_status_string(char *buffer, long buffer_size, bool newline)
{
	bool result = false;

	match_assert(THIS_FILE, 481, buffer);

	if (g_voice_interface_globals.initialized)
	{
		long local_peer_index;
		long repeater_peer_index;
		c_static_string<256> remote_talkers;

		local_peer_index = voice_get_local_peer_index();
		repeater_peer_index = voice_get_repeater_peer_index();

		csnzprintf(buffer, buffer_size, "%s", newline ? "|n" : " ");
		csnzappendf(buffer, buffer_size, "L %i R %i", local_peer_index, repeater_peer_index);

		switch (voice_get_repeater_use())
		{
		case _voice_repeater_usage_none:
			csnzappendf(buffer, buffer_size, "(n) ");
			break;
		case _voice_repeater_usage_preferred:
			csnzappendf(buffer, buffer_size, "(p) ");
			break;
		case _voice_repeater_usage_forced:
			csnzappendf(buffer, buffer_size, "(f) ");
			break;
		}

		csnzappendf(buffer, buffer_size, "ch. %i ", voice_get_outgoing_channel_count());

		switch (voice_get_lifecycle())
		{
		case _voice_lifecycle_none:
			csnzappendf(buffer, buffer_size, "lif. n ");
			break;
		case _voice_lifecycle_out_of_game:
			csnzappendf(buffer, buffer_size, "lif. og ");
			break;
		case _voice_lifecycle_out_of_game_team_only:
			csnzappendf(buffer, buffer_size, "lif. ogto ");
			break;
		case _voice_lifecycle_in_game:
			csnzappendf(buffer, buffer_size, "lif. ig ");
			break;
		}

		switch (voice_get_session())
		{
		case _voice_session_none:
			csnzappendf(buffer, buffer_size, "ses. n ");
			break;
		case _voice_session_group_chat:
			csnzappendf(buffer, buffer_size, "ses. g ");
			break;
		case _voice_session_squad_chat:
			csnzappendf(buffer, buffer_size, "ses. s ");
			break;
		}

		g_voice_engine.write_remote_talkers_to_string(&remote_talkers);
		csnzappendf(buffer, buffer_size, "%s", remote_talkers.get_string());
		result = true;
	}

	return result;
}

void voice_update_engine(void)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		voice_prepare_fpu();
		g_voice_engine.update();
		voice_restore_fpu();
	}
}

void voice_update(void)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		voice_update_engine();

		if (g_voice_interface_globals.voice_engine_configuration == _voice_engine_configuration_voice_chat)
		{
			voice_interface_update_session();
			voice_interface_update_lifecycle();

			if (voice_get_session() == _voice_session_none)
			{
				g_voice_interface_globals.lifecycle = _voice_lifecycle_none;
			}

			voice_interface_update_session_player_transition();

			if (!voice_lifecycle_valid())
			{
				g_voice_engine.unregister_all_remote_talkers();
				voice_interface_clear_player_voice_settings();
			}
			else
			{
				voice_interface_update_player_voice_status();
				voice_interface_set_voice_repeater();

				g_voice_observer.update();
				g_voice_availability.update();
				g_voice_routing.update();
			}
		}
	}
}

bool voice_device_is_connected(e_controller_index controller_index)
{
	bool connected = false;
	bool not_disabled = false;
	bool is_voice_allowed = true;

	match_assert(THIS_FILE, 619, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		connected = g_voice_engine.local_talker_voice_device_connected(controller_index);
		not_disabled = g_voice_interface_globals.controller_output_preferences[controller_index] != _voice_output_setting_disabled;

		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			is_voice_allowed = user_interface_controller_voice_allowed(controller_index);
		}
	}

	return connected && not_disabled && is_voice_allowed;
}

bool voice_remote_player_has_voice(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 641, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		result = g_voice_engine.remote_game_player_has_voice(player_index);
	}

	return result;
}

bool voice_player_is_talking(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 657, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		if (TEST_FLAG(local_player_mask, player_index))
		{
			e_controller_index controller_index = voice_get_player_controller_index(player_index);
			if (controller_index != k_no_controller)
			{
				result = g_voice_engine.local_player_is_talking(controller_index);
			}
		}
		else
		{
			result = g_voice_engine.remote_player_is_talking(player_index);
		}
	}

	return result;
}

void voice_device_set_processing_mode(e_controller_index controller_index, e_voice_processing_mode mode)
{
	match_assert(THIS_FILE, 686, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.local_talker_set_processing_mode(controller_index, mode);
	}
}

e_voice_processing_mode voice_device_get_processing_mode(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 700, IN_RANGE(controller_index, _controller0, _controller3));

	return g_voice_engine.local_talker_get_processing_mode(controller_index);
}

void voice_set_voice_mask(e_controller_index controller_index, e_voice_mask mask)
{
	match_assert(THIS_FILE, 709, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.local_talker_set_voice_mask(controller_index, &k_voice_masks[mask]);
	}
}

void voice_set_mute(long source_player_index, long destination_player_index, bool mute)
{
	match_assert(THIS_FILE, 725, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 726, voice_player_index_valid(destination_player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		unsigned long player_mask = voice_get_player_mask();
		s_network_session_player const *players = voice_get_session_players();

		if (players != NULL &&
			TEST_FLAG(local_player_mask, source_player_index) &&
			TEST_FLAG(player_mask, destination_player_index))
		{
			e_controller_index source_controller_index = voice_get_player_controller_index(source_player_index);
			if (source_controller_index != k_no_controller)
			{
				_XONLINE_MUTELISTUSER mutelist_user = { 0 };
				csmemcpy(&mutelist_user, &players[destination_player_index].player_identifier, sizeof(s_player_identifier));

				if (user_interface_controller_xbox_live_account_signed_in(source_controller_index))
				{
					if (TEST_FLAG(g_voice_interface_globals.player_mute_masks[source_player_index], destination_player_index) && !mute)
					{
						online_mutelist_remove(source_controller_index, &mutelist_user);
						NETWORK_EVENT(_network_event_level_warning, (
							"voice: removed %i %i %i %i",
							players[destination_player_index].player_identifier.identifier[0],
							players[destination_player_index].player_identifier.identifier[1],
							players[destination_player_index].player_identifier.identifier[2],
							players[destination_player_index].player_identifier.identifier[3]));
					}
					else if (!TEST_FLAG(g_voice_interface_globals.player_mute_masks[source_player_index], destination_player_index) && mute)
					{
						online_mutelist_add(source_controller_index, &mutelist_user);
						NETWORK_EVENT(_network_event_level_warning, (
							"voice: added %i %i %i %i",
							players[destination_player_index].player_identifier.identifier[0],
							players[destination_player_index].player_identifier.identifier[1],
							players[destination_player_index].player_identifier.identifier[2],
							players[destination_player_index].player_identifier.identifier[3]));
					}
				}

				SET_FLAG(g_voice_interface_globals.player_mute_masks[source_player_index], destination_player_index, mute);
				voice_interface_update_controller_network_properties(source_controller_index);
			}
		}
	}
}

bool voice_get_mute(long source_player_index, long destination_player_index)
{
	bool muted = false;

	match_assert(THIS_FILE, 790, voice_player_index_valid(source_player_index));
	match_assert(THIS_FILE, 791, voice_player_index_valid(destination_player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		muted = TEST_FLAG(g_voice_interface_globals.player_mute_masks[source_player_index], destination_player_index);
	}

	return muted;
}

void voice_set_repeater_use(e_voice_repeater_usage voice_repeater_usage)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_interface_globals.repeater_use = voice_repeater_usage;
	}
}

e_voice_repeater_usage voice_get_repeater_use(void)
{
	e_voice_repeater_usage usage = _voice_repeater_usage_none;

	if (g_voice_interface_globals.initialized)
	{
		usage = g_voice_interface_globals.repeater_use;
	}

	return usage;
}

void voice_queue_received_packet(long sender_player_index, void *packet, long packet_size)
{
	match_assert(THIS_FILE, 835, voice_player_index_valid(sender_player_index));

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid() &&
		voice_remote_player_has_voice(sender_player_index))
	{
		voice_prepare_fpu();
		g_voice_engine.queue_received_packet(sender_player_index, packet, packet_size);
		voice_restore_fpu();
	}
}

void voice_mail_playback_begin(e_controller_index controller_index, void const *buffer, long buffer_size)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		bool play_over_speakers = false;
		e_voice_output_setting output_setting = voice_get_controller_output_preference(controller_index);

		if (output_setting == _voice_output_setting_speakers || !voice_device_is_connected(controller_index))
		{
			play_over_speakers = true;
		}

		if (output_setting != _voice_output_setting_disabled)
		{
			if (buffer != NULL && buffer_size > 0)
			{
				g_voice_engine.voice_mail_playback_begin(controller_index, buffer, buffer_size, play_over_speakers);
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("voice: tried to play a NULL/0-sized voice buffer"));
			}
		}
	}
}

void voice_mail_playback_end(e_controller_index controller_index)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.voice_mail_playback_end(controller_index);
	}
}

bool voice_mail_active(e_controller_index controller_index)
{
	bool active = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		active = g_voice_engine.voice_mail_active(controller_index);
	}

	return active;
}

long voice_mail_calculate_required_buffer_size_for_message(long duration_ms)
{
	long buffer_size = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		buffer_size = g_voice_engine.voice_mail_calculate_required_buffer_size_for_message(duration_ms);
	}

	return buffer_size;
}

void voice_mail_recording_start(e_controller_index controller_index, long max_duration_ms, void *buffer, long buffer_size, unsigned long *bytes_written, unsigned long *duration_written)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.voice_mail_recording_start(controller_index, max_duration_ms, buffer, buffer_size, bytes_written, duration_written);
	}
}

void voice_mail_recording_stop(e_controller_index controller_index)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.voice_mail_recording_stop(controller_index);
	}
}

void network_queue_local_voice_packet_for_sending(e_controller_index controller_index, void *packet, long packet_size)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		long player_index = voice_get_controller_player_index(controller_index);
		if (player_index != NONE &&
			!voice_player_has_voice_disabled(player_index) &&
			!voice_player_is_voice_not_allowed(player_index))
		{
			unsigned long outgoing_player_mask = g_voice_availability.get_outgoing_player_mask(player_index);
			if (outgoing_player_mask != 0)
			{
				s_voice_route route = { 0 };

				s_voice_packet_header header;
				header.flags = _voice_packet_header_flag_none;

				g_voice_routing.get_voice_route_by_player_mask(outgoing_player_mask, &route);

				if (route.routed_peer_mask != 0)
				{
					long local_player_index = voice_get_controller_player_index(controller_index);
					if (local_player_index != NONE)
					{
						unsigned long push_to_talk_mask = g_voice_observer.get_player_push_to_talk_mask(local_player_index);
						if (push_to_talk_mask != 0)
						{
							header.flags = _voice_packet_header_flag_push_to_talk;
						}

						g_voice_queue.add_packet(local_player_index, packet, packet_size, &route, &header);
					}
				}
			}
		}
	}
}

long network_voice_data_get(long peer_index, void *audio_data, long maximum_size)
{
	long bytes_encoded = 0;

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid())
	{
		bytes_encoded = g_voice_queue.encode_peer_voice_stream(peer_index, static_cast<byte *>(audio_data), maximum_size);
		if (bytes_encoded == 0)
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:network_voice_data_get:unable to create a peer voice stream for peer index %d [%d]", peer_index, maximum_size));
		}
	}

	return bytes_encoded;
}

bool voice_player_has_voice_device(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1048, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long flags = voice_get_player_flags(player_index);
		result = TEST_FLAG(flags, _voice_player_has_voice_device_bit) && !voice_player_has_voice_disabled(player_index);
	}

	return result;
}

bool voice_player_has_voice_disabled(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1066, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long flags = voice_get_player_flags(player_index);
		result = TEST_FLAG(flags, _voice_player_voice_disabled_bit);
	}

	return result;
}

bool voice_player_is_voice_not_allowed(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1084, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long flags = voice_get_player_flags(player_index);
		result = TEST_FLAG(flags, _voice_player_voice_not_allowed_bit);
	}

	return result;
}

unsigned long voice_get_player_flags(long player_index)
{
	unsigned long flags = 0;

	match_assert(THIS_FILE, 1102, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long player_mask = voice_get_player_mask();
		if (TEST_FLAG(player_mask, player_index))
		{
			flags = g_voice_interface_globals.player_flags[player_index];
		}
	}

	return flags;
}

bool voice_get_active_session(c_network_session **active_voice_session_out)
{
	bool result = false;

	match_assert(THIS_FILE, 1123, active_voice_session_out);

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid())
	{
		e_voice_session session = voice_get_session();
		switch (session)
		{
		case _voice_session_squad_chat:
			result = network_life_cycle_in_squad_session(active_voice_session_out);
			break;
		case _voice_session_group_chat:
			result = network_life_cycle_in_group_session(active_voice_session_out);
			break;
		}
	}

	return result;
}

unsigned long voice_get_squad_session_peer_mask_by_group_session(void)
{
	unsigned long squad_peer_mask = 0;

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_get_session() == _voice_session_group_chat)
	{
		c_network_session *squad_session = NULL;
		c_network_session *group_session = NULL;

		if (network_life_cycle_in_group_session(&group_session) &&
			network_life_cycle_in_squad_session(&squad_session))
		{
			s_network_session_membership const *group_membership = group_session->get_session_membership_unsafe(NULL, NULL);
			for (long peer_index = 0; peer_index < group_membership->peer_count; peer_index++)
			{
				s_transport_secure_address const *peer_address = &group_membership->peers[peer_index].secure_address;
				if (squad_session->peer_is_member(peer_address))
				{
					SET_FLAG(squad_peer_mask, peer_index, true);
				}
			}
		}
	}

	return squad_peer_mask;
}

bool voice_game_has_teams(void)
{
	bool result = false;
	bool has_teams = game_engine_has_teams();
	bool juggernaut = voice_game_is_juggernaut();
	result = has_teams || juggernaut;
	return result;
}

bool voice_game_is_juggernaut(void)
{
	bool result = false;
	s_game_variant const *game_variant = network_life_cycle_get_game_variant();
	result = game_variant != NULL && game_variant->game_engine_index == _game_engine_type_juggernaut;
	return result;
}

bool voice_message_header_valid(void const *buffer, long buffer_size)
{
	bool valid = false;

	match_assert(THIS_FILE, 1237, buffer);

	if (buffer_size > (long)sizeof(s_voice_message_header))
	{
		s_voice_message_header const *header = (s_voice_message_header const *)buffer;

		if (header->riff_id == k_voice_message_riff_id &&
			header->wave_id == k_voice_message_wave_id &&
			header->format_id == k_voice_message_format_id)
		{
			valid = true;
		}
	}

	return valid;
}

bool voice_local_player_hears_remote_talking_player(long local_player_index, long remote_player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1211, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1212, voice_player_index_valid(remote_player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		if (voice_player_is_talking(remote_player_index))
		{
			unsigned long speakers_mask = g_voice_observer.get_player_incoming_voice_to_speakers_mask(local_player_index);
			unsigned long headset_mask = g_voice_observer.get_player_incoming_voice_to_headset_mask(local_player_index);
			unsigned long incoming_mask = speakers_mask | headset_mask;
			result = TEST_FLAG(incoming_mask, remote_player_index);
		}
	}

	return result;
}

s_network_session_membership const *voice_get_active_session_membership(void)
{
	s_network_session_membership const *membership = NULL;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			membership = active_session->get_session_membership_unsafe(NULL, NULL);
		}
	}

	return membership;
}

void voice_interface_set_voice_repeater(void)
{
	g_voice_interface_globals.repeater_peer_index = NONE;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *session = NULL;
		if (voice_get_active_session(&session))
		{
			s_network_session_membership const *membership = voice_get_active_session_membership();
			long peer_index = voice_get_local_peer_index();
			long host_peer_index = voice_get_host_peer_index();

			if (membership != NULL && peer_index != NONE && host_peer_index != NONE)
			{
				if (peer_index == host_peer_index)
				{
					long best_repeater_peer_index = NONE;
					long best_upstream_bandwidth = 0;

					for (long candidate_peer_index = 0; candidate_peer_index < membership->peer_count; candidate_peer_index++)
					{
						s_network_session_peer const *peer = &membership->peers[candidate_peer_index];
						if (peer_index != candidate_peer_index &&
							peer->properties.nat_type != _online_nat_type_strict &&
							peer->properties.estimated_downstream_bandwidth_bps >= g_network_configuration.bandwidth.minimum_voice_repeater_downstream_bandwidth_bps &&
							peer->properties.get_estimated_upstream_bandwidth_bps() >= g_network_configuration.bandwidth.minimum_voice_repeater_upstream_bandwidth_bps &&
							peer->properties.connectivity.connectivity_mask == MASK(membership->peer_count) &&
							peer->properties.get_estimated_upstream_bandwidth_bps() > best_upstream_bandwidth)
						{
							best_repeater_peer_index = candidate_peer_index;
							best_upstream_bandwidth = peer->properties.get_estimated_upstream_bandwidth_bps();
						}
					}

					if (best_repeater_peer_index == NONE && !voice_lifecycle_in_game())
					{
						best_repeater_peer_index = peer_index;
					}

					if (g_voice_interface_globals.forced_repeater_peer_index != NONE)
					{
						best_repeater_peer_index = g_voice_interface_globals.forced_repeater_peer_index;
					}

					if (session->get_voice_repeater_peer_index() != best_repeater_peer_index)
					{
						session->host_parameters_set_voice_repeater_index(best_repeater_peer_index);
					}

					g_voice_interface_globals.repeater_peer_index = best_repeater_peer_index;
				}
				else
				{
					g_voice_interface_globals.repeater_peer_index = session->get_voice_repeater_peer_index();
				}
			}
		}
	}
}

void voice_prepare_fpu(void)
{
#ifdef OPENH2_NATIVE
	/* port: only exception masks change while the voice engine runs. */
	x87_mask_exceptions();
#else
	_control87(_MCW_EM | _PC_53, _MCW_EM);
#endif
	_MM_SET_EXCEPTION_MASK(_MM_MASK_MASK);
}

void voice_restore_fpu(void)
{
	_MM_SET_EXCEPTION_STATE(0);
#ifdef OPENH2_NATIVE
	/* port: clear pending x87 exceptions before restoring game precision. */
	x87_clear_exceptions();
#else
	_clearfp();
#endif
	real_math_reset_precision();
}

void voice_interface_clear_player_voice_settings(void)
{
	match_assert(THIS_FILE, 1395, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1396, g_voice_engine.initialized());

	g_voice_interface_globals.player_voice_device_connected_mask = 0;
	g_voice_interface_globals.player_mask = 0;
	csmemset(g_voice_interface_globals.player_identifiers, 0, sizeof(g_voice_interface_globals.player_identifiers));
	csmemset(g_voice_interface_globals.player_mute_masks, 0, sizeof(g_voice_interface_globals.player_mute_masks));
	csmemset(g_voice_interface_globals.player_flags, 0, sizeof(g_voice_interface_globals.player_flags));
}

void voice_interface_update_player_voice_status(void)
{
	s_network_session_player const *players = voice_get_session_players();

	match_assert(THIS_FILE, 1412, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1413, g_voice_engine.initialized());

	if (players != NULL)
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		unsigned long player_mask = voice_get_player_mask();

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (TEST_FLAG(player_mask, player_index))
			{
				if (TEST_FLAG(local_player_mask, player_index))
				{
					if (voice_remote_player_has_voice(player_index))
					{
						g_voice_engine.toggle_chat_to_game_player(player_index, false);
					}

					voice_interface_update_local_player_voice(player_index);
				}
				else
				{
					voice_interface_update_remote_player_voice(player_index);
				}
			}
			else
			{
				if (voice_remote_player_has_voice(player_index))
				{
					g_voice_engine.toggle_chat_to_game_player(player_index, false);
				}

				SET_FLAG(g_voice_interface_globals.player_voice_device_connected_mask, player_index, false);
			}
		}
	}
}

void voice_interface_update_local_player_voice(long local_player_index)
{
	bool local_player_has_voice_device = false;
	e_controller_index controller_index = voice_get_player_controller_index(local_player_index);

	match_assert(THIS_FILE, 1467, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 1468, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1469, g_voice_engine.initialized());

	if (controller_index != k_no_controller)
	{
		s_network_session_player const *players = voice_get_session_players();
		bool player_voice_disabled = g_voice_interface_globals.controller_output_preferences[controller_index] == _voice_output_setting_disabled;
		bool is_voice_allowed = true;
		e_voice_processing_mode current_processing_mode = voice_device_get_processing_mode(controller_index);

		match_assert(THIS_FILE, 1478, players);

		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			is_voice_allowed = user_interface_controller_voice_allowed(controller_index);
		}

		local_player_has_voice_device = voice_device_is_connected(controller_index) && !player_voice_disabled && is_voice_allowed;

		if (player_voice_disabled || !is_voice_allowed)
		{
			if (current_processing_mode == _voice_processing_mode_voicechat)
			{
				voice_device_set_processing_mode(controller_index, _voice_processing_mode_inactive);
			}
		}
		else if (current_processing_mode == _voice_processing_mode_inactive)
		{
			voice_device_set_processing_mode(controller_index, _voice_processing_mode_voicechat);
		}

		SET_FLAG(g_voice_interface_globals.player_flags[local_player_index], _voice_player_voice_disabled_bit, player_voice_disabled);
		SET_FLAG(g_voice_interface_globals.player_flags[local_player_index], _voice_player_has_voice_device_bit, local_player_has_voice_device);
		SET_FLAG(g_voice_interface_globals.player_flags[local_player_index], _voice_player_voice_not_allowed_bit, !is_voice_allowed);

		if (user_interface_controller_xbox_live_account_signed_in(controller_index))
		{
			long mutelist_count = 0;
			_XONLINE_MUTELISTUSER const *mutelist = online_mutelist_get_list(controller_index, &mutelist_count);
			if (mutelist != NULL)
			{
				unsigned long player_mask = voice_get_player_mask();
				unsigned long local_player_mask = voice_get_local_player_mask();

				for (long remote_player_index = 0; remote_player_index < k_maximum_voice_players; remote_player_index++)
				{
					if (TEST_FLAG(player_mask, remote_player_index) && !TEST_FLAG(local_player_mask, remote_player_index))
					{
						bool muted = false;
						for (long mutelist_index = 0; mutelist_index < mutelist_count; mutelist_index++)
						{
							if (csmemcmp(&mutelist[mutelist_index], &players[remote_player_index].player_identifier, sizeof(s_player_identifier)) == 0)
							{
								muted = true;
								break;
							}
						}

						SET_FLAG(g_voice_interface_globals.player_mute_masks[local_player_index], remote_player_index, muted);
					}
				}
			}
		}

		voice_interface_update_controller_network_properties(controller_index);
	}

	SET_FLAG(g_voice_interface_globals.player_voice_device_connected_mask, local_player_index, local_player_has_voice_device);
}

void voice_interface_update_remote_player_voice(long remote_player_index)
{
	s_network_session_player const *players = voice_get_session_players();

	match_assert(THIS_FILE, 1559, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1560, g_voice_engine.initialized());
	match_assert(THIS_FILE, 1561, players);
	match_assert(THIS_FILE, 1562, voice_player_index_valid(remote_player_index));

	g_voice_interface_globals.player_mute_masks[remote_player_index] = players[remote_player_index].player_mute_mask;
	g_voice_interface_globals.player_flags[remote_player_index] = players[remote_player_index].player_voice_flags;

	bool has_device = voice_player_has_voice_device(remote_player_index);
	bool remote_player_has_voice = voice_remote_player_has_voice(remote_player_index);

	if (remote_player_has_voice != has_device)
	{
		bool toggled = false;
		toggled = g_voice_engine.toggle_chat_to_game_player(remote_player_index, has_device);
		if (!toggled)
		{
			c_static_string<256> remote_talkers;
			if (g_voice_engine.write_remote_talkers_to_string(&remote_talkers))
			{
				NETWORK_EVENT(_network_event_level_warning, (const_cast<char *>(remote_talkers.get_string())));
			}
		}

		SET_FLAG(g_voice_interface_globals.player_voice_device_connected_mask, remote_player_index, has_device && toggled);
	}
	else
	{
		SET_FLAG(g_voice_interface_globals.player_voice_device_connected_mask, remote_player_index, has_device);
	}
}

void voice_interface_update_lifecycle(void)
{
	e_life_cycle_state life_cycle_state = network_life_cycle_get_state();

	match_assert(THIS_FILE, 1611, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1612, g_voice_engine.initialized());

	switch (life_cycle_state)
	{
	case _life_cycle_state_start_match:
		{
			s_game_variant const *game_variant = network_life_cycle_get_game_variant();
			if (game_variant != NULL && game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game_team_only;
			}
			else
			{
				g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game;
			}
		}
		break;

	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_joining:
	case _life_cycle_state_matchmaking:
	case _life_cycle_state_post_match:
		g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game;
		break;

	case _life_cycle_state_in_game:
		if (game_in_progress() && simulation_in_progress())
		{
			g_voice_interface_globals.lifecycle = _voice_lifecycle_in_game;
		}
		else
		{
			g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game;
		}
		break;

	case _life_cycle_state_in_match:
		if (game_in_progress() && simulation_in_progress())
		{
			g_voice_interface_globals.lifecycle = _voice_lifecycle_in_game;
		}
		else
		{
			s_game_variant const *game_variant = network_life_cycle_get_game_variant();
			if (game_variant != NULL && game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game_team_only;
			}
			else
			{
				g_voice_interface_globals.lifecycle = _voice_lifecycle_out_of_game;
			}
		}
		break;

	default:
		g_voice_interface_globals.lifecycle = _voice_lifecycle_none;
		break;
	}
}

void voice_interface_update_session_player_transition(void)
{
	s_network_session_player const *session_players = voice_get_session_players();
	unsigned long current_player_mask = voice_get_player_mask();
	bool player_transition = false;
	c_static_string<128> reason;

	match_assert(THIS_FILE, 1692, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1693, g_voice_engine.initialized());

	s_player_identifier blank_player_identifier;
	csmemset(&blank_player_identifier, 0, sizeof(s_player_identifier));

	if (g_voice_interface_globals.player_mask != current_player_mask)
	{
		player_transition = true;
		reason.set("session player mask change");
	}
	else
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			s_player_identifier const *previous_player_identifier = &g_voice_interface_globals.player_identifiers[player_index];
			s_player_identifier const *player_identifier = NULL;

			if (TEST_FLAG(current_player_mask, player_index))
			{
				player_identifier = &session_players[player_index].player_identifier;
			}
			else
			{
				player_identifier = &blank_player_identifier;
			}

			if (csmemcmp(previous_player_identifier, player_identifier, sizeof(s_player_identifier)) != 0)
			{
				player_transition = true;
				reason.print("player identifier change");
				break;
			}
		}
	}

	if (player_transition)
	{
		g_voice_interface_globals.player_mask = current_player_mask;

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (TEST_FLAG(current_player_mask, player_index))
			{
				g_voice_interface_globals.player_identifiers[player_index] = session_players[player_index].player_identifier;
			}
			else
			{
				g_voice_interface_globals.player_identifiers[player_index] = blank_player_identifier;
			}
		}

		NETWORK_EVENT(_network_event_level_message, ("voice:interface:clearing voice queue due to %s", reason.get_string()));

		g_voice_queue.clear();
	}
}

void voice_interface_update_session(void)
{
	match_assert(THIS_FILE, 1761, g_voice_interface_globals.initialized);
	match_assert(THIS_FILE, 1762, g_voice_engine.initialized());

	g_voice_interface_globals.session = _voice_session_none;

	c_network_session *session;
	if (network_life_cycle_get_interactive_session(&session))
	{
		if (session->session_type() == _network_session_type_group)
		{
			g_voice_interface_globals.session = _voice_session_group_chat;
		}
		else
		{
			g_voice_interface_globals.session = _voice_session_squad_chat;
		}
	}
}

void print_player_mask_to_buffer(unsigned long player_mask, c_static_string<256> *buffer)
{
	match_assert(THIS_FILE, 1786, buffer);

	for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
	{
		if (TEST_FLAG(player_mask, player_index))
		{
			buffer->append("1");
		}
		else
		{
			buffer->append("0");
		}
	}
}

void render_voice_diagnostics(void)
{
	char diagnostics_buffer[1024];

	if (g_network_voice_diagnostics)
	{
		c_static_string<256> status_string;

		csstrnzcpy(diagnostics_buffer, "|n|n", sizeof(diagnostics_buffer));

		status_string.print("peer_index: %i|n", voice_get_local_peer_index());
		status_string.append_print("repeater_index: %i|n", voice_get_repeater_peer_index());

		switch (voice_get_repeater_use())
		{
		case _voice_repeater_usage_none:
			status_string.append_print("repeater usage: NONE|n");
			break;
		case _voice_repeater_usage_preferred:
			status_string.append_print("repeater usage: PREFERRED|n");
			break;
		case _voice_repeater_usage_forced:
			status_string.append_print("repeater usage: FORCED|n");
			break;
		}

		status_string.append_print("voice channels: %i|n", voice_get_outgoing_channel_count());

		switch (voice_get_lifecycle())
		{
		case _voice_lifecycle_none:
			status_string.append_print("voice lifecycle: NONE|n");
			break;
		case _voice_lifecycle_out_of_game:
			status_string.append_print("voice lifecycle: OUT-OF-GAME|n");
			break;
		case _voice_lifecycle_out_of_game_team_only:
			status_string.append_print("voice lifecycle: OUT-OF-GAME-TEAM-ONLY|n");
			break;
		case _voice_lifecycle_in_game:
			status_string.append_print("voice lifecycle: IN-GAME|n");
			break;
		}

		switch (voice_get_session())
		{
		case _voice_session_none:
			status_string.append_print("voice session: NONE|n");
			break;
		case _voice_session_group_chat:
			status_string.append_print("voice session: GROUP-CHAT|n");
			break;
		case _voice_session_squad_chat:
			status_string.append_print("voice session: SQUAD-CHAT|n");
			break;
		}

		csstrnzcat(diagnostics_buffer, status_string.get_string(), sizeof(diagnostics_buffer));
		csstrnzcat(diagnostics_buffer, "------------|n", sizeof(diagnostics_buffer));
		csstrnzcat(diagnostics_buffer, "TALKING     : ", sizeof(diagnostics_buffer));

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			bool talking = voice_player_is_talking(player_index);
			if (talking)
			{
				csstrnzcat(diagnostics_buffer, "1", sizeof(diagnostics_buffer));
			}
			else
			{
				csstrnzcat(diagnostics_buffer, "0", sizeof(diagnostics_buffer));
			}
		}

		csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));
		csstrnzcat(diagnostics_buffer, "------------|n", sizeof(diagnostics_buffer));

		unsigned long local_player_mask = voice_get_local_player_mask();

		csstrnzcat(diagnostics_buffer, "CONTROLLERS : ", sizeof(diagnostics_buffer));
		for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
		{
			long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
			if (TEST_FLAG(local_player_mask, player_index))
			{
				c_static_string<256> text;
				text.print("%i (%i)\t\t\t ", controller_index, player_index);
				csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
			}
		}
		csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));

		if (voice_lifecycle_in_game())
		{
			csstrnzcat(diagnostics_buffer, "PUSH TO TALK: ", sizeof(diagnostics_buffer));
			for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
			{
				long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
				if (TEST_FLAG(local_player_mask, player_index))
				{
					c_static_string<256> text;
					print_player_mask_to_buffer(g_voice_observer.get_player_push_to_talk_mask(player_index), &text);
					csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
				}
				csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));

			csstrnzcat(diagnostics_buffer, "PROXIMITY   : ", sizeof(diagnostics_buffer));
			for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
			{
				long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
				if (TEST_FLAG(local_player_mask, player_index))
				{
					c_static_string<256> text;
					print_player_mask_to_buffer(g_voice_observer.get_player_proximity_mask(player_index), &text);
					csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
				}
				csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));

			csstrnzcat(diagnostics_buffer, "DEAD        : ", sizeof(diagnostics_buffer));
			for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
			{
				long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
				if (TEST_FLAG(local_player_mask, player_index))
				{
					c_static_string<256> text;
					print_player_mask_to_buffer(g_voice_observer.get_player_dead_mask(player_index), &text);
					csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
				}
				csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));
		}

		csstrnzcat(diagnostics_buffer, "OUTGOING    : ", sizeof(diagnostics_buffer));
		for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
		{
			long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
			if (TEST_FLAG(local_player_mask, player_index))
			{
				c_static_string<256> text;
				print_player_mask_to_buffer(g_voice_availability.get_outgoing_player_mask(player_index), &text);
				csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
		}
		csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));
		csstrnzcat(diagnostics_buffer, "------------|n", sizeof(diagnostics_buffer));

		csstrnzcat(diagnostics_buffer, "INCOMING  H : ", sizeof(diagnostics_buffer));
		for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
		{
			long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
			if (TEST_FLAG(local_player_mask, player_index))
			{
				c_static_string<256> text;
				print_player_mask_to_buffer(g_voice_observer.get_player_incoming_voice_to_headset_mask(player_index), &text);
				csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
		}
		csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));

		csstrnzcat(diagnostics_buffer, "INCOMING  S : ", sizeof(diagnostics_buffer));
		for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
		{
			long player_index = voice_get_controller_player_index(static_cast<e_controller_index>(controller_index));
			if (TEST_FLAG(local_player_mask, player_index))
			{
				c_static_string<256> text;
				print_player_mask_to_buffer(g_voice_observer.get_player_incoming_voice_to_speakers_mask(player_index), &text);
				csstrnzcat(diagnostics_buffer, text.get_string(), sizeof(diagnostics_buffer));
			}
			csstrnzcat(diagnostics_buffer, "  ", sizeof(diagnostics_buffer));
		}
		csstrnzcat(diagnostics_buffer, "|n", sizeof(diagnostics_buffer));

		{
			c_static_string<256> spatialization_text;
			g_voice_observer.print_spatalization_debug(&spatialization_text);
			csstrnzcat(diagnostics_buffer, spatialization_text.get_string(), sizeof(diagnostics_buffer));
		}

		if (diagnostics_buffer[0] != '\0')
		{
			render_debug_string(diagnostics_buffer);
		}
	}
}

void network_process_voice_data(void const *voice_data, long size)
{
	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid())
	{
		g_voice_queue.decode_peer_voice_stream(static_cast<byte const *>(voice_data), size);
	}
}

bool network_voice_data_available(long peer_index)
{
	bool result = false;

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid())
	{
		result = g_voice_queue.has_packets_to_transmit(peer_index);
	}

	return result;
}

bool network_voice_data_potentially_available(long peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 2079, peer_index != NONE);

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_player const *players = voice_get_session_players();
		if (players != NULL)
		{
			if (voice_local_machine_is_voice_repeater())
			{
				result = true;
			}
			else
			{
				unsigned long local_player_mask = voice_get_local_player_mask();
				for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
				{
					if (TEST_FLAG(local_player_mask, player_index) &&
						!voice_player_has_voice_disabled(player_index) &&
						!voice_player_is_voice_not_allowed(player_index))
					{
						unsigned long outgoing_player_mask = g_voice_availability.get_outgoing_player_mask(player_index);
						if (outgoing_player_mask != 0)
						{
							s_voice_route route = { 0 };

							g_voice_routing.get_voice_route_by_player_mask(outgoing_player_mask, &route);
							if (TEST_FLAG(route.routed_peer_mask, peer_index))
							{
								result = true;
								break;
							}
						}
					}
				}
			}
		}
	}

	return result;
}

long network_voice_get_data_size(long peer_index)
{
	long result = 0;

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid())
	{
		result = g_voice_queue.get_peer_voice_stream_size(peer_index);
	}

	return result;
}

bool voice_local_machine_is_voice_repeater(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		long local_peer_index = voice_get_local_peer_index();
		result = local_peer_index != NONE && local_peer_index == voice_get_repeater_peer_index();
	}

	return result;
}

long voice_get_local_peer_index(void)
{
	long local_peer_index = NONE;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			active_session->get_session_membership_unsafe(&local_peer_index, NULL);
		}
	}

	return local_peer_index;
}

long voice_get_host_peer_index(void)
{
	long host_peer_index = NONE;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			active_session->get_session_membership_unsafe(NULL, &host_peer_index);
		}
	}

	return host_peer_index;
}

unsigned long voice_get_local_peer_connectivity_mask(void)
{
	unsigned long connectivity_mask = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_membership const *session_membership = voice_get_active_session_membership();
		long local_peer_index = voice_get_local_peer_index();

		if (session_membership != NULL && local_peer_index != NONE)
		{
			connectivity_mask = session_membership->peers[local_peer_index].properties.connectivity.connectivity_mask;
		}
	}

	return connectivity_mask;
}

void voice_set_voice_repeater_peer_index(long peer_index)
{
	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_interface_globals.forced_repeater_peer_index = peer_index;
	}
}

long voice_get_repeater_peer_index(void)
{
	long repeater_peer_index = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		repeater_peer_index = g_voice_interface_globals.repeater_peer_index;
	}

	return repeater_peer_index;
}

unsigned long voice_get_player_mask(void)
{
	unsigned long player_mask = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_membership const *membership = voice_get_active_session_membership();
		if (membership != NULL)
		{
			player_mask = membership->player_valid_flags;
		}
	}

	return player_mask;
}

s_network_session_player const *voice_get_session_players(void)
{
	s_network_session_player const *players = NULL;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_membership const *membership = voice_get_active_session_membership();
		if (membership != NULL)
		{
			players = membership->players;
		}
	}

	return players;
}

long voice_get_controller_player_index(e_controller_index controller_index)
{
	long controller_player_index = NONE;

	match_assert(THIS_FILE, 2295, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_player const *players = voice_get_session_players();
		long local_peer_index = voice_get_local_peer_index();
		unsigned long session_player_mask = voice_get_player_mask();

		if (local_peer_index != NONE && players != NULL && session_player_mask != 0)
		{
			for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
			{
				if (TEST_FLAG(session_player_mask, player_index) &&
					players[player_index].peer_index == local_peer_index &&
					players[player_index].controller_index == controller_index)
				{
					controller_player_index = player_index;
					break;
				}
			}
		}
	}

	return controller_player_index;
}

e_controller_index voice_get_player_controller_index(long player_index)
{
	e_controller_index controller_index = k_no_controller;

	match_assert(THIS_FILE, 2332, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		unsigned long local_player_mask = voice_get_local_player_mask();
		if (TEST_FLAG(local_player_mask, player_index))
		{
			s_network_session_player const *players = voice_get_session_players();
			if (players != NULL)
			{
				controller_index = players[player_index].controller_index;
				match_assert(THIS_FILE, 2347, players[player_index].peer_index == voice_get_local_peer_index());
			}
		}
	}

	return controller_index;
}

bool voice_repeater_available(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized &&
		g_voice_engine.initialized() &&
		!voice_local_machine_is_voice_repeater())
	{
		result = voice_get_repeater_peer_index() != NONE;
	}

	return result;
}

bool voice_local_machine_is_host(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		long local_peer_index = voice_get_local_peer_index();
		long host_peer_index = voice_get_host_peer_index();
		if (local_peer_index != NONE && host_peer_index != NONE)
		{
			result = local_peer_index == host_peer_index;
		}
	}

	return result;
}

void voice_set_outgoing_channel_count(long in_game_channel_count, long out_of_game_channel_count)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_interface_globals.outgoing_channel_count_in_game = in_game_channel_count;
		g_voice_interface_globals.outgoing_channel_count_out_of_game = out_of_game_channel_count;
	}
}

long voice_get_outgoing_channel_count(void)
{
	long outgoing_channel_count = 0;

	if (g_voice_interface_globals.initialized)
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		switch (lifecycle)
		{
		case _voice_lifecycle_out_of_game:
		case _voice_lifecycle_out_of_game_team_only:
			outgoing_channel_count = g_voice_interface_globals.outgoing_channel_count_out_of_game;
			break;
		case _voice_lifecycle_in_game:
			outgoing_channel_count = g_voice_interface_globals.outgoing_channel_count_in_game;
			break;
		default:
			outgoing_channel_count = 0;
			break;
		}
	}

	return outgoing_channel_count;
}

unsigned long voice_get_player_voice_device_connected_mask(void)
{
	unsigned long mask = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		mask = g_voice_interface_globals.player_voice_device_connected_mask;
	}

	return mask;
}

unsigned long voice_get_player_mute_mask(long player_index)
{
	unsigned long mask = 0;

	match_assert(THIS_FILE, 2453, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		mask = g_voice_interface_globals.player_mute_masks[player_index];
	}

	return mask;
}

unsigned long voice_get_local_player_mask(void)
{
	unsigned long local_player_mask = 0;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_player const *players = voice_get_session_players();
		if (players != NULL)
		{
			unsigned long player_mask = voice_get_player_mask();
			long local_peer_index = voice_get_local_peer_index();

			for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
			{
				if (TEST_FLAG(player_mask, player_index) && players[player_index].peer_index == local_peer_index)
				{
					SET_FLAG(local_player_mask, player_index, true);
				}
			}
		}
	}

	return local_player_mask;
}

bool voice_player_is_valid_in_game(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 2500, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized() && game_in_progress())
	{
		c_simulation_world *simulation_world = simulation_get_world();
		if (simulation_world != NULL)
		{
			result = simulation_world->player_exists(player_index, NULL) && simulation_world->player_is_active(player_index);
		}
	}

	return result;
}

player_datum const *voice_get_player_datum(long player_index)
{
	player_datum const *result = NULL;

	match_assert(THIS_FILE, 2524, voice_player_index_valid(player_index));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		if (voice_player_is_valid_in_game(player_index))
		{
			long datum_index = player_index_from_absolute_player_index(player_index);
			result = DATUM_GET(player_data, datum_index, player_datum const);
		}
	}

	return result;
}

e_voice_lifecycle voice_get_lifecycle(void)
{
	e_voice_lifecycle lifecycle = _voice_lifecycle_none;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		lifecycle = g_voice_interface_globals.lifecycle;
	}

	return lifecycle;
}

bool voice_lifecycle_valid(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle != _voice_lifecycle_none;
	}

	return result;
}

bool voice_lifecycle_in_game(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle == _voice_lifecycle_in_game;
	}

	return result;
}

bool voice_lifecycle_out_of_game(void)
{
	bool result = false;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle == _voice_lifecycle_out_of_game || lifecycle == _voice_lifecycle_out_of_game_team_only;
	}

	return result;
}

e_voice_session voice_get_session(void)
{
	e_voice_session session = _voice_session_none;

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		session = g_voice_interface_globals.session;
	}

	return session;
}

unsigned long voice_get_controller_settings(e_controller_index controller_index)
{
	unsigned long voice_settings = 0;

	match_assert(THIS_FILE, 2621, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		long controller_player_index = voice_get_controller_player_index(controller_index);
		word voice_flags = 0;
		word mute_mask = 0;

		if (controller_player_index != NONE)
		{
			mute_mask = g_voice_interface_globals.player_mute_masks[controller_player_index];
			voice_flags = g_voice_interface_globals.player_flags[controller_player_index];
		}

		voice_settings = (static_cast<unsigned long>(voice_flags) << 16) | mute_mask;
	}

	return voice_settings;
}

e_voice_output_setting voice_get_controller_output_preference(e_controller_index controller_index)
{
	e_voice_output_setting preference = _voice_output_setting_default;

	match_assert(THIS_FILE, 2647, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		preference = g_voice_interface_globals.controller_output_preferences[controller_index];
	}

	return preference;
}

void voice_set_controller_output_preference(e_controller_index controller_index, e_voice_output_setting preference)
{
	match_assert(THIS_FILE, 2662, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_interface_globals.controller_output_preferences[controller_index] = preference;
	}
}

void voice_clear_controller_preferences(e_controller_index controller_index)
{
	match_assert(THIS_FILE, 2676, IN_RANGE(controller_index, _controller0, _controller3));

	if (g_voice_interface_globals.initialized && g_voice_engine.initialized())
	{
		voice_set_voice_mask(controller_index, _voice_mask_none);
		g_voice_interface_globals.player_mute_masks[controller_index] = 0;
		g_voice_interface_globals.controller_output_preferences[controller_index] = _voice_output_setting_default;
	}
}

void voice_interface_update_controller_network_properties(e_controller_index controller_index)
{
	long user_index = NONE;

	match_assert(THIS_FILE, 2697, IN_RANGE(controller_index, _controller0, _controller3));

	user_index = user_interface_controller_get_user_index(controller_index);
	if (user_index != NONE)
	{
		s_player_identifier controller_user_identifier = { 0 };
		s_player_identifier network_user_identifier = { 0 };
		s_player_configuration user_properties = { { 0 } };
		unsigned long network_voice_settings = 0;
		e_controller_index user_properties_controller_index = k_no_controller;

		if (bool valid = network_session_interface_get_local_user_properties(
			user_index,
			&user_properties_controller_index,
			&user_properties,
			&network_voice_settings))
		{
			unsigned long controller_voice_settings = voice_get_controller_settings(controller_index);
			match_assert(THIS_FILE, 2719, memcmp(&controller_user_identifier, &network_user_identifier, sizeof(s_player_identifier))==0);
			match_assert(THIS_FILE, 2720, user_properties_controller_index == controller_index);
			network_session_interface_set_local_user_properties(user_index, controller_index, &user_properties, controller_voice_settings);
		}
	}
}

void voice_debug_spatalization(long player_index_a, long player_index_b)
{
	g_voice_observer.set_spatialization_players(player_index_a, player_index_b);
}

void voice_set_volume_range(long volume_range)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_observer.set_volume_range(volume_range);
	}
}

void voice_set_volume_base(long volume_base)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_observer.set_volume_base(volume_base);
	}
}

void voice_set_proximity_linear(bool linear)
{
	if (g_voice_interface_globals.initialized)
	{
		g_voice_observer.set_proximity_spatalization_linear(linear);
	}
}
