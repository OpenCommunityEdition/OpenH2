/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/atl_debug_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "guerilla/ansi_string.h"
#include "guerilla/tag_database.h"
#include "guerilla/tag_dependencies.h"
#include "guerilla/tag_utilities.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "toolbox/tag_helpers.h"

/* the regular expressions of ATL allocate with the memory manager of cseries */
#define malloc(size) match_malloc(__FILE__, __LINE__, size)
#define free(pointer) match_free(__FILE__, __LINE__, pointer)

/* the text of ATLASSERT(FALSE) in atlrx.h keeps the name: FALSE was no macro there. Where the original changes that is a guess. */
#undef FALSE
enum
{
	FALSE = 0
};

#include <atlcoll.h>
#include <atlrx.h>

#include <algorithm>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_database.cpp";

#define SOURCE_FILE ".\\tag_database.cpp"

#define TAG_DATABASE_FILE_NAME "..\\prefs\\tag_database"
#define TAG_DATABASE_INDEX_FILE_NAME "prefs\\tag_database_index.dat"

enum
{
	k_tag_database_max_count = 65535
};

enum
{
	TAG_DATABASE_TAG = 'tag+'
};

/* the state of a file, tag_entry::file_state */
enum
{
	_tag_file_state_unknown = 0,
	_tag_file_state_exists,
	_tag_file_state_missing
};

enum
{
	_tag_database_entry_not_found_bit = 0
};

/* ---------- structures */

struct s_tag_database_entry_reference
{
	long entry_index;
};

struct s_tag_database_entry
{
	char name[256];
	unsigned long group_tag;
	unsigned long flags;
	tag_block child_ids;
};

struct s_tag_database_definition
{
	tag_block entries;
};

/* ---------- prototypes */

static void add_tag_entry(std::pair<long const, tag_entry> const &entry);
static void fix_tag_name(char *name, bool *changed);

/* ---------- definitions */

extern tag_block_definition tag_database_entry_block;

