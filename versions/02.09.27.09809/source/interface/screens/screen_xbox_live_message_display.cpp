/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_online_y_menu_player_selected_list.h"
#include "interface/screens/screen_xbox_live_message_display.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice.h"
#include "networking/online/voice_xbox.h"
#include "tag_files/string_ids.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_xbox_live_message_display.cpp"

enum
{
	_message_display_title_text = 0,
	_message_display_time_text = 2,
	_message_display_body_text = 3,
	_message_display_attachment_text = 5,
	_message_display_voice_progress_bitmap = 6
};

enum
{
#ifdef _XBOX
	XONLINE_PROP_VOICE_DATA_CODEC_WMAVOICE_V90 = 1
#else
	XONLINE_PROP_VOICE_DATA_CODEC_WMAVOICE_V90 = NONE
#endif
};

/* ---------- types */

struct s_message_display_list_item_datum : s_datum_header
{
	short action;
};

/* ---------- prototypes */

static bool compare_message_elements(void const *a, void const *b, void const *compare_data);

/* ---------- globals */

c_xbox_live_message_display_list *c_xbox_live_message_display_list::m_message_display_screen;

/* ---------- code */

#ifndef _XBOX
/* there is no voice on Windows */

void voice_device_set_processing_mode(e_controller_index controller_index, e_voice_processing_mode mode)
{
}

e_voice_processing_mode voice_device_get_processing_mode(e_controller_index controller_index)
{
	return _voice_processing_mode_inactive;
}

void voice_mail_playback_begin(e_controller_index controller_index, void const *buffer, long buffer_size)
{
}

void voice_mail_playback_end(e_controller_index controller_index)
{
}
#endif // _XBOX

c_xbox_live_message_display_list::c_xbox_live_message_display_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_current_message(NULL),
	m_item_selected_slot(this, &c_xbox_live_message_display_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("xbox live message list", k_number_of_message_display_actions, sizeof(s_message_display_list_item_datum), THIS_FILE, 39);
	match_assert(THIS_FILE, 40, m_list_data!=NULL);
	data_make_valid(m_list_data);

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_xbox_live_message_display_list::handle_event(s_event_record *event)
{
	bool handled = false;
	c_screen_xbox_live_message_display *parent_screen = static_cast<c_screen_xbox_live_message_display *>(get_parent_screen());

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_x:
			play_voice_attachment(event);
			handled = true;
			break;
		case _controller_component_button_b:
			if (parent_screen != NULL)
			{
				handled = true;
				parent_screen->set_close_screen();
			}
			break;
		}
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_xbox_live_message_display_list::set_current_message(s_message_summary const *message)
{
	bool accept_invite;
	bool foreign_title;
	bool allow_accept_clan;
	bool can_decline_invite;
	bool include_decline_friend;
	bool allow_reply;
	bool include_delete;
	bool can_accept_friend;
	bool can_block_friend;
	bool enable_block_clan;
	bool include_skip;
	bool can_decline_clan;
	bool add_send_feedback;

	can_accept_friend = false;
	include_decline_friend = false;
	can_block_friend = false;
	allow_accept_clan = false;
	can_decline_clan = false;
	enable_block_clan = false;
	accept_invite = false;
	can_decline_invite = false;
	include_skip = false;
	include_delete = false;
	add_send_feedback = false;
	allow_reply = false;
	foreign_title = false;

	m_current_message = message;
	data_delete_all(m_list_data);

	if (m_current_message != NULL)
	{
#ifndef TAG_BUILD
		bool in_squad = false;
#ifdef _XBOX
		in_squad = user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(message));
#endif
		bool can_accept_game = !in_squad;
#endif

		include_skip = true;
		add_send_feedback = true;

		if (online_message_is_friend_invite(m_current_message))
		{
			can_accept_friend = include_decline_friend = can_block_friend = true;
		}
		else if (online_message_is_game_invite(m_current_message))
		{
#ifdef TAG_BUILD
			accept_invite = true;
#else
			accept_invite = can_accept_game;
#endif
			can_decline_invite = true;
		}
		else if (online_message_is_clan_recruit(m_current_message))
		{
			allow_accept_clan = can_decline_clan = enable_block_clan = true;
		}
		else if (online_message_is_tournament_reminder(m_current_message))
		{
		}
		else if (online_message_is_tournament_game_invite(m_current_message))
		{
		}
		else if (online_message_is_system(m_current_message))
		{
		}
		else if (online_message_is_title_specific_custom(m_current_message))
		{
			allow_reply = true;
		}
		else
		{
			error(_error_silent, "unrecognized message type encountered");
		}

		include_delete = !include_decline_friend && !can_decline_clan && !can_decline_invite;
		foreign_title = !online_presence_title_id_is_same(m_current_message->title_id);
	}

	if (can_accept_friend)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_accept_friend_request;
	}
	if (include_decline_friend)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_decline_friend_request;
	}
	if (can_block_friend)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_decline_and_block_friend_request;
	}
	if (allow_accept_clan)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_accept_clan_request;
	}
	if (can_decline_clan)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_decline_clan_request;
	}
	if (enable_block_clan)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_decline_and_block_clan_request;
	}
	if (accept_invite)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = foreign_title ? _message_display_action_accept_game_invite : _message_display_action_accept_party_invite;
	}
	if (can_decline_invite)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = foreign_title ? _message_display_action_decline_game_invite : _message_display_action_decline_party_invite;
	}
	if (include_skip)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_skip_message;
	}
	if (allow_reply)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_reply_to_message;
	}
	if (include_delete)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_delete_message;
	}
	if (add_send_feedback)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_message_display_list_item_datum)->action = _message_display_action_send_feedback;
	}

	reset_list_item_indices();
	transfer_focus_to_child(get_children());
}

