#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "saved_games/game_state.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_scoring.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "main/levels.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/network_event.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/transport_security.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_results.cpp"

enum
{
	k_integer_statistic_bits = 15,
	k_maximum_integer_statistic = 32767,
	k_minimum_integer_statistic = 0
};

enum e_integer_statistic_aggregate_operation
{
	_integer_statistic_aggregate_operation_sum = 0,
	_integer_statistic_aggregate_operation_minimum,
	_integer_statistic_aggregate_operation_maximum,
	k_integer_statistic_aggregate_operation_count
};

/* ---------- types */

struct s_integer_statistic_definition
{
	char const *name;
	e_integer_statistic_aggregate_operation aggregate_operation;
	word minimum_value;
	word maximum_value;
	long encoding_bits;
};

struct s_game_results_globals
{
	bool recording;
	bool recording_paused;
	bool updating;
	long next_game_event_index;
	unsigned long game_event_timer;
	c_game_results results;
};

/* ---------- prototypes */

void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions);
long game_results_statistic_get_internal(long player_absolute_index, long team_index, e_game_results_statistic statistic);
void game_results_insert_event(s_game_results_event const *event);
void game_results_statistics_encode(c_bitstream *bitstream, s_integer_statistic_update const *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistics_definitions_count);
bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count);
bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count);
void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count);
bool game_results_sort_players(long player_absolute_index_a, long player_absolute_index_b, void const *compare_data);
bool game_results_sort_teams(long team_a, long team_b, void const *compare_data);
static bool game_results_player_exists(long player_absolute_index);
static bool game_results_team_exists(long team_index);

/* ---------- globals */

s_integer_statistic_definition g_game_results_statistic_definitions[k_game_results_statistic_count] =
{
	{ "games-played", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-quit", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-disconnected", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-completed", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-won", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-tied", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "rounds-won", _integer_statistic_aggregate_operation_sum, 0, 32, 6 },
	{ "kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "assists", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "most-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 255, 8 },
	{ "seconds-alive", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "ctf-flag-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-plants", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-time-with-ball", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-kills-as-carrier", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-ball-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-time-on-hill", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_maximum, 0, 1023, 10 },
	{ "vip-takedowns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "vip-kills-as-vip", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "vip-guard-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "vip-time-as-vip", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "vip-lives-as-vip", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-kills-as-juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_maximum, 0, 32767, 15 },
	{ "territories-taken", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "territories-lost", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "infection-zombie-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "infection-infections", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "infection-time-as-human", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "medic-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_damage_statistic_definitions[k_game_results_damage_statistic_count] =
{
	{ "damage-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-shots-fire", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-shots-hit", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-headshots", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 }
};

s_integer_statistic_definition g_game_results_player_vs_player_statistic_definitions[k_game_results_player_vs_player_statistic_count] =
{
	{ "player-vs-player-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "player-vs-player-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_medal_statistic_definitions[k_game_results_medal_count] =
{
	{ "_game_results_medal_new_kill_2_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_3_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_4_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_6_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_7_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_15_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_20_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_25_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_headshot_using_sniper_rifle_or_particle_beam_rifle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hitd_kill_opponent_with_vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hitd_kill_opponent_with_melee_attack", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_melee_attack_from_behind", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_sticking_him_with_either_plasmgrenade_or_spike_grenade", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_seize_control_of_enemy_ground_vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_destroy_opponents_vehicle_killing_driver", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opposing_flag_carrier", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_take_opponents_flag_fromir_base", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_return_your_flag_to_your_base", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opposing_bomb_carrier", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_plant_bomb", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_8_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_9_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_opponents_within_4_seconds_of_each_other", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_30_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_opponents_in_row_with_sniper_rifle_or_particle_beam_rifle_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_opponents_in_row_with_sniper_rifle_or_particle_beam_rifle_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_opponents_in_row_with_shotgun_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_opponents_in_row_with_shotgun_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_opponents_in_row_with_sword_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_opponents_in_row_with_sword_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_splatter_5_opponents_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_splatter_10_opponents_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_seize_control_of_enemy_aircraft", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_wipe_out_enemy_team_with_at_least_overkill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_who_is_in_act_of_sword_lunge", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_play_in_matchmade_slayer_gamed_win_by_at_least_20_kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_after_you_have_died", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_end_opponents_killing_spree", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_drive_vehicled_have_passenger_kill_opponent", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_capture_opposing_teams_flag", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_consecutive_opponents_in_single_life_from_inside_hill_before_it_moves", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_get_melee_kill_while_holding_ball", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_consecutive_opponents_in_single_round_as_juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_consecutive_opponents_in_single_round_as_juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_be_last_player_uninfected_at_end_of_game_awarded_at_end_of_round", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_infect_5_players_in_single_life_as_zombie", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_infect_10_players_in_single_life_as_zombie", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_5_zombies_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_10_zombies_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_win_slayer_game_with_15_kills_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_achieve_kill_after_dying_3_times_in_row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_shootingm_in_head", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_35_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_40_enemies_in_row_without_dying", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_rocket_launcher", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_fuel_rod_cannon", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponetn_by_using_energy_sword", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_shotgun", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_brute_shot", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_turret", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_needler", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_vehicle_weapon", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_that_is_invisible_using_active_camoflauge", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_frag_grenade", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_by_using_plasmgrenade", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_who_is_reloading", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_responsible_for_your_last_death", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_who_recently_killed_your_teammate", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_save_teammate_by_killing_his_attacker", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_while_your_health_is_lowd_survive", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_with_sniper_rifle_while_not_zoomed_in", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_assist_player_in_achieving_kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_assist_player_in_destroying_vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_capture_2_flags_in_one_game", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_capture_3_flags_in_one_game", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_holdd_survive_in_hill_for_its_entire_duration", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_holdd_survive_in_hill_for_its_entire_duration_using_vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_be_first_player_to_earn_point_from_hill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_enemy_while_holding_hill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_enemy_holding_hill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_onto_ball_for_10_seconds", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_onto_ball_for_20_seconds", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_onto_ball_for_30_seconds", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_onto_ball_for_45_seconds", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_onto_ball_for_1_minute", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_kill_opponent_holding_ball", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_be_first_player_to_pick_up_ball", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_player_defused_bomb", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_player_killed_enemy_player_while_they_were_arming_bomb", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_captured_territory", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_killed_enemy_while_you_were_in_territory_zone", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_capture_3_different_territories_during_match", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_earn_final_kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_earn_first_kill_of_the_match", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_finish_game_with_double_digit_kills_assists_headshots", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_get_melee_kill_with_flag", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_get_triple_kill_with_oddball", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "_game_results_medal_new_hold_and_survive_in_hill_for_5_sec_using_vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

static_assert(sizeof(s_game_results_globals) == 0xE7F8);

s_game_results_globals game_results_globals;

/* ---------- code */

void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions)
{
	for (long statistic_index = 0; statistic_index < statistics_count; statistic_index++)
	{
		s_integer_statistic_definition *statistic_definition = &statistic_definitions[statistic_index];

		match_assert(THIS_FILE, 246, statistic_definition->minimum_value>=k_minimum_integer_statistic);
		match_assert(THIS_FILE, 437, statistic_definition->maximum_value<=k_maximum_integer_statistic);
		match_assert(THIS_FILE, 438, (statistic_definition->maximum_value-statistic_definition->minimum_value+1)<=(1<<statistic_definition->encoding_bits));
	}
}

void game_results_dispose_from_old_map(void)
{
	NETWORK_EVENT(_network_event_level_status, ("game:results: game results disposed from old map"));

	if (game_engine_running())
	{
		c_game_results *game_results = &game_results_globals.results;

		match_assert(THIS_FILE, 639, game_results->initialized);
		match_assert(THIS_FILE, 643, !game_results_get_game_updating());

		if (game_results_get_game_recording())
		{
			game_results_stop_recording();
		}

		if (!game_results->finalized)
		{
			game_results->unreliable = true;

			NETWORK_EVENT(_network_event_level_warning, ("game:results: game_results_dispose_from_old_map() found game results were not finalized, finalizing them"));

			game_results_finalize();
		}
	}
}

bool game_results_get_game_finalized(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 695, game_results->initialized);

	return game_results->finalized;
}

bool game_results_get_game_started(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 704, game_results->initialized);

	return game_results->started;
}

void game_results_finalize(void);

void game_results_stop_recording(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game:results: game results stop recording"));

	match_assert(THIS_FILE, 1333, game_results_get_game_recording());

	game_results_globals.recording = false;
}

void game_results_set_recording_pause(bool paused)
{
	match_assert(THIS_FILE, 1342, game_results_get_game_recording());

	game_results_globals.recording_paused = paused;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results pause set=%d", paused));
}

bool game_results_get_game_recording(void)
{
	return game_results_globals.recording;
}

void game_results_start_updating(void)
{
	c_game_results *game_results = &game_results_globals.results;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results start updating"));

	match_assert(THIS_FILE, 1369, !game_results_get_game_updating());
	match_assert(THIS_FILE, 1370, !game_results_get_game_recording());
	match_assert(THIS_FILE, 1371, game_results->initialized);

	game_results_globals.updating = true;
}

void game_results_stop_updating(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game:results: game results stop updating"));

	match_assert(THIS_FILE, 1384, game_results_get_game_updating());

	game_results_globals.updating = false;
}

bool game_results_get_game_updating(void)
{
	return game_results_globals.updating;
}

/* this name and the next are guesses */

void game_results_get_game_variant_name(wchar_t *name, long maximum_count)
{
	csstrnzcpy(name, game_results_globals.results.game_variant.name, maximum_count);
}

void game_results_notify_active_teams_changed(void)
{
	if (game_results_get_game_recording() && !game_results_get_game_finalized())
	{
		c_game_results *game_results = &game_results_globals.results;
		match_assert(THIS_FILE, 1593, game_results->validate());

		for (long team_index = 0; team_index < k_maximum_teams; team_index++)
		{
			s_game_results_team_data *result_team_data = &game_results_globals.results.teams[team_index];
			bool team_ever_active = game_engine_is_team_ever_active(team_index);
			if (team_ever_active && !result_team_data->exists)
			{
				result_team_data->exists = true;
			}
		}

		match_assert(THIS_FILE, 1612, game_results->validate());
	}
}

void game_results_statistic_increment(long player_absolute_index, long team_index, e_game_results_statistic statistic, long amount)
{
	match_assert(THIS_FILE, 1625, statistic>=0 && statistic<k_game_results_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long minimum = g_game_results_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_statistic_definitions[statistic].maximum_value;

		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1634, game_results_player_exists(player_absolute_index));
			match_assert(THIS_FILE, 1635, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.statistics.player));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].statistics[statistic];
			integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
		}

		if (team_index != NONE)
		{
			match_assert(THIS_FILE, 1645, game_results_team_exists(team_index));
			match_assert(THIS_FILE, 1646, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.team[team_index].statistics));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.team[team_index].statistics[statistic];
			integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
		}
	}
}

