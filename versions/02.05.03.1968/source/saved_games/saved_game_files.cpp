/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/threads_windows.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/game_preferences.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"
#include "text/text_group.h"
#include "text/unicode.h"

#ifdef _XBOX
#include "saved_games/game_state_xbox.h"
#endif

#include <stdio.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\saved_games\\saved_game_files.cpp"

enum
{
	k_memory_unit_pathname_length = 8,
	k_maximum_untitled_saved_games = 999,
	k_checksum_chunk_size = 512,
	k_minimum_free_disk_space = 40 * MEG
};

/* The results of saved_game_perform_file_system_checks. */
enum
{
	_saved_game_file_system_ok = 0,
	_saved_game_file_system_out_of_disk_space,
	_saved_game_file_system_too_many_saved_games
};

enum
{
	_saved_game_file_string_untitled_profile_name_format = 2
};

#define SAVED_GAME_FILE_STRINGS_TAG_NAME "ui\\saved_game_file_strings"

/* ---------- types */

struct enumerated_saved_game_file
{
	char full_path[256];
	wchar_t display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH];
	short type;
	short index;
	bool default_file;
	bool checksum_valid;
};

struct _saved_game_files_globals
{
	file_reference memory_unit_mapfile;
	mutex *general_mutex;
	mutex *mapfile_mutex;
	short next_enumerated_profile_index;
	bool initialized;
	bool memory_units_dirty;
	bool enumeration_in_progress;
};

/* ---------- prototypes */

static bool find_and_create_directory_if_necessary(char *path);
static bool memory_units_have_changed_since_last_enumeration(void);
static void enumerate_memory_units(void);
static bool enumerate_saved_game_files_start(e_memory_unit memory_unit);
static bool enumerate_saved_game_files_end(e_memory_unit memory_unit);
static short enumerate_default_profiles(void);
static short enumerate_default_game_variants(void);
static short enumerate_default_player_profiles(void);
static bool enumerate_saved_game_file(enumerated_saved_game_file *file);
static bool enumerate_mapfile_start(e_memory_unit memory_unit);
static bool enumerate_mapfile_end(e_memory_unit memory_unit);
static bool enumerate_saved_game_file_from_mapfile(enumerated_saved_game_file *file);
static bool get_nth_entry_in_mapfile(e_memory_unit memory_unit, word n, enumerated_saved_game_file *file);
static bool set_nth_entry_in_mapfile(e_memory_unit memory_unit, word n, enumerated_saved_game_file const *file);
static bool append_entry_to_mapfile(e_memory_unit memory_unit, enumerated_saved_game_file const *file, long *profile_index);
static long count_enumerated_profiles_in_mapfile(e_memory_unit memory_unit);
static bool remove_nth_entry_in_mapfile(e_memory_unit memory_unit, word n);
static bool saved_game_files_take_mapfile_mutex(void);
static void saved_game_files_release_mapfile_mutex(void);
static long build_saved_game_file_index(long type, e_memory_unit memory_unit, long enumerated_index, bool is_default, bool checksum_valid);

/* ---------- globals */

static char const *memory_unit_mapfile_paths[k_number_of_memory_units] =
{
	SAVED_GAMES_DIRECTORY "\\hdmu.map",
	SAVED_GAMES_DIRECTORY "\\cmu00.map",
	SAVED_GAMES_DIRECTORY "\\cmu01.map",
	SAVED_GAMES_DIRECTORY "\\cmu10.map",
	SAVED_GAMES_DIRECTORY "\\cmu11.map",
	SAVED_GAMES_DIRECTORY "\\cmu20.map",
	SAVED_GAMES_DIRECTORY "\\cmu21.map",
	SAVED_GAMES_DIRECTORY "\\cmu30.map",
	SAVED_GAMES_DIRECTORY "\\cmu31.map"
};

_saved_game_files_globals saved_game_files_globals;

/* ---------- public code */

void saved_game_files_initialize(void)
{
	if (!find_and_create_directory_if_necessary(SAVED_GAMES_DIRECTORY))
	{
		error(_error_silent, "failed to find/create '%s' directory", SAVED_GAMES_DIRECTORY);
	}

	if (!find_and_create_directory_if_necessary(PLAYER_PROFILES_DIRECTORY))
	{
		error(_error_silent, "failed to find/create '%s' directory", PLAYER_PROFILES_DIRECTORY);
	}

	if (!find_and_create_directory_if_necessary(DEFAULT_PLAYER_PROFILES_DIRECTORY))
	{
		error(_error_silent, "failed to find/create '%s' directory", DEFAULT_PLAYER_PROFILES_DIRECTORY);
	}

	if (!find_and_create_directory_if_necessary(GAME_VARIANTS_DIRECTORY))
	{
		error(_error_silent, "failed to find/create '%s' directory", GAME_VARIANTS_DIRECTORY);
	}

	if (!find_and_create_directory_if_necessary(DEFAULT_GAME_VARIANTS_DIRECTORY))
	{
		error(_error_silent, "failed to find/create '%s' directory", DEFAULT_GAME_VARIANTS_DIRECTORY);
	}

	csmemset(&saved_game_files_globals, 0, sizeof(saved_game_files_globals));
	saved_game_files_globals.memory_units_dirty = true;
	saved_game_files_globals.general_mutex = NULL;
	saved_game_files_globals.mapfile_mutex = NULL;
	saved_game_files_globals.initialized = (saved_game_files_globals.general_mutex = create_mutex()) != NULL
		&& (saved_game_files_globals.mapfile_mutex = create_mutex()) != NULL;
	match_vassert(THIS_FILE, 160, saved_game_files_globals.initialized == true, "failed to initialize saved game files");

	player_profiles_initialize();
	game_variants_initialize();
}

void saved_game_files_dispose(void)
{
	if (saved_game_files_globals.general_mutex)
	{
		dispose_mutex(saved_game_files_globals.general_mutex);
		saved_game_files_globals.general_mutex = NULL;
	}

	if (saved_game_files_globals.mapfile_mutex)
	{
		dispose_mutex(saved_game_files_globals.mapfile_mutex);
		saved_game_files_globals.mapfile_mutex = NULL;
	}

	player_profiles_dispose();
	game_variants_dispose();
	saved_game_files_globals.initialized = false;
}

char *saved_game_files_build_ascii_memory_unit_pathname(e_memory_unit memory_unit, char *buffer, short buffer_length)
{
	char drive_letter;

	match_assert(THIS_FILE, 197, memory_unit<k_number_of_memory_units);
	match_assert(THIS_FILE, 198, buffer!=NULL);
	match_assert(THIS_FILE, 199, buffer_length>0);

	if (input_gamepad_has_memory_unit(memory_unit, &drive_letter))
	{
		_snprintf(buffer, buffer_length, "%c:\\", drive_letter);
		buffer[buffer_length - 1] = '\0';
	}
	else
	{
		*buffer = '\0';
	}

	return buffer;
}

