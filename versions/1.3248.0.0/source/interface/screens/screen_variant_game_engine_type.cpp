#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_custom_game_menu.h"
#include "interface/screens/screen_variant_game_engine_type.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_variant_game_engine_type.cpp"

/* ---------- public code */

c_game_engine_category_list::c_game_engine_category_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_editing(false),
	m_creating(false),
	m_editing_playlist(false),
	m_search_option(false),
	m_search_option_variant(false),
	m_item_selected_slot(this, &c_game_engine_category_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"game engine variant category list",
		k_number_of_game_engine_category_list_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		40);
	match_assert(THIS_FILE, 41, m_list_data!=NULL);
	data_make_valid(m_list_data);

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_slayer;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_koth;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_oddball;

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_juggernaut;
	}

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_ctf;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_assault;

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_territories;
	}

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_8;
	}

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_9;
	}

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_10;
	}

	if (!user_interface_beta_version())
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = _game_engine_category_list_item_headhunter;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_game_engine_category_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const k_table[] =
	{
		{ _game_engine_category_list_item_slayer, _string_id_slayer },
		{ _game_engine_category_list_item_koth, _string_id_koth },
		{ _game_engine_category_list_item_oddball, _string_id_oddball },
		{ _game_engine_category_list_item_juggernaut, _string_id_juggernaut },
		{ _game_engine_category_list_item_ctf, _string_id_ctf },
		{ _game_engine_category_list_item_assault, _string_id_assault },
		{ _game_engine_category_list_item_territories, _string_id_territories },
		// The display IDs for the three additional categories are visible in the table stores.
		{ _game_engine_category_list_item_8, (string_id)0x05000116 },
		{ _game_engine_category_list_item_9, (string_id)0x03000118 },
		{ _game_engine_category_list_item_10, (string_id)0x09000117 },
		{ _game_engine_category_list_item_headhunter, _string_id_headhunter }
	};

	format_text_item(item, skin, 0, k_table, NUMBEROF(k_table));
}
