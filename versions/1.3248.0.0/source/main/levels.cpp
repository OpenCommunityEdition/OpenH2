#include "mcc/vista.h"

/* ---------- headers */

#define qsort qsort_header_unused
#include "cseries/cseries.h"
#undef qsort
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/user_interface_guide.h"
#endif
#define levels_get_campaign_id_from_path levels_get_campaign_id_from_path_legacy_unused
#define levels_get_map_id_from_path levels_get_map_id_from_path_legacy_unused
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/map_manager.h"
#undef levels_get_campaign_id_from_path
#undef levels_get_map_id_from_path
#include "main/levels_constants.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <string.h>
#include <windows.h>

#undef memcpy
#undef memset
#undef strlen

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\levels.cpp"

enum
{
	k_maximum_campaigns = 2,
	k_maximum_campaign_levels = 64,
	k_maximum_campaign_insertions = 64,
	k_maximum_multiplayer_levels = 50,
	k_maximum_campaign_map_ids = 64,
	k_maximum_level_patches = 64
};

/* ---------- types */

/* nothing in the tools fills these; the names are guesses */
struct s_level_patch
{
	e_map_id map_id;
	unsigned long checksum;
};

struct s_map_and_insertion_point
{
	short map_id;
	short insertion_point;
};

struct s_halo_guid
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	unsigned char data4[8];

	s_halo_guid(void);
};
static_assert(sizeof(s_halo_guid) == 0x10, "s_halo_guid");

struct s_mcc_map_id
{
	bool is_valid(void) const;
};

struct s_campaign_level_id
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	// Preserve the 4-byte alignment of the GUID and compare its last eight bytes in order.
	struct s_guid_tail
	{
		unsigned long first;
		unsigned long second;

		unsigned char operator[](size_t index) const
		{
			return reinterpret_cast<unsigned char const *>(this)[index];
		}
	} data4;

	s_campaign_level_id(void);
	bool is_null(void) const;
	bool is_valid_wrap(void) const;
	bool is_built_in_map_id(void) const;
	bool operator==(s_campaign_level_id const &other) const;
	s_map_and_insertion_point to_pair_wrap(void) const;
};
static_assert(sizeof(s_campaign_level_id) == 0x10, "s_campaign_level_id");

struct s_mcc_level_handle_datum
{
	short identifier;
	unsigned short flags;
	s_campaign_level_id map_id;
};
static_assert(sizeof(s_mcc_level_handle_datum) == 0x14, "s_mcc_level_handle_datum");

struct s_campaign_datum
{
	short identifier;
	unsigned char pad2;
	unsigned char map_count;
	s_campaign_level_id campaign_id;
	s_campaign_level_id mcc_map_ids[k_maximum_campaign_map_ids];
};
static_assert(sizeof(s_campaign_datum) == 0x414, "s_campaign_datum");

struct s_level_datum
{
	short identifier;
	unsigned short flags;
	s_campaign_level_id map_id;
	wchar_t name[32];
	char scenario_file[k_level_path_length];
	char image_file[k_level_path_length];
	long map_id_unused;
	unsigned char maximum_teams[k_level_game_engine_count];
};
static_assert(sizeof(s_level_datum) == 0x268, "s_level_datum");

struct s_campaign_insertion_datum
{
	short identifier;
	short insertion_count;
	s_campaign_level_id map_id;
	unsigned char pad14[0x0c];
};
static_assert(sizeof(s_campaign_insertion_datum) == 0x20, "s_campaign_insertion_datum");

struct s_blf_chunk_campaign;
struct s_blf_chunk_scenario;
struct s_critical_section;

struct c_external_host
{
	virtual void v000() = 0;
	virtual void v008() = 0;
	virtual void v010() = 0;
	virtual void v018() = 0;
	virtual void v020() = 0;
	virtual void v028() = 0;
	virtual void v030() = 0;
	virtual void v038() = 0;
	virtual void v040() = 0;
	virtual void v048() = 0;
	virtual void v050() = 0;
	virtual void v058() = 0;
	virtual void v060() = 0;
	virtual void v068() = 0;
	virtual void v070() = 0;
	virtual void v078() = 0;
	virtual void v080() = 0;
	virtual bool get_campaign_data(s_campaign_level_id const *campaign_id, void **out_data, unsigned long *out_size) = 0;
	virtual bool get_scenario_data(s_campaign_level_id const *map_id, void **out_data, unsigned long *out_size) = 0;
	virtual void v098() = 0;
	virtual void v0a0() = 0;
	virtual void v0a8() = 0;
	virtual void v0b0() = 0;
	virtual void v0b8() = 0;
	virtual void v0c0() = 0;
	virtual void v0c8() = 0;
	virtual void v0d0() = 0;
	virtual void v0d8() = 0;
	virtual void v0e0() = 0;
	virtual void v0e8() = 0;
	virtual void v0f0() = 0;
	virtual void v0f8() = 0;
	virtual void v100() = 0;
	virtual void v108() = 0;
	virtual void v110() = 0;
	virtual void v118() = 0;
	virtual void v120() = 0;
	virtual void v128() = 0;
	virtual void v130() = 0;
	virtual void v138() = 0;
	virtual void v140() = 0;
	virtual void v148() = 0;
	virtual void v150() = 0;
	virtual void v158() = 0;
	virtual void v160() = 0;
	virtual void v168() = 0;
	virtual void v170() = 0;
	virtual void v178() = 0;
	virtual void v180() = 0;
	virtual void v188() = 0;
	virtual bool get_scenario_path(s_campaign_level_id const *map_id, char *out_path, long max_length) = 0;
};