wchar_t *saved_game_files_build_unicode_memory_unit_pathname(e_memory_unit memory_unit, wchar_t *buffer, short buffer_length)
{
	char drive_letter;

	match_assert(THIS_FILE, 221, memory_unit<k_number_of_memory_units);
	match_assert(THIS_FILE, 222, buffer!=NULL);
	match_assert(THIS_FILE, 223, buffer_length>0);

	if (input_gamepad_has_memory_unit(memory_unit, &drive_letter))
	{
		usnprintf(buffer, buffer_length, L"%hc:\\", drive_letter);
		buffer[buffer_length - 1] = L'\0';
	}
	else
	{
		*buffer = L'\0';
	}

	return buffer;
}

void saved_game_files_enumerate_available_to_controller(char controller_index, word saved_game_file_type, word *number_of_profiles, long *const player_profile_indices, bool include_default_profiles)
{
	match_assert(THIS_FILE, 248, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));
	match_assert(THIS_FILE, 249, saved_game_file_type>=0 && saved_game_file_type<NUMBER_OF_SAVED_GAME_FILE_TYPES);
	match_assert(THIS_FILE, 250, number_of_profiles);
	match_assert(THIS_FILE, 251, player_profile_indices);

	if (saved_game_files_take_mutex())
	{
		if (memory_units_have_changed_since_last_enumeration())
		{
			enumerate_memory_units();
		}

		if (saved_game_files_take_mapfile_mutex())
		{
			long memory_units_to_enumerate = controller_index == k_no_controller ? k_number_of_memory_units : k_number_of_default_memory_units + k_memory_unit_slots_per_gamepad;
			long next_memory_unit = _memory_unit_hard_drive;
			long number_of_enumerated_files = 0;

			for (long slot_index = 0; slot_index < memory_units_to_enumerate && number_of_enumerated_files < *number_of_profiles; slot_index++)
			{
				e_memory_unit memory_unit = (e_memory_unit)next_memory_unit;
				long number_of_profiles_in_mapfile = count_enumerated_profiles_in_mapfile(memory_unit);

				if (number_of_profiles_in_mapfile > 0 && enumerate_mapfile_start(memory_unit))
				{
					enumerated_saved_game_file file;

					for (long enumerated_index = 0;
						number_of_enumerated_files < *number_of_profiles && enumerated_index < number_of_profiles_in_mapfile && enumerate_saved_game_file_from_mapfile(&file);
						enumerated_index++)
					{
						if (file.type == saved_game_file_type && (include_default_profiles == true || !file.default_file))
						{
							player_profile_indices[number_of_enumerated_files] = build_saved_game_file_index(saved_game_file_type, memory_unit, enumerated_index, file.default_file, file.checksum_valid);
							number_of_enumerated_files++;
						}
					}

					enumerate_mapfile_end(memory_unit);
				}

				switch (controller_index)
				{
				case k_no_controller:
					next_memory_unit++;
					break;
				case _controller0:
					next_memory_unit = slot_index + _memory_unit_controller0_top;
					break;
				case _controller1:
					next_memory_unit = slot_index + _memory_unit_controller1_top;
					break;
				case _controller2:
					next_memory_unit = slot_index + _memory_unit_controller2_top;
					break;
				case _controller3:
					next_memory_unit = slot_index + _memory_unit_controller3_top;
					break;
				default:
					match_unreachable(THIS_FILE, 303);
					break;
				}
			}

			saved_game_files_release_mapfile_mutex();
			*number_of_profiles = (word)number_of_enumerated_files;
		}

		saved_game_files_release_mutex();
	}
}

wchar_t *saved_game_file_get_display_name(long index)
{
	static wchar_t display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH];
	enumerated_saved_game_file file;
	long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
	long profile_index = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;

	display_name[0] = L'\0';

	if (memory_unit >= 0 && memory_unit < k_number_of_memory_units
		&& profile_index >= 0 && profile_index < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
	{
		if (get_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)profile_index, &file))
		{
			ustrnzcpy(display_name, file.display_name, NUMBEROF(display_name));
		}
	}
	else
	{
		error(_error_silent, "invalid saved game file index");
	}

	return display_name;
}

long create_enumerated_saved_game_file(word saved_game_file_type, char controller_index, wchar_t *const display_name)
{
	long saved_game_file_index = NONE;
	short file_system_check;
	long count;

	match_assert(THIS_FILE, 357, saved_game_file_type>=0 && saved_game_file_type<NUMBER_OF_SAVED_GAME_FILE_TYPES);
	match_assert(THIS_FILE, 358, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));
	match_assert(THIS_FILE, 359, display_name != NULL);

	if (memory_units_have_changed_since_last_enumeration())
	{
		enumerate_memory_units();
	}

	file_system_check = saved_game_perform_file_system_checks();
	switch (file_system_check)
	{
	default:
		break;
	}

	if (file_system_check == _saved_game_file_system_ok)
	{
		count = count_enumerated_profiles_in_mapfile(_memory_unit_hard_drive);
		if (count < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
#ifdef _XBOX
			char directory_path[256] = "";
			char root_pathname[k_memory_unit_pathname_length];
			long profile_index;
			unsigned long create_result;

			DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 395);
			create_result = XCreateSaveGame(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_pathname, sizeof(root_pathname)),
				display_name, CREATE_NEW, 0, directory_path, sizeof(directory_path));
			xbox_memory_consumer_end();

			if (create_result == ERROR_SUCCESS)
			{
				enumerated_saved_game_file file = { 0 };
				word offset_to_checksum;
				file_reference file_ref;
				bool should_delete = true;

				ustrnzcpy(file.display_name, display_name, NUMBEROF(file.display_name));
				file.type = saved_game_file_type;
				file.index = (short)count;
				file.default_file = false;
				file.checksum_valid = false;

				switch (saved_game_file_type)
				{
				case _saved_game_file_type_player_profile:
					_snprintf(file.full_path, sizeof(file.full_path) - 1, "%s%s", directory_path, PLAYER_PROFILE_FILE_NAME);
					offset_to_checksum = sizeof(player_profile);
					game_state_create_persistent_storage(directory_path);
					break;
				case _saved_game_file_type_game_variant:
					_snprintf(file.full_path, sizeof(file.full_path) - 1, "%s%s", directory_path, GAME_VARIANT_FILE_NAME);
					offset_to_checksum = sizeof(game_variant);
					break;
				default:
					match_unreachable(THIS_FILE, 430);
					break;
				}

				if (file_reference_create_from_path(&file_ref, file.full_path, false) && file_create(&file_ref))
				{
					unsigned long error_code;

					if (file_open(&file_ref, FLAG(_permission_write_bit), &error_code))
					{
						saved_game_file_header header;

						header.file_type = saved_game_file_type;
						csmemset(header.checksum, 0, sizeof(header.checksum));
						if (file_write(&file_ref, sizeof(header), &header))
						{
							file.checksum_valid = true;
						}
						file_close(&file_ref);
					}

					if (append_entry_to_mapfile(_memory_unit_hard_drive, &file, &profile_index))
					{
						match_assert(THIS_FILE, 455, profile_index == file.index);
						saved_game_file_index = build_saved_game_file_index(saved_game_file_type, _memory_unit_hard_drive, file.index, file.default_file, file.checksum_valid);
						should_delete = false;
					}
					else
					{
						error(_error_silent, "append_entry_to_mapfile() failed; deleting newly created meta data");
					}
				}
				else
				{
					error(_error_silent, "failed to create empty saved game file '%s'", file.full_path);
				}

				if (should_delete)
				{
					char root_path[k_memory_unit_pathname_length];

					DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 473);
					if (XDeleteSaveGame(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_path, sizeof(root_path)), display_name) != ERROR_SUCCESS)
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
#else
			error(_error_silent, "saved game file creation not supported on the pc");
