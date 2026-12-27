/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_engine_util.h"
#include "main/console.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "tag_files/files.h"
#include "text/unicode.h"
#include "tool/string_parser.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE ".\\variant_creation.cpp"

enum e_description_variant_type
{
	_description_variant_type_short = 0,
	_description_variant_type_long,
	_description_variant_type_dword,
	_description_variant_type_char,
	_description_variant_type_boolean,
	_description_variant_type_real,
	k_description_variant_type_count
};

/* how the text of a field is read */
enum e_description_variant_value
{
	_description_variant_value_number = 0,
	_description_variant_value_bit,
	_description_variant_value_enum
};

/* ---------- structures */

struct s_variant_type_name
{
	char const *name;
	e_game_variant_type type;
};

struct s_variant_field_size
{
	e_description_variant_type field_type;
	long field_size;
};

struct s_variant_field
{
	e_description_variant_type field_type;
	e_description_variant_value value_type;
	void *field;
	long field_size;
};

struct s_variant_field_name
{
	char const *name;
	s_variant_field field;
};

struct s_variant_enum_value
{
	char const *name;
	long value;
};

/* ---------- prototypes */

static void create_variant(c_static_string<128> const *game_variant_type, c_static_string<128> const *variant_description, c_static_string<256> const *description_file_path, c_static_string<256> const *variant_file_path);
static void print_variant_help(void);
static void clear_variant(s_game_variant *variant, e_game_variant_type variant_type);
static void set_variant_name(s_game_variant *variant, c_static_string<128> const *variant_description);
static bool read_description_file(c_static_string<256> const *description_file_path);
static bool read_description(s_file_reference *description_file);
static bool parse_description(wchar_t *buffer);
static bool write_variant(s_game_variant *variant, c_static_string<256> const *variant_file_path);
static s_variant_field const *find_variant_field(c_static_string<128> const *field_string);
static void set_variant_field(s_variant_field const *variant_field, c_static_string<128> const *field_value);
static s_variant_type_name const *find_variant_type(c_static_string<128> const *game_variant_type);
long find_enum_value(c_static_string<128> const *field_value);
long set_named_bit(unsigned long value, c_static_string<128> const *field_value);

/* ---------- globals */

static s_game_variant variant_from_description;

static s_variant_type_name k_variant_types[] =
{
	{ "slayer", (e_game_variant_type)0 },
	{ "oddball", (e_game_variant_type)1 },
	{ "juggernaut", (e_game_variant_type)2 },
	{ "king", (e_game_variant_type)3 },
	{ "ctf", (e_game_variant_type)4 },
	{ "invasion", (e_game_variant_type)5 },
	{ "territories", (e_game_variant_type)6 }
};

static s_variant_field_size k_variant_field_size_table[k_description_variant_type_count] =
{
	{ _description_variant_type_short, sizeof(short) },
	{ _description_variant_type_long, sizeof(long) },
	{ _description_variant_type_dword, sizeof(unsigned long) },
	{ _description_variant_type_char, sizeof(char) },
	{ _description_variant_type_boolean, sizeof(bool) },
	{ _description_variant_type_real, sizeof(real) }
};