void c_xbox_live_message_display_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_number_of_message_display_actions] =
	{
		{ _message_display_action_accept_friend_request, _string_id_accept_friend_request },
		{ _message_display_action_decline_friend_request, _string_id_decline_friend_request },
		{ _message_display_action_decline_and_block_friend_request, _string_id_decline_and_block_friend_request },
		{ _message_display_action_accept_clan_request, _string_id_accept_clan_request },
		{ _message_display_action_decline_clan_request, _string_id_decline_clan_request },
		{ _message_display_action_decline_and_block_clan_request, _string_id_decline_and_block_clan_request },
		{ _message_display_action_accept_game_invite, _string_id_accept_game_invite },
		{ _message_display_action_decline_game_invite, _string_id_decline_game_invite },
		{ _message_display_action_accept_party_invite, _string_id_accept_party_invite },
		{ _message_display_action_decline_party_invite, _string_id_decline_party_invite },
		{ _message_display_action_skip_message, _string_id_skip_message },
		{ _message_display_action_delete_message, _string_id_delete_message },
		{ _message_display_action_send_feedback, _string_id_send_feedback },
		{ _message_display_action_reply_to_message, _string_id_reply_to_message }
	};

	format_text_item(item, skin, 0, table, k_number_of_message_display_actions);
}

void c_xbox_live_message_display_list::send_feedback(s_event_record *const &event)
{
	display_feedback_interface_on_target_players_message(event->controller);
}

void c_xbox_live_message_display_list::reply_to_message(s_event_record *const &event)
{
	send_message_to_target_online_user(event->controller, _message_type_chatter);
	match_assert(THIS_FILE, 190, m_current_message);
	match_assert(THIS_FILE, 191, online_message_is_title_specific_custom(m_current_message));
	online_received_message_delete(event->controller, m_current_message->message_id, false);
}

void c_xbox_live_message_display_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_message_display_list_item_datum *datum = DATUM_GET(m_list_data, datum_index, s_message_display_list_item_datum);

		switch (datum->action)
		{
		case _message_display_action_accept_friend_request:
			accept_friend_request(event);
			break;
		case _message_display_action_decline_friend_request:
			decline_friend_request(event);
			break;
		case _message_display_action_decline_and_block_friend_request:
			decline_and_block_friend_request(event);
			break;
		case _message_display_action_accept_clan_request:
			accept_clan_request(event);
			break;
		case _message_display_action_decline_clan_request:
			decline_clan_request(event);
			break;
		case _message_display_action_decline_and_block_clan_request:
			decline_and_block_clan_request(event);
			break;
		case _message_display_action_accept_game_invite:
		case _message_display_action_accept_party_invite:
			accept_game_invite(event);
			break;
		case _message_display_action_decline_game_invite:
		case _message_display_action_decline_party_invite:
			delete_message(event);
			break;
		case _message_display_action_skip_message:
			skip_message(event);
			break;
		case _message_display_action_delete_message:
			delete_message(event);
			break;
		case _message_display_action_send_feedback:
			send_feedback(event);
			break;
		case _message_display_action_reply_to_message:
			reply_to_message(event);
			break;
		}
	}
}

