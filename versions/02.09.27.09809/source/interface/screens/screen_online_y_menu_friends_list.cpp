/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_online_y_menu.h"
#include "interface/screens/screen_online_y_menu_friends_list.h"
#include "interface/screens/screen_online_y_menu_player_selected_list.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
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
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_bungienet_user.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/online/voice_xbox.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_online_y_menu_friends_list.cpp"

/* ---------- public code */

c_friends_list::c_friends_list(short controller_mask) :
	c_base_online_list(controller_mask),
	m_list_items(),
	m_last_friend_count(NONE),
	m_player_selected_slot(this, &c_friends_list::player_selected)
{
	connect(&m_item_selected_signal, &m_player_selected_slot);
}

void c_friends_list::initialize(void)
{
	m_list_data = online_menu_get_friends_data();
	m_owns_list_data = false;
	m_last_friend_count = NONE;
	c_list_widget::initialize();
}

void c_friends_list::update(void)
{
	m_list_data = online_menu_get_friends_data();
	if (m_list_data != NULL)
	{
		if (m_last_friend_count != m_list_data->actual_count)
		{
			m_last_friend_count = m_list_data->actual_count;
			reset_list_item_indices();
		}
	}
	else
	{
		m_last_friend_count = NONE;
	}
	c_list_widget::update();
}

c_base_online_list::c_base_online_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_controller_index(k_no_controller)
{
	scenario *global_scenario = global_scenario_try_and_get();
	if (global_scenario != NULL && global_scenario->type != _scenario_type_main_menu)
	{
		texture_cache_enable_game_texture(false);
	}
}

c_base_online_list::~c_base_online_list(void)
{
	texture_cache_enable_game_texture(true);
}

