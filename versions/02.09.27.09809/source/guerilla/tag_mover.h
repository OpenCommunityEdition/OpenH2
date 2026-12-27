#ifndef __TAG_MOVER_H__
#define __TAG_MOVER_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>
#include <vector>

/* ---------- types */

/* Copies or moves tags to another directory, with the references to them. */
class tag_mover
{
public:
	void add_tag(unsigned long group_tag, char const* tag_name);
	/* without group tags: all tags of the directory; the group tags have to be sorted */
	void add_directory(char const* directory, std::vector<unsigned long> const* group_tags);

	bool choose_directory(bool copy);
	bool confirm(bool copy);

	void copy_tags();
	void move_tags();

private:
	struct tag_entry
	{
		unsigned long group_tag;
		CAtlString name;
		CAtlString relative_name;
		CAtlString new_name;
	};

	void add_tag(unsigned long group_tag, char const* tag_name, char const* root_path);

	void import_list(char const* path, bool clear);
	void export_list(char const* path);

	long m_longest_name_length;
	long m_longest_group_name_length;
	CAtlString m_directory;
	std::vector<tag_entry> m_entries;
};

#endif // __TAG_MOVER_H__
