/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "cseries/threads.h"
#include "errors/error_geometry_old.h"
#include "game/game.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "shell/shell.h"
#include "tag_files/file_change_watch.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/import_bitmaps.h"
#include "tool/import_class.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/tool.h"

// not above: it includes windows.h, and that has to come after winsock2.h
#include "architect/h2alang/h2alang.h"

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>
#include <shlwapi.h>

/* ---------- constants */

#define THIS_FILE ".\\tool.cpp"

enum
{
	k_command_line_length = 256,
	k_maximum_command_arguments = 16,
	k_import_class_string_length = 512,
	k_progress_string_length = 512,
	k_maximum_import_files = 2048
};

/* ---------- macros */

#define IMPORT_CLASS_PROC(proc) proc

/* ---------- types */

struct import_definition_file_watch_context
{
	void *user_data;
};

/* The import definitions in use, until the end of the block. */
struct import_definitions_scope
{
	import_definitions_scope(import_definition *definitions, short definition_count);
	~import_definitions_scope();

	short old_definition_count;
	import_definition *old_definitions;
};

/* The files that an import would read, compared with those in the import info of the tag. */
struct import_file_comparison
{
	tag_import_info const *import_info;
	long file_index;
	bool changed;
};

/* ---------- prototypes */

/* the commands of files without a header */
void structure_new_from_ass(wchar_t **arguments);
void structure_new_verbose_from_ass(wchar_t **arguments);
void structure_plane_debug_generate(wchar_t **arguments);
void structure_plane_debug(wchar_t **arguments);
void generate_lightmaps_debug(wchar_t **arguments);
void generate_light_probes(wchar_t **arguments);
void analyze_structure_argv(wchar_t **arguments);
void new_strings(wchar_t **arguments);
void rebuild_structure_audibility_argv(wchar_t **arguments);
void build_cache_file_for_scenario(wchar_t **arguments);
void dump_tiff_to_header(wchar_t **arguments);
void convert_tiled_tiff(wchar_t **arguments);
void scenario_analyze(wchar_t **arguments);
void monitor_structures(wchar_t **arguments);

static import_class const *get_import_class_by_verb(wchar_t const *verb);
static void print_import_class_usage(import_class const *import);
static short get_command_line(wchar_t ***arguments);
static import_definition *get_import_definition(short index);
static import_definition *get_import_definition_from_file_reference(s_file_reference const *file);
bool qsort_import_file_references(void const *element0, void const *element1, void const *user_data);
static void import_file_changed(import_definition_file_watch_context *context, long action, s_file_reference const *file);
static void tool_progress_new(wchar_t const *description, void *user_data);
static void tool_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data);
static void tool_progress_done(wchar_t const *description, void *user_data);
static bool compare_import_file(s_file_reference *file, void *user_data);
static void progress_quest(wchar_t **arguments);
void print_version(wchar_t **arguments);

/* ---------- globals */

extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface; // tag_vertex_buffers.cpp

wchar_t command_line[k_command_line_length];
wchar_t *command_argv[k_maximum_command_arguments];

static struct
{
	bool currently_valid;
	bool persistent;
} tool_progress_globals;

static bool data_change_watch_active;
static short global_import_definition_count;
static import_definition *global_import_definitions;
static unsigned long tool_progress_spinner;

#include "tool/import_classes.h"

/* ---------- code */

/* While the data directory is watched, a tag is only imported again if this program did not import it from the same files. */

/* functions of their own, because a function with __try cannot have objects that need a destructor */

static void print_fatal_error(void)
{
	wprintf(c_string_resource(3238).c_str());
}

static void print_press_any_key(void)
{
	wprintf(c_string_resource(3237).c_str());
}

static void print_prompt(void)
{
	wprintf(c_string_resource(3236).c_str());
}

static void print_usage(wchar_t const *program_name)
{
	wprintf(c_string_resource(3235).c_str(), c_string_converter(program_name).get_wide());
}

