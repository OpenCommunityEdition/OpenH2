/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_dialogue.h"
#include "ai/behavior.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_main.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "items/equipment.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online_nat.h"
#include "networking/session/network_session.h"
#ifndef TAG_BUILD
#include "networking/tools/network_debug_dump.h"
#endif
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render_debug.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "sound/sound_cache_file_definitions.h"
#include "tag_files/file_change_watch.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/unicode.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "zlib/zip.h"

#include "cseries/system_headers.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\data_mining\\data_mining.cpp"

#ifdef _XBOX
#define DATA_MINE_ROOT "d:\\"
#else
#define DATA_MINE_ROOT
#endif

/* The name of a constant next to its value, for the tables. */
#define DATA_MINE_EVENT(event) event, #event
#define DATA_MINE_MEMBER(type) #type, type

/* The names are those in the data type table. */
enum e_data_mine_data_type
{
	_data_type_position = 0,
	_data_type_stab,
	_data_type_text_location,
	_data_type_actor_behavior,
	_data_type_multiplayer_death,
	_data_type_multiplayer_game_options,
	_data_type_multiplayer_statistics,
	_data_type_text_buffer,
	_data_type_sp_game_options_3,
	_data_type_player_positions_3,
	_data_type_no_data,
	_data_type_sp_player_death_3,
	_data_type_sp_actor_death_by_player_3,
	_data_type_sp_player_status_3,
	_data_type_sp_audio_3,
	_data_type_player_status_object_3,
	_data_type_network_event_gamma,
	_data_type_qos_service_new,
	_data_type_map_loaded,
	_data_type_file_upload_2,
	_data_type_matchmaking_player_result,
	_data_type_sp_unit_dialogue,
	k_number_of_data_types
};

/* no data type uses the third one */
enum e_record_data_type_member_type
{
	_member_real = 0,
	_member_long,
	_member_dword,
	_member_qword,
	_member_bool,
	_member_char,
	_member_byte,
	k_number_of_member_types
};

enum e_data_mine_status
{
	_data_mine_inactive = 0,
	_data_mine_active,
	_data_mine_records_loaded,
	_data_mine_playback_active
};

enum
{
	k_data_mine_max_event_command_length = 64,
	k_data_mine_max_event_description_length = 64,
	k_data_mine_max_event_name_length = 64,
	k_data_mine_max_data_type_description_length = 64,
	k_data_type_max_members = 64,
	k_data_mine_max_header_entries = 64,
	k_data_mine_xml_line_count = 1024,
#ifdef _XBOX
	k_data_mine_record_data_bytes_reserve = 0x10000,
#else
	k_data_mine_record_data_bytes_reserve = 0x40000,
#endif

	k_data_mine_max_player_name_length = 32,
	k_data_mine_max_object_name_length = 32,
	k_data_mine_max_tag_name_length = 128,
	k_data_mine_max_mission_segment_length = 64,
	k_data_mine_max_text_length = 512,
	k_data_mine_max_boxes = 16,
	k_data_mine_max_sp_players = 2,
	k_data_mine_max_player_weapons = 2,
	k_data_mine_max_grenade_types = 2
};

enum e_xml_record_parse_result
{
	_xml_record_parse_failed = 0,
	_xml_record_parse_succeeded,
	_xml_record_parse_skipped
};

enum
{
	k_sp_debug_menu_update_interval_seconds = 600,
	k_sp_player_update_interval_seconds = 5,
	k_data_file_tolerance = 10
};

enum
{
	k_data_mine_flush_interval_milliseconds = 180000,
	k_maximum_stale_data_mining_files = 16
};

/* ---------- types */

/* The start of a record. The data follows it in the buffer. */
struct s_data_mine_record
{
	e_data_mine_event event_index;
	e_data_mine_data_type data_type_index;
	unsigned __int64 world_time;
	unsigned long session_time;
	unsigned long game_time;
	unsigned __int64 active_squad_session_id;
	unsigned long active_squad_session_timestamp;
	unsigned __int64 target_squad_session_id;
	unsigned long target_squad_session_timestamp;
	unsigned __int64 group_session_id;
	unsigned long group_session_timestamp;
	unsigned __int64 game_id;
	void *data;
};

enum
{
	k_record_size = sizeof(s_data_mine_record)
};

typedef void (*data_mine_render_proc)(s_data_mine_record *record, real_argb_color const *color);

struct s_data_mine_event
{
	char command[k_data_mine_max_event_command_length];
	char description[k_data_mine_max_event_description_length];
	e_data_mine_event event_index;
	char name[k_data_mine_max_event_name_length];
	e_data_mine_data_type data_type_index;
	real_argb_color const *render_color;
	data_mine_render_proc render_proc;
	bool tracked;
	bool displayed;
	byte pad[2];
};

struct s_record_data_type_member_description
{
	char name[64];
	char type_name[64];
	e_record_data_type_member_type type;
	long size;
	long count;
};

struct s_record_data_type_description
{
	char description[k_data_mine_max_data_type_description_length];
	e_data_mine_data_type record_type_index;
	long size;
	s_record_data_type_member_description members[k_data_type_max_members];
	long member_count;
};

struct s_data_mine_data_file_header
{
	char event_table[k_data_mine_max_header_entries][k_data_mine_max_event_name_length];
	char data_type_table[k_data_mine_max_header_entries][k_data_mine_max_data_type_description_length];
	long data_type_size_table[k_data_mine_max_header_entries];
	long event_count;
	long data_type_count;
	char session_id[256];
	long record_count;
	char title[256];
	char build[256];
	char system[256];
};

struct _data_mine_globals
{
	/* in seconds */
	unsigned long last_sp_player_update_time;
	unsigned long last_sp_debug_menu_update_time;

	/* in milliseconds */
	unsigned long last_flush_time;
	unsigned long last_upload_time;

	long next_file_index;
	long first_file_index_to_upload;
	long record_count;
	word status;
	wchar_t map_name[256];
	c_static_string<k_data_mine_max_mission_segment_length> sp_mission_segment;
	c_static_string<k_data_mine_max_mission_segment_length> sp_user_experience;
	char session_id[256];
	bool display_disk_writes;
	long upload_cache_file_index;
	bool display_mission_segment;

	/* written by the callbacks of the upload, in another thread */
	volatile bool data_file_upload_in_progress;
	volatile long data_file_upload_current;
	volatile long data_file_upload_total;

	byte unknown2b0[0x400];
	unsigned long session_time_start;
	unsigned long game_time_start;
	char title[256];
	char build[256];
	char system[256];
	bool data_file_uploaded;
	long build_number;
	long record_index_high_word;
	byte unknown9c4[0x100];
	byte *next_record;
	byte record_data[k_data_mine_record_data_bytes_reserve];
	byte *data_end;
};

struct s_stab
{
	char tag[256];
	real_point3d position;
};

struct s_text_location
{
	char text[k_data_mine_max_tag_name_length];
	real_point3d position;
};

struct s_actor_behavior
{
	char behavior[k_data_mine_max_object_name_length];
	char actor_name[k_data_mine_max_object_name_length];
	real_point3d position;
};

struct s_multiplayer_death
{
	char weapon[k_data_mine_max_object_name_length];
	char killer_name[k_data_mine_max_player_name_length];
	char dead_name[k_data_mine_max_player_name_length];
	real_point3d killer_position;
	real_point3d dead_position;
};

struct s_multiplayer_game_options
{
	char variant[32];
	long player_count;
	long box_count;
	long box[k_data_mine_max_boxes];
};

struct s_multiplayer_statistics
{
	long team_game;
	long player_count;
	char player_name[k_data_mine_max_player_name_length];
	long team_index;
	long player_index;
	long kills;
	long deaths;
	long assists;
	long place;
};

struct s_text_buffer
{
	char buffer[k_data_mine_max_text_length];
};

struct s_sp_player_options
{
	char name[k_data_mine_max_player_name_length];
	long primary_color_index;
	byte button_preset;
	byte joystick_preset;
	byte look_sensitivity;
	byte pad;
	bool invert_look;
	bool vibration_disabled;
	bool flight_stick_aircraft_controls;
	bool autocenter;
};

struct s_sp_game_options_3
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	s_sp_player_options player_1;
	s_sp_player_options player_2;
	long campaign_difficulty;
	bool campaign_is_cooperative;
	byte pad[3];
	wchar_t map[256];
};

struct s_player_positions_2
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	real_point3d player_1_position;
	real_point3d player_2_position;
};

struct s_weapon_status
{
	char name[k_data_mine_max_object_name_length];
	long ammo_loaded;
	long ammo_total;
};

struct s_sp_player_death_3
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	long player_index;
	s_weapon_status weapons[k_data_mine_max_player_weapons];
	long grenade_count_1;
	long grenade_count_2;
	real_point3d player_position;
	char killer[k_data_mine_max_object_name_length];
	char killer_weapon[k_data_mine_max_object_name_length];
	real_point3d killer_position;
};

struct s_sp_actor_death_by_player_3
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	char actor_name[k_data_mine_max_object_name_length];
	long killer_player_index;
	char killer_weapon[k_data_mine_max_object_name_length];
	real_point3d actor_position;
	real_point3d killer_position;
};

struct s_sp_player_status_3
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	long player_index;
	s_weapon_status weapons[k_data_mine_max_player_weapons];
	long grenade_count_1;
	long grenade_count_2;
	real_point3d position;
	real health;
	real shields;
};

struct s_sp_audio_3
{
	char sp_mission_segment[k_data_mine_max_mission_segment_length];
	char sp_user_experience[k_data_mine_max_mission_segment_length];
	char sound_name[k_data_mine_max_tag_name_length];
	char source_object_name[k_data_mine_max_tag_name_length];
	real scale;
	real_point3d player_1_position;
	real_point3d player_2_position;
};

/* The table's name for this is _data_type_player_status_object_3. */
struct s_mp_player_status
{
	char player_name[k_data_mine_max_player_name_length];
	s_sp_player_status_3 player_status;
	char object[k_data_mine_max_object_name_length];
};

struct s_network_event_gamma
{
	byte event_level;
	char text[k_data_mine_max_text_length];
};

struct s_qos_service_new
{
	long probes_sent;
	long probes_received;
	long ping_msec_minimum;
	long ping_msec_median;
	long bandwidth_upstream_bps;
	long bandwidth_downstream_bps;
	long nat_type;
};

struct s_map_loaded
{
	wchar_t map[256];
};

struct s_file_upload_2
{
	char id[256];
	wchar_t map[256];
	real_point3d position;
	char file_path[256];
};

struct s_sp_unit_dialogue
{
	long unit_index;
	long actor_type;
	long vocalization_index;
	long permutation_index;
	real skip_fraction;
	long spoken;
	char unit_description[64];
	char vocalization_name[64];
	char sound_def_name[64];
	char permutation_name[64];
};

#ifndef TAG_BUILD
/* ---------- prototypes */

static void data_mine_data_file_update_callback(long current_count, long total_count);
static void data_mine_data_file_upload_callback(void *index);
#endif

/* ---------- globals */

/* The addresses of both counts are used, so they are no enumerators. */
static long const k_data_mining_event_count = 35;