#endif
		}
		else
		{
			error(_error_silent, "failed to create new saved game file because there are already the maximum number of game files on the hard drive");
		}
	}

	return saved_game_file_index;
}

bool delete_enumerated_saved_game_file(long index)
{
#ifdef _XBOX
	bool success = false;

	if (memory_units_have_changed_since_last_enumeration())
	{
		error(_error_silent, "failed to delete saved game file because memory units have been inserted/removed");
	}
	else
	{
		long type = index & SAVED_GAME_FILE_TYPE_MASK;
		long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
		long enumerated_index = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;

		if (type >= 0 && type < NUMBER_OF_SAVED_GAME_FILE_TYPES
			&& memory_unit >= 0 && memory_unit < k_number_of_memory_units
			&& enumerated_index >= 0 && enumerated_index < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			enumerated_saved_game_file file;

			if (get_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)enumerated_index, &file))
			{
				char root_path[k_memory_unit_pathname_length] = "";
				char drive_letter;

				success = input_gamepad_has_memory_unit((e_memory_unit)memory_unit, &drive_letter);
				if (success)
				{
					if (!saved_game_file_index_is_default(index))
					{
						DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 543);
						if (XDeleteSaveGame(saved_game_files_build_ascii_memory_unit_pathname((e_memory_unit)memory_unit, root_path, sizeof(root_path)), file.display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed... ghost meta data likely");
							success = false;
						}
						xbox_memory_consumer_end();
					}

					if (!remove_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)enumerated_index))
					{
						error(_error_silent, "remove_nth_entry_in_mapfile() failed");
						success = false;
					}
				}
				else
				{
					error(_error_silent, "failed to mount memory unit #%d", memory_unit);
				}
			}
			else
			{
				error(_error_silent, "get_nth_entry_in_mapfile() failed in delete_enumerated_saved_game_file()");
			}
		}
		else
		{
			error(_error_silent, "delete_enumerated_saved_game_file() failed because the game file index was invalid");
		}
	}

	return success;
#else
	error(_error_silent, "deleting saved games not supported on the pc");

	return false;
#endif
}

bool saved_game_file_open(file_reference *saved_game_file, long index)
{
	enumerated_saved_game_file data;
	saved_game_file_header header;
	long type = index & SAVED_GAME_FILE_TYPE_MASK;
	long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
	long n = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;
	byte checksum[k_saved_game_file_checksum_size];
	char unused_drive_letter;
	unsigned long error_code = 0;
	bool success;

	match_assert(THIS_FILE, 613, saved_game_file);
	match_assert(THIS_FILE, 614, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 615, (memory_unit >= 0) && (memory_unit < k_number_of_memory_units));
	match_assert(THIS_FILE, 616, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));

	success = get_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)n, &data)
		&& file_reference_create_from_path(saved_game_file, data.full_path, false)
		&& input_gamepad_has_memory_unit((e_memory_unit)memory_unit, &unused_drive_letter)
		&& file_open(saved_game_file, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &error_code)
		&& saved_game_file_generate_checksum(*saved_game_file, checksum)
		&& file_read(saved_game_file, sizeof(header), false, &header)
		&& file_set_position(saved_game_file, 0, false)
		&& csmemcmp(header.checksum, checksum, sizeof(checksum)) == 0;

	return success;
}

bool saved_game_file_close(file_reference *saved_game_file, long index)
{
	long type = index & SAVED_GAME_FILE_TYPE_MASK;
	long n = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;
	long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
	bool success;

	match_assert(THIS_FILE, 646, saved_game_file);
	match_assert(THIS_FILE, 647, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 648, (memory_unit >= 0) && (memory_unit < k_number_of_memory_units));
	match_assert(THIS_FILE, 649, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));

	success = file_close(saved_game_file);

	return success;
}

word saved_game_file_get_type(long index)
{
	return (word)(index & SAVED_GAME_FILE_TYPE_MASK);
}

void enumerate_memory_units_test(void)
{
	enumerate_memory_units();
}

void saved_game_files_delete_all_custom_profiles(void)
{
	long memory_unit_index = 0;
	long number_of_enumerated_files = 0;

	for (; memory_unit_index < k_number_of_memory_units; memory_unit_index++)
	{
		e_memory_unit memory_unit = (e_memory_unit)memory_unit_index;

		if (enumerate_saved_game_files_start(memory_unit))
		{
#ifdef _XBOX
			char drive_letter;

			if (input_gamepad_has_memory_unit(memory_unit, &drive_letter))
			{
				char root_path[k_memory_unit_pathname_length] = "";
				XGAME_FIND_DATA game_data;
				HANDLE handle;
				BOOL has_file;

				DEBUG_XBOX_MEMORY_CONSUMER("iterating_through_saved_game_files", 697);
				for (handle = XFindFirstSaveGame(saved_game_files_build_ascii_memory_unit_pathname(memory_unit, root_path, sizeof(root_path)), &game_data), has_file = handle != INVALID_HANDLE_VALUE ? true : false;
					has_file && number_of_enumerated_files < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT;
					has_file = XFindNextSaveGame(handle, &game_data))
				{
					if (XDeleteSaveGame(root_path, game_data.szSaveGameName) != ERROR_SUCCESS)
					{
						error(_error_silent, "XDeleteSaveGame() failed to delete profile");
					}
				}

				if (handle != INVALID_HANDLE_VALUE && !XFindClose(handle))
				{
					error(_error_silent, "XFindClose() failed");
				}

				if (memory_unit == _memory_unit_hard_drive)
				{
					number_of_enumerated_files += enumerate_default_profiles();
				}
				xbox_memory_consumer_end();
			}
#else
			enumerate_default_profiles();
#endif

			enumerate_saved_game_files_end(memory_unit);
		}
	}
}

