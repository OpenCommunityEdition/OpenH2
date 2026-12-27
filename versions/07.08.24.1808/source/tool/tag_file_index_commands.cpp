/* The name of this file is a guess: nothing in the program shows it, it only lies between string_parser and tool. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/tag_file_index_commands.h"
#include "main/console.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_file_system.h"
#include "tag_files/tag_groups.h"
#include "toolbox/simple_persist_streams.h"

/* ---------- code */

/* Prints the tags without a version whose group has sync flags. */
void analyze_tag_file_index(char **arguments)
{
	c_simple_file_persist_stream persist_stream(arguments[0], FLAG(_permission_read_bit));
	s_tag_file_system_header header;
	void *index;

	if (tag_file_system_read_index(&persist_stream, &header, &index))
	{
		bool success = false; // not used
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		tag_file_index_iterator_new(&iterator, index, NONE, NULL, false);
		while (tag_file_index_iterator_next(&iterator, &file))
		{
			if (file.cache_file_block_index == NONE && tag_group_get(file.group_tag)->cache_type_flags)
			{
				console_printf("%s.%s", file.name, tag_group_get(file.group_tag)->name);
			}
		}

		tag_file_index_free(index);
	}
}

void dump_tag_file_index(char **arguments)
{
	c_simple_file_persist_stream persist_stream(arguments[0], FLAG(_permission_read_bit));
	s_tag_file_system_header header;
	void *index;

	if (tag_file_system_read_index(&persist_stream, &header, &index))
	{
		bool success = false; // not used
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		tag_file_index_iterator_new(&iterator, index, NONE, NULL, false);
		while (tag_file_index_iterator_next(&iterator, &file))
		{
			console_printf("%s.%s", file.name, tag_group_get(file.group_tag)->name);
		}

		tag_file_index_free(index);
	}
}
