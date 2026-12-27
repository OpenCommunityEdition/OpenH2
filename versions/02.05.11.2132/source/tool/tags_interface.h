#ifndef __TAGS_INTERFACE_H__
#define __TAGS_INTERFACE_H__
#pragma once

/* ---------- constants */

/* what a notify callback is told */
enum
{
	_tag_notify_modified = 0,
	_tag_notify_reloaded,
	_tag_notify_saving,
	_tag_notify_saved,
	_tag_notify_closed
};

/* ---------- types */

struct tag_group;

/* the open tags of an editor: how often each is open, which are modified and who wants to know about changes */
class tags_interface
{
public:
	static bool initialize();
	static void dispose();

	static long tag_new(unsigned long group_tag, char const *name);
	static long tag_open(unsigned long group_tag, char const *path);
	static long tag_open_weak(unsigned long group_tag, char const *name);
	static void tag_close(long tag_index);
	static void tag_close_weak(long tag_index);
	static void tag_reload(long tag_index);
	static bool tag_save(long tag_index);

	static void tag_set_modified(long tag_index, bool modified);
	static bool tag_get_modified(long tag_index);

	static long tag_open_count();
	static bool tag_get_open_tags(long *tag_indices, long maximum_count);

	static void tag_add_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data);
	static void tag_remove_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data);

	static tag_group const *find_tag_group(char const *name);
};

#endif // __TAGS_INTERFACE_H__
