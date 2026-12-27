/* ---------- headers */

#include "cseries/cseries.h"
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
#include "tool/sounds/import_sound_commands.h"
#include "tool/sounds/import_sounds.h"
#include "tool/sounds/process_sounds.h"
#include "tool/tool.h"
#include "tool/xsync.h"

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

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
void create_variant(char **arguments);
void import_render_model(char **arguments);
void import_render_model_verbose(char **arguments);
void import_render_model_accurate(char **arguments);
void import_render_model_overwrite(char **arguments);
void import_render_model_prt(char **arguments);
void extract_render_model_data(char **arguments);
void import_decorator_set(char **arguments);
void import_particle_model(char **arguments);
void import_collision_model(char **arguments);
void verify_collision_directory(char **arguments);
void import_physics_model(char **arguments);
void model_animation_reset_compression(char **arguments);
void import_model_animations(char **arguments);
void import_model_animations_uncompressed(char **arguments);
void import_model_animations_verbose(char **arguments);
void import_first_person_model_animations(char **arguments);
void import_first_person_model_animations_uncompressed(char **arguments);
void import_first_person_model_animations_verbose(char **arguments);
void import_model_animations_reset(char **arguments);
void model_animation_status(char **arguments);
void model_animation_count(char **arguments);
void reimport_model_animations(char **arguments);
void import_structure_from_jms(char **arguments);
void import_structure_verbose_from_jms(char **arguments);
void import_structure_compatible_from_jms(char **arguments);
void import_structure(char **arguments);
void import_structure_verbose(char **arguments);
void import_structure_overwrite(char **arguments);
void import_structure_compatible(char **arguments);
void structure_new(char **arguments);
void structure_verbose_new(char **arguments);
void structure_new_from_ass(char **arguments);
void structure_new_verbose_from_ass(char **arguments);
void structure_plane_debug_generate(char **arguments);
void structure_plane_debug(char **arguments);
void generate_lightmaps_debug(char **arguments);
void generate_light_probes(char **arguments);
void generate_lightmaps_slave(char **arguments);
void generate_lightmaps_merge(char **arguments);
void generate_render_model_lightmaps(char **arguments);
void analyze_structure_argv(char **argv);
void tag_file_report(char **arguments);
void verify_tag_load(char **arguments);
void extract_lpc_data_argv(char **argv);
void plate(char **arguments);
void plate_raw(char **arguments);
void build_trace_map(char **arguments);
void build_quadratic_map(char **arguments);
void build_plasma_control_map(char **arguments);
void build_noise_map(char **arguments);
void build_convolution_map(char **arguments);
void build_gradient_map(char **arguments);
void new_strings(char **arguments);
void import_windows_font(char **arguments);
void export_windows_font(char **arguments);
void unicodedata(char **arguments);
void rebuild_structure_audibility_argv(char **argv);
void import_camera_track(char **arguments);
void generate_unit_sphere_dictionary(char **arguments);
void import_vertex_shaders(char **arguments);
void import_damage_table(char **arguments);
void dump_binary(char **arguments);
void export_tag_to_xml(char **argv);
void analyze_tag_file_index(char **arguments);
void dump_tag_file_index(char **arguments);
void build_cache_file_for_scenario(char **arguments);
void build_cache_file_for_scenario_and_sync(char **arguments);
void build_cache_file_for_scenario_and_run(char **arguments);
void build_cache_file_language(char **arguments);
void build_cache_file_language_version(char **arguments);
void fix_tags(char **arguments);
void dump_tag_table(char **arguments);
void object_dump_analyze(char **arguments);
void reprocess_tag_files(char **arguments);
void verify_tag_files(char **arguments);
void strip_single_tag_file(char **arguments);
void dump_tiff_to_header(char **arguments);
void video_from_bitmaps(char **arguments);
void convert_tiled_tiff(char **arguments);
void scenario_analyze(char **arguments);
void bulk_render(char **arguments);
void bulk_physics(char **arguments);
void bulk_collision(char **arguments);
void bulk_import_models(char **arguments);
void bulk_import_scenery(char **arguments);
void bulk_import_crates(char **arguments);
void bulk_import_model_folder(char **arguments);
void bulk_import_scenery_folder(char **arguments);
void bulk_import_crates_folder(char **arguments);
void monitor_models(char **arguments);
void monitor_structures(char **arguments);
void write_xml_data_mine_data(char **arguments);
void data_mine_daemon(char **arguments);
void write_data_mine_data_from_xml(char **argv);
void lightmap_farm(char **arguments);
void lightmap_farm_update_sql(char **arguments);
void import_dialogue(char **arguments);
void import_mission_dialogue(char **arguments);
void dialogue_globals_import(char **arguments);
void fix_model_materials(char **arguments);
void import_levels(char **arguments);
void upload_crash_files(char **arguments);
void minidump_inject_memory_streams(char **arguments);
void create_network_configuration_file(char **arguments);
void create_network_hopper_file(char **arguments);
void create_message_of_the_day_file(char **arguments);
void create_bungienet_user_file(char **argv);
void test_player_configuration_cache(char **arguments);
void create_scenario_patch_file(char **arguments);

