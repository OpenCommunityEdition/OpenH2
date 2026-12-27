/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_custom_game_map_select.h"
#include "interface/screens/screen_custom_game_menu.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_selected_saved_game_file_actions.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_custom_game_menu.cpp"

/* The frames of the bitmap that shows the type of a variant. */
enum e_game_variant_icon
{
	_game_variant_icon_slayer = 0,
	_game_variant_icon_koth,
	_game_variant_icon_race,
	_game_variant_icon_oddball,
	_game_variant_icon_juggernaut,
	_game_variant_icon_headhunter,
	_game_variant_icon_ctf,
	_game_variant_icon_assault,
	_game_variant_icon_territories,
	k_number_of_game_variant_icons
};

/* ---------- types */

struct s_custom_game_profile_item : s_datum_header
{
	short flags;
	long saved_game_file_index;
	string_id description_string_id;
};

/* ---------- globals */

static long g_corrupt_variant_index;

/* ---------- prototypes */

static bool delete_corrupt_variant(e_controller_index controller_index);

/* ---------- public code */

c_custom_game_profile_list::c_custom_game_profile_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_saved_game_file_type(_saved_game_file_type_game_variant_slayer),
	m_unknown49A0(NONE),
	m_last_edit_variant_index(NONE),
	m_editing(false),
	m_editing_playlist(false),
	m_for_player_search(false),
	m_refresh_list(false),
	m_item_selected_slot(this, &c_custom_game_profile_list::custom_game_profile_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"custom game profile list",
		k_maximum_custom_game_profiles + 1,
		sizeof(s_custom_game_profile_item),
		THIS_FILE,
		50);
	match_assert(THIS_FILE, 51, m_list_data!=NULL);
	data_make_valid(m_list_data);

	connect(&m_item_selected_signal, &m_item_selected_slot);
	m_select_items_on_focus = false;
}

void c_custom_game_profile_list::initialize()
{
	populate_custom_game_profile_list_contents();
	user_interface_end_variant_editing();
	c_list_widget::initialize();

	if (!m_editing && !m_editing_playlist)
	{
		try_setting_list_to_last_used_variant();
	}

	m_select_items_on_focus = false;
}

void c_custom_game_profile_list::try_setting_list_to_last_used_variant()
{
	long last_variant_index;
	{
		s_game_variant last_variant;
		last_variant_index = global_preferences_get_last_used_custom_game_variant(&last_variant);

		if (last_variant_index != NONE)
		{
			c_data_iterator<s_custom_game_profile_item> iterator;
			iterator.begin(m_list_data);

			while (iterator.next())
			{
				s_custom_game_profile_item *datum = iterator.get_datum();
				if (datum->saved_game_file_index == last_variant_index)
				{
					restore_focused_list_item_by_datum_index(iterator.get_index());
					break;
				}
			}
		}
	}
}

void c_custom_game_profile_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 118, item!=NULL);

	long datum_index = item->get_data_index();
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	c_bitmap_widget *bitmap = (c_bitmap_widget *)item->try_and_get_nth_widget_of_type(_widget_type_bitmap, 2, false);

	if (datum_index != NONE)
	{
		s_custom_game_profile_item *datum = DATUM_GET(m_list_data, datum_index, s_custom_game_profile_item);

		if (datum->saved_game_file_index == NONE)
		{
			if (text != NULL)
			{
				text->set_string_from_string_id(_string_id_create_new_variant);
			}

			if (bitmap != NULL)
			{
				bitmap->set_visible(false);
			}
		}
		else
		{
			short item_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
			if (m_editing)
			{
				item_index = item_index - 1;
			}

			if (text != NULL)
			{
				wchar_t display_name[k_saved_game_file_display_name_length];
				saved_game_file_get_display_name(datum->saved_game_file_index, display_name);
				text->set_string(display_name);
			}

			if (bitmap != NULL && datum != NULL)
			{
				bitmap->set_visible(false);
			}
		}
	}
}

