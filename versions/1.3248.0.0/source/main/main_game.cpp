#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/main_game.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_time.h"
#include "main/map_manager.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "sound/sound_classes.h"
#include "cache/geometry_cache.h"
#include "cseries/debug_memory.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_game.cpp"
#define TAG_GROUP_ACCESS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_group_access.h"

#define RENDER_MODEL_DEFINITION_TAG 'mode'
#define PARTICLE_MODEL_DEFINITION_TAG 'PRTM'
#define WEATHER_SYSTEM_DEFINITION_TAG 'weat'
#define WEAPON_DEFINITION_TAG 'weap'
#define SOUND_DEFINITION_TAG 'snd!'
#define EFFECT_DEFINITION_TAG 'effe'
#define DAMAGE_EFFECT_TAG 'jpt!'

#define CP_ACP 0
#define CP_UTF8 65001

#undef memcpy
#undef memset

/* ---------- minimal libc / win32 imports */

struct FILE;
typedef int errno_t;
extern "C" __declspec(dllimport) void _invalid_parameter_noinfo_noreturn(void);
void operator delete(void *ptr, unsigned __int64 size) noexcept;
extern "C" char *strchr(char const *str, int ch);
extern "C" char *strstr(char const *str, char const *sub);
extern "C" __declspec(dllimport) errno_t strcpy_s(char *dst, unsigned __int64 dst_size, char const *src);
template<unsigned __int64 k_size>
inline errno_t strcpy_s(char (&dst)[k_size], char const *src)
{
	return strcpy_s(dst, k_size, src);
}
extern "C" __declspec(dllimport) errno_t fopen_s(FILE **stream, char const *filename, char const *mode);
extern "C" __declspec(dllimport) int fclose(FILE *stream);
extern "C" unsigned __int64 *__local_stdio_printf_options(void);
extern "C" __declspec(dllimport) int __stdio_common_vfprintf_s(unsigned __int64 options, FILE *stream, char const *format, void *locale, char *arg_list);
extern "C" int fprintf_s(FILE *stream, char const *format, ...)
{
	char *args = (char *)&format + sizeof(format);
	return __stdio_common_vfprintf_s(*__local_stdio_printf_options(), stream, format, NULL, args);
}
extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int code_page, unsigned long flags, char const *src, int src_count, wchar_t *dst, int dst_count);
extern "C" __declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned int code_page, unsigned long flags, wchar_t const *src, int src_count, char *dst, int dst_count, char const *default_char, int *used_default_char);
extern "C" __declspec(dllimport) unsigned __int64 __stdcall GetTickCount64(void);

/* ---------- constants */

enum
{
	k_maximum_cooperative_players = 2,
	k_maximum_network_players = 16,
	_mcc_game_variant_type_medic = 7,
	_mcc_game_variant_type_vip = 8,
	_mcc_game_variant_type_infection = 9,
	_mcc_game_variant_type_headhunter = 10
};

enum e_life_cycle_state;

/* ---------- types */

struct s_mcc_secure_map_id
{
	wchar_t map_name[32];
	unsigned char hash[32];
};

struct s_mcc_game_options_pad_3f8
{
	unsigned char data[0x220];

	s_mcc_game_options_pad_3f8(void)
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_mcc_game_variant_sub
{
	unsigned char data[0x408];
	long main_menu_entry_point; // +0xa20 in game_options
	unsigned char data_40c[0x98];

	s_mcc_game_variant_sub(void);
};

struct s_game_options_player
{
	unsigned char data[0xd4];

	s_game_options_player(void);
};

struct s_mcc_game_variant_header
{
	unsigned char pad_00[0x04];
	wchar_t name[32]; // +0x04
	long game_engine_index; // +0x44
	unsigned char pad_48[0x0c];
	long round_time_limit; // +0x54
	unsigned char pad_58[0xdc];
};

struct s_mcc_game_options
{
	long game_mode; // +0x00
	unsigned char game_simulation; // +0x04
	unsigned char game_network_type; // +0x05
	unsigned char pad_06[2]; // +0x06
	short game_tick_rate; // +0x08
	unsigned char pad_0a[0x0e]; // +0x0a
	unsigned long random_seed; // +0x18
	bool load_map_securely; // +0x1c
	unsigned char pad_1d; // +0x1d
	s_mcc_secure_map_id secure_map_id; // +0x1e
	unsigned char pad_7e[2]; // +0x7e
	s_halo_guid campaign_id; // +0x80
	s_halo_guid map_id; // +0x90
	unsigned char pad_a0[4]; // +0xa0
	long local_map_id; // +0xa4
	wchar_t scenario_path[260]; // +0xa8
	short initial_bsp_index; // +0x2b0
	unsigned char pad_2b2[2]; // +0x2b2
	bool load_level_only; // +0x2b4
	unsigned char pad_2b5[9]; // +0x2b5
	short campaign_difficulty; // +0x2be
	bool campaign_is_cooperative; // +0x2c0
	unsigned char pad_2c1[3]; // +0x2c1
	s_mcc_game_variant_header game_variant; // +0x2c4
	s_mcc_game_options_pad_3f8 pad_3f8; // +0x3f8
	s_mcc_game_variant_sub sub_618; // +0x618
	s_game_options_player players[k_maximum_network_players]; // +0xabc
	long pad_17fc; // +0x17fc
};

static_assert(sizeof(s_mcc_game_options) == 0x1800, "s_mcc_game_options size");

// The MCC launch and pending state embedded in main_game_globals.
struct s_main_game_launch_state
{
	e_map_memory_configuration map_memory_configuration; // +0x000
	e_game_loaded_status game_loaded_status; // +0x004
	wchar_t game_loaded_scenario_path[260]; // +0x008

	bool map_reset_in_progress; // +0x210
	bool unknown_211; // +0x211
	bool map_change_pending; // +0x212
	bool map_change_pending_unload; // +0x213
	unsigned long map_change_initiate_time; // +0x214
	long map_change_timer; // +0x218

	bool multiplayer_load_in_progress; // +0x21c
	bool show_loading_screen; // +0x21d
	bool loading_screen_fade_to_white; // +0x21e
	unsigned char pad_21f; // +0x21f
	s_mcc_game_options pending_game_options; // +0x220

	bool load_core_on_game_launch; // +0x1a20
	char core_name[255]; // +0x1a21

	long launch_player_count; // +0x1b20
	byte unknown1B24[4]; // +0x1b24
	s_mcc_game_options launch_game_options; // +0x1b28
};

static_assert(offsetof(s_main_game_launch_state, map_change_pending) == 0x212, "map change pending");
static_assert(offsetof(s_main_game_launch_state, pending_game_options) == 0x220, "pending options");
static_assert(offsetof(s_main_game_launch_state, load_core_on_game_launch) == 0x1a20, "load core");
static_assert(offsetof(s_main_game_launch_state, launch_player_count) == 0x1b20, "launch player count");
static_assert(offsetof(s_main_game_launch_state, launch_game_options) == 0x1b28, "launch options");

inline s_main_game_launch_state &main_game_launch_state()
{
	return *reinterpret_cast<s_main_game_launch_state *>(&main_game_globals);
}

struct s_std_string
{
	union
	{
		char buf[16];
		char *ptr;
	};
	unsigned __int64 size;
	unsigned __int64 capacity;

	s_std_string(void)
		: size(0)
		, capacity(15)
	{
		buf[0] = '\0';
	}

	~s_std_string(void)
	{
		if (capacity >= 16)
		{
			unsigned __int64 bytes = capacity + 1;
			void *p = ptr;
			if (bytes >= 0x1000)
			{
				void *orig = ((void **)p)[-1];
				bytes += 0x27;
				if ((unsigned __int64)((char *)p - (char *)orig - 8) > 0x1f)
				{
					_invalid_parameter_noinfo_noreturn();
				}
				p = orig;
			}
			::operator delete(p, bytes);
		}
		size = 0;
		capacity = 15;
		buf[0] = '\0';
	}

	char const *c_str(void) const
	{
		return capacity >= 16 ? ptr : buf;
	}
};

struct s_map_memory_configuration_procs
{
	void (*dispose)(void);
	void (*initialize)(e_map_memory_configuration configuration);
};

struct s_mcc_map_descriptor
{
	unsigned char hash[32]; // +0x00
	wchar_t name[32]; // +0x20
	unsigned char pad_60[0x928]; // +0x60
	wchar_t file_path[260]; // +0x988
	unsigned char pad_b90[8]; // +0xb90
};

struct s_mcc_tag_iterator
{
	unsigned char data[0x28];
};

struct s_mcc_cache_file_tag_instance
{
	unsigned long group_tag;
};

struct s_mcc_language_pack
{
	unsigned char data[0x1c];

	bool load_data(e_language audio_language);
	bool unload_data(void);
};

struct s_mcc_game_globals
{
	unsigned char pad_00[0x188];
	s_mcc_language_pack language_packs[1];
};

struct s_mcc_particle_model_definition
{
	unsigned char pad_00[0x90];
	tag_block index_data; // +0x90
	unsigned char pad_98[0x44];
	long index_buffer_index; // +0xdc

