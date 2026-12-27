/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_online_y_menu.h"
#include "interface/screens/screen_online_y_menu_player_selected_list.h"
#include "interface/screens/screen_online_y_menu_recent_players_list.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/player_configuration_cache.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_online_y_menu_recent_players_list.cpp"

enum
{
	k_maximum_recent_players = 100
};

/* ---------- types */

struct s_recent_player_datum : s_datum_header
{
	short unknown2;
	s_cached_player_configuration configuration;
};

/* ---------- prototypes */

static void build_online_user_from_recent_player(_XONLINE_USER *online_user, s_cached_player_configuration const *player_config);

/* ---------- code */

c_recent_players_list::c_recent_players_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_controller_index(k_no_controller),
	m_list_items(),
	m_player_selected_slot(this, &c_recent_players_list::player_selected)
{
	m_list_data = user_interface_data_new_tracked("recent players list", k_maximum_recent_players, sizeof(s_recent_player_datum), THIS_FILE, 38);
	match_assert(THIS_FILE, 39, m_list_data!=NULL);
	data_make_valid(m_list_data);

	c_recent_player_iterator iterator;
	iterator.begin();

	s_cached_player_configuration player;
	long i = 0;
	while (i < k_maximum_recent_players && iterator.get_next_recent_player(&player))
	{
		long index = datum_new(m_list_data);
		s_recent_player_datum *datum = DATUM_GET(m_list_data, index, s_recent_player_datum);
		csmemcpy(&datum->configuration, &player, sizeof(s_cached_player_configuration));
		i++;
	}

	connect(&m_item_selected_signal, &m_player_selected_slot);
}

