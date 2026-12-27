/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_clan_options_dialog.h"
#include "interface/screens/screen_friends_options_dialog.h"
#include "interface/screens/screen_online_y_menu.h"
#include "interface/screens/screen_online_y_menu_clanmates_list.h"
#include "interface/screens/screen_online_y_menu_friends_list.h"
#include "interface/screens/screen_online_y_menu_recent_players_list.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_online_y_menu.cpp"

/* ---------- public code */

c_screen_online_menu_pane::c_screen_online_menu_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(
		user_interface_get_loaded_scenario_type() == _scenario_type_main_menu ? _screen_online_y_menu_gameshell : _screen_online_y_menu_ingame,
		channel,
		window_index,
		controller_mask),
	m_is_clanmates_pane(false),
	m_display_name()
{
}

void c_screen_online_menu_pane::update(void)
{
	c_user_interface_widget::update();

	c_bitmap_widget *voice_icon = try_and_get_nth_bitmap_widget(5);
	c_bitmap_widget *presence_bitmap_widget = try_and_get_nth_bitmap_widget(6);
	c_bitmap_widget *mail_bitmap = try_and_get_nth_bitmap_widget(4);
	c_player_widget_representation player;
	long profile_index;
	s_player_profile profile;
	user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
	s_player_configuration player_data;
	user_interface_controller_get_player_configuration(get_first_responding_controller(), NULL, &player_data);

	player.set_skill_level(player_data.overall_skill);
	player.set_player_appearance(&player_data.appearance);

	s_clan_member clan_member;
	if (m_is_clanmates_pane && user_interface_controller_get_xbox_live_clan_member_data(get_first_responding_controller(), &clan_member))
	{
		c_static_wchar_string<256> privilege_string;
		c_static_wchar_string<256> format_string;
		online_menu_clan_member_privilege_level_to_string(clan_member.properties.privilege_level, &privilege_string);
		user_interface_global_string_get(_string_id_player_gamertag_clan_level_format_string, &format_string);
		m_display_name.print(format_string.get_string(), player_data.name, privilege_string.get_string());
	}
	else if (player_data.clan_name[0] != 0)
	{
		c_static_wchar_string<256> format_string;
		user_interface_global_string_get(_string_id_player_gamertag_clan_format_string, &format_string);
		m_display_name.print(format_string.get_string(), player_data.name, player_data.clan_name);
	}
	else
	{
		m_display_name.set(player_data.name);
	}

	player.set_player_name(m_display_name.get_string());
	update_player_widgets(&player, 1);

	if (voice_icon != NULL)
	{
		if (profile.voice_output_setting == _voice_output_setting_speakers)
		{
			voice_icon->set_visible(true);
			voice_icon->set_current_sprite_frame(_online_menu_icon_no_headset);
		}
		else if (voice_device_is_connected(get_first_responding_controller()))
		{
			voice_icon->set_visible(true);
			if (profile.voice_output_setting == _voice_output_setting_disabled)
			{
				voice_icon->set_current_sprite_frame(_online_menu_icon_muted);
			}
			else
			{
				voice_icon->set_current_sprite_frame(_online_menu_icon_voice);
			}
		}
		else
		{
			voice_icon->set_visible(false);
		}
	}

	if (mail_bitmap != NULL)
	{
		mail_bitmap->set_visible(false);
	}

	if (presence_bitmap_widget != NULL)
	{
		if (profile.appear_offline)
		{
			presence_bitmap_widget->set_visible(false);
		}
		else
		{
			presence_bitmap_widget->set_current_sprite_frame(_online_menu_icon_online);
			presence_bitmap_widget->set_visible(true);
		}
	}
}

c_screen_online_menu_friends_list_pane::c_screen_online_menu_friends_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_online_menu_pane(channel, window_index, controller_mask),
	m_controller_index(k_no_controller),
	m_friends_list(controller_mask)
{
}

bool c_screen_online_menu_friends_list_pane::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_y:
		case _controller_component_button_back:
			user_interface_dispose_expanded_online_y_menu();
			handled = true;
			break;
		case _controller_component_button_x:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_friends_options::load);
				c_screen_friends_options *screen = (c_screen_friends_options *)setup_parameters.load();
				if (screen != NULL)
				{
					m_friends_list.get_gamertag_buffer()[0] = 0;
					screen->set_gamertag_buffer(m_friends_list.get_gamertag_buffer());
					screen->set_spam_recipients(m_friends_list.get_spam_recipients(), k_maximum_spam_recipients);
					screen->set_list_data(m_friends_list.get_list_data());
				}
				handled = true;
			}
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

