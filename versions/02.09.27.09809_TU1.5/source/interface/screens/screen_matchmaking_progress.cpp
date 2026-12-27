/*
SCREEN_MATCHMAKING_PROGRESS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "game/game.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_cheater.h"
#include "networking/online/online_message_of_the_day.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_matchmaking_progress.cpp"

enum
{
	k_matchmaking_faq_refresh_milliseconds = 15000,
	k_matchmaking_leave_timeout_milliseconds = 60000
};

/* the text and bitmap blocks of the screen's tag; every stage has a pane of its own */
enum
{
	_matchmaking_searching_status_text = 2,

	_matchmaking_gathering_status_text = 2,
	_matchmaking_gathering_players_needed_text = 5,
	_matchmaking_gathering_faq_text = 7,

	_matchmaking_countdown_text = 2,
	_matchmaking_countdown_header_text = 4,
	_matchmaking_countdown_first_quick_option_text = 6,
	_matchmaking_countdown_clan_matchup_text = 13,
	_matchmaking_countdown_map_bitmap = 10,
	_matchmaking_countdown_gametype_bitmap = 12
};

/* the bitmap blocks of the player widgets in the list */
enum
{
	_player_slot_bitmap = 1,
	_player_foreground_bitmap,
	_player_background_bitmap
};

enum
{
	_player_slot_frame_empty = 0,
	_player_slot_frame_anonymous
};

enum
{
	_voice_icon_frame_talking = 0,
	_voice_icon_frame_has_voice_device,
	_voice_icon_frame_no_voice_device
};

/* ---------- types */

struct s_matchmaking_list_datum : s_datum_header
{
	short network_player_index;
};

/* ---------- prototypes */

e_matchmaking_stage_pane get_matchmaking_stage();
static int __cdecl sort_group_player_indices_by_team_and_rank(void const *a, void const *b);
static int __cdecl sort_group_player_indices_by_team(void const *a, void const *b);
static int __cdecl sort_group_player_indices_by_rank(void const *a, void const *b);
static bool party_leader_cancel_matchmaking_callback(e_controller_index controller);
static bool leave_matchmaking_callback(c_screen_error_dialog *dialog, e_ui_error error);

/* ---------- code */

e_matchmaking_stage_pane get_matchmaking_stage()
{
	e_matchmaking_progress progress = user_interface_matchmaking_get_progress();
	e_matchmaking_stage_pane stage_pane = _matchmaking_stage_pane_searching;

	switch (progress)
	{
	case _matchmaking_progress_assembling_match:
		stage_pane = _matchmaking_stage_pane_gathering;
		break;

	case _matchmaking_progress_configuring_match:
		stage_pane = _matchmaking_stage_pane_configuring;
		break;

	case _matchmaking_progress_post_match:
		if (network_life_cycle_get_matchmaking_countdown() != NONE)
		{
			stage_pane = _matchmaking_stage_pane_countdown;
		}
		else
		{
			stage_pane = _matchmaking_stage_pane_configuring;
		}
		break;

	case _matchmaking_progress_succeeded:
		stage_pane = _matchmaking_stage_pane_countdown;
		break;
	}

	return stage_pane;
}

c_matchmaking_list::c_matchmaking_list(short controller_mask) :
	c_list_widget(controller_mask)
{
}

void c_matchmaking_list::initialize()
{
	match_assert(THIS_FILE, 115, m_list_data==NULL);

	m_list_data = user_interface_data_new_tracked(
		"matchmaking list",
		k_maximum_matchmaking_list_items,
		sizeof(s_matchmaking_list_datum),
		THIS_FILE,
		119);

	if (m_list_data != NULL)
	{
		data_make_valid(m_list_data);
	}

	c_list_widget::initialize();
}