static s_variant_field_name k_variant_fields[] =
{
	{ "game_engine_flags", { _description_variant_type_dword, _description_variant_value_bit, &variant_from_description.game_engine_flags, sizeof(variant_from_description.game_engine_flags) } },
	{ "round_setting", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.round_setting, sizeof(variant_from_description.round_setting) } },
	{ "score_to_win_round", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.score_to_win_round, sizeof(variant_from_description.score_to_win_round) } },
	{ "round_time_limit", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.round_time_limit, sizeof(variant_from_description.round_time_limit) } },
	{ "join_in_progress_setting", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.join_in_progress, sizeof(variant_from_description.join_in_progress) } },
	{ "max_players", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.maximum_players, sizeof(variant_from_description.maximum_players) } },
	{ "max_living_players", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.maximum_living_players, sizeof(variant_from_description.maximum_living_players) } },
	{ "lives_per_round", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.lives_per_round, sizeof(variant_from_description.lives_per_round) } },
	{ "respawn_time", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.respawn_time, sizeof(variant_from_description.respawn_time) } },
	{ "suicide_penalty", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.suicide_penalty, sizeof(variant_from_description.suicide_penalty) } },
	{ "shield_setting", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.shield_setting, sizeof(variant_from_description.shield_setting) } },
	{ "team_score_setting", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.team_score_setting, sizeof(variant_from_description.team_score_setting) } },
	{ "team_respawn_setting", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.team_respawn_setting, sizeof(variant_from_description.team_respawn_setting) } },
	{ "betrayal_penalty", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.betrayal_penalty, sizeof(variant_from_description.betrayal_penalty) } },
	{ "maximum_allowable_teams", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.maximum_allowable_teams, sizeof(variant_from_description.maximum_allowable_teams) } },
	{ "vehicle_respawn_setting", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.vehicle_respawn_setting, sizeof(variant_from_description.vehicle_respawn_setting) } },
	{ "primary_light_land_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.primary_light_land_vehicle, sizeof(variant_from_description.primary_light_land_vehicle) } },
	{ "secondary_light_land_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.secondary_light_land_vehicle, sizeof(variant_from_description.secondary_light_land_vehicle) } },
	{ "primary_heavy_land_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.primary_heavy_land_vehicle, sizeof(variant_from_description.primary_heavy_land_vehicle) } },
	{ "primary_flying_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.primary_flying_vehicle, sizeof(variant_from_description.primary_flying_vehicle) } },
	{ "secondary_heavy_land_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.secondary_heavy_land_vehicle, sizeof(variant_from_description.secondary_heavy_land_vehicle) } },
	{ "primary_turret_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.primary_turret_vehicle, sizeof(variant_from_description.primary_turret_vehicle) } },
	{ "secondary_turret_vehicle", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.secondary_turret_vehicle, sizeof(variant_from_description.secondary_turret_vehicle) } },
	{ "weapon_set", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.weapon_set, sizeof(variant_from_description.weapon_set) } },
	{ "weapon_respawn_setting", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.weapon_respawn_setting, sizeof(variant_from_description.weapon_respawn_setting) } },
	{ "starting_equipment_primary", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.starting_equipment_primary, sizeof(variant_from_description.starting_equipment_primary) } },
	{ "starting_equipment_secondary", { _description_variant_type_char, _description_variant_value_enum, &variant_from_description.starting_equipment_secondary, sizeof(variant_from_description.starting_equipment_secondary) } },
	{ "ctf_flags", { _description_variant_type_long, _description_variant_value_bit, &variant_from_description.game_engine_variant.ctf.flags, sizeof(variant_from_description.game_engine_variant.ctf.flags) } },
	{ "ctf_flag_reset_time", { _description_variant_type_long, _description_variant_value_number, &variant_from_description.game_engine_variant.ctf.flag_reset_time, sizeof(variant_from_description.game_engine_variant.ctf.flag_reset_time) } },
	{ "ctf_speed_with_flag", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.game_engine_variant.ctf.speed_with_flag, sizeof(variant_from_description.game_engine_variant.ctf.speed_with_flag) } },
	{ "ctf_flag_hit_damage", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.game_engine_variant.ctf.flag_hit_damage, sizeof(variant_from_description.game_engine_variant.ctf.flag_hit_damage) } },
	{ "ctf_waypoint_to_home_flag_type", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.game_engine_variant.ctf.waypoint_to_own_flag, sizeof(variant_from_description.game_engine_variant.ctf.waypoint_to_own_flag) } },
	{ "ctf_game_type", { _description_variant_type_long, _description_variant_value_enum, &variant_from_description.game_engine_variant.ctf.game_type, sizeof(variant_from_description.game_engine_variant.ctf.game_type) } },
	{ "ctf_bomb_arming_time", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.ctf.bomb_arming_time, sizeof(variant_from_description.game_engine_variant.ctf.bomb_arming_time) } },
	{ "ctf_bomb_fuse_time", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.ctf.bomb_fuse_time, sizeof(variant_from_description.game_engine_variant.ctf.bomb_fuse_time) } },
	{ "slayer_flags", { _description_variant_type_long, _description_variant_value_bit, &variant_from_description.game_engine_variant.slayer.flags, sizeof(variant_from_description.game_engine_variant.slayer.flags) } },
	{ "king_flags", { _description_variant_type_long, _description_variant_value_bit, &variant_from_description.game_engine_variant.king.flags, sizeof(variant_from_description.game_engine_variant.king.flags) } },
	{ "king_hill_move_time", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.king.hill_move_time, sizeof(variant_from_description.game_engine_variant.king.hill_move_time) } },
	{ "oddball_flags", { _description_variant_type_long, _description_variant_value_bit, &variant_from_description.game_engine_variant.oddball.flags, sizeof(variant_from_description.game_engine_variant.oddball.flags) } },
	{ "oddball_ball_count", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.oddball.ball_count, sizeof(variant_from_description.game_engine_variant.oddball.ball_count) } },
	{ "oddball_ball_hit_damage", { _description_variant_type_short, _description_variant_value_enum, &variant_from_description.game_engine_variant.oddball.ball_hit_damage, sizeof(variant_from_description.game_engine_variant.oddball.ball_hit_damage) } },
	{ "oddball_speed_with_ball", { _description_variant_type_short, _description_variant_value_enum, &variant_from_description.game_engine_variant.oddball.speed_with_ball, sizeof(variant_from_description.game_engine_variant.oddball.speed_with_ball) } },
	{ "oddball_waypoint_to_ball", { _description_variant_type_short, _description_variant_value_enum, &variant_from_description.game_engine_variant.oddball.waypoint_to_ball, sizeof(variant_from_description.game_engine_variant.oddball.waypoint_to_ball) } },
	{ "juggernaut_flags", { _description_variant_type_long, _description_variant_value_bit, &variant_from_description.game_engine_variant.juggernaut.flags, sizeof(variant_from_description.game_engine_variant.juggernaut.flags) } },
	{ "juggernaut_juggernaut_movement_speed", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.juggernaut.juggernaut_movement_speed, sizeof(variant_from_description.game_engine_variant.juggernaut.juggernaut_movement_speed) } },
	{ "territory_count", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.territories.territory_count, sizeof(variant_from_description.game_engine_variant.territories.territory_count) } },
	{ "territory_contest_time", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.territories.territory_contest_time, sizeof(variant_from_description.game_engine_variant.territories.territory_contest_time) } },
	{ "territory_capture_time", { _description_variant_type_short, _description_variant_value_number, &variant_from_description.game_engine_variant.territories.territory_capture_time, sizeof(variant_from_description.game_engine_variant.territories.territory_capture_time) } }
};

