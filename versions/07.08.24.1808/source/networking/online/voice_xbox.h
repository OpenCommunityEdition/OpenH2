#ifndef __VOICE_XBOX_H__
#define __VOICE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/voice.h"
#include "saved_games/player_profile.h"

/* ---------- forward declarations */

enum e_map_memory_configuration;
class c_network_session;
struct _XALLOC_ATTRIBUTES;
struct player_datum;
struct s_network_session_membership;
struct s_network_session_player;

/* ---------- prototypes */

void *voice_memory_allocate(unsigned long size, _XALLOC_ATTRIBUTES attributes);
void voice_memory_free(void *pointer, _XALLOC_ATTRIBUTES attributes);
unsigned long voice_memory_size(void *pointer, _XALLOC_ATTRIBUTES attributes);
#ifdef _XBOX
void voice_render(void);
void voice_memory_initialize(e_map_memory_configuration memory_configuration);
void voice_memory_dispose(void);
bool voice_lifecycle_in_game(void);
bool voice_player_is_talking(long player_index);
bool voice_local_player_hears_remote_talking_player(long local_player_index, long remote_player_index);
bool voice_device_is_connected(e_controller_index controller_index);
bool voice_player_has_voice_device(long player_index);
bool voice_get_mute(long source_player_index, long destination_player_index);
bool voice_player_has_voice_disabled(long player_index);
long voice_get_controller_player_index(e_controller_index controller_index);
bool voice_message_header_valid(void const *buffer, long buffer_size);
void voice_memory_initialize_y_menu(void);
void voice_memory_dispose_y_menu(void);
#else
#ifdef TAG_BUILD
inline void voice_render(void)
{
}
#else
void voice_render(void);
#endif

inline void voice_memory_initialize(e_map_memory_configuration memory_configuration)
{
}

inline void voice_memory_dispose(void)
{
}

#ifdef TAG_BUILD
inline bool voice_lifecycle_in_game(void)
{
	return false;
}
#else
bool voice_lifecycle_in_game(void);
#endif

#ifdef TAG_BUILD
inline bool voice_player_is_talking(long player_index)
{
	return false;
}
#else
bool voice_player_is_talking(long player_index);
#endif

#ifdef TAG_BUILD
inline bool voice_local_player_hears_remote_talking_player(long local_player_index, long remote_player_index)
{
	return false;
}
#else
bool voice_local_player_hears_remote_talking_player(long local_player_index, long remote_player_index);
#endif

inline bool voice_device_is_connected(e_controller_index controller_index)
{
	return false;
}

#ifdef TAG_BUILD
inline bool voice_player_has_voice_device(long player_index)
{
	return false;
}

inline bool voice_get_mute(long source_player_index, long destination_player_index)
{
	return false;
}
#else
bool voice_player_has_voice_device(long player_index);
bool voice_get_mute(long source_player_index, long destination_player_index);
#endif

inline long voice_get_controller_player_index(e_controller_index controller_index)
{
	return NONE;
}

inline bool voice_player_has_voice_disabled(long player_index)
{
	return false;
}

inline bool voice_message_header_valid(void const *buffer, long buffer_size)
{
	return false;
}

inline void voice_memory_initialize_y_menu(void)
{
}

