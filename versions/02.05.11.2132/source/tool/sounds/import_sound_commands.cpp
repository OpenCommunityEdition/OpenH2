/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "sound/sound_classes.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tool/sounds/import_sound_commands.h"
#include "tool/sounds/import_sounds.h"
#include "toolbox/file_helpers.h"

/* ---------- constants */

#define THIS_FILE "sounds\\import_sound_commands.cpp"

/* ---------- classes */

/* Finds the sounds of a command in its directory and imports them one by one. */
class c_sound_command_importer
{
public:
	c_sound_command_importer(s_sound_import_parameters const *import_parameters)
	{
		m_import_parameters = import_parameters;
	}

	void run(file_reference const *directory)
	{
		switch (m_import_parameters->import_type)
		{
			case _sound_import_single_file:
				run_single_file_command(directory);
				break;
			case _sound_import_single_layer:
				run_single_layer_command(directory);
				break;
			case _sound_import_looping:
				import_sounds(directory, m_import_parameters);
				break;
			case _sound_import_multi_layer:
				import_sounds(directory, m_import_parameters);
				break;
			case _sound_import_single_mixed:
				run_single_mixed_command(directory);
				break;
		}
	}

private:
	void run_single_file_command(file_reference const *directory)
	{
		match_assert(THIS_FILE, 68, m_import_parameters->import_type==_sound_import_single_file);

		c_file_finder sound_directory_finder(FLAG(_find_files_recursive_bit), directory);
		file_reference sound_file;

		while (sound_directory_finder.next(&sound_file, NULL))
		{
			sound_file_info info;

			if (sound_file_info_get(&info, &sound_file))
			{
				import_sounds(&sound_file, m_import_parameters);
			}
		}
	}

	void run_single_layer_command(file_reference const *directory)
	{
		match_assert(THIS_FILE, 87, m_import_parameters->import_type==_sound_import_single_layer);

		long directory_count = 0;
		c_file_finder sound_directory_finder(FLAG(_find_files_enumerate_directories_bit), directory);
		file_reference sound_directory;

		while (sound_directory_finder.next(&sound_directory, NULL))
		{
			directory_count++;
			run_single_layer_command(&sound_directory);
		}

		if (directory_count == 0)
		{
			import_sounds(directory, m_import_parameters);
		}
	}

	void run_single_mixed_command(file_reference const *directory)
	{
		match_assert(THIS_FILE, 109, m_import_parameters->import_type==_sound_import_single_mixed);

		s_sound_import_parameters file_parameters = *m_import_parameters;
		s_sound_import_parameters layer_parameters = *m_import_parameters;

		file_parameters.import_type = _sound_import_single_file;
		layer_parameters.import_type = _sound_import_single_layer;

		c_file_finder sound_directory_finder(FLAG(_find_files_enumerate_directories_bit) | FLAG(_find_files_enumerate_files_with_directories_bit), directory);
		file_reference sound_reference;

		while (sound_directory_finder.next(&sound_reference, NULL))
		{
			if (file_is_directory(&sound_reference))
			{
				import_sounds(&sound_reference, &layer_parameters);
			}
			else
			{
				import_sounds(&sound_reference, &file_parameters);
			}
		}
	}

	s_sound_import_parameters const *m_import_parameters;
};

/* ---------- prototypes */

static void import_sounds_from_command_line(sound_import_type import_type, char **arguments);

/* ---------- globals */

char const *g_split_sound_options[] =
{
	"yes",
	"no",
	"default"
};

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

void import_sounds_one_shot(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_file, arguments);
}

void import_sounds_single_layer(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_layer, arguments);
}

void import_sounds_single_mixed(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_mixed, arguments);
}

void import_sounds_multi_layer(char **arguments)
{
	import_sounds_from_command_line(_sound_import_multi_layer, arguments);
}

void import_sounds_looping(char **arguments)
{
	import_sounds_from_command_line(_sound_import_looping, arguments);
}

void reimport_sound_tags(char **arguments)
{
	void *tag_file_index = tag_file_index_build(NULL, NULL, arguments[0], true);

	if (tag_file_index)
	{
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		initialize_import_sound_globals();
		tag_file_index_iterator_new(&iterator, tag_file_index, SOUND_DEFINITION_TAG, NULL, false);

		while (tag_file_index_iterator_next(&iterator, &file))
		{
			reimport_sound_tag(file.group_tag, file.name);
		}

		tag_file_index_free(tag_file_index);
	}
}

static void import_sounds_from_command_line(sound_import_type import_type, char **arguments)
{
	s_sound_import_parameters parameters;

	parameters.import_type = import_type;
	parameters.class_index = (short)string_list_find(arguments[1], NUMBER_OF_SOUND_CLASSES, sound_class_names);

	if (parameters.class_index != NONE)
	{
		file_reference directory;

		file_reference_create(&directory, _file_reference_application_relative);
		file_reference_add_directory(&directory, "data");
		file_reference_add_directory(&directory, arguments[0]);

		c_sound_command_importer importer(&parameters);

		importer.run(&directory);
	}
	else
	{
		short class_index;

		error(_error_silent, "### ERROR: sounds must be one of these types:");

		for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			if (sound_class_names[class_index][0])
			{
				error(_error_silent, "  %s", sound_class_names[class_index]);
			}
		}
	}
}