void c_matchmaking_list::update()
{
	e_matchmaking_stage_pane stage;
	long network_player_indices[k_maximum_matchmaking_list_items];
	long total_entry_count = 0;
	long current_player_count = 0;
	long group_count = 0;
	stage = get_matchmaking_stage();
	bool ranked = user_interface_squad_current_session_is_ranked_hopper();
	bool team_based = user_interface_squad_current_session_is_team_based_hopper();

	if (stage == _matchmaking_stage_pane_countdown ||
		(stage >= _matchmaking_stage_pane_gathering && !ranked))
	{
		current_player_count = user_interface_group_get_player_count();

		for (long i = 0; i < k_maximum_matchmaking_list_items; i++)
		{
			if (user_interface_group_is_player_valid(i))
			{
				network_player_indices[group_count++] = i;
			}
		}

		for (long i = group_count; i < k_maximum_matchmaking_list_items; i++)
		{
			network_player_indices[i] = NONE;
		}

		if (stage == _matchmaking_stage_pane_gathering)
		{
			long max_player_count = 0;
			bool valid_info = user_interface_matchmaking_get_player_info(NULL, &max_player_count, NULL);
			total_entry_count = MAX(current_player_count, valid_info ? max_player_count : 0);
			match_assert(THIS_FILE, 167, group_count==current_player_count);
		}
		else
		{
			total_entry_count = current_player_count;
			match_assert(THIS_FILE, 172, group_count==total_entry_count);

			if (stage == _matchmaking_stage_pane_countdown)
			{
				if (ranked && team_based)
				{
					qsort(network_player_indices, group_count, sizeof(long), sort_group_player_indices_by_team_and_rank);
				}
				else if (team_based)
				{
					qsort(network_player_indices, group_count, sizeof(long), sort_group_player_indices_by_team);
				}
				else if (ranked)
				{
					qsort(network_player_indices, group_count, sizeof(long), sort_group_player_indices_by_rank);
				}
			}
		}
	}
	else
	{
		long squad_count = user_interface_squad_get_player_count();
		long max_player_count = 0;
		bool valid_info = user_interface_matchmaking_get_player_info(&current_player_count, &max_player_count, NULL);
		total_entry_count = MAX(squad_count, valid_info ? max_player_count : 0);

		for (long i = 0; i < k_maximum_matchmaking_list_items; i++)
		{
			if (user_interface_squad_is_player_valid(i))
			{
				network_player_indices[group_count++] = i;
			}
		}

		for (long i = group_count; i < k_maximum_matchmaking_list_items; i++)
		{
			network_player_indices[i] = NONE;
		}

		match_assert(THIS_FILE, 215, group_count==squad_count);
	}

	data_delete_all(m_list_data);

	for (long entry = 0; entry < total_entry_count; entry++)
	{
		long datum_index = datum_new(m_list_data);

		if (datum_index != NONE)
		{
			if (entry < group_count)
			{
				match_assert(THIS_FILE, 228, network_player_indices[entry]!=NONE);
				(DATUM_GET(m_list_data, datum_index, s_matchmaking_list_datum))->network_player_index = (short)network_player_indices[entry];
			}
			else if (entry >= current_player_count)
			{
				(DATUM_GET(m_list_data, datum_index, s_matchmaking_list_datum))->network_player_index = NONE;
			}
			else
			{
				(DATUM_GET(m_list_data, datum_index, s_matchmaking_list_datum))->network_player_index = k_maximum_matchmaking_list_items;
			}
		}
	}

	reset_list_item_indices();
	c_list_widget::update();
}

