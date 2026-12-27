/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_multiple_choice_dialog.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "math/integer_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_multiple_choice_dialog.cpp"

/* ---------- types */

struct s_multiple_choice_datum : s_datum_header
{
	short index;
	string_id label;
};

/* ---------- public code */

void display_multiple_choice_dialog(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask,
	t_multiple_choice_item_selected_callback item_selected_callback,
	string_id message,
	long item_count,
	string_id item_labels[])
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(controller_mask, channel, window_index, c_screen_multiple_choice_dialog::load);
	c_screen_multiple_choice_dialog *screen = static_cast<c_screen_multiple_choice_dialog *>(parameters.load());
	match_assert(THIS_FILE, 35, screen!=NULL);
	screen->set_message(message);
	screen->set_item_selected_callback(item_selected_callback);
	screen->set_multiple_choice_item_count_and_labels(item_count, item_labels);
}

c_multiple_choice_list::c_multiple_choice_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_callback(NULL),
	m_item_selected_slot(this, &c_multiple_choice_list::item_selected)
{
	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiple_choice_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 62, item!=NULL);

	long datum_index = item->get_data_index();
	s_multiple_choice_datum *datum = DATUM_GET(m_list_data, datum_index, s_multiple_choice_datum);
	c_text_widget *text = item->try_and_get_nth_text_widget(0);

	if (text != NULL)
	{
		text->set_string_from_string_id(datum->label);
	}
}

void c_multiple_choice_list::item_selected(s_event_record *const &event, long const &datum_index)
{
	bool dismiss = false;

	if (m_item_selected_callback != NULL)
	{
		s_multiple_choice_datum *datum = DATUM_GET(m_list_data, datum_index, s_multiple_choice_datum);
		dismiss = m_item_selected_callback(event->controller, datum->index);
	}

	if (dismiss)
	{
		get_parent_screen()->transition_out();
	}
}

void c_multiple_choice_list::set_multiple_choice_item_count_and_labels(long count, string_id *const labels)
{
	match_assert(THIS_FILE, 101, count>0);
	match_assert(THIS_FILE, 102, labels!=NULL);
	match_assert(THIS_FILE, 103, m_list_data==NULL);

	m_list_data = user_interface_data_new_tracked("multiple choice list", count, sizeof(s_multiple_choice_datum), THIS_FILE, 108);
	match_assert(THIS_FILE, 109, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < count; index++)
	{
		long data_index = datum_new(m_list_data);
		s_multiple_choice_datum *datum = DATUM_GET(m_list_data, data_index, s_multiple_choice_datum);
		datum->index = static_cast<short>(index);
		datum->label = labels[index];
	}
}