void c_custom_game_profile_list::update()
{
	bool reset_list =
		(m_last_edit_variant_index != NONE && user_interface_get_edit_variant_index() == NONE) ||
		(m_refresh_list && g_corrupt_variant_index == NONE);

	if (reset_list)
	{
		reset_custom_game_profile_list_contents();
		m_refresh_list = false;
	}

	m_last_edit_variant_index = user_interface_get_edit_variant_index();
	c_list_widget::update();
}

void c_custom_game_profile_list::reset_game_list_internal()
{
	word variant_count = k_maximum_custom_game_profiles;
	long variant_indices[k_maximum_custom_game_profiles];

	game_variants_enumerate_available_to_controller(
		get_first_responding_controller(),
		m_saved_game_file_type,
		&variant_count,
		variant_indices);

	data_delete_all(m_list_data);

	for (unsigned long i = 0; i < k_maximum_custom_game_profiles; i++)
	{
		m_displayed_profiles[i].datum_index = NONE;
	}

	if (m_editing)
	{
		long datum_index = datum_new(m_list_data);
		s_custom_game_profile_item *datum = DATUM_GET(m_list_data, datum_index, s_custom_game_profile_item);
		datum->saved_game_file_index = NONE;
		datum->description_string_id = _string_id_create_new_description_text;
		datum->flags = 0;
	}

	{
		long j = 0;
		long item_count = MIN(k_maximum_custom_game_profiles, variant_count);
		for (; j < item_count; j++)
		{
			s_game_variant variant;
			if (game_variant_get_blocking(variant_indices[j], &variant) &&
				(game_variant_is_default(variant_indices[j]) ||
				 (!wchar_string_has_special_character(variant.name) &&
				  !wchar_string_has_escape_sequence(variant.name, k_game_variant_name_length))))
			{
				long datum_index = datum_new(m_list_data);
				s_custom_game_profile_item *datum = DATUM_GET(m_list_data, datum_index, s_custom_game_profile_item);
				datum->saved_game_file_index = variant_indices[j];
				datum->flags = 0;
				datum->description_string_id = _string_id_none;

				if (saved_game_is_default_from_saved_game_file_index(variant_indices[j]))
				{
					if (IN_RANGE(variant.description_index, 0, 100))
					{
						datum->description_string_id = string_id_number(variant.description_index);
					}
				}

				m_displayed_profiles[j].datum_index = datum_index;
			}
		}
	}

	reset_list_item_indices();
}

void c_custom_game_profile_list::populate_custom_game_profile_list_contents()
{
	reset_game_list_internal();
	restore_focused_list_item_by_datum_index(data_next_index(m_list_data, NONE));
}

void c_custom_game_profile_list::reset_custom_game_profile_list_contents()
{
	long focused_item_index = get_focused_item_index();
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(focused_item_index);

	reset_game_list_internal();
	absolute_index = PIN(absolute_index, 0, m_list_data->actual_count - 1);
	restore_focused_list_item_by_datum_index(datum_absolute_index_to_index(m_list_data, absolute_index));
}