static int __cdecl sort_group_player_indices_by_team_and_rank(void const *a, void const *b)
{
	long const *a_index = (long const *)a;
	long const *b_index = (long const *)b;
	s_player_configuration const *a_player_data = user_interface_group_get_player_data(*a_index);
	s_player_configuration const *b_player_data = user_interface_group_get_player_data(*b_index);

	if (a_player_data->team_index > b_player_data->team_index)
	{
		return 1;
	}
	else if (a_player_data->team_index < b_player_data->team_index)
	{
		return -1;
	}
	else if (a_player_data->displayed_skill < b_player_data->displayed_skill)
	{
		return 1;
	}
	else if (a_player_data->displayed_skill > b_player_data->displayed_skill)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

static int __cdecl sort_group_player_indices_by_team(void const *a, void const *b)
{
	long const *a_index = (long const *)a;
	long const *b_index = (long const *)b;
	s_player_configuration const *a_player_data = user_interface_group_get_player_data(*a_index);
	s_player_configuration const *b_player_data = user_interface_group_get_player_data(*b_index);

	if (a_player_data->team_index > b_player_data->team_index)
	{
		return 1;
	}
	else if (a_player_data->team_index < b_player_data->team_index)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

static int __cdecl sort_group_player_indices_by_rank(void const *a, void const *b)
{
	long const *a_index = (long const *)a;
	long const *b_index = (long const *)b;
	s_player_configuration const *a_player_data = user_interface_group_get_player_data(*a_index);
	s_player_configuration const *b_player_data = user_interface_group_get_player_data(*b_index);

	if (a_player_data->displayed_skill < b_player_data->displayed_skill)
	{
		return 1;
	}
	else if (a_player_data->displayed_skill > b_player_data->displayed_skill)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

void c_matchmaking_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 257, item!=NULL);

	long data_index = item->get_data_index();

	if (data_index != NONE)
	{
		long player_index = (DATUM_GET(m_list_data, data_index, s_matchmaking_list_datum))->network_player_index;

		if (player_index >= 0 && player_index < k_maximum_matchmaking_list_items)
		{
			format_entry(item, player_index);
		}
		else if (player_index == k_maximum_matchmaking_list_items)
		{
			format_anonymous_entry(item);
		}
		else if (player_index == NONE)
		{
			format_empty_entry(item);
		}
	}
}

void c_matchmaking_list::format_anonymous_entry(c_list_item_widget *item)
{
	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	c_bitmap_widget *item_bitmap_widget = player_widget->try_and_get_nth_bitmap_widget(_player_slot_bitmap);
	long frame = _player_slot_frame_anonymous;

	item_bitmap_widget->set_current_sprite_frame((short)frame);
	text_widget->set_visible(true);
	text_widget->set_string_from_string_id(_string_id_matched_player);
	hide_voice_icon(item);

	{
		long skill_level = NONE;
		c_player_widget_representation player_representation;
		player_representation.set_is_fake_player(true);
		player_representation.set_skill_level(skill_level);
		item->update_player_widgets(&player_representation, 1);
	}
}

void c_matchmaking_list::format_empty_entry(c_list_item_widget *item)
{
	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	c_bitmap_widget *item_bitmap_widget = player_widget->try_and_get_nth_bitmap_widget(_player_slot_bitmap);
	long frame = _player_slot_frame_empty;

	item_bitmap_widget->set_current_sprite_frame((short)frame);
	text_widget->set_visible(false);
	hide_voice_icon(item);

	{
		long skill_level = NONE;
		c_player_widget_representation player_representation;
		player_representation.set_is_fake_player(true);
		player_representation.set_skill_level(skill_level);
		item->update_player_widgets(&player_representation, 1);
	}
}

void c_matchmaking_list::format_entry(c_list_item_widget *item, long player_index)
{
	c_text_widget *text_widget = item->try_and_get_nth_text_widget(0);
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	c_bitmap_widget *slot_bitmap = player_widget->try_and_get_nth_bitmap_widget(_player_slot_bitmap);
	c_bitmap_widget *foreground_bitmap = player_widget->try_and_get_nth_bitmap_widget(_player_foreground_bitmap);
	c_bitmap_widget *background_bitmap = player_widget->try_and_get_nth_bitmap_widget(_player_background_bitmap);
	e_matchmaking_stage_pane stage = get_matchmaking_stage();

	text_widget->set_visible(false);
	slot_bitmap->set_visible(false);
	background_bitmap->set_visible(false);
	foreground_bitmap->set_visible(true);

	s_player_configuration const *player_config = NULL;

	if (stage == _matchmaking_stage_pane_countdown ||
		(stage >= _matchmaking_stage_pane_gathering && !user_interface_squad_current_session_is_ranked_hopper()))
	{
		if (user_interface_group_is_player_valid(player_index))
		{
			player_config = user_interface_group_get_player_data(player_index);
		}
	}
	else if (user_interface_squad_is_player_valid(player_index))
	{
		player_config = user_interface_squad_get_player_data(player_index);
	}

	if (player_config != NULL)
	{
		c_player_widget_representation player_representation;
		e_bungienet_user bungienet_user = static_cast<e_bungienet_user>(player_config->bungienet_user_role);
		if (bungienet_user == _bungienet_user_cheater && !test_cheater_show_bnet_logo)
		{
			bungienet_user = _bungienet_user_none;
		}

		if (user_interface_squad_current_session_is_ranked_hopper())
		{
			player_representation.set_skill_level(player_config->displayed_skill);
		}
		else
		{
			player_representation.set_skill_level(NONE);
		}

		player_representation.set_player_appearance(&player_config->appearance);
		player_representation.set_player_name(player_config->name);
		player_representation.set_bungienet_user(bungienet_user);

		if (network_life_cycle_get_matchmaking_countdown() != NONE &&
			user_interface_squad_current_session_is_team_based_hopper())
		{
			if (player_config->team_index >= 0 && player_config->team_index < k_multiplayer_team_count)
			{
				player_representation.set_team_index(player_config->team_index);
				player_representation.set_observer(false);
			}
			else if (player_config->team_index == NONE)
			{
				player_representation.set_team_index(player_config->team_index);
				player_representation.set_observer(true);
			}
		}

		item->update_player_widgets(&player_representation, 1);
		format_voice_icon(item, player_index);
	}
	else
	{
		format_empty_entry(item);
	}
}

void c_matchmaking_list::hide_voice_icon(c_list_item_widget *item)
{
	c_bitmap_widget *bitmap_widget = item->try_and_get_nth_bitmap_widget(0);

	if (bitmap_widget != NULL)
	{
		bitmap_widget->set_visible(false);
	}
}

void c_matchmaking_list::format_voice_icon(c_list_item_widget *item, long player_index)
{
	c_bitmap_widget *mic_widget = item->try_and_get_nth_bitmap_widget(0);

	if (mic_widget != NULL)
	{
		bool has_voice_cap = false;
		bool talking = false;
		long voice_player_index = player_index;

		if (voice_player_index != NONE)
		{
			has_voice_cap = voice_player_has_voice_device(voice_player_index);
			talking = has_voice_cap && voice_player_is_talking(voice_player_index);

			short frame;

			if (talking)
			{
				frame = _voice_icon_frame_talking;
			}
			else if (has_voice_cap)
			{
				frame = _voice_icon_frame_has_voice_device;
			}
			else
			{
				frame = _voice_icon_frame_no_voice_device;
			}

			mic_widget->set_current_sprite_frame(frame);
			mic_widget->set_visible(true);
		}
	}
}

c_screen_widget *c_screen_matchmaking_progress::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_matchmaking_progress *screen = UI_NEW(THIS_FILE, 483)
		c_screen_matchmaking_progress(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 484, screen!=NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_matchmaking_progress::c_screen_matchmaking_progress(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_matchmaking_progress, channel, window_index, controller_mask),
	m_matchmaking_progress(_matchmaking_progress_none),
	m_matchmaking_stage(_matchmaking_stage_pane_searching),
	m_last_faq_load_time(network_time_get()),
	m_faq_loaded(false),
	m_matchmaking_list(controller_mask)
{
	c_screen_multiplayer_pregame_lobby::set_local_box_canceled_matchmaking(false);
}

void c_screen_matchmaking_progress::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, &m_matchmaking_list, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}

bool c_screen_matchmaking_progress::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 538, event!=NULL);

	switch (event->type)
	{
	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_y:
			if (get_matchmaking_stage() >= _matchmaking_stage_pane_configuring)
			{
				handled = true;
			}
			break;

		case _controller_component_button_b:
		case _controller_component_button_back:
			leave_matchmaking(event);
			handled = true;
			break;
		}
		break;

	case _event_type_automation:
		handled = handle_automation_event(event);
		break;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_matchmaking_progress::update()
{
	if (!get_current_animation_transitioning_out())
	{
		e_matchmaking_stage_pane stage = get_matchmaking_stage();

		if (m_matchmaking_stage != stage)
		{
			long index = stage;
			update_flavor_items_for_list_item_index(index);
			/* an original bug: this belongs outside the if; the first searching stage is no change of stage, so its status text
			   stays that of _matchmaking_progress_none ("matchmaking_inactive") instead of "searching_for_games" */
			m_matchmaking_progress = user_interface_matchmaking_get_progress();
			m_matchmaking_stage = stage;
			m_last_stage_change_time = network_time_get();

			if (m_matchmaking_stage >= _matchmaking_stage_pane_gathering)
			{
				user_interface_dispose_expanded_online_y_menu();
			}

			if (stage == _matchmaking_stage_pane_countdown)
			{
				user_interface_play_sound(_user_interface_sound_effect_matchmaking_advance);
			}

			set_focus(true);
		}

		switch (stage)
		{
		case _matchmaking_stage_pane_searching:
			update_searching();
			break;

		case _matchmaking_stage_pane_gathering:
			update_gathering();
			break;

		case _matchmaking_stage_pane_configuring:
			update_configuring();
			break;

		case _matchmaking_stage_pane_countdown:
			update_countdown();
			break;
		}

		if (!online_connection_established() ||
			user_interface_controller_get_signed_in_controller_count() == 0)
		{
			m_matchmaking_progress = _matchmaking_progress_failed;
			leave_matchmaking(NULL);
		}

		if (!user_interface_check_matchmaking_files())
		{
			user_interface_matchmaking_abort();
		}
	}

	c_user_interface_widget::update();
}