	bool loaded_in_cache(void) const;
};

struct s_mcc_scenario_structure_bsp_reference
{
	unsigned char pad_00[0x14];
	long structure_bsp_index; // +0x14
	unsigned char pad_18[0x2c]; // size = 0x44
};

struct s_mcc_scenario
{
	unsigned char pad_00[0x210];
	tag_block structure_bsp_references; // +0x210
};

struct s_mcc_geometry_block_info
{
	unsigned char flags;
	unsigned char pad_01[3];
	long geometry_block_offset;
	long total_block_size;
	long runtime_block_offset;
	unsigned char data[0x14];
};

struct s_mcc_render_model_section
{
	unsigned char pad_00[0x38];
	s_mcc_geometry_block_info block_info; // +0x38
	unsigned char pad_end[0x5c - 0x38 - sizeof(s_mcc_geometry_block_info)];
};

struct s_mcc_render_model_prt_info
{
	unsigned char pad_00[0x34];
	s_mcc_geometry_block_info block_info; // +0x34
	unsigned char pad_end[0x58 - 0x34 - sizeof(s_mcc_geometry_block_info)];
};

struct s_mcc_render_model_definition
{
	unsigned char pad_00[0x24];
	tag_block sections; // +0x24
	unsigned char pad_2c[0x48];
	tag_block prt_info; // +0x74
};

struct s_mcc_particle_system_lite
{
	unsigned char pad_00[0x40];
	s_mcc_geometry_block_info block_info; // +0x40
	unsigned char pad_end[0x8c - 0x40 - sizeof(s_mcc_geometry_block_info)];
};

struct s_mcc_weather_system
{
	tag_block particle_systems; // +0x00
};

struct s_remastered_sound_reference
{
	unsigned long flags;
	long tag_index;
};

struct s_mcc_damage_effect_definition
{
	unsigned char pad_00[0xac];
	long sound_index; // +0xac
};

struct s_mcc_effect_part_definition
{
	unsigned char pad_00[0x0c];
	tag_reference reference; // +0x0c
	unsigned char pad_14[0x24]; // size = 0x38
};

struct s_mcc_effect_event_definition
{
	unsigned char pad_00[0x18];
	tag_block parts; // +0x18
	unsigned char pad_20[0x18]; // size = 0x38
};

struct s_mcc_effect_definition
{
	unsigned char pad_00[0x14];
	tag_block events; // +0x14
};

struct s_mcc_weapon_barrel_firing_effect
{
	unsigned char pad_00[0x04];
	tag_reference effects[3]; // +0x04, +0x0c, +0x14
	unsigned char pad_1c[0x18]; // size = 0x34
};

struct s_mcc_weapon_barrel_definition
{
	unsigned char pad_00[0x94];
	tag_reference damage_effect; // +0x94
	unsigned char pad_9c[0x48];
	tag_block firing_effects; // +0xe4 (size = 0xec)
};

struct s_mcc_weapon_trigger_definition
{
	unsigned char pad_00[0x30];
	tag_reference charging_effect; // +0x30
	unsigned char pad_38[0x08]; // size = 0x40
};

struct s_mcc_weapon_definition
{
	unsigned char pad_00[0x140];
	tag_reference ready_effect; // +0x140
	unsigned char pad_148[0x24];
	tag_reference overheated_effect; // +0x16c
	unsigned char pad_174[0x08];
	tag_reference detonation_effect; // +0x17c
	unsigned char pad_184[0xc0];
	tag_reference weapon_power_on_effect; // +0x244
	tag_reference weapon_power_off_effect; // +0x24c
	unsigned char pad_254[0x10];
	tag_reference pickup_sound; // +0x264
	tag_reference zoom_in_sound; // +0x26c
	tag_reference zoom_out_sound; // +0x274
	unsigned char pad_27c[0x3c];
	tag_block predicted_resources; // +0x2b8
	unsigned char pad_2c0[0x08];
	tag_block triggers; // +0x2c8
	tag_block barrels; // +0x2d0
};

struct s_cache_file_verify_failure
{
	long type;
	long reason;
};

struct s_game_results_event_campaign_complete
{
	long type;
	long map_id;
};

struct s_shell_unknown_c5830
{
	unsigned char pad_00[0x0c];
	long value;
};

struct s_prediction_stats
{
	static bool m_display_stats;
	static long m_current_misses;
	static long m_max_misses;
};

struct s_mcc_tags_working_set
{
	unsigned char *base_address;
	unsigned long size;
	unsigned char pad[4];
	unsigned char *geom_cache_address;
	unsigned long geom_cache_size;
};

struct s_game_results_context
{
	void init_180c7e340(game_options const *options);
	void finish_180c7e270(void);
};

/* ---------- external declarations */

extern bool g_sound_remastered_audio_enabled;
extern bool g_external_game_engine_host_allow_events;
extern bool g_h2a2_cinematic_movie_enabled;
extern long shell_exit_code;
extern void *g_external_level_data_ptr;
extern unsigned long g_external_level_data_size;
extern long const k_main_game_special_map_id;

extern "C" int strcmp_debug(char const *a, char const *b);
long ascii_to_wide(char const *src, long src_length, wchar_t *dest, long dest_length);
long wide_to_ascii(wchar_t const *src, long src_length, char *dest, long dest_length);
bool wide_string_is_null_or_empty(wchar_t const *str);
unsigned long system_milliseconds(void);
void sleep(unsigned long milliseconds);
void errors_clear(void);
char const *build_report_path(c_static_string<256> &buffer, char const *filename, bool a3);
void *debug_malloc(unsigned __int64 size, long flags, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *ptr, char const *file, long line);
void input_flush(void);
void movie_stop(void);
void shell_idle_while_loading(void);
bool shell_has_external_host(void);
void *shell_get_game_engine(void);
bool is_dedicated_server(void);
void h2a2_sub_180cd6d50(void);
char *shell_get_command_line(void);
unsigned long generate_random_seed(void);

void game_options_new(game_options *options);
void game_options_setup_default_players(long player_count, game_options *options);
bool game_options_verify(game_options const *options);
game_options *main_game_unknown_1800c6400(void);
bool game_options_get_launch_settings(game_options *options, bool map_change_pending);
void game_dispose_from_old_structure_bsp(void);
void *get_achievement_manager_singleton(void);
void game_results_record_event(void *context, void const *event, long size);
void main_game_unknown_180cba6f0(game_options *options);
void main_game_unknown_180cbd760(game_options *options);

short global_structure_bsp_index_get(void);
bool scenario_switch_structure_bsp(short structure_bsp_index);
bool scenario_switch_initial_structure_bsp(short structure_bsp_index);
bool scenario_structure_bsp_load(short index, s_mcc_scenario_structure_bsp_reference *ref, bool preload);
void structure_bsp_fixup(long structure_bsp_index);
void scenario_unload(void);
bool scenario_load_custom(wchar_t const *map_name, long attempt, bool *done);
bool scenario_load_attempt(char const *scenario_path, long attempt, bool *done);
e_language get_current_language(void);
e_language get_current_text_language(void);
e_language get_map_language(void);

void director_notify_map_reset(void);
void players_detach_from_map(void);
void simulation_stop(void);
void cache_file_map_clear_all_failures(void);
void damaged_media_clear_error(void);
void damaged_media_halt_and_display_error(void);
bool validate_map_file(map_descriptor *map);
bool game_state_get_game_options_from_core(char const *core_name, game_options *options);

bool debug_no_drawing_active(void);
void tag_iterator_new(tag_iterator *iterator, unsigned long group_tag);
long tag_iterator_next(tag_iterator *iterator);
void *tag_get(unsigned long group_tag, long tag_index);
void rasterizer_index_buffer_delete(long index);
void rasterizer_index_buffer_new(long count, void const *data, long *out_index);
bool rasterizer_shader_preload(long shader_index);
void **rasterizer_get_d3d_device(void);
bool rasterizer_loading_unknown_1811f9d60(void);
void rasterizer_loading_unknown_1811f7c50(void);
void rasterizer_loading_unknown_1811f97d0(bool fade_to_white);
void rasterizer_loading_unknown_1811f9e20(void);

bool _geometry_cache_block_query(s_mcc_geometry_block_info *info, long flags);
void geometry_cache_open(void);
void geometry_cache_close(void);
bool texture_cache_open(void);
void texture_cache_close(void);
bool texture_cache_open_pregame(void);
bool texture_cache_preload(long index, bool *error);

long async_work_list_get_count(void);
bool async_category_in_queue(e_async_category category);

s_remastered_sound_reference *sound_definition_try_and_get_remastered_sound_reference(s_cache_file_sound_definition const *def);

bool cache_file_verification_shared_map_done(void);
bool cache_file_verification_shared_map_verify(s_cache_file_verify_failure *failure);
void online_cheater_caught(long type, long reason);

bool main_game_unknown_1800c72b0(void);
bool main_game_unknown_180c84f60(void);
void main_game_unknown_180fe1b40(unsigned long ms);
e_life_cycle_state network_life_cycle_get_state(void);
bool network_life_cycle_game_is_in_progress(void);
void network_life_cycle_end(void);
bool main_game_unknown_180cf6320(void);
bool main_game_unknown_180f50fe0(void);
bool main_game_unknown_180f5f010(void);
bool main_game_unknown_180f7d680(void);
bool main_game_unknown_181000380(bool *flag);
void main_game_unknown_180feb440(long value);
void main_game_unknown_180cf7fc0(void);
bool cache_file_suppresses_weather_callback(void);
bool main_game_unknown_180fe4ab0(void);
long game_get_return_to_menu_reason(void);
bool game_is_server(void);
void shell_set_restart_override(long reason, void *context);
void main_game_unknown_1800c58a0(long a, long b);
long shell_get_restart_override(void);
bool user_interface_squad_is_leader(void);
bool network_loading_initialized(void);
void network_loading_initialize(void);
void network_loading_lock(void);
void network_loading_unlock(void);
void network_loading_dispose(void);
void main_game_unknown_180cf90d0(void);
void main_game_unknown_180cf8f50(void);
void main_game_unknown_180cea3d0(void);
void main_game_unknown_180cea2f0(void);
void main_game_unknown_180fe3bb0(long local_map_id);
void main_game_unknown_180fe3b00(short difficulty);
void main_game_unknown_180fe3da0(long value);
void main_game_unknown_180f72f30(s_halo_guid const *map_id);
bool main_game_unknown_180f55c80(void);
long main_game_unknown_180f72d30(void);
void main_game_unknown_180cdb070(long value);
void *main_game_unknown_180fe1760(void);
void main_game_unknown_180feff30(void *history, long local_map_id, s_mcc_secure_map_id const *secure_id, s_mcc_game_variant_header const *variant);
char const *game_engine_type_get_name(long game_engine_type);
unsigned short main_game_unknown_180f6fe10(void);
void display_error_dialog_ok(long channel, long error_code, long a3, unsigned short mask, void *a5, void *a6);
s_shell_unknown_c5830 *main_game_unknown_1800c5830(void);
void main_game_unknown_181002e40(game_options const *options);
s_halo_guid *main_game_unknown_180ccd9e0(s_halo_guid *out, s_halo_guid const *campaign_id, s_halo_guid const *map_id);
char const *main_game_unknown_180cce680(long a, long local_map_id);
char const *main_game_unknown_180cce420(s_halo_guid const *campaign_id, s_halo_guid const *map_id);
bool main_game_unknown_181001b20(s_halo_guid const *campaign_id, s_halo_guid const *next_map_id, wchar_t const *scenario_path, s_game_options_player *players);
s_std_string *mcc_map_id_to_string(s_halo_guid const *map_id, s_std_string *out);
long legacy_map_id_from_guid(s_halo_guid const &map_id);

void network_memory_shared_dispose(void);
void network_memory_shared_initialize(e_map_memory_configuration configuration);
void user_interface_memory_dispose(void);
void user_interface_memory_initialize(e_map_memory_configuration configuration);
void saved_game_files_memory_dispose(void);
void saved_game_files_memory_initialize(e_map_memory_configuration configuration);
void network_webstats_memory_dispose(void);
void network_webstats_memory_initialize(e_map_memory_configuration configuration);
void platform_sound_codec_dispose(void);
void platform_sound_codec_initialize(e_map_memory_configuration configuration);
void geometry_cache_memory_dispose(void);
void geometry_cache_memory_initialize(e_map_memory_configuration configuration);

void main_menu_launch_internal(e_main_menu_entry_point entry_point);
void main_game_internal_pregame_unload(void);
static bool main_game_goto_next_level_internal(void);
static void main_game_internal_map_load_begin(bool reload_map);
static bool main_game_internal_map_load_complete(bool reload_map, wchar_t const *scenario_path);
static void main_game_internal_map_load_abort(bool reload_map);
static void main_game_internal_map_unload_begin(void);
static void main_game_internal_map_unload_complete(void);
static bool main_game_internal_pregame_load(void);
static void main_game_configure_map_memory(game_options const *options);
static e_map_memory_configuration compute_desired_map_memory_configuration(game_options const *options);
static bool main_game_start(game_options const *options);
static bool main_game_load_blocking(wchar_t const *scenario_path);
static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options);
void main_game_profile_start(void);
static void main_game_profile_mark(char const *description);
void main_game_profile_stop(bool success);
static long main_game_preload_sound_definition(long sound_definition_index);
long main_game_preload_predicted_resources(tag_block const *predicted_resources, long tag_index);
long main_game_preload_weapon(long weapon_definition_index);
bool main_game_preload_sound(long index, bool *error);
bool main_game_preload_sound_extra_info(long index, bool *error);