void c_custom_game_profile_list::custom_game_profile_selected(s_event_record *const &event, long const &datum_index)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();

	if (datum_index != NONE)
	{
		s_custom_game_profile_item *datum = DATUM_GET(m_list_data, datum_index, s_custom_game_profile_item);

		if (datum->saved_game_file_index == NONE || (m_editing && game_variant_is_default(datum->saved_game_file_index)))
		{
			bool success = false;
			saved_game_files_reset_last_error();

			{
				wchar_t untitled_name[k_saved_game_file_display_name_length];
				if (saved_game_file_get_useable_untitled_saved_game_file_name(m_saved_game_file_type, untitled_name))
				{
					long new_variant_index = game_variant_new(event->controller, m_saved_game_file_type, untitled_name);
					if (new_variant_index != NONE)
					{
						s_game_variant *edit_variant = NULL;
						s_game_variant new_variant;

						if (datum->saved_game_file_index == NONE)
						{
							if (game_variant_get_blocking(new_variant_index, &new_variant))
							{
								user_interface_begin_variant_editing(new_variant_index, &new_variant);
								edit_variant = user_interface_get_edit_variant();
								match_assert(THIS_FILE, 315, edit_variant!=NULL);

								if (edit_variant != NULL)
								{
									user_interface_create_new_variant(edit_variant, m_saved_game_file_type);
									ustrnzcpy(edit_variant->name, new_variant.name, k_game_variant_name_length);
									success = true;
									virtual_keyboard_invoke_for_variant_name(
										event->controller,
										_context_new_variant_name,
										game_variant_get_file_type(edit_variant),
										edit_variant->name,
										k_game_variant_name_length);
								}
							}
							else
							{
								error(_error_silent, "unable to retrieve newly created game variant from disk");
							}
						}
						else
						{
							if (game_variant_get_blocking(datum->saved_game_file_index, &new_variant))
							{
								user_interface_begin_variant_editing(new_variant_index, &new_variant);
								edit_variant = user_interface_get_edit_variant();
								match_assert(THIS_FILE, 347, edit_variant!=NULL);

								if (edit_variant != NULL)
								{
									SET_FLAG(edit_variant->flags, _game_variant_built_in_bit, false);
									success = true;
									virtual_keyboard_invoke_for_variant_name(
										event->controller,
										_context_rename_default_variant_name,
										game_variant_get_file_type(edit_variant),
										edit_variant->name,
										k_game_variant_name_length);
								}
							}
							else
							{
								error(_error_silent, "unable to retrieve default game variant from disk");
							}
						}
					}
					else
					{
						error(_error_silent, "failed to create new variant on disk");
					}
				}
				else
				{
					error(_error_silent, "unable to create a new saved game file");
				}
			}

			if (!success)
			{
				user_interface_handle_variant_file_error(get_controller_mask(), saved_game_files_get_last_error());
			}
		}
		else if (datum->flags != NONE)
		{
			s_game_variant variant;
			if (game_variant_get_blocking(datum->saved_game_file_index, &variant))
			{
				if (m_editing)
				{
					user_interface_begin_variant_editing(datum->saved_game_file_index, &variant);
					c_screen_widget_setup_parameters setup_parameters;
					setup_parameters.initialize(
						FLAG(event->controller),
						_user_interface_channel_gameshell_dialog,
						_console_window,
						c_screen_saved_game_file_actions::load_for_multiplayer_variant);
					setup_parameters.load();
				}
				else if (m_editing_playlist)
				{
					console_printf("playlist support removed");
					c_screen_widget_setup_parameters setup_parameters;
					setup_parameters.initialize(
						FLAG(event->controller),
						_user_interface_channel_gameshell_screen,
						_console_window,
						c_screen_custom_game_map_select::load_for_editing_playlist);
					setup_parameters.load();
				}
				else
				{
					if (user_interface_squad_session_class_is_xbox_live() && !game_variant_is_default(datum->saved_game_file_index))
					{
						c_screen_multiplayer_pregame_lobby::validate_game_variant(&variant);
						c_screen_multiplayer_pregame_lobby::set_replace_invalid_map_and_variant(false);
					}
					else if (!user_interface_game_settings_set_game_variant(&variant))
					{
						error(_error_silent, "unable to set game variant - no game server?!");
					}

					if (m_for_player_search)
					{
						if (game_variant_is_default(datum->saved_game_file_index))
						{
							profile->search.game_variant_index = datum->saved_game_file_index;
						}
						else
						{
							profile->search.game_variant_index = NONE;
						}

						s_game_variant search_variant;
						game_variant_get_blocking(datum->saved_game_file_index, &search_variant);
						wcscpy_s(profile->search.game_variant_name, NUMBEROF(profile->search.game_variant_name), search_variant.name);
						profile->search.game_variant_index = datum->saved_game_file_index;
						user_interface_save_edit_player_profile_nonblocking();
						profile->search.specific_variant = true;
					}

					c_screen_widget *screen = get_parent_screen();
					e_user_interface_channel channel = screen->get_channel();
					e_window_index window = screen->get_render_window();
					user_interface_go_back_multiple(channel, window, 2);
				}
			}
			else
			{
				error(_error_silent, "unable to load selected game variant - corrupt?");
				m_refresh_list = true;
				g_corrupt_variant_index = datum->saved_game_file_index;
				display_confirmation_dialog(
					_user_interface_channel_game_error,
					_console_window,
					FLAG(event->controller),
					delete_corrupt_variant,
					_ui_error_confirm_corrupt_game_variant);
			}
		}
		else
		{
			error(_error_silent, "selected profile item is corrupt");
			g_corrupt_variant_index = datum->saved_game_file_index;
			display_confirmation_dialog(
				_user_interface_channel_game_error,
				_console_window,
				FLAG(event->controller),
				delete_corrupt_variant,
				_ui_error_confirm_corrupt_game_variant);
		}
	}
}