string_id c_screen_matchmaking_progress::get_matchmaking_state_string()
{
	string_id result;

	switch (m_matchmaking_progress)
	{
	case _matchmaking_progress_none:
		result = _string_id_matchmaking_inactive;
		break;

	case _matchmaking_progress_failed:
		result = _string_id_matchmaking_failed;
		break;

	case _matchmaking_progress_aborted:
		result = _string_id_matchmaking_aborted;
		break;

	case _matchmaking_progress_searching_for_match:
		result = _string_id_searching_for_games;
		break;

	case _matchmaking_progress_assembling_match:
		result = _string_id_gathering_game;
		break;

	case _matchmaking_progress_setting_up_match:
		result = _string_id_joining_game;
		break;

	case _matchmaking_progress_configuring_match:
		result = _string_id_starting_game;
		break;

	case _matchmaking_progress_post_match:
		result = _string_id_starting_game;
		break;

	case _matchmaking_progress_succeeded:
		result = _string_id_matchmaking_successful;
		break;

	default:
		result = _string_id_empty_string;
		break;
	}

	return result;
}

void c_screen_matchmaking_progress::update_searching()
{
	c_text_widget *status_text = try_and_get_nth_text_widget(_matchmaking_searching_status_text);

	if (status_text != NULL)
	{
		status_text->set_string_from_string_id(get_matchmaking_state_string());
	}
}

