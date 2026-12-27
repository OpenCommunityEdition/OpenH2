/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

/* ---------- constants */

#define THIS_FILE ".\\tags_interface.cpp"

enum
{
	MAXIMUM_TAG_RELOAD_FAILURES = 100
};

/* ---------- types */

/* Who wants to know when a tag changes. */
struct tag_notify_proxy
{
	void (*notify)(void *user_data, long tag_index, long message);
	void *user_data;
};

/* The copy of a tag that tag_hold keeps. */
struct held_tag_block
{
	held_tag_block()
	{
		csmemset(&block, 0, sizeof(block));
	}

	~held_tag_block()
	{
		if (block.count && block.address)
		{
			tag_block_delete_all_elements(&block);
		}
	}

	tag_block block;
};

typedef std::map<long, long> tag_reference_count_map_type;
typedef std::map<long, held_tag_block> held_tag_map_type;
typedef std::map<long, s_file_last_modification_date> tag_modification_date_map_type;
typedef std::multimap<long, tag_notify_proxy> tag_notify_map_type;

typedef std::set<std::pair<long, long> > pending_tag_notification_set_type;

/* goes from the first to the last of a pair of iterators */
struct tag_notify_iterator
{
	tag_notify_iterator(std::pair<tag_notify_map_type::iterator, tag_notify_map_type::iterator> const &range) :
		current(range.first),
		last(range.second)
	{
	}

	tag_notify_map_type::iterator current;
	tag_notify_map_type::iterator last;
};

/* ---------- prototypes */

static void send_tag_notification(long tag_index, long message);
static void tags_interface_forget_open_tags();
static bool tag_get_last_modification_date(long tag_index, s_file_last_modification_date *date);
static void tag_update_modification_date(long tag_index);

/* tag_files */
long tag_reload(unsigned long group_tag, char const *name);

/* ---------- globals */

std::map<long, long> tag_reference_count_map;
std::map<long, long> tag_weak_reference_count_map;
std::map<long, held_tag_block> held_tag_map;
std::set<long> modified_tag_set;
std::map<long, long> tag_reload_failure_count_map;
static long tag_notification_suspend_count = 0;
static pending_tag_notification_set_type pending_tag_notifications;
std::map<long, s_file_last_modification_date> tag_modification_date_map;
std::multimap<long, tag_notify_proxy> tag_notify_map;

/* ---------- inline code */

inline bool operator==(tag_notify_proxy const &a, tag_notify_proxy const &b)
{
	return a.notify == b.notify && a.user_data == b.user_data;
}

/* ---------- code */

void tags_interface::dispose()
{
	tags_interface_forget_open_tags();
}

long tags_interface::tag_loaded(unsigned long group_tag, char const *name)
{
	return ::tag_loaded(group_tag, name);
}

bool tags_interface::tag_is_read_only(long tag_index)
{
	return tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
}

tag_group const *tags_interface::find_tag_group(char const *name)
{
	tag_group const *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (strcmp(group->name, name) == 0)
		{
			return group;
		}
	}

	return NULL;
}

long tags_interface::tag_open_count()
{
	return tag_reference_count_map.size();
}

bool tags_interface::tag_get_open_tags(long *tag_indices, long maximum_count)
{
	long count = 0;

	for (tag_reference_count_map_type::iterator i = tag_reference_count_map.begin(), end = tag_reference_count_map.end(); i != end && count < maximum_count; i++)
	{
		tag_indices[count++] = i->first;
	}

	return tag_reference_count_map.size() >= maximum_count;
}

/* while notifications are suspended, they are collected */
static void send_tag_notification(long tag_index, long message)
{
	if (tag_notification_suspend_count > 0)
	{
		pending_tag_notifications.insert(std::pair<long, long>(tag_index, message));
	}
	else
	{
		tag_notify_iterator i(tag_notify_map.equal_range(tag_index));

		while (i.current != i.last)
		{
			tag_notify_map_type::iterator current = i.current++;

			current->second.notify(current->second.user_data, tag_index, message);
		}
	}
}

void tags_interface::suspend_notifications()
{
	tag_notification_suspend_count++;
}

static __forceinline void send_tag_notifications(std::pair<pending_tag_notification_set_type::iterator, pending_tag_notification_set_type::iterator> range)
{
	for (pending_tag_notification_set_type::iterator i = range.first; i != range.second; ++i)
	{
		send_tag_notification(i->first, i->second);
	}
}