int wmain(int argc, wchar_t **argv)
{
	import_class const *import;
	char dummyBuff[2];

	setvbuf(stdout, dummyBuff, _IONBF, sizeof(dummyBuff));
	setvbuf(stderr, dummyBuff, _IONBF, sizeof(dummyBuff));

	char argv_char[MAX_PATH];

	if (!WideCharToMultiByte(CP_UTF8, 0, argv[0], -1, argv_char, sizeof(argv_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 130, false);
	}

	if (shell_initialize(argv_char))
	{
		short remaining_commands = 1;

		while (remaining_commands-- > 0)
		{
			if (argc >= 2 && (import = get_import_class_by_verb(argv[1])) != NULL)
			{
				if (argc == import->argument_count + 2)
				{
					geometry_vertex_buffer_interface const *vertex_buffer_interface = geometry_vertex_buffer_interface_get();

					console_initialize();
					terminal_output_to_console(true);
					tool_progress_initialize();
					error_geometry_initialize();
					if (!import->standalone)
					{
						game_initialize();
						geometry_vertex_buffer_interface_set(&tag_vertex_buffer_interface);
						console_execute_initial_commands();
					}

					__try
					{
						import->import(argv + 2);
					}
					__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW)
					{
						print_fatal_error();
						goto done;
					}
					remaining_commands = 0;

					if (!import->standalone)
					{
						geometry_vertex_buffer_interface_set(vertex_buffer_interface);
						game_dispose();
					}
					tool_progress_dispose();
					error_geometry_dispose();
					console_dispose();
				}
				else
				{
					print_usage(argv[0]);
					print_import_class_usage(import);
				}
			}
			else
			{
				short class_index;

				print_usage(argv[0]);
				for (class_index = 0; class_index < NUMBEROF(import_classes); class_index++)
				{
					print_import_class_usage(import_classes[class_index]);
				}
			}

			if (remaining_commands > 1)
			{
				print_prompt();
				argc = get_command_line(&argv);
			}
		}

		if (is_debugger_present())
		{
			char tempstring[256];

			print_press_any_key();
			gets_s(tempstring, sizeof(tempstring));
		}

		shell_dispose();
	}

done:
	return 0;
}

long string_list_find(char const *string, long string_count, char const *string_list[])
{
	long string_index;

	for (string_index = 0; string_index < string_count; string_index++)
	{
		if (csstricmp(string, string_list[string_index]) == 0)
		{
			return string_index;
		}
	}

	return NONE;
}

