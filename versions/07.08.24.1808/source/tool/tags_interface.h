#ifndef __TAGS_INTERFACE_H__
#define __TAGS_INTERFACE_H__
#pragma once

/* ---------- types */

struct tag_group;

/* the open tags of an editor: how often each is open, which are modified and who wants to know about changes */
class tags_interface
{
public:
	/* what a notify callback is told */
	enum e_tag_notification
	{
		_tag_notify_modified = 0,
		_tag_notify_reloaded,
		_tag_notify_saving,
		_tag_notify_saved,
		_tag_notify_closed
	};

	static void initialize();
	static void dispose();

	static long tag_loaded(unsigned long group_tag, char const *name);
	static long tag_new(unsigned long group_tag, wchar_t const *name);
	static long tag_open(unsigned long group_tag, wchar_t const *path);
	static long tag_open_weak(unsigned long group_tag, wchar_t const *name);
	static void tag_add_reference(long tag_index); // one more tag_close is needed; the name is a guess
	static void tag_add_weak_reference(long tag_index); // the name is a guess
	static void tag_close(long tag_index);
	static void tag_close_weak(long tag_index);
	static void tag_reload(long tag_index);
	static bool tag_save(long tag_index, wchar_t const *name = NULL); // with a name the tag is renamed first

	static void tag_set_modified(long tag_index, bool modified);
	static bool tag_get_modified(long tag_index);
	static bool tag_is_read_only(long tag_index); // the name is a guess

	static void tag_hold(long tag_index); // keeps a copy of the tag, that tag_fetch brings back
	static bool tag_fetch(long tag_index);

	static long tag_open_count();
	static bool tag_get_open_tags(long *tag_indices, long maximum_count);

	static void tag_add_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data);
	static void tag_remove_notify_callback(long tag_index, void (*callback)(void *user_data, long tag_index, long message), void *user_data);

	static void suspend_notifications(); // until resume_notifications the messages are collected
	static void resume_notifications();

	static tag_group const *find_tag_group(char const *name);

#ifdef TOOL_BUILD
	/* tool has an older copy of this file, in which the names of tags are not wide */
	static long tag_new(unsigned long group_tag, char const *name);
	static long tag_open(unsigned long group_tag, char const *path);
	static long tag_open_weak(unsigned long group_tag, char const *name);
	static bool tag_save(long tag_index, char const *name);
#endif
};

/* for ai_dialogue_view.cpp */
enum
{
	_tag_notify_reloaded = tags_interface::_tag_notify_reloaded
};

/* ---------- prototypes */

/* reloads the open tags whose files are newer than when they were opened; the name is a guess */
void tags_interface_reload_changed_tags();

/* renames a tag and remembers the date of its file */
bool tag_rename_open_tag(long tag_index, wchar_t const *new_tag_name);

#endif // __TAGS_INTERFACE_H__
