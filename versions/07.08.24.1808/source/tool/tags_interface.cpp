/* 2007 has two copies of this file: h2guerilla\tags_interface.cpp, in guerilla and sapien, and an older one in tool, guerilla\tags_interface.cpp. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"

/* the order of the temporaries in std::_Tree::erase, in sapien, depends on the number of declarations in front: these two headers were chosen because their number fits, nothing else shows them */
#include "guerilla/tag_utilities.h"
#include "scenario/scenario.h"

#include <algorithm>
#include <functional>
#include <list>
#include <map>
#include <set>
#include <windows.h>

/* ---------- constants */

#if defined(TOOL_BUILD)
#define THIS_FILE "..\\guerilla\\tags_interface.cpp"
#elif defined(SAPIEN_BUILD)
#define THIS_FILE "e:\\h2v\\main\\source\\h2guerilla\\tags_interface.cpp"
#else
#define THIS_FILE ".\\tags_interface.cpp"
#endif

enum
{
	MAXIMUM_TAG_RELOAD_FAILURES = 100
};

/* what display_assert() and the checks of the tags raise while their flags are set */
#define ASSERTION_FAILED_EXCEPTION_CODE 0xC0000001
#define INVALID_FLAGS_EXCEPTION_CODE 0xC1000011

/* ---------- types */

/* Who wants to know when a tag changes. */
struct tag_notify_proxy
{
	tag_notify_proxy(void (*notify)(void *user_data, long tag_index, long message), void *user_data) :
		notify(notify),
		user_data(user_data)
	{
	}

	bool operator==(tag_notify_proxy const &other) const
	{
		return notify == other.notify && user_data == other.user_data;
	}

	void send(long tag_index, tags_interface::e_tag_notification message) const
	{
		notify(user_data, tag_index, message);
	}

	void (*notify)(void *user_data, long tag_index, long message);
	void *user_data;
};

/* The copy of a tag that tag_hold keeps. */
class c_wrapped_tag_block
{
public:
	c_wrapped_tag_block()
	{
		csmemset(&block, 0, sizeof(block));
	}

	~c_wrapped_tag_block()
	{
		if (block.count && block.offset_from_base_address != NONE)
		{
			tag_block_delete_all_elements(&block);
		}
	}

	tag_block block;
};

#ifdef TOOL_BUILD
#define COMPARE_TAG_INDICES std::less<long>
#else
struct ltlong
{
	bool operator()(long a, long b) const
	{
		return a < b;
	}
};

#define COMPARE_TAG_INDICES ltlong
#endif

typedef std::map<long, long, COMPARE_TAG_INDICES> tag_reference_count_map_type;
typedef std::map<long, c_wrapped_tag_block, COMPARE_TAG_INDICES> held_tag_map_type;
typedef std::map<long, s_file_last_modification_date, COMPARE_TAG_INDICES> tag_modification_date_map_type;
typedef std::multimap<long, tag_notify_proxy> tag_notify_map_type;

typedef std::set<std::pair<long, tags_interface::e_tag_notification> > pending_tag_notification_set_type;

#ifndef TOOL_BUILD
/* as in tag_files/tag_groups.cpp */
enum
{
	_tag_instance_for_editing = 0,
	_tag_instance_read_only,
	_tag_instance_orphan,
	_tag_instance_loading,
	_tag_instance_failed_to_load,
	_tag_instance_postprocessed,
	_tag_instance_marked_for_reload,
	NUMBER_OF_TAG_INSTANCE_STATES
};

struct tag_instance_datum :
	s_datum_header
{
	word flags;
	char *name;
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
	bool states[NUMBER_OF_TAG_INSTANCE_STATES];
	unsigned long checksum;
	tag_block root_block;
	long next;
};
#endif

/* ---------- prototypes */

static void send_tag_notification(long tag_index, tags_interface::e_tag_notification message);
static void tags_interface_forget_open_tags();
static bool tag_get_last_modification_date(long tag_index, s_file_last_modification_date *date);
static void tag_update_modification_date(long tag_index);

#ifdef TOOL_BUILD
bool tag_rename_open_tag(long tag_index, char const *new_tag_name);
#else
/* whether the editor lets the user work with tags of this group: sapien always says yes, guerilla has a list; the name is a guess */
bool editor_can_open_tag_group(unsigned long group_tag);
#endif

/* tag_files */
long tag_reload(unsigned long group_tag, char const *name);

/* ---------- globals */

#ifndef TOOL_BUILD
extern s_data_array *tag_instances;
extern bool g_raise_exception_on_assert;
#endif

