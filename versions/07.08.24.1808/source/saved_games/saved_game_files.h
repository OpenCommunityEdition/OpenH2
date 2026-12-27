#ifndef __SAVED_GAME_FILES_H__
#define __SAVED_GAME_FILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_saved_game_file_type
{
	_saved_game_file_type_player_profile = 0,
	_saved_game_file_type_game_variant_slayer,
	_saved_game_file_type_game_variant_koth,
	_saved_game_file_type_game_variant_race,
	_saved_game_file_type_game_variant_oddball,
	_saved_game_file_type_game_variant_juggernaut,
	_saved_game_file_type_game_variant_headhunter,
	_saved_game_file_type_game_variant_ctf,
	_saved_game_file_type_game_variant_assault,
	_saved_game_file_type_game_variant_territories,
	k_number_of_saved_game_file_types,

	k_first_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_slayer,
	k_last_game_variant_saved_game_file_type = _saved_game_file_type_game_variant_territories
};

enum e_saved_game_file_error
{
	_saved_game_file_error_none = 0,
	_saved_game_file_error_no_free_slots,
	_saved_game_file_error_need_more_space,
	_saved_game_file_error_corrupt,
	_saved_game_file_error_unknown
};

enum
{
	k_maximum_enumerated_saved_game_files_any_type_per_memory_unit = 4096,
	k_saved_game_file_display_name_length = 128
};

/* What an index of a saved game file is made of. */
enum
{
	_saved_game_file_index_type_first_bit = 0,
	_saved_game_file_index_type_last_bit = 3,
	_saved_game_file_index_memory_unit_first_bit = 4,
	_saved_game_file_index_memory_unit_last_bit = 7,
	_saved_game_file_index_enumerated_index_first_bit = 8,
	_saved_game_file_index_enumerated_index_last_bit = 20,
	_saved_game_file_index_default_bit = 21,
	_saved_game_file_index_salt_first_bit = 22,
	_saved_game_file_index_salt_last_bit = 30
};

/* ---------- forward declarations */

enum e_controller_index;
enum e_game_variant_type;
enum e_memory_unit;
enum e_map_memory_configuration;
struct s_file_reference;
struct s_game_variant;

/* ---------- types */

struct s_enumerated_saved_game_file
{
	c_static_wchar_string<260> directory_path;
	c_static_wchar_string<17> display_name;
	e_saved_game_file_type type;
	byte unused;
	c_enum<e_language, char, 0, k_language_count> original_language;
};

struct s_mini_saved_game_io_completion
{
	bool volatile done;
	bool volatile cancel;
	bool success;
	e_saved_game_file_error error;
};

struct s_saved_game_io_completion : public s_mini_saved_game_io_completion
{
	/* a write keeps its c_saved_game_metadata_updater here, see get_metadata_updater_pointer */
	char full_path[2048];
	real volatile progress;
};

/* ---------- prototypes */