void saved_game_files_notify_memory_units_changed(void)
{
	saved_game_files_globals.memory_units_dirty = true;
}

void saved_game_file_get_useable_untitled_profile_name(wchar_t *const display_name)
{
	char drive_letter;

	match_assert(THIS_FILE, 756, display_name);

	*display_name = L'\0';

	if (input_gamepad_has_memory_unit(_memory_unit_hard_drive, &drive_letter))
	{
#ifdef _XBOX
		long string_list_index = tag_loaded(UNICODE_STRING_LISTS_GROUP_TAG, SAVED_GAME_FILE_STRINGS_TAG_NAME);

		if (string_list_index != NONE)
		{
			char root_path[k_memory_unit_pathname_length] = "";
			char directory_path[256] = "";
			long index;

			saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_path, sizeof(root_path));

			for (index = 0; index < k_maximum_untitled_saved_games; index++)
			{
				unsigned long error_code;

				usnzprintf(display_name, MAXIMUM_SAVED_GAME_NAME_LENGTH,
					unicode_string_list_get_string(string_list_index, _saved_game_file_string_untitled_profile_name_format), index + 1);

				DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 777);
				error_code = XCreateSaveGame(root_path, display_name, OPEN_EXISTING, 0, directory_path, sizeof(directory_path));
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
				error(_error_silent, "%d untitled saved games! clean up your hard drive!!", k_maximum_untitled_saved_games);
				*display_name = L'\0';
			}
		}
		else
		{
			error(_error_silent, "unicode string lis tag '%s' not loaded", SAVED_GAME_FILE_STRINGS_TAG_NAME);
		}
#endif
	}
}

bool synchronize_metadata_display_name_with_profile_name(long index, wchar_t *game_display_name)
{
#ifdef _XBOX
	enumerated_saved_game_file data;
	bool copy_success = true;
	long type = index & SAVED_GAME_FILE_TYPE_MASK;
	long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
	long n = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;

	match_assert(THIS_FILE, 828, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 829, (memory_unit >= 0) && (memory_unit < k_number_of_memory_units));
	match_assert(THIS_FILE, 830, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));

	match_assert(THIS_FILE, 832, ustrlen(game_display_name)<MAXIMUM_SAVED_GAME_NAME_LENGTH);

	if (get_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)n, &data))
	{
		if (game_display_name && *game_display_name && ustrcmp(data.display_name, game_display_name) != 0)
		{
			char drive_letter;

			if (input_gamepad_has_memory_unit((e_memory_unit)memory_unit, &drive_letter))
			{
				char root_path[k_memory_unit_pathname_length] = "";
				char directory_path[256] = "";
				unsigned long create_result;

				DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 845);
				create_result = XCreateSaveGame(saved_game_files_build_ascii_memory_unit_pathname((e_memory_unit)memory_unit, root_path, sizeof(root_path)),
					game_display_name, CREATE_NEW, 0, directory_path, sizeof(directory_path));
				xbox_memory_consumer_end();

				if (create_result == ERROR_SUCCESS)
				{
					char new_path[256];

					switch (data.type)
					{
					case _saved_game_file_type_player_profile:
						_snprintf(new_path, sizeof(new_path) - 1, "%s%s", directory_path, PLAYER_PROFILE_FILE_NAME);
						new_path[sizeof(new_path) - 1] = '\0';
						copy_success = CopyFile(data.full_path, new_path, TRUE) ? true : false;
						if (copy_success == true)
						{
							/* Halo 1 copied the saved game state of the player here. */
						}
						break;
					case _saved_game_file_type_game_variant:
						_snprintf(new_path, sizeof(new_path) - 1, "%s%s", directory_path, GAME_VARIANT_FILE_NAME);
						new_path[sizeof(new_path) - 1] = '\0';
						copy_success = CopyFile(data.full_path, new_path, TRUE) ? true : false;
						break;
					default:
						match_assert(THIS_FILE, 898, !"unknown enumerated file type");
						copy_success = false;
						break;
					}

					if (copy_success == true)
					{
						DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 905);
						if (XDeleteSaveGame(root_path, data.display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed to delete old saved game metadata in rename_metadata_display_name()");
						}
						xbox_memory_consumer_end();

						csstrnzcpy(data.full_path, new_path, sizeof(data.full_path) - 1);
						ustrnzcpy(data.display_name, game_display_name, NUMBEROF(data.display_name));
						if (!set_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)n, &data))
						{
							error(_error_silent, "failed to update memory unit mapfile after renaming saved game metadata");
						}
					}

					if (!copy_success)
					{
						DEBUG_XBOX_MEMORY_CONSUMER("XDeleteSaveGame", 922);
						if (XDeleteSaveGame(root_path, game_display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed to delete empty saved game metadata in rename_metadata_display_name()");
						}
						xbox_memory_consumer_end();
					}
				}
				else
				{
					error(_error_silent, "XCreateSaveGame() failed in synchronize_metadata_display_name_with_profile_name() (maybe the name is already in use?)");
				}
			}
			else
			{
				error(_error_silent, "failed to mount memory unit #%d", memory_unit);
			}
		}
	}
	else
	{
		error(_error_silent, "get_nth_entry_in_mapfile() failed");
	}

	return copy_success;
#else
	return true;
#endif
}

bool saved_game_files_take_mutex(void)
{
	return take_mutex(saved_game_files_globals.general_mutex, 1) ? true : false;
}

void saved_game_files_release_mutex(void)
{
	release_mutex(saved_game_files_globals.general_mutex);
}

bool saved_game_file_get_path_to_enclosing_directory(long index, char *const full_path)
{
	bool success = false;

	match_assert(THIS_FILE, 973, full_path);

	*full_path = '\0';

	if (index != NONE)
	{
		enumerated_saved_game_file file;
		long memory_unit = (index & MEMORY_UNIT_INDEX_MASK) >> MEMORY_UNIT_INDEX_SHIFT;
		long profile_index = (index & ENUMERATED_INDEX_MASK) >> ENUMERATED_INDEX_SHIFT;

		if (memory_unit >= 0 && memory_unit < k_number_of_memory_units
			&& profile_index >= 0 && profile_index < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			if (get_nth_entry_in_mapfile((e_memory_unit)memory_unit, (word)profile_index, &file))
			{
				char const *filename;

				if (file.type == _saved_game_file_type_player_profile)
				{
					filename = PLAYER_PROFILE_FILE_NAME;
				}
				else if (file.type == _saved_game_file_type_game_variant)
				{
					filename = GAME_VARIANT_FILE_NAME;
				}
				else
				{
					error(_error_silent, "unknown saved game file type");
					filename = NULL;
				}

				if (filename)
				{
					char *directory_end;

					strncpy(full_path, file.full_path, sizeof(file.full_path) - 1);
					full_path[sizeof(file.full_path) - 1] = '\0';
					directory_end = strstr(full_path, filename);
					if (directory_end)
					{
						*directory_end = '\0';
						success = true;
					}
					else
					{
						error(_error_silent, "player profile pathname doesn't appear to be valid");
						*full_path = '\0';
					}
				}
			}
			else
			{
				error(_error_silent, "unable to locate the specified player profile file in memory unit mapfile");
			}
		}
		else
		{
			error(_error_silent, "invalid saved game file index");
		}
	}

	return success;
}