void c_xbox_live_message_display_list::play_voice_attachment(s_event_record *const &event)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 237, parent_screen!=NULL);
	match_assert(THIS_FILE, 238, parent_screen->get_id()==_screen_live_message_display);
	static_cast<c_screen_xbox_live_message_display *>(parent_screen)->play_voice_attachment(event->controller);
}

void c_xbox_live_message_display_list::accept_friend_request(s_event_record *const &event)
{
	accept_friend_request_from_target_online_player(event->controller);
	advance_to_next_message();
}

void c_xbox_live_message_display_list::decline_friend_request(s_event_record *const &event)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 259, parent_screen!=NULL);
	match_assert(THIS_FILE, 260, parent_screen->get_id()==_screen_live_message_display);
	decline_friend_request_from_target_online_player(event->controller);
	parent_screen->transition_out();
}

bool c_xbox_live_message_display_list::confirm_block_friend_callback(e_controller_index controller_index)
{
	decline_and_block_friend_request_from_target_online_player(controller_index);
	if (m_message_display_screen != NULL)
	{
		m_message_display_screen->get_parent_screen()->transition_out();
	}
	return true;
}

void c_xbox_live_message_display_list::decline_and_block_friend_request(s_event_record *const &event)
{
	m_message_display_screen = this;
	display_error_dialog_ok_cancel(
		_user_interface_channel_game_error,
		_ui_error_confirm_block_user,
		_console_window,
		FLAG(event->controller),
		&c_xbox_live_message_display_list::confirm_block_friend_callback,
		NULL,
		NULL);
}

void c_xbox_live_message_display_list::accept_clan_request(s_event_record *const &event)
{
	user_interface_set_join_or_leave_clan_xuid(reinterpret_cast<s_xuid const *>(&get_current_message()->context));
	accept_clan_request_from_target_online_user(event->controller);
	advance_to_next_message();
}

void c_xbox_live_message_display_list::decline_clan_request(s_event_record *const &event)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 313, parent_screen!=NULL);
	match_assert(THIS_FILE, 314, parent_screen->get_id()==_screen_live_message_display);
	user_interface_set_join_or_leave_clan_xuid(reinterpret_cast<s_xuid const *>(&get_current_message()->context));
	decline_clan_request_from_target_online_user(event->controller);
	parent_screen->transition_out();
}

bool c_xbox_live_message_display_list::confirm_block_clan_callback(e_controller_index controller_index)
{
	decline_and_block_clan_request_from_target_online_user(controller_index);
	if (m_message_display_screen != NULL)
	{
		m_message_display_screen->get_parent_screen()->transition_out();
	}
	return true;
}

void c_xbox_live_message_display_list::decline_and_block_clan_request(s_event_record *const &event)
{
	m_message_display_screen = this;
	user_interface_set_join_or_leave_clan_xuid(reinterpret_cast<s_xuid const *>(&get_current_message()->context));
	display_error_dialog_ok_cancel(
		_user_interface_channel_game_error,
		_ui_error_confirm_block_user,
		_console_window,
		FLAG(event->controller),
		&c_xbox_live_message_display_list::confirm_block_clan_callback,
		NULL,
		NULL);
}

bool c_xbox_live_message_display_list::confirm_quit_campaign_callback(e_controller_index controller_index)
{
	if (m_message_display_screen != NULL)
	{
		m_message_display_screen->accept_game_invite_really(controller_index);
	}
	return true;
}

void c_xbox_live_message_display_list::accept_game_invite_really(e_controller_index controller_index)
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 370, parent_screen!=NULL);
	match_assert(THIS_FILE, 371, parent_screen->get_id()==_screen_live_message_display);
	match_assert(THIS_FILE, 372, online_message_is_game_invite(m_current_message));
	accept_game_invite_from_target_online_player(
		controller_index,
		m_current_message,
		static_cast<c_screen_xbox_live_message_display *>(parent_screen)->get_message_session_id());
}

