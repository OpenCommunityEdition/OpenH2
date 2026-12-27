/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/multiplayer_game_hopper.h"
#include "game/player_training_definitions.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/new_hud.h"
#include "interface/screens/screen_confirm_resolution.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_content_download_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_strings.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_qos.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\user_interface_text.cpp"

enum
{
	k_maximum_user_interface_text_rendered_length = 1024,
	k_default_incremental_character_delay_milliseconds = 50,
	k_default_incremental_cursor_character = 0x00db,
	k_emoticon_table_count = 18,
	k_private_use_character_table_count = 183,
	k_maximum_replacements = 50
};

/* for control_grouping_is_on_one_device; the names are ours */
enum
{
	_control_grouping_move = 0,
	_control_grouping_move_url,
	_control_grouping_look,
	_control_grouping_look_horizontal
};

/* a whole mouse or stick; the names are ours */
enum
{
	_axis_device_none = 0,
	_axis_device_mouse,
	_axis_device_left_stick,
	_axis_device_right_stick
};

/* the buttons of a mouse mapping that are none: its directions and the wheel; the names are ours */
enum
{
	_mouse_axis_left = NUMBER_OF_MOUSE_BUTTONS,
	_mouse_axis_right,
	_mouse_axis_up,
	_mouse_axis_down,
	_mouse_axis_wheel_forward,
	_mouse_axis_wheel_back,
	_mouse_axis_all = 16
};

/* ---------- types */

struct s_last_known_session_state
{
	e_network_game_hopper hopper;
	c_static_wchar_string<512> map_name;
	c_static_wchar_string<512> variant_name;
	c_static_wchar_string<512> gametype;
	c_static_wchar_string<512> squad_leader;
	long player_count;
	string_id active_multiplayer_protocol;
};

typedef void (*t_parse_private_use_character_proc)(e_utf32 character, c_static_wchar_string<512> *out_string);

struct s_emoticon_entry
{
	wchar_t const *text;
	wchar_t replacement;
};

struct s_private_use_character_entry
{
	wchar_t const *name;
	e_utf32 character;
	t_parse_private_use_character_proc parse_proc;
};

/* ---------- prototypes */

bool parse_string_internal(wchar_t *text, long maximum_characters, bool second_pass);
static bool wchar_string_begins_with(wchar_t const *string, wchar_t const *begins_with);
static long get_axis_device_of_control(long control);
static bool control_grouping_is_on_one_device(long grouping);
long stick_from_gamepad_button(long button);
long network_map_download_get_progress(void);
bool user_interface_squad_is_hosted_by_server();
static wchar_t get_gamepad_button_character(long button);
s_input_button_mapping get_control_button_text(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index, string_id const *mouse_string_ids);
s_input_button_mapping get_control_button_prompt(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index);
static long wchar_hex_digit(wchar_t character);
static bool wchar_is_hex_digit(wchar_t character);

