/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/screen_delegate_squad_leader.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/network_constants.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_delegate_squad_leader.cpp"

/* ---------- types */

struct s_potential_squad_leader_datum : s_datum_header
{
	long player_index;
};

/* ---------- public code */

c_squad_leader_player_list::c_squad_leader_player_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_join_target_online_friend_squad_upon_delegation(false),
	m_item_selected_slot(this, &c_squad_leader_player_list::player_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"potential squad leader player list",
		k_network_maximum_players_per_session,
		sizeof(s_potential_squad_leader_datum),
		THIS_FILE,
		30);
	match_assert(THIS_FILE, 31, m_list_data!=NULL);
	data_make_valid(m_list_data);

	connect(&m_item_selected_signal, &m_item_selected_slot);
	populate_player_list_contents();
}

void c_squad_leader_player_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 46, item!=NULL);

	c_text_widget *text_widget = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);

	if (text_widget != NULL)
	{
		long datum_index = item->get_data_index();

		if (datum_index != NONE)
		{
			s_potential_squad_leader_datum *datum = DATUM_GET(m_list_data, datum_index, s_potential_squad_leader_datum);

			if (user_interface_squad_is_player_valid(datum->player_index))
			{
				s_player_configuration const *player_data = user_interface_squad_get_player_data(datum->player_index);
				text_widget->set_string(player_data->name);
			}
			else
			{
				text_widget->set_string(L"");
			}
		}
	}
}

void c_squad_leader_player_list::populate_player_list_contents()
{
	long valid_players[k_network_maximum_players_per_session];
	long valid_player_count = 0;

	for (long player_index = valid_player_count; player_index < k_network_maximum_players_per_session; player_index++)
	{
		if (user_interface_squad_is_player_valid(player_index) &&
			!user_interface_squad_is_local_player(player_index))
		{
			valid_players[valid_player_count++] = player_index;
		}
	}

	while (--valid_player_count >= 0)
	{
		long data_index = datum_new(m_list_data);
		s_potential_squad_leader_datum *datum = DATUM_GET(m_list_data, data_index, s_potential_squad_leader_datum);
		datum->player_index = valid_players[valid_player_count];
	}
}

void c_squad_leader_player_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	s_potential_squad_leader_datum *datum = (s_potential_squad_leader_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL &&
		user_interface_squad_is_player_valid(datum->player_index) &&
		(user_interface_squad_delegate_leadership(datum->player_index) ||
		 (m_join_target_online_friend_squad_upon_delegation && user_interface_squad_delegate_leadership(NONE))))
	{
		if (user_interface_squad_in_or_after_countdown())
		{
			user_interface_squad_stop_countdown_timer(event->controller, get_initial_countdown_timer());
		}
	}
	else
	{
		console_printf("failed to delegate squad leader");
	}

	if (m_join_target_online_friend_squad_upon_delegation)
	{
		s_target_online_player target_player;
		user_interface_get_target_player(&target_player);
		match_assert(THIS_FILE, 136, target_player.type==_target_online_player_type_online_friend);
		user_interface_initiate_join_to_online_friend_game_session(
			&target_player.online_friend,
			event->controller,
			_join_friend_game_session_state_join_after_delegating);
	}

	get_parent_screen()->transition_out();
}

c_screen_widget *c_screen_squad_leader_player_select::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_squad_leader_player_select *screen = UI_NEW(THIS_FILE, 154)
		c_screen_squad_leader_player_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 155, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_squad_leader_player_select::c_screen_squad_leader_player_select(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_squad_leader_player_select, channel, window_index, controller_mask),
	m_player_list(controller_mask)
{
}

inline c_screen_widget *(*c_screen_squad_leader_player_select::get_load_function())(c_screen_widget_setup_parameters *)
{
	return &c_screen_squad_leader_player_select::load;
}

void c_screen_squad_leader_player_select::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map =
	{
		NULL,
		1,
		{
			{ 0, NULL, &m_player_list, 0 },
		},
	};
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
}
