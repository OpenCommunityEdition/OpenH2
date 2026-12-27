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

/* ---------- types */

typedef void (*import_class_proc)(wchar_t **arguments);

struct import_class_argument
{
	import_argument_type type;
	wchar_t const *name;
	void const *definition; // depends on the type: a subdirectory, a file filter, an enum or the options
	char const *description;
};

struct import_class
{
	wchar_t const *verb; // a leading '~' hides it from the users
	import_class_proc import;
	import_class_argument const *arguments;
	long argument_count;
	bool standalone; // does not need the game
};

/* ---------- inline code */

inline wchar_t const *import_class_get_verb(import_class const *import)
{
	wchar_t const *verb = import->verb;

	if (*verb == L'~')
	{
		verb++;
	}

	return verb;
}

#endif // __IMPORT_CLASS_H__