tag_reference_count_map_type tag_reference_count_map;
tag_reference_count_map_type tag_weak_reference_count_map;
held_tag_map_type held_tag_map;
std::set<long> modified_tag_set;
tag_reference_count_map_type tag_reload_failure_count_map;
static long tag_notification_suspend_count = 0;
static pending_tag_notification_set_type pending_tag_notifications;
tag_modification_date_map_type tag_modification_date_map;
tag_notify_map_type tag_notify_map;

#ifndef TOOL_BUILD
/* behind the maps: the class of its iterator makes the compiler write the functions of tag_notify_map_type */
typedef std::list<tag_notify_map_type::const_iterator> tag_notify_handler_list_type;
#endif

/* ---------- code */

#ifdef SAPIEN_BUILD
/* what guerilla refuses for all tags but those of maps (its versions: 0x567f50, 0x568000, 0x568120), sapien allows; maybe from a file of their own. All names are guesses, as are the
   parameters of the last two, which nothing calls. */
bool editor_can_open_tag_group(unsigned long group_tag)
{
	return true;
}

bool editor_can_open_tag_file(char const *extension)
{
	return true;
}

bool editor_can_edit_field(void const *field)
{
	return true;
}
#endif

void tags_interface::initialize()
{
}

void tags_interface::dispose()
{
	tags_interface_forget_open_tags();
}

/* while notifications are suspended, they are collected */
static void send_tag_notification(long tag_index, tags_interface::e_tag_notification message)
{
	if (tag_notification_suspend_count > 0)
	{
		pending_tag_notifications.insert(std::make_pair(tag_index, message));
	}
	else
	{
#ifdef TOOL_BUILD
		std::pair<tag_notify_map_type::const_iterator, tag_notify_map_type::const_iterator> range = tag_notify_map.equal_range(tag_index);

		while (range.first != range.second)
		{
			tag_notify_map_type::const_iterator old_iter = range.first;

			++range.first;
			(*old_iter).second.send(tag_index, message);
		}
#else
		/* a handler may remove itself and others: each is looked for again before it is called */
		tag_notify_handler_list_type tag_notify_handlers;

		{
			std::pair<tag_notify_map_type::const_iterator, tag_notify_map_type::const_iterator> range = tag_notify_map.equal_range(tag_index);

			while (range.first != range.second)
			{
				tag_notify_map_type::const_iterator old_iter = range.first;

				tag_notify_handlers.push_back(range.first);
				++range.first;
			}
		}

		for (tag_notify_handler_list_type::iterator list_iter = tag_notify_handlers.begin(); list_iter != tag_notify_handlers.end(); ++list_iter)
		{
			std::pair<tag_notify_map_type::const_iterator, tag_notify_map_type::const_iterator> range = tag_notify_map.equal_range(tag_index);

			while (range.first != range.second)
			{
				if (*list_iter == range.first)
				{
					(**list_iter).second.send(tag_index, message);
					break;
				}

				++range.first;
			}
		}
#endif
	}
}