static void progress_quest(char **arguments);
static void print_version(char **arguments);

/* ---------- globals */

extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface; // tag_vertex_buffers.cpp

char command_line[k_command_line_length];
char *command_argv[k_maximum_command_arguments];

static struct
{
	bool currently_valid;
	bool persistent;
} tool_progress_globals;

static bool data_change_watch_active;
static short global_import_definition_count;
static import_definition *global_import_definitions;
static long tool_progress_spinner;

#include "tool/import_classes.h"

/* ---------- code */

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
			tag_group *group = tag_group_get(tag_get_group_tag(tag_index));

			error(_error_silent, "the %s tag '%s' must be checked out from source safe before it can be modified.", group->name, tag_get_name(tag_index));
		}
	}

	return result;
}

void tool_tag_block_resize_internal(tag_block *block, long element_count, char const *element_count_string, char const *file, long line)
{
	match_assert(THIS_FILE, 239, block);
	match_assert(THIS_FILE, 240, block->definition);
	match_assert(THIS_FILE, 241, element_count >= 0);

	if (element_count > block->definition->maximum_element_count)
	{
		error(_error_log, "### FATAL ERROR tool overflowed %s (%s==%d > %s==%d at %s #%d)", block->definition->name, element_count_string, element_count, block->definition->maximum_element_count_string, block->definition->maximum_element_count, file, line);
		match_halt(THIS_FILE, 249);
	}
	else if (!tag_block_resize(block, element_count))
	{
		error(_error_log, "### FATAL ERROR tool can't resize %s, out of memory? (%s==%d at %s #%d)", block->definition->name, element_count_string, element_count, file, line);
		match_halt(THIS_FILE, 260);
	}
}

long tool_tag_block_add_element_internal(tag_block *block, char const *file, long line)
{
	long new_element_index = NONE;

	match_assert(THIS_FILE, 274, block);
	match_assert(THIS_FILE, 275, block->definition);

	if (block->count + 1 > block->definition->maximum_element_count)
	{
		error(_error_log, "### FATAL ERROR tool overflowed %s (%s==%d at %s #%d)", block->definition->name, block->definition->maximum_element_count_string, block->definition->maximum_element_count, file, line);
		match_halt(THIS_FILE, 282);
	}
	else
	{
		new_element_index = tag_block_add_element(block);
		if (new_element_index == NONE)
		{
			error(_error_log, "### FATAL ERROR tool can't add element to %s, out of memory? (%s #%d)", block->definition->name, file, line);
			match_halt(THIS_FILE, 293);
		}
	}

	match_assert(THIS_FILE, 298, new_element_index != NONE);

	return new_element_index;
}

void tool_duplicate_recursive_tag_block_elements_internal(tag_block const *source_block, tag_block *destination_block, char const *file, long line)
{
	match_assert(THIS_FILE, 310, source_block);
	match_assert(THIS_FILE, 311, destination_block);
	match_assert(THIS_FILE, 312, source_block->definition);
	match_assert(THIS_FILE, 313, source_block->definition == destination_block->definition);

	if (!duplicate_recursive_tag_block_elements(source_block, destination_block))
	{
		error(_error_log, "### FATAL ERROR tool can't duplicate %s, out of memory? (%s #%d)", source_block->definition->name, file, line);
		match_halt(THIS_FILE, 324);
	}
}

void tool_tag_data_resize_internal(tag_data *data, unsigned long size, char const *size_string, char const *file, long line)
{
	match_assert(THIS_FILE, 337, data);
	match_assert(THIS_FILE, 338, data->definition);

	if (size > data->definition->maximum_size)
	{
		error(_error_log, "### FATAL ERROR tool overflowed %s (%s==%d > %s==%d at %s #%d)", data->definition->name, size_string, size, data->definition->maximum_size_string, data->definition->maximum_size, file, line);
		match_halt(THIS_FILE, 347);
	}
	else if (!tag_data_resize(data, size))
	{
		error(_error_log, "### FATAL ERROR tool can't resize %s, out of memory? (%s==%d at %s #%d)", data->definition->name, size_string, size, file, line);
		match_halt(THIS_FILE, 358);
	}
}

