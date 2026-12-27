#ifndef __MONITOR_GEOMETRY_CHANGES_H__
#define __MONITOR_GEOMETRY_CHANGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_file_reference;

/* What to import when a file in a directory with this name changes. */
struct file_importer
{
	char const *directory_name;
	void (*import_function)(char **arguments);
	bool (*extract_argument_function)(char const *path, char *argument, long maximum_argument_length);
};

struct file_importer_table
{
	file_importer const *importers;
	long count;
};

/* ---------- prototypes */

bool import_changed_file(s_file_reference const *file, file_importer_table const *file_import_table);

#endif // __MONITOR_GEOMETRY_CHANGES_H__