static void parse_gametype_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_variant_name_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hopper_name_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hopper_description_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_mapname_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_motion_sensor_enabled_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_teams_enabled_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vehicle_set_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_weapon_set_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_player_profile_name_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_player_gamertag_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_multiplayer_game_countdown_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_matchmaking_game_countdown_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_new_content_available(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_map_load_percent(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_name_of_player_who_last_delayed_countdown(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_build_number_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_squad_leader_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_live_service_qos_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_active_multiplayer_protocol_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_live_ui_driver_gamertag(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hud_quantity_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hud_betrayer_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hud_scoreboard_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_game_engine_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_target_online_player_gamertag(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_network_game_player_count(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_coop_level_name(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_coop_level_description(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_coop_difficulty(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_storage_blocks_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_controller_button_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_controller_stick_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_controller_verb_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_training_grouping_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_nested_grouping_string(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_map_download_percent(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_proposer(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_yes_votes(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_no_votes(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_booted_player(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_timer(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_variant(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_mapname(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_vote_pending_votes(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_resolution_change_seconds_remaining(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_target_player_clan_name(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_hour(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_minute(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_day(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_month(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_year(e_utf32 character, c_static_wchar_string<512> *text);
static void parse_animating_thumbstick(e_utf32 character, c_static_wchar_string<512> *text);

/* ---------- globals */

s_last_known_session_state g_last_known_session_state;
static bool g_debug_frame_text_bounds;

/* the buttons that the first pass of user_interface_parse_string wrote into a text, in this order, for the verbs of the second pass */
static s_input_button_mapping g_replacements[k_maximum_replacements];
static long replacement_count;


/* by the button or axis of the mouse; the names of both are ours */
static string_id g_mouse_prompt_string_ids[] =
{
	_string_id_prompt_mouse_button_left,
	_string_id_prompt_mouse_button_middle,
	_string_id_prompt_mouse_button_right,
	_string_id_prompt_mouse_button_5,
	_string_id_prompt_mouse_button_4,
	_string_id_prompt_mouse_button_6,
	_string_id_prompt_mouse_button_7,
	_string_id_prompt_mouse_button_8,
	_string_id_prompt_mouse_left,
	_string_id_prompt_mouse_right,
	_string_id_prompt_mouse_up,
	_string_id_prompt_mouse_down,
	_string_id_prompt_mouse_forward,
	_string_id_prompt_mouse_back,
};

static string_id g_mouse_mapping_string_ids[] =
{
	_string_id_mapping_mouse_button_left,
	_string_id_mapping_mouse_button_middle,
	_string_id_mapping_mouse_button_right,
	_string_id_mapping_mouse_button_5,
	_string_id_mapping_mouse_button_4,
	_string_id_mapping_mouse_button_6,
	_string_id_mapping_mouse_button_7,
	_string_id_mapping_mouse_button_8,
	_string_id_mapping_mouse_left,
	_string_id_mapping_mouse_right,
	_string_id_mapping_mouse_up,
	_string_id_mapping_mouse_down,
	_string_id_mapping_mouse_forward,
	_string_id_mapping_mouse_back,
};

static s_emoticon_entry const k_emoticon_table[k_emoticon_table_count] =
{
	{ L":)", _unicode_character_black_smiling_face },
	{ L":-)", _unicode_character_black_smiling_face },
	{ L":o)", _unicode_character_black_smiling_face },
	{ L":P", _unicode_character_private_use_taunt_face },
	{ L":-P", _unicode_character_private_use_taunt_face },
	{ L":oP", _unicode_character_private_use_taunt_face },
	{ L":(", _unicode_character_white_frowning_face },
	{ L":-(", _unicode_character_white_frowning_face },
	{ L":o(", _unicode_character_white_frowning_face },
	{ L":|", _unicode_character_private_use_neutral_face },
	{ L":-|", _unicode_character_private_use_neutral_face },
	{ L":o|", _unicode_character_private_use_neutral_face },
	{ L":D", _unicode_character_private_use_open_mouth },
	{ L":-D", _unicode_character_private_use_open_mouth },
	{ L":oD", _unicode_character_private_use_open_mouth },
	{ L";)", _unicode_character_private_use_winking_face },
	{ L";-)", _unicode_character_private_use_winking_face },
	{ L";o)", _unicode_character_private_use_winking_face },
};

static s_private_use_character_entry k_private_use_character_table[k_private_use_character_table_count] =
{
	{ L"&", (e_utf32)0x0026, NULL },
	{ L"a-button", _unicode_private_font_icon_a_button, NULL },
	{ L"b-button", _unicode_private_font_icon_b_button, NULL },
	{ L"x-button", _unicode_private_font_icon_x_button, NULL },
	{ L"y-button", _unicode_private_font_icon_y_button, NULL },
	{ L"black-button", _unicode_private_font_icon_black_button, NULL },
	{ L"white-button", _unicode_private_font_icon_white_button, NULL },
	{ L"left-trigger", _unicode_private_font_icon_left_trigger, NULL },
	{ L"right-trigger", _unicode_private_font_icon_right_trigger, NULL },
	{ L"dpad-up", _unicode_private_font_icon_dpad_up, NULL },
	{ L"dpad-down", _unicode_private_font_icon_dpad_down, NULL },
	{ L"dpad-left", _unicode_private_font_icon_dpad_left, NULL },
	{ L"dpad-right", _unicode_private_font_icon_dpad_right, NULL },
	{ L"start-button", _unicode_private_font_icon_start_button, NULL },
	{ L"back-button", _unicode_private_font_icon_back_button, NULL },
	{ L"left-thumb", _unicode_private_font_icon_left_thumb, NULL },
	{ L"right-thumb", _unicode_private_font_icon_right_thumb, NULL },
	{ L"left-stick", _unicode_private_font_icon_left_stick, NULL },
	{ L"right-stick", _unicode_private_font_icon_right_stick, NULL },
	{ L"mapname", _unicode_private_use_mapname, parse_mapname_string },
	{ L"gametype", _unicode_private_use_gametype, parse_gametype_string },
	{ L"variant", _unicode_private_use_variant, parse_variant_name_string },
	{ L"hopper_name", _unicode_private_use_hopper_name, parse_hopper_name_string },
	{ L"hopper_description", _unicode_private_use_hopper_description, parse_hopper_description_string },
	{ L"motion_sensor_enabled", _unicode_private_use_motion_sensor_enabled, parse_motion_sensor_enabled_string },
	{ L"teams_enabled", _unicode_private_use_teams_enabled, parse_teams_enabled_string },
	{ L"vehicle_set", _unicode_private_use_vehicle_set, parse_vehicle_set_string },
	{ L"weapon_set", _unicode_private_use_weapon_set, parse_weapon_set_string },
	{ L"player0_profile_name", _unicode_private_use_player0_profile_name, parse_player_profile_name_string },
	{ L"player1_profile_name", _unicode_private_use_player1_profile_name, parse_player_profile_name_string },
	{ L"player2_profile_name", _unicode_private_use_player2_profile_name, parse_player_profile_name_string },
	{ L"player3_profile_name", _unicode_private_use_player3_profile_name, parse_player_profile_name_string },
	{ L"player0_gamertag", _unicode_private_use_player0_gamertag, parse_player_gamertag_string },
	{ L"player1_gamertag", _unicode_private_use_player1_gamertag, parse_player_gamertag_string },
	{ L"player2_gamertag", _unicode_private_use_player2_gamertag, parse_player_gamertag_string },
	{ L"player3_gamertag", _unicode_private_use_player3_gamertag, parse_player_gamertag_string },
	{ L"countdown", _unicode_private_use_countdown, parse_multiplayer_game_countdown_string },
	{ L"name_of_last_person_to_delay_countdown", _unicode_private_use_name_of_last_person_to_delay_countdown, parse_name_of_player_who_last_delayed_countdown },
	{ L"build_number", _unicode_private_use_build_number, parse_build_number_string },
	{ L"leader", _unicode_private_use_leader, parse_squad_leader_string },
	{ L"qprs", _unicode_private_use_live_service_qos_probes_sent, parse_live_service_qos_string },
	{ L"qprr", _unicode_private_use_live_service_qos_probes_received, parse_live_service_qos_string },
	{ L"qpimi", _unicode_private_use_live_service_qos_ping_minimum, parse_live_service_qos_string },
	{ L"qpime", _unicode_private_use_live_service_qos_ping_median, parse_live_service_qos_string },
	{ L"qbwd", _unicode_private_use_live_service_qos_bandwidth_downstream, parse_live_service_qos_string },
	{ L"qbwu", _unicode_private_use_live_service_qos_bandwidth_upstream, parse_live_service_qos_string },
	{ L"qmaxm", _unicode_private_use_live_max_machines, parse_live_service_qos_string },
	{ L"qebw", _unicode_private_use_live_estimated_bandwidth, parse_live_service_qos_string },
	{ L"qnat", _unicode_private_use_live_nat_type, parse_live_service_qos_string },
	{ L"active_multiplayer_protocol", _unicode_private_use_active_multiplayer_protocol, parse_active_multiplayer_protocol_string },
	{ L"live_ui_driver_gamertag", _unicode_private_use_live_ui_driver_gamertag, parse_live_ui_driver_gamertag },
	{ L"battle_rifle", _unicode_private_font_icon_weapon_battle_rifle, NULL },
	{ L"bomb", _unicode_private_font_icon_weapon_bomb, NULL },
	{ L"brute_shot", _unicode_private_font_icon_weapon_brute_shot, NULL },
	{ L"carbine", _unicode_private_font_icon_weapon_carbine, NULL },
	{ L"flag", _unicode_private_font_icon_weapon_flag, NULL },
	{ L"flak_cannon", _unicode_private_font_icon_weapon_flak_cannon, NULL },
	{ L"flamethrower", _unicode_private_font_icon_weapon_flamethrower, NULL },
	{ L"fuel_rod", _unicode_private_font_icon_weapon_fuel_rod, NULL },
	{ L"magnum", _unicode_private_font_icon_weapon_magnum, NULL },
	{ L"needler", _unicode_private_font_icon_weapon_needler, NULL },
	{ L"oddball", _unicode_private_font_icon_weapon_oddball, NULL },
	{ L"plasma_pistol", _unicode_private_font_icon_weapon_plasma_pistol, NULL },
	{ L"plasma_rifle", _unicode_private_font_icon_weapon_plasma_rifle, NULL },
	{ L"plasma_sword", _unicode_private_font_icon_weapon_plasma_sword, NULL },
	{ L"rocket_launcher", _unicode_private_font_icon_weapon_rocket_launcher, NULL },
	{ L"shotgun", _unicode_private_font_icon_weapon_shotgun, NULL },
	{ L"smg", _unicode_private_font_icon_weapon_smg, NULL },
	{ L"silenced_smg", _unicode_private_font_icon_weapon_silenced_smg, NULL },
	{ L"sniper", _unicode_private_font_icon_weapon_sniper, NULL },
	{ L"beam_rifle", _unicode_private_font_icon_weapon_beam_rifle, NULL },
	{ L"disintegrator", _unicode_private_font_icon_weapon_disintegrator, NULL },
	{ L"sentinel_beam_weapon", _unicode_private_font_icon_weapon_sentinel_beam, NULL },
	{ L"sentinel_needle_weapon", _unicode_private_font_icon_weapon_sentinel_needle, NULL },
	{ L"sentinel_grenade_weapon", _unicode_private_font_icon_weapon_sentinel_grenade, NULL },
	{ L"sentinel_charge_weapon", _unicode_private_font_icon_weapon_sentinel_charge, NULL },
	{ L"brute_plasma_rifle", _unicode_private_font_icon_weapon_brute_plasma_rifle, NULL },
	{ L"hud_quantity", _unicode_private_use_hud_quantity, parse_hud_quantity_string },
	{ L"hud_betraying_player", _unicode_private_use_hud_betraying_player, parse_hud_betrayer_string },
	{ L"ge_round_time_left", _unicode_private_use_game_engine_round_time_left, parse_game_engine_string },
	{ L"target_player_gamertag", _unicode_private_use_target_player_gamertag, parse_target_online_player_gamertag },
	{ L"game_player_count", _unicode_private_use_network_game_player_count, parse_network_game_player_count },
	{ L"coop_level_name", _unicode_private_use_coop_level_name, parse_coop_level_name },
	{ L"coop_level_description", _unicode_private_use_coop_level_description, parse_coop_level_description },
	{ L"coop_difficulty", _unicode_private_use_coop_difficulty, parse_coop_difficulty },
	{ L"hud_scoreboard_player_score", _unicode_private_use_hud_scoreboard_player_score, parse_hud_scoreboard_string },
	{ L"hud_scoreboard_other_player_score", _unicode_private_use_hud_scoreboard_other_player_score, parse_hud_scoreboard_string },
	{ L"hud_scoreboard_variant_name", _unicode_private_use_hud_scoreboard_variant_name, parse_hud_scoreboard_string },
	{ L"hud_scoreboard_time_left", _unicode_private_use_hud_scoreboard_time_left, parse_hud_scoreboard_string },
	{ L"edit_player_profile_name", _unicode_private_use_edit_player_profile_name, parse_player_profile_name_string },
	{ L"player_profile_blocks", _unicode_private_use_player_profile_blocks, parse_storage_blocks_string },
	{ L"game_variant_blocks", _unicode_private_use_game_variant_blocks, parse_storage_blocks_string },
	{ L"playlist_blocks", _unicode_private_use_playlist_blocks, parse_storage_blocks_string },
	{ L"saved_film_blocks", _unicode_private_use_saved_film_blocks, parse_storage_blocks_string },
	{ L"target_player_clan_name", _unicode_private_use_target_player_clan_name, parse_target_player_clan_name },
	{ L"hour_12", _unicode_private_use_hour_12, parse_hour },
	{ L"hour_24", _unicode_private_use_hour_24, parse_hour },
	{ L"minute", _unicode_private_use_minute, parse_minute },
	{ L"day", _unicode_private_use_day, parse_day },
	{ L"month", _unicode_private_use_month, parse_month },
	{ L"year", _unicode_private_use_year, parse_year },
	{ L"saved_game_size", _unicode_private_use_saved_game_size, parse_storage_blocks_string },
	{ L"total_minimal_storage_blocks", _unicode_private_use_total_minimal_storage_blocks, parse_storage_blocks_string },
	{ L"button_jump", _unicode_private_use_button_jump, parse_controller_button_string },
	{ L"button_switch_grenade", _unicode_private_use_button_switch_grenade, parse_controller_button_string },
	{ L"button_action_reload", _unicode_private_use_button_action_reload, parse_controller_button_string },
	{ L"button_switch_weapon", _unicode_private_use_button_switch_weapon, parse_controller_button_string },
	{ L"button_pickup_weapon", _unicode_private_use_button_pickup_weapon, parse_controller_button_string },
	{ L"button_take_weapon", _unicode_private_use_button_take_weapon, parse_controller_button_string },
	{ L"button_melee_attack", _unicode_private_use_button_melee_attack, parse_controller_button_string },
	{ L"button_flashlight", _unicode_private_use_button_flashlight, parse_controller_button_string },
	{ L"button_throw_grenade", _unicode_private_use_button_throw_grenade, parse_controller_button_string },
	{ L"button_fire", _unicode_private_use_button_fire, parse_controller_button_string },
	{ L"button_start", _unicode_private_use_button_start, parse_controller_button_string },
	{ L"button_back", _unicode_private_use_button_back, parse_controller_button_string },
	{ L"button_stealth", _unicode_private_use_button_stealth, parse_controller_button_string },
	{ L"button_chat", _unicode_private_use_button_chat, parse_controller_button_string },
	{ L"button_crouch", _unicode_private_use_button_crouch, parse_controller_button_string },
	{ L"button_scope_zoom_in", _unicode_private_use_button_scope_zoom_in, parse_controller_button_string },
	{ L"button_scope_zoom_out", _unicode_private_use_button_scope_zoom_out, parse_controller_button_string },
	{ L"button_scope_zoom", _unicode_private_use_button_scope_zoom, parse_controller_button_string },
	{ L"button_lean_left", _unicode_private_use_button_lean_left, parse_controller_button_string },
	{ L"button_lean_right", _unicode_private_use_button_lean_right, parse_controller_button_string },
	{ L"button_touch_device", _unicode_private_use_button_touch_device, parse_controller_button_string },
	{ L"button_banshee_bomb", _unicode_private_use_button_banshee_bomb, parse_controller_button_string },
	{ L"button_trick", _unicode_private_use_button_trick, parse_controller_button_string },
	{ L"button_brake", _unicode_private_use_button_brake, parse_controller_button_string },
	{ L"button_speed_boost", _unicode_private_use_button_speed_boost, parse_controller_button_string },
	{ L"button_accept", _unicode_private_use_button_accept, parse_controller_button_string },
	{ L"button_cancel", _unicode_private_use_button_cancel, parse_controller_button_string },
	{ L"button_verb1", _unicode_private_use_button_verb1, parse_controller_verb_string },
	{ L"button_verb2", _unicode_private_use_button_verb2, parse_controller_verb_string },
	{ L"button_verb3", _unicode_private_use_button_verb3, parse_controller_verb_string },
	{ L"button_verb4", _unicode_private_use_button_verb4, parse_controller_verb_string },
	{ L"stick_move", _unicode_private_use_stick_move, parse_controller_stick_string },
	{ L"stick_look", _unicode_private_use_stick_look, parse_controller_stick_string },
	{ L"animating_left_thumbstick", _unicode_private_use_animating_left_thumbstick, parse_animating_thumbstick },
	{ L"animating_right_thumbstick", _unicode_private_use_animating_right_thumbstick, parse_animating_thumbstick },
	{ L"matchmaking_countdown", _unicode_private_use_matchmaking_countdown, parse_matchmaking_game_countdown_string },
	{ L"new-content", _unicode_private_use_new_content_available, parse_new_content_available },
	{ L"map_load_percent", _unicode_private_use_map_load_percent, parse_map_load_percent },
	{ L"button_dual_fire", _unicode_private_use_button_fire_dual_weapon, parse_controller_button_string },
	{ L"button_flip_vehicle", _unicode_private_use_button_flip_vehicle, parse_controller_button_string },
	{ L"button_enter_vehicle", _unicode_private_use_button_enter_vehicle, parse_controller_button_string },
	{ L"button_evict_from_vehicle", _unicode_private_use_button_evict_from_vehicle, parse_controller_button_string },
	{ L"button_board_vehicle", _unicode_private_use_button_board_vehicle, parse_controller_button_string },
	{ L"button_pickup_dual_wield", _unicode_private_use_button_pickup_dual_wield, parse_controller_button_string },
	{ L"training_looklong_grouping", _unicode_private_use_training_looklong_grouping, parse_training_grouping_string },
	{ L"training_looklongH_grouping", _unicode_private_use_training_looklong_horizontal_grouping, parse_training_grouping_string },
	{ L"training_move_grouping", _unicode_private_use_training_move_grouping, parse_training_grouping_string },
	{ L"training_moveURL_grouping", _unicode_private_use_training_move_url_grouping, parse_training_grouping_string },
	{ L"button_move_forward", _unicode_private_use_button_move_forward, parse_controller_button_string },
	{ L"button_move_backward", _unicode_private_use_button_move_backward, parse_controller_button_string },
	{ L"button_strafe_left", _unicode_private_use_button_strafe_left, parse_controller_button_string },
	{ L"button_strafe_right", _unicode_private_use_button_strafe_right, parse_controller_button_string },
	{ L"button_yaw_left", _unicode_private_use_button_yaw_left, parse_controller_button_string },
	{ L"button_yaw_right", _unicode_private_use_button_yaw_right, parse_controller_button_string },
	{ L"button_pitch_forward", _unicode_private_use_button_pitch_forward, parse_controller_button_string },
	{ L"button_pitch_backward", _unicode_private_use_button_pitch_backward, parse_controller_button_string },
	{ L"grouping_EOS", _unicode_private_use_grouping_end_of_string, parse_training_grouping_string },
	{ L"looklong_grouping_nested", _unicode_private_use_looklong_grouping_nested, parse_nested_grouping_string },
	{ L"move_grouping_nested", _unicode_private_use_move_grouping_nested, parse_nested_grouping_string },
	{ L"keyboard_button_background0", _unicode_private_font_icon_keyboard_button_background0, NULL },
	{ L"keyboard_button_background1", _unicode_private_font_icon_keyboard_button_background1, NULL },
	{ L"keyboard_button_background2", _unicode_private_font_icon_keyboard_button_background2, NULL },
	{ L"keyboard_button_background3", _unicode_private_font_icon_keyboard_button_background3, NULL },
	{ L"footer_button_bg0_normal", _unicode_private_font_icon_footer_button_background0_normal, NULL },
	{ L"footer_button_bg1_normal", _unicode_private_font_icon_footer_button_background1_normal, NULL },
	{ L"footer_button_bg2_normal", _unicode_private_font_icon_footer_button_background2_normal, NULL },
	{ L"footer_button_bg0_hovered", _unicode_private_font_icon_footer_button_background0_hovered, NULL },
	{ L"footer_button_bg1_hovered", _unicode_private_font_icon_footer_button_background1_hovered, NULL },
	{ L"footer_button_bg2_hovered", _unicode_private_font_icon_footer_button_background2_hovered, NULL },
	{ L"gold-only", _unicode_private_font_icon_gold_only, NULL },
	{ L"map-download-percent", _unicode_private_use_map_download_percent, parse_map_download_percent },
	{ L"proposer", _unicode_private_use_vote_proposer, parse_vote_proposer },
	{ L"yes_votes", _unicode_private_use_vote_yes_votes, parse_vote_yes_votes },
	{ L"no_votes", _unicode_private_use_vote_no_votes, parse_vote_no_votes },
	{ L"vote_booted", _unicode_private_use_vote_booted_player, parse_vote_booted_player },
	{ L"vote_timer", _unicode_private_use_vote_timer, parse_vote_timer },
	{ L"vote_variant", _unicode_private_use_vote_variant, parse_vote_variant },
	{ L"vote_mapname", _unicode_private_use_vote_mapname, parse_vote_mapname },
	{ L"pending_votes", _unicode_private_use_vote_pending_votes, parse_vote_pending_votes },
	{ L"resolution_change_seconds_remaining", _unicode_private_use_resolution_change_seconds_remaining, parse_resolution_change_seconds_remaining },
};

/* ---------- public code */

/* nothing calls it */
long user_interface_get_resolution_change_seconds_remaining(void)
{
	return c_screen_confirm_resolution::get_seconds_remaining();
}

c_user_interface_text::c_user_interface_text(void) :
	m_font(_terminal_font),
	m_color(),
	m_flags(0),
	m_format_flags(1),
	m_style(_text_style_plain),
	m_justification((e_text_justification)2),
	m_scale(1.0f),
	m_controller_index(k_no_controller),
	m_tab_stop_count(0),
	m_rendered_length(NONE),
	m_actual_length(0),
	m_last_rendered_time(0)
{
	m_color.blue = 1.0f;
	m_color.green = 1.0f;
	m_color.red = 1.0f;
}

c_user_interface_text::~c_user_interface_text(void)
{
}

void c_user_interface_text::initialize(
	wchar_t const *initial_string,
	short unused_buffer_size,
	e_font_id font,
	real_rgb_color const *color,
	short flags,
	e_text_style style,
	e_text_justification justification,
	e_controller_index controller_index)
{
	match_assert(THIS_FILE, 429, initial_string != NULL);
	set_string(initial_string);
	m_font = font;
	m_color = *color;
	m_flags = flags;
	m_style = style;
	m_justification = justification;
	m_controller_index = controller_index;
}

void c_user_interface_text::render(
	rectangle2d const *text_rect,
	rectangle2d const *clip_rect,
	real depth,
	real alpha,
	rectangle2d const *window_bounds)
{
	wchar_t const *string = get_string();
	if (string && string[0] &&
		text_rect->x1 - text_rect->x0 != 0 &&
		text_rect->y1 - text_rect->y0 != 0)
	{
		s_user_interface_shared_globals const *ui_globals = user_interface_shared_tag_globals_try_and_get();
		wchar_t cursor = ui_globals ? ui_globals->incremental_text_block_character : k_default_incremental_cursor_character;
		wchar_t rendered_text[k_maximum_user_interface_text_rendered_length];
		ustrnzcpy(rendered_text, string, k_maximum_user_interface_text_rendered_length);

		if (get_rendering_incrementally())
		{
			unsigned long current_time = user_interface_milliseconds();
			match_assert(THIS_FILE, 469, m_rendered_length<m_actual_length);
			m_rendered_length = m_rendered_length > k_maximum_user_interface_text_rendered_length - 2
				? k_maximum_user_interface_text_rendered_length - 2
				: m_rendered_length;
			rendered_text[m_rendered_length] = cursor;
			rendered_text[m_rendered_length + 1] = 0;

			if (m_last_rendered_time == 0)
			{
				m_last_rendered_time = current_time;
			}
			else
			{
				unsigned long delay = ui_globals
					? ui_globals->incremental_text_update_period_milliseconds
					: k_default_incremental_character_delay_milliseconds;
				if (current_time - m_last_rendered_time >= delay)
				{
					m_last_rendered_time = current_time;
					m_rendered_length++;
					if (m_rendered_length == m_actual_length)
					{
						m_rendered_length = NONE;
					}
				}
			}
		}

		user_interface_parse_string(rendered_text, k_maximum_user_interface_text_rendered_length);

		if (TEST_BIT(m_flags, _user_interface_text_pulse_bit))
		{
			real k_pulse_frequency = 3.0f;
			real k_seconds_per_millisecond = 0.001f;
			real pulse_alpha = (cosine((real)user_interface_milliseconds() * k_seconds_per_millisecond * k_pulse_frequency) + 1.0f) * 0.5f;
			alpha *= pulse_alpha;
		}

		if (TEST_BIT(m_flags, _user_interface_text_render_uppercase_bit))
		{
			ustrnupr(rendered_text, k_maximum_user_interface_text_rendered_length);
		}

		draw_string_set_font(m_font);
		draw_string_set_format(m_style, m_justification, m_format_flags, TEST_BIT(m_flags, _user_interface_text_unknown3_bit));

		real_argb_color text_color;
		text_color.alpha = alpha;
		text_color.rgb = m_color;

		real_argb_color argb_color;
		argb_color.alpha = TEST_BIT(m_flags, _user_interface_text_no_shadow_bit) ? 0.0f : alpha;
		argb_color.red = argb_color.green = argb_color.blue = 0.0f;

		draw_string_set_color(&text_color);
		draw_string_set_shadow_color(&argb_color);

		real_point3d p1;
		real_point3d bottom_right;
		p1.x = (real)text_rect->x0;
		p1.y = (real)text_rect->y0;
		p1.z = depth;

		bottom_right.x = (real)text_rect->x1;
		bottom_right.y = (real)text_rect->y1;
		bottom_right.z = depth;

		user_interface_transform_real_point3d(&p1, window_bounds);
		user_interface_transform_real_point3d(&bottom_right, window_bounds);

		bool string_cached;
		rectangle2d screen_text_rect;
		screen_text_rect.x0 = (short)p1.x;
		screen_text_rect.y0 = (short)p1.y;
		screen_text_rect.x1 = (short)bottom_right.x;
		screen_text_rect.y1 = (short)((bottom_right.y - p1.y) / rasterizer_globals.aspect_scale + bottom_right.y - (bottom_right.y - p1.y));

		rectangle2d bounds;
		if (clip_rect)
		{
			p1.x = (real)clip_rect->x0;
			p1.y = (real)clip_rect->y0;
			p1.z = depth;

			bottom_right.x = (real)clip_rect->x1;
			bottom_right.y = (real)clip_rect->y1;
			bottom_right.z = depth;

			user_interface_transform_real_point3d(&p1, window_bounds);
			user_interface_transform_real_point3d(&bottom_right, window_bounds);

			bounds.x0 = (short)p1.x;
			bounds.y0 = (short)p1.y;
			bounds.x1 = (short)((bottom_right.x - p1.x) / rasterizer_globals.aspect_scale + bottom_right.x - (bottom_right.x - p1.x));
			bounds.y1 = (short)((bottom_right.y - p1.y) / rasterizer_globals.aspect_scale + bottom_right.y - (bottom_right.y - p1.y));
		}
		else
		{
			bounds = screen_text_rect;
		}

		if (m_tab_stop_count > 0)
		{
			short tab_stops[k_ui_text_max_tab_stops];
			match_assert(THIS_FILE, 560, m_tab_stop_count < _countof(tab_stops));
			for (long i = 0; i < m_tab_stop_count && i < _countof(tab_stops); i++)
			{
				tab_stops[i] = m_tab_stops[i] + screen_text_rect.x0;
			}
			draw_string_set_tab_stops(tab_stops, (short)m_tab_stop_count);
		}
		else
		{
			draw_string_set_tab_stops(NULL, 0);
		}

		match_assert(THIS_FILE, 574, (text_rect->x1-text_rect->x0)!=0);
		real scale = (bottom_right.x - p1.x) * m_scale / (real)(text_rect->x1 - text_rect->x0);

		string_cached = precache_wchar_string(rendered_text);
		if (string_cached)
		{
			rasterizer_draw_wchar_string_scaled(&screen_text_rect, &bounds, NULL, 0, rendered_text, scale, NULL, NULL);
		}
	}

	if (g_debug_frame_text_bounds)
	{
		real_argb_color frame_color;
		frame_color.alpha = alpha;
		frame_color.red = 1.0f;
		frame_color.green = 1.0f;
		frame_color.blue = 1.0f;
		frame_rectangle2d(text_rect, depth, &frame_color, window_bounds);
	}
	draw_string_set_tab_stops(NULL, 0);
}

void c_user_interface_text::compute_caret_bounds(
	rectangle2d const *text_rect,
	real depth,
	rectangle2d const *window_bounds,
	short caret_position_characters,
	rectangle2d *out_caret_bounds,
	bool scroll_to_caret)
{
	rectangle2d text_bounds;

	if (!scroll_to_caret)
	{
		user_interface_text_compute_bounds(
			get_string(),
			m_font,
			m_style,
			m_justification,
			m_format_flags,
			m_scale,
			text_rect,
			depth,
			window_bounds,
			caret_position_characters,
			out_caret_bounds,
			&text_bounds);
	}
	else
	{
		user_interface_text_compute_bounds(
			get_string(),
			m_font,
			m_style,
			m_justification,
			m_format_flags,
			m_scale,
			text_rect,
			depth,
			window_bounds,
			(short)wcslen(get_string()),
			out_caret_bounds,
			&text_bounds);

		real text_end = 0.0f;
		if (wcslen(get_string()) != 0)
		{
			text_end = text_bounds.x1;
		}

		rectangle2d remaining_bounds;
		user_interface_text_compute_bounds(
			get_string() + caret_position_characters,
			m_font,
			m_style,
			m_justification,
			m_format_flags,
			m_scale,
			text_rect,
			depth,
			window_bounds,
			(short)wcslen(get_string() + caret_position_characters),
			out_caret_bounds,
			&remaining_bounds);
		real remaining_width = remaining_bounds.x1 - remaining_bounds.x0;
		if (remaining_width < 0.0f)
		{
			remaining_width = 0.0f;
		}

		user_interface_text_compute_bounds(
			get_string(),
			m_font,
			m_style,
			m_justification,
			m_format_flags,
			m_scale,
			text_rect,
			depth,
			window_bounds,
			caret_position_characters,
			out_caret_bounds,
			&text_bounds);
		real caret_width = out_caret_bounds->x1 - out_caret_bounds->x0;
		if (text_end != 0.0f)
		{
			out_caret_bounds->x0 = (short)(text_end - remaining_width - caret_width);
			out_caret_bounds->x1 = (short)(out_caret_bounds->x0 + caret_width);
		}
	}
}

void c_user_interface_text::compute_text_bounds(
	rectangle2d const *text_rect,
	real depth,
	rectangle2d const *window_bounds,
	rectangle2d *out_text_bounds)
{
	wchar_t const *string = get_string();
	long length = ustrlen(string);
	rectangle2d unused_caret_bounds;
	compute_bounds_internal(text_rect, depth, window_bounds, (short)length, &unused_caret_bounds, out_text_bounds);
}

void c_user_interface_text::compute_bounds_internal(
	rectangle2d const *text_rect,
	real depth,
	rectangle2d const *window_bounds,
	short caret_position_characters,
	rectangle2d *out_caret_bounds,
	rectangle2d *out_text_bounds)
{
	user_interface_text_compute_bounds(
		get_string(),
		m_font,
		m_style,
		m_justification,
		m_format_flags,
		m_scale,
		text_rect,
		depth,
		window_bounds,
		caret_position_characters,
		out_caret_bounds,
		out_text_bounds);
}

void user_interface_text_compute_bounds(
	wchar_t const *string,
	e_font_id font,
	e_text_style style,
	e_text_justification justification,
	short format_flags,
	real scale,
	rectangle2d const *text_rect,
	real depth,
	rectangle2d const *window_bounds,
	short caret_position_characters,
	rectangle2d *out_caret_bounds,
	rectangle2d *out_text_bounds)
{
	match_assert(THIS_FILE, 687, 0<=caret_position_characters && caret_position_characters<k_maximum_user_interface_text_rendered_length);
	match_assert(THIS_FILE, 688, out_caret_bounds!=NULL);
	match_assert(THIS_FILE, 689, out_text_bounds);

	wchar_t rendered_text[k_maximum_user_interface_text_rendered_length];
	if (string && string[0])
	{
		ustrnzcpy(rendered_text, string, k_maximum_user_interface_text_rendered_length);
	}
	else
	{
		rendered_text[0] = 0;
	}

	rendered_text[caret_position_characters] = 0;
	user_interface_parse_string(rendered_text, k_maximum_user_interface_text_rendered_length);

	draw_string_set_font(font);
	draw_string_set_format(style, justification, format_flags, false);

	real_point3d top_left;
	top_left.x = (real)text_rect->x0;
	top_left.y = (real)text_rect->y0;
	top_left.z = depth;

	real_point3d bottom_right;
	bottom_right.x = (real)text_rect->x1;
	bottom_right.y = (real)text_rect->y1;
	bottom_right.z = depth;

	user_interface_transform_real_point3d(&top_left, window_bounds);
	user_interface_transform_real_point3d(&bottom_right, window_bounds);

	rectangle2d transformed_text_rect;
	transformed_text_rect.x0 = (short)top_left.x;
	transformed_text_rect.y0 = (short)top_left.y;
	transformed_text_rect.x1 = (short)bottom_right.x;
	transformed_text_rect.y1 = (short)bottom_right.y;

	match_assert(THIS_FILE, 720, (text_rect->x1-text_rect->x0)!=0);
	real draw_scale = (bottom_right.x - top_left.x) * scale / (real)(text_rect->x1 - text_rect->x0);

	rectangle2d text_bounds;
	draw_wchar_string_compute_bounds(&transformed_text_rect, rendered_text, &text_bounds, out_caret_bounds, draw_scale);

	out_text_bounds->x0 = transformed_text_rect.x0;
	out_text_bounds->y0 = transformed_text_rect.y0;
	out_text_bounds->x1 = text_bounds.x1;
	out_text_bounds->y1 = text_bounds.y1;
}

void c_user_interface_text::set_tab_stops(short const *tab_stops, long tab_stop_count)
{
	match_assert(THIS_FILE, 753, tab_stop_count <= k_ui_text_max_tab_stops);
	csmemcpy(m_tab_stops, tab_stops, tab_stop_count * sizeof(short));
	m_tab_stop_count = tab_stop_count;
}

real c_user_interface_text::get_percent_of_text_being_rendered(void)
{
	real result;
	if (get_rendering_incrementally())
	{
		match_assert(THIS_FILE, 768, m_rendered_length<m_actual_length);
		result = (real)m_rendered_length / (real)m_actual_length;
	}
	else
	{
		result = 1.0f;
	}
	return result;
}

bool wchar_parse_private_use_characters(wchar_t *string)
{
	match_assert(THIS_FILE, 784, ustrlen(L"") == 0);
	long buffer_size = (ustrlen(string) + 1) * sizeof(wchar_t);
	bool success = true;
	wchar_t *current = string;
	while (*current != 0)
	{
		if (*current == L'&')
		{
			long replace_length = 0;
			e_utf32 replace_with;
			for (long index = 0; replace_length == 0 && index < NUMBEROF(k_private_use_character_table); index++)
			{
				if (wchar_string_begins_with(current + 1, k_private_use_character_table[index].name))
				{
					replace_length = ustrlen(k_private_use_character_table[index].name) + 1;
					replace_with = k_private_use_character_table[index].character;
				}
			}

			if (replace_length == 0 &&
				current[0] == L'&' &&
				current[1] == L'U' &&
				current[2] == L'+' &&
				wchar_is_hex_digit(current[3]) &&
				wchar_is_hex_digit(current[4]) &&
				wchar_is_hex_digit(current[5]) &&
				wchar_is_hex_digit(current[6]))
			{
				long value = 0;
				replace_length = 7;
				value = (value << 4) | wchar_hex_digit(current[3]);
				value = (value << 4) | wchar_hex_digit(current[4]);
				value = (value << 4) | wchar_hex_digit(current[5]);
				value = (value << 4) | wchar_hex_digit(current[6]);
				replace_with = (e_utf32)value;
			}

			if (replace_length != 0)
			{
				long remaining_length = ustrlen(current);
				match_assert(THIS_FILE, 833, replace_length >= 1);
				memmove_guarded(current + 1, current + replace_length, (remaining_length + 1 - replace_length) * sizeof(wchar_t), string, buffer_size);
				*current = (wchar_t)replace_with;
			}
			else
			{
				success = false;
			}
		}
		current++;
	}
	return success;
}

void strip_private_use_characters(wchar_t *text_buffer, long count)
{
	wchar_t const k_replacement_character = _unicode_character_not_found;
	match_assert(THIS_FILE, 857, text_buffer!=NULL);
	match_assert(THIS_FILE, 858, !(is_private_use_character(*text_buffer)));
	while (count > 0 && *text_buffer != 0)
	{
		if (is_private_use_character(*text_buffer))
		{
			*text_buffer = k_replacement_character;
		}
		text_buffer++;
		count--;
	}
}

/* the number of characters if the string begins like an emoticon, otherwise 0 */
long user_interface_text_get_emoticon_length(wchar_t const *string, long count)
{
	for (long i = 0; i < NUMBEROF(k_emoticon_table); i++)
	{
		if (wcsncmp(string, k_emoticon_table[i].text, MIN(wcslen(k_emoticon_table[i].text), count)) == 0)
		{
			return count;
		}
	}

	return 0;
}

/* nothing calls it: what it was asked is unknown, and so is its name */
bool user_interface_text_unknown(void)
{
	return false;
}

bool parse_string_internal(wchar_t *text, long maximum_characters, bool second_pass)
{
	long text_buffer_length = ustrlen(text);
	bool has_verbs = false;

	match_assert(THIS_FILE, 942, text_buffer_length >= 0);

	for (wchar_t *target_text = text; *target_text != 0; target_text++)
	{
		c_static_wchar_string<512> replacement;
		e_utf32 ch = (e_utf32)*target_text;
		long target_text_length = 0;

		if (ch >= k_first_unicode_private_use_character && ch <= k_last_unicode_private_use_character)
		{
			for (long i = 0; i < NUMBEROF(k_private_use_character_table); i++)
			{
				if (ch == k_private_use_character_table[i].character)
				{
					if (k_private_use_character_table[i].parse_proc)
					{
						if (ch == _unicode_private_use_grouping_end_of_string)
						{
							*target_text = 0;
						}
						else if (!second_pass && k_private_use_character_table[i].parse_proc == parse_controller_verb_string)
						{
							has_verbs = true;
						}
						else
						{
							if (k_private_use_character_table[i].parse_proc == parse_nested_grouping_string)
							{
								replacement.set(text);
							}
							else
							{
								replacement.clear();
							}
							k_private_use_character_table[i].parse_proc(ch, &replacement);
							target_text_length = 1;
						}
					}
					break;
				}
			}
		}

		if (target_text_length == 0)
		{
			for (long i = 0; i < NUMBEROF(k_emoticon_table); i++)
			{
				s_emoticon_entry const *entry = &k_emoticon_table[i];
				long emoticon_length = ustrlen(entry->text);
				if (ustrncmp(entry->text, target_text, emoticon_length) == 0)
				{
					wchar_t replacement_string[2];
					replacement_string[0] = entry->replacement;
					replacement_string[1] = 0;
					replacement.set(replacement_string);
					target_text_length = emoticon_length;
				}
			}
		}

		if (replacement.length() > 0)
		{
			long replacement_text_length = ustrlen(replacement.get_string());
			long difference = replacement_text_length - target_text_length;
			long characters_before_target_text = target_text - text;
			long characters_after_target_text = text_buffer_length - characters_before_target_text;
			if (text_buffer_length + difference < maximum_characters)
			{
				match_assert(THIS_FILE, 1020, characters_after_target_text >= 0);
				match_assert(THIS_FILE, 1021, replacement_text_length < maximum_characters-(target_text-text));
				memmove_guarded(
					target_text + replacement_text_length,
					target_text + target_text_length,
					characters_after_target_text * sizeof(wchar_t),
					text,
					maximum_characters * sizeof(wchar_t));
				csmemcpy(target_text, replacement.get_string(), replacement_text_length * sizeof(wchar_t));
				text_buffer_length += difference;
				text[text_buffer_length] = 0;
			}
			else
			{
				error(_error_silent, "text parsing failed because the provided buffer was too small!");
			}
			target_text--; /* the replacement is parsed as well */
		}
	}

	return has_verbs;
}

void user_interface_parse_normal_string(c_static_wchar_string<512> *text)
{
	wchar_t buffer[512];
	ustrnzcpy(buffer, text->get_string(), 511);
	user_interface_parse_string(buffer, 511);
	text->set(buffer);
}

void user_interface_parse_string(wchar_t *text_buffer, long buffer_length)
{
	replacement_count = 0;

	bool has_verbs = parse_string_internal(text_buffer, buffer_length, false);
	if (has_verbs)
	{
		parse_string_internal(text_buffer, buffer_length, has_verbs);
	}
}

void user_interface_text_make_safe(wchar_t *text_buffer, long count)
{
	strip_private_use_characters(text_buffer, count);
}

void debug_frame_text_bounds(bool enable)
{
	g_debug_frame_text_bounds = enable;
}

/* ---------- private code */

static bool wchar_string_begins_with(wchar_t const *string, wchar_t const *begins_with)
{
	wchar_t const *current_string = string;
	wchar_t const *current_begins_with = begins_with;
	bool is_equal = true;
	while (is_equal && *current_begins_with != 0)
	{
		if (*current_string != *current_begins_with)
		{
			is_equal = false;
		}
		current_string++;
		current_begins_with++;
	}
	return is_equal;
}

static long wchar_hex_digit(wchar_t character)
{
	long result = NONE;
	if (character >= L'0' && character <= L'9')
	{
		result = character - L'0';
	}
	else if (character >= L'a' && character <= L'f')
	{
		result = character - L'a' + 10;
	}
	else if (character >= L'A' && character <= L'F')
	{
		result = character - L'A' + 10;
	}
	return result;
}

static bool wchar_is_hex_digit(wchar_t character)
{
	return wchar_hex_digit(character) != NONE;
}

static void parse_gametype_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();
	if (globals)
	{
		s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
		long string_list_tag_index = globals->game_type_strings.index;
		string_id string_id = _string_id_empty_string;
		if (!game_variant)
		{
			game_variant = user_interface_get_edit_variant();
		}
		if (game_variant)
		{
			switch (game_variant->game_engine_index)
			{
			case _game_engine_type_none:
				string_id = _string_id_campaign;
				break;
			case _game_engine_type_ctf:
				string_id = _string_id_capture_the_flag;
				break;
			case _game_engine_type_assault:
				string_id = _string_id_assault;
				break;
			case _game_engine_type_slayer:
				string_id = _string_id_slayer;
				break;
			case _game_engine_type_oddball:
				string_id = _string_id_oddball;
				break;
			case _game_engine_type_king:
				string_id = _string_id_king_of_the_hill;
				break;
			case _game_engine_type_juggernaut:
				string_id = _string_id_juggernaut;
				break;
			case _game_engine_type_territories:
				string_id = _string_id_territories;
				break;
			}
		}
		if (string_id != _string_id_empty_string)
		{
			string_list_get_normal_string(string_list_tag_index, string_id, &g_last_known_session_state.gametype);
		}
	}
	text->set(g_last_known_session_state.gametype.get_string());
}

static void parse_variant_name_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_game_variant variant_buffer;
	bool name_replaced = false;
	s_game_variant const *variant = user_interface_game_settings_get_game_variant_for_display(&variant_buffer, &name_replaced);
	if (!variant)
	{
		variant = name_replaced ? &variant_buffer : user_interface_get_edit_variant();
	}
	wchar_t const *name = variant->name;
	if (wcslen(name) >= 1)
	{
		g_last_known_session_state.variant_name.set(name);
	}
	text->set(g_last_known_session_state.variant_name.get_string());
}

static void parse_hopper_name_string(e_utf32 character, c_static_wchar_string<512> *text)
{
}

static void parse_hopper_description_string(e_utf32 character, c_static_wchar_string<512> *text)
{
}

static void parse_mapname_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	wchar_t const *name = NULL;
	wchar_t censored_name[32];
	e_campaign_id map_campaign_id;
	e_map_id map_id;
	s_map_id const *custom_map_id = NULL;
	if (user_interface_game_settings_get_map(&map_campaign_id, &map_id, &custom_map_id))
	{
		if (map_campaign_id != _campaign_id_none)
		{
			s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(map_campaign_id, map_id);
			if (level)
			{
				name = campaign_ui_level_definition_get_name(level);
			}
		}
		else if (custom_map_id == NULL)
		{
			s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
			if (level)
			{
				name = multiplayer_ui_level_definition_get_name(level);
			}
		}
		else
		{
			bool acceptable = false;
			if (user_interface_squad_session_class_is_xbox_live() &&
				(!online_string_verify(custom_map_id->map_name, &acceptable) || !acceptable))
			{
				online_strings_censor_map_name(censored_name, NUMBEROF(censored_name));
				name = censored_name;
			}
			else
			{
				name = custom_map_id->map_name;
			}
		}
	}
	if (!name)
	{
		e_campaign_id campaign_id = user_interface_get_selected_campaign_id();
		e_map_id campaign_map_id = user_interface_get_selected_campaign_map_id();
		if (campaign_id != _campaign_id_none && campaign_map_id != _map_id_none)
		{
			s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, campaign_map_id);
			if (level)
			{
				name = campaign_ui_level_definition_get_name(level);
			}
		}
	}
	if (name)
	{
		g_last_known_session_state.map_name.set(name);
	}
	text->set((wchar_t const *)g_last_known_session_state.map_name);
}

static void parse_motion_sensor_enabled_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	if (variant)
	{
		if (variant->game_engine_flags.test(_game_engine_motion_sensor_bit))
		{
			user_interface_global_string_get(_string_id_on, text);
		}
		else
		{
			user_interface_global_string_get(_string_id_off, text);
		}
	}
	else
	{
		user_interface_global_string_get(_string_id_off, text);
	}
}

static void parse_teams_enabled_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();
	if (variant)
	{
		if (variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
		{
			user_interface_global_string_get(_string_id_enabled, text);
		}
		else
		{
			user_interface_global_string_get(_string_id_disabled, text);
		}
	}
	else
	{
		user_interface_global_string_get(_string_id_disabled, text);
	}
}

static void parse_vehicle_set_string(e_utf32 character, c_static_wchar_string<512> *text)
{
}

static void parse_weapon_set_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	user_interface_global_string_get(_string_id_normal, text);
}

static void parse_player_profile_name_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	e_controller_index controller_index;
	switch (character)
	{
	case _unicode_private_use_player0_profile_name:
		controller_index = _controller0;
		break;
	case _unicode_private_use_player1_profile_name:
		controller_index = _controller1;
		break;
	case _unicode_private_use_player2_profile_name:
		controller_index = _controller2;
		break;
	case _unicode_private_use_player3_profile_name:
		controller_index = _controller3;
		break;
	case _unicode_private_use_edit_player_profile_name:
		controller_index = k_no_controller;
		break;
	default:
		match_unreachable(THIS_FILE, 1403);
		break;
	}

	s_player_profile *profile_data;
	s_player_profile profile;
	long profile_index;

	if (controller_index == k_no_controller)
	{
		profile_data = user_interface_get_edit_player_profile();
		if (profile_data)
		{
			text->set(profile_data->name);
		}
	}
	else
	{
		user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
		text->set(profile.name);
	}
}

static void parse_player_gamertag_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	e_controller_index controller_index;
	switch (character)
	{
	case _unicode_private_use_player0_gamertag:
		controller_index = _controller0;
		break;
	case _unicode_private_use_player1_gamertag:
		controller_index = _controller1;
		break;
	case _unicode_private_use_player2_gamertag:
		controller_index = _controller2;
		break;
	case _unicode_private_use_player3_gamertag:
		controller_index = _controller3;
		break;
	default:
		match_unreachable(THIS_FILE, 1444);
		break;
	}

	/* 2007: there is only one */
	text->set_char(user_interface_guide_get()->get_gamertag());
}

static void parse_multiplayer_game_countdown_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	if (user_interface_squad_in_or_after_countdown())
	{
		long countdown_timer = user_interface_squad_get_countdown_timer();
		long minutes = countdown_timer / 60;
		long seconds = countdown_timer - minutes * 60;
		text->print(L"%d:%02d", minutes, seconds);
	}
	else
	{
		text->set(L"-:--");
	}
}

static void parse_matchmaking_game_countdown_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	match_vassert(THIS_FILE, 1477, false, "0 && \"code removal in progress\"");
}

static void parse_new_content_available(e_utf32 character, c_static_wchar_string<512> *text)
{
	text->clear();
}

static void parse_map_load_percent(e_utf32 character, c_static_wchar_string<512> *text)
{
	real progress = 0.0f;
	s_campaign_runtime_level_definition const *level_data = levels_get_selected_campaign_map();
	if (level_data)
	{
		progress = cache_file_map_progress(_scenario_type_solo, level_data->scenario_file);
	}
	text->print(L"%d", (long)(progress * 100.0f));
}

static void parse_name_of_player_who_last_delayed_countdown(e_utf32 character, c_static_wchar_string<512> *text)
{
	long delaying_player_index = user_interface_squad_get_countdown_delaying_player();
	if (delaying_player_index != NONE)
	{
		s_player_configuration const *player_configuration = user_interface_squad_get_player_data(delaying_player_index);
		if (player_configuration)
		{
			text->set(player_configuration->name);
		}
	}
}

static void parse_build_number_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	text->print(L"%hs %hs", " ", BUILD_STRING);
}

static void parse_squad_leader_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long leader_player_index = user_interface_squad_get_leader_absolute_index();
	if (leader_player_index != NONE)
	{
		s_player_configuration const *player_configuration = user_interface_squad_get_player_data(leader_player_index);
		if (player_configuration)
		{
			g_last_known_session_state.squad_leader.set(player_configuration->name);
		}
	}
	else if (user_interface_squad_is_hosted_by_server())
	{
		g_last_known_session_state.squad_leader.set(user_interface_squad_get_server_name());
	}
	text->set((wchar_t const *)g_last_known_session_state.squad_leader);
}

/* the mouse or stick on which a control lies, if it lies on a direction of one */
static long get_axis_device_of_control(long control)
{
	s_input_button_mapping mapping = input_abstraction_get_button_mapping(control, NONE, NULL);

	switch (mapping.device)
	{
	case _input_device_mouse:
		return mapping.button >= _mouse_axis_left && mapping.button <= _mouse_axis_wheel_back ? _axis_device_mouse : _axis_device_none;

	case _input_device_keyboard:
		return _axis_device_none;

	case _input_device_gamepad:
		if (mapping.button >= NUMBER_OF_GAMEPAD_BUTTONS && mapping.button <= NUMBER_OF_GAMEPAD_BUTTONS + 3)
		{
			return _axis_device_left_stick;
		}
		return mapping.button >= NUMBER_OF_GAMEPAD_BUTTONS + 4 && mapping.button <= NUMBER_OF_GAMEPAD_BUTTONS + 7 ? _axis_device_right_stick : _axis_device_none;
	}

	return _axis_device_none;
}

/* whether one mouse or stick has all the controls that a training text names: then the text can name it instead */
static bool control_grouping_is_on_one_device(long grouping)
{
	gamepad_input_preferences preferences;
	input_abstraction_get_controller_preferences(_controller0, &preferences);

	switch (grouping)
	{
	case _control_grouping_move:
		{
			long forward = get_axis_device_of_control(_extended_button_move_forward);
			long backward = get_axis_device_of_control(_extended_button_move_backward);
			long left = get_axis_device_of_control(_extended_button_strafe_left);
			long right = get_axis_device_of_control(_extended_button_strafe_right);
			return forward == backward && forward == left && forward == right && forward != _axis_device_none;
		}

	case _control_grouping_move_url:
		{
			long backward = get_axis_device_of_control(_extended_button_move_backward);
			long left = get_axis_device_of_control(_extended_button_strafe_left);
			long right = get_axis_device_of_control(_extended_button_strafe_right);
			return backward == left && backward == right && backward != _axis_device_none;
		}

	case _control_grouping_look:
		if (preferences.active_input == _input_type_mouse_and_keyboard)
		{
			long forward = get_axis_device_of_control(_extended_button_mouse_pitch_forward);
			long backward = get_axis_device_of_control(_extended_button_mouse_pitch_backward);
			long left = get_axis_device_of_control(_extended_button_mouse_yaw_left);
			long right = get_axis_device_of_control(_extended_button_mouse_yaw_right);
			return forward == backward && forward == left && forward == right && forward != _axis_device_none;
		}
		else
		{
			long forward = get_axis_device_of_control(_extended_button_gamepad_pitch_forward);
			long backward = get_axis_device_of_control(_extended_button_gamepad_pitch_backward);
			long left = get_axis_device_of_control(_extended_button_gamepad_yaw_left);
			long right = get_axis_device_of_control(_extended_button_gamepad_yaw_right);
			return forward == backward && forward == left && forward == right && forward != _axis_device_none;
		}

	case _control_grouping_look_horizontal:
		if (preferences.active_input == _input_type_mouse_and_keyboard)
		{
			long left = get_axis_device_of_control(_extended_button_mouse_yaw_left);
			long right = get_axis_device_of_control(_extended_button_mouse_yaw_right);
			return left == right && left != _axis_device_none;
		}
		else
		{
			long left = get_axis_device_of_control(_extended_button_gamepad_yaw_left);
			long right = get_axis_device_of_control(_extended_button_gamepad_yaw_right);
			return left == right && left != _axis_device_none;
		}
	}

	return false;
}

static void parse_training_grouping_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_player_training_entry_data *entry_data = player_training_get_current_entry_data();

	match_assert(THIS_FILE, 1687, entry_data);

	switch (character)
	{
	case _unicode_private_use_training_looklong_grouping:
		if (control_grouping_is_on_one_device(_control_grouping_look))
		{
			hud_get_string(entry_data->display_string2, text);
		}
		else
		{
			hud_get_string(entry_data->display_string3, text);
		}
		break;
	case _unicode_private_use_training_looklong_horizontal_grouping:
		if (control_grouping_is_on_one_device(_control_grouping_look_horizontal))
		{
			hud_get_string(entry_data->display_string2, text);
		}
		else
		{
			hud_get_string(entry_data->display_string3, text);
		}
		break;
	case _unicode_private_use_training_move_grouping:
		if (control_grouping_is_on_one_device(_control_grouping_move))
		{
			hud_get_string(entry_data->display_string2, text);
		}
		else
		{
			hud_get_string(entry_data->display_string3, text);
		}
		break;
	case _unicode_private_use_training_move_url_grouping:
		if (control_grouping_is_on_one_device(_control_grouping_move_url))
		{
			hud_get_string(entry_data->display_string2, text);
		}
		else
		{
			hud_get_string(entry_data->display_string3, text);
		}
		break;
	case _unicode_private_use_grouping_end_of_string:
		text->print(L"%c", 0);
		break;
	}
}

/* the text consists of three strings, each ended by a grouping_EOS character: what stands in front, the text for one mouse or stick, and the one for several buttons */
static void parse_nested_grouping_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	wchar_t textcopy[512];
	csmemset(textcopy, 0, sizeof(textcopy));

	unsigned long length = text->length();
	unsigned long index;
	for (index = 0; index < _countof(textcopy) - 1 && index < length && text->get_string()[index] != 0; index++)
	{
		if (text->get_string()[index] != _unicode_private_use_grouping_end_of_string)
		{
			textcopy[index] = text->get_string()[index];
		}
		else
		{
			textcopy[index] = 0;
		}
	}
	textcopy[index] = 0;

	index = 0;
	while (textcopy[index] != 0 && index < _countof(textcopy))
	{
		index++;
	}

	c_static_wchar_string<512> text_for_one_device;
	match_assert(THIS_FILE, 1781, index < _countof(textcopy)-1);
	index++;
	text_for_one_device.set(&textcopy[index]);
	while (textcopy[index] != 0 && index < _countof(textcopy))
	{
		index++;
	}

	c_static_wchar_string<512> text_for_buttons;
	match_assert(THIS_FILE, 1787, index < _countof(textcopy)-1);
	index++;
	text_for_buttons.set(&textcopy[index]);

	switch (character)
	{
	case _unicode_private_use_looklong_grouping_nested:
		if (control_grouping_is_on_one_device(_control_grouping_look))
		{
			text->set(text_for_one_device.get_string());
		}
		else
		{
			text->set(text_for_buttons.get_string());
		}
		break;
	case _unicode_private_use_move_grouping_nested:
		if (control_grouping_is_on_one_device(_control_grouping_move))
		{
			text->set(text_for_one_device.get_string());
		}
		else
		{
			text->set(text_for_buttons.get_string());
		}
		break;
	}
}

static void parse_map_download_percent(e_utf32 character, c_static_wchar_string<512> *text)
{
	text->print(L"%u", network_map_download_get_progress());
}

static void parse_vote_proposer(e_utf32 character, c_static_wchar_string<512> *text)
{
	long player_index;
	match_vassert(THIS_FILE, 1826, network_squad_session_get_vote_state(NULL, NULL, NULL, NULL, NULL, &player_index, NULL, NULL, NULL, NULL), "network_squad_session_get_vote_state failed");
	if (player_index != NONE)
	{
		text->set(user_interface_squad_get_player_data(player_index)->name);
	}
}

static void parse_vote_yes_votes(e_utf32 character, c_static_wchar_string<512> *text)
{
	short votes;
	match_vassert(THIS_FILE, 1847, network_squad_session_get_vote_state(NULL, NULL, NULL, NULL, NULL, NULL, &votes, NULL, NULL, NULL), "network_squad_session_get_vote_state failed");
	text->print(L"%d", votes);
}

/* an original bug: these are the votes for it as well */
static void parse_vote_no_votes(e_utf32 character, c_static_wchar_string<512> *text)
{
	short votes;
	match_vassert(THIS_FILE, 1861, network_squad_session_get_vote_state(NULL, NULL, NULL, NULL, NULL, NULL, &votes, NULL, NULL, NULL), "network_squad_session_get_vote_state failed");
	text->print(L"%d", votes);
}

static void parse_vote_booted_player(e_utf32 character, c_static_wchar_string<512> *text)
{
	long player_index;
	match_vassert(THIS_FILE, 1875, network_squad_session_get_vote_state(NULL, &player_index, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL), "network_squad_session_get_vote_state failed");
	if (player_index != NONE)
	{
		text->set(user_interface_squad_get_player_data(player_index)->name);
	}
}

static void parse_vote_timer(e_utf32 character, c_static_wchar_string<512> *text)
{
	long time_remaining;
	network_squad_session_get_vote_state(NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &time_remaining);
	text->print(L"%d", time_remaining);
}

static void parse_vote_variant(e_utf32 character, c_static_wchar_string<512> *text)
{
	wchar_t const *match_variant = NULL;
	network_squad_session_get_vote_state(NULL, NULL, &match_variant, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
	if (match_variant != NULL)
	{
		text->set(match_variant);
	}
}

static void parse_vote_mapname(e_utf32 character, c_static_wchar_string<512> *text)
{
	wchar_t const *match_map = NULL;
	network_squad_session_get_vote_state(NULL, NULL, NULL, &match_map, NULL, NULL, NULL, NULL, NULL, NULL);
	if (match_map != NULL)
	{
		text->set(match_map);
	}
}

static void parse_vote_pending_votes(e_utf32 character, c_static_wchar_string<512> *text)
{
	short votes;
	match_vassert(THIS_FILE, 1930, network_squad_session_get_vote_state(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &votes, NULL, NULL), "network_squad_session_get_vote_state");
	text->print(L"%d", votes);
}

static void parse_resolution_change_seconds_remaining(e_utf32 character, c_static_wchar_string<512> *text)
{
	text->print(L"%d", c_screen_confirm_resolution::get_seconds_remaining());
}

static void parse_live_service_qos_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_transport_qos_result qos_result;
	e_online_nat_type nat_type;
	long estimated_bandwidth_bps;
	long max_machine_count;
	long integer_value = 0;
	real floating_value = 0.0f;

	if (user_interface_network_get_live_connection_info(&qos_result, &nat_type, &estimated_bandwidth_bps, &max_machine_count))
	{
		switch (character)
		{
		case _unicode_private_use_live_service_qos_probes_sent:
			integer_value = qos_result.probes_sent;
			break;
		case _unicode_private_use_live_service_qos_probes_received:
			integer_value = qos_result.probes_received;
			break;
		case _unicode_private_use_live_service_qos_ping_minimum:
			integer_value = qos_result.ping_msec_minimum;
			break;
		case _unicode_private_use_live_service_qos_ping_median:
			integer_value = qos_result.ping_msec_median;
			break;
		case _unicode_private_use_live_service_qos_bandwidth_downstream:
			floating_value = (real)qos_result.bandwidth_downstream_bps / 1024.0f;
			break;
		case _unicode_private_use_live_service_qos_bandwidth_upstream:
			floating_value = (real)qos_result.bandwidth_upstream_bps / 1024.0f;
			break;
		case _unicode_private_use_live_max_machines:
			integer_value = max_machine_count;
			break;
		case _unicode_private_use_live_estimated_bandwidth:
			integer_value = (long)((real)estimated_bandwidth_bps / 1024.0f);
			break;
		case _unicode_private_use_live_nat_type:
			integer_value = nat_type;
			break;
		}
	}

	if (floating_value != 0.0f)
	{
		text->print(L"%.1f", (double)floating_value);
	}
	else
	{
		text->print(L"%d", integer_value);
	}
}

static void parse_active_multiplayer_protocol_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	string_id id = _string_id_invalid;
	switch (user_interface_get_active_multiplayer_mode())
	{
	case _active_multiplayer_mode_splitscreen_coop:
		id = _string_id_splitscreen_coop;
		break;
	case _active_multiplayer_mode_splitscreen_custom:
		id = _string_id_splitscreen_custom;
		break;
	case _active_multiplayer_mode_system_link_coop:
		id = _string_id_system_link_coop;
		break;
	case _active_multiplayer_mode_system_link_custom:
		id = _string_id_system_link_custom;
		break;
	case _active_multiplayer_mode_xbox_live_coop:
		id = _string_id_live_coop;
		break;
	case _active_multiplayer_mode_xbox_live_custom:
		id = _string_id_live_custom;
		break;
	case _active_multiplayer_mode_xbox_live_matchmaking:
		id = _string_id_live_optimatch;
		break;
	}
	if (id != _string_id_invalid)
	{
		g_last_known_session_state.active_multiplayer_protocol = id;
	}
	user_interface_global_string_get(g_last_known_session_state.active_multiplayer_protocol, text);
}

static void parse_live_ui_driver_gamertag(e_utf32 character, c_static_wchar_string<512> *text)
{
	text->set_char(user_interface_guide_get()->get_gamertag());
}

static void parse_hud_quantity_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long quantity = 0;
	switch (character)
	{
	case _unicode_private_use_hud_quantity:
		quantity = get_global_hud_quantity();
		break;
	}
	text->print(L"%d", quantity);
}

static void parse_hud_betrayer_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long betrayer_index = NONE;
	switch (character)
	{
	case _unicode_private_use_hud_betraying_player:
		betrayer_index = get_global_hud_betrayer_index();
		break;
	}
	text->print(L"??");
	if (betrayer_index != NONE)
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, betrayer_index);
		if (player)
		{
			text->print(L"%s", player->configuration.name);
		}
	}
}

static void parse_hud_scoreboard_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	new_hud_get_scoreboard_string(character, text);
}

static void parse_game_engine_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long const k_storage_size = 20;
	wchar_t text_storage[k_storage_size];
	if (game_is_multiplayer())
	{
		game_engine_parse_utf_character(character, text_storage, k_storage_size);
		text->set(text_storage);
	}
}

static void parse_target_online_player_gamertag(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	char const *gamertag = user_interface_get_target_player_gamertag(&target_player);
	if (gamertag)
	{
		text->set_char(gamertag);
	}
}

static void parse_network_game_player_count(e_utf32 character, c_static_wchar_string<512> *text)
{
	string_id const k_player_count_string_ids[17] =
	{
		_string_id_0,
		_string_id_1,
		_string_id_2,
		_string_id_3,
		_string_id_4,
		_string_id_5,
		_string_id_6,
		_string_id_7,
		_string_id_8,
		_string_id_9,
		_string_id_10,
		_string_id_11,
		_string_id_12,
		_string_id_13,
		_string_id_14,
		_string_id_15,
		_string_id_16,
	};

	long count = user_interface_squad_get_player_count();
	count = PIN(count, 0, 16);
	if (count != 0)
	{
		g_last_known_session_state.player_count = count;
	}
	user_interface_global_string_get(k_player_count_string_ids[g_last_known_session_state.player_count], text);
}

static void parse_coop_level_name(e_utf32 character, c_static_wchar_string<512> *text)
{
	e_campaign_id campaign_id = _campaign_id_none;
	e_map_id campaign_map_id = _map_id_none;
	s_map_id const *custom_map_id = NULL;
	match_assert(THIS_FILE, 2193, text);
	text->clear();
	user_interface_game_settings_get_map(&campaign_id, &campaign_map_id, &custom_map_id);
	if (campaign_id != _campaign_id_none && campaign_map_id != _map_id_none)
	{
		s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, campaign_map_id);
		if (level)
		{
			wchar_t const *name = campaign_ui_level_definition_get_name(level);
			text->set(name);
		}
	}
}

static void parse_coop_level_description(e_utf32 character, c_static_wchar_string<512> *text)
{
	e_campaign_id campaign_id = _campaign_id_none;
	e_map_id campaign_map_id = _map_id_none;
	s_map_id const *custom_map_id = NULL;
	match_assert(THIS_FILE, 2221, text);
	text->clear();
	user_interface_game_settings_get_map(&campaign_id, &campaign_map_id, &custom_map_id);
	if (campaign_id != _campaign_id_none && campaign_map_id != _map_id_none)
	{
		s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(campaign_id, campaign_map_id);
		if (level)
		{
			wchar_t const *description = campaign_ui_level_definition_get_description(level);
			text->set(description);
		}
	}
}

static void parse_coop_difficulty(e_utf32 character, c_static_wchar_string<512> *text)
{
	string_id id;
	switch (user_interface_game_settings_get_campaign_difficulty())
	{
	case _campaign_difficulty_level_easy:
		id = _string_id_easy;
		break;
	case _campaign_difficulty_level_normal:
		id = _string_id_normal;
		break;
	case _campaign_difficulty_level_hard:
		id = _string_id_heroic;
		break;
	case _campaign_difficulty_level_impossible:
		id = _string_id_legendary;
		break;
	default:
		id = _string_id_normal;
		break;
	}
	user_interface_global_string_get(id, text);
}

static void parse_storage_blocks_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long blocks = 0;
	switch (character)
	{
	case _unicode_private_use_player_profile_blocks:
		blocks = user_interface_get_player_profile_storage_block_size();
		break;
	case _unicode_private_use_game_variant_blocks:
		blocks = user_interface_get_variant_storage_block_size();
		break;
	case _unicode_private_use_saved_film_blocks:
		blocks = 77771234;
		break;
	case _unicode_private_use_saved_game_size:
		blocks = user_interface_get_player_profile_progress_block_size();
		break;
	case _unicode_private_use_total_minimal_storage_blocks:
		blocks = user_interface_get_total_minimal_storage_block_size();
		break;
	}
	text->print(L"%d", blocks);
}

static void parse_controller_verb_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	string_id stringid = _string_id_invalid;
	long verb_index = character - _unicode_private_use_button_verb1;

	match_assert(THIS_FILE, 2410, verb_index >= 0);
	match_assert(THIS_FILE, 2411, verb_index < replacement_count);

	s_input_button_mapping nounButton = g_replacements[verb_index];
	switch (nounButton.device)
	{
	case _input_device_mouse:
		if (nounButton.button == _mouse_axis_all)
		{
			stringid = _string_id_button_verb_move;
		}
		else if (nounButton.button >= _mouse_button_left && nounButton.button <= _mouse_button_8)
		{
			stringid = nounButton.msec_held ? _string_id_button_verb_hold : _string_id_button_verb_click;
		}
		else if (nounButton.button >= _mouse_axis_left && nounButton.button <= _mouse_axis_down)
		{
			stringid = _string_id_button_verb_move;
		}
		else if (nounButton.button >= _mouse_axis_left && nounButton.button <= _mouse_axis_wheel_back)
		{
			stringid = _string_id_button_verb_wheel;
		}
		else
		{
			match_vassert(THIS_FILE, 2449, false, "0 && \"unexpected mouse mapping\"");
		}
		break;

	case _input_device_keyboard:
		match_vassert(THIS_FILE, 2458, nounButton.button >= 0 && nounButton.button < _key_c_cedilla + 1, "nounButton.button_index >= 0 && nounButton.button_index < LAST_REMAPPED_KEY");
		stringid = nounButton.msec_held ? _string_id_button_verb_hold : _string_id_button_verb_press;
		break;

	case _input_device_gamepad:
		if (nounButton.button >= 0 && nounButton.button < NUMBER_OF_GAMEPAD_BUTTONS)
		{
			stringid = nounButton.msec_held ? _string_id_button_verb_hold : _string_id_button_verb_press;
		}
		else
		{
			stringid = _string_id_button_verb_use;
		}
		break;

	default:
		text->set(L"Verb(unknown device)");
		return;
	}

	match_assert(THIS_FILE, 2490, stringid!=_string_id_invalid);
	if (stringid != _string_id_invalid)
	{
		c_static_wchar_string<512> verb;
		user_interface_global_string_get(stringid, &verb);
		text->set(verb.get_string());
	}
}

static wchar_t get_gamepad_button_character(long button)
{
	c_static_wchar_string<512> thumbstick_text;
	wchar_t character = _unicode_private_font_icon_weapon_bomb;

	switch (button)
	{
	case _gamepad_analog_button_a:
		character = _unicode_private_font_icon_a_button;
		break;
	case _gamepad_analog_button_b:
		character = _unicode_private_font_icon_b_button;
		break;
	case _gamepad_analog_button_x:
		character = _unicode_private_font_icon_x_button;
		break;
	case _gamepad_analog_button_y:
		character = _unicode_private_font_icon_y_button;
		break;
	case _gamepad_analog_button_white:
		character = _unicode_private_font_icon_black_button;
		break;
	case _gamepad_analog_button_black:
		character = _unicode_private_font_icon_white_button;
		break;
	case _gamepad_analog_button_left_trigger:
		character = _unicode_private_font_icon_left_trigger;
		break;
	case _gamepad_analog_button_right_trigger:
		character = _unicode_private_font_icon_right_trigger;
		break;
	case _gamepad_binary_button_dpad_up:
		character = _unicode_private_font_icon_dpad_up;
		break;
	case _gamepad_binary_button_dpad_down:
		character = _unicode_private_font_icon_dpad_down;
		break;
	case _gamepad_binary_button_dpad_left:
		character = _unicode_private_font_icon_dpad_left;
		break;
	case _gamepad_binary_button_dpad_right:
		character = _unicode_private_font_icon_dpad_right;
		break;
	case _gamepad_binary_button_start:
		character = _unicode_private_font_icon_start_button;
		break;
	case _gamepad_binary_button_back:
		character = _unicode_private_font_icon_back_button;
		break;
	case _gamepad_binary_button_left_thumb:
		parse_animating_thumbstick(_unicode_private_use_animating_left_thumbstick, &thumbstick_text);
		character = thumbstick_text.get_string()[0];
		break;
	case _gamepad_binary_button_right_thumb:
		parse_animating_thumbstick(_unicode_private_use_animating_right_thumbstick, &thumbstick_text);
		character = thumbstick_text.get_string()[0];
		break;
	default:
		match_vassert(THIS_FILE, 2330, false, "0");
		break;
	}

	return character;
}

s_input_button_mapping get_control_button_text(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index, string_id const *mouse_string_ids)
{
	s_input_button_mapping mapping = input_abstraction_get_button_mapping(control, button_index, preferences);

	switch (mapping.device)
	{
	case _input_device_mouse:
		{
			string_id mouse_string_id = mouse_string_ids[mapping.button];
			c_static_wchar_string<512> mouse_text;
			user_interface_global_string_get(mouse_string_id, &mouse_text);
			text->set(mouse_text.get_string());
		}
		break;

	case _input_device_keyboard:
		input_get_key_name((short)mapping.button, text);
		break;

	case _input_device_gamepad:
		{
			wchar_t temp_text[2];
			long button = mapping.button;
			long stick = stick_from_gamepad_button(button);
			if (stick != NONE)
			{
				button = _gamepad_binary_button_left_thumb + stick;
			}
			temp_text[1] = 0;
			temp_text[0] = get_gamepad_button_character(button);
			text->set(temp_text);
		}
		break;

	default:
		{
			char const *name = preferences->get_button_name_for_control(control);
			if (name)
			{
				text->set_char(name);
			}
			else
			{
				wchar_t temp_text[2];
				temp_text[1] = 0;
				temp_text[0] = _unicode_private_font_icon_weapon_bomb;
				text->set(temp_text);
			}
		}
		break;
	}

	return mapping;
}

s_input_button_mapping get_control_button_prompt(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index)
{
	return get_control_button_text(preferences, control, text, unused, button_index, g_mouse_prompt_string_ids);
}

s_input_button_mapping user_interface_get_control_button_text(gamepad_input_preferences const *preferences, char control, c_static_wchar_string<512> *text, long unused, char button_index)
{
	return get_control_button_text(preferences, control, text, unused, button_index, g_mouse_mapping_string_ids);
}

static void parse_controller_button_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	gamepad_input_preferences input_preferences;
	input_abstraction_get_controller_preferences(_controller0, &input_preferences);
	long player_index = player_index_from_user_index(render.user_index);
	char control_button = _button_jump;

	switch (character)
	{
	case _unicode_private_use_button_jump:
		control_button = _button_jump;
		break;
	case _unicode_private_use_button_switch_grenade:
		control_button = _button_switch_grenade;
		break;
	case _unicode_private_use_button_action_reload:
		control_button = _button_reload;
		break;
	case _unicode_private_use_button_switch_weapon:
		control_button = _button_switch_weapon;
		break;
	case _unicode_private_use_button_melee_attack:
		control_button = _button_melee_attack;
		break;
	case _unicode_private_use_button_flashlight:
	case _unicode_private_use_button_stealth:
	case _unicode_private_use_button_chat:
		control_button = _button_flashlight;
		break;
	case _unicode_private_use_button_throw_grenade:
		control_button = _button_throw_grenade;
		break;
	case _unicode_private_use_button_fire:
		control_button = _button_fire;
		break;
	case _unicode_private_use_button_start:
		control_button = _button_start;
		break;
	case _unicode_private_use_button_back:
		control_button = _button_back;
		break;
	case _unicode_private_use_button_crouch:
		control_button = _button_crouch;
		break;
	case _unicode_private_use_button_scope_zoom:
		control_button = _button_scope_zoom;
		break;
	case _unicode_private_use_button_scope_zoom_in:
		control_button = input_abstraction_control_is_mapped(_button_scope_zoom_in) ? _button_scope_zoom_in : _button_scope_zoom;
		break;
	case _unicode_private_use_button_scope_zoom_out:
		control_button = input_abstraction_control_is_mapped(_button_scope_zoom_out) ? _button_scope_zoom_out : _button_scope_zoom;
		break;
	case _unicode_private_use_button_lean_left:
		control_button = _button_lean_left;
		break;
	case _unicode_private_use_button_lean_right:
		control_button = _button_lean_right;
		break;
	case _unicode_private_use_button_accept:
		control_button = _button_accept;
		break;
	case _unicode_private_use_button_cancel:
		control_button = _button_cancel;
		break;
	case _unicode_private_use_button_fire_dual_weapon:
		control_button = _button_dual_wield_secondary_fire;
		break;
	case _unicode_private_use_button_pickup_weapon:
		control_button = _button_pick_up_primary_weapon;
		break;
	case _unicode_private_use_button_take_weapon:
		control_button = _button_trade_weapon;
		break;
	case _unicode_private_use_button_touch_device:
		control_button = _button_touch_device;
		break;
	case _unicode_private_use_button_banshee_bomb:
		control_button = _button_banshee_bomb;
		break;
	case _unicode_private_use_button_trick:
		control_button = _button_trick;
		break;
	case _unicode_private_use_button_brake:
		control_button = _button_brake;
		break;
	case _unicode_private_use_button_speed_boost:
		control_button = _button_speed_boost;
		break;
	case _unicode_private_use_button_flip_vehicle:
		control_button = _button_flip_vehicle;
		break;
	case _unicode_private_use_button_enter_vehicle:
		control_button = _button_enter_vehicle;
		break;
	case _unicode_private_use_button_evict_from_vehicle:
		control_button = _button_evict_from_vehicle;
		break;
	case _unicode_private_use_button_board_vehicle:
		control_button = _button_board_vehicle;
		break;
	case _unicode_private_use_button_pickup_dual_wield:
		control_button = _button_pick_up_secondary_weapon;
		break;
	case _unicode_private_use_button_move_forward:
		control_button = _extended_button_move_forward;
		break;
	case _unicode_private_use_button_move_backward:
		control_button = _extended_button_move_backward;
		break;
	case _unicode_private_use_button_strafe_left:
		control_button = _extended_button_strafe_left;
		break;
	case _unicode_private_use_button_strafe_right:
		control_button = _extended_button_strafe_right;
		break;
	case _unicode_private_use_button_yaw_left:
		control_button = input_preferences.active_input == _input_type_gamepad ? _extended_button_gamepad_yaw_left : _extended_button_mouse_yaw_left;
		break;
	case _unicode_private_use_button_yaw_right:
		control_button = input_preferences.active_input == _input_type_gamepad ? _extended_button_gamepad_yaw_right : _extended_button_mouse_yaw_right;
		break;
	case _unicode_private_use_button_pitch_forward:
		control_button = input_preferences.active_input == _input_type_gamepad ? _extended_button_gamepad_pitch_forward : _extended_button_mouse_pitch_forward;
		break;
	case _unicode_private_use_button_pitch_backward:
		control_button = input_preferences.active_input == _input_type_gamepad ? _extended_button_gamepad_pitch_backward : _extended_button_mouse_pitch_backward;
		break;
	default:
		match_unreachable(THIS_FILE, 2563);
		break;
	}

	if (player_index != NONE)
	{
		player_datum *current_player = DATUM_GET(player_data, player_index, player_datum);
		if (current_player->controller_index != k_no_controller)
		{
			gamepad_input_preferences player_preferences;
			input_abstraction_get_controller_preferences(current_player->controller_index, &player_preferences);
			s_input_button_mapping mapping = get_control_button_prompt(&player_preferences, control_button, text, 0, NONE);
			g_replacements[replacement_count++] = mapping;
		}
	}
	else
	{
		text->print(L"?");
	}
}

