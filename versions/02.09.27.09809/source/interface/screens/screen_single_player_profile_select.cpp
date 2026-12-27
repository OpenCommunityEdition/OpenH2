/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_gamertag_passcode_entry.h"
#include "interface/screens/screen_gamertag_select.h"
#include "interface/screens/screen_selected_saved_game_file_actions.h"
#include "interface/screens/screen_single_player_profile_select.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_storage.h"
#include "interface/user_interface_utilities.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "memory/wrapped_arrays.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_single_player_profile_select.cpp"

enum
{
	k_maximum_player_profile_count = 4096
};

/* ---------- types */

struct s_player_profile_item : s_datum_header
{
	long profile_index;
};

/* ---------- prototypes */

extern "C" dword __stdcall XGetAutoLogonFlag(void);

static void setup_model_block(c_model_widget *model, e_player_character_type character_type, bool hidden, s_player_appearance const *appearance);
static bool delete_corrupt_player_profile(e_controller_index controller_index);
static bool use_silent_signin(void);
static bool silent_signin_get_account(e_controller_index controller_index, _XONLINE_USER *user, char *gamertag);

/* ---------- globals */

bool g_user_interface_tried_silent_signin_on_in_this_boot = false;
static long g_corrupt_player_profile_index = NONE;

/* ---------- public code */

c_player_profile_list::c_player_profile_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_offer_gamertag_signin(false),
	m_editing_settings(false),
	m_refresh_list(false),
	m_last_edit_profile_index(NONE),
	m_item_selected_slot(this, &c_player_profile_list::player_profile_selected)
{
	m_list_data = user_interface_data_new_tracked("player profile list", k_maximum_player_profile_count + 1, sizeof(s_player_profile_item), THIS_FILE, 61);
	match_assert(THIS_FILE, 62, m_list_data!=NULL);
	data_make_valid(m_list_data);
	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_player_profile_list::initialize()
{
	g_corrupt_player_profile_index = NONE;
	populate_player_profile_list_contents();
	c_list_widget::initialize();
	try_setting_list_to_last_used_profile();
}

void c_player_profile_list::dispose()
{
	g_corrupt_player_profile_index = NONE;
	c_list_widget::dispose();
}

void c_player_profile_list::try_setting_list_to_last_used_profile()
{
	e_controller_index controller = get_first_responding_controller();
	long last_used_profile_index;
	global_preferences_get_last_used_player_profile(controller, &last_used_profile_index);

	if (last_used_profile_index != NONE)
	{
		c_data_iterator<s_player_profile_item> iterator;
		iterator.begin(m_list_data);
		while (iterator.next())
		{
			s_player_profile_item *item = iterator.get_datum();
			if (item->profile_index == last_used_profile_index)
			{
				restore_focused_list_item_by_datum_index(iterator.get_index());
				break;
			}
		}
	}
}

void c_player_profile_list::update()
{
	user_interface_precache_lowercase_alphabet_characters(_body_text_font);
	user_interface_precache_numeric_characters(_body_text_font);
	user_interface_precache_uppercase_alphabet_characters(_body_text_font);

	if (!user_interface_storage_io_in_progress())
	{
		bool needs_reset = (m_last_edit_profile_index != NONE && user_interface_get_edit_player_profile_index() == NONE) ||
			(m_refresh_list && g_corrupt_player_profile_index == NONE);

		if (needs_reset)
		{
			reset_player_profile_list_contents();
			m_refresh_list = false;
		}

		m_last_edit_profile_index = user_interface_get_edit_player_profile_index();
		update_cached_player_profile_data();
	}

	c_list_widget::update();
}

void c_player_profile_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 154, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		c_text_widget *text = item->try_and_get_nth_text_widget(0);
		s_player_profile_item *profile_item = DATUM_GET(m_list_data, datum_index, s_player_profile_item);

		if (text != NULL)
		{
			c_player_widget_representation player_rep;

			if (profile_item->profile_index == NONE)
			{
				player_rep.set_is_fake_player(true);
				text->set_string_from_string_id(_string_id_create_new_profile);
				text->set_visible(true);
			}
			else
			{
				s_player_appearance const *appearance = get_cached_profile_appearance(profile_item->profile_index);
				wchar_t const *name = get_cached_profile_name(profile_item->profile_index, use_silent_signin());
				player_rep.set_player_name(name);
				if (appearance != NULL)
				{
					player_rep.set_player_appearance(appearance);
				}
				text->set_visible(false);
			}

			item->update_player_widgets(&player_rep, 1);
		}
	}
}

