/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/online/online.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\network_configuration.cpp"

/* Version 41 is stored in the layout used by the TU 1.5 Debug XBE. */
typedef char t_network_configuration_v41_layout[
	sizeof(s_network_configuration) == 0x17d8 &&
	offsetof(s_network_configuration, life_cycle.matchmaking.initial_gather_chance_percent) == 0x1b4 &&
	offsetof(s_network_configuration, logic) == 0x1f8 &&
	offsetof(s_network_configuration, logic.leaderboard) == 0x3d4 &&
	offsetof(s_network_configuration, simulation) == 0xd10 &&
	offsetof(s_network_configuration, simulation.events) == 0xd90 &&
	offsetof(s_network_configuration, simulation.entities) == 0xf98 &&
	offsetof(s_network_configuration, session) == 0x14d4 &&
	offsetof(s_network_configuration, observer) == 0x1524 &&
	offsetof(s_network_configuration, delivery) == 0x1728 &&
	offsetof(s_network_configuration, transport) == 0x1784 &&
	offsetof(s_network_configuration, clan) == 0x17cc ? 1 : -1];

/* ---------- prototypes */

bool network_configuration_set_default_callback(c_network_storage_item_interface *interface_item);
static void network_configuration_initialize_private(void);
static void network_configuration_initialize_simulation_constants(void);
static void network_configuration_initialize_simulation_event_constants(void);
static void network_configuration_initialize_simulation_entity_constants(void);
static void network_configuration_initialize_simulation_entity_creation_constants(void);
static void network_configuration_initialize_simulation_entity_update_constants(void);
static void network_configuration_initialize_observer_constants(void);

/* ---------- globals */

s_network_storage_item_definition network_configuration_definition =
{
	_online_storage_location_title,
	L"network_configuration.dat",
	41,
	NULL,
	network_configuration_set_default_callback,
	NULL,
	NULL
};

s_network_configuration g_network_configuration;
bool disable_network_configuration_download;
c_network_storage_item_interface g_network_configuration_storage_interface(
	_network_storage_item_read_only_buffer,
	&network_configuration_definition,
	&g_network_configuration,
	sizeof(g_network_configuration));

/* ---------- code */

bool network_configuration_set_default_callback(c_network_storage_item_interface *interface_item)
{
	match_assert(THIS_FILE, 34, interface_item);
	match_assert(THIS_FILE, 35, interface_item->get_total_maximum_size() == sizeof(s_network_configuration));
	match_assert(THIS_FILE, 36, interface_item->get_file_header() == &g_network_configuration);

	network_configuration_initialize_private();

	return true;
}

void network_configuration_initialize(void)
{
	g_network_configuration_storage_interface.use_default_data_proc();
}

