#ifndef __ONLINE_MESSAGING_XBOX_H__
#define __ONLINE_MESSAGING_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum
{
	k_maximum_number_of_messages = 125,
	k_maximum_number_of_message_recipients = 100,
	k_maximum_text_attachment_length = 256,
#ifdef _XBOX
	k_maximum_voice_attachment_size = 0x499A,
#else
	k_maximum_voice_attachment_size = 4,
#endif
	k_chatter_message_expire_minutes = 14 * 24 * 60
};

enum e_online_message_type
{
	_message_type_none = 0,
	_message_type_friend_request,
	_message_type_clan_request,
	_message_type_game_invite,
	_message_type_chatter
};

enum e_online_message_status
{
	_message_status_none = 0,
	_message_status_created,
	_message_status_attachments,
	_message_status_sent,
	_message_status_error
};

enum e_online_message_property_type
{
	_online_message_property_voice_data = 0,
	_online_message_property_voice_codec,
	_online_message_property_voice_duration,
	_online_message_property_text,
	_online_message_property_language,
	_online_message_property_session_id,
	_online_message_property_clan_name,
	_online_message_property_system_text,
	_online_message_property_tournament_dataset,
	_online_message_property_tournament_name,
	_online_message_property_tournament_start_time,
	_online_message_property_tournament_round,
	_online_message_property_tournament_opponent,
	_online_message_property_tournament_admin,
	_online_message_property_tournament_registration_close_time,
	_online_message_property_tournament_private_slots,
	_online_message_property_tournament_public_slots,
	_online_message_property_tournament_units,
	_online_message_property_tournament_interval,
	_online_message_property_tournament_day_mask,
	_online_message_property_tournament_description,
	_online_message_property_tournament_url,
	_online_message_property_tournament_event_id,
	_online_message_property_tournament_event_start_time
};

/* the list a player was selected from */
enum e_player_selection_type
{
	_player_selection_type_none = 0,
	_player_selection_type_friend,
	_player_selection_type_clanmate,
	_player_selection_type_player,
	_player_selection_type_pcr
};

/* s_message_summary::flags */
enum
{
	_online_message_required_bit = 0,
	_online_message_recommended_bit,
	_online_message_has_voice_bit,
	_online_message_has_text_bit,
	_online_message_read_bit,
	_online_message_non_exportable_bit,
	_online_message_clan_context_bit,
	_online_message_tournament_context_bit,
	_online_message_alternate_title_bit,
	_online_message_title_reserved_bit,
	_online_message_friend_invite_bit,
	_online_message_game_invite_bit,
	_online_message_clan_recruit_bit,
	_online_message_tournament_reminder_bit,
	_online_message_tournament_game_invite_bit,
	_online_message_system_bit,
	_online_message_title_specific_custom_bit
};

/* ---------- forward declarations */

class c_screen_xbox_live_task_progress_dialog;
struct s_transport_secure_identifier;

/* ---------- types */

struct s_online_user_compact
{
	s_xuid xuid;
#ifdef _XBOX
	char gamertag[XONLINE_GAMERTAG_SIZE];
#endif
};

struct s_message_summary
{
	s_online_user_compact sender;
	dword flags;
	dword message_id;
	dword title_id;
	unsigned __int64 context;
	s_file_time sent_time;
	word expire_minutes;
	word details_size;
};