static s_record_data_type_description const data_type_description_table[k_number_of_data_types] =
{
	{
		"_data_type_position", _data_type_position, sizeof(real_point3d),
		{
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		3
	},
	{
		"_data_type_stab", _data_type_stab, sizeof(s_stab),
		{
			{ "tag", DATA_MINE_MEMBER(_member_char), sizeof(char), 256 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		4
	},
	{
		"_data_type_text_location", _data_type_text_location, sizeof(s_text_location),
		{
			{ "text", DATA_MINE_MEMBER(_member_char), sizeof(char), 128 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		4
	},
	{
		"_data_type_actor_behavior", _data_type_actor_behavior, sizeof(s_actor_behavior),
		{
			{ "behavior", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "actor_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		5
	},
	{
		"_data_type_multiplayer_death", _data_type_multiplayer_death, sizeof(s_multiplayer_death),
		{
			{ "weapon", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "killer_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "dead_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "killer_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "dead_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "dead_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "dead_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		9
	},
	{
		"_data_type_multiplayer_game_options", _data_type_multiplayer_game_options, sizeof(s_multiplayer_game_options),
		{
			{ "variant", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "player_count", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_count", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_1", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_2", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_3", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_4", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_5", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_6", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_7", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_8", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_9", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_10", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_11", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_12", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_13", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_14", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_15", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "box_16", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
		},
		19
	},
	{
		"_data_type_multiplayer_statistics", _data_type_multiplayer_statistics, sizeof(s_multiplayer_statistics),
		{
			{ "team_game", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_count", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "team_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "kills", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "deaths", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "assists", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "place", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
		},
		9
	},
	{
		"_data_type_text_buffer", _data_type_text_buffer, sizeof(s_text_buffer),
		{
			{ "buffer", DATA_MINE_MEMBER(_member_char), sizeof(char), 512 },
		},
		1
	},
	{
		"_data_type_sp_game_options_3", _data_type_sp_game_options_3, sizeof(s_sp_game_options_3),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "player_1_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "player_1_primary_color_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_1_button_preset", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_1_joystick_preset", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_1_look_sensitivity", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "pad0", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_1_invert_look", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_1_vibration_disabled", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_1_flight_stick_aircraft_controls", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_1_autocenter", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_2_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "player_2_primary_color_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_2_button_preset", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_2_joystick_preset", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_2_look_sensitivity", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "pad1", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "player_2_invert_look", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_2_vibration_disabled", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_2_flight_stick_aircraft_controls", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "player_2_autocenter", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "campaign_difficulty", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "campaign_is_cooperative", DATA_MINE_MEMBER(_member_bool), sizeof(bool), 1 },
			{ "pad2", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 3 },
			{ "map", DATA_MINE_MEMBER(_member_char), sizeof(char), 512 },
		},
		26
	},
	{
		"_data_type_player_positions_3", _data_type_player_positions_3, sizeof(s_player_positions_2),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "player_1_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_1_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_1_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		8
	},
	{
		"_data_type_no_data", _data_type_no_data, sizeof(long),
		{
			{ "pad0", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
		},
		1
	},
	{
		"_data_type_sp_player_death_3", _data_type_sp_player_death_3, sizeof(s_sp_player_death_3),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "player_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_1", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_1_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_1_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_2", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_2_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_2_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_1", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_2", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "killer_weapon", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "killer_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		19
	},
	{
		"_data_type_sp_actor_death_by_player_3", _data_type_sp_actor_death_by_player_3, sizeof(s_sp_actor_death_by_player_3),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "actor_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "killer_player_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "killer_weapon", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "actor_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "actor_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "actor_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "killer_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		11
	},
	{
		"_data_type_sp_player_status_3", _data_type_sp_player_status_3, sizeof(s_sp_player_status_3),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "player_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_1", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_1_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_1_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_2", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_2_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_2_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_1", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_2", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "health", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "shields", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		16
	},
	{
		"_data_type_sp_audio_3", _data_type_sp_audio_3, sizeof(s_sp_audio_3),
		{
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sound_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 128 },
			{ "source_object_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 128 },
			{ "scale", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_1_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_1_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_1_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "player_2_position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
		},
		11
	},
	{
		"_data_type_player_status_object_3", _data_type_player_status_object_3, sizeof(s_mp_player_status),
		{
			{ "player_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "sp_mission_segment", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sp_user_experience", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "player_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_1", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_1_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_1_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "weapon_2", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
			{ "ammo_2_loaded", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ammo_2_total", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_1", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "grenade_count_2", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "health", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "shields", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "object", DATA_MINE_MEMBER(_member_char), sizeof(char), 32 },
		},
		18
	},
	{
		"_data_type_network_event_gamma", _data_type_network_event_gamma, sizeof(s_network_event_gamma),
		{
			{ "event_level", DATA_MINE_MEMBER(_member_byte), sizeof(byte), 1 },
			{ "text", DATA_MINE_MEMBER(_member_char), sizeof(char), 512 },
		},
		2
	},
	{
		"_data_type_qos_service_new", _data_type_qos_service_new, sizeof(s_qos_service_new),
		{
			{ "probes_sent", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "probes_received", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ping_msec_minimum", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "ping_msec_median", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "bandwidth_upstream_bps", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "bandwidth_downstream_bps", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "nat_type", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
		},
		7
	},
	{
		"_data_type_map_loaded", _data_type_map_loaded, sizeof(s_map_loaded),
		{
			{ "map", DATA_MINE_MEMBER(_member_char), sizeof(char), 512 },
		},
		1
	},
	{
		"_data_type_file_upload_2", _data_type_file_upload_2, sizeof(s_file_upload_2),
		{
			{ "id_2", DATA_MINE_MEMBER(_member_char), sizeof(char), 256 },
			{ "map", DATA_MINE_MEMBER(_member_char), sizeof(char), 512 },
			{ "position_x", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_y", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "position_z", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "file_path", DATA_MINE_MEMBER(_member_char), sizeof(char), 256 },
		},
		6
	},
	{
		"_data_type_matchmaking_player_result", _data_type_matchmaking_player_result, sizeof(s_data_mine_matchmaking_player_result),
		{
			{ "game_instance", DATA_MINE_MEMBER(_member_qword), sizeof(unsigned __int64), 1 },
			{ "host_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "peer_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "hopper", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "score", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "standing", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_experience", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_experience_delta", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_skill_level", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_games_played_increment", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_games_completed_increment", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "player_games_won_increment", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "team_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "team_score", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "team_standing", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "xuid", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "gamertag", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
		},
		17
	},
	{
		"_data_type_sp_unit_dialogue", _data_type_sp_unit_dialogue, sizeof(s_sp_unit_dialogue),
		{
			{ "unit_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "actor_type", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "vocalization_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "permutation_index", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "skip_fraction", DATA_MINE_MEMBER(_member_real), sizeof(real), 1 },
			{ "spoken", DATA_MINE_MEMBER(_member_long), sizeof(long), 1 },
			{ "unit_description", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "vocalization_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "sound_def_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
			{ "permutation_name", DATA_MINE_MEMBER(_member_char), sizeof(char), 64 },
		},
		10
	},
};

static long const k_data_mining_data_index_count = k_number_of_data_types;

char const *k_data_mine_file_type = ".dmd";
char const *k_sp_default_mission_segment = "NONE";
char const *k_user_experience_default_string = "NONE";
char const *k_data_mine_directory = DATA_MINE_ROOT "test\\data_mining\\";
char const *k_data_mine_upload_cache_directory = DATA_MINE_ROOT "test\\data_mine_upload_cache\\";
char const *k_data_mine_default_playback_file_path = DATA_MINE_ROOT "test\\data_mining\\current.dmd";
#ifdef TAG_BUILD
char const *k_data_mine_daemon_source_directory = "test\\data_mining\\daemon_source\\";
char const *k_data_mine_daemon_destination_directory = "test\\data_mining\\daemon_destination\\";
char const *k_data_mine_daemon_failure_directory = "test\\data_mining\\daemon_failure\\";
#endif
char const *k_data_mine_default_playback_file = "current";
char const *k_data_mine_xml_file_header = "data_mine_records";
char const *k_data_mine_xml_record = "record";
char const *k_data_mine_xml_record_id = "id";
char const *k_data_mine_xml_record_header = "header";
char const *k_data_mine_xml_record_header_active_squad_session_id = "active_squad_session_id";
char const *k_data_mine_xml_record_header_target_squad_session_id = "target_squad_session_id";
char const *k_data_mine_xml_record_header_group_session_id = "group_session_id";
char const *k_data_mine_xml_record_header_active_squad_session_timestamp = "active_squad_session_timestamp";
char const *k_data_mine_xml_record_header_target_squad_session_timestamp = "target_squad_session_timestamp";
char const *k_data_mine_xml_record_header_group_session_timestamp = "group_session_timestamp";
char const *k_data_mine_xml_record_header_game_id = "game_id";
char const *k_data_mine_xml_record_header_member_count = "member_count";
char const *k_data_mine_xml_record_header_data_description = "data_type";
char const *k_data_mine_xml_record_header_event_description = "event";
char const *k_data_mine_xml_record_header_world_time = "world_time";
char const *k_data_mine_xml_record_header_session_time = "session_time";
char const *k_data_mine_xml_record_header_game_time = "game_time";
char const *k_data_mine_xml_record_data = "data";
char const *k_data_mine_xml_record_data_member = "data_member";
bool g_data_mine_delete_uploaded_zip_files = true;

s_data_mine_event event_description_table[k_data_mining_event_count] =
{
	{ "texture_stab", "upload texture stabs to the data mine server", DATA_MINE_EVENT(_event_texture_stab), _data_type_stab, global_real_argb_purple, render_debug_sphere_at_position, true, false },
	{ "generic_text_location", "generic record for console or scripts", DATA_MINE_EVENT(_event_generic_text_location), _data_type_text_location, global_real_argb_yellow, render_debug_sphere_at_position, true, false },
	{ "ai_behavior_change", "track all ai behavior changes", DATA_MINE_EVENT(_event_actor_behavior_change), _data_type_actor_behavior, global_real_argb_yellow, render_actor_behavior_change, false, false },
	{ "multiplayer_kills", "track multiplayer kills", DATA_MINE_EVENT(_event_multiplayer_death), _data_type_multiplayer_death, NULL, render_multiplayer_death, false, true },
	{ "multiplayer_game_start", "track multiplayer starts", DATA_MINE_EVENT(_event_multiplayer_game_start), _data_type_multiplayer_game_options, NULL, NULL, true, false },
	{ "multiplayer_game_finish", "track multiplayer finishes", DATA_MINE_EVENT(_event_multiplayer_game_finish), _data_type_multiplayer_game_options, NULL, NULL, true, false },
	{ "multiplayer_statistics", "track multiplayer_statistics", DATA_MINE_EVENT(_event_multiplayer_statistics), _data_type_multiplayer_statistics, NULL, NULL, false, false },
	{ "game_crash", "track game crashes", DATA_MINE_EVENT(_event_game_crash), _data_type_text_buffer, NULL, NULL, true, false },
	{ "sp_game_start", "track single player starting options", DATA_MINE_EVENT(_event_sp_game_start), _data_type_sp_game_options_3, NULL, NULL, true, false },
	{ "sp_game_finish", "track single player ending options", DATA_MINE_EVENT(_event_sp_game_finish), _data_type_sp_game_options_3, NULL, NULL, true, false },
	{ "sp_game_map_reset", "track single player map resets", DATA_MINE_EVENT(_event_sp_game_map_reset), _data_type_sp_game_options_3, NULL, NULL, true, false },
	{ "sp_game_level_complete", "track single player level completion", DATA_MINE_EVENT(_event_sp_game_level_completed), _data_type_sp_game_options_3, NULL, NULL, true, false },
	{ "sp_game_checkpoint_save", "track single player checkpoint saves", DATA_MINE_EVENT(_event_sp_game_checkpoint_save), _data_type_sp_player_status_3, NULL, NULL, false, false },
	{ "sp_game_checkpoint_load", "track single player checkpoints load", DATA_MINE_EVENT(_event_sp_game_checkpoint_load), _data_type_player_positions_3, NULL, NULL, false, false },
	{ "sp_game_player_death", "track single player deaths", DATA_MINE_EVENT(_event_sp_game_player_death), _data_type_sp_player_death_3, NULL, NULL, false, false },
	{ "sp_game_enemy_death", "track single player enemy deaths", DATA_MINE_EVENT(_event_sp_game_actor_death_by_player), _data_type_sp_actor_death_by_player_3, NULL, NULL, false, false },
	{ "sp_game_player_status", "regularly track player status", DATA_MINE_EVENT(_event_sp_game_player_status), _data_type_sp_player_status_3, NULL, NULL, false, false },
	{ "sp_debug_menu", "opens the debug menu to prompt users for input", DATA_MINE_EVENT(_event_sp_debug_menu_prompt), _data_type_sp_player_status_3, NULL, NULL, false, false },
	{ "sp_audio_scripted_sound_start", "track scripted impulse sounds starting", DATA_MINE_EVENT(_event_sp_audio_scripted_sound_start), _data_type_sp_audio_3, NULL, NULL, false, false },
	{ "sp_audio_scripted_sound_stop", "track scripted impulse sounds stopping", DATA_MINE_EVENT(_event_sp_audio_scripted_sound_stop), _data_type_sp_audio_3, NULL, NULL, false, false },
	{ "sp_audio_scripted_looping_sound_start", "track scripted looping sounds starting", DATA_MINE_EVENT(_event_sp_audio_scripted_looping_sound_start), _data_type_sp_audio_3, NULL, NULL, false, false },
	{ "sp_audio_scripted_looping_sound_stop", "track scripted looping sounds stopping", DATA_MINE_EVENT(_event_sp_audio_scripted_looping_sound_stop), _data_type_sp_audio_3, NULL, NULL, false, false },
	{ "sp_audio_unit_speech", "track unit speech", DATA_MINE_EVENT(_event_sp_audio_unit_speech), _data_type_sp_audio_3, NULL, NULL, false, false },
	{ "sp_game_equipment_pickup", "track powerup pickup", DATA_MINE_EVENT(_event_sp_game_equipment_pickup), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_game_weapon_pickup", "track weapon pickup", DATA_MINE_EVENT(_event_sp_game_weapon_pickup), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_game_ammo_pickup", "track ammo pickup", DATA_MINE_EVENT(_event_sp_game_ammo_pickup), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_game_grenade_pickup", "track grenade pickup", DATA_MINE_EVENT(_event_sp_game_grenade_pickup), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_game_weapon_reload", "track weapon reloads", DATA_MINE_EVENT(_event_sp_game_weapon_reload), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_game_weapon_switch", "track weapon switches", DATA_MINE_EVENT(_event_sp_game_weapon_switch), _data_type_player_status_object_3, NULL, NULL, false, false },
	{ "sp_unit_dialogue_shizzle", "track sp dialogue", DATA_MINE_EVENT(_event_sp_unit_dialogue), _data_type_sp_unit_dialogue, NULL, NULL, false, false },
	{ "network_event", "track network events", DATA_MINE_EVENT(_event_network_event_gamma), _data_type_network_event_gamma, NULL, NULL, true, false },
	{ "qos_service_new", "track qos to xbox live service plus NAT type", DATA_MINE_EVENT(_event_qos_service_new), _data_type_qos_service_new, NULL, NULL, true, false },
	{ "map_loaded", "track map loads", DATA_MINE_EVENT(_event_map_loaded), _data_type_map_loaded, NULL, NULL, true, false },
	{ "file_uploads", "allow data mine file upload", DATA_MINE_EVENT(_event_file_upload), _data_type_file_upload_2, NULL, NULL, true, false },
	{ "mm_player_results", "tracks matchmaking player results", DATA_MINE_EVENT(_event_matchmaking_player_result), _data_type_matchmaking_player_result, NULL, NULL, true, false },
};

unsigned long g_sp_debug_menu_update_interval = 0;
unsigned long g_sp_player_update_interval = 0;

_data_mine_globals data_mine_globals;
#ifdef TAG_BUILD
static bool g_data_mine_daemon_running;
#endif

/* ---------- code */

void data_mine_initialize(void)
{
	csmemset(&data_mine_globals, 0, sizeof(data_mine_globals));

	g_sp_debug_menu_update_interval = k_sp_debug_menu_update_interval_seconds;
	g_sp_player_update_interval = k_sp_player_update_interval_seconds;
	data_mine_globals.session_time_start = system_milliseconds();
	data_mine_globals.last_flush_time = system_milliseconds();
	data_mine_globals.last_upload_time = system_milliseconds();
	data_mine_globals.display_disk_writes = false;
	data_mine_globals.upload_cache_file_index = 0;
	data_mine_globals.status = _data_mine_inactive;
	data_mine_globals.sp_mission_segment.set(k_sp_default_mission_segment);
	data_mine_globals.sp_user_experience.set(k_user_experience_default_string);

	data_mine_initialize_game_time_start();
	data_mine_initialize_record_storage();
	create_data_mining_directory();
	create_data_mining_upload_cache_directory();
	verify_data_type_description_table();
	verify_event_description_table();
}

void data_mine_dispose(void)
{
	if (data_mine_active())
	{
		data_mine_flush();
	}
}

void data_mine_initialize_for_new_map(void)
{
#ifdef DEBUG
	if (game_is_campaign())
	{
		game_options const *options = game_options_get();
		wchar_t const *map_name = options->scenario_path;

		error(_error_delayed, L"initialize_for_new_map: level [%s]", map_name);
	}
#endif

	if (data_mine_active())
	{
		if (game_is_campaign() || game_is_multiplayer())
		{
			data_mine_initialize_game_time_start();
		}

		data_mine_globals.last_sp_player_update_time = system_seconds();
		data_mine_globals.last_sp_debug_menu_update_time = system_seconds();
		data_mine_globals.sp_mission_segment.set(k_sp_default_mission_segment);
		data_mine_globals.sp_user_experience.set(k_user_experience_default_string);
	}
}

void data_mine_dispose_from_old_map(void)
{
	if (data_mine_active())
	{
		if (main_game_change_in_progress())
		{
			data_mine_flush();
		}

		data_mine_globals.sp_mission_segment.set(k_sp_default_mission_segment);
		data_mine_globals.sp_user_experience.set(k_user_experience_default_string);
	}
}

void data_mine_initialize_for_new_structure_bsp(void)
{
}

void data_mine_dispose_from_old_structure_bsp(void)
{
}

void data_mine_update(void)
{
	if (data_mine_active())
	{
		data_mine_run_update_procs();

		if (data_mine_globals.data_file_uploaded)
		{
			console_printf("data mine file uploaded");
			data_mine_globals.data_file_uploaded = false;
		}

		if (game_in_progress() && game_is_ui_shell())
		{
#ifndef TAG_BUILD
			bool upload_data_files = false;
			unsigned long time = system_milliseconds();
#else
			bool upload_data_files = false;
#endif

			if (data_mine_globals.next_file_index - data_mine_globals.first_file_index_to_upload >= k_data_file_tolerance)
			{
				error(_error_silent, "data_mining: file tolerance reached, uploading data mine files");
				upload_data_files = true;
			}

#ifndef TAG_BUILD
			if (g_network_configuration.data_mine.ui_upload_time_threshold > 0 &&
				time - data_mine_globals.last_upload_time >= g_network_configuration.data_mine.ui_upload_time_threshold)
			{
				error(_error_silent, "data_mining: upload threshold exceeded while in the UI, uploading data mine files");
				upload_data_files = true;
			}

			if (g_network_configuration.data_mine.ui_upload_record_threshold > 0 &&
				data_mine_globals.record_count >= g_network_configuration.data_mine.ui_upload_record_threshold)
			{
				error(_error_silent, "data_mining: upload record threshold exceeded while in the UI, uploading data mine files");
				upload_data_files = true;
			}

#endif
			if (upload_data_files)
			{
				data_mine_upload_to_debug_server();
			}
		}
	}
}

void data_mine_render_mission_segment(void)
{
	if (data_mine_globals.display_mission_segment)
	{
		rectangle2d bounds = { 0 };

		rasterizer_get_screen_bounds(&bounds);
		bounds.x0 += 50;
		bounds.y0 = bounds.y1 - 50;

		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(global_real_argb_yellow);
		draw_string_set_font(_full_screen_hud_message_font);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, data_mine_globals.sp_mission_segment.get_string());
	}
}

void data_mine_get_global_values(void)
{
	if (data_mine_globals.map_name[0] == '\0')
	{
		if (game_in_progress())
		{
			game_options const *options = game_options_get();

			csstrnzcpy(data_mine_globals.map_name, options->scenario_path, NUMBEROF(data_mine_globals.map_name));
		}
		else
		{
			csstrnzcpy(data_mine_globals.map_name, L"UNKNOWN", NUMBEROF(data_mine_globals.map_name));
		}
	}
#ifndef TAG_BUILD

	if (data_mine_globals.session_id[0] == '\0')
	{
		char const *session_id = netdebug_get_sessionid();

		if (session_id)
		{
			csstrnzcpy(data_mine_globals.session_id, session_id, sizeof(data_mine_globals.session_id));
		}
	}

	if (data_mine_globals.build[0] == '\0')
	{
		char const *build = netdebug_get_build();

		if (build)
		{
			csstrnzcpy(data_mine_globals.build, build, sizeof(data_mine_globals.build));
		}
	}

	if (data_mine_globals.title[0] == '\0')
	{
		char const *title = netdebug_get_title();

		if (title)
		{
			csstrnzcpy(data_mine_globals.title, title, sizeof(data_mine_globals.title));
		}
	}

	if (data_mine_globals.system[0] == '\0')
	{
		char const *system = netdebug_get_system();

		if (system)
		{
			csstrnzcpy(data_mine_globals.system, system, sizeof(data_mine_globals.system));
		}
	}
#endif
}

void data_mine_insert(e_data_mine_event event, void *data)
{
	match_assert(THIS_FILE, 1375, data);

	if (data_mine_active() && data_mine_tracking_event(event))
	{
		e_data_mine_data_type event_data_type = get_data_type_by_event(event);
		long data_length = data_type_description_table[event_data_type].size;

		data_mine_get_global_values();

		if (data_mine_globals.next_record + k_record_size + data_length >= data_mine_globals.data_end)
		{
			data_mine_flush();
		}

		fill_data_mine_record((s_data_mine_record *)data_mine_globals.next_record, event, data);
	}
}

void data_mine_upload_to_debug_server(void)
{
	if (data_mine_active())
	{
		data_mine_globals.last_upload_time = system_milliseconds();

		if (data_mine_uploading_files())
		{
			data_mine_flush();
		}
		else
		{
			data_mine_flush_and_upload_to_debug_server();
		}
	}
	else
	{
		console_printf("data mine must be active to upload to the debug server (use data_mine_enable)");
	}
}

long data_mine_upload_debug_init(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;

	if (data_mine_active())
	{
		if (data_mine_contains_records())
		{
			data_mine_flush();
		}

		if (data_mine_has_data_files_to_upload_to_debug_server())
		{
			char data_mine_archive_file_name[256];

			data_mine_get_archive_file_name(data_mine_archive_file_name, sizeof(data_mine_archive_file_name), data_mine_globals.next_file_index);

			if (data_mine_archive(data_mine_archive_file_name) > 0)
			{
				match_assert(THIS_FILE, 1447, file_count<maximum_file_count);
				file_reference_create_from_path(&out_file_list[file_count], data_mine_archive_file_name, false);
				file_count++;
			}
		}
	}

	return file_count;
}

void data_mine_upload_debug_cleanup(void)
{
}

void data_mine_render(void)
{
	if (data_mine_playback_active())
	{
		s_data_mine_record *current_record = (s_data_mine_record *)data_mine_globals.record_data;
		unsigned long record_count = data_mine_globals.record_count;
		unsigned long record_index = 0;
		long current_record_data_size = data_type_description_table[current_record->data_type_index].size;
		s_record_data_type_description const *current_data_type = NULL;
		s_data_mine_event *current_event = NULL;

		while (record_index < record_count)
		{
			current_data_type = &data_type_description_table[current_record->data_type_index];
			current_event = &event_description_table[current_record->event_index];
			current_record_data_size = current_data_type->size;

			if (data_mine_displaying_event(current_record->event_index) && current_event->render_proc)
			{
				current_event->render_proc(current_record, current_event->render_color);
			}

			match_assert(THIS_FILE, 1488, ((byte *)current_record + k_record_size + current_record_data_size) < data_mine_globals.data_end);
			current_record = (s_data_mine_record *)((byte *)current_record + k_record_size + current_record_data_size);
			record_index++;
		}
	}
}

void data_mine_set_mission_segment(char const *mission_segment)
{
	if (mission_segment)
	{
		data_mine_globals.sp_mission_segment.set(mission_segment);
		data_mine_globals.sp_user_experience.set(k_user_experience_default_string);
	}
}

char const *data_mine_get_mission_segment(void)
{
	return data_mine_globals.sp_mission_segment.get_string();
}

void data_mine_set_user_experience_setting(char const *user_experience)
{
	if (user_experience)
	{
		data_mine_globals.sp_user_experience.set(user_experience);
	}
}

void data_mine_insert_memory_usage(char const *description, long size)
{
	c_static_string<128> full_description;

	match_assert(THIS_FILE, 1534, description);
	full_description.print("MEMORY:%s %d", description, size);
	data_mine_insert_generic_text_position(full_description.get_string());
}

void data_mine_insert_generic_text_position(char const *text)
{
	if (data_mine_tracking_event(_event_generic_text_location))
	{
		s_observer_result const *observer = observer_get_camera(0);
		s_text_location to_insert;

		match_assert(THIS_FILE, 1551, text);
		match_assert(THIS_FILE, 1552, observer);

		to_insert.position = observer->position;
		csstrnzcpy(to_insert.text, text, sizeof(to_insert.text));
		data_mine_insert(_event_generic_text_location, &to_insert);
		console_printf("record added to data mine");
	}
	else if (!data_mine_active())
	{
		console_printf("data mining is not active, use data_mine_enable");
	}
	else
	{
		console_printf("data mining is active but not tracking this event (see data_mine_show_tracked_events)");
	}
}

void data_mine_insert_stab(e_data_mine_event event, char const *tag_name)
{
	s_stab stabbing_data;
	s_observer_result const *observer = observer_get_camera(0);

	match_assert(THIS_FILE, 1583, observer);
	match_assert(THIS_FILE, 1584, tag_name);

	stabbing_data.position = observer->position;
	csstrnzcpy(stabbing_data.tag, tag_name, sizeof(stabbing_data.tag));
	data_mine_insert(event, &stabbing_data);
}

void data_mine_insert_behavior(long actor_index, short behavior_index)
{
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 1601, actor_index != NONE);
	match_assert(THIS_FILE, 1602, behavior_index != NONE);

	if (actor_index != NONE && behavior_index != NONE)
	{
		char const *actor_type_names[] =
		{
			"elite",
			"jackal",
			"grunt",
			"hunter",
			"engineer",
			"assassin",
			"player",
			"marine",
			"crew",
			"combat form",
			"infection form",
			"carrier form",
			"monitor",
			"sentinel",
			"none",
			"mounted weapon"
		};
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

		match_assert(THIS_FILE, 1609, actor);

		if (actor)
		{
			unsigned long actor_type = actor_type = actor->meta.type;
			s_actor_behavior behavior_data;

			match_assert(THIS_FILE, 1616, actor_type < NUMBEROF(actor_type_names));

			if (actor_type < NUMBEROF(actor_type_names))
			{
				csstrnzcpy(behavior_data.actor_name, actor_type_names[actor_type], sizeof(behavior_data.actor_name));
			}

			csstrnzcpy(behavior_data.behavior, behavior_names[behavior_index], sizeof(behavior_data.behavior));
			match_assert(THIS_FILE, 1624, actor->meta.unit_index);

			if (actor->meta.unit_index != NONE)
			{
				unit_get_body_position(actor->meta.unit_index, &behavior_data.position);
			}

			data_mine_insert(_event_actor_behavior_change, &behavior_data);
		}
	}
#endif
}

void data_mine_insert_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data)
{
	if (game_is_multiplayer() && data_mine_tracking_event(_event_multiplayer_death) && dead_player_index != NONE && result_data)
	{
		player_datum const *dead_player = (player_datum *)datum_try_and_get(player_data, dead_player_index);

		if (dead_player && dead_player->unit_index != NONE)
		{
			s_multiplayer_death death_to_insert;
			unit_datum const *killer_unit = (unit_datum *)object_try_and_get_and_verify_type(result_data->damage_owner.damage_owner_object_index, _object_mask_unit);

			csstrnzcpy(death_to_insert.weapon, "unknown", sizeof(death_to_insert.weapon));
			csstrnzcpy(death_to_insert.killer_name, "unknown", sizeof(death_to_insert.killer_name));
			csstrnzcpy(death_to_insert.dead_name, "unknown", sizeof(death_to_insert.dead_name));
			csmemset(&death_to_insert.killer_position, 0, sizeof(death_to_insert.killer_position));
			csmemset(&death_to_insert.dead_position, 0, sizeof(death_to_insert.dead_position));

			unit_get_body_position(dead_player->unit_index, &death_to_insert.dead_position);
			wchar_string_to_ascii_string(dead_player->configuration.name, death_to_insert.dead_name, sizeof(death_to_insert.dead_name));

			if (killer_unit && killer_unit->unit.player_index != NONE)
			{
				long killer_index = killer_unit->unit.player_index;
				player_datum const *killer = (player_datum *)datum_try_and_get(player_data, killer_index);

				if (killer)
				{
					if (killer_index == dead_player_index)
					{
						death_to_insert.killer_position = death_to_insert.dead_position;
					}
					else if (killer->unit_index != NONE)
					{
						if (result_data->damage_definition_index != NONE)
						{
							csstrnzcpy(death_to_insert.weapon, tag_name_strip_path(tag_get_name(result_data->damage_definition_index)), sizeof(death_to_insert.weapon));
						}

						unit_get_body_position(killer->unit_index, &death_to_insert.killer_position);
						wchar_string_to_ascii_string(killer->configuration.name, death_to_insert.killer_name, sizeof(death_to_insert.killer_name));
					}
				}
			}

			data_mine_insert(_event_multiplayer_death, &death_to_insert);
		}
	}
}

void data_mine_insert_multiplayer_game_options(bool game_start, s_game_variant const *variant)
{
	e_data_mine_event event = game_start ? _event_multiplayer_game_start : _event_multiplayer_game_finish;

	match_assert(THIS_FILE, 1709, variant);

	if (data_mine_tracking_event(event) && variant)
	{
		s_multiplayer_game_options options_to_insert;
		c_data_iterator<player_datum> player_iterator;
		bool valid = false;

		csmemset(&options_to_insert, 0, sizeof(options_to_insert));
		wchar_string_to_ascii_string(variant->name, options_to_insert.variant, sizeof(options_to_insert.variant));
		options_to_insert.box_count = 0;
		options_to_insert.player_count = 0;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum const *player = player_iterator.get_datum();

			if (player->machine_index != NONE && !TEST_BIT(player->flags, _player_left_game_bit))
			{
				if (player->machine_index < k_data_mine_max_boxes)
				{
					options_to_insert.box[player->machine_index]++;
				}

				if (player->machine_index + 1 > options_to_insert.box_count)
				{
					options_to_insert.box_count = player->machine_index + 1;
				}

				options_to_insert.player_count++;
			}
		}

		valid = options_to_insert.box_count > 0 && options_to_insert.player_count > 0;

		if (valid)
		{
			data_mine_insert(event, &options_to_insert);
		}
	}
}

void data_mine_insert_multiplayer_statistics(long const *player_indices, long player_count)
{
	if (player_indices && player_count > 0)
	{
		s_multiplayer_statistics player_statistics;
		bool team_game = game_engine_has_teams();

		csmemset(&player_statistics, 0, sizeof(player_statistics));

		for (long current_player_index = 0; current_player_index < player_count; current_player_index++)
		{
			long player_index = player_indices[current_player_index];

			if (player_index != NONE)
			{
				player_datum const *player = (player_datum *)datum_try_and_get(player_data, player_index);

				if (player)
				{
					long player_place = game_engine_get_player_place(player_index);

					wchar_string_to_ascii_string(player->configuration.name, player_statistics.player_name, sizeof(player_statistics.player_name));
					player_statistics.player_count = player_count;
					player_statistics.team_game = team_game;
					player_statistics.team_index = player->configuration.team_index;
					player_statistics.player_index = current_player_index;
					player_statistics.assists = game_engine_get_player_assists(player_index);
					player_statistics.kills = game_engine_get_player_kills(player_index);
					player_statistics.deaths = game_engine_get_player_deaths(player_index);
					player_statistics.place = 0;

					if (!team_game)
					{
						player_statistics.place = player_place;
					}
					else if (player->configuration.team_index != NONE)
					{
						long team_place = game_engine_get_team_place(player->configuration.team_index);

						player_statistics.place = team_place;
					}
					else
					{
						player_statistics.place = 1;
					}

					data_mine_insert(_event_multiplayer_statistics, &player_statistics);
				}
			}
		}
	}
}

void data_mine_insert_game_crash(void)
{
	if (data_mine_tracking_event(_event_game_crash))
	{
		s_text_buffer text_buffer;

		csstrnzcpy(text_buffer.buffer, "crash", sizeof(text_buffer.buffer));
		data_mine_insert(_event_game_crash, &text_buffer);
	}
}

void get_player_position(long player_index, real_point3d *position)
{
	match_assert(THIS_FILE, 1838, position);
	csmemset(position, 0, sizeof(*position));

	if (player_index != NONE)
	{
		player_datum const *player = (player_datum *)datum_try_and_get(player_data, player_index);

		if (player && player->unit_index != NONE)
		{
			unit_get_body_position(player->unit_index, position);
		}
	}
}

void get_player_positions(s_player_positions_2 *player_positions)
{
	c_data_iterator<player_datum> player_iterator;
	long player_count = 0;

	match_assert(THIS_FILE, 1862, player_positions);
	csmemset(player_positions, 0, sizeof(*player_positions));
	player_iterator.begin(player_data);

	while (player_count < k_data_mine_max_sp_players && player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player && player->unit_index != NONE)
		{
			real_point3d tmp_position;

			unit_get_body_position(player->unit_index, &tmp_position);

			if (player_count == 0)
			{
				player_positions->player_1_position.x = tmp_position.x;
				player_positions->player_1_position.y = tmp_position.y;
				player_positions->player_1_position.z = tmp_position.z;
				player_count++;
			}
			else
			{
				player_positions->player_2_position.x = tmp_position.x;
				player_positions->player_2_position.y = tmp_position.y;
				player_positions->player_2_position.z = tmp_position.z;
				player_count++;
			}
		}
	}
}

void data_mine_insert_single_player_game_options(e_data_mine_event event)
{
#ifndef TAG_BUILD
	if (data_mine_tracking_event(event) && game_in_progress() && game_is_campaign())
	{
		s_sp_game_options_3 sp_game_options = { 0 };
		game_options const *current_game_options = NULL;

		current_game_options = game_options_get();
		csmemset(&sp_game_options, 0, sizeof(sp_game_options));
		csstrnzcpy(sp_game_options.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(sp_game_options.sp_mission_segment));
		csstrnzcpy(sp_game_options.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(sp_game_options.sp_user_experience));
		csstrnzcpy(sp_game_options.map, current_game_options->scenario_path, NUMBEROF(sp_game_options.map));

		if (current_game_options->machines.local_machine_exists)
		{
			bool found_first_player = false;
			long player_index = 0;

			for (player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (current_game_options->players[player_index].valid &&
					!current_game_options->players[player_index].player_left_game &&
					csmemcmp(&current_game_options->players[player_index].machine_identifier, &current_game_options->machines.local_machine_identifier, sizeof(current_game_options->machines.local_machine_identifier)) == 0 &&
					current_game_options->players[player_index].controller_index != NONE)
				{
					s_player_profile profile;
					long player_profile_index = 0;

					user_interface_controller_get_player_profile(current_game_options->players[player_index].controller_index, &profile, &player_profile_index);

					if (!found_first_player)
					{
						wchar_string_to_ascii_string(profile.name, sp_game_options.player_1.name, sizeof(sp_game_options.player_1.name));
						sp_game_options.player_1.primary_color_index = profile.appearance.change_color_index[_object_change_color_primary];
						sp_game_options.player_1.button_preset = profile.controller_settings.button_preset;
						sp_game_options.player_1.joystick_preset = profile.controller_settings.joystick_preset;
						sp_game_options.player_1.look_sensitivity = profile.controller_settings.mouse_look_sensitivity;
						sp_game_options.player_1.invert_look = profile.controller_settings.flags.test(_controller_settings_flag_mouse_invert_look);
						sp_game_options.player_1.vibration_disabled = profile.controller_settings.flags.test(_controller_settings_flag_vibration_disabled);
						sp_game_options.player_1.flight_stick_aircraft_controls = profile.controller_settings.flags.test(_controller_settings_flag_flight_invert_look);
						sp_game_options.player_1.autocenter = profile.controller_settings.flags.test(_controller_settings_flag_mouse_autolevel);
						found_first_player = true;
					}
					else
					{
						wchar_string_to_ascii_string(profile.name, sp_game_options.player_2.name, sizeof(sp_game_options.player_2.name));
						sp_game_options.player_2.primary_color_index = profile.appearance.change_color_index[_object_change_color_primary];
						sp_game_options.player_2.button_preset = profile.controller_settings.button_preset;
						sp_game_options.player_2.joystick_preset = profile.controller_settings.joystick_preset;
						sp_game_options.player_2.look_sensitivity = profile.controller_settings.mouse_look_sensitivity;
						sp_game_options.player_2.invert_look = profile.controller_settings.flags.test(_controller_settings_flag_mouse_invert_look);
						sp_game_options.player_2.vibration_disabled = profile.controller_settings.flags.test(_controller_settings_flag_vibration_disabled);
						sp_game_options.player_2.flight_stick_aircraft_controls = profile.controller_settings.flags.test(_controller_settings_flag_flight_invert_look);
						sp_game_options.player_2.autocenter = profile.controller_settings.flags.test(_controller_settings_flag_mouse_autolevel);
						break;
					}
				}
			}
		}

		sp_game_options.campaign_is_cooperative = current_game_options->campaign_is_cooperative;
		sp_game_options.campaign_difficulty = current_game_options->campaign_difficulty;
		data_mine_insert(event, &sp_game_options);
	}
#endif
}

void data_mine_insert_sp_map_reset(void)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_map_reset))
	{
		data_mine_insert_single_player_game_options(_event_sp_game_map_reset);
	}
}

void data_mine_insert_sp_level_completed(void)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_level_completed))
	{
		data_mine_insert_single_player_game_options(_event_sp_game_level_completed);
	}
}

void get_weapon_status(long weapon_index, s_weapon_status *weapon_status)
{
	if (weapon_index != NONE && weapon_status)
	{
		weapon_datum const *weapon = (weapon_datum *)object_try_and_get_and_verify_type(weapon_index, _object_mask_weapon);

		if (weapon)
		{
			weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);

			match_assert(THIS_FILE, 2017, weapon_definition);

			if (weapon_definition->object.model.index != NONE)
			{
				char const *weapon_name = tag_get_name(weapon_definition->object.model.index);

				csstrnzcpy(weapon_status->name, tag_name_strip_path(weapon_name), sizeof(weapon_status->name));
			}

			if (weapon->weapon.age != 0.0f)
			{
				weapon_status->ammo_loaded = (long)((1.0f - weapon->weapon.age) * 100.0f);
				weapon_status->ammo_total = 0;
			}
			else if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_status->ammo_loaded = weapon_get_rounds_loaded(weapon_index, 0);
				weapon_status->ammo_total = weapon_get_rounds_total(weapon_index, 0, true);
			}
		}
	}
}

void get_sp_player_status(player_datum *player, s_sp_player_status_3 *player_status)
{
	match_assert(THIS_FILE, 2048, player);
	match_assert(THIS_FILE, 2049, player_status);
	csmemset(player_status, 0, sizeof(*player_status));

	if (player && player->unit_index != NONE)
	{
		unit_datum const *unit = (unit_datum *)object_try_and_get_and_verify_type(player->unit_index, _object_mask_unit);

		if (unit)
		{
			player_status->player_index = player->machine_user_index;
			unit_get_body_position(player->unit_index, &player_status->position);
			player_status->health = unit->object.body_vitality;
			player_status->shields = unit->object.shield_vitality;
			player_status->grenade_count_1 = unit->unit.grenade_counts[0];
			player_status->grenade_count_2 = unit->unit.grenade_counts[1];

			for (short weapon_slot = 0; weapon_slot < k_data_mine_max_player_weapons; weapon_slot++)
			{
				long weapon_index = unit->unit.weapon_object_indices[weapon_slot];

				if (weapon_index != NONE)
				{
					get_weapon_status(weapon_index, &player_status->weapons[weapon_slot]);
				}
			}
		}
	}
}

void get_mp_player_status(player_datum *player, s_mp_player_status *mp_player_status)
{
	match_assert(THIS_FILE, 2087, player);
	match_assert(THIS_FILE, 2088, mp_player_status);
	get_sp_player_status(player, &mp_player_status->player_status);

	if (game_is_multiplayer())
	{
		wchar_string_to_ascii_string(player->configuration.name, mp_player_status->player_name, sizeof(mp_player_status->player_name));
	}
}

void data_mine_insert_sp_player_status(void)
{
	if (game_in_progress() && game_is_campaign() && data_mine_tracking_event(_event_sp_game_player_status))
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player && player->unit_index != NONE)
			{
				s_sp_player_status_3 player_status;

				get_sp_player_status(player, &player_status);
				csstrnzcpy(player_status.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(player_status.sp_mission_segment));
				csstrnzcpy(player_status.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(player_status.sp_user_experience));
				data_mine_insert(_event_sp_game_player_status, &player_status);
			}
		}
	}
}

void data_mine_insert_sp_checkpoint_save(void)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_checkpoint_save))
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player && player->unit_index != NONE)
			{
				s_sp_player_status_3 player_status;

				get_sp_player_status(player, &player_status);
				csstrnzcpy(player_status.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(player_status.sp_mission_segment));
				csstrnzcpy(player_status.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(player_status.sp_user_experience));
				data_mine_insert(_event_sp_game_checkpoint_save, &player_status);
			}
		}
	}
}

