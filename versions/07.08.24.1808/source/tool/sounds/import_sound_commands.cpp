/* ---------- headers */

#include "architect/h2alang/h2alang.h"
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

#define THIS_FILE ".\\sounds\\import_sound_commands.cpp"

/* ---------- classes */

/* Finds the sounds of a command in its directory and imports them one by one. */
class c_sound_command_importer
{
public:
	c_sound_command_importer(s_sound_import_parameters const *import_parameters)
	{
		m_import_parameters = import_parameters;
	}

	void run(s_file_reference const *directory)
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
			case _sound_import_looping_scenery:
				import_sounds(directory, m_import_parameters);
				break;
			case _sound_import_multi_layer:
				import_sounds(directory, m_import_parameters);
				break;
			case _sound_import_single_mixed:
				run_single_mixed_command(directory);
				break;
			case _sound_import_music:
				run_single_layer_command(directory);
				break;
		}
	}

private:
	void run_single_file_command(s_file_reference const *directory)
	{
		match_assert(THIS_FILE, 74, m_import_parameters->import_type==_sound_import_single_file);

		if (file_is_directory(directory))
		{
			s_file_reference sound_file;
			c_file_finder sound_directory_finder(FLAG(_find_files_recursive_bit), directory);

			while (sound_directory_finder.next(&sound_file, NULL))
			{
				if (file_is_sound(&sound_file))
				{
					import_sounds(&sound_file, m_import_parameters);
				}
			}
		}
		else
		{
			s_file_reference sound_file;

			file_reference_copy(&sound_file, directory);

			if (file_is_sound(&sound_file))
			{
				import_sounds(directory, m_import_parameters);
			}
		}
	}

	void run_single_layer_command(s_file_reference const *directory)
	{
		s_file_reference sound_directory;
		long directory_count = 0;
		c_file_finder sound_directory_finder(FLAG(_find_files_enumerate_directories_bit), directory);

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

	void run_single_mixed_command(s_file_reference const *directory)
	{
		match_assert(THIS_FILE, 125, m_import_parameters->import_type==_sound_import_single_mixed);

		s_sound_import_parameters file_parameters = *m_import_parameters;
		s_sound_import_parameters layer_parameters = *m_import_parameters;

		file_parameters.import_type = _sound_import_single_file;
		layer_parameters.import_type = _sound_import_single_layer;

		s_file_reference sound_reference;
		c_file_finder sound_directory_finder(FLAG(_find_files_enumerate_directories_bit) | FLAG(_find_files_enumerate_files_with_directories_bit), directory);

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

static void import_sounds_from_command_line(sound_import_type import_type, char **arguments, bool is_directory);

/* ---------- globals */

char const *g_split_sound_options[] =
{
	"yes",
	"no",
	"default"
};

/* ---------- code */

void import_sounds_single(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_file, arguments, false);
}

void import_sounds_one_shot(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_file, arguments, true);
}

void import_sounds_single_layer(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_layer, arguments, true);
}

void import_sounds_single_mixed(char **arguments)
{
	import_sounds_from_command_line(_sound_import_single_mixed, arguments, true);
}

void import_sounds_multi_layer(char **arguments)
{
	import_sounds_from_command_line(_sound_import_multi_layer, arguments, true);
}

void import_sounds_looping(char **arguments)
{
	import_sounds_from_command_line(_sound_import_looping, arguments, true);
}

void import_sounds_looping_scenery(char **arguments)
{
	import_sounds_from_command_line(_sound_import_looping_scenery, arguments, true);
}

void import_sounds_music(char **arguments)
{
	import_sounds_from_command_line(_sound_import_music, arguments, true);
}

void reimport_sound_tags(char **arguments)
{
	void *tag_file_index = tag_file_index_build(NULL, NULL, arguments[0], true);

	if (tag_file_index)
	{
		tag_file_index_iterator iterator;
		tag_file_index_file tag_file;

		initialize_import_sound_globals(NULL);
		tag_file_index_iterator_new(&iterator, tag_file_index, SOUND_DEFINITION_TAG, NULL, false);

		while (tag_file_index_iterator_next(&iterator, &tag_file))
		{
			reimport_sound_tag(tag_file.group_tag, tag_file.name);
		}

		dispose_import_sound_globals();
		tag_file_index_free(tag_file_index);
	}
}

void reimport_sounds_single(char **arguments)
{
	initialize_import_sound_globals(NULL);
	reimport_sound_tag(SOUND_DEFINITION_TAG, arguments[0]);
	dispose_import_sound_globals();
}

static void import_sounds_from_command_line(sound_import_type import_type, char **arguments, bool is_directory)
{
	char const *class_name = arguments[1];
	char const *options = arguments[2]; // never used
	s_sound_import_parameters import_parameters;

	import_parameters.import_type = import_type;
	import_parameters.class_index = (short)string_list_find(class_name, NUMBER_OF_SOUND_CLASSES, sound_class_names);

	if (import_parameters.class_index != NONE)
	{
		s_file_reference root_reference;

		file_reference_create(&root_reference, _file_reference_application_relative);
		file_reference_add_directory(&root_reference, "data");

		if (is_directory)
		{
			file_reference_add_directory(&root_reference, arguments[0]);
		}
		else
		{
			file_reference_set_name(&root_reference, arguments[0]);
		}

		c_sound_command_importer command_importer(&import_parameters);

		command_importer.run(&root_reference);
	}
	else
	{
		short class_index;

		error(_error_silent, c_string_resource(3917).c_str());

		for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			if (sound_class_names[class_index][0])
			{
				error(_error_silent, c_string_resource(2858).c_str(), c_string_converter(sound_class_names[class_index]).get_wide());
			}
		}
	}
}