short saved_game_perform_file_system_checks(void)
{
#ifdef _XBOX
	short result = _saved_game_file_system_ok;
	char root_path[k_memory_unit_pathname_length];
	ULARGE_INTEGER bytes_on_disk;
	ULARGE_INTEGER total_number_of_bytes;
	ULARGE_INTEGER free_bytes_available_to_caller;
	unsigned __int64 const required_disk_space = k_minimum_free_disk_space;

	if (result == _saved_game_file_system_ok
		&& GetDiskFreeSpaceEx(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_path, sizeof(root_path)),
			&free_bytes_available_to_caller, &total_number_of_bytes, &bytes_on_disk)
		&& free_bytes_available_to_caller.QuadPart < required_disk_space)
	{
		result = _saved_game_file_system_out_of_disk_space;
	}

	if (result == _saved_game_file_system_ok)
	{
		XGAME_FIND_DATA game_data;
		HANDLE handle;
		unsigned long number_of_saved_games;
		bool has_file;

		DEBUG_XBOX_MEMORY_CONSUMER("iterating_through_saved_game_files", 1070);
		for (handle = XFindFirstSaveGame(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_path, sizeof(root_path)), &game_data), number_of_saved_games = 1, has_file = handle != INVALID_HANDLE_VALUE ? true : false;
			has_file && number_of_saved_games < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT;
			has_file = XFindNextSaveGame(handle, &game_data), number_of_saved_games++)
		{
		}

		if (handle != INVALID_HANDLE_VALUE && !XFindClose(handle))
		{
			error(_error_silent, "XFindClose() failed");
		}

		if (number_of_saved_games >= MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			result = _saved_game_file_system_too_many_saved_games;
		}
		xbox_memory_consumer_end();
	}

	return result;
#else
	return _saved_game_file_system_ok;
#endif
}

bool saved_game_file_name_unique(wchar_t *name)
{
#ifdef _XBOX
	bool unique = false;

	if (name && *name)
	{
		char directory_path[256];
		char root_path[k_memory_unit_pathname_length];

		DEBUG_XBOX_MEMORY_CONSUMER("XCreateSaveGame", 1108);
		if (XCreateSaveGame(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root_path, sizeof(root_path)),
			name, OPEN_EXISTING, 0, directory_path, sizeof(directory_path)) != ERROR_SUCCESS)
		{
			unique = true;
		}
		xbox_memory_consumer_end();
	}

	return unique;
#else
	return false;
#endif
}

void saved_game_file_remember_player1_last_used_profile_directory(char *const directory_path)
{
	global_preferences *preferences = global_preferences_get();

	strncpy(preferences->last_used_player_profile_directory, directory_path, sizeof(preferences->last_used_player_profile_directory));
	preferences->last_used_player_profile_directory[sizeof(preferences->last_used_player_profile_directory) - 1] = '\0';
	global_preferences_write();
}

bool saved_game_file_retrieve_player1_last_used_profile_directory(char *const directory_path)
{
	global_preferences *preferences = global_preferences_get();

	strncpy(directory_path, preferences->last_used_player_profile_directory, 255);
	preferences->last_used_player_profile_directory[255] = '\0';

	return true;
}

void saved_game_file_remember_last_used_multiplayer_variant_directory(char *const directory_path)
{
	global_preferences *preferences = global_preferences_get();

	strncpy(preferences->last_used_multiplayer_variant_directory, directory_path, sizeof(preferences->last_used_multiplayer_variant_directory));
	preferences->last_used_multiplayer_variant_directory[sizeof(preferences->last_used_multiplayer_variant_directory) - 1] = '\0';
	global_preferences_write();
}

bool saved_game_file_retrieve_last_used_multiplayer_variant_directory(char *const directory_path)
{
	global_preferences *preferences = global_preferences_get();

	strncpy(directory_path, preferences->last_used_multiplayer_variant_directory, 255);
	preferences->last_used_multiplayer_variant_directory[255] = '\0';

	return true;
}

long saved_game_file_find_profile_index_for_directory_path(char *const directory_path, short saved_game_file_type)
{
	long profile_index = NONE;
	e_memory_unit const memory_unit = _memory_unit_hard_drive;
	long number_of_profiles_in_mapfile;
	unsigned long length;
	long i;

	match_assert(THIS_FILE, 1183, directory_path);

	length = strlen(directory_path);

	if (saved_game_files_take_mutex())
	{
		if (saved_game_files_take_mapfile_mutex())
		{
			number_of_profiles_in_mapfile = count_enumerated_profiles_in_mapfile(memory_unit);

			if (enumerate_mapfile_start(memory_unit))
			{
				enumerated_saved_game_file file;

				for (i = 0; i < number_of_profiles_in_mapfile && enumerate_saved_game_file_from_mapfile(&file); i++)
				{
					if (file.type == saved_game_file_type && csstrnicmp(directory_path, file.full_path, length) == 0)
					{
						profile_index = build_saved_game_file_index(saved_game_file_type, memory_unit, i, file.default_file, file.checksum_valid);
						break;
					}
				}

				enumerate_mapfile_end(memory_unit);
			}

			saved_game_files_release_mapfile_mutex();
		}
		else
		{
			error(_error_silent, "failed to take mapfile mutex");
		}

		saved_game_files_release_mutex();
	}
	else
	{
		error(_error_silent, "failed to take save game files mutex");
	}

	return profile_index;
}

void saved_game_file_remember_last_used_multiplayer_map(char const *map_name)
{
	global_preferences *preferences = global_preferences_get();

	csstrnzcpy(preferences->last_used_multiplayer_map, map_name, sizeof(preferences->last_used_multiplayer_map));
	global_preferences_write();
}

bool saved_game_file_retrieve_last_used_multiplayer_map(char *map_name, long map_name_size)
{
	global_preferences *preferences = global_preferences_get();

	csstrnzcpy(map_name, preferences->last_used_multiplayer_map, map_name_size);

	return true;
}

