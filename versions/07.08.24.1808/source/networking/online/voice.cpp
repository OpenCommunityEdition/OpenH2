/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/data.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/online/voice_availability.h"
#include "networking/online/voice_engine.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_queue.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "saved_games/game_variant.h"
#include "simulation/simulation.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\voice.cpp"

/* ---------- types */

struct s_voice_globals
{
	short unused;
	bool initialized;
};

/* ---------- prototypes */

bool voice_game_is_juggernaut(void);

/* ---------- globals */

static s_voice_globals g_voice_globals;
c_voice_engine g_voice_engine;
c_voice_availability g_voice_availability;
c_voice_queue g_voice_queue;
c_voice_routing g_voice_routing;
c_voice_observer g_voice_observer;

/* ---------- public code */

void voice_initialize(bool online)
{
	csmemset(&g_voice_globals, 0, sizeof(g_voice_globals));

	g_voice_availability.initialize();
	g_voice_routing.initialize();
	g_voice_queue.initialize();
	g_voice_observer.initialize();
	g_voice_engine.initialize(online);

	g_voice_globals.initialized = true;
}

void voice_dispose(void)
{
	if (g_voice_globals.initialized)
	{
		g_voice_engine.dispose();
		g_voice_availability.dispose();
		g_voice_routing.dispose();
		g_voice_queue.dispose();
		g_voice_observer.dispose();

		g_voice_globals.initialized = false;
	}
}

void voice_render(void)
{
}

/* Nobody calls this in the game; the name is ours. */
bool voice_unused0(void)
{
	return false;
}

void voice_update(void)
{
	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		g_voice_engine.update();

		if (voice_lifecycle_valid())
		{
			g_voice_observer.update();
			g_voice_availability.update();
			g_voice_routing.update();
		}
	}
}

bool voice_get_active_session(c_network_session **active_voice_session_out)
{
	bool result = false;

	match_assert(THIS_FILE, 172, active_voice_session_out);

	if (g_voice_globals.initialized && g_voice_engine.initialized() && voice_lifecycle_valid())
	{
		result = g_voice_engine.get_session(active_voice_session_out);
	}

	return result;
}

bool network_voice_data_potentially_available(long peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 191, peer_index != NONE);

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		if (voice_local_machine_is_voice_repeater())
		{
			result = true;
		}
		else if (voice_get_local_player_index() != NONE)
		{
			unsigned long outgoing_player_mask = g_voice_availability.get_outgoing_player_mask();
			if (outgoing_player_mask != 0)
			{
				s_voice_route route = { 0 };

				g_voice_routing.get_voice_route_by_player_mask(outgoing_player_mask, &route);
				if (TEST_FLAG(route.routed_peer_mask, peer_index))
				{
					result = true;
				}
			}
		}
	}

	return result;
}

bool network_voice_data_available(long peer_index)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized() && voice_lifecycle_valid())
	{
		result = g_voice_queue.has_packets_to_transmit(peer_index);
	}

	return result;
}

long network_voice_get_data_size(long peer_index)
{
	long result = 0;

	if (g_voice_globals.initialized && g_voice_engine.initialized() && voice_lifecycle_valid())
	{
		result = g_voice_queue.get_peer_voice_stream_size(peer_index);
	}

	return result;
}

long network_voice_data_get(long peer_index, void *audio_data, long maximum_size)
{
	long bytes_encoded = 0;

	if (g_voice_globals.initialized && g_voice_engine.initialized() && voice_lifecycle_valid())
	{
		bytes_encoded = g_voice_queue.encode_peer_voice_stream(peer_index, static_cast<byte *>(audio_data), maximum_size);
		if (bytes_encoded == 0)
		{
			NETWORK_EVENT(_network_event_level_warning, ("voice:network_voice_data_get:unable to create a peer voice stream for peer index %d [%d]", peer_index, maximum_size));
		}
	}

	return bytes_encoded;
}