static void parse_controller_stick_string(e_utf32 character, c_static_wchar_string<512> *text)
{
	long player_index = player_index_from_user_index(render.user_index);

	bool parsed = false;

	if (player_index != NONE)
	{
		player_datum *player = DATUM_GET(player_data, player_index, player_datum);
		if (player->controller_index != k_no_controller)
		{
			gamepad_input_preferences input_preferences;
			input_abstraction_get_controller_preferences(player->controller_index, &input_preferences);
			if (character == _unicode_private_use_stick_move)
			{
				s_input_button_mapping mapping;
				mapping = input_abstraction_get_button_mapping(_extended_button_move_forward, NONE, NULL);
				if (mapping.device == _input_device_mouse)
				{
					user_interface_global_string_get(_string_id_prompt_mouse, text);
				}
				else
				{
					mapping = get_control_button_prompt(&input_preferences, _extended_button_move_forward, text, 0, NONE);
				}
				g_replacements[replacement_count++] = mapping;
				parsed = true;
			}
			else if (character == _unicode_private_use_stick_look)
			{
				s_input_button_mapping mapping;
				gamepad_input_preferences first_controller_preferences;
				input_abstraction_get_controller_preferences(_controller0, &first_controller_preferences);
				mapping = input_abstraction_get_button_mapping(
					first_controller_preferences.active_input == _input_type_gamepad ? _extended_button_gamepad_pitch_forward : _extended_button_mouse_pitch_forward,
					NONE,
					NULL);
				if (!(mapping.device != _input_device_mouse))
				{
					user_interface_global_string_get(_string_id_prompt_mouse, text);
					g_replacements[replacement_count++] = mapping;
				}
				else
				{
					mapping = get_control_button_prompt(&input_preferences, _extended_button_gamepad_pitch_forward, text, 0, NONE);
					g_replacements[replacement_count++] = mapping;
				}
				parsed = true;
			}
		}
	}

	if (!parsed)
	{
		wchar_t stick_string[4];
		csmemset(stick_string, 0, sizeof(stick_string));
		text->set(stick_string);
	}
}