void game_results_statistic_set(long player_absolute_index, long team_index, e_game_results_statistic statistic, long value)
{
	match_assert(THIS_FILE, 1663, statistic>=0 && statistic<k_game_results_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long minimum = g_game_results_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_statistic_definitions[statistic].maximum_value;

		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1671, game_results_player_exists(player_absolute_index));
			match_assert(THIS_FILE, 1672, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.player[player_absolute_index].statistics));
			match_assert(THIS_FILE, 1673, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.statistics.player));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].statistics[statistic];
			integer_statistic->value = PIN(value, minimum, maximum);
		}

		if (team_index != NONE)
		{
			match_assert(THIS_FILE, 1682, game_results_team_exists(team_index));
			match_assert(THIS_FILE, 1683, statistic>=0&&statistic<NUMBEROF(game_results_globals.results.statistics.team[team_index].statistics));

			s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.team[team_index].statistics[statistic];
			integer_statistic->value = PIN(value, minimum, maximum);
		}
	}
}

long game_results_statistic_get_current(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	long result = NONE;
	if (game_results_get_game_recording())
	{
		result = game_results_statistic_get_internal(player_absolute_index, team_index, statistic);
	}

	return result;
}

long game_results_statistic_get_internal(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	match_assert(THIS_FILE, 1702, game_results->initialized);

	match_assert(THIS_FILE, 1704, statistic>=0 && statistic<k_game_results_statistic_count);

	if (player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1708, game_results_player_exists(player_absolute_index));
		match_assert(THIS_FILE, 1709, statistic>=0&&statistic<NUMBEROF(game_results->statistics.player[player_absolute_index].statistics));
		match_assert(THIS_FILE, 1710, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results->statistics.player));

		result = game_results->statistics.player[player_absolute_index].statistics[statistic].value;
	}

	if (team_index != NONE)
	{
		match_assert(THIS_FILE, 1717, game_results_team_exists(team_index));
		match_assert(THIS_FILE, 1718, statistic>=0&&statistic<NUMBEROF(game_results->statistics.team[team_index].statistics));
		match_assert(THIS_FILE, 1719, team_index>=0&&team_index<NUMBEROF(game_results->statistics.team));

		result = game_results->statistics.team[team_index].statistics[statistic].value;
	}

	return result;
}

long game_results_get_final_statistic(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		result = game_results_statistic_get_internal(player_absolute_index, team_index, statistic);
	}

	return result;
}

long game_results_get_final_damage_statistic(long player_absolute_index, e_game_results_damage_statistic statistic, e_game_results_tracked_damage_type damage_type)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	match_assert(THIS_FILE, 1766, statistic>=0 && statistic<k_game_results_damage_statistic_count);
	match_assert(THIS_FILE, 1767, damage_type>=0 && damage_type<k_game_results_tracked_damage_count);

	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1771, game_results_player_exists(player_absolute_index));

		result = game_results_globals.results.statistics.player[player_absolute_index].damage[damage_type].statistics[statistic].value;
	}

	return result;
}

long game_results_get_final_medal_statistic(long player_absolute_index, e_game_results_medal medal)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1830, game_results_player_exists(player_absolute_index));
		match_assert(THIS_FILE, 1831, medal>=0);
		match_assert(THIS_FILE, 1832, medal<NUMBEROF(game_results_globals.results.statistics.player[player_absolute_index].medals));

		result = game_results_globals.results.statistics.player[player_absolute_index].medals[medal].value;
	}

	return result;
}

long game_results_get_final_player_vs_player_statistic(long subject_player_absolute_index, long reference_player_absolute_index, e_game_results_player_vs_player_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		match_assert(THIS_FILE, 1850, game_results_player_exists(subject_player_absolute_index));
		match_assert(THIS_FILE, 1851, game_results_player_exists(reference_player_absolute_index));
		match_assert(THIS_FILE, 1852, statistic>=0);
		match_assert(THIS_FILE, 1853, statistic< NUMBEROF(game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics));

		result = game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics[statistic].value;
	}

	return result;
}

e_game_engine_type game_results_get_game_type(void)
{
	c_game_results *game_results = &game_results_globals.results;
	e_game_engine_type result = _game_engine_type_none;
	if (game_results->initialized && game_results->finalized)
	{
		result = (e_game_engine_type)game_results->game_variant.game_engine_index;
	}

	return result;
}

void game_results_set_final_player_score_and_standing(long player_absolute_index, long score, long standing)
{
	match_assert(THIS_FILE, 1880, standing>=0&&standing<k_maximum_players);

	if (game_results_get_game_recording() && !game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 1886, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			game_results_globals.results.players[player_absolute_index].score = (short)score;
			game_results_globals.results.players[player_absolute_index].standing = (char)standing;
		}
	}
}

void game_results_set_final_team_score_and_standing(long team_index, long score, long standing)
{
	match_assert(THIS_FILE, 1904, standing>=0&&standing<k_maximum_teams);

	if (game_results_get_game_recording() && !game_results_get_game_finalized() && team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		if (game_results_globals.results.teams[team_index].exists)
		{
			game_results_globals.results.teams[team_index].score = (short)PIN(score, SHORT_MIN, SHORT_MAX);
			game_results_globals.results.teams[team_index].standing = (char)standing;
		}
	}
}

long game_results_get_final_player_score(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized)
	{
		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1931, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				result = game_results_globals.results.players[player_absolute_index].score;
			}
		}
	}

	return result;
}

long game_results_get_final_team_score(long team_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized && team_index >= 0 && team_index < k_multiplayer_team_count && game_results_globals.results.teams[team_index].exists)
	{
		result = game_results_globals.results.teams[team_index].score;
	}

	return result;
}

