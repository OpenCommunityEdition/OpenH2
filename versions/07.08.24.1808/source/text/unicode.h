#ifndef __UNICODE_H__
#define __UNICODE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_utf32
{
	_unicode_utf32_identifier_character = -16777217,
	_unicode_utf32_byte_swapped_character = -2,
	_unicode_control_character_start_of_heading = 1,
	_unicode_control_character_start_of_text = 2,
	_unicode_control_character_end_of_text = 3,
	_unicode_control_character_end_of_transmission = 4,
	_unicode_control_character_enquiry = 5,
	_unicode_control_character_acknowledge = 6,
	_unicode_control_character_bell = 7,
	_unicode_control_character_backspace = 8,
	_unicode_control_character_line_tabulation = 11,
	_unicode_control_character_form_feed = 12,
	_unicode_control_character_shift_out = 14,
	_unicode_control_character_shift_in = 15,
	_unicode_control_character_data_link_escape = 16,
	_unicode_control_character_device_control_one = 17,
	_unicode_control_character_device_control_two = 18,
	_unicode_control_character_device_control_three = 19,
	_unicode_control_character_device_control_four = 20,
	_unicode_control_character_negative_acknowledge = 21,
	_unicode_control_character_synchronous_idle = 22,
	_unicode_control_character_end_of_transmission_block = 23,
	_unicode_control_character_cancel = 24,
	_unicode_control_character_end_of_medium = 25,
	_unicode_control_character_substitute = 26,
	_unicode_control_character_escape = 27,
	_unicode_control_character_information_seperator_four = 28,
	_unicode_control_character_information_seperator_three = 29,
	_unicode_control_character_information_seperator_two = 30,
	_unicode_control_character_information_seperator_one = 31,
	_unicode_end_of_line = 13,
	_unicode_end_of_column = 9,
	_unicode_end_of_string = 0,
	_unicode_newline_ignored = 10,
	_unicode_character_latin_small_letter_e_with_acute = 233,
	_unicode_character_latin_capital_letter_e_with_acute = 201,
	_unicode_character_latin_small_letter_o_with_acute = 243,
	_unicode_character_latin_capital_letter_o_with_acute = 211,
	_unicode_character_not_found = 9633,
	_unicode_character_black_star = 9733,
	_unicode_character_white_star = 9734,
	_unicode_character_ballot_box = 9744,
	_unicode_character_ballot_box_with_check = 9745,
	_unicode_character_white_frowning_face = 9785,
	_unicode_character_white_smiling_face = 9786,
	_unicode_character_black_smiling_face = 9787,
	_unicode_character_heavy_check_mark = 10004,
	_unicode_character_ballot_x = 10007,
	_unicode_character_white_flag = 9872,
	_unicode_character_black_flag = 9873,

	k_first_unicode_private_use_character = 0xE000,
	_unicode_character_private_use_winking_face = 0xE000,
	_unicode_character_private_use_open_mouth = 0xE001,
	_unicode_character_private_use_neutral_face = 0xE002,
	_unicode_character_private_use_taunt_face = 0xE004,
	_unicode_character_private_use_content_available = 0xE007,
	_unicode_character_private_use_lock_icon = 0xE008,
	_unicode_private_font_icon_a_button = 0xE100,
	_unicode_private_font_icon_b_button = 0xE101,
	_unicode_private_font_icon_x_button = 0xE102,
	_unicode_private_font_icon_y_button = 0xE103,
	_unicode_private_font_icon_black_button = 0xE104,
	_unicode_private_font_icon_white_button = 0xE105,
	_unicode_private_font_icon_left_trigger = 0xE106,
	_unicode_private_font_icon_right_trigger = 0xE107,
	_unicode_private_font_icon_dpad_up = 0xE108,
	_unicode_private_font_icon_dpad_down = 0xE109,
	_unicode_private_font_icon_dpad_left = 0xE10A,
	_unicode_private_font_icon_dpad_right = 0xE10B,
	_unicode_private_font_icon_start_button = 0xE10C,
	_unicode_private_font_icon_back_button = 0xE10D,
	_unicode_private_font_icon_left_thumb = 0xE10E,
	_unicode_private_font_icon_right_thumb = 0xE10F,
	_unicode_private_font_icon_left_stick = 0xE110,
	_unicode_private_font_icon_right_stick = 0xE111,
	_unicode_private_font_icon_first_weapon = 0xE112,
	_unicode_private_font_icon_weapon_battle_rifle = 0xE112,
	_unicode_private_font_icon_weapon_bomb = 0xE113,
	_unicode_private_font_icon_weapon_brute_shot = 0xE114,
	_unicode_private_font_icon_weapon_carbine = 0xE115,
	_unicode_private_font_icon_weapon_flag = 0xE116,
	_unicode_private_font_icon_weapon_flak_cannon = 0xE117,
	_unicode_private_font_icon_weapon_flamethrower = 0xE118,
	_unicode_private_font_icon_weapon_fuel_rod = 0xE119,
	_unicode_private_font_icon_weapon_magnum = 0xE11A,
	_unicode_private_font_icon_weapon_needler = 0xE11B,
	_unicode_private_font_icon_weapon_oddball = 0xE11C,
	_unicode_private_font_icon_weapon_plasma_pistol = 0xE11D,
	_unicode_private_font_icon_weapon_plasma_rifle = 0xE11E,
	_unicode_private_font_icon_weapon_plasma_sword = 0xE11F,
	_unicode_private_font_icon_weapon_rocket_launcher = 0xE120,
	_unicode_private_font_icon_weapon_shotgun = 0xE121,
	_unicode_private_font_icon_weapon_smg = 0xE122,
	_unicode_private_font_icon_weapon_sniper = 0xE123,
	_unicode_private_font_icon_weapon_beam_rifle = 0xE124,
	_unicode_private_font_icon_weapon_disintegrator = 0xE125,
	_unicode_private_font_icon_weapon_sentinel_beam = 0xE126,
	_unicode_private_font_icon_weapon_sentinel_needle = 0xE127,
	_unicode_private_font_icon_weapon_sentinel_grenade = 0xE128,
	_unicode_private_font_icon_weapon_sentinel_charge = 0xE129,
	_unicode_private_font_icon_weapon_brute_plasma_rifle = 0xE12A,
	_unicode_private_font_icon_weapon_silenced_smg = 0xE12B,
	_unicode_private_font_icon_last_weapon = 0xE12B,
	_unicode_private_font_icon_animating_left_thumbstick0 = 0xE12C,
	_unicode_private_font_icon_animating_left_thumbstick1 = 0xE12D,
	_unicode_private_font_icon_animating_left_thumbstick2 = 0xE12E,
	_unicode_private_font_icon_animating_right_thumbstick0 = 0xE12F,
	_unicode_private_font_icon_animating_right_thumbstick1 = 0xE130,
	_unicode_private_font_icon_animating_right_thumbstick2 = 0xE131,

	/* keys of the keyboard, the text of the key follows; both names are ours */
	_unicode_private_font_icon_first_key = 0xE132,
	_unicode_private_font_icon_last_key = 0xE13B,
#ifndef TAG_BUILD
	_unicode_private_font_icon_keyboard_button_background0 = 0xE132,
	_unicode_private_font_icon_keyboard_button_background1 = 0xE133,
	_unicode_private_font_icon_keyboard_button_background2 = 0xE134,
	_unicode_private_font_icon_keyboard_button_background3 = 0xE135,
	_unicode_private_font_icon_footer_button_background0_normal = 0xE136,
	_unicode_private_font_icon_footer_button_background1_normal = 0xE137,
	_unicode_private_font_icon_footer_button_background2_normal = 0xE138,
	_unicode_private_font_icon_footer_button_background0_hovered = 0xE139,
	_unicode_private_font_icon_footer_button_background1_hovered = 0xE13A,
	_unicode_private_font_icon_footer_button_background2_hovered = 0xE13B,
	_unicode_private_font_icon_gold_only = 0xE13C,
#endif

	k_last_unicode_private_font_icon = 0xE2FF,
	k_first_unicode_private_sequence_character = 0xE300,
	_unicode_private_use_set_font = 0xE300,
	_unicode_private_use_set_color = 0xE301,
	k_last_unicode_private_sequence_character = 0xE3FF,
	k_first_non_icon_private_use_character = 0xE400,
	_unicode_private_use_style_plain = 0xE400,
	_unicode_private_use_style_italic = 0xE401,
	_unicode_private_use_style_bold = 0xE402,
	_unicode_private_use_style_condense = 0xE403,
	_unicode_private_use_style_underline = 0xE404,
	_unicode_private_use_justification_left = 0xE405,
	_unicode_private_use_justification_right = 0xE406,
	_unicode_private_use_justification_center = 0xE407,
	_unicode_private_use_mapname = 0xE408,
	_unicode_private_use_gametype = 0xE409,
	_unicode_private_use_variant = 0xE40A,
	_unicode_private_use_motion_sensor_enabled = 0xE40B,
	_unicode_private_use_teams_enabled = 0xE40C,
	_unicode_private_use_vehicle_set = 0xE40D,
	_unicode_private_use_weapon_set = 0xE40E,
	_unicode_private_use_player0_profile_name = 0xE40F,
	_unicode_private_use_player1_profile_name = 0xE410,
	_unicode_private_use_player2_profile_name = 0xE411,
	_unicode_private_use_player3_profile_name = 0xE412,
	_unicode_private_use_countdown = 0xE413,
	_unicode_private_use_name_of_last_person_to_delay_countdown = 0xE414,
	_unicode_private_use_build_number = 0xE415,
	_unicode_private_use_leader = 0xE416,
	_unicode_private_use_live_service_qos_probes_sent = 0xE417,
	_unicode_private_use_live_service_qos_probes_received = 0xE418,
	_unicode_private_use_live_service_qos_ping_minimum = 0xE419,
	_unicode_private_use_live_service_qos_ping_median = 0xE41A,
	_unicode_private_use_live_service_qos_bandwidth_downstream = 0xE41B,
	_unicode_private_use_live_service_qos_bandwidth_upstream = 0xE41C,
	_unicode_private_use_live_max_machines = 0xE41D,
	_unicode_private_use_live_nat_type = 0xE41E,
	_unicode_private_use_active_multiplayer_protocol = 0xE41F,
	_unicode_private_use_live_ui_driver_gamertag = 0xE420,
	_unicode_private_use_live_ui_driver_clan_name = 0xE421,
	_unicode_private_use_hud_quantity = 0xE422,
	_unicode_private_use_game_engine_round_time_left = 0xE423,
	_unicode_private_use_target_player_gamertag = 0xE424,
	_unicode_private_use_network_game_player_count = 0xE425,
	_unicode_private_use_coop_level_name = 0xE426,
	_unicode_private_use_coop_level_description = 0xE427,
	_unicode_private_use_coop_difficulty = 0xE428,
	_unicode_private_use_player0_gamertag = 0xE429,
	_unicode_private_use_player1_gamertag = 0xE42A,
	_unicode_private_use_player2_gamertag = 0xE42B,
	_unicode_private_use_player3_gamertag = 0xE42C,
	_unicode_private_use_hud_scoreboard_player_score = 0xE42D,
	_unicode_private_use_hud_scoreboard_other_player_score = 0xE42E,
	_unicode_private_use_hud_scoreboard_variant_name = 0xE42F,
	_unicode_private_use_hud_scoreboard_time_left = 0xE430,
	_unicode_private_use_edit_player_profile_name = 0xE431,
	_unicode_private_use_live_estimated_bandwidth = 0xE432,
	_unicode_private_use_player_profile_blocks = 0xE433,
	_unicode_private_use_game_variant_blocks = 0xE434,
	_unicode_private_use_playlist_blocks = 0xE435,
	_unicode_private_use_saved_film_blocks = 0xE436,
	_unicode_private_use_target_player_clan_name = 0xE437,
	_unicode_private_use_target_player_game_title_name = 0xE438,
	_unicode_private_use_hopper_name = 0xE43A,
	_unicode_private_use_hopper_description = 0xE43B,
	_unicode_private_use_target_player_clan_level = 0xE43C,
	_unicode_private_use_live_ui_driver_clan_level = 0xE43D,
	_unicode_private_use_hour_12 = 0xE43E,
	_unicode_private_use_hour_24 = 0xE43F,
	_unicode_private_use_minute = 0xE440,
	_unicode_private_use_day = 0xE441,
	_unicode_private_use_month = 0xE442,
	_unicode_private_use_year = 0xE443,
	_unicode_private_use_saved_game_size = 0xE444,
	_unicode_private_use_total_minimal_storage_blocks = 0xE445,
	_unicode_private_use_button_jump = 0xE446,
	_unicode_private_use_button_switch_grenade = 0xE447,
	_unicode_private_use_button_action_reload = 0xE448,
	_unicode_private_use_button_switch_weapon = 0xE449,
	_unicode_private_use_button_melee_attack = 0xE44A,
	_unicode_private_use_button_flashlight = 0xE44B,
	_unicode_private_use_button_throw_grenade = 0xE44C,
	_unicode_private_use_button_fire = 0xE44D,
	_unicode_private_use_button_start = 0xE44E,
	_unicode_private_use_button_back = 0xE44F,
	_unicode_private_use_button_crouch = 0xE450,
	_unicode_private_use_button_scope_zoom = 0xE451,
#ifndef TAG_BUILD
	_unicode_private_use_button_scope_zoom_in = 0xE452,
	_unicode_private_use_button_scope_zoom_out = 0xE453,
#endif
	_unicode_private_use_button_lean_left = 0xE454,
	_unicode_private_use_button_lean_right = 0xE455,
	_unicode_private_use_button_accept = 0xE456,
	_unicode_private_use_button_cancel = 0xE457,
#ifndef TAG_BUILD
	_unicode_private_use_button_trick = 0xE458,
	_unicode_private_use_button_brake = 0xE459,
	_unicode_private_use_button_pickup_weapon = 0xE45A,
	_unicode_private_use_button_take_weapon = 0xE45B,
	_unicode_private_use_button_speed_boost = 0xE45C,
	_unicode_private_use_button_banshee_bomb = 0xE45E,
	_unicode_private_use_button_stealth = 0xE45F,
	_unicode_private_use_button_chat = 0xE460,
	_unicode_private_use_button_touch_device = 0xE461,
	_unicode_private_use_button_flip_vehicle = 0xE466,
	_unicode_private_use_button_enter_vehicle = 0xE467,
	_unicode_private_use_button_board_vehicle = 0xE468,
	_unicode_private_use_button_evict_from_vehicle = 0xE469,
	_unicode_private_use_button_pickup_dual_wield = 0xE46A,
	_unicode_private_use_button_move_forward = 0xE46B,
	_unicode_private_use_button_move_backward = 0xE46C,
	_unicode_private_use_button_strafe_left = 0xE46D,
	_unicode_private_use_button_strafe_right = 0xE46E,
	_unicode_private_use_button_yaw_left = 0xE46F,
	_unicode_private_use_button_yaw_right = 0xE470,
	_unicode_private_use_button_pitch_forward = 0xE471,
	_unicode_private_use_button_pitch_backward = 0xE472,
#endif
	_unicode_private_use_stick_move = 0xE473,
	_unicode_private_use_stick_look = 0xE474,
	_unicode_private_use_hud_betraying_player = 0xE475,
	_unicode_private_use_animating_left_thumbstick = 0xE476,
	_unicode_private_use_animating_right_thumbstick = 0xE477,
	_unicode_private_use_matchmaking_countdown = 0xE478,
	_unicode_private_use_new_content_available = 0xE479,
	_unicode_private_use_map_load_percent = 0xE47A,
	_unicode_private_use_button_fire_dual_weapon = 0xE47B,
#ifndef TAG_BUILD
	_unicode_private_use_button_verb1 = 0xE47C,
	_unicode_private_use_button_verb2 = 0xE47D,
	_unicode_private_use_button_verb3 = 0xE47E,
	_unicode_private_use_button_verb4 = 0xE47F,
	_unicode_private_use_training_looklong_grouping = 0xE480,
	_unicode_private_use_training_looklong_horizontal_grouping = 0xE481,
	_unicode_private_use_training_move_grouping = 0xE482,
	_unicode_private_use_training_move_url_grouping = 0xE483,
	_unicode_private_use_grouping_end_of_string = 0xE486,
	_unicode_private_use_looklong_grouping_nested = 0xE487,
	_unicode_private_use_move_grouping_nested = 0xE488,
	_unicode_private_use_map_download_percent = 0xE489,
	_unicode_private_use_vote_proposer = 0xE48A,
	_unicode_private_use_vote_yes_votes = 0xE48B,
	_unicode_private_use_vote_no_votes = 0xE48C,
	_unicode_private_use_vote_booted_player = 0xE48D,
	_unicode_private_use_vote_timer = 0xE48E,
	_unicode_private_use_vote_variant = 0xE48F,
	_unicode_private_use_vote_mapname = 0xE490,
	_unicode_private_use_vote_pending_votes = 0xE491,
	_unicode_private_use_resolution_change_seconds_remaining = 0xE492,
#endif
	k_last_unicode_private_use_character = 0xF8FF
};