static void network_configuration_initialize_private(void)
{
	csmemset(&g_network_configuration, 0, sizeof(g_network_configuration));

	{
		s_bandwidth_configuration *bandwidth_configuration = &g_network_configuration.bandwidth;
		long const k_4_player_or_less_required_bandwidth_per_channel_bps = 8192;
		long const k_4_player_or_less_desirable_bandwidth_per_channel_bps = 40960;
		long const k_16_player_required_bandwidth_per_channel_bps = 17408;
		long const k_16_player_desirable_bandwidth_per_channel_bps = 71680;
		long const k_bandwidth_increment_known_bad_threshold_bps = 15360;
		long const k_bandwidth_increment_desired_headroom_bps = 61440;

		bandwidth_configuration->bandwidth_outlier_discard_fraction = 0.25f;
		bandwidth_configuration->bandwidth_minimum_measurement_count = 2;
		bandwidth_configuration->bandwidth_safety_margin_bps = 20480;
		bandwidth_configuration->bandwidth_minimum_known_good_bps = 51200;
		bandwidth_configuration->bandwidth_tracking_minimum_duration_msec = 300000;
		bandwidth_configuration->bandwidth_tracking_maximum_satiation = 0.5f;
		bandwidth_configuration->bandwidth_dispute_minimum_count = 5;
		bandwidth_configuration->bandwidth_dispute_threshold_bps = 65536;
		bandwidth_configuration->bandwidth_dispute_increase_bps = 32768;
		bandwidth_configuration->handoff_bandwidth_weight = 1.0f / 98304.0f;
		bandwidth_configuration->handoff_latency_weight = 0.0125f;
		bandwidth_configuration->handoff_latency_exponent = 2.0f;

		for (long player_count = 0; player_count <= k_network_maximum_players_per_session; player_count++)
		{
			long upstream_bandwidth_requirement_bps;
			long upstream_bandwidth_desired_bps;
			if (player_count <= 1)
			{
				upstream_bandwidth_requirement_bps = 0;
				upstream_bandwidth_desired_bps = 0;
			}
			else
			{
				long required_bandwidth_per_channel_bps;
				long desirable_bandwidth_per_channel_bps;
				if (player_count < 4)
				{
					required_bandwidth_per_channel_bps = k_4_player_or_less_required_bandwidth_per_channel_bps;
					desirable_bandwidth_per_channel_bps = k_4_player_or_less_desirable_bandwidth_per_channel_bps;
				}
				else
				{
					real minimum_required = static_cast<real>(k_4_player_or_less_required_bandwidth_per_channel_bps);
					real minimum_desirable = static_cast<real>(k_4_player_or_less_desirable_bandwidth_per_channel_bps);
					real maximum_required = static_cast<real>(k_16_player_required_bandwidth_per_channel_bps);
					real maximum_desirable = static_cast<real>(k_16_player_desirable_bandwidth_per_channel_bps);
					real time = static_cast<real>(player_count - 4) / 12.0f;
					match_assert(THIS_FILE, 147, time>=0.0f&&time<=1.0f);
					required_bandwidth_per_channel_bps = real_to_long_round(interpolate_linear(minimum_required, maximum_required, time));
					desirable_bandwidth_per_channel_bps = real_to_long_round(interpolate_linear(minimum_desirable, maximum_desirable, time));
				}
				upstream_bandwidth_requirement_bps = (player_count - 1) * required_bandwidth_per_channel_bps + k_bandwidth_increment_known_bad_threshold_bps;
				upstream_bandwidth_desired_bps = (player_count - 1) * desirable_bandwidth_per_channel_bps + k_bandwidth_increment_desired_headroom_bps;
			}
			bandwidth_configuration->upstream_bandwidth_requirement_bps[player_count] = upstream_bandwidth_requirement_bps;
			bandwidth_configuration->upstream_bandwidth_desired_bps[player_count] = upstream_bandwidth_desired_bps;
		}

		bandwidth_configuration->minimum_player_restricted_count = 8;
		bandwidth_configuration->minimum_host_upstream_bandwidth_bps = 0x20000;
		bandwidth_configuration->minimum_host_downstream_bandwidth_bps = 0x20000;
		bandwidth_configuration->minimum_host_delegation_advantage_bps = 10240;
		bandwidth_configuration->good_host_upstream_bandwidth_bps = 0x40000;
		bandwidth_configuration->good_host_downstream_bandwidth_bps = 0x40000;
		bandwidth_configuration->minimum_voice_repeater_upstream_bandwidth_bps = 0x20000;
		bandwidth_configuration->minimum_voice_repeater_downstream_bandwidth_bps = 0x20000;

		bandwidth_configuration->in_game_voice_minimum_bandwidth_bps = 0x8c00;
		for (long player_count = 0; player_count <= k_network_maximum_players_per_session; player_count++)
		{
			if (player_count <= 1)
			{
				bandwidth_configuration->in_game_voice_channel_bandwidth_bps[player_count] = 0;
			}
			else
			{
				bandwidth_configuration->in_game_voice_channel_bandwidth_bps[player_count] = real_to_long_round(12288.0f) * (player_count - 1) + bandwidth_configuration->in_game_voice_minimum_bandwidth_bps;
			}
		}

		bandwidth_configuration->out_of_game_voice_minimum_bandwidth_bps = 0x6400;
		for (long player_count = 0; player_count <= k_network_maximum_players_per_session; player_count++)
		{
			if (player_count <= 1)
			{
				bandwidth_configuration->out_of_game_voice_channel_bandwidth_bps[player_count] = 0;
			}
			else
			{
				bandwidth_configuration->out_of_game_voice_channel_bandwidth_bps[player_count] = real_to_long_round(12288.0f) * (player_count - 1) + bandwidth_configuration->out_of_game_voice_minimum_bandwidth_bps;
			}
		}
	}

	{
		s_life_cycle_configuration *life_cycle_configuration = &g_network_configuration.life_cycle;
		{
			s_life_cycle_handler_joining_configuration *joining_configuration = &life_cycle_configuration->joining;
			joining_configuration->network_session_migration_disband_timeout_msec = 10000;
			joining_configuration->network_session_migration_wait_timeout_msec = 10000;
			joining_configuration->join_remote_squad_player_reservation_timeout_msec = 3000;
			joining_configuration->request_migration_start_retry_interval_msec = 100;
			joining_configuration->request_migration_abort_retry_interval_msec = 100;
			joining_configuration->joining_search_qos_bps = 65536;
		}
		{
			s_life_cycle_handler_matchmaking_configuration *matchmaking_configuration = &life_cycle_configuration->matchmaking;
			matchmaking_configuration->waiting_timeout_msec = 10000;
			matchmaking_configuration->gather_timeout_random_range_msec = 60000;
			matchmaking_configuration->search_timeout_msec = 240000;
			matchmaking_configuration->search_timeout_random_range_msec = 60000;
			matchmaking_configuration->join_request_count_threshold = 6;
			matchmaking_configuration->join_request_wait_seconds = 8;
			matchmaking_configuration->disbanding_timeout_msec = 10000;
			matchmaking_configuration->perform_nat_check = false;
			matchmaking_configuration->strict_nat_search_limit = 5;
			matchmaking_configuration->initial_gather_chance_percent[0] = 30;
			matchmaking_configuration->initial_gather_chance_percent[1] = 30;
			matchmaking_configuration->initial_gather_chance_percent[2] = 15;
			matchmaking_configuration->initial_gather_chance_percent[3] = 15;
			matchmaking_configuration->initial_gather_chance_percent[4] = 8;
			matchmaking_configuration->initial_gather_chance_percent[5] = 8;
			matchmaking_configuration->initial_gather_chance_percent[6] = 8;
			matchmaking_configuration->initial_gather_chance_percent[7] = 8;
			matchmaking_configuration->initial_gather_chance_percent[8] = 5;
			matchmaking_configuration->initial_gather_chance_percent[9] = 5;
			matchmaking_configuration->initial_gather_chance_percent[10] = 5;
			matchmaking_configuration->initial_gather_chance_percent[11] = 5;
			matchmaking_configuration->initial_gather_chance_percent[12] = 5;
			matchmaking_configuration->initial_gather_chance_percent[13] = 5;
			matchmaking_configuration->initial_gather_chance_percent[14] = 5;
			matchmaking_configuration->initial_gather_chance_percent[15] = 5;
		}
	}

	{
		s_logic_configuration *logic_configuration = &g_network_configuration.logic;
		{
			s_logic_matchmaking_seeker_configuration *seeker_configuration = &logic_configuration->seeker;
			seeker_configuration->unsuitable_session_cache_count = 150;
			seeker_configuration->unknown4 = 3;
			seeker_configuration->initial_minimum_suitable_desirability = 200;
			seeker_configuration->final_minimum_suitable_desirability = 100;
			seeker_configuration->average_skill_range_for_desirability_bonus = 4;
			seeker_configuration->maximum_average_skill_desirability_bonus = 100;
			seeker_configuration->minimum_average_skill_desirability_bonus = 25;
			seeker_configuration->needed_party_size_desirability_bonus = 50;
			seeker_configuration->maximum_wait_time_for_desirability_bonus = 180;
			seeker_configuration->wait_time_desirability_bonus_factor = 2.0;
			seeker_configuration->good_host_desirability_bonus = 100;
			seeker_configuration->ping_desirability_bonus[0] = 100;
			seeker_configuration->ping_desirability_bonus[1] = 80;
			seeker_configuration->ping_desirability_bonus[2] = 50;
			seeker_configuration->ping_desirability_bonus[3] = 0;
			seeker_configuration->ping_desirability_bonus[4] = -100;
			seeker_configuration->ping_desirability_bonus[5] = -200;
			seeker_configuration->ping_desirability_bonus[6] = -200;
			seeker_configuration->ping_desirability_bonus[7] = -200;
			seeker_configuration->ping_desirability_bonus[8] = -200;
			seeker_configuration->ping_desirability_bonus[9] = -200;

			{
				long const k_same_language_bonus = 0;
				long const k_same_asian_language_bonus = 100;
				long const k_different_language_bonus = -50;
				long const k_different_asian_language_bonus = -100;
				bool asian_language[k_language_count];
				csmemset(asian_language, 0, sizeof(asian_language));
				asian_language[_language_japanese] = true;
				asian_language[_language_korean] = true;
				asian_language[_language_traditional_chinese] = true;
				csmemset(seeker_configuration->language_desirability_bonus, 0, sizeof(seeker_configuration->language_desirability_bonus));

				for (long squad_language = 0; squad_language < k_language_count; squad_language++)
				{
					for (long session_language = 0; session_language < k_language_count; session_language++)
					{
						long desirability_bonus;
						if (asian_language[squad_language])
						{
							if (session_language == squad_language)
							{
								desirability_bonus = k_same_asian_language_bonus;
							}
							else
							{
								desirability_bonus = k_different_asian_language_bonus;
							}
						}
						else if (session_language == squad_language)
						{
							desirability_bonus = k_same_language_bonus;
						}
						else if (asian_language[session_language])
						{
							desirability_bonus = k_different_asian_language_bonus;
						}
						else
						{
							desirability_bonus = k_different_language_bonus;
						}
						seeker_configuration->language_desirability_bonus[squad_language][session_language] = desirability_bonus;
						seeker_configuration->language_desirability_bonus[session_language][squad_language] = desirability_bonus;
					}
				}
			}

			seeker_configuration->full_qos_timeout_msec = 5000;
			seeker_configuration->qos_bps = 65536;
			seeker_configuration->default_qos_refresh_interval_msec = 20000;
			seeker_configuration->unknown1a8 = 1;
			seeker_configuration->unknown1ac = 5;
			seeker_configuration->online_search_maximum_results = 50;
			seeker_configuration->qos_receive_timeout_msec = 5000;
			seeker_configuration->minimum_qos_complete_count = 5;
			seeker_configuration->minimum_qos_complete_fraction = 0.25;
		}
		{
			s_logic_group_session_configuration *group_session_configuration = &logic_configuration->group_session;
			group_session_configuration->reservation_timeout_msec = 10000;
			group_session_configuration->wait_time_suitability_maximum = 100;
			group_session_configuration->wait_time_suitability_scale = 5;
			group_session_configuration->preferred_squad_size_suitability_bonus = 100;
			group_session_configuration->skill_difference_suitability_penalty = 50;
		}
		{
			s_logic_leaderboard_configuration *leaderboard_configuration = &logic_configuration->leaderboard;
			leaderboard_configuration->arbitration_duration_seconds = 300;
			csmemset(leaderboard_configuration->win_experience_delta, 0, sizeof(leaderboard_configuration->win_experience_delta));
			for (long i = 0; i <= 112; i++)
			{
				leaderboard_configuration->win_experience_delta[i] = 150;
			}
			leaderboard_configuration->win_experience_delta[113] = 149;
			leaderboard_configuration->win_experience_delta[114] = 148;
			leaderboard_configuration->win_experience_delta[115] = 147;
			leaderboard_configuration->win_experience_delta[116] = 146;
			leaderboard_configuration->win_experience_delta[117] = 144;
			leaderboard_configuration->win_experience_delta[118] = 142;
			leaderboard_configuration->win_experience_delta[119] = 140;
			leaderboard_configuration->win_experience_delta[120] = 137;
			leaderboard_configuration->win_experience_delta[121] = 134;
			leaderboard_configuration->win_experience_delta[122] = 130;
			leaderboard_configuration->win_experience_delta[123] = 126;
			leaderboard_configuration->win_experience_delta[124] = 121;
			leaderboard_configuration->win_experience_delta[125] = 115;
			leaderboard_configuration->win_experience_delta[126] = 108;
			leaderboard_configuration->win_experience_delta[127] = 100;
			leaderboard_configuration->win_experience_delta[128] = 92;
			leaderboard_configuration->win_experience_delta[129] = 85;
			leaderboard_configuration->win_experience_delta[130] = 79;
			leaderboard_configuration->win_experience_delta[131] = 74;
			leaderboard_configuration->win_experience_delta[132] = 70;
			leaderboard_configuration->win_experience_delta[133] = 66;
			leaderboard_configuration->win_experience_delta[134] = 63;
			leaderboard_configuration->win_experience_delta[135] = 60;
			leaderboard_configuration->win_experience_delta[136] = 58;
			leaderboard_configuration->win_experience_delta[137] = 56;
			leaderboard_configuration->win_experience_delta[138] = 54;
			leaderboard_configuration->win_experience_delta[139] = 53;
			leaderboard_configuration->win_experience_delta[140] = 52;
			leaderboard_configuration->win_experience_delta[141] = 51;
			for (unsigned long i = 142; i < NUMBEROF(leaderboard_configuration->win_experience_delta); i++)
			{
				leaderboard_configuration->win_experience_delta[i] = 50;
			}
			for (long i = 0; i <= 112; i++)
			{
				leaderboard_configuration->loss_experience_delta[i] = -50;
			}
			leaderboard_configuration->loss_experience_delta[113] = -51;
			leaderboard_configuration->loss_experience_delta[114] = -52;
			leaderboard_configuration->loss_experience_delta[115] = -53;
			leaderboard_configuration->loss_experience_delta[116] = -54;
			leaderboard_configuration->loss_experience_delta[117] = -56;
			leaderboard_configuration->loss_experience_delta[118] = -58;
			leaderboard_configuration->loss_experience_delta[119] = -60;
			leaderboard_configuration->loss_experience_delta[120] = -63;
			leaderboard_configuration->loss_experience_delta[121] = -66;
			leaderboard_configuration->loss_experience_delta[122] = -70;
			leaderboard_configuration->loss_experience_delta[123] = -74;
			leaderboard_configuration->loss_experience_delta[124] = -79;
			leaderboard_configuration->loss_experience_delta[125] = -85;
			leaderboard_configuration->loss_experience_delta[126] = -92;
			leaderboard_configuration->loss_experience_delta[127] = -100;
			leaderboard_configuration->loss_experience_delta[128] = -108;
			leaderboard_configuration->loss_experience_delta[129] = -115;
			leaderboard_configuration->loss_experience_delta[130] = -121;
			leaderboard_configuration->loss_experience_delta[131] = -126;
			leaderboard_configuration->loss_experience_delta[132] = -130;
			leaderboard_configuration->loss_experience_delta[133] = -134;
			leaderboard_configuration->loss_experience_delta[134] = -137;
			leaderboard_configuration->loss_experience_delta[135] = -140;
			leaderboard_configuration->loss_experience_delta[136] = -142;
			leaderboard_configuration->loss_experience_delta[137] = -144;
			leaderboard_configuration->loss_experience_delta[138] = -146;
			leaderboard_configuration->loss_experience_delta[139] = -147;
			leaderboard_configuration->loss_experience_delta[140] = -148;
			leaderboard_configuration->loss_experience_delta[141] = -149;
			for (unsigned long i = 142; i < NUMBEROF(leaderboard_configuration->loss_experience_delta); i++)
			{
				leaderboard_configuration->loss_experience_delta[i] = -150;
			}

			leaderboard_configuration->experience_threshold[0] = 0;
			leaderboard_configuration->experience_threshold[1] = 100;
			leaderboard_configuration->experience_threshold[2] = 200;
			leaderboard_configuration->experience_threshold[3] = 300;
			leaderboard_configuration->experience_threshold[4] = 400;
			leaderboard_configuration->experience_threshold[5] = 500;
			leaderboard_configuration->experience_threshold[6] = 600;
			leaderboard_configuration->experience_threshold[7] = 700;
			leaderboard_configuration->experience_threshold[8] = 800;
			leaderboard_configuration->experience_threshold[9] = 900;
			leaderboard_configuration->experience_threshold[10] = 1000;
			leaderboard_configuration->experience_threshold[11] = 1100;
			leaderboard_configuration->experience_threshold[12] = 1200;
			leaderboard_configuration->experience_threshold[13] = 1400;
			leaderboard_configuration->experience_threshold[14] = 1600;
			leaderboard_configuration->experience_threshold[15] = 1800;
			for (long i = 16; i < 50; i++)
			{
				leaderboard_configuration->experience_threshold[i] = (i - 16) * 250 + 2000;
			}
			for (long i = 50; i <= k_maximum_player_skill_level; i++)
			{
				leaderboard_configuration->experience_threshold[i] = k_maximum_player_experience;
			}

			leaderboard_configuration->loss_multiplier_percentage[0] = 0;
			leaderboard_configuration->loss_multiplier_percentage[1] = 2;
			leaderboard_configuration->loss_multiplier_percentage[2] = 5;
			leaderboard_configuration->loss_multiplier_percentage[3] = 7;
			leaderboard_configuration->loss_multiplier_percentage[4] = 10;
			leaderboard_configuration->loss_multiplier_percentage[5] = 15;
			leaderboard_configuration->loss_multiplier_percentage[6] = 20;
			leaderboard_configuration->loss_multiplier_percentage[7] = 27;
			leaderboard_configuration->loss_multiplier_percentage[8] = 35;
			leaderboard_configuration->loss_multiplier_percentage[9] = 40;
			leaderboard_configuration->loss_multiplier_percentage[10] = 45;
			leaderboard_configuration->loss_multiplier_percentage[11] = 50;
			leaderboard_configuration->loss_multiplier_percentage[12] = 55;
			leaderboard_configuration->loss_multiplier_percentage[13] = 57;
			leaderboard_configuration->loss_multiplier_percentage[14] = 60;
			leaderboard_configuration->loss_multiplier_percentage[15] = 62;
			leaderboard_configuration->loss_multiplier_percentage[16] = 65;
			leaderboard_configuration->loss_multiplier_percentage[17] = 67;
			leaderboard_configuration->loss_multiplier_percentage[18] = 70;
			leaderboard_configuration->loss_multiplier_percentage[19] = 72;
			leaderboard_configuration->loss_multiplier_percentage[20] = 75;
			leaderboard_configuration->loss_multiplier_percentage[21] = 77;
			leaderboard_configuration->loss_multiplier_percentage[22] = 80;
			leaderboard_configuration->loss_multiplier_percentage[23] = 82;
			leaderboard_configuration->loss_multiplier_percentage[24] = 85;
			leaderboard_configuration->loss_multiplier_percentage[25] = 87;
			leaderboard_configuration->loss_multiplier_percentage[26] = 90;
			leaderboard_configuration->loss_multiplier_percentage[27] = 92;
			leaderboard_configuration->loss_multiplier_percentage[28] = 95;
			leaderboard_configuration->loss_multiplier_percentage[29] = 97;
			for (long i = 30; i <= k_maximum_player_skill_level; i++)
			{
				leaderboard_configuration->loss_multiplier_percentage[i] = 100;
			}

			for (long i = 0; i <= 40; i++)
			{
				leaderboard_configuration->win_multiplier_percentage[i] = 100;
			}
			leaderboard_configuration->win_multiplier_percentage[41] = 95;
			leaderboard_configuration->win_multiplier_percentage[42] = 90;
			leaderboard_configuration->win_multiplier_percentage[43] = 85;
			leaderboard_configuration->win_multiplier_percentage[44] = 80;
			leaderboard_configuration->win_multiplier_percentage[45] = 70;
			leaderboard_configuration->win_multiplier_percentage[46] = 65;
			leaderboard_configuration->win_multiplier_percentage[47] = 60;
			leaderboard_configuration->win_multiplier_percentage[48] = 55;
			leaderboard_configuration->win_multiplier_percentage[49] = 50;
			leaderboard_configuration->win_multiplier_percentage[50] = 50;
			for (long i = 51; i <= k_maximum_player_skill_level; i++)
			{
				leaderboard_configuration->win_multiplier_percentage[i] = 0;
			}

			csmemset(leaderboard_configuration->win_experience_bonus, 0, sizeof(leaderboard_configuration->win_experience_bonus));
			csmemset(leaderboard_configuration->loss_experience_bonus, 0, sizeof(leaderboard_configuration->loss_experience_bonus));

			leaderboard_configuration->stats_refresh_interval_msec = 5000;
			leaderboard_configuration->maximum_experience_delta = 200;
			leaderboard_configuration->minimum_experience_delta = -200;
		}
	}

	{
		s_session_interface_configuration *session_interface_configuration = &g_network_configuration.session_interface;
		session_interface_configuration->peer_properties_interval_msec = 2000;
		session_interface_configuration->user_addition_interval_msec = 2000;
		session_interface_configuration->user_removal_interval_msec = 2000;
		session_interface_configuration->user_properties_interval_msec = 2000;
	}

	{
		s_matchmaking_advertisement_configuration *matchmaking_advertisement_configuration = &g_network_configuration.matchmaking_advertisement;
		matchmaking_advertisement_configuration->advertisement_creation_retry_interval_msec = 10000;
		matchmaking_advertisement_configuration->matchmaking_advertisement_update_interval_msec = 15000;
		matchmaking_advertisement_configuration->qos_listener_update_interval_msec = 100;
		matchmaking_advertisement_configuration->matchmaking_qos_reply_bandwidth_bps = 32768;
		matchmaking_advertisement_configuration->gateway_out_of_game_qos_reply_bandwidth_bps = 32768;
		matchmaking_advertisement_configuration->gateway_in_game_qos_reply_bandwidth_bps = 16384;
		matchmaking_advertisement_configuration->qos_disabled_reply_bandwidth_bps = 16384;
	}

	network_configuration_initialize_simulation_constants();

	{
		s_replication_configuration *replication_configuration = &g_network_configuration.replication;
		{
			s_event_manager_view_configuration *event_manager_view_configuration = &replication_configuration->event_manager_view;
			event_manager_view_configuration->replication_event_maximum_blocked_time = 20000;
		}
		{
			s_replication_control_view *replication_control_view = &replication_configuration->replication_control_view;
			replication_control_view->base_non_player_motion_priority = 0.5f;
			replication_control_view->max_priority_threshold = 1000;
			replication_control_view->max_priority = 0.84f;
			replication_control_view->medium_priority_base = 0.62f;
			replication_control_view->medium_priority_relevance_scale = 0.25f;
			replication_control_view->min_priority_base = 0.32f;
			replication_control_view->min_priority_relevance_scale = 0.3f;
		}
	}

	network_configuration_initialize_observer_constants();

	{
		s_session_configuration *session_configuration = &g_network_configuration.session;
		session_configuration->join_request_interval_msec = 1000;
		session_configuration->join_secure_connection_timeout_msec = 8000;
		session_configuration->join_initial_update_timeout_msec = 8000;
		session_configuration->join_abort_interval_msec = 200;
		session_configuration->join_abort_timeout_msec = 1000;
		session_configuration->host_rejoin_accept_timeout_msec = 6000;
		session_configuration->leave_timeout_msec = 1500;
		session_configuration->leave_request_interval_msec = 500;
		session_configuration->host_handoff_initiate_timeout_msec = 3000;
		session_configuration->host_handoff_connectivity_wait_msec = 5000;
		session_configuration->host_handoff_selection_delay_msec = 10000;
		session_configuration->host_handoff_selection_timeout_msec = 10000;
		session_configuration->host_transition_timeout_msec = 12000;
		session_configuration->host_reestablish_timeout_msec = 5000;
		session_configuration->election_failsafe_timeout_msec = 45000;
		session_configuration->election_peer_timeout_msec = 4000;
		session_configuration->election_ignore_dissension_msec = 6000;
		session_configuration->guaranteed_election_send_interval_msec = 1000;
		session_configuration->time_synchronization_interval_msec = 120000;
		session_configuration->time_synchronization_retry_msec = 5000;
	}

	{
		s_delivery_configuration *delivery_configuration = &g_network_configuration.delivery;
		{
			s_channel_configuration *channel_configuration = &delivery_configuration->channel;
			channel_configuration->connect_request_interval_msec = 500;
			channel_configuration->connect_request_count = 3;
			channel_configuration->connect_request_timeout_msec = 2000;
			channel_configuration->establish_timeout_msec = 6000;
			channel_configuration->packet_statistics_interval = 5000;
		}
		{
			s_connection_configuration *connection_configuration = &delivery_configuration->connection;
			connection_configuration->sequence_advance_rate = 20;
			connection_configuration->discard_ancient_reply_sequence_threshold = 64;
			connection_configuration->packet_skipped_outoforder_threshold = 3;
			connection_configuration->retain_lost_packets_msec = 5000;
			connection_configuration->latency_average_gain_bits = 3;
			connection_configuration->latency_deviation_gain_bits = 2;
			connection_configuration->timeout_deviations = 4;
			connection_configuration->timeout_minimum_tolerance_msec = 80;
			connection_configuration->timeout_minimum_msec = 150;
			connection_configuration->initial_latency_minimum_msec = 9999;
			connection_configuration->initial_latency_average_msec = 150;
			connection_configuration->initial_latency_deviation_msec = 1000;
			connection_configuration->initial_timeout_msec = 200;
			connection_configuration->backoff_increment_msec = 100;
			connection_configuration->backoff_max_msec = 700;
			connection_configuration->backoff_decrement_msec = 200;
			connection_configuration->bandwidth_warning_latency_multiplier = 3.0f;
			connection_configuration->bandwidth_warning_latency_minimum_increase = 400;
		}
	}

	{
		s_transport_configuration *transport_configuration = &g_network_configuration.transport;
		transport_configuration->address_resolution_timeout_msec = 10000;
		transport_configuration->qos_probe_count[_transport_qos_type_default] = 4;
		transport_configuration->qos_probe_count[_transport_qos_type_probe_only] = 0;
		transport_configuration->qos_probe_bps[_transport_qos_type_default] = 16384;
		transport_configuration->qos_probe_bps[_transport_qos_type_probe_only] = 4096;
	}

	{
		s_voice_configuration *voice_configuration = &g_network_configuration.voice;
		voice_configuration->push_to_talk_inactivity_threshold_seconds = 0.75f;
		voice_configuration->maximum_push_to_talk_time_seconds = 10.0f;
		voice_configuration->clients_can_be_preferred_consumers_of_voice_repeater = false;
	}

	{
		s_data_mine_configuration *data_mine_configuration = &g_network_configuration.data_mine;
		data_mine_configuration->ui_upload_record_threshold = 350;
		data_mine_configuration->ui_upload_time_threshold = 600000;
		data_mine_configuration->record_uploads_prevent_game_from_starting = false;
	}

	{
		s_griefer_configuration *griefer_config = &g_network_configuration.griefer_config;
		griefer_config->betrayal_decrement_time = 600000;
		griefer_config->eject_decrement_time = 3600000;
		griefer_config->betrayal_cutoff = 2.9999f;
		griefer_config->ejection_cutoff = 2;
		griefer_config->friendly_assist_amount = 0.5f;
	}

	{
		s_network_memory_configuration *memory_configuration = &g_network_configuration.memory;
		memory_configuration->network_heap_large_size = 0x100000;
		memory_configuration->network_heap_small_size = 0x10000;
	}

	{
		s_clan_configuration *clan_configuration = &g_network_configuration.clan;
		clan_configuration->clan_data_refresh_time_seconds = 600;
		clan_configuration->clan_member_list_refresh_time_seconds = 600;
	}

	g_network_configuration.unknown17d4 = false;
	g_network_configuration.unknown17d5 = false;
}