void network_process_voice_data(void const *voice_data, long size)
{
	if (g_voice_globals.initialized && g_voice_engine.initialized() && voice_lifecycle_valid())
	{
		g_voice_queue.decode_peer_voice_stream(static_cast<byte const *>(voice_data), size);
	}
}

void voice_set_repeater_use(e_voice_repeater_usage voice_repeater_usage)
{
	if (g_voice_globals.initialized)
	{
		g_voice_routing.set_repeater_usage(voice_repeater_usage);
	}
}

void voice_set_voice_repeater_peer_index(long peer_index)
{
	if (g_voice_globals.initialized)
	{
		g_voice_routing.set_forced_repeater_peer_index(peer_index);
	}
}

void voice_set_outgoing_channel_count(long in_game_channel_count, long out_of_game_channel_count)
{
	if (g_voice_globals.initialized)
	{
		g_voice_routing.set_outgoing_channel_count(in_game_channel_count, out_of_game_channel_count);
	}
}

bool voice_device_is_connected(void)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		result = g_voice_engine.local_player_has_voice_device();
	}

	return result;
}

bool voice_player_is_talking(long player_index)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		if (voice_player_index_valid(player_index))
		{
			if (player_index == voice_get_local_player_index())
			{
				result = g_voice_engine.local_player_is_talking();
			}
			else
			{
				result = g_voice_engine.remote_player_is_talking(player_index);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("voice: asked to check whether invalid player index %d is talking", player_index));
		}
	}

	return result;
}

bool voice_player_has_voice_device(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 382, voice_player_index_valid(player_index));

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		if (player_index == voice_get_local_player_index())
		{
			result = g_voice_engine.local_player_has_voice_device();
		}
		else
		{
			result = g_voice_engine.remote_player_has_voice_device(player_index);
		}
	}

	return result;
}

bool voice_local_player_hears_remote_talking_player(long local_player_index, long remote_player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 406, voice_player_index_valid(local_player_index));
	match_assert(THIS_FILE, 407, voice_player_index_valid(remote_player_index));

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		if (g_voice_engine.remote_player_is_talking(remote_player_index))
		{
			unsigned long incoming_mask = g_voice_observer.get_incoming_voice_mask();
			result = TEST_FLAG(incoming_mask, remote_player_index);
		}
	}

	return result;
}

long voice_get_local_peer_index(void)
{
	long local_peer_index = NONE;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			active_session->get_session_membership_unsafe(&local_peer_index, NULL);
		}
	}

	return local_peer_index;
}

long voice_get_local_player_index(void)
{
	long local_player_index = NONE;
	long local_peer_index = NONE;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			active_session->get_session_membership_unsafe(&local_peer_index, NULL);
			if (local_peer_index != NONE)
			{
				local_player_index = active_session->get_only_player_of_peer(local_peer_index);
			}
		}
	}

	return local_player_index;
}

long voice_get_host_peer_index(void)
{
	long host_peer_index = NONE;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			active_session->get_session_membership_unsafe(NULL, &host_peer_index);
		}
	}

	return host_peer_index;
}

s_network_session_membership const *voice_get_active_session_membership(void)
{
	s_network_session_membership const *membership = NULL;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		c_network_session *active_session = NULL;
		if (voice_get_active_session(&active_session))
		{
			membership = active_session->get_session_membership_unsafe(NULL, NULL);
		}
	}

	return membership;
}

unsigned long voice_get_local_peer_connectivity_mask(void)
{
	unsigned long connectivity_mask = 0;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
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

long voice_get_repeater_peer_index(void)
{
	long repeater_peer_index = 0;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		repeater_peer_index = g_voice_routing.get_repeater_peer_index();
	}

	return repeater_peer_index;
}

bool voice_local_machine_is_voice_repeater(void)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		long local_peer_index = voice_get_local_peer_index();
		result = local_peer_index != NONE && local_peer_index == voice_get_repeater_peer_index();
	}

	return result;
}

