/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_network_adapter.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_group.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_network_adapter.cpp"

enum
{
	k_network_adapter_name_length = 70
};

/* ---------- prototypes */

void get_network_adapter_item_name(long item_index, wchar_t *string, unsigned long string_count);

/* ---------- private code */

/* The names of these two are ours. */
template<unsigned long string_count>
inline void get_network_adapter_item_name(long item_index, wchar_t (&string)[string_count])
{
	get_network_adapter_item_name(item_index, string, string_count);
}

/* ---------- public code */

c_network_adapter_edit_list::c_network_adapter_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_network_adapter_edit_list::setting_selected)
{
	user_interface_networking_enumerate_network_adapters();
	m_list_data = user_interface_data_new_tracked(
		"network adapter settings edit list",
		user_interface_networking_get_network_adapter_count() + 1,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		27);
	match_assert(THIS_FILE, 28, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_network_adapter_edit_list::initialize()
{
	reset_list_item_indices();

	long item_index = user_interface_networking_get_network_adapter_index();

	if (item_index == NONE)
	{
		item_index = 0;
	}
	else
	{
		item_index++;
	}

	transfer_focus_to_child(get_children());
	send_highlighted_signal_for_item(get_children());

	if (item_index > 0)
	{
		do
		{
			advance_list(1);
		} while (--item_index);
	}
}

/* The first item is the default adapter. */
void get_network_adapter_item_name(long item_index, wchar_t *string, unsigned long string_count)
{
	match_assert(THIS_FILE, 68, string!=NULL);
	match_assert(THIS_FILE, 69, string_count>0);

	if (item_index == 0)
	{
		string[0] = 0;

		long tag_index = user_interface_locate_tag(_screen_network_adapter_menu);
		if (tag_index != NONE)
		{
			s_user_interface_screen_widget_definition const *definition = user_interface_widget_definition_get(tag_index);
			string_list_get_string(definition->string_list.index, _string_id_default_network_adapter, string, string_count);
		}
	}
	else
	{
		user_interface_networking_get_network_adapter_name(item_index - 1, string, string_count);
	}
}

void c_network_adapter_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 94, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));

	if (text != NULL)
	{
		wchar_t name[k_network_adapter_name_length];
		get_network_adapter_item_name(index, name);
		text->set_string(name);
	}
}

void c_network_adapter_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	user_interface_networking_select_network_adapter(index == 0 ? NONE : index - 1);
	user_interface_go_back(get_channel(), get_render_window());
}