void tags_interface::resume_notifications()
{
	if (--tag_notification_suspend_count <= 0)
	{
		send_tag_notifications(std::pair<pending_tag_notification_set_type::iterator, pending_tag_notification_set_type::iterator>(pending_tag_notifications.begin(), pending_tag_notifications.end()));
		pending_tag_notifications.clear();
	}
}

void tags_interface::tag_reload(long tag_index)
{
	if (tag_index != NONE)
	{
		if (::tag_reload(tag_get_group_tag(tag_index), tag_get_name(tag_index)) != NONE)
		{
			tag_update_modification_date(tag_index);
			tag_set_modified(tag_index, false);
			send_tag_notification(tag_index, _tag_notify_reloaded);
		}
		else
		{
			tag_reload_failure_count_map[tag_index]++;

			if (tag_reload_failure_count_map[tag_index] > MAXIMUM_TAG_RELOAD_FAILURES)
			{
				tag_update_modification_date(tag_index);
			}
		}
	}
}

bool tags_interface::tag_get_modified(long tag_index)
{
	return modified_tag_set.find(tag_index) != modified_tag_set.end();
}

void tags_interface::tag_remove_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data)
{
	if (tag_index != NONE)
	{
		std::pair<tag_notify_map_type::iterator, tag_notify_map_type::iterator> range = tag_notify_map.equal_range(tag_index);
		tag_notify_proxy proxy = { callback, user_data };
		tag_notify_map_type::iterator i = std::find_if(range.first, range.second, std::bind1st(std::equal_to<tag_notify_map_type::value_type>(), tag_notify_map_type::value_type(tag_index, proxy)));

		if (i != range.second)
		{
			tag_notify_map.erase(i);
		}
	}
}

long tags_interface::tag_new(unsigned long group_tag, char const *name)
{
	long tag_index = ::tag_new(group_tag, name);

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
	}

	return tag_index;
}

long tags_interface::tag_open(unsigned long group_tag, char const *path)
{
	long tag_index = tag_load(group_tag, path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
		tag_update_modification_date(tag_index);
	}

	return tag_index;
}

long tags_interface::tag_open_weak(unsigned long group_tag, char const *name)
{
	long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));

	if (tag_index != NONE)
	{
		tag_weak_reference_count_map[tag_index]++;
		tag_update_modification_date(tag_index);
	}

	return tag_index;
}

void tags_interface::tag_close(long tag_index)
{
	if (tag_index != NONE)
	{
		long reference_count = --tag_reference_count_map[tag_index];
		long weak_reference_count = tag_weak_reference_count_map[tag_index];

		if (reference_count <= 0)
		{
			if (weak_reference_count > 0)
			{
				tag_reload(tag_index);
			}
			else
			{
				tag_unload(tag_index);
				send_tag_notification(tag_index, _tag_notify_closed);
				tag_notify_map.erase(tag_index);
				tag_modification_date_map.erase(tag_index);
			}

			held_tag_map.erase(tag_index);
			tag_reference_count_map.erase(tag_index);
		}
	}
}

void tags_interface::tag_close_weak(long tag_index)
{
	if (tag_index != NONE)
	{
		long reference_count = tag_reference_count_map[tag_index];
		long weak_reference_count = --tag_weak_reference_count_map[tag_index];

		if (reference_count <= 0)
		{
			if (weak_reference_count <= 0)
			{
				tag_unload(tag_index);
				send_tag_notification(tag_index, _tag_notify_closed);
				tag_notify_map.erase(tag_index);
				tag_weak_reference_count_map.erase(tag_index);
				tag_modification_date_map.erase(tag_index);
			}

			tag_reference_count_map.erase(tag_index);
		}
	}
}

void tags_interface::tag_add_reference(long tag_index)
{
	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
	}
}

void tags_interface::tag_add_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data)
{
	if (tag_index != NONE)
	{
		tag_notify_proxy proxy = { callback, user_data };

		tag_notify_map.insert(tag_notify_map_type::value_type(tag_index, proxy));
	}
}

void tags_interface::tag_set_modified(long tag_index, bool modified)
{
	if (modified)
	{
		modified_tag_set.insert(tag_index);
		send_tag_notification(tag_index, _tag_notify_modified);
	}
	else
	{
		modified_tag_set.erase(tag_index);
	}
}

