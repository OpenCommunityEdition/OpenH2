/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "filesys/pc_file_system.h"
#include "filesys/pc_save_game.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "memory/static_arrays.h"
#include "memory/wrapped_arrays.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <new>
#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\saved_games\\saved_game_files.cpp"

enum
{
	k_number_of_supported_memory_units = 1,
	k_maximum_default_saved_game_files = 101,
	k_maximum_tracked_saved_game_files = 4,
	k_enumerated_salt_count = 512,
	k_auxilary_buffer_size = 0x20000,
	k_storage_block_size = 1024,
	k_metadata_image_size = 4096
};

#define SAVED_GAME_FILE_INDEX_MASK(field) FLAG_RANGE(_saved_game_file_index_##field##_first_bit, _saved_game_file_index_##field##_last_bit)

#define SAVED_GAME_FILES_DIRECTORY "bin\\saved_game_files"
#define XCALCSIG_SIGNATURE_SIZE 20

enum
{
	k_maximum_dashboard_name_length = 128,
	k_maximum_display_name_length = 17,
	k_first_saved_game_file_index_salt = 123
};

wchar_t const *k_dashboard_separator_string = L": ";

static char const *k_memory_unit_mapfile_pathnames[k_number_of_supported_memory_units] =
{
	SAVED_GAME_FILES_DIRECTORY "\\hdmu.map"
};

enum
{
	k_maximum_untitled_saved_games = 4096
};

/* ---------- types */

class c_allocation_base;
struct s_saved_game_checksum;

struct s_saved_game_file_default
{
	e_saved_game_file_type saved_game_file_type;
	union
	{
		s_player_profile player_profile;
		s_game_variant game_variant;
	} data;
};

struct s_in_game_saved_game_file
{
	long saved_game_file_index;
	s_enumerated_saved_game_file saved_game_file;
};

struct s_saved_game_file_memory_unit_map
{
	c_static_stack<s_enumerated_saved_game_file, k_maximum_enumerated_saved_game_files_any_type_per_memory_unit> saved_game_files;
};

/* The large part, which exists in the main menu only. */
struct s_saved_game_files_main_menu_globals
{
	c_static_stack<s_saved_game_file_default, k_maximum_default_saved_game_files> default_saved_game_files;
	c_static_array<s_saved_game_file_memory_unit_map, k_number_of_supported_memory_units> memory_unit_maps;
	long saved_game_file_index_salt;
	c_static_array<byte, k_auxilary_buffer_size> auxilary_buffer;
};

struct s_saved_game_files_globals
{
	s_file_reference memory_unit_mapfile;
	void *general_mutex;
	void *mapfile_mutex;
	long next_enumerated_profile_index;
	bool async_io_complete;
	bool initialized;
	bool memory_initialized_for_game;
	bool cached_saved_game_files_valid;
	c_flags<e_memory_unit, unsigned long, k_number_of_supported_memory_units> memory_units_dirty;
	e_saved_game_file_error last_error;
	long saved_game_defaults_index;
	long saved_game_file_index_salt;
	c_static_stack<s_in_game_saved_game_file, k_maximum_tracked_saved_game_files> cached_saved_game_files;
	bool volatile saved_game_file_metadata_update_done;
	long locked_saved_game_file_index;
	unsigned long locked_thread_id;
	e_language current_language;
};

class c_saved_game_file_initializer
{
public:
	c_saved_game_file_initializer(s_saved_game_file_memory_unit_map *memory_unit_map);

	bool add_saved_game_file(s_enumerated_saved_game_file *file);

private:
	s_saved_game_file_memory_unit_map *m_memory_unit_map;
};

class c_saved_game_file_enumerator
{
public:
	c_saved_game_file_enumerator(s_saved_game_file_memory_unit_map const *memory_unit_map);

	bool next(s_enumerated_saved_game_file *out_file, long *out_enumerated_index);

private:
	s_saved_game_file_memory_unit_map const *m_memory_unit_map;
	long m_enumerated_index;
};

struct s_saved_game_checksum
{
	byte signature[XCALCSIG_SIGNATURE_SIZE];
};

/* ---------- prototypes */

static void wait_for_async_io_completion(void);
static void saved_game_files_memory_initialize_internal(c_allocation_base *allocation);
static void saved_game_files_memory_dispose_internal(c_allocation_base *allocation);
static bool saved_game_get_checksum(void const *buffer, long buffer_size, s_saved_game_checksum *checksum);
static bool saved_game_index_compare(long a, long b, void const *context);
static bool memory_unit_has_changed(e_memory_unit memory_unit);
static void enumerate_memory_unit(e_memory_unit memory_unit, s_saved_game_file_memory_unit_map *memory_unit_map);
static void enumerate_default_player_profiles(void);
static bool get_cached_saved_game_file_entry(long saved_game_file_index, s_enumerated_saved_game_file *file);
static bool append_cached_saved_game_file_entry(e_memory_unit memory_unit, s_enumerated_saved_game_file const *file, long *enumerated_index);
static void remove_cached_saved_game_file_entry(long saved_game_file_index);
static long count_enumerated_profiles_in_mapfile(e_memory_unit memory_unit);
static long build_saved_game_file_index(e_saved_game_file_type type, e_memory_unit memory_unit, long enumerated_index, long salt, bool is_default);
static string_id saved_game_file_get_display_id(e_saved_game_file_type saved_game_file_type);
static void saved_game_files_set_last_error(e_saved_game_file_error error);
static void parse_full_saved_game_display_name(wchar_t const *full_display_name, e_saved_game_file_type saved_game_file_type, c_enum<e_language, char, 0, k_language_count> *out_language, c_static_wchar_string<17> *out_display_name);
static bool must_synchronize_metadata_display_name_with_name(long saved_game_file_index, wchar_t const *new_game_display_name);
static long saved_game_files_get_certifiable_total_saved_game_files_count(e_memory_unit memory_unit);
static void string_list_get_hardcoded_normal_string_by_language(long string_list_index, string_id string, e_language language, c_static_wchar_string<512> *buffer);
static wchar_t const *get_hardcoded_player_profile_display_name_string(e_language language);
static wchar_t const *get_hardcoded_slayer_display_name_string(e_language language);
static wchar_t const *get_hardcoded_koth_display_name_string(e_language language);
static wchar_t const *get_hardcoded_race_display_name_string(e_language language);
static wchar_t const *get_hardcoded_oddball_display_name_string(e_language language);
static wchar_t const *get_hardcoded_juggernaut_display_name_string(e_language language);
static wchar_t const *get_hardcoded_headhunter_display_name_string(e_language language);
static wchar_t const *get_hardcoded_ctf_display_name_string(e_language language);
static wchar_t const *get_hardcoded_assault_display_name_string(e_language language);
static wchar_t const *get_hardcoded_territories_display_name_string(e_language language);
static wchar_t const *get_hardcoded_playlist_display_name_string(e_language language);
static wchar_t const *get_hardcoded_default_player_profile_name_string(e_language language);

/* ---------- globals */

/* What the dashboard shows for the saved games other than player profiles. */
static byte const k_game_variant_metadata_image[k_metadata_image_size] =
{
#include "generated/saved_game_image.inl"
};

extern c_wrapped_array<char const *> g_memory_unit_mapfile_pathname;

inline ENUM_POSTFIX_INCREMENT(e_memory_unit)
inline ENUM_PREFIX_INCREMENT(e_language)
inline ENUM_PREFIX_INCREMENT(e_saved_game_file_type)
inline ENUM_POSTFIX_INCREMENT(e_saved_game_file_type)

s_saved_game_files_main_menu_globals *g_saved_game_main_menu_globals = NULL;
c_wrapped_array<char const *> g_memory_unit_mapfile_pathname(k_memory_unit_mapfile_pathnames, NUMBEROF(k_memory_unit_mapfile_pathnames));
s_saved_game_files_globals g_saved_game_files_globals = { 0 };

/* ---------- code */

void saved_game_files_initialize(void)
{
	csmemset(&g_saved_game_files_globals, 0, sizeof(g_saved_game_files_globals));
	g_saved_game_files_globals.cached_saved_game_files_valid = false;
	g_saved_game_files_globals.async_io_complete = true;
	g_saved_game_files_globals.memory_units_dirty.set_all();
	g_saved_game_files_globals.saved_game_defaults_index = NONE;
	g_saved_game_files_globals.saved_game_file_index_salt = k_first_saved_game_file_index_salt;
	player_profiles_initialize();
	game_variants_initialize();
	g_saved_game_files_globals.initialized = true;
	g_saved_game_files_globals.memory_initialized_for_game = false;
	g_saved_game_files_globals.saved_game_file_metadata_update_done = true;
	g_saved_game_files_globals.current_language = get_current_language();
}

void saved_game_files_initialize_for_new_map(void)
{
}

void saved_game_files_dispose_from_old_map(void)
{
	g_saved_game_files_globals.saved_game_defaults_index = NONE;
}

void saved_game_files_dispose(void)
{
	if (g_saved_game_files_globals.initialized)
	{
		wait_for_async_io_completion();
		player_profiles_dispose();
		game_variants_dispose();
		g_saved_game_files_globals.initialized = false;
		g_saved_game_files_globals.saved_game_defaults_index = NONE;
	}

	saved_game_files_memory_dispose();
}

static void wait_for_async_io_completion(void)
{
	async_yield_until_done(&g_saved_game_files_globals.async_io_complete, true);
	match_assert(THIS_FILE, 216, g_saved_game_files_globals.async_io_complete);
}

void saved_game_files_update(void)
{
	if (g_saved_game_files_globals.initialized && g_saved_game_main_menu_globals != NULL)
	{
		for (e_memory_unit mu = _memory_unit_hard_drive; mu < k_number_of_supported_memory_units; mu++)
		{
			if (memory_unit_has_changed(mu))
			{
				enumerate_memory_unit(mu, &g_saved_game_main_menu_globals->memory_unit_maps[mu]);
				g_saved_game_files_globals.memory_units_dirty.set(mu, false);
			}
		}
	}
}