inline c_screen_custom_game_profile_select::c_screen_custom_game_profile_select(
	e_screen_id screen_id,
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask),
	m_saved_game_file_type(_saved_game_file_type_game_variant_slayer),
	m_editing(false),
	m_editing_playlist(false)
{
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_slayer(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 502)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 503, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_slayer);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_slayer(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 517)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 518, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_slayer);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_slayer(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 534)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 535, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_slayer);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_koth(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 549)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 550, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_koth);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_koth(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 563)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 564, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_koth);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_koth(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 578)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 579, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_koth);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_oddball(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 592)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 593, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_oddball);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_oddball(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 606)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 607, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_oddball);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_oddball(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 621)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 622, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_oddball);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_juggernaut(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 635)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 636, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_juggernaut);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_juggernaut(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 649)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 650, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_juggernaut);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_juggernaut(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 664)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 665, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_juggernaut);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_ctf(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 678)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 679, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_ctf);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_ctf(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 692)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 693, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_ctf);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_ctf(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 707)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 708, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_ctf);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_assault(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 721)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 722, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_assault);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_assault(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 735)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 736, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_assault);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_assault(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 750)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 751, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_assault);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_territories(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 764)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 765, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_territories);
	screen->set_editing(true);
	screen->set_editing_playlist(false);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_play_territories(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 778)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_play, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 779, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_territories);
	screen->set_editing(false);
	screen->set_editing_playlist(false);
	screen->set_for_player_search(parameters->m_unknownC != 0);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *c_screen_custom_game_profile_select::load_for_editing_playlist_territories(c_screen_widget_setup_parameters *parameters)
{
	c_screen_custom_game_profile_select *screen = UI_NEW(THIS_FILE, 793)
		c_screen_custom_game_profile_select(_screen_custom_game_profile_select_editing, parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 794, screen != NULL);

	screen->set_allocated(true);
	screen->set_saved_game_file_type(_saved_game_file_type_game_variant_territories);
	screen->set_editing(false);
	screen->set_editing_playlist(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_widget *(*c_screen_custom_game_profile_select::get_load_function())(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *);

	switch (m_saved_game_file_type)
	{
	case _saved_game_file_type_game_variant_slayer:
		if (m_editing)
		{
			load_function = load_for_editing_slayer;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_slayer;
		}
		else
		{
			load_function = load_for_play_slayer;
		}
		break;
	case _saved_game_file_type_game_variant_koth:
		if (m_editing)
		{
			load_function = load_for_editing_koth;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_koth;
		}
		else
		{
			load_function = load_for_play_koth;
		}
		break;
	case _saved_game_file_type_game_variant_race:
	case _saved_game_file_type_game_variant_oddball:
		if (m_editing)
		{
			load_function = load_for_editing_oddball;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_oddball;
		}
		else
		{
			load_function = load_for_play_oddball;
		}
		break;
	case _saved_game_file_type_game_variant_juggernaut:
		if (m_editing)
		{
			load_function = load_for_editing_juggernaut;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_juggernaut;
		}
		else
		{
			load_function = load_for_play_juggernaut;
		}
		break;
	case _saved_game_file_type_game_variant_headhunter:
	case _saved_game_file_type_game_variant_ctf:
		if (m_editing)
		{
			load_function = load_for_editing_ctf;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_ctf;
		}
		else
		{
			load_function = load_for_play_ctf;
		}
		break;
	case _saved_game_file_type_game_variant_assault:
		if (m_editing)
		{
			load_function = load_for_editing_assault;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_assault;
		}
		else
		{
			load_function = load_for_play_assault;
		}
		break;
	case _saved_game_file_type_game_variant_territories:
		if (m_editing)
		{
			load_function = load_for_editing_territories;
		}
		else if (m_editing_playlist)
		{
			load_function = load_for_editing_playlist_territories;
		}
		else
		{
			load_function = load_for_play_territories;
		}
		break;
	default:
		match_unreachable(THIS_FILE, 848);
	}

	return load_function;
}

void c_screen_custom_game_profile_select::update()
{
	c_text_widget *description = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 2, false);
	c_text_widget *name = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 5, false);
	c_bitmap_widget *icon_bitmap = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 4, false);

	if (description != NULL)
	{
		description->set_visible(true);
	}

	if (name != NULL)
	{
		name->set_visible(true);
	}

	if (icon_bitmap != NULL)
	{
		icon_bitmap->set_visible(true);
	}

	switch (m_saved_game_file_type)
	{
	case _saved_game_file_type_game_variant_assault:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_assault_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_assault_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_assault);
		}
		break;
	case _saved_game_file_type_game_variant_ctf:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_capture_the_flag_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_capture_the_flag_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_ctf);
		}
		break;
	case _saved_game_file_type_game_variant_slayer:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_slayer_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_slayer_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_slayer);
		}
		break;
	case _saved_game_file_type_game_variant_oddball:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_oddball_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_oddball_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_oddball);
		}
		break;
	case _saved_game_file_type_game_variant_koth:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_king_of_the_hill_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_king_of_the_hill_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_koth);
		}
		break;
	case _saved_game_file_type_game_variant_race:
	case _saved_game_file_type_game_variant_juggernaut:
	case _saved_game_file_type_game_variant_headhunter:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_juggernaut_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_juggernaut_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_juggernaut);
		}
		break;
	case _saved_game_file_type_game_variant_territories:
		if (description != NULL)
		{
			description->set_string_from_string_id(_string_id_territories_description_text);
		}
		if (name != NULL)
		{
			name->set_string_from_string_id(_string_id_territories_uppercase);
		}
		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_current_sprite_frame(_game_variant_icon_territories);
		}
		break;
	}

	update_variant_description_text();
	c_user_interface_widget::update();
}

