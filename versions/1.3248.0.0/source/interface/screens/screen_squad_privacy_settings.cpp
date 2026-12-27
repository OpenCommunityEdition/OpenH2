#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_squad_privacy_settings.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_networking.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online_account_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_squad_privacy_settings.cpp"

/* ---------- public code */

c_squad_privacy_settings_list::c_squad_privacy_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_squad_privacy_settings_list::privacy_setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"squad privacy setting list",
		k_number_of_squad_join_permissions,
		sizeof(s_list_item_datum),
		THIS_FILE,
		26);
	match_assert(THIS_FILE, 27, m_list_data!=NULL);
	data_make_valid(m_list_data);

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _permission_game_open;

	if (online_connection_established())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _permission_game_invite;
	}

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _permission_game_closed;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_squad_privacy_settings_list::initialize()
{
	c_list_widget::initialize();
	try_setting_list_to_last_used_setting();
}

void c_squad_privacy_settings_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const k_table[] =
	{
		{ _permission_game_open, _string_id_open },
		{ _permission_game_invite, _string_id_invitation_only },
		{ _permission_game_closed, _string_id_closed }
	};

	format_text_item(item, skin, 0, k_table, NUMBEROF(k_table));
}

void c_squad_privacy_settings_list::privacy_setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_list_item_datum *datum = (s_list_item_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		e_squad_join_permission permission = (e_squad_join_permission)datum->value;
		user_interface_squad_set_join_permission(permission);
		user_interface_go_back(get_channel(), get_render_window());
	}
}

void c_squad_privacy_settings_list::try_setting_list_to_last_used_setting()
{
	e_squad_join_permission current_setting = user_interface_squad_get_join_permission();
	match_assert(THIS_FILE, 96, current_setting>=0 && current_setting<k_number_of_squad_join_permissions);

	c_data_iterator<s_list_item_datum> iterator;
	iterator.begin(m_list_data);
	while (iterator.next())
	{
		s_list_item_datum *datum = iterator.get_datum();
		e_squad_join_permission permission = (e_squad_join_permission)datum->value;
		if (permission == current_setting)
		{
			restore_focused_list_item_by_datum_index(iterator.get_index());
			break;
		}
	}
}