void saved_game_files_make_up_to_date(void)
{
	saved_game_files_update();
}

void saved_game_files_dirty_tracked_files(void)
{
	g_saved_game_files_globals.cached_saved_game_files_valid = false;
}

void saved_game_files_initialize_from_main_menu(long saved_game_defaults_index)
{
	if (saved_game_defaults_index != NONE)
	{
		long maximum_prefix_length = k_maximum_dashboard_name_length - (ustrlen(k_dashboard_separator_string) + k_maximum_display_name_length);

		for (e_saved_game_file_type file_type = _saved_game_file_type_player_profile; file_type < k_number_of_saved_game_file_types; ++file_type)
		{
			string_id display_id = saved_game_file_get_display_id(file_type);

			if (!multilingual_unicode_string_list_test_string(saved_game_defaults_index, display_id))
			{
				error(_error_category_ui, _error_silent, "need to add string '%s' to global string list for saved game dashboard prefixes", string_id_get_string_const(display_id));
			}
			else
			{
				for (e_language language = _language_english; language < k_language_count; ++language)
				{
					c_static_wchar_string<512> prefix_string;

					string_list_get_hardcoded_normal_string_by_language(saved_game_defaults_index, display_id, language, &prefix_string);
					if (prefix_string.length() > maximum_prefix_length)
					{
						error(_error_category_ui, _error_silent, "string '%s' for language '%s' is too long. It must be at most %d characters (currently %d)",
							string_id_get_string_const(display_id), get_language_display_name(language), maximum_prefix_length, prefix_string.length());
					}
				}
			}
		}

		if (!multilingual_unicode_string_list_test_string(saved_game_defaults_index, _string_id_default_player_profile_name))
		{
			error(_error_category_ui, _error_silent, "need to add string '%s' to global string list for default profile name", string_id_get_string_const(_string_id_default_player_profile_name));
		}

		g_saved_game_files_globals.saved_game_defaults_index = saved_game_defaults_index;
	}

	if (g_saved_game_main_menu_globals != NULL)
	{
		g_saved_game_main_menu_globals->default_saved_game_files.clear();
		enumerate_default_player_profiles();
	}
}

void saved_game_files_memory_initialize(e_map_memory_configuration configuration)
{
	match_assert(THIS_FILE, 382, g_saved_game_main_menu_globals==NULL);
	match_assert(THIS_FILE, 383, !g_saved_game_files_globals.memory_initialized_for_game);

	switch (configuration)
	{
	case _map_memory_configuration_multiplayer:
		{
			c_physical_memory_allocation physical_memory_allocation(_memory_stage_map_configuration, "saved game globals");

			saved_game_files_memory_initialize_internal(&physical_memory_allocation);
		}
		break;
	}

	g_saved_game_files_globals.memory_initialized_for_game = true;
}

void saved_game_files_memory_dispose(void)
{
	if (g_saved_game_main_menu_globals != NULL)
	{
		for (long file_index = 0, file_count = g_saved_game_files_globals.cached_saved_game_files.count(); file_index < file_count; file_index++)
		{
			s_in_game_saved_game_file *tracked_file = g_saved_game_files_globals.cached_saved_game_files.get(file_index);

			get_cached_saved_game_file_entry(tracked_file->saved_game_file_index, &tracked_file->saved_game_file);
		}

		g_saved_game_files_globals.cached_saved_game_files_valid = true;
	}

	c_physical_memory_allocation physical_memory_allocation(_memory_stage_map_configuration, "saved game globals");

	saved_game_files_memory_dispose_internal(&physical_memory_allocation);
	g_saved_game_files_globals.memory_initialized_for_game = false;
}

void saved_game_files_memory_initialize_for_automation(void)
{
	if (!g_saved_game_files_globals.memory_initialized_for_game)
	{
		saved_game_files_memory_initialize_internal(g_normal_allocation);
	}
}

void saved_game_files_memory_dispose_from_automation(void)
{
	if (!g_saved_game_files_globals.memory_initialized_for_game)
	{
		saved_game_files_memory_dispose_internal(g_normal_allocation);
	}
}

static void saved_game_files_memory_initialize_internal(c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 446, g_saved_game_main_menu_globals==NULL);
	match_assert(THIS_FILE, 447, allocation);

	void *storage = allocation->ALLOCATE(sizeof(s_saved_game_files_main_menu_globals), THIS_FILE, 449, "saved game globals", "main menu", NULL);
	match_assert(THIS_FILE, 450, storage);

	g_saved_game_main_menu_globals = new(storage) s_saved_game_files_main_menu_globals;
	g_saved_game_main_menu_globals->saved_game_file_index_salt = g_saved_game_files_globals.saved_game_file_index_salt;
	g_saved_game_files_globals.saved_game_file_index_salt++;
	g_saved_game_files_globals.saved_game_file_index_salt %= k_enumerated_salt_count;
	g_saved_game_files_globals.memory_units_dirty.set_all();
}

static void saved_game_files_memory_dispose_internal(c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 465, allocation);

	if (g_saved_game_main_menu_globals != NULL)
	{
		allocation->DEALLOCATE(g_saved_game_main_menu_globals, THIS_FILE, 470);
		g_saved_game_main_menu_globals = NULL;
	}
}

void saved_game_files_enumerate_available_to_controller(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, word *number_of_profiles, long *const saved_game_file_indices, bool include_default_files)
{
	long file_count = 0;

	match_assert(THIS_FILE, 490, controller_index==k_no_controller || controller_index==k_any_controller || (controller_index>=0 && controller_index<k_number_of_controllers));
	match_assert(THIS_FILE, 491, 0<=saved_game_file_type && saved_game_file_type<k_number_of_saved_game_file_types);
	match_assert(THIS_FILE, 492, number_of_profiles!=NULL);
	match_assert(THIS_FILE, 493, saved_game_file_indices!=NULL);

	if (g_saved_game_main_menu_globals)
	{
		long memory_units_to_enumerate = controller_index != k_no_controller && controller_index != k_any_controller ? k_number_of_default_memory_units + k_memory_unit_slots_per_gamepad : k_number_of_default_memory_units;
		e_memory_unit next_memory_unit = _memory_unit_hard_drive;
		long slot_index;

		file_count = 0;

		for (slot_index = 0; slot_index < memory_units_to_enumerate && file_count < *number_of_profiles; slot_index++)
		{
			e_memory_unit memory_unit = next_memory_unit;
			char unused_drive_letter;

			if (input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter))
			{
				c_saved_game_file_enumerator enumerator(&g_saved_game_main_menu_globals->memory_unit_maps[memory_unit]);
				s_enumerated_saved_game_file file;
				long enumerated_index;

				while (file_count < *number_of_profiles && enumerator.next(&file, &enumerated_index))
				{
					if (file.type == saved_game_file_type)
					{
						saved_game_file_indices[file_count++] = build_saved_game_file_index(saved_game_file_type, memory_unit, enumerated_index, g_saved_game_main_menu_globals->saved_game_file_index_salt, false);
					}
				}
			}

			switch (controller_index)
			{
			case k_no_controller:
			case k_any_controller:
				next_memory_unit = (e_memory_unit)(next_memory_unit + 1);
				break;
			case _controller0:
				next_memory_unit = (e_memory_unit)(slot_index + _memory_unit_controller0_top);
				break;
			case _controller1:
				next_memory_unit = (e_memory_unit)(slot_index + _memory_unit_controller1_top);
				break;
			case _controller2:
				next_memory_unit = (e_memory_unit)(slot_index + _memory_unit_controller2_top);
				break;
			case _controller3:
				next_memory_unit = (e_memory_unit)(slot_index + _memory_unit_controller3_top);
				break;
			default:
				match_unreachable(THIS_FILE, 542);
			}
		}

		if (include_default_files)
		{
			for (long index = 0, default_count = g_saved_game_main_menu_globals->default_saved_game_files.count();
				file_count < *number_of_profiles && index < default_count;
				index++)
			{
				s_saved_game_file_default *default_file = g_saved_game_main_menu_globals->default_saved_game_files.get(index);

				if (default_file->saved_game_file_type == saved_game_file_type)
				{
					saved_game_file_indices[file_count++] = build_saved_game_file_index(saved_game_file_type, _memory_unit_hard_drive, index, g_saved_game_main_menu_globals->saved_game_file_index_salt, true);
				}
			}

			qsort_4byte(saved_game_file_indices, file_count, saved_game_index_compare, NULL);
		}
	}

	*number_of_profiles = (word)file_count;
}

