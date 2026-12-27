/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"

/* ---------- constants */

enum
{
	/* How far a task has to get before it shows, or how long that has to be ago. */
	k_progress_update_interval = 20,
	k_progress_update_milliseconds = 500
};

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\progress.cpp"

/* ---------- types */

struct s_progress_globals
{
	progress_callbacks default_callbacks;
	progress_callbacks custom_callbacks;
	bool currently_valid;
	char description[PROGRESS_STRING_LENGTH + 1];
	long last_progress;
	long last_milliseconds;
};

/* ---------- globals */

static s_progress_globals progress_globals;

/* ---------- public code */

void progress_set_default_callbacks(progress_callbacks const *callbacks)
{
	if (callbacks)
	{
		progress_globals.default_callbacks = *callbacks;
	}
	else
	{
		csmemset(&progress_globals.default_callbacks, 0, sizeof(progress_globals.default_callbacks));
	}
}

void progress_set_custom_callbacks(progress_callbacks const *callbacks)
{
	if (callbacks)
	{
		progress_globals.custom_callbacks = *callbacks;
	}
	else
	{
		csmemset(&progress_globals.custom_callbacks, 0, sizeof(progress_globals.custom_callbacks));
	}
}

void progress_new(char const *description)
{
	progress_done();
	progress_globals.currently_valid = true;
	csstrnzcpy(progress_globals.description, description, sizeof(progress_globals.description));
	progress_globals.last_progress = NONE;
	progress_globals.last_milliseconds = 0;

	if (progress_globals.custom_callbacks.new_proc)
	{
		progress_globals.custom_callbacks.new_proc(progress_globals.description, progress_globals.custom_callbacks.user_data);
	}
	else if (progress_globals.default_callbacks.new_proc)
	{
		progress_globals.default_callbacks.new_proc(progress_globals.description, progress_globals.default_callbacks.user_data);
	}
}

long progress_update(long current_amount, long total_amount)
{
	return progress_update_with_description(current_amount, total_amount, NULL);
}

long progress_update_with_description(long current_amount, long total_amount, char const *optional_description)
{
	long milliseconds = system_milliseconds();
	long progress;

	if (progress_globals.currently_valid)
	{
		current_amount = PIN(current_amount, 0, total_amount);
		total_amount = MAX(total_amount, 1);
		progress = 100 * current_amount / total_amount;

		if (progress > progress_globals.last_progress || optional_description)
		{
			if (optional_description
				|| progress >= progress_globals.last_progress + k_progress_update_interval
				|| milliseconds > progress_globals.last_milliseconds + k_progress_update_milliseconds)
			{
				progress_globals.last_progress = progress;
				progress_globals.last_milliseconds = milliseconds;

				if (progress_globals.custom_callbacks.update_proc)
				{
					progress_globals.custom_callbacks.update_proc(progress_globals.description, optional_description, progress, progress_globals.custom_callbacks.user_data);
				}
				else if (progress_globals.default_callbacks.update_proc)
				{
					progress_globals.default_callbacks.update_proc(progress_globals.description, optional_description, progress, progress_globals.default_callbacks.user_data);
				}
			}
		}
	}
	else
	{
		match_vwarn(THIS_FILE, 130, false, NULL);
	}

	return progress;
}

void progress_done(void)
{
	if (progress_globals.currently_valid)
	{
		if (progress_globals.custom_callbacks.done_proc)
		{
			progress_globals.custom_callbacks.done_proc(progress_globals.description, progress_globals.custom_callbacks.user_data);
		}
		else if (progress_globals.default_callbacks.done_proc)
		{
			progress_globals.default_callbacks.done_proc(progress_globals.description, progress_globals.default_callbacks.user_data);
		}

		progress_globals.currently_valid = false;
	}
}
