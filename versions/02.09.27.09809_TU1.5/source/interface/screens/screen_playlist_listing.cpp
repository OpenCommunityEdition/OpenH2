/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_file.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_playlist_listing.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_game_definitions.h"
#include "saved_games/playlist.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_playlist_listing.cpp"

enum
{
	k_max_playlists = 4096
};

enum e_playlist_item_flags
{
	_playlist_item_xbox_live_bit = 0,
	_playlist_item_magical_create_new_bit
};

/* ---------- types */

struct s_playlist_item
{
	short identifier;
	short flags;
	u_playlist_index index;

	bool xbox_live_playlist() const
	{
		return TEST_BIT(flags, _playlist_item_xbox_live_bit);
	}

	bool magical_create_new_item() const
	{
		return TEST_BIT(flags, _playlist_item_magical_create_new_bit);
	}

	void set_xbox_live_playlist(bool value)
	{
		SET_BIT(flags, _playlist_item_xbox_live_bit, value);
	}

	void set_magical_create_new_item(bool value)
	{
		SET_BIT(flags, _playlist_item_magical_create_new_bit, value);
	}
};

/* ---------- prototypes */

static bool delete_corrupt_playlist(e_controller_index controller_index);

/* ---------- globals */

static long g_corrupt_playlist_index;

/* ---------- public code */

c_playlist_list::c_playlist_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_displayed_playlist(),
	m_display_xbox_live_hoppers(false),
	m_display_user_hoppers(false),
	m_editing(false),
	m_editing_playlist_index(NONE),
	m_item_selected_slot(this, &c_playlist_list::playlist_selected)
{
	m_list_data = user_interface_data_new_tracked("playlist saved game file list", k_max_playlists + 1, sizeof(s_playlist_item), THIS_FILE, 57);
	match_assert(THIS_FILE, 58, m_list_data!=NULL);
	data_make_valid(m_list_data);

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_playlist_list::initialize()
{
	populate_playlist_list_contents();
	c_list_widget::initialize();
	try_setting_list_to_last_used_playlist();
}

void c_playlist_list::try_setting_list_to_last_used_playlist()
{
	if (!m_editing)
	{
		e_network_game_hopper last_hopper;
		global_preferences_get_last_used_xbox_live_hopper(&last_hopper);
		if (last_hopper != _network_game_hopper_none)
		{
			c_data_iterator<s_playlist_item> iterator;
			iterator.begin(m_list_data);
			while (iterator.next())
			{
				s_playlist_item *item = iterator.get_datum();
				if (item->magical_create_new_item())
				{
				}
				else if (m_display_xbox_live_hoppers && item->xbox_live_playlist() && item->index.hopper_type == last_hopper)
				{
					restore_focused_list_item_by_datum_index(iterator.get_index());
					break;
				}
			}
		}
	}
}

void c_playlist_list::update()
{
	c_list_widget::update();
}

void c_playlist_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 132, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		c_text_widget *text = static_cast<c_text_widget *>(item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false));
		if (text != NULL)
		{
			s_playlist_item *playlist_item = DATUM_GET(m_list_data, datum_index, s_playlist_item);
			if (playlist_item->magical_create_new_item())
			{
				text->set_string_from_string_id(_string_id_create_new_playlist);
			}
			else
			{
				wchar_t const *name = L"";
				if (playlist_item->xbox_live_playlist())
				{
					wchar_t hopper_name[k_hopper_maximum_name_length];
					e_network_game_hopper hopper = playlist_item->index.hopper_type;
					if (multiplayer_game_hopper_get_name(hopper, hopper_name))
					{
						name = hopper_name;
					}
				}
				else
				{
					s_shrunken_playlist const *cached_playlist = get_cached_playlist(playlist_item->xbox_live_playlist(), playlist_item->index);
					if (cached_playlist != NULL)
					{
						name = cached_playlist->name;
					}
				}
				text->set_string(name);
			}
		}
	}
}