/* ---------- globals */

static s_map_memory_configuration_procs const map_memory_configuration_procs[] =
{
	{ network_memory_shared_dispose, network_memory_shared_initialize },
	{ user_interface_memory_dispose, user_interface_memory_initialize },
	{ saved_game_files_memory_dispose, saved_game_files_memory_initialize },
	{ network_webstats_memory_dispose, network_webstats_memory_initialize },
	{ platform_sound_codec_dispose, platform_sound_codec_initialize },
	{ geometry_cache_memory_dispose, geometry_cache_memory_initialize }
};

static bool main_menu_launched_from_startup = true;
static s_mcc_tag_iterator main_game_preload_weapon_iterator;
static long main_game_preload_weapon_index = NONE;

static unsigned __int64 main_game_profile_start_time;
static FILE *main_game_profile_file;
static bool main_game_profile_open_failed;
static bool main_game_profile_disabled;

bool debug_load_panic_to_main_menu;
extern bool g_main_game_exit_requested;
extern bool g_main_game_exit_pending;
extern unsigned long g_main_game_exit_start_time;
static bool (*g_main_game_launch_default_override)(void);
static bool (*g_main_menu_launch_override)(void);
static void (*g_main_game_level_complete_callback)(void);
static bool (*g_external_next_map_override)(s_halo_guid *out_map_id, long *out_a, void **out_ptr, unsigned long *out_size);

/* ---------- inline helpers */

static inline void geometry_cache_block_load_tracked(s_mcc_geometry_block_info *info)
{
	if (!_geometry_cache_block_query(info, 3))
	{
		s_prediction_stats::m_current_misses++;
		if (s_prediction_stats::m_display_stats && s_prediction_stats::m_current_misses > s_prediction_stats::m_max_misses)
		{
			s_prediction_stats::m_max_misses = s_prediction_stats::m_current_misses;
		}
	}
}

static inline void *tag_block_get_data_inline(tag_block const *block)
{
	match_assert(TAG_GROUP_ACCESS_H, 266, block);
	long offset = block->offset_from_base_address;
	if (offset == NONE)
	{
		return NULL;
	}
	if (offset < 0)
	{
		s_mcc_tags_working_set *ws = reinterpret_cast<s_mcc_tags_working_set *>(&g_tags_working_set);
		unsigned char *ptr = ws->geom_cache_address + (offset & 0x7fffffff);
		match_assert(TAG_GROUP_ACCESS_H, 250, ptr <= ws->geom_cache_address + ws->geom_cache_size);
		return ptr;
	}
	else
	{
		s_mcc_tags_working_set *ws = reinterpret_cast<s_mcc_tags_working_set *>(&g_tags_working_set);
		unsigned char *ptr = ws->base_address + offset;
		match_assert(TAG_GROUP_ACCESS_H, 255, ptr <= ws->base_address + ws->size);
		return ptr;
	}
}

/* ---------- constructors & methods */

bool s_halo_guid::is_campaign(void) const
{
	return data3 == 0x1111 && tail() == 0 && data2 == 1 && data1 <= 6;
}

bool s_halo_guid::is_built_in_map_id(void) const
{
	return data3 == 0x8888 && tail() == 0;
}

bool s_halo_guid::is_valid(void) const
{
	return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
}

s_game_options_player::s_game_options_player(void)
{
}

/* ---------- code */

void main_game_initialize(void)
{
	game_options_new(reinterpret_cast<game_options *>(&main_game_launch_state().launch_game_options));
	main_game_launch_state().unknown_211 = false;
}

bool main_game_options_build_from_map_file(char const *map_string, game_options *options)
{
	s_mcc_game_options *mcc_options = reinterpret_cast<s_mcc_game_options *>(options);
	bool success;
	char temp_map_name[256];
	char *name;
	char *extension;

	match_assert(THIS_FILE, 174, options && map_string);

	success = false;
	mcc_options->load_level_only = true;
	strcpy_s(temp_map_name, map_string);

	name = strchr(temp_map_name, ' ');
	if (name)
	{
		name++;
		extension = strchr(name, '.');
		if (extension)
		{
			char const *file_path = name;
			char map_name[32];

			extension[4] = '\0';
			memset(map_name, 0, sizeof(map_name));

			extension--;
			while (*extension != '\\' && *extension != ' ')
			{
				extension--;
			}
			extension++;

			strcpy_s(map_name, extension);
			extension = strchr(map_name, '.');
			if (extension)
			{
				*extension = '\0';
			}

			s_mcc_map_descriptor map = { 0 };
			int length = MultiByteToWideChar(CP_ACP, 0, file_path, -1, NULL, 0);

			MultiByteToWideChar(CP_ACP, 0, file_path, -1, map.file_path, length);

			success = validate_map_file(reinterpret_cast<map_descriptor *>(&map)) && g_map_manager.replace_map(reinterpret_cast<map_descriptor *>(&map));

			mcc_options->game_mode = _game_mode_multiplayer;
			mcc_options->load_map_securely = true;
			main_game_globals.game_loaded_status = _game_loaded_status_none;
			memset(mcc_options->scenario_path, 0, sizeof(mcc_options->scenario_path));
			memset(&mcc_options->secure_map_id, 0, sizeof(mcc_options->secure_map_id));
			ustrnzcpy(mcc_options->secure_map_id.map_name, map.name, NUMBEROF(mcc_options->secure_map_id.map_name));
			memcpy(&mcc_options->secure_map_id.hash, &map.hash, sizeof(mcc_options->secure_map_id.hash));
		}
	}

	return success;
}

void main_game_launch_default(void)
{
	if (!main_game_loaded_map() && !main_game_loaded_pregame() && (!g_main_game_launch_default_override || !g_main_game_launch_default_override()))
	{
		s_mcc_game_options options;

		if (game_options_get_launch_settings(reinterpret_cast<game_options *>(&options), main_game_launch_state().map_change_pending))
		{
			main_game_change(reinterpret_cast<game_options const *>(&options));
		}

		if (!main_game_launch_state().map_change_pending)
		{
			if (game_in_editor())
			{
				match_vwarn(THIS_FILE, 266, false, "editor did not specify a level to load!");
			}
			else
			{
				main_menu_launch();
			}
		}
	}
}

void main_game_reset_map(void)
{
	s_mcc_game_options options;
	bool success;

	main_game_globals.map_reset_in_progress = true;

	simulation_stop();
	director_notify_map_reset();
	players_detach_from_map();

	memcpy(&options, game_options_get(), sizeof(options));

	if (game_in_editor())
	{
		options.initial_bsp_index = global_structure_bsp_index_get();
	}

	if (options.initial_bsp_index == global_structure_bsp_index_get())
	{
		game_dispose_from_old_structure_bsp();
	}
	else
	{
		scenario_switch_structure_bsp(NONE);
	}

	game_dispose_from_old_map();
	errors_clear();
	input_flush();

	success = main_game_start(reinterpret_cast<game_options const *>(&options));

	main_game_globals.map_reset_in_progress = false;

	if (!success)
	{
		error(_error_log, "### ERROR main_game_reset_map couldn't restart the game!");
		main_game_load_panic();
	}
}

bool main_game_reset_in_progress(void)
{
	return main_game_globals.map_reset_in_progress;
}

void main_game_change(game_options const *options);
void main_game_load_from_core_name(char const *core_name)
{
	s_mcc_game_options core_options;

	if (game_state_get_game_options_from_core(core_name, reinterpret_cast<game_options *>(&core_options)))
	{
		main_game_launch_state().load_core_on_game_launch = true;
		csstrnzcpy(main_game_launch_state().core_name, core_name, sizeof(main_game_launch_state().core_name));
		main_game_change(reinterpret_cast<game_options const *>(&core_options));
	}
	else
	{
		error(_error_silent, "Failed to get game options from core (so I can't load it!)");
	}
}

void main_game_load_from_core(void)
{
	main_game_load_from_core_name("core");
}

__declspec(noinline) void main_game_change(game_options const *options)
{
	s_mcc_game_options const *mcc_options = reinterpret_cast<s_mcc_game_options const *>(options);

	if (options)
	{
		match_assert(THIS_FILE, 387, game_options_verify(options));
		memcpy(&main_game_launch_state().pending_game_options, mcc_options, sizeof(main_game_launch_state().pending_game_options));
	}

	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_globals.map_change_pending= true"));

	main_game_launch_state().map_change_pending_unload = options == NULL;
	main_game_launch_state().map_change_pending = true;
	main_game_launch_state().map_change_initiate_time = system_milliseconds();

	if (network_life_cycle_game_is_in_progress())
	{
		bool end_life_cycle = true;

		if (options)
		{
			if (mcc_options->game_network_type != 0)
			{
				end_life_cycle = false;
			}
			else if (mcc_options->game_mode == _game_mode_ui_shell)
			{
				switch (mcc_options->sub_618.main_menu_entry_point)
				{
				case _main_menu_entry_point_new3:
				case _main_menu_entry_point_coop_lobby:
				case _main_menu_entry_point_unused_postgame4:
				case _main_menu_entry_point_unused_postgame5:
				case _main_menu_entry_point_postgame:
					end_life_cycle = false;
					break;
				}
			}
		}

		if (end_life_cycle)
		{
			network_life_cycle_end();
		}
	}
}

bool main_game_change_in_progress(void)
{
	return main_game_launch_state().map_change_pending;
}

bool main_game_change_pending_multiplayer(void)
{
	if (!main_game_launch_state().map_change_pending)
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_multiplayer;
}

bool main_game_change_pending_ui_shell(void)
{
	if (!main_game_launch_state().map_change_pending)
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_ui_shell;
}

bool main_game_change_get_pending_map_name(char *buffer, long buffer_size)
{
	if (main_game_launch_state().map_change_pending)
	{
		if (wide_to_ascii(main_game_launch_state().pending_game_options.scenario_path, -1, buffer, buffer_size))
		{
			return true;
		}
	}
	return false;
}

wchar_t const *main_game_change_get_pending_or_current_map_name(void)
{
	if (main_game_launch_state().map_change_pending)
	{
		return main_game_launch_state().pending_game_options.scenario_path;
	}
	s_mcc_game_options *options = reinterpret_cast<s_mcc_game_options *>(main_game_unknown_1800c6400());
	if (options)
	{
		return reinterpret_cast<s_mcc_game_options *>(main_game_unknown_1800c6400())->scenario_path;
	}
	return NULL;
}

void main_game_change_abort(void)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_change_abort"));
	main_game_launch_state().map_change_pending = false;
}