bool tags_interface::tag_save(long tag_index, char const *name)
{
	bool saved = false;

	if (tag_index != NONE)
	{
		if (!name || csstricmp(name, tag_get_name(tag_index)) == 0 || tag_rename_open_tag(tag_index, name))
		{
			send_tag_notification(tag_index, _tag_notify_saving);
			saved = ::tag_save(tag_index);

			if (saved)
			{
				tag_update_modification_date(tag_index);
				tag_set_modified(tag_index, false);
				send_tag_notification(tag_index, _tag_notify_saved);
			}
		}
	}

	return saved;
}

void tags_interface::tag_hold(long tag_index)
{
	tag_block *held_block = &held_tag_map[tag_index].block;
	tag_block *root_block = tag_get_root_block(tag_index);

	if (held_block->count)
	{
		tag_block_delete_all_elements(held_block);
	}
	else
	{
		tag_block_initialize(held_block, root_block->definition);
	}

	duplicate_recursive_tag_block_elements(root_block, held_block);
}

bool tags_interface::tag_fetch(long tag_index)
{
	held_tag_map_type::iterator i = held_tag_map.find(tag_index);
	bool result = false;

	if (i != held_tag_map.end())
	{
		tag_block *held_block = &i->second.block;
		tag_block *root_block = tag_get_root_block(tag_index);

		if (held_block->count)
		{
			tag_block old_block;

			tag_block_initialize(&old_block, root_block->definition);
			tag_block_move(&old_block, root_block);

			if (duplicate_recursive_tag_block_elements(held_block, root_block))
			{
				tag_block_delete_all_elements(&old_block);
				tag_set_modified(tag_index, true);
				result = true;
			}
			else
			{
				tag_block_move(root_block, &old_block);
			}
		}
	}

	return result;
}

/* loads the open tags again whose files somebody else has written */
static __forceinline void reload_changed_tags(tag_modification_date_map_type::iterator end, tag_modification_date_map_type::iterator i)
{
	for (; i != end; ++i)
	{
		long tag_index = i->first;
		s_file_last_modification_date known_date = i->second;
		s_file_last_modification_date date;

		if (tag_get_last_modification_date(tag_index, &date) && file_compare_last_modification_dates(&known_date, &date) < 0)
		{
			tags_interface::tag_reload(tag_index);
		}
	}
}

void tags_interface_reload_changed_tags()
{
	reload_changed_tags(tag_modification_date_map.end(), tag_modification_date_map.begin());
}

/* ---------- private code */

static bool tag_get_last_modification_date(long tag_index, s_file_last_modification_date *date)
{
	bool result = false;
	s_file_reference tag_file_reference;

	if (tag_file_get_file_reference(&tag_file_reference, tag_get_group_tag(tag_index), tag_get_name(tag_index)) && file_get_last_modification_date(&tag_file_reference, date))
	{
		result = true;
	}

	return result;
}

static void tag_update_modification_date(long tag_index)
{
	s_file_last_modification_date tag_modification_date;

	if (tag_get_last_modification_date(tag_index, &tag_modification_date))
	{
		tag_modification_date_map[tag_index] = tag_modification_date;
	}
	else
	{
		tag_modification_date_map.erase(tag_index);
	}

	tag_reload_failure_count_map.erase(tag_index);
}

bool tag_rename_open_tag(long tag_index, char const *new_tag_name)
{
	bool renamed = tag_rename(tag_index, new_tag_name);

	if (renamed)
	{
		tag_update_modification_date(tag_index);
	}

	return renamed;
}

/* an editor is about to end: all tags should be closed */
static void tags_interface_forget_open_tags()
{
	held_tag_map.clear();

	for (tag_reference_count_map_type::iterator open_tag_iter = tag_reference_count_map.begin(), end = tag_reference_count_map.end(); open_tag_iter != end; open_tag_iter++)
	{
		long tag_index = open_tag_iter->first;

		if (open_tag_iter->second > 0)
		{
			match_vwarn(THIS_FILE, 146, false, NULL);
			error(_error_silent, "### WARNING: '%s.%s' is still open", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
		}
	}

	tag_reference_count_map.clear();

	for (tag_reference_count_map_type::iterator open_tag_iter = tag_weak_reference_count_map.begin(), end = tag_weak_reference_count_map.end(); open_tag_iter != end; open_tag_iter++)
	{
		long tag_index = open_tag_iter->first;

		if (open_tag_iter->second > 0)
		{
			match_vwarn(THIS_FILE, 160, false, NULL);
			error(_error_silent, "### WARNING: '%s.%s' is still referenced", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
		}
	}

	tag_weak_reference_count_map.clear();
}
