#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_choose_emblem.h"
#include "interface/screens/screen_choose_player_color.h"
#include "interface/screens/screen_choose_player_model.h"
#include "interface/screens/screen_multiplayer_profile_settings_menu.h"
#include "interface/screens/screen_multiplayer_settings_menu.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_settings_menu.cpp"

/* the program loads this number from a variable of this file; the name is ours */
static real const k_disabled_button_key_alpha = 0.2f;

/* ---------- public code */

c_multiplayer_setting_edit_list::c_multiplayer_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("multiplayer settings edit list", k_number_of_multiplayer_settings, sizeof(s_list_item_datum), THIS_FILE, 32);
	match_assert(THIS_FILE, 33, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiplayer_setting_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _multiplayer_setting_model:
			load_console_dialog(FLAG(event->controller), c_screen_choose_model::load);
			break;
		case _multiplayer_setting_primary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_primary);
			break;
		case _multiplayer_setting_secondary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_secondary);
			break;
		case _multiplayer_setting_tertiary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_tertiary);
			break;
		case _multiplayer_setting_quaternary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_quaternary);
			break;
		case _multiplayer_setting_foreground_emblem:
			load_console_dialog(FLAG(event->controller), c_screen_choose_emblem::load_function_from_emblem_component_type(_emblem_component_foreground));
			break;
		case _multiplayer_setting_background_emblem:
			load_console_dialog(FLAG(event->controller), c_screen_choose_emblem::load_function_from_emblem_component_type(_emblem_component_background));
			break;
		default:
			match_unreachable(THIS_FILE, 148);
			break;
		}
	}
}

void c_screen_multiplayer_setting_menu::update()
{
	c_user_interface_widget::update();

	s_player_profile *profile = user_interface_get_edit_player_profile();
	if (profile != NULL)
	{
		c_player_widget_representation representation;
		representation.set_player_appearance(&profile->appearance);
		representation.set_player_name(profile->name);
		update_player_widgets(&representation, 1);
	}
	else
	{
		update_player_widgets(NULL, 0);
	}

	{
		c_model_widget *masterchief_widget = try_and_get_nth_model_widget(0);
		if (profile != NULL)
		{
			masterchief_widget->set_appearance(&profile->appearance, _player_character_type_masterchief);
		}
		else
		{
			masterchief_widget->set_visible(false);
		}
	}

	{
		c_model_widget *dervish_widget = try_and_get_nth_model_widget(1);
		if (profile != NULL)
		{
			dervish_widget->set_appearance(&profile->appearance, _player_character_type_dervish);
		}
		else
		{
			dervish_widget->set_visible(false);
		}
	}

	/* the button keys of the screen below cannot be used while this one is on top of it */
	if (!is_topmost_channel())
	{
		c_screen_widget *parent_screen = get_parent_screen();
		if (parent_screen != NULL)
		{
			c_user_interface_widget *second_button_key = parent_screen->get_special_widgets()[_special_widget_first_button_key + 1];
			c_user_interface_widget *first_button_key = parent_screen->get_special_widgets()[_special_widget_first_button_key];

			if (second_button_key != NULL || first_button_key != NULL)
			{
				second_button_key->set_current_animated_alpha(k_disabled_button_key_alpha);
				parent_screen->set_button_key_widget_disabled(1, true);
				first_button_key->set_current_animated_alpha(k_disabled_button_key_alpha);
				parent_screen->set_button_key_widget_disabled(0, true);
			}
		}
	}
	else
	{
		c_screen_widget *parent_screen = get_parent_screen();
		if (parent_screen != NULL)
		{
			c_user_interface_widget *second_button_key = parent_screen->get_special_widgets()[_special_widget_first_button_key + 1];
			c_user_interface_widget *first_button_key = parent_screen->get_special_widgets()[_special_widget_first_button_key];

			if (second_button_key != NULL || first_button_key != NULL)
			{
				second_button_key->set_current_animated_alpha(1.0f);
				parent_screen->set_button_key_widget_disabled(1, false);
				first_button_key->set_current_animated_alpha(1.0f);
				parent_screen->set_button_key_widget_disabled(0, false);
			}
		}
	}
}

void c_multiplayer_setting_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 51, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *setting_title = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
	c_text_widget *value = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 1, false));
	s_player_profile *profile = user_interface_get_edit_player_profile();
	string_id text_id;

	if (setting_title != NULL && value != NULL && profile != NULL)
	{
		switch (index)
		{
		case _multiplayer_setting_model:
			setting_title->set_string_from_string_id(_string_id_player_model);
			value->set_string_from_string_id(user_interface_get_player_model_string(profile->appearance.player_character_type));
			break;
		case _multiplayer_setting_primary_color:
			setting_title->set_string_from_string_id(_string_id_change_color0_name);
			text_id = color_index_to_string_id(profile->appearance.change_color_index[_object_change_color_primary]);
			value->set_string_from_string_id(text_id);
			break;
		case _multiplayer_setting_secondary_color:
			setting_title->set_string_from_string_id(_string_id_change_color1_name);
			text_id = color_index_to_string_id(profile->appearance.change_color_index[_object_change_color_secondary]);
			value->set_string_from_string_id(text_id);
			break;
		case _multiplayer_setting_tertiary_color:
			setting_title->set_string_from_string_id(_string_id_change_color2_name);
			text_id = color_index_to_string_id(profile->appearance.change_color_index[_object_change_color_tertiary]);
			value->set_string_from_string_id(text_id);
			break;
		case _multiplayer_setting_quaternary_color:
			setting_title->set_string_from_string_id(_string_id_change_color3_name);
			text_id = color_index_to_string_id(profile->appearance.change_color_index[_object_change_color_quaternary]);
			value->set_string_from_string_id(text_id);
			break;
		case _multiplayer_setting_foreground_emblem:
			setting_title->set_string_from_string_id(_string_id_emblem_foreground);
			text_id = foreground_emblem_index_to_string_id(profile->appearance.emblem_info.foreground_emblem_index);
			value->set_string_from_string_id(text_id);
			break;
		case _multiplayer_setting_background_emblem:
			setting_title->set_string_from_string_id(_string_id_emblem_background);
			text_id = background_emblem_index_to_string_id(profile->appearance.emblem_info.background_emblem_index);
			value->set_string_from_string_id(text_id);
			break;
		default:
			setting_title->set_string_from_string_id(_string_id_invalid);
			value->set_string_from_string_id(_string_id_invalid);
			break;
		}
	}
}
