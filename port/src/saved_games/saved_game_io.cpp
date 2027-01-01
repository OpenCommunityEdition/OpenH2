/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "files/player_storage.h"
#include "memory/secure_signature.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/files.h"
#include "text/unicode.h"
#include "xbox/preferences.h"
#include "xbox/saved_game_io.h"
#ifndef OPENH2_VERIFY_SEP27
#include "main/levels.h"
#include "saved_games/playlist.h"
#include "xbox/saved_game_signature.h"
#include <new>
#endif

/* ---------- types */

static_assert(sizeof(s_player_profile) == 480);
static_assert(sizeof(s_saved_game_io_completion) == 0x10C);
static_assert(__builtin_offsetof(s_saved_game_io_completion, full_path) == 8);
static_assert(__builtin_offsetof(s_saved_game_io_completion, progress) == 0x108);

struct s_profile_record
{
	s_player_profile profile;
	s_secure_signature signature;
};

/* Exclude any host padding following the signature. */
enum { k_profile_record_size = sizeof(s_player_profile) + sizeof(s_secure_signature) };
static_assert(k_profile_record_size == 500);
static_assert(__builtin_offsetof(s_profile_record, signature) == sizeof(s_player_profile));

#ifndef OPENH2_VERIFY_SEP27
struct s_variant_record
{
	s_game_variant variant;
	s_secure_signature signature;
};

enum { k_variant_record_size = sizeof(s_game_variant) + sizeof(s_secure_signature) };
static_assert(k_variant_record_size == 324);
static_assert(__builtin_offsetof(s_variant_record, signature) == sizeof(s_game_variant));
#endif

/* ---------- prototypes */

extern wchar_t const *k_dashboard_separator_string;
#ifdef OPENH2_VERIFY_SEP27
static wchar_t const *get_hardcoded_player_profile_display_name_string(e_language language);
#endif

/* ---------- private code */

/* The preference key belongs to this installation. Never replace a
   damaged save or a record signed by another installation. */
static bool read_record(FILE *input, void *data, size_t size)
{
	s_secure_signature signature, expected;
	return fread(data, 1, size, input) == size && fread(&signature, 1, sizeof(signature), input) == sizeof(signature) &&
		fgetc(input) == EOF && !ferror(input) && native_record_signature(size, (byte *)data, &expected) &&
		!csmemcmp(&signature, &expected, sizeof(expected));
}

static void read_saved_game(FILE *input, void *data, void *record, size_t size, s_mini_saved_game_io_completion *completion,
	bool (*validate)(void const *) = NULL)
{
	if (!input)
		return;
	completion->error = _saved_game_file_error_corrupt;
	bool valid = read_record(input, record, size);
	if (fclose(input) || !valid || (validate && !validate(record)))
		return;
	csmemcpy(data, record, size);
	completion->error = _saved_game_file_error_none;
	completion->success = true;
}

static void complete_write(e_player_save_result result, s_mini_saved_game_io_completion *completion)
{
	switch (result)
	{
	case _player_save_unavailable:
		return;
	case _player_save_damaged:
		completion->error = _saved_game_file_error_corrupt;
		return;
	case _player_save_write_failed:
		completion->error = _saved_game_file_error_need_more_space;
		return;
	case _player_save_written:
		completion->error = _saved_game_file_error_none;
		completion->success = true;
		return;
	}
}

static bool same_dashboard_name(e_saved_game_file_type type, wchar_t const *dashboard, wchar_t const *name, long capacity)
{
	/* A queued write can outlive the menu. Use the game's localized prefixes
	   without consulting a loaded tag or the current menu allocation. */
	for (long i = 0; i < k_language_count; i++)
	{
#ifdef OPENH2_VERIFY_SEP27
		c_static_wchar_string<128> prefix(get_hardcoded_player_profile_display_name_string((e_language)i));
#else
		c_static_wchar_string<256> prefix;
		saved_game_get_display_prefix(type, (e_language)i, &prefix);
#endif
		prefix.append(k_dashboard_separator_string);
		long length = prefix.length();
		if (!ustrncmp(dashboard, prefix, length))
			return !ustrncmp(dashboard + length, name, capacity);
	}
	return false;
}

/* Only profile edits supply a replacement. Campaign saves and deletion
   still verify the profile and its dashboard name. */
static bool same_profile(FILE *input, void const *data, wchar_t const *dashboard)
{
	s_player_profile previous;
	s_profile_record const *record = (s_profile_record const *)data;
	return read_record(input, &previous, sizeof(previous)) &&
		(!record || !ustrncmp(previous.name, record->profile.name, k_maximum_player_profile_name_length)) &&
		same_dashboard_name(_saved_game_file_type_player_profile, dashboard, previous.name, k_maximum_player_profile_name_length);
}

