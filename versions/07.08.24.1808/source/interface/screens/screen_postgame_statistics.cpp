/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "achievements/achievement_events.h"
#include "achievements/achievement_manager.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_widget_tab_view.h"
#include "main/console.h"
#include "main/licensing.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_cheater.h"
#include "networking/online/voice_xbox.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/xlive_interface.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_postgame_statistics.cpp"

enum
{
	k_maximum_postgame_players = 16,
	k_maximum_postgame_teams = 16,
	k_number_of_displayable_medals = 24,
	k_maximum_displayed_medals = 8,
	k_postgame_button_key_count = 4
};

/* ---------- types */

struct s_postgame_statistics_entry
{
	c_static_wchar_string<32> name;
	c_static_wchar_string<16> score_string;
	long kills;
	long deaths;
	long assists;
	long suicides;
	short standing;
	short team_index;
	bool observer;
	long skill_level;
	long medals_count;
	unsigned long medals_flags;
	long shots_fired;
	long shots_hit;
	long headshots;
	long pvp_kills[k_maximum_postgame_players];
	s_player_appearance appearance;
	c_static_wchar_string<16> place_string;
	s_player_identifier identifier;
	long game_type_stat0;
	long game_type_stat1;
};

struct s_postgame_statistics_team_entry
{
	c_static_wchar_string<32> name;
	c_static_wchar_string<16> score_string;
	short standing;
	short team_index;
	c_static_wchar_string<16> place_string;
};

/* for networking/panorama/xlive_interface.h */
extern "C"
{
	unsigned long __stdcall XUserGetXUID(unsigned long user_index, t_xuid *xuid);
	unsigned long __stdcall XShowGamerCardUI(unsigned long user_index, t_xuid xuid);
}

/* what a dedicated server keeps of a game; the name is ours */
struct s_dedicated_server_postgame_statistics
{
	e_map_id map_id;
	e_game_engine_type game_type;
	wchar_t game_variant_name[32];
	long team_count;
	s_postgame_statistics_team_entry teams[k_maximum_postgame_teams];
	long player_count;
	s_postgame_statistics_entry players[k_maximum_postgame_players];
};

/* ---------- prototypes */

static bool party_member_leave_pcr_callback(e_controller_index controller_index);

/* ---------- globals */

static e_game_engine_type g_postgame_game_type;
static long g_postgame_player_count = 0;
static long g_postgame_team_count = 0;
static s_postgame_statistics_entry g_postgame_players[k_maximum_postgame_players];
static s_postgame_statistics_team_entry g_postgame_teams[k_maximum_postgame_teams];
static s_dedicated_server_postgame_statistics g_dedicated_server_postgame_statistics;

/* ---------- code */

void user_interface_clear_multiplayer_game_statistics(void)
{
	g_postgame_player_count = 0;
	g_postgame_team_count = 0;
}