bool saved_game_file_generate_checksum(file_reference &file, byte *const checksum)
{
#ifdef _XBOX
	bool success = false;
	unsigned long position;
	unsigned long size;

	csmemset(checksum, 0, k_saved_game_file_checksum_size);

	position = file_get_position(&file);
	if (file_get_size(&file, &size)
		&& size >= sizeof(saved_game_file_header)
		&& file_set_position(&file, sizeof(saved_game_file_header), false))
	{
		size -= sizeof(saved_game_file_header);
		if (size > 0)
		{
			HANDLE handle;

			DEBUG_XBOX_MEMORY_CONSUMER("XCalculateSignature", 1273);
			handle = XCalculateSignatureBegin(0);
			if (handle != INVALID_HANDLE_VALUE)
			{
				while (size > 0)
				{
					unsigned long chunk_size = MIN(size, k_checksum_chunk_size);
					byte buffer[k_checksum_chunk_size];

					if (file_read(&file, chunk_size, false, buffer))
					{
						if (XCalculateSignatureUpdate(handle, buffer, chunk_size) == ERROR_SUCCESS)
						{
							size -= chunk_size;
						}
						else
						{
							break;
						}
					}
				}

				if (XCalculateSignatureEnd(handle, checksum) == ERROR_SUCCESS)
				{
					success = size == 0;
				}
			}
			xbox_memory_consumer_end();
		}
		else
		{
			success = true;
		}
	}
	file_set_position(&file, position, false);

	return success;
#else
	csmemset(checksum, 0, k_saved_game_file_checksum_size);

	return true;
#endif
}

bool saved_game_file_generate_checksum_for_buffer(byte *buffer, long buffer_size, byte *const checksum)
{
#ifdef _XBOX
	bool success = false;
	HANDLE handle;
#else
	bool success = true;
#endif

	match_assert(THIS_FILE, 1325, buffer != NULL);
	match_assert(THIS_FILE, 1326, buffer_size > 0);

	csmemset(checksum, 0, k_saved_game_file_checksum_size);

#ifdef _XBOX
	DEBUG_XBOX_MEMORY_CONSUMER("XCalculateSignature", 1334);
	handle = XCalculateSignatureBegin(0);
	if (handle != INVALID_HANDLE_VALUE)
	{
		bool updated = XCalculateSignatureUpdate(handle, buffer, buffer_size) == ERROR_SUCCESS;

		if (XCalculateSignatureEnd(handle, checksum) == ERROR_SUCCESS)
		{
			success = updated;
		}
	}
	xbox_memory_consumer_end();
#endif

	return success;
}

/* ---------- private code */

static bool find_and_create_directory_if_necessary(char *path)
{
	bool success = true;
	file_reference directory;

	if (file_reference_create_from_path(&directory, path, true))
	{
		if (!file_exists(&directory) && !file_create(&directory))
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

static bool memory_units_have_changed_since_last_enumeration(void)
{
	return saved_game_files_globals.memory_units_dirty;
}

static void enumerate_memory_units(void)
{
	long memory_unit_index = 0;
	long count = 0;

	for (; memory_unit_index < k_number_of_memory_units; memory_unit_index++)
	{
		e_memory_unit memory_unit = (e_memory_unit)memory_unit_index;

		if (saved_game_files_take_mutex())
		{
			if (enumerate_saved_game_files_start(memory_unit))
			{
#ifdef _XBOX
				char drive_letter;

				if (input_gamepad_has_memory_unit(memory_unit, &drive_letter))
				{
					char root_path[k_memory_unit_pathname_length] = "";
					XGAME_FIND_DATA game_data;
					HANDLE enumeration_info;
					BOOL has_file;

					DEBUG_XBOX_MEMORY_CONSUMER("iterating_through_saved_game_files", 1416);
					for (enumeration_info = XFindFirstSaveGame(saved_game_files_build_ascii_memory_unit_pathname(memory_unit, root_path, sizeof(root_path)), &game_data), has_file = enumeration_info != INVALID_HANDLE_VALUE ? true : false;
						has_file && count < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT;
						has_file = XFindNextSaveGame(enumeration_info, &game_data))
					{
						enumerated_saved_game_file file = { 0 };
						word offset_to_checksum;
						file_reference file_ref;

						if (_snprintf(file.full_path, sizeof(file.full_path) - 1, "%s%s", game_data.szSaveGameDirectory, PLAYER_PROFILE_FILE_NAME) > 0
							&& file_reference_create_from_path(&file_ref, file.full_path, false)
							&& file_exists(&file_ref))
						{
							file.type = _saved_game_file_type_player_profile;
							offset_to_checksum = sizeof(player_profile);
						}
						else if (_snprintf(file.full_path, sizeof(file.full_path) - 1, "%s%s", game_data.szSaveGameDirectory, GAME_VARIANT_FILE_NAME) > 0
							&& file_reference_create_from_path(&file_ref, file.full_path, false)
							&& file_exists(&file_ref))
						{
							file.type = _saved_game_file_type_game_variant;
							offset_to_checksum = sizeof(game_variant);
						}
						else
						{
							wchar_t message[256];

							usnzprintf(message, NUMBEROF(message), L"random crap found by XFindNextSaveGame(): display name= '%s' path= '%hs'", game_data.szSaveGameName, game_data.wfd.cFileName);
							error(_error_silent, wide_to_ascii(message, (char *)message, sizeof(message)));
							file.type = NONE;
						}

						if (file.type != NONE)
						{
							unsigned long error_code;
							unsigned long permission_flags = FLAG(_permission_read_bit);

							ustrnzcpy(file.display_name, game_data.szSaveGameName, NUMBEROF(file.display_name));

							if (file_open(&file_ref, permission_flags, &error_code))
							{
								saved_game_file_header header;

								if (file_read(&file_ref, sizeof(header), false, &header))
								{
									byte checksum[k_saved_game_file_checksum_size];

									if (saved_game_file_generate_checksum(file_ref, checksum) && csmemcmp(checksum, header.checksum, sizeof(checksum)) == 0)
									{
										file.checksum_valid = true;
									}
									else
									{
										error(_error_silent, "checksum validation failed for '%s'", file.full_path);
									}
								}
								file_close(&file_ref);
							}

							if (enumerate_saved_game_file(&file))
							{
								count++;
							}
							else
							{
								break;
							}
						}
					}

					if (enumeration_info != INVALID_HANDLE_VALUE && !XFindClose(enumeration_info))
					{
						error(_error_silent, "XFindClose() failed");
					}
					xbox_memory_consumer_end();

					if (memory_unit == _memory_unit_hard_drive)
					{
						count += enumerate_default_profiles();
					}
				}
#else
				enumerate_default_profiles();
#endif

				enumerate_saved_game_files_end(memory_unit);
			}

			saved_game_files_release_mutex();
		}
	}

	saved_game_files_globals.memory_units_dirty = false;
}

static bool enumerate_saved_game_files_start(e_memory_unit memory_unit)
{
	unsigned long error_code = 0;

	match_assert(THIS_FILE, 1541, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1543, !saved_game_files_globals.enumeration_in_progress);

	if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
		&& file_create(&saved_game_files_globals.memory_unit_mapfile)
		&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_write_bit), &error_code))
	{
		saved_game_files_globals.next_enumerated_profile_index = 0;
		saved_game_files_globals.enumeration_in_progress = true;
	}
	else
	{
		error(_error_silent, "failed to create/open memory unit mapfile for memory unit #%d", memory_unit);
		saved_game_files_globals.next_enumerated_profile_index = NONE;
	}

	return saved_game_files_globals.enumeration_in_progress;
}

