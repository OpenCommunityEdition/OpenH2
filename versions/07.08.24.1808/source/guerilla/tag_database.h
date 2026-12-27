#ifndef __TAG_DATABASE_H__
#define __TAG_DATABASE_H__
#pragma once

/* ---------- headers */

#include "guerilla/tag_dependencies.h"

#include <deque>
#include <map>
#include <set>

/* ---------- types */

struct s_data_array;
struct tag_group;

/* A tag of the database. The tags refer to each other by their unique ids. */
struct tag_entry
{
	long unique_id;
	CString name;
	CString unknown_8; // never used
	unsigned long group_tag;
	tag_group const *group;
	long file_state;
	std::set<long> child_ids;
	std::set<long> parent_ids;
};

/* Knows which tags refer to which, for all tags on the disk. */
class tag_database
{
public:
	tag_database();
	~tag_database();

	void load();
	void save();
	void update();
	void add_tag(c_tag_description const &description);
	void add_directory(char const *directory_name);

	void get_referrent_tags(c_tag_description const &description, std::deque<c_tag_description> *out_referrent_tags) const;
	void get_invalid_tag_references(std::deque<c_tag_description> *out_invalid_references) const;
	void get_possible_matching_tag_references(c_tag_description const &description, std::deque<CString> *out_names) const;

	CString get_common_directory(std::set<long> const &ids, bool *has_subdirectory) const;
	long set_unknown_5c(long new_value);

	void check_out_tags_for_renaming(c_tag_description const &description, std::deque<c_tag_description> *checked_out_tags, std::set<c_tag_description> *failed_tags);
	void rename_tag_reference(c_tag_description const &old_description, c_tag_description const &new_description);
	void remove_tag_reference(c_tag_description const &description);

private:
	tag_entry *find_tag_entry(long unique_id) const;
	long find_unique_id(c_tag_description const &description) const;

	bool add_tag_internal(long parent_id, c_tag_description const &description, long file_state);
	void add_tag_with_children(long parent_id, c_tag_description const &description);
	void update_tag(c_tag_description const &description);
	void set_file_state(long unique_id, long file_state);
	void mark_tag_as_missing(c_tag_description const &description);
	void refresh_tag(c_tag_description const &description, long unique_id);
	bool update_tag_references(c_tag_description const &old_description, c_tag_description const &new_description);
	void reset_file_lookup_map();

	std::set<long> m_missing_ids;
	s_data_array *m_unique_id_data;
	std::map<c_tag_description, long> m_unique_ids;
	std::map<long, tag_entry> m_entries;
	void *m_tag_file_index;
	long unknown_5c;
};

#endif // __TAG_DATABASE_H__