#pragma pack(push, 1)
struct s_blf_chunk_campaign
{
	unsigned char pad000[0x10];
	s_campaign_level_id campaign_id;
	s_campaign_level_id mcc_map_ids[k_maximum_campaign_map_ids];
	wchar_t name[k_level_name_length];
	unsigned char pad460[0xde1 - 0x460];
};
static_assert(sizeof(s_blf_chunk_campaign) == 0xde1, "s_blf_chunk_campaign");
static_assert(__builtin_offsetof(s_blf_chunk_campaign, campaign_id) == 0x10, "campaign_id");
static_assert(__builtin_offsetof(s_blf_chunk_campaign, mcc_map_ids) == 0x20, "mcc_map_ids");
static_assert(__builtin_offsetof(s_blf_chunk_campaign, name) == 0x420, "name");

struct s_blf_chunk_scenario
{
	unsigned char pad000[0x0c];
	unsigned long flags;
	s_campaign_level_id map_id;
	char scenario_file[k_level_path_length];
	unsigned char maximum_teams[k_level_game_engine_count];
	wchar_t name[k_level_name_length];
	unsigned char pad170[0x200];
	unsigned char insertions[12][8];
	unsigned char pad3d0[0x911 - 0x3d0];
};
static_assert(sizeof(s_blf_chunk_scenario) == 0x911, "s_blf_chunk_scenario");
#pragma pack(pop)

enum e_enumeration_state
{
	_enumeration_state_begin = 0,
	_enumeration_state_processing,
	_enumeration_state_done
};

struct s_levels_enumeration_task
{
	e_enumeration_state state;
	unsigned long pad004;
	s_find_file_data *find_file_data;
};

struct s_level_globals
{
	s_data_array *campaigns;
	s_data_array *campaign_levels;
	s_data_array *campaign_insertions;
	s_data_array *multiplayer_levels;
	long enumeration_task_id;
	s_find_file_data enumeration_find_file_data;
	bool volatile enumeration_complete;
	bool enumeration_started;
	bool initialized;
	unsigned char pad4ff[0x29];
	char const *campaign_extension;
	char const *mapinfo_extension;

	bool enumeration_in_progress(void) const
	{
		return enumeration_task_id != INVALID_ASYNC_TASK_ID && !enumeration_complete;
	}
};
static_assert(sizeof(s_find_file_data) == 0x4d8);
static_assert(sizeof(s_level_globals) == 0x538, "s_level_globals");
static_assert(__builtin_offsetof(s_level_globals, enumeration_task_id) == 0x20, "enumeration_task_id");
static_assert(__builtin_offsetof(s_level_globals, enumeration_complete) == 0x4fc, "enumeration_complete");
static_assert(__builtin_offsetof(s_level_globals, campaign_extension) == 0x528, "campaign_extension");
static_assert(__builtin_offsetof(s_level_globals, mapinfo_extension) == 0x530, "mapinfo_extension");

extern "C" __declspec(dllimport) void __stdcall InitializeCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall DeleteCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall EnterCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall LeaveCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) int __cdecl strcpy_s(char *dest, size_t dest_size, char const *src);
extern "C" __declspec(dllimport) void __cdecl qsort(void *base, size_t num, size_t width, int (__cdecl *compare)(void const *, void const *));
long async_task_add(e_async_priority priority, s_async_task *task, e_async_category category, e_async_completion (*callback)(s_async_task *), char const *name, bool volatile *done);

class c_critical_section_scope
{
public:
	c_critical_section_scope(s_critical_section *section) :
		m_section(section)
	{
		EnterCriticalSection(m_section);
	}

	~c_critical_section_scope(void)
	{
		LeaveCriticalSection(m_section);
	}

private:
	s_critical_section *m_section;
};

template<typename t_char>
struct s_level_path_view
{
	t_char const *path;
	size_t length;
};

/* ---------- externals */

extern c_normal_allocation *g_normal_allocation;
extern s_critical_section *g_level_globals_lock;
extern s_halo_guid const k_empty_campaign_id;
extern s_halo_guid const k_empty_map_id;
extern s_halo_guid g_default_campaign_id;

// The two external views each hold the six-character prefix "ugc://".
extern s_level_path_view<char> const k_ugc_prefix;
extern s_level_path_view<wchar_t> const k_ugc_prefix_wide;