void c_playlist_list::populate_playlist_list_contents()
{
	long datum_index;
	s_playlist_item *item;

	data_delete_all(m_list_data);

	for (unsigned long i = 0; i < NUMBEROF(m_displayed_playlist); i++)
	{
		m_displayed_playlist[i].index.saved_game_index = NONE;
	}

	if (m_editing)
	{
		datum_index = datum_new(m_list_data);
		item = DATUM_GET(m_list_data, datum_index, s_playlist_item);
		item->set_magical_create_new_item(true);
		item->set_xbox_live_playlist(false);
	}

	if (m_display_xbox_live_hoppers)
	{
		for (long hopper = 0; hopper < k_maximum_hoppers; hopper++)
		{
			if (multiplayer_game_hopper_is_valid(static_cast<e_network_game_hopper>(hopper)))
			{
				e_bungienet_user bungienet_user;
				bool is_visible;
				is_visible = multiplayer_game_hopper_get_hopper_visible_for_non_bungienet_users(static_cast<e_network_game_hopper>(hopper));
				bungienet_user = user_interface_controller_get_bungienet_user(get_first_responding_controller());
				if (is_visible || bungienet_user >= multiplayer_game_hopper_get_bungienet_user_restriction_level(static_cast<e_network_game_hopper>(hopper)))
				{
					s_game_variant_playlist playlist;
					if (multiplayer_game_hopper_load_from_disk(static_cast<e_network_game_hopper>(hopper), &playlist))
					{
						datum_index = datum_new(m_list_data);
						if (datum_index != NONE)
						{
							item = DATUM_GET(m_list_data, datum_index, s_playlist_item);
							item->set_magical_create_new_item(false);
							item->set_xbox_live_playlist(true);
							item->index.hopper_type = static_cast<e_network_game_hopper>(hopper);
						}
						else
						{
							error(_error_silent, "ui unable to display any more playlists");
							break;
						}
					}
				}
			}
		}
	}

	if (m_display_user_hoppers)
	{
		long indices[k_max_playlists];
		word playlist_count = k_max_playlists;
		playlists_enumerate_available_to_controller(get_first_responding_controller(), &playlist_count, indices);
		for (long i = 0; i < playlist_count; i++)
		{
			datum_index = datum_new(m_list_data);
			if (datum_index != NONE)
			{
				item = DATUM_GET(m_list_data, datum_index, s_playlist_item);
				item->set_magical_create_new_item(false);
				item->set_xbox_live_playlist(false);
				item->index.saved_game_index = indices[i];
			}
			else
			{
				error(_error_silent, "ui unable to display any more playlists");
				break;
			}
		}
	}
}

void c_playlist_list::playlist_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_playlist_item *item = static_cast<s_playlist_item *>(datum_try_and_get(m_list_data, datum_index));
		if (item != NULL && item->xbox_live_playlist())
		{
			hopper_selected(event->controller, item->index.hopper_type);
		}
	}
}

void c_playlist_list::hopper_selected(e_controller_index controller_index, e_network_game_hopper hopper)
{
	s_game_variant_playlist playlist;
	if (multiplayer_game_hopper_load_from_disk(hopper, &playlist))
	{
		bool can_enter = user_interface_squad_is_leader();
		if (!can_enter)
		{
			if (user_interface_create_new_squad(true, true))
			{
				can_enter = true;
			}
			else
			{
				error(_error_silent, "failed to create a squad, so we cannot enter lobby");
			}
		}

		if (can_enter)
		{
			user_interface_reset_game_settings();
			user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_matchmaking);
			user_interface_squad_set_start_mode(_network_game_start_mode_matchmaking);
			user_interface_set_playlist_to_live_hopper(&playlist, hopper);
			user_interface_squad_set_hopper(hopper);
			user_interface_set_player_last_used_hopper(controller_index, hopper);
			get_parent_screen()->transition_out();
		}
	}
	else
	{
		error(_error_silent, "couldn't load the selected xbox live playlist!");
		display_confirmation_dialog(_user_interface_channel_game_error, _console_window, FLAG(controller_index), delete_corrupt_playlist, _ui_error_confirm_corrupt_playlist);
	}
}