inline void voice_memory_dispose_y_menu(void)
{
}
#endif
#if defined(_XBOX) || !defined(TAG_BUILD)
void voice_set_voice_repeater_peer_index(long peer_index);
#else
#endif
#ifdef _XBOX
void voice_debug_spatalization(long player_index_a, long player_index_b);
void voice_set_volume_range(long volume_range);
void voice_set_volume_base(long volume_base);
void voice_set_proximity_linear(bool linear);
void voice_set_mute(long source_player_index, long destination_player_index, bool mute);
#else
inline void voice_debug_spatalization(long player_index_a, long player_index_b) {}
inline void voice_set_volume_range(long volume_range) {}
inline void voice_set_volume_base(long volume_base) {}
inline void voice_set_proximity_linear(bool linear) {}
inline void voice_set_mute(long source_player_index, long destination_player_index, bool mute) {}
#endif
#ifdef _XBOX
void voice_set_voice_mask(e_controller_index controller_index, e_voice_mask mask);
#else
inline void voice_set_voice_mask(e_controller_index controller_index, e_voice_mask mask) {}
#endif
bool voice_mail_active(e_controller_index controller_index);
long voice_mail_calculate_required_buffer_size_for_message(long duration_ms);
void voice_mail_recording_start(e_controller_index controller_index, long max_duration_ms, void *buffer, long buffer_size, unsigned long *bytes_written, unsigned long *duration_written);
void voice_mail_recording_stop(e_controller_index controller_index);
#ifdef _XBOX
unsigned long voice_get_controller_settings(e_controller_index controller_index);
#else
inline unsigned long voice_get_controller_settings(e_controller_index controller_index) { return 0; }
#endif
#ifdef _XBOX
void voice_set_controller_output_preference(e_controller_index controller_index, e_voice_output_setting preference);
#else
inline void voice_set_controller_output_preference(e_controller_index controller_index, e_voice_output_setting preference) {}
#endif
void voice_clear_controller_preferences(e_controller_index controller_index);
#ifdef _XBOX
void voice_initialize_voice_engine(void);
void voice_dispose_voice_engine(void);
void network_process_voice_data(void const *voice_data, long size);
#else
inline void voice_initialize_voice_engine(void) {}
inline void voice_dispose_voice_engine(void) {}
#ifdef TAG_BUILD
inline void network_process_voice_data(void const *voice_data, long size) {}
#else
void network_process_voice_data(void const *voice_data, long size);
#endif
#endif
#ifdef _XBOX
void voice_initialize(void);
#elif defined(TAG_BUILD)
inline void voice_initialize(void) {}
#else
void voice_initialize(bool online);
#endif
void voice_update_engine(void);
#if defined(_XBOX) || !defined(TAG_BUILD)
void voice_update(void);
#else
inline void voice_update(void) {}
#endif
#ifdef _XBOX
bool voice_build_status_string(char *buffer, long buffer_size, bool newline);
#else
inline bool voice_build_status_string(char *buffer, long buffer_size, bool newline) { return false; }
#endif
unsigned long voice_get_local_player_mask(void);
unsigned long voice_get_player_mask(void);
unsigned long voice_get_player_mute_mask(long player_index);
unsigned long voice_get_player_voice_device_connected_mask(void);
bool voice_lifecycle_valid(void);
bool voice_lifecycle_out_of_game(void);
bool voice_player_is_voice_not_allowed(long player_index);
#ifdef TAG_BUILD
void network_queue_local_voice_packet_for_sending(e_controller_index controller_index, void *packet, long packet_size);
#else
void network_queue_local_voice_packet_for_sending(void *packet, long packet_size);
#endif
bool voice_game_has_teams(void);
bool voice_game_is_juggernaut(void);
e_voice_output_setting voice_get_controller_output_preference(e_controller_index controller_index);
e_controller_index voice_get_player_controller_index(long player_index);
player_datum const *voice_get_player_datum(long player_index);
s_network_session_player const *voice_get_session_players(void);
bool voice_player_is_valid_in_game(long player_index);
bool voice_remote_player_has_voice(long player_index);
long voice_get_local_peer_index(void);
long voice_get_repeater_peer_index(void);
bool voice_local_machine_is_voice_repeater(void);
bool voice_local_machine_is_host(void);
void voice_queue_received_packet(long sender_player_index, void *packet, long packet_size);
unsigned long voice_get_local_peer_connectivity_mask(void);
long voice_get_outgoing_channel_count(void);
unsigned long voice_get_squad_session_peer_mask_by_group_session(void);
bool voice_repeater_available(void);
void voice_dispose(void);
e_voice_lifecycle voice_get_lifecycle(void);
e_voice_session voice_get_session(void);
e_voice_repeater_usage voice_get_repeater_use(void);

void voice_mail_playback_begin(e_controller_index controller_index, void const *buffer, long buffer_size);
void voice_mail_playback_end(e_controller_index controller_index);
e_voice_processing_mode voice_device_get_processing_mode(e_controller_index controller_index);
void voice_device_set_processing_mode(e_controller_index controller_index, e_voice_processing_mode mode);

#ifndef TAG_BUILD
s_network_session_membership const *voice_get_active_session_membership(void);
long voice_get_host_peer_index(void);
long voice_get_local_player_index(void);
#endif

#if defined(_XBOX) || !defined(TAG_BUILD)
void voice_set_repeater_use(e_voice_repeater_usage voice_repeater_usage);
void voice_set_outgoing_channel_count(long in_game_channel_count, long out_of_game_channel_count);
bool voice_get_active_session(c_network_session **active_voice_session_out);
long network_voice_data_get(long peer_index, void *audio_data, long maximum_size);
bool network_voice_data_potentially_available(long peer_index);
bool network_voice_data_available(long peer_index);
long network_voice_get_data_size(long peer_index);
#else
/* there is no voice in the tools */
inline void voice_set_repeater_use(e_voice_repeater_usage voice_repeater_usage) {}
inline void voice_set_outgoing_channel_count(long in_game_channel_count, long out_of_game_channel_count) {}
inline bool voice_get_active_session(c_network_session **active_voice_session_out) { return false; }
inline long network_voice_data_get(long peer_index, void *audio_data, long maximum_size) { return 0; }
inline bool network_voice_data_potentially_available(long peer_index) { return false; }
inline bool network_voice_data_available(long peer_index) { return false; }
inline long network_voice_get_data_size(long peer_index) { return 0; }
#endif

/* ---------- globals */

extern bool g_network_voice_diagnostics;

#endif // __VOICE_XBOX_H__