char starts_with_no_case(s_level_path_view<char> path, s_level_path_view<char> prefix);
char starts_with_no_case(s_level_path_view<wchar_t> path, s_level_path_view<wchar_t> prefix);

s_ui_levels_definition *ui_get_level_definitions(void);
s_runtime_levels_definition const *runtime_get_level_definitions(void);
s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index);
s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index);
s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(s_campaign_level_id const *map_id);
void *shell_get_game_engine(void);
// Inferred name for the shell flag that enables the built-in map list.
bool shell_flag_14(void);
bool is_dedicated_server(void);
bool main_unknown_c66_get(void);
bool levels_platform_skip_dvd_enumeration(void);
namespace GameEngineHelpers { extern long get_game_engine_id(void); }
extern char const *mcc_get_campaign_extension(long game_id);
extern char const *mcc_get_mapinfo_extension(long game_id);
extern s_halo_guid const &campaign_id_to_guid(e_campaign_id campaign_id);
extern s_halo_guid legacy_map_id_to_guid(long map_id);
extern void get_builtin_map_and_insertion_point(s_halo_guid const *map_id, s_map_and_insertion_point *out);
extern bool blf_parse_campaign_buffer(void *data, unsigned long size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap);
extern bool blf_parse_scenario_buffer(void *data, unsigned long size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap);

/* ---------- prototypes */

void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id);
void build_multiplayer_map_handles(s_data_array *map_handles);
void levels_load_ugc_scenario(s_campaign_level_id const *map_id);
void levels_load_ugc_campaign(s_campaign_level_id const *campaign_id);
bool levels_begin_dvd_enumeration(void);
e_async_completion levels_dvd_enumeration_callback(s_async_task *task);
s_campaign_datum *add_campaign(s_blf_chunk_campaign const *campaign_chunk, char const *path, bool is_dlc);
s_level_datum *add_level(s_blf_chunk_scenario const *scenario_chunk, char const *path, bool is_dlc);
bool try_and_get_level_datum(s_data_array *levels, s_campaign_level_id const *map_id, s_level_datum *out_level);
char const *find_level_path_by_id(s_data_array *levels, s_campaign_level_id const *map_id);
static bool sort_level_indices(long a, long b, void const *compare_data);
static __declspec(noinline) void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer);
static int __cdecl sort_multiplayer_map(void const *a, void const *b);

inline bool s_campaign_level_id::is_valid_wrap(void) const
{
	return reinterpret_cast<s_mcc_map_id const *>(this)->is_valid();
}

inline s_map_and_insertion_point s_campaign_level_id::to_pair_wrap(void) const
{
	s_map_and_insertion_point pair;
	get_builtin_map_and_insertion_point(reinterpret_cast<s_halo_guid const *>(this), &pair);
	return pair;
}

static inline c_external_host *get_external_host(void)
{
	return reinterpret_cast<c_external_host *>(shell_get_game_engine());
}

/* ---------- globals */

s_data_array *g_multiplayer_map_handles = NULL;
s_data_array *g_single_player_map_handles = NULL;

static s_level_globals g_level_globals;
static s_campaign_runtime_level_definition g_hardcoded_campaign_level_cache;
static s_level_patch g_level_patches[k_maximum_level_patches];

/* ---------- code */