bool tool_build_paths(char const *source_name, char const *data_directory_name, s_file_reference *directory, char *tag_directory_name, char *tag_name)
{
	if (directory)
	{
		char path[k_maximum_filename_length];

		csnzprintf(path, sizeof(path), "%s%s", "data\\", source_name);
		if (data_directory_name)
		{
			csnzappendf(path, sizeof(path), "%s%s", "\\", data_directory_name);
		}

		while (strchr(path, '/'))
		{
			*strchr(path, '/') = '\\';
		}
		csstrnlwr(path, sizeof(path));

		file_reference_create_from_path(directory, path, true);
	}

	if (tag_directory_name)
	{
		csstrnzcpy(tag_directory_name, source_name, k_maximum_filename_length);
		while (strchr(tag_directory_name, '/'))
		{
			*strchr(tag_directory_name, '/') = '\\';
		}
		csstrnlwr(tag_directory_name, k_maximum_filename_length);
	}

	if (tag_name)
	{
		csnzprintf(tag_name, k_maximum_filename_length, "%s%s%s", tag_directory_name, "\\", strrchr(tag_directory_name, '\\') ? strrchr(tag_directory_name, '\\') + 1 : tag_directory_name);
	}

	return directory ? file_exists(directory) : true;
}

static import_class const *get_import_class_by_verb(char *verb)
{
	import_class const *result = NULL;
	char buffer[k_import_class_string_length];
	char *character;
	short class_index;

	csstrnzcpy(buffer, verb, sizeof(buffer));
	csstrnlwr(buffer, sizeof(buffer));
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
	char const *verb = import->verb;

	if (*verb == '~')
	{
		verb++;
	}

	if (verb)
	{
		char buffer[k_import_class_string_length];
		char *character;
		long argument_index;

		csstrnzcpy(buffer, verb, sizeof(buffer));
		for (character = strchr(buffer, ' '); character; character = strchr(character + 1, ' '))
		{
			*character = '-';
		}
		printf("  %s", buffer);

		for (argument_index = 0; argument_index < import->argument_count; argument_index++)
		{
			csstrnzcpy(buffer, import->arguments[argument_index].name, sizeof(buffer));
			for (character = strchr(buffer, ' '); character; character = strchr(character + 1, ' '))
			{
				*character = '-';
			}
			printf(" <%s>", buffer);
		}

		printf("\n");
	}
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

static import_definition *get_import_definition(short index)
{
	match_assert(THIS_FILE, 500, index>=0 && index<global_import_definition_count);

	return &global_import_definitions[index];
}

static import_definition *get_import_definition_from_file_reference(s_file_reference const *file)
{
	import_definition *result = NULL;
	char filename[k_maximum_filename_length];
	short index;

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
		char name0[k_maximum_filename_length];
		char name1[k_maximum_filename_length];

		file_reference_get_name(file0, FLAG(_name_filename_bit), name0);
		file_reference_get_name(file1, FLAG(_name_filename_bit), name1);

		return strcmp(name0, name1) > 0;
	}
}