TAG_BLOCK(tag_database_entry_reference_block, k_tag_database_max_count, sizeof(s_tag_database_entry_reference), NULL, NULL, NULL)
{
	{ _field_long_block_index, "entry reference*", &tag_database_entry_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_FULL(, tag_database_entry_block, "tag_database_entry_block", k_tag_database_max_count, sizeof(s_tag_database_entry), 0, NULL, NULL, NULL)
{
	{ _field_long_string, "name*" },
	{ _field_tag, "group tag*" },
	{ _field_long_integer, "flags*" },
	{ _field_block, "child ids*", &tag_database_entry_reference_block },
	FIELD_TERMINATOR
};

TAG_GROUP(tag_database, TAG_DATABASE_TAG, 2, sizeof(s_tag_database_definition), 0, NONE, NULL)
{
	{ _field_block, "entries*", &tag_database_entry_block },
	FIELD_TERMINATOR
};

/* ---------- globals */

static tag_group const *tag_database_groups[] =
{
	&tag_database_group
};

std::multimap<CStringA, tag_entry const *> file_name_to_tag_entry_map;

/* ---------- code */

/* Nothing calls it, so the name is a guess. It stands in front of the constructor, and could also be the last function of tag_template_information.cpp. */
CString tag_name_get_directory(CString name)
{
	return name.Left(name.ReverseFind('\\') > 0 ? name.ReverseFind('\\') : 0);
}

tag_database::tag_database() :
	m_tag_file_index(NULL)
{
	m_unique_id_data = data_new("unique ids", k_tag_database_max_count, sizeof(short), 0, SOURCE_FILE, 132, g_normal_allocation);
	data_make_valid(m_unique_id_data);
}

tag_database::~tag_database()
{
	if (m_unique_id_data)
	{
		data_make_invalid(m_unique_id_data);
		data_dispose(m_unique_id_data, SOURCE_FILE, 141);
	}

	if (m_tag_file_index)
	{
		tag_file_index_free(m_tag_file_index);
	}
}

void tag_database::save()
{
	bool success = true;
	long tag_index;

	if (!tag_group_get(TAG_DATABASE_TAG))
	{
		tag_groups_temporary_register(NUMBEROF(tag_database_groups), tag_database_groups);
	}

	tag_index = tag_new(TAG_DATABASE_TAG, TAG_DATABASE_FILE_NAME);
	progress_new(c_string_resource(517).c_str());

	if (tag_index != NONE)
	{
		s_tag_database_definition *database = (s_tag_database_definition *)tag_get(TAG_DATABASE_TAG, tag_index);
		std::map<long, tag_entry>::const_iterator end = m_entries.end();
		std::map<long, tag_entry>::const_iterator iter;

		if (success)
		{
			long entry_count = DATUM_INDEX_TO_ABSOLUTE_INDEX(data_last_index(m_unique_id_data)) + 1;
			long entry_index = 0;

			success = tag_block_resize(&database->entries, entry_count);

			if (success)
			{
				for (iter = m_entries.begin(); iter != end; ++iter, entry_index++)
				{
					progress_update(entry_index, entry_count);

					tag_entry const &entry = iter->second;
					s_tag_database_entry *database_entry = TAG_BLOCK_GET_ELEMENT(&database->entries, DATUM_INDEX_TO_ABSOLUTE_INDEX(iter->first), s_tag_database_entry);

					csstrnzcpy(database_entry->name, c_ansi_string(entry.name).c_str(), sizeof(database_entry->name));
					database_entry->group_tag = entry.group_tag;
					database_entry->flags = 0;
					SET_FLAG(database_entry->flags, _tag_database_entry_not_found_bit, entry.file_state != _tag_file_state_exists);

					if (tag_block_resize(&database_entry->child_ids, entry.child_ids.size()))
					{
						std::set<long>::const_iterator id_iter = entry.child_ids.begin();
						long child_id_index = 0;

						for (; id_iter != entry.child_ids.end(); ++id_iter, child_id_index++)
						{
							s_tag_database_entry_reference *reference = TAG_BLOCK_GET_ELEMENT(&database_entry->child_ids, child_id_index, s_tag_database_entry_reference);

							reference->entry_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(*id_iter);
						}
					}
					else
					{
						success = false;
						break;
					}
				}
			}
		}

		if (success)
		{
			tag_save(tag_index);
		}
	}

	progress_done();
	tag_unload(tag_index);
	tag_groups_temporary_register(0, NULL);

	if (success)
	{
		tag_file_index_save(m_tag_file_index, TAG_DATABASE_INDEX_FILE_NAME);
	}
}

void tag_database::load()
{
	bool success = true;
	long tag_index;

	if (!tag_group_get(TAG_DATABASE_TAG))
	{
		tag_groups_temporary_register(NUMBEROF(tag_database_groups), tag_database_groups);
	}

	tag_index = tag_load(TAG_DATABASE_TAG, TAG_DATABASE_FILE_NAME, 0);
	progress_new(c_string_resource(5034).c_str());

	if (tag_index != NONE)
	{
		s_tag_database_definition *database = (s_tag_database_definition *)tag_get(TAG_DATABASE_TAG, tag_index);

		data_delete_all(m_unique_id_data);
		m_entries.clear();
		m_unique_ids.clear();
		m_missing_ids.clear();

		if (success)
		{
			long tag_entry_count = database->entries.count;
			long tag_entry_index;

			for (tag_entry_index = 0; tag_entry_index < tag_entry_count; tag_entry_index++)
			{
				long new_index = datum_new(m_unique_id_data);

				if (new_index != NONE)
				{
					match_assert(SOURCE_FILE, 267, DATUM_INDEX_TO_ABSOLUTE_INDEX(new_index)==tag_entry_index);
					m_entries[new_index].unique_id = NONE;
					m_entries[new_index].group_tag = NONE;
				}
				else
				{
					success = false;
					break;
				}
			}

			for (tag_entry_index = 0; success && tag_entry_index < tag_entry_count; tag_entry_index++)
			{
				progress_update(tag_entry_index, tag_entry_count);

				long unique_id_index = datum_absolute_index_to_index(m_unique_id_data, tag_entry_index);
				s_tag_database_entry const *database_entry = TAG_BLOCK_GET_ELEMENT(&database->entries, tag_entry_index, s_tag_database_entry);

				if (database_entry->name[0])
				{
					std::map<long, tag_entry>::iterator iter = m_entries.find(unique_id_index);

					if (iter != m_entries.end() && iter->second.group_tag == NONE)
					{
						tag_entry &entry = iter->second;

						entry.unique_id = iter->first;
						entry.name = database_entry->name;
						entry.group_tag = database_entry->group_tag;
						entry.group = tag_group_get(database_entry->group_tag);
						entry.file_state = _tag_file_state_unknown;
						set_file_state(entry.unique_id, !TEST_FLAG(database_entry->flags, _tag_database_entry_not_found_bit));

						{
							c_tag_description new_tag_desc(entry.group_tag, entry.name);

							if (m_unique_ids.find(new_tag_desc) == m_unique_ids.end())
							{
								m_unique_ids[new_tag_desc] = iter->first;
							}
							else
							{
								success = false;
								break;
							}
						}

						tag_block const *child_ids = &database_entry->child_ids;
						long child_id_count = child_ids->count;
						long child_id_index;

						for (child_id_index = 0; child_id_index < child_id_count; child_id_index++)
						{
							s_tag_database_entry_reference const *reference = TAG_BLOCK_GET_ELEMENT(child_ids, child_id_index, s_tag_database_entry_reference);
							long child_id = datum_absolute_index_to_index(m_unique_id_data, reference->entry_index);
							tag_entry *child = find_tag_entry(child_id);

							if (child)
							{
								entry.child_ids.insert(child_id);
								child->parent_ids.insert(unique_id_index);
							}
						}
					}
				}
				else
				{
					m_entries.erase(unique_id_index);
				}
			}
		}

		tag_unload(tag_index);
	}

	progress_done();
	tag_groups_temporary_register(0, NULL);

	if (success)
	{
		m_tag_file_index = tag_file_index_load(TAG_DATABASE_INDEX_FILE_NAME);
	}
	else
	{
		m_entries.clear();
		m_unique_ids.clear();
	}
}

/* nothing calls it; the name is a guess */
long tag_database::set_unknown_5c(long new_value)
{
	long old_value = unknown_5c;

	unknown_5c = new_value;

	return old_value;
}

void tag_database::add_tag(c_tag_description const &description)
{
	add_tag_with_children(NONE, description);
}

/* the name is a guess */
void tag_database::add_directory(char const *directory_name)
{
	void *tag_file_index = tag_file_index_build(NULL, NULL, directory_name, true);

	if (tag_file_index)
	{
		progress_new(c_string_resource(518).c_str());

		long file_count = tag_file_index_file_count(tag_file_index);
		tag_file_index_iterator iterator;
		tag_file_index_file file;
		long file_index;

		tag_file_index_iterator_new(&iterator, tag_file_index, NONE, NULL, false);
		file_index = 0;

		while (tag_file_index_iterator_next(&iterator, &file))
		{
			string_id_reset();

			c_tag_description tag_desc(file.group_tag, CString(file.name));

			add_tag_with_children(NONE, tag_desc);
			file_index++;
			progress_update_with_description(file_index, file_count, CString(file.name));
		}

		progress_done();
	}
}

void tag_database::update()
{
	void *tag_file_index;

	if (!m_tag_file_index)
	{
		load();
	}

	tag_file_index = tag_file_index_build(m_tag_file_index, NULL, NULL, false);

	if (m_tag_file_index)
	{
		tag_file_indices_difference tag_changes;
		tag_file_index_file tag_file;

		// the files that are in the old index only
		tag_file_indices_difference_new(&tag_changes, tag_file_index, m_tag_file_index);

		while (tag_file_indices_difference_next(&tag_changes, &tag_file))
		{
			if (!tag_changes.found_in_old_index)
			{
				c_tag_description tag_desc(tag_file.group_tag, CString(tag_file.name));

				mark_tag_as_missing(tag_desc);
			}
		}
	}

	{
		tag_file_indices_difference tag_changes;
		tag_file_index_file tag_file;
		long size;

		progress_new(c_string_resource(518).c_str());
		tag_file_indices_difference_new(&tag_changes, m_tag_file_index, tag_file_index);
		size = tag_file_index_file_count(tag_file_index);

		while (tag_file_indices_difference_next(&tag_changes, &tag_file))
		{
			string_id_reset();
			progress_update_with_description(tag_changes.new_iterator.file_index, size, CString(tag_file.name));

			c_tag_description tag_desc(tag_file.group_tag, CString(tag_file.name));

			if (tag_desc.group_tag == tag_changes.old_file.group_tag && tag_desc.name == tag_changes.old_file.name)
			{
				update_tag(tag_desc);
			}
			else
			{
				add_tag_with_children(NONE, tag_desc);
			}
		}

		progress_done();
	}

	if (m_tag_file_index)
	{
		tag_file_index_free(m_tag_file_index);
	}

	m_tag_file_index = tag_file_index;
	save();
	reset_file_lookup_map();
	string_id_reset();
}

void tag_database::rename_tag_reference(c_tag_description const &old_description, c_tag_description const &new_description)
{
	update_tag_references(old_description, new_description);
}

void tag_database::get_referrent_tags(c_tag_description const &description, std::deque<c_tag_description> *out_referrent_tags) const
{
	match_assert(SOURCE_FILE, 503, out_referrent_tags);

	long unique_id = find_unique_id(description);

	if (unique_id != NONE)
	{
		tag_entry const *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<long>::const_iterator iter = entry->parent_ids.begin();
			std::set<long>::const_iterator end = entry->parent_ids.end();

			for (; iter != end; ++iter)
			{
				tag_entry const *parent = find_tag_entry(*iter);

				if (parent)
				{
					c_tag_description desc(parent->group_tag, parent->name);

					out_referrent_tags->push_back(desc);
				}
			}
		}
	}
}

bool tag_database::update_tag_references(c_tag_description const &old_description, c_tag_description const &new_description)
{
	std::deque<c_tag_description> referrent_tags;
	long count;
	long index;

	get_referrent_tags(old_description, &referrent_tags);
	count = referrent_tags.size();

	for (index = 0; index < count; index++)
	{
		c_tag_description const &referrent_tag = referrent_tags.at(index);

		if (!tag_file_read_only(referrent_tag.group_tag, c_ansi_string(referrent_tag.name).c_str()))
		{
			long tag_index = tags_interface::tag_open(referrent_tag.group_tag, referrent_tag.name);

			if (tag_index != NONE)
			{
				recursive_field_iterator field_iter(tag_index);

				field_iter.add_scan_type(_field_tag_reference);

				while (field_iter.next())
				{
					tag_reference *reference = (tag_reference *)field_iter.get().address;

					if (reference->group_tag == old_description.group_tag && old_description.name.CompareNoCase(CString(reference->name)) == 0)
					{
						tag_reference_set(reference, new_description.group_tag, c_ansi_string(new_description.name).c_str());
					}
				}

				bool saved = tags_interface::tag_save(tag_index);

				if (saved)
				{
					update_tag(referrent_tag);
				}

				tags_interface::tag_close(tag_index);
			}
		}
	}

	return true;
}

/* true if the file of the tag was not known to exist */
bool tag_database::add_tag_internal(long parent_id, c_tag_description const &description, long file_state)
{
	bool result = false;

	if (description.name.GetLength())
	{
		long unique_id = find_unique_id(description);

		result = unique_id == NONE;

		if (unique_id == NONE)
		{
			unique_id = datum_new(m_unique_id_data);
			m_unique_ids[description] = unique_id;
			m_entries[unique_id].unique_id = unique_id;

			tag_entry *entry = find_tag_entry(unique_id);

			entry->group_tag = description.group_tag;
			entry->group = tag_group_get(description.group_tag);
			entry->name = description.name;
			entry->file_state = _tag_file_state_unknown;
		}
		else
		{
			tag_entry *entry = find_tag_entry(unique_id);

			result = entry->file_state != _tag_file_state_exists;
		}

		set_file_state(unique_id, file_state);

		if (parent_id != NONE && parent_id != unique_id)
		{
			tag_entry *child = find_tag_entry(unique_id);

			child->parent_ids.insert(parent_id);

			tag_entry *parent = find_tag_entry(parent_id);

			parent->child_ids.insert(unique_id);
		}
	}

	return result;
}

void tag_database::add_tag_with_children(long parent_id, c_tag_description const &description)
{
	std::set<c_tag_description> immediate_child_tags;
	bool exists = get_immediate_dependent_tag_references(c_ansi_string(description.name).c_str(), description.group_tag, &immediate_child_tags, NULL, NULL);

	add_tag_internal(parent_id, description, exists ? _tag_file_state_exists : _tag_file_state_missing);

	long unique_id = find_unique_id(description);
	std::set<c_tag_description>::const_iterator end = immediate_child_tags.end();
	std::set<c_tag_description>::const_iterator iter = immediate_child_tags.begin();

	for (; iter != end; ++iter)
	{
		add_tag_internal(unique_id, *iter, _tag_file_state_unknown);
	}

	tag_groups_unload_all();
}

void tag_database::mark_tag_as_missing(c_tag_description const &description)
{
	long unique_id = find_unique_id(description);

	if (unique_id != NONE)
	{
		tag_entry *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<long> orphaned_child_list;

			entry->child_ids.swap(orphaned_child_list);

			std::set<long>::const_iterator end = orphaned_child_list.end();
			std::set<long>::const_iterator iter;

			for (iter = orphaned_child_list.begin(); iter != end; ++iter)
			{
				long child_id = *iter;

				if (child_id != NONE && child_id != unique_id)
				{
					tag_entry *child = find_tag_entry(child_id);

					if (child)
					{
						child->parent_ids.erase(unique_id);
					}
				}
			}
		}

		set_file_state(unique_id, _tag_file_state_missing);
	}
}