void network_configuration_dispose(void)
{
	csmemset(&g_network_configuration, 0, sizeof(g_network_configuration));
}

s_simulation_event_configuration const *network_configuration_get_event_configuration(long event_type)
{
	s_simulation_event_configuration const *event_configuration = NULL;

	match_assert(THIS_FILE, 872, IN_RANGE(event_type, 0, k_simulation_event_type_count-1));

	event_configuration = &g_network_configuration.simulation.events[event_type];

	return event_configuration;
}

real network_configuration_get_event_zero_relevance_distance(long event_type)
{
	match_assert(THIS_FILE, 882, IN_RANGE(event_type, 0, k_simulation_event_type_count-1));

	return g_network_configuration.simulation.events[event_type].zero_relevance_distance;
}

s_simulation_entity_configuration const *network_configuration_get_entity_configuration(long entity_type)
{
	s_simulation_entity_configuration const *entity_configuration = NULL;

	match_assert(THIS_FILE, 892, IN_RANGE(entity_type, 0, k_simulation_entity_type_count-1));

	entity_configuration = &g_network_configuration.simulation.entities[entity_type];

	return entity_configuration;
}

s_simulation_entity_creation_configuration const *network_configuration_get_entity_creation_configuration(long entity_type)
{
	s_simulation_entity_creation_configuration const *entity_creation_configuration = NULL;

	match_assert(THIS_FILE, 904, IN_RANGE(entity_type, 0, k_simulation_entity_type_count-1));

	entity_creation_configuration = &g_network_configuration.simulation.entities[entity_type].creation_configuration;

	return entity_creation_configuration;
}