void data_mine_insert_sp_checkpoint_load(void)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_checkpoint_load))
	{
		s_player_positions_2 to_insert;

		csmemset(&to_insert, 0, sizeof(to_insert));
		csstrnzcpy(to_insert.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(to_insert.sp_mission_segment));
		csstrnzcpy(to_insert.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(to_insert.sp_user_experience));
		get_player_positions(&to_insert);
		data_mine_insert(_event_sp_game_checkpoint_load, &to_insert);
	}
}

void fill_player_death_with_killer_data(s_sp_player_death_3 *player_death, long unit_index, s_damage_aftermath_result_data const *result_data)
{
	long killer_index = 0;

	match_assert(THIS_FILE, 2185, player_death);
	match_assert(THIS_FILE, 2186, result_data);

	killer_index = result_data->damage_owner.damage_owner_object_index;

	if (unit_index != NONE && killer_index != NONE)
	{
		unit_datum const *killer = (unit_datum *)object_try_and_get_and_verify_type(killer_index, _object_mask_unit);

		if (killer && killer->unit.actor_index != NONE)
		{
			unit_definition const *killer_definition = (unit_definition *)tag_get(UNIT_DEFINITION_TAG, killer->definition_index);

			unit_get_body_position(killer_index, &player_death->killer_position);

			if (killer_definition && killer_definition->object.model.index != NONE)
			{
				csstrnzcpy(player_death->killer, tag_name_strip_path(tag_get_name(killer_definition->object.model.index)), sizeof(player_death->killer));
			}
		}

		if (result_data->damage_definition_index != NONE)
		{
			csstrnzcpy(player_death->killer_weapon, tag_name_strip_path(tag_get_name(result_data->damage_definition_index)), sizeof(player_death->killer_weapon));
		}

		if (killer_index == unit_index)
		{
			csstrnzcpy(player_death->killer, "suicide", sizeof(player_death->killer));
			unit_get_body_position(unit_index, &player_death->killer_position);
		}
	}
}