bool main_game_change_update(void)
{
	bool change_map = main_game_launch_state().map_change_pending;
	bool unload_map = main_game_launch_state().map_change_pending_unload;
	bool success = true;

	rasterizer_get_d3d_device();

	if (main_game_launch_state().unknown_211 && !main_game_unknown_180cf6320())
	{
		bool flag = false;
		if ((!game_in_progress() || !game_is_campaign() || !main_game_goto_next_level_internal()) &&
			(!main_game_unknown_181000380(&flag) || flag))
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:main_game: congratulations, you won the game! or, the next map failed to load"));

			if (game_in_progress() && game_is_ui_shell())
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:main_game: already in the ui, not ending the simulation"));
			}
			else
			{
				main_game_unknown_180feb440(1);
			}

			if (!main_game_unknown_180f5f010())
			{
				main_menu_launch_end_game();
			}
		}

		main_game_launch_state().unknown_211 = false;
	}

	bool important_file_io_in_progress = main_game_unknown_180f7d680();

	if (change_map && !unload_map && important_file_io_in_progress)
	{
		change_map = false;
	}

	if (main_game_unknown_180f50fe0())
	{
		change_map = false;
	}

	if (game_in_progress() && game_is_campaign() && !main_game_unknown_181000380(NULL) && main_game_unknown_180cf6320())
	{
		return success;
	}

	if (change_map)
	{
		if (unload_map)
		{
			if (main_game_loaded_pregame())
			{
				/* nothing to unload */
			}
			else
			{
				success = main_game_change_immediate(NULL);
			}
		}
		else
		{
			if (shell_get_game_engine() && !main_game_unknown_1800c72b0())
			{
				return success;
			}
			success = main_game_change_immediate(reinterpret_cast<game_options const *>(&main_game_launch_state().pending_game_options));
		}

		NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_globals.map_change_pending= false"));

		main_game_launch_state().map_change_pending = false;
		main_game_launch_state().map_change_pending_unload = false;
		main_game_launch_state().map_change_timer = 0;
	}

	return success;
}

bool main_game_change_immediate(game_options const *options)
{
	s_mcc_game_options const *mcc_options = reinterpret_cast<s_mcc_game_options const *>(options);

	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_change_immediate()"));

	bool external_skip_profile = shell_get_game_engine() &&
		(!options || (mcc_options->game_mode == _game_mode_ui_shell && mcc_options->sub_618.main_menu_entry_point == _main_menu_entry_point_postgame));

	main_game_launch_state().multiplayer_load_in_progress = options &&
		(mcc_options->game_mode == _game_mode_multiplayer || mcc_options->game_mode == _game_mode_campaign ||
			(mcc_options->game_mode == _game_mode_ui_shell && mcc_options->sub_618.main_menu_entry_point == _main_menu_entry_point_postgame));
	main_game_launch_state().show_loading_screen = options &&
		(mcc_options->game_mode == _game_mode_multiplayer || mcc_options->game_mode == _game_mode_campaign || mcc_options->game_mode == _game_mode_ui_shell) &&
		shell_application_type() == _shell_application_game;

	main_game_profile_disabled = !options || external_skip_profile;
	main_game_profile_start();
	main_game_profile_mark("before rasterizer_loading_initialize");

	if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
	{
		char const *map_string = strstr(shell_get_command_line(), "/fuzzmap");
		if (main_game_options_build_from_map_file(map_string, const_cast<game_options *>(options)))
		{
			main_game_globals.game_loaded_status = _game_loaded_status_none;
		}
	}

	bool success = false;

	if (shell_get_game_engine())
	{
		bool should_exit_to_host = false;
		if (!options)
		{
			should_exit_to_host = true;
		}
		else if (mcc_options->game_mode == _game_mode_ui_shell)
		{
			long entry_point = mcc_options->sub_618.main_menu_entry_point;
			if (entry_point == _main_menu_entry_point_default)
			{
				match_assert(THIS_FILE, 665, !g_external_game_engine_host_allow_events);
				goto external_check_done;
			}
			else if (entry_point == _main_menu_entry_point_postgame)
			{
				should_exit_to_host = true;
			}
			else
			{
				error(_error_silent, "main_menu_entry_point=%d", entry_point);
				match_display_assert(THIS_FILE, 675, false, "We should not be hitting the mainmenu with an external host for anything other than postgame", true);
			}
		}

		if (should_exit_to_host)
		{
			long reason = game_get_return_to_menu_reason();
			long exit_code = 0;
			if (reason == 11)
			{
				exit_code = game_is_server() ? 2 : 1;
			}
			else if (reason == 12)
			{
				exit_code = 7;
			}
			main_game_unknown_1800c58a0(exit_code, 0);
			NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_change_immediate() decided should_exit %d", exit_code));
			goto done_profile_only;
		}
	}

external_check_done:
	if (g_external_game_engine_host_allow_events)
	{
		main_game_unknown_180cf90d0();
	}

	if (main_game_launch_state().multiplayer_load_in_progress)
	{
		if (shell_get_game_engine() && network_loading_initialized())
		{
			main_game_launch_state().multiplayer_load_in_progress = false;
		}
		else
		{
			network_loading_initialize();
		}
	}

	if (main_game_launch_state().show_loading_screen)
	{
		if (rasterizer_loading_unknown_1811f9d60())
		{
			rasterizer_loading_unknown_1811f7c50();
		}
		rasterizer_loading_unknown_1811f97d0(main_game_globals.loading_screen_fade_to_white);
	}

	main_game_unload(const_cast<game_options *>(options));
	main_slow_loading_callback();
	main_events_reset();
	main_slow_loading_callback();
	network_loading_lock();
	main_game_configure_map_memory(options);
	network_loading_unlock();
	main_slow_loading_callback();
	main_game_profile_mark("after unloading");
	main_slow_loading_callback();

	if (options == NULL)
	{
		success = main_game_internal_pregame_load();
		main_game_profile_mark("after loading pregame");
	}
	else
	{
		errors_clear();
		input_flush();
		match_assert(THIS_FILE, 785, game_options_verify(options));
		main_game_unknown_180cea3d0();
		main_slow_loading_callback();

		if (mcc_options->campaign_id.is_campaign())
		{
			main_game_unknown_180fe3bb0(mcc_options->local_map_id);
			main_game_unknown_180fe3b00(mcc_options->campaign_difficulty);
			main_game_unknown_180fe3da0(3);
		}

		if (main_game_load_map(options) && main_game_start(options))
		{
			main_slow_loading_callback();
			main_game_profile_mark("after main_game_load_map");

			if (mcc_options->load_map_securely)
			{
				NETWORK_EVENT(_network_event_level_message, ("lifecycle: CUSTOM-MAP-LOADED %S", mcc_options->secure_map_id.map_name));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MAP-LOADED %S", mcc_options->scenario_path));
			}

			if (mcc_options->game_mode == _game_mode_campaign)
			{
				match_assert(THIS_FILE, 2987, game_in_progress() && game_is_campaign());
				if (mcc_options->game_mode == _game_mode_campaign && mcc_options->local_map_id != NONE)
				{
					main_game_unknown_180f72f30(&mcc_options->map_id);
					if (mcc_options->local_map_id == k_main_game_special_map_id)
					{
						g_h2a2_cinematic_movie_enabled = false;
					}
				}
				if (!mcc_options->campaign_is_cooperative && (main_game_unknown_180f55c80() || g_external_level_data_ptr != NULL))
				{
					main_game_unknown_180cdb070(main_game_unknown_180f72d30());
				}
			}
			else if (mcc_options->game_mode == _game_mode_ui_shell)
			{
				if (!main_startup_sequence())
				{
					user_interface_enter_game_shell((e_main_menu_entry_point)mcc_options->sub_618.main_menu_entry_point);
				}
			}
			else if (mcc_options->game_mode == _game_mode_multiplayer)
			{
				char variant_name[32];

				main_game_unknown_180feff30(main_game_unknown_180fe1760(), mcc_options->local_map_id, &mcc_options->secure_map_id, &mcc_options->game_variant);
				wchar_string_to_ascii_string(mcc_options->game_variant.name, variant_name, NUMBEROF(variant_name));

				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-GAME %s", game_engine_type_get_name(mcc_options->game_variant.game_engine_index)));
				NETWORK_EVENT(_network_event_level_message, ("lifecycle: MULTIPLAYER-VARIANT %s", variant_name));
			}

			if (main_game_launch_state().load_core_on_game_launch)
			{
				main_load_core_name(main_game_launch_state().core_name);
				main_game_launch_state().load_core_on_game_launch = false;
			}

			success = true;
		}
		else
		{
			s_mcc_game_options ui_options;

			if (shell_command_line_flag_is_set((e_shell_command_line_flag)18))
			{
				main_exit_game();
				success = false;
				goto done_profile_only;
			}
			else if (mcc_options->game_mode != _game_mode_ui_shell)
			{
				main_menu_build_game_options((e_main_menu_entry_point)mcc_options->sub_618.main_menu_entry_point, reinterpret_cast<game_options *>(&ui_options));
				main_game_change_immediate(shell_get_game_engine() ? NULL : reinterpret_cast<game_options const *>(&ui_options));
				long error_code = mcc_options->load_map_securely ? 192 : 230;
				display_error_dialog_ok(1, error_code, 4, main_game_unknown_180f6fe10(), NULL, NULL);
			}
			else
			{
				shell_exit_code = 108;
				main_exit_game();
				success = false;
				goto done_profile_only;
			}

			success = false;
		}
	}

	main_slow_loading_callback();

	if (success)
	{
		s_cache_file_verify_failure failure;

		while (!cache_file_verification_shared_map_done())
		{
			main_slow_loading_callback();
		}

		if (!cache_file_verification_shared_map_verify(&failure))
		{
			online_cheater_caught(failure.type, failure.reason);
			success = false;
		}
	}

done_profile_only:
	main_game_profile_stop(success);
	main_slow_loading_callback();

	if (main_game_launch_state().show_loading_screen)
	{
		rasterizer_loading_unknown_1811f9e20();
		rasterizer_loading_unknown_1811f7c50();
		main_game_globals.loading_screen_fade_to_white = false;
	}

	if (shell_has_external_host() &&
		(main_game_unknown_1800c5830()->value == 3 || (options && !mcc_options->map_id.is_built_in_map_id() && mcc_options->map_id.is_valid())) &&
		!debug_no_drawing_active() &&
		g_external_game_engine_host_allow_events)
	{
		main_slow_loading_callback();
		main_game_unknown_180cf8f50();
	}

	if (main_game_launch_state().multiplayer_load_in_progress)
	{
		network_loading_dispose();
	}

	main_time_reset();
	h2a2_sub_180cd6d50();

	return success;
}

void main_game_notify_level_complete(void)
{
	match_assert(THIS_FILE, 1195, game_is_campaign());
	main_game_launch_state().unknown_211 = true;
	main_game_unknown_180cf7fc0();
	if (g_main_game_level_complete_callback && !cache_file_suppresses_weather_callback())
	{
		g_main_game_level_complete_callback();
	}
}