void c_xbox_live_message_display_list::accept_game_invite(s_event_record *const &event)
{
	if (game_is_campaign())
	{
		m_message_display_screen = this;
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_confirm_quit_without_save,
			_console_window,
			FLAG(event->controller),
			&c_xbox_live_message_display_list::confirm_quit_campaign_callback,
			NULL,
			NULL);
	}
	else
	{
		accept_game_invite_really(event->controller);
	}
}

void c_xbox_live_message_display_list::skip_message(s_event_record *const &event)
{
	advance_to_next_message();
}

void c_xbox_live_message_display_list::delete_message(s_event_record *const &event)
{
	e_controller_index controller = get_first_responding_controller();
	bool block_sender = false;

	if (online_message_is_game_invite(m_current_message))
	{
		c_screen_widget *parent_screen = get_parent_screen();
		match_assert(THIS_FILE, 424, parent_screen!=NULL);
		match_assert(THIS_FILE, 425, parent_screen->get_id()==_screen_live_message_display);
		decline_game_invite_from_target_online_player(
			event->controller,
			m_current_message,
			static_cast<c_screen_xbox_live_message_display *>(parent_screen)->get_message_session_id());
	}
	else if (online_message_is_clan_recruit(m_current_message))
	{
		decline_clan_request_from_target_online_user(event->controller);
	}
	else if (online_message_is_friend_invite(m_current_message))
	{
		decline_friend_request_from_target_online_player(controller);
	}
	else
	{
		online_received_message_delete(controller, m_current_message->message_id, block_sender);
	}

	advance_to_next_message();
}

void c_xbox_live_message_display_list::advance_to_next_message()
{
	c_screen_widget *parent_screen = get_parent_screen();
	match_assert(THIS_FILE, 452, parent_screen!=NULL);
	match_assert(THIS_FILE, 453, parent_screen->get_id()==_screen_live_message_display);
	static_cast<c_screen_xbox_live_message_display *>(parent_screen)->display_next_message();
}