void tag_database::remove_tag_reference(c_tag_description const &description)
{
	long unique_id = find_unique_id(description);

	if (unique_id != NONE)
	{
		c_tag_description null_description(NONE, CString(""));

		update_tag_references(description, null_description);
		refresh_tag(description, unique_id);
	}
}

void tag_database::refresh_tag(c_tag_description const &description, long unique_id)
{
	tag_entry *entry = find_tag_entry(unique_id);

	if (entry && entry->parent_ids.empty())
	{
		m_unique_ids.erase(description);
		m_entries.erase(unique_id);
	}
}

/* what is known is not replaced by _tag_file_state_unknown */
void tag_database::set_file_state(long unique_id, long file_state)
{
	tag_entry *entry = find_tag_entry(unique_id);

	if (entry && (file_state != _tag_file_state_unknown || entry->file_state == _tag_file_state_unknown))
	{
		entry->file_state = file_state;

		if (entry->file_state != _tag_file_state_exists)
		{
			m_missing_ids.insert(unique_id);
		}
		else
		{
			m_missing_ids.erase(unique_id);
		}
	}
}

void tag_database::update_tag(c_tag_description const &description)
{
	long unique_id = find_unique_id(description);

	if (unique_id != NONE)
	{
		tag_entry *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<c_tag_description> immediate_child_tags;

			get_immediate_dependent_tag_references(c_ansi_string(description.name).c_str(), description.group_tag, &immediate_child_tags, NULL, NULL);

			std::set<long> orphaned_tag_ids;

			orphaned_tag_ids.swap(entry->child_ids);

			{
				std::set<c_tag_description>::const_iterator end = immediate_child_tags.end();
				std::set<c_tag_description>::const_iterator iter = immediate_child_tags.begin();

				for (; iter != end; ++iter)
				{
					c_tag_description const &child_tag = *iter;

					add_tag_internal(unique_id, child_tag, _tag_file_state_unknown);

					long child_id = find_unique_id(child_tag);

					if (child_id != NONE)
					{
						orphaned_tag_ids.erase(child_id);
					}
					else
					{
						match_vwarn(SOURCE_FILE, 824, false, NULL);
					}
				}
			}

			{
				std::set<long>::const_iterator end = orphaned_tag_ids.end();
				std::set<long>::const_iterator iter;

				for (iter = orphaned_tag_ids.begin(); iter != end; ++iter)
				{
					long child_id = *iter;

					if (child_id != NONE && child_id != unique_id)
					{
						tag_entry *child = find_tag_entry(child_id);

						if (child)
						{
							child->parent_ids.erase(unique_id);
						}
					}
				}
			}
		}
	}
	else
	{
		match_vwarn(SOURCE_FILE, 860, false, NULL);
	}
}