long game_results_get_final_player_standing(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 1973, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				if (game_results_globals.results.game_variant.game_engine_flags.test(_game_engine_teams_enabled_bit))
				{
					long team_index = game_results_globals.results.players[player_absolute_index].configuration.team_index;
					if (team_index == NONE)
					{
						result = NONE;
					}
					else if (team_index >= 0 && team_index < k_maximum_teams)
					{
						if (game_results_globals.results.teams[team_index].exists)
						{
							result = game_results_globals.results.teams[team_index].standing;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("game:results: unable to return player [#%d] place in team game because player's team [#%d] does not exist", player_absolute_index, team_index));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("game:results: unable to return player [#%d] place because player's team index [#%d] is invalid", player_absolute_index, team_index));
					}
				}
				else
				{
					result = game_results_globals.results.players[player_absolute_index].standing;
				}
			}
		}
	}

	return result;
}

long game_results_get_final_team_standing(long team_index)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = 0;
	if (game_results->initialized && game_results->finalized && team_index >= 0 && team_index < k_multiplayer_team_count && game_results_globals.results.teams[team_index].exists)
	{
		result = game_results_globals.results.teams[team_index].standing;
	}

	return result;
}

wchar_t *game_results_get_final_player_name(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	wchar_t *result = L"";
	if (game_results->initialized && game_results->finalized)
	{
		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 2050, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				result = game_results_globals.results.players[player_absolute_index].configuration.name;
			}
		}
	}

	return result;
}

s_player_identifier *game_results_get_final_player_identifier(long player_absolute_index)
{
	c_game_results *game_results = &game_results_globals.results;
	s_player_identifier *result = NULL;
	if (game_results->initialized && game_results->finalized)
	{
		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 2072, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				result = &game_results_globals.results.players[player_absolute_index].identifier;
			}
		}
	}

	return result;
}

long game_results_get_final_player_team_index(long player_absolute_index)
{
	long team_index = NONE;
	if (game_results_get_game_finalized())
	{
		if (player_absolute_index != NONE)
		{
			match_assert(THIS_FILE, 2093, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				team_index = game_results_globals.results.players[player_absolute_index].configuration.team_index;
			}
		}
	}

	return team_index;
}

void game_results_get_final_player_appearance(long player_absolute_index, s_player_appearance *out_player_appearance)
{
	match_assert(THIS_FILE, 2109, out_player_appearance);

	bool found_appearance = false;
	if (game_results_get_game_finalized() && player_absolute_index != NONE)
	{
		match_assert(THIS_FILE, 2116, player_absolute_index>=0 && player_absolute_index<NUMBEROF(game_results_globals.results.players));

		if (game_results_globals.results.players[player_absolute_index].exists)
		{
			*out_player_appearance = game_results_globals.results.players[player_absolute_index].configuration.appearance;
			found_appearance = true;
		}
	}

	if (!found_appearance)
	{
		player_appearance_initialize(out_player_appearance);
	}
}

void game_results_player_vs_player_statistic_increment(long subject_player_absolute_index, long reference_player_absolute_index, e_game_results_player_vs_player_statistic statistic, long amount)
{
	match_assert(THIS_FILE, 2161, statistic>=0 && statistic<k_game_results_player_vs_player_statistic_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 2164, game_results_player_exists(subject_player_absolute_index));
		match_assert(THIS_FILE, 2165, game_results_player_exists(reference_player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player_vs_player[subject_player_absolute_index][reference_player_absolute_index].statistics[statistic];
		long minimum = g_game_results_player_vs_player_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_player_vs_player_statistic_definitions[statistic].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

void game_results_damage_statistic_increment(long player_absolute_index, e_game_results_damage_statistic statistic, e_game_results_tracked_damage_type damage_type, long amount)
{
	match_assert(THIS_FILE, 2183, statistic>=0 && statistic<k_game_results_damage_statistic_count);
	match_assert(THIS_FILE, 2184, damage_type>=0 && damage_type<k_game_results_tracked_damage_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 2188, game_results_player_exists(player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].damage[damage_type].statistics[statistic];
		long minimum = g_game_results_damage_statistic_definitions[statistic].minimum_value;
		long maximum = g_game_results_damage_statistic_definitions[statistic].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

void game_results_medal_increment(long player_absolute_index, e_game_results_medal medal, long amount)
{
	match_assert(THIS_FILE, 2262, medal>=0 && medal<k_game_results_medal_count);

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		match_assert(THIS_FILE, 2266, game_results_player_exists(player_absolute_index));

		s_integer_statistic *integer_statistic = &game_results_globals.results.statistics.player[player_absolute_index].medals[medal];
		long minimum = g_game_results_medal_statistic_definitions[medal].minimum_value;
		long maximum = g_game_results_medal_statistic_definitions[medal].maximum_value;
		integer_statistic->value = PIN(integer_statistic->value + amount, minimum, maximum);
	}
}

void game_results_insert_event(s_game_results_event const *event)
{
	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		long event_index = game_results_globals.next_game_event_index;
		match_assert(THIS_FILE, 2286, event);
		match_assert(THIS_FILE, 2287, event_index>=0&&event_index<NUMBEROF(game_results_globals.results.events.events));
		match_assert(THIS_FILE, 2288, event->type>_game_results_event_type_none&&event->type<k_game_results_event_type_count);

		game_results_globals.results.events.events[event_index] = *event;
		game_results_globals.next_game_event_index = (event_index + 1) % NUMBEROF(game_results_globals.results.events.events);
	}
}

bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count)
{
	bool success = true;
	match_assert(THIS_FILE, 2517, statistics_count==statistic_definitions_count);

	bitstream->push_structure("statistics-update", NONE, 0);
	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		statistic_updates[statistics_index].valid = bitstream->read_bool("statistic-valid");
		if (statistic_updates[statistics_index].valid)
		{
			long value = bitstream->read_integer(statistic_definitions[statistics_index].name, statistic_definitions[statistics_index].encoding_bits);
			value += statistic_definitions[statistics_index].minimum_value;
			if (value > statistic_definitions[statistics_index].maximum_value)
			{
				NETWORK_EVENT(_network_event_level_warning, ("game:results: statistics value %d exceeded maximum %d for statistics %s, failing message decode", value, statistic_definitions[statistics_index].maximum_value, statistic_definitions[statistics_index].name));
			}

			success = success && value <= statistic_definitions[statistics_index].maximum_value;
			statistic_updates[statistics_index].value = value;
		}
	}
	bitstream->pop_structure("statistics-update", NONE);

	return success;
}

bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count)
{
	bool valid = false;
	match_assert(THIS_FILE, 2916, statistics_count==statistics_update_count);

	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		if (current_statistics[statistics_index].value != previous_statistics[statistics_index].value)
		{
			statistics_update[statistics_index].valid = true;
			statistics_update[statistics_index].value = current_statistics[statistics_index].value;
			valid = true;
		}
		else
		{
			statistics_update[statistics_index].valid = false;
			match_assert(THIS_FILE, 2929, statistics_update[statistics_index].value==0);
		}
	}

	return valid;
}

void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count)
{
	match_assert(THIS_FILE, 3109, statistics_update_count==statistics_count);

	for (long statistics_index = 0; statistics_index < statistics_update_count; statistics_index++)
	{
		if (statistics_update[statistics_index].valid)
		{
			statistics[statistics_index].value = statistics_update[statistics_index].value;
		}
	}
}

void game_results_get_final_sorted_players_and_teams(long *const player_absolute_indices, long *player_count, long *const team_indices, long *team_count)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 3302, player_count);
	match_assert(THIS_FILE, 3303, team_count);

	if (game_results->initialized && game_results->finalized)
	{
		long player_absolute_index = 0;
		*player_count = 0;
		for (player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			if (game_results_globals.results.players[player_absolute_index].exists)
			{
				player_absolute_indices[(*player_count)++] = player_absolute_index;
			}
		}
		qsort_4byte(player_absolute_indices, *player_count, game_results_sort_players, NULL);

		long team_index = 0;
		*team_count = 0;
		for (team_index = 0; team_index < k_maximum_teams; team_index++)
		{
			if (game_results_globals.results.teams[team_index].exists)
			{
				team_indices[(*team_count)++] = team_index;
			}
		}
		qsort_4byte(team_indices, *team_count, game_results_sort_teams, NULL);
	}
	else
	{
		*player_count = 0;
		*team_count = 0;
	}
}

bool game_results_sort_players(long player_absolute_index_a, long player_absolute_index_b, void const *compare_data)
{
	long compare_result = 0;

	if ((compare_result = game_results_globals.results.players[player_absolute_index_a].standing - game_results_globals.results.players[player_absolute_index_b].standing) == 0)
	{
		compare_result = game_results_globals.results.players[player_absolute_index_b].score - game_results_globals.results.players[player_absolute_index_a].score;
	}

	return compare_result > 0;
}