c_screen_xbox_live_message_display::c_screen_xbox_live_message_display(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_with_menu(_screen_live_message_display, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask)
{
	m_selection_type = _player_selection_type_none;
	m_message_count = k_maximum_number_of_messages;
	m_current_message_index = 0;
	m_message_details_task = NONE;
	m_message_data_download_task = NONE;
	m_message_language = 0;
	m_voice_data_size = 0;
	m_has_voice_attachment = false;
	m_voice_codec = 0;
	m_voice_duration_milliseconds = 0;
	m_message_session_id = 0;
	m_previous_voice_processing_mode = _voice_processing_mode_inactive;
	m_close_screen = false;
	m_message_text[0] = 0;
}

void c_screen_xbox_live_message_display::post_initialize()
{
	e_controller_index controller = get_first_responding_controller();

	online_received_messages_enumerate(controller, m_messages, &m_message_count);
	qsort_elements(m_messages, m_message_count, sizeof(s_message_summary), compare_message_elements, NULL);
	display_next_message();
	c_screen_widget::post_initialize();
	m_previous_voice_processing_mode = voice_device_get_processing_mode(get_first_responding_controller());
	voice_device_set_processing_mode(get_first_responding_controller(), _voice_processing_mode_voicemail);
}

static bool compare_message_elements(void const *a, void const *b, void const *compare_data)
{
	bool result = false;
	s_message_summary const *message_a = static_cast<s_message_summary const *>(a);
	s_message_summary const *message_b = static_cast<s_message_summary const *>(b);

	if (online_message_is_game_invite(message_b) && !online_message_is_game_invite(message_a))
	{
		result = true;
	}
	else if (online_message_is_game_invite(message_a) && !online_message_is_game_invite(message_b))
	{
		result = false;
	}
	else if (
		message_a->sent_time.high_date_time < message_b->sent_time.high_date_time ||
		(message_a->sent_time.high_date_time == message_b->sent_time.high_date_time &&
		message_a->sent_time.low_date_time < message_b->sent_time.low_date_time))
	{
		result = true;
	}

	return result;
}

void c_screen_xbox_live_message_display::dispose()
{
	if (m_voice_data_size > 0)
	{
		voice_mail_playback_end(get_first_responding_controller());
	}

	voice_device_set_processing_mode(get_first_responding_controller(), m_previous_voice_processing_mode);

	if (m_message_data_download_task != NONE)
	{
		online_task_dispose(m_message_data_download_task);
		m_message_data_download_task = NONE;
	}

	if (m_message_details_task != NONE)
	{
		online_task_dispose(m_message_details_task);
		m_message_details_task = NONE;
	}

	c_user_interface_widget::dispose();
}

void c_screen_xbox_live_message_display::update()
{
	c_bitmap_widget *progress_bar = try_and_get_nth_bitmap_widget(_message_display_voice_progress_bitmap);
	if (progress_bar != NULL)
	{
		real progress = (real)m_voice_duration_milliseconds / k_maximum_voice_message_duration_milliseconds;
		progress_bar->set_progress(progress);
	}

	if (m_close_screen || m_list.get_current_message() == NULL)
	{
		if (!screen_has_overlays())
		{
			c_screen_widget_setup_parameters setup_parameters;
			setup_parameters.initialize(
				FLAG(get_first_responding_controller()),
				_user_interface_channel_gameshell_dialog,
				_console_window,
				&c_screen_online_player_selected_dialog::load);

			switch (m_selection_type)
			{
			case _player_selection_type_friend:
				setup_parameters.m_load_function = &c_screen_online_player_selected_dialog::load_friend;
				break;
			case _player_selection_type_clanmate:
				setup_parameters.m_load_function = &c_screen_online_player_selected_dialog::load_clanmate;
				break;
			case _player_selection_type_none:
			case _player_selection_type_player:
				setup_parameters.m_load_function = &c_screen_online_player_selected_dialog::load_player;
				break;
			case _player_selection_type_pcr:
				setup_parameters.m_load_function = &c_screen_online_player_selected_dialog::load_pcr;
				break;
			}

			setup_parameters.load();
			transition_out();
			m_close_screen = false;
		}
	}
	else
	{
		update_details_task();
		update_download_task();
	}

	c_user_interface_widget::update();
}

void c_screen_xbox_live_message_display::update_details_task()
{
	c_text_widget *body_text = try_and_get_nth_text_widget(_message_display_body_text);
	c_text_widget *time_text = try_and_get_nth_text_widget(_message_display_time_text);
	c_text_widget *attachment_text = try_and_get_nth_text_widget(_message_display_attachment_text);

	if (m_message_details_task != NONE)
	{
		e_online_task_status status = online_task_get_status(m_message_details_task);
		bool succeeded = false;
		bool dispose_task = true;

		switch (status)
		{
		case _online_task_in_progress:
			dispose_task = false;
			break;
		case _online_task_partial_results_available:
			dispose_task = false;
			break;
		case _online_task_complete_success:
			succeeded = true;
			break;
		}

		if (succeeded)
		{
			bool requires_download = false;
			unsigned long bytes_retrieved;

			if (user_interface_controller_voice_allowed(get_first_responding_controller()) &&
				online_received_message_retrieve_property(
					m_message_details_task,
					_online_message_property_text,
					m_message_text,
					sizeof(m_message_text),
					&requires_download,
					&bytes_retrieved))
			{
				user_interface_text_make_safe(m_message_text, k_maximum_message_display_text_length);
				if (online_received_message_retrieve_property(
					m_message_details_task,
					_online_message_property_language,
					&m_message_language,
					sizeof(m_message_language),
					&requires_download,
					&bytes_retrieved))
				{
#ifdef _XBOX
					if (m_message_language != XGetLanguage())
					{
						error(_error_silent, "received a message in a foreign language, huzzah");
					}
#endif
				}
				else
				{
					error(_error_silent, "failed to retrieve text message language property");
				}
			}
			else if (requires_download)
			{
				match_vwarn(THIS_FILE, 694, false, "received a text message that required downloading?");
			}

			m_voice_data_size = 0;
			m_voice_codec = 0;
			m_voice_duration_milliseconds = 0;

			if (!user_interface_controller_voice_allowed(get_first_responding_controller()))
			{
				m_has_voice_attachment = true;
			}
			else if (
				online_received_message_retrieve_property(
					m_message_details_task,
					_online_message_property_voice_codec,
					&m_voice_codec,
					sizeof(m_voice_codec),
					&requires_download,
					&bytes_retrieved) &&
				m_voice_codec == XONLINE_PROP_VOICE_DATA_CODEC_WMAVOICE_V90 &&
				online_received_message_retrieve_property(
					m_message_details_task,
					_online_message_property_voice_duration,
					&m_voice_duration_milliseconds,
					sizeof(m_voice_duration_milliseconds),
					&requires_download,
					&bytes_retrieved) &&
				(online_received_message_retrieve_property(
					m_message_details_task,
					_online_message_property_voice_data,
					m_voice_data,
					sizeof(m_voice_data),
					&requires_download,
					&bytes_retrieved) ||
				requires_download))
			{
				m_has_voice_attachment = true;
				if (requires_download)
				{
					match_assert(THIS_FILE, 736, m_message_data_download_task==NONE);
					m_message_data_download_task = online_received_message_download_attachment(
						m_message_details_task,
						_online_message_property_voice_data,
						m_voice_data,
						sizeof(m_voice_data));
					if (m_message_data_download_task != NONE)
					{
						console_printf("beginning download of vmail attachment (%d bytes)", bytes_retrieved);
					}
				}

				if (m_voice_data_size > 0 && m_voice_duration_milliseconds > 0)
				{
					console_printf("finished downloading vmail attachment for current message");
				}
			}

			m_message_session_id = 0;
			if (online_received_message_retrieve_property(
				m_message_details_task,
				_online_message_property_session_id,
				&m_message_session_id,
				sizeof(m_message_session_id),
				&requires_download,
				&bytes_retrieved))
			{
				match_assert(THIS_FILE, 768, requires_download==false);
			}
		}

		if (dispose_task)
		{
			online_task_dispose(m_message_details_task);
			m_message_details_task = NONE;
		}
	}

	if (body_text != NULL)
	{
		if (m_message_text[0] == 0)
		{
			if (online_message_is_game_invite(m_list.get_current_message()))
			{
				bool different_title = false;
				different_title = !online_presence_title_id_is_same(m_list.get_current_message()->title_id);
				if (different_title)
				{
					body_text->set_string_from_string_id(_string_id_default_game_text);
				}
				else
				{
					body_text->set_string_from_string_id(_string_id_default_party_text);
				}
			}
			else if (online_message_is_friend_invite(m_list.get_current_message()))
			{
				body_text->set_string_from_string_id(_string_id_default_friend_text);
			}
			else if (online_message_is_clan_recruit(m_list.get_current_message()))
			{
				body_text->set_string_from_string_id(_string_id_default_clan_text);
			}
			else
			{
				body_text->set_string_from_string_id(_string_id_default_message_text);
			}
		}
		else
		{
			body_text->set_string(m_message_text);
		}
	}

	if (time_text != NULL)
	{
		FILETIME local_file_time;
		if (FileTimeToLocalFileTime(reinterpret_cast<FILETIME const *>(&m_list.get_current_message()->sent_time), &local_file_time))
		{
			SYSTEMTIME system_time;
			if (FileTimeToSystemTime(&local_file_time, &system_time))
			{
				user_interface_set_time(system_time);
				if (system_time.wHour < 12)
				{
					time_text->set_string_from_string_id(_string_id_sent_am);
				}
				else
				{
					time_text->set_string_from_string_id(_string_id_sent_pm);
				}
			}
		}
	}

	if (attachment_text != NULL)
	{
		if (m_has_voice_attachment)
		{
			attachment_text->set_visible(true);
			if (m_voice_duration_milliseconds > 0)
			{
				attachment_text->set_string_from_string_id(_string_id_voice_mail_present);
			}
			else
			{
				attachment_text->set_string_from_string_id(_string_id_voice_mail_absent);
			}
		}
		else
		{
			attachment_text->set_visible(false);
		}
	}

	if (m_has_voice_attachment && m_voice_duration_milliseconds > 0)
	{
		m_button_key_text.set_string_from_string_id(_string_id_key_default);
	}
	else
	{
		m_button_key_text.set_string_to_button_key(_button_key_a_select_b_back);
	}
}

void c_screen_xbox_live_message_display::update_download_task()
{
	if (m_message_data_download_task != NONE)
	{
		e_online_task_status status = online_task_get_status(m_message_data_download_task);
		bool succeeded = false;
		bool dispose_task = true;

		switch (status)
		{
		case _online_task_in_progress:
			dispose_task = false;
			break;
		case _online_task_partial_results_available:
			dispose_task = false;
			break;
		case _online_task_complete_success:
			succeeded = true;
			break;
		}

		if (succeeded)
		{
			void *unused_buffer;
			unsigned long bytes_total;
			bool download_succeeded = online_received_message_attachment_download_succeeded(
				m_message_data_download_task,
				&unused_buffer,
				&m_voice_data_size,
				&bytes_total);

			if (download_succeeded)
			{
				match_assert(THIS_FILE, 919, unused_buffer==m_voice_data);
				if (m_voice_data_size == bytes_total)
				{
					console_printf("finished downloading vmail attachment (%d bytes, %d ms)", m_voice_data_size, m_voice_duration_milliseconds);
					play_voice_attachment(get_first_responding_controller());
				}
				else
				{
					error(_error_silent, "only retrieved %ld of %ld total bytes of voice message attachment");
					download_succeeded = false;
				}
			}

			if (!download_succeeded)
			{
				m_voice_data_size = 0;
				m_voice_codec = 0;
				m_voice_duration_milliseconds = 0;
			}
		}

		if (dispose_task)
		{
			online_task_dispose(m_message_data_download_task);
			m_message_data_download_task = NONE;
		}
	}
}

void c_screen_xbox_live_message_display::display_next_message()
{
	s_target_online_player target_player;
	s_xuid const *target_xuid;

	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		target_xuid = online_friend_get_xuid(&target_player.online_friend);
		break;
	case _target_online_player_type_online_user:
		target_xuid = online_user_get_xuid(&target_player.online_user);
		break;
	default:
		match_unreachable(THIS_FILE, 969);
		break;
	}

	m_message_text[0] = 0;
	m_message_language = 0;
	m_voice_data_size = 0;
	m_voice_codec = 0;
	m_voice_duration_milliseconds = 0;
	m_has_voice_attachment = false;

	for (;;)
	{
		if (m_current_message_index < m_message_count)
		{
			c_text_widget *title_text = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, _message_display_title_text, false));
			e_controller_index controller = get_first_responding_controller();
			s_message_summary const *message = &m_messages[m_current_message_index];
			s_xuid const *sender_xuid = online_user_compact_get_xuid(&message->sender);
			string_id header_string;

			if (m_message_details_task != NONE)
			{
				online_task_dispose(m_message_details_task);
				m_message_details_task = NONE;
			}

			if (m_message_data_download_task != NONE)
			{
				online_task_dispose(m_message_data_download_task);
				m_message_data_download_task = NONE;
			}

			{
				bool different_title = false;
				different_title = !online_presence_title_id_is_same(message->title_id);

				if (online_users_are_identical(sender_xuid, target_xuid, false) &&
					(!online_message_is_friend_invite(message) || m_selection_type == _player_selection_type_friend) &&
					(!online_message_is_clan_recruit(message) || m_selection_type == _player_selection_type_clanmate))
				{
					if (title_text != NULL)
					{
						if (online_message_is_friend_invite(message))
						{
							header_string = _string_id_friend_request_message_header;
						}
						else if (online_message_is_game_invite(message))
						{
							header_string = _string_id_party_invite_message_header;
							if (different_title)
							{
								header_string = _string_id_game_invite_message_header;
							}
						}
						else if (online_message_is_clan_recruit(message))
						{
							header_string = _string_id_clan_request_message_header;
						}
						else if (online_message_is_tournament_reminder(message))
						{
							header_string = _string_id_tournament_reminder_message_header;
						}
						else if (online_message_is_tournament_game_invite(message))
						{
							header_string = _string_id_tournament_invite_header;
						}
						else if (online_message_is_system(message))
						{
							header_string = _string_id_system_message_header;
						}
						else if (online_message_is_title_specific_custom(message))
						{
							header_string = _string_id_title_message_header;
						}
						else
						{
							header_string = _string_id_generic_message_header;
						}
						title_text->set_string_from_string_id(header_string);
					}

					m_message_details_task = online_received_message_get_details(controller, message);
					m_list.set_current_message(message);
					m_current_message_index++;
					break;
				}
				else
				{
					m_current_message_index++;
				}
			}
		}
		else
		{
			console_printf("no more messages to display");
			m_close_screen = true;
			break;
		}
	}
}

void c_screen_xbox_live_message_display::play_voice_attachment(e_controller_index controller_index)
{
	voice_mail_playback_end(controller_index);

	if (m_voice_data_size > 0)
	{
		voice_mail_playback_begin(controller_index, m_voice_data, m_voice_data_size);
	}
	else
	{
		console_printf("no associated voice mail attachment was found");
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}