static s_variant_enum_value k_variant_enum_values[] =
{
	{ "_game_engine_teams_bit", 0 },
	{ "_game_engine_motion_sensor_bit", 1 },
	{ "_game_engine_always_invisible_bit", 2 },
	{ "_game_engine_round_switch_resets_map_bit", 3 },
	{ "_game_engine_tie_resolution_bit", 4 },
	{ "_game_engine_observers_bit", 5 },
	{ "_game_engine_changing_teams_bit", 6 },
	{ "_game_engine_friendly_fire_bit", 7 },
	{ "_game_engine_overshields_on_map_bit", 8 },
	{ "_game_engine_invisibility_on_map_bit", 9 },
	{ "_game_engine_grenades_on_map_bit", 10 },
	{ "_game_engine_starting_grenades_bit", 11 },
	{ "_game_engine_extra_damage_bit", 12 },
	{ "_game_engine_damage_resistant_bit", 13 },
	{ "_game_engine_force_even_teams_bit", 14 },
	{ "_game_engine_round_setting_1_round", 0 },
	{ "_game_engine_round_setting_2_rounds", 1 },
	{ "_game_engine_round_setting_4_rounds", 2 },
	{ "_game_engine_round_setting_6_rounds", 3 },
	{ "_game_engine_round_setting_first_to_2_rounds", 4 },
	{ "_game_engine_round_setting_first_to_3_rounds", 5 },
	{ "_game_engine_round_setting_first_to_4_rounds", 6 },
	{ "_game_engine_join_in_progress_on", 0 },
	{ "_game_engine_join_in_progress_uneven", 1 },
	{ "_game_engine_join_in_progress_off", 2 },
	{ "_game_engine_shield_normal", 0 },
	{ "_game_engine_shield_off", 1 },
	{ "_game_engine_shield_supershield", 2 },
	{ "_game_engine_team_score_sum", 0 },
	{ "_game_engine_team_score_min", 1 },
	{ "_game_engine_team_score_max", 2 },
	{ "_game_engine_team_respawn_inheritance", 0 },
	{ "_game_engine_team_respawn_cycling", 1 },
	{ "_game_engine_team_respawn_standard", 2 },
	{ "_game_engine_respawn_setting_on", 0 },
	{ "_game_engine_respawn_setting_off", 1 },
	{ "_game_engine_respawn_setting_half", 2 },
	{ "_game_engine_respawn_setting_double", 3 },
	{ "_game_engine_light_land_vehicle_default", 0 },
	{ "_game_engine_light_land_vehicle_warthog", 1 },
	{ "_game_engine_light_land_vehicle_gauss_warthog", 2 },
	{ "_game_engine_light_land_vehicle_ghost", 3 },
	{ "_game_engine_light_land_vehicle_mongoose", 4 },
	{ "_game_engine_light_land_vehicle_shadow", 5 },
	{ "_game_engine_light_land_vehicle_random", 6 },
	{ "_game_engine_light_land_vehicle_none", 7 },
	{ "_game_engine_heavy_land_vehicle_default", 0 },
	{ "_game_engine_heavy_land_vehicle_scorpion", 1 },
	{ "_game_engine_heavy_land_vehicle_wraith", 2 },
	{ "_game_engine_heavy_land_vehicle_random", 3 },
	{ "_game_engine_heavy_land_vehicle_none", 4 },
	{ "_game_engine_flying_vehicle_default", 0 },
	{ "_game_engine_flying_vehicle_banshee", 1 },
	{ "_game_engine_flying_vehicle_falcon", 2 },
	{ "_game_engine_flying_vehicle_random", 3 },
	{ "_game_engine_flying_vehicle_none", 4 },
	{ "_game_engine_turret_vehicle_default", 0 },
	{ "_game_engine_turret_vehicle_human_ap", 1 },
	{ "_game_engine_turret_vehicle_human_av", 2 },
	{ "_game_engine_turret_vehicle_covenant_ap", 3 },
	{ "_game_engine_turret_vehicle_covenant_av", 4 },
	{ "_game_engine_turret_vehicle_random", 5 },
	{ "_game_engine_turret_vehicle_none", 6 },
	{ "_game_engine_weapon_set_default", 0 },
	{ "_game_engine_weapon_set_none", 1 },
	{ "_game_engine_weapon_set_rockets", 2 },
	{ "_game_engine_weapon_set_shotguns", 3 },
	{ "_game_engine_weapon_set_swords", 4 },
	{ "_game_engine_weapon_set_brute_shots", 5 },
	{ "_game_engine_weapon_set_halo_classic", 6 },
	{ "_game_engine_weapon_set_new_classic", 7 },
	{ "_game_engine_weapon_set_heavy_weapons", 8 },
	{ "_game_engine_weapon_set_all_duals", 9 },
	{ "_game_engine_weapon_set_no_duals", 10 },
	{ "_game_engine_weapon_set_rifles", 11 },
	{ "_game_engine_weapon_set_sniping", 12 },
	{ "_game_engine_weapon_set_no_sniping", 13 },
	{ "_game_engine_weapon_set_pistols", 14 },
	{ "_game_engine_weapon_set_plasma", 15 },
	{ "_game_engine_weapon_set_human", 16 },
	{ "_game_engine_weapon_set_covenant", 17 },
	{ "_game_engine_weapon_set_sentinel", 18 },
	{ "_game_engine_weapon_set_random", 19 },
	{ "_game_engine_starting_weapon_default", 0 },
	{ "_game_engine_starting_weapon_none", 1 },
	{ "_game_engine_starting_weapon_random", 2 },
	{ "_game_engine_starting_weapon_battle_rifle", 3 },
	{ "_game_engine_starting_weapon_magnum", 4 },
	{ "_game_engine_starting_weapon_smg", 5 },
	{ "_game_engine_starting_weapon_plasma_pistol", 6 },
	{ "_game_engine_starting_weapon_plasma_rifle", 7 },
	{ "_game_engine_starting_weapon_rocket_launcher", 8 },
	{ "_game_engine_starting_weapon_shotgun", 9 },
	{ "_game_engine_starting_weapon_sniper_rifle", 10 },
	{ "_game_engine_starting_weapon_brute_shot", 11 },
	{ "_game_engine_starting_weapon_needler", 12 },
	{ "_game_engine_starting_weapon_carbine", 13 },
	{ "_game_engine_starting_weapon_beam_rifle", 14 },
	{ "_game_engine_starting_weapon_disintegrator", 15 },
	{ "_game_engine_starting_weapon_fuel_rod_gun", 16 },
	{ "_game_engine_starting_weapon_plasma_sword", 17 },
	{ "_game_engine_starting_weapon_brute_plasma_rifle", 18 },
	{ "_game_engine_starting_weapon_sentinel_beam", 19 },
	{ "_ctf_engine_sudden_death_bit", 1 },
	{ "_ctf_engine_flag_can_be_returned_bit", 2 },
	{ "_ctf_engine_flag_at_home_to_score_bit", 3 },
	{ "_ctf_engine_carriers_can_drive_and_gun_bit", 4 },
	{ "_ctf_engine_sticky_arming_bit", 5 },
	{ "_ctf_engine_carriers_damage_resistant_bit", 6 },
	{ "_ctf_engine_carriers_invisible_bit", 7 },
	{ "_game_engine_player_speed_slow", 0 },
	{ "_game_engine_player_speed_normal", 1 },
	{ "_game_engine_player_speed_fast", 2 },
	{ "_game_engine_multiplayer_weapon_hit_extra_damage", 0 },
	{ "_game_engine_multiplayer_weapon_hit_normal_damage", 1 },
	{ "_ctf_engine_home_flag_waypoint_neutral", 0 },
	{ "_ctf_engine_home_flag_waypoint_on", 1 },
	{ "_ctf_engine_home_flag_waypoint_away_from_home", 2 },
	{ "_ctf_engine_home_flag_waypoint_off", 3 },
	{ "_ctf_engine_enemy_bomb_waypoint_always_on", 0 },
	{ "_ctf_engine_enemy_bomb_waypoint_uncontrolled", 1 },
	{ "_ctf_engine_enemy_bomb_waypoint_armed", 2 },
	{ "_ctf_engine_enemy_bomb_waypoint_off", 3 },
	{ "_ctf_game_type_multi_flag", 0 },
	{ "_ctf_game_type_single_flag", 1 },
	{ "_ctf_game_type_neutral_flag", 2 },
	{ "_slayer_engine_bonus_points_bit", 0 },
	{ "_slayer_engine_suicide_point_loss_bit", 1 },
	{ "_slayer_engine_death_point_loss_bit", 2 },
	{ "_king_engine_uncontested_hill_to_score_bit", 0 },
	{ "_king_engine_team_multiplier_bit", 1 },
	{ "_king_engine_extra_damage_on_hill_bit", 2 },
	{ "_king_engine_damage_resistance_on_hill_bit", 3 },
	{ "_king_engine_invis_on_hill_bit", 4 },
	{ "_oddball_engine_carriers_can_drive_and_gun_bit", 0 },
	{ "_oddball_engine_carriers_always_invis_bit", 1 },
	{ "_oddball_engine_carriers_damage_resistant_bit", 2 },
	{ "_oddball_waypoint_type_always_on", 0 },
	{ "_oddball_waypoint_type_neutral", 1 },
	{ "_oddball_waypoint_type_team_control", 2 },
	{ "_oddball_waypoint_type_off", 3 },
	{ "_juggernaut_has_motion_sensor_bit", 0 },
	{ "_juggernaut_has_supershield_bit", 1 },
	{ "_juggernaut_has_active_camo_bit", 2 },
	{ "_juggernaut_betrayal_point_loss_bit", 3 },
	{ "_juggernaut_does_extra_damage_bit", 4 },
	{ "_juggernaut_has_infinite_ammo_bit", 5 },
	{ "_juggernaut_is_damage_resistant_bit", 6 }
};