void user_interface_store_multiplayer_game_statistics_for_postgame_display(void)
{
	long sorted_players[k_maximum_postgame_players];
	long total_players;
	long sorted_teams[k_maximum_postgame_teams];
	long number_of_teams;
	bool got_spree_medal;
	bool has_multikill_medal;
	long medals_received;
	bool is_team_game;

	match_assert(THIS_FILE, 70, game_results_get_game_finalized());

	if (game_engine_running())
	{
		is_team_game = game_engine_has_teams();

		csmemset(g_postgame_players, 0, sizeof(g_postgame_players));
		csmemset(g_postgame_teams, 0, sizeof(g_postgame_teams));

		game_results_get_final_sorted_players_and_teams(sorted_players, &total_players, sorted_teams, &number_of_teams);

		g_postgame_player_count = total_players;
		g_postgame_team_count = number_of_teams;
		g_postgame_game_type = game_results_get_game_type();

		if (is_team_game)
		{
			for (long team_entry_index = 0; team_entry_index < number_of_teams; team_entry_index++)
			{
				long team_index = sorted_teams[team_entry_index];
				c_static_wchar_string<512> team_name;
				c_static_wchar_string<512> score_text;
				c_static_wchar_string<512> place_text;

				game_engine_get_team_name(team_index, &team_name);
				g_postgame_teams[team_entry_index].name.set(team_name);

				game_engine_get_score_string(game_results_get_final_team_score(team_index), &score_text);
				g_postgame_teams[team_entry_index].score_string.set(score_text);

				g_postgame_teams[team_entry_index].standing = (short)game_results_get_final_team_standing(team_index);
				g_postgame_teams[team_entry_index].team_index = (short)team_index;

				game_engine_get_place_string(g_postgame_teams[team_entry_index].standing, &place_text);
				g_postgame_teams[team_entry_index].place_string.set(place_text);
			}
		}

		for (long player_entry_index = 0; player_entry_index < g_postgame_player_count; player_entry_index++)
		{
			long player_index = sorted_players[player_entry_index];
			c_static_wchar_string<512> score_text;
			c_static_wchar_string<512> place_text;

			for (long opponent_player_entry_index = 0; opponent_player_entry_index < g_postgame_player_count; opponent_player_entry_index++)
			{
				long opponent_index = sorted_players[opponent_player_entry_index];
				long kills_against = game_results_get_final_player_vs_player_statistic(player_index, opponent_index, _game_results_player_vs_player_statistic_kills);
				g_postgame_players[player_entry_index].pvp_kills[opponent_player_entry_index] = kills_against;
			}

			got_spree_medal = false;
			has_multikill_medal = false;
			g_postgame_players[player_entry_index].medals_count = 0;
			g_postgame_players[player_entry_index].medals_flags = 0;
			medals_received = 0;

			for (long medal_bit = k_game_results_medal_count - 1; medal_bit >= 0; medal_bit--)
			{
				bool add_medal = true;
				long medal_count = game_results_get_final_medal_statistic(player_index, (e_game_results_medal)medal_bit);

				if (medal_count > 0)
				{
					if (medal_bit <= _game_results_medal_25_kills_in_a_row && medal_bit >= _game_results_medal_5_kills_in_a_row)
					{
						if (got_spree_medal)
						{
							add_medal = false;
						}
						else
						{
							got_spree_medal = true;
						}
					}
					else if (medal_bit <= _game_results_medal_multiple_kill_7_or_more && medal_bit >= _game_results_medal_multiple_kill_2)
					{
						if (has_multikill_medal)
						{
							add_medal = false;
						}
						else
						{
							has_multikill_medal = true;
						}
					}

					if (add_medal)
					{
						medals_received++;
						SET_FLAG(g_postgame_players[player_entry_index].medals_flags, medal_bit, true);
					}
					g_postgame_players[player_entry_index].medals_count += medal_count;
				}
			}

			error(_error_silent, "achievements: postgame_statistics: game_has_teams: %d, medals received: %d", is_team_game, medals_received);

			if (!is_team_game)
			{
				player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_index);
				if (player != NULL)
				{
					t_xuid xuid;
					XUserGetXUID(0, &xuid);
					if (csmemcmp(&player->player_identifier, &xuid, sizeof(xuid)) == 0)
					{
						s_achievement_event_medals_received event(medals_received);
						achievement_manager::get()->handle_event(&event);
					}
				}
			}

			g_postgame_players[player_entry_index].name.set(game_results_get_final_player_name(player_index));

			game_engine_get_score_string(game_results_get_final_player_score(player_index), &score_text);
			g_postgame_players[player_entry_index].score_string.set(score_text);

			g_postgame_players[player_entry_index].kills = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_kills);
			g_postgame_players[player_entry_index].deaths = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_deaths);
			g_postgame_players[player_entry_index].assists = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_assists);
			g_postgame_players[player_entry_index].suicides = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_suicides);
			g_postgame_players[player_entry_index].standing = (short)game_results_get_final_player_standing(player_index);
			g_postgame_players[player_entry_index].team_index = (short)(is_team_game ? game_results_get_final_player_team_index(player_index) : NONE);
			g_postgame_players[player_entry_index].observer = (game_results_get_final_player_team_index(player_index) == NONE);
			g_postgame_players[player_entry_index].skill_level = NONE;

			game_results_get_final_player_appearance(player_index, &g_postgame_players[player_entry_index].appearance);
			game_engine_get_place_string(g_postgame_players[player_entry_index].standing, &place_text);
			g_postgame_players[player_entry_index].place_string.set(place_text);

			g_postgame_players[player_entry_index].identifier = *game_results_get_final_player_identifier(player_index);

			if (g_postgame_game_type == _game_engine_type_slayer)
			{
				long lives = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_deaths) + 1;
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_seconds_alive) / ((lives > 1) ? lives : 1);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_most_kills_in_a_row);
			}
			else if (g_postgame_game_type == _game_engine_type_ctf)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_ctf_flag_carrier_kills);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_ctf_flag_grabs);
			}
			else if (g_postgame_game_type == _game_engine_type_oddball)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_oddball_ball_carrier_kills);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_oddball_kills_as_carrier);
			}
			else if (g_postgame_game_type == _game_engine_type_king)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_king_kills_to_hill);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_king_kills_from_hill);
			}
			else if (g_postgame_game_type == _game_engine_type_juggernaut)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_juggernaut_kills);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_juggernaut_kills_as_juggernaut);
			}
			else if (g_postgame_game_type == _game_engine_type_territories)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_territories_taken);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_territories_lost);
			}
			else if (g_postgame_game_type == _game_engine_type_assault)
			{
				g_postgame_players[player_entry_index].game_type_stat0 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_ctf_bomb_grabs);
				g_postgame_players[player_entry_index].game_type_stat1 = game_results_get_final_statistic(player_index, NONE, _game_results_statistic_ctf_bomb_carrier_kills);
			}

			g_postgame_players[player_entry_index].shots_fired = 0;
			g_postgame_players[player_entry_index].shots_hit = 0;
			g_postgame_players[player_entry_index].headshots = 0;

			for (long this_damage_type = _game_results_tracked_damage_magnum_pistol; this_damage_type < _game_results_tracked_damage_tank; this_damage_type++)
			{
				g_postgame_players[player_entry_index].shots_fired += game_results_get_final_damage_statistic(player_index, _game_results_damage_statistic_shots_fired, (e_game_results_tracked_damage_type)this_damage_type);
				g_postgame_players[player_entry_index].shots_hit += game_results_get_final_damage_statistic(player_index, _game_results_damage_statistic_shots_hit, (e_game_results_tracked_damage_type)this_damage_type);
				g_postgame_players[player_entry_index].headshots += game_results_get_final_damage_statistic(player_index, _game_results_damage_statistic_headshots, (e_game_results_tracked_damage_type)this_damage_type);
			}
		}

		if (game_is_dedicated())
		{
			g_dedicated_server_postgame_statistics.map_id = game_results_get_map_id();
			g_dedicated_server_postgame_statistics.game_type = game_results_get_game_type();
			game_results_get_game_variant_name(g_dedicated_server_postgame_statistics.game_variant_name, NUMBEROF(g_dedicated_server_postgame_statistics.game_variant_name));
			g_dedicated_server_postgame_statistics.team_count = g_postgame_team_count;
			csmemcpy(g_dedicated_server_postgame_statistics.teams, g_postgame_teams, sizeof(g_postgame_teams));
			g_dedicated_server_postgame_statistics.player_count = g_postgame_player_count;
			csmemcpy(g_dedicated_server_postgame_statistics.players, g_postgame_players, sizeof(g_postgame_players));
		}
	}
}

void user_interface_get_dedicated_server_postgame_statistics(s_dedicated_server_postgame_statistics *statistics)
{
	csmemcpy(statistics, &g_dedicated_server_postgame_statistics, sizeof(g_dedicated_server_postgame_statistics));
}

bool user_interface_get_multiplayer_postgame_statistics_valid(void)
{
	return g_postgame_player_count > 0;
}

c_screen_pcr::c_screen_pcr(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(screen_id, channel, window_index, controller_mask),
	m_tab_view(controller_mask),
	m_team_stats_pane(screen_id, channel, window_index, controller_mask),
	m_player_stats_pane(screen_id, channel, window_index, controller_mask),
	m_kill_stats_pane(screen_id, channel, window_index, controller_mask),
	m_player_vs_player_pane(screen_id, channel, window_index, controller_mask),
	m_medals_pane(screen_id, channel, window_index, controller_mask),
	m_damage_stats_pane(screen_id, channel, window_index, controller_mask),
	m_is_pre_game_version(false),
	m_start_time(0)
{
	m_automation_delay = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 312, 0, 15000);
	m_is_pre_game_version = (screen_id == _screen_pregame_statistics);
}

c_screen_widget *c_screen_pcr::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_pcr *screen = UI_NEW(THIS_FILE, 322) c_screen_pcr(
		_screen_postgame_statistics,
		parameters->m_channel,
		parameters->m_window_index,
		parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
	}
	return screen;
}

