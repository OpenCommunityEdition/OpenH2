#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_error_dialog.cpp"

enum e_error_dialog_option
{
	_error_dialog_option_ok = 0,
	_error_dialog_option_cancel,
	k_number_of_error_dialog_options
};

/* ---------- types */

class c_error_dialog_ok_cancel_list : public c_list_widget
{
public:
	c_error_dialog_ok_cancel_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_error_dialog_options;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event_record, long const &datum_index);

	void set_ok_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_ok_button_clicked_callback = callback;
	}

	void set_cancel_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_cancel_button_clicked_callback = callback;
	}

	void set_back_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_back_button_clicked_callback = callback;
	}

	bool (*get_back_button_clicked_callback())(e_controller_index)
	{
		return m_back_button_clicked_callback;
	}

protected:
	c_list_item_widget m_list_items[k_number_of_error_dialog_options];
	bool (*m_ok_button_clicked_callback)(e_controller_index);
	bool (*m_cancel_button_clicked_callback)(e_controller_index);
	bool (*m_back_button_clicked_callback)(e_controller_index); /* in place of the cancel button's; the name is ours */
	c_slot2<c_error_dialog_ok_cancel_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_error_dialog_ok_cancel : public c_screen_error_dialog
{
public:
	c_screen_error_dialog_ok_cancel(e_user_interface_channel channel, e_window_index window_index, short controller_mask);

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();
	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_error_dialog_ok_cancel::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void set_ok_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_ok_cancel_list.set_ok_button_clicked_callback(callback);
	}

	void set_cancel_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_ok_cancel_list.set_cancel_button_clicked_callback(callback);
	}

	void set_back_button_clicked_callback(bool (*callback)(e_controller_index))
	{
		m_ok_cancel_list.set_back_button_clicked_callback(callback);
	}

private:
	bool handle_automation_event(s_event_record *event);

protected:
	c_error_dialog_ok_cancel_list m_ok_cancel_list;
};

/* ---------- public code */

c_screen_error_dialog::c_screen_error_dialog(
	e_screen_id screen_id,
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(screen_id, channel, window_index, controller_mask),
	m_error(_ui_error_unknown),
	m_title(),
	m_message(),
	m_ok_text(),
	m_cancel_text(),
	m_update_callback(NULL)
{
	m_default_button.set_raw_value(_default_error_button_none);
}

bool c_screen_error_dialog::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			handled = true;
			break;
		case _controller_component_button_y:
			handled = true;
			break;
		}
	}

	return handled;
}

void c_screen_error_dialog::set_error(e_ui_error error_code, e_error_display_data_reason reason)
{
	s_displayed_error error_display_data;
	long string_list_index;

	user_interface_get_error_display_data(error_code, reason, &error_display_data);
	m_title.clear();
	m_message.clear();
	m_ok_text.clear();
	m_cancel_text.clear();
	m_error = error_code;

	if (error_display_data.string_list_index != NONE)
	{
		string_list_index = error_display_data.string_list_index;

		string_list_get_normal_string(string_list_index, error_display_data.title, &m_title);
		string_list_get_normal_string(string_list_index, error_display_data.message, &m_message);
		string_list_get_normal_string(string_list_index, error_display_data.ok, &m_ok_text);
		string_list_get_normal_string(string_list_index, error_display_data.cancel, &m_cancel_text);
	}
	else
	{
		get_string_by_string_id(error_display_data.title, &m_title);
		get_string_by_string_id(error_display_data.message, &m_message);
		get_string_by_string_id(error_display_data.ok, &m_ok_text);
		get_string_by_string_id(error_display_data.cancel, &m_cancel_text);
	}

	set_default_button(&error_display_data.default_button);
}

void c_screen_error_dialog::set_text(wchar_t const *title, wchar_t const *message)
{
	if (title != NULL)
	{
		m_title.set(title);
	}

	if (message != NULL)
	{
		m_message.set(message);
	}
}

c_screen_error_dialog_ok::c_screen_error_dialog_ok(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_error_dialog(_screen_error_dialog_ok, channel, window_index, controller_mask),
	m_ok_button(0, controller_mask),
	m_ok_slot(this, &c_screen_error_dialog_ok::ok),
	m_ok_button_clicked_callback(NULL)
{
}

void c_screen_error_dialog_ok::ok(s_event_record *const &event_record, short const &button_index)
{
	bool close;

	if (m_ok_button_clicked_callback != NULL)
	{
		close = m_ok_button_clicked_callback(event_record->controller);
	}
	else
	{
		close = true;
	}

	if (close)
	{
		transition_out();
	}
}

bool c_screen_error_dialog_ok::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 387, event!=NULL);

	if (event->type == _event_type_automation && event->event_value == _automation_mode_matchmaking)
	{
		bool close = true;

		if (m_ok_button_clicked_callback != NULL)
		{
			close = m_ok_button_clicked_callback(k_no_controller);
		}

		if (close)
		{
			transition_out();
		}

		handled = true;
	}

	if (event->type == _event_type_character)
	{
		switch (event->component)
		{
		case '\r':
		case '\x1b':
		case 'A':
		case 'B':
			ok(event, event->component);
			user_interface_play_sound(_user_interface_sound_effect_selection);
			break;
		}
	}
	else if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			ok(event, event->component);
			user_interface_play_sound(_user_interface_sound_effect_selection);
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_error_dialog::handle_event(event);
	}

	return handled;
}