void levels_initialize(void)
{
	memset(&g_level_globals, 0, sizeof(g_level_globals));
	g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
	InitializeCriticalSection(g_level_globals_lock);

	g_level_globals.campaigns = data_new("campaigns", k_maximum_campaigns, sizeof(s_campaign_datum), 0, THIS_FILE, 182, g_normal_allocation);
	match_assert(THIS_FILE, 183, g_level_globals.campaigns!=NULL);

	g_level_globals.campaign_levels = data_new("campaign levels", k_maximum_campaign_levels, sizeof(s_level_datum), 0, THIS_FILE, 185, g_normal_allocation);
	match_assert(THIS_FILE, 186, g_level_globals.campaign_levels!=NULL);

	g_level_globals.campaign_insertions = data_new("campaign insertions", k_maximum_campaign_insertions, sizeof(s_campaign_insertion_datum), 0, THIS_FILE, 188, g_normal_allocation);
	match_assert(THIS_FILE, 189, g_level_globals.campaign_insertions!=NULL);

	g_level_globals.multiplayer_levels = data_new("multiplayer levels", k_maximum_multiplayer_levels, sizeof(s_level_datum), 0, THIS_FILE, 191, g_normal_allocation);
	match_assert(THIS_FILE, 192, g_level_globals.multiplayer_levels!=NULL);

	data_make_valid(g_level_globals.campaigns);
	data_make_valid(g_level_globals.campaign_levels);
	data_make_valid(g_level_globals.campaign_insertions);
	data_make_valid(g_level_globals.multiplayer_levels);

	g_level_globals.campaign_extension = mcc_get_campaign_extension(GameEngineHelpers::get_game_engine_id());
	g_level_globals.mapinfo_extension = mcc_get_mapinfo_extension(GameEngineHelpers::get_game_engine_id());
	if (!g_level_globals.campaign_extension || !g_level_globals.mapinfo_extension)
	{
		match_display_assert(THIS_FILE, 209, false, "mcc file extensions returned nullptr", true);
		g_level_globals.mapinfo_extension = "";
		g_level_globals.campaign_extension = "";
	}

	g_level_globals.enumeration_started = true;
	g_level_globals.initialized = true;

	if (is_dedicated_server() || shell_get_game_engine() != NULL)
	{
		levels_begin_dvd_enumeration();
		while (g_level_globals.enumeration_in_progress())
		{
			if (shell_application_type() == _shell_application_game && g_level_globals.enumeration_started && main_unknown_c66_get())
			{
				if (!g_level_globals.enumeration_in_progress())
				{
					levels_begin_dvd_enumeration();
				}
			}

			if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID && g_level_globals.enumeration_complete == true)
			{
				g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
			}
		}
	}

	match_assert(THIS_FILE, 246, g_single_player_map_handles==NULL);
	g_single_player_map_handles = data_new("level handles", k_maximum_campaign_levels, sizeof(s_mcc_level_handle_datum), 0, THIS_FILE, 247, g_normal_allocation);
	match_assert(THIS_FILE, 248, g_single_player_map_handles!=NULL);

	match_assert(THIS_FILE, 250, g_multiplayer_map_handles==NULL);
	g_multiplayer_map_handles = data_new("multiplayer level handles", k_maximum_multiplayer_levels, sizeof(s_mcc_level_handle_datum), 0, THIS_FILE, 251, g_normal_allocation);
	match_assert(THIS_FILE, 252, g_multiplayer_map_handles!=NULL);
}

void levels_dispose(void)
{
	if (g_level_globals.enumeration_in_progress())
	{
		if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID)
		{
			async_yield_until_done(&g_level_globals.enumeration_complete, false);
		}
	}

	g_level_globals.initialized = false;
	data_make_invalid(g_level_globals.campaigns);
	data_make_invalid(g_level_globals.campaign_levels);
	data_make_invalid(g_level_globals.campaign_insertions);
	data_make_invalid(g_level_globals.multiplayer_levels);

	if (g_level_globals.campaigns)
	{
		data_dispose(g_level_globals.campaigns, THIS_FILE, 275);
	}
	if (g_level_globals.campaign_levels)
	{
		data_dispose(g_level_globals.campaign_levels, THIS_FILE, 279);
	}
	if (g_level_globals.campaign_insertions)
	{
		data_dispose(g_level_globals.campaign_insertions, THIS_FILE, 283);
	}
	if (g_level_globals.multiplayer_levels)
	{
		data_dispose(g_level_globals.multiplayer_levels, THIS_FILE, 287);
	}

	DeleteCriticalSection(g_level_globals_lock);

	if (g_multiplayer_map_handles)
	{
		data_dispose(g_multiplayer_map_handles, THIS_FILE, 295);
		g_multiplayer_map_handles = NULL;
	}

	if (g_single_player_map_handles)
	{
		data_dispose(g_single_player_map_handles, THIS_FILE, 301);
		g_single_player_map_handles = NULL;
	}
}

void levels_initialize_for_new_map(void)
{
	data_make_valid(g_single_player_map_handles);
	data_make_valid(g_multiplayer_map_handles);

	build_campaign_map_handles(g_single_player_map_handles, _campaign_id_default);
	build_multiplayer_map_handles(g_multiplayer_map_handles);
}

void levels_dispose_from_old_map(void)
{
	data_make_invalid(g_single_player_map_handles);
	data_make_invalid(g_multiplayer_map_handles);
}

void levels_update(void)
{
	if (shell_application_type() == _shell_application_game && g_level_globals.enumeration_started && main_unknown_c66_get())
	{
		if (!g_level_globals.enumeration_in_progress())
		{
			levels_begin_dvd_enumeration();
		}
	}

	if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID && g_level_globals.enumeration_complete == true)
	{
		g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
	}
}

void levels_load_ugc_scenario(s_campaign_level_id const *map_id)
{
	match_display_assert(THIS_FILE, 362, shell_get_game_engine() != NULL, "shell_get_external_host() != nullptr", true);

	c_external_host *host = get_external_host();
	void *data = NULL;
	unsigned long size = 0;
	bool need_byte_swap = false;
	bool success = host->get_scenario_data(map_id, &data, &size);
	match_assert(THIS_FILE, 371, success);

	s_blf_chunk_scenario *scenario_chunk;
	success = blf_parse_scenario_buffer(data, size, &scenario_chunk, &need_byte_swap);
	match_assert(THIS_FILE, 375, success);
	match_assert(THIS_FILE, 376, !need_byte_swap);

	s_level_datum *level = add_level(scenario_chunk, "ugc scenario", false);
	if (level)
	{
		success = host->get_scenario_path(map_id, level->scenario_file, sizeof(level->scenario_file));
		match_assert(THIS_FILE, 384, success);
	}
}