void c_player_profile_list::populate_player_profile_list_contents()
{
	reset_profile_list_internal();
}

void c_player_profile_list::reset_player_profile_list_contents()
{
	long datum_index = get_focused_item_index();
	long focused_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

	reset_profile_list_internal();

	focused_absolute_index = PIN(focused_absolute_index, 0, m_list_data->actual_count - 1);
	restore_focused_list_item_by_datum_index(datum_absolute_index_to_index(m_list_data, focused_absolute_index));
}

void c_player_profile_list::reset_profile_list_internal()
{
	data_delete_all(m_list_data);
	remove_all_items();

	long profile_indices[k_maximum_player_profile_count];
	word profile_count = k_maximum_player_profile_count;
	bool include_defaults = m_editing_settings ? false : true;
	long i = 0;
	long j = 0;
	c_list_item_widget *list_items = (c_list_item_widget *)get_list_item_array();
	long maximum_list_item_count = get_list_item_array_count();

	player_profiles_enumerate_available_to_controller(
		get_first_responding_controller(),
		&profile_count,
		profile_indices,
		include_defaults);

	long data_index;
	s_player_profile_item *item;
	if (!user_interface_squad_exists())
	{
		data_index = datum_new(m_list_data);
		item = DATUM_GET(m_list_data, data_index, s_player_profile_item);
		item->profile_index = NONE;

		if (i < maximum_list_item_count)
		{
			insert_item(&list_items[i]);
		}
		i++;
	}

	while (j < profile_count)
	{
		if (m_editing_settings || !user_interface_controller_player_profile_in_use(profile_indices[j]))
		{
			data_index = datum_new(m_list_data);
			item = DATUM_GET(m_list_data, data_index, s_player_profile_item);
			item->profile_index = profile_indices[j];

			if (i < maximum_list_item_count)
			{
				insert_item(&list_items[i]);
			}
			i++;
		}
		j++;
	}

	{
		long cached_profile_count;
		s_cached_player_profile *cached_profiles = get_cached_profiles(&cached_profile_count);
		for (long cached_index = 0; cached_index < cached_profile_count; cached_index++)
		{
			cached_profiles[cached_index].reset();
		}
	}

	reset_list_item_indices();
}

bool c_player_profile_list::create_new_profile(e_controller_index controller_index)
{
	e_virtual_keyboard_context context;

	if (m_editing_settings)
	{
		context = _context_new_player_profile_name;
	}
	else if (user_interface_controller_get_signed_in_controller_count() == 0)
	{
		context = _context_new_player_profile_name_from_start_screen;
	}
	else
	{
		context = _context_new_player_profile_name_from_controller_sign_in;
	}

	bool result = user_interface_create_new_profile(controller_index, context);
	return result;
}