wchar_t *saved_game_file_get_display_name(long saved_game_file_index, wchar_t *const display_name)
{
	match_assert(THIS_FILE, 583, display_name!=NULL);

	*display_name = L'\0';

	if (g_saved_game_main_menu_globals && saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
	{
		e_saved_game_file_type profile_type = type_from_saved_game_file_index(saved_game_file_index);
		long index = enumerated_index_from_saved_game_file_index(saved_game_file_index);

		if (IN_RANGE(index, 0, g_saved_game_main_menu_globals->default_saved_game_files.count() - 1))
		{
			s_saved_game_file_default *default_file = g_saved_game_main_menu_globals->default_saved_game_files.get(index);

			match_assert(THIS_FILE, 595, profile_type==default_file->saved_game_file_type);

			if (profile_type == _saved_game_file_type_player_profile)
			{
				ustrnzcpy(display_name, default_file->data.player_profile.name, k_saved_game_file_display_name_length);
			}
			else if (IN_RANGE(profile_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type))
			{
				ustrnzcpy(display_name, default_file->data.game_variant.name, k_saved_game_file_display_name_length);
			}
		}
	}
	else
	{
		s_enumerated_saved_game_file file;

		if (get_cached_saved_game_file_entry(saved_game_file_index, &file))
		{
			ustrnzcpy(display_name, file.display_name, k_saved_game_file_display_name_length);
		}
	}

	return display_name;
}

long create_enumerated_saved_game_file(e_saved_game_file_type saved_game_file_type, e_controller_index controller_index, wchar_t *const display_name)
{
	long saved_game_file_index = NONE;

	match_assert(THIS_FILE, 629, display_name!=NULL);

	wait_for_async_io_completion();

	if (g_saved_game_main_menu_globals)
	{
		long total_count = saved_game_files_get_certifiable_total_saved_game_files_count(_memory_unit_hard_drive);
		long count = count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive);

		if (count < k_maximum_enumerated_saved_game_files_any_type_per_memory_unit && total_count < k_maximum_enumerated_saved_game_files_any_type_per_memory_unit)
		{
			e_language current_language = g_saved_game_files_globals.current_language;
			c_static_wchar_string<128> full_display_name;

			if (get_saved_game_full_display_name(display_name, saved_game_file_type, current_language, &full_display_name))
			{
				char ascii_mu_path[MAX_PATH];
				wchar_t directory_path[MAX_PATH] = L"";
				unsigned long error_code;

				saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, ascii_mu_path, sizeof(ascii_mu_path));

				DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 649);
				error_code = XCreateSaveGame(ascii_mu_path, full_display_name.get_string(), CREATE_NEW, 0, directory_path, NUMBEROF(directory_path));
				xbox_memory_consumer_end();

				if (error_code == ERROR_SUCCESS)
				{
					c_static_wchar_string<256> full_path;
					s_enumerated_saved_game_file enumerated_file;
					bool delete_saved_game = true;
					s_file_reference file_ref;

					csmemset(&enumerated_file, 0, sizeof(enumerated_file));
					enumerated_file.display_name.set(display_name);
					enumerated_file.type = saved_game_file_type;
					enumerated_file.original_language = current_language;
					enumerated_file.directory_path.set(directory_path);

					get_saved_game_full_path(enumerated_file.directory_path, saved_game_file_type, &full_path);

					c_static_string<256> full_path_char(full_path.get_string());

					if (file_reference_create_from_path(&file_ref, full_path_char, false) &&
						file_create(&file_ref) &&
						saved_game_create_metadata_image(directory_path, saved_game_file_type))
					{
						long profile_index;

						if (append_cached_saved_game_file_entry(_memory_unit_hard_drive, &enumerated_file, &profile_index))
						{
							saved_game_file_index = build_saved_game_file_index(saved_game_file_type, _memory_unit_hard_drive, profile_index, g_saved_game_main_menu_globals->saved_game_file_index_salt, false);
							delete_saved_game = false;
						}
					}

					if (delete_saved_game)
					{
						c_static_wchar_string<128> local_full_display_name;

						get_saved_game_full_display_name(display_name, saved_game_file_type, enumerated_file.original_language, &local_full_display_name);

						DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 699);
						if (XDeleteSaveGame(ascii_mu_path, local_full_display_name.get_string()) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed... ghost meta data likely");
						}
						xbox_memory_consumer_end();
					}
				}
				else
				{
					error(_error_silent, "XCreateSaveGame() failed to create meta data for a new saved game file");
				}

				if (saved_game_file_index == NONE)
				{
					long block_count = saved_game_files_compute_storage_block_count(saved_game_file_type);

					if (!saved_game_files_sufficient_storage_block_available(block_count))
					{
						saved_game_files_set_last_error(_saved_game_file_error_need_more_space);
					}
					else
					{
						saved_game_files_set_last_error(_saved_game_file_error_unknown);
					}
				}
				else
				{
					saved_game_files_set_last_error(_saved_game_file_error_none);
				}
			}
			else
			{
				error(_error_silent, "cannot create a new saved game correctly");
			}
		}
		else
		{
			error(_error_silent, "failed to create new saved game file because there are already the maximum number of game files on the hard drive");
			saved_game_files_set_last_error(_saved_game_file_error_no_free_slots);
		}
	}

	return saved_game_file_index;
}

void delete_enumerated_saved_game_file(long saved_game_file_index)
{
	if (saved_game_file_index != NONE)
	{
		wait_for_async_io_completion();

		e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);
		e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
		s_enumerated_saved_game_file file;

		if (get_cached_saved_game_file_entry(saved_game_file_index, &file))
		{
			if (!saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
			{
				char ascii[MAX_PATH] = "";
				char unused_drive_letter;

				if (input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter))
				{
					c_static_wchar_string<128> full_display_name;

					get_saved_game_full_display_name(file.display_name, saved_game_file_type, file.original_language, &full_display_name);

					DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 776);
					if (XDeleteSaveGame(saved_game_files_build_ascii_memory_unit_pathname(memory_unit, ascii, sizeof(ascii)), full_display_name.get_string()) == ERROR_SUCCESS)
					{
					}
					else
					{
						error(_error_silent, "XDeleteSaveGame() failed... ghost meta data likely");
					}
				}
				xbox_memory_consumer_end();
			}

			remove_cached_saved_game_file_entry(saved_game_file_index);
		}
	}
}

bool saved_game_file_open(s_file_reference *saved_game_file, long saved_game_file_index)
{
	bool success = false;

	if (!saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
	{
		c_static_wchar_string<256> full_path;
		e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);
		e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
		s_enumerated_saved_game_file data;
		unsigned long file_error_code;
		char unused_drive_letter;

		match_assert(THIS_FILE, 818, saved_game_file!=NULL);

		/* a bug of the original: the path is converted before it is known */
		c_static_string<256> full_path_char(full_path.get_string());

		if (input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter) &&
			get_cached_saved_game_file_entry(saved_game_file_index, &data) &&
			saved_game_file_type == data.type &&
			get_saved_game_full_path(data.directory_path, saved_game_file_type, &full_path) &&
			file_reference_create_from_path(saved_game_file, full_path_char, false) &&
			file_open(saved_game_file, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &file_error_code))
		{
			success = true;
		}
	}

	return success;
}

bool saved_game_file_close(s_file_reference *saved_game_file)
{
	return file_close(saved_game_file);
}

void saved_game_files_notify_memory_unit_changed(e_memory_unit memory_unit)
{
	g_saved_game_files_globals.memory_units_dirty.set(memory_unit, true);
}

bool saved_game_file_get_useable_untitled_saved_game_file_name(e_saved_game_file_type saved_game_file_type, wchar_t *const display_name)
{
	char unused_drive_letter;

	match_assert(THIS_FILE, 859, display_name!=NULL);

	*display_name = L'\0';

	if (input_gamepad_has_memory_unit(_memory_unit_hard_drive, &unused_drive_letter))
	{
		char ascii[MAX_PATH] = "";
		wchar_t directory_path[MAX_PATH] = L"";
		long index;

		saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, ascii, sizeof(ascii));

		for (index = 0; index < k_maximum_untitled_saved_games; index++)
		{
			unsigned long error_code;

			usnzprintf(display_name, k_saved_game_file_display_name_length, L"Halo%04d", index + 1);

			c_static_wchar_string<128> full_display_name;
			get_saved_game_full_display_name(display_name, saved_game_file_type, g_saved_game_files_globals.current_language, &full_display_name);

			DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 874);
			error_code = XCreateSaveGame(ascii, full_display_name.get_string(), OPEN_EXISTING, 0, directory_path, NUMBEROF(directory_path));
			xbox_memory_consumer_end();

			if (error_code == ERROR_SUCCESS)
			{
			}
			else
			{
				break;
			}
		}

		if (index == k_maximum_untitled_saved_games)
		{
			saved_game_files_set_last_error(_saved_game_file_error_no_free_slots);
			error(_error_silent, "%d untitled saved games! clean up your hard drive!!", k_maximum_untitled_saved_games);
			*display_name = L'\0';
		}
	}

	return *display_name != L'\0';
}

bool saved_game_file_get_path_to_enclosing_directory(long saved_game_file_index, c_static_wchar_string<256> *out_full_path)
{
	bool success = false;

	if (!saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
	{
		s_enumerated_saved_game_file file;
		e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);

		match_assert(THIS_FILE, 943, out_full_path);

		wait_for_async_io_completion();

		if (get_cached_saved_game_file_entry(saved_game_file_index, &file))
		{
			match_vassert(THIS_FILE, 948, saved_game_file_type == file.type, "saved game file type mis-match");

			out_full_path->set(file.directory_path);
			success = true;
		}
		else
		{
			error(_error_silent, "unable to locate the specified player profile file in memory unit mapfile");
		}
	}

	return success;
}

bool saved_game_file_get_auxilary_file_path(long saved_game_file_index, c_static_wchar_string<256> *out_full_path)
{
	bool success = false;

	match_assert(THIS_FILE, 966, out_full_path);

	if (saved_game_file_get_path_to_enclosing_directory(saved_game_file_index, out_full_path))
	{
		out_full_path->append(L"auxilary.bin");
		success = true;
	}

	return success;
}

bool saved_game_file_name_unique(e_saved_game_file_type saved_game_file_type, wchar_t *display_name)
{
	bool unique = false;

	if (display_name && *display_name && g_saved_game_main_menu_globals)
	{
		char unused_drive_letter;
		e_memory_unit memory_unit = _memory_unit_hard_drive;

		if (input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter))
		{
			char ascii[MAX_PATH] = "";
			wchar_t directory_path[MAX_PATH] = L"";
			unsigned long error_code;
			c_static_wchar_string<128> full_display_name;

			if (get_saved_game_full_display_name(display_name, saved_game_file_type, g_saved_game_files_globals.current_language, &full_display_name))
			{
				DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 993);
				error_code = XCreateSaveGame(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, ascii, sizeof(ascii)), full_display_name.get_string(), OPEN_EXISTING, 0, directory_path, NUMBEROF(directory_path));
				xbox_memory_consumer_end();

				if (error_code != ERROR_SUCCESS)
				{
					unique = true;
				}
			}
		}
	}

	return unique;
}