bool tool_can_save_tag(long tag_index, bool silent)
{
	bool result = false;

	if (tag_index != NONE)
	{
		if (!tag_read_only(tag_index))
		{
			result = true;
		}
		else if (!silent)
		{
			wchar_t tag_path[MAX_PATH] = L"";
			wchar_t tag_name[MAX_PATH] = L"";

			csnzprintf(tag_name, NUMBEROF(tag_name), L"\\tags\\%S.%S", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
			architect_find_file(tag_name, tag_path);
			error(_error_silent, c_string_resource(3239).c_str(), c_string_converter(tag_path).get_wide());
		}
	}

	return result;
}

void tool_tag_block_resize_internal(tag_block *block, long element_count, char const *element_count_string, char const *file, long line)
{
	match_assert(THIS_FILE, 299, block);
	match_assert(THIS_FILE, 300, block->definition);
	match_assert(THIS_FILE, 301, element_count >= 0);

	if (element_count > block->definition->maximum_element_count)
	{
		error(_error_log, c_string_resource(3241).c_str(), c_string_converter(block->definition->name).get_wide(), c_string_converter(element_count_string).get_wide(), element_count, c_string_converter(block->definition->maximum_element_count_string).get_wide(), block->definition->maximum_element_count, c_string_converter(file).get_wide(), line);
		match_halt(THIS_FILE, 309);
	}
	else
	{
		if (tag_block_resize(block, element_count))
		{
			return;
		}

		error(_error_log, c_string_resource(3242).c_str(), c_string_converter(block->definition->name).get_wide(), c_string_converter(element_count_string).get_wide(), element_count, c_string_converter(file).get_wide(), line);
		match_halt(THIS_FILE, 320);
	}
}

long tool_tag_block_add_element_internal(tag_block *block, char const *file, long line)
{
	long new_element_index = NONE;

	match_assert(THIS_FILE, 334, block);
	match_assert(THIS_FILE, 335, block->definition);

	if (block->count + 1 > block->definition->maximum_element_count)
	{
		error(_error_log, c_string_resource(3243).c_str(), c_string_converter(block->definition->name).get_wide(), c_string_converter(block->definition->maximum_element_count_string).get_wide(), block->definition->maximum_element_count, c_string_converter(file).get_wide(), line);
		match_halt(THIS_FILE, 342);
	}
	else
	{
		new_element_index = tag_block_add_element(block);
		if (new_element_index == NONE)
		{
			error(_error_log, c_string_resource(3244).c_str(), c_string_converter(block->definition->name).get_wide(), c_string_converter(file).get_wide(), line);
			match_halt(THIS_FILE, 353);
		}
	}

	match_assert(THIS_FILE, 358, new_element_index != NONE);

	return new_element_index;
}

void tool_duplicate_recursive_tag_block_elements_internal(tag_block const *source_block, tag_block *destination_block, char const *file, long line)
{
	match_assert(THIS_FILE, 370, source_block);
	match_assert(THIS_FILE, 371, destination_block);
	match_assert(THIS_FILE, 372, source_block->definition);
	match_assert(THIS_FILE, 373, source_block->definition == destination_block->definition);

	if (duplicate_recursive_tag_block_elements(source_block, destination_block))
	{
		return;
	}

	error(_error_log, c_string_resource(3245).c_str(), c_string_converter(source_block->definition->name).get_wide(), c_string_converter(file).get_wide(), line);
	match_halt(THIS_FILE, 384);
}

void tool_tag_data_resize_internal(tag_data *data, unsigned long size, char const *size_string, char const *file, long line)
{
	match_assert(THIS_FILE, 397, data);
	match_assert(THIS_FILE, 398, data->definition);
	match_assert(THIS_FILE, 399, size >= 0);

	if (size > data->definition->maximum_size)
	{
		error(_error_log, c_string_resource(3241).c_str(), c_string_converter(data->definition->name).get_wide(), c_string_converter(size_string).get_wide(), size, c_string_converter(data->definition->maximum_size_string).get_wide(), data->definition->maximum_size, c_string_converter(file).get_wide(), line);
		match_halt(THIS_FILE, 407);
	}
	else
	{
		if (tag_data_resize(data, size))
		{
			return;
		}

		error(_error_log, c_string_resource(3242).c_str(), c_string_converter(data->definition->name).get_wide(), c_string_converter(size_string).get_wide(), size, c_string_converter(file).get_wide(), line);
		match_halt(THIS_FILE, 418);
	}
}

bool tool_build_paths(wchar_t const *source_name, char const *data_directory_name, s_file_reference *directory, wchar_t *tag_directory_name, wchar_t *tag_name)
{
	bool success = true;

	if (directory)
	{
		wchar_t data_path[k_maximum_filename_length];
		wchar_t base_path[MAX_PATH];
		wchar_t const *data_directory;

		architect_set_override_directory(source_name);
		data_directory = NULL;

		if (PathIsRelativeW(source_name))
		{
			wchar_t cwd[MAX_PATH] = L"";

			if (_wgetcwd(cwd, NUMBEROF(cwd)))
			{
				data_directory = wcsstr(cwd, L"\\data\\");
			}

			if (data_directory)
			{
				/* an original bug: the length of the wrong path */
				long length = wcslen(source_name) - wcslen(data_directory);

				wcsncpy_s(base_path, NUMBEROF(base_path), cwd, length);
				architect_set_override_directory(base_path);
				architect_set_root_directory(base_path);
			}
			else
			{
				architect_set_override_directory(cwd);
				architect_set_root_directory(cwd);
			}

			if (!wcsstr(source_name, L"\\data\\"))
			{
				csnzprintf(data_path, NUMBEROF(data_path), L"%s%s", L"data\\", source_name);
			}
			else
			{
				csnzprintf(data_path, NUMBEROF(data_path), L"%s", source_name);
			}
		}
		else
		{
			data_directory = wcsstr(source_name, L"\\data\\");
			if (data_directory)
			{
				long length = wcslen(source_name) - wcslen(data_directory);

				wcsncpy_s(base_path, NUMBEROF(base_path), source_name, length);
				architect_set_root_directory(base_path);
			}
			csnzprintf(data_path, NUMBEROF(data_path), L"%s", source_name);
		}

		if (data_directory_name)
		{
			csnzappendf(data_path, NUMBEROF(data_path), L"%s%s", L"\\", c_string_converter(data_directory_name).get_wide());
		}

		while (wcschr(data_path, L'/'))
		{
			*wcschr(data_path, L'/') = L'\\';
		}
		_wcslwr_s(data_path, NUMBEROF(data_path));

		char data_path_char[k_maximum_filename_length];

		if (!WideCharToMultiByte(CP_UTF8, 0, data_path, -1, data_path_char, sizeof(data_path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 499, false);
		}

		file_reference_create_from_path(directory, data_path_char, true);
	}

	if (tag_directory_name)
	{
		if (PathIsRelativeW(source_name))
		{
			csstrnzcpy(tag_directory_name, source_name, k_maximum_filename_length);
		}
		else if (wcsstr(source_name, L"\\data\\"))
		{
			csstrnzcpy(tag_directory_name, wcsstr(source_name, L"\\data\\") + 6, k_maximum_filename_length);
		}
		else if (wcsstr(source_name, L"\\tags\\"))
		{
			csstrnzcpy(tag_directory_name, wcsstr(source_name, L"\\tags\\") + 6, k_maximum_filename_length);
		}
		else
		{
			error(_error_log, c_string_resource(5201).c_str());
			tag_directory_name[0] = L'\0';
			success = false;
		}

		while (wcschr(tag_directory_name, L'/'))
		{
			*wcschr(tag_directory_name, L'/') = L'\\';
		}
		_wcslwr_s(tag_directory_name, k_maximum_filename_length);
	}

	if (tag_name)
	{
		csnzprintf(tag_name, k_maximum_filename_length, L"%s%s%s", tag_directory_name, "\\", wcsrchr(tag_directory_name, L'\\') ? wcsrchr(tag_directory_name, L'\\') + 1 : tag_directory_name);
	}

	return success && (directory ? file_exists(directory) : true);
}

static import_class const *get_import_class_by_verb(wchar_t const *verb)
{
	import_class const *result = NULL;
	short class_index;
	wchar_t temp_string[k_import_class_string_length];
	wchar_t *character;

	csstrnzcpy(temp_string, verb, NUMBEROF(temp_string));
	_wcslwr_s(temp_string, NUMBEROF(temp_string));

	character = temp_string;
	while ((character = wcschr(character, L'-')) != NULL)
	{
		*character = L' ';
		character++;
	}

	for (class_index = 0; class_index < NUMBEROF(import_classes); class_index++)
	{
		wchar_t const *class_verb = import_class_get_verb(import_classes[class_index]);

		if (class_verb && !wcscmp(class_verb, temp_string))
		{
			result = import_classes[class_index];
			break;
		}
	}

	return result;
}

static void print_import_class_usage(import_class const *import)
{
	wchar_t const *verb = import_class_get_verb(import);

	if (verb)
	{
		wchar_t temp_string[k_import_class_string_length];
		wchar_t *character;
		long argument_index;

		csstrnzcpy(temp_string, verb, NUMBEROF(temp_string));
		character = temp_string;
		while ((character = wcschr(character, L' ')) != NULL)
		{
			*character = L'-';
			character++;
		}
		wprintf(c_string_resource(2858).c_str(), c_string_converter(temp_string).get_wide());

		for (argument_index = 0; argument_index < import->argument_count; argument_index++)
		{
			wchar_t *argument_character;

			csstrnzcpy(temp_string, import->arguments[argument_index].name, NUMBEROF(temp_string));
			argument_character = temp_string;
			while ((argument_character = wcschr(argument_character, L' ')) != NULL)
			{
				*argument_character = L'-';
				argument_character++;
			}
			wprintf(c_string_resource(3246).c_str(), c_string_converter(temp_string).get_wide());
		}

		wprintf(c_string_resource(2870).c_str());
	}
}

/* nothing in tool calls this; the name is made up */
import_definition *get_import_definition_from_definitions(import_definition *definitions, short definition_count, s_file_reference const *file)
{
	import_definitions_scope scope(definitions, definition_count);

	return get_import_definition_from_file_reference(file);
}

import_definitions_scope::import_definitions_scope(import_definition *definitions, short definition_count)
{
	old_definition_count = global_import_definition_count;
	old_definitions = global_import_definitions;
	global_import_definitions = definitions;
	global_import_definition_count = definition_count;
}

import_definitions_scope::~import_definitions_scope()
{
	global_import_definitions = old_definitions;
	global_import_definition_count = old_definition_count;
}

static import_definition *get_import_definition_from_file_reference(s_file_reference const *file)
{
	import_definition *result = NULL;
	short index;
	char filename[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_extension_bit), filename);
	csstrnlwr(filename, sizeof(filename));

	for (index = 0; index < global_import_definition_count; index++)
	{
		import_definition *definition = get_import_definition(index);

		if (!strlen(definition->name) || !strcmp(definition->name, filename))
		{
			result = definition;
			break;
		}
	}

	return result;
}

static import_definition *get_import_definition(short index)
{
	match_assert(THIS_FILE, 640, index>=0 && index<global_import_definition_count);

	return &global_import_definitions[index];
}

bool use_import_definitions(import_definition *definitions, short definition_count, s_file_reference const *directory, void *user_data, bool only_last_file)
{
	import_definitions_scope scope(definitions, definition_count);
	bool success = true;
	s_file_reference *files = (s_file_reference *)match_malloc(THIS_FILE, 723, k_maximum_import_files * sizeof(s_file_reference));

	if (files)
	{
		short file_count = (short)find_files(0, directory, k_maximum_import_files, files);
		short index;

		qsort_elements(files, file_count, sizeof(s_file_reference), qsort_import_file_references, NULL);

		if (only_last_file && file_count > 0)
		{
			long last_file_index = 0;

			for (index = 1; index < file_count; index++)
			{
				s_file_reference *file = &files[index];
				import_definition *definition = get_import_definition_from_file_reference(file);

				if (definition)
				{
					last_file_index = index;
				}
			}
			files[0] = files[last_file_index];
			file_count = 1;
		}

		for (index = 0; index < file_count; index++)
		{
			s_file_reference *file = &files[index];
			import_definition *definition = get_import_definition_from_file_reference(file);

			if (definition)
			{
				char filename[k_maximum_filename_length];

				file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename);
				wprintf(c_string_resource(3247).c_str(), c_string_converter(filename).get_wide());

				if (definition->import_file(file, user_data))
				{
				}
				else
				{
					success = false;
					break;
				}
			}
		}

		for (index = 0; index < global_import_definition_count; index++)
		{
			import_definition *definition = get_import_definition(index);

			if (definition->import_done)
			{
				definition->import_done(user_data);
			}
		}

		match_free(THIS_FILE, 789, files);
	}
	else
	{
		error(_error_silent, c_string_resource(3248).c_str());
	}

	return success;
}