#ifndef OPENH2_VERIFY_SEP27
static bool same_variant(FILE *input, void const *data, wchar_t const *dashboard)
{
	s_game_variant previous;
	s_game_variant const &variant = ((s_variant_record const *)data)->variant;
	/* Only an unpublished slot has no previous record. */
	if (input && (!read_record(input, &previous, sizeof(previous)) || previous.game_engine_index != variant.game_engine_index ||
		ustrncmp(previous.name, variant.name, k_game_variant_name_length)))
		return false;
	return same_dashboard_name(game_variant_get_file_type(&variant), dashboard, variant.name, k_game_variant_name_length);
}

void c_saved_game_metadata_updater::release_metadata_lock()
{
	/* Ordinary saves have no metadata lock. Publish cache changes before
	   another rename can borrow the menu's auxiliary buffer. */
	if (m_done)
		__atomic_store_n(m_done, true, __ATOMIC_RELEASE);
}

/* game_state.cpp writes a CPU and GPU snapshot followed by its signature. */
enum { k_campaign_state_size = 0x3BE000 + 0x40000, k_campaign_header_size = 0x1288 };

static bool verify_campaign(FILE *profile, wchar_t const *name, FILE *previous)
{
	using namespace xbox;
	if (!same_profile(profile, NULL, name))
		return false;
	if (!previous)
		return true;

	/* The level selector reserves an all-zero record before the first
	   checkpoint. Otherwise only replace a complete local campaign. */
	HANDLE handle = XCalculateSignatureBegin(0);
	if (handle == INVALID_HANDLE_VALUE)
		return false;
	bool empty = true;
	byte buffer[4096];
	for (unsigned long remaining = k_campaign_state_size; remaining;)
	{
		unsigned long count = MIN(remaining, sizeof(buffer));
		if (fread(buffer, 1, count, previous) != count || XCalculateSignatureUpdate(handle, buffer, count) != ERROR_SUCCESS)
		{
			XCalculateSignatureEnd(handle, NULL);
			return false;
		}
		for (unsigned long i = 0; empty && i < count; i++)
			empty = buffer[i] == 0;
		remaining -= count;
	}

	s_secure_signature signature, expected, zero = {};
	return XCalculateSignatureEnd(handle, &expected) == ERROR_SUCCESS &&
		fread(&signature, 1, sizeof(signature), previous) == sizeof(signature) && fgetc(previous) == EOF && !ferror(previous) &&
		(!csmemcmp(&signature, &expected, sizeof(signature)) || (empty && !csmemcmp(&signature, &zero, sizeof(signature))));
}

xbox::HANDLE saved_game_open_auxilary_write(char const *path, unsigned long header_size, unsigned long data_size, bool reserve)
{
	if (header_size != k_campaign_header_size || data_size != k_campaign_state_size - k_campaign_header_size)
		return xbox::INVALID_HANDLE_VALUE;
	return player_auxilary_create(path, k_campaign_state_size + sizeof(s_secure_signature), reserve, verify_campaign);
}

static bool valid_variant_identity(s_game_variant const &variant)
{
	/* TU has nine filenames but maps only seven engines to writable types. */
	long engine = variant.game_engine_index;
	return IN_RANGE(engine, k_first_usable_game_engine_type, k_last_usable_game_engine_type) &&
		engine != _game_engine_type_race && engine != _game_engine_type_headhunter &&
		variant.name[0] && ustrnlen(variant.name, k_game_variant_name_length) < k_game_variant_name_length;
}

static bool verify_stored_save(FILE *input, wchar_t const *name, FILE *companion, char const *leaf)
{
	if (!leaf)
		return verify_campaign(input, name, companion);
	s_game_variant variant;
	if (!read_record(input, &variant, sizeof(variant)) || !valid_variant_identity(variant))
		return false;
	e_saved_game_file_type type = game_variant_get_file_type(&variant);
	return !csstricmp(leaf, saved_game_file_get_file_name(type)) &&
		same_dashboard_name(type, name, variant.name, k_game_variant_name_length);
}

bool c_saved_game_metadata_updater::begin_save_rename(bool *out_start_auxilary_copy)
{
	c_static_string<256> path;
	c_static_wchar_string<128> display;
	m_auxilary_file_size = k_campaign_state_size + sizeof(s_secure_signature);
	if (!get_saved_game_full_path(m_original_directory_path, m_save_file.type, &path) ||
		!get_saved_game_full_display_name(m_save_file.display_name, m_save_file.type, m_save_file.original_language, &display) ||
		!player_save_begin_rename(path, display, m_auxilary_file_size, &m_original_auxilary_file, &m_new_auxilary_file, verify_stored_save))
		return false;
	*out_start_auxilary_copy = m_original_auxilary_file != xbox::INVALID_HANDLE_VALUE;
	return true;
}

void c_saved_game_metadata_updater::finish_metadata_update(bool success)
{
	if (m_update_metadata && m_save_file.type != _saved_game_file_type_playlist)
		cleanup_old_save(success);
}