bool saved_game_verify_checksum(void const *buffer, long buffer_size)
{
	s_saved_game_checksum checksum;
	bool valid = false;

	match_assert(THIS_FILE, 1074, buffer_size > sizeof(s_saved_game_checksum));

	if (buffer_size > sizeof(s_saved_game_checksum))
	{
		valid = saved_game_get_checksum(offset_pointer(buffer, sizeof(s_saved_game_checksum)), buffer_size - sizeof(s_saved_game_checksum), &checksum);
		if (valid)
		{
			valid = csmemcmp(buffer, &checksum, sizeof(checksum)) == 0;
		}
	}

	return valid;
}

static bool saved_game_get_checksum(void const *buffer, long buffer_size, s_saved_game_checksum *checksum)
{
	bool success = true;

	match_assert(THIS_FILE, 1025, buffer!=NULL);
	match_assert(THIS_FILE, 1026, buffer_size>0);

	csmemset(checksum, 0, sizeof(*checksum));

	if (!success)
	{
		csmemset(checksum, 0, sizeof(*checksum));
	}

	return success;
}

void saved_game_generate_checksum(void *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 1095, buffer_size > sizeof(s_saved_game_checksum));

	csmemset(buffer, 0, sizeof(s_saved_game_checksum));

	if (buffer_size > sizeof(s_saved_game_checksum))
	{
		s_saved_game_checksum checksum;
		bool result = saved_game_get_checksum(offset_pointer(buffer, sizeof(s_saved_game_checksum)), buffer_size - sizeof(s_saved_game_checksum), &checksum);

		if (result)
		{
			csmemcpy(buffer, &checksum, sizeof(checksum));
		}
	}
}

void saved_game_files_finish_pending_io(void)
{
	wait_for_async_io_completion();
}

bool saved_game_file_read_blocking(long saved_game_file_index, void *buffer, long size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (saved_game_file_read_nonblocking(saved_game_file_index, buffer, size, &completion))
	{
		async_yield_until_done(&completion.done, true);

		success = completion.success;
		if (!success)
		{
			saved_game_files_set_last_error(completion.error);
		}
	}

	return success;
}

bool saved_game_file_write_blocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (saved_game_file_write_nonblocking(saved_game_file_index, new_display_name, buffer, size, &completion))
	{
		async_yield_until_done(&completion.done, true);

		success = completion.success;
		if (!success)
		{
			saved_game_files_set_last_error(completion.error);
		}
	}

	return success;
}

bool saved_game_file_read_nonblocking(long saved_game_file_index, void *buffer, long size, s_saved_game_io_completion *in_out_completion)
{
	bool success = false;

	match_assert(THIS_FILE, 1172, in_out_completion);
	match_assert(THIS_FILE, 1173, buffer);

	if (saved_game_is_default_from_saved_game_file_index(saved_game_file_index) && g_saved_game_main_menu_globals)
	{
		e_saved_game_file_type profile_type = type_from_saved_game_file_index(saved_game_file_index);
		long enumerated_index = enumerated_index_from_saved_game_file_index(saved_game_file_index);

		if (IN_RANGE(enumerated_index, 0, g_saved_game_main_menu_globals->default_saved_game_files.count() - 1))
		{
			s_saved_game_file_default *default_file = g_saved_game_main_menu_globals->default_saved_game_files.get(enumerated_index);

			match_assert(THIS_FILE, 1186, profile_type==default_file->saved_game_file_type);

			if (size <= sizeof(default_file->data))
			{
				csmemcpy(buffer, &default_file->data, size);

				in_out_completion->success = true;
				in_out_completion->error = _saved_game_file_error_none;
				in_out_completion->done = true;
				in_out_completion->progress = 1.0f;

				success = true;
			}
		}
	}
	else
	{
		s_enumerated_saved_game_file file;
		c_static_wchar_string<256> full_path;

		if (get_cached_saved_game_file_entry(saved_game_file_index, &file) &&
			file.original_language != _language_invalid &&
			get_saved_game_full_path(file.directory_path, file.type, &full_path))
		{
			c_static_string<256> full_path_char(full_path.get_string());

			success = saved_game_async_queue_read(full_path_char, buffer, size, false, in_out_completion);
		}
	}

	return success;
}

static bool saved_game_index_compare(long a, long b, void const *context)
{
	bool result;

	if (TEST_FLAG(a, _saved_game_file_index_default_bit) == TEST_FLAG(b, _saved_game_file_index_default_bit))
	{
		result = a > b;
	}
	else
	{
		result = TEST_FLAG(a, _saved_game_file_index_default_bit);
	}

	return result;
}

/* The drive of a memory unit is that of the directory with the saved games. */
char *saved_game_files_build_ascii_memory_unit_pathname(e_memory_unit memory_unit, char *buffer, short buffer_length)
{
	wchar_t buffer_wide[MAX_PATH] = L"";

	if (buffer_length < MAX_PATH || !pc_file_system_get_root(_file_type_saved_games, buffer_wide))
	{
		*buffer = '\0';
	}
	else
	{
		WideCharToMultiByte(CP_UTF8, 0, buffer_wide, -1, buffer, buffer_length, NULL, NULL);
	}

	return buffer;
}

static bool memory_unit_has_changed(e_memory_unit memory_unit)
{
	return g_saved_game_files_globals.memory_units_dirty.test(memory_unit);
}

static void enumerate_memory_unit(e_memory_unit memory_unit, s_saved_game_file_memory_unit_map *memory_unit_map)
{
	char unused_drive_letter;

	if (input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter))
	{
		c_saved_game_file_initializer memory_unit_map_initializer(memory_unit_map);
		char ascii_path[MAX_PATH] = "";
		XGAME_FIND_DATA game_data;
		HANDLE saved_game_handle;
		BOOL valid;

		DEBUG_XBOX_MEMORY_CONSUMER("iterating_through_saved_game_files", 1313);

		saved_game_handle = XFindFirstSaveGame(saved_game_files_build_ascii_memory_unit_pathname(memory_unit, ascii_path, sizeof(ascii_path)), &game_data);
		for (valid = saved_game_handle != INVALID_HANDLE_VALUE ? true : false; valid; valid = XFindNextSaveGame(saved_game_handle, &game_data))
		{
			s_enumerated_saved_game_file file;
			s_file_reference file_ref;
			bool found = false;

			csmemset(&file, 0, sizeof(file));
			file.directory_path.set(game_data.szSaveGameDirectory);

			for (e_saved_game_file_type file_type = _saved_game_file_type_player_profile; file_type < k_number_of_saved_game_file_types; file_type++)
			{
				c_static_wchar_string<256> full_path;

				get_saved_game_full_path(file.directory_path, file_type, &full_path);

				c_static_string<256> full_path_char(full_path.get_string());

				if (file_reference_create_from_path(&file_ref, full_path_char, false) && file_exists(&file_ref))
				{
					file.type = file_type;
					found = true;
					break;
				}
			}

			if (found)
			{
				parse_full_saved_game_display_name(game_data.szSaveGameName, file.type, &file.original_language, &file.display_name);
				if (memory_unit_map_initializer.add_saved_game_file(&file))
				{
				}
				else
				{
					break;
				}
			}
			else
			{
				wchar_t message[256];
				char ascii_message[256];

				usnzprintf(message, NUMBEROF(message), L"unrecognized saved game file found by XFindNextSaveGame(): display name= '%s' path= '%hs'",
					game_data.szSaveGameName, game_data.wfd.cFileName);
				wchar_string_to_ascii_string(message, ascii_message, NUMBEROF(ascii_message));
				error(_error_silent, ascii_message);
			}
		}

		if (saved_game_handle != INVALID_HANDLE_VALUE && !XFindClose(saved_game_handle))
		{
			error(_error_silent, "XFindClose() failed");
		}

		xbox_memory_consumer_end();
	}
}

#ifdef TAG_BUILD
/* The calls to this empty function match those of xbox_memory_consumer_end in 2004. */
void xbox_memory_consumer_end(void)
{
}
#endif

static void enumerate_default_player_profiles(void)
{
	if (g_saved_game_main_menu_globals && !g_saved_game_main_menu_globals->default_saved_game_files.full())
	{
		s_saved_game_file_default default_file;

		default_file.saved_game_file_type = _saved_game_file_type_player_profile;

		c_static_wchar_string<512> default_name_string;

		string_list_get_hardcoded_normal_string_by_language(
			g_saved_game_files_globals.saved_game_defaults_index,
			_string_id_default_player_profile_name,
			g_saved_game_files_globals.current_language,
			&default_name_string);
		player_profile_initialize_default(&default_file.data.player_profile);
		ustrnzcpy(default_file.data.player_profile.name, default_name_string, k_maximum_player_profile_name_length);
		g_saved_game_main_menu_globals->default_saved_game_files.push_back(default_file);
	}
}

c_saved_game_file_initializer::c_saved_game_file_initializer(s_saved_game_file_memory_unit_map *memory_unit_map) :
	m_memory_unit_map(memory_unit_map)
{
	match_assert(THIS_FILE, 1430, m_memory_unit_map);
}

bool c_saved_game_file_initializer::add_saved_game_file(s_enumerated_saved_game_file *file)
{
	match_assert(THIS_FILE, 1437, file);

	bool result = !m_memory_unit_map->saved_game_files.full();
	if (result)
	{
		m_memory_unit_map->saved_game_files.push_back(*file);
	}

	return result;
}

