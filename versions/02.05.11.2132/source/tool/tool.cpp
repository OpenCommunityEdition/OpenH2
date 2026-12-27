/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "cache/cache_file_builder.h"
#include "tool/animations/import_animations.h"
#include "tool/geometry/import_collision_model.h"
#include "tool/geometry/import_physics.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/import_structure.h"
#include "tool/geometry/structure_geometry/analyze_structure.h"
#include "tool/sounds/import_sound_commands.h"
#include "tool/sounds/import_sounds.h"
#include "tool/synchronize_environment_objects.h"
#include "tool/tool.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/file_change_watch.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "errors/error_geometry_old.h"
#include "game/game.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/main.h"
#include "shell/shell.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files_xbox.h"
#include "tool/dump_tag_table.h"
#include "tool/fix_tag_group.h"
#include "tool/generate_vector_palette.h"
#include "tool/import_bitmaps.h"
#include "tool/import_camera_tracks.h"
#include "tool/import_class.h"
#include "tool/import_damage_table.h"
#include "tool/import_text.h"
#include "tool/import_vertex_shaders.h"
#include "tool/import_windows_font.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/object_dump_analyzer.h"
#include "tool/reprocess_tag.h"
#include "tool/xsync.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "tool.cpp"

enum
{
	k_command_line_length = 256,
	k_maximum_command_arguments = 16,
	k_import_class_string_length = 512,
	k_progress_string_length = 512,
	k_maximum_import_files = 500
};

/* ---------- macros */

#define IMPORT_CLASS_PROC(proc) proc

/* ---------- types */

struct import_definition_file_watch_context
{
	void *user_data;
};

struct import_file_index_builder
{
	file_reference *files;
	long file_count;
	long file_index;
};

/* ---------- prototypes */

static void print_version(char **arguments);

/* ---------- globals */

char command_line[k_command_line_length];
char *command_argv[k_maximum_command_arguments];

static struct
{
	bool currently_valid;
	bool persistent;
} tool_progress_globals;

static import_definition *global_import_definitions;
static short global_import_definition_count;

#include "tool/import_classes.h"

/* ---------- code */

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
			tag_group *group = tag_group_get(tag_get_group_tag(tag_index));

			error(_error_silent, "the %s tag '%s' must be checked out from source safe before it can be modified.", group->name, tag_get_name(tag_index));
		}
	}

	return result;
}

void tool_tag_block_resize_internal(tag_block *block, long element_count, char const *element_count_string, char const *file, long line)
{
	match_assert(THIS_FILE, 194, block);
	match_assert(THIS_FILE, 195, block->definition);
	match_assert(THIS_FILE, 196, element_count >= 0);

	if (element_count > block->definition->maximum_element_count)
	{
		error(_error_immediate, "### FATAL ERROR tool overflowed %s (%s==%d > %s==%d at %s #%d)", block->definition->name, element_count_string, element_count, block->definition->maximum_element_count_string, block->definition->maximum_element_count, file, line);
	}
	else if (!tag_block_resize(block, element_count))
	{
		error(_error_immediate, "### FATAL ERROR tool can't resize %s, out of memory? (%s==%d at %s #%d)", block->definition->name, element_count_string, element_count, file, line);
	}
}

long tool_tag_block_add_element_internal(tag_block *block, char const *file, long line)
{
	long new_element_index = NONE;

	match_assert(THIS_FILE, 225, block);
	match_assert(THIS_FILE, 226, block->definition);

	if (block->count + 1 > block->definition->maximum_element_count)
	{
		error(_error_immediate, "### FATAL ERROR tool overflowed %s (%s==%d at %s #%d)", block->definition->name, block->definition->maximum_element_count_string, block->definition->maximum_element_count, file, line);
	}
	else
	{
		new_element_index = tag_block_add_element(block);
		if (new_element_index == NONE)
		{
			error(_error_immediate, "### FATAL ERROR tool can't add element to %s, out of memory? (%s #%d)", block->definition->name, file, line);
		}
	}

	match_assert(THIS_FILE, 245, new_element_index != NONE);

	return new_element_index;
}