void c_player_profile_list::player_profile_selected(s_event_record *const &event, long const &datum_index)
{
	s_player_profile_item *item = (s_player_profile_item *)datum_try_and_get(m_list_data, datum_index);

	if (item != NULL)
	{
		if (item->profile_index == NONE)
		{
			bool created = create_new_profile(event->controller);
			if (created && !m_editing_settings)
			{
				user_interface_go_back(get_channel(), get_render_window());
			}
		}
		else if (item->profile_index != NONE)
		{
			s_player_profile profile;
			if (player_profile_get(item->profile_index, &profile))
			{
				if (m_editing_settings)
				{
					c_screen_widget_setup_parameters setup_parameters;
					user_interface_begin_player_profile_editing(event->controller, item->profile_index, &profile);
					setup_parameters.initialize(
						FLAG(event->controller),
						_user_interface_channel_gameshell_dialog,
						_console_window,
						c_screen_saved_game_file_actions::load_for_player_profile);
					c_screen_saved_game_file_actions *screen = (c_screen_saved_game_file_actions *)setup_parameters.load();
					if (screen != NULL)
					{
						screen->set_saved_game_file_type(_saved_game_file_type_player_profile);
					}
				}
				else
				{
					c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
					sign_in_setup->begin(event->controller);
					sign_in_setup->set_player_profile(item->profile_index);
					global_preferences_set_last_used_player_profile(event->controller, profile.name);

					if (m_offer_gamertag_signin)
					{
						if (transport_available())
						{
							_XONLINE_USER user = { 0 };
							if (silent_signin_get_account(event->controller, &user, profile.last_used_gamertag))
							{
								sign_in_setup->set_live_account(&user);
								if (online_account_requires_passcode(&user))
								{
									c_screen_widget_setup_parameters setup_parameters;
									setup_parameters.initialize_with_flags(
										FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
										FLAG(event->controller),
										_user_interface_channel_gameshell_dialog,
										_console_window,
										c_screen_gamertag_passcode_entry::load);
									setup_parameters.load();
								}
								else
								{
									sign_in_setup->sign_in(NULL);
									user_interface_go_back(get_channel(), get_render_window());
								}
							}
							else
							{
								c_screen_widget_setup_parameters setup_parameters;
								setup_parameters.initialize_with_flags(
									FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
									FLAG(event->controller),
									_user_interface_channel_gameshell_dialog,
									_console_window,
									c_screen_gamertag_select::load);
								setup_parameters.load();
							}
						}
						else
						{
							user_interface_go_back(get_channel(), get_render_window());
						}
					}
					else
					{
						sign_in_setup->sign_in(NULL);
						user_interface_go_back(get_channel(), get_render_window());
					}
				}
			}
			else
			{
				error(_error_silent, "failed to load selected profile!");
				g_corrupt_player_profile_index = item->profile_index;
				m_refresh_list = true;
				display_confirmation_dialog(
					_user_interface_channel_game_error,
					_console_window,
					FLAG(event->controller),
					delete_corrupt_player_profile,
					_ui_error_confirm_corrupt_profile);
			}
		}
		else
		{
			error(_error_silent, "unknown problem selecting player profile list item (item invalid?)");
		}
	}
}

void c_player_profile_list::update_cached_player_profile_data()
{
	long visible_profile_count;
	long displayed_profile_count;
	s_cached_player_profile *displayed_profile_array = get_cached_profiles(&displayed_profile_count);
	c_wrapped_array<s_cached_player_profile> displayed_profiles(displayed_profile_array, displayed_profile_count);
	c_static_array<long, 16> profile_indices;

	match_assert(THIS_FILE, 458, IN_RANGE(displayed_profile_count, 0, profile_indices.get_count()-1));
	profile_indices.set_all(NONE);

	c_user_interface_widget *item;
	visible_profile_count = 0;
	for (item = get_children(); item != NULL && visible_profile_count < profile_indices.get_count(); item = item->get_next(), visible_profile_count++)
	{
		match_assert(THIS_FILE, 468, item->get_type()==_widget_type_list_item);
		long datum_index = ((c_list_item_widget *)item)->get_data_index();
		if (datum_index != NONE)
		{
			s_player_profile_item *profile_item = (s_player_profile_item *)datum_try_and_get(m_list_data, datum_index);
			if (profile_item != NULL)
			{
				profile_indices[visible_profile_count] = profile_item->profile_index;
			}
		}
	}

	for (long displayed_profile_index = 0; displayed_profile_index < displayed_profile_count; displayed_profile_index++)
	{
		s_cached_player_profile *cached_profile = &displayed_profiles[displayed_profile_index];
		long profile_position;
		for (profile_position = 0; profile_position < profile_indices.get_count(); profile_position++)
		{
			long candidate_index = profile_indices[profile_position];
			if (cached_profile->profile_index == candidate_index && cached_profile->profile_index != user_interface_get_edit_player_profile_index())
			{
				profile_indices[profile_position] = NONE;
				break;
			}
		}
		if (profile_position == profile_indices.get_count() && cached_profile->profile_index != NONE)
		{
			cached_profile->profile_index = NONE;
		}
	}

	for (long profile_position = 0; profile_position < profile_indices.get_count(); profile_position++)
	{
		long candidate_index = profile_indices[profile_position];
		if (candidate_index != NONE)
		{
			long displayed_profile_index = 0;
			while (displayed_profile_index < displayed_profiles.count() && displayed_profiles[displayed_profile_index].profile_index != NONE)
			{
				displayed_profile_index++;
			}

			match_assert(THIS_FILE, 524, displayed_profiles.valid(displayed_profile_index));

			if (displayed_profiles.valid(displayed_profile_index))
			{
				s_cached_player_profile *cached_profile = &displayed_profiles[displayed_profile_index];
				cached_profile->profile_index = candidate_index;
				if (cached_profile->profile_index == user_interface_get_edit_player_profile_index())
				{
					cached_profile->profile = *user_interface_get_edit_player_profile();
				}
				else if (!player_profile_get(cached_profile->profile_index, &cached_profile->profile))
				{
					csmemset(&cached_profile->profile, 0, sizeof(cached_profile->profile));
					saved_game_file_get_display_name(cached_profile->profile_index, cached_profile->profile.name);
				}
			}
		}
	}
}