void c_screen_matchmaking_progress::get_clan_matchup_string(c_static_wchar_string<256> *out_string)
{
	s_player_configuration const *player = NULL;
	bool seen_team[k_maximum_matchmaking_list_items] = { false };
	bool first = true;
	c_static_wchar_string<256> vs_string;

	string_list_get_normal_string(get_screen_definition()->string_list.index, _string_id_versus, &vs_string);

	for (long i = 0; i < k_maximum_matchmaking_list_items; i++)
	{
		if (user_interface_group_is_player_valid(i))
		{
			player = user_interface_group_get_player_data(i);

			if (!seen_team[player->team_index])
			{
				if (first)
				{
					out_string->append(player->clan_name);
					first = false;
				}
				else
				{
					out_string->append(L" ");
					out_string->append(vs_string);
					out_string->append(L" ");
					out_string->append(player->clan_name);
				}

				seen_team[player->team_index] = true;
			}
		}
	}
}

void c_screen_matchmaking_progress::update_countdown()
{
	s_game_variant const *selected_variant = user_interface_game_settings_get_game_variant();
	c_text_widget *countdown_text = try_and_get_nth_text_widget(_matchmaking_countdown_text);
	c_text_widget *matchup_text = try_and_get_nth_text_widget(_matchmaking_countdown_clan_matchup_text);
	c_text_widget *option_0_text = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text);
	c_text_widget *option_1_text = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text + 1);
	c_text_widget *option2_widget = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text + 2);
	c_text_widget *option3_text = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text + 3);
	c_text_widget *option_text_4 = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text + 4);
	c_text_widget *option5_text = try_and_get_nth_text_widget(_matchmaking_countdown_first_quick_option_text + 5);
	c_text_widget *header_text = try_and_get_nth_text_widget(_matchmaking_countdown_header_text);
	c_bitmap_widget *gametype_bitmap = try_and_get_nth_bitmap_widget(_matchmaking_countdown_gametype_bitmap);

	if (header_text != NULL)
	{
		header_text->set_string_from_string_id(_string_id_gametype_format);
	}

	if (user_interface_squad_current_session_is_clan_based_hopper())
	{
		c_static_wchar_string<256> matchup_string;
		get_clan_matchup_string(&matchup_string);
		matchup_text->set_string(matchup_string);
	}

	if (selected_variant != NULL && option5_text != NULL)
	{
		s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
		c_screen_multiplayer_pregame_lobby::set_gametype_bitmap_sprite_index(selected_variant, gametype_bitmap);

		if (screen_definition != NULL)
		{
			c_static_wchar_string<256> default_string;

			if (screen_definition->string_list.index != NONE)
			{
				string_id id = c_screen_widget::get_local_string_id_from_screen_definition(screen_definition, 0, 0);
				string_list_get_normal_string(screen_definition->string_list.index, id, &default_string);
			}

			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option_0_text, 0, &default_string, &m_quick_options_strings[0]);
			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option_1_text, 1, &default_string, &m_quick_options_strings[1]);
			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option2_widget, 2, &default_string, &m_quick_options_strings[2]);
			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option3_text, 3, &default_string, &m_quick_options_strings[3]);
			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option_text_4, 4, &default_string, &m_quick_options_strings[4]);
			c_screen_multiplayer_pregame_lobby::update_quick_options_values(selected_variant, option5_text, 5, &default_string, &m_quick_options_strings[5]);
		}
	}

	if (countdown_text != NULL)
	{
		if (network_life_cycle_get_matchmaking_countdown() != NONE)
		{
			countdown_text->set_visible(true);
		}
		else
		{
			countdown_text->set_visible(false);
		}
	}

	update_map_bitmap();
}