void fill_player_death_with_player_data(s_sp_player_death_3 *player_death, long unit_index)
{
	match_assert(THIS_FILE, 2229, player_death);

	if (unit_index != NONE)
	{
		unit_datum const *unit = (unit_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_unit);

		if (unit && unit->unit.player_index != NONE)
		{
			player_datum *player = (player_datum *)datum_try_and_get(player_data, unit->unit.player_index);
			s_sp_player_status_3 player_status;

			get_sp_player_status(player, &player_status);
			csmemcpy(player_death->weapons, player_status.weapons, sizeof(player_death->weapons));
			player_death->grenade_count_1 = player_status.grenade_count_1;
			player_death->grenade_count_2 = player_status.grenade_count_2;
			player_death->player_position = player_status.position;
			player_death->player_index = player_status.player_index;
		}
	}
}

void data_mine_insert_sp_player_death(long unit_index, s_damage_aftermath_result_data const *result_data)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_player_death) && unit_index != NONE && result_data)
	{
		s_sp_player_death_3 player_death;

		csmemset(&player_death, 0, sizeof(player_death));
		csstrnzcpy(player_death.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(player_death.sp_mission_segment));
		csstrnzcpy(player_death.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(player_death.sp_user_experience));
		fill_player_death_with_killer_data(&player_death, unit_index, result_data);
		fill_player_death_with_player_data(&player_death, unit_index);
		data_mine_insert(_event_sp_game_player_death, &player_death);
	}
}

void data_mine_insert_sp_actor_death_by_player(long unit_index, s_damage_aftermath_result_data const *result_data)
{
	if (game_is_campaign() && data_mine_tracking_event(_event_sp_game_actor_death_by_player) && unit_index != NONE && result_data)
	{
		unit_datum const *unit = (unit_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_unit);

		if (unit && unit->unit.actor_index != NONE)
		{
			long killer_index = result_data->damage_owner.damage_owner_object_index;

			if (killer_index != NONE)
			{
				unit_datum const *killer = (unit_datum *)object_try_and_get_and_verify_type(killer_index, _object_mask_unit);

				if (killer && killer->unit.player_index != NONE)
				{
					s_sp_actor_death_by_player_3 death_by_player;
					player_datum const *player = (player_datum *)datum_try_and_get(player_data, killer->unit.player_index);
					unit_definition const *actor_definition = (unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);

					csmemset(&death_by_player, 0, sizeof(death_by_player));
					csstrnzcpy(death_by_player.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(death_by_player.sp_mission_segment));
					csstrnzcpy(death_by_player.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(death_by_player.sp_user_experience));

					if (result_data->damage_definition_index != NONE)
					{
						csstrnzcpy(death_by_player.killer_weapon, tag_name_strip_path(tag_get_name(result_data->damage_definition_index)), sizeof(death_by_player.killer_weapon));
					}

					unit_get_body_position(killer_index, &death_by_player.killer_position);
					unit_get_body_position(unit_index, &death_by_player.actor_position);

					if (actor_definition && actor_definition->object.model.index != NONE)
					{
						csstrnzcpy(death_by_player.actor_name, tag_name_strip_path(tag_get_name(actor_definition->object.model.index)), sizeof(death_by_player.actor_name));
					}

					if (player)
					{
						death_by_player.killer_player_index = player->machine_user_index;
					}

					data_mine_insert(_event_sp_game_actor_death_by_player, &death_by_player);
				}
			}
		}
	}
}

void data_mine_insert_sp_audio_event(e_data_mine_event audio_event, long definition_index, long object_index, real scale)
{
	match_assert(THIS_FILE, 2352, audio_event < k_data_mining_event_count);
	match_assert(THIS_FILE, 2353, definition_index != NONE);

	if (game_is_campaign() && data_mine_tracking_event(audio_event) && definition_index != NONE)
	{
		s_sp_audio_3 audio_data;
		s_player_positions_2 player_positions;

		csmemset(&audio_data, 0, sizeof(audio_data));
		csstrnzcpy(audio_data.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(audio_data.sp_mission_segment));
		csstrnzcpy(audio_data.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(audio_data.sp_user_experience));
		audio_data.scale = scale;

		if (object_index != NONE)
		{
			object_datum const *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);

			if (object)
			{
				csstrnzcpy(audio_data.source_object_name, tag_get_name(object->definition_index), sizeof(audio_data.source_object_name));
			}
		}

		csstrnzcpy(audio_data.sound_name, tag_get_name(definition_index), sizeof(audio_data.sound_name));
		get_player_positions(&player_positions);
		audio_data.player_1_position = player_positions.player_1_position;
		audio_data.player_2_position = player_positions.player_2_position;
		data_mine_insert(audio_event, &audio_data);
	}
}

void data_mine_insert_equipment_event(e_data_mine_event equipment_event, long player_index, long definition_index)
{
	if (game_is_campaign() && data_mine_tracking_event(equipment_event) && player_index != NONE && definition_index != NONE)
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);

		if (player)
		{
			s_mp_player_status to_insert;
			char const *object_name = NULL;

			csmemset(&to_insert, 0, sizeof(to_insert));
			get_mp_player_status(player, &to_insert);
			csstrnzcpy(to_insert.player_status.sp_mission_segment, data_mine_globals.sp_mission_segment.get_string(), sizeof(to_insert.player_status.sp_mission_segment));
			csstrnzcpy(to_insert.player_status.sp_user_experience, data_mine_globals.sp_user_experience.get_string(), sizeof(to_insert.player_status.sp_user_experience));

			switch (equipment_event)
			{
			case _event_sp_game_equipment_pickup:
			case _event_sp_game_ammo_pickup:
			case _event_sp_game_grenade_pickup:
				{
					equipment_definition const *equipment_definition = equipment_definition_get(definition_index);

					if (equipment_definition->object.model.index != NONE)
					{
						object_name = tag_get_name(equipment_definition->object.model.index);
					}
				}
				break;

			case _event_sp_game_weapon_pickup:
			case _event_sp_game_weapon_reload:
			case _event_sp_game_weapon_switch:
				{
					weapon_definition const *weapon_definition = weapon_definition_get(definition_index);

					if (weapon_definition->object.model.index != NONE)
					{
						object_name = tag_get_name(weapon_definition->object.model.index);
					}
				}
				break;
			}

			if (object_name)
			{
				csstrnzcpy(to_insert.object, tag_name_strip_path(object_name), sizeof(to_insert.object));
			}

			data_mine_insert(equipment_event, &to_insert);
		}
	}
}

void data_mine_insert_network_event(e_network_event_level event_level, char const *event_text)
{
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 2468, event_level>=0 && event_level<k_network_event_level_count);
#endif
	match_assert(THIS_FILE, 2471, event_text);

	if (data_mine_tracking_event(_event_network_event_gamma))
	{
		char const *current_text = event_text;

		do
		{
			s_network_event_gamma event = { 0 };

			event.event_level = event_level;
			csstrnzcpy(event.text, current_text, sizeof(event.text));
			data_mine_insert(_event_network_event_gamma, &event);
			current_text += strlen(event.text);
		}
		while (*current_text && strlen(current_text) > 0);
	}
}

void data_mine_insert_qos_service(s_transport_qos_result const *qos_result, e_online_nat_type nat_type)
{
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 2503, qos_result);
	match_assert(THIS_FILE, 2504, nat_type>=0 && nat_type<k_online_nat_type_count);

	if (data_mine_tracking_event(_event_qos_service_new))
	{
		s_qos_service_new qos_service;

		qos_service.probes_sent = qos_result->probes_sent;
		qos_service.probes_received = qos_result->probes_received;
		qos_service.ping_msec_minimum = qos_result->ping_msec_minimum;
		qos_service.ping_msec_median = qos_result->ping_msec_median;
		qos_service.bandwidth_upstream_bps = qos_result->bandwidth_upstream_bps;
		qos_service.bandwidth_downstream_bps = qos_result->bandwidth_downstream_bps;
		qos_service.nat_type = nat_type;
		data_mine_insert(_event_qos_service_new, &qos_service);
	}
#endif
}

void data_mine_insert_map_loaded_event(wchar_t const *map_name)
{
	if (data_mine_tracking_event(_event_map_loaded) && map_name)
	{
		s_map_loaded event = { 0 };

		csstrnzcpy(event.map, map_name, NUMBEROF(event.map));
		data_mine_insert(_event_map_loaded, &event);
	}
}

void data_mine_upload_file(char const *name, char const *filename)
{
	if (data_mine_tracking_event(_event_file_upload) && name && filename)
	{
		s_observer_result const *observer = observer_try_and_get_camera(0);
		s_file_upload_2 file_upload = { 0 };

		csstrnzcpy(file_upload.id, name, sizeof(file_upload.id));
		csstrnzcpy(file_upload.file_path, filename, sizeof(file_upload.file_path));

		if (observer)
		{
			file_upload.position = observer->position;
		}

		csstrnzcpy(file_upload.map, L"UNKNOWN", NUMBEROF(file_upload.map));

		if (game_in_progress())
		{
			game_options const *options = game_options_get();

			if (options)
			{
				csstrnzcpy(file_upload.map, options->scenario_path, NUMBEROF(file_upload.map));
			}
		}

		data_mine_upload_file_internal(filename);
		data_mine_insert(_event_file_upload, &file_upload);
	}
}

void data_mine_upload_matchmaking_player_results(s_data_mine_matchmaking_player_result const *player_result)
{
	match_assert(THIS_FILE, 2588, player_result);

	if (data_mine_tracking_event(_event_matchmaking_player_result))
	{
		data_mine_insert(_event_matchmaking_player_result, (void *)player_result);
	}
}

void insert_unit_dialogue_data_mine_event(long unit_index, s_unit_speech const *speech, bool spoken)
{
	if (data_mine_tracking_event(_event_sp_unit_dialogue) && unit_index != NONE && speech)
	{
		unit_datum const *unit = (unit_datum *)object_get_and_verify_type(unit_index, _object_mask_unit);

		if (unit->unit.actor_index != NONE &&
			speech->current.vocalization_index != NONE &&
			speech->current.sound_definition_index != NONE &&
			speech->current.deterministic_permutation.pitch_range_index != NONE)
		{
			s_sp_unit_dialogue unit_dialogue_event = { 0 };
#ifndef TAG_BUILD
			actor_datum const *actor = DATUM_GET(actor_data, unit->unit.actor_index, actor_datum);
#endif
			s_sound_pitch_range *pitch_range = NULL;
			s_sound_permutation *permutation = NULL;
			sound_definition *sound_definition = NULL;

			unit_dialogue_event.unit_index = unit_index;
			csstrnzcpy(unit_dialogue_event.unit_description, object_describe(unit_index), sizeof(unit_dialogue_event.unit_description));
#ifndef TAG_BUILD
			unit_dialogue_event.actor_type = actor->meta.type;
#endif
			unit_dialogue_event.vocalization_index = speech->current.vocalization_index;
#ifndef TAG_BUILD
			vocalization_get_name(speech->current.vocalization_index, unit_dialogue_event.vocalization_name, sizeof(unit_dialogue_event.vocalization_name));
#endif
			csstrnzcpy(unit_dialogue_event.sound_def_name, tag_get_name(speech->current.sound_definition_index), sizeof(unit_dialogue_event.sound_def_name));
			unit_dialogue_event.permutation_index = speech->current.deterministic_permutation.permutation_index;
			sound_definition = (::sound_definition *)tag_get(SOUND_DEFINITION_TAG, speech->current.sound_definition_index);
			pitch_range = sound_definition_get_pitch_range(sound_definition, speech->current.deterministic_permutation.pitch_range_index);
			permutation = sound_pitch_range_get_permutation(pitch_range, speech->current.deterministic_permutation.permutation_index);
			csstrnzcpy(unit_dialogue_event.permutation_name, string_id_get_string_const(sound_permutation_get_name(permutation)), sizeof(unit_dialogue_event.permutation_name));
			unit_dialogue_event.skip_fraction = sound_permutation_get_skip_fraction(permutation);
			unit_dialogue_event.spoken = spoken;
			data_mine_insert(_event_sp_unit_dialogue, &unit_dialogue_event);
		}
	}
}

bool data_mine_active(void)
{
	return data_mine_globals.status == _data_mine_active;
}

void data_mine_display_session_data(void)
{
	data_mine_get_global_values();
	console_printf("session_id: %s", data_mine_globals.session_id);
}

bool data_mine_has_data_files_to_upload_to_debug_server(void)
{
	return data_mine_globals.first_file_index_to_upload != data_mine_globals.next_file_index;
}

bool data_mine_uploading_files(void)
{
	return data_mine_globals.data_file_upload_in_progress;
}

long data_mine_uploading_file_percent(void)
{
	double percent;

	if (data_mine_globals.data_file_upload_total == 0)
	{
		percent = 0.0;
	}
	else
	{
		percent = (real)data_mine_globals.data_file_upload_current / data_mine_globals.data_file_upload_total * 100.0;
	}

	return (long)percent;
}

bool data_mine_contains_records(void)
{
	return data_mine_globals.record_count > 0;
}

bool data_mine_playback_active(void)
{
	return data_mine_globals.status == _data_mine_playback_active;
}

bool data_mine_tracking_event(e_data_mine_event event)
{
	return data_mine_active() && event_description_table[event].tracked;
}

bool data_mine_displaying_event(e_data_mine_event event)
{
	return data_mine_playback_active() && event_description_table[event].displayed;
}

void data_mine_enable(bool setting)
{
	if (data_mine_globals.status != _data_mine_playback_active)
	{
		if (data_mine_active() && !setting)
		{
			data_mine_flush();
		}

		data_mine_globals.status = setting;
	}
	else
	{
		console_printf("cannot set data mine status while playback is enabled");
	}
}

void data_mine_display_disk_writes(bool display)
{
	data_mine_globals.display_disk_writes = display;
}

void data_mine_display_mission_segment(bool display)
{
	data_mine_globals.display_mission_segment = display;
}

void data_mine_playback_last(void)
{
	data_mine_playback(NULL);
}

void data_mine_playback_exit(void)
{
	if (data_mine_playback_active())
	{
		data_mine_initialize_record_storage();
		data_mine_globals.status = _data_mine_active;
		main_menu_launch();
	}
	else
	{
		console_printf("not in data mine playback mode");
	}
}

void data_mine_playback(char const *name)
{
}

void data_mine_list_events(void)
{
	print_event_list(false, false, true);
}

void data_mine_show_tracked_events(void)
{
	if (data_mine_active())
	{
		console_printf("currently mining the following events:");
		print_event_list(true, false, false);
	}
	else
	{
		console_printf("data mine not active, not tracking any events (use data_mine_enable)");
	}
}

void data_mine_show_displayed_events(void)
{
	if (data_mine_playback_active())
	{
		console_printf("currently displaying the following events:");
		print_event_list(false, true, false);
	}
	else
	{
		console_printf("data mine not in display mode (use data_mine_display)");
	}
}

void data_mine_track_event(char const *command)
{
	match_assert(THIS_FILE, 2875, command);

	if (data_mine_active())
	{
		long event_index = 0;

		if (!get_event_index_by_command(command, &event_index))
		{
			print_matching_event_commands(command);
		}
		else
		{
			event_description_table[event_index].tracked = !event_description_table[event_index].tracked;
			console_printf("tracking %s %s",
				event_description_table[event_index].command,
				event_description_table[event_index].tracked == true ? "enabled" : "disabled");
		}
	}
	else
	{
		console_printf("data mine not active, not tracking any events (use data_mine_enable)");
	}
}

void data_mine_display_event(char const *command)
{
	match_assert(THIS_FILE, 2902, command);

	if (data_mine_playback_active())
	{
		long event_index = NONE;

		if (!get_event_index_by_command(command, &event_index) &&
			!get_event_index_by_description(command, &event_index))
		{
			print_matching_event_commands(command);
		}

		if (event_index != NONE)
		{
			event_description_table[event_index].displayed = !event_description_table[event_index].displayed;
			console_printf("displaying %s %s",
				event_description_table[event_index].command,
				event_description_table[event_index].displayed == true ? "enabled" : "disabled");
		}
	}
	else
	{
		console_printf("data mine not in display mode (use data_mine_display)");
	}
}

#ifdef TAG_BUILD
/* The daemon turns the files that arrive in its source directory into files for the database. The names of its functions are inferred. */

static void data_mine_convert_data_file_to_xml(s_file_reference *source_file_reference, s_file_reference *destination_file_reference)
{
	match_assert(THIS_FILE, 2936, source_file_reference);
	match_assert(THIS_FILE, 2937, destination_file_reference);

	if (!file_exists(source_file_reference))
	{
		error(_error_silent, "source data mine file does not exist");
	}
	else
	{
		if (data_mine_load_data_file(source_file_reference))
		{
			if (!data_mine_write_records_xml(destination_file_reference))
			{
				error(_error_silent, "failed to write records to file");
			}
		}
		else
		{
			s_file_reference failed_file;
			c_static_string<256> failed_file_buffer;
			char buffer[256];

			file_reference_get_name(source_file_reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), buffer);
			error(_error_silent, "failed to load data file %s", buffer);
			failed_file_buffer.append_print("%s%s", k_data_mine_daemon_failure_directory, buffer);
			file_reference_create_from_path(&failed_file, failed_file_buffer.get_string(), false);
			file_copy_to(source_file_reference, &failed_file, true);
		}
	}
}

