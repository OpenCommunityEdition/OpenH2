/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "guerilla/error_dialog.h"
#include "guerilla/file_finder.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/resource.h"
#include "guerilla/tag_database.h"
#include "guerilla/tag_mover.h"
#include "guerilla/tags_source_safe.h"
#include "source_control/source_control.h"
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

void tag_mover::add_tag(unsigned long group_tag, char const* tag_name, char const* root_path)
{
	match_assert(THIS_FILE, 25, stristr(tag_name, root_path)!=NULL);

	m_entries.push_back(tag_entry());
	m_entries.back().group_tag = group_tag;
	m_entries.back().name = tag_name;
	char const* relative_name = tag_name_strip_path(root_path);

	m_entries.back().relative_name = tag_name + (relative_name - root_path);
}

void tag_mover::add_tag(unsigned long group_tag, char const* tag_name)
{
	add_tag(group_tag, tag_name, tag_name);
}

void tag_mover::add_directory(char const* directory, std::vector<unsigned long> const* group_tags)
{
	void* tag_file_index = tag_file_index_build(NULL, NULL, directory, true);

	if (tag_file_index)
	{
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		progress_new("finding tags");

		long size = tag_file_index_file_count(tag_file_index);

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

bool tag_mover::choose_directory(bool copy)
{
	file_finder destination_finder(true, get_root_directory() + "\\tags", "");
	bool success = destination_finder.find();

	if (success)
	{
		m_longest_name_length = 0;
		m_longest_group_name_length = 0;
		m_directory = destination_finder.get_path();
		if (m_directory.GetLength() == 1 && m_directory[0] == '\\')
		{
			m_directory.Empty();
		}

		char const* title = copy ? "calculating file copy" : "calculating file move";

		progress_new(title);
		for (long index = 0, count = m_entries.size(); index < count; index++)
		{
			char const* dest_path;

			if (copy)
			{
				dest_path = tag_name_strip_first_directory(m_entries[index].relative_name);
			}
			else
			{
				dest_path = m_entries[index].relative_name;
			}

			m_entries[index].new_name = m_directory;
			char* new_name = m_entries[index].new_name.GetBuffer(MAX_PATH + 1);

			PathAppend(new_name, dest_path);
			m_entries[index].new_name.ReleaseBuffer();

			m_longest_name_length = max(m_longest_name_length, m_entries[index].name.GetLength());
			m_longest_group_name_length = max(m_longest_group_name_length, strlen(tag_group_get(m_entries[index].group_tag)->name));

			char const* tag_name = m_entries[index].name;

			progress_update_with_description(index + 1, count, tag_name);
		}
		progress_done();
	}

	return success;
}

void tag_mover::copy_tags()
{
	progress_new("copying tags");
	for (long index = 0, count = m_entries.size(); index < count; index++)
	{
		s_file_reference source_file;
		s_file_reference destination_file;

		tag_file_get_file_reference(&source_file, m_entries[index].group_tag, m_entries[index].name);
		tag_file_get_file_reference(&destination_file, m_entries[index].group_tag, m_entries[index].new_name);
		file_create_parent_directories_if_not_present(&destination_file);
		if (file_references_equal(&source_file, &destination_file) || file_copy_to(&source_file, &destination_file, false))
		{
			file_set_writeable(&destination_file, true);
		}

		progress_update_with_description(index + 1, count, m_entries[index].new_name);
	}
	progress_done();

	tag_database database;

	progress_new("adding references");
	for (long index = 0, count = m_entries.size(); index < count; index++)
	{
		database.add_tag(c_tag_description(m_entries[index].group_tag, m_entries[index].new_name));

		progress_update_with_description(index + 1, count, "adding references from:\r\n" + m_entries[index].name);
	}
	progress_done();

	progress_new("updating references");
	for (long index = 0, count = m_entries.size(); index < count; index++)
	{
		database.rename_tag_reference(c_tag_description(m_entries[index].group_tag, m_entries[index].name), c_tag_description(m_entries[index].group_tag, m_entries[index].new_name));

		progress_update_with_description(index + 1, count, "updating references to:\r\n" + m_entries[index].name);
	}
	progress_done();
}

void tag_mover::move_tags()
{
	std::set<c_tag_description> referrent_tags;
	CAtlString message;
	bool failed = false;

	{
		tag_database database;

		database.update();

		progress_new("preparing tags");
		for (long index = 0, count = m_entries.size(); index < count; index++)
		{
			progress_update_with_description(index, count, m_entries[index].name);

			c_tag_description description(m_entries[index].group_tag, m_entries[index].name);
			std::deque<c_tag_description> tags;

			database.get_referrent_tags(description, &tags);
			referrent_tags.insert(tags.begin(), tags.end());

			boost::shared_ptr<tag_source_safe_object> object = tag_source_safe_object_get_from_name_and_group(m_entries[index].name, m_entries[index].group_tag);

			if (!source_control_move_file(path_from_name_and_group(m_entries[index].name, tag_group_get(m_entries[index].group_tag)), path_from_name_and_group(m_entries[index].new_name, tag_group_get(m_entries[index].group_tag))))
			{
				message += "\t" + m_entries[index].name;
				message += ".";
				tag_group const* group = tag_group_get(m_entries[index].group_tag);

				message += group->name;
				message += "\r\n";
				failed = true;
			}

			if (!source_control_checkout_file(path_from_name_and_group(m_entries[index].new_name, tag_group_get(m_entries[index].group_tag))))
			{
				message += "\t" + m_entries[index].new_name;
				message += ".";
				tag_group const* group = tag_group_get(m_entries[index].group_tag);

				message += group->name;
				message += "\r\n";
				failed = true;
			}
		}
		progress_done();
	}

	progress_new("preparing referrent tags");

	long referrent_index = 0;
	std::set<c_tag_description>::const_iterator tag = referrent_tags.begin();
	std::set<c_tag_description>::const_iterator end = referrent_tags.end();

	for (; tag != end; ++tag, ++referrent_index)
	{
		progress_update(referrent_index, referrent_tags.size());

		boost::shared_ptr<tag_source_safe_object> object = tag_source_safe_object_get_from_name_and_group(tag->name, tag->group_tag);

		if (tag_file_read_only(tag->group_tag, tag->name) && !object->check_out())
		{
			message += "\t" + tag->name;
			message += ".";
			tag_group const* group = tag_group_get(tag->group_tag);

			message += group->name;
			message += "\r\n";
			failed = true;
		}
	}
	progress_done();

	bool update_references = !failed;

	if (failed)
	{
		message = "The following tags could not be checked out for updating.\r\nWould you like to continue anyway?:\r\n" + message;

		error_dialog dialog(IDD_REFERENCE_UPDATE_FAILED);

		dialog.message = message;
		update_references = dialog.DoModal() == IDYES;
	}

	if (update_references)
	{
		tag_database database;

		database.update();

		progress_new("updating references");
		for (long index = 0, count = m_entries.size(); index < count; index++)
		{
			database.rename_tag_reference(c_tag_description(m_entries[index].group_tag, m_entries[index].name), c_tag_description(m_entries[index].group_tag, m_entries[index].new_name));

			progress_update_with_description(index + 1, count, "updating references to:\r\n" + m_entries[index].name);
		}
		progress_done();
	}
}

void tag_mover::export_list(char const* path)
{
	s_file_reference file;
	unsigned long error_code;

	file_reference_create_from_path(&file, path, false);
	if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		{
			c_file_formatted_output output(&file);

			progress_new("exporting file fixups");
			for (long index = 0, count = m_entries.size(); index < count; index++)
			{
				output.printf("%-*s,%-*s,%s\r\n", m_longest_group_name_length + 1, tag_group_get(m_entries[index].group_tag)->name, m_longest_name_length + 1, m_entries[index].name, m_entries[index].new_name);
			}
			progress_done();
		}
		file_close(&file);
	}
}

void tag_mover::import_list(char const* path, bool clear)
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
				char new_path[MAX_PATH + 1];
				char group_name[MAX_PATH + 1];
				char old_path[MAX_PATH + 1];

				parser.get_string(group_name, sizeof(group_name), ',');
				parser.get_string(old_path, sizeof(old_path), ',');
				parser.get_string(new_path, sizeof(new_path), ',');
				if (group_name && group_name[0] && old_path && old_path[0] && new_path && new_path[0])
				{
					PathRemoveBlanks(group_name);
					PathRemoveBlanks(old_path);
					PathRemoveBlanks(new_path);

					add_tag(tags_interface::find_tag_group(group_name)->group_tag, old_path);
					m_entries.back().new_name = new_path;
				}
			}
		}
		debug_free(data, THIS_FILE, 206);
	}
}