void c_screen_matchmaking_progress::update_gathering()
{
	long minimum_player_count = 0;
	long current_player_count = 0;
	long max_player_count = 0;
	bool player_info_valid = user_interface_matchmaking_get_player_info(&current_player_count, &max_player_count, &minimum_player_count);
	c_text_widget *status_text = try_and_get_nth_text_widget(_matchmaking_gathering_status_text);
	c_text_widget *players_needed_text = try_and_get_nth_text_widget(_matchmaking_gathering_players_needed_text);
	c_text_widget *faq_widget = try_and_get_nth_text_widget(_matchmaking_gathering_faq_text);

	if (status_text != NULL)
	{
		status_text->set_string_from_string_id(get_matchmaking_state_string());
	}

	if (network_time_since(m_last_faq_load_time) > k_matchmaking_faq_refresh_milliseconds)
	{
		m_faq_loaded = false;
		m_last_faq_load_time = network_time_get();
	}

	if (!m_faq_loaded)
	{
		s_single_match_faq_message faq_message;

		if (load_faq_from_disk(&faq_message))
		{
			m_faq_string.set(faq_message);
		}

		m_faq_loaded = true;
	}

	if (faq_widget != NULL && m_faq_string.length() > 0)
	{
		faq_widget->set_string(m_faq_string.get_string());
	}

	if (players_needed_text != NULL)
	{
		if (player_info_valid)
		{
			if (current_player_count >= minimum_player_count)
			{
				players_needed_text->set_string_from_string_id(_string_id_no_players_needed);
				players_needed_text->set_visible(true);
			}
			else
			{
				c_static_wchar_string<256> formatted_string;
				c_static_wchar_string<256> format_string;
				long players_needed = minimum_player_count - current_player_count;

				get_string_by_string_id(_string_id_players_needed, &format_string);
				formatted_string.print(format_string.get_string(), players_needed);
				players_needed_text->set_string(formatted_string.get_string());
				players_needed_text->set_visible(true);
			}
		}
		else
		{
			players_needed_text->set_visible(false);
		}
	}
}