/* ---------- public code */

/* arguments: type of the game, name, file with the description, file of the variant */
void variant_creation(char const * const *arguments)
{
	c_static_string<128> game_variant_type;
	c_static_string<128> variant_description;
	c_static_string<256> description_file;
	c_static_string<256> output_variant_file;

	game_variant_type = arguments[0];
	variant_description = arguments[1];
	description_file = arguments[2];
	output_variant_file = arguments[3];

	create_variant(&game_variant_type, &variant_description, &description_file, &output_variant_file);
}

/* ---------- private code */

static void create_variant(c_static_string<128> const *game_variant_type, c_static_string<128> const *variant_description, c_static_string<256> const *description_file_path, c_static_string<256> const *variant_file_path)
{
	bool success = false;
	s_variant_type_name const *variant_type = NULL;

	match_assert(THIS_FILE, 490, game_variant_type);
	match_assert(THIS_FILE, 491, variant_description);
	match_assert(THIS_FILE, 492, description_file_path);
	match_assert(THIS_FILE, 493, variant_file_path);

	variant_type = find_variant_type(game_variant_type);

	if (variant_type)
	{
		csmemset(&variant_from_description, 0, sizeof(variant_from_description));
		build_default_game_variant(&variant_from_description, variant_type->type);
		clear_variant(&variant_from_description, variant_type->type);
		set_variant_name(&variant_from_description, variant_description);

		success = read_description_file(description_file_path);
		success = success && write_variant(&variant_from_description, variant_file_path);
	}
	else
	{
		error(_error_silent, c_string_resource(3254).c_str(), c_string_converter(game_variant_type->get_string()).get_wide());
		print_variant_help();
	}

	console_printf("variant creation %s", success ? "succeeded" : "failed");
}

