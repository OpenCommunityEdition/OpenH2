#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_about_dialog.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "shell/shell.h"
#include "shell/shell_title_version.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_about_dialog.cpp"

enum
{
	k_number_of_about_dialog_items = 1,

	_about_dialog_text_versions = 3
};

/* ---------- public code */

c_about_dialog_edit_list::c_about_dialog_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_about_dialog_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"About dialog edit list",
		k_number_of_about_dialog_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		20);
	match_assert(THIS_FILE, 21, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_about_dialog_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 39, item!=NULL);
}

void c_screen_about_dialog_menu::update()
{
	wchar_t const *product_id = shell_get_product_id();
	unsigned long version = shell_get_title_version();
	c_text_widget *text_widget = try_and_get_nth_text_widget(_about_dialog_text_versions);
	c_static_wchar_string<512> version_string;

	if (version == NONE)
	{
		get_string_by_string_id(_string_id_settings_invalid_version, &version_string);
	}
	else
	{
		version_string.print(L"%u.%u.%u.%u", shell_title_version_get_major(version), shell_title_version_get_minor(version), shell_title_version_get_build(version), shell_title_version_get_qfe(version));
	}

	c_user_interface_text *text = text_widget->get_text();
	c_static_wchar_string<512> format;
	get_string_by_string_id(_string_id_settings_about_format, &format);

	c_static_wchar_string<512> about_string;
	about_string.print(format.get_string(), product_id, version_string.get_string());
	text->set_string(about_string.get_string());

	c_screen_with_menu::update();
}

void c_about_dialog_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
}