static bool enumerate_saved_game_files_end(e_memory_unit memory_unit)
{
	match_assert(THIS_FILE, 1567, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1569, saved_game_files_globals.enumeration_in_progress);

	if (!file_close(&saved_game_files_globals.memory_unit_mapfile))
	{
		error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit);
	}

	saved_game_files_globals.next_enumerated_profile_index = NONE;
	saved_game_files_globals.enumeration_in_progress = false;

	return true;
}

static short enumerate_default_profiles(void)
{
	short count = 0;

	count += enumerate_default_game_variants();
	count += enumerate_default_player_profiles();

	return count;
}

static short enumerate_default_game_variants(void)
{
	short number_of_profiles = game_variants_number_of_default_variants_on_disk();
	short i = 0;
	char full_path[256];
	file_reference file_ref;

	while (i < number_of_profiles)
	{
		_snprintf(full_path, sizeof(full_path) - 1, DEFAULT_GAME_VARIANT_DIRECTORY_FORMAT "\\" GAME_VARIANT_FILE_NAME, i);

		if (file_reference_create_from_path(&file_ref, full_path, false) && file_exists(&file_ref))
		{
			enumerated_saved_game_file file = { 0 };
			unsigned long error_code;

			csstrnzcpy(file.full_path, full_path, sizeof(file.full_path) - 1);
			file.type = _saved_game_file_type_game_variant;
			file.default_file = true;

			error_code = 0;
			if (file_open(&file_ref, FLAG(_permission_read_bit), &error_code))
			{
				saved_game_file_header header;

				if (file_read(&file_ref, sizeof(header), false, &header))
				{
					byte checksum[k_saved_game_file_checksum_size];

					if (saved_game_file_generate_checksum(file_ref, checksum) && csmemcmp(checksum, header.checksum, sizeof(checksum)) == 0)
					{
						file.checksum_valid = true;
					}
					else
					{
						error(_error_silent, "checksum validation failed for '%s'", file.full_path);
					}
				}
				file_close(&file_ref);
			}

			if (!enumerate_saved_game_file(&file))
			{
				error(_error_silent, "failed to enumerate default variant file '%s'", full_path);
				break;
			}
		}

		i += 1;
	}

	return i;
}

static short enumerate_default_player_profiles(void)
{
	short number_of_profiles = k_number_of_default_profiles;
	short i = 0;

	while (i < number_of_profiles)
	{
		wchar_t display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH];
		char full_path[256];
		file_reference file_ref;

		usnzprintf(display_name, NUMBEROF(display_name), L"Default #%d", i);
		_snprintf(full_path, sizeof(full_path) - 1, DEFAULT_PLAYER_PROFILE_PATH_FORMAT, i);

		if (file_reference_create_from_path(&file_ref, full_path, false) && file_exists(&file_ref))
		{
			enumerated_saved_game_file file = { 0 };
			unsigned long error_code;

			csstrnzcpy(file.full_path, full_path, sizeof(file.full_path) - 1);
			ustrnzcpy(file.display_name, display_name, NUMBEROF(file.display_name));
			file.type = _saved_game_file_type_player_profile;
			file.default_file = true;

			error_code = 0;
			if (file_open(&file_ref, FLAG(_permission_read_bit), &error_code))
			{
				saved_game_file_header header;

				if (file_read(&file_ref, sizeof(header), false, &header))
				{
					byte checksum[k_saved_game_file_checksum_size];

					if (saved_game_file_generate_checksum(file_ref, checksum) && csmemcmp(checksum, header.checksum, sizeof(checksum)) == 0)
					{
						file.checksum_valid = true;
					}
					else
					{
						error(_error_silent, "checksum validation failed for '%s'", file.full_path);
					}
				}
				file_close(&file_ref);
			}

			if (!enumerate_saved_game_file(&file))
			{
				error(_error_silent, "failed to enumerate default player profile file '%s'", full_path);
				break;
			}
		}

		i += 1;
	}

	return i;
}

static bool enumerate_saved_game_file(enumerated_saved_game_file *file)
{
	bool success;

	match_assert(THIS_FILE, 1735, (saved_game_files_globals.enumeration_in_progress) && (saved_game_files_globals.next_enumerated_profile_index >= 0));

	if (saved_game_files_globals.next_enumerated_profile_index < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
	{
		file->index = saved_game_files_globals.next_enumerated_profile_index++;
		success = file_write(&saved_game_files_globals.memory_unit_mapfile, sizeof(*file), file);
	}
	else
	{
		error(_error_silent, "the maximum number of game files have already been enumerated (time to clean up your hard drive and/or memory cards)");
		success = false;
	}

	return success;
}

static bool enumerate_mapfile_start(e_memory_unit memory_unit)
{
	bool success;
	unsigned long error_code = 0;

	match_assert(THIS_FILE, 1764, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1766, !saved_game_files_globals.enumeration_in_progress);

	if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
		&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_read_bit), &error_code))
	{
		unsigned long mapfile_size = file_get_eof(&saved_game_files_globals.memory_unit_mapfile);

		if (mapfile_size % sizeof(enumerated_saved_game_file) != 0)
		{
			error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit);
		}
		success = true;
	}
	else
	{
		error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit);
		success = false;
	}

	return success;
}

static bool enumerate_mapfile_end(e_memory_unit memory_unit)
{
	bool success;

	match_assert(THIS_FILE, 1796, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1798, !saved_game_files_globals.enumeration_in_progress);

	success = file_close(&saved_game_files_globals.memory_unit_mapfile);
	if (!success)
	{
		error(_error_silent, "enumerate_mapfile_end FAILED on memory unit #%d", memory_unit);
	}

	return success;
}

static bool enumerate_saved_game_file_from_mapfile(enumerated_saved_game_file *file)
{
	bool success = false;

	match_assert(THIS_FILE, 1815, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1816, file);

	success = file_read(&saved_game_files_globals.memory_unit_mapfile, sizeof(*file), false, file);

	return success;
}

