/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_clan_member_privileges.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online_clan_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_clan_member_privileges.cpp"

/* ---------- types */

struct s_clan_privilege_datum : s_datum_header
{
	short privilege_level;
};

/* ---------- globals */

c_clan_member_privileges_list *c_clan_member_privileges_list::m_privilege_list;

/* ---------- public code */

c_clan_member_privileges_list::c_clan_member_privileges_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_clan_member_privileges_list::item_selected),
	m_new_level(_game_clan_privilege_level_member)
{
	m_list_data = user_interface_data_new_tracked("clan member privileges", NUMBER_OF_CLAN_PRIVILEGE_LEVELS, sizeof(s_clan_privilege_datum), THIS_FILE, 30);
	match_assert(THIS_FILE, 31, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_privilege_datum)->privilege_level = _game_clan_privilege_level_recruit;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_privilege_datum)->privilege_level = _game_clan_privilege_level_member;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_privilege_datum)->privilege_level = _game_clan_privilege_level_staff;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_privilege_datum)->privilege_level = _game_clan_privilege_level_overlord;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_clan_member_privileges_list::initialize()
{
	c_list_widget::initialize();
	try_setting_list_to_target_player_clan_privilege_level();
}

void c_clan_member_privileges_list::try_setting_list_to_target_player_clan_privilege_level()
{
	s_online_clan clan;
	s_clan_member member;
	user_interface_get_target_player_clan(&clan, &member);

	bool valid = member.xuid.userid != 0;
	if (valid)
	{
		switch (member.properties.privilege_level)
		{
		case _game_clan_privilege_level_recruit:
			restore_focused_list_item_by_absolute_index(_game_clan_privilege_level_recruit);
			break;
		case _game_clan_privilege_level_member:
			restore_focused_list_item_by_absolute_index(_game_clan_privilege_level_member);
			break;
		case _game_clan_privilege_level_staff:
			restore_focused_list_item_by_absolute_index(_game_clan_privilege_level_staff);
			break;
		case _game_clan_privilege_level_overlord:
			restore_focused_list_item_by_absolute_index(_game_clan_privilege_level_overlord);
			break;
		}
	}
	else
	{
		console_printf("unable to determine the target player's clan member info");
	}
}

void c_clan_member_privileges_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[NUMBER_OF_CLAN_PRIVILEGE_LEVELS] =
	{
		{ _game_clan_privilege_level_recruit, _string_id_peon },
		{ _game_clan_privilege_level_member, _string_id_member },
		{ _game_clan_privilege_level_staff, _string_id_administrator },
		{ _game_clan_privilege_level_overlord, _string_id_superuser }
	};
	format_text_item(item, skin, 0, table, NUMBER_OF_CLAN_PRIVILEGE_LEVELS);
}

bool c_clan_member_privileges_list::confirm_change_clan_member_level_callback(e_controller_index controller_index)
{
	if (m_privilege_list != NULL)
	{
		change_clan_member_privilege_level_for_target_online_user(controller_index, m_privilege_list->get_new_level());
		m_privilege_list->get_parent_screen()->transition_out();
	}

	return true;
}

void c_clan_member_privileges_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_clan_privilege_datum *datum = static_cast<s_clan_privilege_datum *>(datum_try_and_get(m_list_data, datum_index));
		if (datum != NULL)
		{
			m_new_level = static_cast<e_game_clan_privilege_level>(datum->privilege_level);
			m_privilege_list = this;
			display_error_dialog_ok_cancel(
				_user_interface_channel_game_error,
				_ui_error_confirm_change_clan_member_level,
				_console_window,
				FLAG(event->controller),
				confirm_change_clan_member_level_callback,
				NULL,
				NULL);
		}
	}
}