static void data_mine_convert_data_file_to_bcp_xml(s_file_reference *source_file_reference, s_file_reference *destination_bcp_file_reference, s_file_reference *destination_xml_file_reference)
{
	match_assert(THIS_FILE, 2978, source_file_reference);
	match_assert(THIS_FILE, 2979, destination_bcp_file_reference);
	match_assert(THIS_FILE, 2980, destination_xml_file_reference);

	if (!file_exists(source_file_reference))
	{
		error(_error_silent, "source data mine file does not exist");
	}
	else
	{
		if (data_mine_load_data_file(source_file_reference))
		{
			if (!data_mine_write_records_bcp_xml(destination_bcp_file_reference, destination_xml_file_reference))
			{
				error(_error_silent, "failed to write records to file");
			}
		}
		else
		{
			s_file_reference failed_file;
			c_static_string<256> failed_file_buffer;
			char buffer[256];

			file_reference_get_name(source_file_reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), buffer);
			error(_error_silent, "failed to load data file %s", buffer);
			failed_file_buffer.append_print("%s%s", k_data_mine_daemon_failure_directory, buffer);
			file_reference_create_from_path(&failed_file, failed_file_buffer.get_string(), false);
			file_copy_to(source_file_reference, &failed_file, true);
		}
	}
}

void data_mine_convert_data_file_command(char const *const *argv)
{
	s_file_reference in_file;
	s_file_reference out_file;

	match_assert(THIS_FILE, 3022, argv);

	file_reference_create_from_path(&in_file, argv[0], false);
	file_reference_create_from_path(&out_file, argv[1], false);
	data_mine_convert_data_file_to_xml(&in_file, &out_file);
}

static void data_mine_daemon_create_directories(s_file_reference *source_directory, s_file_reference *destination_directory)
{
	s_file_reference failure_directory;

	match_assert(THIS_FILE, 3038, source_directory);
	match_assert(THIS_FILE, 3039, destination_directory);

	file_reference_create_from_path(source_directory, k_data_mine_daemon_source_directory, true);
	file_reference_create_from_path(destination_directory, k_data_mine_daemon_destination_directory, true);
	file_reference_create_from_path(&failure_directory, k_data_mine_daemon_failure_directory, true);

	if (!file_exists(source_directory))
	{
		file_create_parent_directories_if_not_present(source_directory);
	}
	if (!file_exists(destination_directory))
	{
		file_create_parent_directories_if_not_present(destination_directory);
	}
	if (!file_exists(&failure_directory))
	{
		file_create_parent_directories_if_not_present(&failure_directory);
	}
}

static void data_mine_daemon_process_files(void *source_directory, long action, s_file_reference const *changed_file)
{
	s_file_reference const *directory = (s_file_reference const *)source_directory;
	s_find_file_data find_file_data = { 0 };
	s_file_reference current_file_reference;

	find_files_start(&find_file_data, 0, directory);
	while (find_files_next(&find_file_data, &current_file_reference, NULL))
	{
		char temp[256] = { 0 };

		file_reference_get_name(&current_file_reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), temp);
		if (strstr(temp, k_data_mine_file_type))
		{
			c_static_string<256> out_bcp_file_name;
			c_static_string<256> out_xml_file_name;
			s_file_reference out_bcp_file_reference;
			s_file_reference out_xml_file_reference;
			long file_index;
			char *file_index_string;

			out_xml_file_name.set(k_data_mine_daemon_destination_directory);
			out_bcp_file_name.set(k_data_mine_daemon_destination_directory);
			file_reference_get_name(&current_file_reference, FLAG(_name_filename_bit), temp);

			/* the name ends with the index of the file */
			file_index = 0;
			file_index_string = strrchr(temp, '_');
			if (file_index_string)
			{
				char buffer[128];

				csstrnzcpy(buffer, file_index_string + 1, sizeof(buffer));
				file_index = atoi(buffer);
			}
			data_mine_globals.record_index_high_word = file_index;

			out_xml_file_name.append_print("%s.xml", temp);
			out_bcp_file_name.append_print("%s.bcp", temp);
			file_reference_create_from_path(&out_xml_file_reference, out_xml_file_name.get_string(), false);
			file_reference_create_from_path(&out_bcp_file_reference, out_bcp_file_name.get_string(), false);
			data_mine_convert_data_file_to_bcp_xml(&current_file_reference, &out_bcp_file_reference, &out_xml_file_reference);
		}

		file_delete(&current_file_reference);
	}
	find_files_end(&find_file_data);
}

void data_mine_daemon(void)
{
	c_file_change_monitor *monitor = NULL;
	s_file_reference source_directory;
	s_file_reference destination_directory;

	data_mine_daemon_create_directories(&source_directory, &destination_directory);
	g_data_mine_daemon_running = true;
	data_mine_daemon_process_files(&source_directory, 0, NULL);

	file_change_monitor_initialize();
	monitor = file_change_monitor_new(&source_directory, false);
	if (monitor == (c_file_change_monitor *)NONE)
	{
		error(_error_silent, "failed to create file change handle!");
	}
	else
	{
		bool out_key_hit = false;

		printf("daemon ready to process data mine files:\nSOURCE: %s\nDEST  : %s\n", k_data_mine_daemon_source_directory, k_data_mine_daemon_destination_directory);
		while (!out_key_hit)
		{
			file_change_monitor_update(monitor, data_mine_daemon_process_files, &source_directory, true, &out_key_hit);
		}
	}
	file_change_monitor_dispose();
}

void write_data_mine_data_from_xml(char **argv)
{
	char const *data_file = NULL;
	char const *xml_file = NULL;

	match_assert(THIS_FILE, 3172, argv);

	xml_file = argv[0];
	data_file = argv[1];

	if (data_mine_load_xml_file(xml_file))
	{
		if (data_mine_flush_name(data_file))
		{
			printf("data mine data file written from xml");
		}
		else
		{
			error(_error_silent, "failed to create data mine data file");
		}
	}
	else
	{
		error(_error_silent, "failed to load records from xml file");
	}
}

#endif // TAG_BUILD

void fill_data_mine_record(s_data_mine_record *new_record, e_data_mine_event event, void *data)
{
	long current_record_data_size = 0;
	e_data_mine_data_type data_type_index = _data_type_position;
	unsigned long current_time = system_milliseconds();

	match_assert(THIS_FILE, 3207, new_record);
	match_assert(THIS_FILE, 3208, data);

	data_type_index = get_data_type_by_event(event);
	current_record_data_size = data_type_description_table[data_type_index].size;
	new_record->data_type_index = data_type_index;
	new_record->event_index = event;

	match_assert(THIS_FILE, 3216, sizeof(FILETIME) == sizeof(new_record->world_time));
	GetSystemTimeAsFileTime((FILETIME *)&new_record->world_time);
	new_record->session_time = current_time - data_mine_globals.session_time_start;
	new_record->game_time = current_time - data_mine_globals.game_time_start;
	new_record->data = data_mine_globals.next_record + k_record_size;

	new_record->active_squad_session_id = NONE;
	new_record->active_squad_session_timestamp = NONE;
	new_record->target_squad_session_id = NONE;
	new_record->target_squad_session_timestamp = NONE;
	new_record->group_session_id = NONE;
	new_record->group_session_timestamp = NONE;
	new_record->game_id = NONE;
#ifndef TAG_BUILD

	{
		c_network_session *current_session = NULL;

		if (network_life_cycle_in_squad_session(&current_session) && current_session)
		{
			s_transport_secure_identifier const *session_id = current_session->get_session_id();

			if (session_id)
			{
				match_assert(THIS_FILE, 3187, sizeof(*session_id)==sizeof(new_record->active_squad_session_id));
				csmemcpy(&new_record->active_squad_session_id, session_id, sizeof(*session_id));
				new_record->active_squad_session_timestamp = current_session->time_get();
			}
		}

		if (network_life_cycle_in_target_squad_session(&current_session) && current_session)
		{
			s_transport_secure_identifier const *session_id = current_session->get_session_id();

			if (session_id)
			{
				match_assert(THIS_FILE, 3203, sizeof(*session_id)==sizeof(new_record->active_squad_session_id));
				csmemcpy(&new_record->target_squad_session_id, session_id, sizeof(*session_id));
				new_record->target_squad_session_timestamp = current_session->time_get();
			}
		}
	}
#endif

	if (game_in_progress())
	{
		game_options const *options = game_options_get();

		new_record->game_id = options->game_instance;
	}

	csmemcpy(new_record->data, data, current_record_data_size);
	data_mine_globals.next_record = data_mine_globals.next_record + k_record_size + current_record_data_size;
	match_assert(THIS_FILE, 3289, data_mine_globals.next_record < data_mine_globals.data_end);
	data_mine_globals.record_count += 1;
}

void data_mine_open_debug_menu(void)
{
	if (game_in_progress() && game_is_campaign() && !cinematic_in_progress() && player_input_enabled() &&
		data_mine_tracking_event(_event_sp_debug_menu_prompt) && !debug_menu_get_active())
	{
		c_debug_menu *menu;

		debug_menu_open();
		menu = debug_menu_get_active_menu();
		if (menu && menu->get_num_items() > 0)
		{
			debug_menu_set_active_menu(menu->get_item(0)->get_child(), false);
		}
	}
}

void data_mine_set_user_experience_setting_and_close_debug_menu(char const *setting)
{
	if (game_in_progress() && game_is_campaign() && data_mine_tracking_event(_event_sp_debug_menu_prompt))
	{
		data_mine_set_user_experience_setting(setting);
		data_mine_insert_sp_player_status();
		debug_menu_close();
		data_mine_globals.last_sp_debug_menu_update_time = system_seconds();
	}
}

void verify_data_type_description_table(void)
{
	s_record_data_type_description const *current_data_type = NULL;

	match_assert(THIS_FILE, 3347, k_data_mining_data_index_count == k_number_of_data_types);

	for (long data_type_index = 0; data_type_index < k_number_of_data_types; data_type_index++)
	{
		long record_data_type_size = 0;
		s_record_data_type_member_description const *current_member = NULL;

		current_data_type = &data_type_description_table[data_type_index];

		for (long data_type_index2 = 0; data_type_index2 < k_number_of_data_types; data_type_index2++)
		{
			if (data_type_index == data_type_index2)
			{
				continue;
			}

			match_assert(THIS_FILE, 3367, strncmp( data_type_description_table[data_type_index].description, data_type_description_table[data_type_index2].description, k_data_mine_max_data_type_description_length) != 0);
		}

		match_assert(THIS_FILE, 3370, data_type_description_table[data_type_index].member_count < k_data_type_max_members);

		for (long member_index = 0; member_index < data_type_description_table[data_type_index].member_count; member_index++)
		{
			current_member = &current_data_type->members[member_index];
			record_data_type_size += current_member->size * current_member->count;
		}

		match_assert(THIS_FILE, 3381, record_data_type_size == current_data_type->size);
		match_assert(THIS_FILE, 3385, (current_data_type->size + k_record_size) < k_data_mine_record_data_bytes_reserve);
		match_assert(THIS_FILE, 3389, current_data_type->record_type_index == data_type_index);
	}
}

void verify_event_description_table(void)
{
	long event_index = 0;
	long event_index2 = 0;

	for (event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		match_assert(THIS_FILE, 3404, event_description_table[event_index].event_index == event_index);

		for (event_index2 = 0; event_index2 < k_data_mining_event_count; event_index2++)
		{
			if (event_index2 == event_index)
			{
				continue;
			}

			match_assert(THIS_FILE, 3416, strncmp( event_description_table[event_index].description, event_description_table[event_index2].description, k_data_mine_max_event_description_length) != 0);
		}
	}
}

void create_data_mining_upload_cache_directory(void)
{
	directory_create_or_delete_contents(k_data_mine_upload_cache_directory);
}

void create_data_mining_directory(void)
{
	s_file_reference data_mining_directory;

	if (file_reference_create_from_path(&data_mining_directory, k_data_mine_directory, true) && !file_exists(&data_mining_directory))
	{
		file_create_parent_directories_if_not_present(&data_mining_directory);
	}
}

void data_mine_initialize_game_time_start(void)
{
	data_mine_globals.game_time_start = system_milliseconds();
}

void data_mine_timed_flush(void)
{
	unsigned long current_time = system_milliseconds();

	if (current_time - data_mine_globals.last_flush_time >= k_data_mine_flush_interval_milliseconds)
	{
		data_mine_flush();
	}
}

void data_mine_run_update_procs(void)
{
	unsigned long current_time = system_seconds();

	if (current_time - data_mine_globals.last_sp_player_update_time >= g_sp_player_update_interval)
	{
		data_mine_insert_sp_player_status();
		data_mine_globals.last_sp_player_update_time = current_time;
	}

	if (current_time - data_mine_globals.last_sp_debug_menu_update_time >= g_sp_debug_menu_update_interval)
	{
		data_mine_open_debug_menu();
		data_mine_globals.last_sp_debug_menu_update_time = current_time;
	}
}

void data_mine_initialize_record_storage(void)
{
	csmemset(data_mine_globals.record_data, 0, sizeof(data_mine_globals.record_data));
	data_mine_globals.next_record = data_mine_globals.record_data;
	data_mine_globals.data_end = &data_mine_globals.record_data[sizeof(data_mine_globals.record_data) - 1];
	data_mine_globals.map_name[0] = '\0';
	data_mine_globals.record_count = 0;
}

void data_mine_get_archive_file_name(char *archive_file_name, long archive_file_name_size, long file_index)
{
	csnzprintf(archive_file_name, archive_file_name_size, "%s%s_%i.zip", DATA_MINE_ROOT "test\\data_mining\\", data_mine_globals.session_id, file_index);
}

void build_data_file_name(char *out, long out_size, long file_index)
{
	match_assert(THIS_FILE, 3527, out);

	csnzprintf(out, out_size, "%s%s_%i%s", k_data_mine_directory, data_mine_globals.session_id, file_index, k_data_mine_file_type);
}

void data_mine_upload_file_internal(char const *file_path)
{
	s_file_reference file;
	s_file_reference cache_file;
	c_static_string<256> cache_file_string;
	char temp_name[k_maximum_filename_length] = { 0 };

	match_assert(THIS_FILE, 3544, file_path);

	file_reference_create_from_path(&file, file_path, false);
	file_reference_get_name(&file, FLAG(_name_filename_bit), temp_name);
	cache_file_string.print("%s%s_%i", k_data_mine_upload_cache_directory, temp_name, data_mine_globals.upload_cache_file_index);
	file_reference_get_name(&file, FLAG(_name_extension_bit), temp_name);
	cache_file_string.append(".");
	cache_file_string.append(temp_name);
	file_reference_create_from_path(&cache_file, cache_file_string.get_string(), false);
	file_copy_to(&file, &cache_file, true);
	data_mine_globals.upload_cache_file_index++;
}

void build_data_mining_file_path(char const *file_name, char *file_path)
{
	csstrnzcpy(file_path, k_data_mine_directory, k_maximum_filename_length);
	csstrnzcat(file_path, file_name, k_maximum_filename_length);
}

void data_mine_purge_session_data_files(void)
{
	long first_file_index = data_mine_globals.first_file_index_to_upload;
	long end_file_index = data_mine_globals.next_file_index;

	for (long file_index = first_file_index; file_index < end_file_index; file_index++)
	{
		char current_data_file_name[k_maximum_filename_length];
		s_file_reference file;

		build_data_file_name(current_data_file_name, sizeof(current_data_file_name), file_index);
		file_reference_create_from_path(&file, current_data_file_name, false);

		if (file_exists(&file))
		{
			if (file_index == end_file_index - 1)
			{
				s_file_reference playback_file;

				file_reference_create_from_path(&playback_file, k_data_mine_default_playback_file_path, false);
				file_copy_to(&file, &playback_file, true);
			}

			file_delete(&file);
		}
	}
}

void add_data_mine_cache_files_to_zip(void *zf)
{
	s_file_reference directory = { 0 };

	match_assert(THIS_FILE, 3610, zf);

	if (file_reference_create_from_path(&directory, k_data_mine_upload_cache_directory, true))
	{
		s_find_file_data file_data = { 0 };
		s_file_reference current_file = { 0 };
		bool success = true;

		find_files_start(&file_data, 0, &directory);
		while (success && find_files_next(&file_data, &current_file, NULL))
		{
			char filename[k_maximum_filename_length] = { 0 };

			file_reference_get_filename(&current_file, filename);
			success = data_mine_add_file_to_zip(zf, &current_file);
			if (success)
			{
				file_delete(&current_file);
			}
		}
		find_files_end(&file_data);
	}
}

void add_stale_data_mining_files_to_zip(void *zf)
{
	s_file_reference directory = { 0 };

	match_assert(THIS_FILE, 3646, zf);

	if (file_reference_create_from_path(&directory, k_data_mine_directory, true))
	{
		s_find_file_data file_data = { 0 };
		s_file_reference current_file = { 0 };
		bool success = true;
		long added_file_count = 0;

		find_files_start(&file_data, 0, &directory);
		while (success && find_files_next(&file_data, &current_file, NULL))
		{
			char filename[k_maximum_filename_length];

			file_reference_get_filename(&current_file, filename);
			if (!strstr(filename, data_mine_globals.session_id) &&
				!strstr(filename, k_data_mine_default_playback_file) &&
				(strstr(filename, ".zip") || strstr(filename, k_data_mine_file_type)))
			{
				success = data_mine_add_file_to_zip(zf, &current_file);
				if (success)
				{
					added_file_count++;
					if (added_file_count > k_maximum_stale_data_mining_files)
					{
						success = false;
					}

					file_delete(&current_file);
				}
			}
		}
		find_files_end(&file_data);
	}
}

