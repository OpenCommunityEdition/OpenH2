#ifndef __SAPIEN_AUTOBACKUP_H__
#define __SAPIEN_AUTOBACKUP_H__
#pragma once

/* ---------- structures */

/* The assertion names the pointer sapien_autobackup_options; the members have the names of their values in the registry (L"autobackup_enable" ...).
	With use_path, the path is always that of the scenario. */
struct s_sapien_autobackup_options
{
	bool enable;
	bool use_path;
	wchar_t *path; // MAX_PATH characters
	unsigned int interval; // minutes
	bool use_limit;
	unsigned int limit;
};

/* ---------- prototypes */

s_sapien_autobackup_options *sapien_autobackup_get_options();
bool sapien_autobackup_save_options();
void sapien_autobackup_reset_path();

#endif // __SAPIEN_AUTOBACKUP_H__