c_screen_widget *c_screen_pcr::load_for_pregame(c_screen_widget_setup_parameters *parameters)
{
	c_screen_pcr *screen = UI_NEW(THIS_FILE, 336) c_screen_pcr(
		_screen_pregame_statistics,
		parameters->m_channel,
		parameters->m_window_index,
		parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
	}
	return screen;
}

void c_screen_pcr::pre_initialize()
{
	c_screen_widget::pre_initialize();
	m_team_stats_pane.pre_initialize();
	m_player_stats_pane.pre_initialize();
	m_kill_stats_pane.pre_initialize();
	m_player_vs_player_pane.pre_initialize();
	m_medals_pane.pre_initialize();
	m_damage_stats_pane.pre_initialize();
}

void c_screen_pcr::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map =
	{
		&m_tab_view,
		6,
		{
			{ 0, NULL, m_team_stats_pane.get_team_stats_list(), 0 },
			{ 0, NULL, m_player_stats_pane.get_player_stats_list(), 0 },
			{ 0, NULL, m_kill_stats_pane.get_kill_stats_list(), 0 },
			{ 0, NULL, m_player_vs_player_pane.get_player_vs_player_list(), 0 },
			{ 0, NULL, m_medals_pane.get_medals_list(), 0 },
			{ 0, NULL, m_damage_stats_pane.get_damage_stats_list(), 0 }
		}
	};

	m_tab_view.add_child_widget(&m_team_stats_pane);
	m_tab_view.add_child_widget(&m_player_stats_pane);
	m_tab_view.add_child_widget(&m_kill_stats_pane);
	m_tab_view.add_child_widget(&m_player_vs_player_pane);
	m_tab_view.add_child_widget(&m_medals_pane);
	m_tab_view.add_child_widget(&m_damage_stats_pane);

	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();

	m_team_stats_pane.initialize(NULL);
	m_player_stats_pane.initialize(NULL);
	m_kill_stats_pane.initialize(NULL);
	m_player_vs_player_pane.initialize(NULL);
	m_medals_pane.initialize(NULL);
	m_damage_stats_pane.initialize(NULL);

	m_start_time = network_time_get();

	if (m_team_stats_pane.get_parent() != NULL)
	{
		if (g_postgame_team_count > 0)
		{
			m_team_stats_pane.transfer_focus_to_child(m_team_stats_pane.get_team_stats_list());
			m_tab_view.set_active_tab(&m_team_stats_pane);
		}
		else
		{
			m_player_stats_pane.transfer_focus_to_child(m_player_stats_pane.get_player_stats_list());
			m_tab_view.set_active_tab(&m_player_stats_pane);
			m_team_stats_pane.set_visible(false);
		}
	}
	else
	{
		transition_out();
	}
}

#pragma optimize("", off)
void c_screen_pcr::post_initialize()
{
	c_screen_widget::post_initialize();
	set_tab_widgets(try_and_get_nth_bitmap_widget(1), try_and_get_nth_bitmap_widget(2));
	licensing_update();
	m_team_stats_pane.post_initialize();
	m_player_stats_pane.post_initialize();
	m_kill_stats_pane.post_initialize();
	m_player_vs_player_pane.post_initialize();
	if (licensing_get(_licsec_unlicensed))
	{
		online_cheater_caught(1, 0);
	}
	m_medals_pane.post_initialize();
	m_damage_stats_pane.post_initialize();
}
#pragma optimize("", on)