static bool get_cached_saved_game_file_entry(long saved_game_file_index, s_enumerated_saved_game_file *file)
{
	bool result = false;

	match_assert(THIS_FILE, 1453, file);

	if (g_saved_game_main_menu_globals)
	{
		if (!saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
		{
			e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
			long enumerated_index = enumerated_index_from_saved_game_file_index(saved_game_file_index);
			s_saved_game_file_memory_unit_map const *memory_unit_map = &g_saved_game_main_menu_globals->memory_unit_maps[memory_unit];
			long count = memory_unit_map->saved_game_files.count();

			if (IN_RANGE(enumerated_index, 0, count - 1))
			{
				*file = *memory_unit_map->saved_game_files.get(enumerated_index);
				result = true;
			}
		}
	}
	else if (g_saved_game_files_globals.cached_saved_game_files_valid)
	{
		long index;
		long count;

		for (index = 0, count = g_saved_game_files_globals.cached_saved_game_files.count(); index < count; index++)
		{
			if (g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index != NONE
				&& g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index == saved_game_file_index)
			{
				*file = g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file;
				result = true;
				break;
			}
		}
	}

	return result;
}

bool update_cached_saved_game_file_entry(long saved_game_file_index, s_enumerated_saved_game_file const *file)
{
	bool result = false;

	match_assert(THIS_FILE, 1496, file);

	unsigned long current_thread_id = GetCurrentThreadId();

	if (g_saved_game_files_globals.saved_game_file_metadata_update_done
		|| g_saved_game_files_globals.locked_saved_game_file_index == saved_game_file_index
		&& g_saved_game_files_globals.locked_thread_id != current_thread_id)
	{
		if (g_saved_game_main_menu_globals)
		{
			e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
			long enumerated_index = enumerated_index_from_saved_game_file_index(saved_game_file_index);
			s_saved_game_file_memory_unit_map *memory_unit_map = &g_saved_game_main_menu_globals->memory_unit_maps[memory_unit];
			long count = memory_unit_map->saved_game_files.count();

			if (IN_RANGE(enumerated_index, 0, count - 1))
			{
				*memory_unit_map->saved_game_files.get(enumerated_index) = *file;
				result = true;
			}
		}
		else if (g_saved_game_files_globals.cached_saved_game_files_valid)
		{
			long index;
			long count;

			for (index = 0, count = g_saved_game_files_globals.cached_saved_game_files.count(); index < count; index++)
			{
				if (g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index != NONE
					&& g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index == saved_game_file_index)
				{
					g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file = *file;
					break;
				}
			}
		}
	}

	return result;
}

static bool append_cached_saved_game_file_entry(e_memory_unit memory_unit, s_enumerated_saved_game_file const *file, long *enumerated_index)
{
	bool result = false;

	match_assert(THIS_FILE, 1543, file);

	if (g_saved_game_main_menu_globals)
	{
		s_saved_game_file_memory_unit_map *memory_unit_map = &g_saved_game_main_menu_globals->memory_unit_maps[memory_unit];

		if (!memory_unit_map->saved_game_files.full())
		{
			memory_unit_map->saved_game_files.push_back(*file);
			*enumerated_index = memory_unit_map->saved_game_files.top();
			result = true;
		}
	}

	return result;
}

static void remove_cached_saved_game_file_entry(long saved_game_file_index)
{
	if (g_saved_game_main_menu_globals)
	{
		e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
		long enumerated_index = enumerated_index_from_saved_game_file_index(saved_game_file_index);
		s_saved_game_file_memory_unit_map *memory_unit_map = &g_saved_game_main_menu_globals->memory_unit_maps[memory_unit];
		long count = memory_unit_map->saved_game_files.count();

		if (IN_RANGE(enumerated_index, 0, count - 1))
		{
			if (enumerated_index < memory_unit_map->saved_game_files.top())
			{
				long file_count = memory_unit_map->saved_game_files.top() - enumerated_index;
				s_enumerated_saved_game_file *file = memory_unit_map->saved_game_files.get(enumerated_index);

				memmove_guarded(file, file + 1, file_count * sizeof(*file), memory_unit_map->saved_game_files.get_elements(), sizeof(memory_unit_map->saved_game_files));
			}

			memory_unit_map->saved_game_files.pop();
		}
	}
}

static long count_enumerated_profiles_in_mapfile(e_memory_unit memory_unit)
{
	long count = 0;

	if (g_saved_game_main_menu_globals)
	{
		count = g_saved_game_main_menu_globals->memory_unit_maps[memory_unit].saved_game_files.count();
	}

	return count;
}

static long build_saved_game_file_index(e_saved_game_file_type type, e_memory_unit memory_unit, long enumerated_index, long salt, bool is_default)
{
	long saved_game_file_index;

	match_assert(THIS_FILE, 1616, 0<=type && type<k_number_of_saved_game_file_types);
	match_assert(THIS_FILE, 1617, 0<=memory_unit && memory_unit<k_number_of_supported_memory_units);
	match_assert(THIS_FILE, 1618, 0<=enumerated_index && enumerated_index<=k_maximum_enumerated_saved_game_files_any_type_per_memory_unit);
	match_assert(THIS_FILE, 1619, IN_RANGE(salt, 0, k_enumerated_salt_count-1));

	saved_game_file_index = type & SAVED_GAME_FILE_INDEX_MASK(type);
	saved_game_file_index |= (memory_unit << _saved_game_file_index_memory_unit_first_bit) & SAVED_GAME_FILE_INDEX_MASK(memory_unit);
	saved_game_file_index |= (enumerated_index << _saved_game_file_index_enumerated_index_first_bit) & SAVED_GAME_FILE_INDEX_MASK(enumerated_index);
	saved_game_file_index |= (salt << _saved_game_file_index_salt_first_bit) & SAVED_GAME_FILE_INDEX_MASK(salt);
	SET_FLAG(saved_game_file_index, _saved_game_file_index_default_bit, is_default);

	return saved_game_file_index;
}

e_saved_game_file_type game_variant_get_file_type(s_game_variant const *variant)
{
	e_saved_game_file_type type = _saved_game_file_type_game_variant_slayer;

	switch (variant->game_engine_index)
	{
	case _game_engine_type_ctf:
		type = _saved_game_file_type_game_variant_ctf;
		break;
	case _game_engine_type_assault:
		type = _saved_game_file_type_game_variant_assault;
		break;
	case _game_engine_type_slayer:
		type = _saved_game_file_type_game_variant_slayer;
		break;
	case _game_engine_type_oddball:
		type = _saved_game_file_type_game_variant_oddball;
		break;
	case _game_engine_type_king:
		type = _saved_game_file_type_game_variant_koth;
		break;
	case _game_engine_type_territories:
		type = _saved_game_file_type_game_variant_territories;
		break;
	case _game_engine_type_juggernaut:
		type = _saved_game_file_type_game_variant_juggernaut;
		break;
	default:
		match_unreachable(THIS_FILE, 1659);
	}

	return type;
}

e_saved_game_file_type saved_game_file_type_from_game_variant_type(e_game_variant_type variant_type)
{
	e_saved_game_file_type type = _saved_game_file_type_game_variant_slayer;

	switch (variant_type)
	{
	case _game_variant_type_slayer:
		type = _saved_game_file_type_game_variant_slayer;
		break;
	case _game_variant_type_oddball:
		type = _saved_game_file_type_game_variant_oddball;
		break;
	case _game_variant_type_juggernaut:
		type = _saved_game_file_type_game_variant_juggernaut;
		break;
	case _game_variant_type_king:
		type = _saved_game_file_type_game_variant_koth;
		break;
	case _game_variant_type_ctf:
		type = _saved_game_file_type_game_variant_ctf;
		break;
	case _game_variant_type_assault:
		type = _saved_game_file_type_game_variant_assault;
		break;
	case _game_variant_type_territories:
		type = _saved_game_file_type_game_variant_territories;
		break;
	default:
		match_unreachable(THIS_FILE, 1701);
	}

	return type;
}

e_game_variant_type game_variant_type_from_file_type(e_saved_game_file_type type)
{
	e_game_variant_type variant_type = _game_variant_type_slayer;

	switch (type)
	{
	case _saved_game_file_type_game_variant_slayer:
		variant_type = _game_variant_type_slayer;
		break;
	case _saved_game_file_type_game_variant_oddball:
		variant_type = _game_variant_type_oddball;
		break;
	case _saved_game_file_type_game_variant_juggernaut:
		variant_type = _game_variant_type_juggernaut;
		break;
	case _saved_game_file_type_game_variant_koth:
		variant_type = _game_variant_type_king;
		break;
	case _saved_game_file_type_game_variant_ctf:
		variant_type = _game_variant_type_ctf;
		break;
	case _saved_game_file_type_game_variant_assault:
		variant_type = _game_variant_type_assault;
		break;
	case _saved_game_file_type_game_variant_territories:
		variant_type = _game_variant_type_territories;
		break;
	default:
		match_unreachable(THIS_FILE, 1743);
	}

	return variant_type;
}

wchar_t const *saved_game_file_get_file_name(e_saved_game_file_type type)
{
	wchar_t const *name = L"unknown";
	wchar_t const *file_names[] =
	{
		L"profile",
		L"slayer",
		L"koth",
		L"race",
		L"oddball",
		L"juggernaut",
		L"headhunter",
		L"ctf",
		L"assault",
		L"territories"
	};

	if (type >= 0 && type < NUMBEROF(file_names))
	{
		name = file_names[type];
	}

	return name;
}

static string_id saved_game_file_get_display_id(e_saved_game_file_type saved_game_file_type)
{
	string_id display_id = _string_id_empty_string;
	string_id display_ids[] =
	{
		_string_id_player_profile_display_name,
		_string_id_slayer_display_name,
		_string_id_koth_display_name,
		_string_id_race_display_name,
		_string_id_oddball_display_name,
		_string_id_juggernaut_display_name,
		_string_id_headhunter_display_name,
		_string_id_ctf_display_name,
		_string_id_assault_display_name,
		_string_id_territories_display_name
	};

	if (saved_game_file_type >= 0 && saved_game_file_type < NUMBEROF(display_ids))
	{
		display_id = display_ids[saved_game_file_type];
	}

	return display_id;
}

bool saved_game_is_default_from_saved_game_file_index(long saved_game_file_index)
{
	return TEST_FLAG(saved_game_file_index, _saved_game_file_index_default_bit);
}

short enumerated_index_from_saved_game_file_index(long saved_game_file_index)
{
	short enumerated_index = (saved_game_file_index & SAVED_GAME_FILE_INDEX_MASK(enumerated_index)) >> _saved_game_file_index_enumerated_index_first_bit;

	match_assert(THIS_FILE, 1853, 0<=enumerated_index && enumerated_index<=k_maximum_enumerated_saved_game_files_any_type_per_memory_unit);

	return enumerated_index;
}

e_memory_unit memory_unit_from_saved_game_file_index(long saved_game_file_index)
{
	e_memory_unit mu = (e_memory_unit)((saved_game_file_index & SAVED_GAME_FILE_INDEX_MASK(memory_unit)) >> _saved_game_file_index_memory_unit_first_bit);

	match_assert(THIS_FILE, 1861, 0<=mu && mu<k_number_of_supported_memory_units);

	return mu;
}

e_saved_game_file_type type_from_saved_game_file_index(long saved_game_file_index)
{
	e_saved_game_file_type type = (e_saved_game_file_type)(saved_game_file_index & SAVED_GAME_FILE_INDEX_MASK(type));

	match_assert(THIS_FILE, 1869, type<k_number_of_saved_game_file_types);

	return type;
}

long salt_from_saved_game_file_index(long saved_game_file_index)
{
	long salt = (saved_game_file_index & SAVED_GAME_FILE_INDEX_MASK(salt)) >> _saved_game_file_index_salt_first_bit;

	return salt;
}

e_saved_game_file_error saved_game_files_get_last_error(void)
{
	return g_saved_game_files_globals.last_error;
}

void saved_game_files_reset_last_error(void)
{
	saved_game_files_set_last_error(_saved_game_file_error_none);
}

static void saved_game_files_set_last_error(e_saved_game_file_error error)
{
	g_saved_game_files_globals.last_error = error;
}

long saved_game_files_compute_storage_block_count(e_saved_game_file_type saved_game_file_type)
{
	long size = saved_game_file_size(saved_game_file_type);

	return saved_game_files_compute_storage_block_count_direct(size);
}

long saved_game_files_compute_storage_block_count_direct(long size)
{
	return (size + k_storage_block_size - 1) / k_storage_block_size;
}

bool saved_game_files_sufficient_storage_block_available(long block_count)
{
	long storage_bytes_required = block_count * k_storage_block_size;
	char ascii_mu_path[MAX_PATH];
	ULARGE_INTEGER storage_bytes_available;
	ULARGE_INTEGER unused_bytes_total;
	ULARGE_INTEGER unused_free_bytes_total;
	BOOL success;

	saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, ascii_mu_path, sizeof(ascii_mu_path));
	success = GetDiskFreeSpaceExA(ascii_mu_path, &storage_bytes_available, &unused_bytes_total, &unused_free_bytes_total);

	return success && storage_bytes_available.QuadPart >= storage_bytes_required;
}