void c_base_online_list::format_player_entry(bool is_friends_list, bool is_placeholder, c_list_item_widget *item, s_online_menu_friend_datum *datum)
{
	if (datum != NULL)
	{
		bool has_headset;
		bool is_clan_invitation_received;
		bool is_squad_leader;
		long unread_count;
		c_text_widget *name_widget;
		c_bitmap_widget *headset_widget;
		bool in_session;
		bool self;
		bool sent_friend_invite;
		bool has_messages;
		c_text_widget *status_control;
		bool no_headset;
		bool friend_is_online;
		c_bitmap_widget *squad_icon_widget;
		bool has_friend_request_received;
		bool show_online_status;
		long session_slot;
		bool player_is_muted;
		long squad_index;
		bool party_invite_received;
		c_bitmap_widget *invite_icon_widget;
		bool headset_connected;

		name_widget = item->try_and_get_nth_text_widget(0);
		status_control = item->try_and_get_nth_text_widget(1);
		invite_icon_widget = item->try_and_get_nth_bitmap_widget(3);
		squad_icon_widget = item->try_and_get_nth_bitmap_widget(5);
		headset_widget = item->try_and_get_nth_bitmap_widget(4);

		bool sent_game_invite;
		bool clan_invitation_outgoing;
		bool in_squad;
		c_static_wchar_string<256> gamertag_string;
		long local_player_index;

		unread_count = 0;
		session_slot = NONE;
		squad_index = NONE;
		local_player_index = NONE;

		if (is_placeholder)
		{
			if (is_friends_list)
			{
				get_parent_screen()->get_string_by_string_id(_string_id_add_friend_by_gamertag, &gamertag_string);
			}
			else
			{
				s_online_clan clan;
				bool has_clan = online_menu_get_clan(&clan);
				if (has_clan)
				{
					get_parent_screen()->get_string_by_string_id(_string_id_add_clanmate_by_gamertag, &gamertag_string);
				}
				else
				{
					get_parent_screen()->get_string_by_string_id(_string_id_clan_create, &gamertag_string);
				}
			}

			friend_is_online = false;
			has_headset = false;
			has_friend_request_received = false;
			sent_friend_invite = false;
			party_invite_received = false;
			sent_game_invite = false;
			has_messages = false;
			is_clan_invitation_received = false;
			clan_invitation_outgoing = false;
			in_session = false;
			headset_connected = false;
			no_headset = false;
			player_is_muted = false;
			in_squad = false;
			is_squad_leader = false;
			show_online_status = false;
			self = false;
		}
		else
		{
			unsigned long flags = datum->presence_flags;
			e_controller_index controller = get_first_responding_controller();
			_XONLINE_USER xbox_live_user;
			long summary_count;
			user_interface_controller_get_xbox_live_account(controller, &xbox_live_user);
			self = online_users_are_identical(&datum->xuid, online_user_get_xuid(&xbox_live_user), false);
			if (!self)
			{
				s_message_summary const *summaries = get_message_summaries(&summary_count);
				for (long summary_index = 0; summary_index < summary_count; summary_index++)
				{
					s_xuid const *message_xuid = online_user_compact_get_xuid(&summaries[summary_index].sender);
					bool const check_guest_index = false;
					if (online_users_are_identical(&datum->xuid, message_xuid, check_guest_index))
					{
						if ((is_friends_list && !online_message_is_clan_recruit(&summaries[summary_index])) ||
							(!is_friends_list && !online_message_is_friend_invite(&summaries[summary_index])))
						{
							SET_FLAG(flags, _online_presence_received_message_bit, true);
							unread_count++;
						}
					}
				}
			}

			gamertag_string.set(datum->display_name);

			has_friend_request_received = TEST_FLAG(flags, _online_presence_received_friend_request_bit);
			sent_friend_invite = TEST_FLAG(flags, _online_presence_sent_friend_request_bit);
			is_clan_invitation_received = TEST_FLAG(flags, _online_presence_received_clan_request_bit);
			clan_invitation_outgoing = TEST_FLAG(flags, _online_presence_sent_clan_request_bit);

			in_session = user_interface_networking_player_in_current_session((s_player_identifier const *)&datum->xuid);
			session_slot = in_session ? user_interface_network_player_get_player_index((s_player_identifier const *)&datum->xuid) : NONE;
			local_player_index = voice_get_controller_player_index(m_controller_index);
			headset_connected = (session_slot != NONE) ? voice_player_has_voice_device(session_slot) : false;
			no_headset = !headset_connected || (session_slot != NONE ? voice_player_has_voice_disabled(session_slot) : false);
			player_is_muted = (session_slot != NONE && local_player_index != NONE) ? voice_get_mute(local_player_index, session_slot) : false;

			in_squad = user_interface_squad_exists() && user_interface_network_player_is_in_squad((s_player_identifier const *)&datum->xuid);
			squad_index = in_squad ? user_interface_squad_get_player_index((s_player_identifier const *)&datum->xuid) : NONE;
			is_squad_leader = (squad_index != NONE && in_squad && user_interface_squad_is_player_leader(squad_index));

			show_online_status = is_friends_list ? (!sent_friend_invite && !has_friend_request_received) : (!clan_invitation_outgoing && !is_clan_invitation_received);

			friend_is_online = show_online_status && TEST_FLAG(flags, _online_presence_online_bit);
			has_headset = friend_is_online && TEST_FLAG(flags, _online_presence_voice_bit);
			party_invite_received = friend_is_online && TEST_FLAG(flags, _online_presence_received_game_invite_bit);
			has_messages = show_online_status && TEST_FLAG(flags, _online_presence_received_message_bit);
			sent_game_invite = show_online_status && TEST_FLAG(flags, _online_presence_sent_game_invite_bit);
		}

		if (name_widget != NULL)
		{
			name_widget->set_string(gamertag_string);
		}

		if (status_control != NULL)
		{
			bool use_string_id = true;
			c_static_wchar_string<256> status_string;
			string_id status_id;

			status_control->set_visible(!is_placeholder && !self);

			if (has_friend_request_received && is_friends_list)
			{
				status_id = _string_id_friend_invite_received;
			}
			else if (is_clan_invitation_received && !is_friends_list)
			{
				status_id = _string_id_clan_invite_received;
			}
			else if (party_invite_received && unread_count > 0)
			{
				_XONLINE_FRIEND online_friend;
				online_menu_friend_datum_to_online_friend(datum, &online_friend);
				if (online_buddylist_friend_playing_same_title(&online_friend))
				{
					status_id = _string_id_party_invite_received;
				}
				else
				{
					status_id = _string_id_cross_game_invite_received;
				}
			}
			else if (clan_invitation_outgoing && !is_friends_list)
			{
				status_id = _string_id_clan_invite_sent;
			}
			else if (sent_friend_invite && is_friends_list)
			{
				status_id = _string_id_friend_invite_sent;
			}
			else if (friend_is_online)
			{
				c_static_wchar_string<256> game_name;
				c_static_wchar_string<256> temp_string;
				_XONLINE_FRIEND online_friend;
				s_halo_state_data halo_state_data;

				online_menu_friend_datum_to_online_friend(datum, &online_friend);
				online_buddylist_get_friend_current_title_name(&online_friend, (wchar_t *)game_name.get_string(), 256);
				bool playing_mgs = online_friend_is_playing_mgs_title(&online_friend, &halo_state_data);

				if (online_presence_title_id_is_same(online_friend.dwTitleID) && playing_mgs)
				{
					byte null_session_id[sizeof(s_transport_secure_identifier)] = { 0 };
					bool has_valid_session = (csmemcmp(&online_friend.sessionID, null_session_id, sizeof(null_session_id)) != 0);
					bool is_joinable = has_valid_session && ((datum->presence_flags & FLAG(_online_presence_joinable_bit)) != 0) && !in_squad;
					use_string_id = false;

					if (is_squad_leader)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_your_party_leader, &status_string);
					}
					else if (in_squad)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_in_your_party, &status_string);
					}
					else if (in_session)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_in_your_game, &status_string);
					}
					else if (halo_state_data.player_state == _mgs_player_state_in_menu)
					{
						if (halo_state_data.party_state != _party_state_not_in_party)
						{
							get_parent_screen()->get_string_by_string_id(_string_id_online_in_a_party, &status_string);
							switch (halo_state_data.party_state)
							{
							case _party_state_in_closed_party:
								get_parent_screen()->get_string_by_string_id(_string_id_online_closed, &temp_string);
								status_string.append(temp_string);
								break;
							case _party_state_in_invite_only_party:
								get_parent_screen()->get_string_by_string_id(_string_id_online_invite_only, &temp_string);
								status_string.append(temp_string);
								break;
							default:
								if (is_joinable)
								{
									get_parent_screen()->get_string_by_string_id(_string_id_online_joinable, &temp_string);
									status_string.append(temp_string);
								}
								else
								{
									get_parent_screen()->get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
									status_string.append(temp_string);
								}
								break;
							}
						}
						else
						{
							get_parent_screen()->get_string_by_string_id(_string_id_online_in_menu, &status_string);
							get_parent_screen()->get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
							status_string.append(temp_string);
						}
					}
					else if (halo_state_data.player_state == _mgs_player_state_solo_game)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_playing_campaign, &status_string);
						get_parent_screen()->get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
						status_string.append(temp_string);
					}
					else if (halo_state_data.game_state == _game_state_in_arranged_game)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_playing_party_game, &status_string);
						switch (halo_state_data.party_state)
						{
						case _party_state_in_closed_party:
							get_parent_screen()->get_string_by_string_id(_string_id_online_closed, &temp_string);
							status_string.append(temp_string);
							break;
						case _party_state_in_invite_only_party:
							get_parent_screen()->get_string_by_string_id(_string_id_online_invite_only, &temp_string);
							status_string.append(temp_string);
							break;
						default:
							if (is_joinable)
							{
								get_parent_screen()->get_string_by_string_id(_string_id_online_joinable, &temp_string);
								status_string.append(temp_string);
							}
							else
							{
								get_parent_screen()->get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
								status_string.append(temp_string);
							}
							break;
						}
					}
					else if (halo_state_data.game_state == _game_state_in_ranked_game || halo_state_data.game_state == _game_state_in_unranked_game)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_in_matchmaking, &status_string);
						get_parent_screen()->get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
						status_string.append(temp_string);
					}
					else
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_generic, &status_string);
					}
				}
				else if (playing_mgs && game_name.length() > 0)
				{
					use_string_id = false;
					get_parent_screen()->get_string_by_string_id(_string_id_online_in_other_game, &temp_string);
					status_string.print(temp_string.get_string(), game_name.get_string());

					switch (halo_state_data.player_state)
					{
					case _mgs_player_state_in_menu:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_in_menu, &temp_string);
						status_string.append(temp_string);
						break;
					case _mgs_player_state_downloading:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_downloading, &temp_string);
						status_string.append(temp_string);
						break;
					case _mgs_player_state_replay:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_replay, &temp_string);
						status_string.append(temp_string);
						break;
					case _mgs_player_state_searching_for_games:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_searching_for_games, &temp_string);
						status_string.append(temp_string);
						break;
					case _mgs_player_state_solo_game:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_solo_game, &temp_string);
						status_string.append(temp_string);
						break;
					case _mgs_player_state_multiplayer_game:
						get_parent_screen()->get_string_by_string_id(_string_id_online_mgs_multiplayer_game, &temp_string);
						status_string.append(temp_string);
						break;
					}
				}
				else if (game_name.length() > 0)
				{
					bool is_playing = TEST_FLAG(datum->presence_flags, _online_presence_playing_bit);
					use_string_id = false;
					if (is_playing)
					{
						get_parent_screen()->get_string_by_string_id(_string_id_playing_in_other_game, &temp_string);
						status_string.print(temp_string.get_string(), game_name.get_string());
					}
					else
					{
						get_parent_screen()->get_string_by_string_id(_string_id_online_in_other_game, &temp_string);
						status_string.print(temp_string.get_string(), game_name.get_string());
					}
				}
				else
				{
					status_id = _string_id_online_generic;
				}
			}
			else
			{
				status_id = _string_id_offline;
			}

			if (use_string_id)
			{
				status_control->set_string_from_string_id(status_id);
			}
			else
			{
				status_control->set_string(status_string);
			}
		}

		if (invite_icon_widget != NULL)
		{
			if (self)
			{
				invite_icon_widget->set_visible(false);
			}
			else if (unread_count >= 10)
			{
				invite_icon_widget->set_visible(true);
				if (party_invite_received)
				{
					invite_icon_widget->set_current_sprite_frame(_online_menu_icon_many_game_invites);
				}
				else
				{
					invite_icon_widget->set_current_sprite_frame(_online_menu_icon_many_messages);
				}
			}
			else if (unread_count > 1)
			{
				invite_icon_widget->set_visible(true);
				if (party_invite_received)
				{
					invite_icon_widget->set_current_sprite_frame((short)(unread_count + (_online_menu_icon_two_game_invites - 2)));
				}
				else
				{
					invite_icon_widget->set_current_sprite_frame((short)(unread_count + (_online_menu_icon_two_messages - 2)));
				}
			}
			else if (is_clan_invitation_received && !is_friends_list)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_request_received);
			}
			else if (has_friend_request_received && is_friends_list)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_request_received);
			}
			else if (party_invite_received && unread_count > 0)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_game_invite);
			}
			else if (has_messages)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_message);
			}
			else if (clan_invitation_outgoing && !is_friends_list)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_request_sent);
			}
			else if (sent_friend_invite && is_friends_list)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_request_sent);
			}
			else if (sent_game_invite)
			{
				invite_icon_widget->set_visible(true);
				invite_icon_widget->set_current_sprite_frame(_online_menu_icon_game_invite_sent);
			}
			else
			{
				invite_icon_widget->set_visible(false);
			}
		}

		if (squad_icon_widget != NULL)
		{
			if (friend_is_online)
			{
				squad_icon_widget->set_visible(true);
				if (is_squad_leader)
				{
					squad_icon_widget->set_current_sprite_frame(_online_menu_icon_party_leader);
				}
				else if (in_squad)
				{
					squad_icon_widget->set_current_sprite_frame(_online_menu_icon_in_party);
				}
				else
				{
					squad_icon_widget->set_current_sprite_frame(_online_menu_icon_online);
				}
			}
			else
			{
				squad_icon_widget->set_visible(false);
			}
		}

		if (headset_widget != NULL)
		{
			if (in_session)
			{
				if (player_is_muted)
				{
					headset_widget->set_visible(true);
					headset_widget->set_current_sprite_frame(_online_menu_icon_muted);
				}
				else if (no_headset)
				{
					headset_widget->set_visible(true);
					headset_widget->set_current_sprite_frame(_online_menu_icon_no_headset);
				}
				else if (headset_connected)
				{
					headset_widget->set_visible(true);
					headset_widget->set_current_sprite_frame(_online_menu_icon_voice);
				}
				else
				{
					headset_widget->set_visible(false);
				}
			}
			else if (has_headset)
			{
				headset_widget->set_visible(true);
				headset_widget->set_current_sprite_frame(_online_menu_icon_voice);
			}
			else
			{
				headset_widget->set_visible(false);
			}
		}