static void print_variant_help(void)
{
	unsigned long index = 0;

	console_printf("valid game variant types:");

	for (index = 0; index < NUMBEROF(k_variant_types); index++)
	{
		console_printf(k_variant_types[index].name);
	}

	console_printf("");
	console_printf("valid variant fields:");

	for (index = 0; index < NUMBEROF(k_variant_fields); index++)
	{
		console_printf(k_variant_fields[index].name);
	}

	console_printf("");
	console_printf("valid variant enums:");

	for (index = 0; index < NUMBEROF(k_variant_enum_values); index++)
	{
		console_printf(k_variant_enum_values[index].name);
	}
}

/* the description sets all flags */
static void clear_variant(s_game_variant *variant, e_game_variant_type variant_type)
{
	match_assert(THIS_FILE, 531, variant);

	variant->game_engine_flags.clear();

	switch ((long)variant_type)
	{
		case 4:
		case 5:
			variant->game_engine_variant.ctf.flags = 0;
			break;

		case 0:
			variant->game_engine_variant.slayer.flags = 0;
			break;

		case 3:
			variant->game_engine_variant.king.flags = 0;
			break;

		case 1:
			variant->game_engine_variant.oddball.flags = 0;
			break;

		case 2:
			variant->game_engine_variant.juggernaut.flags = 0;
			break;

		case 6:
			break;

		default:
			match_vassert(THIS_FILE, 559, false, "unreachable");
			break;
	}
}