bool game_results_sort_teams(long team_a, long team_b, void const *compare_data)
{
	long compare_result = 0;

	if ((compare_result = game_results_globals.results.teams[team_a].standing - game_results_globals.results.teams[team_b].standing) == 0)
	{
		compare_result = game_results_globals.results.teams[team_b].score - game_results_globals.results.teams[team_a].score;
	}

	return compare_result > 0;
}

long c_game_results::get_host_machine_index(void) const
{
	long host_machine_index = NONE;
	for (unsigned long machine_index = 0; machine_index < k_maximum_machines && host_machine_index == NONE; machine_index++)
	{
		s_game_results_machine_data const *machine_data = &machines[machine_index];
		if (machine_data->exists && machine_data->host)
		{
			host_machine_index = machine_index;
		}
	}

	return host_machine_index;
}

bool c_game_results::validate(void) const
{
	bool valid = true;
	valid = valid && initialized;

	unsigned long machine_referenced_mask = 0;
	for (long player_index = 0; player_index < NUMBEROF(players); player_index++)
	{
		s_game_results_player_data const *player_data = &players[player_index];
		if (player_data->exists)
		{
			long machine_index = player_data->machine_index;
			if (machine_index != NONE)
			{
				SET_BIT(machine_referenced_mask, machine_index, true);
			}
		}
	}

	{
		long host_count = 0;
		for (long machine_index = 0; machine_index < NUMBEROF(machines); machine_index++)
		{
			s_game_results_machine_data const *machine_data = &machines[machine_index];
			valid = valid && machine_data->exists == TEST_BIT(machine_referenced_mask, machine_index);
			if (machine_data->exists && machine_data->host)
			{
				host_count++;
			}
		}

		valid = valid && host_count <= 1;
	}

	return valid;
}

static bool game_results_player_exists(long player_absolute_index)
{
	match_assert(THIS_FILE, 3589, player_absolute_index>=0&&player_absolute_index<NUMBEROF(game_results_globals.results.players));

	return game_results_globals.results.players[player_absolute_index].exists;
}

static bool game_results_team_exists(long team_index)
{
	return game_results_globals.results.teams[team_index].exists;
}

#ifndef TAG_BUILD
/* the name is ours; interface/user_interface_widget_text_entry.cpp uses it, too */
#endif

#undef memset

void game_results_initialize(void)
{
	memset(&game_results_globals, 0, sizeof(game_results_globals));

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results initialized"));

	game_results_initialize_statistic_definitions(k_game_results_statistic_count, g_game_results_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_damage_statistic_count, g_game_results_damage_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_player_vs_player_statistic_count, g_game_results_player_vs_player_statistic_definitions);
	game_results_initialize_statistic_definitions(k_game_results_medal_count, g_game_results_medal_statistic_definitions);
}

void game_results_dispose(void)
{
	memset(&game_results_globals, 0, sizeof(game_results_globals));

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results disposed"));
}

