#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_choose_emblem.h"
#include "interface/screens/screen_multiplayer_settings_menu.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_choose_emblem.cpp"

/* ---------- prototypes */

void emblem_set_component_index(s_emblem_info *emblem_info, e_emblem_component_type component_type, byte index);
static byte emblem_get_component_index(s_emblem_info const *emblem_info, e_emblem_component_type component_type);
static void emblem_get_valid_component_indices(s_player_profile const *player_profile, e_emblem_component_type component_type, c_static_flags<k_number_of_foreground_emblems> *out_valid_indices);

/* ---------- public code */

c_choose_emblem_list::c_choose_emblem_list(short controller_mask, e_emblem_component_type component_type) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_choose_emblem_list::setting_selected),
	m_component_type(component_type)
{
	m_list_data = user_interface_data_new_tracked("choose emblem list", k_number_of_foreground_emblems, sizeof(s_list_item_datum), THIS_FILE, 34);
	match_assert(THIS_FILE, 35, m_list_data!=NULL);
	data_make_valid(m_list_data);

	c_static_flags<k_number_of_foreground_emblems> valid_indices;
	emblem_get_valid_component_indices(user_interface_get_edit_player_profile(), m_component_type, &valid_indices);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		if (valid_indices.test(i))
		{
			datum_new_at_absolute_index(m_list_data, i);
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_choose_emblem_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 58, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text != NULL)
	{
		text->set_string_from_string_id(emblem_index_to_string_id(index));
	}
}

void c_choose_emblem_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	emblem_set_component_index(&profile->appearance.emblem_info, m_component_type, absolute_index);
	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_choose_emblem::post_initialize()
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	if (profile != NULL)
	{
		m_list.restore_focused_list_item_by_absolute_index(emblem_get_component_index(&profile->appearance.emblem_info, m_component_type));
	}

	c_screen_widget::post_initialize();
}

void c_screen_choose_emblem::update()
{
	if (!get_current_animation_transitioning_out())
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		long focused_item_index = m_list.get_focused_item_index();
		if (focused_item_index != NONE)
		{
			short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(focused_item_index);
			emblem_set_component_index(&profile->appearance.emblem_info, m_component_type, absolute_index);
		}

		c_hud_widget *hud = try_and_get_nth_hud_widget(0);
		if (hud != NULL)
		{
			hud->set_player_appearance(NONE, NONE, &profile->appearance);
		}
	}

	c_user_interface_widget::update();
}

bool c_screen_choose_emblem::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_x:
			if (m_component_type == _emblem_component_foreground)
			{
				s_player_profile *profile = user_interface_get_edit_player_profile();
				profile->appearance.emblem_info.flags.toggle(_emblem_info_flag_alternate_foreground_channel_off);
				handled = true;
			}
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_player_appearance_base::handle_event(event);
	}

	return handled;
}

/* ---------- private code */

void emblem_set_component_index(s_emblem_info *emblem_info, e_emblem_component_type component_type, byte index)
{
	match_assert(THIS_FILE, 177, emblem_info);

	switch (component_type)
	{
	case _emblem_component_foreground:
		emblem_info->foreground_emblem_index = index;
		break;

	case _emblem_component_background:
		emblem_info->background_emblem_index = index;
		break;

	default:
		match_unreachable(THIS_FILE, 189);
		break;
	}
}

static byte emblem_get_component_index(s_emblem_info const *emblem_info, e_emblem_component_type component_type)
{
	byte index = 0;

	match_assert(THIS_FILE, 200, emblem_info);

	switch (component_type)
	{
	case _emblem_component_foreground:
		index = emblem_info->foreground_emblem_index;
		break;

	case _emblem_component_background:
		index = emblem_info->background_emblem_index;
		break;

	default:
		match_unreachable(THIS_FILE, 212);
		break;
	}

	return index;
}

static void emblem_get_valid_component_indices(s_player_profile const *player_profile, e_emblem_component_type component_type, c_static_flags<k_number_of_foreground_emblems> *out_valid_indices)
{
	match_assert(THIS_FILE, 223, player_profile);
	match_assert(THIS_FILE, 224, out_valid_indices);

#pragma push_macro("memset")
#undef memset
	memset(out_valid_indices->get_writable_bits_direct(), 0, sizeof(*out_valid_indices));
#pragma pop_macro("memset")

	switch (component_type)
	{
	case _emblem_component_foreground:
		out_valid_indices->set_range(k_number_of_foreground_emblems);
		break;

	case _emblem_component_background:
		out_valid_indices->set_range(k_number_of_background_emblems);
		break;

	default:
		match_unreachable(THIS_FILE, 238);
		break;
	}
}
