#ifndef __PROGRESS_H__
#define __PROGRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	PROGRESS_STRING_LENGTH = 255
};

/* ---------- types */

typedef void (*progress_new_proc)(char const *description, void *user_data);
typedef void (*progress_update_proc)(char const *description, char const *optional_description, long progress, void *user_data);
typedef void (*progress_done_proc)(char const *description, void *user_data);

struct progress_callbacks
{
	progress_new_proc new_proc;
	progress_update_proc update_proc;
	progress_done_proc done_proc;
	void *user_data;
};

/* ---------- prototypes */

void progress_set_default_callbacks(progress_callbacks const *callbacks);
void progress_set_custom_callbacks(progress_callbacks const *callbacks);
void progress_disable_callbacks(bool disabled);
void progress_new(char const *description);
long progress_update(long current_amount, long total_amount);
long progress_update_with_description(long current_amount, long total_amount, char const *optional_description);
void progress_done(void);

#endif // __PROGRESS_H__