void game_results_incremental_update_encode(c_bitstream *bitstream, s_game_results_incremental_update const *incremental_update)
{
	bitstream->push_structure("game-result-update", NONE, 0);

	bitstream->write_bool("started", incremental_update->started);
	if (incremental_update->started)
	{
		bitstream->write_raw_data("start-time", &incremental_update->start_time, SIZEOF_BITS(incremental_update->start_time));
	}
	bitstream->write_bool("finalized", incremental_update->finalized);
	if (incremental_update->finalized)
	{
		bitstream->write_raw_data("finish-time", &incremental_update->finish_time, SIZEOF_BITS(incremental_update->finish_time));
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update const *player_data_update = &incremental_update->players[absolute_player_index];

		bitstream->write_bool("player-valid", player_data_update->valid);
		if (player_data_update->valid)
		{
			bitstream->write_bool("player-data-valid", player_data_update->data_valid);
			if (player_data_update->data_valid)
			{
				bitstream->write_raw_data("player-data", &player_data_update->data, SIZEOF_BITS(player_data_update->data));
			}
			else
			{
				bitstream->write_bool("player-exists", player_data_update->data.exists);
				bitstream->write_integer("player-standing", player_data_update->data.standing + 1, 5);
				bitstream->write_integer("player-ticks-played", player_data_update->data.ticks_played, 32);
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update const *team_data_update = &incremental_update->teams[team_index];

		bitstream->write_bool("team-valid", team_data_update->valid);
		if (team_data_update->valid)
		{
			bitstream->write_bool("team-data-valid", team_data_update->data_valid);
			if (team_data_update->data_valid)
			{
				bitstream->write_raw_data("team-data", &team_data_update->data, SIZEOF_BITS(team_data_update->data));
			}
			else
			{
				bitstream->write_bool("team-exists", team_data_update->data.exists);
				bitstream->write_integer("team-standing", team_data_update->data.standing + 1, 5);
				bitstream->write_signed_integer("team-score", team_data_update->data.score, SIZEOF_BITS(team_data_update->data.score));
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update const *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		bitstream->write_bool("player-statistics-valid", player_statistics_update->statistics_valid);
		if (player_statistics_update->statistics_valid)
		{
			game_results_statistics_encode(bitstream, player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}

		bitstream->write_bool("player-medals-valid", player_statistics_update->medals_valid);
		if (player_statistics_update->medals_valid)
		{
			game_results_statistics_encode(bitstream, player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), g_game_results_medal_statistic_definitions, NUMBEROF(g_game_results_medal_statistic_definitions));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			bitstream->write_bool("player-damage", player_statistics_update->damage[damage_index].valid);
			if (player_statistics_update->damage[damage_index].valid)
			{
				game_results_statistics_encode(bitstream, player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), g_game_results_damage_statistic_definitions, NUMBEROF(g_game_results_damage_statistic_definitions));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update const *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			bitstream->write_bool("player-vs-player-valid", player_vs_player_statistics_update->valid);
			if (player_vs_player_statistics_update->valid)
			{
				game_results_statistics_encode(bitstream, player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), g_game_results_player_vs_player_statistic_definitions, NUMBEROF(g_game_results_player_vs_player_statistic_definitions));
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update const *team_statistics_update = &incremental_update->statistics.teams[team_index];

		bitstream->write_bool("team-valid", team_statistics_update->valid);
		if (team_statistics_update->valid)
		{
			game_results_statistics_encode(bitstream, team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update const *machine_data_update = &incremental_update->machines[machine_index];

		bitstream->write_bool("machine-valid", machine_data_update->valid);
		if (machine_data_update->valid)
		{
			bitstream->write_raw_data("machine-identifier", &machine_data_update->data.identifier, SIZEOF_BITS(machine_data_update->data.identifier));
			bitstream->write_bool("machine-exists", machine_data_update->data.exists);
			bitstream->write_bool("machine-connected", machine_data_update->data.connected_to_host);
			bitstream->write_bool("machine-initial-host", machine_data_update->data.initial_host);
			bitstream->write_bool("machine-host", machine_data_update->data.host);
			bitstream->write_bool("machine-voluntary-quit", machine_data_update->data.voluntary_quit);
		}
	}

	bitstream->pop_structure("game-result-update", NONE);
}

bool game_results_incremental_update_decode(c_bitstream *bitstream, s_game_results_incremental_update *incremental_update)
{
	bool message_success = true;

	memset(incremental_update, 0, sizeof(*incremental_update));

	bitstream->push_structure("game-result-update", NONE, 0);

	incremental_update->started = bitstream->read_bool("started");
	if (incremental_update->started)
	{
		bitstream->read_raw_data("start-time", &incremental_update->start_time, SIZEOF_BITS(incremental_update->start_time));
	}
	incremental_update->finalized = bitstream->read_bool("finalized");
	if (incremental_update->finalized)
	{
		bitstream->read_raw_data("finish-time", &incremental_update->finish_time, SIZEOF_BITS(incremental_update->finish_time));
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update *player_data_update = &incremental_update->players[absolute_player_index];

		player_data_update->valid = bitstream->read_bool("player-valid");
		if (player_data_update->valid)
		{
			player_data_update->data_valid = bitstream->read_bool("player-data-valid");
			if (player_data_update->data_valid)
			{
				bitstream->read_raw_data("player-data", &player_data_update->data, SIZEOF_BITS(player_data_update->data));
			}
			else
			{
				player_data_update->data.exists = bitstream->read_bool("player-exists");
				player_data_update->data.standing = bitstream->read_integer("player-standing", 5) - 1;
				player_data_update->data.ticks_played = bitstream->read_integer("player-ticks-played", 32);
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update *team_data_update = &incremental_update->teams[team_index];

		team_data_update->valid = bitstream->read_bool("team-valid");
		if (team_data_update->valid)
		{
			team_data_update->data_valid = bitstream->read_bool("team-data-valid");
			if (team_data_update->data_valid)
			{
				bitstream->read_raw_data("team-data", &team_data_update->data, SIZEOF_BITS(team_data_update->data));
			}
			else
			{
				team_data_update->data.exists = bitstream->read_bool("team-exists");
				team_data_update->data.standing = bitstream->read_integer("team-standing", 5) - 1;
				team_data_update->data.score = bitstream->read_signed_integer("team-score", SIZEOF_BITS(team_data_update->data.score));
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		player_statistics_update->statistics_valid = bitstream->read_bool("player-statistics-valid");
		if (player_statistics_update->statistics_valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}

		player_statistics_update->medals_valid = bitstream->read_bool("player-medals-valid");
		if (player_statistics_update->medals_valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), g_game_results_medal_statistic_definitions, NUMBEROF(g_game_results_medal_statistic_definitions));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			player_statistics_update->damage[damage_index].valid = bitstream->read_bool("player-damage");
			if (player_statistics_update->damage[damage_index].valid)
			{
				message_success = message_success && game_results_statistics_decode(bitstream, player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), g_game_results_damage_statistic_definitions, NUMBEROF(g_game_results_damage_statistic_definitions));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			player_vs_player_statistics_update->valid = bitstream->read_bool("player-vs-player-valid");
			if (player_vs_player_statistics_update->valid)
			{
				message_success = message_success && game_results_statistics_decode(bitstream, player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), g_game_results_player_vs_player_statistic_definitions, NUMBEROF(g_game_results_player_vs_player_statistic_definitions));
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update *team_statistics_update = &incremental_update->statistics.teams[team_index];

		team_statistics_update->valid = bitstream->read_bool("team-valid");
		if (team_statistics_update->valid)
		{
			message_success = message_success && game_results_statistics_decode(bitstream, team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), g_game_results_statistic_definitions, NUMBEROF(g_game_results_statistic_definitions));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update *machine_data_update = &incremental_update->machines[machine_index];

		machine_data_update->valid = bitstream->read_bool("machine-valid");
		if (machine_data_update->valid)
		{
			bitstream->read_raw_data("machine-identifier", &machine_data_update->data.identifier, SIZEOF_BITS(machine_data_update->data.identifier));
			machine_data_update->data.exists = bitstream->read_bool("machine-exists");
			machine_data_update->data.connected_to_host = bitstream->read_bool("machine-connected");
			machine_data_update->data.initial_host = bitstream->read_bool("machine-initial-host");
			machine_data_update->data.host = bitstream->read_bool("machine-host");
			machine_data_update->data.voluntary_quit = bitstream->read_bool("machine-voluntary-quit");
		}
	}

	bitstream->pop_structure("game-result-update", NONE);

	message_success = message_success && !bitstream->error_occurred();

	return message_success;
}

void game_results_statistics_encode(c_bitstream *bitstream, s_integer_statistic_update const *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistics_definitions_count)
{
	match_assert(THIS_FILE, 2463, statistics_count==statistics_definitions_count);

	bitstream->push_structure("statistics-update", NONE, 0);
	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		bitstream->write_bool("statistic-valid", statistic_updates[statistics_index].valid);
		if (statistic_updates[statistics_index].valid)
		{
			long value = statistic_updates[statistics_index].value;

			if (value < statistic_definitions[statistics_index].minimum_value)
			{
				NETWORK_EVENT(_network_event_level_warning, ("game:results: statistics value %d below minimum %d for statistics %s, pinning value", value, statistic_definitions[statistics_index].minimum_value, statistic_definitions[statistics_index].name));
			}
			else if (value > statistic_definitions[statistics_index].maximum_value)
			{
				NETWORK_EVENT(_network_event_level_warning, ("game:results: statistics value %d exceeded maximum %d for statistics %s, pinning value", value, statistic_definitions[statistics_index].maximum_value, statistic_definitions[statistics_index].name));
			}

			value = PIN(value, statistic_definitions[statistics_index].minimum_value, statistic_definitions[statistics_index].maximum_value);

			match_assert(THIS_FILE, 2495, (statistic_definitions[statistics_index].maximum_value-statistic_definitions[statistics_index].minimum_value+1)<=(1<<statistic_definitions[statistics_index].encoding_bits));

			value -= statistic_definitions[statistics_index].minimum_value;
			bitstream->write_integer(statistic_definitions[statistics_index].name, value, statistic_definitions[statistics_index].encoding_bits);
		}
	}
	bitstream->pop_structure("statistics-update", NONE);
}

static bool game_results_get_player_position(long player_index, real_point3d *position_out)
{
	bool success = false;
	player_datum *player = NULL;
	long player_unit_index = NONE;
	match_assert(THIS_FILE, 3623, player_index != NONE);
	match_assert(THIS_FILE, 3209, position_out);

	player = player_get(player_index);
	if (player->unit_index != NONE)
	{
		player_unit_index = player->unit_index;
	}
	else if (player->dead_unit_index != NONE)
	{
		player_unit_index = player->dead_unit_index;
	}

	if (player_unit_index != NONE)
	{
		object_get_origin(player_unit_index, position_out);
		success = true;
	}

	return success;
}

void game_results_insert_carry_event(long player_index, e_game_results_event_carry_type carry_type, long weapon_index)
{
	match_assert(THIS_FILE, 2368, player_index != NONE);
	match_assert(THIS_FILE, 2369, IN_RANGE(carry_type, _game_results_event_carry_type_none+1, k_game_results_event_carry_type_count-1));

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		unsigned long current_time = system_seconds();
		/* an original bug: the unsigned subtraction is the wrong way around, so only events in the same second are dropped */
		if (game_results_globals.game_event_timer - current_time > 3)
		{
			bool position_query_success = true;
			s_game_results_event event = {};

			event.type = _game_results_event_type_carry;
			event.player_references[0] = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
			event.player_references[1] = NONE;
			event.time = system_seconds() - game_results_globals.results.start_time;
			event.data.carry.type = carry_type;
			event.data.carry.weapon_index = weapon_index;

			position_query_success = game_results_get_player_position(player_index, &event.data.carry.position);
			if (position_query_success)
			{
				game_results_insert_event(&event);
			}

			game_results_globals.game_event_timer = current_time;
		}
	}
}

void game_results_insert_score_event(long player_index, e_game_results_event_score_type score_type, long weapon_index)
{
	match_assert(THIS_FILE, 2336, player_index != NONE);
	match_assert(THIS_FILE, 2337, IN_RANGE(score_type, _game_results_event_score_type_none+1, k_game_results_event_score_type_count-1));

	if (game_results_get_game_recording() && !game_results_globals.recording_paused)
	{
		bool position_query_success = false;
		s_game_results_event event = {};

		event.type = _game_results_event_type_score;
		event.player_references[0] = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		event.player_references[1] = NONE;
		event.time = system_seconds() - game_results_globals.results.start_time;
		event.data.score.type = score_type;
		event.data.score.weapon_index = weapon_index;

		position_query_success = game_results_get_player_position(player_index, &event.data.score.position);
		if (position_query_success)
		{
			game_results_insert_event(&event);
		}
	}
}

#undef memcpy

void game_results_start_recording(void)
{
	if (game_is_playback())
	{
		return;
	}

	c_game_results *game_results = &game_results_globals.results;

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results start recording"));

	match_assert(THIS_FILE, 1311, !game_results_get_game_updating());
	match_assert(THIS_FILE, 1312, !game_results_get_game_recording());
	match_assert(THIS_FILE, 1313, game_results->initialized);

	game_results_globals.recording = true;
	game_results_globals.recording_paused = false;
	game_results_notify_player_indices_changed();
	game_results_notify_active_teams_changed();
}

void game_results_apply_incremental_update(s_game_results_incremental *current_state, s_game_results_incremental_update const *incremental_update)
{
	current_state->started = incremental_update->started;
	if (current_state->started)
	{
		current_state->start_time = incremental_update->start_time;
	}
	current_state->finalized = incremental_update->finalized;
	if (current_state->finalized)
	{
		current_state->finish_time = incremental_update->finish_time;
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update const *player_data_update = &incremental_update->players[absolute_player_index];
		s_game_results_player_data *current_player_data = &current_state->players[absolute_player_index];

		if (player_data_update->valid)
		{
			current_player_data->exists = player_data_update->data.exists;
			current_player_data->standing = player_data_update->data.standing;
			current_player_data->ticks_played = player_data_update->data.ticks_played;
			if (player_data_update->data_valid)
			{
				*current_player_data = player_data_update->data;
			}
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update const *team_data_update = &incremental_update->teams[team_index];
		s_game_results_team_data *current_team_data = &current_state->teams[team_index];

		if (team_data_update->valid)
		{
			current_team_data->exists = team_data_update->data.exists;
			current_team_data->standing = team_data_update->data.standing;
			current_team_data->score = team_data_update->data.score;
			if (team_data_update->data_valid)
			{
				*current_team_data = team_data_update->data;
			}
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_statistics_update const *player_statistics_update = &incremental_update->statistics.players[absolute_player_index];

		if (player_statistics_update->statistics_valid)
		{
			game_results_apply_incremental_statistics_update(player_statistics_update->statistics, NUMBEROF(player_statistics_update->statistics), current_state->statistics.player[absolute_player_index].statistics, NUMBEROF(current_state->statistics.player[absolute_player_index].statistics));
		}

		if (player_statistics_update->medals_valid)
		{
			game_results_apply_incremental_statistics_update(player_statistics_update->medals, NUMBEROF(player_statistics_update->medals), current_state->statistics.player[absolute_player_index].medals, NUMBEROF(current_state->statistics.player[absolute_player_index].medals));
		}

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			if (player_statistics_update->damage[damage_index].valid)
			{
				game_results_apply_incremental_statistics_update(player_statistics_update->damage[damage_index].statistics, NUMBEROF(player_statistics_update->damage[damage_index].statistics), current_state->statistics.player[absolute_player_index].damage[damage_index].statistics, NUMBEROF(current_state->statistics.player[absolute_player_index].damage[damage_index].statistics));
			}
		}
	}

	long player_vs_player_index = 0;
	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			s_game_results_player_vs_player_statistics_update const *player_vs_player_statistics_update = &incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index];

			if (player_vs_player_statistics_update->valid)
			{
				for (long statistics_index = 0; statistics_index < k_game_results_player_vs_player_statistic_count; statistics_index++)
				{
					game_results_apply_incremental_statistics_update(player_vs_player_statistics_update->statistics, NUMBEROF(player_vs_player_statistics_update->statistics), current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics, NUMBEROF(current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics));
				}
			}
			player_vs_player_index++;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_statistics_update const *team_statistics_update = &incremental_update->statistics.teams[team_index];

		if (team_statistics_update->valid)
		{
			game_results_apply_incremental_statistics_update(team_statistics_update->statistics, NUMBEROF(team_statistics_update->statistics), current_state->statistics.team[team_index].statistics, NUMBEROF(current_state->statistics.team[team_index].statistics));
		}
	}

	for (long machine_index = 0; machine_index < k_maximum_players; machine_index++)
	{
		s_game_results_machine_data_update const *machine_data_update = &incremental_update->machines[machine_index];
		s_game_results_machine_data *current_machine_data = &current_state->machines[machine_index];

		if (machine_data_update->valid)
		{
			*current_machine_data = machine_data_update->data;
		}
	}
}

void game_results_set_incremental(s_game_results_incremental const *incremental_state)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 2425, game_results_get_game_updating());

	if (!game_results->finalized)
	{
		game_results->started = incremental_state->started;
		game_results->start_time = incremental_state->start_time;
		game_results->finished = incremental_state->finished;
		game_results->finish_time = incremental_state->finish_time;
		memcpy(game_results->players, incremental_state->players, sizeof(game_results->players));
		game_results->statistics = incremental_state->statistics;
		memcpy(game_results->teams, incremental_state->teams, sizeof(game_results->teams));
		memcpy(game_results->machines, incremental_state->machines, sizeof(game_results->machines));

		if (incremental_state->finalized)
		{
			NETWORK_EVENT(_network_event_level_message, ("game:results: game_results_set_incremental(): called with the finalized results, finalizing game results"));

#ifndef TAG_BUILD
			game_results_finalize();
#endif
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("game:results: game_results_set_incremental(): called to set incremental when results are already finalized, ignoring incremental"));
	}
}

void game_results_get_incremental(s_game_results_incremental *incremental_state)
{
	c_game_results *game_results = &game_results_globals.results;

	memset(incremental_state, 0, sizeof(*incremental_state));
	incremental_state->started = game_results_globals.results.started;
	if (incremental_state->started)
	{
		incremental_state->start_time = game_results->start_time;
	}

	incremental_state->finished = game_results->finished;
	if (incremental_state->finished)
	{
		incremental_state->finish_time = game_results->finish_time;
	}

	incremental_state->finalized = game_results->finalized;
	memcpy(incremental_state->players, game_results->players, sizeof(incremental_state->players));
	incremental_state->statistics = game_results->statistics;
	memcpy(incremental_state->teams, game_results->teams, sizeof(incremental_state->teams));
	memcpy(incremental_state->machines, game_results->machines, sizeof(incremental_state->machines));
}

#undef memcmp

#include "game/game_time.h"

struct s_game_results_sink;
struct s_game_results_sink_vtable
{
	void *unknown[144];
	void (*set_player_time)(s_game_results_sink *, long player_index, real seconds);
};

struct s_game_results_sink
{
	s_game_results_sink_vtable *vtable;
};

// Partial host interface. Slot 10 supplies the receiver for per-player elapsed time.
struct s_game_results_host
{
	virtual void unknown_0() = 0;
	virtual void unknown_1() = 0;
	virtual void unknown_2() = 0;
	virtual void unknown_3() = 0;
	virtual void unknown_4() = 0;
	virtual void unknown_5() = 0;
	virtual void unknown_6() = 0;
	virtual void unknown_7() = 0;
	virtual void unknown_8() = 0;
	virtual void unknown_9() = 0;
	virtual s_game_results_sink *get_game_results() = 0;
};

extern s_game_results_host *g_game_results_host;

__declspec(noinline) long c_game_results::add_machine(s_machine_identifier const *machine_identifier)
{
	long machine_index = NONE;
	match_assert(THIS_FILE, 3357, get_machine_index(machine_identifier)==NONE);

	for (long test_machine_index = 0; test_machine_index < NUMBEROF(machines); test_machine_index++)
	{
		if (!machines[test_machine_index].exists)
		{
			machine_index = test_machine_index;
			break;
		}
	}

	if (machine_index != NONE)
	{
		memset(&machines[machine_index], 0, sizeof(machines[machine_index]));
		machines[machine_index].exists = true;
		machines[machine_index].identifier = *machine_identifier;
	}

	return machine_index;
}

s_machine_identifier const *c_game_results::get_local_machine_identifier(void) const
{
#ifdef TAG_BUILD
	return NULL;
#else
	return (s_machine_identifier const *)transport_unique_identifier_get();
#endif
}

long c_game_results::get_local_machine_index(void) const
{
	s_machine_identifier const *local_machine_identifier = get_local_machine_identifier();
	return get_machine_index(local_machine_identifier);
}

long c_game_results::get_machine_index(s_machine_identifier const *machine_identifier) const
{
	long result = NONE;
	for (unsigned long machine_index = 0; machine_index < k_maximum_machines && result == NONE; machine_index++)
	{
		s_game_results_machine_data const *machine_data = &machines[machine_index];
		if (machine_data->exists && memcmp(machine_data, machine_identifier, sizeof(s_machine_identifier)) == 0)
		{
			result = machine_index;
		}
	}

	return result;
}

void game_results_clear(void)
{
	memset(&game_results_globals.results, 0, sizeof(game_results_globals.results));
	game_results_globals.next_game_event_index = 0;
	game_results_globals.game_event_timer = system_seconds();

	NETWORK_EVENT(_network_event_level_message, ("game:results: game results cleared"));
}

static void game_results_set_host(long host_machine_index)
{
	c_game_results *game_results = &game_results_globals.results;
	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data *machine_data = &game_results->machines[machine_index];
		if (machine_data->exists)
		{
			machine_data->host = machine_index == host_machine_index;
		}
	}
}

void game_results_calculate_incremental_update(s_game_results_incremental const *previous_state, s_game_results_incremental const *current_state, s_game_results_incremental_update *incremental_update)
{
	memset(incremental_update, 0, sizeof(*incremental_update));

	incremental_update->started = current_state->started;
	if (incremental_update->started)
	{
		incremental_update->start_time = current_state->start_time;
	}
	incremental_update->finalized = current_state->finalized;
	if (incremental_update->finalized)
	{
		incremental_update->finish_time = current_state->finish_time;
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		s_game_results_player_data_update *player_data_update = &incremental_update->players[absolute_player_index];
		s_game_results_player_data const *current_player_data = &current_state->players[absolute_player_index];
		s_game_results_player_data const *previous_player_data = &previous_state->players[absolute_player_index];

		if (memcmp(current_player_data, previous_player_data, sizeof(*current_player_data)) != 0)
		{
			player_data_update->valid = true;
			player_data_update->data.exists = current_player_data->exists;
			player_data_update->data.standing = current_player_data->standing;
			player_data_update->data.ticks_played = current_player_data->ticks_played;

			s_game_results_player_data compare_data = *previous_player_data;
			compare_data.exists = current_player_data->exists;
			compare_data.standing = current_player_data->standing;
			compare_data.ticks_played = current_player_data->ticks_played;

			if (memcmp(&compare_data, current_player_data, sizeof(compare_data)) != 0)
			{
				player_data_update->data = *current_player_data;
				player_data_update->data_valid = true;
			}
		}
		else
		{
			player_data_update->valid = false;
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		s_game_results_team_data_update *team_data_update = &incremental_update->teams[team_index];
		s_game_results_team_data const *current_team_data = &current_state->teams[team_index];
		s_game_results_team_data const *previous_team_data = &previous_state->teams[team_index];

		if (memcmp(current_team_data, previous_team_data, sizeof(*current_team_data)) != 0)
		{
			team_data_update->valid = true;
			team_data_update->data.exists = current_team_data->exists;
			team_data_update->data.standing = current_team_data->standing;
			team_data_update->data.score = current_team_data->score;

			s_game_results_team_data compare_data = *previous_team_data;
			compare_data.exists = current_team_data->exists;
			compare_data.standing = current_team_data->standing;
			compare_data.score = current_team_data->score;

			if (memcmp(&compare_data, current_team_data, sizeof(compare_data)) != 0)
			{
				team_data_update->data = *current_team_data;
				team_data_update->data_valid = true;
			}
		}
		else
		{
			team_data_update->valid = false;
		}
	}

	for (long absolute_player_index = 0; absolute_player_index < k_maximum_players; absolute_player_index++)
	{
		incremental_update->statistics.players[absolute_player_index].statistics_valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.player[absolute_player_index].statistics,
			previous_state->statistics.player[absolute_player_index].statistics,
			NUMBEROF(current_state->statistics.player[absolute_player_index].statistics),
			incremental_update->statistics.players[absolute_player_index].statistics,
			NUMBEROF(incremental_update->statistics.players[absolute_player_index].statistics));

		incremental_update->statistics.players[absolute_player_index].medals_valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.player[absolute_player_index].medals,
			previous_state->statistics.player[absolute_player_index].medals,
			NUMBEROF(current_state->statistics.player[absolute_player_index].medals),
			incremental_update->statistics.players[absolute_player_index].medals,
			NUMBEROF(incremental_update->statistics.players[absolute_player_index].medals));

		for (long damage_index = 0; damage_index < k_game_results_tracked_damage_count; damage_index++)
		{
			match_assert(THIS_FILE, 3044, damage_index<NUMBEROF(current_state->statistics.player[absolute_player_index].damage));
			match_assert(THIS_FILE, 3045, damage_index<NUMBEROF(incremental_update->statistics.players[absolute_player_index].damage));

			incremental_update->statistics.players[absolute_player_index].damage[damage_index].valid = game_results_calculate_incremental_statistics_update(
				current_state->statistics.player[absolute_player_index].damage[damage_index].statistics,
				previous_state->statistics.player[absolute_player_index].damage[damage_index].statistics,
				NUMBEROF(current_state->statistics.player[absolute_player_index].damage[damage_index].statistics),
				incremental_update->statistics.players[absolute_player_index].damage[damage_index].statistics,
				NUMBEROF(incremental_update->statistics.players[absolute_player_index].damage[damage_index].statistics));
		}
	}

	for (long a_absolute_player_index = 0; a_absolute_player_index < k_maximum_players; a_absolute_player_index++)
	{
		for (long b_absolute_player_index = 0; b_absolute_player_index < k_maximum_players; b_absolute_player_index++)
		{
			incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].valid = game_results_calculate_incremental_statistics_update(
				current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				previous_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				NUMBEROF(current_state->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics),
				incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics,
				NUMBEROF(incremental_update->statistics.player_vs_player[a_absolute_player_index][b_absolute_player_index].statistics));
		}
	}

	for (long team_index = 0; team_index < k_maximum_teams; team_index++)
	{
		incremental_update->statistics.teams[team_index].valid = game_results_calculate_incremental_statistics_update(
			current_state->statistics.team[team_index].statistics,
			previous_state->statistics.team[team_index].statistics,
			NUMBEROF(current_state->statistics.team[team_index].statistics),
			incremental_update->statistics.teams[team_index].statistics,
			NUMBEROF(incremental_update->statistics.teams[team_index].statistics));
	}

	for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
	{
		s_game_results_machine_data_update *machine_data_update = &incremental_update->machines[machine_index];
		s_game_results_machine_data const *current_machine_data = &current_state->machines[machine_index];
		s_game_results_machine_data const *previous_machine_data = &previous_state->machines[machine_index];

		if (memcmp(current_machine_data, previous_machine_data, sizeof(*current_machine_data)) != 0)
		{
			machine_data_update->data = *current_machine_data;
			machine_data_update->valid = true;
		}
		else
		{
			machine_data_update->valid = false;
		}
	}
}

void game_results_notify_player_indices_changed(void)
{
	if (game_results_get_game_recording() && !game_results_get_game_finalized())
	{
		c_game_results *game_results = &game_results_globals.results;
		long old_player_indices_to_new[k_maximum_players];
		long new_player_indices_to_old[k_maximum_players];

		match_assert(THIS_FILE, 1416, game_results->validate());

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			new_player_indices_to_old[player_index] = NONE;
			old_player_indices_to_new[player_index] = NONE;
		}

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
			if (player)
			{
				for (long old_player_index = 0; old_player_index < k_maximum_players; old_player_index++)
				{
					if (game_results->players[old_player_index].exists &&
						memcmp(&player->player_identifier, &game_results->players[old_player_index].identifier, sizeof(s_player_identifier)) == 0)
					{
						if (old_player_indices_to_new[old_player_index] == NONE)
						{
							old_player_indices_to_new[old_player_index] = player_index;
							new_player_indices_to_old[player_index] = old_player_index;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_error, ("game:results: two players found to have same player identifiers [#%d], [#%d]", player_index, old_player_indices_to_new[old_player_index]));
						}

						break;
					}
				}
			}
		}

		{
			s_game_results_player_data old_players[k_maximum_players];

			memcpy(old_players, game_results->players, sizeof(old_players));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				player_datum const *player = (player_datum const *)datum_try_and_get_absolute(player_data, player_index);
				if (player)
				{
					long old_player_index = new_player_indices_to_old[player_index];
					if (old_player_index == NONE)
					{
						game_results->players[player_index].exists = true;
						game_results->players[player_index].identifier = player->player_identifier;
						game_results->players[player_index].configuration = player->configuration;
						game_results->players[player_index].standing = NONE;
						game_results->players[player_index].machine_index = NONE;
						game_results->players[player_index].ticks_played = 0;
						if (g_game_results_host && g_game_results_host->get_game_results())
						{
							s_game_results_sink *sink = g_game_results_host->get_game_results();
							sink->vtable->set_player_time(sink, player_index, game_ticks_to_seconds((real)game_results->players[player_index].ticks_played));
						}
					}
					else
					{
						game_results->players[player_index] = old_players[old_player_index];
					}
				}
			}
		}

		{
			s_game_results_player_statistics old_player[k_maximum_players];

			memcpy(old_player, game_results->statistics.player, sizeof(old_player));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				long old_player_index = new_player_indices_to_old[player_index];
				if (old_player_index == NONE)
				{
					memset(&game_results->statistics.player[player_index], 0, sizeof(game_results->statistics.player[player_index]));
				}
				else
				{
					game_results->statistics.player[player_index] = old_player[old_player_index];
				}
			}
		}

		{
			s_game_results_player_vs_player_statistics old_player_vs_player[k_maximum_players][k_maximum_players];

			memcpy(old_player_vs_player, game_results->statistics.player_vs_player, sizeof(old_player_vs_player));

			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				for (long opponent_player_index = 0; opponent_player_index < k_maximum_players; opponent_player_index++)
				{
					long old_opponent_player_index = new_player_indices_to_old[opponent_player_index];
					long old_player_index = new_player_indices_to_old[player_index];
					if (old_opponent_player_index != NONE && old_player_index != NONE)
					{
						memcpy(&game_results->statistics.player_vs_player[player_index][opponent_player_index], &old_player_vs_player[old_player_index][old_opponent_player_index], sizeof(game_results->statistics.player_vs_player[player_index][opponent_player_index]));
					}
					else
					{
						memset(&game_results->statistics.player_vs_player[player_index][opponent_player_index], 0, sizeof(game_results->statistics.player_vs_player[player_index][opponent_player_index]));
					}
				}
			}
		}

		for (long event_index = 0; event_index < NUMBEROF(game_results->events.events); event_index++)
		{
			s_game_results_event *event = &game_results->events.events[event_index];
			for (long player_reference_index = 0; player_reference_index < 2; player_reference_index++)
			{
				long old_player_index = event->player_references[player_reference_index];
				if (old_player_index != NONE && old_player_index >= 0 && old_player_index < k_maximum_players)
				{
					event->player_references[player_reference_index] = (char)old_player_indices_to_new[old_player_index];
				}
				else
				{
					event->player_references[player_reference_index] = NONE;
				}
			}
		}

		game_results->fixup_player_machine_references();

		match_assert(THIS_FILE, 1580, game_results->validate());
	}
}

