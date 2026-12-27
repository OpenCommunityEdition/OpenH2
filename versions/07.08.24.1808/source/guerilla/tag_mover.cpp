/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "guerilla/ansi_string.h"
#include "guerilla/file_finder.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_mover.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "toolbox/file_helpers.h"
#include "toolbox/file_parser.h"

#include <afxdlgs.h>
#include <algorithm>
#include <shlwapi.h>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_mover.cpp"

/* ---------- macros */

#define stristr csstristr

/* ---------- code */

/* own name: without everything up to the first backslash */
inline char const* tag_name_strip_first_directory(char const* name)
{
	char const* separator = strchr(name, '\\');

	return separator ? separator + 1 : name;
}

void c_tag_mover::add_tag(unsigned long group_tag, char const* tag_name, char const* root_path)
{
	match_assert(THIS_FILE, 28, stristr(tag_name, root_path)!=NULL);

	m_entries.push_back(s_tag_file_fixup());
	m_entries.back().group_tag = group_tag;
	m_entries.back().name = tag_name;
	char const* relative_name = tag_name_strip_path(root_path);

	m_entries.back().relative_name = tag_name + (relative_name - root_path);
}

void c_tag_mover::add_tag(unsigned long group_tag, char const* tag_name)
{
	add_tag(group_tag, tag_name, tag_name);
}

void c_tag_mover::add_directory(char const* directory, std::vector<unsigned long> const* group_tags)
{
	void* tag_file_index = tag_file_index_build(NULL, NULL, directory, true);

	if (tag_file_index)
	{
		progress_new(c_string_resource(0x13a8).c_str());

		long size = tag_file_index_file_count(tag_file_index);
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		tag_file_index_iterator_new(&iterator, tag_file_index, NONE, NULL, false);

		long index = 0;

		while (tag_file_index_iterator_next(&iterator, &file))
		{
			if (!group_tags || std::binary_search(group_tags->begin(), group_tags->end(), file.group_tag))
			{
				add_tag(file.group_tag, file.name, directory);
			}

			progress_update(++index, size);
		}

		progress_done();
	}
}

bool c_tag_mover::choose_directory(bool copy)
{
	file_finder destination_finder(true, get_root_directory() + "\\tags", "");
	bool success = destination_finder.find();

	if (success)
	{
		m_longest_name_length = 0;
		m_longest_group_name_length = 0;
		m_directory = destination_finder.get_path();
		if (m_directory.GetLength() == 1 && m_directory.GetAt(0) == '\\')
		{
			m_directory.Empty();
		}

		progress_new((copy ? c_string_resource(515) : c_string_resource(516)).c_str());
		for (long index = 0, count = m_entries.size(); index < count; index++)
		{
			CString dest_path(copy ? CAtlString(tag_name_strip_first_directory(c_ansi_string(CString(m_entries[index].relative_name)).c_str())) : m_entries[index].relative_name);

			m_entries[index].new_name = m_directory;
			PathAppend(m_entries[index].new_name.GetBuffer(MAX_PATH + 1), dest_path);
			m_entries[index].new_name.ReleaseBuffer();

			m_longest_name_length = max(m_longest_name_length, m_entries[index].name.GetLength());
			m_longest_group_name_length = max(m_longest_group_name_length, strlen(tag_group_get(m_entries[index].group_tag)->name));

			progress_update_with_description(index + 1, count, m_entries[index].name);
		}
		progress_done();
	}

	return success;
}

void c_tag_mover::export_list(char const* path)
{
	s_file_reference* file = new s_file_reference;

	match_assert(THIS_FILE, 129, file);

	try
	{
		unsigned long error_code;

		file_reference_create_from_path(file, path, false);
		if (file_create(file) && file_open(file, FLAG(_permission_write_bit), &error_code))
		{
			c_file_formatted_output* output = new c_file_formatted_output(file);

			match_assert(THIS_FILE, 141, output);

			try
			{
				progress_new(c_string_resource(0x13a9).c_str());
				for (long index = 0, count = m_entries.size(); index < count; index++)
				{
					output->printf("%-*s,%-*s,%s\r\n", m_longest_group_name_length + 1, tag_group_get(m_entries[index].group_tag)->name, m_longest_name_length + 1, m_entries[index].name, m_entries[index].new_name);
				}
				progress_done();
				delete output;
			}
			catch (...)
			{
				delete output;
				throw;
			}
			file_close(file);
		}
		delete file;
	}
	catch (...)
	{
		delete file;
		throw;
	}
}

void c_tag_mover::import_list(char const* path, bool clear)
{
	s_file_reference file;
	unsigned long data_size;

	if (clear)
	{
		m_entries.clear();
	}

	file_reference_create_from_path(&file, path, false);

	char* data = (char*)file_read_into_memory(&file, &data_size);

	if (data)
	{
		if (data_size > 0)
		{
			data[data_size - 1] = 0;

			file_parser parser(data, data_size, "\r\n");

			while (parser.try_to_advance_line())
			{
				char group_name[MAX_PATH + 1];
				char old_path[MAX_PATH + 1];
				char new_path[MAX_PATH + 1];

				parser.get_string(group_name, sizeof(group_name), ',');
				parser.get_string(old_path, sizeof(old_path), ',');
				parser.get_string(new_path, sizeof(new_path), ',');
				if (group_name[0] && old_path[0] && new_path[0])
				{
					PathRemoveBlanksA(group_name);
					PathRemoveBlanksA(old_path);
					PathRemoveBlanksA(new_path);

					tag_group const* group = tags_interface::find_tag_group(group_name);

					if (group)
					{
						add_tag(group->group_tag, old_path);
						m_entries.back().new_name = new_path;
					}
				}
			}
		}
		debug_free(data, THIS_FILE, 229);
	}
}
