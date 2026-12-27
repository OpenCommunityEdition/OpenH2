/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/dump_tag_table.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\dump_tag_table.cpp"

enum
{
	OLD_PARTICLE_DEFINITION_TAG = 'part'
};

/* ---------- types */

typedef void (*dump_tag_proc)(FILE *file, long tag_index);

struct tag_proc_definition
{
	char const *name;
	unsigned long group_tag;
	dump_tag_proc tag_proc;
};

/* ---------- prototypes */

static void dump_particle_old(FILE *file, long tag_index);

/* ---------- globals */

/* Of the three tables of May 2003 only that of the old particles is left, and in 2004 its procedure writes nothing. */
static tag_proc_definition tag_procs[] =
{
	{ "particle_old", OLD_PARTICLE_DEFINITION_TAG, dump_particle_old },
	{ NULL, NONE, NULL }
};

/* ---------- public code */

void dump_tag_table(char **arguments)
{
	tag_proc_definition const *tag_proc = NULL;
	tag_proc_definition const *definition;

	for (definition = tag_procs; definition->name; definition++)
	{
		if (!csstricmp(arguments[0], definition->name))
		{
			tag_proc = definition;
			break;
		}
	}

	if (!tag_proc)
	{
		error(_error_silent, c_string_resource(2857).c_str(), c_string_converter(arguments[0]).get_wide());
		for (definition = tag_procs; definition->name; definition++)
		{
			error(_error_silent, c_string_resource(2858).c_str(), c_string_converter(definition->name).get_wide());
		}
	}

	if (tag_proc)
	{
		char filename[1024];
		FILE *dump_file;

		csnzprintf(filename, sizeof(filename), "%s_dump.txt", tag_proc->name);
		if (!fopen_s(&dump_file, filename, "wt"))
		{
			void *index = tag_file_index_build(NULL, NULL, NULL, false);

			if (index)
			{
				tag_file_index_iterator iterator;
				tag_file_index_file file;

				wprintf(c_string_resource(2859).c_str(), c_string_converter(tag_proc->name).get_wide());

				match_assert(THIS_FILE, 153, tag_proc->tag_proc);
				tag_proc->tag_proc(dump_file, NONE);

				tag_file_index_iterator_new(&iterator, index, tag_proc->group_tag, NULL, false);
				while (tag_file_index_iterator_next(&iterator, &file))
				{
					long tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));

					if (tag_index != NONE)
					{
						wprintf(c_string_resource(2860).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
						tag_proc->tag_proc(dump_file, tag_index);
						tag_unload(tag_index);
					}
				}

				tag_file_index_free(index);
			}
			else
			{
				error(_error_silent, c_string_resource(2861).c_str());
			}

			if (dump_file)
			{
				fclose(dump_file);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(2862).c_str(), c_string_converter(filename).get_wide());
		}
	}
}

/* ---------- private code */

static void dump_particle_old(FILE *file, long tag_index)
{
}