c_error_dialog_ok_cancel_list::c_error_dialog_ok_cancel_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_ok_button_clicked_callback(NULL),
	m_cancel_button_clicked_callback(NULL),
	m_back_button_clicked_callback(NULL),
	m_item_selected_slot(this, &c_error_dialog_ok_cancel_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("error ok/cancel list", k_number_of_error_dialog_options, sizeof(s_list_item_datum), THIS_FILE, 458);
	match_assert(THIS_FILE, 459, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_error_dialog_ok_cancel_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 477, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = item->try_and_get_nth_text_widget(0);

	if (text != NULL)
	{
		c_screen_error_dialog *parent_screen = static_cast<c_screen_error_dialog *>(get_parent_screen());
		wchar_t const *ok_text = parent_screen->get_ok_text();
		wchar_t const *cancel_text = parent_screen->get_cancel_text();

		switch (index)
		{
		case _error_dialog_option_ok:
			if (ok_text != NULL && *ok_text != L'\0')
			{
				text->set_string(ok_text);
			}
			else
			{
				text->set_string_from_string_id(_string_id_ok_button_label);
			}
			break;
		case _error_dialog_option_cancel:
			if (cancel_text != NULL && *cancel_text != L'\0')
			{
				text->set_string(cancel_text);
			}
			else
			{
				text->set_string_from_string_id(_string_id_cancel_button_label);
			}
			break;
		}
	}
}

void c_error_dialog_ok_cancel_list::item_selected(s_event_record *const &event_record, long const &datum_index)
{
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	bool should_close = true;

	switch (index)
	{
	case _error_dialog_option_ok:
		if (m_ok_button_clicked_callback != NULL)
		{
			should_close = m_ok_button_clicked_callback(event_record->controller);
		}
		break;
	case _error_dialog_option_cancel:
		if (m_cancel_button_clicked_callback != NULL)
		{
			should_close = m_cancel_button_clicked_callback(event_record->controller);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 541);
		break;
	}

	if (should_close)
	{
		c_screen_widget *screen = get_parent_screen();

		if (screen != NULL)
		{
			screen->transition_out();
		}
	}
}

c_screen_error_dialog_ok_cancel::c_screen_error_dialog_ok_cancel(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_error_dialog(_screen_error_dialog_ok_cancel, channel, window_index, controller_mask),
	m_ok_cancel_list(controller_mask)
{
	m_ok_cancel_list.set_select_items_on_focus(true);
}

void c_screen_error_dialog_ok_cancel::post_initialize()
{
	if (m_default_button == _default_error_button_none)
	{
	}
	else if (m_default_button == _default_error_button_ok)
	{
		m_ok_cancel_list.restore_focused_list_item_by_absolute_index(_error_dialog_option_ok);
	}
	else if (m_default_button == _default_error_button_cancel)
	{
		m_ok_cancel_list.restore_focused_list_item_by_absolute_index(_error_dialog_option_cancel);
	}

	c_screen_widget::post_initialize();
}

bool c_screen_error_dialog_ok_cancel::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}

	bool close = false;

	if (!handled && event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (m_ok_cancel_list.get_back_button_clicked_callback() != NULL)
			{
				close = m_ok_cancel_list.get_back_button_clicked_callback()(event->controller);
			}
			else
			{
				m_ok_cancel_list.item_selected(event, _error_dialog_option_cancel);
			}

			handled = true;
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_error_dialog::handle_event(event);
	}

	if (handled && close)
	{
		transition_out();
	}

	return handled;
}

bool c_screen_error_dialog_ok_cancel::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 681, event!=NULL);
	match_assert(THIS_FILE, 683, event->type==_event_type_automation);

	if (event->event_value == _automation_mode_matchmaking)
	{
		switch (get_error())
		{
		case _ui_error_xblive_cannot_access_service:
		case _ui_error_xblive_servers_too_busy:
		case _ui_error_xblive_duplicate_logon:
		case _ui_error_xblive_connection_to_xbox_live_lost:
			transition_out();
			handled = true;
			break;
		}
	}

	return handled;
}

wchar_t const *user_interface_get_precaching_failed_text(void)
{
	static c_static_wchar_string<512> text;
	long tag_index = user_interface_locate_tag(_screen_multiplayer_pregame_lobby);

	text.set(L"");

	if (tag_index != NONE)
	{
		s_user_interface_screen_widget_definition const *definition = user_interface_widget_definition_get(tag_index);
		long string_list_index = definition->string_list.index;
		string_id string = _string_id_precaching_failed;

		if (user_interface_squad_local_peer_failed_precaching(NULL))
		{
			string = _string_id_precaching_failed_locally;
		}

		string_list_get_normal_string(string_list_index, string, &text);
	}

	return text;
}