static bool get_nth_entry_in_mapfile(e_memory_unit memory_unit, word n, enumerated_saved_game_file *file)
{
	unsigned long error_code = 0;
	bool success = false;

	match_assert(THIS_FILE, 1838, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1840, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1841, file!=NULL);

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
			&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_read_bit), &error_code))
		{
			unsigned long mapfile_size = file_get_eof(&saved_game_files_globals.memory_unit_mapfile);
			unsigned long entry_offset = n * sizeof(*file);

			if (mapfile_size % sizeof(*file) != 0)
			{
				error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit);
			}

			if (entry_offset + sizeof(*file) <= mapfile_size)
			{
				success = file_set_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset, false)
					&& file_read(&saved_game_files_globals.memory_unit_mapfile, sizeof(*file), false, file);
				if (!success)
				{
					error(_error_silent, "failed to retrieve entry #%d from memory unit mapfile (#%d)", n, memory_unit);
				}
			}
			else
			{
				error(_error_silent, "invalid profile index (#%d) into memory unit #%d specified", n, memory_unit);
			}

			if (!file_close(&saved_game_files_globals.memory_unit_mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit);
				success = false;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static bool set_nth_entry_in_mapfile(e_memory_unit memory_unit, word n, enumerated_saved_game_file const *file)
{
	unsigned long error_code = 0;
	bool success = false;

	match_assert(THIS_FILE, 1901, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1903, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1904, file!=NULL);

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
			&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_write_bit), &error_code))
		{
			unsigned long mapfile_size = file_get_eof(&saved_game_files_globals.memory_unit_mapfile);
			unsigned long entry_offset = n * sizeof(*file);

			if (mapfile_size % sizeof(*file) != 0)
			{
				error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit);
			}

			if (entry_offset + sizeof(*file) <= mapfile_size)
			{
				success = file_set_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset, false)
					&& file_write(&saved_game_files_globals.memory_unit_mapfile, sizeof(*file), file);
				if (!success)
				{
					error(_error_silent, "failed to update entry #%d from memory unit mapfile (#%d)", n, memory_unit);
				}
			}
			else
			{
				error(_error_silent, "invalid profile index (#%d) into memory unit #%d specified", n, memory_unit);
			}

			if (!file_close(&saved_game_files_globals.memory_unit_mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit);
				success = false;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static bool append_entry_to_mapfile(e_memory_unit memory_unit, enumerated_saved_game_file const *file, long *profile_index)
{
	unsigned long error_code = 0;
	bool success = false;

	match_assert(THIS_FILE, 1967, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 1969, file!=NULL);
	match_assert(THIS_FILE, 1970, profile_index!=NULL);
	match_assert(THIS_FILE, 1971, !saved_game_files_globals.enumeration_in_progress);

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
			&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_write_bit), &error_code))
		{
			unsigned long mapfile_size = file_get_eof(&saved_game_files_globals.memory_unit_mapfile);
			unsigned long entry_offset = mapfile_size / sizeof(*file) * sizeof(*file);
			long number_of_entries = mapfile_size / sizeof(*file);

			if (number_of_entries < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
			{
				if (mapfile_size % sizeof(*file) != 0)
				{
					error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit);
				}

				success = file_set_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset, false)
					&& file_write(&saved_game_files_globals.memory_unit_mapfile, sizeof(*file), file);
				if (success)
				{
					*profile_index = number_of_entries;
				}
				else
				{
					error(_error_silent, "failed to append entry to memory unit mapfile (#%d)", memory_unit);
				}
			}
			else
			{
				error(_error_silent, "can't add new entry to memory unit mapfile because the maximum number of profiles have already been added");
			}

			if (!file_close(&saved_game_files_globals.memory_unit_mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit);
				success = false;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static long count_enumerated_profiles_in_mapfile(e_memory_unit memory_unit)
{
	long count;
	unsigned long size;

	match_assert(THIS_FILE, 2034, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 2036, !saved_game_files_globals.enumeration_in_progress);

	if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
		&& file_get_size(&saved_game_files_globals.memory_unit_mapfile, &size))
	{
		count = size / sizeof(enumerated_saved_game_file);
	}
	else
	{
		count = 0;
	}

	return count;
}

static bool remove_nth_entry_in_mapfile(e_memory_unit memory_unit, word n)
{
	unsigned long size;
	unsigned long error_code = 0;
	bool success = false;
	unsigned long entry_offset = n * sizeof(enumerated_saved_game_file);

	match_assert(THIS_FILE, 2063, memory_unit<k_number_of_memory_units);

	match_assert(THIS_FILE, 2065, !saved_game_files_globals.enumeration_in_progress);

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.memory_unit_mapfile, memory_unit_mapfile_paths[memory_unit], false)
			&& file_get_size(&saved_game_files_globals.memory_unit_mapfile, &size)
			&& size >= entry_offset + sizeof(enumerated_saved_game_file)
			&& file_open(&saved_game_files_globals.memory_unit_mapfile, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), &error_code))
		{
			success = file_set_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset, false);
			if (success == true)
			{
				while (entry_offset + sizeof(enumerated_saved_game_file) < size)
				{
					enumerated_saved_game_file temp;

					if (file_read_from_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset + sizeof(temp), sizeof(temp), false, &temp)
						&& file_write_to_position(&saved_game_files_globals.memory_unit_mapfile, entry_offset, sizeof(temp), &temp))
					{
						entry_offset += sizeof(temp);
					}
					else
					{
						error(_error_silent, "failed to update memory unit mapfile after removing an enumerated file");
						success = false;
						break;
					}
				}
			}

			if (success)
			{
				success = file_set_eof(&saved_game_files_globals.memory_unit_mapfile, size - sizeof(enumerated_saved_game_file));
			}

			if (!file_close(&saved_game_files_globals.memory_unit_mapfile))
			{
				error(_error_silent, "failed to close memory unit map file");
				success = false;
			}
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static bool saved_game_files_take_mapfile_mutex(void)
{
	return take_mutex(saved_game_files_globals.mapfile_mutex, 1) ? true : false;
}

static void saved_game_files_release_mapfile_mutex(void)
{
	release_mutex(saved_game_files_globals.mapfile_mutex);
}

static long build_saved_game_file_index(long type, e_memory_unit memory_unit, long enumerated_index, bool is_default, bool checksum_valid)
{
	long index = type & SAVED_GAME_FILE_TYPE_MASK;

	index |= (memory_unit << MEMORY_UNIT_INDEX_SHIFT) & MEMORY_UNIT_INDEX_MASK;
	index |= (enumerated_index << ENUMERATED_INDEX_SHIFT) & ENUMERATED_INDEX_MASK;

	if (is_default == true)
	{
		index |= FLAG(_saved_game_file_index_default_bit);
	}

	if (checksum_valid == true)
	{
		index |= FLAG(_saved_game_file_index_checksum_valid_bit);
	}

	return index;
}