bool saved_game_delete_file(s_enumerated_saved_game_file const &file, wchar_t const *name)
{
	c_static_string<256> path;
	return get_saved_game_full_path(file.directory_path, file.type, &path) &&
		player_save_delete(path, name, verify_stored_save);
}

void saved_game_read_variant(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion)
{
	static_assert(sizeof(s_game_variant) == 304);
	if (!data || size != sizeof(s_game_variant) || non_roamable)
		return;
	s_game_variant variant;
	read_saved_game(player_game_file_open(path), data, &variant, sizeof(variant), completion);
}

static bool valid_playlist(void const *record)
{
	s_game_variant_playlist const &playlist = *(s_game_variant_playlist const *)record;
	if (!playlist.name[0] || ustrnlen(playlist.name, k_playlist_name_length) == k_playlist_name_length ||
		!IN_RANGE(playlist.number_of_entries, 0, k_maximum_playlist_entries))
		return false;
	for (long i = 0; i < playlist.number_of_entries; i++)
	{
		s_game_variant_playlist_entry const &entry = playlist.entry[i];
		if (!IN_RANGE(entry.variant.game_engine_index, k_first_usable_game_engine_type, k_last_usable_game_engine_type) ||
			ustrnlen(entry.variant.name, k_game_variant_name_length) == k_game_variant_name_length)
			return false;
		for (long language = 0; language < k_playlist_entry_map_name_count; language++)
			if (ustrnlen(entry.map_names[language].name, k_playlist_entry_map_name_length) == k_playlist_entry_map_name_length)
				return false;
	}
	return true;
}

void saved_game_read_playlist(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion)
{
	static_assert(sizeof(s_game_variant_playlist) == 89272);
	if (!data || size != sizeof(s_game_variant_playlist) || non_roamable)
		return;
	/* Keep the full 100-entry record off the worker stack until verification finishes. */
	s_game_variant_playlist *playlist = new (std::nothrow) s_game_variant_playlist;
	if (!playlist)
		return;
	read_saved_game(player_game_file_open(path), data, playlist, sizeof(*playlist), completion, valid_playlist);
	delete playlist;
}

void saved_game_write_variant(char const *path, void const *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion)
{
	if (!data || size != sizeof(s_game_variant) || non_roamable)
		return;
	s_variant_record record;
	csmemcpy(&record.variant, data, sizeof(record.variant));
	if (!valid_variant_identity(record.variant) ||
		!native_record_signature(sizeof(record.variant), (byte *)&record.variant, &record.signature))
		return;
	char const *leaf = saved_game_file_get_file_name(game_variant_get_file_type(&record.variant));
	complete_write(player_variant_publish(path, leaf, &record, k_variant_record_size, same_variant), completion);
}
#endif

void saved_game_read_profile(char const *path, void *data, long size,
	bool non_roamable, s_mini_saved_game_io_completion *completion)
{
	if (!data || size != sizeof(s_player_profile) || non_roamable)
		return;
	s_player_profile profile;
	read_saved_game(player_profile_open(path), data, &profile, sizeof(profile), completion);
}

void saved_game_write_profile(char const *path, void const *data, long data_size,
	bool non_roamable, s_mini_saved_game_io_completion *completion)
{
	if (!data || data_size != sizeof(s_player_profile) || non_roamable)
		return;
	s_profile_record record;
	csmemcpy(&record.profile, data, sizeof(record.profile));
	if (!native_record_signature(sizeof(record.profile), (byte *)&record.profile, &record.signature))
		return;
	complete_write(player_profile_publish(path, &record, k_profile_record_size, same_profile), completion);
}

#ifdef OPENH2_VERIFY_SEP27
static void saved_game_read_file_async_internal(s_file_reference *file, void *data, long size,
	bool non_roamable, s_mini_saved_game_io_completion *completion)
{
	char path[k_maximum_filename_length];
	saved_game_read_profile(file_reference_get_fullpath(file, path), data, size, non_roamable, completion);
}

static void saved_game_write_file_async_internal(s_file_reference *file, void const *data, long size,
	bool non_roamable, s_mini_saved_game_io_completion *completion)
{
	char path[k_maximum_filename_length];
	saved_game_write_profile(file_reference_get_fullpath(file, path), data, size, non_roamable, completion);
}

/* Same-name writes start in the final state. The menu rejects migration
   before it can lock the auxiliary buffer. */
bool c_saved_game_metadata_updater::update(e_saved_game_file_error *out_file_error)
{
	bool done = m_state == _update_state_done && !m_update_metadata && !m_title_data;
	*out_file_error = done ? _saved_game_file_error_none : _saved_game_file_error_unknown;
	return done;
}

#include "saved_game_io.inc"

static_assert(sizeof(s_saved_game_read_context) == 16);
static_assert(sizeof(s_saved_game_write_context) == 16);
#endif
static_assert(sizeof(c_saved_game_metadata_updater) <= sizeof(s_saved_game_io_completion::full_path));
