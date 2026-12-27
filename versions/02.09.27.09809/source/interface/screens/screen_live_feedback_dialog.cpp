/*
SCREEN_LIVE_FEEDBACK_DIALOG.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_live_feedback_dialog.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_data_cache.h"
#include "networking/online/online_friends_list_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_live_feedback_dialog.cpp"

/* ---------- types */

struct s_feedback_datum : s_datum_header
{
	short feedback;
};

/* ---------- globals */

c_live_feedback_list *c_live_feedback_list::m_feedback_list;

/* ---------- public code */

c_live_feedback_list::c_live_feedback_list(short controller_mask, e_player_feedback_type feedback_type) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_feedback_selected_slot(this, &c_live_feedback_list::feedback_selected),
	m_feedback_type(feedback_type)
{
	s_xuid const *target_player_xuid;
	s_xuid clan_xuid;
	s_target_online_player target;
	wchar_t clan_name[k_maximum_clan_name_length];

	user_interface_get_target_player(&target);
	target_player_xuid = user_interface_get_target_player_xuid(&target);
	bool has_clan = g_clan_data_cache.get_clan_data(_clan_get_clan_data_query_if_necessary, target_player_xuid, clan_name, &clan_xuid) &&
		clan_xuid.userid != 0;

	m_list_data = user_interface_data_new_tracked("feedback list", k_number_of_online_feedback_types, sizeof(s_feedback_datum), THIS_FILE, 44);
	match_assert(THIS_FILE, 45, m_list_data!=NULL);
	data_make_valid(m_list_data);

	if (m_feedback_type == _player_feedback_type_player)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_good_attitude;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_good_session;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_bad_nickname;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_bad_gameplay;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_screaming;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_harassment;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_lewdness;
		if (has_clan)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_bad_clan_name;
		}
	}
	else if (m_feedback_type == _player_feedback_type_message)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_spam_message;
		DATUM_GET(m_list_data, datum_new(m_list_data), s_feedback_datum)->feedback = _online_player_feedback_inappropriate_message;
	}

	connect(&m_item_selected_signal, &m_feedback_selected_slot);
}

void c_live_feedback_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 78, item!=NULL);

	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	long data_index = item->get_data_index();
	s_feedback_datum *datum = static_cast<s_feedback_datum *>(datum_try_and_get(m_list_data, data_index));

	if (text != NULL && datum != NULL)
	{
		string_id text_id;
		switch (datum->feedback)
		{
		case _online_player_feedback_good_attitude:
			text_id = _string_id_good_attitude;
			break;
		case _online_player_feedback_good_session:
			text_id = _string_id_fun_session;
			break;
		case _online_player_feedback_bad_nickname:
			text_id = _string_id_bad_nickname;
			break;
		case _online_player_feedback_bad_gameplay:
			text_id = _string_id_cheating;
			break;
		case _online_player_feedback_screaming:
			text_id = _string_id_verbally_abusive;
			break;
		case _online_player_feedback_harassment:
			text_id = _string_id_harassment;
			break;
		case _online_player_feedback_lewdness:
			text_id = _string_id_lewdness;
			break;
		case _online_player_feedback_bad_clan_name:
			text_id = _string_id_bad_clan_name;
			break;
		case _online_player_feedback_inappropriate_message:
			text_id = _string_id_message_inappropriate;
			break;
		case _online_player_feedback_spam_message:
			text_id = _string_id_message_spam;
			break;
		default:
			text_id = _string_id_invalid;
			break;
		}

		text->set_string_from_string_id(text_id);
	}
}

bool c_live_feedback_list::confirm_send_negative_feedback_callback(e_controller_index controller_index)
{
	if (m_feedback_list != NULL)
	{
		s_target_online_player target_player;
		user_interface_get_target_player(&target_player);
		s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);
		e_online_player_feedback feedback = m_feedback_list->get_feedback();
#ifdef _XBOX
		if (target_xuid != NULL && target_xuid->userid != 0)
		{
			online_user_feedback(controller_index, target_xuid, feedback);
		}
#endif
		user_interface_go_back(m_feedback_list->get_channel(), m_feedback_list->get_render_window());
	}

	return true;
}

void c_live_feedback_list::feedback_selected(s_event_record * const &event, long const &datum_index)
{
	s_feedback_datum *item_data = static_cast<s_feedback_datum *>(datum_try_and_get(m_list_data, datum_index));
	if (item_data != NULL)
	{
		m_feedback = static_cast<e_online_player_feedback>(item_data->feedback);

		s_target_online_player target_player;
		user_interface_get_target_player(&target_player);
		s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);

#ifdef _XBOX
		if (target_xuid != NULL && target_xuid->userid != 0)
		{
			if (m_feedback > _online_player_feedback_good_session)
			{
				m_feedback_list = this;
				display_error_dialog_ok_cancel(
					_user_interface_channel_game_error,
					_ui_error_confirm_negative_feedback,
					_console_window,
					FLAG(event->controller),
					confirm_send_negative_feedback_callback,
					NULL,
					NULL);
			}
			else
			{
				online_user_feedback(event->controller, target_xuid, get_feedback());
				user_interface_go_back(get_channel(), get_render_window());
			}
		}
		else
#endif
		{
			error(_error_silent, "target player xuid invalid");
			user_interface_go_back(get_channel(), get_render_window());
		}
	}
}

c_screen_widget *c_live_feedback_dialog::load_internal(c_screen_widget_setup_parameters *parameters, e_player_feedback_type feedback_type)
{
	c_screen_widget *screen = UI_NEW(THIS_FILE, 183) c_live_feedback_dialog(
		parameters->m_channel,
		parameters->m_window_index,
		parameters->m_controller_mask,
		feedback_type);

	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
	}

	return screen;
}

c_screen_widget *c_live_feedback_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_feedback_type_none);
}

c_screen_widget *c_live_feedback_dialog::load_for_player(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_feedback_type_player);
}

c_screen_widget *c_live_feedback_dialog::load_for_message(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_feedback_type_message);
}

c_screen_widget *(*c_live_feedback_dialog::get_load_function(void))(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*result)(c_screen_widget_setup_parameters *) = load;
	switch (m_feedback_type)
	{
	case _player_feedback_type_player:
		result = load_for_player;
		break;
	case _player_feedback_type_message:
		result = load_for_message;
		break;
	}
	return result;
}