void c_screen_pcr::update()
{
	c_screen_widget *active_tab = m_tab_view.get_active_tab();

	if (active_tab != NULL)
	{
		bool party_member = !user_interface_squad_is_leader() && !is_pre_game_version();
		long button_key = 2;
		c_text_widget *no_statistics_text = NULL;
		string_id button_strings[k_postgame_button_key_count] =
		{
			_string_id_a_select_player_b_leave_party,
			_string_id_a_select_player_b_done,
			_string_id_b_leave_party,
			_string_id_b_done
		};

		if (m_tab_view.screen_is_active_tab(&m_team_stats_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_team_stats_pane.try_and_get_nth_text_widget(4);
		}
		else if (m_tab_view.screen_is_active_tab(&m_player_stats_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_player_stats_pane.try_and_get_nth_text_widget(6);
		}
		else if (m_tab_view.screen_is_active_tab(&m_kill_stats_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_kill_stats_pane.try_and_get_nth_text_widget(6);
		}
		else if (m_tab_view.screen_is_active_tab(&m_player_vs_player_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_player_vs_player_pane.try_and_get_nth_text_widget(4);
		}
		else if (m_tab_view.screen_is_active_tab(&m_medals_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_medals_pane.try_and_get_nth_text_widget(4);
		}
		else if (m_tab_view.screen_is_active_tab(&m_damage_stats_pane))
		{
			button_key = party_member ? 2 : 3;
			no_statistics_text = m_damage_stats_pane.try_and_get_nth_text_widget(6);
		}

		if ((!online_connection_established() || user_interface_is_active_mode_coop() || user_interface_is_active_mode_splitscreen()) && button_key < 2)
		{
			button_key += 2;
		}

		match_assert(THIS_FILE, 565, button_key>=0 && button_key<NUMBEROF(button_strings));
		m_button_key_text.set_string_from_string_id(button_strings[button_key]);

		if (user_interface_squad_session_class_is_xbox_live())
		{
			c_static_wchar_string<512> button_key_string;

			if (!m_tab_view.screen_is_active_tab(&m_team_stats_pane))
			{
				button_key_string.clear();
				get_string_by_string_id(_string_id_x_display_gamercard, &button_key_string);
				button_key_string.append(m_button_key_text.get_text()->get_string());
				m_button_key_text.set_string(button_key_string);
			}
		}

		if (no_statistics_text != NULL)
		{
			no_statistics_text->set_visible(!user_interface_get_multiplayer_postgame_statistics_valid());
		}
	}

	build_button_key_widgets();
	c_user_interface_widget::update();
}

bool c_screen_pcr::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 619, event!=NULL);

	switch (event->type)
	{
	case _event_type_button_press:
		handle_button_event(event);
		break;

	case _event_type_automation:
		handle_automation_event(event);
		break;
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

void c_screen_pcr::post_render(rectangle2d const *bounds)
{
	if (!m_is_pre_game_version)
	{
		long const fade_delay = 2000;
		long const fade_duration = 2000;
		long elapsed = network_time_since(m_start_time);
		unsigned long color;

		if (elapsed <= fade_delay)
		{
			color = 0xff000000;
		}
		else
		{
			real inverse_duration = 1.0f / (real)fade_duration;
			elapsed = PIN(elapsed - fade_delay, 0, fade_duration);
			real alpha = 1.0f - (real)elapsed * inverse_duration;
			color = real_to_long_round(alpha * 255.0f) << 24;
		}

		user_interface_render_quad_in_viewport(bounds, color);
	}

	c_screen_widget::post_render(bounds);
}

c_user_interface_widget *c_screen_pcr::get_special_widget_at_cursor()
{
	c_user_interface_widget *widget = c_screen_widget::get_special_widget_at_cursor();

	if (widget == NULL)
	{
		c_screen_widget *active_tab = m_tab_view.get_active_tab();
		widget = active_tab != NULL ? active_tab->get_special_widget_at_cursor() : NULL;
	}

	return widget;
}

bool c_screen_pcr::handle_mouse_event(s_event_record *event)
{
	bool handled = c_screen_widget::handle_mouse_event(event);

	if (!handled)
	{
		c_screen_widget *active_tab = m_tab_view.get_active_tab();
		handled = active_tab != NULL ? active_tab->handle_mouse_event(event) : false;

		if (!handled && !widget_has_other_interface_overlayed())
		{
			if (m_tab_view.screen_is_active_tab(&m_player_stats_pane))
			{
				handled = m_player_stats_pane.get_player_stats_list()->handle_event(event);
			}
			if (m_tab_view.screen_is_active_tab(&m_kill_stats_pane))
			{
				handled = m_kill_stats_pane.get_kill_stats_list()->handle_event(event);
			}
			if (m_tab_view.screen_is_active_tab(&m_player_vs_player_pane))
			{
				handled = m_player_vs_player_pane.get_player_vs_player_list()->handle_event(event);
			}
			if (m_tab_view.screen_is_active_tab(&m_medals_pane))
			{
				handled = m_medals_pane.get_medals_list()->handle_event(event);
			}
			if (m_tab_view.screen_is_active_tab(&m_damage_stats_pane))
			{
				handled = m_damage_stats_pane.get_damage_stats_list()->handle_event(event);
			}
		}
	}

	return handled;
}

c_user_interface_widget *c_screen_pcr::get_widget_at_point(point2d const *point)
{
	c_user_interface_widget *widget = NULL;

	for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
	{
		if (child->get_type() == _widget_type_tab_view)
		{
			child = static_cast<c_tab_view_widget *>(child)->get_active_tab();
			if (m_tab_view.screen_is_active_tab(&m_player_stats_pane))
			{
				child = m_player_stats_pane.get_player_stats_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_kill_stats_pane))
			{
				child = m_kill_stats_pane.get_kill_stats_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_player_vs_player_pane))
			{
				child = m_player_vs_player_pane.get_player_vs_player_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_medals_pane))
			{
				child = m_medals_pane.get_medals_list();
			}
			if (m_tab_view.screen_is_active_tab(&m_damage_stats_pane))
			{
				child = m_damage_stats_pane.get_damage_stats_list();
			}
		}

		widget = child->get_widget_at_point(point);
		if (widget != NULL)
		{
			break;
		}
	}

	if (widget == NULL && mouse_can_focus_at_point(point))
	{
		widget = this;
	}

	return widget;
}

bool c_screen_pcr::handle_button_event(s_event_record *event)
{
	bool handled = false;
	bool leader = user_interface_squad_is_leader();

	switch (event->component)
	{
	case _controller_component_button_b:
	case _controller_component_button_back:
		if (m_is_pre_game_version)
		{
			transition_out();
		}
		else if (leader)
		{
			user_interface_reset_networking_to_pregame();
		}
		else
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				_ui_error_confirm_party_member_leave_pcr,
				_console_window,
				FLAG(event->controller),
				party_member_leave_pcr_callback,
				NULL,
				NULL);
		}
		handled = true;
		break;

	case _controller_component_button_y:
		if (user_interface_squad_session_class_is_xbox_live())
		{
			t_xuid server_xuid = 0;

			if (user_interface_squad_get_server_xuid(&server_xuid))
			{
				user_interface_change_favorite(&server_xuid);
			}
			handled = true;
		}
		break;
	}

	return handled;
}

static bool party_member_leave_pcr_callback(e_controller_index controller_index)
{
	bool immediate = false;
	user_interface_leave_squad(immediate);
	return true;
}

bool c_screen_pcr::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	switch (event->event_value)
	{
	case _automation_mode_splitscreen_multiplayer:
	case _automation_mode_system_link_auto:
	case _automation_mode_system_link_auto_host:
	case _automation_mode_system_link_auto_join:
	case _automation_mode_system_link_manual:
	case _automation_mode_xbox_live_auto:
	case _automation_mode_xbox_live_auto_host:
	case _automation_mode_xbox_live_auto_join:
	case _automation_mode_xbox_live_manual:
	case _automation_mode_matchmaking:
		{
			bool should_advance = true;

			if (event->event_value == _automation_mode_matchmaking)
			{
				long elapsed = network_time_since(m_start_time);
				if (elapsed < m_automation_delay)
				{
					should_advance = false;
					handled = true;
				}
			}

			if (should_advance)
			{
				s_event_record button_event;
				csmemcpy(&button_event, event, sizeof(button_event));
				button_event.type = _event_type_button_press;
				button_event.component = _controller_component_button_b;
				handled = handle_event(&button_event);
			}
		}
		break;

	default:
		console_printf("unhandled automation type");
		break;
	}

	return handled;
}