s_simulation_entity_update_configuration const *network_configuration_get_entity_update_configuration(long entity_type)
{
	s_simulation_entity_update_configuration const *entity_update_configuration = NULL;

	match_assert(THIS_FILE, 916, IN_RANGE(entity_type, 0, k_simulation_entity_type_count-1));

	entity_update_configuration = &g_network_configuration.simulation.entities[entity_type].update_configuration;

	return entity_update_configuration;
}

static void network_configuration_initialize_simulation_constants(void)
{
	s_simulation_configuration *simulation_configuration = &g_network_configuration.simulation;

	{
		s_simulation_zoom_relevance *zoom_relevance = &simulation_configuration->zoom_relevance;
		zoom_relevance->zoom_0_tolerance = 0.994f;
		zoom_relevance->zoom_0_relevance_bonus = 0.95f;
		zoom_relevance->zoom_1_tolerance = 0.999f;
		zoom_relevance->zoom_1_relevance_bonus = 1.0f;
	}
	{
		s_simulation_control_relevance *simulation_control_relevance = &simulation_configuration->control_relevance;
		simulation_control_relevance->zero_relevance_distance = 100.0f;
		simulation_control_relevance->max_relevance = 1.0f;
		simulation_control_relevance->min_relevance = 0.6f;
		simulation_control_relevance->min_period = 0;
		simulation_control_relevance->max_period = 1000;
	}
	{
		s_simulation_position_relevance *simulation_position_relevance = &simulation_configuration->position_relevance;
		simulation_position_relevance->distance_to_player_threshold = 1.0f;
		simulation_position_relevance->aiming_vector_high_tolerance = 0.99f;
		simulation_position_relevance->aiming_vector_medium_tolerance = 0.5f;
		simulation_position_relevance->distance_to_player_medium_tolerance = 5.0f;
	}
	{
		s_simulation_netdebug_configuration *simulation_netdebug_configuration = &simulation_configuration->netdebug;
		simulation_netdebug_configuration->bar_maximum_count = 6;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_round_trip_time][0] = 60;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_round_trip_time][1] = 800;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_packet_rate][0] = 20;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_packet_rate][1] = 2;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_bandwidth_bps][0] = 30;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_bandwidth_bps][1] = 6;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_packet_loss][0] = 0;
		simulation_netdebug_configuration->axis_bounds[_simulation_netdebug_axis_packet_loss][1] = 20;
	}
	{
		s_simulation_view_configuration *simulation_view_configuration = &simulation_configuration->view;
		simulation_view_configuration->game_results_update_interval_msec = 10000;
	}
	{
		s_simulation_shared_configuration *simulation_shared_configuration = &simulation_configuration->shared;
		simulation_shared_configuration->action_persist_time = 2.0f;
	}
	{
		s_simulation_world_configuration *simulation_world_configuration = &simulation_configuration->world;
		simulation_world_configuration->maximum_catchup_views = 8;
		simulation_world_configuration->join_timeout = 30000;
		simulation_world_configuration->establishing_view_timeout = 45000;
		simulation_world_configuration->join_progress_fraction_threshold = 0.25f;
		simulation_world_configuration->maximum_catchup_attempts = 3;
		simulation_world_configuration->catchup_failure_timeout = 2000;
		simulation_world_configuration->client_join_failure_count = 5;
		simulation_world_configuration->client_activation_failure_timeout = 180000;
	}

	network_configuration_initialize_simulation_event_constants();
	network_configuration_initialize_simulation_entity_constants();

	simulation_configuration->object_predicted_accept_tolerance = 2.5f;
	simulation_configuration->object_corrective_accept_tolerance = 3.0f;
	simulation_configuration->vehicle_predicted_accept_tolerance = 7.5f;
	simulation_configuration->vehicle_corrective_accept_tolerance = 9.0f;
}