void game_results_initialize_for_new_map(void)
{
	NETWORK_EVENT(_network_event_level_status, ("game:results: game results initialized for new map"));

	game_results_clear();

	if (game_engine_running())
	{
		game_options const *game_options = game_options_get();
		c_game_results *game_results = &game_results_globals.results;
		match_assert(THIS_FILE, 468, !game_results->initialized);

		game_results->game_instance = game_options->game_instance;
		game_results->game_instance = game_options->game_instance;
		game_results->game_variant = game_options->game_variant;
		game_results->map_id = game_options->map_id;
		memcpy(game_results->scenario_path, game_options->scenario_path, sizeof(game_results->scenario_path));

		for (long player_index = 0; player_index < NUMBEROF(game_options->players); player_index++)
		{
			game_player_options const *option_player = &game_options->players[player_index];
			s_game_results_player_data *result_player = &game_results->players[player_index];

			result_player->exists = option_player->valid;
			if (result_player->exists)
			{
				memcpy(&result_player->identifier, &option_player->player_identifier, sizeof(result_player->identifier));
				result_player->configuration = option_player->configuration;
				result_player->machine_index = (char)game_results->get_machine_index(&option_player->machine_identifier);
				if (result_player->machine_index == NONE)
				{
					result_player->machine_index = (char)game_results->add_machine(&option_player->machine_identifier);
				}
				match_assert(THIS_FILE, 498, result_player->machine_index!=NONE);

				NETWORK_EVENT(_network_event_level_message, ("game:results: player #%d id %s clan %s team %d ",
					player_index,
					player_identifier_get_string(&result_player->identifier),
					clan_identifier_get_string(&result_player->configuration.clan),
					result_player->configuration.team_index));
			}
		}

		game_results->team_game = game_results->game_variant.game_engine_flags.test(_game_engine_teams_enabled_bit);
		if (game_results->team_game)
		{
			for (long player_index = 0; player_index < NUMBEROF(game_results->players); player_index++)
			{
				s_game_results_player_data const *result_player = &game_results->players[player_index];
				if (result_player->exists)
				{
					long team_index = result_player->configuration.team_index;
					if (team_index != NONE)
					{
						match_assert(THIS_FILE, 525, team_index>=0 && team_index<k_maximum_teams);

						if (!game_results->teams[team_index].exists)
						{
							game_results->teams[team_index].exists = true;
							game_results->teams[team_index].standing = NONE;
							game_results->teams[team_index].score = 0;
							clan_identifier_invalidate(&game_results->teams[team_index].clan_identifier);
							game_results->teams[team_index].clan_experience = NONE;
							game_results->teams[team_index].clan_skill_level = NONE;
						}
					}
				}
			}

			for (long team_index = 0; team_index < NUMBEROF(game_results->teams); team_index++)
			{
				s_game_results_team_data const *result_team_data = &game_results->teams[team_index];
				if (result_team_data->exists)
				{
					NETWORK_EVENT(_network_event_level_message, ("game:results: team #%d clan %s exp %d skill %d",
						team_index,
						clan_identifier_get_string(&result_team_data->clan_identifier),
						result_team_data->clan_experience,
						result_team_data->clan_skill_level));
				}
			}
		}

		{
#ifdef TAG_BUILD
			bool local_machine_is_host = true;
#else
			s_machine_identifier const *local_machine_identifier = game_results->get_local_machine_identifier();
			bool local_machine_is_host = simulation_get_machine_is_host(local_machine_identifier);
#endif
			for (long machine_index = 0; machine_index < NUMBEROF(game_results->machines); machine_index++)
			{
				s_game_results_machine_data *result_machine = &game_results->machines[machine_index];
				if (result_machine->exists)
				{
#ifndef TAG_BUILD
					result_machine->host = simulation_get_machine_is_host(&game_results->machines[machine_index].identifier);
#endif
					result_machine->initial_host = result_machine->host;
					if (local_machine_is_host)
					{
						if (result_machine->host)
						{
							result_machine->connected_to_host = true;
						}
#ifndef TAG_BUILD
						else
						{
							result_machine->connected_to_host = simulation_get_machine_connectivity(&game_results->machines[machine_index].identifier);
						}
#endif
					}
					else
					{
						if (result_machine->host)
						{
#ifndef TAG_BUILD
							result_machine->connected_to_host = simulation_get_machine_connectivity(&game_results->machines[machine_index].identifier);
#endif
						}
						else
						{
							result_machine->connected_to_host = false;
						}
					}
				}
			}
		}

		game_results->initialized = true;
		match_assert(THIS_FILE, 612, game_results->validate());

		NETWORK_EVENT(_network_event_level_status, ("game:results: game results initialized from game options"));

		if (game_is_authoritative())
		{
			game_results_start_recording();
		}
	}
}