c_base_pcr_screen::c_base_pcr_screen(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(screen_id, channel, window_index, controller_mask)
{
}

void c_base_pcr_screen::post_initialize()
{
	set_tab_widgets(try_and_get_nth_bitmap_widget(1), try_and_get_nth_bitmap_widget(2));

	c_screen_pcr *pcr_screen = (c_screen_pcr *)get_parent_screen();
	m_special_widgets[_special_widget_dedicated_server] = try_and_get_nth_bitmap_widget(pcr_screen->is_pre_game_version() ? 5 : 3);
	if (m_special_widgets[_special_widget_dedicated_server] != NULL)
	{
		m_special_widgets[_special_widget_dedicated_server]->set_visible(user_interface_squad_session_class_is_xbox_live());
	}
}

bool c_base_pcr_screen::handle_event(s_event_record *event)
{
	bool handled = handle_mouse_event_for_tabs(event);

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

void c_base_pcr_screen::update_favorite_server_bitmap()
{
	if (user_interface_squad_session_class_is_xbox_live())
	{
		t_xuid server_xuid = 0;

		if (user_interface_squad_get_server_xuid(&server_xuid) && user_interface_favorites_get()->is_favorite(&server_xuid))
		{
			update_dedicated_server_bitmap(true);
		}
		else
		{
			update_dedicated_server_bitmap(false);
		}
	}
}

c_screen_pcr_team_stats_pane::c_screen_pcr_team_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_team_stats_list(controller_mask)
{
}

void c_screen_pcr_team_stats_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *team_header = try_and_get_nth_text_widget(0);
	c_text_widget *place_text = try_and_get_nth_text_widget(1);
	c_text_widget *score_text = try_and_get_nth_text_widget(2);

	if (team_header != NULL)
	{
		team_header->set_string_from_string_id(_string_id_team);
		team_header->set_visible(true);
	}
	if (place_text != NULL)
	{
		place_text->set_string_from_string_id(_string_id_place);
		place_text->set_visible(true);
	}
	if (score_text != NULL)
	{
		score_text->set_string_from_string_id(_string_id_score);
		score_text->set_visible(true);
	}
}

c_screen_pcr_player_stats_pane::c_screen_pcr_player_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_player_stats_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

void c_screen_pcr_player_stats_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *player_text = try_and_get_nth_text_widget(0);
	c_text_widget *place_text = try_and_get_nth_text_widget(1);
	c_text_widget *score = try_and_get_nth_text_widget(4);
	c_text_widget *primary_stat_text = try_and_get_nth_text_widget(2);
	c_text_widget *secondary_text = try_and_get_nth_text_widget(3);

	if (player_text != NULL)
	{
		player_text->set_string_from_string_id(_string_id_player);
		player_text->set_visible(true);
	}
	if (place_text != NULL)
	{
		place_text->set_string_from_string_id(_string_id_place);
		place_text->set_visible(true);
	}
	if (score != NULL)
	{
		score->set_string_from_string_id(_string_id_score);
		score->set_visible(true);
	}
	if (primary_stat_text != NULL && secondary_text != NULL)
	{
		if (g_postgame_game_type == _game_engine_type_slayer)
		{
			primary_stat_text->set_string_from_string_id(_string_id_avg_life);
			secondary_text->set_string_from_string_id(_string_id_best_spree);
		}
		else if (g_postgame_game_type == _game_engine_type_ctf)
		{
			primary_stat_text->set_string_from_string_id(_string_id_flag_saves);
			secondary_text->set_string_from_string_id(_string_id_flag_assists);
		}
		else if (g_postgame_game_type == _game_engine_type_oddball)
		{
			primary_stat_text->set_string_from_string_id(_string_id_kills_on_ball);
			secondary_text->set_string_from_string_id(_string_id_kills_from_ball);
		}
		else if (g_postgame_game_type == _game_engine_type_king)
		{
			primary_stat_text->set_string_from_string_id(_string_id_kills_on_hill);
			secondary_text->set_string_from_string_id(_string_id_kills_from_hill);
		}
		else if (g_postgame_game_type == _game_engine_type_juggernaut)
		{
			primary_stat_text->set_string_from_string_id(_string_id_juggs_killed);
			secondary_text->set_string_from_string_id(_string_id_kills_as_jugg);
		}
		else if (g_postgame_game_type == _game_engine_type_territories)
		{
			primary_stat_text->set_string_from_string_id(_string_id_terrs_taken);
			secondary_text->set_string_from_string_id(_string_id_terrs_lost);
		}
		else if (g_postgame_game_type == _game_engine_type_assault)
		{
			primary_stat_text->set_string_from_string_id(_string_id_bomb_grabs);
			secondary_text->set_string_from_string_id(_string_id_bomb_kills);
		}

		primary_stat_text->set_visible(true);
		secondary_text->set_visible(true);
	}
}

c_screen_pcr_kill_stats_pane::c_screen_pcr_kill_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_kill_stats_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

void c_screen_pcr_kill_stats_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *player_text = try_and_get_nth_text_widget(0);
	c_text_widget *kills_text = try_and_get_nth_text_widget(1);
	c_text_widget *assists_header = try_and_get_nth_text_widget(2);
	c_text_widget *death_text = try_and_get_nth_text_widget(3);
	c_text_widget *suicide_text = try_and_get_nth_text_widget(4);

	if (player_text != NULL)
	{
		player_text->set_string_from_string_id(_string_id_player);
		player_text->set_visible(true);
	}
	if (kills_text != NULL)
	{
		kills_text->set_string_from_string_id(_string_id_kills);
		kills_text->set_visible(true);
	}
	if (assists_header != NULL)
	{
		assists_header->set_string_from_string_id(_string_id_assists);
		assists_header->set_visible(true);
	}
	if (death_text != NULL)
	{
		death_text->set_string_from_string_id(_string_id_deaths);
		death_text->set_visible(true);
	}
	if (suicide_text != NULL)
	{
		suicide_text->set_string_from_string_id(_string_id_suicides);
		suicide_text->set_visible(true);
	}
}

c_screen_pcr_player_vs_player_pane::c_screen_pcr_player_vs_player_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_player_vs_player_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

void c_screen_pcr_player_vs_player_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *player_text = try_and_get_nth_text_widget(0);
	c_text_widget *you_killed_text = try_and_get_nth_text_widget(1);
	c_text_widget *killed_by_text = try_and_get_nth_text_widget(2);

	if (player_text != NULL)
	{
		player_text->set_string_from_string_id(_string_id_player);
		player_text->set_visible(true);
	}
	if (you_killed_text != NULL)
	{
		you_killed_text->set_string_from_string_id(_string_id_pvp_killed);
		you_killed_text->set_visible(true);
	}
	if (killed_by_text != NULL)
	{
		killed_by_text->set_string_from_string_id(_string_id_pvp_killed_by);
		killed_by_text->set_visible(true);
	}
}

c_screen_pcr_medals_pane::c_screen_pcr_medals_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_medals_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

void c_screen_pcr_medals_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *player_text = try_and_get_nth_text_widget(0);
	c_text_widget *total_medals_text = try_and_get_nth_text_widget(1);
	c_text_widget *best_medal_text = try_and_get_nth_text_widget(2);

	if (player_text != NULL)
	{
		player_text->set_string_from_string_id(_string_id_player);
		player_text->set_visible(true);
	}
	if (total_medals_text != NULL)
	{
		total_medals_text->set_string_from_string_id(_string_id_total_medals);
		total_medals_text->set_visible(true);
	}
	if (best_medal_text != NULL)
	{
		best_medal_text->set_string_from_string_id(_string_id_best_medal);
		best_medal_text->set_visible(true);
	}
}