s_player_appearance const *c_player_profile_list::get_cached_profile_appearance(long profile_index)
{
	long count;
	s_cached_player_profile *cached_profiles = get_cached_profiles(&count);
	s_player_appearance const *profile_appearance = NULL;

	for (long cached_index = 0; cached_index < count; cached_index++)
	{
		if (cached_profiles[cached_index].profile_index == profile_index)
		{
			profile_appearance = &cached_profiles[cached_index].profile.appearance;
			break;
		}
	}

	return profile_appearance;
}

wchar_t const *c_player_profile_list::get_cached_profile_name(long profile_index, bool include_gamertag)
{
	long count;
	s_cached_player_profile *cached_profiles = get_cached_profiles(&count);
	wchar_t const *return_name = L"";

	for (long cached_index = 0; cached_index < count; cached_index++)
	{
		if (cached_profiles[cached_index].profile_index == profile_index)
		{
			long max_length = NUMBEROF(cached_profiles[cached_index].decorated_name) - 1;
			if (include_gamertag && cached_profiles[cached_index].profile.last_used_gamertag[0] != '\0')
			{
				wchar_t gamertag[k_player_profile_gamertag_length] = { 0 };
				ascii_string_to_wchar_string(cached_profiles[cached_index].profile.last_used_gamertag, gamertag, k_player_profile_gamertag_length - 1);
				ustrnzcpy(cached_profiles[cached_index].decorated_name, cached_profiles[cached_index].profile.name, max_length);
				wcsncat(cached_profiles[cached_index].decorated_name, L" (", max_length);
				wcsncat(cached_profiles[cached_index].decorated_name, gamertag, max_length);
				wcsncat(cached_profiles[cached_index].decorated_name, L")", max_length);
				cached_profiles[cached_index].decorated_name[max_length] = L'\0';
				return_name = cached_profiles[cached_index].decorated_name;
			}
			else
			{
				return_name = cached_profiles[cached_index].profile.name;
			}
			break;
		}
	}

	return return_name;
}

bool c_player_profile_list::focused_item_is_create_new_profile()
{
	bool is_create_new = false;
	long datum_index = get_focused_item_index();
	s_player_profile_item *profile_item = (s_player_profile_item *)datum_try_and_get(m_list_data, datum_index);

	if (profile_item != NULL && profile_item->profile_index == NONE)
	{
		is_create_new = true;
	}

	return is_create_new;
}

s_cached_player_profile *c_player_profile_list::get_focused_cached_profile()
{
	s_cached_player_profile *ret = NULL;
	long datum_index = get_focused_item_index();
	s_player_profile_item *profile_item = (s_player_profile_item *)datum_try_and_get(m_list_data, datum_index);

	if (profile_item != NULL && profile_item->profile_index != NONE)
	{
		long cached_profile_count;
		s_cached_player_profile *cached_profiles = get_cached_profiles(&cached_profile_count);
		for (long i = 0; i < cached_profile_count; i++)
		{
			if (cached_profiles[i].profile_index == profile_item->profile_index)
			{
				ret = &cached_profiles[i];
				break;
			}
		}
	}

	return ret;
}

