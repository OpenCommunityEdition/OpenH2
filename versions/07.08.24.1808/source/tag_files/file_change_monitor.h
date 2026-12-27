#ifndef __FILE_CHANGE_MONITOR_H__
#define __FILE_CHANGE_MONITOR_H__
#pragma once

/* Watches a folder and all below it for changed files. The names of this file and of its functions are inferred. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_file_change_monitor;
struct s_file_reference;

/* ---------- types */

typedef void (*file_change_callback)(void *user_data, long action, s_file_reference const *file);

/* ---------- prototypes */

void file_change_monitor_initialize(void);
void file_change_monitor_dispose(void);
c_file_change_monitor *file_change_monitor_new(s_file_reference const *directory, bool names);
void file_change_monitor_delete(c_file_change_monitor *monitor);
void file_change_monitor_update(c_file_change_monitor *monitor, file_change_callback callback, void *user_data, bool wait, bool *return_pressed);

#endif // __FILE_CHANGE_MONITOR_H__