void saved_game_files_initialize(void);
void saved_game_files_initialize_for_new_map(void);
void saved_game_files_dispose_from_old_map(void);
void saved_game_files_dispose(void);
bool saved_game_files_get_root_directory(wchar_t *full_path);
void saved_game_files_update(void);
void saved_game_files_make_up_to_date(void);
void saved_game_files_dirty_tracked_files(void);
void saved_game_files_initialize_from_main_menu(long saved_game_defaults_index);
void saved_game_files_memory_initialize(e_map_memory_configuration configuration);
void saved_game_files_memory_dispose(void);
void saved_game_files_memory_initialize_for_automation(void);
void saved_game_files_memory_dispose_from_automation(void);
void saved_game_files_enumerate_available_to_controller(e_controller_index controller_index, e_saved_game_file_type saved_game_file_type, word *number_of_profiles, long *const saved_game_file_indices, bool include_default_files);
wchar_t *saved_game_file_get_display_name(long saved_game_file_index, wchar_t *const display_name);
long create_enumerated_saved_game_file(e_saved_game_file_type saved_game_file_type, e_controller_index controller_index, wchar_t *const display_name);
void delete_enumerated_saved_game_file(long saved_game_file_index);
bool saved_game_file_open(s_file_reference *saved_game_file, long saved_game_file_index);
bool saved_game_file_close(s_file_reference *saved_game_file);
void saved_game_files_notify_memory_unit_changed(e_memory_unit memory_unit);
bool saved_game_file_get_useable_untitled_saved_game_file_name(e_saved_game_file_type saved_game_file_type, wchar_t *const display_name);
bool saved_game_file_name_unique(e_saved_game_file_type saved_game_file_type, wchar_t *display_name);
bool saved_game_verify_checksum(void const *buffer, long buffer_size);
void saved_game_generate_checksum(void *buffer, long buffer_size);
void saved_game_files_finish_pending_io(void);
bool saved_game_file_read_blocking(long saved_game_file_index, void *buffer, long size);
bool saved_game_file_write_blocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size);
bool saved_game_file_read_nonblocking(long saved_game_file_index, void *buffer, long size, s_saved_game_io_completion *in_out_completion);
char *saved_game_files_build_ascii_memory_unit_pathname(e_memory_unit memory_unit, char *buffer, short buffer_length);
bool update_cached_saved_game_file_entry(long saved_game_file_index, s_enumerated_saved_game_file const *file);
e_saved_game_file_type game_variant_get_file_type(s_game_variant const *variant);
e_saved_game_file_type saved_game_file_type_from_game_variant_type(e_game_variant_type variant_type);
e_game_variant_type game_variant_type_from_file_type(e_saved_game_file_type type);
wchar_t const *saved_game_file_get_file_name(e_saved_game_file_type type);
bool saved_game_is_default_from_saved_game_file_index(long saved_game_file_index);
short enumerated_index_from_saved_game_file_index(long saved_game_file_index);
e_memory_unit memory_unit_from_saved_game_file_index(long saved_game_file_index);
e_saved_game_file_type type_from_saved_game_file_index(long saved_game_file_index);
long salt_from_saved_game_file_index(long saved_game_file_index);
e_saved_game_file_error saved_game_files_get_last_error(void);
void saved_game_files_reset_last_error(void);
long saved_game_files_compute_storage_block_count(e_saved_game_file_type saved_game_file_type);
long saved_game_files_compute_storage_block_count_direct(long size);
bool saved_game_files_sufficient_storage_block_available(long block_count);
bool saved_game_files_verify_storage_requirements(void);
bool saved_game_create_metadata_image(wchar_t const *directory_path, e_saved_game_file_type saved_game_file_type);
void saved_game_files_add_default_game_variant(s_game_variant const *default_variant);
void saved_game_files_add_tracked_saved_game(long saved_game_file_index);
long saved_game_files_refresh_tracked_saved_game(long saved_game_file_index);
void saved_game_files_remove_tracked_saved_game(long saved_game_file_index);
long saved_game_file_fixup_index_post_delete(long deleted_saved_game_file_index, long saved_game_file_index);
void saved_game_file_write_non_roamable_title_data(void const *buffer, long size, bool volatile *done);
void saved_game_file_read_non_roamable_title_data(void *buffer, long size, bool volatile *done);
void saved_game_files_lock_file_for_metadata_update(long saved_game_file_index, bool volatile **out_done_flag);
bool saved_game_file_write_nonblocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size, s_saved_game_io_completion *in_out_completion);
long saved_game_file_size(e_saved_game_file_type saved_game_file_type);
bool saved_game_file_read_auxilary_data_nonblocking(long saved_game_file_index, void *header, long header_size, void *data, long data_size, s_saved_game_io_completion *completion);
bool saved_game_file_write_auxilary_data_nonblocking(long saved_game_file_index, void const *header, long header_size, void const *data, long data_size, s_saved_game_io_completion *completion);
bool saved_game_file_write_non_roamable_title_data_nonblocking(void const *buffer, long size, s_mini_saved_game_io_completion *completion);
bool saved_game_file_read_non_roamable_title_data_nonblocking(void *buffer, long size, s_mini_saved_game_io_completion *completion);
bool saved_game_file_get_path_to_enclosing_directory(long saved_game_file_index, c_static_wchar_string<256> *out_full_path);
bool saved_game_file_get_auxilary_file_path(long saved_game_file_index, c_static_wchar_string<256> *out_full_path);
bool get_saved_game_full_path(wchar_t const *in_directory_path, e_saved_game_file_type saved_game_file_type, c_static_wchar_string<256> *out_full_path);
bool get_saved_game_full_display_name(wchar_t const *display_name, e_saved_game_file_type saved_game_file_type, e_language language, c_static_wchar_string<128> *out_full_display_name);

#endif // __SAVED_GAME_FILES_H__
