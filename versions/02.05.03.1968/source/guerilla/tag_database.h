#ifndef __TAG_DATABASE_H__
#define __TAG_DATABASE_H__
#pragma once

/* ---------- headers */

#include "guerilla/tag_dependencies.h"

#include <deque>
#include <map>
#include <set>

/* ---------- types */

/* A tag of the database. The tags refer to each other by their unique ids. */
struct tag_entry
{
	CString unique_id;
	CString name;
	CString unknown_8;
	unsigned long group_tag;
	bool missing;
	std::set<CString> child_ids;
	std::set<CString> parent_ids;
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

	void get_referrent_tags(c_tag_description const &description, std::deque<c_tag_description> *out_referrent_tags) const;
	void get_invalid_tag_references(std::deque<c_tag_description> *out_invalid_references) const;
	void get_possible_matching_tag_references(c_tag_description const &description, std::deque<CString> *out_names) const;

	void check_out_tags_for_renaming(c_tag_description const &description, std::deque<c_tag_description> *checked_out_tags, std::set<c_tag_description> *failed_tags);
	void rename_tag_reference(c_tag_description const &old_description, c_tag_description const &new_description);
	void remove_tag_reference(c_tag_description const &description);

private:
	tag_entry *find_tag_entry(CString unique_id) const;
	CString find_unique_id(c_tag_description const &description) const;

	bool add_tag_internal(CString parent_id, c_tag_description const &description);
	void add_tag_recursive(CString parent_id, c_tag_description const &description);
	void update_tag(c_tag_description const &description);
	void update_tag_missing_status(CString unique_id);
	void mark_tag_as_missing(c_tag_description const &description);
	void refresh_tag(c_tag_description const &description, CString unique_id);
	bool update_tag_references(c_tag_description const &old_description, c_tag_description const &new_description);
	void reset_file_lookup_map();

	std::set<CString> m_missing_ids;
	std::map<c_tag_description, CString> m_unique_ids;
	std::map<CString, tag_entry> m_entries;
	void *m_tag_file_index;
};

#endif // __TAG_DATABASE_H__