static void parse_target_player_clan_name(e_utf32 character, c_static_wchar_string<512> *text)
{
	s_target_online_player target_online_player;
	user_interface_get_target_player(&target_online_player);
	s_xuid const *p_xuid = user_interface_get_target_player_xuid(&target_online_player);
	if (p_xuid != NULL && XUID_VALID(*p_xuid))
	{
		s_online_clan target_clan;
		bool has_clan = false;
		if (has_clan)
		{
			text->set(target_clan.data.name);
		}
	}
}

static void parse_hour(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned short hour = user_interface_get_hour();
	if (character == _unicode_private_use_hour_12 && hour > 12)
	{
		hour -= 12;
	}
	text->print(L"%d", hour);
}

static void parse_minute(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned short minute = user_interface_get_minute();
	text->print(L"%02d", minute);
}

static void parse_day(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned short day = user_interface_get_day();
	text->print(L"%d", day);
}

static void parse_month(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned short month = user_interface_get_month();
	text->print(L"%d", month);
}

static void parse_year(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned short year = user_interface_get_year();
	text->print(L"%d", year);
}

static void parse_animating_thumbstick(e_utf32 character, c_static_wchar_string<512> *text)
{
	unsigned long const k_animating_thumbstick_period_milliseconds = 500;
	unsigned long current_time = user_interface_milliseconds();
	current_time %= k_animating_thumbstick_period_milliseconds;
	wchar_t animating_thumbstick_string[2];

	if (current_time < k_animating_thumbstick_period_milliseconds / 3)
	{
		switch (character)
		{
		case _unicode_private_use_animating_left_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_left_thumbstick0;
			break;
		case _unicode_private_use_animating_right_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_right_thumbstick0;
			break;
		default:
			animating_thumbstick_string[0] = L'?';
			break;
		}
	}
	else if (current_time < (k_animating_thumbstick_period_milliseconds * 2) / 3)
	{
		switch (character)
		{
		case _unicode_private_use_animating_left_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_left_thumbstick1;
			break;
		case _unicode_private_use_animating_right_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_right_thumbstick1;
			break;
		default:
			animating_thumbstick_string[0] = L'?';
			break;
		}
	}
	else
	{
		switch (character)
		{
		case _unicode_private_use_animating_left_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_left_thumbstick2;
			break;
		case _unicode_private_use_animating_right_thumbstick:
			animating_thumbstick_string[0] = _unicode_private_font_icon_animating_right_thumbstick2;
			break;
		default:
			animating_thumbstick_string[0] = L'?';
			break;
		}
	}

	animating_thumbstick_string[1] = 0;
	text->set(animating_thumbstick_string);
}