void c_playlist_list::update_cached_playlists()
{
	struct s_cached_playlist_index
	{
		bool xbox_live_playlist;
		u_playlist_index index;

		s_cached_playlist_index() :
			xbox_live_playlist(false),
			index()
		{
		}
	};

	s_cached_playlist_index current[k_playlist_list_item_count];
	unsigned long i;
	long datum_index;
	c_user_interface_widget *item;
	unsigned long j;
	i = 0;
	for (item = get_children(); item != NULL && i < NUMBEROF(current); item = item->get_next(), i++)
	{
		match_assert(THIS_FILE, 365, item->get_type()==_widget_type_list_item);
		datum_index = static_cast<c_list_item_widget *>(item)->get_data_index();
		if (datum_index != NONE)
		{
			s_playlist_item *playlist_item = static_cast<s_playlist_item *>(datum_try_and_get(m_list_data, datum_index));
			if (playlist_item != NULL && !playlist_item->magical_create_new_item())
			{
				current[i].xbox_live_playlist = playlist_item->xbox_live_playlist();
				if (playlist_item->xbox_live_playlist())
				{
					current[i].index.hopper_type = playlist_item->index.hopper_type;
				}
				else
				{
					current[i].index.saved_game_index = playlist_item->index.saved_game_index;
				}
			}
		}
	}

	for (i = 0; i < NUMBEROF(m_displayed_playlist); i++)
	{
		for (j = 0; j < NUMBEROF(current); j++)
		{
			if (m_displayed_playlist[i].xbox_live_playlist == current[j].xbox_live_playlist &&
				m_displayed_playlist[i].index.saved_game_index == current[j].index.saved_game_index &&
				(!m_editing || m_displayed_playlist[i].index.saved_game_index != m_editing_playlist_index))
			{
				current[j].index.saved_game_index = NONE;
				break;
			}
		}

		if (j == NUMBEROF(current))
		{
			m_displayed_playlist[i].xbox_live_playlist = false;
			m_displayed_playlist[i].index.saved_game_index = NONE;
		}
	}

	for (i = 0; i < NUMBEROF(current); i++)
	{
		if (current[i].index.saved_game_index != NONE)
		{
			for (j = 0; j < NUMBEROF(m_displayed_playlist) && m_displayed_playlist[j].index.saved_game_index != NONE; j++)
			{
			}

			match_assert(THIS_FILE, 420, j<NUMBEROF(m_displayed_playlist));
			s_game_variant_playlist playlist;
			if (current[i].xbox_live_playlist)
			{
				e_network_game_hopper hopper = current[i].index.hopper_type;
				if (multiplayer_game_hopper_load_from_disk(hopper, &playlist))
				{
					m_displayed_playlist[j].xbox_live_playlist = current[i].xbox_live_playlist;
					m_displayed_playlist[j].index.hopper_type = current[i].index.hopper_type;
					csmemcpy(&m_displayed_playlist[j].playlist, &playlist, sizeof(s_shrunken_playlist));
				}
				else
				{
					error(_error_silent, "failed to retrieve xbox live playlist from disk; unable to cache name for display");
				}
			}
			else
			{
				if (playlist_get(current[i].index.saved_game_index, &playlist))
				{
					m_displayed_playlist[j].xbox_live_playlist = current[i].xbox_live_playlist;
					m_displayed_playlist[j].index.saved_game_index = current[i].index.saved_game_index;
					csmemcpy(&m_displayed_playlist[j].playlist, &playlist, sizeof(s_shrunken_playlist));
				}
			}
		}
	}
}

s_shrunken_playlist const *c_playlist_list::get_cached_playlist(bool xbox_live_playlist, u_playlist_index index)
{
	s_shrunken_playlist const *result = NULL;
	for (unsigned long i = 0; i < NUMBEROF(m_displayed_playlist); i++)
	{
		if (m_displayed_playlist[i].xbox_live_playlist == xbox_live_playlist &&
			m_displayed_playlist[i].index.saved_game_index == index.saved_game_index)
		{
			result = &m_displayed_playlist[i].playlist;
			break;
		}
	}
	return result;
}

s_shrunken_playlist const *c_playlist_list::get_focused_playlist()
{
	s_shrunken_playlist const *playlist = NULL;
	long datum_index = get_focused_item_index();
	if (datum_index != NONE)
	{
		s_playlist_item *item = static_cast<s_playlist_item *>(datum_try_and_get(m_list_data, datum_index));
		if (item != NULL && !item->magical_create_new_item())
		{
			/* the address of the method, which is always true: the original forgot to call it */
			playlist = get_cached_playlist(&s_playlist_item::xbox_live_playlist, item->index);
		}
	}
	return playlist;
}

void c_screen_playlist_listing::update()
{
	long focused_index = m_list.get_focused_item_index();
	if (focused_index != NONE)
	{
		s_playlist_item *item = static_cast<s_playlist_item *>(m_list.get_list_item_datum(focused_index));
		if (item != NULL)
		{
			e_network_game_hopper hopper = item->index.hopper_type;
			if (hopper != _network_game_hopper_none)
			{
				c_text_widget *name_text = try_and_get_nth_text_widget(3);
				c_text_widget *description_text = try_and_get_nth_text_widget(4);
				if (name_text != NULL)
				{
					wchar_t name[k_hopper_maximum_name_length];
					if (multiplayer_game_hopper_get_name(hopper, name))
					{
						name_text->set_string(name);
					}
				}
				if (description_text != NULL)
				{
					wchar_t description[k_hopper_description_length];
					if (multiplayer_game_hopper_get_description(hopper, description))
					{
						description_text->set_string(description);
					}
				}
			}
		}
	}

	c_user_interface_widget::update();
}

bool c_playlist_list::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 553, event!=NULL);

	if (event->type == _event_type_automation && event->event_value == _automation_mode_matchmaking)
	{
		hopper_selected(event->controller, user_interface_get_automation_hopper_type());
		handled = true;
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

/* ---------- private code */

static bool delete_corrupt_playlist(e_controller_index controller_index)
{
	user_interface_delete_saved_game_file(g_corrupt_playlist_index);
	g_corrupt_playlist_index = NONE;
	return true;
}