bool saved_game_files_verify_storage_requirements(void)
{
	return true;
}

bool get_saved_game_full_path(wchar_t const *in_directory_path, e_saved_game_file_type saved_game_file_type, c_static_wchar_string<256> *out_full_path)
{
	match_assert(THIS_FILE, 1957, in_directory_path);
	match_assert(THIS_FILE, 1958, out_full_path);

	out_full_path->set(in_directory_path);
	out_full_path->append(saved_game_file_get_file_name(saved_game_file_type));

	return true;
}

bool get_saved_game_full_display_name(wchar_t const *display_name, e_saved_game_file_type saved_game_file_type, e_language language, c_static_wchar_string<128> *out_full_display_name)
{
	bool success = true;

	match_assert(THIS_FILE, 1972, display_name);
	match_assert(THIS_FILE, 1973, out_full_display_name);

	out_full_display_name->clear();

	c_static_wchar_string<512> prefix_string;
	prefix_string.clear();

	if (language != _language_invalid)
	{
		if (g_saved_game_files_globals.saved_game_defaults_index != NONE)
		{
			string_id display_id = saved_game_file_get_display_id(saved_game_file_type);

			if (multilingual_unicode_string_list_test_string(g_saved_game_files_globals.saved_game_defaults_index, display_id))
			{
				string_list_get_hardcoded_normal_string_by_language(g_saved_game_files_globals.saved_game_defaults_index, display_id, language, &prefix_string);
				out_full_display_name->set(prefix_string);
				out_full_display_name->append(k_dashboard_separator_string);
			}
		}
		else
		{
			error(_error_silent, "can't change a saved game correctly outside of the ui!!!");
		}
	}

	out_full_display_name->append(display_name);

	return success;
}

static void parse_full_saved_game_display_name(wchar_t const *full_display_name, e_saved_game_file_type saved_game_file_type, c_enum<e_language, char, 0, k_language_count> *out_language, c_static_wchar_string<17> *out_display_name)
{
	string_id display_id;
	long language;

	match_assert(THIS_FILE, 2007, full_display_name);
	match_assert(THIS_FILE, 2008, out_display_name);

	*out_language = _language_invalid;
	out_display_name->set(full_display_name);

	display_id = saved_game_file_get_display_id(saved_game_file_type);
	language = g_saved_game_files_globals.current_language;

	for (long language_index = 0; language_index < k_language_count; language_index++)
	{
		e_language actual_language = (e_language)((language + language_index) % k_language_count);

		match_assert(THIS_FILE, 2020, IN_RANGE(actual_language, k_first_language, k_language_count-1));

		c_static_wchar_string<512> prefix_string;
		string_list_get_hardcoded_normal_string_by_language(g_saved_game_files_globals.saved_game_defaults_index, display_id, actual_language, &prefix_string);
		prefix_string.append(k_dashboard_separator_string);

		long length = prefix_string.length();

		if (ustrncmp(full_display_name, prefix_string, length) == 0)
		{
			*out_language = actual_language;
			out_display_name->set(&full_display_name[length]);
			break;
		}
	}
}

bool saved_game_create_metadata_image(wchar_t const *directory_path, e_saved_game_file_type saved_game_file_type)
{
	bool success = false;
	byte const *metadata_image = NULL;
	long metadata_image_size = 0;

	if (IN_RANGE(saved_game_file_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type))
	{
		metadata_image = k_game_variant_metadata_image;
		metadata_image_size = sizeof(k_game_variant_metadata_image);
	}

	if (!metadata_image)
	{
		success = true;
	}
	else
	{
		s_file_reference image_file;
		unsigned long error_code;
		c_static_string<256> image_full_path;

		image_full_path.set(directory_path);
		image_full_path.append("SaveImage.xbx");

		success = file_reference_create_from_path(&image_file, image_full_path, false) &&
			file_create(&image_file) &&
			file_open(&image_file, FLAG(_permission_write_bit), &error_code) &&
			file_write(&image_file, metadata_image_size, metadata_image) &&
			file_close(&image_file);
	}

	return success;
}

c_saved_game_file_enumerator::c_saved_game_file_enumerator(s_saved_game_file_memory_unit_map const *memory_unit_map) :
	m_memory_unit_map(memory_unit_map),
	m_enumerated_index(0)
{
	match_assert(THIS_FILE, 2087, m_memory_unit_map);
}

bool c_saved_game_file_enumerator::next(s_enumerated_saved_game_file *out_file, long *out_enumerated_index)
{
	match_assert(THIS_FILE, 2094, out_file);
	match_assert(THIS_FILE, 2095, out_enumerated_index);

	bool found = false;

	if (m_enumerated_index < m_memory_unit_map->saved_game_files.count())
	{
		*out_file = *m_memory_unit_map->saved_game_files.get(m_enumerated_index);
		*out_enumerated_index = m_enumerated_index;
		m_enumerated_index++;
		found = true;
	}

	return found;
}

void saved_game_files_add_default_game_variant(s_game_variant const *default_variant)
{
	match_assert(THIS_FILE, 2113, default_variant);

	if (g_saved_game_main_menu_globals && !g_saved_game_main_menu_globals->default_saved_game_files.full())
	{
		s_saved_game_file_default default_file;

		default_file.data.game_variant = *default_variant;
		default_file.saved_game_file_type = game_variant_get_file_type(&default_file.data.game_variant);
		g_saved_game_main_menu_globals->default_saved_game_files.push_back(default_file);
	}
}

void saved_game_files_add_tracked_saved_game(long saved_game_file_index)
{
	s_in_game_saved_game_file *tracked_file;

	match_assert(THIS_FILE, 2130, g_saved_game_main_menu_globals!=NULL);
	match_assert(THIS_FILE, 2131, !g_saved_game_files_globals.cached_saved_game_files.full());
	match_assert(THIS_FILE, 2132, saved_game_file_index!=NONE);

	g_saved_game_files_globals.cached_saved_game_files.push();
	tracked_file = g_saved_game_files_globals.cached_saved_game_files.get_top();
	tracked_file->saved_game_file_index = saved_game_file_index;
}