void levels_load_ugc_campaign(s_campaign_level_id const *campaign_id)
{
	match_display_assert(THIS_FILE, 393, shell_get_game_engine() != NULL, "shell_get_external_host() != nullptr", true);

	void *data = NULL;
	unsigned long size = 0;
	bool need_byte_swap = false;
	bool success = get_external_host()->get_campaign_data(campaign_id, &data, &size);
	match_assert(THIS_FILE, 401, success);

	s_blf_chunk_campaign *campaign_chunk;
	success = blf_parse_campaign_buffer(data, size, &campaign_chunk, &need_byte_swap);
	match_assert(THIS_FILE, 405, success);
	match_assert(THIS_FILE, 406, !need_byte_swap);

	if (add_campaign(campaign_chunk, "ugc campaign", false))
	{
		for (s_campaign_level_id const &map_id : campaign_chunk->mcc_map_ids)
		{
			if (map_id.is_null())
			{
				break;
			}
			levels_load_ugc_scenario(&map_id);
		}
	}
}

bool levels_try_and_get_campaign_map(s_campaign_level_id const *map_id, s_level_datum *level)
{
	match_assert(THIS_FILE, 525, level!=NULL);

	return try_and_get_level_datum(g_level_globals.campaign_levels, map_id, level);
}

bool levels_try_and_get_multiplayer_map(s_campaign_level_id const *map_id, s_level_datum *level)
{
	match_assert(THIS_FILE, 567, level!=NULL);

	return try_and_get_level_datum(g_level_globals.multiplayer_levels, map_id, level);
}

s_campaign_runtime_level_definition const *levels_get_runtime_campaign_map(e_campaign_id campaign_id, e_map_id map_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);
			match_assert(THIS_FILE, 775, level);

			if (level->map_id == map_id && level->campaign_id == campaign_id)
			{
				result = level;
				break;
			}
		}
	}

	if (result == NULL && campaign_id == _campaign_id_default)
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (map_id == entry.map_id)
			{
				g_hardcoded_campaign_level_cache.campaign_id = _campaign_id_default;
				g_hardcoded_campaign_level_cache.map_id = (e_map_id)entry.map_id;
				strcpy_s(g_hardcoded_campaign_level_cache.scenario_file, k_level_path_length, entry.scenario_path);
				result = &g_hardcoded_campaign_level_cache;
				break;
			}
		}
	}

	return result;
}

bool levels_use_hardcoded_maps(void)
{
	return shell_get_game_engine() != NULL && (scenario_try_and_get_game_globals() == NULL || shell_flag_14());
}

s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(wchar_t const *path)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			wchar_t level_path[k_level_path_length];

			if (!MultiByteToWideChar(CP_UTF8, 0, level->scenario_file, -1, level_path, NUMBEROF(level_path)))
			{
				match_assert(THIS_FILE, 827, false);

				return NULL;
			}

			if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

s_campaign_level_id levels_get_campaign_id_from_path(wchar_t const *path)
{
	if (levels_use_hardcoded_maps())
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (wcsstr(path, tag_name_strip_path(entry.scenario_path_wide)) != NULL)
			{
				return *reinterpret_cast<s_campaign_level_id const *>(&g_default_campaign_id);
			}
		}
	}

	s_campaign_runtime_level_definition const *level_data = levels_get_runtime_level_from_path(path);
	if (level_data != NULL)
	{
		return *reinterpret_cast<s_campaign_level_id const *>(&campaign_id_to_guid(level_data->campaign_id));
	}

	c_data_iterator<s_campaign_datum> iterator;
	iterator.begin(g_level_globals.campaigns);
	while (iterator.next())
	{
		s_campaign_datum *campaign = iterator.get_datum();
		for (long i = 0; i < (sizeof(campaign->mcc_map_ids) / sizeof(campaign->mcc_map_ids[0])); i++)
		{
			if (campaign->mcc_map_ids[i].is_null())
			{
				break;
			}

			s_level_datum level;
			if (try_and_get_level_datum(g_level_globals.campaign_levels, &campaign->mcc_map_ids[i], &level))
			{
				wchar_t level_path[k_level_path_length];
				if (!MultiByteToWideChar(CP_UTF8, 0, level.scenario_file, -1, level_path, k_level_path_length))
				{
					match_assert(THIS_FILE, 886, false);
					return *reinterpret_cast<s_campaign_level_id const *>(&k_empty_campaign_id);
				}

				if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0 && campaign->mcc_map_ids[0].is_valid_wrap())
				{
					return campaign->campaign_id;
				}
			}
		}
	}

	return *reinterpret_cast<s_campaign_level_id const *>(&k_empty_campaign_id);
}

