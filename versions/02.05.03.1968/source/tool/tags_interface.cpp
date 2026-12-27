/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows_debug.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

/* ---------- types */

/* Who wants to know when a tag changes. */
struct tag_notify_proxy
{
	void (*notify)(void *user_data, long tag_index, long message);
	void *user_data;
};

typedef std::map<long, long> tag_reference_count_map_type;
typedef std::multimap<long, tag_notify_proxy> tag_notify_map_type;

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

void send_tag_notification(long tag_index, long message);

/* tag_files/tag_groups.cpp */
long tag_reload(unsigned long group_tag, char const *name, bool *is_part_of_scenario);

/* ---------- globals */

std::map<long, long> tag_reference_count_map;
std::map<long, long> tag_weak_reference_count_map;
std::set<long> modified_tag_set;
std::multimap<long, tag_notify_proxy> tag_notify_map;

/* ---------- inline code */

inline bool operator==(tag_notify_proxy const &a, tag_notify_proxy const &b)
{
	return a.notify == b.notify && a.user_data == b.user_data;
}

/* ---------- code */

bool tags_interface::initialize()
{
	errors_initialize();
	tag_files_open();
	runtime_debug_initialize();

	return true;
}

void tags_interface::dispose()
{
	runtime_debug_dispose();
	tag_files_close();
	errors_dispose();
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

void send_tag_notification(long tag_index, long message)
{
	tag_notify_iterator i(tag_notify_map.equal_range(tag_index));

	while (i.current != i.last)
	{
		tag_notify_map_type::iterator current = i.current++;

		current->second.notify(current->second.user_data, tag_index, message);
	}
}

void tags_interface::tag_reload(long tag_index)
{
	if (tag_index != NONE)
	{
		::tag_reload(tag_get_group_tag(tag_index), tag_get_name(tag_index), NULL);
		send_tag_notification(tag_index, _tag_notify_reloaded);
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
	long tag_index = tag_load(group_tag, path, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
	}

	return tag_index;
}

long tags_interface::tag_open_weak(unsigned long group_tag, char const *name)
{
	long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index != NONE)
	{
		tag_weak_reference_count_map[tag_index]++;
	}

	return tag_index;
}

void tags_interface::tag_close(long tag_index)
{
	if (tag_index != NONE)
	{
		long reference_count = --tag_reference_count_map[tag_index];
		long &weak_reference_count = tag_weak_reference_count_map[tag_index];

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
			}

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
			}

			tag_reference_count_map.erase(tag_index);
		}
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

bool tags_interface::tag_save(long tag_index)
{
	bool saved;

	send_tag_notification(tag_index, _tag_notify_saving);
	saved = ::tag_save(tag_index);

	if (saved)
	{
		tag_set_modified(tag_index, false);
		send_tag_notification(tag_index, _tag_notify_saved);
	}

	return saved;
}
