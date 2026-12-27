#ifndef __IMPORT_CLASS_H__
#define __IMPORT_CLASS_H__
#pragma once

/* ---------- constants */

enum import_argument_type
{
	_import_argument_none = 0,
	_import_argument_relative_directory,
	_import_argument_source_directory,
	_import_argument_directory,
	_import_argument_tag_file,
	_import_argument_any_tag_file,
	_import_argument_data_file,
	_import_argument_font_file,
	_import_argument_unused8,
	_import_argument_string,
	_import_argument_enum,
	_import_argument_options,
	_import_argument_flag
};

/* ---------- macros */

#define IMPORT_CLASS_VERB(import) (*(import)->verb == '~' ? (import)->verb + 1 : (import)->verb)

/* ---------- types */

typedef void (*import_class_proc)(char **arguments);

struct import_class_argument
{
	import_argument_type type;
	char const *name;
	void const *definition; // depends on the type: a subdirectory, a file filter, an enum or the options
	char const *description;
};

struct import_class
{
	char const *verb; // a leading '~' hides it from the users
	import_class_proc import;
	import_class_argument const *arguments;
	long argument_count;
	bool standalone; // does not need the game
};

#endif // __IMPORT_CLASS_H__