s_campaign_level_id levels_get_map_id_from_path(wchar_t const *path)
{
	s_campaign_level_id result = *reinterpret_cast<s_campaign_level_id const *>(&k_empty_map_id);

	if (levels_use_hardcoded_maps())
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (wcsstr(path, tag_name_strip_path(entry.scenario_path_wide)) != NULL)
			{
				s_campaign_level_id hardcoded;
				hardcoded.data1 = entry.mcc_map_id;
				memset(&hardcoded.data4, 0, sizeof(hardcoded.data4));
				hardcoded.data2 = 0;
				hardcoded.data3 = 0x8888;
				result = hardcoded;
				return result;
			}
		}
	}

	s_campaign_runtime_level_definition const *level = levels_get_runtime_level_from_path(path);
	if (level != NULL)
	{
		result = *reinterpret_cast<s_campaign_level_id const *>(&legacy_map_id_to_guid(level->map_id));
	}

	return result;
}

bool levels_get_multiplayer_level_from_map_id(s_map_id const *map_id, s_multiplayer_map_level_definition *out_level_definition)
{
	map_descriptor *map_details;

	match_assert(THIS_FILE, 1093, out_level_definition!=NULL);

	memset(out_level_definition, 0, sizeof(*out_level_definition));
	map_details = NULL;

	if (!g_map_manager.get_map_details(map_id, &map_details))
	{
		return false;
	}

	memcpy(out_level_definition->name, map_details->name, sizeof(map_details->name));
	memcpy(out_level_definition->description, map_details->description, sizeof(map_details->description));
	memcpy(out_level_definition->scenario_file, map_details->file_path, sizeof(out_level_definition->scenario_file));
	memcpy(out_level_definition->maximum_teams, map_details->maximum_teams, sizeof(out_level_definition->maximum_teams));
	out_level_definition->bitmap = map_details->uncompressed_thumbnail;

	return true;
}

bool levels_begin_dvd_enumeration(void)
{
	match_assert(THIS_FILE, 1120, !g_level_globals.enumeration_in_progress());

	if (levels_platform_skip_dvd_enumeration())
	{
		return false;
	}

	s_async_task task_storage[2];
	s_levels_enumeration_task *task = (s_levels_enumeration_task *)task_storage;
	task->state = _enumeration_state_begin;
	task->find_file_data = &g_level_globals.enumeration_find_file_data;

	g_level_globals.enumeration_task_id = async_task_add(
		_async_priority_important_non_blocking,
		task_storage,
		(e_async_category)7,
		levels_dvd_enumeration_callback,
		"levels_begin_dvd_enumeration",
		&g_level_globals.enumeration_complete);

	if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID)
	{
		g_level_globals.enumeration_started = false;
		return true;
	}

	return false;
}

bool levels_enumeration_complete()
{
	return !g_level_globals.enumeration_started && !g_level_globals.enumeration_in_progress();
}

bool levels_enumeration_in_progress()
{
	return g_level_globals.enumeration_in_progress();
}

// Inferred names for the two file loaders.
char const *levels_get_maps_directory();
void levels_read_campaign(s_file_reference *file, void *buffer, long size, s_blf_chunk_campaign **result, bool *must_byte_swap);
void levels_read_mapinfo(s_file_reference *file, void *buffer, long size, s_blf_chunk_scenario **result, bool *must_byte_swap);

e_async_completion levels_dvd_enumeration_callback(s_async_task *task)
{
	s_levels_enumeration_task *enumeration = (s_levels_enumeration_task *)task;

	switch (enumeration->state)
	{
	case _enumeration_state_begin:
	{
		char directory[256];
		s_file_reference reference;
		csnzprintf(directory, sizeof(directory), "%sinfo", levels_get_maps_directory());
		find_files_start(enumeration->find_file_data, 0, file_reference_create_from_path(&reference, directory, true));
		enumeration->state = (e_enumeration_state)(enumeration->state + 1);
		break;
	}

	case _enumeration_state_processing:
	{
		s_file_reference file;
		s_file_last_modification_date date;
		if (find_files_next(enumeration->find_file_data, &file, &date))
		{
			char directory[256];
			char name[256] = {};
			char extension[256];
			error(_error_delayed, "levels: processing level file '%s'", file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name));
			file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
			file_reference_get_name(&file, FLAG(_name_extension_bit), extension);

			if (!csstricmp(extension, "campaign") || !csstricmp(extension, g_level_globals.campaign_extension))
			{
				byte buffer[sizeof(s_blf_chunk_campaign)];
				s_blf_chunk_campaign *data = NULL;
				bool must_byte_swap = false;
				levels_read_campaign(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1292, !must_byte_swap);
					if (!must_byte_swap)
					{
						add_campaign(data, directory, false);
					}
				}
			}
			else if (!csstricmp(extension, "mapinfo") || !csstricmp(extension, g_level_globals.mapinfo_extension))
			{
				byte buffer[sizeof(s_blf_chunk_scenario)];
				s_blf_chunk_scenario *data = NULL;
				bool must_byte_swap = false;
				levels_read_mapinfo(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1264, !must_byte_swap);
					if (!must_byte_swap)
					{
						add_level(data, directory, false);
					}
				}
			}
		}
		else
		{
			find_files_end(enumeration->find_file_data);
			enumeration->state = (e_enumeration_state)(enumeration->state + 1);
		}
		break;
	}
	}

	return enumeration->state == _enumeration_state_done ? _async_completion_done : _async_completion_retry;
}

