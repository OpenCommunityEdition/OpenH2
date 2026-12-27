/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "guerilla/tag_database.h"
#include "guerilla/tags_source_safe.h"
#include "math/real_math.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "toolbox/tag_helpers.h"

#include <atlrx.h>

#include <algorithm>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "tag_database.cpp"

#define TAG_DATABASE_FILE_NAME "..\\prefs\\tag_database"
#define TAG_DATABASE_INDEX_FILE_NAME "prefs\\tag_database_index.dat"

enum
{
	TAG_DATABASE_TAG = 'tag+',
	MAXIMUM_UNIQUE_ID_LENGTH = 64
};

/* ---------- structures */

struct tag_database_unique_id
{
	char string[256];
};

struct tag_database_unique_id_reference
{
	long unique_id_index;
};

struct tag_database_entry
{
	tag_reference tag;
	long unique_id_index;
	tag_block parent_ids;
	tag_block child_ids;
};

struct tag_database_definition
{
	tag_block unique_ids;
	tag_block entries;
};

/* ---------- prototypes */

static bool should_resolve_tag(void *context, unsigned long group_tag, char const *name);
static void add_tag_entry(std::pair<CString const, tag_entry> const &entry);
static void fix_tag_name(char *name, bool *changed);

/* ---------- definitions */