class c_online_message_send
{
public:
	c_online_message_send(void);
	~c_online_message_send(void);
	void initialize(void);
	void dispose(void);
	void attach_text(wchar_t const *text);
	void clear_text_attachment(void);
	void attach_voice(byte const *voice_data, long voice_size_in_bytes, long voice_duration_in_milliseconds);
	void clear_voice_attachment(void);
	void set_type(e_online_message_type type);
	long send_message_by_gamertag(e_controller_index controller_index, char const *gamertag);
	long send_message(e_controller_index controller_index, s_xuid const *recipient_xuids, long recipient_count);
	bool clan_invite(void) const;

private:
	long get_task_index(void) const;
	bool text_attached(void) const;
	bool voice_attached(void) const;
	void create_message(e_controller_index controller_index);
	void attach_attachments_to_message(e_controller_index controller_index);
	void actually_send_message(
		e_controller_index controller_index,
		s_xuid const *recipient_xuids,
		long recipient_count,
		char const *gamertag);
	byte build_xbox_online_message_type(void) const;
	dword build_xbox_online_message_flags(void) const;
	word build_property_count(void) const;
	unsigned __int64 build_message_context(e_controller_index controller_index) const;
	dword message_property_to_xbox_live_message_property(e_online_message_property_type property);
	bool property_size_matches_type(e_online_message_property_type property, dword size);
	void add_property(e_online_message_property_type property_type, void const *property, dword property_size);
	dword send_clan_request_message(e_controller_index controller_index, s_xuid const *xuid, char const *gamertag);
	dword send_friend_request_message(e_controller_index controller_index, s_xuid const *xuid, char const *gamertag);
	dword send_player_invite_message(
		e_controller_index controller_index,
		s_transport_secure_identifier const *session_id,
		s_xuid const *invited_players,
		word number_of_invited_players);
	dword send_online_message(e_controller_index controller, s_xuid const *recipients, long recipient_count);
	static void online_message_send_update_function(c_screen_xbox_live_task_progress_dialog *dialog);

#ifdef _XBOX
	bool m_initialized;
	e_online_message_type m_online_message_type;
	e_online_message_status m_message_status;
	c_static_wchar_string<k_maximum_text_attachment_length> m_text_attachment;
	byte const *m_voice_data;
	long m_voice_size_in_bytes;
	long m_voice_duration_in_milliseconds;
	long m_task_index;
	void *m_handle;
#endif // _XBOX
};

/* ---------- prototypes */

inline char const *online_user_compact_get_gamertag(s_online_user_compact const *user);
bool online_message_is_clan_recruit(s_message_summary const *message);
char const *online_message_summary_get_sender_gamertag(s_message_summary const *message);
s_xuid const *online_message_summary_get_sender_xuid(s_message_summary const *message);
void online_received_messages_enumerate(e_controller_index controller, s_message_summary *summaries, long *in_out_count);
bool online_message_is_title_specific_custom(s_message_summary const *message);
void online_received_message_delete(e_controller_index controller, dword message_id, bool block_sender);
inline s_xuid const *online_user_compact_get_xuid(s_online_user_compact const *user);
bool online_message_is_friend_invite(s_message_summary const *message);
bool online_message_is_game_invite(s_message_summary const *message);
bool online_message_is_system(s_message_summary const *message);
bool online_message_is_tournament_game_invite(s_message_summary const *message);
bool online_message_is_tournament_reminder(s_message_summary const *message);
bool online_received_message_attachment_download_succeeded(
	long download_task_index,
	void **buffer,
	dword *buffer_size,
	dword *total_attachment_size);
bool online_messages_received_from_user(e_controller_index controller, s_xuid const *user, e_player_selection_type selection_type);
bool online_messages_received_from_user_includes_friend_invite(e_controller_index controller, s_xuid const *user);
bool online_messages_received_from_team(e_controller_index controller, s_xuid const *team);
bool online_received_message_retrieve_property(
	long details_task,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size,
	bool *requires_download,
	dword *download_size);
long online_received_message_download_attachment(
	long details_task_index,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size);
long online_received_message_get_details(e_controller_index controller, s_message_summary const *summary);

/* ---------- inline functions */

inline char const *online_user_compact_get_gamertag(s_online_user_compact const *user)
{
	char const *result = "";

#ifdef _XBOX
	if (user != NULL)
	{
		result = user->gamertag;
	}
#endif

	return result;
}

inline s_xuid const *online_user_compact_get_xuid(s_online_user_compact const *user)
{
	s_xuid const *result = NULL;

#ifdef _XBOX
	if (user != NULL)
	{
		result = &user->xuid;
	}
#endif

	return result;
}

#endif // __ONLINE_MESSAGING_XBOX_H__