#ifdef _XBOX
		{
			c_player_widget_representation representation;
			s_cached_player_configuration cached_player_data;
			s_player_appearance player_appearance;

			player_configuration_cache_get_player_data((s_player_identifier const *)&datum->xuid, &cached_player_data);
			player_configuration_cache_fill_appearance_data(&player_appearance, &cached_player_data);

			long skill_level = is_placeholder ? NONE : cached_player_data.leaderboard_data.skill_level_overall;
			representation.set_skill_level(skill_level);
			representation.set_player_appearance(&player_appearance);
			representation.set_player_name(NULL);

			item->update_player_widgets(&representation, 1);
		}
#endif
	}
}

void c_friends_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	c_screen_online_menu_expanded *expanded = (c_screen_online_menu_expanded *)get_parent()->get_parent()->get_parent();
	if (expanded->friends_list_pane_is_active())
	{
		long datum_index = online_connection_established() ? item->get_data_index() : NONE;
		s_online_menu_friend_datum *online_friend;
		if (m_list_data != NULL)
		{
			online_friend = (s_online_menu_friend_datum *)datum_try_and_get(m_list_data, datum_index);
		}
		else
		{
			online_friend = NULL;
		}
		match_assert(THIS_FILE, 658, item!=NULL);

		if (online_friend != NULL)
		{
			bool is_placeholder = (online_friend->xuid.userid == 0);
			format_player_entry(true, is_placeholder, item, online_friend);
		}
		else
		{
			item->update_player_widgets(NULL, 0);
		}
	}
}