c_screen_pcr_damage_stats_pane::c_screen_pcr_damage_stats_pane(e_screen_id screen_id, e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_base_pcr_screen(screen_id, channel, window_index, controller_mask),
	m_damage_stats_list(screen_id == _screen_pregame_statistics, controller_mask)
{
}

void c_screen_pcr_damage_stats_pane::initialize(c_screen_widget_setup_parameters *parameters)
{
	c_user_interface_widget::initialize();

	c_text_widget *player_text = try_and_get_nth_text_widget(0);
	c_text_widget *shots_hit_text = try_and_get_nth_text_widget(1);
	c_text_widget *shots_fired_text = try_and_get_nth_text_widget(2);
	c_text_widget *hit_percentage_text = try_and_get_nth_text_widget(3);
	c_text_widget *headshots_text = try_and_get_nth_text_widget(4);

	if (player_text != NULL)
	{
		player_text->set_string_from_string_id(_string_id_player);
		player_text->set_visible(true);
	}
	if (shots_hit_text != NULL)
	{
		shots_hit_text->set_string_from_string_id(_string_id_shots_hit);
		shots_hit_text->set_visible(true);
	}
	if (shots_fired_text != NULL)
	{
		shots_fired_text->set_string_from_string_id(_string_id_shots_fired);
		shots_fired_text->set_visible(true);
	}
	if (hit_percentage_text != NULL)
	{
		hit_percentage_text->set_string_from_string_id(_string_id_hit_percentage);
		hit_percentage_text->set_visible(true);
	}
	if (headshots_text != NULL)
	{
		headshots_text->set_string_from_string_id(_string_id_head_shots);
		headshots_text->set_visible(true);
	}
}

c_base_pcr_list::c_base_pcr_list(bool hide_focus, long item_count, e_voice_icon_display voice_icon_display, short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_base_pcr_list::player_selected),
	m_hide_focus(hide_focus),
	m_item_count(item_count),
	m_voice_icon_display(voice_icon_display)
{
	match_assert(THIS_FILE, 1269, m_list_data==NULL);

	if (m_item_count > 0)
	{
		struct s_pcr_list_datum : s_datum_header
		{
			short index;
		};

		m_list_data = user_interface_data_new_tracked("pcr list", m_item_count, sizeof(s_pcr_list_datum), THIS_FILE, 1275);
		if (m_list_data != NULL)
		{
			data_make_valid(m_list_data);
			for (long i = 0; i < m_item_count; i++)
			{
				long datum_index = datum_new(m_list_data);
				if (datum_index != NONE)
				{
					(DATUM_GET(m_list_data, datum_index, s_pcr_list_datum))->index = (short)i;
				}
			}
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_base_pcr_list::list_item_is_focused_item(c_user_interface_widget *widget)
{
	bool is_focused = false;
	if (!get_hide_focus())
	{
		is_focused = c_list_widget::list_item_is_focused_item(widget);
	}
	return is_focused;
}

void c_base_pcr_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	c_screen_pcr *pcr_screen = (c_screen_pcr *)get_parent()->get_parent()->get_parent();

	if (pcr_screen->is_pane_active((c_screen_widget *)get_parent()))
	{
		match_assert(THIS_FILE, 1319, item!=NULL);

		long data_index = item->get_data_index();
		long abs_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(data_index);

		if (abs_index >= 0 && abs_index < m_item_count)
		{
			format_entry(item, abs_index);

			if (m_voice_icon_display == _voice_icon_display_show)
			{
				if (pcr_screen->is_pre_game_version())
				{
					hide_voice_icon(item, abs_index);
				}
				else
				{
					format_voice_icon(item, abs_index);
				}
			}
		}
	}
}

void c_base_pcr_list::format_player_widget(c_list_item_widget *item, long index)
{
	c_player_widget_representation representation;
	bool in_session = user_interface_networking_player_in_current_session(&g_postgame_players[index].identifier);
	bool is_local = false;

	if (in_session)
	{
		long player_index = user_interface_squad_get_player_index(&g_postgame_players[index].identifier);
		if (player_index != NONE)
		{
			is_local = user_interface_squad_is_local_player(player_index);
		}
	}

	representation.set_skill_level(g_postgame_players[index].skill_level);
	representation.set_player_appearance(&g_postgame_players[index].appearance);
	representation.set_player_name(g_postgame_players[index].name);
	representation.set_team_index(g_postgame_players[index].team_index);
	representation.set_observer(g_postgame_players[index].observer);

	if (!in_session)
	{
		real_rgb_color grey = { 0.3f, 0.3f, 0.3f };
		representation.set_text_override_color(grey);
	}

	item->update_player_widgets(&representation, 1);
}

void c_base_pcr_list::hide_voice_icon(c_list_item_widget *item, long index)
{
	c_bitmap_widget *voice_icon = item->try_and_get_nth_bitmap_widget(0);
	if (voice_icon != NULL)
	{
		voice_icon->set_visible(false);
	}
}

void c_base_pcr_list::format_voice_icon(c_list_item_widget *item, long index)
{
	c_bitmap_widget *voice_icon = item->try_and_get_nth_bitmap_widget(0);
	if (voice_icon != NULL)
	{
		bool has_voice = false;
		bool is_talking = false;
		long player_index = user_interface_network_player_get_player_index(&g_postgame_players[index].identifier);

		if (player_index != NONE)
		{
			has_voice = voice_player_has_voice_device(player_index);
			is_talking = has_voice && voice_player_is_talking(player_index);

			short frame;
			if (is_talking)
			{
				frame = 0;
			}
			else if (has_voice)
			{
				frame = 1;
			}
			else
			{
				frame = 2;
			}

			voice_icon->set_current_sprite_frame(frame);
			voice_icon->set_visible(true);
		}
		else
		{
			hide_voice_icon(item, index);
		}
	}
}

void c_base_pcr_list::player_selected(s_event_record *const &event, long const &datum_index)
{
}

c_team_stats_list::c_team_stats_list(short controller_mask) :
	c_base_pcr_list(true, g_postgame_team_count, _voice_icon_display_hide, controller_mask)
{
}

void c_team_stats_list::format_entry(c_list_item_widget *item, long index)
{
	c_text_widget *team_name_text = item->try_and_get_nth_text_widget(0);
	c_text_widget *team_place_text = item->try_and_get_nth_text_widget(1);
	c_text_widget *score_text = item->try_and_get_nth_text_widget(2);
	c_bitmap_widget *team_bitmap = item->try_and_get_nth_bitmap_widget(0);

	real_rgb_color team_color = network_get_team_color(g_postgame_teams[index].team_index);
	real_hsv_color hsv;
	real_rgb_color tint;

	hsv.hue = 0.0f;
	real_rgb_color_to_real_hsv_color(&team_color, &hsv);
	hsv.saturation = 5.0f / 24.0f;
	hsv.value = 19.0f / 24.0f;
	real_hsv_color_to_real_rgb_color(&hsv, &tint);

	if (team_name_text != NULL)
	{
		team_name_text->set_string(g_postgame_teams[index].name);
		team_name_text->set_tint_color(tint);
	}
	if (team_place_text != NULL)
	{
		team_place_text->set_string(g_postgame_teams[index].place_string);
		team_place_text->set_tint_color(tint);
	}
	if (score_text != NULL)
	{
		score_text->set_string(g_postgame_teams[index].score_string);
		score_text->set_tint_color(tint);
	}
	if (team_bitmap != NULL)
	{
		team_bitmap->set_tint_color(team_color);
		team_bitmap->set_visible(true);
	}
}

c_player_stats_list::c_player_stats_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(
		!user_interface_squad_session_class_is_xbox_live(),
		g_postgame_player_count,
		_voice_icon_display_show,
		controller_mask)
{
}

void c_player_stats_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	if (user_interface_squad_session_class_is_xbox_live() && datum_index != NONE)
	{
		long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

		XShowGamerCardUI(0, *(t_xuid *)&g_postgame_players[focused].identifier);
	}
	else
	{
		g_play_list_item_selection_sound = false;
	}
}

void c_player_stats_list::format_entry(c_list_item_widget *item, long index)
{
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1574, player_widget);
	c_text_widget *name_widget = player_widget->try_and_get_nth_text_widget(0);
	c_text_widget *place_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *score_text = player_widget->try_and_get_nth_text_widget(4);
	c_text_widget *stat0 = player_widget->try_and_get_nth_text_widget(2);
	c_text_widget *stat_text1 = player_widget->try_and_get_nth_text_widget(3);

	format_player_widget(item, index);

	if (name_widget != NULL)
	{
		name_widget->set_string(g_postgame_players[index].name);
	}
	if (place_text != NULL)
	{
		place_text->set_string(g_postgame_players[index].place_string);
	}
	if (score_text != NULL)
	{
		score_text->set_string(g_postgame_players[index].score_string);
	}
	if (stat0 != NULL && stat_text1 != NULL)
	{
		c_static_wchar_string<512> format_string;
		c_static_wchar_string<512> stat0_str;
		long stat1_value;
		c_static_wchar_string<512> stat1_out;
		bool primary_is_time;
		long stat0_val;
		bool secondary_is_time;

		stat0_val = 0;
		stat1_value = 0;
		primary_is_time = false;
		secondary_is_time = false;

		if (g_postgame_game_type == _game_engine_type_slayer)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
			primary_is_time = true;
		}
		else if (g_postgame_game_type == _game_engine_type_ctf)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}
		else if (g_postgame_game_type == _game_engine_type_oddball)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}
		else if (g_postgame_game_type == _game_engine_type_king)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}
		else if (g_postgame_game_type == _game_engine_type_juggernaut)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}
		else if (g_postgame_game_type == _game_engine_type_territories)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}
		else if (g_postgame_game_type == _game_engine_type_assault)
		{
			stat0_val = g_postgame_players[index].game_type_stat0;
			stat1_value = g_postgame_players[index].game_type_stat1;
		}

		if (primary_is_time)
		{
			get_parent_screen()->get_string_by_string_id(_string_id_time_format, &format_string);
			stat0_str.print(format_string.get_string(), stat0_val / 60, stat0_val % 60);
		}
		else
		{
			stat0_str.print(L"%d", stat0_val);
		}

		if (secondary_is_time)
		{
			get_parent_screen()->get_string_by_string_id(_string_id_time_format, &format_string);
			stat1_out.print(format_string.get_string(), stat1_value / 60, stat1_value % 60);
		}
		else
		{
			stat1_out.print(L"%d", stat1_value);
		}

		stat0->set_string(stat0_str);
		stat_text1->set_string(stat1_out);
	}
}