void c_screen_single_player_profile_select::post_initialize()
{
	short const index = 1;
	c_text_widget *text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, index, true);
	long local_string_index = 0;

	if (user_interface_squad_exists())
	{
		local_string_index = 1;
	}
	else
	{
		local_string_index = 0;
	}

	text->set_string_from_tag_local_string_list(0, local_string_index);
	c_screen_widget::post_initialize();
}

void c_screen_single_player_profile_select_fancy::deserialize(s_screen_widget_state *state)
{
	c_screen_widget::deserialize(state);
	m_list.try_setting_list_to_last_used_profile();
}

s_cached_player_profile *c_screen_single_player_profile_select_fancy::get_selected_profile()
{
	s_cached_player_profile *profile = m_list.get_focused_cached_profile();
	if (profile != NULL)
	{
		m_selected_profile = *profile;
	}
	else
	{
		profile = &m_selected_profile;
	}
	return profile;
}

bool c_screen_single_player_profile_select_fancy::get_focused_is_create_new_profile()
{
	long datum_index = m_list.get_focused_item_index();
	s_player_profile_item *profile_item = (s_player_profile_item *)datum_try_and_get(m_list.get_list_data(), datum_index);
	bool focused_is_create_new;

	if (profile_item != NULL)
	{
		focused_is_create_new = (profile_item->profile_index == NONE);
		m_focused_is_create_new_profile = focused_is_create_new;
	}
	else
	{
		focused_is_create_new = m_focused_is_create_new_profile;
	}

	return focused_is_create_new;
}