TAG_BLOCK(unique_id_block, 32767, sizeof(tag_database_unique_id), NULL, NULL, NULL)
{
	{ _field_long_string, "unique id^*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(unique_id_reference_block, 32767, sizeof(tag_database_unique_id_reference), NULL, NULL, NULL)
{
	{ _field_long_block_index, "unique id*", &unique_id_block },
	FIELD_TERMINATOR
};

tag_reference_definition tag_entry_reference_definition = { 2, NONE };

TAG_BLOCK(tag_database_entry_block, 32767, sizeof(tag_database_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "tag*", &tag_entry_reference_definition },
	{ _field_long_block_index, "unique id*", &unique_id_block },
	{ _field_block, "parent ids*", &unique_id_reference_block },
	{ _field_block, "child ids*", &unique_id_reference_block },
	FIELD_TERMINATOR
};

TAG_GROUP(tag_database, TAG_DATABASE_TAG, 1, sizeof(tag_database_definition), 0, NONE, NULL)
{
	{ _field_block, "unique ids*", &unique_id_block },
	{ _field_block, "entries*", &tag_database_entry_block },
	FIELD_TERMINATOR
};

/* ---------- globals */

static tag_group const *tag_database_groups[] =
{
	&tag_database_group
};

std::multimap<CString, tag_entry const *> file_name_to_tag_entry_map;

/* ---------- code */

tag_database::tag_database() :
	m_tag_file_index(NULL)
{
}

tag_database::~tag_database()
{
	if (m_tag_file_index)
	{
		tag_file_index_free(m_tag_file_index);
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
	progress_new("Loading tag dependency database");

	if (tag_index != NONE)
	{
		tag_database_definition *database = (tag_database_definition *)tag_get(TAG_DATABASE_TAG, tag_index);

		m_entries.clear();
		m_unique_ids.clear();
		m_missing_ids.clear();

		long unique_id_index;
		long unique_id_count = database->unique_ids.count;

		for (unique_id_index = 0; unique_id_index < unique_id_count; unique_id_index++)
		{
			char const *unique_id = TAG_BLOCK_GET_ELEMENT(&database->unique_ids, unique_id_index, tag_database_unique_id)->string;

			if (strlen_debug(unique_id))
			{
				if (m_entries.find(unique_id) == m_entries.end())
				{
					m_entries[unique_id].group_tag = NONE;
				}
				else
				{
					success = false;
					break;
				}
			}
		}

		if (success)
		{
			long entry_index;
			long entry_count = database->entries.count;

			for (entry_index = 0; entry_index < entry_count; entry_index++)
			{
				progress_update(entry_index, entry_count);

				tag_database_entry const *database_entry = TAG_BLOCK_GET_ELEMENT(&database->entries, entry_index, tag_database_entry);
				std::map<CString, tag_entry>::iterator iter = m_entries.find(TAG_BLOCK_GET_ELEMENT(&database->unique_ids, database_entry->unique_id_index, tag_database_unique_id)->string);

				if (iter != m_entries.end() && iter->second.group_tag == NONE)
				{
					tag_entry &entry = iter->second;

					entry.unique_id = iter->first;
					entry.name = database_entry->tag.name;
					entry.group_tag = database_entry->tag.group_tag;
					update_tag_missing_status(entry.unique_id);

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

					long parent_id_index;
					tag_block const *parent_ids = &database_entry->parent_ids;
					long parent_id_count = parent_ids->count;

					for (parent_id_index = 0; parent_id_index < parent_id_count; parent_id_index++)
					{
						tag_database_unique_id_reference const *reference = TAG_BLOCK_GET_ELEMENT(parent_ids, parent_id_index, tag_database_unique_id_reference);
						tag_database_unique_id const *unique_id = TAG_BLOCK_GET_ELEMENT(&database->unique_ids, reference->unique_id_index, tag_database_unique_id);

						entry.parent_ids.insert(unique_id->string);
					}

					long child_id_index;
					tag_block const *child_ids = &database_entry->child_ids;
					long child_id_count = child_ids->count;

					for (child_id_index = 0; child_id_index < child_id_count; child_id_index++)
					{
						tag_database_unique_id_reference const *reference = TAG_BLOCK_GET_ELEMENT(child_ids, child_id_index, tag_database_unique_id_reference);
						tag_database_unique_id const *unique_id = TAG_BLOCK_GET_ELEMENT(&database->unique_ids, reference->unique_id_index, tag_database_unique_id);

						entry.child_ids.insert(unique_id->string);
					}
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

void tag_database::save()
{
	bool success = true;
	long tag_index;

	if (!tag_group_get(TAG_DATABASE_TAG))
	{
		tag_groups_temporary_register(NUMBEROF(tag_database_groups), tag_database_groups);
	}

	tag_index = tag_new(TAG_DATABASE_TAG, TAG_DATABASE_FILE_NAME);
	progress_new("Saving tag dependency database");

	if (tag_index != NONE)
	{
		tag_database_definition *database = (tag_database_definition *)tag_get(TAG_DATABASE_TAG, tag_index);
		std::map<CString, tag_entry>::iterator iter;
		std::map<CString, tag_entry>::iterator end = m_entries.end();
		std::map<CString, long> unique_id_indices;

		unique_id_indices[""] = 0;

		long next_index = 1;

		for (iter = m_entries.begin(); iter != end; ++iter)
		{
			unique_id_indices[iter->first] = next_index++;
		}

		std::map<CString, long>::iterator index_iterator;
		std::map<CString, long>::iterator index_end = unique_id_indices.end();

		if (tag_block_resize(&database->unique_ids, unique_id_indices.size()))
		{
			for (index_iterator = unique_id_indices.begin(); index_iterator != index_end; ++index_iterator)
			{
				tag_database_unique_id *unique_id = TAG_BLOCK_GET_ELEMENT(&database->unique_ids, index_iterator->second, tag_database_unique_id);

				csstrnzcpy(unique_id->string, index_iterator->first, sizeof(unique_id->string));
			}

			long entry_count = m_entries.size();
			long entry_index = 0;

			success = tag_block_resize(&database->entries, entry_count);

			if (success)
			{
				for (iter = m_entries.begin(); iter != end; ++iter, entry_index++)
				{
					progress_update(entry_index, entry_count);

					tag_entry const &entry = iter->second;
					tag_database_entry *database_entry = TAG_BLOCK_GET_ELEMENT(&database->entries, entry_index, tag_database_entry);

					tag_reference_set(&database_entry->tag, entry.group_tag, entry.name);
					database_entry->unique_id_index = unique_id_indices[entry.unique_id];

					if (!tag_block_resize(&database_entry->parent_ids, entry.parent_ids.size()))
					{
						success = false;
						break;
					}

					std::set<CString>::const_iterator parent_id;
					long parent_id_index;

					for (parent_id = entry.parent_ids.begin(), parent_id_index = 0; parent_id != entry.parent_ids.end(); ++parent_id, parent_id_index++)
					{
						tag_database_unique_id_reference *reference = TAG_BLOCK_GET_ELEMENT(&database_entry->parent_ids, parent_id_index, tag_database_unique_id_reference);

						reference->unique_id_index = unique_id_indices[*parent_id];
					}

					if (!tag_block_resize(&database_entry->child_ids, entry.child_ids.size()))
					{
						success = false;
						break;
					}

					std::set<CString>::const_iterator id_iter;
					long child_id_index;

					for (id_iter = entry.child_ids.begin(), child_id_index = 0; id_iter != entry.child_ids.end(); ++id_iter, child_id_index++)
					{
						tag_database_unique_id_reference *reference = TAG_BLOCK_GET_ELEMENT(&database_entry->child_ids, child_id_index, tag_database_unique_id_reference);

						reference->unique_id_index = unique_id_indices[*id_iter];
					}
				}
			}
		}
		else
		{
			success = false;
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

		// the files that are in the old index only, or differ
		tag_file_indices_difference_new(&tag_changes, tag_file_index, m_tag_file_index);

		while (tag_file_indices_difference_next(&tag_changes, &tag_file))
		{
			c_tag_description tag_desc(tag_file.group_tag, CString(tag_file.name));

			if (tag_desc.group_tag != tag_changes.old_file.group_tag || tag_desc.name != tag_changes.old_file.name)
			{
				mark_tag_as_missing(tag_desc);
			}
		}
	}

	{
		tag_file_indices_difference tag_changes;
		tag_file_index_file tag_file;
		long size;

		progress_new("Building tag dependency database");
		tag_file_indices_difference_new(&tag_changes, m_tag_file_index, tag_file_index);
		size = tag_file_index_size(tag_file_index);

		while (tag_file_indices_difference_next(&tag_changes, &tag_file))
		{
			string_id_reset();
			progress_update_with_description(tag_changes.new_iterator.offset, size, tag_file.name);

			c_tag_description tag_desc(tag_file.group_tag, CString(tag_file.name));

			if (tag_desc.group_tag == tag_changes.old_file.group_tag && tag_desc.name == tag_changes.old_file.name)
			{
				update_tag(tag_desc);
			}
			else
			{
				add_tag_recursive(CString(""), tag_desc);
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

void tag_database::get_referrent_tags(c_tag_description const &description, std::deque<c_tag_description> *out_referrent_tags) const
{
	match_assert(THIS_FILE, 1218, out_referrent_tags);

	CString unique_id = find_unique_id(description);

	if (!unique_id.IsEmpty())
	{
		tag_entry const *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<CString>::const_iterator iter;
			std::set<CString>::const_iterator end = entry->parent_ids.end();

			for (iter = entry->parent_ids.begin(); iter != end; ++iter)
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

tag_entry *tag_database::find_tag_entry(CString unique_id) const
{
	tag_entry *entry = NULL;
	std::map<CString, tag_entry>::const_iterator iter = m_entries.find(unique_id);

	if (iter != m_entries.end())
	{
		entry = const_cast<tag_entry *>(&iter->second);
	}

	return entry;
}

CString tag_database::find_unique_id(c_tag_description const &description) const
{
	CString unique_id;
	std::map<c_tag_description, CString>::const_iterator iter = m_unique_ids.find(description);

	if (iter != m_unique_ids.end())
	{
		unique_id = iter->second;
	}

	return unique_id;
}

bool tag_database::add_tag_internal(CString parent_id, c_tag_description const &description)
{
	bool result = false;

	if (!description.name.IsEmpty())
	{
		CString unique_id = find_unique_id(description);

		result = unique_id.IsEmpty();

		if (unique_id.IsEmpty())
		{
			tag_entry *entry;

			{
				system_unique_identifier identifier;

				system_unique_identifier_get(&identifier);
				system_unique_identifier_to_string(&identifier, unique_id.GetBuffer(MAXIMUM_UNIQUE_ID_LENGTH), MAXIMUM_UNIQUE_ID_LENGTH);
				unique_id.ReleaseBuffer();
			}

			m_unique_ids[description] = unique_id;
			m_entries[unique_id].unique_id = unique_id;

			entry = find_tag_entry(unique_id);
			entry->group_tag = description.group_tag;
			entry->name = description.name;
		}
		else
		{
			result = find_tag_entry(unique_id)->missing;
		}

		update_tag_missing_status(unique_id);

		if (!parent_id.IsEmpty() && parent_id != unique_id)
		{
			tag_entry *entry = find_tag_entry(unique_id);

			entry->parent_ids.insert(parent_id);
			entry = find_tag_entry(parent_id);
			entry->child_ids.insert(unique_id);
		}
	}

	return result;
}

static bool should_resolve_tag(void *context, unsigned long group_tag, char const *name)
{
	return tag_group_get(group_tag) != NULL;
}

void tag_database::add_tag_recursive(CString parent_id, c_tag_description const &description)
{
	if (add_tag_internal(parent_id, description) && tag_file_exists(description.group_tag, description.name))
	{
		CString unique_id = find_unique_id(description);
		std::set<c_tag_description> references;
		std::set<c_tag_description> missing_references;

		get_dependent_tag_references(description.name, description.group_tag, &references, &missing_references, should_resolve_tag, NULL, 1);
		references.insert(missing_references.begin(), missing_references.end());

		std::set<c_tag_description>::iterator iterator;
		std::set<c_tag_description>::iterator end = references.end();

		for (iterator = references.begin(); iterator != end; ++iterator)
		{
			add_tag_recursive(unique_id, *iterator);
		}
	}
}

void tag_database::update_tag(c_tag_description const &description)
{
	CString unique_id = find_unique_id(description);

	if (!unique_id.IsEmpty())
	{
		tag_entry *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<c_tag_description> immediate_child_tags;
			std::set<c_tag_description> missing_references;

			get_dependent_tag_references(description.name, description.group_tag, &immediate_child_tags, &missing_references, should_resolve_tag, NULL, 1);

			{
				std::set<CString> orphaned_tag_ids;

				orphaned_tag_ids.swap(entry->child_ids);
				immediate_child_tags.insert(missing_references.begin(), missing_references.end());

				std::set<c_tag_description>::iterator iter;
				std::set<c_tag_description>::iterator end;

				end = immediate_child_tags.end();

				for (iter = immediate_child_tags.begin(); iter != end; ++iter)
				{
					add_tag_internal(unique_id, *iter);

					CString child_id = find_unique_id(*iter);

					if (!child_id.IsEmpty())
					{
						orphaned_tag_ids.erase(child_id);
					}
					else
					{
						match_vwarn(THIS_FILE, 1553, false, NULL);
					}
				}

				std::set<CString>::iterator id_iterator;
				std::set<CString>::iterator id_end;

				id_end = orphaned_tag_ids.end();

				for (id_iterator = orphaned_tag_ids.begin(); id_iterator != id_end; ++id_iterator)
				{
					CString child_id = *id_iterator;

					if (!child_id.IsEmpty() && child_id != unique_id)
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
		match_vwarn(THIS_FILE, 1590, false, NULL);
	}
}

void tag_database::mark_tag_as_missing(c_tag_description const &description)
{
	CString unique_id = find_unique_id(description);

	if (!unique_id.IsEmpty())
	{
		tag_entry *entry = find_tag_entry(unique_id);

		if (entry)
		{
			std::set<CString> orphaned_child_list;
			std::set<CString>::iterator iter;
			std::set<CString>::iterator end;

			entry->child_ids.swap(orphaned_child_list);

			end = orphaned_child_list.end();

			for (iter = orphaned_child_list.begin(); iter != end; ++iter)
			{
				CString child_id = *iter;

				if (!child_id.IsEmpty() && child_id != unique_id)
				{
					tag_entry *child = find_tag_entry(child_id);

					if (child)
					{
						child->parent_ids.erase(unique_id);
					}
				}
			}
		}

		update_tag_missing_status(unique_id);
	}
}

static void add_tag_entry(std::pair<CString const, tag_entry> const &entry)
{
	CString entry_name(tag_name_strip_path(entry.second.name));

	entry_name += ".";
	entry_name += tag_group_get(entry.second.group_tag)->name;
	file_name_to_tag_entry_map.insert(std::pair<CString, tag_entry const *>(entry_name, &entry.second));
}

void tag_database::reset_file_lookup_map()
{
	file_name_to_tag_entry_map.clear();
	std::for_each(m_entries.begin(), m_entries.end(), add_tag_entry);
}

static void fix_tag_name(char *name, bool *changed)
{
	CAtlRegExp<> valid_tag_name_exp;

	valid_tag_name_exp.Parse("{![\\=a-z0-9_\\\\]}+");

	CAtlREMatchContext<> mc;
	char *next = name;

	while (*next)
	{
		valid_tag_name_exp.Match(next, &mc, (char const **)&next);

		if (*next == '.' || !*next)
		{
			break;
		}

		*changed = true;

		switch (*next)
		{
		case ' ':
		case '-':
			*next = '_';
			break;

		default:
			match_vwarn(THIS_FILE, 1703, false, NULL);
			break;
		}
	}
}

void tag_database::get_invalid_tag_references(std::deque<c_tag_description> *out_invalid_references) const
{
	std::set<CString>::const_iterator iter;
	std::set<CString>::const_iterator end = m_missing_ids.end();

	for (iter = m_missing_ids.begin(); iter != end; ++iter)
	{
		tag_entry const *entry = find_tag_entry(*iter);

		if (entry)
		{
			match_vwarn(THIS_FILE, 1745, !tag_file_exists(entry->group_tag, entry->name), NULL);

			if (!tag_file_exists(entry->group_tag, entry->name) && !entry->parent_ids.empty())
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
		CString new_tag_name(tag_name_strip_path(entry->name));
		std::pair<std::multimap<CString, tag_entry const *>::iterator, std::multimap<CString, tag_entry const *>::iterator> fixup_range;
		bool fixed_name;

		if (new_tag_name.Find('.') == NONE)
		{
			new_tag_name += ".";
			new_tag_name += tag_group_get(entry->group_tag)->name;
		}

		fix_tag_name(new_tag_name.GetBuffer(MAX_PATH), &fixed_name);
		fixup_range = file_name_to_tag_entry_map.equal_range(new_tag_name);

		for (; fixup_range.first != fixup_range.second; ++fixup_range.first)
		{
			if (!fixup_range.first->second->missing)
			{
				out_names->push_back(fixup_range.first->second->name);
			}
		}
	}
}

void tag_database::update_tag_missing_status(CString unique_id)
{
	tag_entry *entry = find_tag_entry(unique_id);

	if (entry)
	{
		entry->missing = !tag_file_exists(entry->group_tag, entry->name);

		if (entry->missing)
		{
			m_missing_ids.insert(unique_id);
		}
		else
		{
			m_missing_ids.erase(unique_id);
		}
	}
}

void tag_database::check_out_tags_for_renaming(c_tag_description const &description, std::deque<c_tag_description> *checked_out_tags, std::set<c_tag_description> *failed_tags)
{
	std::deque<c_tag_description> referrent_tags;
	long index;
	long count;

	get_referrent_tags(description, &referrent_tags);
	count = referrent_tags.size();

	for (index = 0; index < count; index++)
	{
		c_tag_description const &referrent_tag = referrent_tags[index];
		boost::shared_ptr<tag_source_safe_object> object = tag_source_safe_object_get_from_name_and_group(referrent_tag.name, referrent_tag.group_tag);

		object->sync();

		if (object->exists())
		{
			bool failed;

			if (object->can_check_out())
			{
				bool checked_out = object->check_out();

				failed = !checked_out;

				if (checked_out)
				{
					checked_out_tags->push_back(referrent_tag);
					failed_tags->erase(referrent_tag);
					failed = false;
				}
			}
			else
			{
				failed = !object->is_checked_out_to_me();
			}

			if (failed)
			{
				failed_tags->insert(referrent_tag);
			}
		}
	}
}

bool tag_database::update_tag_references(c_tag_description const &old_description, c_tag_description const &new_description)
{
	std::deque<c_tag_description> referrent_tags;
	long index;
	long count;

	get_referrent_tags(old_description, &referrent_tags);
	count = referrent_tags.size();

	for (index = 0; index < count; index++)
	{
		c_tag_description const &referrent_tag = referrent_tags.at(index);

		if (!tag_file_read_only(referrent_tag.group_tag, referrent_tag.name))
		{
			long tag_index = tags_interface::tag_open(referrent_tag.group_tag, referrent_tag.name);

			if (tag_index != NONE)
			{
				recursive_field_iterator field_iter(tag_index);

				field_iter.add_scan_type(_field_tag_reference);

				while (field_iter.next())
				{
					tag_reference *reference = (tag_reference *)field_iter.get().address;

					if (reference->group_tag == old_description.group_tag && old_description.name.CompareNoCase(reference->name) == 0)
					{
						tag_reference_set(reference, new_description.group_tag, new_description.name);
					}
				}

				if (tags_interface::tag_save(tag_index))
				{
					update_tag(referrent_tag);
				}

				tags_interface::tag_close(tag_index);
			}
		}
	}

	return true;
}

void tag_database::refresh_tag(c_tag_description const &description, CString unique_id)
{
	tag_entry *entry = find_tag_entry(unique_id);

	if (entry && entry->parent_ids.empty())
	{
		m_unique_ids.erase(description);
		m_entries.erase(unique_id);
	}
}

void tag_database::rename_tag_reference(c_tag_description const &old_description, c_tag_description const &new_description)
{
	update_tag_references(old_description, new_description);
	refresh_tag(old_description, find_unique_id(old_description));
}

void tag_database::remove_tag_reference(c_tag_description const &description)
{
	CString unique_id = find_unique_id(description);

	if (!unique_id.IsEmpty())
	{
		c_tag_description null_description(NONE, CString(""));

		update_tag_references(description, null_description);
		refresh_tag(description, unique_id);
	}
}