c_kill_stats_list::c_kill_stats_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(
		!user_interface_squad_session_class_is_xbox_live(),
		g_postgame_player_count,
		_voice_icon_display_show,
		controller_mask)
{
}

void c_kill_stats_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	if (user_interface_squad_session_class_is_xbox_live() && datum_index != NONE)
	{
		long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

		XShowGamerCardUI(0, *(t_xuid *)&g_postgame_players[focused].identifier);
	}
	else
	{
		g_play_list_item_selection_sound = false;
	}
}

void c_kill_stats_list::format_entry(c_list_item_widget *item, long index)
{
	c_static_wchar_string<512> string;
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1703, player_widget);
	c_text_widget *name_text = player_widget->try_and_get_nth_text_widget(0);
	c_text_widget *kills_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *assists_text = player_widget->try_and_get_nth_text_widget(2);
	c_text_widget *death_text = player_widget->try_and_get_nth_text_widget(3);
	c_text_widget *suicides_text = player_widget->try_and_get_nth_text_widget(4);

	format_player_widget(item, index);

	if (name_text != NULL)
	{
		name_text->set_string(g_postgame_players[index].name);
	}
	if (kills_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].kills);
		kills_text->set_string(string);
	}
	if (assists_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].assists);
		assists_text->set_string(string);
	}
	if (death_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].deaths);
		death_text->set_string(string);
	}
	if (suicides_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].suicides);
		suicides_text->set_string(string);
	}
}

c_player_vs_player_list::c_player_vs_player_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(false, g_postgame_player_count, _voice_icon_display_show, controller_mask),
	m_is_pregame(is_pregame)
{
}

void c_player_vs_player_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	if (user_interface_squad_session_class_is_xbox_live() && datum_index != NONE)
	{
		long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

		XShowGamerCardUI(0, *(t_xuid *)&g_postgame_players[focused].identifier);
	}
	else
	{
		g_play_list_item_selection_sound = false;
	}
}