void tool_duplicate_recursive_tag_block_elements_internal(tag_block const *source_block, tag_block *destination_block, char const *file, long line)
{
	match_assert(THIS_FILE, 257, source_block);
	match_assert(THIS_FILE, 258, destination_block);
	match_assert(THIS_FILE, 259, source_block->definition);
	match_assert(THIS_FILE, 260, source_block->definition == destination_block->definition);

	if (!duplicate_recursive_tag_block_elements(source_block, destination_block))
	{
		error(_error_immediate, "### FATAL ERROR tool can't duplicate %s, out of memory? (%s #%d)", source_block->definition->name, file, line);
	}
}

void tool_tag_data_resize_internal(tag_data *data, unsigned long size, char const *size_string, char const *file, long line)
{
	match_assert(THIS_FILE, 282, data);
	match_assert(THIS_FILE, 283, data->definition);

	if (size > data->definition->maximum_size)
	{
		error(_error_immediate, "### FATAL ERROR tool overflowed %s (%s==%d > %s==%d at %s #%d)", data->definition->name, size_string, size, data->definition->maximum_size_string, data->definition->maximum_size, file, line);
	}
	else if (!tag_data_resize(data, size))
	{
		error(_error_immediate, "### FATAL ERROR tool can't resize %s, out of memory? (%s==%d at %s #%d)", data->definition->name, size_string, size, file, line);
	}
}

bool tool_build_paths(char const *source_name, char const *data_directory_name, file_reference *directory, char *tag_directory_name, char *tag_name)
{
	if (directory)
	{
		char path[k_maximum_filename_length];

		sprintf(path, "%s%s", "data\\", source_name);
		if (data_directory_name)
		{
			sprintf(path + strlen(path), "%s%s", "\\", data_directory_name);
		}

		while (strchr(path, '/'))
		{
			*strchr(path, '/') = '\\';
		}
		csstrlwr(path);

		file_reference_create_from_path(directory, path, true);
	}

	strcpy(tag_directory_name, source_name);
	while (strchr(tag_directory_name, '/'))
	{
		*strchr(tag_directory_name, '/') = '\\';
	}
	csstrlwr(tag_directory_name);

	if (tag_name)
	{
		sprintf(tag_name, "%s%s%s", tag_directory_name, "\\", strrchr(tag_directory_name, '\\') ? strrchr(tag_directory_name, '\\') + 1 : tag_directory_name);
	}

	return directory ? file_exists(directory) : true;
}

static import_class const *get_import_class_by_verb(char *verb)
{
	import_class const *result = NULL;
	char buffer[k_import_class_string_length];
	char *character;
	short class_index;

	strcpy(buffer, verb);
	csstrlwr(buffer);
	for (character = strchr(buffer, '-'); character; character = strchr(character + 1, '-'))
	{
		*character = ' ';
	}

	for (class_index = 0; class_index < NUMBEROF(import_classes); class_index++)
	{
		char const *class_verb = IMPORT_CLASS_VERB(import_classes[class_index]);

		if (class_verb && !strcmp(class_verb, buffer))
		{
			result = import_classes[class_index];
			break;
		}
	}

	return result;
}

static void print_import_class_usage(import_class const *import)
{
	char const *verb = IMPORT_CLASS_VERB(import);

	if (verb)
	{
		char buffer[k_import_class_string_length];
		char *character;
		long argument_index;

		strcpy(buffer, verb);
		for (character = strchr(buffer, ' '); character; character = strchr(character + 1, ' '))
		{
			*character = '-';
		}
		printf("  %s", buffer);

		for (argument_index = 0; argument_index < import->argument_count; argument_index++)
		{
			strcpy(buffer, import->arguments[argument_index].name);
			for (character = strchr(buffer, ' '); character; character = strchr(character + 1, ' '))
			{
				*character = '-';
			}
			printf(" <%s>", buffer);
		}

		printf("\n");
	}
}

static import_definition *get_import_definition(short index)
{
	match_assert(THIS_FILE, 438, index>=0 && index<global_import_definition_count);

	return &global_import_definitions[index];
}

