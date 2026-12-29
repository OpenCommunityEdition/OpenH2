/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "game/players.h"
#include "input/input_abstraction.h"
#include "math/random_math.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"
#include "tu_memset.inc"
#undef THIS_FILE

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

static_assert(sizeof(s_player_profile) == 480);
static_assert(offsetof(s_player_profile, name) == 8);
static_assert(offsetof(s_player_profile, completed_solo_levels) == 0xEC);
static_assert(offsetof(s_player_profile, controller_settings) == 0xFC);
static_assert(offsetof(s_player_profile, appearance) == 0x118);
static_assert(offsetof(s_player_profile, subtitle_setting) == 0x151);
static_assert(sizeof(s_saved_game_io_completion) == 0x10C);

bool g_catch_exceptions = true;
static unsigned long seed = 42;
static wchar_t name[] = L"Test \u03A9";
static s_player_profile stored;
static bool accept = true, success = true;
static long new_slot = 11;
static e_saved_game_file_error last_error;
static s_saved_game_io_completion *pending;
static void *pending_buffer;
static bool writing;

/* ---------- test services */

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
void display_assert(char const *, char const *, long, bool) { CHECK(false); }
void system_exit(int) { CHECK(false); }
void error(e_error_priority priority, char const *, ...) { CHECK(priority == _error_silent); printf("error "); }
unsigned long *get_local_random_seed_address(void) { return &seed; }
void random_seed_debug(unsigned long *, char const *, char const *, char const *, unsigned long) {}

long create_enumerated_saved_game_file(e_saved_game_file_type type, e_controller_index controller, wchar_t *display)
{
	CHECK(type == _saved_game_file_type_player_profile && controller == _controller0 && display == name);
	printf("create ");
	return new_slot;
}

void delete_enumerated_saved_game_file(long index)
{
	CHECK(index == 12);
	printf("delete ");
}

void saved_game_files_enumerate_available_to_controller(e_controller_index controller, e_saved_game_file_type type,
	word *count, long *indices, bool defaults)
{
	CHECK(controller == k_any_controller && type == _saved_game_file_type_player_profile && defaults && *count);
	*count = 1;
	indices[0] = 11;
}

wchar_t *saved_game_file_get_display_name(long index, wchar_t *display)
{
	CHECK(index == 11);
	return ustrnzcpy(display, name, k_saved_game_file_display_name_length);
}

static void saved_game_files_set_last_error(e_saved_game_file_error value) { last_error = value; }

static bool queue_profile(long index, void *buffer, long size, s_saved_game_io_completion *completion, bool write)
{
	CHECK(index == (write ? new_slot : 11) && size == sizeof(stored) && !pending && completion && buffer);
	printf("%s", write ? "write " : "read ");
	if (!accept)
		return false;
	pending = completion;
	pending_buffer = buffer;
	writing = write;
	pending->done = false;
	return true;
}

bool saved_game_file_read_nonblocking(long index, void *buffer, long size, s_saved_game_io_completion *completion)
{
	return queue_profile(index, buffer, size, completion, false);
}

bool saved_game_file_write_nonblocking(long index, wchar_t const *display, void *buffer, long size,
	s_saved_game_io_completion *completion)
{
	CHECK(display == ((s_player_profile *)buffer)->name);
	return queue_profile(index, buffer, size, completion, true);
}

static void complete_profile_io(void)
{
	CHECK(pending && !pending->done);
	/* A failed read may still fill the temporary buffer. */
	if (!writing)
		memcpy(pending_buffer, &stored, sizeof(stored));
	else if (success)
		memcpy(&stored, pending_buffer, sizeof(stored));
	pending->success = success;
	pending->error = success ? _saved_game_file_error_none :
		(writing ? _saved_game_file_error_need_more_space : _saved_game_file_error_corrupt);
	pending->done = true;
	pending = NULL;
	pending_buffer = NULL;
}

void async_yield_until_done(bool volatile *done, bool idle_sound)
{
	CHECK(pending && done == &pending->done && idle_sound);
	printf("wait ");
	complete_profile_io();
}

/* ---------- code */

#include "tu_profiles.inc"

static void report(long result, s_player_profile const *profile)
{
	printf("%ld %d ", result, last_error);
	for (size_t i = 0; i < sizeof(*profile); i++)
		printf("%02x", ((byte const *)profile)[i]);
	printf("\n");
}

int main(void)
{
	s_player_profile profile = {};
	player_profiles_initialize();
	player_profile_initialize_default(&profile);
	report(1, &profile);
	report(player_profile_get(NONE, &profile), &profile);
	report(player_profile_new(_controller0, name), &stored);
	CHECK(seed == 110225632);
	long index;
	CHECK(player_profile_get_by_name(L"test \u03A9", &profile, &index));
	report(index, &profile);
	profile.controller_settings.look_sensitivity = 7;
	report(player_profile_save_blocking(index, &profile), &stored);
	s_saved_game_io_completion completion = {};
	profile.controller_settings.look_sensitivity = 8;
	CHECK(player_profile_save_nonblocking(index, &profile, &completion));
	CHECK(pending == &completion && pending_buffer == &profile && !completion.done);
	complete_profile_io();
	report(completion.success, &stored);
	report(player_profile_save_blocking(NONE, &profile), &stored);
	report(player_profile_save_nonblocking(NONE, &profile, &completion), &stored);
	accept = false;
	report(player_profile_save_blocking(index, &profile), &stored);
	accept = true;
	success = false;
	profile.controller_settings.look_sensitivity = 9;
	report(player_profile_save_blocking(index, &profile), &stored);
	new_slot = 12;
	report(player_profile_new(_controller0, name), &stored);
	profile.name[k_maximum_player_profile_name_length - 1] = L'X';
	((byte *)&profile)[0x151] = 0xFF;
	((byte *)&profile)[0x118] = 0x7F;
	report(player_profile_get(index, &profile), &profile);
	success = true;
	report(player_profile_get(index, &profile), &profile);
	CHECK(!pending);
	player_profiles_dispose();
	return 0;
}
