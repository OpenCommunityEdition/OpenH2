/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_single_player_level_select.cpp"

/* ---------- globals */

wchar_t *c_single_player_level_list::g_campaign_map_names[NUMBER_OF_CAMPAIGN_LEVELS] =
{
	L"AI-Test",
	L"Spacestation",
	L"Covenant Ship",
	L"Earth City E3",
	L"Alpha Gas Giant",
	L"Alpha Moon",
	L"Delta Temple",
	L"Delta Escape",
	L"Sentinel HQ",
	L"Sentinel Fortress",
	L"Flood Hive",
	L"High Charity",
	L"Delta Control Room",
	L"Generators",
	L"Forerunner Ship",
	L"Earth Ark"
};

short c_single_player_level_list::g_next_desired_single_player_map_index = NONE;

/* ---------- public code */

c_single_player_level_list::c_single_player_level_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_single_player_level_list::single_player_level_selected)
{
	m_list_data = data_new_with_allocator("solo level list", NUMBER_OF_CAMPAIGN_LEVELS, sizeof(s_datum_header), user_interface_malloc);
	match_assert(THIS_FILE, 49, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 55, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_single_player_level_list::initialize()
{
	for (short i = 0; i < NUMBER_OF_CAMPAIGN_LEVELS; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	c_list_widget::initialize();
}

void c_single_player_level_list::dispose()
{
	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_single_player_level_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 97, item!=NULL);
	match_vassert(THIS_FILE, 98, skin == _list_item_skin_default, "player profile list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 103, text!=NULL);
	match_assert(THIS_FILE, 104, 0<=absolute_index && absolute_index<NUMBER_OF_CAMPAIGN_LEVELS);

	text->get_text()->set_string(g_campaign_map_names[absolute_index]);
}

void c_single_player_level_list::single_player_level_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	if (absolute_index >= 0 && absolute_index < NUMBER_OF_CAMPAIGN_LEVELS)
	{
		s_screen_widget_setup_parameters parameters;

		g_next_desired_single_player_map_index = absolute_index;
		parameters.flags = 0;
		parameters.controller_mask = (short)FLAG(event->controller);
		parameters.channel = _gameshell_screen_channel;
		parameters.window_index = _console_window;
		csmemset(&parameters.state, NONE, sizeof(parameters.state));
		parameters.load_function = c_screen_single_player_difficulty_select::load;
		parameters.load_function(&parameters);
	}
	else
	{
		error(_error_silent, "invalid single player level selected");
	}
}

c_screen_widget *c_screen_single_player_level_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_single_player_level_select *screen = UI_NEW c_screen_single_player_level_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 150, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_single_player_level_select::c_screen_single_player_level_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_single_player_level_select;
}

void c_screen_single_player_level_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_single_player_level_list(NONE);
	match_assert(THIS_FILE, 172, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_single_player_level_select::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, m_list, NULL } } };

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		add_child_widget(m_list);

		rectangle2d bounds = { 180, -100, 160, 100 };

		m_list->set_bounds(&bounds);
	}

	c_user_interface_widget::initialize();
	transfer_focus_to_child(m_list);
}