static bool main_game_goto_next_level_internal(void)
{
	s_mcc_game_options options;
	s_halo_guid next_campaign_map_id;
	wchar_t next_campaign_scenario_path_wide[256];
	next_campaign_scenario_path_wide[0] = L'\0';
	bool changed = false;

	memcpy(&options, game_options_get(), sizeof(options));

	match_assert(THIS_FILE, 1223, options.game_mode==_game_mode_campaign);

	if (options.local_map_id != NONE)
	{
		s_game_results_event_campaign_complete event;
		event.type = 0;
		event.map_id = options.local_map_id;
		game_results_record_event(get_achievement_manager_singleton(), &event, NONE);
	}

	static_cast<s_game_results_context *>(get_achievement_manager_singleton())->finish_180c7e270();

	if (main_game_unknown_180fe4ab0())
	{
		main_game_unknown_181002e40(reinterpret_cast<game_options const *>(&options));
	}

	if (options.campaign_id.is_valid())
	{
		s_halo_guid tmp_id;
		next_campaign_map_id = *main_game_unknown_180ccd9e0(&tmp_id, &options.campaign_id, &options.map_id);

		if (g_external_next_map_override)
		{
			s_halo_guid ext_id;
			long ext_a;
			long ext_size;
			void *ext_ptr;

			if (g_external_next_map_override(&ext_id, &ext_a, &ext_ptr, (unsigned long *)&ext_size))
			{
				next_campaign_map_id = ext_id;
				if (ext_ptr && ext_size)
				{
					g_external_level_data_ptr = ext_ptr;
					g_external_level_data_size = ext_size;
				}

				static c_network_event event;
				if (event.query(_network_event_level_message))
				{
					s_std_string id_str;
					mcc_map_id_to_string(&ext_id, &id_str);
					event.generate("main_game_goto_next_level: external map id: %s", id_str.c_str());
				}
			}
		}

		if (next_campaign_map_id.is_valid())
		{
			char const *scenario_file = NULL;
			if (next_campaign_map_id.is_built_in_map_id())
			{
				char const *level_data = main_game_unknown_180cce680(options.pad_a0[0], legacy_map_id_from_guid(next_campaign_map_id));
				if (level_data)
				{
					scenario_file = level_data + 8;
				}
			}
			else if (!next_campaign_map_id.is_built_in_map_id())
			{
				scenario_file = main_game_unknown_180cce420(&options.campaign_id, &next_campaign_map_id);
			}

			if (scenario_file)
			{
				ascii_to_wide(scenario_file, -1, next_campaign_scenario_path_wide, NUMBEROF(next_campaign_scenario_path_wide));
			}
			else
			{
				s_std_string next_str;
				mcc_map_id_to_string(&next_campaign_map_id, &next_str);
				s_std_string map_str;
				mcc_map_id_to_string(&options.map_id, &map_str);
				s_std_string camp_str;
				mcc_map_id_to_string(&options.campaign_id, &camp_str);
				error(_error_silent, "### ERROR main_game_goto_next_level: unable to retrieve level data for next level (campaign %s map %s next-map %s)",
					camp_str.c_str(), map_str.c_str(), next_str.c_str());
			}
		}
	}

	if (next_campaign_map_id.is_valid() && !wide_string_is_null_or_empty(next_campaign_scenario_path_wide))
	{
		options.local_map_id = legacy_map_id_from_guid(next_campaign_map_id);
		options.map_id = next_campaign_map_id;
		csstrnzcpy(options.scenario_path, next_campaign_scenario_path_wide, NUMBEROF(options.scenario_path));
		options.pad_2b5[0x2c1 - 0x2b5] = 0;

		{
			static c_network_event event;
			if (event.query(_network_event_level_message))
			{
				s_std_string map_str;
				mcc_map_id_to_string(&options.map_id, &map_str);
				event.generate("h2a2: main_game_goto_next_level (%s:%S)", map_str.c_str(), options.scenario_path);
			}
		}

		options.random_seed = generate_random_seed();
		main_game_unknown_180cba6f0(reinterpret_cast<game_options *>(&options));
		main_game_unknown_180cbd760(reinterpret_cast<game_options *>(&options));

		if (!main_game_unknown_181001b20(&options.campaign_id, &next_campaign_map_id, next_campaign_scenario_path_wide, options.players))
		{
			main_game_change(reinterpret_cast<game_options const *>(&options));
		}
		changed = true;
	}

	return changed;
}

void main_game_goto_next_level(void)
{
	main_game_goto_next_level_internal();
}

void main_game_launch_menu(void)
{
	s_mcc_game_options options;

	main_menu_build_game_options(_main_menu_entry_point_default, reinterpret_cast<game_options *>(&options));
	main_game_change_immediate(reinterpret_cast<game_options const *>(&options));
}

bool main_game_load_map(game_options const *options)
{
	s_mcc_game_options const *mcc_options = reinterpret_cast<s_mcc_game_options const *>(options);
	bool success = false;
	bool reload_map = false;
	bool map_loaded = false;

	main_slow_loading_callback();
	main_game_profile_mark("entering main_game_load_map()");

	match_assert(THIS_FILE, 1349, game_options_verify(options));

	{
		e_map_load_status status = _map_load_status_none;

		match_assert(THIS_FILE, 1367, main_game_globals.game_loaded_status ==_game_loaded_status_none);

		if (mcc_options->load_map_securely)
		{
			status = main_load_map_status_secure(reinterpret_cast<s_map_id const *>(&mcc_options->secure_map_id));
		}
		else
		{
			status = main_load_map_status(mcc_options->scenario_path);
		}

		main_slow_loading_callback();
		main_game_profile_mark("after main_load_map_status[_secure]");

		switch (status)
		{
		case _map_load_status_none:
			match_display_assert(THIS_FILE, 1387, false, "cant load halo map", true);
			*(volatile int *)0 = 1;
			/* fall through */
		case _map_load_status_loading:
			match_display_assert(THIS_FILE, 1391, !mcc_options->load_map_securely, "!options->load_map_securely", true);
			map_loaded = main_game_load_blocking(mcc_options->scenario_path);
			break;
		case _map_load_status_loaded:
			map_loaded = true;
			break;
		case _map_load_status_failed_to_load:
			break;
		default:
			match_unreachable(THIS_FILE, 1407);
			break;
		}
	}

	main_slow_loading_callback();
	main_game_profile_mark("after possibly loading the map blocking");

	if (map_loaded)
	{
		main_tag_load_begin(mcc_options->game_mode, NONE, mcc_options->scenario_path);
		main_game_profile_mark("after main_tag_load_begin");
		main_slow_loading_callback();
		main_game_internal_map_load_begin(reload_map);
		main_game_profile_mark("after main_game_internal_map_load_begin");
		main_slow_loading_callback();

		bool done;
		if (mcc_options->load_map_securely)
		{
			done = false;
			for (long attempt = 0; !done; attempt++)
			{
				success = scenario_load_custom(mcc_options->secure_map_id.map_name, attempt, &done);
				main_slow_loading_callback();
			}
		}
		else
		{
			char scenario_path[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, mcc_options->scenario_path, -1, scenario_path, sizeof(scenario_path), NULL, NULL))
			{
				match_assert(THIS_FILE, 1440, false);
			}

			done = false;
			for (long attempt = 0; !done; attempt++)
			{
				success = scenario_load_attempt(scenario_path, attempt, &done);
				main_slow_loading_callback();
			}
		}

		if (success)
		{
			success = main_game_internal_map_load_complete(reload_map, mcc_options->scenario_path);
			main_game_profile_mark("after main_game_internal_map_load_complete");
		}
		else
		{
			main_game_internal_map_load_abort(reload_map);
		}

		main_slow_loading_callback();
		main_tag_load_end();
		main_game_profile_mark("after main_tag_load_end");
	}
	else
	{
		damaged_media_halt_and_display_error();
	}

	match_assert(THIS_FILE, 1475, main_game_globals.game_loaded_status==(success ? _game_loaded_status_map_loaded : _game_loaded_status_none));

	main_slow_loading_callback();
	main_game_profile_mark("leaving main_game_load_map()");

	return success;
}

void main_game_dispose_map_memory_configuration(void)
{
	network_memory_shared_dispose();
	user_interface_memory_dispose();
	saved_game_files_memory_dispose();
	network_webstats_memory_dispose();
	platform_sound_codec_dispose();
	geometry_cache_memory_dispose();
}

void main_game_unload(game_options const *options)
{
	movie_stop();

	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_unload()"));

	if (game_in_progress())
	{
		main_game_unknown_180cea2f0();
		simulation_stop();
		scenario_switch_structure_bsp(NONE);
		game_dispose_from_old_map();
	}

	switch (main_game_globals.game_loaded_status)
	{
	case _game_loaded_status_none:
		break;
	case _game_loaded_status_map_loaded:
	case _game_loaded_status_map_reloading:
		main_game_profile_mark("before main_game_internal_map_unload_begin");
		main_game_internal_map_unload_begin();
		main_game_profile_mark("after main_game_internal_map_unload_begin");
		scenario_unload();
		main_game_internal_map_unload_complete();
		break;
	case _game_loaded_status_pregame:
		main_game_internal_pregame_unload();
		break;
	default:
		match_unreachable(THIS_FILE, 1572);
		break;
	}

	match_assert(THIS_FILE, 1585, main_game_globals.game_loaded_status==_game_loaded_status_none);

	if (options == NULL)
	{
		main_game_dispose_map_memory_configuration();
	}
}

bool main_game_loaded_pregame(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_pregame;
}

bool main_game_loaded_map(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_map_loaded;
}

wchar_t const *main_game_loaded_map_name(void)
{
	match_assert(THIS_FILE, 1612, main_game_loaded_map());

	return main_game_globals.game_loaded_scenario_path;
}

static void main_game_internal_map_load_begin(bool reload_map)
{
	match_assert(THIS_FILE, 1620, main_game_globals.game_loaded_status==(reload_map ? _game_loaded_status_map_reloading : _game_loaded_status_none));

	main_game_globals.game_loaded_status = _game_loaded_status_map_loading;
}

static long main_game_preload_sound_definition(long sound_definition_index)
{
	long count = 0;
	s_cache_file_sound_definition *sound = (s_cache_file_sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);

	if (g_sound_remastered_audio_enabled)
	{
		s_remastered_sound_reference const *override_entry = sound_definition_try_and_get_remastered_sound_reference(sound);
		if (override_entry && override_entry->tag_index != NONE)
		{
			sound_definition_index = override_entry->tag_index;
		}
		else if (sound->flags & 0x400)
		{
			return 0;
		}
	}
	else if (sound->flags & 0x800)
	{
		return 0;
	}

	if (sound_definition_index == NONE)
	{
		return 0;
	}

	sound = (s_cache_file_sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);

	for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(sound); pitch_range_index < pitch_range_count; pitch_range_index++)
	{
		s_cache_file_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

		for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(pitch_range); permutation_index < permutation_count; permutation_index++)
		{
			sound_cache_sound_predict(sound_definition_index, sound_permutation_get_chunk(sound_pitch_range_get_permutation(pitch_range, permutation_index), 0));
			count++;
		}
	}

	return count;
}