unsigned long voice_get_player_mask(void)
{
	unsigned long player_mask = 0;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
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

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		s_network_session_membership const *membership = voice_get_active_session_membership();
		if (membership != NULL)
		{
			players = membership->players;
		}
	}

	return players;
}

player_datum const *voice_get_player_datum(long player_index)
{
	player_datum const *result = NULL;

	match_assert(THIS_FILE, 574, voice_player_index_valid(player_index));

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		if (voice_player_is_valid_in_game(player_index))
		{
			long datum_index = player_index_from_absolute_player_index(player_index);
			result = DATUM_GET(player_data, datum_index, player_datum const);
		}
	}

	return result;
}

bool voice_player_is_valid_in_game(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 595, voice_player_index_valid(player_index));

	if (g_voice_globals.initialized && g_voice_engine.initialized() && game_in_progress())
	{
		c_simulation_world *simulation_world = simulation_get_world();
		if (simulation_world != NULL)
		{
			result = simulation_world->player_exists(player_index, NULL) && simulation_world->player_is_active(player_index);
		}
	}

	return result;
}

bool voice_remote_player_has_voice(long player_index)
{
	bool result = false;

	match_assert(THIS_FILE, 619, voice_player_index_valid(player_index));

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		result = g_voice_engine.remote_player_has_voice(player_index);
	}

	return result;
}

bool voice_get_mute(long source_player_index, long destination_player_index)
{
	bool muted = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		muted = g_voice_engine.get_mute(source_player_index, destination_player_index);
	}

	return muted;
}

bool voice_game_is_juggernaut(void)
{
	bool result = false;
	s_game_variant const *game_variant = network_life_cycle_get_game_variant();
	result = game_variant != NULL && game_variant->game_engine_index == _game_engine_type_juggernaut;
	return result;
}

bool voice_game_has_teams(void)
{
	bool result = false;
	bool has_teams = game_engine_has_teams();
	bool juggernaut = voice_game_is_juggernaut();
	result = has_teams || juggernaut;
	return result;
}

e_voice_lifecycle voice_get_lifecycle(void)
{
	e_voice_lifecycle lifecycle = _voice_lifecycle_none;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		lifecycle = g_voice_engine.get_lifecycle();
	}

	return lifecycle;
}

bool voice_lifecycle_valid(void)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle != _voice_lifecycle_none;
	}

	return result;
}

bool voice_lifecycle_in_game(void)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle == _voice_lifecycle_in_game;
	}

	return result;
}

bool voice_lifecycle_out_of_game(void)
{
	bool result = false;

	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		e_voice_lifecycle lifecycle = voice_get_lifecycle();
		result = lifecycle == _voice_lifecycle_out_of_game || lifecycle == _voice_lifecycle_out_of_game_team_only;
	}

	return result;
}

void network_queue_local_voice_packet_for_sending(void *packet, long packet_size)
{
	if (g_voice_globals.initialized && g_voice_engine.initialized())
	{
		long local_player_index = voice_get_local_player_index();
		if (local_player_index != NONE)
		{
			unsigned long outgoing_player_mask = g_voice_availability.get_outgoing_player_mask();
			if (outgoing_player_mask != 0)
			{
				s_voice_route route = { 0 };

				s_voice_packet_header header;
				header.flags = _voice_packet_header_flag_none;

				g_voice_routing.get_voice_route_by_player_mask(outgoing_player_mask, &route);

				if (route.routed_peer_mask != 0)
				{
					unsigned long push_to_talk_mask = g_voice_observer.get_player_push_to_talk_mask();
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

void voice_queue_received_packet(long sender_player_index, void *packet, long packet_size)
{
	match_assert(THIS_FILE, 759, voice_player_index_valid(sender_player_index));

	if (g_voice_globals.initialized &&
		g_voice_engine.initialized() &&
		voice_lifecycle_valid() &&
		voice_remote_player_has_voice(sender_player_index))
	{
		g_voice_engine.queue_received_packet(sender_player_index, packet, packet_size);
	}
}