s_message_summary const *c_screen_online_menu_friends_list_pane::get_message_summaries(long *count)
{
	c_screen_online_menu_expanded *grand_parent = (c_screen_online_menu_expanded *)get_parent()->get_parent();
	match_assert(THIS_FILE, 198, count!=NULL);
	match_assert(THIS_FILE, 199, grand_parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 200, grand_parent->get_id()==_screen_online_y_menu_gameshell || grand_parent->get_id()==_screen_online_y_menu_ingame);
	return grand_parent->get_message_summaries(count);
}

c_screen_online_menu_recent_players_list_pane::c_screen_online_menu_recent_players_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_online_menu_pane(channel, window_index, controller_mask),
	m_controller_index(k_no_controller),
	m_recent_players_list(controller_mask)
{
}

bool c_screen_online_menu_recent_players_list_pane::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_y:
		case _controller_component_button_back:
			user_interface_dispose_expanded_online_y_menu();
			handled = true;
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

s_message_summary const *c_screen_online_menu_recent_players_list_pane::get_message_summaries(long *count)
{
	c_screen_online_menu_expanded *grand_parent = (c_screen_online_menu_expanded *)get_parent()->get_parent();
	match_assert(THIS_FILE, 250, count!=NULL);
	match_assert(THIS_FILE, 251, grand_parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 252, grand_parent->get_id()==_screen_online_y_menu_gameshell || grand_parent->get_id()==_screen_online_y_menu_ingame);
	return grand_parent->get_message_summaries(count);
}

c_screen_online_menu_clanmates_list_pane::c_screen_online_menu_clanmates_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_online_menu_pane(channel, window_index, controller_mask),
	m_controller_index(k_no_controller),
	m_clanmates_list(controller_mask)
{
	m_is_clanmates_pane = true;
}

bool c_screen_online_menu_clanmates_list_pane::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_y:
		case _controller_component_button_back:
			user_interface_dispose_expanded_online_y_menu();
			handled = true;
			break;
		case _controller_component_button_x:
			{
				s_online_clan clan;
				bool has_clan = online_menu_get_clan(&clan);
				if (has_clan)
				{
					c_screen_widget_setup_parameters setup_parameters;
					setup_parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_clan_options::load);
					c_screen_clan_options *screen = (c_screen_clan_options *)setup_parameters.load();
					if (screen != NULL)
					{
						m_clanmates_list.get_gamertag_buffer()[0] = 0;
						screen->set_gamertag_buffer(m_clanmates_list.get_gamertag_buffer());
						screen->set_spam_recipients(m_clanmates_list.get_spam_recipients(), k_maximum_spam_recipients);
						screen->set_list_data(m_clanmates_list.get_list_data());
					}
				}
				else
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
				handled = true;
			}
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

s_message_summary const *c_screen_online_menu_clanmates_list_pane::get_message_summaries(long *count)
{
	c_screen_online_menu_expanded *grand_parent = (c_screen_online_menu_expanded *)get_parent()->get_parent();
	match_assert(THIS_FILE, 337, count!=NULL);
	match_assert(THIS_FILE, 338, grand_parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 339, grand_parent->get_id()==_screen_online_y_menu_gameshell || grand_parent->get_id()==_screen_online_y_menu_ingame);
	return grand_parent->get_message_summaries(count);
}

c_screen_widget *c_screen_online_menu_expanded::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_online_menu_expanded *screen = UI_NEW(THIS_FILE, 349)
		c_screen_online_menu_expanded(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
	}
	return screen;
}