long main_game_preload_predicted_resources(tag_block const *predicted_resources, long tag_index)
{
	long count;

	match_assert(THIS_FILE, 1707, predicted_resources);

	count = 0;

	if (tag_index != NONE)
	{
		unsigned long group_tag = reinterpret_cast<s_mcc_cache_file_tag_instance *>(cache_file_tag_instance_get(tag_index))->group_tag;
		if (group_tag == SOUND_DEFINITION_TAG)
		{
			count = main_game_preload_sound_definition(tag_index);
		}
		else if (group_tag == DAMAGE_EFFECT_TAG)
		{
			s_mcc_damage_effect_definition *damage_effect = (s_mcc_damage_effect_definition *)tag_get(DAMAGE_EFFECT_TAG, tag_index);
			match_assert(THIS_FILE, 1723, damage_effect);
			if (damage_effect->sound_index != NONE)
			{
				count = main_game_preload_sound_definition(damage_effect->sound_index);
			}
		}
		else if (group_tag == EFFECT_DEFINITION_TAG)
		{
			s_mcc_effect_definition *effect = (s_mcc_effect_definition *)tag_get(EFFECT_DEFINITION_TAG, tag_index);
			match_assert(THIS_FILE, 1735, effect);

			for (short event_index = 0; event_index < effect->events.count; event_index++)
			{
				s_mcc_effect_event_definition *event = (s_mcc_effect_event_definition *)tag_block_get_element_with_size(&effect->events, event_index, sizeof(s_mcc_effect_event_definition));

				for (short part_index = 0; part_index < event->parts.count; part_index++)
				{
					s_mcc_effect_part_definition *part = (s_mcc_effect_part_definition *)tag_block_get_element_with_size(&event->parts, part_index, sizeof(s_mcc_effect_part_definition));

					if (part->reference.group_tag == SOUND_DEFINITION_TAG)
					{
						count += main_game_preload_sound_definition(part->reference.index);
					}
				}
			}
		}
		else
		{
			match_unreachable(THIS_FILE, 1756);
		}
	}

	return count;
}

long main_game_preload_weapon(long weapon_definition_index)
{
	long count = 0;
	s_mcc_weapon_definition *weapon = (s_mcc_weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon_definition_index);

	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->ready_effect.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->overheated_effect.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->detonation_effect.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->weapon_power_on_effect.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->weapon_power_off_effect.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->pickup_sound.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->zoom_in_sound.index);
	count += main_game_preload_predicted_resources(&weapon->predicted_resources, weapon->zoom_out_sound.index);

	for (short barrel_index = 0; barrel_index < weapon->barrels.count; barrel_index++)
	{
		s_mcc_weapon_barrel_definition *barrel = (s_mcc_weapon_barrel_definition *)tag_block_get_element_with_size(&weapon->barrels, barrel_index, sizeof(s_mcc_weapon_barrel_definition));

		count += main_game_preload_predicted_resources(&weapon->predicted_resources, barrel->damage_effect.index);

		for (short effect_index = 0; effect_index < barrel->firing_effects.count; effect_index++)
		{
			s_mcc_weapon_barrel_firing_effect *firing_effect = (s_mcc_weapon_barrel_firing_effect *)tag_block_get_element_with_size(&barrel->firing_effects, effect_index, sizeof(s_mcc_weapon_barrel_firing_effect));

			count += main_game_preload_predicted_resources(&weapon->predicted_resources, firing_effect->effects[0].index);
			count += main_game_preload_predicted_resources(&weapon->predicted_resources, firing_effect->effects[1].index);
			count += main_game_preload_predicted_resources(&weapon->predicted_resources, firing_effect->effects[2].index);
		}
	}

	for (short trigger_index = 0; trigger_index < weapon->triggers.count; trigger_index++)
	{
		s_mcc_weapon_trigger_definition *trigger = (s_mcc_weapon_trigger_definition *)tag_block_get_element_with_size(&weapon->triggers, trigger_index, sizeof(s_mcc_weapon_trigger_definition));

		count += main_game_preload_predicted_resources(&weapon->predicted_resources, trigger->charging_effect.index);
	}

	return count;
}

bool main_game_preload_sound(long index, bool *error)
{
	bool result = false;

	*error = false;

	if (is_dedicated_server())
	{
		return false;
	}

	if (index == 0)
	{
		memset(&main_game_preload_weapon_iterator, 0, sizeof(main_game_preload_weapon_iterator));
		tag_iterator_new(reinterpret_cast<tag_iterator *>(&main_game_preload_weapon_iterator), WEAPON_DEFINITION_TAG);
		main_game_preload_weapon_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&main_game_preload_weapon_iterator));

		while (async_work_list_get_count() < 128 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&main_game_preload_weapon_iterator));
		}

		return true;
	}

	while (async_work_list_get_count() > 64 && async_category_in_queue(_async_category_cache_file_sound))
	{
		sleep(10);
	}

	if (main_game_preload_weapon_index != NONE)
	{
		while (async_work_list_get_count() < 64 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&main_game_preload_weapon_iterator));
		}
	}

	result = async_work_list_get_count() > 0 && async_category_in_queue(_async_category_cache_file_sound);

	return main_game_preload_weapon_index != NONE || result;
}

sound_class_definition const *sound_class_get(sound_definition const *sound);
e_language get_active_language();
long sound_cache_file_get_extra_info_count();
static inline long sound_definition_get_extra_info_count()
{
	return sound_cache_file_get_extra_info_count();
}

struct s_main_game_sound_extra_info
{
	tag_block encoded_dialogue_section;
	geometry_block_info block_info[9];
};
static_assert(sizeof(s_main_game_sound_extra_info) == 0x14C, "sound extra info");

struct s_preload_sound_extra_info
{
	long sound_index;
	long geometry_block_offset;
};

extern long number_of_extra_info;
extern long next_extra_info_index;
extern s_preload_sound_extra_info *extra_info_array;

static int compare_sound_extra_info_entries(void const *a, void const *b)
{
	return ((s_preload_sound_extra_info const *)a)->geometry_block_offset - ((s_preload_sound_extra_info const *)b)->geometry_block_offset;
}


// The original protects the local tag iterator with a stack cookie.
#pragma strict_gs_check(push, on)
bool main_game_preload_sound_extra_info(long index, bool *error)
{
	*error = false;
	if (is_dedicated_server())
	{
		return false;
	}

	if (index == 0)
	{
		tag_iterator iterator;
		number_of_extra_info = 0;
		tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);
		for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			sound_definition *definition = sound_definition_get(tag_index);
			match_assert(THIS_FILE, 1905, definition);
			if (sound_class_get(definition)->is_speech())
			{
				number_of_extra_info++;
			}
		}

		match_assert(THIS_FILE, 1912, number_of_extra_info <= sound_definition_get_extra_info_count());
		if (number_of_extra_info)
		{
			extra_info_array = (s_preload_sound_extra_info *)match_malloc(THIS_FILE, 1916, sizeof(s_preload_sound_extra_info) * number_of_extra_info);
			tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);
			long data_index_in_array = 0;
			for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
			{
				sound_definition *definition = sound_definition_get(tag_index);
				match_assert(THIS_FILE, 1928, definition);
				if (sound_class_get(definition)->is_speech())
				{
					s_main_game_sound_extra_info *extra_info = (s_main_game_sound_extra_info *)sound_definition_try_and_get_extra_info(definition);
					match_assert(THIS_FILE, 1931, extra_info);
					s_preload_sound_extra_info entry;
					entry.sound_index = tag_index;
					entry.geometry_block_offset = extra_info->block_info[get_active_language()].geometry_block_offset;
					extra_info_array[data_index_in_array++] = entry;
				}
			}
			match_assert(THIS_FILE, 1941, data_index_in_array == number_of_extra_info);
			qsort(extra_info_array, number_of_extra_info, sizeof(s_preload_sound_extra_info), compare_sound_extra_info_entries);
		}
		next_extra_info_index = 0;
	}

	while (next_extra_info_index < number_of_extra_info && async_work_list_get_count() < 128)
	{
		sound_definition *definition = sound_definition_get(extra_info_array[next_extra_info_index].sound_index);
		s_main_game_sound_extra_info *extra_info = (s_main_game_sound_extra_info *)sound_definition_try_and_get_extra_info(definition);
		geometry_cache_block_precache(&extra_info->block_info[get_active_language()], true);
		next_extra_info_index++;
	}

	while (async_work_list_get_count() > 64 && async_category_in_queue(_async_category_cache_file_geometry))
	{
		sleep(2);
	}

	bool result = async_work_list_get_count() > 0 && async_category_in_queue(_async_category_cache_file_geometry);
	if (extra_info_array && (!result || next_extra_info_index >= number_of_extra_info))
	{
		match_free(THIS_FILE, 1972, extra_info_array);
		extra_info_array = NULL;
	}

	return result;
}
#pragma strict_gs_check(pop)

static bool main_game_internal_map_load_complete(bool reload_map, wchar_t const *scenario_path)
{
	bool success = true;

	match_assert(THIS_FILE, 1988, main_game_globals.game_loaded_status==_game_loaded_status_map_loading);

	if (!reload_map)
	{
		long index;

		e_language language = get_current_language();
		reinterpret_cast<s_mcc_game_globals *>(scenario_get_game_globals())->language_packs[language].load_data(get_current_text_language());
		geometry_cache_open();
		main_game_profile_mark("before texture_cache_open");
		success = success && texture_cache_open();
		main_game_profile_mark("after texture_cache_open");

		for (index = 0; success; index++)
		{
			bool error = false;

			if (!texture_cache_preload(index, &error))
			{
				break;
			}

			if (error)
			{
				if (main_game_launch_state().multiplayer_load_in_progress)
				{
					break;
				}
				success = false;
			}

			main_slow_loading_callback();
		}

		main_game_profile_mark("after done loading textures");

		if (success)
		{
			s_mcc_tag_iterator iterator;
			long tag_index;
			s_mcc_scenario *scenario = reinterpret_cast<s_mcc_scenario *>(global_scenario);

			main_game_profile_mark("before bsp preload");
			for (long structure_bsp_index = 0; structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
			{
				s_mcc_scenario_structure_bsp_reference *reference = (s_mcc_scenario_structure_bsp_reference *)tag_block_get_element_with_size(
					&match_assert_return(THIS_FILE, 2043, scenario)->structure_bsp_references, structure_bsp_index, sizeof(s_mcc_scenario_structure_bsp_reference));

				if (scenario_structure_bsp_load((short)structure_bsp_index, reference, true))
				{
					structure_bsp_fixup(reference->structure_bsp_index);
				}
				else
				{
					success = false;
				}

				main_slow_loading_callback();
			}
			main_game_profile_mark("after bsp preload");

			main_game_profile_mark("before render model preload");
			tag_iterator_new(reinterpret_cast<tag_iterator *>(&iterator), RENDER_MODEL_DEFINITION_TAG);
			for (tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)); tag_index != NONE; tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)))
			{
				s_mcc_render_model_definition *render_model = (s_mcc_render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

				for (long section_index = 0; section_index < render_model->sections.count; section_index++)
				{
					s_mcc_render_model_section *section = (s_mcc_render_model_section *)tag_block_get_element_with_size(
						&render_model->sections, section_index, sizeof(s_mcc_render_model_section));
					geometry_cache_block_load_tracked(&section->block_info);
				}

				if (render_model->prt_info.count > 0)
				{
					s_mcc_render_model_prt_info *prt = (s_mcc_render_model_prt_info *)tag_block_get_element_with_size(
						&render_model->prt_info, 0, sizeof(s_mcc_render_model_prt_info));
					geometry_cache_block_load_tracked(&prt->block_info);
				}

				main_slow_loading_callback();
			}
			main_game_profile_mark("after render model preload");

			main_game_profile_mark("before weather preload");
			tag_iterator_new(reinterpret_cast<tag_iterator *>(&iterator), WEATHER_SYSTEM_DEFINITION_TAG);
			for (tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)); tag_index != NONE; tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)))
			{
				s_mcc_weather_system *weather_system = (s_mcc_weather_system *)tag_get(WEATHER_SYSTEM_DEFINITION_TAG, tag_index);
				if (weather_system->particle_systems.count > 0)
				{
					s_mcc_particle_system_lite *particle_system = (s_mcc_particle_system_lite *)tag_block_get_element_with_size(
						&weather_system->particle_systems, 0, sizeof(s_mcc_particle_system_lite));
					geometry_cache_block_load_tracked(&particle_system->block_info);
					main_slow_loading_callback();
				}
			}
			main_game_profile_mark("after weather preload");

			if (!is_dedicated_server())
			{
				main_game_profile_mark("before particle model preload");
				tag_iterator_new(reinterpret_cast<tag_iterator *>(&iterator), PARTICLE_MODEL_DEFINITION_TAG);
				for (tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)); tag_index != NONE; tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)))
				{
					s_mcc_particle_model_definition *particle_model = (s_mcc_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, tag_index);

					if (particle_model->loaded_in_cache() && particle_model->index_data.count != 0 &&
						(particle_model->index_buffer_index == NONE || particle_model->index_buffer_index == 0))
					{
						void *data = tag_block_get_data_inline(&particle_model->index_data);
						if (data)
						{
							rasterizer_index_buffer_new(particle_model->index_data.count, data, &particle_model->index_buffer_index);
						}
					}

					main_slow_loading_callback();
				}
				main_game_profile_mark("after particle model preload");
			}
		}

		if (success)
		{
			main_game_profile_mark("before shader preload");
			for (long shader_index = 0; rasterizer_shader_preload(shader_index); shader_index++)
			{
				main_slow_loading_callback();
			}
			main_game_profile_mark("after shader preload");
			sound_cache_open();
		}

		main_game_profile_mark("before pcm preload");
		for (index = 0; success; index++)
		{
			bool error = false;

			main_slow_loading_callback();
			if (!main_game_preload_sound(index, &error) || error)
			{
				break;
			}
		}
		main_game_profile_mark("after pcm preload");

		main_game_profile_mark("before speech data preload");
		for (index = 0; success; index++)
		{
			bool error = false;

			main_slow_loading_callback();
			if (!main_game_preload_sound_extra_info(index, &error) || error)
			{
				break;
			}
		}
		main_game_profile_mark("after speech data preload");
	}

	if (!success)
	{
		main_game_globals.game_loaded_status = _game_loaded_status_none;
	}
	else
	{
		main_game_globals.game_loaded_status = _game_loaded_status_map_loaded;
		csstrnzcpy(main_game_globals.game_loaded_scenario_path, scenario_path, NUMBEROF(main_game_globals.game_loaded_scenario_path));
	}

	return success;
}

