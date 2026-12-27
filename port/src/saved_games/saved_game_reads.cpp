/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "files/player_storage.h"
#include "memory/secure_signature.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/files.h"
#include "xbox/preferences.h"

/* ---------- private code */

static_assert(sizeof(s_player_profile) == 480);
static_assert(sizeof(s_saved_game_io_completion) == 0x10C);
static_assert(__builtin_offsetof(s_saved_game_io_completion, full_path) == 8);
static_assert(__builtin_offsetof(s_saved_game_io_completion, progress) == 0x108);

/* Keep unverified bytes out of the caller's buffer. The preference key
   belongs to this installation, so Xbox-signed saves cannot be imported. */
static void saved_game_read_file_async_internal(s_file_reference *file, void *data, long size,
	bool non_roamable, s_mini_saved_game_io_completion *completion)
{
	if (!data || size != sizeof(s_player_profile) || non_roamable)
		return;
	char path[k_maximum_filename_length];
	FILE *input = player_profile_open(file_reference_get_fullpath(file, path));
	if (!input)
		return;
	completion->error = _saved_game_file_error_corrupt;
	unsigned char profile[sizeof(s_player_profile)];
	s_secure_signature stored, expected;
	bool valid = fread(profile, 1, sizeof(profile), input) == sizeof(profile) &&
		fread(&stored, 1, sizeof(stored), input) == sizeof(stored) && fgetc(input) == EOF && !ferror(input);
	if (fclose(input) || !valid || !native_record_signature(sizeof(profile), profile, &expected) ||
		csmemcmp(&stored, &expected, sizeof(stored)))
		return;
	csmemcpy(data, profile, sizeof(profile));
	completion->error = _saved_game_file_error_none;
	completion->success = true;
}

#include "saved_game_reads.inc"

static_assert(sizeof(s_saved_game_read_context) == 16);