char const *find_level_path_by_id(s_data_array *levels, s_campaign_level_id const *map_id)
{
	c_data_iterator<s_level_datum> iterator;
	iterator.begin(levels);
	while (iterator.next())
	{
		s_level_datum *level = iterator.get_datum();
		if (level->map_id == *map_id)
		{
			return level->scenario_file;
		}
	}

	return NULL;
}

bool levels_try_get_campaign_id_for_map(s_campaign_level_id const *map_id, s_campaign_level_id *out_campaign_id)
{
	*out_campaign_id = *reinterpret_cast<s_campaign_level_id const *>(&k_empty_campaign_id);

	c_critical_section_scope lock(g_level_globals_lock);
	c_data_iterator<s_campaign_datum> iterator;
	iterator.begin(g_level_globals.campaigns);
	while (iterator.next())
	{
		s_campaign_datum *campaign = iterator.get_datum();
		for (long i = 0, map_count = campaign->map_count; i < map_count; i++)
		{
			if (campaign->mcc_map_ids[i] == *map_id)
			{
				*out_campaign_id = campaign->campaign_id;
				return out_campaign_id->is_valid_wrap();
			}
		}
	}

	return out_campaign_id->is_valid_wrap();
}

s_data_array *levels_get_campaign_map_handles(e_campaign_id campaign_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_single_player_map_handles;
	}

	return result;
}

s_data_array *levels_get_multiplayer_map_handles(void)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_multiplayer_map_handles;
	}

	return result;
}

void build_multiplayer_map_handles(s_data_array *map_handles)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	e_map_id levels[k_maximum_multiplayer_levels];
	long count = 0;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);
			match_assert(THIS_FILE, 1658, multiplayer_level);

			if (multiplayer_level->map_id != _map_id_none)
			{
				levels[count] = multiplayer_level->map_id;
				count++;
			}
		}
	}
	else if (g_level_globals.multiplayer_levels != NULL)
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_level_datum> iterator;
		iterator.begin(g_level_globals.multiplayer_levels);
		while (iterator.next())
		{
			s_level_datum *level = iterator.get_datum();
			if (level->map_id.data3 == 0x8888)
			{
				unsigned __int64 hi =
					((unsigned long)level->map_id.data4[0] << 24) |
					((unsigned long)level->map_id.data4[1] << 16) |
					((unsigned long)level->map_id.data4[2] << 8) |
					(unsigned long)level->map_id.data4[3];
				hi <<= 32;
				unsigned __int64 lo =
					((unsigned long)level->map_id.data4[4] << 24) |
					((unsigned long)level->map_id.data4[5] << 16) |
					((unsigned long)level->map_id.data4[6] << 8) |
					(unsigned long)level->map_id.data4[7];
				if ((lo | hi) == 0)
				{
					s_map_and_insertion_point pair = level->map_id.to_pair_wrap();
					levels[count] = (e_map_id)levels_constants_get_map_id_from_mcc_map_id(pair.map_id);
					count++;
				}
			}
		}
	}

	sort_and_build_level_handles(map_handles, levels, count, true);
}

static bool sort_level_indices(long a, long b, void const *compare_data)
{
	return a > b;
}

static void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer)
{
	if (multiplayer)
	{
		qsort(map_ids, map_count, sizeof(e_map_id), sort_multiplayer_map);
	}
	else
	{
		qsort_4byte(map_ids, map_count, sort_level_indices, NULL);
	}

	data_delete_all(map_handles);

	for (long i = 0; i < map_count; i++)
	{
		long datum_index = datum_new(map_handles);
		match_assert(THIS_FILE, 1722, datum_index != NONE);

		if (datum_index != NONE)
		{
			s_mcc_level_handle_datum *level_handle = (s_mcc_level_handle_datum *)datum_get(map_handles, datum_index);
			level_handle->flags = 0;
			level_handle->map_id = *reinterpret_cast<s_campaign_level_id const *>(&k_empty_map_id);
			level_handle->map_id = *reinterpret_cast<s_campaign_level_id const *>(&legacy_map_id_to_guid(map_ids[i]));
		}
	}
}