static void main_game_internal_map_load_abort(bool reload_map)
{
	match_assert(THIS_FILE, 2192, main_game_globals.game_loaded_status==_game_loaded_status_map_loading || (reload_map && main_game_globals.game_loaded_status==_game_loaded_status_map_reloading));

	if (reload_map)
	{
		sound_cache_close();
		texture_cache_close();
		geometry_cache_close();
		reinterpret_cast<s_mcc_game_globals *>(scenario_get_game_globals())->language_packs[get_current_language()].unload_data();
		scenario_unload();
	}

	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static void main_game_internal_map_unload_begin(void)
{
	match_assert(THIS_FILE, 2220, main_game_globals.game_loaded_status==_game_loaded_status_map_loaded);

	if (!is_dedicated_server())
	{
		s_mcc_tag_iterator iterator;
		csmemset(&iterator, 0, sizeof(iterator));
		tag_iterator_new(reinterpret_cast<tag_iterator *>(&iterator), PARTICLE_MODEL_DEFINITION_TAG);
		for (long tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)); tag_index != NONE; tag_index = tag_iterator_next(reinterpret_cast<tag_iterator *>(&iterator)))
		{
			s_mcc_particle_model_definition *particle_model = (s_mcc_particle_model_definition *)tag_get(PARTICLE_MODEL_DEFINITION_TAG, tag_index);
			if (particle_model->loaded_in_cache())
			{
				if (particle_model->index_buffer_index != NONE)
				{
					rasterizer_index_buffer_delete(particle_model->index_buffer_index);
					particle_model->index_buffer_index = NONE;
				}
			}
		}
	}

	sound_cache_close();
	main_game_profile_mark("after sound_cache_close");
	texture_cache_close();
	main_game_profile_mark("after texture_cache_close");
	geometry_cache_close();
	main_game_profile_mark("after geometry_cache_close");
	reinterpret_cast<s_mcc_game_globals *>(scenario_get_game_globals())->language_packs[get_current_language()].unload_data();
	main_game_profile_mark("after unloading language pack");

	main_game_globals.game_loaded_status = _game_loaded_status_map_unloading;
	csstrnzcpy(main_game_globals.game_loaded_scenario_path, L"", NUMBEROF(main_game_globals.game_loaded_scenario_path));
}

static void main_game_internal_map_unload_complete(void)
{
	match_assert(THIS_FILE, 2264, main_game_globals.game_loaded_status==_game_loaded_status_map_unloading);

	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

static bool main_game_internal_pregame_load(void)
{
	bool success = true;

	match_assert(THIS_FILE, 2280, main_game_globals.game_loaded_status==_game_loaded_status_none);

	success = success && texture_cache_open_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_pregame;

	return success;
}

void main_game_internal_pregame_unload(void)
{
	match_assert(THIS_FILE, 2297, main_game_globals.game_loaded_status==_game_loaded_status_pregame);

	texture_cache_close_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

bool map_memory_configuration_is_campaign(e_map_memory_configuration configuration)
{
	bool campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_online_coop_campaign:
	case _map_memory_configuration_campaign:
	case _map_memory_configuration_coop_campaign:
		campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
		campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 2330);
		break;
	}

	return campaign;
}

bool map_memory_configuration_is_coop_campaign(e_map_memory_configuration configuration)
{
	bool coop_campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_coop_campaign:
	case _map_memory_configuration_coop_campaign:
		coop_campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_campaign:
		coop_campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 2356);
		break;
	}

	return coop_campaign;
}

bool map_memory_configuration_is_online_campaign(e_map_memory_configuration configuration)
{
	bool online_campaign = false;

	switch (configuration)
	{
	case _map_memory_configuration_online_campaign:
	case _map_memory_configuration_online_coop_campaign:
		online_campaign = true;
		break;
	case _map_memory_configuration_none:
	case _map_memory_configuration_multiplayer:
	case _map_memory_configuration_campaign:
	case _map_memory_configuration_coop_campaign:
		online_campaign = false;
		break;
	default:
		match_unreachable(THIS_FILE, 2382);
		break;
	}

	return online_campaign;
}

static void main_game_configure_map_memory(game_options const *options)
{
	e_map_memory_configuration desired_memory_configuration = compute_desired_map_memory_configuration(options);

	if (main_game_globals.map_memory_configuration != desired_memory_configuration)
	{
		if (main_game_globals.map_memory_configuration > _map_memory_configuration_none)
		{
			for (long index = 0; index < NUMBEROF(map_memory_configuration_procs); index++)
			{
				if (map_memory_configuration_procs[index].dispose)
				{
					map_memory_configuration_procs[index].dispose();
				}
			}
		}

		main_game_globals.map_memory_configuration = desired_memory_configuration;

		for (long index = 0; index < NUMBEROF(map_memory_configuration_procs); index++)
		{
			if (map_memory_configuration_procs[index].initialize)
			{
				map_memory_configuration_procs[index].initialize(desired_memory_configuration);
			}
		}
	}
}

static e_map_memory_configuration compute_desired_map_memory_configuration(game_options const *options_param)
{
	s_mcc_game_options const *options = reinterpret_cast<s_mcc_game_options const *>(options_param);
	e_map_memory_configuration desired_memory_configuration = _map_memory_configuration_multiplayer;

	if (options && options->game_mode == _game_mode_campaign)
	{
		switch (options->game_simulation)
		{
		case _game_simulation_distributed_client:
		case _game_simulation_distributed_server:
			break;
		default:
			if (main_game_unknown_180fe4ab0())
			{
				desired_memory_configuration = options->campaign_is_cooperative ? _map_memory_configuration_online_coop_campaign : _map_memory_configuration_online_campaign;
				break;
			}

			if (options->campaign_is_cooperative)
			{
				desired_memory_configuration = _map_memory_configuration_coop_campaign;
			}
			else
			{
				desired_memory_configuration = _map_memory_configuration_campaign;
			}
			break;
		}
	}

	return desired_memory_configuration;
}

void main_game_load_panic(void)
{
	bool recovered = false;

	main_game_unload(NULL);

	match_assert(THIS_FILE, 2533, !main_game_loaded_map() && !main_game_loaded_pregame());

	if (debug_load_panic_to_main_menu)
	{
		static bool recursion_lock = false;

		if (recursion_lock)
		{
			error(_error_log, "### ERROR main_game_load_panic: recursion lock triggered (we must have failed to load the main menu from a panic state)");
		}
		else
		{
			s_mcc_game_options options;

			recursion_lock = true;
			main_menu_build_game_options(_main_menu_entry_point_default, reinterpret_cast<game_options *>(&options));
			main_game_change_immediate(shell_get_game_engine() ? NULL : reinterpret_cast<game_options const *>(&options));

			match_assert(THIS_FILE, 2566, main_game_loaded_map() || main_game_loaded_pregame());

			recursion_lock = false;
			recovered = true;
		}
	}

	if (!recovered)
	{
		error(_error_log, "### ERROR main game load failed, unable to recover, aborting to pregame");
		main_game_internal_pregame_load();
		main_halt_and_display_errors();
	}

	match_assert(THIS_FILE, 2582, main_game_loaded_map() || main_game_loaded_pregame());
}

void main_game_launch_set_map_name(char const *map_name)
{
	match_assert(THIS_FILE, 2607, map_name);

	if (!ascii_to_wide(map_name, -1, main_game_launch_state().launch_game_options.scenario_path, NUMBEROF(main_game_launch_state().launch_game_options.scenario_path)))
	{
		match_assert(THIS_FILE, 2611, false);
	}
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 2595, difficulty>=0 && difficulty<k_campaign_difficulty_levels_count);

	main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
	main_game_launch_state().launch_game_options.campaign_difficulty = (short)difficulty;
}

void main_game_launch_set_coop_player_count(long coop_player_count)
{
	if (coop_player_count >= 1 && coop_player_count <= k_maximum_cooperative_players)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
		main_game_launch_state().launch_game_options.campaign_is_cooperative = coop_player_count > 1;
		main_game_launch_state().launch_player_count = coop_player_count;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_coop_player_count: invalid player count %d (must be from 1-%d)", coop_player_count, k_maximum_cooperative_players);
	}
}

