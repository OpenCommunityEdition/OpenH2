/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "shell/shell.h"

/* ---------- types */

struct s_progress_globals
{
	progress_callbacks default_callbacks;
	progress_callbacks custom_callbacks;
	bool disable_callbacks;
	bool currently_valid;
#ifdef TAG_BUILD
	wchar_t description[PROGRESS_STRING_LENGTH + 1];
#else
	char description[PROGRESS_STRING_LENGTH + 1];
#endif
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

void progress_disable_callbacks(bool disabled)
{
	progress_globals.disable_callbacks = disabled;
}

#ifdef TAG_BUILD
void progress_new(wchar_t const *description)
#else
void progress_new(char const *description)
#endif
{
	progress_done();
	progress_globals.currently_valid = true;
	csstrnzcpy(progress_globals.description, description, NUMBEROF(progress_globals.description));
	progress_globals.last_progress = NONE;
	progress_globals.last_milliseconds = 0;

	if (!progress_globals.disable_callbacks)
	{
		if (progress_globals.custom_callbacks.new_proc)
		{
			progress_globals.custom_callbacks.new_proc(progress_globals.description, progress_globals.custom_callbacks.user_data);
		}
		else if (progress_globals.default_callbacks.new_proc)
		{
			progress_globals.default_callbacks.new_proc(progress_globals.description, progress_globals.default_callbacks.user_data);
		}
	}
}

long progress_update(long current_amount, long total_amount)
{
	return progress_update_with_description(current_amount, total_amount, NULL);
}

#ifdef TAG_BUILD
long progress_update_with_description(long current_amount, long total_amount, wchar_t const *optional_description)
#else
long progress_update_with_description(long current_amount, long total_amount, char const *optional_description)
#endif
{
	long milliseconds = system_milliseconds();
#ifdef TAG_BUILD
	real progress;
#else
	long progress;
#endif

	current_amount = PIN(current_amount, 0, total_amount);
	total_amount = MAX(total_amount, 1);
#ifdef TAG_BUILD
	progress = (real)current_amount / total_amount * 100.0;
#else
	progress = 100 * current_amount / total_amount;
#endif

	if (progress_globals.currently_valid)
	{
		if (progress <= progress_globals.last_progress && !optional_description)
		{
			/* nothing new to show */
		}
		else if ((optional_description && shell_tool_type() != _shell_tool_command_line)
			|| progress >= progress_globals.last_progress + 20
			|| milliseconds > progress_globals.last_milliseconds + 500)
		{
			progress_globals.last_progress = progress;
			progress_globals.last_milliseconds = milliseconds;

			if (!progress_globals.disable_callbacks)
			{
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

	return progress;
}

void progress_done(void)
{
	if (progress_globals.currently_valid)
	{
		if (!progress_globals.disable_callbacks)
		{
			if (progress_globals.custom_callbacks.done_proc)
			{
				progress_globals.custom_callbacks.done_proc(progress_globals.description, progress_globals.custom_callbacks.user_data);
			}
			else if (progress_globals.default_callbacks.done_proc)
			{
				progress_globals.default_callbacks.done_proc(progress_globals.description, progress_globals.default_callbacks.user_data);
			}
		}
		progress_globals.currently_valid = false;
	}
}