void game_results_set_game_finished(void)
{
	c_game_results *game_results = &game_results_globals.results;
	long host_machine_index = game_results->get_host_machine_index();
	match_assert(THIS_FILE, 1280, game_results->initialized);
	match_assert(THIS_FILE, 1281, !game_results->finished);

	game_results->finished = true;
	game_results->finish_time = system_seconds();
	if (host_machine_index == NONE)
	{
		game_results_set_host(game_results->get_local_machine_index());
	}
}

e_map_id game_results_get_map_id(void)
{
	return game_results_globals.results.map_id;
}

void game_results_render(void)
{
}


struct s_game_campaign_results_stat_globals
{
	long version;
	long active;
	unsigned long start_seconds;
	byte unknownC[0x3F74];
};

static s_game_campaign_results_stat_globals *campaign_stat_globals;
static void *campaign_stat_entries[8];

#pragma push_macro("memset")
#undef memset
void game_campaign_results_stat_initialize(void)
{
	campaign_stat_globals = (s_game_campaign_results_stat_globals *)game_state_malloc("game campaign results stat globals", NULL, sizeof(*campaign_stat_globals));
	memset(campaign_stat_globals, 0, sizeof(*campaign_stat_globals));
	campaign_stat_globals->version = 2;
	memset(campaign_stat_entries, 0, sizeof(campaign_stat_entries));
}
#pragma pop_macro("memset")

void game_campaign_results_stat_dispose_from_old_map(void)
{
	if (game_is_campaign())
	{
		campaign_stat_globals->active = 0;
	}
}

#pragma push_macro("memset")
#undef memset
void game_campaign_results_stat_initialize_for_new_map(void)
{
	if (game_is_campaign() && campaign_stat_globals)
	{
		memset(campaign_stat_globals, 0, sizeof(*campaign_stat_globals));
		campaign_stat_globals->version = 2;
		memset(campaign_stat_entries, 0, sizeof(campaign_stat_entries));
		campaign_stat_globals->start_seconds = system_seconds();
		campaign_stat_globals->active = 1;
	}
}
#pragma pop_macro("memset")