bool qsort_import_file_references(void const *element0, void const *element1, void const *user_data)
{
	s_file_reference const *file0 = (s_file_reference const *)element0;
	s_file_reference const *file1 = (s_file_reference const *)element1;
	import_definition *definition0 = get_import_definition_from_file_reference(file0);
	import_definition *definition1 = get_import_definition_from_file_reference(file1);

	if (!definition1)
	{
		return false;
	}
	else if (!definition0)
	{
		return true;
	}
	else if (definition0 != definition1)
	{
		return definition0 > definition1;
	}
	else
	{
		char name1[k_maximum_filename_length];
		char name2[k_maximum_filename_length];

		file_reference_get_name(file0, FLAG(_name_filename_bit), name1);
		file_reference_get_name(file1, FLAG(_name_filename_bit), name2);

		return strcmp(name1, name2) > 0;
	}

	return false;
}

void data_change_watch_with_import_definitions(import_definition *definitions, short definition_count, s_file_reference const *directory, void *user_data)
{
	c_file_change_monitor *monitor;

	file_change_monitor_initialize();

	monitor = file_change_monitor_new(directory, true);
	data_change_watch_active = true;
	if (monitor != (c_file_change_monitor *)NONE)
	{
		import_definition_file_watch_context context;
		bool key_hit;

		context.user_data = user_data;
		key_hit = false;

		wprintf(c_string_resource(3250).c_str());
		wprintf(c_string_resource(3251).c_str());

		while (!key_hit)
		{
			import_definitions_scope scope(definitions, definition_count);

			file_change_monitor_update(monitor, (file_change_callback)import_file_changed, &context, true, &key_hit);
		}

		for (short index = 0; index < global_import_definition_count; index++)
		{
			import_definition *definition = get_import_definition(index);

			if (definition->import_done)
			{
				definition->import_done(user_data);
			}
		}

		file_change_monitor_delete(monitor);
	}

	data_change_watch_active = false;
	file_change_monitor_dispose();
}

