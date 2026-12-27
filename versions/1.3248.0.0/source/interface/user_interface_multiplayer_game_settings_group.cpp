#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "game/game_engine_util.h"
#include "interface/user_interface.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_widget_group.h"
#include "main/console.h"
#include "math/real_math.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_multiplayer_game_settings_group.cpp"

#ifdef TAG_BUILD
enum
{
	k_maximum_text_value_pairs_new_per_block = 32,
	k_maximum_text_value_pair_blocks = 32,
	k_maximum_game_setting_blocks = 40,
	k_number_of_editable_game_variant_parameters = k_number_of_game_variant_parameters,
	k_maximum_default_variants = 100
};
#endif

enum e_variant_parameter_type
{
	_variant_parameter_type_word_flag = 0,
	_variant_parameter_type_long_flag,
	_variant_parameter_type_bool,
	_variant_parameter_type_byte,
	_variant_parameter_type_short,
	_variant_parameter_type_long,
	_variant_parameter_type_real,
	k_number_of_variant_parameter_types
};

/* ---------- types */

struct s_text_value_pair_tag_reference
{
	tag_reference definition;
};

union u_variant_conversion_factor
{
	long flag_bit;
	real scale;
};

typedef void (*variant_parameter_type_and_offset_function)(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

/* ---------- prototypes */

#ifdef TAG_BUILD
static wchar_t *text_value_pair_reference_block_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long size);
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

static TAG_REFERENCE_DEFINITION(text_value_pair_value_pairs_reference, TEXT_VALUE_PAIR_DEFINITION_TAG);
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_reference_definition global_user_interface_screen_widget_reference;

TAG_ENUM(variant_setting_edit_reference_setting_category_enum, k_number_of_game_engine_settings);
#endif

s_text_value_pair_definition const *get_text_value_pair_definition(e_game_variant_parameter parameter);

s_variant_setting_edit_reference const *get_variant_setting_edit_reference(e_game_engine_setting setting);

s_multiplayer_variant_settings_interface_definition const *get_multiplayer_variant_settings_interface_definition(void);

s_text_value_pair_reference_new const *get_text_value_pair_by_index(s_text_value_pair_definition const *definition, short index);

s_text_value_pair_reference_new const *get_text_value_pair_by_value(s_text_value_pair_definition const *definition, long value);

s_text_value_pair_reference_new const *get_default_text_value_pair(s_text_value_pair_definition const *definition);

void round_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void score_to_win_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void round_time_limit_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void rounds_reset_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_rounds_reset_map_bit;
}

void tie_resolution_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_tie_resolution_bit;
}

void observers_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_observers_bit;
}

void join_in_progress_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void max_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void max_living_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void lives_per_round_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void respawn_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void suicide_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void shield_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void motion_sensor_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_motion_sensor_bit;
}

void invisibility_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_invisibility_bit;
}

void team_changing_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_team_changing_bit;
}

void team_scoring_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void respawn_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void friendly_fire_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_friendly_fire_bit;
}

void betrayal_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void players_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_extra_damage_bit;
}

void players_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_damage_resistant_bit;
}

void force_even_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_force_even_teams_bit;
}

void slayer_bonus_points_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void slayer_suicide_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void slayer_death_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_game_type_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_sudden_death_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_flag_may_be_returned_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_flag_at_home_to_score_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_flag_reset_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_speed_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.speed_with_flag - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_flag_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_driving_gunning_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_waypoint_to_own_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_carrier_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void ctf_carrier_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void assault_disarm_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void assault_fuse_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void assault_sticky_fuse_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_ball_spawn_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_ball_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_speed_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_driving_gunning_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_waypoint_to_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_carrier_invis_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void oddball_carrier_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_uncontested_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_team_time_multiplier_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_moving_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_extra_damage_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_extra_shields_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_invis_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void king_resistant_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_betrayal_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_infinite_ammo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_overshields_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_active_camo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_motion_sensory_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_juggy_movement_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void juggernaut_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void territories_territory_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void territories_contest_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void territories_control_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_respawn_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_primary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_secondary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_primary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_primary_flying_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_secondary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_primary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void vehicle_secondary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void equipment_weapons_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void equipment_overshields_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_overshields_on_map_bit;
}

void equipment_active_camo_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_active_camo_on_map_bit;
}

void equipment_grenades_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_grenades_on_map_bit;
}

void equipment_weapon_respawn_times_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void equipment_starting_grenades_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_starting_grenades_bit;
}

void equipment_starting_equipment_primary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void equipment_starting_equipment_secondary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

void teams_enabled_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_teams_enabled_bit;
}

void max_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