bool data_mine_add_file_to_zip(void *zf, s_file_reference *file)
{
	bool success = false;
	unsigned long const k_zip_write_buffer_size = 10240;
	zip_fileinfo zfi = { 0 };
	byte file_buffer[k_zip_write_buffer_size];
	unsigned long file_open_error = 0;
	unsigned long file_size = 0;
	char filename[k_maximum_filename_length];
	int zip_error = 0;

	match_assert(THIS_FILE, 3707, zf);
	match_assert(THIS_FILE, 3708, file);

	file_reference_get_filename(file, filename);
	success = file_open(file, FLAG(_permission_read_bit), &file_open_error);
	if (!success)
	{
		error(_error_silent, "failed to open file to write to zip");
		file_close(file);
		goto done;
	}

	zip_error = zipOpenNewFileInZip(zf, filename, &zfi, NULL, 0, NULL, 0, NULL, Z_DEFLATED, Z_BEST_COMPRESSION);
	if (zip_error != ZIP_OK)
	{
		error(_error_silent, "failed to open new zip file in archive for writing");
		file_close(file);
		goto done;
	}

	file_get_size(file, &file_size);
	while (file_size > 0)
	{
		unsigned long bytes_read = file_size >= k_zip_write_buffer_size ? k_zip_write_buffer_size : file_size;

		if (!file_read(file, bytes_read, true, file_buffer))
		{
			error(_error_silent, "failed to read from file");
			goto done;
		}

		zip_error = zipWriteInFileInZip(zf, file_buffer, bytes_read);
		if (zip_error != ZIP_OK)
		{
			error(_error_silent, "failed to write to zip file in archive");
			file_close(file);
			goto done;
		}
		else
		{
			file_size -= bytes_read;
		}
	}

	zip_error = zipCloseFileInZip(zf);
	if (zip_error != ZIP_OK)
	{
		error(_error_silent, "failed to close zip file in archive");
		file_close(file);
		goto done;
	}

	file_close(file);
	success = true;

done:
	return success;
}

long data_mine_archive(char const *archive_file_name)
{
	long added_file_count = 0;
	bool success = false;

	if (data_mine_has_data_files_to_upload_to_debug_server())
	{
		long first_data_file_index = data_mine_globals.first_file_index_to_upload;
		long end_file_index = data_mine_globals.next_file_index;
		zipFile zf = NULL;
		int zip_error = 0;

		zf = zipOpen(archive_file_name, 0);
		if (zf == NULL)
		{
			error(_error_silent, "failed to open zip archive for writing");
			goto done;
		}
		else
		{
			for (long file_index = first_data_file_index; file_index < end_file_index; file_index++)
			{
				char current_data_file_name[k_maximum_filename_length];
				s_file_reference file;

				build_data_file_name(current_data_file_name, sizeof(current_data_file_name), file_index);
				file_reference_create_from_path(&file, current_data_file_name, false);

				if (data_mine_add_file_to_zip(zf, &file))
				{
					added_file_count++;
				}
				else
				{
					goto done;
				}
			}
		}

		success = true;
		add_data_mine_cache_files_to_zip(zf);
		add_stale_data_mining_files_to_zip(zf);

done:
		zip_error = zipClose(zf, NULL);
		if (zip_error != ZIP_OK)
		{
			error(_error_silent, "filed to close zip archive");
		}
		else if (success)
		{
			data_mine_purge_session_data_files();
			data_mine_globals.first_file_index_to_upload = end_file_index;
		}
	}

	if (!success)
	{
		added_file_count = 0;
	}

	return added_file_count;
}

void data_mine_flush_and_upload_to_debug_server(void)
{
	if (data_mine_contains_records())
	{
		data_mine_flush();
	}

	if (data_mine_has_data_files_to_upload_to_debug_server())
	{
		char data_mine_archive_file_name[k_maximum_filename_length];
		long file_count = 0;

		data_mine_get_archive_file_name(data_mine_archive_file_name, sizeof(data_mine_archive_file_name), data_mine_globals.next_file_index);
		file_count = data_mine_archive(data_mine_archive_file_name);
		if (file_count <= 0)
		{
			error(_error_silent, "failed to archive data mine files");
		}
		else
		{
			data_mine_globals.data_file_upload_in_progress = true;
			data_mine_globals.data_file_upload_current = 0;
			data_mine_globals.data_file_upload_total = 100;
			data_mine_globals.first_file_index_to_upload = data_mine_globals.next_file_index;
#ifndef TAG_BUILD
			netdebug_upload_file(NULL, data_mine_archive_file_name, data_mine_data_file_update_callback, data_mine_data_file_upload_callback, (void *)data_mine_globals.next_file_index);
#endif
		}
	}
}

bool data_mine_write_data_file_header(s_file_reference *data_mine_file)
{
	bool success = false;

	match_assert(THIS_FILE, 3905, data_mine_file);

	success = file_write(data_mine_file, sizeof(data_mine_globals.record_count), &data_mine_globals.record_count);
	success = success && file_write(data_mine_file, sizeof(data_mine_globals.session_id), data_mine_globals.session_id);
	success = success && file_write(data_mine_file, sizeof(data_mine_globals.title), data_mine_globals.title);
	success = success && file_write(data_mine_file, sizeof(data_mine_globals.build), data_mine_globals.build);
	success = success && file_write(data_mine_file, sizeof(data_mine_globals.system), data_mine_globals.system);

	success = success && file_write(data_mine_file, sizeof(k_data_mining_event_count), &k_data_mining_event_count);
	for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		success = success && file_write(data_mine_file, sizeof(event_description_table[event_index].name), event_description_table[event_index].name);
	}

	success = success && file_write(data_mine_file, sizeof(k_data_mining_data_index_count), &k_data_mining_data_index_count);
	for (long data_type_index = 0; data_type_index < k_data_mining_data_index_count; data_type_index++)
	{
		success = success && file_write(data_mine_file, sizeof(data_type_description_table[data_type_index].description), data_type_description_table[data_type_index].description);
		success = success && file_write(data_mine_file, sizeof(data_type_description_table[data_type_index].size), &data_type_description_table[data_type_index].size);
	}

	return success;
}

long extract_build_number_from_build_string(char const *build_string)
{
	long build_number = 0;
	char build_buffer[128];
	char const *last_period = NULL;
	char const *underscore = NULL;

	match_assert(THIS_FILE, 3949, build_string);

	last_period = strrchr(build_string, '.');
	underscore = strchr(build_string, '_');

	if (last_period != NULL && underscore != NULL)
	{
		long length = underscore - (last_period + 1) + 1;

		if (length > 0)
		{
			csstrnzcpy(build_buffer, last_period + 1, length);
			build_number = atoi(build_buffer);
		}
	}

	return build_number;
}

bool data_mine_read_data_file_header(s_file_reference *data_mine_file_reference, s_data_mine_data_file_header *data_file_header)
{
	bool success = true;
	long event_table_size = 0;
	long data_type_table_size = 0;

	match_assert(THIS_FILE, 3978, data_mine_file_reference);
	match_assert(THIS_FILE, 3979, data_file_header);

	data_file_header->event_count = 0;
	data_file_header->data_type_count = 0;

	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->record_count), true, &data_file_header->record_count);
	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->session_id), true, data_file_header->session_id);
	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->title), true, data_file_header->title);
	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->build), true, data_file_header->build);
	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->system), true, data_file_header->system);

	success = success && file_read(data_mine_file_reference, sizeof(data_file_header->event_count), true, &data_file_header->event_count);
	event_table_size = data_file_header->event_count;

	if (event_table_size < k_data_mine_max_header_entries)
	{
		for (long event_index = 0; event_index < event_table_size; event_index++)
		{
			success = success && file_read(data_mine_file_reference, sizeof(data_file_header->event_table[event_index]), true, data_file_header->event_table[event_index]);
		}

		success = success && file_read(data_mine_file_reference, sizeof(data_file_header->data_type_count), true, &data_file_header->data_type_count);
		data_type_table_size = data_file_header->data_type_count;

		if (data_type_table_size < k_data_mine_max_header_entries)
		{
			for (long data_type_index = 0; data_type_index < data_type_table_size; data_type_index++)
			{
				success = success && file_read(data_mine_file_reference, sizeof(data_file_header->data_type_table[data_type_index]), true, data_file_header->data_type_table[data_type_index]);
				success = success && file_read(data_mine_file_reference, sizeof(data_file_header->data_type_size_table[data_type_index]), true, &data_file_header->data_type_size_table[data_type_index]);
			}

			if (success)
			{
				data_mine_globals.record_count = data_file_header->record_count;
				data_mine_globals.map_name[0] = '\0';
				csstrnzcpy(data_mine_globals.session_id, data_file_header->session_id, sizeof(data_mine_globals.session_id));
				csstrnzcpy(data_mine_globals.title, data_file_header->title, sizeof(data_mine_globals.title));
				csstrnzcpy(data_mine_globals.build, data_file_header->build, sizeof(data_mine_globals.build));
				csstrnzcpy(data_mine_globals.system, data_file_header->system, sizeof(data_mine_globals.system));
				data_mine_globals.build_number = extract_build_number_from_build_string(data_mine_globals.build);
			}
		}
		else
		{
			success = false;
		}
	}
	else
	{
		success = false;
	}

	return success;
}

bool data_mine_read_record_data_file(s_file_reference *data_mine_file_reference, s_data_mine_data_file_header *data_file_header, unsigned long record_index)
{
	bool success = false;

	match_assert(THIS_FILE, 4054, data_mine_file_reference);
	match_assert(THIS_FILE, 4055, data_file_header);

	success = file_read(data_mine_file_reference, k_record_size, false, data_mine_globals.next_record);
	if (!success)
	{
		error(_error_silent, "failed to read data mine record header %i, stopping data mine load\n", record_index);
	}
	else
	{
		s_data_mine_record *current_record = NULL;
		long current_record_data_size = 0;
		bool event_match = false;
		bool data_type_match = false;

		current_record = (s_data_mine_record *)data_mine_globals.next_record;
		current_record->data = data_mine_globals.next_record + k_record_size;

		if (IN_RANGE(current_record->data_type_index, 0, k_data_mining_data_index_count - 1) &&
			IN_RANGE(current_record->event_index, 0, k_data_mining_event_count - 1))
		{
			data_type_match = fixup_record_data_type_index(current_record, data_file_header->data_type_table, data_file_header->data_type_size_table, data_file_header->data_type_count);
			event_match = fixup_record_event_index(current_record, data_file_header->event_table, data_file_header->event_count);
		}
		else
		{
			error(_error_silent, "record data type/event indices look bad\n");
		}

		if (!event_match || !data_type_match)
		{
			error(_error_silent, "failed to match event or data type index, exiting\n");
			success = false;
		}
		else
		{
			e_data_mine_data_type data_type = get_data_type_by_event(current_record->event_index);

			if (data_type != current_record->data_type_index)
			{
				error(_error_silent, "bad event/data type pair, exiting\n");
				success = false;
			}
			else
			{
				current_record_data_size = data_type_description_table[current_record->data_type_index].size;
				success = file_read(data_mine_file_reference, current_record_data_size, true, current_record->data);
				if (!success)
				{
					error(_error_silent, "failed to read data mine record data %i, stopping data mine load\n", record_index);
				}
				else
				{
					match_assert(THIS_FILE, 4123, (data_mine_globals.next_record + k_record_size + current_record_data_size) < data_mine_globals.data_end);

					data_mine_globals.next_record += current_record_data_size + k_record_size;
				}
			}
		}
	}

	return success;
}

bool data_mine_flush_name(char const *name)
{
	s_file_reference data_mine_file;
	char data_mine_file_name[k_maximum_filename_length];
	unsigned long file_open_error;
	unsigned long data_mine_size = data_mine_globals.next_record - data_mine_globals.record_data;
	bool success = false;

	if (data_mine_contains_records())
	{
		if (!name)
		{
			build_data_file_name(data_mine_file_name, sizeof(data_mine_file_name), data_mine_globals.next_file_index);
		}
		else
		{
			build_data_mining_file_path(name, data_mine_file_name);
		}

		file_reference_create_from_path(&data_mine_file, data_mine_file_name, false);
		success = file_create(&data_mine_file) && file_open(&data_mine_file, FLAG(_permission_write_bit), &file_open_error);
		if (!success)
		{
			error(_error_silent, "failed to create and open data file to write to");
			goto done;
		}

		success = success && data_mine_write_data_file_header(&data_mine_file);
		if (!success)
		{
			error(_error_silent, "failed to write data file header");
			goto done;
		}

		success = success && file_write(&data_mine_file, data_mine_size, data_mine_globals.record_data);
		if (!success)
		{
			error(_error_silent, "failed to write data file data");
		}

done:
		file_close(&data_mine_file);

		if (success)
		{
			data_mine_globals.next_file_index++;
		}

		data_mine_initialize_record_storage();
	}

	return success;
}

bool data_mine_flush(void)
{
	data_mine_globals.last_flush_time = system_milliseconds();

	if (data_mine_globals.display_disk_writes)
	{
		console_printf("flushing data mine data to disk");
	}

	return data_mine_flush_name(NULL);
}

bool data_mine_load_data_file(s_file_reference *data_mine_file_reference)
{
	unsigned long file_open_error = 0;
	long record_index = 0;
	s_data_mine_data_file_header data_file_header = { 0 };
	bool need_to_close = false;
	bool success = false;

	match_assert(THIS_FILE, 4218, data_mine_file_reference);

	data_mine_globals.status = _data_mine_inactive;
	data_mine_initialize_record_storage();

	success = file_open(data_mine_file_reference, FLAG(_permission_read_bit), &file_open_error);
	if (!success)
	{
		error(_error_silent, "failed to open data file");
	}
	else
	{
		need_to_close = true;
	}

	success = success && data_mine_read_data_file_header(data_mine_file_reference, &data_file_header);
	if (!success)
	{
		error(_error_silent, "failed to read header of data mine data file");
	}

	if (success)
	{
		while (record_index < data_mine_globals.record_count)
		{
			success = data_mine_read_record_data_file(data_mine_file_reference, &data_file_header, record_index);
			if (!success)
			{
				error(_error_silent, "failed to read a data file record");
				goto done;
			}

			record_index++;
		}
	}

done:
	if (success)
	{
		data_mine_globals.status = _data_mine_records_loaded;
		data_mine_globals.record_count = record_index;
	}
	else
	{
		error(_error_silent, "data file failed to load\n");
		data_mine_initialize_record_storage();
	}

	if (need_to_close)
	{
		file_close(data_mine_file_reference);
	}

	return success;
}

bool get_event_index_by_command(char const *command, long *index)
{
	bool found = false;

	match_assert(THIS_FILE, 4286, command);
	match_assert(THIS_FILE, 4287, index);

	for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		if (strncmp_debug(command, event_description_table[event_index].command, k_data_mine_max_event_command_length) == 0)
		{
			found = true;
			*index = event_index;
			break;
		}
	}

	return found;
}

bool get_event_index_by_description(char const *command, long *index)
{
	bool found = false;

	match_assert(THIS_FILE, 4308, command);
	match_assert(THIS_FILE, 4309, index);

	for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		if (strncmp_debug(command, event_description_table[event_index].name, k_data_mine_max_event_name_length) == 0)
		{
			found = true;
			*index = event_index;
			break;
		}
	}

	return found;
}

void print_event_list(bool tracked_events, bool displayed_events, bool all_events)
{
	for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		bool print_event = all_events;

		if (!print_event)
		{
			if (tracked_events && data_mine_tracking_event((e_data_mine_event)event_index))
			{
				print_event = true;
			}

			if (displayed_events && data_mine_displaying_event((e_data_mine_event)event_index))
			{
				print_event = true;
			}
		}

		if (print_event)
		{
			console_printf("%s : %s", event_description_table[event_index].command, event_description_table[event_index].description);
		}
	}
}

e_data_mine_data_type get_data_type_by_event(e_data_mine_event event)
{
	return event_description_table[event].data_type_index;
}

bool fixup_record_event_index(
	s_data_mine_record *record,
	char event_table[][k_data_mine_max_event_name_length],
	long event_count)
{
	bool success = false;
	long max_event_count = MIN(event_count, k_data_mining_event_count);

	match_assert(THIS_FILE, 4368, record);
	match_assert(THIS_FILE, 4369, event_table);
	match_assert(THIS_FILE, 4370, event_count > 0);

	for (long event_index = 0; event_index < max_event_count; event_index++)
	{
		if (strncmp_debug(event_table[record->event_index], event_description_table[event_index].name, k_data_mine_max_event_name_length) == 0)
		{
			record->event_index = (e_data_mine_event)event_index;
			success = true;
			break;
		}
	}

	return success;
}

bool fixup_record_data_type_index(
	s_data_mine_record *record,
	char data_type_table[][k_data_mine_max_data_type_description_length],
	long *data_type_size_table,
	long data_type_count)
{
	bool success = false;
	long max_data_type_count = MIN(data_type_count, k_number_of_data_types);

	match_assert(THIS_FILE, 4397, record);
	match_assert(THIS_FILE, 4398, data_type_table);
	match_assert(THIS_FILE, 4399, data_type_size_table);
	match_assert(THIS_FILE, 4400, data_type_count > 0);

	for (long data_type_index = 0; data_type_index < max_data_type_count; data_type_index++)
	{
		if (strncmp_debug(data_type_table[record->data_type_index], data_type_description_table[data_type_index].description, k_data_mine_max_data_type_description_length) == 0
			&& data_type_size_table[record->data_type_index] == data_type_description_table[data_type_index].size)
		{
			record->data_type_index = (e_data_mine_data_type)data_type_index;
			success = true;
			break;
		}
	}

	return success;
}

void print_matching_event_commands(char const *command)
{
	bool found = false;

	match_assert(THIS_FILE, 4429, command);

	for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
	{
		if (strstr(event_description_table[event_index].command, command) == event_description_table[event_index].command)
		{
			console_printf("%s : %s", event_description_table[event_index].command, event_description_table[event_index].description);
			found = true;
		}
	}

	if (!found)
	{
		console_printf("%s does not match any event", command);
	}
}

