#ifndef __MONITOR_GEOMETRY_CHANGES_H__
#define __MONITOR_GEOMETRY_CHANGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

/* What to import when a file in a directory with this name changes. */
struct file_importer
{
	char const *directory_name;
	void (*import_function)(wchar_t **arguments);
	bool (*extract_argument_function)(wchar_t const *path, wchar_t *argument, long maximum_argument_length);
};

struct file_importer_table
{
	file_importer const *importers;
	long count;
};

/* ---------- prototypes */

void monitor_models(wchar_t **arguments);
void monitor_structures(wchar_t **arguments);

#endif // __MONITOR_GEOMETRY_CHANGES_H__