static int __cdecl sort_multiplayer_map(void const *a, void const *b)
{
	e_map_id id_a = *(e_map_id const *)a;
	e_map_id id_b = *(e_map_id const *)b;
	s_halo_guid mcc_a = legacy_map_id_to_guid(id_a);
	s_halo_guid mcc_b = legacy_map_id_to_guid(id_b);
	s_multiplayer_ui_level_definition const *level_data_a = levels_get_multiplayer_ui_level(reinterpret_cast<s_campaign_level_id const *>(&mcc_a));
	s_multiplayer_ui_level_definition const *level_data_b = levels_get_multiplayer_ui_level(reinterpret_cast<s_campaign_level_id const *>(&mcc_b));

	match_assert(THIS_FILE, 1821, level_data_a && level_data_b);

	if (level_data_a->sort_order > level_data_b->sort_order)
	{
		return 1;
	}
	else if (level_data_a->sort_order < level_data_b->sort_order)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

bool levels_path_is_ugc(char const *name)
{
	return starts_with_no_case({ name, strlen(name) }, k_ugc_prefix) != 0;
}

bool levels_path_is_ugc(wchar_t const *name)
{
	return starts_with_no_case({ name, wcslen(name) }, k_ugc_prefix_wide) != 0;
}

/* ---------- s_campaign_level_id methods */

s_campaign_level_id::s_campaign_level_id(void)
{
	data1 = 0;
	data2 = 0;
	data3 = 0;
	memset(&data4, 0, sizeof(data4));
}

__declspec(noinline) bool s_campaign_level_id::is_null(void) const
{
	if (data1 != 0 || data2 != 0 || data3 != 0)
	{
		return false;
	}

	unsigned __int64 value = 0;
	value = (value << 8) | data4[0];
	value = (value << 8) | data4[1];
	value = (value << 8) | data4[2];
	value = (value << 8) | data4[3];
	value = (value << 8) | data4[4];
	value = (value << 8) | data4[5];
	value = (value << 8) | data4[6];
	value = (value << 8) | data4[7];

	if (value != 0)
	{
		return false;
	}

	return true;
}

static int compare_mcc_map_id(s_campaign_level_id const *a, s_campaign_level_id const *b)
{
	if (a->data1 != b->data1)
	{
		return a->data1 < b->data1 ? -1 : 1;
	}
	if (a->data2 != b->data2)
	{
		return a->data2 < b->data2 ? -1 : 1;
	}
	if (a->data3 != b->data3)
	{
		return a->data3 < b->data3 ? -1 : 1;
	}
	for (unsigned __int64 i = 0; i < 8; i++)
	{
		if (a->data4[i] != b->data4[i])
		{
			return a->data4[i] < b->data4[i] ? -1 : 1;
		}
	}
	return 0;
}

__declspec(noinline) bool s_campaign_level_id::operator==(s_campaign_level_id const &other) const
{
	return compare_mcc_map_id(this, &other) == 0;
}

bool levels_get_campaign_id_for_scenario(char const *scenario, s_campaign_level_id *out_campaign_id)
{
	match_assert(THIS_FILE, 638, out_campaign_id);

	s_campaign_level_id campaign_id;
	if (g_level_globals.initialized)
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_campaign_datum> iterator;
		iterator.begin(g_level_globals.campaigns);
		while (iterator.next() && campaign_id.is_null())
		{
			s_campaign_datum *campaign = iterator.get_datum();
			for (long i = 0; i < NUMBEROF(campaign->mcc_map_ids); i++)
			{
				if (!campaign->mcc_map_ids[i].is_valid_wrap())
				{
					break;
				}

				s_level_datum level;
				if (try_and_get_level_datum(g_level_globals.campaign_levels, &campaign->mcc_map_ids[i], &level) && strstr(level.scenario_file, scenario))
				{
					campaign_id = campaign->campaign_id;
					break;
				}
			}
		}
	}

	*out_campaign_id = campaign_id;
	return campaign_id.is_valid_wrap();
}

extern s_halo_guid const k_shell_special_map_id;
extern char const *k_main_menu_scenario_tag;
bool try_and_get_level_path(s_data_array *levels, s_campaign_level_id const *map_id, char *path, long length);

char *levels_get_path_copy(s_campaign_level_id const *campaign_id, s_campaign_level_id const *map_id, char *path, long maximum_characters)
{
	match_assert(THIS_FILE, 708, path!=NULL);
	match_assert(THIS_FILE, 709, maximum_characters>0);
	c_critical_section_scope lock(g_level_globals_lock);
	path[0] = 0;
	s_campaign_level_id const &level_id = *map_id;

	if (level_id == *reinterpret_cast<s_campaign_level_id const *>(&k_shell_special_map_id))
	{
		csstrnzcpy(path, k_main_menu_scenario_tag, maximum_characters);
	}
	else if (campaign_id->is_valid_wrap())
	{
		try_and_get_level_path(g_level_globals.campaign_levels, &level_id, path, maximum_characters);
	}
	else if (!try_and_get_level_path(g_level_globals.multiplayer_levels, &level_id, path, maximum_characters))
	{
		try_and_get_level_path(g_level_globals.campaign_levels, &level_id, path, maximum_characters);
	}

	return path;
}