static void set_variant_name(s_game_variant *variant, c_static_string<128> const *variant_description)
{
	c_static_wchar_string<128> unicode_description;

	match_assert(THIS_FILE, 574, variant);
	match_assert(THIS_FILE, 575, variant_description);

	unicode_description.set_char(variant_description->get_string());
	ustrnzcpy(variant->name, unicode_description, k_game_variant_name_length);
}

static bool read_description_file(c_static_string<256> const *description_file_path)
{
	bool success = false;
	s_file_reference description_file_reference;

	match_assert(THIS_FILE, 589, description_file_path);

	file_reference_create_from_path(&description_file_reference, description_file_path->get_string(), false);

	if (file_exists(&description_file_reference))
	{
		success = read_description(&description_file_reference);
	}
	else
	{
		error(_error_silent, c_string_resource(3255).c_str());
		console_printf("file: %s does not exist", description_file_path->get_string());
	}

	return success;
}

static bool write_variant(s_game_variant *variant, c_static_string<256> const *variant_file_path)
{
	bool success = false;
	s_file_reference variant_file_reference;
	unsigned long file_open_error = 0;

	match_assert(THIS_FILE, 616, variant);
	match_assert(THIS_FILE, 617, variant_file_path);

	game_engine_variant_validate(variant);
	file_reference_create_from_path(&variant_file_reference, variant_file_path->get_string(), false);

	if (file_create(&variant_file_reference) && file_open(&variant_file_reference, FLAG(_permission_write_bit), &file_open_error))
	{
		file_write(&variant_file_reference, sizeof(s_game_variant), variant);
		success = true;
		file_close(&variant_file_reference);
	}

	return success;
}

