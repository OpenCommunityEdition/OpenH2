#ifndef __SAVED_GAME_FILES_H__
#define __SAVED_GAME_FILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input.h"

/* ---------- constants */

enum
{
	_saved_game_file_type_player_profile = 0,
	_saved_game_file_type_game_variant,
	NUMBER_OF_SAVED_GAME_FILE_TYPES
};

enum
{
	MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT = 100,
	MAXIMUM_SAVED_GAME_NAME_LENGTH = 128
};

/* What an index of a saved game file is made of. */
enum
{
	SAVED_GAME_FILE_TYPE_MASK = 0xF,

	MEMORY_UNIT_INDEX_SHIFT = 8,
	MEMORY_UNIT_INDEX_MASK = 0xFF00,

	ENUMERATED_INDEX_SHIFT = 16,
	ENUMERATED_INDEX_MASK = 0xFFF0000,

	_saved_game_file_index_default_bit = 30,
	_saved_game_file_index_checksum_valid_bit
};

enum
{
#ifdef _XBOX
	k_saved_game_file_checksum_size = 20
#else
	k_saved_game_file_checksum_size = 4
#endif
};

#ifdef _XBOX
#define SAVED_GAMES_DIRECTORY "z:\\saved"
#else
#define SAVED_GAMES_DIRECTORY "saved"
#endif

#define PLAYER_PROFILES_DIRECTORY SAVED_GAMES_DIRECTORY "\\player_profiles"
#define DEFAULT_PLAYER_PROFILES_DIRECTORY PLAYER_PROFILES_DIRECTORY "\\default_profile"
#define DEFAULT_PLAYER_PROFILE_PATH_FORMAT DEFAULT_PLAYER_PROFILES_DIRECTORY "\\%02d.sav"
#define GAME_VARIANTS_DIRECTORY SAVED_GAMES_DIRECTORY "\\game_variants"
#define DEFAULT_GAME_VARIANTS_DIRECTORY GAME_VARIANTS_DIRECTORY "\\default_variant"
#define DEFAULT_GAME_VARIANT_DIRECTORY_FORMAT DEFAULT_GAME_VARIANTS_DIRECTORY "\\%02d"

#define PLAYER_PROFILE_FILE_NAME "blam.sav"
#define GAME_VARIANT_FILE_NAME "blam.var"

#define saved_game_file_index_is_default(index) (((index) & FLAG(_saved_game_file_index_default_bit)) ? 1 : 0)
#define saved_game_file_index_checksum_valid(index) (((index) & FLAG(_saved_game_file_index_checksum_valid_bit)) ? 1 : 0)

/* ---------- forward declarations */

struct file_reference;

/* ---------- types */

struct saved_game_file_header
{
	byte *checksummed_data(void)
	{
		return (byte *)this + sizeof(saved_game_file_header);
	}

	word file_type;
	word version;
	byte checksum[k_saved_game_file_checksum_size];                /* of the data after the header */
};

/* ---------- prototypes */

void saved_game_files_initialize(void);
void saved_game_files_dispose(void);
char *saved_game_files_build_ascii_memory_unit_pathname(e_memory_unit memory_unit, char *buffer, short buffer_length);
wchar_t *saved_game_files_build_unicode_memory_unit_pathname(e_memory_unit memory_unit, wchar_t *buffer, short buffer_length);
void saved_game_files_enumerate_available_to_controller(char controller_index, word saved_game_file_type, word *number_of_profiles, long *const player_profile_indices, bool include_default_profiles);
wchar_t *saved_game_file_get_display_name(long index);
long create_enumerated_saved_game_file(word saved_game_file_type, char controller_index, wchar_t *const display_name);
bool delete_enumerated_saved_game_file(long index);
bool saved_game_file_open(file_reference *saved_game_file, long index);
bool saved_game_file_close(file_reference *saved_game_file, long index);
word saved_game_file_get_type(long index);
void enumerate_memory_units_test(void);
void saved_game_files_delete_all_custom_profiles(void);
void saved_game_files_notify_memory_units_changed(void);
void saved_game_file_get_useable_untitled_profile_name(wchar_t *const display_name);
bool synchronize_metadata_display_name_with_profile_name(long index, wchar_t *game_display_name);
bool saved_game_files_take_mutex(void);
void saved_game_files_release_mutex(void);
bool saved_game_file_get_path_to_enclosing_directory(long index, char *const full_path);
short saved_game_perform_file_system_checks(void);
bool saved_game_file_name_unique(wchar_t *name);
void saved_game_file_remember_player1_last_used_profile_directory(char *const directory_path);
bool saved_game_file_retrieve_player1_last_used_profile_directory(char *const directory_path);
void saved_game_file_remember_last_used_multiplayer_variant_directory(char *const directory_path);
bool saved_game_file_retrieve_last_used_multiplayer_variant_directory(char *const directory_path);
long saved_game_file_find_profile_index_for_directory_path(char *const directory_path, short saved_game_file_type);
void saved_game_file_remember_last_used_multiplayer_map(char const *map_name);
bool saved_game_file_retrieve_last_used_multiplayer_map(char *map_name, long map_name_size);
bool saved_game_file_generate_checksum(file_reference &file, byte *const checksum);
bool saved_game_file_generate_checksum_for_buffer(byte *buffer, long buffer_size, byte *const checksum);

#endif // __SAVED_GAME_FILES_H__
