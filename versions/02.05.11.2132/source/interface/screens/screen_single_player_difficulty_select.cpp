/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list_item.h"
#include "main/levels.h"
#include "main/main_game.h"
#include "math/integer_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_single_player_difficulty_select.cpp"

/* ---------- public code */

c_single_player_difficulty_list::c_single_player_difficulty_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_single_player_difficulty_list::single_player_difficulty_selected)
{
	m_list_data = data_new_with_allocator("difficulty list", NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS, sizeof(s_datum_header), user_interface_malloc);
	match_assert(THIS_FILE, 29, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_list_items); i++)
	{
		m_list_items[i] = UI_NEW c_list_item_widget();
		match_assert(THIS_FILE, 35, m_list_items[i]!=NULL);
		m_list_items[i]->set_allocated(true);
		insert_item(m_list_items[i]);
	}
}

void c_single_player_difficulty_list::initialize()
{
	for (short i = 0; i < NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	c_list_widget::initialize();
	advance_list(1);
}

void c_single_player_difficulty_list::dispose()
{
	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_single_player_difficulty_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 81, item!=NULL);
	match_vassert(THIS_FILE, 82, skin == _list_item_skin_default, "difficulty list skin expected to be the default skin");

	long datum_index = item->get_data_index();
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	match_assert(THIS_FILE, 87, text!=NULL);
	match_assert(THIS_FILE, 88, 0<=absolute_index && absolute_index<NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS);

	c_screen_widget *screen = get_parent_screen();

	match_assert(THIS_FILE, 91, screen!=NULL);

	text->get_text()->set_string(screen->get_string_from_string_list(absolute_index + 1));
}

void c_single_player_difficulty_list::single_player_difficulty_selected(s_event_record *const &event, long const &datum_index)
{
	match_assert(THIS_FILE, 101, game_connection_get()==_game_connection_local);

	short desired_single_player_level = c_single_player_level_list::get_next_desired_single_player_map_index();
	game_options options;

	match_assert(THIS_FILE, 106, desired_single_player_level != NONE);

	csmemcpy(&options, game_options_get(), sizeof(options));
	csstrnzcpy(options.map_name, campaign_level_number_to_path(desired_single_player_level), sizeof(options.map_name));
	options.game_mode = _game_mode_campaign;
	options.campaign_allow_persistent_storage = false;

	void *datum = datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		short difficulty = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		options.campaign_difficulty = difficulty;
	}

	main_game_change(1, &options);
}

c_screen_widget *c_screen_single_player_difficulty_select::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_single_player_difficulty_select *screen = UI_NEW c_screen_single_player_difficulty_select(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 132, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_single_player_difficulty_select::c_screen_single_player_difficulty_select(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_list(NULL)
{
	m_id = _screen_single_player_difficulty_select;
}

void c_screen_single_player_difficulty_select::allocate_interactive_child_widget_objects()
{
	m_list = UI_NEW c_single_player_difficulty_list(NONE);
	match_assert(THIS_FILE, 154, m_list!=NULL);
	m_list->set_allocated(true);
}

void c_screen_single_player_difficulty_select::initialize(s_screen_widget_setup_parameters *parameters)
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

		rectangle2d bounds = { 100, -100, 80, 100 };

		m_list->set_bounds(&bounds);
	}

	c_user_interface_widget::initialize();
}