static variant_parameter_type_and_offset_function g_variant_parameter_type_and_offset_functions[k_number_of_game_variant_parameters] =
{
	round_setting_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	round_time_limit_type_and_offset_function,
	rounds_reset_map_type_and_offset_function,
	tie_resolution_type_and_offset_function,
	observers_type_and_offset_function,
	join_in_progress_type_and_offset_function,
	max_players_type_and_offset_function,
	lives_per_round_type_and_offset_function,
	respawn_time_type_and_offset_function,
	suicide_penalty_type_and_offset_function,
	shield_setting_type_and_offset_function,
	motion_sensor_type_and_offset_function,
	invisibility_type_and_offset_function,
	team_changing_type_and_offset_function,
	team_scoring_type_and_offset_function,
	friendly_fire_type_and_offset_function,
	respawn_setting_type_and_offset_function,
	betrayal_penalty_type_and_offset_function,
	NULL,
	slayer_bonus_points_type_and_offset_function,
	slayer_suicide_point_loss_type_and_offset_function,
	slayer_death_point_loss_type_and_offset_function,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	king_uncontested_hill_type_and_offset_function,
	king_team_time_multiplier_type_and_offset_function,
	king_moving_hill_type_and_offset_function,
	king_extra_damage_on_hill_type_and_offset_function,
	king_extra_shields_on_hill_type_and_offset_function,
	oddball_ball_spawn_count_type_and_offset_function,
	oddball_ball_hit_damage_type_and_offset_function,
	oddball_speed_with_ball_type_and_offset_function,
	oddball_driving_gunning_with_ball_type_and_offset_function,
	oddball_waypoint_to_ball_type_and_offset_function,
	NULL,
	NULL,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	assault_disarm_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	juggernaut_betrayal_point_loss_type_and_offset_function,
	juggernaut_juggy_extra_damage_type_and_offset_function,
	juggernaut_juggy_infinite_ammo_type_and_offset_function,
	juggernaut_juggy_overshields_type_and_offset_function,
	juggernaut_juggy_active_camo_type_and_offset_function,
	juggernaut_juggy_motion_sensory_type_and_offset_function,
	territories_territory_count_type_and_offset_function,
	vehicle_respawn_type_and_offset_function,
	vehicle_primary_light_land_type_and_offset_function,
	vehicle_secondary_light_land_type_and_offset_function,
	vehicle_primary_heavy_land_type_and_offset_function,
	vehicle_primary_flying_type_and_offset_function,
	vehicle_secondary_heavy_land_type_and_offset_function,
	vehicle_primary_turret_type_and_offset_function,
	vehicle_secondary_turret_type_and_offset_function,
	equipment_weapons_on_map_type_and_offset_function,
	equipment_overshields_on_map_type_and_offset_function,
	equipment_active_camo_on_map_type_and_offset_function,
	equipment_grenades_on_map_type_and_offset_function,
	equipment_weapon_respawn_times_type_and_offset_function,
	equipment_starting_grenades_type_and_offset_function,
	equipment_starting_equipment_primary_type_and_offset_function,
	max_living_players_type_and_offset_function,
	teams_enabled_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	max_teams_type_and_offset_function,
	equipment_starting_equipment_secondary_type_and_offset_function,
	assault_fuse_time_type_and_offset_function,
	juggernaut_juggy_movement_type_and_offset_function,
	assault_sticky_fuse_type_and_offset_function,
	territories_contest_time_type_and_offset_function,
	territories_control_time_type_and_offset_function,
	oddball_carrier_invis_type_and_offset_function,
	king_invis_in_hill_type_and_offset_function,
	oddball_carrier_resistant_type_and_offset_function,
	king_resistant_in_hill_type_and_offset_function,
	players_extra_damage_type_and_offset_function,
	players_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	juggernaut_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	force_even_teams_type_and_offset_function,
};

void set_variant_parameter_value_from_text_value_pair_value(
	s_game_variant *variant,
	e_game_variant_parameter parameter,
	long text_value_pair_value);

long get_text_value_pair_value_from_variant_parameter_value(
	s_game_variant const *variant,
	e_game_variant_parameter parameter);

/* the name is ours */
void build_variant_from_default_definition(s_game_variant *out_variant, s_default_variant_definition const *variant_definition);




s_text_value_pair_definition const *get_text_value_pair_definition(e_game_variant_parameter parameter)
{
	s_text_value_pair_definition const *definition = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && definition == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *setting = TAG_BLOCK_GET_ELEMENT(&settings_interface->game_engine_settings, setting_index, s_variant_setting_edit_reference);

			for (long option_index = 0; option_index < setting->editing_options.count && definition == NULL; option_index++)
			{
				tag_reference const *option_reference = TAG_BLOCK_GET_ELEMENT(&setting->editing_options, option_index, tag_reference);

				if (option_reference->index != NONE)
				{
					s_text_value_pair_definition const *option_definition =
						(s_text_value_pair_definition const *)tag_get(TEXT_VALUE_PAIR_DEFINITION_TAG, option_reference->index);

					if (option_definition->parameter == parameter)
					{
						definition = option_definition;
					}
				}
			}
		}
	}

	return definition;
}

s_variant_setting_edit_reference const *get_variant_setting_edit_reference(e_game_engine_setting setting)
{
	s_variant_setting_edit_reference const *reference = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && reference == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *current_setting = TAG_BLOCK_GET_ELEMENT(&settings_interface->game_engine_settings, setting_index, s_variant_setting_edit_reference);

			if (current_setting->setting == setting)
			{
				reference = current_setting;
			}
		}
	}

	return reference;
}

s_multiplayer_variant_settings_interface_definition const *get_multiplayer_variant_settings_interface_definition(void)
{
	s_user_interface_tag_globals const *globals;
	s_multiplayer_variant_settings_interface_definition const *definition = NULL;

	globals = user_interface_tag_globals_try_and_get();
	if (globals != NULL && globals->multiplayer_variant_settings_interface.index != NONE)
	{
		definition = (s_multiplayer_variant_settings_interface_definition const *)tag_get(
			MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG,
			globals->multiplayer_variant_settings_interface.index);
	}

	return definition;
}

s_text_value_pair_reference_new const *get_text_value_pair_by_value(s_text_value_pair_definition const *definition, long value)
{
	s_text_value_pair_reference_new const *pair = NULL;

	match_assert(THIS_FILE, 588, definition!=NULL);

	for (long index = 0; index < definition->text_value_pairs.count && pair == NULL; index++)
	{
		s_text_value_pair_reference_new const *current_pair = TAG_BLOCK_GET_ELEMENT(&definition->text_value_pairs, index, s_text_value_pair_reference_new);

		if (current_pair->value == value)
		{
			pair = current_pair;
		}
	}

	return pair;
}