bool data_mine_load_xml_file(char const *xml_file)
{
	s_file_reference data_mine_file_reference = { 0 };
	unsigned long file_open_error = 0;
	unsigned long file_position = 0;
	unsigned long record_index = 0;
	s_data_mine_record *current_record = NULL;
	long skipped_count = 0;
	bool data_mine_full = false;
	bool success = false;
	long current_record_data_size = 0;
	char tmp_file_path[k_maximum_filename_length];

	match_assert(THIS_FILE, 4464, xml_file);

	build_data_mining_file_path(xml_file, tmp_file_path);
	file_reference_create_from_path(&data_mine_file_reference, tmp_file_path, false);

	success = file_open(&data_mine_file_reference, FLAG(_permission_read_bit), &file_open_error);
	if (!success)
	{
		error(_error_silent, "failed to open xml file for reading");
	}

	if (success)
	{
		data_mine_initialize_record_storage();

		success = read_xml_file_header(&data_mine_file_reference, &file_position);
		if (!success)
		{
			error(_error_silent, "failed to read xml file header");
		}

		current_record = (s_data_mine_record *)data_mine_globals.next_record;
		current_record->data = data_mine_globals.next_record + k_record_size;

		while (success && !data_mine_full && record_index < data_mine_globals.record_count)
		{
			e_xml_record_parse_result parse_result = read_xml_record_header(&data_mine_file_reference, &file_position, current_record, record_index);

			if (parse_result == _xml_record_parse_succeeded)
			{
				success = read_xml_record_data_header(&data_mine_file_reference, &file_position);
				if (!success)
				{
					error(_error_silent, "failed to read xml record data header");
				}

				success = success && read_xml_record_data(&data_mine_file_reference, &file_position, current_record);
				if (!success)
				{
					error(_error_silent, "xml data read failed");
				}

				success = success && read_xml_record_data_footer(&data_mine_file_reference, &file_position);
				if (!success)
				{
					error(_error_silent, "failed to read xml data footer");
				}

				success = success && read_xml_record_footer(&data_mine_file_reference, &file_position);
				if (!success)
				{
					error(_error_silent, "failed to read xml footer");
				}

				if (success)
				{
					current_record_data_size = data_type_description_table[current_record->data_type_index].size;

					data_mine_full = (data_mine_globals.next_record + k_record_size + current_record_data_size) > data_mine_globals.data_end;
					if (data_mine_full)
					{
						error(_error_silent, "data mine is full, stopping to parse xml at record %u", record_index);
						data_mine_globals.record_count = record_index;
					}
					else
					{
						data_mine_globals.next_record = data_mine_globals.next_record + k_record_size + current_record_data_size;
						current_record = (s_data_mine_record *)data_mine_globals.next_record;
						current_record->data = data_mine_globals.next_record + k_record_size;
					}
				}
				else
				{
					error(_error_silent, "failed to parse xml record %u", record_index);
				}
			}
			else if (parse_result == _xml_record_parse_skipped)
			{
				error(_error_silent, "skipping record %u", record_index);
				skip_to_xml_record_footer(&data_mine_file_reference, &file_position);
				skipped_count++;
			}
			else
			{
				success = false;
			}

			record_index++;
		}

		if (success)
		{
			if (!data_mine_full)
			{
				success = read_xml_file_footer(&data_mine_file_reference, &file_position);
				if (!success)
				{
					error(_error_silent, "failed to read xml file footer");
				}
			}

			data_mine_globals.record_count -= skipped_count;
		}

		file_close(&data_mine_file_reference);
	}

	return success;
}

long get_non_gamma_data_mine_record_count(void)
{
	long record_count = data_mine_globals.record_count;
	s_data_mine_record *current_record = (s_data_mine_record *)data_mine_globals.record_data;
	long current_record_data_size = data_type_description_table[current_record->data_type_index].size;
	long record_index = 0;
	long non_gamma_record_count = 0;

	while (record_index < record_count)
	{
		if (current_record->event_index != _event_network_event_gamma)
		{
			non_gamma_record_count++;
		}

		match_assert(THIS_FILE, 4601, ((byte *)current_record + k_record_size + current_record_data_size) < data_mine_globals.data_end);
		current_record = (s_data_mine_record *)((byte *)current_record + k_record_size + current_record_data_size);
		current_record_data_size = data_type_description_table[current_record->data_type_index].size;
		record_index++;
	}

	return non_gamma_record_count;
}

bool data_mine_write_records_bcp_xml(s_file_reference *out_bcp_file_reference, s_file_reference *out_xml_file_reference)
{
#ifndef TAG_BUILD
	unsigned long file_open_error;
#endif
	bool success = false;
#ifndef TAG_BUILD
	unsigned long record_count;
#endif

	match_assert(THIS_FILE, 4616, out_bcp_file_reference);
	match_assert(THIS_FILE, 4617, out_xml_file_reference);

	if (file_exists(out_bcp_file_reference))
	{
		error(_error_silent, "destination data mine bcp file already exists");
	}
	else if (file_exists(out_xml_file_reference))
	{
		error(_error_silent, "destination data mine xml file already exists");
	}
	else if (data_mine_globals.status == _data_mine_records_loaded)
	{
#ifdef TAG_BUILD
		unsigned long record_count = data_mine_globals.record_count;
		unsigned long record_index = 0;
		s_data_mine_record *current_record = NULL;
		unsigned long file_open_error = 0;
#else
		record_count = data_mine_globals.record_count;
		unsigned long record_index = 0;
		s_data_mine_record *current_record = NULL;
		file_open_error = 0;
#endif
		long current_record_data_size = 0;

		success = file_create(out_bcp_file_reference);
		if (!success)
		{
			error(_error_silent, "failed to create destination bcp file");
		}

		success = success && file_create(out_xml_file_reference);
		if (!success)
		{
			error(_error_silent, "failed to create destination xml file");
		}

		success = success && file_open(out_bcp_file_reference, FLAG(_permission_write_bit), &file_open_error);
		if (!success)
		{
			error(_error_silent, "cannot open the destination bcp file for writing record data");
		}

		success = success && file_open(out_xml_file_reference, FLAG(_permission_write_bit), &file_open_error);
		if (!success)
		{
			error(_error_silent, "cannot open the destination xml file for writing record data");
		}

		if (success)
		{
			c_static_string<4096> bcp_buffer;
			long non_gamma_record_count = get_non_gamma_data_mine_record_count();

			current_record = (s_data_mine_record *)data_mine_globals.record_data;
			current_record_data_size = data_type_description_table[current_record->data_type_index].size;

			/* The network events go to the bcp file, so the header of the xml file must not count them. */
			data_mine_globals.record_count = non_gamma_record_count;
			success = write_xml_file_header(out_xml_file_reference);
			data_mine_globals.record_count = record_count;

			while (success && record_index < record_count)
			{
				if (current_record->event_index == _event_network_event_gamma)
				{
					for (long character_index = 0;
						character_index < NUMBEROF(((s_network_event_gamma *)current_record->data)->text);
						character_index++)
					{
						if (((s_network_event_gamma *)current_record->data)->text[character_index] == '\'')
						{
							((s_network_event_gamma *)current_record->data)->text[character_index] = '`';
						}
					}

					bcp_buffer.print(
						"1@%s@%I64d@%d@%I64d@%d@%I64d@%d@%I64d@%s@%d@%s@%s@01/1/2004 11:11@%s@%s@%I64d@%d@%d@%d@%d@%s\r\n",
						data_mine_globals.session_id,
						current_record->active_squad_session_id,
						current_record->active_squad_session_timestamp,
						current_record->target_squad_session_id,
						current_record->target_squad_session_timestamp,
						current_record->group_session_id,
						current_record->group_session_timestamp,
						current_record->game_id,
						data_mine_globals.build,
						data_mine_globals.build_number,
						data_mine_globals.system,
						data_mine_globals.title,
						event_description_table[current_record->event_index].name,
						data_type_description_table[current_record->data_type_index].description,
						current_record->world_time,
						current_record->session_time,
						current_record->game_time,
						(data_mine_globals.record_index_high_word << 16) | record_index,
						((s_network_event_gamma *)current_record->data)->event_level,
						((s_network_event_gamma *)current_record->data)->text);
					success = success && file_write(out_bcp_file_reference, bcp_buffer.length(), bcp_buffer.get_string());
				}
				else
				{
					success = success && write_xml_record_header(out_xml_file_reference, current_record, record_index);
					success = success && write_xml_record_data(out_xml_file_reference, current_record);
					success = success && write_xml_record_footer(out_xml_file_reference);
				}

				if (success)
				{
					match_assert(THIS_FILE, 4716, ((byte *)current_record + k_record_size + current_record_data_size) < data_mine_globals.data_end);
					current_record = (s_data_mine_record *)((byte *)current_record + k_record_size + current_record_data_size);
					current_record_data_size = data_type_description_table[current_record->data_type_index].size;
					record_index++;
				}
				else
				{
					error(_error_silent, "failed writing records at record index %u", record_index);
				}
			}

			success = success && write_xml_file_footer(out_xml_file_reference);
			if (!success)
			{
				error(_error_silent, "failed to write xml header end");
			}
		}

		file_close(out_bcp_file_reference);
		file_close(out_xml_file_reference);
	}

	return success;
}

bool data_mine_write_records_xml(s_file_reference *out_file_reference)
{
	unsigned long record_count = data_mine_globals.record_count;
	unsigned long record_index = 0;
	s_data_mine_record *current_record = NULL;
	unsigned long file_open_error = 0;
	bool success = false;
	long current_record_data_size = 0;

	match_assert(THIS_FILE, 4751, data_mine_globals.status == _data_mine_records_loaded);
	match_assert(THIS_FILE, 4752, out_file_reference);

	if (file_exists(out_file_reference))
	{
		error(_error_silent, "destination data mine xml file already exists");
	}
	else if (data_mine_globals.status == _data_mine_records_loaded)
	{
		success = file_create(out_file_reference);
		if (!success)
		{
			error(_error_silent, "failed to create destination xml file");
		}

		success = success && file_open(out_file_reference, FLAG(_permission_write_bit), &file_open_error);
		if (!success)
		{
			error(_error_silent, "cannot open the destination xml file for writing record data");
		}

		if (success)
		{
			current_record = (s_data_mine_record *)data_mine_globals.record_data;
			current_record_data_size = data_type_description_table[current_record->data_type_index].size;

			success = write_xml_file_header(out_file_reference);
			if (!success)
			{
				error(_error_silent, "failed to write xml header start");
			}
			else
			{
				while (success && record_index < record_count)
				{
					success = success && write_xml_record_header(out_file_reference, current_record, record_index);
					success = success && write_xml_record_data(out_file_reference, current_record);
					success = success && write_xml_record_footer(out_file_reference);

					if (success)
					{
						match_assert(THIS_FILE, 4794, ((byte *)current_record + k_record_size + current_record_data_size) < data_mine_globals.data_end);
						current_record = (s_data_mine_record *)((byte *)current_record + k_record_size + current_record_data_size);
						current_record_data_size = data_type_description_table[current_record->data_type_index].size;
						record_index++;
					}
					else
					{
						error(_error_silent, "failed writing records at record index %u", record_index);
					}
				}

				success = success && write_xml_file_footer(out_file_reference);
				if (!success)
				{
					error(_error_silent, "failed to write xml header end");
				}
			}
		}

		file_close(out_file_reference);
	}

	return success;
}

#ifndef TAG_BUILD
static void data_mine_data_file_update_callback(long current_count, long total_count)
{
	data_mine_globals.data_file_upload_current = current_count;
	data_mine_globals.data_file_upload_total = total_count;
}

static void data_mine_data_file_upload_callback(void *index)
{
	long data_file_index = 0;
	char file_name[k_maximum_filename_length];

	match_assert(THIS_FILE, 4847, index);
	match_assert(THIS_FILE, 4848, data_mine_globals.data_file_upload_in_progress);

	data_file_index = (long)index;
	data_mine_get_archive_file_name(file_name, sizeof(file_name), data_file_index);

	if (g_data_mine_delete_uploaded_zip_files)
	{
		s_file_reference file;

		file_reference_create_from_path(&file, file_name, false);
		file_delete(&file);
	}

	error(_error_delayed, "data mine uploaded %s to debug server", file_name);
	data_mine_globals.data_file_upload_in_progress = false;
	data_mine_globals.data_file_uploaded = true;
}
#endif

bool write_xml_file_header(s_file_reference *out_file)
{
	bool success = true;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 4876, out_file);

	csnzprintf(buffer, sizeof(buffer), "<?xml version=\"1.0\" encoding=\"utf-8\" ?>");
	success = success && file_write(out_file, strlen(buffer), buffer);

	csnzprintf(buffer, sizeof(buffer), "<%s record_count=\"%i\" session_id=\"%s\">",
		k_data_mine_xml_file_header, data_mine_globals.record_count, data_mine_globals.session_id);
	success = success && file_write(out_file, strlen(buffer), buffer);

	return success;
}

bool write_xml_file_footer(s_file_reference *out_file)
{
	bool success = true;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 4904, out_file);

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_file_header);
	success = success && file_write(out_file, strlen(buffer), buffer);

	return success;
}

bool read_xml_file_header(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	char xml_line[k_data_mine_xml_line_count];
	char value_buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 4924, in_file);
	match_assert(THIS_FILE, 4925, file_position);

	success = read_xml_tag_and_advance_file_position(in_file, file_position, "<?xml version=\"1.0\" encoding=\"utf-8\" ?>");
	success = success && read_xml_line_from_file(in_file, file_position, xml_line);

	if (success && get_value_from_xml_line(xml_line, "record_count", value_buffer))
	{
		sscanf_s(value_buffer, "%i", &data_mine_globals.record_count);
	}

	if (success && get_value_from_xml_line(xml_line, "session_id", value_buffer))
	{
		sscanf_s(value_buffer, "%s", data_mine_globals.session_id);
	}

	return success;
}

bool read_xml_file_footer(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 4949, in_file);
	match_assert(THIS_FILE, 4950, file_position);

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_file_header);
	success = read_xml_tag_and_advance_file_position(in_file, file_position, buffer);

	return success;
}

bool write_xml_record_header(s_file_reference *out_file, s_data_mine_record *record, unsigned long record_id)
{
	char buffer[k_data_mine_xml_line_count];
	bool success = false;

	match_assert(THIS_FILE, 4970, out_file);
	match_assert(THIS_FILE, 4971, record);

	csnzprintf(buffer, sizeof(buffer), "<%s %s=\"%u\">", k_data_mine_xml_record, k_data_mine_xml_record_id, record_id);
	success = file_write(out_file, strlen(buffer), buffer);

	csnzprintf(buffer, sizeof(buffer),
		"<%s %s=\"%I64u\" %s=\"%u\" %s=\"%u\" %s=\"%s\" %s=\"%s\" %s=\"%i\" %s=\"%I64u\" %s=\"%u\" %s=\"%I64u\" %s=\"%u\" %s=\"%I64u\" %s=\"%u\" %s=\"%I64u\"/>",
		k_data_mine_xml_record_header,
		k_data_mine_xml_record_header_world_time, record->world_time,
		k_data_mine_xml_record_header_session_time, record->session_time,
		k_data_mine_xml_record_header_game_time, record->game_time,
		k_data_mine_xml_record_header_event_description, event_description_table[record->event_index].name,
		k_data_mine_xml_record_header_data_description, data_type_description_table[record->data_type_index].description,
		k_data_mine_xml_record_header_member_count, data_type_description_table[record->data_type_index].member_count,
		k_data_mine_xml_record_header_active_squad_session_id, record->active_squad_session_id,
		k_data_mine_xml_record_header_active_squad_session_timestamp, record->active_squad_session_timestamp,
		k_data_mine_xml_record_header_target_squad_session_id, record->target_squad_session_id,
		k_data_mine_xml_record_header_target_squad_session_timestamp, record->target_squad_session_timestamp,
		k_data_mine_xml_record_header_group_session_id, record->group_session_id,
		k_data_mine_xml_record_header_group_session_timestamp, record->group_session_timestamp,
		k_data_mine_xml_record_header_game_id, record->game_id);
	success = success && file_write(out_file, strlen(buffer), buffer);

	return success;
}

bool write_xml_record_data(s_file_reference *out_file, s_data_mine_record *record)
{
	char buffer[k_data_mine_xml_line_count];
	bool success = true;
	s_record_data_type_description const *current_data_type = NULL;

	match_assert(THIS_FILE, 5028, out_file);
	match_assert(THIS_FILE, 5029, record);

	csnzprintf(buffer, sizeof(buffer), "<%s>", k_data_mine_xml_record_data);
	success = success && file_write(out_file, strlen(buffer), buffer);

	if (record->data_type_index < k_number_of_data_types)
	{
		long data_type_member_count = 0;
		long data_type_member_index = 0;
		s_record_data_type_member_description const *current_member = NULL;
		void *current_data = NULL;

		current_data_type = &data_type_description_table[record->data_type_index];
		data_type_member_count = current_data_type->member_count;
		current_data = record->data;

		for (data_type_member_index = 0; data_type_member_index < data_type_member_count; data_type_member_index++)
		{
			current_member = &current_data_type->members[data_type_member_index];
			success = success && write_xml_member_data(out_file, (s_record_data_type_member_description *)current_member, current_data);
			current_data = offset_pointer(current_data, current_member->size * current_member->count);
		}
	}

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_record_data);
	success = success && file_write(out_file, strlen(buffer), buffer);

	return success;
}

bool write_xml_member_data(s_file_reference *out_file, s_record_data_type_member_description *member, void *data)
{
	bool success = false;
	char out_buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5081, out_file);
	match_assert(THIS_FILE, 5082, member);
	match_assert(THIS_FILE, 5083, data);

	switch (member->type)
	{
		case _member_real:
			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%f\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, *(real *)data);
			break;
		case _member_long:
			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%i\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, *(long *)data);
			break;
		case _member_dword:
			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%u\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, *(unsigned long *)data);
			break;
		case _member_qword:
			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%I64u\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, *(unsigned __int64 *)data);
			break;
		case _member_bool:
		{
			long value = *(bool *)data;

			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%i\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, value);
			break;
		}
		case _member_char:
		{
			char temp_data_buffer[k_data_mine_xml_line_count];
			long string_length = 0;
			long string_index;

			csstrnzcpy(temp_data_buffer, (char const *)data, sizeof(temp_data_buffer));
			string_length = strlen(temp_data_buffer);
			for (string_index = 0; string_index < string_length; string_index++)
			{
				if (temp_data_buffer[string_index] == '<')
				{
					temp_data_buffer[string_index] = '(';
				}
				else if (temp_data_buffer[string_index] == '>')
				{
					temp_data_buffer[string_index] = ')';
				}
			}

			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%s\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, temp_data_buffer);
			break;
		}
		case _member_byte:
		{
			unsigned long value = *(byte *)data;

			csnzprintf(out_buffer, sizeof(out_buffer), "<%s member_type=\"%s\" name=\"%s\" value=\"%u\"/>",
				k_data_mine_xml_record_data_member, member->type_name, member->name, value);
			break;
		}
		default:
			match_assert(THIS_FILE, 5189, !"bad member type");
			break;
	}

	success = file_write(out_file, strlen(out_buffer), out_buffer);

	return success;
}