long saved_game_files_refresh_tracked_saved_game(long saved_game_file_index)
{
	match_assert(THIS_FILE, 2144, g_saved_game_main_menu_globals);

	long new_saved_game_file_index = NONE;

	if (g_saved_game_files_globals.cached_saved_game_files_valid)
	{
		s_in_game_saved_game_file *tracked_file = NULL;

		for (long index = 0, count = g_saved_game_files_globals.cached_saved_game_files.count(); index < count; index++)
		{
			if (g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index != NONE &&
				g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index == saved_game_file_index)
			{
				tracked_file = g_saved_game_files_globals.cached_saved_game_files.get(index);
				break;
			}
		}

		match_assert(THIS_FILE, 2163, tracked_file!=NULL);

		{
			e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);
			e_memory_unit memory_unit = _memory_unit_hard_drive;

			if (saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
			{
				new_saved_game_file_index = build_saved_game_file_index(
					saved_game_file_type,
					memory_unit,
					enumerated_index_from_saved_game_file_index(saved_game_file_index),
					g_saved_game_main_menu_globals->saved_game_file_index_salt,
					true);
			}
			else
			{
				char unused_drive_letter;

				if (g_saved_game_main_menu_globals && input_gamepad_has_memory_unit(memory_unit, &unused_drive_letter))
				{
					c_saved_game_file_enumerator enumerator(&g_saved_game_main_menu_globals->memory_unit_maps[memory_unit]);
					s_enumerated_saved_game_file file;
					long enumerated_index;

					while (enumerator.next(&file, &enumerated_index))
					{
						if (file.type == saved_game_file_type &&
							wcsncmp(tracked_file->saved_game_file.directory_path, file.directory_path, MAX_PATH) == 0)
						{
							match_assert(THIS_FILE, 2196, file.original_language==tracked_file->saved_game_file.original_language);

							new_saved_game_file_index = build_saved_game_file_index(
								saved_game_file_type,
								memory_unit,
								enumerated_index,
								g_saved_game_main_menu_globals->saved_game_file_index_salt,
								false);
							break;
						}
					}
				}
			}
		}

		if (new_saved_game_file_index != NONE)
		{
			saved_game_files_remove_tracked_saved_game(saved_game_file_index);
			saved_game_files_add_tracked_saved_game(new_saved_game_file_index);
		}
	}
	else if (g_saved_game_main_menu_globals->saved_game_file_index_salt == salt_from_saved_game_file_index(saved_game_file_index))
	{
		e_saved_game_file_type saved_game_file_type = type_from_saved_game_file_index(saved_game_file_index);
		e_memory_unit memory_unit = _memory_unit_hard_drive;

		if (saved_game_is_default_from_saved_game_file_index(saved_game_file_index))
		{
			new_saved_game_file_index = build_saved_game_file_index(
				saved_game_file_type,
				memory_unit,
				enumerated_index_from_saved_game_file_index(saved_game_file_index),
				g_saved_game_main_menu_globals->saved_game_file_index_salt,
				true);
		}
		else
		{
			s_enumerated_saved_game_file file;
			bool found_entry = get_cached_saved_game_file_entry(saved_game_file_index, &file);

			if (found_entry)
			{
				match_assert(THIS_FILE, 2243, file.type==saved_game_file_type);

				new_saved_game_file_index = saved_game_file_index;
			}
		}
	}

	return new_saved_game_file_index;
}

void saved_game_files_remove_tracked_saved_game(long saved_game_file_index)
{
	match_assert(THIS_FILE, 2255, !g_saved_game_files_globals.cached_saved_game_files.empty());
	match_assert(THIS_FILE, 2256, saved_game_file_index!=NONE);

	for (long index = 0, count = g_saved_game_files_globals.cached_saved_game_files.count(); index < count; index++)
	{
		if (g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index != NONE &&
			g_saved_game_files_globals.cached_saved_game_files.get(index)->saved_game_file_index == saved_game_file_index)
		{
			long top_index = g_saved_game_files_globals.cached_saved_game_files.top();

			if (index != top_index)
			{
				*g_saved_game_files_globals.cached_saved_game_files.get(index) = *g_saved_game_files_globals.cached_saved_game_files.get(top_index);
			}

			g_saved_game_files_globals.cached_saved_game_files.pop();
			break;
		}
	}
}

long saved_game_file_fixup_index_post_delete(long deleted_saved_game_file_index, long saved_game_file_index)
{
	long fixup_saved_game_file_index = saved_game_file_index;

	match_assert(THIS_FILE, 2286, !saved_game_is_default_from_saved_game_file_index(deleted_saved_game_file_index));

	if (!saved_game_is_default_from_saved_game_file_index(saved_game_file_index) && g_saved_game_main_menu_globals)
	{
		e_memory_unit memory_unit = memory_unit_from_saved_game_file_index(saved_game_file_index);
		e_memory_unit deleted_memory_unit = memory_unit_from_saved_game_file_index(deleted_saved_game_file_index);

		if (deleted_memory_unit == memory_unit)
		{
			long saved_game_file_index_salt = salt_from_saved_game_file_index(saved_game_file_index);
			long fixup_absolute_index = enumerated_index_from_saved_game_file_index(saved_game_file_index);
			long deleted_absolute_index = enumerated_index_from_saved_game_file_index(deleted_saved_game_file_index);

			match_assert(THIS_FILE, 2303, fixup_absolute_index!=deleted_absolute_index);
			match_assert(THIS_FILE, 2304, saved_game_file_index_salt==g_saved_game_main_menu_globals->saved_game_file_index_salt);

			if (fixup_absolute_index > deleted_absolute_index)
			{
				fixup_absolute_index--;
				fixup_saved_game_file_index = build_saved_game_file_index(
					type_from_saved_game_file_index(saved_game_file_index),
					memory_unit,
					fixup_absolute_index,
					g_saved_game_main_menu_globals->saved_game_file_index_salt,
					false);
			}
		}
	}

	return fixup_saved_game_file_index;
}

void saved_game_file_write_non_roamable_title_data(void const *buffer, long size, bool volatile *done)
{
}

void saved_game_file_read_non_roamable_title_data(void *buffer, long size, bool volatile *done)
{
}

void saved_game_files_lock_file_for_metadata_update(long saved_game_file_index, bool volatile **out_done_flag)
{
	unsigned long current_thread_id = GetCurrentThreadId();

	match_assert(THIS_FILE, 2343, out_done_flag);
	match_assert(THIS_FILE, 2344, g_saved_game_files_globals.saved_game_file_metadata_update_done || g_saved_game_files_globals.locked_thread_id==current_thread_id);

	async_yield_until_done(&g_saved_game_files_globals.saved_game_file_metadata_update_done, true);

	g_saved_game_files_globals.saved_game_file_metadata_update_done = false;
	g_saved_game_files_globals.locked_saved_game_file_index = saved_game_file_index;
	g_saved_game_files_globals.locked_thread_id = current_thread_id;
	*out_done_flag = &g_saved_game_files_globals.saved_game_file_metadata_update_done;
}

bool saved_game_file_write_nonblocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size, s_saved_game_io_completion *in_out_completion)
{
	bool queued = false;

	match_assert(THIS_FILE, 2365, new_display_name);
	match_assert(THIS_FILE, 2366, buffer || size==0);
	match_assert(THIS_FILE, 2367, in_out_completion);

	c_saved_game_metadata_updater *metadata_updater = NULL;
	s_enumerated_saved_game_file file;

	if (get_cached_saved_game_file_entry(saved_game_file_index, &file))
	{
		if (must_synchronize_metadata_display_name_with_name(saved_game_file_index, new_display_name))
		{
			if (g_saved_game_main_menu_globals)
			{
				bool volatile *metadata_lock_flag;

				saved_game_files_lock_file_for_metadata_update(saved_game_file_index, &metadata_lock_flag);
				match_assert(THIS_FILE, 2382, metadata_lock_flag);

				metadata_updater = new (get_metadata_updater_pointer(in_out_completion)) c_saved_game_metadata_updater(
					saved_game_file_index,
					&file,
					new_display_name,
					&g_saved_game_main_menu_globals->auxilary_buffer,
					metadata_lock_flag);
			}
		}
		else
		{
			metadata_updater = new (get_metadata_updater_pointer(in_out_completion)) c_saved_game_metadata_updater(saved_game_file_index, &file);
		}
	}

	if (metadata_updater)
	{
		queued = saved_game_async_queue_write(metadata_updater, buffer, size, false, in_out_completion);
	}

	return queued;
}

static bool must_synchronize_metadata_display_name_with_name(long saved_game_file_index, wchar_t const *new_game_display_name)
{
	bool must_synchronize = false;

	match_assert(THIS_FILE, 914, new_game_display_name);

	s_enumerated_saved_game_file data;

	if (get_cached_saved_game_file_entry(saved_game_file_index, &data) &&
		new_game_display_name &&
		*new_game_display_name &&
		ustrncmp(data.display_name, new_game_display_name, k_saved_game_file_display_name_length) != 0)
	{
		must_synchronize = true;
	}

	return must_synchronize;
}

long saved_game_file_size(e_saved_game_file_type saved_game_file_type)
{
	long size = 0;

	switch (saved_game_file_type)
	{
	case _saved_game_file_type_player_profile:
		size = sizeof(s_player_profile);
		break;
	case _saved_game_file_type_game_variant_slayer:
	case _saved_game_file_type_game_variant_koth:
	case _saved_game_file_type_game_variant_race:
	case _saved_game_file_type_game_variant_oddball:
	case _saved_game_file_type_game_variant_juggernaut:
	case _saved_game_file_type_game_variant_headhunter:
	case _saved_game_file_type_game_variant_ctf:
	case _saved_game_file_type_game_variant_assault:
	case _saved_game_file_type_game_variant_territories:
		size = sizeof(s_game_variant);
		break;
	default:
		match_unreachable(THIS_FILE, 2440);
	}

	return size;
}

bool saved_game_file_read_auxilary_data_nonblocking(long saved_game_file_index, void *header, long header_size, void *data, long data_size, s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 2454, header || header_size==0);
	match_assert(THIS_FILE, 2455, completion);

	bool success = false;
	c_static_wchar_string<256> auxilary_filename;

	if (saved_game_file_get_auxilary_file_path(saved_game_file_index, &auxilary_filename))
	{
		success = saved_game_async_queue_auxilary_read(auxilary_filename, header, header_size, data, data_size, false, completion);
	}

	return success;
}

bool saved_game_file_write_auxilary_data_nonblocking(long saved_game_file_index, void const *header, long header_size, void const *data, long data_size, s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 2476, completion);

	bool success = false;
	c_static_wchar_string<256> auxilary_filename;

	if (saved_game_file_get_auxilary_file_path(saved_game_file_index, &auxilary_filename))
	{
		success = saved_game_async_queue_auxilary_write(auxilary_filename, header, header_size, data, data_size, false, completion);
	}

	return success;
}