/* ---------- types */

struct utf8
{
	byte character;
};

struct utf16
{
	word character;
};

struct utf32
{
	union
	{
		e_utf32 character;
		unsigned long raw_character;
	};
};

struct s_utf32_range
{
	word start;
	word end;
};

/* ---------- forward declarations */

struct _iobuf;

/* ---------- prototypes */

int ustrcmp(wchar_t const *string1, wchar_t const *string2);
unsigned int ustrlen(wchar_t const *string);
unsigned int ustrnlen(wchar_t const *string, long count);
wchar_t *ustrchr(wchar_t const *string, wchar_t c);
int ustrcoll(wchar_t const *string1, wchar_t const *string2);
unsigned int ustrcspn(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrnzcat(wchar_t *dest, wchar_t const *src, long count);
int ustrncmp(wchar_t const *string1, wchar_t const *string2, long count);
wchar_t *ustrncpy(wchar_t *dest, wchar_t const *src, long count); // gone in 2007: only for code that is not converted yet
wchar_t *ustrnzcpy(wchar_t *dest, wchar_t const *src, long count);
wchar_t *ustrpbrk(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrrchr(wchar_t const *string, wchar_t c);
unsigned int ustrspn(wchar_t const *string, wchar_t const *character_set);
wchar_t *ustrstr(wchar_t const *string, wchar_t const *character_set);
unsigned int ustrxfrm(wchar_t *dest, wchar_t const *src, long count);
wchar_t *ustrnlwr(wchar_t *string, long count);
wchar_t *ustrnupr(wchar_t *string, long count);
int ustricmp(wchar_t const *string1, wchar_t const *string2);
int ustrnicmp(wchar_t const *string1, wchar_t const *string2, long count);
int uisalpha(wchar_t c);
int uisupper(wchar_t c);
int uislower(wchar_t c);
int uisdigit(wchar_t c);
int uisxdigit(wchar_t c);
int uisspace(wchar_t c);
int uispunct(wchar_t c);
int uisalnum(wchar_t c);
int uisprint(wchar_t c);
int uisgraph(wchar_t c);
int uiscntrl(wchar_t c);
wchar_t utoupper(wchar_t c);
int utolower(wchar_t c);
wchar_t ufgetc(_iobuf *stream);
wchar_t ufputc(wchar_t c, _iobuf *stream);
wchar_t uungetc(wchar_t c, _iobuf *stream);
wchar_t *ufgets(wchar_t *string, int size, _iobuf *stream);
int ufputs(wchar_t const *string, _iobuf *stream);
wchar_t *ugets(wchar_t *string, long size);
int uputs(wchar_t const *string);
int ufprintf(_iobuf *stream, wchar_t const *format, ...);
int uprintf(wchar_t const *format, ...);
int usnprintf(wchar_t *string, long size, wchar_t const *format, ...); // gone in 2007: only for code that is not converted yet
int usnzprintf(wchar_t *string, long size, wchar_t const *format, ...);
int uvfprintf(_iobuf *stream, wchar_t const *format, char *args);
int uvprintf(wchar_t const *format, char *args);
int uvsnzprintf(wchar_t *string, long size, wchar_t const *format, char *args);
_iobuf *ufdopen(int fd, wchar_t const *path);
_iobuf *ufopen(wchar_t const *path, wchar_t const *mode);
int ufclose(_iobuf *stream);
_iobuf *ufreopen(wchar_t const *path, wchar_t const *mode, _iobuf *stream);
void uperror(wchar_t const *string);
_iobuf *upopen(wchar_t const *command, wchar_t const *mode);
int uremove(wchar_t const *path);
int utmpnam(wchar_t *string, long size);
long ustrtol(wchar_t const *nptr, wchar_t **endptr, int base);
unsigned long ustrtoul(wchar_t const *nptr, wchar_t **endptr, int base);
double ustrtod(wchar_t const *nptr, wchar_t **endptr);
int uatoi(wchar_t const *string);
void wchar_string_to_ascii_string(wchar_t const *in_src, char *in_dst, long in_buffer_count);
void unicode_set_escape_characters_enabled(bool enabled);
bool unicode_get_escape_characters_enabled(void);
void wchar_string_escape(wchar_t *dst, long dst_count, wchar_t const *src, long src_count);
bool wchar_string_has_escape_sequence(wchar_t const *string, long count);
utf32 ascii_string_to_utf32_character(char const *in_src, char const **out_next);
utf32 wchar_string_to_utf32_character(wchar_t const *in_src, wchar_t const **out_next);
utf32 utf8_string_to_utf32_character(char const *in_src, char const **out_next);
void ascii_string_to_utf32_string(char const *src, utf32 *dst, long buffer_count);
void wchar_string_to_utf32_string(wchar_t const *src, utf32 *dst, long buffer_count);
void utf8_string_to_utf32_string(char const *src, utf32 *dst, long buffer_count);
void ascii_string_to_wchar_string(char const *in_src, wchar_t *in_dst, long in_buffer_count);
long utf32_character_to_utf16_string(utf32 src, utf16 *dst, long buffer_count);
utf32 utf16_string_to_utf32_character(utf16 const *src, utf16 const **next);
bool utf32_in_list(utf32 character, s_utf32_range const *list, long count);
bool utf32_is_white_space(utf32 character);
bool utf32_is_id_start(utf32 character);
bool utf32_is_id_continue(utf32 character);
bool utf32_is_alphabetic(utf32 character);
bool utf32_can_line_break(utf32 previous_character, utf32 character);
bool is_private_use_character(wchar_t character);
bool utf32_is_key_icon(utf32 character);
bool wchar_string_is_valid_utf16(wchar_t const *string);
bool wchar_string_has_special_character(wchar_t const *string);
void utf8_string_to_wchar_string(utf8 const *src, wchar_t *dst, long buffer_count);
void wchar_string_to_utf8_string(wchar_t const *src, utf8 *dst, long buffer_count);
long utf8_string_length(utf8 const *src, long size);
long wchar_string_utf8_size(wchar_t const *string, long count);

/* ---------- classes */

/* 2007: strings on the heap that convert between UTF-8 and wide characters. The names are ours. */

class c_utf8_string
{
public:
	c_utf8_string(char const *string, long count = NONE) { set(string, count); }
	c_utf8_string(wchar_t const *string, long count = NONE) { set(string, count); }
	~c_utf8_string() { dispose(); }

	void set(char const *string, long count);
	void reset();
	void set(wchar_t const *string, long count);
	void dispose();

	char *m_string;
	long m_count;
};

class c_wide_string
{
public:
	c_wide_string(char const *string, long count = NONE) { set(string, count); }
	~c_wide_string() { dispose(); }

	void set(char const *string, long count);
	void reset();
	char const *get_ascii();
	wchar_t const *c_str();
	void dispose();

	wchar_t *m_string;
	long m_count;
	char *m_ascii_string;
	long m_ascii_count;
};

/* The content of a text file in ASCII, UTF-8 or UTF-16 (tool 0x7bc120 .. 0x7bc320; the names are ours). */
class c_text_file_buffer
{
public:
	c_text_file_buffer(void *data, long size) { m_data = data; m_size = size; }
	~c_text_file_buffer() {}

	bool get_text(wchar_t **text, long *count);

private:
	bool convert_ascii(char const *string, wchar_t **text, long *count);
	bool convert_utf8(char const *string, wchar_t **text, long *count);
	bool convert_utf16(char const *string, wchar_t **text, long *count);

	void *m_data;
	long m_size;
};

#endif // __UNICODE_H__