long tag_database::find_unique_id(c_tag_description const &description) const
{
	long unique_id = NONE;
	std::map<c_tag_description, long>::const_iterator iter = m_unique_ids.find(description);

	if (iter != m_unique_ids.end())
	{
		unique_id = iter->second;
	}

	return unique_id;
}

tag_entry *tag_database::find_tag_entry(long unique_id) const
{
	tag_entry *entry = NULL;
	std::map<long, tag_entry>::const_iterator iter = m_entries.find(unique_id);

	if (iter != m_entries.end())
	{
		entry = const_cast<tag_entry *>(&iter->second);
	}

	return entry;
}

/* the directory that all of the tags are in; nothing calls it, the name is a guess */
CString tag_database::get_common_directory(std::set<long> const &ids, bool *has_subdirectory) const
{
	match_vwarn(SOURCE_FILE, 893, false, NULL);

	CString retval;
	long count = ids.size();

	if (count >= 1)
	{
		std::set<long>::const_iterator iter = ids.begin();

		retval = find_tag_entry(*iter)->name;

		if (count > 1)
		{
			for (++iter; iter != ids.end(); ++iter)
			{
				tag_entry const *entry = find_tag_entry(*iter);
				CString tag_name = entry->name;
				int length = 0;

				while (length < MIN(tag_name.GetLength(), retval.GetLength()) && tag_name[length] == retval[length])
				{
					length++;
				}

				retval = retval.Left(length);
			}
		}

		if (retval.GetLength())
		{
			long separator_index = retval.ReverseFind('\\');

			if (separator_index != NONE)
			{
				retval = retval.Left(separator_index);
			}
			else
			{
				retval.Empty();
			}
		}
	}

	*has_subdirectory = retval.Find('\\') != NONE;

	return retval;
}