c_screen_online_menu_expanded::c_screen_online_menu_expanded(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(
		user_interface_get_loaded_scenario_type() == _scenario_type_main_menu ? _screen_online_y_menu_gameshell : _screen_online_y_menu_ingame,
		channel,
		window_index,
		controller_mask),
	m_controller_index(k_no_controller),
	m_tab_view(controller_mask),
	m_friends_list_pane(channel, window_index, controller_mask),
	m_clanmates_list_pane(channel, window_index, controller_mask),
	m_recent_players_list_pane(channel, window_index, controller_mask),
	m_message_count(0)
{
	voice_memory_initialize_y_menu();
}

c_screen_online_menu_expanded::~c_screen_online_menu_expanded(void)
{
	voice_memory_dispose_y_menu();
}

void c_screen_online_menu_expanded::pre_initialize(void)
{
	c_screen_widget::pre_initialize();
	m_friends_list_pane.pre_initialize();
	m_clanmates_list_pane.pre_initialize();
	m_recent_players_list_pane.pre_initialize();
}

void c_screen_online_menu_expanded::initialize(c_screen_widget_setup_parameters *parameters)
{
	if (TEST_BIT(parameters->m_controller_mask, _controller0))
	{
		m_controller_index = _controller0;
	}
	else if (TEST_BIT(parameters->m_controller_mask, _controller1))
	{
		m_controller_index = _controller1;
	}
	else if (TEST_BIT(parameters->m_controller_mask, _controller2))
	{
		m_controller_index = _controller2;
	}
	else if (TEST_BIT(parameters->m_controller_mask, _controller3))
	{
		m_controller_index = _controller3;
	}
	else
	{
		match_assert(THIS_FILE, 410, !"unknown controller for online Y-menu!");
		m_controller_index = _controller0;
	}

	m_deleted_non_friend_messages = false;
	online_menu_dispose_friends_and_clan_data();
	online_menu_initialize_friends_and_clan_data(m_controller_index);

	m_friends_list_pane.set_controller_index(m_controller_index);
	m_clanmates_list_pane.set_controller_index(m_controller_index);
	m_recent_players_list_pane.set_controller_index(m_controller_index);

	long tag_definition_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map =
	{
		&m_tab_view,
		3,
		{
			{ 0, NULL, m_friends_list_pane.get_friends_list(), 0 },
			{ 0, NULL, m_clanmates_list_pane.get_clanmates_list(), 0 },
			{ 0, NULL, m_recent_players_list_pane.get_recent_players_list(), 0 }
		}
	};

	m_tab_view.add_child_widget(&m_friends_list_pane);
	m_tab_view.add_child_widget(&m_clanmates_list_pane);
	m_tab_view.add_child_widget(&m_recent_players_list_pane);

	setup_from_tag(tag_definition_index, &layout_map);

	_XONLINE_USER user;
	user_interface_controller_get_xbox_live_account(m_controller_index, &user);
	user_interface_set_driving_online_menu_player(&user);

	m_message_count = k_maximum_number_of_messages;
	online_received_messages_enumerate(m_controller_index, m_messages, &m_message_count);
	user_interface_controller_set_notification_pending(m_controller_index, false);

	c_user_interface_widget::initialize();
	m_friends_list_pane.transfer_focus_to_child(m_friends_list_pane.get_friends_list());
}

void c_screen_online_menu_expanded::dispose(void)
{
	c_user_interface_widget::dispose();
	user_interface_set_driving_online_menu_player(NULL);
	online_menu_dispose_friends_and_clan_data();
}

void c_screen_online_menu_expanded::delete_messages_from_non_friends(s_message_summary *messages, long count)
{
	for (; count != 0; --count, ++messages)
	{
		s_xuid const *xuid = online_user_compact_get_xuid(&messages->sender);
		if (online_message_is_title_specific_custom(messages) &&
			!online_user_is_in_friends_list(xuid) &&
			!online_user_is_in_clan_list(xuid))
		{
			online_received_message_delete(m_controller_index, messages->message_id, false);
		}
	}
}

void c_screen_online_menu_expanded::update(void)
{
	c_screen_widget *active_tab = m_tab_view.get_active_tab();
	online_menu_update_friends_and_clan_data();

	m_message_count = k_maximum_number_of_messages;
	online_received_messages_enumerate(m_controller_index, m_messages, &m_message_count);

	if (!m_deleted_non_friend_messages && online_menu_friends_list_enumerated() && online_menu_clan_list_enumerated())
	{
		delete_messages_from_non_friends(m_messages, m_message_count);
		m_deleted_non_friend_messages = true;
	}

	if (active_tab != NULL)
	{
		c_bitmap_widget *tab_bitmap = (c_bitmap_widget *)active_tab->try_and_get_nth_widget_of_type(_widget_type_bitmap, 1, false);
		if (tab_bitmap != NULL)
		{
			short sprite_frame;
			if (m_tab_view.screen_is_active_tab(&m_friends_list_pane))
			{
				sprite_frame = 0;
			}
			else if (m_tab_view.screen_is_active_tab(&m_clanmates_list_pane))
			{
				sprite_frame = 1;
			}
			else if (m_tab_view.screen_is_active_tab(&m_recent_players_list_pane))
			{
				sprite_frame = 2;
			}
			else
			{
				sprite_frame = NONE;
			}
			if (sprite_frame != NONE)
			{
				tab_bitmap->set_current_sprite_frame(sprite_frame);
			}
		}
	}

	c_user_interface_widget::update();
}

s_message_summary const *c_screen_online_menu_expanded::get_message_summaries(long *count)
{
	match_assert(THIS_FILE, 576, count!=NULL);
	*count = m_message_count;
	return m_messages;
}