static s_variant_field const *find_variant_field(c_static_string<128> const *field_string)
{
	s_variant_field const *variant_field = NULL;

	match_assert(THIS_FILE, 642, field_string);

	for (unsigned long index = 0; index < NUMBEROF(k_variant_fields); index++)
	{
		if (field_string->is_equal(k_variant_fields[index].name))
		{
			variant_field = &k_variant_fields[index].field;
			break;
		}
	}

	return variant_field;
}

template<typename t_type>
static void set_field_value(s_variant_field const *variant_field, c_static_string<128> const *field_value, t_type *out_value)
{
	match_assert(THIS_FILE, 860, variant_field);
	match_assert(THIS_FILE, 861, field_value);
	match_assert(THIS_FILE, 862, out_value);

	switch (variant_field->value_type)
	{
		case _description_variant_value_number:
			*out_value = (t_type)atol(field_value->get_string());
			break;

		case _description_variant_value_bit:
			*out_value = (t_type)set_named_bit((unsigned long)*out_value, field_value);
			break;

		case _description_variant_value_enum:
			*out_value = (t_type)find_enum_value(field_value);
			break;

		default:
			match_vassert(THIS_FILE, 876, false, "unreachable");
			break;
	}
}

static void set_variant_field(s_variant_field const *variant_field, c_static_string<128> const *field_value)
{
	match_assert(THIS_FILE, 661, variant_field);
	match_assert(THIS_FILE, 662, field_value);
	match_assert(THIS_FILE, 667, variant_field->field_type >= _description_variant_type_short && variant_field->field_type < k_description_variant_type_count);
	match_assert(THIS_FILE, 668, k_variant_field_size_table[variant_field->field_type].field_size==variant_field->field_size);

	switch (variant_field->field_type)
	{
		case _description_variant_type_short:
		{
			short *out_value = (short *)variant_field->field;

			set_field_value(variant_field, field_value, out_value);
			break;
		}

		case _description_variant_type_long:
		{
			long *out_value = (long *)variant_field->field;

			set_field_value(variant_field, field_value, out_value);
			break;
		}

		case _description_variant_type_dword:
		{
			unsigned long *out_value = (unsigned long *)variant_field->field;

			set_field_value(variant_field, field_value, out_value);
			break;
		}

		case _description_variant_type_char:
		{
			char *out_value = (char *)variant_field->field;

			set_field_value(variant_field, field_value, out_value);
			break;
		}

		case _description_variant_type_boolean:
		{
			long temp = 0;
			bool *out_value = (bool *)variant_field->field;

			set_field_value(variant_field, field_value, &temp);
			*out_value = temp != 0;
			break;
		}

		case _description_variant_type_real:
		{
			real *out_value = (real *)variant_field->field;

			set_field_value(variant_field, field_value, out_value);
			break;
		}

		default:
			match_vassert(THIS_FILE, 713, false, "unreachable");
			break;
	}
}

