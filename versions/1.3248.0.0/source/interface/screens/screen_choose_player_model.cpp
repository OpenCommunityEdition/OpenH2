#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_choose_player_model.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_choose_player_model.cpp"

/* ---------- public code */

c_choose_model_list::c_choose_model_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_choose_model_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("choose model list", k_choose_model_list_item_count, sizeof(s_list_item_datum), THIS_FILE, 26);
	match_assert(THIS_FILE, 27, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_choose_model_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 45, item!=NULL);

	long datum_index = item->get_data_index();
	e_player_character_type type = (e_player_character_type)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string;
	if (text != NULL)
	{
		string = user_interface_get_player_model_string(type);
		text->set_string_from_string_id(string);
	}
}

void c_screen_choose_model::update()
{
	if (!get_current_animation_transitioning_out())
	{
		long index = m_list.get_focused_item_index();
		e_player_character_type type = (e_player_character_type)DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		s_player_profile *profile = user_interface_get_edit_player_profile();
		profile->appearance.player_character_type = type;
	}

	c_user_interface_widget::update();
}

void c_choose_model_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	e_player_character_type type = (e_player_character_type)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	profile->appearance.player_character_type = type;
	if (!profile->appearance.player_character_type.in_range())
	{
		profile->appearance.player_character_type = _player_character_type_masterchief;
	}

	user_interface_go_back(get_channel(), get_render_window());
}