static void network_configuration_initialize_simulation_event_constants(void)
{
	s_simulation_event_configuration *simulation_event_configuration = g_network_configuration.simulation.events;

	simulation_event_configuration[_simulation_event_type_game_engine_request_boot_player].constant_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_game_engine_request_boot_player].cancel_timer_milliseconds = 10000;
	simulation_event_configuration[_simulation_event_type_weapon_pickup].constant_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_weapon_pickup].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_weapon_put_away].constant_priority = 0.7f;
	simulation_event_configuration[_simulation_event_type_weapon_put_away].cancel_timer_milliseconds = NONE;
	simulation_event_configuration[_simulation_event_type_weapon_drop].constant_priority = 0.7f;
	simulation_event_configuration[_simulation_event_type_weapon_drop].cancel_timer_milliseconds = NONE;
	simulation_event_configuration[_simulation_event_type_unit_enter_vehicle].constant_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_unit_enter_vehicle].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_unit_grenade_release].constant_priority = 0.6f;
	simulation_event_configuration[_simulation_event_type_unit_grenade_release].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_unit_melee_damage].constant_priority = 0.6f;
	simulation_event_configuration[_simulation_event_type_unit_melee_damage].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_device_touch].constant_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_device_touch].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_vehicle_flip].constant_priority = 0.6f;
	simulation_event_configuration[_simulation_event_type_vehicle_flip].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_vehicle_trick].constant_priority = 0.35f;
	simulation_event_configuration[_simulation_event_type_vehicle_trick].cancel_timer_milliseconds = 5000;

	simulation_event_configuration[_simulation_event_type_unit_melee_initiate].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_unit_melee_initiate].minimum_priority = 0.5f;
	simulation_event_configuration[_simulation_event_type_unit_melee_initiate].maximum_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_unit_melee_initiate].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_unit_exit_vehicle].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_unit_exit_vehicle].minimum_priority = 0.5f;
	simulation_event_configuration[_simulation_event_type_unit_exit_vehicle].maximum_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_unit_exit_vehicle].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_unit_grenade_initiate].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_unit_grenade_initiate].minimum_priority = 0.5f;
	simulation_event_configuration[_simulation_event_type_unit_grenade_initiate].maximum_priority = 0.75f;
	simulation_event_configuration[_simulation_event_type_unit_grenade_initiate].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_weapon_fire].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_weapon_fire].minimum_priority = 0.35f;
	simulation_event_configuration[_simulation_event_type_weapon_fire].maximum_priority = 0.7f;
	simulation_event_configuration[_simulation_event_type_weapon_fire].cancel_timer_milliseconds = 1500;
	simulation_event_configuration[_simulation_event_type_weapon_reload].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_weapon_reload].minimum_priority = 0.3f;
	simulation_event_configuration[_simulation_event_type_weapon_reload].maximum_priority = 0.7f;
	simulation_event_configuration[_simulation_event_type_weapon_reload].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_weapon_effect].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_weapon_effect].minimum_priority = 0.2f;
	simulation_event_configuration[_simulation_event_type_weapon_effect].maximum_priority = 0.7f;
	simulation_event_configuration[_simulation_event_type_weapon_effect].cancel_timer_milliseconds = 1000;
	simulation_event_configuration[_simulation_event_type_unit_board_vehicle].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_unit_board_vehicle].minimum_priority = 0.2f;
	simulation_event_configuration[_simulation_event_type_unit_board_vehicle].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_unit_board_vehicle].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_projectile_attached].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_projectile_attached].minimum_priority = 0.2f;
	simulation_event_configuration[_simulation_event_type_projectile_attached].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_projectile_attached].cancel_timer_milliseconds = NONE;
	simulation_event_configuration[_simulation_event_type_damage_aftermath].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_damage_aftermath].minimum_priority = 0.25f;
	simulation_event_configuration[_simulation_event_type_damage_aftermath].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_damage_aftermath].cancel_timer_milliseconds = 3000;
	simulation_event_configuration[_simulation_event_type_game_engine].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_game_engine].minimum_priority = 0.15f;
	simulation_event_configuration[_simulation_event_type_game_engine].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_game_engine].cancel_timer_milliseconds = 3000;
	simulation_event_configuration[_simulation_event_type_unit_pickup].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_unit_pickup].minimum_priority = 0.15f;
	simulation_event_configuration[_simulation_event_type_unit_pickup].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_unit_pickup].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_damage_section_response].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_damage_section_response].minimum_priority = 0.1f;
	simulation_event_configuration[_simulation_event_type_damage_section_response].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_damage_section_response].cancel_timer_milliseconds = 3000;
	simulation_event_configuration[_simulation_event_type_breakable_surface_damage].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_breakable_surface_damage].minimum_priority = 0.1f;
	simulation_event_configuration[_simulation_event_type_breakable_surface_damage].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_breakable_surface_damage].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_projectile_effect].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_projectile_effect].minimum_priority = 0.1f;
	simulation_event_configuration[_simulation_event_type_projectile_effect].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_projectile_effect].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_projectile_impact_effect].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_projectile_impact_effect].minimum_priority = 0.1f;
	simulation_event_configuration[_simulation_event_type_projectile_impact_effect].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_projectile_impact_effect].cancel_timer_milliseconds = 5000;
	simulation_event_configuration[_simulation_event_type_projectile_object_impact_effect].zero_relevance_distance = 100.0f;
	simulation_event_configuration[_simulation_event_type_projectile_object_impact_effect].minimum_priority = 0.1f;
	simulation_event_configuration[_simulation_event_type_projectile_object_impact_effect].maximum_priority = 0.73f;
	simulation_event_configuration[_simulation_event_type_projectile_object_impact_effect].cancel_timer_milliseconds = 5000;

	{
		s_simulation_event_configuration zero_simulation_event_configuration = { 0 };
		for (long event_index = 0; event_index < k_simulation_event_type_count; event_index++)
		{
			match_assert(THIS_FILE, 1051, memcmp(&simulation_event_configuration[event_index], &zero_simulation_event_configuration, sizeof(zero_simulation_event_configuration)) != 0);
		}
	}
}