bool saved_game_file_write_non_roamable_title_data_nonblocking(void const *buffer, long size, s_mini_saved_game_io_completion *completion)
{
	return saved_game_async_queue_title_write(buffer, size, completion);
}

bool saved_game_file_read_non_roamable_title_data_nonblocking(void *buffer, long size, s_mini_saved_game_io_completion *completion)
{
	return saved_game_async_queue_title_read(buffer, size, completion);
}

static long saved_game_files_get_certifiable_total_saved_game_files_count(e_memory_unit memory_unit)
{
	long count = 0;

	return count;
}

static void string_list_get_hardcoded_normal_string_by_language(long string_list_index, string_id string, e_language language, c_static_wchar_string<512> *buffer)
{
	wchar_t const *hardcoded_string = L"";

	switch (string)
	{
	case _string_id_player_profile_display_name:
		hardcoded_string = get_hardcoded_player_profile_display_name_string(language);
		break;
	case _string_id_slayer_display_name:
		hardcoded_string = get_hardcoded_slayer_display_name_string(language);
		break;
	case _string_id_koth_display_name:
		hardcoded_string = get_hardcoded_koth_display_name_string(language);
		break;
	case _string_id_race_display_name:
		hardcoded_string = get_hardcoded_race_display_name_string(language);
		break;
	case _string_id_oddball_display_name:
		hardcoded_string = get_hardcoded_oddball_display_name_string(language);
		break;
	case _string_id_juggernaut_display_name:
		hardcoded_string = get_hardcoded_juggernaut_display_name_string(language);
		break;
	case _string_id_headhunter_display_name:
		hardcoded_string = get_hardcoded_headhunter_display_name_string(language);
		break;
	case _string_id_ctf_display_name:
		hardcoded_string = get_hardcoded_ctf_display_name_string(language);
		break;
	case _string_id_assault_display_name:
		hardcoded_string = get_hardcoded_assault_display_name_string(language);
		break;
	case _string_id_territories_display_name:
		hardcoded_string = get_hardcoded_territories_display_name_string(language);
		break;
	case _string_id_playlist_display_name:
		hardcoded_string = get_hardcoded_playlist_display_name_string(language);
		break;
	case _string_id_default_player_profile_name:
		hardcoded_string = get_hardcoded_default_player_profile_name_string(language);
		break;
	default:
		match_halt(THIS_FILE, 3054);
		break;
	}

	buffer->set(hardcoded_string);

#ifdef TAG_BUILD
	if (string_list_index != NONE)
	{
		c_static_wchar_string<512> old_string;

		string_list_get_normal_string_by_language(string_list_index, string, language, &old_string);
		match_assert(THIS_FILE, 3066, ustrcmp(buffer->get_string(), old_string.get_string()) == 0);
	}
#endif
}

static wchar_t const *get_hardcoded_player_profile_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Profile";
		break;
	case _language_japanese:
		string = L"\x30d7\x30ec\x30a4\x30e4\x30fc";
		break;
	case _language_german:
		string = L"Profil";
		break;
	case _language_french:
		string = L"Profil";
		break;
	case _language_spanish:
		string = L"Perfil";
		break;
	case _language_italian:
		string = L"Profilo";
		break;
	case _language_korean:
		string = L"\xd504\xb85c\xd544";
		break;
	case _language_traditional_chinese:
		string = L"\x8a2d\x5b9a\x6a94";
		break;
	case _language_portuguese:
		string = L"Profile";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_slayer_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Slayer";
		break;
	case _language_japanese:
		string = L"Slayer";
		break;
	case _language_german:
		string = L"Showdown";
		break;
	case _language_french:
		string = L"Assassin";
		break;
	case _language_spanish:
		string = L"Asesino";
		break;
	case _language_italian:
		string = L"Massacro";
		break;
	case _language_korean:
		string = L"Slayer";
		break;
	case _language_traditional_chinese:
		string = L"\x6bba\x622e\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Slayer";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_koth_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"King of the Hill";
		break;
	case _language_japanese:
		string = L"King of the Hill";
		break;
	case _language_german:
		string = L"H\xfcgelk\xf6nig";
		break;
	case _language_french:
		string = L"Roi de la colline";
		break;
	case _language_spanish:
		string = L"Rey de la colina";
		break;
	case _language_italian:
		string = L"Re della collina";
		break;
	case _language_korean:
		string = L"King of the Hill";
		break;
	case _language_traditional_chinese:
		string = L"\x5c71\x4e18\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"King of the Hill";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_race_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Race";
		break;
	case _language_japanese:
		string = L"Race";
		break;
	case _language_german:
		string = L"Rennen";
		break;
	case _language_french:
		string = L"Course";
		break;
	case _language_spanish:
		string = L"Carrera";
		break;
	case _language_italian:
		string = L"Corsa";
		break;
	case _language_korean:
		string = L"Race";
		break;
	case _language_traditional_chinese:
		string = L"\x7af6\x901f\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Race";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_oddball_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Oddball";
		break;
	case _language_japanese:
		string = L"Oddball";
		break;
	case _language_german:
		string = L"Oddball";
		break;
	case _language_french:
		string = L"Cr\xe2ne";
		break;
	case _language_spanish:
		string = L"Bola loca";
		break;
	case _language_italian:
		string = L"Teschio";
		break;
	case _language_korean:
		string = L"Oddball";
		break;
	case _language_traditional_chinese:
		string = L"\x4fdd\x885b\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Oddball";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_juggernaut_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Juggernaut";
		break;
	case _language_japanese:
		string = L"Juggernaut";
		break;
	case _language_german:
		string = L"Moloch";
		break;
	case _language_french:
		string = L"Mastodonte";
		break;
	case _language_spanish:
		string = L"Juggernaut";
		break;
	case _language_italian:
		string = L"Juggernaut";
		break;
	case _language_korean:
		string = L"Juggernaut";
		break;
	case _language_traditional_chinese:
		string = L"\x6bc0\x6ec5\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Juggernaut";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_headhunter_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Headhunter";
		break;
	case _language_japanese:
		string = L"Headhunter";
		break;
	case _language_german:
		string = L"Kopfj\xe4ger";
		break;
	case _language_french:
		string = L"Chasseur de t\xeates";
		break;
	case _language_spanish:
		string = L"Cazarrecompensas";
		break;
	case _language_italian:
		string = L"Cacciatore di teste";
		break;
	case _language_korean:
		string = L"Headhunter";
		break;
	case _language_traditional_chinese:
		string = L"\x7375\x982d\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Headhunter";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_ctf_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Capture the Flag";
		break;
	case _language_japanese:
		string = L"Capture the Flag";
		break;
	case _language_german:
		string = L"Kampf um die Flagge";
		break;
	case _language_french:
		string = L"Capture du drapeau";
		break;
	case _language_spanish:
		string = L"Capturar la bandera";
		break;
	case _language_italian:
		string = L"Conquista la bandiera";
		break;
	case _language_korean:
		string = L"Capture the Flag";
		break;
	case _language_traditional_chinese:
		string = L"\x6436\x65d7\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Capture the Flag";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_assault_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Assault";
		break;
	case _language_japanese:
		string = L"Assault";
		break;
	case _language_german:
		string = L"Angriff";
		break;
	case _language_french:
		string = L"Assaut";
		break;
	case _language_spanish:
		string = L"Asalto";
		break;
	case _language_italian:
		string = L"Assalto";
		break;
	case _language_korean:
		string = L"Assault";
		break;
	case _language_traditional_chinese:
		string = L"\x7a81\x64ca\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Assault";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_territories_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Territories";
		break;
	case _language_japanese:
		string = L"Territories";
		break;
	case _language_german:
		string = L"Territorien";
		break;
	case _language_french:
		string = L"Territoires";
		break;
	case _language_spanish:
		string = L"Territorios";
		break;
	case _language_italian:
		string = L"Territori";
		break;
	case _language_korean:
		string = L"Territories";
		break;
	case _language_traditional_chinese:
		string = L"\x9818\x571f\x4e4b\x738b";
		break;
	case _language_portuguese:
		string = L"Territories";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_playlist_display_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Playlist";
		break;
	case _language_japanese:
		string = L"\x30d7\x30ec\x30a4\x30ea\x30b9\x30c8";
		break;
	case _language_german:
		string = L"Spielliste";
		break;
	case _language_french:
		string = L"Liste";
		break;
	case _language_spanish:
		string = L"Lista de juego";
		break;
	case _language_italian:
		string = L"Elenco partite";
		break;
	case _language_korean:
		string = L"\xac8c\xc784 \xbaa9\xb85d";
		break;
	case _language_traditional_chinese:
		string = L"\x904a\x6232\x6e05\x55ae";
		break;
	case _language_portuguese:
		string = L"Playlist";
		break;
	}

	return string;
}

static wchar_t const *get_hardcoded_default_player_profile_name_string(e_language language)
{
	wchar_t const *string = L"";

	switch (language)
	{
	default:
	case _language_english:
		string = L"Default";
		break;
	case _language_japanese:
		string = L"Player";
		break;
	case _language_german:
		string = L"Standard";
		break;
	case _language_french:
		string = L"Par d\xe9" L"faut";
		break;
	case _language_spanish:
		string = L"Predeterminada";
		break;
	case _language_italian:
		string = L"Predefinito";
		break;
	case _language_korean:
		string = L"Default";
		break;
	case _language_traditional_chinese:
		string = L"\x9810\x8a2d";
		break;
	case _language_portuguese:
		string = L"Default";
		break;
	}

	return string;
}

/* the directory of all saved games, in a buffer of MAX_PATH characters; the name is ours, nothing in the tools calls it */
bool saved_game_files_get_root_directory(wchar_t *full_path)
{
	return pc_file_system_get_path(_file_type_saved_games, NULL, full_path, false);
}