/* what this did in 2004 (the import and the sync of the tag file) is gone */
static void import_file_changed(import_definition_file_watch_context *context, long action, s_file_reference const *file)
{
	import_definition *definition = get_import_definition_from_file_reference(file);

	if (definition)
	{
		s_file_reference temp_file;

		file_reference_copy(&temp_file, file);
	}
}

static short get_command_line(wchar_t ***arguments)
{
	short argument_count = 0;
	wchar_t const *blanks = L" \n";
	wchar_t const *quotes = L"\"\n";
	wchar_t const *separators = blanks;
	wchar_t *argument;
	wchar_t *next;

	fgetws(command_line, k_command_line_length, stdin);
	command_line[k_command_line_length - 1] = L'\0';

	if (wcsncmp(command_line, L"tool ", 5))
	{
		csmemmove(&command_line[5], command_line, k_command_line_length - 5);
		csstrnzcpy(command_line, L"tool", NUMBEROF(command_line));
		command_line[4] = L' ';
	}

	*arguments = command_argv;
	argument = command_line;
	next = NULL;
	while ((argument = wcstok_s(argument, separators, &next)) != NULL && argument_count < k_maximum_command_arguments)
	{
		if (separators == quotes)
		{
			separators = blanks;
		}
		else if (!wcsncmp(argument, quotes, 1))
		{
			separators = quotes;
		}

		(*arguments)[argument_count] = argument;
		argument_count++;
		argument += wcslen(argument) + 1;
	}

	return argument_count;
}