bool tag_mover::confirm(bool copy)
{
	CString path = get_root_directory() + CString(copy ? "\\tag_copy_list" : "\\tag_move_list");
	CRect window_rectangle;
	bool window_rectangle_valid = false;
	int result;

	do
	{
		CString message;

		message.Format("The following tags will be %s:\r\n", copy ? "copied" : "moved");
		for (long index = 0, count = m_entries.size(); index < count; index++)
		{
			char line[1024];

			message += csnzprintf(line, sizeof(line), "\t%s.%s => %s.%s\r\n", m_entries[index].name, tag_group_get(m_entries[index].group_tag)->name, m_entries[index].new_name, tag_group_get(m_entries[index].group_tag)->name);
		}

		error_dialog dialog(IDD_TAG_MOVER, window_rectangle_valid ? window_rectangle : CRect(0, 0, 0, 0));

		dialog.message = message;
		result = dialog.DoModal();
		window_rectangle = dialog.get_window_rectangle();
		window_rectangle_valid = true;

		switch (result)
		{
		case IDC_ERROR_EXPORT:
			{
				CFileDialog file_dialog(FALSE, "txt", path, OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT);

				if (file_dialog.DoModal() == IDOK)
				{
					path = file_dialog.GetPathName();
					export_list(file_dialog.GetPathName());
				}
			}
			break;

		case IDC_ERROR_IMPORT:
			{
				CFileDialog file_dialog(TRUE, "txt", path, OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT);

				if (file_dialog.DoModal() == IDOK)
				{
					import_list(file_dialog.GetPathName(), true);
				}
			}
			break;
		}
	}
	while (result != IDNO && result != IDYES && result != IDCANCEL);

	return result == IDYES;
}