void c_recent_players_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	c_screen_online_menu_expanded *expanded = (c_screen_online_menu_expanded *)get_parent()->get_parent()->get_parent();
	bool is_active = expanded->recent_players_list_pane_is_active();
	match_assert(THIS_FILE, 107, item!=NULL);

	if (is_active && m_list_data != NULL)
	{
		c_text_widget *name_text = item->try_and_get_nth_text_widget(0);
		c_text_widget *status_label = item->try_and_get_nth_text_widget(1);
		c_bitmap_widget *invite_widget = item->try_and_get_nth_bitmap_widget(3);
		c_bitmap_widget *squad_bitmap = item->try_and_get_nth_bitmap_widget(5);
		c_bitmap_widget *voice_icon = item->try_and_get_nth_bitmap_widget(4);
		long item_index = item->get_data_index();
		if (item_index != NONE)
		{
			long player_index;
			s_recent_player_datum *recent_entry = DATUM_GET(m_list_data, item_index, s_recent_player_datum);
			c_static_wchar_string<256> display_gamertag;
			bool same_session = false;
			dword presence_flags = 0;
			bool is_valid_player;
			long controller_player_index;
			bool voice_enabled;
			bool player_is_muted;
			bool is_talking;
			bool has_invite;
			bool friend_request_sent;
			bool same_squad;
			bool party_leader;
			bool is_voice_disabled;
			s_player_identifier zero_identifier = { 0 };

			is_valid_player = csmemcmp(&recent_entry->configuration.identifier, &zero_identifier, sizeof(s_player_identifier)) != 0;

			if (is_valid_player)
			{
				display_gamertag.set(recent_entry->configuration.player_name);
				same_session = user_interface_networking_player_in_current_session(&recent_entry->configuration.identifier);
				presence_flags = get_user_presence_flags_from_friends_data((s_xuid *)&recent_entry->configuration.identifier);
			}
			else
			{
				display_gamertag.set(L"");
			}

			player_index = same_session ? user_interface_network_player_get_player_index(&recent_entry->configuration.identifier) : NONE;
			controller_player_index = voice_get_controller_player_index(m_controller_index);
			voice_enabled = player_index != NONE ? voice_player_has_voice_device(player_index) : false;
			is_voice_disabled = !voice_enabled || (player_index != NONE ? voice_player_has_voice_disabled(player_index) : false);
			player_is_muted = (player_index != NONE && controller_player_index != NONE) ? voice_get_mute(controller_player_index, player_index) : false;
			is_talking = player_index != NONE ? voice_player_is_talking(player_index) : false;

			has_invite = false;
			same_squad = false;
			party_leader = false;
			friend_request_sent = TEST_FLAG(presence_flags, _online_presence_sent_friend_request_bit);
			if (same_session)
			{
				same_squad = user_interface_network_player_is_in_squad(&recent_entry->configuration.identifier);
				if (same_squad)
				{
					long squad_player_index = user_interface_squad_get_player_index(&recent_entry->configuration.identifier);
					if (squad_player_index != NONE && user_interface_squad_is_player_leader(squad_player_index))
					{
						party_leader = true;
					}
				}
			}

			{
				s_message_summary const *messages;
				long num_messages;
				messages = get_message_summaries(&num_messages);
				for (long i = 0; i < num_messages; i++)
				{
					s_xuid const *message_xuid = online_user_compact_get_xuid(&messages[i].sender);
					bool const check_guest_index = false;
					if (online_users_are_identical((s_xuid *)&recent_entry->configuration.identifier, message_xuid, check_guest_index) && (messages[i].flags & FLAG(_online_message_game_invite_bit)) != 0)
					{
						has_invite = true;
						break;
					}
				}
			}

			if (name_text != NULL)
			{
				name_text->set_string(display_gamertag);
			}

			if (status_label != NULL)
			{
				if (has_invite)
				{
					status_label->set_string_from_string_id(_string_id_party_invite_received);
				}
				else if (party_leader)
				{
					status_label->set_string_from_string_id(_string_id_online_your_party_leader);
				}
				else if (same_squad)
				{
					status_label->set_string_from_string_id(_string_id_online_in_your_party);
				}
				else if (same_session)
				{
					status_label->set_string_from_string_id(_string_id_online_in_your_game);
				}
				else
				{
					status_label->set_string_from_string_id(_string_id_recent_player);
				}
			}

			if (voice_icon != NULL)
			{
				if (!same_session)
				{
					voice_icon->set_visible(false);
				}
				else if (player_is_muted)
				{
					voice_icon->set_visible(true);
					voice_icon->set_current_sprite_frame(_online_menu_icon_muted);
				}
				else if (is_talking)
				{
					voice_icon->set_visible(true);
					voice_icon->set_current_sprite_frame(_online_menu_icon_talking);
				}
				else if (is_voice_disabled)
				{
					voice_icon->set_visible(true);
					voice_icon->set_current_sprite_frame(_online_menu_icon_no_headset);
				}
				else if (voice_enabled)
				{
					voice_icon->set_visible(true);
					voice_icon->set_current_sprite_frame(_online_menu_icon_voice);
				}
				else
				{
					voice_icon->set_visible(false);
				}
			}

			if (squad_bitmap != NULL)
			{
				if (same_squad)
				{
					squad_bitmap->set_visible(true);
					if (party_leader)
					{
						squad_bitmap->set_current_sprite_frame(_online_menu_icon_party_leader);
					}
					else
					{
						squad_bitmap->set_current_sprite_frame(_online_menu_icon_in_party);
					}
				}
				else if (same_session)
				{
					squad_bitmap->set_visible(true);
					squad_bitmap->set_current_sprite_frame(_online_menu_icon_online);
				}
				else
				{
					squad_bitmap->set_visible(false);
				}
			}

			if (invite_widget != NULL)
			{
				if (has_invite)
				{
					invite_widget->set_visible(true);
					invite_widget->set_current_sprite_frame(_online_menu_icon_game_invite);
				}
				else if (friend_request_sent)
				{
					invite_widget->set_visible(true);
					invite_widget->set_current_sprite_frame(_online_menu_icon_request_sent);
				}
				else
				{
					invite_widget->set_visible(false);
				}
			}

			{
				c_player_widget_representation representation;
				if (is_valid_player)
				{
					s_player_appearance appearance;
					player_configuration_cache_fill_appearance_data(&appearance, &recent_entry->configuration);
					representation.set_skill_level(recent_entry->configuration.leaderboard_data.skill_level_overall);
					representation.set_player_appearance(&appearance);
					representation.set_player_name(recent_entry->configuration.player_name);
				}
				else
				{
					representation.set_is_fake_player(true);
				}
				item->update_player_widgets(&representation, 1);
			}
		}
		else
		{
			item->update_player_widgets(NULL, 0);
		}
	}
}