bool write_xml_record_footer(s_file_reference *out_file)
{
	char buffer[k_data_mine_xml_line_count];
	bool success = false;

	match_assert(THIS_FILE, 5204, out_file);

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_record);
	success = file_write(out_file, strlen(buffer), buffer);

	return success;
}

e_xml_record_parse_result read_xml_record_header(s_file_reference *in_file, unsigned long *file_position, s_data_mine_record *record, unsigned long record_index)
{
	e_xml_record_parse_result result = _xml_record_parse_failed;
	bool success = false;
	char xml_line[k_data_mine_xml_line_count];
	char value_buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5228, in_file);
	match_assert(THIS_FILE, 5229, record);
	match_assert(THIS_FILE, 5230, file_position);

	success = read_xml_line_from_file(in_file, file_position, xml_line);
	if (!success)
	{
		error(_error_silent, "failed to read xml line from file");
	}

	success = success && get_value_from_xml_line(xml_line, k_data_mine_xml_record_id, value_buffer);
	if (!success)
	{
		error(_error_silent, "failed to get value from xml line");
	}

	if (success)
	{
		unsigned long tmp_record_index = 0;
		char data_description[k_data_mine_max_data_type_description_length];
		char event_description[k_data_mine_max_event_name_length];
		long record_member_count = 0;

		sscanf_s(value_buffer, "%u", &tmp_record_index);
		if (tmp_record_index != record_index)
		{
			error(_error_silent, "record index mismatch!");
		}
		else
		{
			success = read_xml_line_from_file(in_file, file_position, xml_line);
			if (!success)
			{
				error(_error_silent, "failed to read xml record header");
			}
			else
			{
				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_world_time, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%I64u", &record->world_time);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_session_time, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%u", &record->session_time);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_game_time, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%u", &record->game_time);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_event_description, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%s", event_description, sizeof(event_description));
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_data_description, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%s", data_description, sizeof(data_description));
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_member_count, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%i", &record_member_count);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_active_squad_session_id, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%I64u", &record->active_squad_session_id);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_active_squad_session_timestamp, value_buffer)) == true)
				{
					/* sic: this goes to the target squad's, active_squad_session_timestamp is left alone */
					sscanf_s(value_buffer, "%u", &record->target_squad_session_timestamp);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_target_squad_session_id, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%I64u", &record->target_squad_session_id);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_target_squad_session_timestamp, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%u", &record->target_squad_session_timestamp);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_group_session_id, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%I64u", &record->group_session_id);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_group_session_timestamp, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%u", &record->group_session_timestamp);
				}

				if (success && (success = get_value_from_xml_line(xml_line, k_data_mine_xml_record_header_game_id, value_buffer)) == true)
				{
					sscanf_s(value_buffer, "%I64u", &record->game_id);
				}

				if (!success)
				{
					error(_error_silent, "failed to parse xml record %i", record_index);
				}
				else
				{
					bool event_found = false;
					bool data_found = false;

					result = _xml_record_parse_skipped;

					for (long event_index = 0; event_index < k_data_mining_event_count; event_index++)
					{
						if (strncmp_debug(event_description, event_description_table[event_index].name, sizeof(event_description)) == 0)
						{
							record->event_index = (e_data_mine_event)event_index;
							event_found = true;
							break;
						}
					}

					if (event_found)
					{
						for (long data_type_index = 0; data_type_index < k_data_mining_data_index_count; data_type_index++)
						{
							if (strncmp_debug(data_description, data_type_description_table[data_type_index].description, sizeof(data_description)) == 0)
							{
								record->data_type_index = (e_data_mine_data_type)data_type_index;
								data_found = true;
								break;
							}
						}
					}

					if (data_found && event_found)
					{
						e_data_mine_data_type data_type = get_data_type_by_event(record->event_index);

						if (data_type == record->data_type_index &&
							data_type_description_table[record->data_type_index].member_count == record_member_count)
						{
							result = _xml_record_parse_succeeded;
						}
					}
				}
			}
		}
	}

	return result;
}

bool skip_to_xml_record_footer(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	bool done = false;
	char buffer[k_data_mine_xml_line_count];
	char xml_line[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5400, in_file);
	match_assert(THIS_FILE, 5401, file_position);

	while (!done)
	{
		success = read_xml_line_from_file(in_file, file_position, xml_line);
		if (success)
		{
			csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_record);
			if (strstr(xml_line, buffer))
			{
				done = true;
			}
		}
		else
		{
			error(_error_silent, "failed to read xml line from file");
			done = true;
		}
	}

	return success;
}

bool read_xml_record_footer(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5438, in_file);
	match_assert(THIS_FILE, 5439, file_position);

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_record);
	success = read_xml_tag_and_advance_file_position(in_file, file_position, buffer);

	return success;
}

bool read_xml_record_data_header(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5460, in_file);
	match_assert(THIS_FILE, 5461, file_position);

	csnzprintf(buffer, sizeof(buffer), "<%s>", k_data_mine_xml_record_data);
	success = read_xml_tag_and_advance_file_position(in_file, file_position, buffer);

	return success;
}

bool read_xml_record_data(s_file_reference *in_file, unsigned long *file_position, s_data_mine_record *record)
{
	bool success = true;
	long data_type_member_count = 0;
	long member_index = 0;
	void *current_data = NULL;
	s_record_data_type_member_description *current_member = NULL;
	s_record_data_type_description const *current_data_type = NULL;

	match_assert(THIS_FILE, 5489, in_file);
	match_assert(THIS_FILE, 5490, file_position);
	match_assert(THIS_FILE, 5491, record);
	match_assert(THIS_FILE, 5492, record->data);

	current_data_type = &data_type_description_table[record->data_type_index];
	data_type_member_count = current_data_type->member_count;
	current_data = record->data;

	for (member_index = 0; member_index < data_type_member_count; member_index++)
	{
		current_member = (s_record_data_type_member_description *)&current_data_type->members[member_index];
		success = success && read_xml_member_data(in_file, file_position, current_member, current_data);
		current_data = offset_pointer(current_data, current_member->size * current_member->count);
	}

	return success;
}

bool read_xml_member_data(s_file_reference *in_file, unsigned long *file_position, s_record_data_type_member_description *member, void *data)
{
#ifdef TAG_BUILD
	bool success = false;

	/* the tools of 2007 do not read the members any more */
	return success;
#else
	bool success = false;
	char xml_line[k_data_mine_xml_line_count];
	char value_text[k_data_mine_xml_line_count];
	char format[16];

	match_assert(THIS_FILE, 5534, in_file);
	match_assert(THIS_FILE, 5535, file_position);
	match_assert(THIS_FILE, 5536, member);
	match_assert(THIS_FILE, 5537, data);

	/* an original bug: _member_qword is missing, so a matchmaking result that was written as XML cannot be read back */
	switch (member->type)
	{
	case _member_real:
		csstrnzcpy(format, "%f", sizeof(format));
		break;
	case _member_long:
		csstrnzcpy(format, "%i", sizeof(format));
		break;
	case _member_dword:
		csstrnzcpy(format, "%u", sizeof(format));
		break;
	case _member_bool:
		csstrnzcpy(format, "%i", sizeof(format));
		break;
	case _member_char:
		csstrnzcpy(format, "%s", sizeof(format));
		break;
	case _member_byte:
		csstrnzcpy(format, "%u", sizeof(format));
		break;
	default:
		match_assert(THIS_FILE, 5560, !"bad member type!");
		break;
	}

	success = read_xml_line_from_file(in_file, file_position, xml_line);
	success = success && get_member_type_from_xml_line(xml_line, value_text);

	if (success && strcmp(member->type_name, value_text) != 0)
	{
		console_printf("member_type mismatch! Looks like an out of date XMl file?");
		success = false;
	}

	if (success && (success = get_value_by_name_from_xml_line(xml_line, member->name, value_text)) == true)
	{
		if (member->type == _member_bool)
		{
			long tmp_bool_holder = 0;

			sscanf_s(value_text, format, &tmp_bool_holder);
			match_assert(THIS_FILE, 5585, tmp_bool_holder == 0 || tmp_bool_holder == 1);

			if (tmp_bool_holder)
			{
				*(bool *)data = true;
			}
			else
			{
				*(bool *)data = false;
			}
		}
		else if (member->type == _member_byte)
		{
			unsigned long tmp_byte_holder = 0;

			sscanf_s(value_text, format, &tmp_byte_holder);
			*(byte *)data = (byte)tmp_byte_holder;
		}
		else
		{
			sscanf_s(value_text, format, data);
		}
	}

	return success;
#endif
}

bool read_xml_record_data_footer(s_file_reference *in_file, unsigned long *file_position)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5624, in_file);
	match_assert(THIS_FILE, 5625, file_position);

	csnzprintf(buffer, sizeof(buffer), "</%s>", k_data_mine_xml_record_data);
	success = read_xml_tag_and_advance_file_position(in_file, file_position, buffer);

	return success;
}

bool read_xml_line_from_file(s_file_reference *in_file, unsigned long *in_file_position, char *out_buffer)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];
	unsigned long current_position = 0;
	char *start_position = NULL;
	char *end_position = NULL;
	unsigned long characters_to_copy = 0;
	unsigned long file_length = 0;
	unsigned long size_to_read = 0;

	match_assert(THIS_FILE, 5654, in_file);
	match_assert(THIS_FILE, 5655, in_file_position);
	match_assert(THIS_FILE, 5656, out_buffer);

	current_position = *in_file_position;
	file_length = file_get_eof(in_file);
	if (file_length - current_position > k_data_mine_xml_line_count)
	{
		size_to_read = k_data_mine_xml_line_count;
	}
	else
	{
		size_to_read = file_length - current_position;
	}

	success = file_read_from_position(in_file, current_position, size_to_read, true, buffer);
	if (success)
	{
		start_position = strstr(buffer, "<");
		end_position = strstr(buffer, ">");

		if (start_position && end_position && end_position - start_position > 0)
		{
			end_position = end_position + strlen(">") + 1;
			characters_to_copy = end_position - start_position;
			match_assert(THIS_FILE, 5683, characters_to_copy <= k_data_mine_xml_line_count);
			csstrnzcpy(out_buffer, start_position, characters_to_copy);
			*in_file_position += characters_to_copy - 1;
		}
		else
		{
			success = false;
		}
	}

	return success;
}

bool get_member_type_from_xml_line(char const *xml_line, char *out_buffer)
{
	bool success = false;
	char *start_of_value = NULL;
	char const *end_of_value = NULL;

	match_assert(THIS_FILE, 5709, xml_line);
	match_assert(THIS_FILE, 5710, out_buffer);

	start_of_value = (char *)strstr(xml_line, "member_type=\"");

	if (start_of_value)
	{
		start_of_value += strlen("member_type=\"");
		end_of_value = strstr(start_of_value, "\"");

		if (end_of_value)
		{
			long character_to_copy = end_of_value - start_of_value + 1;

			match_assert(THIS_FILE, 5723, character_to_copy > 0);

			if (character_to_copy > 0)
			{
				csstrnzcpy(out_buffer, start_of_value, character_to_copy);
				success = true;
			}
		}
	}

	return success;
}

bool get_value_by_name_from_xml_line(char const *xml_line, char const *keyword, char *out_buffer)
{
	bool success = false;
	char const *start_of_value = NULL;
	char const *end_of_value = NULL;
	char keyword_buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5747, xml_line);
	match_assert(THIS_FILE, 5748, keyword);
	match_assert(THIS_FILE, 5749, out_buffer);

	csnzprintf(keyword_buffer, sizeof(keyword_buffer), "name=\"%s\" value=\"", keyword);
	start_of_value = strstr(xml_line, keyword_buffer);

	if (start_of_value)
	{
		start_of_value += strlen(keyword_buffer);
		end_of_value = strstr(start_of_value, "\"");

		if (end_of_value)
		{
			long character_to_copy = end_of_value - start_of_value + 1;

			match_assert(THIS_FILE, 5770, character_to_copy > 0);

			if (character_to_copy > 0)
			{
				csstrnzcpy(out_buffer, start_of_value, character_to_copy);
				success = true;
			}
		}
	}

	return success;
}

bool get_value_from_xml_line(char const *xml_line, char const *keyword, char *out_buffer)
{
	bool success = false;
	char const *start_of_value = NULL;
	char const *end_of_value = NULL;
	char keyword_buffer[k_data_mine_xml_line_count];

	match_assert(THIS_FILE, 5791, xml_line);
	match_assert(THIS_FILE, 5792, keyword);
	match_assert(THIS_FILE, 5793, out_buffer);

	csnzprintf(keyword_buffer, sizeof(keyword_buffer), "%s=\"", keyword);
	start_of_value = strstr(xml_line, keyword_buffer);

	if (start_of_value)
	{
		start_of_value += strlen(keyword_buffer);
		end_of_value = strstr(start_of_value, "\"");

		if (end_of_value)
		{
			long character_to_copy = end_of_value - start_of_value + 1;

			match_assert(THIS_FILE, 5814, character_to_copy > 0);

			if (character_to_copy > 0)
			{
				csstrnzcpy(out_buffer, start_of_value, character_to_copy);
				success = true;
			}
		}
	}

	return success;
}

bool read_xml_tag_and_advance_file_position(s_file_reference *in_file, unsigned long *in_file_position, char const *xml_tag)
{
	bool success = false;
	char buffer[k_data_mine_xml_line_count];
	unsigned long current_position = 0;
	unsigned long file_length = 0;
	unsigned long size_to_read = 0;

	match_assert(THIS_FILE, 5840, in_file);
	match_assert(THIS_FILE, 5841, in_file_position);
	match_assert(THIS_FILE, 5842, xml_tag);

	current_position = *in_file_position;
	file_length = file_get_eof(in_file);
	if (file_length - current_position > k_data_mine_xml_line_count)
	{
		size_to_read = k_data_mine_xml_line_count;
	}
	else
	{
		size_to_read = file_length - current_position;
	}

	success = file_read_from_position(in_file, current_position, size_to_read, true, buffer);

	if (success && strncmp_debug(buffer, xml_tag, strlen(xml_tag)) == 0)
	{
		current_position += strlen(xml_tag);
		*in_file_position = current_position;
	}
	else
	{
		success = false;
	}

	return success;
}

void render_multiplayer_death(s_data_mine_record *record, real_argb_color const *color)
{
	match_assert(THIS_FILE, 5874, record);

	if (record)
	{
		s_observer_result const *camera = observer_get_camera(0);
		s_multiplayer_death *death = (s_multiplayer_death *)record->data;
		long const k_label_length = 64;
		char text_buffer[k_label_length];
		bool display_killer_label = true;
		bool display_dead_label = true;
		real_vector3d temp = { 0.0f };

		vector_from_points3d(&death->killer_position, &camera->position, &temp);
		if (magnitude3d(&temp) >= 10.0f)
		{
			display_killer_label = false;
		}

		vector_from_points3d(&death->dead_position, &camera->position, &temp);
		if (magnitude3d(&temp) >= 10.0f)
		{
			display_dead_label = false;
		}

		if (csmemcmp(&death->dead_position, &death->killer_position, sizeof(real_point3d)) == 0)
		{
			if (display_dead_label)
			{
				csnzprintf(text_buffer, k_label_length, "%s", death->dead_name);
				render_debug_string_at_point(&death->dead_position, text_buffer, global_real_argb_white);
			}
			render_debug_sphere(false, &death->dead_position, 0.1f, global_real_argb_purple);
		}
		else
		{
			if (display_killer_label)
			{
				csnzprintf(text_buffer, k_label_length, "%s->%s", death->killer_name, death->weapon);
				render_debug_string_at_point(&death->killer_position, text_buffer, global_real_argb_white);
			}
			render_debug_sphere(false, &death->killer_position, 0.1f, global_real_argb_green);
			render_debug_line(false, &death->killer_position, &death->dead_position, global_real_argb_white);
			if (display_dead_label)
			{
				csnzprintf(text_buffer, k_label_length, "%s", death->dead_name);
				render_debug_string_at_point(&death->dead_position, text_buffer, global_real_argb_white);
			}
			render_debug_sphere(false, &death->dead_position, 0.1f, global_real_argb_red);
		}
	}
}

void render_actor_behavior_change(s_data_mine_record *record, real_argb_color const *color)
{
	match_assert(THIS_FILE, 5934, record);
	match_assert(THIS_FILE, 5935, color);

	if (record && color)
	{
		s_actor_behavior *behavior_change = (s_actor_behavior *)record->data;
		char text_buffer[128];

		csnzprintf(text_buffer, sizeof(text_buffer), "%s->%s", behavior_change->actor_name, behavior_change->behavior);
		render_debug_string_at_point(&behavior_change->position, text_buffer, global_real_argb_white);
		render_debug_sphere(false, &behavior_change->position, 0.1f, color);
	}
}

void render_debug_sphere_at_position(s_data_mine_record *record, real_argb_color const *color)
{
	real_point3d position = { 0.0f };
	void *current_data = NULL;
	long member_index = 0;
	s_record_data_type_description *data_type = NULL;
	bool position_found = false;

	match_assert(THIS_FILE, 5961, record);
	match_assert(THIS_FILE, 5962, color);

	data_type = (s_record_data_type_description *)&data_type_description_table[record->data_type_index];
	current_data = record->data;

	for (member_index = 0; member_index < data_type->member_count; member_index++)
	{
		if (strstr(data_type->members[member_index].name, "position"))
		{
			csmemcpy(&position, current_data, sizeof(position));
			position_found = true;
			break;
		}

		current_data = offset_pointer(current_data, data_type->members[member_index].size * data_type->members[member_index].count);
	}

	if (position_found)
	{
		render_debug_sphere(false, &position, 0.1f, color);
	}
}