/* an editor is about to end: all tags should be closed */
static void tags_interface_forget_open_tags()
{
	match_line_base(188);

	held_tag_map.clear();

	tag_reference_count_map_type::const_iterator end = tag_reference_count_map.end();
	tag_reference_count_map_type::const_iterator open_tag_iter;

	for (open_tag_iter = tag_reference_count_map.begin(); open_tag_iter != end; ++open_tag_iter)
	{
		long tag_index = open_tag_iter->first;

		if (open_tag_iter->second > 0)
		{
#ifdef TOOL_BUILD
			match_vwarn(THIS_FILE, 146, false, NULL);
			error(_error_silent, "### WARNING: '%s.%s' is still open", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
#else
			match_vwarn(THIS_FILE, __LINE__Var + 12, false, NULL);
			error(_error_silent, c_string_resource(4098).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide());
#endif
		}
	}

	tag_reference_count_map.clear();
	end = tag_weak_reference_count_map.end();

	for (open_tag_iter = tag_weak_reference_count_map.begin(); open_tag_iter != end; ++open_tag_iter)
	{
		long tag_index = open_tag_iter->first;

		if (open_tag_iter->second > 0)
		{
#ifdef TOOL_BUILD
			match_vwarn(THIS_FILE, 160, false, NULL);
			error(_error_silent, "### WARNING: '%s.%s' is still referenced", tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
#else
			match_vwarn(THIS_FILE, __LINE__Var + 26, false, NULL);
			error(_error_silent, c_string_resource(4099).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(tag_group_get(tag_get_group_tag(tag_index))->name).get_wide());
#endif
		}
	}

	tag_weak_reference_count_map.clear();
}

long tags_interface::tag_loaded(unsigned long group_tag, char const *name)
{
	return ::tag_loaded(group_tag, name);
}

#ifdef TOOL_BUILD
bool tag_rename_open_tag(long tag_index, char const *new_tag_name)
{
	bool renamed = tag_rename(tag_index, new_tag_name);

	if (renamed)
	{
		tag_update_modification_date(tag_index);
	}

	return renamed;
}
#else
bool tag_rename_open_tag(long tag_index, wchar_t const *new_tag_name)
{
	match_line_base(234);
	char new_tag_name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, new_tag_name, -1, new_tag_name_char, sizeof(new_tag_name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, __LINE__Var + 4, false);
	}

	bool renamed = tag_rename(tag_index, new_tag_name_char);

	return renamed;
}
#endif

#ifdef TOOL_BUILD
long tags_interface::tag_new(unsigned long group_tag, char const *name)
{
	long tag_index = ::tag_new(group_tag, name);

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
	}

	return tag_index;
}
#else
long tags_interface::tag_new(unsigned long group_tag, wchar_t const *name)
{
	match_line_base(251);
	char path_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, path_char, sizeof(path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, __LINE__Var + 4, false);
	}

	long tag_index = ::tag_new(group_tag, path_char);

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
	}

	return tag_index;
}
#endif

long tags_interface::tag_open_count()
{
	return tag_reference_count_map.size();
}

bool tags_interface::tag_get_open_tags(long *tag_indices, long maximum_count)
{
	tag_reference_count_map_type::const_iterator end = tag_reference_count_map.end();
	tag_reference_count_map_type::const_iterator open_tag_iter;
	long index;

	for (open_tag_iter = tag_reference_count_map.begin(), index = 0; open_tag_iter != end && index < maximum_count; index++, ++open_tag_iter)
	{
		tag_indices[index] = open_tag_iter->first;
	}

	return tag_reference_count_map.size() >= maximum_count;
}

#ifdef TOOL_BUILD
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
#else
long tags_interface::tag_open(unsigned long group_tag, wchar_t const *path)
{
	match_line_base(290);
	long tag_index;

	if (!editor_can_open_tag_group(group_tag))
	{
		return NONE;
	}

	g_raise_exception_on_assert = true;

	__try
	{
		char path_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, path_char, sizeof(path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, __LINE__Var + 14, false);
		}

		tag_index = tag_load(group_tag, path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));
	}
	__except (g_raise_exception_on_assert ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_EXECUTION)
	{
		tag_index = NONE;
	}

	g_raise_exception_on_assert = false;

	if (tag_index != NONE)
	{
		tag_reference_count_map[tag_index]++;
		tag_update_modification_date(tag_index);
	}

	return tag_index;
}
#endif

#ifdef TOOL_BUILD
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
#else
long tags_interface::tag_open_weak(unsigned long group_tag, wchar_t const *name)
{
	match_line_base(327);
	long tag_index;

	if (!editor_can_open_tag_group(group_tag))
	{
		return NONE;
	}

	g_raise_exception_on_assert = true;
	g_invalid_flags_raise_exception = true;

	char path_char[260];
	tag_instance_datum *instance;

	if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, path_char, sizeof(path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, __LINE__Var + 13, false);
	}

	__try
	{
		tag_index = tag_load(group_tag, path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_default_bit));
	}
	__except (g_raise_exception_on_assert || g_invalid_flags_raise_exception ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_EXECUTION)
	{
		if (GetExceptionCode() != ASSERTION_FAILED_EXCEPTION_CODE && GetExceptionCode() != INVALID_FLAGS_EXCEPTION_CODE)
		{
			tag_index = GetExceptionCode();
			match_vwarn(THIS_FILE, __LINE__Var + 26, false, "Unexpected exception type during load");
		}

		/* the tag stays behind half loaded */
		tag_index = ::tag_loaded(group_tag, path_char);
		if (tag_index != NONE)
		{
			instance = (tag_instance_datum *)datum_get(tag_instances, tag_index);
			instance->states[_tag_instance_failed_to_load] = true;
			instance->states[_tag_instance_read_only] = true;
			instance->states[_tag_instance_loading] = false;

			__try
			{
				tag_unload(tag_index);
			}
			__except (g_raise_exception_on_assert || g_invalid_flags_raise_exception ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_EXECUTION)
			{
				tag_index = GetExceptionCode();
				instance->states[_tag_instance_orphan] = true;
			}
		}

		tag_index = NONE;
	}

	g_raise_exception_on_assert = false;
	g_invalid_flags_raise_exception = false;

	if (tag_index != NONE)
	{
		tag_weak_reference_count_map[tag_index]++;
		tag_update_modification_date(tag_index);
	}

	return tag_index;
}
#endif

