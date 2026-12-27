/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/dump_tag_table.h"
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
		error(_error_silent, "### ERROR unknown tag type '%s': choose one of the following:", arguments[0]);
		for (definition = tag_procs; definition->name; definition++)
		{
			error(_error_silent, "  %s", definition->name);
		}
	}
	else
	{
		char filename[1024];
		FILE *dump_file;

		csnzprintf(filename, sizeof(filename), "%s_dump.txt", tag_proc->name);
		dump_file = fopen(filename, "wt");
		if (dump_file)
		{
			void *index = tag_file_index_build(NULL, NULL, NULL, false);

			if (index)
			{
				tag_file_index_iterator iterator;
				tag_file_index_file file;

				printf("dumping tags of type '%s'...\n", tag_proc->name);

				match_assert(THIS_FILE, 154, tag_proc->tag_proc);
				tag_proc->tag_proc(dump_file, NONE);

				tag_file_index_iterator_new(&iterator, index, tag_proc->group_tag, NULL, false);
				while (tag_file_index_iterator_next(&iterator, &file))
				{
					long tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));

					if (tag_index != NONE)
					{
						printf("dumping %s...\n", tag_get_name(tag_index));
						tag_proc->tag_proc(dump_file, tag_index);
						tag_unload(tag_index);
					}
				}

				tag_file_index_free(index);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't build tag index!");
			}

			fclose(dump_file);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't write to dump file %s", filename);
		}
	}
}

/* ---------- private code */

static void dump_particle_old(FILE *file, long tag_index)
{
}