void tool_progress_initialize(void)
{
	progress_callbacks callbacks;

	csmemset(&callbacks, 0, sizeof(callbacks));
	callbacks.new_proc = tool_progress_new;
	callbacks.update_proc = tool_progress_update;
	callbacks.done_proc = tool_progress_done;
	progress_set_default_callbacks(&callbacks);

	tool_progress_globals.currently_valid = false;
	tool_progress_set_persistent(false);
}

void tool_progress_dispose(void)
{
	tool_progress_globals.currently_valid = false;
	progress_set_default_callbacks(NULL);
}

void tool_progress_set_persistent(bool persistent)
{
	tool_progress_globals.persistent = persistent;
}

static void tool_progress_new(wchar_t const *description, void *user_data)
{
	wchar_t tempstring[k_progress_string_length];

	csnzprintf(tempstring, NUMBEROF(tempstring), L"%s...", c_string_converter(description).get_wide());
	wprintf(c_string_resource(3252).c_str(), tempstring);
	tool_progress_globals.currently_valid = true;
}

static void tool_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data)
{
	wchar_t tempstring[k_progress_string_length];
	wchar_t g_progress_spinner_table[] = { L'|', L'/', L'-', L'\\' };

	tool_progress_spinner++;
	tool_progress_spinner %= NUMBEROF(g_progress_spinner_table);
	csnzprintf(tempstring, NUMBEROF(tempstring), L"%s... %.3f%% %c", c_string_converter(description).get_wide(), progress, g_progress_spinner_table[tool_progress_spinner]);
	if (optional_description)
	{
		csnzappendf(tempstring, NUMBEROF(tempstring), L" (%s)", c_string_converter(optional_description).get_wide());
	}
	tempstring[79] = L'\0';
	wprintf(c_string_resource(3252).c_str(), tempstring);
}