void c_player_vs_player_list::format_entry(c_list_item_widget *item, long index)
{
	c_static_wchar_string<512> string;
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1778, player_widget);
	c_text_widget *player_name_text = player_widget->try_and_get_nth_text_widget(0);
	c_text_widget *you_killed_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *killed_by_text = player_widget->try_and_get_nth_text_widget(2);
	long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

	format_player_widget(item, index);

	if (player_name_text != NULL)
	{
		player_name_text->set_string(g_postgame_players[index].name);
	}
	if (you_killed_text != NULL)
	{
		string.print(L"%d", g_postgame_players[focused].pvp_kills[index]);
		you_killed_text->set_string(string.get_string());
	}
	if (killed_by_text != NULL)
	{
		string.print(L"%d", g_postgame_players[index].pvp_kills[focused]);
		killed_by_text->set_string(string.get_string());
	}
}

c_medals_list::c_medals_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(
		!user_interface_squad_session_class_is_xbox_live(),
		g_postgame_player_count,
		_voice_icon_display_show,
		controller_mask)
{
}

void c_medals_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	if (user_interface_squad_session_class_is_xbox_live() && datum_index != NONE)
	{
		long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

		XShowGamerCardUI(0, *(t_xuid *)&g_postgame_players[focused].identifier);
	}
	else
	{
		g_play_list_item_selection_sound = false;
	}
}

void c_medals_list::format_entry(c_list_item_widget *item, long index)
{
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1834, player_widget);
	c_text_widget *name_text = player_widget->try_and_get_nth_text_widget(0);
	c_text_widget *total_medals_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *best_label = player_widget->try_and_get_nth_text_widget(2);

	format_player_widget(item, index);

	if (name_text != NULL)
	{
		name_text->set_string(g_postgame_players[index].name);
	}
	if (total_medals_text != NULL)
	{
		c_static_wchar_string<512> text;
		text.print(L"%d", g_postgame_players[index].medals_count);
		total_medals_text->set_string(text);
	}
	if (best_label != NULL)
	{
		if (g_postgame_players[index].medals_flags == 0)
		{
			best_label->set_visible(false);
		}
		else
		{
			c_static_wchar_string<512> string;
			c_static_wchar_string<512> best_medals_string;
			long displayed_medal_count = 0;
			string_id medal_string_ids[k_number_of_displayable_medals] =
			{
				_string_id_multiple_kill_2,
				_string_id_multiple_kill_3,
				_string_id_multiple_kill_4,
				_string_id_multiple_kill_5,
				_string_id_multiple_kill_6,
				_string_id_multiple_kill_7,
				_string_id_sniper_kill,
				_string_id_collision_kill,
				_string_id_bash_kill,
				_string_id_stealth_kill,
				_string_id_killed_vehicle,
				_string_id_boarded_vehicle,
				_string_id_plase_stick,
				_string_id_5_kills_in_a_row,
				_string_id_10_kills_in_a_row,
				_string_id_15_kills_in_a_row,
				_string_id_20_kills_in_a_row,
				_string_id_25_kills_in_a_row,
				_string_id_flag_grab,
				_string_id_flag_carrier_kill,
				_string_id_flag_return,
				_string_id_bomb_plant,
				_string_id_bomb_carrier_kill,
				_string_id_bomb_diffused
			};

			for (long medal = k_number_of_displayable_medals - 1; medal >= 0 && displayed_medal_count < k_maximum_displayed_medals; medal--)
			{
				if (TEST_FLAG(g_postgame_players[index].medals_flags, medal))
				{
					if (displayed_medal_count != 0)
					{
						best_medals_string.append(L" ");
					}
					get_parent_screen()->get_string_by_string_id(medal_string_ids[medal], &string);
					best_medals_string.append(string);
					displayed_medal_count++;
				}
			}

			if (displayed_medal_count > 0)
			{
				best_label->set_string(best_medals_string.get_string());
				best_label->set_visible(true);
			}
			else
			{
				best_label->set_visible(false);
			}
		}
	}
}

c_damage_stats_list::c_damage_stats_list(bool is_pregame, short controller_mask) :
	c_base_pcr_list(
		!user_interface_squad_session_class_is_xbox_live(),
		g_postgame_player_count,
		_voice_icon_display_show,
		controller_mask)
{
}

void c_damage_stats_list::player_selected(s_event_record *const &event, long const &datum_index)
{
	if (user_interface_squad_session_class_is_xbox_live() && datum_index != NONE)
	{
		long focused = (get_focused_item_index() != NONE) ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()) : 0;

		XShowGamerCardUI(0, *(t_xuid *)&g_postgame_players[focused].identifier);
	}
	else
	{
		g_play_list_item_selection_sound = false;
	}
}

void c_damage_stats_list::format_entry(c_list_item_widget *item, long index)
{
	c_static_wchar_string<512> temporary_string;
	c_text_widget *hits_text;
	c_player_widget *player_widget = item->try_and_get_nth_player_widget(0);
	match_assert(THIS_FILE, 1956, player_widget);
	c_text_widget *name_text = player_widget->try_and_get_nth_text_widget(0);
	hits_text = player_widget->try_and_get_nth_text_widget(1);
	c_text_widget *shots_fired_text = player_widget->try_and_get_nth_text_widget(2);
	c_text_widget *hit_percentage_text = player_widget->try_and_get_nth_text_widget(3);
	c_text_widget *headshot_text = player_widget->try_and_get_nth_text_widget(4);

	format_player_widget(item, index);

	if (name_text != NULL)
	{
		name_text->set_string(g_postgame_players[index].name);
	}
	if (hits_text != NULL)
	{
		temporary_string.print(L"%d", g_postgame_players[index].shots_hit);
		hits_text->set_string(temporary_string);
	}
	if (shots_fired_text != NULL)
	{
		temporary_string.print(L"%d", g_postgame_players[index].shots_fired);
		shots_fired_text->set_string(temporary_string);
	}
	if (hit_percentage_text != NULL)
	{
		c_static_wchar_string<512> hit_percentage_string;
		long percentage = 0;

		if (g_postgame_players[index].shots_fired > 0)
		{
			percentage = (long)(((real)g_postgame_players[index].shots_hit * 100.0f) / (real)g_postgame_players[index].shots_fired);
		}

		get_parent_screen()->get_string_by_string_id(_string_id_percentage_format, &temporary_string);
		hit_percentage_string.print(temporary_string.get_string(), percentage);
		hit_percentage_text->set_string(hit_percentage_string);
	}
	if (headshot_text != NULL)
	{
		temporary_string.print(L"%d", g_postgame_players[index].headshots);
		headshot_text->set_string(temporary_string);
	}
}