static void network_configuration_initialize_simulation_entity_constants(void)
{
	network_configuration_initialize_simulation_entity_creation_constants();
	network_configuration_initialize_simulation_entity_update_constants();
}

static void network_configuration_initialize_simulation_entity_creation_constants(void)
{
	s_simulation_entity_configuration *simulation_entity_configuration = g_network_configuration.simulation.entities;

	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].creation_configuration.constant_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].creation_configuration.constant_priority = 0.7f;

	simulation_entity_configuration[_simulation_entity_type_game_engine_player].creation_configuration.creation_minimum_priority = 0.5f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].creation_configuration.creation_maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_unit].creation_configuration.creation_minimum_priority = 0.5f;
	simulation_entity_configuration[_simulation_entity_type_unit].creation_configuration.creation_maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_unit].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_projectile].creation_configuration.creation_minimum_priority = 0.4f;
	simulation_entity_configuration[_simulation_entity_type_projectile].creation_configuration.creation_maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_projectile].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_vehicle].creation_configuration.creation_minimum_priority = 0.35f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].creation_configuration.creation_maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_weapon].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_weapon].creation_configuration.creation_maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_weapon].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_item].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_item].creation_configuration.creation_maximum_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_item].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_generic].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_generic].creation_configuration.creation_maximum_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_generic].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].creation_configuration.creation_maximum_priority = 0.65f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_device].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_device].creation_configuration.creation_maximum_priority = 0.65f;
	simulation_entity_configuration[_simulation_entity_type_device].creation_configuration.creation_zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].creation_configuration.creation_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].creation_configuration.creation_maximum_priority = 0.65f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].creation_configuration.creation_zero_relevance_distance = 100.0f;

	{
		s_simulation_entity_creation_configuration zero_simulation_entity_creation_configuration = { 0 };
		for (long entity_index = 0; entity_index < k_simulation_entity_type_count; entity_index++)
		{
			match_assert(THIS_FILE, 1119, memcmp(&simulation_entity_configuration[entity_index].creation_configuration, &zero_simulation_entity_creation_configuration, sizeof(zero_simulation_entity_creation_configuration)) != 0);
		}
	}
}