static void tool_progress_done(wchar_t const *description, void *user_data)
{
	match_assert(THIS_FILE, 1018, tool_progress_globals.currently_valid);

	if (tool_progress_globals.persistent)
	{
		wchar_t tempstring[k_progress_string_length];

		csnzprintf(tempstring, NUMBEROF(tempstring), L"%s... done", c_string_converter(description).get_wide());
		wprintf(c_string_resource(3253).c_str(), tempstring);
	}
	else
	{
		wprintf(c_string_resource(3252).c_str(), L"");
	}

	tool_progress_globals.currently_valid = false;
}

void print_version(wchar_t **arguments)
{
	main_print_version();
}

bool tool_import_files_needed(tag_block const *import_info_block, import_definition const *definitions, short definition_count, s_file_reference const *directory)
{
	bool result = true;

	/* the original tests a constant here too */
	if (data_change_watch_active && true && import_info_block->count != 0)
	{
		tag_import_info const *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		char current_user_name[TAG_IMPORT_STRING_LENGTH];

		system_get_user_name(current_user_name, sizeof(current_user_name));
		if (!strcmp(import_info->version, shell_get_version()) && !strcmp(import_info->culprit, current_user_name))
		{
			import_file_comparison info_check_progress;

			info_check_progress.import_info = import_info;
			info_check_progress.file_index = 0;
			info_check_progress.changed = false;

			array_template<import_definition> fake_import_definitions;

			fake_import_definitions.resize(definition_count);
			for (long definition_index = 0; definition_index < definition_count; definition_index++)
			{
				import_definition &definition = fake_import_definitions.element(definition_index);

				import_definition const *source_definition = &definitions[definition_index];

				definition.name = source_definition->name;
				definition.import_file = compare_import_file;
			}
			if (use_import_definitions(fake_import_definitions.get_elements(), (short)fake_import_definitions.size(), directory, &info_check_progress, false) &&
				info_check_progress.file_index == import_info->files.count && !info_check_progress.changed)
			{
				result = false;
			}
		}
	}

	return result;
}

static bool compare_import_file(s_file_reference *file, void *user_data)
{
	bool result = false;
	import_file_comparison *comparison = (import_file_comparison *)user_data;
	tag_import_info const *import_info = comparison->import_info;

	if (!comparison->changed && PIN(comparison->file_index, 0, import_info->files.count - 1) == comparison->file_index)
	{
		tag_import_file const *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, comparison->file_index, tag_import_file);
		char path[k_maximum_filename_length];
		s_file_last_modification_date date;
		unsigned long file_size;

		file_reference_get_path(file, path);
		result = file_get_last_modification_date(file, &date);
		file_size = 0;
		result = result && file_get_size(file, &file_size);

		if (file_size == import_file->size && file_compare_last_modification_dates(&date, &import_file->file_date) == 0 && !strcmp(path, import_file->path))
		{
			comparison->file_index++;
		}
		else
		{
			comparison->changed = true;
		}
	}
	else
	{
		comparison->changed = true;
	}

	return result;
}

bool tool_import_file_needed(tag_block const *import_info_block, s_file_reference const *file)
{
	bool result = true;

	/* the original tests a constant here too */
	if (data_change_watch_active && true && import_info_block->count != 0)
	{
		tag_import_info const *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		char current_user_name[TAG_IMPORT_STRING_LENGTH];

		system_get_user_name(current_user_name, sizeof(current_user_name));
		if (!strcmp(import_info->version, shell_get_version()) && !strcmp(import_info->culprit, current_user_name))
		{
			import_file_comparison info_check_progress;
			s_file_reference data_file_copy;

			info_check_progress.import_info = import_info;
			info_check_progress.file_index = 0;
			info_check_progress.changed = false;
			file_reference_copy(&data_file_copy, file);
			if (compare_import_file(&data_file_copy, &info_check_progress) && info_check_progress.file_index == import_info->files.count && !info_check_progress.changed)
			{
				result = false;
			}
		}
	}

	return result;
}

static void progress_quest(wchar_t **arguments)
{
	progress_new(L"progress quest");
	for (long index = 0; index < 10000; index++)
	{
		c_static_string<100> description;

		description.print("spew... %*s", index % 10, "splat");
		progress_update_with_description(index, 10000, c_string_converter(description.get_string()).get_wide());
		sleep(1);
	}
	progress_done();
}
