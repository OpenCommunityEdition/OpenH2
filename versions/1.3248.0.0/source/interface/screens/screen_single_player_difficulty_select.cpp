#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "input/controllers.h"
#include "interface/screens/screen_loading_progress.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_single_player_difficulty_select.cpp"

/* ---------- public code */

c_single_player_difficulty_list::c_single_player_difficulty_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_single_player_difficulty_list::single_player_difficulty_selected),
	m_coop(false),
	m_automated(false)
{
	m_list_data = user_interface_data_new_tracked("difficulty list", k_campaign_difficulty_levels_count, sizeof(s_list_item_datum), THIS_FILE, 33);
	match_assert(THIS_FILE, 34, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_single_player_difficulty_list::initialize()
{
	c_list_widget::initialize();

	long last_difficulty;
	if (m_coop)
	{
		global_preferences_get_last_campaign_difficulty_coop(&last_difficulty);
	}
	else
	{
		global_preferences_get_last_campaign_difficulty(&last_difficulty);
	}

	while (last_difficulty > 0)
	{
		advance_list(1);
		last_difficulty--;
	}
}

bool c_single_player_difficulty_list::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	switch (event->event_value)
	{
	case _automation_mode_campaign_single_player:
		{
			m_automated = true;
			long focused_index = get_focused_item_index();
			single_player_difficulty_selected(event, focused_index);
			handled = true;
		}
		break;
	default:
		error(_error_silent, "unhandled automation type");
		break;
	}

	return handled;
}

bool c_single_player_difficulty_list::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_single_player_difficulty_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 122, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = item->try_and_get_nth_text_widget(0);

	match_assert(THIS_FILE, 129, text!=NULL);

	string_id text_id;
	switch (index)
	{
	case _campaign_difficulty_level_easy:
		text_id = _string_id_easy;
		break;
	case _campaign_difficulty_level_normal:
		text_id = _string_id_normal;
		break;
	case _campaign_difficulty_level_hard:
		text_id = _string_id_heroic;
		break;
	case _campaign_difficulty_level_impossible:
		text_id = _string_id_legendary;
		break;
	default:
		text_id = _string_id_invalid;
		break;
	}

	text->set_string_from_string_id(text_id);
}

void c_single_player_difficulty_list::single_player_difficulty_selected(s_event_record *const &event, long const &datum_index)
{
	long difficulty = PIN(DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index), _campaign_difficulty_level_easy, _campaign_difficulty_level_impossible);

	user_interface_set_selected_campaign_difficulty(difficulty);
	user_interface_set_reload_from_persistent_storage(false);

	if (user_interface_squad_is_leader())
	{
		user_interface_game_settings_set_campaign_difficulty(difficulty);
	}

	if (m_coop)
	{
		global_preferences_set_last_campaign_difficulty_coop(difficulty);
		get_parent_screen()->transition_out();
	}
	else
	{
		global_preferences_set_last_campaign_difficulty(difficulty);

		c_screen_widget_setup_parameters setup_parameters;
		setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_loading_progress::load);
		c_screen_loading_progress *screen = static_cast<c_screen_loading_progress *>(setup_parameters.load());
		match_assert(THIS_FILE, 183, screen!=NULL);
		screen->set_loading_mode(_loading_mode_campaign);
	}
}