static void network_configuration_initialize_simulation_entity_update_constants(void)
{
	s_simulation_entity_configuration *simulation_entity_configuration = g_network_configuration.simulation.entities;

	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_slayer_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_ctf_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_oddball_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_king_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_territories_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_juggernaut_engine_globals].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.normal_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.delayed_minimum_priority = 0.35f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_game_statborg].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.normal_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.delayed_minimum_priority = 0.35f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_game_engine_player].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.maximum_period = 800;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.normal_maximum_priority = 0.55f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.normal_minimum_priority = 0.32f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.delayed_maximum_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.delayed_minimum_priority = 0.55f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.maximum_priority = 0.83f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.zero_relevance_distance = 100.0f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.player_priority = 0.9f;
	simulation_entity_configuration[_simulation_entity_type_unit].update_configuration.dead_priority = 0.9f;

	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.maximum_period = 800;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.normal_maximum_priority = 0.55f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.normal_minimum_priority = 0.25f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.delayed_maximum_priority = 0.7f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.delayed_minimum_priority = 0.55f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.maximum_priority = 0.83f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.zero_relevance_distance = 100.0f;
	simulation_entity_configuration[_simulation_entity_type_vehicle].update_configuration.in_motion_by_unit = 0.1f;

	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.maximum_period = 500;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.normal_maximum_priority = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.normal_minimum_priority = 0.3f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.delayed_maximum_priority = 0.73f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.delayed_minimum_priority = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.maximum_priority = 0.82f;
	simulation_entity_configuration[_simulation_entity_type_projectile].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.minimum_relevance = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.minimum_period = 200;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.normal_maximum_priority = 0.23f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.normal_minimum_priority = 0.13f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.delayed_minimum_priority = 0.23f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_device].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.minimum_relevance = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.minimum_period = 200;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.normal_maximum_priority = 0.23f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.normal_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.delayed_maximum_priority = 0.72f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.maximum_priority = 0.82f;
	simulation_entity_configuration[_simulation_entity_type_weapon].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.minimum_relevance = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.minimum_period = 200;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.normal_maximum_priority = 0.23f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.normal_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.delayed_minimum_priority = 0.3f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.maximum_priority = 0.82f;
	simulation_entity_configuration[_simulation_entity_type_item].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.minimum_relevance = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.minimum_period = 200;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.normal_maximum_priority = 0.23f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.normal_minimum_priority = 0.1f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.delayed_maximum_priority = 0.67f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.delayed_minimum_priority = 0.3f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.maximum_priority = 0.82f;
	simulation_entity_configuration[_simulation_entity_type_generic].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.delayed_maximum_priority = 0.63f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_parented_vehicle].update_configuration.zero_relevance_distance = 100.0f;

	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.maximum_relevance = 1.0f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.minimum_relevance = 0.6f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.minimum_period = 0;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.maximum_period = 1000;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.normal_maximum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.normal_minimum_priority = 0.05f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.delayed_time_threshold = 1000;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.delayed_maximum_priority = 0.63f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.delayed_minimum_priority = 0.2f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.maximum_priority = 0.8f;
	simulation_entity_configuration[_simulation_entity_type_breakable_surface_group].update_configuration.zero_relevance_distance = 100.0f;

	{
		s_simulation_entity_update_configuration zero_simulation_entity_update_configuration = { 0 };
		for (long entity_index = 0; entity_index < k_simulation_entity_type_count; entity_index++)
		{
			match_assert(THIS_FILE, 1348, memcmp(&simulation_entity_configuration[entity_index].update_configuration, &zero_simulation_entity_update_configuration, sizeof(zero_simulation_entity_update_configuration)) != 0);
		}
	}
}

