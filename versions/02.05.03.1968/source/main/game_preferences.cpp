/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "main/game_preferences.h"
#include "memory/crc.h"
#include "tag_files/files.h"

/* ---------- constants */

#ifdef _XBOX
#define GLOBAL_PREFERENCES_FILE_NAME "z:\\preferences.dat"
#else
#define GLOBAL_PREFERENCES_FILE_NAME "saved\\preferences.dat"
#endif

enum
{
	k_global_preferences_version = 0
};

/* ---------- types */

struct global_preferences_file
{
	unsigned long checksum;
	global_preferences preferences;
};

struct global_preferences_internals_type
{
	file_handle file;
	global_preferences current;
	global_preferences_file writing;
	long task;
	bool volatile ready_to_write;
};

/* ---------- prototypes */

static void global_preferences_init(void);
static void global_preferences_default_preferences(global_preferences *preferences);

/* ---------- globals */

global_preferences_internals_type global_preferences_internals;
bool global_preference_initialized = false;

/* ---------- code */

global_preferences *global_preferences_get(void)
{
	global_preferences_init();

	return &global_preferences_internals.current;
}

static void global_preferences_init(void)
{
	global_preferences_file file;
	unsigned long crc;
	long volatile bytes_read;
	bool volatile done;
	bool preferences_valid;

	if (global_preference_initialized)
	{
		return;
	}

	global_preference_initialized = true;
	csmemset(&global_preferences_internals, 0, sizeof(global_preferences_internals));

	async_create_file(GLOBAL_PREFERENCES_FILE_NAME, FLAG(_permission_read_bit) | FLAG(_permission_write_bit), _open_disposition_open_always,
		FLAG(_file_flag_sequential_scan_bit), _async_category_none, _async_priority_generic_blocking, &global_preferences_internals.file, &done);
	async_yield_until_done(&done, false);

	done = false;
	async_read_position(global_preferences_internals.file, &file, sizeof(file), 0, _async_category_none, _async_priority_generic_blocking, &bytes_read, &done);
	async_yield_until_done(&done, false);

	crc_new(&crc);
	crc_checksum_buffer(&crc, &file.preferences, sizeof(file.preferences));

	preferences_valid = true;
	preferences_valid = preferences_valid && file.preferences.version == k_global_preferences_version;
	preferences_valid = preferences_valid && crc == file.checksum;
	preferences_valid = preferences_valid && bytes_read == sizeof(file);

	if (preferences_valid)
	{
		global_preferences_internals.ready_to_write = true;
		global_preferences_internals.current = file.preferences;
	}
	else
	{
		error(_error_silent, "INVALID_PREFERENCES");

		global_preferences_internals.task = async_set_file_size(global_preferences_internals.file, sizeof(file), _async_category_none,
			_async_priority_predicted_resources, NULL, &global_preferences_internals.ready_to_write);
		global_preferences_default_preferences(&global_preferences_internals.current);
	}

	csmemcpy(&global_preferences_internals.writing.preferences, &global_preferences_internals.current, sizeof(global_preferences_internals.current));
}

static void global_preferences_default_preferences(global_preferences *preferences)
{
	csmemset(preferences, 0, sizeof(preferences));
	preferences->version = k_global_preferences_version;
}

void global_preferences_write(void)
{
	global_preferences_init();

	if (csmemcmp(&global_preferences_internals.current, &global_preferences_internals.writing.preferences, sizeof(global_preferences_internals.current)) == 0)
	{
		return;
	}

	if (!global_preferences_internals.ready_to_write)
	{
		async_task_change_priority(global_preferences_internals.task, _async_priority_generic_blocking);
		async_yield_until_done(&global_preferences_internals.ready_to_write, false);
	}

	global_preferences_internals.ready_to_write = false;
	global_preferences_internals.writing.preferences = global_preferences_internals.current;

	crc_new(&global_preferences_internals.writing.checksum);
	crc_checksum_buffer(&global_preferences_internals.writing.checksum, &global_preferences_internals.writing.preferences,
		sizeof(global_preferences_internals.writing.preferences));

	global_preferences_internals.task = async_write_position(global_preferences_internals.file, &global_preferences_internals.writing,
		sizeof(global_preferences_internals.writing), 0, _async_category_none, _async_priority_predicted_resources, NULL,
		&global_preferences_internals.ready_to_write);
}