bool use_import_definitions(import_definition *definitions, short definition_count, s_file_reference const *directory, void *user_data, bool only_last_file)
{
	import_definitions_scope scope(definitions, definition_count);
	bool success = true;
	s_file_reference *files = (s_file_reference *)match_malloc(THIS_FILE, 583, k_maximum_import_files * sizeof(s_file_reference));

	if (files)
	{
		short file_count = (short)find_files(0, directory, k_maximum_import_files, files);
		short index;

		qsort_elements(files, file_count, sizeof(s_file_reference), qsort_import_file_references, NULL);

		if (only_last_file && file_count > 0)
		{
			long last_file_index = 0;

			for (short file_index = 1; file_index < file_count; file_index++)
			{
				if (get_import_definition_from_file_reference(&files[file_index]))
				{
					last_file_index = file_index;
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

		match_free(THIS_FILE, 649, files);
	}
	else
	{
		error(_error_silent, "couldn't allocate memory for directory scan.");
	}

	return success;
}

static void import_file_changed(import_definition_file_watch_context *context, long action, s_file_reference const *file)
{
	import_definition *definition = get_import_definition_from_file_reference(file);

	if (definition)
	{
		s_file_reference changed_file;

		file_reference_copy(&changed_file, file);
		if (definition->import_file(&changed_file, context->user_data))
		{
			s_file_reference tag_file;

			tool_progress_globals.persistent = false;
			if (definition->get_tag_file && definition->get_tag_file(&changed_file, &tag_file))
			{
				sync_files(&tag_file, 1, false, FLAG(_tag_files_sync_import_bit));
			}
			else
			{
				tag_files_sync(FLAG(_tag_files_sync_import_bit));
			}

			printf("\nPress any key that's enter to quit...\n");
		}
	}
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
		short index;

		context.user_data = user_data;
		key_hit = false;

		printf("starting data file change watch...\n");
		printf("Press any key that's enter to quit...\n");

		while (!key_hit)
		{
			import_definitions_scope scope(definitions, definition_count);

			file_change_monitor_update(monitor, (file_change_callback)import_file_changed, &context, true, &key_hit);
		}

		for (index = 0; index < global_import_definition_count; index++)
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
		csstrnzcpy(command_line, "tool", sizeof(command_line));
		command_line[4] = ' ';
	}

	*arguments = command_argv;
	argument = strtok_debug(command_line, separators);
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
		argument = strtok_debug(argument, separators);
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

	csnzprintf(buffer, sizeof(buffer), "%s...", description);
	printf("% -79s\r", buffer);
	tool_progress_globals.currently_valid = true;
}

static void tool_progress_update(char const *description, char const *optional_description, long progress, void *user_data)
{
	char buffer[k_progress_string_length];

	char const spinner[4] = { '|', '/', '-', '\\' };

	tool_progress_spinner = (tool_progress_spinner + 1) & 3;
	csnzprintf(buffer, sizeof(buffer), "%s... %2d%% %c", description, progress, spinner[tool_progress_spinner]);
	if (optional_description)
	{
		csnzappendf(buffer, sizeof(buffer), " (%s)", optional_description);
	}
	buffer[79] = '\0';
	printf("% -79s\r", buffer);
}

static void tool_progress_done(char const *description, void *user_data)
{
	match_assert(THIS_FILE, 873, tool_progress_globals.currently_valid);

	if (tool_progress_globals.persistent)
	{
		char tempstring[k_progress_string_length];

		csnzprintf(tempstring, sizeof(tempstring), "%s... done", description);
		printf("% -79s\n", tempstring);
	}
	else
	{
		printf("% -79s\r", "");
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

static bool compare_import_file(s_file_reference *file, void *user_data)
{
	import_file_comparison *comparison = (import_file_comparison *)user_data;
	tag_import_info const *import_info = comparison->import_info;
	bool result = false;

	if (!comparison->changed && PIN(comparison->file_index, 0, import_info->files.count - 1) == comparison->file_index)
	{
		tag_import_file const *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, comparison->file_index, tag_import_file);
		char path[k_maximum_filename_length];
		s_file_last_modification_date date;
		unsigned long file_size;

		file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path);
		result = file_get_last_modification_date(file, &date) && file_get_size(file, &file_size);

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

/* While the data directory is watched, a tag is only imported again if this program did not import it from the same files. */
bool tool_import_file_needed(tag_block const *import_info_block, s_file_reference const *file)
{
	bool result = true;

	if (data_change_watch_active && import_info_block->count != 0)
	{
		tag_import_info const *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		char current_user_name[TAG_IMPORT_STRING_LENGTH];

		system_get_user_name(current_user_name, sizeof(current_user_name));
		if (!strcmp(import_info->version, shell_get_version()) && !strcmp(import_info->culprit, current_user_name))
		{
			s_file_reference data_file_copy;
			import_file_comparison info_check_progress;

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

static void progress_quest(char **arguments)
{
	progress_new("progress quest");
	for (long index = 0; index < 10000; index++)
	{
		c_static_string<100> description;

		description.print("spew... %*s", index % 10, "splat");
		progress_update_with_description(index, 10000, description.get_string());
		sleep(1);
	}
	progress_done();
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

						import->import(argv + 2);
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

bool tool_import_files_needed(tag_block const *import_info_block, import_definition const *definitions, short definition_count, s_file_reference const *directory)
{
	bool result = true;

	if (data_change_watch_active && import_info_block->count != 0)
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

				definition.name = definitions[definition_index].name;
				definition.import_file = compare_import_file;
			}
			if (use_import_definitions(fake_import_definitions.get_elements(), (short)fake_import_definitions.count, directory, &info_check_progress, false) &&
				info_check_progress.file_index == import_info->files.count && !info_check_progress.changed)
			{
				result = false;
			}
		}
	}

	return result;
}