static void add_tag_entry(std::pair<long const, tag_entry> const &entry)
{
	CString entry_name(tag_name_strip_path(c_ansi_string(entry.second.name).c_str()));

	entry_name += ".";
	entry_name += tag_group_get_name(entry.second.group_tag);
	file_name_to_tag_entry_map.insert(std::pair<CString, tag_entry const *>(entry_name, &entry.second));
}

void tag_database::reset_file_lookup_map()
{
	file_name_to_tag_entry_map.clear();
	std::for_each(m_entries.begin(), m_entries.end(), add_tag_entry);
}

void tag_database::get_invalid_tag_references(std::deque<c_tag_description> *out_invalid_references) const
{
	std::set<long>::const_iterator end = m_missing_ids.end();
	std::set<long>::const_iterator iter;

	for (iter = m_missing_ids.begin(); iter != end; ++iter)
	{
		tag_entry const *entry = find_tag_entry(*iter);

		if (entry)
		{
			if (entry->parent_ids.size())
			{
				c_tag_description invalid_tag_description(entry->group_tag, entry->name);

				out_invalid_references->push_back(invalid_tag_description);
			}
		}
	}

	std::sort(out_invalid_references->begin(), out_invalid_references->end());
}

void tag_database::get_possible_matching_tag_references(c_tag_description const &description, std::deque<CString> *out_names) const
{
	tag_entry const *entry = find_tag_entry(find_unique_id(description));

	if (entry)
	{
		CStringA new_tag_name(tag_name_strip_path(c_ansi_string(entry->name).c_str()));

		if (new_tag_name.Find('.') == NONE)
		{
			new_tag_name += ".";
			new_tag_name += tag_group_get_name(entry->group_tag);
		}

		bool fixed_name = false;

		fix_tag_name(new_tag_name.GetBuffer(MAX_PATH), &fixed_name);

		std::pair<std::multimap<CStringA, tag_entry const *>::const_iterator, std::multimap<CStringA, tag_entry const *>::const_iterator> fixup_range = file_name_to_tag_entry_map.equal_range(new_tag_name);

		for (; fixup_range.first != fixup_range.second; ++fixup_range.first)
		{
			if (fixup_range.first->second->file_state == _tag_file_state_exists)
			{
				out_names->push_back(fixup_range.first->second->name);
			}
		}
	}
}

static void fix_tag_name(char *name, bool *changed)
{
	CAtlRegExp<CAtlRECharTraitsA> valid_tag_name_exp;

	valid_tag_name_exp.Parse("{![\\=a-z0-9_\\\\]}+");

	CAtlREMatchContext<CAtlRECharTraitsA> mc;
	char *next = name;

	while (*next)
	{
		valid_tag_name_exp.Match(next, &mc, (char const **)&next);

		if (*next == '.')
		{
			break;
		}

		if (*next)
		{
			*changed = true;
			*next = '_';
		}
	}
}

/* the source control of 2004 is gone, and with it what this did */
void tag_database::check_out_tags_for_renaming(c_tag_description const &description, std::deque<c_tag_description> *checked_out_tags, std::set<c_tag_description> *failed_tags)
{
	std::deque<c_tag_description> referrent_tags;
	long count;
	long index;

	get_referrent_tags(description, &referrent_tags);
	count = referrent_tags.size();

	for (index = 0; index < count; index++)
	{
		c_tag_description const &referrent_tag = referrent_tags[index];
	}
}