dword c_recent_players_list::get_user_presence_flags_from_friends_data(s_xuid *player_xuid)
{
	match_assert(THIS_FILE, 69, player_xuid);

	dword presence_flags = 0;
	s_data_array *friends_data = online_menu_get_friends_data();

	if (friends_data != NULL)
	{
		c_data_iterator<s_online_menu_friend_datum> iterator;
		iterator.begin(friends_data);

		while (iterator.next())
		{
			s_online_menu_friend_datum *friend_datum = iterator.get_datum();

			if (online_users_are_identical(&friend_datum->xuid, player_xuid, false))
			{
				_XONLINE_FRIEND online_friend;
				s_online_user_presence presence;

				online_menu_friend_datum_to_online_friend(friend_datum, &online_friend);
				online_buddylist_build_presence_for_friend(&online_friend, &presence);
				presence_flags = presence.flags;
				break;
			}
		}
	}

	return presence_flags;
}

void c_recent_players_list::player_selected(s_event_record * const &event_record, long const &datum_index)
{
	if (datum_index != NONE)
	{
		s_recent_player_datum *datum = DATUM_GET(m_list_data, datum_index, s_recent_player_datum);
		s_player_identifier zero_identifier = { 0 };
		/* Original bug: compares the start of the datum, not the identifier in its configuration. */
		bool is_valid_player = csmemcmp(datum, &zero_identifier, sizeof(s_player_identifier)) != 0;

		if (is_valid_player)
		{
			c_screen_widget_setup_parameters setup_parameters;
			s_target_online_player target_player;
			target_player.type = _target_online_player_type_online_user;
			build_online_user_from_recent_player(&target_player.online_user, &datum->configuration);
			user_interface_set_target_player(&target_player, _clan_info_task_clear);
			s_xuid const *target_player_xuid = user_interface_get_target_player_xuid(&target_player);
			if (target_player_xuid != NULL && XUID_VALID(*target_player_xuid))
			{
				setup_parameters.initialize(FLAG(event_record->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_online_player_selected_dialog::load_display_message_or_player_selected_player);
				setup_parameters.load();
			}
			else
			{
				error(_error_silent, "invalid player selected!");
			}
		}
		else
		{
			error(_error_silent, "invalid player selected!");
		}
	}
}

static void build_online_user_from_recent_player(_XONLINE_USER *online_user, s_cached_player_configuration const *player_config)
{
	csmemset(online_user, 0, sizeof(_XONLINE_USER));
#ifdef _XBOX
	csmemcpy(online_user, player_config, sizeof(s_player_identifier));
	wchar_string_to_ascii_string(player_config->player_name, online_user->szGamertag, NUMBEROF(online_user->szGamertag));
	online_user->szGamertag[NUMBEROF(online_user->szGamertag) - 1] = '\0';
#endif
}

s_message_summary const *c_recent_players_list::get_message_summaries(long *count)
{
	c_screen_online_menu_recent_players_list_pane *parent = (c_screen_online_menu_recent_players_list_pane *)get_parent();
	match_assert(THIS_FILE, 398, parent!=NULL);
	match_assert(THIS_FILE, 399, parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 400, parent->get_id()==_screen_online_y_menu_gameshell || parent->get_id()==_screen_online_y_menu_ingame);
	return parent->get_message_summaries(count);
}