void c_screen_single_player_profile_select_fancy::update()
{
	c_user_interface_widget::update();

	bool is_create_new_profile = get_focused_is_create_new_profile();
	s_cached_player_profile *profile = get_selected_profile();
	match_assert(THIS_FILE, 761, profile);

	s_player_appearance appearance = profile->profile.appearance;
	c_player_widget_representation player_representation;
	if (is_create_new_profile)
	{
		player_representation.set_is_fake_player(true);
	}
	else
	{
		player_representation.set_player_name(profile->profile.name);
		player_representation.set_player_appearance(&appearance);
	}
	update_player_widgets(&player_representation, 1);

	set_nth_widget_of_type_visible(_widget_type_text, 3, false);

	{
		c_text_widget *thumbstick_text = try_and_get_nth_text_widget(4);
		if (thumbstick_text != NULL)
		{
			string_id thumbstick_string = _string_id_default;
			if (!is_create_new_profile)
			{
				switch (profile->profile.controller_settings.joystick_preset)
				{
				case _joystick_preset_standard:
					thumbstick_string = _string_id_default;
					break;
				case _joystick_preset_south_paw:
					thumbstick_string = _string_id_southpaw;
					break;
				case _joystick_preset_legacy:
					thumbstick_string = _string_id_legacy;
					break;
				case _joystick_preset_legacy_south_paw:
					thumbstick_string = _string_id_legacy_southpaw;
					break;
				default:
					thumbstick_string = _string_id_empty_string;
					break;
				}
			}
			thumbstick_text->set_string_from_string_id(thumbstick_string);
			thumbstick_text->set_visible(true);
		}
	}

	{
		c_text_widget *button_text = try_and_get_nth_text_widget(5);
		if (button_text != NULL)
		{
			string_id button_string = _string_id_default;
			if (!is_create_new_profile)
			{
				switch (profile->profile.controller_settings.button_preset)
				{
				case _button_preset_standard:
					button_string = _string_id_default;
					break;
				case _button_preset_south_paw:
					button_string = _string_id_south_paw;
					break;
				case _button_preset_boxer:
					button_string = _string_id_boxer;
					break;
				case _button_preset_green_thumb:
					button_string = _string_id_green_thumb;
					break;
				default:
					button_string = _string_id_empty_string;
					break;
				}
			}
			button_text->set_string_from_string_id(button_string);
			button_text->set_visible(true);
		}
	}

	{
		e_campaign_id campaign_id = _campaign_id_default;
		c_text_widget *level_text = try_and_get_nth_text_widget(6);
		if (level_text != NULL)
		{
			bool use_default_string = true;
			if (!is_create_new_profile)
			{
				e_map_id level_id;
				e_campaign_difficulty_level difficulty;
				player_profile_get_highest_completed_solo_level(&profile->profile, &level_id, &difficulty);
				if (level_id != levels_get_campaign_highest_map_id(_campaign_id_default))
				{
					level_id = levels_get_campaign_next_map_id(_campaign_id_default, level_id);
				}
				if (level_id != _map_id_none)
				{
					s_campaign_ui_level_definition const *level_def = levels_get_ui_campaign_map(campaign_id, level_id);
					if (level_def != NULL)
					{
						wchar_t const *level_name = campaign_ui_level_definition_get_name(level_def);
						level_text->set_string(level_name);
						use_default_string = false;
					}
				}
			}
			if (use_default_string)
			{
				string_id default_id = level_text->get_text_block_reference()->text;
				level_text->set_string_from_string_id(default_id);
			}
		}
	}

	{
		c_text_widget *difficulty_text = try_and_get_nth_text_widget(7);
		if (difficulty_text != NULL)
		{
			string_id difficulty_string = _string_id_normal;
			if (!is_create_new_profile)
			{
				e_map_id map_id;
				e_campaign_difficulty_level difficulty;
				player_profile_get_highest_completed_solo_level(&profile->profile, &map_id, &difficulty);
				switch (difficulty)
				{
				case _campaign_difficulty_level_easy:
					difficulty_string = _string_id_easy;
					break;
				case _campaign_difficulty_level_normal:
					difficulty_string = _string_id_normal;
					break;
				case _campaign_difficulty_level_hard:
					difficulty_string = _string_id_heroic;
					break;
				case _campaign_difficulty_level_impossible:
					difficulty_string = _string_id_legendary;
					break;
				}
			}
			difficulty_text->set_string_from_string_id(difficulty_string);
		}
	}

	set_nth_widget_of_type_visible(_widget_type_bitmap, 6, is_create_new_profile);

	{
		c_model_widget *master_chief_model = try_and_get_nth_model_widget(0);
		setup_model_block(master_chief_model, _player_character_type_masterchief, is_create_new_profile, &appearance);

		c_model_widget *dervish_model = try_and_get_nth_model_widget(1);
		setup_model_block(dervish_model, _player_character_type_dervish, is_create_new_profile, &appearance);
	}
}

/* ---------- private code */

static void setup_model_block(c_model_widget *model, e_player_character_type character_type, bool hidden, s_player_appearance const *appearance)
{
	if (model != NULL)
	{
		if (hidden)
		{
			model->set_visible(false);
		}
		else
		{
			model->set_appearance(appearance, character_type);
		}
	}
}

static bool delete_corrupt_player_profile(e_controller_index controller_index)
{
	user_interface_delete_saved_game_file(g_corrupt_player_profile_index);
	g_corrupt_player_profile_index = NONE;
	return true;
}

static bool use_silent_signin(void)
{
	bool result = false;

#ifdef _XBOX
	if (!g_user_interface_tried_silent_signin_on_in_this_boot && transport_available() && XGetAutoLogonFlag() == 1)
	{
		result = true;
	}
#endif

	return result;
}

static bool silent_signin_get_account(e_controller_index controller_index, _XONLINE_USER *user, char *gamertag)
{
	bool result = false;
#ifdef _XBOX
	match_assert(THIS_FILE, 957, user);

	if (use_silent_signin())
	{
		g_user_interface_tried_silent_signin_on_in_this_boot = true;
		if (gamertag[0] != '\0')
		{
			_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS];
			word account_count = (word)online_enumerate_accounts(controller_index, accounts);
			for (long i = 0; i < account_count; i++)
			{
				char const *account_gamertag = online_user_get_gamertag(&accounts[i]);
				if (strcmp_debug(account_gamertag, gamertag) == 0)
				{
					*user = accounts[i];
					result = true;
				}
			}
		}
	}
#endif

	return result;
}