static import_definition *get_import_definition_from_file_reference(file_reference const *file)
{
	import_definition *result = NULL;
	char filename[k_maximum_filename_length];
	short index;

	file_reference_get_name(file, FLAG(_name_extension_bit), filename);
	csstrlwr(filename);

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

import_definition *get_import_definition_from_file_reference(import_definition *definitions, short definition_count, file_reference const *file)
{
	global_import_definitions = definitions;
	global_import_definition_count = definition_count;

	return get_import_definition_from_file_reference(file);
}

static bool qsort_import_file_references(void const *element0, void const *element1, void const *user_data)
{
	file_reference const *file0 = (file_reference const *)element0;
	file_reference const *file1 = (file_reference const *)element1;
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
		char name0[k_maximum_filename_length];
		char name1[k_maximum_filename_length];

		file_reference_get_name(file0, FLAG(_name_filename_bit), name0);
		file_reference_get_name(file1, FLAG(_name_filename_bit), name1);

		return strcmp(name0, name1) > 0;
	}
}

bool use_import_definitions(import_definition *definitions, short definition_count, file_reference const *directory, void *user_data)
{
	bool success = true;
	file_reference *files = (file_reference *)match_malloc(THIS_FILE, 520, k_maximum_import_files * sizeof(file_reference));

	global_import_definitions = definitions;
	global_import_definition_count = definition_count;

	if (files)
	{
		short file_count = (short)find_files(0, directory, k_maximum_import_files, files);
		short index;

		qsort_elements(files, file_count, sizeof(file_reference), qsort_import_file_references, NULL);

		for (index = 0; index < file_count; index++)
		{
			file_reference *file = &files[index];
			import_definition *definition = get_import_definition_from_file_reference(file);

			if (definition)
			{
				char filename[k_maximum_filename_length];

				file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename);
				printf("### %s\n", filename);

				if (!definition->import_file(file, user_data))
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

		match_free(THIS_FILE, 567, files);
	}
	else
	{
		error(_error_silent, "couldn't allocate memory for directory scan.");
	}

	return success;
}

static bool import_file_index_builder_next(void *user_data, file_reference *file, file_last_modification_date *date)
{
	import_file_index_builder *builder = (import_file_index_builder *)user_data;
	bool result = false;

	if (builder->file_index < builder->file_count)
	{
		file_reference_copy(file, &builder->files[builder->file_index]);
		file_get_last_modification_date(&builder->files[builder->file_index], date);
		builder->file_index++;
		result = true;
	}

	return result;
}

static void import_file_changed(import_definition_file_watch_context *context, file_change_type change_type, file_reference const *file)
{
	import_definition *definition = get_import_definition_from_file_reference(file);

	if (definition)
	{
		file_reference changed_file;

		file_reference_copy(&changed_file, file);
		if (definition->import_file(&changed_file, context->user_data))
		{
			file_reference tag_file;

			if (definition->get_tag_file && definition->get_tag_file(&changed_file, &tag_file))
			{
				import_file_index_builder import_builder;
				s_tag_file_index_builder builder;

				import_builder.files = &tag_file;
				import_builder.file_count = 1;
				import_builder.file_index = 0;
				builder.user_data = &import_builder;
				builder.next_proc = import_file_index_builder_next;
				builder.update_existing_files = true;
				tag_files_xbox_synchronize_xbox_with_pc_custom(0, &builder);
			}
			else
			{
				tag_files_xbox_synchronize_xbox_with_pc(0);
			}

			printf("\nPress any key that's enter to quit...\n");
		}
	}
}

void data_change_watch_with_import_definitions(import_definition *definitions, short definition_count, file_reference const *directory, void *user_data)
{
	unsigned long watch;

	file_change_watch_initialize();

	watch = file_change_watch_create(directory);
	if (watch != NONE)
	{
		import_definition_file_watch_context context;
		bool key_hit;
		short index;

		context.user_data = user_data;
		key_hit = false;
		global_import_definitions = definitions;
		global_import_definition_count = definition_count;

		printf("starting data file change watch...\n");
		printf("Press any key that's enter to quit...\n");

		while (!key_hit)
		{
			file_change_watch_do_work(watch, (file_change_callback)import_file_changed, &context, true, &key_hit);
		}

		for (index = 0; index < global_import_definition_count; index++)
		{
			import_definition *definition = get_import_definition(index);

			if (definition->import_done)
			{
				definition->import_done(user_data);
			}
		}

		file_change_watch_delete(watch);
	}

	file_change_watch_dispose();
}

static short get_command_line(char ***arguments)
{
	short argument_count = 0;
	char const *blanks = " \n";
	char const *quotes = "\"\n";
	char const *separators = blanks;
	char *argument;

	fgets(command_line, k_command_line_length + 1, stdin);
	command_line[k_command_line_length] = '\0';

	if (strncmp(command_line, "tool ", 5))
	{
		csmemmove(&command_line[5], command_line, k_command_line_length - 5);
		strcpy(command_line, "tool");
		command_line[4] = ' ';
	}

	*arguments = command_argv;
	argument = strtok(command_line, separators);
	while (argument && argument_count < k_maximum_command_arguments)
	{

		if (separators == quotes)
		{
			separators = blanks;
		}
		else if (!strncmp(argument, quotes, 1))
		{
			separators = quotes;
		}

		(*arguments)[argument_count++] = argument;
		argument += strlen(argument) + 1;
		argument = strtok(argument, separators);
	}

	return argument_count;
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

static void tool_progress_new(char const *description, void *user_data)
{
	char buffer[k_progress_string_length];

	_snprintf(buffer, sizeof(buffer), "%s...", description);
	buffer[sizeof(buffer) - 1] = '\0';
	printf("%-79s\r", buffer);
	tool_progress_globals.currently_valid = true;
}

static void tool_progress_update(char const *description, char const *optional_description, long progress, void *user_data)
{
	char buffer[k_progress_string_length];

	_snprintf(buffer, sizeof(buffer), "%s... %2d%%", description, progress);
	buffer[sizeof(buffer) - 1] = '\0';
	printf("%-79s\r", buffer);
}

static void tool_progress_done(char const *description, void *user_data)
{
	match_assert(THIS_FILE, 809, tool_progress_globals.currently_valid);

	if (tool_progress_globals.persistent)
	{
		char tempstring[k_progress_string_length];

		_snprintf(tempstring, sizeof(tempstring), "%s... done", description);
		tempstring[sizeof(tempstring) - 1] = '\0';
		printf("%-79s\n", tempstring);
	}
	else
	{
		printf("%-79s\r", "");
	}

	tool_progress_globals.currently_valid = false;
}

static void print_version(char **arguments)
{
	main_print_version();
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
	tool_progress_globals.persistent = false;
}

int main(int argc, char **argv)
{
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);

	__try
	{
		if (shell_initialize())
		{
			short remaining_commands = 1;

			while (remaining_commands-- > 0)
			{
				import_class const *import;

				if (argc >= 2 && (import = get_import_class_by_verb(argv[1])) != NULL)
				{
					if (argc == import->argument_count + 2)
					{
						console_initialize();
						terminal_output_to_console(true);
						tool_progress_initialize();
						error_geometry_initialize();
						if (!import->standalone)
						{
							game_initialize();
						}

						import->import(argv + 2);
						remaining_commands = 0;

						if (!import->standalone)
						{
							game_dispose();
						}
						tool_progress_dispose();
						error_geometry_dispose();
						console_dispose();
					}
					else
					{
						printf("usage: %s verb <options..>\n", argv[0]);
						print_import_class_usage(import);
					}
				}
				else
				{
					short class_index;

					printf("usage: %s verb <options..>\n", argv[0]);
					for (class_index = 0; class_index < NUMBEROF(import_classes); class_index++)
					{
						print_import_class_usage(import_classes[class_index]);
					}
				}

				if (remaining_commands > 1)
				{
					printf("\ntool>");
					argc = get_command_line(&argv);
				}
			}

			if (is_debugger_present())
			{
				char buffer[256];

				printf("\npress any key labeled enter ");
				gets(buffer);
			}

			shell_dispose();
		}
	}
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
		printf("fatal error encountered, aborting\n");
	}

	return 0;
}