static void network_configuration_initialize_observer_constants(void)
{
	s_observer_configuration *configuration = &g_network_configuration.observer;

	configuration->secure_connect_attempts = 1;
	configuration->secure_connect_intervals[0] = 0;
	configuration->connect_attempts = 3;
	configuration->connect_intervals[0] = 0;
	configuration->connect_intervals[1] = 500;
	configuration->connect_intervals[2] = 500;
	configuration->non_simulation_reconnect_attempts = 4;
	configuration->non_simulation_reconnect_intervals[0] = 500;
	configuration->non_simulation_reconnect_intervals[1] = 500;
	configuration->non_simulation_reconnect_intervals[2] = 1000;
	configuration->non_simulation_reconnect_intervals[3] = 2000;
	configuration->death_recovery_time = 15000;
	configuration->heartbeat_send_timeout = 1000;
	configuration->connection_active_send_timeout = 2000;
	configuration->connection_alive_send_timeout = 500;
	configuration->connection_alive_receive_timeout = 2000;
	configuration->minimum_undesired_connection_timeout_msec = 1000;
	configuration->maximum_undesired_connection_timeout_msec = 5000;
	configuration->connection_drop_minimum_active_time = 4000;
	configuration->connection_drop_receive_timeout = 4000;
	configuration->safety_window_threshold = 0.5f;
	configuration->safety_packet_interval = 1.0f;
	configuration->safety_packet_maximum_interval = 30.0f;
	configuration->packet_rate_multiplier_count = 7;
	configuration->packet_rate_multipliers[0] = 1.0f;
	configuration->packet_rate_multipliers[1] = 2.0f / 3.0f;
	configuration->packet_rate_multipliers[2] = 0.5f;
	configuration->packet_rate_multipliers[3] = 1.0f / 3.0f;
	configuration->packet_rate_multipliers[4] = 0.25f;
	configuration->packet_rate_multipliers[5] = 0.2f;
	configuration->packet_rate_multipliers[6] = 0.1f;
	configuration->packet_window_minimum_bytes = 200;
	configuration->voice_fraction_authority = 0.25f;
	configuration->voice_fraction_client = 0.5f;
	configuration->voice_fraction_non_simulation = 0.75f;
	configuration->voice_maximum_packet_rate = 12.0f;
	configuration->voice_receive_fast_acknowledge_time = 2000;
	configuration->bandwidth_interval = 2000;
	configuration->loss_detection_window_size = 30;
	configuration->flood_max_aperture_msec = 4000;
	configuration->flood_packet_fraction = 0.5f;
	configuration->desired_payload_bytes_out_of_game = 64;
	configuration->desired_payload_bytes_simulation = 96;
	configuration->desired_minimum_packet_rate_multiplier = 1.0f / 3.0f;
	configuration->minimum_bandwidth_bps = 10240;
	configuration->bandwidth_adjust_interval = 1000;
	configuration->bandwidth_flood_channel_fraction = 0.5f;
	configuration->bandwidth_flood_check_threshold = 3;
	configuration->bandwidth_flood_backoff_kbps = 40;
	configuration->bandwidth_flood_backoff_repeat_interval = 5000;
	configuration->bandwidth_clear_check_threshold = 15;
	configuration->bandwidth_check_threshold_maximum = 100;
	configuration->bandwidth_initial_backoff_kbps = 50;
	configuration->bandwidth_known_good_minimum_kbps = 50;
	configuration->bandwidth_increment_known_bad_threshold_kbps = 15;
	configuration->bandwidth_increment_kbps = 8;
	configuration->generate_stream_events = true;
	configuration->observer_stream_expansion_interval_msec = 2000;
	configuration->stream_minimum_bps = 4096;
	configuration->stream_maximum_bps = 71680;
	configuration->stream_initial_startup_msec = 1000;
	configuration->stream_initial_bps = 30720;
	configuration->stream_initial_total_bps_unreliable = 122880;
	configuration->stream_initial_total_bps_reliable = 512000;
	configuration->stream_initial_minimum_bps_per_stream = 8192;
	configuration->stream_rtt_noise_msec = 40;
	configuration->stream_minimum_rtt_msec = configuration->stream_rtt_noise_msec * 8;
	configuration->stream_rtt_average_gain_bits = 3;
	configuration->stream_loss_window_size = 32;
	configuration->stream_loss_throttle_fraction = 0.1f;
	match_assert(THIS_FILE, 1479, configuration->stream_loss_window_size<=LONG_BITS);
	configuration->stream_throttle_rtt_multiplier = 4;
	configuration->stream_throttle_reduce_multiplier = 0.8f;
	configuration->stream_throttle_cookie_event_count = 10;
	configuration->stream_throttle_cookie_backoff_threshold = 21;
	configuration->stream_bandwidth_step_bps = 3072;
	configuration->stream_bandwidth_step_max_fraction = 0.2f;
	configuration->stream_bandwidth_backoff_bps = 5120;
	configuration->stream_bandwidth_backoff_max_fraction = 0.3f;
	configuration->stream_period_maximum_msec = 5000;
	configuration->stream_growth_period_minimum_msec = 1500;
	configuration->stream_throughput_recording_period_minimum_msec = configuration->stream_growth_period_minimum_msec;
	configuration->stream_congestion_bandwidth_average_gain_bits = 3;
	configuration->stream_congestion_offender_bandwidth_increment_bps = 6144;
	configuration->stream_congestion_offender_timeout_msec = 20000;
	configuration->stream_throughput_satiated_bandwidth_bps = 30720;
	configuration->stream_throughput_satiated_stream_fraction = 0.75f;
	configuration->stream_satiation_timeout_msec = 60000;
	configuration->stream_growth_maximum_count = 6;
	configuration->stream_growth_maximum_fraction = 0.5f;
	configuration->stream_growth_desire_maximum = 20.0f;
	configuration->stream_growth_desire_delay_multiplier = 0;
	configuration->stream_growth_desire_penalty_bandwidth_multiplier = 0.4f / 1024.0f;
	configuration->stream_growth_out_of_game_maximum_rtt_increase_msec = configuration->stream_rtt_noise_msec * 4;
	configuration->stream_growth_simulation_maximum_rtt_increase_msec = configuration->stream_rtt_noise_msec;
	configuration->stream_non_growth_simulation_maximum_rtt_increase_msec = configuration->stream_rtt_noise_msec * 3;
	configuration->stream_growth_backoff_rtt_event_threshold = 3;
	configuration->stream_growth_incremental_rtt_event_threshold = 10;
	configuration->stream_growth_incremental_rtt_increase_msec = configuration->stream_rtt_noise_msec / 4;
	configuration->stream_cautious_expansion_limited_periods_count = 3;
	configuration->stream_cautious_expansion_instability_timeout_msec = 8000;
	configuration->unknown1f4 = 6;
	configuration->unknown1f8 = 8192;
	configuration->unknown1fc = 1.0f / 3.0f;
	configuration->unknown200 = 4096;
}

bool network_configuration_start_download(e_controller_index controller_index)
{
	bool started = false;

	if (disable_network_configuration_download)
	{
		g_network_configuration_storage_interface.fake_successful_download_using_default_proc();
		started = true;
	}
	else
	{
		s_xuid xuid;
		csmemset(&xuid, 0, sizeof(xuid));
		started = g_network_configuration_storage_interface.begin_download(controller_index, xuid, 0);
	}

	return started;
}

bool network_configuration_ready(void)
{
	bool ready = g_network_configuration_storage_interface.valid() && g_network_configuration_storage_interface.ready();

	return ready;
}

void network_configuration_clear_ready_flag(void)
{
	g_network_configuration_storage_interface.clear_ready_flag();
}

bool network_configuration_downloading(real *progress_ratio)
{
	bool downloading = false;

	if (g_network_configuration_storage_interface.valid() && g_network_configuration_storage_interface.download_in_progress())
	{
		downloading = true;
		if (progress_ratio != NULL)
		{
			g_network_configuration_storage_interface.get_online_progress_ratio(progress_ratio);
		}
	}

	return downloading;
}

bool network_configuration_using_default_data(void)
{
	return g_network_configuration_storage_interface.using_default_data();
}

void network_configuration_set_simulation_type(long simulation_type)
{
	g_network_configuration_storage_interface.set_simulation_type(simulation_type);
}