void c_screen_matchmaking_progress::update_configuring()
{
}

void c_screen_matchmaking_progress::update_map_bitmap()
{
	e_campaign_id current_campaign_id;
	e_map_id selected_map_id;
	bool valid_map = user_interface_game_settings_get_map(&current_campaign_id, &selected_map_id);

	if (valid_map)
	{
		c_bitmap_widget *bitmap_widget = NULL;
		long tag_index = 0;
		s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(selected_map_id);

		if (level_definition != NULL)
		{
			tag_index = level_definition->bitmap.index;
			bitmap_widget = try_and_get_nth_bitmap_widget(_matchmaking_countdown_map_bitmap);
		}

		if (bitmap_widget != NULL)
		{
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(tag_index, 0);
			bitmap_widget->set_bitmap(bitmap);
		}
	}
}

bool c_screen_matchmaking_progress::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 957, event!=NULL);
	match_assert(THIS_FILE, 958, event->type==_event_type_automation);

	switch (event->event_value)
	{
	case _automation_mode_matchmaking:
		if (user_interface_matchmaking_get_progress() == _matchmaking_progress_failed)
		{
			leave_matchmaking(event);
		}
		handled = true;
		break;

	default:
		console_printf("unhandled automation type");
		break;
	}

	return handled;
}

void c_screen_matchmaking_progress::leave_matchmaking(s_event_record *event)
{
	bool allowed = true;
	long const timeout = k_matchmaking_leave_timeout_milliseconds;

	if (get_matchmaking_stage() >= _matchmaking_stage_pane_configuring &&
		network_time_since(m_last_stage_change_time) < timeout)
	{
		allowed = false;
	}

	if (allowed)
	{
		e_ui_error error;

		if (user_interface_squad_get_player_count() > user_interface_squad_get_local_player_count())
		{
			error = _ui_error_confirm_party_leader_leave_matchmaking;
		}
		else
		{
			error = _ui_error_confirm_single_box_leave_matchmaking;
		}

		display_error_dialog_ok_cancel(
			_user_interface_channel_gameshell_dialog,
			error,
			_console_window,
			event != NULL ? FLAG(event->controller) : user_interface_controller_get_signed_in_controllers_mask(),
			party_leader_cancel_matchmaking_callback,
			NULL,
			leave_matchmaking_callback);
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

static bool party_leader_cancel_matchmaking_callback(e_controller_index controller)
{
	c_screen_multiplayer_pregame_lobby::set_local_box_canceled_matchmaking(true);
	user_interface_matchmaking_abort();
	user_interface_reset_networking_to_pregame();
	return true;
}

static bool leave_matchmaking_callback(c_screen_error_dialog *dialog, e_ui_error error)
{
	bool close_dialog = false;

	if (get_matchmaking_stage() >= _matchmaking_stage_pane_configuring)
	{
		close_dialog = true;
	}

	return close_dialog;
}
