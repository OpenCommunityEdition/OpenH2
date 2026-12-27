/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\screens\\screen_postgame_statistics.cpp"

/* ---------- public code */

c_postgame_stats_table::c_postgame_stats_table()
{
	csmemset(m_strings, 0, sizeof(m_strings));

	for (long row = 0; row < NUMBEROF(m_rows); row++)
	{
		for (long col = 0; col < NUMBEROF(m_cells[row]); col++)
		{
			m_rows[row].add_child_widget(&m_cells[row][col]);
		}

		insert_item(&m_rows[row]);
	}
}

void c_postgame_stats_table::initialize()
{
	m_list_data = data_new_with_allocator("postgame stats list", k_number_of_stats_rows, sizeof(s_table_view_row_datum), user_interface_malloc);
	match_assert(THIS_FILE, 45, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_rows); i++)
	{
		long datum_index = datum_new(m_list_data);
		s_table_view_row_datum *new_datum = (s_table_view_row_datum *)datum_get(m_list_data, datum_index);

		for (unsigned long j = 0; j < NUMBEROF(new_datum->cells); j++)
		{
			new_datum->cells[j].string_list_index = NONE;
			new_datum->cells[j].text = NULL;
		}
	}

	c_list_widget::initialize();
	update_contents();
}

void c_postgame_stats_table::dispose()
{
	if (m_list_data != NULL)
	{
		data_dispose_with_deallocator(m_list_data, user_interface_free);
		m_list_data = NULL;
	}

	c_user_interface_widget::dispose();
}

void c_postgame_stats_table::update_contents()
{
	statistic_buffer statistic_buffer[k_number_of_stats_rows];
	s_data_iterator iterator;
	s_table_view_row_datum *row_datum;
	long count;
	long i;
	long row;
	long col;

	count = game_engine_stats_select_players_to_display(statistic_buffer, _postgame_statistic_ranking, NUMBEROF(statistic_buffer));
	data_iterator_begin(&iterator, m_list_data);

	for (i = 0, row = 0; i < count && (row_datum = (s_table_view_row_datum *)data_iterator_next(&iterator)) != NULL; i++, row++)
	{
		long player_index = statistic_buffer[i].player_index;
		player_datum *player = (player_datum *)datum_get(player_data, player_index);

		match_assert(THIS_FILE, 110, row<k_number_of_stats_rows);

		col = 0;
		match_assert(THIS_FILE, 115, col<k_number_of_stats_columns);
		usnzprintf(m_strings[row][col], NUMBEROF(m_strings[row][col]), game_engine_get_place_string(&statistic_buffer[i]));
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
		col++;

		match_assert(THIS_FILE, 121, col<k_number_of_stats_columns);
		usnzprintf(m_strings[row][col], NUMBEROF(m_strings[row][col]), player->name);
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
		col++;

		match_assert(THIS_FILE, 127, col<k_number_of_stats_columns);
		game_engine_get_score_string(player_index, NUMBEROF(m_strings[row][col]), m_strings[row][col]);
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
		col++;

		match_assert(THIS_FILE, 133, col<k_number_of_stats_columns);
		usnzprintf(m_strings[row][col], NUMBEROF(m_strings[row][col]), L"%d", statistic_buffer[i].kills);
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
		col++;

		match_assert(THIS_FILE, 139, col<k_number_of_stats_columns);
		usnzprintf(m_strings[row][col], NUMBEROF(m_strings[row][col]), L"%d", statistic_buffer[i].assists);
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
		col++;

		match_assert(THIS_FILE, 145, col<k_number_of_stats_columns);
		usnzprintf(m_strings[row][col], NUMBEROF(m_strings[row][col]), L"%d", statistic_buffer[i].deaths);
		row_datum->cells[col].string_list_index = NONE;
		row_datum->cells[col].text = m_strings[row][col];
	}

	while ((row_datum = (s_table_view_row_datum *)data_iterator_next(&iterator)) != NULL)
	{
		for (i = 0; i < NUMBEROF(row_datum->cells); i++)
		{
			row_datum->cells[i].string_list_index = NONE;
			row_datum->cells[i].text = NULL;
		}
	}
}

c_screen_widget *c_screen_postgame_statistics::load(s_screen_widget_setup_parameters *parameters)
{
	c_screen_postgame_statistics *screen = UI_NEW c_screen_postgame_statistics(parameters->channel, parameters->window_index);

	match_assert(THIS_FILE, 173, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_postgame_statistics::c_screen_postgame_statistics(e_user_interface_channel channel, e_window_index window_index) :
	c_screen_widget(channel, window_index, NONE),
	m_table(),
	m_button_key_help_text(NULL)
{
	m_id = _screen_postgame_statistics;
}

void c_screen_postgame_statistics::initialize(s_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);

	if (tag_index != NONE)
	{
		s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, &m_table } } };

		setup_from_tag(tag_index, &layout_map);
		m_button_key_help_text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 6, false);
	}
	else
	{
		console_printf("the postgame stats screen requires a tag block to setup");
	}

	c_user_interface_widget::initialize();
}

void c_screen_postgame_statistics::update()
{
	if (m_button_key_help_text != NULL)
	{
		if (global_network_game_server_get() != NULL)
		{
			m_button_key_help_text->set_string_list_index(23);
		}
		else
		{
			m_button_key_help_text->set_string_list_index(24);
		}
	}

	c_screen_widget::update();
}

bool c_screen_postgame_statistics::handle_event(s_event_record *event)
{
	bool handled = false;

	handled = c_screen_widget::handle_event(event);

	return handled;
}