#ifdef TOOL_BUILD
bool tags_interface::tag_save(long tag_index, char const *name)
{
	bool saved = false;

	if (tag_index != NONE && (!name || csstricmp(name, tag_get_name(tag_index)) == 0 || tag_rename_open_tag(tag_index, name)))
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

	return saved;
}
#else
bool tags_interface::tag_save(long tag_index, wchar_t const *name)
{
	match_line_base(396);
	bool saved = false;
	wchar_t name_wide[260];

	if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(tag_index), -1, name_wide, NUMBEROF(name_wide)))
	{
		match_assert(THIS_FILE, __LINE__Var + 5, false);
	}

	if (tag_index != NONE && (!name || _wcsicmp(name, name_wide) == 0 || tag_rename_open_tag(tag_index, name)))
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

	return saved;
}
#endif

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
	held_tag_map_type::iterator hold_iter = held_tag_map.find(tag_index);
	bool result = false;

	if (hold_iter != held_tag_map.end())
	{
		tag_block *held_block = &hold_iter->second.block;
		tag_block *root_block = tag_get_root_block(tag_index);

		if (held_block->count)
		{
			tag_block safety_block;

			tag_block_initialize(&safety_block, root_block->definition);
			tag_block_move(&safety_block, root_block);

			if (duplicate_recursive_tag_block_elements(held_block, root_block))
			{
				tag_block_delete_all_elements(&safety_block);
				tag_set_modified(tag_index, true);
				result = true;
			}
			else
			{
				tag_block_move(root_block, &safety_block);
			}
		}
	}

	return result;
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

void tags_interface::tag_add_weak_reference(long tag_index)
{
	if (tag_index != NONE)
	{
		tag_weak_reference_count_map[tag_index]++;
	}
}

void tags_interface::tag_reload(long tag_index)
{
	if (tag_index != NONE)
	{
		long new_tag_index = ::tag_reload(tag_get_group_tag(tag_index), tag_get_name(tag_index));

		if (new_tag_index != NONE)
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

void tags_interface::tag_add_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data)
{
	if (tag_index != NONE)
	{
		tag_notify_map.insert(std::make_pair(tag_index, tag_notify_proxy(callback, user_data)));
	}
}

void tags_interface::tag_remove_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data)
{
	if (tag_index != NONE)
	{
		std::pair<tag_notify_map_type::iterator, tag_notify_map_type::iterator> range = tag_notify_map.equal_range(tag_index);
		tag_notify_map_type::iterator iter = std::find_if(range.first, range.second, std::bind1st(std::equal_to<tag_notify_map_type::value_type>(), std::make_pair(tag_index, tag_notify_proxy(callback, user_data))));

		if (iter != range.second)
		{
			tag_notify_map.erase(iter);
		}
	}
}

void tags_interface::suspend_notifications()
{
	tag_notification_suspend_count++;
}

void tags_interface::resume_notifications()
{
	if (--tag_notification_suspend_count <= 0)
	{
		for (pending_tag_notification_set_type::const_iterator iter = pending_tag_notifications.begin(), end = pending_tag_notifications.end(); iter != end; ++iter)
		{
			send_tag_notification(iter->first, iter->second);
		}

		pending_tag_notifications.clear();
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

bool tags_interface::tag_get_modified(long tag_index)
{
	return modified_tag_set.find(tag_index) != modified_tag_set.end();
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

/* loads the open tags again whose files somebody else has written */
void tags_interface_reload_changed_tags()
{
	for (tag_modification_date_map_type::iterator iter = tag_modification_date_map.begin(), end = tag_modification_date_map.end(); iter != end; ++iter)
	{
		long tag_index = iter->first;
		s_file_last_modification_date last_modify_date = iter->second;
		s_file_last_modification_date current_modify_date;

		if (tag_get_last_modification_date(tag_index, &current_modify_date) && file_compare_last_modification_dates(&last_modify_date, &current_modify_date) < 0)
		{
			tags_interface::tag_reload(tag_index);
		}
	}
}

/* ---------- private code */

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