void c_screen_custom_game_profile_select::update_variant_description_text()
{
	long focused_item_index = m_list.get_focused_item_index();
	s_data_array *list_data = m_list.get_list_data();
	s_custom_game_profile_item *profile = NULL;

	if (focused_item_index != NONE && list_data != NULL)
	{
		profile = DATUM_GET(list_data, focused_item_index, s_custom_game_profile_item);
	}

	if (profile != NULL)
	{
		c_text_widget *default_badge_text = try_and_get_nth_text_widget(6);
		c_bitmap_widget *icon_bitmap = try_and_get_nth_bitmap_widget(2);
		c_text_widget *variant_name = try_and_get_nth_text_widget(3);
		c_text_widget *blurb = try_and_get_nth_text_widget(4);

		bool is_default = false;
		if (profile->saved_game_file_index != NONE && saved_game_is_default_from_saved_game_file_index(profile->saved_game_file_index))
		{
			is_default = true;
		}

		if (default_badge_text != NULL)
		{
			default_badge_text->set_visible(is_default);
		}

		if (icon_bitmap != NULL)
		{
			icon_bitmap->set_visible(false);
		}

		if (variant_name != NULL)
		{
			if (profile->saved_game_file_index == NONE)
			{
				variant_name->set_string_from_string_id_if_precached(_string_id_create_new_variant);
			}
			else
			{
				wchar_t display_name[k_saved_game_file_display_name_length];
				saved_game_file_get_display_name(profile->saved_game_file_index, display_name);
				variant_name->set_string_if_precached(display_name);
			}
		}

		if (blurb != NULL)
		{
			blurb->set_string_from_string_id_if_precached(profile->description_string_id);
		}
	}
}

/* ---------- private code */

static bool delete_corrupt_variant(e_controller_index controller_index)
{
	user_interface_delete_saved_game_file(g_corrupt_variant_index);
	g_corrupt_variant_index = NONE;
	return true;
}