static bool read_description(s_file_reference *description_file)
{
	bool success = false;
	unsigned long size = 0;
	unsigned long file_open_error = 0;
	wchar_t *buffer = NULL;

	match_assert(THIS_FILE, 728, description_file);

	if (file_open(description_file, FLAG(_permission_read_bit), &file_open_error))
	{
		size = file_get_eof(description_file);
		/* an original bug: the text is wide, so this is too small for the end that is written behind it */
		buffer = (wchar_t *)debug_malloc(size + 1, 0, THIS_FILE, 734, NULL, NULL, NULL);

		if (buffer)
		{
			file_read(description_file, size, true, buffer);
			buffer[size] = L'\0';
			success = parse_description(buffer);
			debug_free(buffer, THIS_FILE, 744);
		}

		file_close(description_file);
	}

	return success;
}

/* the description is a list of names of fields, each with its value behind it */
static bool parse_description(wchar_t *buffer)
{
	bool success = true;
	c_string_parser string_parser;
	bool found = true;
	wchar_t temp_string[128] = L"";
	c_static_string<128> field_name;
	c_static_string<128> field_value;
	s_variant_field const *variant_field = NULL;

	match_assert(THIS_FILE, 764, buffer);

	string_parser.set_text(buffer);

	while (found)
	{
		found = string_parser.get_string(temp_string, NUMBEROF(temp_string));

		if (found)
		{
			field_name = temp_string;
			found = string_parser.get_string(temp_string, NUMBEROF(temp_string));

			if (found)
			{
				field_value = temp_string;
			}
		}

		if (found)
		{
			variant_field = find_variant_field(&field_name);

			if (variant_field)
			{
				set_variant_field(variant_field, &field_value);
			}
			else
			{
				found = false;
				success = false;
				error(_error_silent, c_string_resource(3256).c_str(), c_string_converter(field_name.get_string()).get_wide());
			}
		}
	}

	return success;
}

static s_variant_type_name const *find_variant_type(c_static_string<128> const *game_variant_type)
{
	s_variant_type_name const *variant_type = NULL;

	match_assert(THIS_FILE, 813, game_variant_type);

	for (unsigned long index = 0; index < NUMBEROF(k_variant_types); index++)
	{
		if (game_variant_type->is_equal(k_variant_types[index].name))
		{
			variant_type = &k_variant_types[index];
			break;
		}
	}

	return variant_type;
}

long set_named_bit(unsigned long value, c_static_string<128> const *field_value)
{
	long result = 0;

	match_assert(THIS_FILE, 889, field_value);

	for (unsigned long index = 0; index < NUMBEROF(k_variant_enum_values); index++)
	{
		if (field_value->is_equal(k_variant_enum_values[index].name))
		{
			c_flags<unsigned long, unsigned long, LONG_BITS> temp_flags;

			temp_flags.set_unsafe(value);
			temp_flags.set(k_variant_enum_values[index].value, true);
			result = temp_flags.get_unsafe();
			break;
		}
	}

	return result;
}

long find_enum_value(c_static_string<128> const *field_value)
{
	long value = 0;

	match_assert(THIS_FILE, 918, field_value);

	for (unsigned long index = 0; index < NUMBEROF(k_variant_enum_values); index++)
	{
		if (field_value->is_equal(k_variant_enum_values[index].name))
		{
			value = k_variant_enum_values[index].value;
			break;
		}
	}

	return value;
}