void c_friends_list::player_selected(s_event_record * const &event_record, long const &datum_index)
{
	s_online_menu_friend_datum *friend_datum;
	if (m_list_data != NULL)
	{
		friend_datum = (s_online_menu_friend_datum *)datum_try_and_get(m_list_data, datum_index);
	}
	else
	{
		friend_datum = NULL;
	}
	if (friend_datum != NULL)
	{
		bool is_placeholder = (friend_datum->xuid.userid == 0);
		if (is_placeholder)
		{
			user_interface_set_target_player(NULL, _clan_info_task_clear);
			m_gamertag_buffer[0] = 0;
			virtual_keyboard_invoke(event_record->controller, _context_invite_friend_by_gamertag, m_gamertag_buffer, XONLINE_GAMERTAG_SIZE);
		}
		else
		{
			c_screen_widget_setup_parameters setup_parameters;
			s_target_online_player target_player;
			target_player.type = _target_online_player_type_online_friend;
			online_menu_friend_datum_to_online_friend(friend_datum, &target_player.online_friend);
			user_interface_set_target_player(&target_player, _clan_info_task_clear);
			setup_parameters.initialize(FLAG(event_record->controller), _user_interface_channel_gameshell_dialog, _console_window, c_screen_online_player_selected_dialog::load_display_message_or_player_selected_friend);
			setup_parameters.load();
		}
	}
}

s_message_summary const *c_friends_list::get_message_summaries(long *count)
{
	c_screen_online_menu_friends_list_pane *parent = (c_screen_online_menu_friends_list_pane *)get_parent();
	match_assert(THIS_FILE, 736, parent!=NULL);
	match_assert(THIS_FILE, 737, parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 738, parent->get_id()==_screen_online_y_menu_gameshell || parent->get_id()==_screen_online_y_menu_ingame);
	return parent->get_message_summaries(count);
}