void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count)
{
	if (splitscreen_count >= 1 && splitscreen_count <= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_multiplayer;
		main_game_launch_state().launch_player_count = splitscreen_count;

		if (main_game_launch_state().launch_game_options.game_variant.game_engine_index == _game_engine_type_none)
		{
			build_default_game_variant(reinterpret_cast<s_game_variant *>(&main_game_launch_state().launch_game_options.game_variant), _game_variant_type_slayer);
			main_game_launch_state().launch_game_options.game_variant.round_time_limit = 0;
		}
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
}

void main_game_launch_set_multiplayer_variant(char const *variant_name)
{
	struct
	{
		char const *name;
		e_game_variant_type type;
	} variant_pairs[] =
	{
		{ "slayer", _game_variant_type_slayer },
		{ "oddball", _game_variant_type_oddball },
		{ "juggernaut", _game_variant_type_juggernaut },
		{ "medic", (e_game_variant_type)_mcc_game_variant_type_medic },
		{ "vip", (e_game_variant_type)_mcc_game_variant_type_vip },
		{ "infection", (e_game_variant_type)_mcc_game_variant_type_infection },
		{ "headhunter", (e_game_variant_type)_mcc_game_variant_type_headhunter },
		{ "king", _game_variant_type_king },
		{ "ctf", _game_variant_type_ctf },
		{ "invasion", _game_variant_type_assault },
		{ "territories", _game_variant_type_territories }
	};
	long variant_count = NUMBEROF(variant_pairs);
	long variant_index;

	for (variant_index = 0; variant_index < variant_count; variant_index++)
	{
		if (strcmp_debug(variant_name, variant_pairs[variant_index].name) == 0)
		{
			break;
		}
	}

	if (variant_index == variant_count)
	{
		error(_error_silent, "invalid variant name [%s] provided, defaulting to slayer", variant_name);
		build_default_game_variant(reinterpret_cast<s_game_variant *>(&main_game_launch_state().launch_game_options.game_variant), _game_variant_type_slayer);
	}
	else
	{
		build_default_game_variant(reinterpret_cast<s_game_variant *>(&main_game_launch_state().launch_game_options.game_variant), variant_pairs[variant_index].type);
	}

	main_game_launch_state().launch_game_options.game_variant.round_time_limit = 0;
	main_game_launch_state().launch_game_options.game_mode = _game_mode_multiplayer;
}

void main_game_launch_set_initial_structure_bsp_index(long structure_bsp_index)
{
	main_game_launch_state().launch_game_options.initial_bsp_index = (short)structure_bsp_index;
}

void main_game_launch_set_tick_rate(long tick_rate)
{
	main_game_launch_state().launch_game_options.game_tick_rate = (short)tick_rate;
}

void main_game_launch_randomize_seed(void)
{
	main_game_launch_state().launch_game_options.random_seed = generate_random_seed();
}

void main_game_launch_legacy(char const *map_name)
{
	damaged_media_clear_error();
	main_game_launch(map_name);
}

void main_game_launch(char const *map_name)
{
	bool valid_game = true;

	cache_file_map_clear_all_failures();
	main_game_launch_set_map_name(map_name);

	if (network_life_cycle_get_state())
	{
		network_life_cycle_end();
	}

	switch (main_game_launch_state().launch_game_options.game_mode)
	{
	case _game_mode_campaign:
		{
			main_game_launch_state().launch_game_options.campaign_difficulty =
				main_game_launch_state().launch_game_options.campaign_difficulty < 0 ? 0 :
				(main_game_launch_state().launch_game_options.campaign_difficulty > k_campaign_difficulty_levels_count - 1 ? k_campaign_difficulty_levels_count - 1 :
				main_game_launch_state().launch_game_options.campaign_difficulty);

			if (main_game_launch_state().launch_game_options.campaign_is_cooperative)
			{
				long count = main_game_launch_state().launch_player_count;
				if (count < 1)
				{
					count = 1;
				}
				else if (count > k_maximum_cooperative_players)
				{
					count = k_maximum_cooperative_players;
				}
				main_game_launch_state().launch_player_count = count;
			}
			else
			{
				main_game_launch_state().launch_player_count = 1;
			}
		}
		break;
	case _game_mode_multiplayer:
		{
			long count = main_game_launch_state().launch_player_count;
			if (count < 1)
			{
				count = 1;
			}
			else if (count > MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
			{
				count = MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
			}
			main_game_launch_state().launch_player_count = count;
		}
		break;
	default:
		error(_error_silent, "main_game_launch: unknown game mode %d!", main_game_launch_state().launch_game_options.game_mode);
		valid_game = false;
		break;
	}

	if (valid_game)
	{
		main_game_launch_state().launch_game_options.pad_2b5[0x2bc - 0x2b5] = 1;
		game_options_setup_default_players(main_game_launch_state().launch_player_count, reinterpret_cast<game_options *>(&main_game_launch_state().launch_game_options));
		main_game_change(reinterpret_cast<game_options const *>(&main_game_launch_state().launch_game_options));
	}
}

void main_menu_launch(void)
{
	if (main_menu_launched_from_startup && (!main_game_unknown_180c84f60() || reinterpret_cast<s_mcc_game_options const *>(game_options_get())->map_id.is_built_in_map_id()))
	{
		main_game_unknown_180fe1b40(120000);
		main_menu_launch_internal(_main_menu_entry_point_startup);
		main_menu_launched_from_startup = false;
	}
	else
	{
		if (main_game_unknown_180c84f60())
		{
			s_mcc_game_options const *options = reinterpret_cast<s_mcc_game_options const *>(game_options_get());
			if (!options->map_id.is_built_in_map_id() && options->map_id.is_valid())
			{
				main_menu_launch_internal(_main_menu_entry_point_postgame);
				return;
			}
		}
		main_menu_launch_internal(_main_menu_entry_point_default);
	}
}

void main_menu_launch_from_startup(void)
{
	main_menu_launch_internal(_main_menu_entry_point_startup);
}

void main_menu_launch_postgame(void)
{
	main_menu_launch_internal(_main_menu_entry_point_postgame);
}

void main_menu_launch_end_game(void)
{
	main_menu_launch_internal(_main_menu_entry_point_end_game);
}

void main_menu_launch_coop_lobby(void)
{
	main_menu_launch_internal(_main_menu_entry_point_coop_lobby);
}

static bool main_game_start(game_options const *options_param)
{
	s_mcc_game_options const *options = reinterpret_cast<s_mcc_game_options const *>(options_param);
	bool success = false;

	main_game_profile_mark("entering main_game_start()");
	game_initialize_for_new_map(options_param);
	game_create_objects();
	game_create_players();
	static_cast<s_game_results_context *>(get_achievement_manager_singleton())->init_180c7e340(options_param);

	if (scenario_switch_initial_structure_bsp(options->initial_bsp_index))
	{
		game_start();
		game_create_ai();
		success = true;
	}
	else
	{
		game_dispose_from_old_map();
	}

	main_game_profile_mark("leaving main_game_start()");

	return success;
}

static bool main_game_load_blocking(wchar_t const *scenario_path)
{
	bool success = main_game_internal_pregame_load();

	success = success && main_load_map(scenario_path, _map_load_type_immediate);
	main_game_internal_pregame_unload();

	return success;
}

static void main_menu_build_game_options(e_main_menu_entry_point entry_point, game_options *options_param)
{
	s_mcc_game_options *options = reinterpret_cast<s_mcc_game_options *>(options_param);

	game_options_new(options_param);
	options->game_mode = _game_mode_ui_shell;
	csstrnzcpy(options->scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options->scenario_path));
	options->sub_618.main_menu_entry_point = entry_point;
	game_options_setup_default_players(1, options_param);
}

static void main_menu_launch_internal(e_main_menu_entry_point entry_point)
{
	if (g_main_menu_launch_override && g_main_menu_launch_override())
	{
		return;
	}

	if (game_in_progress() && game_is_ui_shell())
	{
		user_interface_enter_game_shell(entry_point);
	}
	else
	{
		s_mcc_game_options options;

		main_menu_build_game_options(entry_point, reinterpret_cast<game_options *>(&options));
		main_game_change(reinterpret_cast<game_options const *>(&options));
	}
}

void main_slow_loading_callback(void)
{
	main_game_profile_mark("main_slow_loading_callback");
	shell_idle_while_loading();
}

void loading_screen_fade_to_white(void)
{
	main_game_globals.loading_screen_fade_to_white = true;
}

void map_profile_set_disabled(bool disabled)
{
	main_game_profile_disabled = disabled;
}

void main_game_profile_start(void)
{
	if (!main_game_profile_disabled)
	{
		if (main_game_profile_file)
		{
			error(_error_silent, "map_profile: failed to call map_profile_end_map_loading before map_profile_start_map_loading");
			main_game_profile_stop(true);
		}
		main_game_profile_start_time = GetTickCount64();
	}
}

static void main_game_profile_mark(char const *description)
{
	if (!main_game_profile_disabled && description && description[0])
	{
		if (!main_game_profile_file)
		{
			if (main_game_profile_open_failed)
			{
				return;
			}

			c_static_string<256> path;
			build_report_path(path, "map_profile.txt", true);
			errno_t err = fopen_s(&main_game_profile_file, path.get_string(), "w");
			if (err != 0)
			{
				main_game_profile_open_failed = true;
				error(_error_log, "map_profile: failed to open %s 0x%08X for marker %s", path.get_string(), err, description);
			}
			if (!main_game_profile_file)
			{
				return;
			}
		}

		unsigned __int64 elapsed = GetTickCount64() - main_game_profile_start_time;
		real seconds = (real)elapsed / 1000.0f;
		fprintf_s(main_game_profile_file, "%8.3f: %s\n", seconds, description);
	}
}

void main_game_profile_stop(bool success)
{
	if (!main_game_profile_disabled || main_game_profile_file)
	{
		if (main_game_profile_file)
		{
			if (!success)
			{
				fprintf_s(main_game_profile_file, "MAP_LOAD_SUCCESS=FALSE\n");
			}
			fclose(main_game_profile_file);
			main_game_profile_file = NULL;
		}
		main_game_profile_open_failed = false;
	}
}

void h2a2_debug_log(char const *category, char const *message, bool important)
{
	long level = important ? 0 : 2;
	if (category && category[0])
	{
		NETWORK_EVENT((e_network_event_level)level, ("h2a2:debug_log:%s: %s", category, message));
	}
	else
	{
		NETWORK_EVENT((e_network_event_level)level, ("h2a2:debug_log: %s", message));
	}
}

bool h2a2_exit_requested(void)
{
	long reason = game_get_return_to_menu_reason();
	if (reason == 11)
	{
		shell_set_restart_override(game_is_server() ? 2 : 1, 0);
	}
	else if (reason == 12)
	{
		shell_set_restart_override(7, 0);
	}
	NETWORK_EVENT(_network_event_level_message, ("h2a2: ******************h2a2_exit_requested %d %d*************************", reason, shell_get_restart_override()));
	g_main_game_exit_requested = true;
	if (!g_main_game_exit_pending)
	{
		if (g_main_game_exit_start_time)
		{
			g_main_game_exit_start_time = 0;
		}
	}
	else if (!g_main_game_exit_start_time && game_is_campaign() && game_is_cooperative() && user_interface_squad_is_leader())
	{
		g_main_game_exit_start_time = system_milliseconds();
		g_main_game_exit_pending = false;
	}
	return true;
}
